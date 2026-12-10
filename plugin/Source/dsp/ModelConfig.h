#pragma once

#include <algorithm>
#include <cmath>

// Model constants, fitted to DAW renders of the reference by measure/fit.py (48 kHz renders).
// "fitted" = nulls of -100 dB or deeper on the test signals; "placeholder" = not fitted yet.
// Values given in samples were measured at 48 kHz only; how the reference scales them at
// other sample rates is unverified (render the reel at 44.1/96 kHz to check).
namespace model
{
// fitted (fit.py eq): RBJ cookbook shelf/peak (JUCE's formulas), ±6 dB at full knob.
// Nulls -130 dB on renders 06-11. The high shelf really is ~0.47 Hz below 10 kHz.
struct EqConfig
{
    double lowShelfHz = 180.0, lowShelfQ = 0.7;
    double midHz = 637.0, midQ = 0.5;
    double highShelfHz = 9999.5347, highShelfQ = 0.7;
};

// Character (fit.py xover, then fit.py character). Linear part fitted to the low-level sweeps
// at 0/100/200 % (-61 dB rms against all three); dynamics and saturation fitted to the steady
// tones, 1 kHz level steps, stereo noise and pump tones of renders 04 (100 %) and 13 (200 %)
// together: -57 to -68 dB per test at both amounts (measure/results/fit/character.json).
// Above 0 dBFS into the chain the sine folds over; there (render 16, Input +12) tones null only
// -24 to -38 dB at +12 dBFS, yet their harmonics match within about 1 dB.
//
// Per band, a detector on the band's mid signal gives a level L (dB; for the mean-square
// detector the level of a sine with that mean square). The full-strength curve gives a gain
// reduction GR(L) in dB. The amount blends toward it in the linear domain:
//   gain = makeup * (1 - blend * (1 - 10^(-GR/20)))
// so blend 0 is no compression and blend 1 the full curve (= 200 %). This law holds at every
// level of the static tests (mid: blend 0.7073 at 100 % from -33 to 0 dBFS, within 0.0004).
struct CharacterBandConfig
{
    bool meanSquare;      // detector on m^2 (else |m|), one-pole attack/release, linear domain
    double attackMs;      // 0 = instant
    double releaseMs;
    bool quadratic;       // GR = p0 * (L - p1)^2 above p1 (a soft knee whose top is out of range)
    double p0, p1, p2;    // else a soft knee: slope p0 (= 1 - 1/ratio), threshold p1, width p2
};

struct CharacterConfig
{
    // subtractive crossover: low = LR4(lowHz); mid = LR4(highHz) delayed highPathDelay minus
    // LR4(lowHz) delayed lowSubtractDelay; high = input delayed directDelay minus that LR4(highHz).
    double lowHz = 163.3196, lowQ = 0.7034;
    double highHz = 2521.2879, highQ = 0.70710678118654752;
    double lowSubtractDelayAt48k = 3.1178;
    double highPathDelayAt48k = 141.5749;
    double directDelayAt48k = 150.2926;
    int delayFirTaps = 33;       // Kaiser-windowed sinc for the fractional delays
    double delayFirBeta = 5.75;
    int latencySamplesAt48k = 150; // the reference reports 179 = 150 + the limiter's 29

    CharacterBandConfig bands[3] = {
        { false, 0.6163, 3024.3, true, 0.0042068, -27.159, 0.0 },   // low (release: from the noise test)
        { true, 302.48, 89.369, true, 0.0063728, -42.035, 0.0 },    // mid (mean square: slower attack than release)
        { false, 0.83384, 117.96, false, 0.69050, -12.991, 0.0831 }, // high (hard knee, ratio 3.23)
    };

    // saturator per band on L and R, after the gain, at the base rate (the reference aliases):
    // y = sin(k x) / k, also beyond k|x| = pi/2, where it folds back (holding it at 1/k there
    // nulls 7-16 dB worse right after a step to 0 dBFS). The same k at 100 and 200 %; steady
    // tones up to 0 dBFS null -61 to -64 dB with it, -55 dB with a cubic.
    double saturatorK = 1.59859;

