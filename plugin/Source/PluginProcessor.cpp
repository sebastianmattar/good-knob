#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
// A compare slot (and a preset) holds the sound's settings: params::soundSettings.
const juce::Identifier slotType ("CompareSlot"), slotProperty ("compareSlot");

// The saved state's version. 0.1.0 and 0.2.0 saved none: that is version 1. A state from an
// older version passes through each step after its own, in order, before it loads, so a
// session always sounds as it did when it was saved. A step never assumes the one before ran
// on a state of exactly its version: states from builds between releases load through it too.
const juce::Identifier versionProperty ("stateVersion");

// 1 -> 2 (0.3.0): the Fitted mode's ceiling came, on by default. A session from before it
// loads without it, in both compare slots.
void ceilingOff (juce::ValueTree& state)
{
    if (! state.getChildWithProperty ("id", params::limiterCeiling).isValid())
    {
        juce::ValueTree p ("PARAM");
        p.setProperty ("id", params::limiterCeiling, nullptr);
        p.setProperty ("value", 0.0f, nullptr);
        state.appendChild (p, nullptr);
    }
    if (auto stored = state.getChildWithName (slotType); stored.isValid() && ! stored.hasProperty (params::limiterCeiling))
        stored.setProperty (params::limiterCeiling, 0.0f, nullptr);
}

// migrations[k] takes a state from version k + 1 to k + 2.
constexpr void (*migrations[]) (juce::ValueTree&) = { ceilingOff };
constexpr int stateVersion = (int) std::size (migrations) + 1;
} // namespace

GoodKnobProcessor::GoodKnobProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "GoodKnob", params::createLayout())
{
    for (int i = 0; i < getNumPrograms(); ++i)
    {
        const auto t = presetSlot (i);
        auto& v = presetValues.emplace_back();
        for (auto* id : params::soundSettings) v.push_back ((float) t[id]);
    }
    // some hosts read the latency before they call prepareToPlay: report the 48 kHz value
    characterStage.prepare (48000.0, chunkSize);
    limiter.prepare (48000.0, chunkSize, limiterSettings());
    setLatencySamples (characterStage.getLatency() + limiter.getLatency());
}

void GoodKnobProcessor::prepareToPlay (double sampleRate, int /*samplesPerBlock*/)
{
    inGain.reset (sampleRate, 0.02);
    outGain.reset (sampleRate, 0.02);
    inGain.setCurrentAndTargetValue (inputGain->load());
    outGain.setCurrentAndTargetValue (outputGain->load());

    eq.prepare (sampleRate);
    eqFade.prepare (sampleRate, eqBypass->load() >= 0.5f);
    characterStage.prepare (sampleRate, chunkSize);
    characterStage.setAmount (character->load());
    characterStage.setBypass (characterBypass->load() >= 0.5f);
    characterStage.setOversampling (oversample());
    limiter.prepare (sampleRate, chunkSize, limiterSettings());

    const int latency = characterStage.getLatency() + limiter.getLatency();
    hostDelay.prepare ({ sampleRate, (juce::uint32) chunkSize, 2 });
    hostDelay.setMaximumDelayInSamples (characterStage.maxLatency() + limiter.getLatency());
    hostDelay.setDelay ((float) latency);
    reportedLatency = latency;
    hostDelay.reset();
    hostFade.prepare (sampleRate, false);
    for (auto* m : { &dryLoudness, &wetLoudness, &outLoudness }) m->prepare (sampleRate);
    outTruePeak.reset();
    matchTarget = matchDb = 0.0;
    matchGlide = 1.0 - std::exp (-1.0 / sampleRate);   // 1 s time constant
    matchMix.reset (sampleRate, 0.02);
    matchMix.setCurrentAndTargetValue (matchLoudness->load() >= 0.5f ? 1.0f : 0.0f);
    firstBlock = true;
    resetPending.store (false);
    setLatencySamples (latency);
}

bool GoodKnobProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void GoodKnobProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    process (buffer, false);
}

void GoodKnobProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    process (buffer, true);
}

