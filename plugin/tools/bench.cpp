// Audio-quality bench for Good Knob: standard measurements of the whole processor, with no
// reference plugin involved. Prints a report; `--quick` runs a smaller set.
//   true peaks      the highest BS.1770-4 true peak out, per limiter mode, drive and signal
//   aliasing        high tones into Character: the strongest non-harmonic component in 20 Hz–20 kHz
//   distortion      bass THD through the limiter, bass-on-treble intermodulation, chain THD
//   clicks          every control jumped while two low tones play: what shows above 5 kHz
//   sample rates    response, compression and timing at 44.1, 96 and 192 kHz against 48 kHz
//   silence, CPU    the tail after the music stops, and the time per second of audio
// Usage: gkbench [--quick]   (GKBENCH_WHERE=1 also prints, to stderr, where each strongest alias is)
#include "PluginProcessor.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <functional>
#include <iostream>

namespace
{
constexpr double pi = juce::MathConstants<double>::pi;
constexpr int blockSize = 512;
using Params = std::vector<std::pair<const char*, float>>;   // plain (denormalised) values

double db (double x) { return 20.0 * std::log10 (std::max (x, 1e-15)); }
double dbPower (double p) { return 10.0 * std::log10 (std::max (p, 1e-30)); }

void set (GoodKnobProcessor& p, const char* id, float v)
{
    auto* q = p.apvts.getParameter (id);
    q->setValueNotifyingHost (q->convertTo0to1 (v));
}

std::unique_ptr<GoodKnobProcessor> make (double sr, const Params& params)
{
    auto p = std::make_unique<GoodKnobProcessor>();
    for (auto [id, v] : params) set (*p, id, v);
    p->prepareToPlay (sr, blockSize);
    return p;
}

// Runs the buffer through in blocks; `between` is called before each block with its start.
void run (GoodKnobProcessor& p, juce::AudioBuffer<float>& b, const std::function<void (int)>& between = {})
{
    juce::MidiBuffer midi;
    for (int start = 0; start < b.getNumSamples(); start += blockSize)
    {
        if (between) between (start);
        juce::AudioBuffer<float> block (b.getArrayOfWritePointers(), 2, start, std::min (blockSize, b.getNumSamples() - start));
        p.processBlock (block, midi);
    }
}

struct Rng
{
    uint32_t s = 12345u;
    double uniform() { s = s * 1664525u + 1013904223u; return (double) s / 4294967296.0 * 2.0 - 1.0; }
    double gauss() { double a = 0; for (int i = 0; i < 6; ++i) a += uniform(); return a / std::sqrt (2.0); }   // ~unit variance
};

void scaleToRms (juce::AudioBuffer<float>& b, double rmsDb)
{
    double e = 0;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < b.getNumSamples(); ++i) e += (double) b.getSample (ch, i) * b.getSample (ch, i);
    const double g = std::pow (10.0, rmsDb / 20.0) / std::sqrt (e / (2.0 * b.getNumSamples()));
    b.applyGain ((float) g);
}

juce::AudioBuffer<float> whiteNoise (double sr, double seconds, double rmsDb)
{
    juce::AudioBuffer<float> b (2, (int) (sr * seconds));
    Rng r;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (ch, i, (float) r.gauss());
    scaleToRms (b, rmsDb);
    return b;
}

juce::AudioBuffer<float> pinkNoise (double sr, double seconds, double rmsDb)
{
    juce::AudioBuffer<float> b (2, (int) (sr * seconds));
    Rng r;
    for (int ch = 0; ch < 2; ++ch)
    {
        double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;   // Paul Kellet's filter
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double w = r.gauss();
            b0 = 0.99886 * b0 + w * 0.0555179; b1 = 0.99332 * b1 + w * 0.0750759; b2 = 0.96900 * b2 + w * 0.1538520;
            b3 = 0.86650 * b3 + w * 0.3104856; b4 = 0.55000 * b4 + w * 0.5329522; b5 = -0.7616 * b5 - w * 0.0168980;
            b.setSample (ch, i, (float) (b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362));
            b6 = w * 0.115926;
        }
    }
    scaleToRms (b, rmsDb);
    return b;
}

