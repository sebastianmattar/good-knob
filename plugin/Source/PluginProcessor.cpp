#include "PluginProcessor.h"
#include "PluginEditor.h"

GoodKnobProcessor::GoodKnobProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "GoodKnob", params::createLayout())
{
    // some hosts read the latency before they call prepareToPlay: report the 48 kHz value
    characterStage.prepare (48000.0, chunkSize);
    limiter.prepare (48000.0);
    cleanLimiter.prepare (48000.0);
    setLatencySamples (characterStage.getLatency() + limiterLatency());
}

void GoodKnobProcessor::prepareToPlay (double sampleRate, int /*samplesPerBlock*/)
{
    inGain.reset (sampleRate, 0.02);
    outGain.reset (sampleRate, 0.02);
    inGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (inputGain->load()));
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (outputGain->load()));

    eq.prepare (sampleRate);
    eqFade.prepare (sampleRate, eqBypass->load() >= 0.5f);
    characterStage.prepare (sampleRate, chunkSize);
    characterStage.setAmount (character->load());
    characterStage.setBypass (characterBypass->load() >= 0.5f);
    characterStage.setOversampling (oversample());
    limiter.prepare (sampleRate);
    limiter.setDrive (limiterDrive->load());
    limiter.setBypass (limiterBypass->load() >= 0.5f);
    cleanLimiter.prepare (sampleRate);
    cleanLimiter.setDrive (limiterDrive->load());
    cleanLimiter.setBypass (limiterBypass->load() >= 0.5f);
    heardMode = cleanMode() ? 1 : 0;
    pendingMode = -1;
    warmExtra = (int) std::lround (0.05 * sampleRate);   // lets the new mode's slow stage settle
    modeFade.prepare (sampleRate, heardMode == 1);
    for (auto [pad, own] : { std::pair { &fittedPad, limiter.getLatency() }, std::pair { &cleanPad, cleanLimiter.getLatency() } })
    {
        const int extra = limiterLatency() - own;
        pad->prepare ({ sampleRate, (juce::uint32) chunkSize, 2 });
        pad->setMaximumDelayInSamples (std::max (extra, 1));
        pad->setDelay ((float) extra);
        pad->reset();
    }

    const int latency = characterStage.getLatency() + limiterLatency();
    hostDelay.prepare ({ sampleRate, (juce::uint32) chunkSize, 2 });
    hostDelay.setMaximumDelayInSamples (characterStage.maxLatency() + limiterLatency());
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
        cleanLimiter.reset();
        fittedPad.reset();
        cleanPad.reset();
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

