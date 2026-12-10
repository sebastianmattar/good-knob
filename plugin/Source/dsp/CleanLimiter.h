#pragma once

#include <juce_dsp/juce_dsp.h>
#include <numeric>

#include "Glide.h"
#include "Loudness.h"
#include "ModelConfig.h"
#include "PhaseBank.h"

// The Clean limiter mode: our own design for mastering, not fitted to the reference (that is
// FittedLimiter). Stereo-linked; all gain maths in dB, in double.
//
//   req   = how far the true peak around each sample is over the ceiling: the larger of an
//           accurate 8x estimate and the BS.1770-4 meter's own 4x estimate, so the output
//           reads at or below the ceiling on a standard true-peak meter
//   held  = the largest req over the last lookahead + hold: the gain stays put through the
//           cycles of a bass note (hold covers half a 25 Hz cycle) instead of dipping on each
//   fast  = held, released exponentially
//   slow  = a one-pole on the smallest `held` of the last `sustain`: only limiting that lasts
//           charges it, so one loud hit leaves no tail, while dense passages keep a steady floor
//   GR    = max(fast, slow) through two moving averages that together span the lookahead: an
//           S-shaped ramp that reaches req exactly when the peak comes out
//   out   = the input, delayed by the lookahead and the estimator's half length, * 10^(-GR/20)
//
// Latency = tpHalf + lookahead. Prototyped and benchmarked in Python against the fitted mode
// (bass THD, bass-on-mids sidebands, recovery after a hit, transient splatter, true peaks).
class CleanLimiter
{
public:
    void prepare (double sampleRate) { prepare (sampleRate, model::cleanLimiter, -1); }

    // As the ceiling after the Fitted mode: no drive, no slow stage, and a latency of exactly
    // `latencySamples` where that leaves at least 2 samples of look-ahead.
    void prepareAsCeiling (double sampleRate, int latencySamples)
    {
        auto c = model::cleanLimiter;
        c.holdMs = model::fittedCeiling.holdMs;
        c.fastReleaseMs = model::fittedCeiling.fastReleaseMs;
        c.slowStage = false;
        prepare (sampleRate, c, std::max (2, latencySamples - c.truePeakTapsPerPhase / 2));
        setDrive (0.0f);
    }

    void prepare (double sampleRate, const model::CleanLimiterConfig& c, int lookaheadSamples)
    {
        lookahead = lookaheadSamples > 0 ? lookaheadSamples : std::max (2, (int) std::lround (c.lookaheadMs * sampleRate / 1000.0));
        slowStage = c.slowStage;
        hold = (int) std::lround (c.holdMs * sampleRate / 1000.0);
        sustain = std::max (1, (int) std::lround (c.sustainMs * sampleRate / 1000.0));
        fastRelease = std::exp (-1000.0 / (c.fastReleaseMs * sampleRate));
        slowAttack = 1.0 - std::exp (-1000.0 / (c.slowAttackMs * sampleRate));
        slowRelease = 1.0 - std::exp (-1000.0 / (c.slowReleaseMs * sampleRate));
        ceiling = juce::Decibels::decibelsToGain (c.ceilingDb, -1000.0);
        designInterpolator (c.truePeakOversampling, c.truePeakTapsPerPhase, c.truePeakKaiserBeta);

        box1 = (lookahead + 2) / 2;
        box2 = lookahead + 2 - box1; // box1 + box2 - 2 = lookahead
        const int window = lookahead + hold;
        ring.assign ((size_t) juce::nextPowerOfTwo (std::max (latency(), 2) + 2), {});
        reqHist.assign ((size_t) juce::nextPowerOfTwo (window + 2), 0.0);
        heldHist.assign ((size_t) juce::nextPowerOfTwo (sustain + 2), 0.0);
        maxQ.assign (reqHist.size(), 0);
        minQ.assign (heldHist.size(), 0);
        b1.assign ((size_t) box1, 0.0);
        b2.assign ((size_t) box2, 0.0);
        drive.reset (sampleRate, 0.02);
        bypassFade.reset (sampleRate, 0.02);
        reset();
    }

    void reset()
    {
        for (auto& h : history)
            std::fill (h.begin(), h.end(), 0.0);
        std::fill (bsPeak.begin(), bsPeak.end(), 0.0);
        std::fill (ring.begin(), ring.end(), Frame {});
        std::fill (reqHist.begin(), reqHist.end(), 0.0);
        std::fill (heldHist.begin(), heldHist.end(), 0.0);
        std::fill (b1.begin(), b1.end(), 0.0);
        std::fill (b2.begin(), b2.end(), 0.0);
        s1 = s2 = 0.0;
        pos1 = pos2 = 0;
        maxHead = maxTail = minHead = minTail = 0;
        fast = slow = lastGr = 0.0;
        nIn = 0;
    }