// A loud, mastered-sounding loop: kick, snare, hats, a bass line and a chord pad.
juce::AudioBuffer<float> mix (double sr, double seconds, double rmsDb)
{
    juce::AudioBuffer<float> b (2, (int) (sr * seconds));
    Rng r;
    const double beat = 0.5;
    double bassPhase = 0, kickPhase = 0;
    double hpState[2] = {}, lpBass = 0;
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = i / sr, inBeat = std::fmod (t, beat), inBar = std::fmod (t, 4 * beat);
        const double kf = 45.0 + 90.0 * std::exp (-inBeat / 0.03);
        kickPhase += 2 * pi * kf / sr;
        const double kick = 0.9 * std::sin (kickPhase) * std::exp (-inBeat / 0.25);
        const double sn = std::fmod (t + beat, 2 * beat) < beat ? 0.0 : 1.0;   // on 2 and 4
        const double snare = sn * std::exp (-inBeat / 0.08) * (0.5 * r.uniform() + 0.3 * std::sin (2 * pi * 190 * inBeat));
        const double hatT = std::fmod (t, beat / 2);
        const double noiseL = r.uniform(), noiseR = r.uniform();
        hpState[0] = 0.6 * hpState[0] + noiseL; hpState[1] = 0.6 * hpState[1] + noiseR;
        const double hatL = 0.15 * std::exp (-hatT / 0.02) * (noiseL - 0.6 * hpState[0]);
        const double hatR = 0.15 * std::exp (-hatT / 0.02) * (noiseR - 0.6 * hpState[1]);
        const double bf = inBar < 2 * beat ? 55.0 : 73.4;
        bassPhase += bf / sr;
        const double saw = 2.0 * (bassPhase - std::floor (bassPhase)) - 1.0;
        lpBass += 0.05 * (saw - lpBass);
        const double bass = 0.5 * lpBass;
        double pad = 0;
        for (double f : { 220.0, 277.2, 329.6, 440.0 }) pad += 0.06 * std::sin (2 * pi * f * t + f);
        const double common = kick + snare + bass;
        b.setSample (0, i, (float) (common + hatL + pad));
        b.setSample (1, i, (float) (common + hatR + 0.9 * pad));
    }
    scaleToRms (b, rmsDb);
    return b;
}

juce::AudioBuffer<float> tones (double sr, double seconds, std::initializer_list<std::pair<double, double>> freqAmp)
{
    juce::AudioBuffer<float> b (2, (int) (sr * seconds));
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        double v = 0;
        for (auto [f, a] : freqAmp) v += a * std::sin (2 * pi * f * i / sr);
        b.setSample (0, i, (float) v);
        b.setSample (1, i, (float) v);
    }
    return b;
}

// Amplitude of frequency f in x[from, from + n), n a whole number of its periods if possible.
double amplitude (const float* x, int from, int n, double f, double sr)
{
    std::complex<double> acc;
    for (int i = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2 * pi * (i + 0.5) / n);   // Hann
        acc += (double) x[from + i] * w * std::polar (1.0, -2 * pi * f * (from + i) / sr);
    }
    return 2.0 * std::abs (acc) / (0.5 * n);
}

double maxTruePeak (const juce::AudioBuffer<float>& b, int from)
{
    bs1770::TruePeakMeter m;
    double peak = 0;
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double v = m.push (b.getSample (0, i), b.getSample (1, i));
        if (i >= from) peak = std::max (peak, v);
    }
    return peak;
}

// ---------------------------------------------------------------------------------------------
void truePeaks (bool quick)
{
    std::cout << "\nTRUE PEAKS  the highest BS.1770-4 true peak out (dBTP), 48 kHz, Output Gain 0 dB\n";
    std::cout << "  signal              mode    drive 0   drive 5  drive 12\n";
    const double sr = 48000.0, seconds = quick ? 4.0 : 8.0;
    struct Sig { const char* name; juce::AudioBuffer<float> b; };
    std::vector<Sig> sigs;
    sigs.push_back ({ "white noise -10 dB", whiteNoise (sr, seconds, -10.0) });
    sigs.push_back ({ "pink noise -10 dB", pinkNoise (sr, seconds, -10.0) });
    sigs.push_back ({ "mix -12 dB RMS", mix (sr, seconds, -12.0) });
    for (auto& s : sigs)
        for (int mode = 0; mode < 2; ++mode)
        {
            std::printf ("  %-19s %-6s", s.name, mode == 0 ? "Fitted" : "Clean");
            for (float drive : { 0.0f, 5.0f, 12.0f })
            {
                auto p = make (sr, { { params::limiterMode, (float) mode }, { params::limiterDrive, drive } });
                auto b = s.b;
                run (*p, b);
                std::printf ("  %+7.2f", db (maxTruePeak (b, (int) (0.5 * sr))));
            }
            std::printf ("\n");
        }
}

