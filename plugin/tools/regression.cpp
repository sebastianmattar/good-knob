// Regression test for Good Knob's sound: a fixed, generated test signal through the processor
// at several settings, compared with stored outputs of this plugin itself (plugin/tests/golden).
// `check` also makes sure Compare A | B survives saving and loading the plugin's state, that
// undo and redo step through the window's changes, and that integrated loudness gates as
// BS.1770 says (EBU Tech 3341, test 4).
// Usage: gkregress check <goldenDir>   exit 1 when any case drifts above the tolerance
//        gkregress write <goldenDir>   after an intentional change to the sound
#include "PluginProcessor.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <cmath>
#include <iostream>

namespace
{
constexpr double sampleRate = 48000.0;
constexpr int blockSize = 512, length = 19200;   // 0.4 s
// Differences between compilers' maths libraries null around -130 dB; a real change to the
// sound is far above this.
constexpr double toleranceDb = -100.0;

struct Case
{
    const char* name;
    std::vector<std::pair<const char*, float>> params;   // plain (denormalised) values
};

const std::vector<Case> cases {
    { "default", {} },
    { "character-0", { { params::character, 0.0f } } },
    { "character-200", { { params::character, 1.0f } } },
    { "eq", { { params::eqLow, 6.0f }, { params::eqMid, -4.0f }, { params::eqHigh, 3.0f } } },
    { "clean-limiter", { { params::limiterMode, 1.0f }, { params::limiterDrive, 12.0f } } },
    { "oversampling-2x", { { params::oversampling, 1.0f }, { params::character, 1.0f } } },
    { "bypassed", { { params::eqBypass, 1.0f }, { params::characterBypass, 1.0f }, { params::limiterBypass, 1.0f } } },
    { "input-12", { { params::inputGain, 12.0f } } },
    { "match-loudness", { { params::matchLoudness, 1.0f } } },
    { "bypass", { { params::bypass, 1.0f }, { params::character, 1.0f } } },   // the input, delayed by the latency
};

// Bass, a tone, noise from a fixed generator and a few hits, rising and falling in level.
juce::AudioBuffer<float> testSignal()
{
    juce::AudioBuffer<float> x (2, length);
    uint32_t state = 12345u;
    auto noise = [&state] { state = state * 1664525u + 1013904223u; return (float) ((double) state / 4294967296.0 * 2.0 - 1.0); };
    for (int i = 0; i < length; ++i)
    {
        const double t = i / sampleRate;
        const double env = 0.3 + 0.7 * std::sin (juce::MathConstants<double>::pi * t / 0.4);
        const double hit = std::fmod (t, 0.1) < 0.004 ? 0.8 * std::sin (2.0 * juce::MathConstants<double>::pi * 180.0 * t) : 0.0;
        const double common = env * (0.45 * std::sin (2.0 * juce::MathConstants<double>::pi * 55.0 * t)
                                     + 0.15 * std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * t)) + hit;
        x.setSample (0, i, (float) (common + 0.08 * noise()));
        x.setSample (1, i, (float) (0.9 * common + 0.08 * noise()));
    }
    return x;
}

juce::AudioBuffer<float> render (const Case& c, const juce::AudioBuffer<float>& input)
{
    GoodKnobProcessor proc;
    for (auto [id, value] : c.params)
    {
        auto* p = proc.apvts.getParameter (id);
        p->setValueNotifyingHost (p->convertTo0to1 (value));
    }
    proc.prepareToPlay (sampleRate, blockSize);
    juce::AudioBuffer<float> out (input);
    juce::MidiBuffer midi;
    for (int start = 0; start < length; start += blockSize)
    {
        juce::AudioBuffer<float> block (out.getArrayOfWritePointers(), 2, start, std::min (blockSize, length - start));
        proc.processBlock (block, midi);
    }
    return out;
}

juce::File goldenFile (const juce::File& dir, const Case& c) { return dir.getChildFile (juce::String (c.name) + ".f32"); }