    // fitted (fit.py delay): with Character bypassed the reference delays the signal by its
    // latency plus a first-order Thiran all-pass of this fractional delay (null -134 dB).
    double bypassFractionalDelay = 0.279098;
};

// What the amount knob sets, per band (low, mid, high), measured at 0, 25, ... 200 % (fit.py
// character-amounts, from the Character reel; each amount nulls -60 to -63 dB on its tones,
// level steps and noise). Between nodes: a monotone cubic (makeup and side width as linear
// amplitude). Below 100 % the saturation fades in per band; above, the blend alone rises to 1.
struct CharacterAmountNode
{
    double amount;         // the Character parameter, 0..1 (= 0..200 %)
    double makeupDb[3];    // low-level gain of the band's mid signal
    double blend[3];       // weight of the full-strength gain curve
    double sideWidthDb[3]; // gain of the band's side signal, applied after the saturator
    double saturation[3];  // y = x + saturation * (sin(k x) / k - x)
};

inline constexpr CharacterAmountNode characterNodes[] = {
    { 0.000, { 0.0000, 0.0000, 0.0000 }, { 0.00000, 0.00000, 0.00000 }, { 0.0000, 0.0000, 0.0000 }, { 0.00000, 0.00000, 0.00000 } }, // 0 %
    { 0.125, { 0.7545, 1.1029, 0.3910 }, { 0.18990, 0.24707, 0.21065 }, { 0.0000, 0.0000, 0.8607 }, { 0.30873, 0.21803, 0.15541 } }, // 25 %
    { 0.250, { 1.4745, 2.0489, 0.6866 }, { 0.35768, 0.43652, 0.38629 }, { 0.0000, 0.0000, 1.6438 }, { 0.57457, 0.45548, 0.35958 } }, // 50 %
    { 0.375, { 2.1623, 2.8718, 0.8958 }, { 0.50687, 0.58617, 0.53518 }, { 0.0000, 0.0000, 2.3621 }, { 0.80318, 0.71513, 0.63127 } }, // 75 %
    { 0.500, { 2.8210, 3.5956, 1.0245 }, { 0.63963, 0.70734, 0.66263 }, { 0.0000, 0.0000, 3.0255 }, { 1.00000, 1.00000, 1.00000 } }, // 100 %
    { 0.625, { 3.1598, 4.3049, 1.5622 }, { 0.73897, 0.79773, 0.76208 }, { 0.0000, 0.0000, 3.4006 }, { 1.00000, 1.00000, 1.00000 } }, // 125 %
    { 0.750, { 3.4858, 4.9607, 2.0685 }, { 0.83102, 0.87497, 0.85027 }, { 0.0000, 0.3193, 3.5941 }, { 1.00000, 1.00000, 1.00000 } }, // 150 %
    { 0.875, { 3.8001, 5.5703, 2.5469 }, { 0.91652, 0.94173, 0.92902 }, { 0.0000, 0.7787, 3.7010 }, { 1.00000, 1.00000, 1.00000 } }, // 175 %
    { 1.000, { 4.1033, 6.1400, 3.0003 }, { 1.00000, 1.00000, 1.00000 }, { 0.0000, 1.2150, 3.8067 }, { 1.00000, 1.00000, 1.00000 } }, // 200 %
};

struct CharacterAmount
{
    double makeup[3], blend[3], sideWidth[3], saturation[3]; // gains linear
};

// Monotone cubic (Fritsch-Carlson, as scipy's PchipInterpolator) through the nodes' values
// get(i) at characterNodes[i].amount.
template <typename Get>
inline double interpolateCharacterNodes (double x, Get get)
{
    constexpr int n = (int) (sizeof (characterNodes) / sizeof (characterNodes[0]));
    auto at = [] (int i) { return characterNodes[i].amount; };
    auto slope = [&] (int i) { return (get (i + 1) - get (i)) / (at (i + 1) - at (i)); };
    auto tangent = [&] (int i)
    {
        if (i == 0)
            return slope (0);
        if (i == n - 1)
            return slope (n - 2);
        const double d0 = slope (i - 1), d1 = slope (i);
        if (d0 * d1 <= 0.0)
            return 0.0;
        const double h0 = at (i) - at (i - 1), h1 = at (i + 1) - at (i);
        const double w1 = 2.0 * h1 + h0, w2 = h1 + 2.0 * h0;
        return (w1 + w2) / (w1 / d0 + w2 / d1);
    };
    int i = 0;
    while (i < n - 2 && x > at (i + 1))
        ++i;
    const double h = at (i + 1) - at (i), t = (x - at (i)) / h;
    const double t2 = t * t, t3 = t2 * t;
    return (2 * t3 - 3 * t2 + 1) * get (i) + (t3 - 2 * t2 + t) * h * tangent (i)
         + (-2 * t3 + 3 * t2) * get (i + 1) + (t3 - t2) * h * tangent (i + 1);
}

// amount: the Character parameter 0..1 (= 0..200 %)
inline CharacterAmount characterAmount (double amount)
{
    const double x = std::clamp (amount, 0.0, 1.0);
    auto lin = [] (double db) { return std::pow (10.0, db / 20.0); };
    CharacterAmount r {};
    for (int k = 0; k < 3; ++k)
    {
        r.makeup[k] = interpolateCharacterNodes (x, [&] (int i) { return lin (characterNodes[i].makeupDb[k]); });
        r.blend[k] = interpolateCharacterNodes (x, [&] (int i) { return characterNodes[i].blend[k]; });
        r.sideWidth[k] = interpolateCharacterNodes (x, [&] (int i) { return lin (characterNodes[i].sideWidthDb[k]); });
        r.saturation[k] = interpolateCharacterNodes (x, [&] (int i) { return characterNodes[i].saturation[k]; });
    }
    return r;
}

// fitted (fit.py limiter): stereo-linked true-peak limiter. Envelope e >= 1 (inverse gain):
//   need  = max(1, true peak / ceiling), true peak = max |x| over [n, n+1) at 16x;
//   plan  = straight line (in e) from the last value to the next peak of `need` ahead
//           (21 samples of look-ahead), then a line to the newest look-ahead sample, then idle;
//   slow  = one-pole on `need` (attack while need > slow, release toward need otherwise);
//   e     = max(need, slow, plan); out = in / e * trim.
// Nulls -100 dB on level steps and 1-5 kHz tones, about -70 dB at 100 Hz, -52 dB on noise.
struct LimiterConfig
{
    double ceilingDb = -0.001;
    double outputTrimDb = -0.1;
    int attackSamplesAt48k = 21;     // plan reaches a peak in this many samples
    int releaseSamplesAt48k = 22;    // plan heads for the sample this far ahead after a peak
    double slowAttackMs = 24.498;    // per-sample coefficient 8.500e-4 at 48 kHz
    double slowReleaseMs = 377.856;
    int truePeakOversampling = 16;
    int truePeakTapsPerPhase = 16;
    double truePeakKaiserBeta = 8.0;
};

// The Clean limiter mode (CleanLimiter.h): our own design for mastering, not a fit. Chosen
// with the Python prototype and benchmark (steady bass THD, bass-on-mids sidebands, recovery
// after one hit, transient splatter, BS.1770-4 true peak).
struct CleanLimiterConfig
{
    double ceilingDb = -0.1;      // true peak, dBTP
    double lookaheadMs = 1.0;     // length of the S-shaped attack ramp
    double holdMs = 20.0;         // half a 25 Hz cycle: steady bass keeps a steady gain
    double sustainMs = 50.0;      // limiting must last this long to charge the slow stage
    double fastReleaseMs = 15.0;
    double slowAttackMs = 100.0;
    double slowReleaseMs = 250.0;
    int truePeakOversampling = 8;
    int truePeakTapsPerPhase = 32;
    double truePeakKaiserBeta = 8.0;
    bool slowStage = true;
};

// Ours: the true-peak ceiling after the Fitted mode, which on its own lets true peaks pass by
// up to +1.9 dBTP. Clean's estimator and S-shaped ramp with a short hold and release and no
// slow stage, so it only acts around the overs; its look-ahead is the room Fitted leaves before
// Clean's latency (19 samples at 48 kHz), so it adds none. Chosen with gkbench's FITTED CEILING
// section: of holds 0-20 ms and releases 2-15 ms, all hold -0.1 dBTP; shorter ones change
// Fitted's sound least (the difference is -32 to -39 dB on the loud mix at drive 5).
struct FittedCeilingConfig
{
    double holdMs = 2.0;
    double fastReleaseMs = 5.0;
};

inline constexpr EqConfig eq {};
inline constexpr CharacterConfig character {};
inline constexpr LimiterConfig limiter {};
inline constexpr CleanLimiterConfig cleanLimiter {};
inline constexpr FittedCeilingConfig fittedCeiling {};
} // namespace model