// Magnitude spectrum of the mid signal over 65536 samples from `from`, Blackman–Harris window
// (sidelobes below -92 dB, main lobe +/- 4 bins).
std::vector<float> spectrum (const juce::AudioBuffer<float>& b, int from)
{
    constexpr int order = 16, n = 1 << order;
    juce::dsp::FFT fft (order);
    std::vector<float> data ((size_t) (2 * n), 0.0f);
    for (int i = 0; i < n; ++i)
    {
        const double x = (double) i / n;
        const double w = 0.35875 - 0.48829 * std::cos (2 * pi * x) + 0.14128 * std::cos (4 * pi * x) - 0.01168 * std::cos (6 * pi * x);
        data[(size_t) i] = (float) (0.5 * (b.getSample (0, from + i) + b.getSample (1, from + i)) * w);
    }
    fft.performFrequencyOnlyForwardTransform (data.data(), true);
    data.resize ((size_t) n / 2);
    return data;
}

// The Fitted mode's ceiling on its own: Fitted's output with and without it. Reports the true
// peak without and with, how much the ceiling changes the sound (the difference against the
// output, dB) and its largest gain reduction. GKBENCH_CEILING="hold,release;..." (ms) tries
// other settings than the configured one.
void fittedCeiling (bool quick)
{
    std::cout << "\nFITTED CEILING  Fitted's output without -> with its ceiling, 48 kHz\n";
    std::cout << "  setting          signal              drive   dBTP without   with   change dB   max GR\n";
    const double sr = 48000.0, seconds = quick ? 4.0 : 8.0;
    std::vector<std::pair<double, double>> settings { { model::fittedCeiling.holdMs, model::fittedCeiling.fastReleaseMs } };
    if (const auto env = juce::SystemStats::getEnvironmentVariable ("GKBENCH_CEILING", {}); env.isNotEmpty())
    {
        settings.clear();
        for (auto& item : juce::StringArray::fromTokens (env, ";", ""))
            settings.push_back ({ item.upToFirstOccurrenceOf (",", false, false).getDoubleValue(),
                                  item.fromFirstOccurrenceOf (",", false, false).getDoubleValue() });
    }
    struct Sig { const char* name; juce::AudioBuffer<float> b; };
    std::vector<Sig> sigs;
    sigs.push_back ({ "white noise -10 dB", whiteNoise (sr, seconds, -10.0) });
    sigs.push_back ({ "mix -12 dB RMS", mix (sr, seconds, -12.0) });
    sigs.push_back ({ "40 Hz at -0.1 dBFS", tones (sr, seconds, { { 40.0, std::pow (10.0, -0.1 / 20) } }) });
    for (auto [hold, release] : settings)
        for (auto& s : sigs)
            for (float drive : { 0.0f, 5.0f, 12.0f })
            {
                FittedLimiter fitted;
                CleanLimiter clean, ceiling;
                fitted.prepare (sr);
                clean.prepare (sr);
                auto c = model::cleanLimiter;
                c.holdMs = hold;
                c.fastReleaseMs = release;
                c.slowStage = false;
                ceiling.prepare (sr, c, clean.getLatency() - fitted.getLatency() - c.truePeakTapsPerPhase / 2);
                ceiling.setDrive (0.0f);
                fitted.setDrive (drive);
                auto a = s.b;
                for (int start = 0; start < a.getNumSamples(); start += blockSize)
                    fitted.process (a.getWritePointer (0, start), a.getWritePointer (1, start), std::min (blockSize, a.getNumSamples() - start), drive, false);
                auto b = a;
                double maxGr = 0;
                for (int start = 0; start < b.getNumSamples(); start += blockSize)
                {
                    ceiling.process (b.getWritePointer (0, start), b.getWritePointer (1, start), std::min (blockSize, b.getNumSamples() - start), 0.0f, false);
                    if (start > sr / 2) maxGr = std::max (maxGr, (double) ceiling.gainReductionDb());
                }
                const int lat = ceiling.getLatency(), from = (int) (sr / 2);
                double diff = 0, energy = 0;
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = from; i < a.getNumSamples() - lat; ++i)
                    {
                        const double x = a.getSample (ch, i), y = b.getSample (ch, i + lat);
                        diff += (y - x) * (y - x);
                        energy += x * x;
                    }
                std::printf ("  hold %2.0f rel %2.0f    %-19s %5.0f     %+6.2f    %+6.2f     %6.1f     %5.2f\n", hold, release, s.name, drive,
                             db (maxTruePeak (a, from)), db (maxTruePeak (b, from + lat)), dbPower (diff / energy), maxGr);
            }
}

