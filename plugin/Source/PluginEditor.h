#pragma once

#include "PluginProcessor.h"

// Good Knob's window: a tab rail over five stage boards (In, EQ, Character, Limiter, Out).
// Everything is laid out at 960x600 and scaled as a whole; see GoodKnobEditor::resized.
namespace ui
{
inline constexpr int baseWidth = 960, baseHeight = 600;
// Shown in the header and the Measured panel. The source URL is pending: no repository exists yet.
inline constexpr auto productName = "Good Knob";
inline constexpr auto sourceLine = "Source: see the project repository (link to be added)";
} // namespace ui

class GoodKnobEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit GoodKnobEditor (GoodKnobProcessor&);
    ~GoodKnobEditor() override;

    void resized() override;

private:
    class Content;
    void timerCallback() override;

    GoodKnobProcessor& processor;
    std::unique_ptr<Content> content;
    juce::ComponentBoundsConstrainer constrainer;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GoodKnobEditor)
};
