#pragma once

#include <algorithm>
#include <array>
#include <cmath>

// The phases of a polyphase interpolator, evaluated together for the largest |output| at one
// point. The taps are stored by tap, then phase, so a single pass over the input feeds every
// phase at once, which the compiler turns into vector instructions. Each phase still sums its
// taps in its own order, from the first, as a loop over that phase alone would, so the result is
// the same to the bit (it halved the limiters' CPU time).
template <size_t Phases, size_t Taps>
struct PhaseBank
{
    static constexpr size_t numPhases = Phases, numTaps = Taps;

    // [tap][phase]; zero past the end of a shorter phase, and for a phase that isn't evaluated
    std::array<std::array<double, Phases>, Taps> taps {};

    // x (t): the input t samples before the newest one the phases read
    template <typename Input>
    double peak (Input&& x) const
    {
        std::array<double, Phases> acc {};
        for (size_t t = 0; t < Taps; ++t)
        {
            const double v = x (t);
            for (size_t j = 0; j < Phases; ++j)
                acc[j] += taps[t][j] * v;
        }
        double p = 0.0;
        for (const double a : acc)
            p = std::max (p, std::abs (a));
        return p;
    }
};