// The strongest component that isn't a harmonic of f (or DC), 20 Hz–20 kHz, relative to f.
// +/- 30 Hz around each harmonic is left out: slow gain modulation, reported as wobble.
double strongestAlias (const juce::AudioBuffer<float>& b, int from, double f, double sr)
{
    const auto data = spectrum (b, from);
    const double n = 65536.0;
    auto bin = [&] (double hz) { return hz * n / sr; };
    const double fundamental = data[(size_t) std::lround (bin (f))];
    double worst = 0;
    int worstBin = 0;
    for (int k = (int) std::ceil (bin (20.0)); k <= (int) std::min (bin (20000.0), n / 2.0 - 1); ++k)
    {
        bool harmonic = k < bin (30.0);
        for (int h = 1; h * f < sr / 2 && ! harmonic; ++h)
            harmonic = std::abs (k - bin (h * f)) < bin (30.0);
        if (! harmonic && data[(size_t) k] > worst) { worst = data[(size_t) k]; worstBin = k; }
    }
    if (juce::SystemStats::getEnvironmentVariable ("GKBENCH_WHERE", {}).isNotEmpty())
        std::fprintf (stderr, "[%.0f Hz at %.0f Hz] ", f, worstBin * sr / n);
    return db (worst / fundamental);
}

// The strongest sideband 4-30 Hz either side of f, relative to f.
double wobble (const juce::AudioBuffer<float>& b, int from, double f, double sr)
{
    const auto data = spectrum (b, from);
    const double n = 65536.0;
    const auto c = (int) std::lround (f * n / sr);
    double worst = 0;
    for (int k = (int) std::ceil (4.0 * n / sr); k <= (int) (30.0 * n / sr); ++k)
        worst = std::max ({ worst, (double) data[(size_t) (c - k)], (double) data[(size_t) (c + k)] });
    return db (worst / data[(size_t) c]);
}

void aliasing (bool quick)
{
    std::cout << "\nALIASING  the strongest alias of a tone through Character (EQ and limiter bypassed), dB\n";
    std::cout << "  rate     over-   Character 100 %              Character 200 %\n";
    std::cout << "           sampling 5k/-12  10k/-12  10k/-6  15k/-6   5k/-12  10k/-12  10k/-6  15k/-6\n";
    const std::vector<double> rates = quick ? std::vector<double> { 44100.0, 48000.0 } : std::vector<double> { 44100.0, 48000.0, 96000.0 };
    for (double sr : rates)
        for (int os = 0; os < 2; ++os)
        {
            std::printf ("  %5.1fk  %dx      ", sr / 1000, os + 1);
            for (float amount : { 0.5f, 1.0f })
            {
                for (auto [hz, lvl] : { std::pair { 5000.0, -12.0 }, { 10000.0, -12.0 }, { 10000.0, -6.0 }, { 15000.0, -6.0 } })
                {
                    const double f = std::round (hz * 65536 / sr) * sr / 65536;   // on an FFT bin
                    auto p = make (sr, { { params::oversampling, (float) os }, { params::character, amount },
                                         { params::eqBypass, 1.0f }, { params::limiterBypass, 1.0f } });
                    const int from = (int) sr;   // after a second, when the detectors have settled
                    auto b = tones (sr, 1.0 + 65536 / sr + 0.01, { { f, std::pow (10.0, lvl / 20) } });
                    run (*p, b);
                    std::printf (" %7.1f", strongestAlias (b, from, f, sr));
                }
                std::printf ("  ");
            }
            std::printf ("\n");
        }
}

