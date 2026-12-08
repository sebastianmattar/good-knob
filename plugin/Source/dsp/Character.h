#pragma once

#include <juce_dsp/juce_dsp.h>

#include "BypassFade.h"
#include "ModelConfig.h"

// The Character section, as identified from renders of the reference (measure/fit.py
// character; see ModelConfig.h CharacterConfig for the values and how well they null).
//
//   M = (L+R)/2, S = (L-R)/2, each split into three bands by a subtractive crossover:
//     low  = LR4(x)                                   (no added delay)
//     mid  = LR4'(x) delayed d2  -  LR4(x) delayed d1 (d1 a few samples)
//     high = x delayed d0 (windowed-sinc fractional delay)  -  LR4'(x) delayed d2
//   so low + mid + high = x delayed d0 exactly (d0 = the 150-sample latency + a fraction).
//   Per band: a detector on the band's mid signal gives a level, the full-strength curve a gain
//   reduction, and the amount blends toward it in the linear domain (ModelConfig.h). The band's
//   mid and side signals get that gain, are saturated on L and R by y = sin(k x) / k (no clamp,
//   at the base rate: the reference aliases, so this does too), and then the side signal gets
//   the band's width gain. The bands are summed.
class Character
{
public:
    // maxBlockSize: the most samples process() is given at once
    void prepare (double sampleRate, int maxBlockSize)
    {
        const auto& c = model::character;
        sr = sampleRate;
        const double r = sampleRate / 48000.0; // delays were measured in samples at 48 kHz

        latency = (int) std::lround (c.latencySamplesAt48k * r);
        directDelay = c.directDelayAt48k * r;
        highPathDelay = c.highPathDelayAt48k * r;
        lowSubtractDelay = c.lowSubtractDelayAt48k * r;

        designLowpass (lowLp, c.lowHz, c.lowQ);
        designLowpass (highLp, c.highHz, c.highQ);
        directTaps = windowedSinc (directDelay - std::floor (directDelay), c.delayFirTaps, c.delayFirBeta);
        highPathTaps = windowedSinc (highPathDelay - std::floor (highPathDelay), c.delayFirTaps, c.delayFirBeta);
        lagrange = lagrange3 (lowSubtractDelay - std::floor (lowSubtractDelay) + 1.0);

        for (size_t b = 0; b < 3; ++b)
        {
            attack[b] = onePole (c.bands[b].attackMs);
            release[b] = onePole (c.bands[b].releaseMs);
        }
        satK = c.saturatorK;

        // optional 2x oversampling of the saturators: linear-phase, so the bands stay aligned;
        // it adds its own latency (31 samples) while it is on
        oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
            6, 1, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, false, true);
        oversampler->initProcessing ((size_t) maxBlockSize);
        osLatency = (int) std::lround (oversampler->getLatencyInSamples());
        osBuffer.setSize (6, maxBlockSize);
        for (auto& v : preSat) v.assign ((size_t) maxBlockSize, 0.0);
        for (auto& v : satMix) v.assign ((size_t) maxBlockSize, 0.0);
        for (auto& v : sideGain) v.assign ((size_t) maxBlockSize, 0.0);
        switchGain.reset (sampleRate, 0.005);
        switchGain.setCurrentAndTargetValue (1.0);

        bypassDelay.prepare ({ sampleRate, (juce::uint32) maxBlockSize, 2 });
        bypassDelay.setMaximumDelayInSamples (std::max (latency + osLatency, 1));
        bypassDelay.setDelay ((float) getLatency());
        const double frac = c.bypassFractionalDelay;
        thiranA = (1.0 - frac) / (1.0 + frac);

