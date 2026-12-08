#pragma once

#include "PluginProcessor.h"

// Good Knob's window: a tab rail over five stage boards (In, EQ, Character, Limiter, Out),
// plus the Measured panel. Everything is laid out at 960x600 and scaled as a whole; see
// GoodKnobEditor::resized.
namespace ui
{
inline constexpr int baseWidth = 960, baseHeight = 600;
inline constexpr auto productName = "Good Knob";
// Where the source is (AGPLv3): the Measured panel shows it as a link.
inline constexpr auto sourceUrl = "https://github.com/sebastianmattar/good-knob";
inline constexpr auto sourceText = "github.com/sebastianmattar/good-knob";
} // namespace ui

class GoodKnobEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit GoodKnobEditor (GoodKnobProcessor&);
    ~GoodKnobEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class Content;
    void timerCallback() override;

    GoodKnobProcessor& proc;
    std::unique_ptr<Content> content;
    juce::ComponentBoundsConstrainer constrainer;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GoodKnobEditor)
};