void distortion()
{
    std::cout << "\nDISTORTION  48 kHz\n";
    const double sr = 48000.0;
    const int from = (int) (1.0 * sr), n = (int) (0.5 * sr);
    // bass THD through the limiter alone: a tone peaking at -0.1 dBFS, driven by 3 and 6 dB
    std::cout << "  bass THD through the limiter alone (dB, harmonics 2-10 against the tone)\n";
    std::cout << "    tone     mode     3 dB GR   6 dB GR\n";
    for (double f : { 40.0, 60.0, 100.0 })
        for (int mode = 0; mode < 2; ++mode)
        {
            std::printf ("    %3.0f Hz   %-6s", f, mode == 0 ? "Fitted" : "Clean");
            for (float drive : { 3.0f, 6.0f })
            {
                auto p = make (sr, { { params::limiterMode, (float) mode }, { params::limiterDrive, drive },
                                     { params::eqBypass, 1.0f }, { params::characterBypass, 1.0f } });
                auto b = tones (sr, 1.6, { { f, std::pow (10.0, -0.1 / 20) } });
                run (*p, b);
                const double a1 = amplitude (b.getReadPointer (0), from, n, f, sr);
                double h = 0;
                for (int k = 2; k <= 10; ++k) { const double a = amplitude (b.getReadPointer (0), from, n, k * f, sr); h += a * a; }
                std::printf ("  %7.1f", db (std::sqrt (h) / a1));
            }
            std::printf ("\n");
        }
    // bass modulating the treble: 60 Hz at -2 dBFS and 7 kHz at -14 dBFS, limiter alone, 6 dB drive
    std::cout << "  intermodulation through the limiter alone: 60 Hz -2 dBFS + 7 kHz -14 dBFS, 6 dB drive\n";
    std::cout << "    (sidebands at 7 kHz +/- 60, 120, 180 Hz against the 7 kHz tone, dB)\n";
    for (int mode = 0; mode < 2; ++mode)
    {
        auto p = make (sr, { { params::limiterMode, (float) mode }, { params::limiterDrive, 6.0f },
                             { params::eqBypass, 1.0f }, { params::characterBypass, 1.0f } });
        auto b = tones (sr, 1.6, { { 60.0, std::pow (10.0, -2.0 / 20) }, { 7000.0, std::pow (10.0, -14.0 / 20) } });
        run (*p, b);
        const double carrier = amplitude (b.getReadPointer (0), from, n, 7000.0, sr);
        double sb = 0;
        for (int k : { -3, -2, -1, 1, 2, 3 }) { const double a = amplitude (b.getReadPointer (0), from, n, 7000.0 + 60.0 * k, sr); sb += a * a; }
        std::printf ("    %-6s  %7.1f\n", mode == 0 ? "Fitted" : "Clean", db (std::sqrt (sb) / carrier));
    }
    // gain wobble: the highs' peak detector reads sample values, which on a steady high tone
    // drift slowly with the tone's phase against the sample grid; sidebands within 30 Hz
    std::cout << "  gain wobble on a steady tone, Character 100 % alone (sidebands 4-30 Hz from it, dB)\n    ";
    for (double rate : { 44100.0, 48000.0 })
        for (double hz : { 5000.0, 10000.0 })
        {
            const double f = std::round (hz * 65536 / rate) * rate / 65536;
            auto p = make (rate, { { params::eqBypass, 1.0f }, { params::limiterBypass, 1.0f } });
            auto b = tones (rate, 1.0 + 65536 / rate + 0.01, { { f, std::pow (10.0, -12.0 / 20) } });
            run (*p, b);
            std::printf ("%4.1fk %5.0f Hz: %6.1f   ", rate / 1000, hz, wobble (b, (int) rate, f, rate));
        }
    std::printf ("\n");

    // the whole chain at its defaults: Character's saturation is meant, so this is a profile
    std::cout << "  THD of the whole chain at its defaults, 1 kHz (dB)\n    ";
    for (double lvl : { -30.0, -20.0, -10.0, -3.0 })
    {
        auto p = make (sr, {});
        auto b = tones (sr, 1.6, { { 1000.0, std::pow (10.0, lvl / 20) } });
        run (*p, b);
        const double a1 = amplitude (b.getReadPointer (0), from, n, 1000.0, sr);
        double h = 0;
        for (int k = 2; k <= 10; ++k) { const double a = amplitude (b.getReadPointer (0), from, n, k * 1000.0, sr); h += a * a; }
        std::printf ("%+.0f dBFS: %6.1f   ", lvl, db (std::sqrt (h) / a1));
    }
    std::printf ("\n");
}

// 8th-order Butterworth high-pass at 5 kHz.
struct HighPass
{
    struct S { std::array<double, 6> c; double s1 = 0, s2 = 0;
        double run (double x) { const double y = c[0] / c[3] * x + s1; s1 = c[1] / c[3] * x - c[4] / c[3] * y + s2; s2 = c[2] / c[3] * x - c[5] / c[3] * y; return y; } };
    std::vector<S> s;
    explicit HighPass (double sr)
    {
        using AC = juce::dsp::IIR::ArrayCoefficients<double>;
        for (double q : { 0.5098, 0.6013, 0.9000, 2.5629 }) s.push_back ({ AC::makeHighPass (sr, 5000.0, q) });
    }
    double run (double x) { for (auto& f : s) x = f.run (x); return x; }
};