        // the amount curve, tabulated finely enough for linear lookups while the knob moves
        if (amountTable.empty())
            for (int i = 0; i <= amountTableSteps; ++i)
                amountTable.push_back (model::characterAmount ((double) i / amountTableSteps));
        amountSmoothed.reset (sampleRate, 0.02);
        dry[0].assign ((size_t) maxBlockSize, 0.0f);
        dry[1].assign ((size_t) maxBlockSize, 0.0f);
        bypassFade.prepare (sampleRate, false);
        reset();
    }

    // Jump to bypassed or not without the crossfade (after prepare / a transport reset).
    void setBypass (bool bypassed) { bypassFade.jumpTo (bypassed); }

    // Switch oversampling at once, without the fade (after prepare): the latency changes with it.
    void setOversampling (bool on)
    {
        oversampling = on;
        oversampler->reset();
        bypassDelay.setDelay ((float) getLatency());
        switchGain.setCurrentAndTargetValue (1.0);
    }
    int maxLatency() const { return latency + osLatency; }

    // Jump to an amount without the 20 ms ramp (after prepare / a transport reset).
    void setAmount (float amount) { amountSmoothed.setCurrentAndTargetValue (std::clamp ((double) amount, 0.0, 1.0)); }

    void reset()
    {
        for (auto& ch : chans)
            ch = {};
        env = { 0.0, 0.0, 0.0 };
        pos = 0;
        thiranState = { 0.0, 0.0 };
        bypassDelay.reset();
        if (oversampler != nullptr) oversampler->reset();
    }

    int getLatency() const { return latency + (oversampling ? osLatency : 0); }

    // each band's largest gain reduction in the last process() call, dB >= 0
    std::array<float, 3> gainReductionDb() const { return grDb; }

    // amount: the Character parameter, 0..1 (0..200 %). oversample: run the saturators at 2x.
    // n <= the maxBlockSize given to prepare
    void process (float* left, float* right, int n, float amount, bool bypassed, bool oversample = false)
    {
        jassert (n <= (int) dry[0].size());
        // Turning oversampling on or off changes the latency, so the output fades out over 5 ms,
        // the path switches while silent, and it fades back in.
        if (oversample != oversampling && switchGain.getCurrentValue() <= 0.0 && ! switchGain.isSmoothing())
        {
            oversampling = oversample;
            oversampler->reset();
            bypassDelay.setDelay ((float) getLatency());
        }
        switchGain.setTargetValue (oversample == oversampling ? 1.0 : 0.0);

        // bypassed: the reference's own bypass path (its latency, nothing else). Both paths
        // run all the time, and switching crossfades between them (BypassFade).
        std::copy (left, left + n, dry[0].data());
        std::copy (right, right + n, dry[1].data());
        delayOnly (dry[0].data(), dry[1].data(), n);
        bypassFade.setTarget (bypassed);

        // the amount glides to a new value over 20 ms: a jump of the knob or its automation
        // would otherwise step each band's gain (up to 6 dB) and click
        amountSmoothed.setTargetValue (std::clamp ((double) amount, 0.0, 1.0));
        const bool gliding = amountSmoothed.isSmoothing();
        auto amt = amountAt (amountSmoothed.getCurrentValue());
        std::array<double, 3> minGain { 1.0, 1.0, 1.0 };

        // 1. split, detect, and apply each band's gain: the band's L and R before saturation
        for (int i = 0; i < n; ++i)
        {
            if (gliding)
                amt = amountAt (amountSmoothed.getNextValue());
            const double in[2] = { 0.5 * ((double) left[i] + right[i]), 0.5 * ((double) left[i] - right[i]) };
            std::array<std::array<double, 3>, 2> band {}; // [mid/side][low, mid, high]
            for (size_t k = 0; k < 2; ++k)
                band[k] = split (chans[k], in[k]);
            ++pos;

            for (size_t b = 0; b < 3; ++b)
            {
                const auto& bc = model::character.bands[b];
                const double m0 = band[0][b];
                const double d = bc.meanSquare ? m0 * m0 : std::abs (m0);
                env[b] += (d > env[b] ? attack[b] : release[b]) * (d - env[b]);
                const double level = bc.meanSquare ? 10.0 * std::log10 (env[b] + 1e-30) + 3.0103 // sine-equivalent
                                                   : 20.0 * std::log10 (env[b] + 1e-30);
                const double full = std::pow (10.0, -gainReduction (bc, level) / 20.0);
                const double g = 1.0 - amt.blend[b] * (1.0 - full);
                minGain[b] = std::min (minGain[b], g);
                const double gm = amt.makeup[b] * g;
                preSat[2 * b][(size_t) i] = gm * (m0 + band[1][b]);
                preSat[2 * b + 1][(size_t) i] = gm * (m0 - band[1][b]);
                satMix[b][(size_t) i] = amt.saturation[b];
                sideGain[b][(size_t) i] = amt.sideWidth[b];
            }
        }
        for (size_t b = 0; b < 3; ++b)
            grDb[b] = (float) (-20.0 * std::log10 (minGain[b]));

        // 2. saturate L and R, then widen: the width acts on the saturated side signal (the
        //    other order distorts wide material 6-13 dB more than the reference)
        if (oversampling)
        {
            for (int c = 0; c < 6; ++c)
            {
                auto* d = osBuffer.getWritePointer (c);
                for (int i = 0; i < n; ++i) d[i] = (float) preSat[(size_t) c][(size_t) i];
            }
            juce::dsp::AudioBlock<float> block (osBuffer.getArrayOfWritePointers(), 6, (size_t) n);
            auto up = oversampler->processSamplesUp (block);
            for (size_t c = 0; c < 6; ++c)
            {
                auto* d = up.getChannelPointer (c);
                const auto& mix = satMix[c / 2];
                for (size_t j = 0; j < up.getNumSamples(); ++j)
                    d[j] = (float) saturate ((double) d[j], mix[j / 2]);
            }
            oversampler->processSamplesDown (block);
            for (int c = 0; c < 6; ++c)
            {
                const auto* d = osBuffer.getReadPointer (c);
                for (int i = 0; i < n; ++i) preSat[(size_t) c][(size_t) i] = (double) d[i];
            }
        }
        else
        {
            for (size_t c = 0; c < 6; ++c)
                for (int i = 0; i < n; ++i)
                    preSat[c][(size_t) i] = saturate (preSat[c][(size_t) i], satMix[c / 2][(size_t) i]);
        }
        for (int i = 0; i < n; ++i)
        {
            double outL = 0.0, outR = 0.0;
            for (size_t b = 0; b < 3; ++b)
            {
                const double l = preSat[2 * b][(size_t) i], r = preSat[2 * b + 1][(size_t) i];
                const double mo = 0.5 * (l + r), so = 0.5 * (l - r) * sideGain[b][(size_t) i];
                outL += mo + so;
                outR += mo - so;
            }
            left[i] = (float) outL;
            right[i] = (float) outR;
        }
        bypassFade.apply (left, right, dry[0].data(), dry[1].data(), n);
        if (switchGain.isSmoothing() || switchGain.getCurrentValue() < 1.0)
            for (int i = 0; i < n; ++i)
            {
                const auto s = (float) switchGain.getNextValue();
                left[i] *= s;
                right[i] *= s;
            }
    }