void GoodKnobProcessor::process (juce::AudioBuffer<float>& buffer, bool hostBypassed)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || n == 0)
        return;

    // integrated loudness measures from the start of playback, or from a click on the readouts
    bool playing = false;
    if (auto* head = getPlayHead())
        if (const auto position = head->getPosition())
            playing = position->getIsPlaying();
    if ((playing && ! wasPlaying) || restartPending.exchange (false))
        restartIntegrated();
    wasPlaying = playing;

    if (resetPending.exchange (false))
    {
        eq.reset();
        characterStage.reset();
        limiter.reset();
        hostDelay.reset();
        for (auto* m : { &dryLoudness, &wetLoudness, &outLoudness }) m->reset();
        outTruePeak.reset();
    }
    // bypassed by the parameter, or by a host that calls processBlockBypassed
    const bool bypassed = hostBypassed || bypass->load() >= 0.5f;
    if (std::exchange (firstBlock, false))
        hostFade.jumpTo (bypassed);
    else
        hostFade.setTarget (bypassed);

    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);
    for (int start = 0; start < n; start += chunkSize)
        processChunk (left + start, right + start, std::min (chunkSize, n - start));
}

void GoodKnobProcessor::applyGain (GainGlide<float>& smoothed, float db, float* left, float* right, int n)
{
    smoothed.setTargetValue (db);
    for (int i = 0; i < n; ++i)
    {
        const float g = smoothed.getNextValue();
        left[i] *= g;
        right[i] *= g;
    }
}

void GoodKnobProcessor::processChunk (float* left, float* right, int n)
{
    // the host-bypass path: the input, delayed by the whole latency
    float* hostDry[] = { scratch.getWritePointer (2), scratch.getWritePointer (3) };
    std::copy (left, left + n, hostDry[0]);
    std::copy (right, right + n, hostDry[1]);
    juce::dsp::AudioBlock<float> hostBlock (hostDry, 2, (size_t) n);
    hostDelay.process (juce::dsp::ProcessContextReplacing<float> (hostBlock));

    applyGain (inGain, inputGain->load(), left, right, n);

    auto peakOf = [n] (const float* x) { const auto r = juce::FloatVectorOperations::findMinAndMax (x, n);
                                         return juce::jmax (r.getEnd(), -r.getStart()); };
    auto raise = [] (std::atomic<float>& a, float v) { if (v > a.load (std::memory_order_relaxed)) a.store (v, std::memory_order_relaxed); };
    raise (meters.inPeak[0], peakOf (left));
    raise (meters.inPeak[1], peakOf (right));

    // EQ (no latency): it always runs, and its bypass crossfades to its input
    float* eqDry[] = { scratch.getWritePointer (0), scratch.getWritePointer (1) };
    std::copy (left, left + n, eqDry[0]);
    std::copy (right, right + n, eqDry[1]);
    eq.process (left, right, n, eqLow->load(), eqMid->load(), eqHigh->load());
    eqFade.setTarget (eqBypass->load() >= 0.5f);
    eqFade.apply (left, right, eqDry[0], eqDry[1], n);

    characterStage.process (left, right, n, character->load(), characterBypass->load() >= 0.5f, oversample());
    if (const int latency = characterStage.getLatency() + limiter.getLatency(); latency != reportedLatency)
    {
        // oversampling just switched (while Character's output was faded out)
        reportedLatency = latency;
        hostDelay.setDelay ((float) latency);
        setLatencySamples (latency);
    }
    limiter.process (left, right, n, limiterSettings());

    // gain-reduction meters: the largest reduction since the window last read them, of the
    // stages being heard
    const bool heard = ! hostFade.target();
    if (heard && characterBypass->load() < 0.5f)
    {
        const auto gr = characterStage.gainReductionDb();
        raise (meters.grLow, gr[0]); raise (meters.grMid, gr[1]); raise (meters.grHigh, gr[2]);
    }
    if (heard && limiterBypass->load() < 0.5f)
        raise (meters.grLimiter, limiter.gainReductionDb());

    applyGain (outGain, outputGain->load(), left, right, n);
    applyMatch (left, right, hostDry[0], hostDry[1], n);
    hostFade.apply (left, right, hostDry[0], hostDry[1], n);

    // the Out meters: what leaves the plugin
    raise (meters.outPeak[0], peakOf (left));
    raise (meters.outPeak[1], peakOf (right));
    float truePeak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        outLoudness.push (left[i], right[i]);
        truePeak = juce::jmax (truePeak, (float) outTruePeak.push (left[i], right[i]));
    }
    raise (meters.outTruePeak, truePeak);
    if (outLoudness.takeUpdate())
    {
        meters.outLufs.store ((float) outLoudness.lufs(), std::memory_order_relaxed);
        outIntegrated.add (outLoudness.momentaryMeanSquare());
        meters.outIntegrated.store ((float) outIntegrated.lufs(), std::memory_order_relaxed);
    }
}