void clicks()
{
    std::cout << "\nCLICKS  60 Hz and 200 Hz at -18 dBFS each, one control jumped at 0.25 s, 48 kHz\n";
    std::cout << "  (the peak above 5 kHz around the jump, and steady before and after, dB against the tones)\n";
    std::cout << "  control                         jump   before    after   click\n";
    const double sr = 48000.0;
    struct Jump { const char* name; Params base; const char* id; float to; };
    const std::vector<Jump> jumps {
        { "Input Gain 0 -> +6 dB", {}, params::inputGain, 6.0f },
        { "Output Gain 0 -> -6 dB", {}, params::outputGain, -6.0f },
        { "EQ Low -6 -> +6 dB", { { params::eqLow, -6.0f } }, params::eqLow, 6.0f },
        { "EQ Mid +6 -> -6 dB", { { params::eqMid, 6.0f } }, params::eqMid, -6.0f },
        { "EQ High -6 -> +6 dB", { { params::eqHigh, -6.0f } }, params::eqHigh, 6.0f },
        { "Character 0 -> 200 %", { { params::character, 0.0f } }, params::character, 1.0f },
        { "Limiter drive 0 -> 12 dB", { { params::limiterDrive, 0.0f } }, params::limiterDrive, 12.0f },
        { "Limiter mode Fitted -> Clean", {}, params::limiterMode, 1.0f },
        { "Limiter ceiling off", { { params::limiterDrive, 12.0f } }, params::limiterCeiling, 0.0f },
        { "Oversampling 2x -> 1x", {}, params::oversampling, 0.0f },
        { "EQ bypass on", { { params::eqLow, 6.0f } }, params::eqBypass, 1.0f },
        { "Character bypass on", {}, params::characterBypass, 1.0f },
        { "Limiter bypass on", { { params::limiterDrive, 12.0f } }, params::limiterBypass, 1.0f },
        { "Bypass on", {}, params::bypass, 1.0f },
        { "Match Loudness on", {}, params::matchLoudness, 1.0f },
    };
    const double a = std::pow (10.0, -18.0 / 20.0);
    const int jumpAt = (int) (0.25 * sr) / blockSize * blockSize, total = (int) (0.9 * sr);
    for (const auto& j : jumps)
    {
        auto p = make (sr, j.base);
        auto b = tones (sr, total / sr, { { 60.0, a }, { 200.0, a } });
        run (*p, b, [&] (int start) { if (start == jumpAt) set (*p, j.id, j.to); });
        HighPass hp (sr);
        double before = 0, around = 0, after = 0;
        for (int i = 0; i < total; ++i)
        {
            const double y = std::abs (hp.run (b.getSample (0, i)));
            if (i >= jumpAt / 2 && i < jumpAt) before = std::max (before, y);
            else if (i >= jumpAt && i < (int) (0.65 * sr)) around = std::max (around, y);
            else if (i >= (int) (0.75 * sr)) after = std::max (after, y);
        }
        const double ref = 2 * a;
        std::printf ("  %-30s %7.1f  %7.1f  %7.1f  %+6.1f\n", j.name, db (around / ref), db (before / ref), db (after / ref),
                     db (around / ref) - std::max (db (before / ref), db (after / ref)));
    }
}

// Output level of a tone at frequency f and level lvl through the defaults at rate sr, dB.
double toneGain (double sr, double f, double lvl, const Params& params = {})
{
    auto p = make (sr, params);
    auto b = tones (sr, 2.0, { { f, std::pow (10.0, lvl / 20) } });
    run (*p, b);
    return db (amplitude (b.getReadPointer (0), (int) (1.5 * sr), (int) (0.4 * sr), f, sr)) - lvl;
}

