#include "Parameters.h"

namespace params
{
namespace
{
// Limiter drive knob taper, fitted to the reference: dB = 12 * (e^(k*x) - 1) / (e^k - 1).
constexpr float kLimiterTaper = 0.6289f;

juce::NormalisableRange<float> limiterDriveRange()
{
    return { 0.0f, 12.0f,
             [] (float start, float end, float x)
             { return start + (end - start) * (std::exp (kLimiterTaper * x) - 1.0f) / (std::exp (kLimiterTaper) - 1.0f); },
             [] (float start, float end, float v)
             { return std::log (1.0f + (v - start) / (end - start) * (std::exp (kLimiterTaper) - 1.0f)) / kLimiterTaper; },
             [] (float start, float end, float v) { return juce::jlimit (start, end, v); } };
}

// No unit label: pedalboard appends it to the key ("input_gain_db"), and the reference has none.
juce::AudioParameterFloatAttributes threeDecimals()
{
    return juce::AudioParameterFloatAttributes().withStringFromValueFunction (
        [] (float v, int) { return juce::String (v, 3); });
}

std::unique_ptr<juce::AudioParameterFloat> decibels (const char* id, const char* name, float lo, float hi, float def)
{
    return std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float> { lo, hi, 0.001f }, def, threeDecimals());
}

std::unique_ptr<juce::AudioParameterBool> toggle (const char* id, const char* name, bool on = false)
{
    return std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, on);
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (decibels (inputGain, "Input Gain", -12.0f, 12.0f, 0.0f));
    layout.add (decibels (outputGain, "Output Gain", -12.0f, 12.0f, 0.0f));
    layout.add (decibels (eqLow, "EQ Low Gain", -6.0f, 6.0f, 0.0f));
    layout.add (decibels (eqMid, "EQ Mid Gain", -6.0f, 6.0f, 0.0f));
    layout.add (decibels (eqHigh, "EQ High Gain", -6.0f, 6.0f, 0.0f));
    layout.add (toggle (eqBypass, "EQ Bypass"));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { character, 1 }, "Character", juce::NormalisableRange<float> { 0.0f, 1.0f, 0.001f }, 0.5f,
        threeDecimals()));
    layout.add (toggle (characterBypass, "Character Bypass"));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { limiterDrive, 1 }, "Limiter Input Gain", limiterDriveRange(), 5.0f, threeDecimals()));
    layout.add (toggle (limiterBypass, "Limiter Bypass"));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { limiterMode, 1 }, "Limiter Mode", juce::StringArray { "Fitted", "Clean" }, 0));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { oversampling, 1 }, "Oversampling", juce::StringArray { "1x", "2x" }, 1));
    layout.add (toggle (matchLoudness, "Match Loudness"));
    layout.add (toggle (bypass, "Bypass"));
    layout.add (toggle (limiterCeiling, "Limiter Ceiling", true));   // last, so earlier ones keep their indices
    return layout;
}
} // namespace params
