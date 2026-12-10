// Regression test for Good Knob's sound: a fixed, generated test signal through the processor
// at several settings, compared with stored outputs of this plugin itself (plugin/tests/golden).
// `check` also makes sure Compare A | B survives saving and loading the plugin's state, that
// undo and redo step through the window's changes, that integrated loudness gates as
// BS.1770 says (EBU Tech 3341, test 4), that EQ automation and jumps of the controls don't
// click, that the presets load as they should, and that older sessions keep their sound.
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
    { "oversampling-1x", { { params::oversampling, 0.0f }, { params::character, 1.0f } } },   // the fitted sound
    { "bypassed", { { params::eqBypass, 1.0f }, { params::characterBypass, 1.0f }, { params::limiterBypass, 1.0f } } },
    { "input-12", { { params::inputGain, 12.0f } } },
    { "match-loudness", { { params::matchLoudness, 1.0f } } },
    { "bypass", { { params::bypass, 1.0f }, { params::character, 1.0f } } },   // the input, delayed by the latency
    // the fitted sound, as 0.2.0's defaults were: Oversampling 1x and no ceiling after Fitted
    { "fitted-sound", { { params::oversampling, 0.0f }, { params::limiterCeiling, 0.0f } } },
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

// 0.3.0 made Oversampling 2x the default and added the Fitted mode's ceiling, on by default. A
// session stores every parameter, untouched ones included, so one saved at 1x (0.2.0's default)
// still loads at 1x; one saved before the ceiling existed (no state version, no value for it)
// loads with it off, in the other compare slot too. Both sound as they did. A session saved now
// loads as it was saved.
bool oldSessionsKeepTheirSound()
{
    auto on = [] (GoodKnobProcessor& p, const char* id) { return p.apvts.getRawParameterValue (id)->load() > 0.5f; };
    GoodKnobProcessor fresh;
    fresh.selectCompareSlot (1);   // A, as it was, is now the stored slot
    juce::MemoryBlock state;
    fresh.getStateInformation (state);
    auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
    juce::XmlElement* param = nullptr;
    for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
        if (e->getStringAttribute ("id") == params::oversampling) param = e;
    const bool stored = param != nullptr && param->hasAttribute ("value");
    bool kept = false, noCeiling = false, current = false;
    if (stored)
    {
        GoodKnobProcessor now;
        now.setStateInformation (state.getData(), (int) state.getSize());
        now.selectCompareSlot (0);
        current = on (now, params::oversampling) && on (now, params::limiterCeiling);

        // as a 0.2.0 session: no version, at its default 1x, and no ceiling in either slot
        xml->removeAttribute ("stateVersion");
        param->setAttribute ("value", 0.0);
        for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
            if (e->getStringAttribute ("id") == params::limiterCeiling) { xml->removeChildElement (e, true); break; }
        if (auto* slot = xml->getChildByName ("CompareSlot")) slot->removeAttribute (params::limiterCeiling);
        juce::MemoryBlock old;
        juce::AudioProcessor::copyXmlToBinary (*xml, old);
        GoodKnobProcessor loaded;
        kept = on (loaded, params::oversampling);   // 2x before loading
        loaded.setStateInformation (old.getData(), (int) old.getSize());
        kept = kept && ! on (loaded, params::oversampling);
        noCeiling = on (fresh, params::limiterCeiling) && ! on (loaded, params::limiterCeiling);   // on in a new one
        loaded.selectCompareSlot (0);
        noCeiling = noCeiling && ! on (loaded, params::limiterCeiling);
    }
    const bool ok = stored && kept && noCeiling && current;
    std::cout << (ok ? "ok    " : "FAIL  ") << "older sessions: untouched values saved " << (stored ? "ok" : "missing")
              << ", a 1x session stays 1x " << (kept ? "ok" : "wrong") << ", one from before the ceiling loads without it "
              << (noCeiling ? "ok" : "wrong") << ", a session saved now loads as saved " << (current ? "ok" : "wrong") << "\n";
    return ok;
}

