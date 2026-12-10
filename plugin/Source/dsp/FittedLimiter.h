#pragma once

#include <juce_dsp/juce_dsp.h>

#include "Glide.h"
#include "ModelConfig.h"
#include "PhaseBank.h"

// The Fitted limiter mode, the one fitted to the reference: a stereo-linked true-peak look-ahead
// limiter. The algorithm is described in ModelConfig.h (LimiterConfig) and prototyped in
// measure/fit.py. All envelope maths is in double.
//
// Latency = tpHalf (the true-peak interpolator looks 8 samples ahead) + attack look-ahead.
// Each input sample n_in yields the true peak of n_in - tpHalf and the output of
// n_in - latency, so the envelope always sees `need` up to (output index) + attack.
class FittedLimiter
{
public:
    void prepare (double sampleRate)
    {
        const auto& c = model::limiter;
        const double scale = sampleRate / 48000.0;
        attack = std::max (2, (int) std::lround (c.attackSamplesAt48k * scale));
        release = std::max (attack, (int) std::lround (c.releaseSamplesAt48k * scale));
        ceiling = juce::Decibels::decibelsToGain (c.ceilingDb, -1000.0);
        trim = juce::Decibels::decibelsToGain (c.outputTrimDb, -1000.0);
        slowAttack = 1.0 - std::exp (-1000.0 / (c.slowAttackMs * sampleRate));
        slowRelease = std::exp (-1000.0 / (c.slowReleaseMs * sampleRate));
        designInterpolator (c.truePeakOversampling, c.truePeakTapsPerPhase, c.truePeakKaiserBeta);
        drive.reset (sampleRate, 0.02);
        bypassFade.reset (sampleRate, 0.02);
        reset();
    }

    void reset()
    {
        for (auto& h : history)
            std::fill (h.begin(), h.end(), 0.0);
        for (auto& d : audio)
            std::fill (d.begin(), d.end(), 0.0);
        std::fill (dry[0].begin(), dry[0].end(), 0.0);
        std::fill (dry[1].begin(), dry[1].end(), 0.0);
        std::fill (need.begin(), need.end(), 1.0);
        nIn = 0;
        qHead = qTail = 0;
        mode = Mode::idle;
        p0 = 1.0; pStart = 0; pSlope = 0.0; pTarget = -1;
        slow = 1.0;
        prevEnv = 1.0;
    }

    int getLatency() const { return tpHalf + attack; }

    // Jump to a drive setting without the 20 ms ramp (after prepare / a transport reset).
    void setDrive (float driveDb) { drive.setCurrentAndTargetValue ((double) driveDb); }

    // Jump to bypassed or not without the 20 ms crossfade (after prepare / a transport reset).
    void setBypass (bool bypassed) { bypassFade.setCurrentAndTargetValue (bypassed ? 1.0 : 0.0); }

    // the largest gain reduction in the last process() call, dB >= 0
    float gainReductionDb() const { return (float) (20.0 * std::log10 (blockMaxEnv)); }

    void process (float* left, float* right, int numSamples, float driveDb, bool bypassed)
    {
        drive.setTargetValue ((double) driveDb);
        bypassFade.setTargetValue (bypassed ? 1.0 : 0.0);
        const int lat = getLatency();
        blockMaxEnv = 1.0;
        for (int i = 0; i < numSamples; ++i)
        {
            const double g = drive.getNextValue();
            const double in[2] = { (double) left[i], (double) right[i] };

            // 1. store the driven input for the true-peak interpolator and the audio path
            for (int ch = 0; ch < 2; ++ch)
            {
                history[(size_t) ch][(size_t) (nIn & histMask)] = in[ch] * g;
                audio[(size_t) ch][(size_t) (nIn & ringMask)] = in[ch] * g;
                dry[(size_t) ch][(size_t) (nIn & ringMask)] = in[ch];
            }

            // 2. true peak of sample k = nIn - tpHalf (needs input up to k + tpHalf = nIn)
            const int64_t k = nIn - tpHalf;
            need[(size_t) (k & ringMask)] = std::max (1.0, std::max (truePeak (0, k), truePeak (1, k)) / ceiling);

            // 3. envelope and output for sample m = nIn - latency
            const int64_t m = nIn - lat;
            const double e = envelope (m);
            blockMaxEnv = std::max (blockMaxEnv, e);
            const auto slot = (size_t) (m & ringMask);
            // bypassed: the input delayed by the latency. Both run all the time and switching
            // crossfades between them over 20 ms, so it doesn't click.
            const double b = bypassFade.getNextValue();
            const double wl = audio[0][slot] / e * trim, wr = audio[1][slot] / e * trim;
            left[i] = (float) (juce::exactlyEqual (b, 0.0) ? wl : juce::exactlyEqual (b, 1.0) ? dry[0][slot] : wl + b * (dry[0][slot] - wl));
            right[i] = (float) (juce::exactlyEqual (b, 0.0) ? wr : juce::exactlyEqual (b, 1.0) ? dry[1][slot] : wr + b * (dry[1][slot] - wr));
            ++nIn;
        }
    }

private:
    enum class Mode { idle, toPeak, toNewest };

