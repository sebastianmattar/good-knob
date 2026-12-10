#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

// A value that glides to each new target in a fixed time along a quintic curve. Its value,
// slope and curvature stay continuous, also when a new target arrives mid-glide (automation),
// so a gain change or a crossfade has no corner to click on. From a standstill, a 20 ms glide
// leaves a gain change about 80 dB lower above 5 kHz than a straight 20 ms ramp does. Settled,
// the value is exactly the target.
//
// Turned around mid-glide, it carries on briefly before it turns, so it can pass its target or
// leave the range it glides in (a crossfade toggled at random reached 6 % beyond 0 or 1). The
// optional bounds clamp it.
class Glide
{
public:
    explicit Glide (double initial = 0.0,
                    double lowest = -std::numeric_limits<double>::infinity(),
                    double highest = std::numeric_limits<double>::infinity())
        : lo (lowest), hi (highest)
    {
        setCurrentAndTargetValue (initial);
    }

    // The glide time; the value settles at its target.
    void reset (double sampleRate, double seconds)
    {
        length = std::max (1, (int) std::floor (sampleRate * seconds));
        setCurrentAndTargetValue (target);
    }

    // Jump without gliding.
    void setCurrentAndTargetValue (double v)
    {
        target = value = v;
        c = { v, 0.0, 0.0, 0.0, 0.0, 0.0 };
        pos = length;
    }

    void setTargetValue (double v)
    {
        if (juce::exactlyEqual (v, target))
            return;
        // the slope and curvature now (per glide length), which the new curve starts with
        const double u = (double) pos / length;
        const double s = isSmoothing() ? slope (u) : 0.0, k = isSmoothing() ? curvature (u) : 0.0;
        // p(u) = value + s u + k/2 u^2 + c3 u^3 + c4 u^4 + c5 u^5, with p(1) = v, p'(1) = p''(1) = 0
        const double e1 = v - value - s - 0.5 * k, e2 = -s - k, e3 = -k;
        c = { value, s, 0.5 * k,
              10.0 * e1 - 4.0 * e2 + 0.5 * e3,
              -15.0 * e1 + 7.0 * e2 - e3,
              6.0 * e1 - 3.0 * e2 + 0.5 * e3 };
        target = v;
        pos = 0;
    }

    bool isSmoothing() const { return pos < length; }
    double getCurrentValue() const { return value; }
    double getTargetValue() const { return target; }

    double getNextValue()
    {
        skip (1);
        return value;
    }

    void skip (int n)
    {
        if (! isSmoothing())
            return;
        pos = std::min (pos + n, length);
        value = pos == length ? target : std::clamp (at ((double) pos / length), lo, hi);
    }

private:
    double at (double u) const { return c[0] + u * (c[1] + u * (c[2] + u * (c[3] + u * (c[4] + u * c[5])))); }
    double slope (double u) const { return c[1] + u * (2 * c[2] + u * (3 * c[3] + u * (4 * c[4] + u * 5 * c[5]))); }
    double curvature (double u) const { return 2 * c[2] + u * (6 * c[3] + u * (12 * c[4] + u * 20 * c[5])); }

    std::array<double, 6> c {};
    double value = 0.0, target = 0.0, lo, hi;
    int pos = 1, length = 1;
};

// A gain set in dB that glides in dB. Settled, it is exactly juce::Decibels::decibelsToGain of
// the target in T, as a JUCE SmoothedValue set to that gain would be.
template <typename T>
class GainGlide
{
public:
    void reset (double sampleRate, double seconds) { db.reset (sampleRate, seconds); }

    void setCurrentAndTargetValue (T dB)
    {
        db.setCurrentAndTargetValue (dB);
        settled = juce::Decibels::decibelsToGain (dB);
    }

    void setTargetValue (T dB)
    {
        db.setTargetValue (dB);
        settled = juce::Decibels::decibelsToGain (dB);
    }

    bool isSmoothing() const { return db.isSmoothing(); }

    T getNextValue()
    {
        if (! db.isSmoothing())
            return settled;
        db.skip (1);
        return db.isSmoothing() ? (T) std::exp (db.getCurrentValue() * (std::log (10.0) / 20.0)) : settled;
    }

private:
    Glide db;
    T settled = 1;
};
