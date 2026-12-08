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
    limiter.prepare (sampleRate);
    limiter.setDrive (limiterDrive->load());
    limiter.setBypass (limiterBypass->load() >= 0.5f);
    cleanLimiter.prepare (sampleRate);
    cleanLimiter.setDrive (limiterDrive->load());
    cleanLimiter.setBypass (limiterBypass->load() >= 0.5f);
    modeFade.prepare (sampleRate, cleanMode());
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
    hostDelay.setMaximumDelayInSamples (latency);
    hostDelay.setDelay ((float) latency);
    hostDelay.reset();
    hostFade.prepare (sampleRate, false);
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

    if (resetPending.exchange (false))
    {
        eq.reset();
        characterStage.reset();
        limiter.reset();
        cleanLimiter.reset();
        fittedPad.reset();
        cleanPad.reset();
        hostDelay.reset();
    }
    // the host's bypass state is known only from which process call it makes
    if (std::exchange (firstBlock, false))
        hostFade.jumpTo (hostBypassed);
    else
        hostFade.setTarget (hostBypassed);

    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);
    for (int start = 0; start < n; start += chunkSize)
        processChunk (left + start, right + start, std::min (chunkSize, n - start));

    const auto gr = characterStage.gainReductionDb();
    meters.grLow.store (characterBypass->load() >= 0.5f ? 0.0f : gr[0], std::memory_order_relaxed);
    meters.grMid.store (characterBypass->load() >= 0.5f ? 0.0f : gr[1], std::memory_order_relaxed);
    meters.grHigh.store (characterBypass->load() >= 0.5f ? 0.0f : gr[2], std::memory_order_relaxed);
    const float limiterGr = cleanMode() ? cleanLimiter.gainReductionDb() : limiter.gainReductionDb();
    meters.grLimiter.store (limiterBypass->load() >= 0.5f ? 0.0f : juce::jmax (0.0f, limiterGr), std::memory_order_relaxed);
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

    auto peakOf = [&] { return juce::jmax (juce::FloatVectorOperations::findMaximum (left, n),
                                           juce::FloatVectorOperations::findMaximum (right, n),
                                           -juce::FloatVectorOperations::findMinimum (left, n),
                                           -juce::FloatVectorOperations::findMinimum (right, n)); };
    auto raise = [] (std::atomic<float>& a, float v) { if (v > a.load (std::memory_order_relaxed)) a.store (v, std::memory_order_relaxed); };
    raise (meters.inPeak, peakOf());

    // EQ (no latency): it always runs, and its bypass crossfades to its input
    float* eqDry[] = { scratch.getWritePointer (0), scratch.getWritePointer (1) };
    std::copy (left, left + n, eqDry[0]);
    std::copy (right, right + n, eqDry[1]);
    eq.process (left, right, n, eqLow->load(), eqMid->load(), eqHigh->load());
    eqFade.setTarget (eqBypass->load() >= 0.5f);
    eqFade.apply (left, right, eqDry[0], eqDry[1], n);

    characterStage.process (left, right, n, character->load(), characterBypass->load() >= 0.5f);
    // limiter: both modes on the same input, each delayed to the longer latency, crossfaded
    float* clean[] = { scratch.getWritePointer (4), scratch.getWritePointer (5) };
    std::copy (left, left + n, clean[0]);
    std::copy (right, right + n, clean[1]);
    const float drive = limiterDrive->load();
    const bool limiterOff = limiterBypass->load() >= 0.5f;
    limiter.process (left, right, n, drive, limiterOff);
    cleanLimiter.process (clean[0], clean[1], n, drive, limiterOff);
    float* fitted[] = { left, right };
    juce::dsp::AudioBlock<float> fittedBlock (fitted, 2, (size_t) n), cleanBlock (clean, 2, (size_t) n);
    fittedPad.process (juce::dsp::ProcessContextReplacing<float> (fittedBlock));
    cleanPad.process (juce::dsp::ProcessContextReplacing<float> (cleanBlock));
    modeFade.setTarget (cleanMode());
    modeFade.apply (left, right, clean[0], clean[1], n);

    applyGain (outGain, outputGain->load(), left, right, n);
    raise (meters.outPeak, peakOf());

    hostFade.apply (left, right, hostDry[0], hostDry[1], n);
}

juce::AudioProcessorEditor* GoodKnobProcessor::createEditor()
{
    return new GoodKnobEditor (*this);
}

void GoodKnobProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("editorScale", editorScale, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void GoodKnobProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes); xml && xml->hasTagName (apvts.state.getType()))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        editorScale = juce::jlimit (0.75f, 2.0f, (float) state.getProperty ("editorScale", 1.0f));
        apvts.replaceState (state);
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GoodKnobProcessor();
}