    static constexpr int ringSize = 512, ringMask = ringSize - 1; // > latency + 2 up to 768 kHz
    static constexpr int histSize = 64, histMask = histSize - 1;

    double needAt (int64_t idx) const { return idx < 0 ? 1.0 : need[(size_t) (idx & ringMask)]; }

    double envelope (int64_t m)
    {
        // a peak of `need` at m + attack - 1 is confirmed by the newest sample, m + attack
        const int64_t mp = m + attack - 1;
        const double vp = needAt (mp);
        if (vp > 1.0 && vp > needAt (mp - 1) && vp >= needAt (mp + 1))
            peaks[(size_t) (qTail++ & peakMask)] = mp;
        while (qHead < qTail && peaks[(size_t) (qHead & peakMask)] < m)
            ++qHead;

        const bool reached = mode != Mode::idle && m - 1 >= pTarget;
        if (qHead < qTail && (mode != Mode::toPeak || reached))
            startLine (m, peaks[(size_t) (qHead & peakMask)], Mode::toPeak);
        else if (reached && mode == Mode::toPeak)
            startLine (m, m + release - 1, Mode::toNewest);
        else if (reached && mode == Mode::toNewest)
            mode = Mode::idle;

        const double plan = mode == Mode::idle ? 1.0 : p0 + pSlope * (double) (m - pStart);
        const double u = needAt (m);
        slow = u > slow ? slow + slowAttack * (u - slow) : u + (slow - u) * slowRelease;
        prevEnv = std::max ({ u, slow, plan, 1.0 });
        return prevEnv;
    }

    void startLine (int64_t m, int64_t target, Mode newMode)
    {
        p0 = prevEnv;
        pStart = m - 1;
        pSlope = (needAt (target) - prevEnv) / (double) (target - pStart);
        pTarget = target;
        mode = newMode;
    }

    // max |x| over [k, k+1): the sample itself and os-1 interpolated points after it
    double truePeak (int ch, int64_t k) const
    {
        const auto& h = history[(size_t) ch];
        return std::max (std::abs (h[(size_t) (k & histMask)]),
                         interpolator.peak ([&] (size_t t) { return h[(size_t) ((k + tpHalf - (int64_t) t) & histMask)]; }));
    }

    // Kaiser-windowed sinc low-pass at the input Nyquist, os * taps + 1 taps, DC gain os
    // (scipy.signal.firwin(os*taps+1, 1/os, window=("kaiser", beta)) * os), split into phases:
    // up[os*k + j] = sum_t h[j + os*t] * x[k + taps/2 - t].
    void designInterpolator (int factor, int tapsPerPhase, double beta)
    {
        tpHalf = tapsPerPhase / 2;
        const int n = factor * tapsPerPhase + 1;
        const double alpha = 0.5 * (n - 1), cutoff = 1.0 / factor;
        auto i0 = [] (double v)
        {
            double sum = 1.0, term = 1.0;
            for (int k = 1; k < 50; ++k)
            {
                term *= (v / (2.0 * k)) * (v / (2.0 * k));
                sum += term;
            }
            return sum;
        };
        std::vector<double> h ((size_t) n);
        double total = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double mm = (i - alpha) * cutoff;
            const double sinc = juce::exactlyEqual (mm, 0.0) ? 1.0 : std::sin (juce::MathConstants<double>::pi * mm) / (juce::MathConstants<double>::pi * mm);
            const double r = 2.0 * i / (n - 1) - 1.0;
            const double w = i0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / i0 (beta);
            h[(size_t) i] = cutoff * sinc * w;
            total += h[(size_t) i];
        }
        jassert (factor <= (int) Interpolator::numPhases && (n - 1) / factor + 1 <= (int) Interpolator::numTaps);
        interpolator = {};
        for (int j = 0; j < factor; ++j)
            for (int t = 0; j + factor * t < n; ++t)
                interpolator.taps[(size_t) t][(size_t) j] = h[(size_t) (j + factor * t)] / total * factor;
    }

    // parameters
    int attack = 21, release = 22, tpHalf = 8;
    double ceiling = 1.0, trim = 1.0, slowAttack = 0.0, slowRelease = 1.0;
    using Interpolator = PhaseBank<16, 17>;   // 16x, 16 taps a phase and phase 0's 17th (model::limiter)
    Interpolator interpolator;

    // state
    std::array<std::array<double, histSize>, 2> history {};
    std::array<std::array<double, ringSize>, 2> audio {}, dry {};
    std::array<double, ringSize> need {};
    static constexpr int peakSize = 256, peakMask = peakSize - 1; // > attack / 2 up to 768 kHz
    std::array<int64_t, peakSize> peaks {};
    int64_t nIn = 0, qHead = 0, qTail = 0;
    Mode mode = Mode::idle;
    Glide bypassFade { 0.0, 0.0, 1.0 };
    double p0 = 1.0, pSlope = 0.0, slow = 1.0, prevEnv = 1.0, blockMaxEnv = 1.0;
    int64_t pStart = 0, pTarget = -1;
    GainGlide<double> drive;   // the drive in dB, as a gain
};
