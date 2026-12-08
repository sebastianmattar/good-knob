// Regression test for Good Knob's sound: a fixed, generated test signal through the processor
// at several settings, compared with stored outputs of this plugin itself (plugin/tests/golden).
// `check` also makes sure Compare A | B survives saving and loading the plugin's state.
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
    }
    return failed == 0 ? 0 : 1;
}