void GoodKnobProcessor::applyGain (juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative>& smoothed,
                                   float db, float* left, float* right, int n)
{
    smoothed.setTargetValue (juce::Decibels::decibelsToGain (db));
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
    if (const int latency = characterStage.getLatency() + limiterLatency(); latency != reportedLatency)
    {
        // oversampling just switched (while Character's output was faded out)
        reportedLatency = latency;
        hostDelay.setDelay ((float) latency);
        setLatencySamples (latency);
    }
    // limiter: the selected mode runs, delayed to the longer of the two latencies. On a switch
    // the other mode starts fresh alongside it; once its output is valid the two crossfade,
    // and when the fade has settled the old one stops.
    const float drive = limiterDrive->load();
    const bool limiterOff = limiterBypass->load() >= 0.5f;
    const int want = cleanMode() ? 1 : 0;
    if (pendingMode < 0 && want != heardMode)
    {
        pendingMode = want;
        startLimiter (want, drive, limiterOff);
        warmLeft = limiterLatency() + warmExtra;
    }
    else if (pendingMode >= 0 && warmLeft > 0 && want == heardMode)
        pendingMode = -1;   // switched back before the fade began
    float* clean[] = { scratch.getWritePointer (4), scratch.getWritePointer (5) };
    std::copy (left, left + n, clean[0]);
    std::copy (right, right + n, clean[1]);
    float* fitted[] = { left, right };
    juce::dsp::AudioBlock<float> fittedBlock (fitted, 2, (size_t) n), cleanBlock (clean, 2, (size_t) n);
    if (heardMode == 0 || pendingMode == 0)
    {
        limiter.process (left, right, n, drive, limiterOff);
        fittedPad.process (juce::dsp::ProcessContextReplacing<float> (fittedBlock));
    }
    if (heardMode == 1 || pendingMode == 1)
    {
        cleanLimiter.process (clean[0], clean[1], n, drive, limiterOff);
        cleanPad.process (juce::dsp::ProcessContextReplacing<float> (cleanBlock));
    }
    const bool fading = pendingMode >= 0 && warmLeft <= 0;
    modeFade.setTarget ((fading ? want : heardMode) == 1);
    modeFade.apply (left, right, clean[0], clean[1], n);
    if (pendingMode >= 0)
    {
        if (fading && modeFade.settled())
        {
            if (modeFade.target() == (pendingMode == 1))
                heardMode = pendingMode;
            pendingMode = -1;
        }
        warmLeft -= n;
    }

    // gain-reduction meters: the largest reduction since the window last read them, of the
    // stages being heard
    const bool heard = ! hostFade.target();
    if (heard && characterBypass->load() < 0.5f)
    {
        const auto gr = characterStage.gainReductionDb();
        raise (meters.grLow, gr[0]); raise (meters.grMid, gr[1]); raise (meters.grHigh, gr[2]);
    }
    if (heard && limiterBypass->load() < 0.5f)
        raise (meters.grLimiter, heardMode == 1 ? cleanLimiter.gainReductionDb() : limiter.gainReductionDb());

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
        if (const float mix = matchMix.getNextValue(); mix > 0.0f)
        {
            const float g = (float) std::exp (matchDb * mix * (std::log (10.0) / 20.0));
            left[i] *= g;
            right[i] *= g;
        }
    }
    meters.matchDb.store ((float) matchDb * matchMix.getCurrentValue(), std::memory_order_relaxed);
}

// A limiter mode that wasn't running starts from silence, at the current drive and bypass.
void GoodKnobProcessor::startLimiter (int mode, float drive, bool bypassed)
{
    if (mode == 0)
    {
        limiter.reset(); limiter.setDrive (drive); limiter.setBypass (bypassed);
        fittedPad.reset();
    }
    else
    {
        cleanLimiter.reset(); cleanLimiter.setDrive (drive); cleanLimiter.setBypass (bypassed);
        cleanPad.reset();
    }
}

namespace
{
// What a compare slot holds: the sound's settings, not oversampling, Match Loudness or Bypass.
constexpr const char* slotParams[] = { params::inputGain, params::outputGain, params::eqLow, params::eqMid, params::eqHigh,
                                       params::eqBypass, params::character, params::characterBypass, params::limiterDrive,
                                       params::limiterBypass, params::limiterMode };
const juce::Identifier slotType ("CompareSlot"), slotProperty ("compareSlot");
} // namespace

juce::ValueTree GoodKnobProcessor::captureSlot()
{
    juce::ValueTree t (slotType);
    for (auto* id : slotParams) t.setProperty (id, param (id)->load(), nullptr);
    return t;
}

// as gestures, so the host records the change like a move of each control (but the undo
// history doesn't: the switch is one step of its own)
void GoodKnobProcessor::applySlot (const juce::ValueTree& t)
{
    const SettingsHistory::Replaying replaying (history);
    for (auto* id : slotParams)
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

juce::AudioProcessorEditor* GoodKnobProcessor::createEditor()
{
    return new GoodKnobEditor (*this);
}

void GoodKnobProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("editorScale", editorScale, nullptr);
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
        editorScale = juce::jlimit (0.75f, 2.0f, (float) state.getProperty ("editorScale", 1.0f));
        {
            const juce::ScopedLock sl (slotLock);
            slot = juce::jlimit (0, 1, (int) state.getProperty (slotProperty, 0));
            storedSlot = state.getChildWithName (slotType).createCopy();
        }
        state.removeChild (state.getChildWithName (slotType), nullptr);
        apvts.replaceState (state);
        history.clearLater();   // the steps were of another state
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GoodKnobProcessor();
}
