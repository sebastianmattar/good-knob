#pragma once

#include <juce_dsp/juce_dsp.h>

#include "BypassFade.h"
#include "CleanLimiter.h"
#include "FittedLimiter.h"

// The limiter stage, in two modes: Fitted (FittedLimiter, then a true-peak ceiling at -0.1 dBTP
// that can be switched off) and Clean (CleanLimiter). Each mode's output is delayed to the
// longer of the two latencies, so a switch doesn't change the latency. Only the selected mode
// runs; on a switch the other starts fresh alongside it, runs until its output is valid, and
// then the two crossfade (20 ms). Once the fade has settled the old one stops.
class LimiterSection
{
public:
    struct Settings
    {
        float driveDb = 5.0f;
        bool bypassed = false, clean = false, ceiling = true;
    };

    // Blocks are at most maxBlock samples. Also sets the latency, which hosts may read before
    // anything plays.
    void prepare (double sampleRate, int maxBlock, const Settings& s)
    {
        // The Fitted mode's ceiling gets the room between Fitted's latency and Clean's as its own,
        // so the two modes keep the same latency as before it existed.
        fitted.prepare (sampleRate);
        clean.prepare (sampleRate);
        ceiling.prepareAsCeiling (sampleRate, clean.getLatency() - fitted.getLatency());
        fitted.setDrive (s.driveDb);
        fitted.setBypass (s.bypassed);
        ceiling.setBypass (s.bypassed || ! s.ceiling);
        clean.setDrive (s.driveDb);
        clean.setBypass (s.bypassed);
        heardMode = s.clean ? 1 : 0;
        pendingMode = -1;
        warmExtra = (int) std::lround (0.05 * sampleRate);   // lets the new mode's slow stage settle
        modeFade.prepare (sampleRate, heardMode == 1);
        for (auto [pad, own] : { std::pair { &fittedPad, fittedLatency() }, std::pair { &cleanPad, clean.getLatency() } })
        {
            const int extra = getLatency() - own;
            pad->prepare ({ sampleRate, (juce::uint32) maxBlock, 2 });
            pad->setMaximumDelayInSamples (std::max (extra, 1));
            pad->setDelay ((float) extra);
            pad->reset();
        }
        cleanScratch.setSize (2, maxBlock);
    }

    // The DSP state, cleared (a host's transport reset). The mode heard stays.
    void reset()
    {
        fitted.reset();
        ceiling.reset();
        clean.reset();
        fittedPad.reset();
        cleanPad.reset();
    }

    int getLatency() const { return std::max (fittedLatency(), clean.getLatency()); }

    void process (float* left, float* right, int n, const Settings& s)
    {
        const int want = s.clean ? 1 : 0;
        if (pendingMode < 0 && want != heardMode)
        {
            pendingMode = want;
            start (want, s);
            warmLeft = getLatency() + warmExtra;
        }
        else if (pendingMode >= 0 && warmLeft > 0 && want == heardMode)
            pendingMode = -1;   // switched back before the fade began
        float* cleanOut[] = { cleanScratch.getWritePointer (0), cleanScratch.getWritePointer (1) };
        std::copy (left, left + n, cleanOut[0]);
        std::copy (right, right + n, cleanOut[1]);
        float* fittedOut[] = { left, right };
        juce::dsp::AudioBlock<float> fittedBlock (fittedOut, 2, (size_t) n), cleanBlock (cleanOut, 2, (size_t) n);
        if (heardMode == 0 || pendingMode == 0)
        {
            fitted.process (left, right, n, s.driveDb, s.bypassed);
            ceiling.process (left, right, n, 0.0f, s.bypassed || ! s.ceiling);
            fittedPad.process (juce::dsp::ProcessContextReplacing<float> (fittedBlock));
        }
        if (heardMode == 1 || pendingMode == 1)
        {
            clean.process (cleanOut[0], cleanOut[1], n, s.driveDb, s.bypassed);
            cleanPad.process (juce::dsp::ProcessContextReplacing<float> (cleanBlock));
        }
        const bool fading = pendingMode >= 0 && warmLeft <= 0;
        modeFade.setTarget ((fading ? want : heardMode) == 1);
        modeFade.apply (left, right, cleanOut[0], cleanOut[1], n);
        if (pendingMode >= 0)
        {
            if (fading && modeFade.settled())
            {
                if (modeFade.target() == (pendingMode == 1))
                    heardMode = pendingMode;
                pendingMode = -1;
            }
            warmLeft -= n;
        }
        ceilingOn = s.ceiling;
    }

    // dB >= 0: the heard mode's gain reduction in the last block (Fitted's with its ceiling's).
    float gainReductionDb() const
    {
        return heardMode == 1 ? clean.gainReductionDb()
                              : fitted.gainReductionDb() + (ceilingOn ? ceiling.gainReductionDb() : 0.0f);
    }

private:
    FittedLimiter fitted;
    CleanLimiter ceiling;   // after the Fitted mode: holds its true peaks at -0.1 dBTP
    CleanLimiter clean;
    BypassFade modeFade;   // "bypassed" = Clean
    using PadDelay = juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None>;
    PadDelay fittedPad, cleanPad;   // each mode's output delayed to the longer of the two latencies
    juce::AudioBuffer<float> cleanScratch;
    int heardMode = 0, pendingMode = -1;   // 0 = Fitted, 1 = Clean; pending = warming up or fading in
    int warmLeft = 0, warmExtra = 2400;    // samples until the pending mode's output is valid
    bool ceilingOn = true;

    int fittedLatency() const { return fitted.getLatency() + ceiling.getLatency(); }

    // A mode that wasn't running starts from silence, at the current drive and bypass.
    void start (int mode, const Settings& s)
    {
        if (mode == 0)
        {
            fitted.reset(); fitted.setDrive (s.driveDb); fitted.setBypass (s.bypassed);
            ceiling.reset(); ceiling.setBypass (s.bypassed || ! s.ceiling);
            fittedPad.reset();
        }
        else
        {
            clean.reset(); clean.setDrive (s.driveDb); clean.setBypass (s.bypassed);
            cleanPad.reset();
        }
    }
};
