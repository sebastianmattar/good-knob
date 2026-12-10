#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>

// Parameter names follow the reference plugin's functional controls. pedalboard derives its
// keys from these names (e.g. "EQ Low Gain" -> eq_low_gain), so the measurement harness can
// drive both plugins with the same commands. Ranges and defaults match the measured ones.
namespace params
{
inline constexpr auto inputGain = "input_gain";
inline constexpr auto outputGain = "output_gain";
inline constexpr auto eqLow = "eq_low_gain";
inline constexpr auto eqMid = "eq_mid_gain";
inline constexpr auto eqHigh = "eq_high_gain";
inline constexpr auto eqBypass = "eq_bypass";
inline constexpr auto character = "character";
inline constexpr auto characterBypass = "character_bypass";
inline constexpr auto limiterDrive = "limiter_input_gain";
inline constexpr auto limiterBypass = "limiter_bypass";
// Ours, not the reference's: the limiter as fitted, or the Clean mode (CleanLimiter.h)
inline constexpr auto limiterMode = "limiter_mode";
// Ours: 2x oversampling of Character's saturators (less aliasing, 31 samples more latency).
// 2x is the default since 0.3.0; sessions store the value, so older ones keep theirs.
inline constexpr auto oversampling = "oversampling";
// Ours: turns the output down to the input's loudness, for comparing with the bypass by ear
inline constexpr auto matchLoudness = "match_loudness";
// Ours: the whole plugin's bypass (the input, delayed by the latency). Hosts use it as theirs.
inline constexpr auto bypass = "bypass";
// Ours: a true-peak ceiling after the Fitted limiter mode, at -0.1 dBTP (Clean has its own).
// On by default since 0.3.0; sessions from before it existed load with it off, as they sounded.
inline constexpr auto limiterCeiling = "limiter_ceiling";

// The sound's settings: what a compare slot and a preset hold, and (with Oversampling) what
// undo covers. Oversampling, Match Loudness and Bypass stay as set while you switch A | B or
// load a preset.
inline constexpr std::array soundSettings { inputGain, outputGain, eqLow, eqMid, eqHigh, eqBypass, character,
                                            characterBypass, limiterDrive, limiterBypass, limiterMode, limiterCeiling };

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
} // namespace params