// Compare A | B: the other set survives saving and loading the plugin's state, and switching
// back restores it, while Match Loudness stays out of both sets.
bool compareSetsRoundTrip()
{
    auto set = [] (GoodKnobProcessor& p, const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    auto get = [] (GoodKnobProcessor& p, const char* id) { return p.apvts.getRawParameterValue (id)->load(); };
    auto near = [] (float x, float y) { return std::abs (x - y) < 1e-4f; };   // values pass through the 0..1 range
    GoodKnobProcessor a;
    set (a, params::eqLow, 3.0f);                  // A
    a.selectCompareSlot (1);
    set (a, params::eqLow, -2.0f);                 // B, a copy of A until changed
    set (a, params::matchLoudness, 1.0f);
    juce::MemoryBlock state;
    a.getStateInformation (state);

    GoodKnobProcessor b;
    b.setStateInformation (state.getData(), (int) state.getSize());
    const bool loaded = b.compareSlot() == 1 && near (get (b, params::eqLow), -2.0f);
    b.selectCompareSlot (0);
    const bool switched = b.compareSlot() == 0 && near (get (b, params::eqLow), 3.0f)
                       && get (b, params::matchLoudness) > 0.5f;
    b.copyToOtherSlot();
    b.selectCompareSlot (1);
    const bool copied = near (get (b, params::eqLow), 3.0f);
    std::cout << (loaded && switched && copied ? "ok    " : "FAIL  ") << "compare A | B: saved and loaded "
              << (loaded ? "ok" : "wrong") << ", switch back " << (switched ? "ok" : "wrong") << ", copy " << (copied ? "ok" : "wrong") << "\n";
    return loaded && switched && copied;
}
// Undo and redo: changes made with gestures (as the window makes them) are steps, an A/B
// switch is a step, and automation, Bypass and quick repeats on one control are not steps.
bool undoRedo()
{
    GoodKnobProcessor p;
    auto gesture = [&p] (const char* id, float v)
    {
        auto* q = p.apvts.getParameter (id);
        q->beginChangeGesture();
        q->setValueNotifyingHost (q->convertTo0to1 (v));
        q->endChangeGesture();
    };
    auto get = [&p] (const char* id) { return p.apvts.getRawParameterValue (id)->load(); };
    auto near = [] (float x, float y) { return std::abs (x - y) < 1e-4f; };
    gesture (params::eqMid, 1.0f);
    gesture (params::eqMid, 2.0f);                  // within a second of the first: the same step
    gesture (params::eqLow, 3.0f);                  // A
    p.selectCompareSlot (1);
    gesture (params::eqLow, -2.0f);                 // B
    auto* amount = p.apvts.getParameter (params::character);
    amount->setValueNotifyingHost (0.75f);          // automation: no gesture
    gesture (params::bypass, 1.0f);                 // for listening: not a step

    p.history.undo();
    const bool inB = p.compareSlot() == 1 && near (get (params::eqLow), 3.0f);
    p.history.undo();
    const bool backToA = p.compareSlot() == 0 && near (get (params::eqLow), 3.0f);
    p.history.undo();
    p.history.undo();
    const bool first = near (get (params::eqLow), 0.0f) && near (get (params::eqMid), 0.0f) && ! p.history.canUndo();
    for (int i = 0; i < 4; ++i) p.history.redo();
    const bool redone = p.compareSlot() == 1 && near (get (params::eqLow), -2.0f) && near (get (params::eqMid), 2.0f)
                     && ! p.history.canRedo();
    const bool untouched = near (amount->getValue(), 0.75f) && get (params::bypass) > 0.5f;
    const bool ok = inB && backToA && first && redone && untouched;
    std::cout << (ok ? "ok    " : "FAIL  ") << "undo and redo: across A | B " << (inB && backToA ? "ok" : "wrong")
              << ", to the start " << (first ? "ok" : "wrong") << ", redo " << (redone ? "ok" : "wrong")
              << ", automation and Bypass left alone " << (untouched ? "ok" : "wrong") << "\n";
    return ok;
}

// EBU Tech 3341, test 4: a 1 kHz stereo sine at -72, -36, -23, -36 and -72 dBFS for 10, 10, 20,
// 10 and 10 s reads -23.0 +/- 0.1 LUFS integrated: the gates drop all but the -23 dBFS part.
bool integratedLoudness()
{
    bs1770::ShortTermLoudness meter;
    bs1770::IntegratedLoudness integrated;
    meter.prepare (sampleRate);
    integrated.reset();
    const std::pair<double, double> parts[] = { { -72.0, 10.0 }, { -36.0, 10.0 }, { -23.0, 20.0 }, { -36.0, 10.0 }, { -72.0, 10.0 } };
    double phase = 0.0;
    for (auto [db, seconds] : parts)
    {
        const double a = std::pow (10.0, db / 20.0);
        for (int i = 0; i < (int) (seconds * sampleRate); ++i)
        {
            const double x = a * std::sin (phase);
            phase = std::fmod (phase + 2.0 * juce::MathConstants<double>::pi * 1000.0 / sampleRate, 2.0 * juce::MathConstants<double>::pi);
            meter.push (x, x);
            if (meter.takeUpdate()) integrated.add (meter.momentaryMeanSquare());
        }
    }
    const double l = integrated.lufs();
    const bool ok = std::abs (l + 23.0) <= 0.1;
    std::cout << (ok ? "ok    " : "FAIL  ") << "integrated loudness: EBU Tech 3341 test 4 reads " << juce::String (l, 2)
              << " LUFS (-23.0 +/- 0.1)\n";
    return ok;
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 3 || (juce::String (argv[1]) != "check" && juce::String (argv[1]) != "write"))
    {
        std::cerr << "usage: gkregress check|write <goldenDir>\n";
        return 2;
    }
    const bool write = juce::String (argv[1]) == "write";
    const juce::File dir = juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]);
    dir.createDirectory();
    const auto input = testSignal();
    int failed = 0;
    for (const auto& c : cases)
    {
        const auto out = render (c, input);
        const auto file = goldenFile (dir, c);
        if (write)
        {
            file.deleteFile();
            juce::FileOutputStream s (file);
            for (int ch = 0; ch < 2; ++ch)
                s.write (out.getReadPointer (ch), sizeof (float) * (size_t) length);
            std::cout << "wrote " << file.getFileName() << "\n";
            continue;
        }
        juce::MemoryBlock data;
        if (! file.loadFileAsData (data) || data.getSize() != sizeof (float) * 2 * (size_t) length)
        {
            std::cout << c.name << ": no golden output (" << file.getFullPathName() << ")\n";
            ++failed;
            continue;
        }
        const auto* ref = static_cast<const float*> (data.getData());
        double err = 0.0, energy = 0.0;
        bool finite = true;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < length; ++i)
            {
                const double y = out.getSample (ch, i), r = ref[ch * length + i];
                finite = finite && std::isfinite (y);
                err += (y - r) * (y - r);
                energy += r * r;
            }
        const double db = 10.0 * std::log10 (std::max (err, 1e-30) / std::max (energy, 1e-30));
        const bool ok = finite && db <= toleranceDb;
        failed += ok ? 0 : 1;
        std::cout << (ok ? "ok    " : "DRIFT ") << c.name << ": difference " << juce::String (db, 1) << " dB"
                  << (finite ? "" : " (non-finite output)") << "\n";
    }
    if (! write)
    {
        std::cout << (failed == 0 ? "all cases match" : juce::String (failed) + " case(s) drifted") << "\n";
        failed += compareSetsRoundTrip() ? 0 : 1;
        failed += undoRedo() ? 0 : 1;
        failed += integratedLoudness() ? 0 : 1;
    }
    return failed == 0 ? 0 : 1;
}