// Presets: each sets exactly its values and the defaults for the rest of a compare slot, leaves
// Oversampling and Match Loudness alone, is one undo step, and keeps its promise on the test
// signal (true peaks at or below -0.1 dBTP, -1 dBTP for Streaming master; Character only has no
// limiter). A host asking again for the current program changes nothing, and a saved session
// keeps both its tweaks and its current preset.
bool presetsLoad (const juce::AudioBuffer<float>& input)
{
    const auto& slot = params::soundSettings;
    const auto& all = presets::all();
    bool values = true, kept = true, undo = true, peaks = true, names = true, host = true, session = true;
    juce::String worst;
    for (int i = 0; i < (int) all.size(); ++i)
    {
        GoodKnobProcessor proc;
        auto set = [&proc] (const char* id, float v) { auto* q = proc.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
        auto get = [&proc] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
        set (params::oversampling, 0.0f);
        set (params::matchLoudness, 1.0f);
        set (params::eqMid, 3.0f);   // a setting of the user's, which the preset replaces
        proc.loadPreset (i);
        for (auto* id : slot)
        {
            auto* q = proc.apvts.getParameter (id);
            float want = q->convertFrom0to1 (q->getDefaultValue());
            for (auto [pid, v] : all[(size_t) i].values)
                if (juce::String (pid) == id) want = v;
            if (std::abs (get (id) - want) > 1e-4f) { values = false; worst = juce::String (all[(size_t) i].name) + " " + id; }
        }
        values = values && proc.matchingPreset() == i && proc.getCurrentProgram() == i;
        kept = kept && get (params::oversampling) < 0.5f && get (params::matchLoudness) > 0.5f;
        names = names && proc.getProgramName (i) == all[(size_t) i].name && proc.getProgramName (i).isNotEmpty();
        proc.history.undo();
        undo = undo && std::abs (get (params::eqMid) - 3.0f) < 1e-4f && proc.getCurrentProgram() == 0;
        proc.history.redo();

        // true peaks on the test signal, Match Loudness off
        set (params::matchLoudness, 0.0f);
        proc.prepareToPlay (sampleRate, blockSize);
        juce::AudioBuffer<float> out (input);
        juce::MidiBuffer midi;
        for (int start = 0; start < length; start += blockSize)
        {
            juce::AudioBuffer<float> block (out.getArrayOfWritePointers(), 2, start, std::min (blockSize, length - start));
            proc.processBlock (block, midi);
        }
        bs1770::TruePeakMeter meter;
        double tp = 0.0;
        for (int k = 0; k < length; ++k) tp = std::max (tp, meter.push (out.getSample (0, k), out.getSample (1, k)));
        const double tpDb = 20.0 * std::log10 (std::max (tp, 1e-12));
        const juce::String name (all[(size_t) i].name);
        const double limit = name == "Streaming master" ? -0.999 : name == "Character only" ? 1000.0 : -0.099;
        if (tpDb > limit || ! std::isfinite (tpDb)) { peaks = false; worst = name + " at " + juce::String (tpDb, 2) + " dBTP"; }

        // the host asks for this program again after a tweak: nothing changes
        set (params::eqHigh, -2.0f);
        proc.setCurrentProgram (i);
        host = host && std::abs (get (params::eqHigh) + 2.0f) < 1e-4f;

        // saved and loaded: the tweak and the current preset survive
        juce::MemoryBlock state;
        proc.getStateInformation (state);
        GoodKnobProcessor loaded;
        loaded.setStateInformation (state.getData(), (int) state.getSize());
        session = session && loaded.getCurrentProgram() == i
                  && std::abs (loaded.apvts.getRawParameterValue (params::eqHigh)->load() + 2.0f) < 1e-4f;
    }
    // another program from the host loads it, once its call has returned
    GoodKnobProcessor proc;
    proc.setCurrentProgram (4);
    proc.loadPendingProgram();
    host = host && proc.getCurrentProgram() == 4 && proc.matchingPreset() == 4;
    // a state loaded before a pending program change wins
    juce::MemoryBlock state;
    proc.getStateInformation (state);
    proc.setCurrentProgram (6);
    proc.setStateInformation (state.getData(), (int) state.getSize());
    proc.loadPendingProgram();
    host = host && proc.getCurrentProgram() == 4 && proc.matchingPreset() == 4;

    const bool ok = values && kept && undo && peaks && names && host && session;
    std::cout << (ok ? "ok    " : "FAIL  ") << "presets: " << (int) all.size() << " load their values " << (values ? "ok" : "wrong")
              << ", leave Oversampling and Match Loudness " << (kept ? "ok" : "changed") << ", undo " << (undo ? "ok" : "wrong")
              << ", true peaks " << (peaks ? "ok" : "over") << ", names " << (names ? "ok" : "wrong")
              << ", host programs " << (host ? "ok" : "wrong") << ", sessions " << (session ? "ok" : "wrong")
              << (ok ? juce::String() : " (" + worst + ")") << "\n";
    return ok;
}

// An 8th-order Butterworth high-pass at 5 kHz, to find clicks next to low tones.
struct HighPass
{
    struct Section   // transposed direct form II; c = { b0, b1, b2, a0, a1, a2 }
    {
        std::array<double, 6> c;
        double s1 = 0, s2 = 0;
        double run (double x)
        {
            const double y = c[0] / c[3] * x + s1;
            s1 = c[1] / c[3] * x - c[4] / c[3] * y + s2;
            s2 = c[2] / c[3] * x - c[5] / c[3] * y;
            return y;
        }
    };
    using AC = juce::dsp::IIR::ArrayCoefficients<double>;
    Section sections[4] { { AC::makeHighPass (sampleRate, 5000.0, 0.5098) }, { AC::makeHighPass (sampleRate, 5000.0, 0.6013) },
                          { AC::makeHighPass (sampleRate, 5000.0, 0.9000) }, { AC::makeHighPass (sampleRate, 5000.0, 2.5629) } };
    double run (double x)
    {
        for (auto& s : sections) x = s.run (x);
        return x;
    }
};

// EQ automation without clicks: 80 Hz and 600 Hz tones while the low shelf jumps from -6 to +6 dB
// and the bell from +6 to -6 dB at a block boundary. A smooth gain change only moves the tones'
// levels; a click is broadband, so it shows above 5 kHz (an 8th-order Butterworth high-pass).
bool eqAutomation()
{
    ThreeBandEq eq;
    eq.prepare (sampleRate);
    HighPass hp;
    const int jumpAt = 47 * blockSize, total = 94 * blockSize;
    double before = 0.0, after = 0.0;
    std::vector<float> l ((size_t) blockSize), r ((size_t) blockSize);
    for (int start = 0; start < total; start += blockSize)
    {
        for (int i = 0; i < blockSize; ++i)
        {
            const double t = (start + i) / sampleRate;
            l[(size_t) i] = r[(size_t) i] = (float) (0.25 * std::sin (2.0 * juce::MathConstants<double>::pi * 80.0 * t)
                                                     + 0.25 * std::sin (2.0 * juce::MathConstants<double>::pi * 600.0 * t));
        }
        const bool jumped = start >= jumpAt;
        eq.process (l.data(), r.data(), blockSize, jumped ? 6.0f : -6.0f, jumped ? -6.0f : 6.0f, 0.0f);
        for (int i = 0; i < blockSize; ++i)
        {
            const double y = hp.run (l[(size_t) i]);
            if (start + i > jumpAt / 2) (jumped ? after : before) = std::max (jumped ? after : before, std::abs (y));
        }
    }
    const double clickDb = 20.0 * std::log10 (std::max (after, 1e-12) / 0.5);   // relative to the tones' peak
    const double floorDb = 20.0 * std::log10 (std::max (before, 1e-12) / 0.5);
    const bool ok = clickDb < -120.0;
    std::cout << (ok ? "ok    " : "FAIL  ") << "EQ automation: a 12 dB jump leaves " << juce::String (clickDb, 1)
              << " dB above 5 kHz (steady: " << juce::String (floorDb, 1) << " dB; limit -120 dB)\n";
    return ok;
}

// No control clicks when it jumps: 60 Hz and 200 Hz tones at -18 dBFS each through the whole
// plugin while one control jumps at a block boundary. Above 5 kHz, nothing from the jump on may
// reach -100 dB against the tones (the steady chain shows -108 to -128 dB there). Left out:
// Input Gain, the EQ low shelf and the limiter's own controls, whose jumps change how hard the
// tones hit Character and the limiter, which then react as they would to music.
bool controlsDontClick()
{
    struct Jump { const char* name; std::vector<std::pair<const char*, float>> base; const char* id; float to; };
    const std::vector<Jump> jumps {
        { "Output Gain", {}, params::outputGain, -6.0f },
        { "EQ Mid", { { params::eqMid, 6.0f } }, params::eqMid, -6.0f },
        { "EQ High", { { params::eqHigh, -6.0f } }, params::eqHigh, 6.0f },
        { "Character", { { params::character, 0.0f } }, params::character, 1.0f },
        { "Limiter Mode", {}, params::limiterMode, 1.0f },
        { "Oversampling", {}, params::oversampling, 0.0f },
        { "EQ bypass", { { params::eqLow, 6.0f } }, params::eqBypass, 1.0f },
        { "Character bypass", {}, params::characterBypass, 1.0f },
        { "Bypass", {}, params::bypass, 1.0f },
        { "Match Loudness", {}, params::matchLoudness, 1.0f },
    };
    const double a = std::pow (10.0, -18.0 / 20.0);
    const int jumpAt = 24 * blockSize, total = 64 * blockSize;
    double worst = -1000.0;
    juce::String worstName;
    for (const auto& j : jumps)
    {
        GoodKnobProcessor proc;
        auto set = [&proc] (const char* id, float v) { auto* p = proc.apvts.getParameter (id); p->setValueNotifyingHost (p->convertTo0to1 (v)); };
        for (auto [id, v] : j.base) set (id, v);
        proc.prepareToPlay (sampleRate, blockSize);
        juce::AudioBuffer<float> block (2, blockSize);
        juce::MidiBuffer midi;
        HighPass hp;
        double peak = 0.0;
        for (int start = 0; start < total; start += blockSize)
        {
            if (start == jumpAt) set (j.id, j.to);
            for (int i = 0; i < blockSize; ++i)
            {
                const double t = (start + i) / sampleRate;
                const auto x = (float) (a * std::sin (2.0 * juce::MathConstants<double>::pi * 60.0 * t)
                                        + a * std::sin (2.0 * juce::MathConstants<double>::pi * 200.0 * t));
                block.setSample (0, i, x);
                block.setSample (1, i, x);
            }
            proc.processBlock (block, midi);
            for (int i = 0; i < blockSize; ++i)
            {
                const double y = std::abs (hp.run (block.getSample (0, i)));
                if (start >= jumpAt) peak = std::max (peak, y);
            }
        }
        const double peakDb = 20.0 * std::log10 (std::max (peak, 1e-12) / (2.0 * a));
        if (peakDb > worst) { worst = peakDb; worstName = j.name; }
    }
    const bool ok = worst < -100.0;
    std::cout << (ok ? "ok    " : "FAIL  ") << "no clicks: " << (int) jumps.size() << " controls jumped, the loudest above 5 kHz ("
              << worstName << ") at " << juce::String (worst, 1) << " dB (limit -100 dB)\n";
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
        failed += eqAutomation() ? 0 : 1;
        failed += controlsDontClick() ? 0 : 1;
        failed += presetsLoad (input) ? 0 : 1;
        failed += oldSessionsKeepTheirSound() ? 0 : 1;
    }
    return failed == 0 ? 0 : 1;
}