private:
    static constexpr int histSize = 4096, histMask = histSize - 1; // > 150 * 768/48 + taps: up to 768 kHz

    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    };

    struct BiquadState
    {
        double s1 = 0, s2 = 0;
        double process (const Biquad& c, double x)
        {
            const double y = c.b0 * x + s1;
            s1 = c.b1 * x - c.a1 * y + s2;
            s2 = c.b2 * x - c.a2 * y;
            return y;
        }
    };

    struct Channel
    {
        std::array<BiquadState, 2> low {}, high {};
        std::array<double, histSize> x {}, lowOut {}, highOut {};
    };

    // Two identical bilinear (pre-warped) 2nd-order low-passes = LR4 when q = 1/sqrt(2).
    void designLowpass (Biquad& bq, double hz, double q) const
    {
        hz = std::min (hz, 0.45 * sr);   // below Nyquist, whatever the sample rate
        const double K = std::tan (juce::MathConstants<double>::pi * hz / sr);
        const double norm = 1.0 / (1.0 + K / q + K * K);
        bq.b0 = K * K * norm;
        bq.b1 = 2.0 * bq.b0;
        bq.b2 = bq.b0;
        bq.a1 = 2.0 * (K * K - 1.0) * norm;
        bq.a2 = (1.0 - K / q + K * K) * norm;
    }

    // Kaiser-windowed sinc for a delay of (taps/2 + frac) samples, window centred on the
    // fractional position: h[t] for x[n - t], t = 0 .. taps.
    static std::vector<double> windowedSinc (double frac, int width, double beta)
    {
        const int half = width / 2;
        std::vector<double> h ((size_t) (2 * half + 2), 0.0);
        auto i0 = [] (double v)
        {
            double sum = 1.0, term = 1.0;
            for (int k = 1; k < 60; ++k)
            {
                term *= (v / (2.0 * k)) * (v / (2.0 * k));
                sum += term;
            }
            return sum;
        };
        for (int t = 0; t < (int) h.size(); ++t)
        {
            const double u = t - half - frac; // offset from the (fractional) centre
            const double xw = u / (0.5 * width);
            if (std::abs (xw) > 1.0)
                continue;
            const double sinc = u == 0.0 ? 1.0 : std::sin (juce::MathConstants<double>::pi * u) / (juce::MathConstants<double>::pi * u);
            h[(size_t) t] = sinc * i0 (beta * std::sqrt (1.0 - xw * xw)) / i0 (beta);
        }
        return h;
    }

    // 3rd-order Lagrange interpolator for a delay of d samples, 1 <= d <= 2: taps for x[n-t], t = 0..3.
    static std::array<double, 4> lagrange3 (double d)
    {
        std::array<double, 4> h {};
        for (int k = 0; k < 4; ++k)
        {
            double v = 1.0;
            for (int m = 0; m < 4; ++m)
                if (m != k)
                    v *= (d - m) / (double) (k - m);
            h[(size_t) k] = v;
        }
        return h;
    }

    double tap (const std::array<double, histSize>& h, int64_t ago) const { return h[(size_t) ((pos - ago) & histMask)]; }

    std::array<double, 3> split (Channel& ch, double x)
    {
        const double lo = ch.low[1].process (lowLp, ch.low[0].process (lowLp, x));
        const double hl = ch.high[1].process (highLp, ch.high[0].process (highLp, x));
        const auto slot = (size_t) (pos & histMask);
        ch.x[slot] = x;
        ch.lowOut[slot] = lo;
        ch.highOut[slot] = hl;

        // delayed reads: integer part, then the fractional filter around it
        auto fir = [this] (const std::array<double, histSize>& h, double delay, const std::vector<double>& taps)
        {
            const int half = ((int) taps.size() - 2) / 2;
            const int64_t base = (int64_t) std::floor (delay) - half;
            double acc = 0.0;
            for (size_t t = 0; t < taps.size(); ++t)
                acc += taps[t] * tap (h, base + (int64_t) t);
            return acc;
        };
        const double direct = fir (ch.x, directDelay, directTaps);
        const double highPath = fir (ch.highOut, highPathDelay, highPathTaps);
        const int64_t lb = (int64_t) std::floor (lowSubtractDelay) - 1;
        double lowSub = 0.0;
        for (size_t t = 0; t < 4; ++t)
            lowSub += lagrange[t] * tap (ch.lowOut, lb + (int64_t) t);
        return { lo, highPath - lowSub, direct - highPath };
    }

    // the tabulated amount curve at x (0..1), linearly between table steps
    model::CharacterAmount amountAt (double x) const
    {
        const double p = std::clamp (x, 0.0, 1.0) * amountTableSteps;
        const int i = std::min ((int) p, amountTableSteps - 1);
        const double t = p - i;
        const auto& a = amountTable[(size_t) i];
        const auto& b = amountTable[(size_t) i + 1];
        model::CharacterAmount r;
        for (size_t k = 0; k < 3; ++k)
        {
            r.makeup[k] = a.makeup[k] + t * (b.makeup[k] - a.makeup[k]);
            r.blend[k] = a.blend[k] + t * (b.blend[k] - a.blend[k]);
            r.sideWidth[k] = a.sideWidth[k] + t * (b.sideWidth[k] - a.sideWidth[k]);
            r.saturation[k] = a.saturation[k] + t * (b.saturation[k] - a.saturation[k]);
        }
        return r;
    }

    double onePole (double ms) const { return ms <= 0.0 ? 1.0 : 1.0 - std::exp (-1000.0 / (ms * sr)); }

    // full-strength gain reduction (dB) at detector level L (dB)
    static double gainReduction (const model::CharacterBandConfig& bc, double level)
    {
        const double over = level - bc.p1;
        if (bc.quadratic)
            return over > 0.0 ? bc.p0 * over * over : 0.0;
        const double knee = bc.p2;
        if (2.0 * over <= -knee)
            return 0.0;
        if (2.0 * over >= knee)
            return bc.p0 * over;
        const double t = over + 0.5 * knee;
        return bc.p0 * t * t / (2.0 * knee);
    }

    // a plain sine: beyond k|x| = pi/2 it folds back, as the reference's does (the first
    // milliseconds of a step to 0 dBFS, before the gain reduction catches up, show it)
    double saturate (double x, double mix) const { return x + mix * (std::sin (satK * x) / satK - x); }

    // integer delay, then a first-order Thiran all-pass: y = a x + x[-1] - a y[-1]
    void delayOnly (float* left, float* right, int n)
    {
        float* channels[] = { left, right };
        juce::dsp::AudioBlock<float> block (channels, 2, (size_t) n);
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        bypassDelay.process (ctx);
        for (int ch = 0; ch < 2; ++ch)
        {
            auto* d = channels[ch];
            auto& st = thiranState[(size_t) ch];
            for (int i = 0; i < n; ++i)
            {
                const double x = d[i];
                const double y = thiranA * x + st;
                st = x - thiranA * y;
                d[i] = (float) y;
            }
        }
    }

    double sr = 48000.0;
    int latency = 150;
    double directDelay = 150.0, highPathDelay = 141.0, lowSubtractDelay = 3.0;
    Biquad lowLp, highLp;
    std::vector<double> directTaps, highPathTaps;
    std::array<double, 4> lagrange {};
    std::array<double, 3> attack {}, release {};
    double satK = 1.6;

    static constexpr int amountTableSteps = 512;
    std::vector<model::CharacterAmount> amountTable;
    juce::SmoothedValue<double, juce::ValueSmoothingTypes::Linear> amountSmoothed { 0.5 };

    std::array<Channel, 2> chans; // mid, side
    std::array<double, 3> env {};
    std::array<float, 3> grDb {};
    int64_t pos = 0;

    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> bypassDelay;
    double thiranA = 1.0;
    std::array<double, 2> thiranState {};

    std::array<std::vector<float>, 2> dry; // the bypass path's output
    BypassFade bypassFade;

    // the saturators' input per band and channel (L0 R0 L1 R1 L2 R2), their mix and side gain
    std::array<std::vector<double>, 6> preSat;
    std::array<std::vector<double>, 3> satMix, sideGain;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    juce::AudioBuffer<float> osBuffer;
    int osLatency = 0;
    bool oversampling = false;
    juce::SmoothedValue<double, juce::ValueSmoothingTypes::Linear> switchGain { 1.0 };
};
