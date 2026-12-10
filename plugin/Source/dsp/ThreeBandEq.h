#pragma once

#include <juce_dsp/juce_dsp.h>

#include "Glide.h"
#include "ModelConfig.h"

// Low shelf, mid peak, high shelf (RBJ cookbook, JUCE's coefficient formulas), in double
// precision. A gain change glides in dB over 20 ms (Glide.h), and while it glides that band's
// filter is designed anew for every sample: a 12 dB jump then leaves nothing above 5 kHz but
// the steady floor, where a step left a -33 dB click (gkregress checks this). Steady gains keep
// one exact set of coefficients.
class ThreeBandEq
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto& g : gains)
            g.reset (sampleRate, glideSeconds);
        lastDb = { 1e9, 1e9, 1e9 };
        for (size_t b = 0; b < 3; ++b)
            update (b, 0.0);
        reset();
    }

    // Clears the filters; the next gains apply at once, without a glide.
    void reset()
    {
        for (auto& channel : filters)
            for (auto& f : channel)
                f.reset();
        snap = true;
    }

    void process (float* left, float* right, int numSamples, float lowDb, float midDb, float highDb)
    {
        const float targets[] = { lowDb, midDb, highDb };
        for (size_t b = 0; b < 3; ++b)
            if (snap)
                gains[b].setCurrentAndTargetValue (targets[b]);
            else
                gains[b].setTargetValue (targets[b]);
        snap = false;

        for (int i = 0; i < numSamples; ++i)
        {
            if (! (gains[0].isSmoothing() || gains[1].isSmoothing() || gains[2].isSmoothing()))
            {
                for (size_t b = 0; b < 3; ++b)
                    update (b, gains[b].getCurrentValue());
                run (left + i, right + i, numSamples - i);
                return;
            }
            for (size_t b = 0; b < 3; ++b)
                update (b, gains[b].getNextValue());
            run (left + i, right + i, 1);
        }
    }

private:
    static constexpr double glideSeconds = 0.02;

    void run (float* left, float* right, int numSamples)
    {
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

    // band 0: the low shelf, 1: the mid peak, 2: the high shelf
    std::array<double, 6> design (size_t band, double db) const
    {
        using AC = juce::dsp::IIR::ArrayCoefficients<double>;
        const auto& c = model::eq;
        // below Nyquist, whatever the sample rate (at absurdly low rates the designs would blow up)
        auto f = [this] (double hz) { return std::min (hz, 0.45 * sr); };
        const double gain = juce::Decibels::decibelsToGain (db);
        switch (band)
        {
            case 0:  return AC::makeLowShelf (sr, f (c.lowShelfHz), c.lowShelfQ, gain);
            case 1:  return AC::makePeakFilter (sr, f (c.midHz), c.midQ, gain);
            default: return AC::makeHighShelf (sr, f (c.highShelfHz), c.highShelfQ, gain);
        }
    }

    void update (size_t band, double db)
    {
        if (juce::exactlyEqual (db, lastDb[band]))
            return;
        lastDb[band] = db;
        const auto c = design (band, db);
        for (auto& channel : filters)
            channel[band].set (c);
    }

    double sr = 48000.0;
    std::array<Glide, 3> gains;
    bool snap = true;
    std::array<double, 3> lastDb {};
    std::array<std::array<Biquad, 3>, 2> filters;
};
