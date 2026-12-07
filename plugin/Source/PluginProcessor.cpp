#include "PluginProcessor.h"
#include "PluginEditor.h"

GoodKnobProcessor::GoodKnobProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "GoodKnob", params::createLayout())
{
}

void GoodKnobProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    inGain.reset (sampleRate, 0.02);
    outGain.reset (sampleRate, 0.02);
    inGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (inputGain->load()));
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (outputGain->load()));

    eq.prepare (sampleRate);
    characterStage.prepare (sampleRate, samplesPerBlock);
    limiter.prepare (sampleRate);
    limiter.setDrive (limiterDrive->load());
    setLatencySamples (characterStage.getLatency() + limiter.getLatency());
}

bool GoodKnobProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void GoodKnobProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || n == 0)
        return;

    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);

    auto applyGain = [&] (auto& smoothed, float db)
    {
        smoothed.setTargetValue (juce::Decibels::decibelsToGain (db));
        for (int i = 0; i < n; ++i)
        {
            const float g = smoothed.getNextValue();
            left[i] *= g;
            right[i] *= g;
        }
    };

    applyGain (inGain, inputGain->load());

    auto peakOf = [&] { return juce::jmax (juce::FloatVectorOperations::findMaximum (left, n),
                                           juce::FloatVectorOperations::findMaximum (right, n),
                                           -juce::FloatVectorOperations::findMinimum (left, n),
                                           -juce::FloatVectorOperations::findMinimum (right, n)); };
    auto raise = [] (std::atomic<float>& a, float v) { if (v > a.load (std::memory_order_relaxed)) a.store (v, std::memory_order_relaxed); };
    raise (meters.inPeak, peakOf());

    if (eqBypass->load() < 0.5f)
        eq.process (left, right, n, eqLow->load(), eqMid->load(), eqHigh->load());

    characterStage.process (buffer, character->load(), characterBypass->load() >= 0.5f);
    limiter.process (left, right, n, limiterDrive->load(), limiterBypass->load() >= 0.5f);

    applyGain (outGain, outputGain->load());

    raise (meters.outPeak, peakOf());
    const auto gr = characterStage.gainReductionDb();
    meters.grLow.store (characterBypass->load() >= 0.5f ? 0.0f : gr[0], std::memory_order_relaxed);
    meters.grMid.store (characterBypass->load() >= 0.5f ? 0.0f : gr[1], std::memory_order_relaxed);
    meters.grHigh.store (characterBypass->load() >= 0.5f ? 0.0f : gr[2], std::memory_order_relaxed);
    meters.grLimiter.store (limiterBypass->load() >= 0.5f ? 0.0f : juce::jmax (0.0f, limiter.gainReductionDb()), std::memory_order_relaxed);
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
