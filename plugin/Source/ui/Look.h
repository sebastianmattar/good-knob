#pragma once

#include "Style.h"

namespace ui
{
// The window's look and feel: ink knobs and stage bypass keys on acetate, milk menus and
// tooltips with a 1 px ink rule, and the resize corner.
struct Look final : juce::LookAndFeel_V4
{
    Look();

    void drawRotarySlider (Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawToggleButton (Graphics&, juce::ToggleButton&, bool over, bool down) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    juce::Font getLabelFont (juce::Label& l) override { return l.getFont(); }

    juce::Font getPopupMenuFont() override { return font (Face::monoBold, 12.0f); }
    void drawPopupMenuBackground (Graphics&, int w, int h) override;
    int getPopupMenuBorderSize() override { return 1; }

    // Above the pointer, so the slip never covers the value under a knob; below it only where
    // there is no room above (the header). The readouts' slips go under their zone and beside
    // their board, 6 px clear of its edge (the leaf is inset 10 px), so they cover neither the
    // numbers nor the meters: left of the Out board (tipBelow), right of the In board (tipBeside).
    Rectangle<int> tipBelow, tipBeside;
    Rectangle<int> getTooltipBounds (const String& text, juce::Point<int> at, Rectangle<int> area) override;
    void drawTooltip (Graphics&, const String& text, int w, int h) override;

    void drawCornerResizer (Graphics&, int w, int h, bool over, bool dragging) override;
};
} // namespace ui
