#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "Parameters.h"
#include "dsp/Character.h"
#include "dsp/Limiter.h"
#include "dsp/ThreeBandEq.h"

// Signal flow (EQ / bypass path / limiter fitted; Character and the stage order with
// Character active still to be confirmed): input gain -> EQ -> Character -> Limiter -> output gain
class GoodKnobProcessor final : public juce::AudioProcessor
{
public:
    GoodKnobProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // Written by the audio thread, read and reset by the editor's timer.
    struct Meters
    {
        std::atomic<float> inPeak[2] { 0.0f, 0.0f }, outPeak[2] { 0.0f, 0.0f }; // linear, L/R sample peak since last read
        std::atomic<float> grLow { 0.0f }, grMid { 0.0f }, grHigh { 0.0f }, grLimiter { 0.0f }; // dB, >= 0
    } meters;

    // Editor scale (1.0 = 960x600), saved with the state, not automatable.
    float editorScale = 1.0f;

private:
    std::atomic<float>* param (const char* id) { return apvts.getRawParameterValue (id); }

    std::atomic<float>* inputGain = param (params::inputGain);
    std::atomic<float>* outputGain = param (params::outputGain);
    std::atomic<float>* eqLow = param (params::eqLow);
    std::atomic<float>* eqMid = param (params::eqMid);
    std::atomic<float>* eqHigh = param (params::eqHigh);
    std::atomic<float>* eqBypass = param (params::eqBypass);
    std::atomic<float>* character = param (params::character);
    std::atomic<float>* characterBypass = param (params::characterBypass);
    std::atomic<float>* limiterDrive = param (params::limiterDrive);
    std::atomic<float>* limiterBypass = param (params::limiterBypass);

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> inGain { 1.0f }, outGain { 1.0f };
    ThreeBandEq eq;
    Character characterStage;
    TruePeakLimiter limiter;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GoodKnobProcessor)
};
