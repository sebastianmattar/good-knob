#pragma once

#include <algorithm>
#include <array>
#include <cmath>

// ITU-R BS.1770-4 measurement pieces: K-weighted short-term loudness (3 s, in LUFS), gated
// integrated loudness, and the true-peak meter's 4x interpolator. Used for the In and Out
// boards' readouts, Match Loudness, and (the interpolator) the Clean limiter.
namespace bs1770
{
// Annex 2: the true-peak meter's 4x interpolator, 4 phases of 12 taps
inline constexpr std::array<std::array<double, 12>, 4> truePeakPhases { {
    { 0.0017089843750, 0.0109863281250, -0.0196533203125, 0.0332031250000, -0.0594482421875, 0.1373291015625,
      0.9721679687500, -0.1022949218750, 0.0476074218750, -0.0266113281250, 0.0148925781250, -0.0083007812500 },
    { -0.0291748046875, 0.0292968750000, -0.0517578125000, 0.0891113281250, -0.1665039062500, 0.4650878906250,
      0.7797851562500, -0.2003173828125, 0.1015625000000, -0.0582275390625, 0.0330810546875, -0.0189208984375 },
    { -0.0189208984375, 0.0330810546875, -0.0582275390625, 0.1015625000000, -0.2003173828125, 0.7797851562500,
      0.4650878906250, -0.1665039062500, 0.0891113281250, -0.0517578125000, 0.0292968750000, -0.0291748046875 },
    { -0.0083007812500, 0.0148925781250, -0.0266113281250, 0.0476074218750, -0.1022949218750, 0.9721679687500,
      0.1373291015625, -0.0594482421875, 0.0332031250000, -0.0196533203125, 0.0109863281250, 0.0017089843750 } } };

// The largest true peak (linear) of a stereo stream, by the meter's own 4x interpolation.
class TruePeakMeter
{
public:
    void reset() { for (auto& h : history) h.fill (0.0); pos = 0; }

    // returns the largest |value| among the four interpolated points of this sample, both channels
    double push (double left, double right)
    {
        const double in[2] = { left, right };
        double peak = 0.0;
        for (size_t ch = 0; ch < 2; ++ch)
        {
            history[ch][pos] = in[ch];
            for (const auto& phase : truePeakPhases)
            {
                double acc = 0.0;
                for (size_t t = 0; t < phase.size(); ++t)
                    acc += phase[t] * history[ch][(pos + 16 - t) & 15];
                peak = std::max (peak, std::abs (acc));
            }
        }
        pos = (pos + 1) & 15;
        return peak;
    }

private:
    std::array<std::array<double, 16>, 2> history {};
    size_t pos = 0;
};

// Short-term loudness (the mean square of the K-weighted signal over the last 3 s, updated
// every 100 ms), stereo with channel weights 1.
class ShortTermLoudness
{
public:
    void prepare (double sampleRate)
    {
        // K-weighting: a high shelf and a high-pass, designed for any rate (these give the
        // standard's published coefficients at 48 kHz)
        const double pi = 3.14159265358979323846;
        {
            const double f0 = 1681.974450955533, g = 3.999843853973347, q = 0.7071752369554196;
            const double k = std::tan (pi * f0 / sampleRate), vh = std::pow (10.0, g / 20.0), vb = std::pow (vh, 0.4996667741545416);
            const double a0 = 1.0 + k / q + k * k;
            shelf = { (vh + vb * k / q + k * k) / a0, 2.0 * (k * k - vh) / a0, (vh - vb * k / q + k * k) / a0,
                      2.0 * (k * k - 1.0) / a0, (1.0 - k / q + k * k) / a0 };
        }
        {
            const double f0 = 38.13547087602444, q = 0.5003270373238773;
            const double k = std::tan (pi * f0 / sampleRate), a0 = 1.0 + k / q + k * k;
            highPass = { 1.0, -2.0, 1.0, 2.0 * (k * k - 1.0) / a0, (1.0 - k / q + k * k) / a0 };
        }
        blockLength = std::max (1, (int) std::lround (sampleRate * 0.1));
        reset();
    }