    int getLatency() const { return latency(); }

    // Jump to a drive setting / bypass state without the 20 ms ramp (after prepare / a reset).
    void setDrive (float driveDb) { drive.setCurrentAndTargetValue ((double) driveDb); }
    void setBypass (bool bypassed) { bypassFade.setCurrentAndTargetValue (bypassed ? 1.0 : 0.0); }

    // the largest gain reduction in the last process() call, dB >= 0
    float gainReductionDb() const { return (float) lastGr; }

    void process (float* left, float* right, int numSamples, float driveDb, bool bypassed)
    {
        drive.setTargetValue ((double) driveDb);
        bypassFade.setTargetValue (bypassed ? 1.0 : 0.0);
        const int lat = latency();
        const auto ringMask = (int64_t) ring.size() - 1;
        lastGr = 0.0;
        for (int i = 0; i < numSamples; ++i)
        {
            const double g = drive.getNextValue();
            const double in[2] = { (double) left[i], (double) right[i] };

            // 1. the driven input: history for the estimators, ring for the audio path
            auto& slot = ring[(size_t) (nIn & ringMask)];
            double bs = 0.0;
            for (size_t ch = 0; ch < 2; ++ch)
            {
                auto& h = history[ch];
                h[(size_t) (nIn & histMask)] = in[ch] * g;
                slot.driven[ch] = in[ch] * g;
                slot.dry[ch] = in[ch];
                // the BS.1770-4 meter's 4x outputs at nIn
                bs = std::max (bs, meter.peak ([&] (size_t t) { return h[(size_t) ((nIn - (int64_t) t) & histMask)]; }));
            }
            bsPeak[(size_t) (nIn & histMask)] = bs;

            // 2. req for k = nIn - tpHalf (the accurate estimator needs input up to k + tpHalf);
            //    the meter's filter delay is 5.5 samples, so its outputs at k+5 and k+6 belong to k
            const int64_t k = nIn - tpHalf;
            double peak = std::max (bsPeak[(size_t) ((k + 5) & histMask)], bsPeak[(size_t) ((k + 6) & histMask)]);
            for (size_t ch = 0; ch < 2; ++ch)
                peak = std::max (peak, truePeak (ch, k));
            const double req = peak > ceiling ? 20.0 * std::log10 (peak / ceiling) : 0.0;

            // 3. gain reduction for k, applied to the audio of k - lookahead
            const double gr = std::max (0.0, gainReduction (k, req));
            lastGr = std::max (lastGr, gr);
            const auto& out = ring[(size_t) ((nIn - lat) & ringMask)];
            const double gain = gr > 0.0 ? std::exp (-gr * (std::log (10.0) / 20.0)) : 1.0;
            const double b = bypassFade.getNextValue();
            for (size_t ch = 0; ch < 2; ++ch)
            {
                const double wet = out.driven[ch] * gain;
                const double v = juce::exactlyEqual (b, 0.0) ? wet : juce::exactlyEqual (b, 1.0) ? out.dry[ch] : wet + b * (out.dry[ch] - wet);
                (ch == 0 ? left : right)[i] = (float) v;
            }
            ++nIn;
        }
    }

private:
    static constexpr int histSize = 64, histMask = histSize - 1; // > the estimators' spans

    struct Frame
    {
        double driven[2] {}, dry[2] {};
    };

    int latency() const { return tpHalf + lookahead; }

    double gainReduction (int64_t k, double req)
    {
        // held: sliding max of req over the last lookahead + hold samples (monotone queue)
        const int window = lookahead + hold;
        const auto rMask = (int64_t) reqHist.size() - 1;
        reqHist[(size_t) (k & rMask)] = req;
        const auto qMask = (int64_t) maxQ.size() - 1;
        while (maxTail > maxHead && reqHist[(size_t) (maxQ[(size_t) ((maxTail - 1) & qMask)] & rMask)] <= req)
            --maxTail;
        maxQ[(size_t) (maxTail++ & qMask)] = k;
        while (maxQ[(size_t) (maxHead & qMask)] <= k - window)
            ++maxHead;
        const double held = reqHist[(size_t) (maxQ[(size_t) (maxHead & qMask)] & rMask)];

        // sustained: sliding min of held over the last `sustain` samples
        const auto hMask = (int64_t) heldHist.size() - 1;
        heldHist[(size_t) (k & hMask)] = held;
        const auto mMask = (int64_t) minQ.size() - 1;
        while (minTail > minHead && heldHist[(size_t) (minQ[(size_t) ((minTail - 1) & mMask)] & hMask)] >= held)
            --minTail;
        minQ[(size_t) (minTail++ & mMask)] = k;
        while (minQ[(size_t) (minHead & mMask)] <= k - sustain)
            ++minHead;
        const double sustained = heldHist[(size_t) (minQ[(size_t) (minHead & mMask)] & hMask)];

        fast = held > fast ? held : held + (fast - held) * fastRelease;
        slow += (sustained > slow ? slowAttack : slowRelease) * (sustained - slow);
        const double target = slowStage ? std::max (fast, slow) : fast;

        // two moving averages (sums recomputed exactly on each wrap, so rounding can't drift)
        const auto i1 = (size_t) pos1, i2 = (size_t) pos2;
        pos1 = pos1 + 1 == box1 ? 0 : pos1 + 1;
        pos2 = pos2 + 1 == box2 ? 0 : pos2 + 1;
        s1 += target - b1[i1];
        b1[i1] = target;
        if (i1 == 0)
            s1 = std::accumulate (b1.begin(), b1.end(), 0.0);
        const double m1 = s1 / box1;
        s2 += m1 - b2[i2];
        b2[i2] = m1;
        if (i2 == 0)
            s2 = std::accumulate (b2.begin(), b2.end(), 0.0);
        return s2 / box2;
    }

