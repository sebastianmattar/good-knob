#pragma once

#include <juce_dsp/juce_dsp.h>

#include "ModelConfig.h"

// Low shelf, mid peak, high shelf (RBJ cookbook, JUCE's coefficient formulas), in double
// precision. Coefficients are recomputed when a gain changes, once per block.
class ThreeBandEq
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        lastDb = { 1e9, 1e9, 1e9 };
        update (0.0, 0.0, 0.0);
        reset();
    }

    void reset()
    {
        for (auto& channel : filters)
            for (auto& f : channel)
                f.reset();
    }

    void process (float* left, float* right, int numSamples, float lowDb, float midDb, float highDb)
    {
        update (lowDb, midDb, highDb);
        float* channels[] = { left, right };
        for (size_t ch = 0; ch < 2; ++ch)
            for (int i = 0; i < numSamples; ++i)
            {
                double v = channels[ch][i];
                for (auto& f : filters[ch])
                    v = f.process (v);
                channels[ch][i] = (float) v;
            }
    }

private:
    // Transposed direct form II, normalised so a0 = 1.
    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, s1 = 0, s2 = 0;

        void set (const std::array<double, 6>& c)
        {
            b0 = c[0] / c[3]; b1 = c[1] / c[3]; b2 = c[2] / c[3];
            a1 = c[4] / c[3]; a2 = c[5] / c[3];
        }

        void reset() { s1 = s2 = 0; }

        double process (double x)
        {
            const double y = b0 * x + s1;
            s1 = b1 * x - a1 * y + s2;
            s2 = b2 * x - a2 * y;
            return y;
        }
    };

    void update (double lowDb, double midDb, double highDb)
    {
        if (std::array<double, 3> { lowDb, midDb, highDb } == lastDb)
            return;
        lastDb = { lowDb, midDb, highDb };

        using AC = juce::dsp::IIR::ArrayCoefficients<double>;
        const auto& c = model::eq;
        // below Nyquist, whatever the sample rate (at absurdly low rates the designs would blow up)
        auto f = [this] (double hz) { return std::min (hz, 0.45 * sr); };
        const auto low = AC::makeLowShelf (sr, f (c.lowShelfHz), c.lowShelfQ, juce::Decibels::decibelsToGain (lowDb));
        const auto mid = AC::makePeakFilter (sr, f (c.midHz), c.midQ, juce::Decibels::decibelsToGain (midDb));
        const auto high = AC::makeHighShelf (sr, f (c.highShelfHz), c.highShelfQ, juce::Decibels::decibelsToGain (highDb));
        for (auto& channel : filters)
        {
            channel[0].set (low);
            channel[1].set (mid);
            channel[2].set (high);
        }
    }

    double sr = 48000.0;
    std::array<double, 3> lastDb {};
    std::array<std::array<Biquad, 3>, 2> filters;
};