void sampleRates (bool quick)
{
    std::cout << "\nSAMPLE RATES  against 48 kHz, at the defaults (the largest difference, dB)\n";
    std::vector<double> freqs;
    for (int k = 0; k <= (quick ? 10 : 30); ++k) freqs.push_back (20.0 * std::pow (1000.0, k / (quick ? 10.0 : 30.0)));
    const std::vector<std::pair<double, double>> curve { { 100.0, -40 }, { 100.0, -20 }, { 100.0, -6 }, { 1000.0, -40 }, { 1000.0, -20 },
                                                         { 1000.0, -6 }, { 6000.0, -30 }, { 6000.0, -12 }, { 6000.0, -3 } };
    std::map<double, std::vector<double>> response, levels;
    std::map<double, std::vector<double>> stepEnv;
    const std::vector<double> rates = quick ? std::vector<double> { 48000.0, 44100.0, 96000.0 }
                                            : std::vector<double> { 48000.0, 44100.0, 96000.0, 192000.0 };
    for (double sr : rates)
    {
        for (double f : freqs) response[sr].push_back (toneGain (sr, f, -50.0));
        for (auto [f, l] : curve) levels[sr].push_back (toneGain (sr, f, l));
        // timing: a 1 kHz tone stepping from -30 to -6 dBFS; the level in 5 ms windows after it
        auto p = make (sr, {});
        auto b = tones (sr, 2.0, { { 1000.0, 1.0 } });
        const int step = (int) (1.0 * sr);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
                b.setSample (ch, i, b.getSample (ch, i) * (float) std::pow (10.0, (i < step ? -30.0 : -6.0) / 20));
        run (*p, b);
        const int lat = p->getLatencySamples(), w = (int) (0.005 * sr);
        for (int k = 0; k < 80; ++k)
        {
            double e = 0;
            for (int i = 0; i < w; ++i) { const double v = b.getSample (0, step + lat + k * w + i); e += v * v; }
            stepEnv[sr].push_back (dbPower (e / w));
        }
    }
    std::cout << "  rate     response 20 Hz-20 kHz at -50 dBFS    gain at 9 levels/tones    level after a 24 dB step (400 ms)\n";
    for (double sr : rates)
    {
        if (juce::exactlyEqual (sr, 48000.0)) continue;
        double worstR = 0, atF = 0, worstL = 0, worstS = 0;
        for (size_t i = 0; i < freqs.size(); ++i)
        {
            const double d = response[sr][i] - response[48000.0][i];
            if (std::abs (d) > std::abs (worstR)) { worstR = d; atF = freqs[i]; }
        }
        for (size_t i = 0; i < curve.size(); ++i)
            worstL = std::max (worstL, std::abs (levels[sr][i] - levels[48000.0][i]));
        for (size_t i = 0; i < stepEnv[sr].size(); ++i)
            worstS = std::max (worstS, std::abs (stepEnv[sr][i] - stepEnv[48000.0][i]));
        std::printf ("  %5.1fk   %+6.2f (at %5.0f Hz)                    %5.2f                     %5.2f\n", sr / 1000, worstR, atF, worstL, worstS);
    }
}

void silenceAndCpu (bool quick)
{
    std::cout << "\nSILENCE AND CPU\n";
    for (double sr : { 48000.0, 96000.0 })
        for (const auto& [name, params] : std::vector<std::pair<const char*, Params>> {
                 { "defaults (2x)", {} },
                 { "Oversampling 1x", { { params::oversampling, 0.0f } } },
                 { "Clean limiter", { { params::limiterMode, 1.0f } } },
                 { "all automated", {} } })
        {
            if (quick && ! juce::exactlyEqual (sr, 48000.0)) continue;
            auto p = make (sr, params);
            const double seconds = quick ? 4.0 : 10.0;
            auto music = mix (sr, seconds, -14.0);
            juce::AudioBuffer<float> silence (2, (int) (sr * seconds));
            silence.clear();
            // every continuous control moving all the time (each block a new value), so every
            // glide runs: the worst case for automation
            std::function<void (int)> automate;
            if (juce::String (name) == "all automated")
                automate = [&p, sr] (int start)
                {
                    const double w = std::sin (2.0 * pi * 0.5 * start / sr);
                    for (const auto* id : { params::inputGain, params::outputGain, params::eqLow, params::eqMid, params::eqHigh })
                        set (*p, id, (float) (6.0 * w));
                    set (*p, params::character, (float) (0.5 + 0.4 * w));
                    set (*p, params::limiterDrive, (float) (6.0 + 6.0 * w));
                };
            const auto t0 = std::chrono::steady_clock::now();
            run (*p, music, automate);
            const auto t1 = std::chrono::steady_clock::now();
            run (*p, silence);
            const auto t2 = std::chrono::steady_clock::now();
            const double musicCpu = std::chrono::duration<double> (t1 - t0).count() / seconds * 100.0;
            const double silenceCpu = std::chrono::duration<double> (t2 - t1).count() / seconds * 100.0;
            double tail = 0;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = silence.getNumSamples() - (int) sr; i < silence.getNumSamples(); ++i)
                    tail = std::max (tail, (double) std::abs (silence.getSample (ch, i)));
            std::printf ("  %5.1fk  %-16s CPU %.2f %% of one core (silence %.2f %%), last second of silence peaks at %s\n",
                         sr / 1000, name, musicCpu, silenceCpu, juce::exactlyEqual (tail, 0.0) ? "exactly 0" : juce::String (db (tail), 1).toRawUTF8());
        }
}
// What each preset does to a mix: how much louder it comes out (integrated, BS.1770), the
// limiter's largest gain reduction and the true peak.
void presetEffects()
{
    std::cout << "\nPRESETS  a mix at -20 dB RMS (about -18 LUFS), 30 s, 48 kHz\n";
    std::cout << "  preset               louder LU   limiter GR max dB   true peak dBTP\n";
    const double sr = 48000.0;
    const auto music = mix (sr, 30.0, -20.0);
    auto integrated = [sr] (const juce::AudioBuffer<float>& b)
    {
        bs1770::ShortTermLoudness st;
        st.prepare (sr);
        bs1770::IntegratedLoudness il;
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            st.push (b.getSample (0, i), b.getSample (1, i));
            if (st.takeUpdate()) il.add (st.momentaryMeanSquare());
        }
        return il.lufs();
    };
    const double in = integrated (music);
    for (int i = 0; i < (int) presets::all().size(); ++i)
    {
        auto p = make (sr, {});
        p->loadPreset (i);
        auto b = music;
        float gr = 0.0f;
        run (*p, b, [&] (int) { gr = std::max (gr, p->meters.grLimiter.exchange (0.0f)); });
        gr = std::max (gr, p->meters.grLimiter.exchange (0.0f));
        bs1770::TruePeakMeter tp;
        double peak = 0.0;
        for (int k = 0; k < b.getNumSamples(); ++k) peak = std::max (peak, tp.push (b.getSample (0, k), b.getSample (1, k)));
        std::printf ("  %-20s %+8.1f   %12.1f        %+10.2f\n", presets::all()[(size_t) i].name, integrated (b) - in, gr, db (peak));
    }
}