    // max |x| over [k, k+1): the sample itself and os-1 interpolated points after it
    double truePeak (size_t ch, int64_t k) const
    {
        const auto& h = history[ch];
        return std::max (std::abs (h[(size_t) (k & histMask)]),
                         interpolator.peak ([&] (size_t t) { return h[(size_t) ((k + tpHalf - (int64_t) t) & histMask)]; }));
    }

    // Kaiser-windowed sinc low-pass at the input Nyquist, os * taps + 1 taps, DC gain os, split
    // into phases: value at k + j/os = sum_t h[j + os*t] * x[k + taps/2 - t].
    void designInterpolator (int factor, int tapsPerPhase, double beta)
    {
        tpHalf = tapsPerPhase / 2;
        const int n = factor * tapsPerPhase + 1;
        const double alpha = 0.5 * (n - 1);
        auto i0 = [] (double v)
        {
            double sum = 1.0, term = 1.0;
            for (int m = 1; m < 50; ++m)
            {
                term *= (v / (2.0 * m)) * (v / (2.0 * m));
                sum += term;
            }
            return sum;
        };
        std::vector<double> h ((size_t) n);
        double total = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double m = (i - alpha) / factor;
            const double sinc = juce::exactlyEqual (m, 0.0) ? 1.0 : std::sin (juce::MathConstants<double>::pi * m) / (juce::MathConstants<double>::pi * m);
            const double r = 2.0 * i / (n - 1) - 1.0;
            h[(size_t) i] = sinc * i0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / i0 (beta);
            total += h[(size_t) i];
        }
        // phase 0 lands on the samples themselves, so it isn't evaluated
        jassert (factor <= (int) Interpolator::numPhases && (n - 2) / factor + 1 <= (int) Interpolator::numTaps);
        interpolator = {};
        for (int j = 1; j < factor; ++j)
            for (int t = 0; j + factor * t < n; ++t)
                interpolator.taps[(size_t) t][(size_t) j] = h[(size_t) (j + factor * t)] / total * factor;
    }

    // parameters
    int lookahead = 48, hold = 960, sustain = 2400, tpHalf = 16, box1 = 25, box2 = 25, pos1 = 0, pos2 = 0;
    double fastRelease = 0.0, slowAttack = 0.0, slowRelease = 0.0, ceiling = 1.0;
    bool slowStage = true;
    using Interpolator = PhaseBank<8, 32>;   // 8x, 32 taps a phase (model::cleanLimiter)
    Interpolator interpolator;
    // the BS.1770-4 meter's 4x interpolator
    static inline const PhaseBank<4, 12> meter = []
    {
        PhaseBank<4, 12> b;
        for (size_t j = 0; j < 4; ++j)
            for (size_t t = 0; t < 12; ++t)
                b.taps[t][j] = bs1770::truePeakPhases[j][t];
        return b;
    }();

    // state
    std::array<std::array<double, histSize>, 2> history {};
    std::array<double, histSize> bsPeak {};
    std::vector<Frame> ring;
    std::vector<double> reqHist, heldHist, b1, b2;
    std::vector<int64_t> maxQ, minQ;
    int64_t maxHead = 0, maxTail = 0, minHead = 0, minTail = 0, nIn = 0;
    double s1 = 0.0, s2 = 0.0, fast = 0.0, slow = 0.0, lastGr = 0.0;
    GainGlide<double> drive;   // the drive in dB, as a gain
    Glide bypassFade { 0.0, 0.0, 1.0 };
};
