#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "History.h"
#include "Parameters.h"
#include "dsp/BypassFade.h"
#include "dsp/Character.h"
#include "dsp/CleanLimiter.h"
#include "dsp/Loudness.h"
#include "dsp/Limiter.h"
#include "dsp/ThreeBandEq.h"

// Signal flow: input gain -> EQ -> Character -> Limiter -> output gain -> Match Loudness.
// Every stage's bypass, and the whole plugin's (the Bypass parameter, which hosts use as their
// bypass), crossfades over 20 ms to that stage's input delayed by its latency. The Out meters
// measure what leaves the plugin, so while it is bypassed they show the input. The limiter has two modes, the fitted one and Clean, both delayed to the longer
// latency. Only the selected one runs; on a switch the other starts fresh, runs until its
// output is valid, and then the two crossfade, so switching doesn't click and the latency
// doesn't change.
class GoodKnobProcessor final : public juce::AudioProcessor
{
public:
    GoodKnobProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    // the whole plugin's bypass: the input delayed by the latency, crossfaded like the stage
    // bypasses. Hosts switch the parameter; a host that bypasses by calling
    // processBlockBypassed instead gets the same.
    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParameter; }
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlockBypassed;
    // a host's transport reset: the DSP state is cleared at the start of the next block
    void reset() override { resetPending.store (true); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    // after the input stops, the latency plays out and the crossover filters ring briefly
    double getTailLengthSeconds() const override
    {
        return (getSampleRate() > 0.0 ? getLatencySamples() / getSampleRate() : 0.0) + 0.05;
    }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // Undo and redo of what is changed in the window: every setting but Bypass and Match
    // Loudness (which are for listening), and the A/B switches and copies.
    SettingsHistory history { apvts, { params::inputGain, params::outputGain, params::eqLow, params::eqMid, params::eqHigh,
                                       params::eqBypass, params::character, params::characterBypass, params::limiterDrive,
                                       params::limiterBypass, params::limiterMode, params::oversampling } };

    // Written by the audio thread, read and reset by the editor's timer.
    struct Meters
    {
        std::atomic<float> inPeak[2] { 0.0f, 0.0f }, outPeak[2] { 0.0f, 0.0f }; // linear, L/R sample peak since last read
        std::atomic<float> grLow { 0.0f }, grMid { 0.0f }, grHigh { 0.0f }, grLimiter { 0.0f }; // dB >= 0, largest since last read
        std::atomic<float> outTruePeak { 0.0f };   // linear, the output's largest true peak since last read
        std::atomic<float> inLufs { -HUGE_VALF }, outLufs { -HUGE_VALF };             // short-term loudness (3 s), LUFS, latest
        std::atomic<float> inIntegrated { -HUGE_VALF }, outIntegrated { -HUGE_VALF }; // integrated loudness, LUFS, latest
        std::atomic<int> restarts { 0 };           // counts the restarts of the measurement
        std::atomic<float> matchDb { 0.0f };       // Match Loudness's correction as heard now, dB <= 0
    } meters;
    // Integrated loudness is measured from the start of playback; this starts it again now
    // (with the true peak, which the window holds).
    void restartMeasurement() { restartPending.store (true); }

    // A/B compare, from the message thread: two sets of the sound's settings. The parameters
    // hold the selected slot; the other is stored. Oversampling and Match Loudness belong to
    // neither: they stay as set while you switch.
    int compareSlot() const { const juce::ScopedLock sl (slotLock); return slot; }
    void selectCompareSlot (int);   // both undoable
    void copyToOtherSlot();         // the other slot becomes a copy of this one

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
    std::atomic<float>* limiterMode = param (params::limiterMode);
    std::atomic<float>* oversampling = param (params::oversampling);
    std::atomic<float>* matchLoudness = param (params::matchLoudness);
    std::atomic<float>* bypass = param (params::bypass);
    juce::AudioProcessorParameter* bypassParameter = apvts.getParameter (params::bypass);

    void process (juce::AudioBuffer<float>& buffer, bool hostBypassed);   // hostBypassed: from processBlockBypassed
    void processChunk (float* left, float* right, int n);
    void applyMatch (float* left, float* right, const float* dryLeft, const float* dryRight, int n);
    void applyGain (juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative>& smoothed, float db, float* left, float* right, int n);

    // Blocks are processed in chunks of at most this many samples (the stages' scratch size).
    static constexpr int chunkSize = 1024;
    juce::AudioBuffer<float> scratch { 6, chunkSize }; // EQ dry L/R, host-bypass dry L/R, Clean limiter L/R

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> inGain { 1.0f }, outGain { 1.0f };
    BypassFade eqFade, hostFade;   // hostFade: the whole plugin's bypass
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> hostDelay;
    std::atomic<bool> resetPending { false };
    bool firstBlock = true;
    ThreeBandEq eq;
    Character characterStage;
    TruePeakLimiter limiter;
    CleanLimiter cleanLimiter;
    BypassFade modeFade; // "bypassed" = Clean
    using PadDelay = juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None>;
    PadDelay fittedPad, cleanPad; // each limiter's output delayed to the longer of the two latencies
    int limiterLatency() const { return std::max (limiter.getLatency(), cleanLimiter.getLatency()); }
    bool cleanMode() const { return limiterMode->load() >= 0.5f; }
    bool oversample() const { return oversampling->load() >= 0.5f; }
    int reportedLatency = 0;   // what the host was last told; Character's changes with oversampling
    void startLimiter (int mode, float drive, bool bypassed);
    int heardMode = 0, pendingMode = -1;   // 0 = Fitted, 1 = Clean; pending = warming up or fading in
    int warmLeft = 0, warmExtra = 2400;    // samples until the pending mode's output is valid

    // Match Loudness: the input (as the bypass plays it) and the output are measured
    // alike; the output is turned down by the difference, never up, gliding over about a second.
    // The switch itself crossfades in 20 ms, so on/off compares at once.
    bs1770::ShortTermLoudness dryLoudness, wetLoudness, outLoudness;   // input, output before and after the match
    bs1770::TruePeakMeter outTruePeak;
    double matchTarget = 0.0, matchDb = 0.0, matchGlide = 0.0;       // dB, dB, one-pole coefficient
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> matchMix { 0.0f };

    bs1770::IntegratedLoudness inIntegrated, outIntegrated;
    std::atomic<bool> restartPending { false };
    bool wasPlaying = false;
    void restartIntegrated();

    juce::CriticalSection slotLock;
    int slot = 0;
    juce::ValueTree storedSlot;   // the other slot; invalid until the first switch
    juce::ValueTree captureSlot();
    void applySlot (const juce::ValueTree&);
    void switchSlot (int);
    struct SlotSwitch;   // the undoable switch and copy
    struct SlotCopy;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GoodKnobProcessor)
};