// Each stage on its own, at 48 kHz on the loud mix, in % of one core: where the time goes.
void stageCpu (bool quick)
{
    std::cout << "\nCPU PER STAGE  each on its own, 48 kHz, the mix at -9 dB RMS, % of one core\n";
    const double sr = 48000.0, seconds = quick ? 4.0 : 10.0;
    const auto music = mix (sr, seconds, -9.0);   // as hot as the limiter sees it at 5 dB drive
    auto time = [&] (const char* name, const std::function<void (float*, float*, int)>& process)
    {
        auto b = music;
        const auto t0 = std::chrono::steady_clock::now();
        for (int start = 0; start < b.getNumSamples(); start += blockSize)
            process (b.getWritePointer (0, start), b.getWritePointer (1, start), std::min (blockSize, b.getNumSamples() - start));
        const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / seconds * 100.0;
        std::printf ("  %-24s %5.2f %%\n", name, cpu);
    };
    ThreeBandEq eq;
    eq.prepare (sr);
    time ("EQ", [&] (float* l, float* r, int n) { eq.process (l, r, n, 2.0f, -1.0f, 1.0f); });
    for (const bool os : { false, true })
    {
        Character c;
        c.prepare (sr, blockSize);
        c.setOversampling (os);
        time (os ? "Character 2x" : "Character 1x", [&] (float* l, float* r, int n) { c.process (l, r, n, 0.5f, false, os); });
    }
    FittedLimiter fitted;
    fitted.prepare (sr);
    time ("Fitted limiter", [&] (float* l, float* r, int n) { fitted.process (l, r, n, 0.0f, false); });
    CleanLimiter ceiling, clean;
    clean.prepare (sr);
    ceiling.prepareAsCeiling (sr, clean.getLatency() - fitted.getLatency());
    time ("Fitted's ceiling", [&] (float* l, float* r, int n) { ceiling.process (l, r, n, 0.0f, false); });
    time ("Clean limiter", [&] (float* l, float* r, int n) { clean.process (l, r, n, 0.0f, false); });
    bs1770::ShortTermLoudness loud;
    loud.prepare (sr);
    time ("a loudness meter", [&] (float* l, float* r, int n) { for (int i = 0; i < n; ++i) loud.push (l[i], r[i]); });
    bs1770::TruePeakMeter tp;
    time ("the true-peak meter", [&] (float* l, float* r, int n) { for (int i = 0; i < n; ++i) tp.push (l[i], r[i]); });
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::ScopedNoDenormals noDenormals;
    const bool quick = argc > 1 && juce::String (argv[1]) == "--quick";
    std::cout << "Good Knob " << JucePlugin_VersionString << " audio-quality bench" << (quick ? " (quick)" : "") << "\n";
    // GKBENCH_ONLY=<section> runs one: peaks, ceiling, aliasing, distortion, clicks, rates, cpu, stages, presets
    const auto only = juce::SystemStats::getEnvironmentVariable ("GKBENCH_ONLY", {});
    auto want = [&only] (const char* name) { return only.isEmpty() || only == name; };
    if (want ("peaks")) truePeaks (quick);
    if (want ("ceiling")) fittedCeiling (quick);
    if (want ("aliasing")) aliasing (quick);
    if (want ("distortion")) distortion();
    if (want ("clicks")) clicks();
    if (want ("rates")) sampleRates (quick);
    if (want ("cpu")) silenceAndCpu (quick);
    if (want ("cpu") || want ("stages")) stageCpu (quick);
    if (want ("presets") && ! quick) presetEffects();
    return 0;
}