    void reset()
    {
        for (auto& s : state) s = {};
        blocks.fill (0.0);
        filled = 0; next = 0; acc = 0.0; count = 0;
        updated = false;
    }

    void push (double left, double right)
    {
        const double in[2] = { left, right };
        for (size_t ch = 0; ch < 2; ++ch)
        {
            const double y = highPass.process (state[ch][1], shelf.process (state[ch][0], in[ch]));
            acc += y * y;
        }
        if (++count == blockLength)
        {
            blocks[next] = acc / blockLength;
            next = (next + 1) % blocks.size();
            filled = std::min (filled + 1, blocks.size());
            acc = 0.0; count = 0;
            updated = true;
        }
    }

    // true once after every new 100 ms block
    bool takeUpdate() { const bool u = updated; updated = false; return u; }

    // the mean square of the last 400 ms (the gating block of integrated loudness), or -1 until
    // 400 ms have been measured
    double momentaryMeanSquare() const
    {
        if (filled < 4) return -1.0;
        double sum = 0.0;
        for (size_t i = 1; i <= 4; ++i) sum += blocks[(next + blocks.size() - i) % blocks.size()];
        return sum / 4.0;
    }

    // LUFS over the last 3 s (or what has been measured so far); -inf when silent
    double lufs() const
    {
        if (filled == 0) return -HUGE_VAL;
        double sum = 0.0;
        for (size_t i = 0; i < filled; ++i) sum += blocks[i];
        const double ms = sum / (double) filled;
        return ms > 0.0 ? -0.691 + 10.0 * std::log10 (ms) : -HUGE_VAL;
    }

private:
    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        struct State { double s1 = 0, s2 = 0; };
        double process (State& st, double x) const
        {
            const double y = b0 * x + st.s1;
            st.s1 = b1 * x - a1 * y + st.s2;
            st.s2 = b2 * x - a2 * y;
            return y;
        }
    };
    Biquad shelf, highPass;
    std::array<std::array<Biquad::State, 2>, 2> state {};   // [channel][stage]
    std::array<double, 30> blocks {};                      // 30 x 100 ms = 3 s
    size_t filled = 0, next = 0;
    double acc = 0.0;
    int blockLength = 4800, count = 0;
    bool updated = false;
};
// Integrated loudness, gated as BS.1770-4 says: 400 ms blocks every 100 ms (from
// ShortTermLoudness::momentaryMeanSquare), an absolute gate at -70 LUFS and a relative gate
// 10 LU below the mean of the blocks above it. Blocks are kept in 0.1 LU bins with their
// energy summed exactly, so memory stays fixed however long it runs; gating by bin moves the
// result by far less than 0.1 LU.
class IntegratedLoudness
{
public:
    void reset() { counts.fill (0); energy.fill (0.0); }

    void add (double meanSquare)
    {
        if (meanSquare <= 0.0) return;
        const double l = loudness (meanSquare);
        if (l <= -70.0) return;
        const auto bin = (size_t) std::clamp ((int) std::floor ((l + 70.0) * 10.0), 0, (int) numBins - 1);
        ++counts[bin];
        energy[bin] += meanSquare;
    }

    // LUFS; -inf until a block passes the absolute gate
    double lufs() const
    {
        double e = 0.0, n = 0.0;
        for (size_t i = 0; i < numBins; ++i) { e += energy[i]; n += (double) counts[i]; }
        if (n <= 0.0) return -HUGE_VAL;   // a sum of counts: never below 0
        const double gate = loudness (e / n) - 10.0;
        e = n = 0.0;
        for (size_t i = 0; i < numBins; ++i)
            if (counts[i] > 0 && loudness (energy[i] / (double) counts[i]) > gate) { e += energy[i]; n += (double) counts[i]; }
        return n > 0.0 ? loudness (e / n) : -HUGE_VAL;
    }

private:
    static double loudness (double meanSquare) { return -0.691 + 10.0 * std::log10 (meanSquare); }
    static constexpr size_t numBins = 800;   // -70 to +10 LUFS; louder blocks share the top bin
    std::array<unsigned long long, numBins> counts {};
    std::array<double, numBins> energy {};
};
} // namespace bs1770
