#pragma once

#include "PluginProcessor.h"

// Good Knob's window: a tab rail over five stage boards (In, EQ, Character, Limiter, Out),
// under a header with Compare A | B, Match Loudness, Oversampling and the window size; the
// version, the licence and a link to the source sit in the bottom-right corner. Everything is
// laid out at 960x600 and scaled as a whole; see GoodKnobEditor::resized.
namespace ui
{
inline constexpr int baseWidth = 960, baseHeight = 600;
inline constexpr auto productName = "Good Knob";
// The licence notice and the source (AGPLv3), shown in the bottom-right corner.
inline constexpr auto licence = "AGPL-3.0";
inline constexpr auto sourceUrl = "https://github.com/sebastianmattar/good-knob";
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