void GoodKnobProcessor::restartIntegrated()
{
    inIntegrated.reset();
    outIntegrated.reset();
    meters.inIntegrated.store (-HUGE_VALF, std::memory_order_relaxed);
    meters.outIntegrated.store (-HUGE_VALF, std::memory_order_relaxed);
    meters.restarts.fetch_add (1, std::memory_order_relaxed);
}

void GoodKnobProcessor::applyMatch (float* left, float* right, const float* dryLeft, const float* dryRight, int n)
{
    matchMix.setTargetValue (matchLoudness->load() >= 0.5f ? 1.0f : 0.0f);
    for (int i = 0; i < n; ++i)
    {
        dryLoudness.push (dryLeft[i], dryRight[i]);
        wetLoudness.push (left[i], right[i]);
        const bool wetBlock = wetLoudness.takeUpdate(), dryBlock = dryLoudness.takeUpdate();   // they keep step
        if (dryBlock)   // the In readouts: the input, as the bypass plays it
        {
            meters.inLufs.store ((float) dryLoudness.lufs(), std::memory_order_relaxed);
            inIntegrated.add (dryLoudness.momentaryMeanSquare());
            meters.inIntegrated.store ((float) inIntegrated.lufs(), std::memory_order_relaxed);
        }
        if (wetBlock && dryBlock)
        {
            // held through silence, where loudness says nothing
            const double dry = dryLoudness.lufs(), wet = wetLoudness.lufs();
            if (dry > -70.0 && wet > -70.0)
                matchTarget = juce::jlimit (-24.0, 0.0, dry - wet);
        }
        matchDb += (matchTarget - matchDb) * matchGlide;
        if (const auto mix = (float) matchMix.getNextValue(); mix > 0.0f)
        {
            const float g = (float) std::exp (matchDb * mix * (std::log (10.0) / 20.0));
            left[i] *= g;
            right[i] *= g;
        }
    }
    meters.matchDb.store ((float) (matchDb * matchMix.getCurrentValue()), std::memory_order_relaxed);
}

juce::ValueTree GoodKnobProcessor::captureSlot()
{
    juce::ValueTree t (slotType);
    for (auto* id : params::soundSettings) t.setProperty (id, param (id)->load(), nullptr);
    return t;
}

// as gestures, so the host records the change like a move of each control (but the undo
// history doesn't: the switch is one step of its own)
void GoodKnobProcessor::applySlot (const juce::ValueTree& t)
{
    const SettingsHistory::Replaying replaying (history);
    for (auto* id : params::soundSettings)
    {
        if (! t.hasProperty (id)) continue;
        auto* p = apvts.getParameter (id);
        const float v = p->convertTo0to1 ((float) t[id]);
        if (juce::approximatelyEqual (v, p->getValue())) continue;
        p->beginChangeGesture();
        p->setValueNotifyingHost (v);
        p->endChangeGesture();
    }
}

void GoodKnobProcessor::switchSlot (int s)
{
    juce::ValueTree other;
    {
        const juce::ScopedLock sl (slotLock);
        if (s == slot) return;
        other = storedSlot;   // invalid the first time: the new slot starts as a copy of this one
        storedSlot = captureSlot();
        slot = s;
    }
    if (other.isValid()) applySlot (other);
}

// Undoing a switch switches back, which restores both sets as they were.
struct GoodKnobProcessor::SlotSwitch final : juce::UndoableAction
{
    SlotSwitch (GoodKnobProcessor& p, int f, int t) : proc (p), from (f), to (t) {}
    bool perform() override { proc.switchSlot (to); return true; }
    bool undo() override { proc.switchSlot (from); return true; }
    GoodKnobProcessor& proc;
    const int from, to;
};

struct GoodKnobProcessor::SlotCopy final : juce::UndoableAction
{
    explicit SlotCopy (GoodKnobProcessor& p) : proc (p) {}
    bool perform() override
    {
        const juce::ScopedLock sl (proc.slotLock);
        replaced = proc.storedSlot;
        proc.storedSlot = proc.captureSlot();
        return true;
    }
    bool undo() override
    {
        const juce::ScopedLock sl (proc.slotLock);
        proc.storedSlot = replaced;
        return true;
    }
    GoodKnobProcessor& proc;
    juce::ValueTree replaced;
};

void GoodKnobProcessor::selectCompareSlot (int s)
{
    const int from = compareSlot();
    if (s == from) return;
    history.perform (std::make_unique<SlotSwitch> (*this, from, s), s == 0 ? "Switch to A" : "Switch to B");
}

void GoodKnobProcessor::copyToOtherSlot()
{
    history.perform (std::make_unique<SlotCopy> (*this), compareSlot() == 0 ? "Copy to B" : "Copy to A");
}

// ---- presets ----

// A preset as a compare slot: its values, and every setting it doesn't list at its default.
juce::ValueTree GoodKnobProcessor::presetSlot (int index) const
{
    juce::ValueTree t (slotType);
    for (auto* id : params::soundSettings)
    {
        auto* p = apvts.getParameter (id);
        t.setProperty (id, p->convertFrom0to1 (p->getDefaultValue()), nullptr);
    }
    for (auto [id, value] : presets::all()[(size_t) index].values)
        t.setProperty (id, value, nullptr);
    return t;
}

int GoodKnobProcessor::matchingPreset() const
{
    for (size_t i = 0; i < presetValues.size(); ++i)
    {
        bool same = true;
        for (size_t k = 0; k < params::soundSettings.size(); ++k)
            same = same && std::abs (apvts.getRawParameterValue (params::soundSettings[k])->load() - presetValues[i][k]) < 1e-4f;
        if (same) return (int) i;
    }
    return -1;
}

void GoodKnobProcessor::setPresetIndex (int index)
{
    currentPreset.store (index);
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

// Undoing a load puts back the settings it replaced, and the preset that was current.
struct GoodKnobProcessor::PresetLoad final : juce::UndoableAction
{
    PresetLoad (GoodKnobProcessor& p, int i) : proc (p), index (i) {}
    bool perform() override
    {
        before = proc.captureSlot();
        beforeIndex = proc.currentPreset.load();
        proc.applySlot (proc.presetSlot (index));
        proc.setPresetIndex (index);
        return true;
    }
    bool undo() override
    {
        proc.applySlot (before);
        proc.setPresetIndex (beforeIndex);
        return true;
    }
    GoodKnobProcessor& proc;
    const int index;
    juce::ValueTree before;
    int beforeIndex = 0;
};

void GoodKnobProcessor::loadPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms())) return;
    history.perform (std::make_unique<PresetLoad> (*this, index), juce::String ("Preset ") + presets::all()[(size_t) index].name);
}

// A host's program change loads on the message thread, after the host's call has returned: a
// preset changes many parameters, which hosts don't all expect from inside their own call. A
// state loaded before then wins, and cancels it.
void GoodKnobProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms())) return;
    if (index == currentPreset.load())
    {
        pendingPreset.store (-1);   // back to the current one before another loaded: nothing to load
        return;
    }
    pendingPreset.store (index);
    triggerAsyncUpdate();
}

void GoodKnobProcessor::handleAsyncUpdate()
{
    if (const int index = pendingPreset.exchange (-1); index >= 0)
        loadPreset (index);
}

const juce::String GoodKnobProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, getNumPrograms()) ? presets::all()[(size_t) index].name : "";
}

juce::AudioProcessorEditor* GoodKnobProcessor::createEditor()
{
    return new GoodKnobEditor (*this);
}

void GoodKnobProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty (versionProperty, stateVersion, nullptr);
    state.setProperty ("editorScale", editorScale, nullptr);
    state.setProperty ("preset", currentPreset.load(), nullptr);
    {
        const juce::ScopedLock sl (slotLock);
        state.setProperty (slotProperty, slot, nullptr);
        if (storedSlot.isValid()) state.appendChild (storedSlot.createCopy(), nullptr);
    }
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void GoodKnobProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes); xml && xml->hasTagName (apvts.state.getType()))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        for (int v = juce::jmax (1, (int) state.getProperty (versionProperty, 1)); v < stateVersion; ++v)
            migrations[v - 1] (state);
        state.setProperty (versionProperty, stateVersion, nullptr);
        editorScale = juce::jlimit (0.75f, 2.0f, (float) state.getProperty ("editorScale", 1.0f));
        // the last preset loaded (sessions from before presets: Default)
        currentPreset.store (juce::jlimit (0, getNumPrograms() - 1, (int) state.getProperty ("preset", 0)));
        {
            const juce::ScopedLock sl (slotLock);
            slot = juce::jlimit (0, 1, (int) state.getProperty (slotProperty, 0));
            storedSlot = state.getChildWithName (slotType).createCopy();
        }
        state.removeChild (state.getChildWithName (slotType), nullptr);
        pendingPreset.store (-1);   // a host's program change asked for before this state: the state wins
        apvts.replaceState (state);
        history.clearLater();   // the steps were of another state
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GoodKnobProcessor();
}
