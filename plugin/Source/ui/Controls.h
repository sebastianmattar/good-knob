#pragma once

#include "Style.h"

namespace ui
{
// A knob whose arrow keys move in useful steps (Shift for fine) instead of the parameter's 0.001.
struct KnobSlider final : juce::Slider
{
    double step = 0.5, fine = 0.1;
    bool keyPressed (const juce::KeyPress&) override;
};

// An ink key: outlined in ink, ink-filled while on or pressed, washed under the pointer, its
// text in the key type, or in mono for numbers. The header's keys and segments (A | B, the copy
// key, Bypass, Match Loudness, oversampling, the window size), the limiter's mode segments and
// its ceiling key. A key that can't be pressed is drawn quiet.
struct InkKey : juce::Button
{
    explicit InkKey (const String& name, bool toggles = false);
    int index = 0;      // a segment of a choice: the choice it selects
    bool mono = false;  // numbers: in mono, as written
    String onText;      // the text while on, when it changes (BYPASS, BYPASSED)
    void paintButton (Graphics&, bool over, bool down) override;

protected:
    // What the key shows, in the colour already set for it.
    virtual void paintFace (Graphics&, Rectangle<float> r, bool filled);
};

// The window size: the current size, with a chevron for the menu of sizes. The corner still
// resizes freely; this is the keyboard's way, the way to an exact (crisp) size, and the way back.
struct SizeKey final : InkKey
{
    SizeKey();
    float scale = 1.0f;

protected:
    void paintFace (Graphics&, Rectangle<float> r, bool filled) override;
};

// Match Loudness: "MATCH LOUDNESS" off; on, "MATCHED" and the correction it applies now, in mono.
struct MatchKey final : InkKey
{
    MatchKey();
    float correctionDb = 0.0f;   // as heard, rounded to 0.1 dB

protected:
    void paintFace (Graphics&, Rectangle<float> r, bool filled) override;
};

// A command in the bottom strip, in small caps: undo and redo (underlined under the pointer,
// quiet when there is nothing to do), the presets (with a chevron for their menu), and the
// source link (underlined always, as a link; it opens its page in the browser).
struct FootKey final : juce::Button
{
    enum class Kind { command, menu, link };
    explicit FootKey (const String& label, Kind = Kind::command, const String& url = {});
    // The width of a menu key showing `label`, its focus ring's room included.
    static int menuWidth (const String& label);
    void paintButton (Graphics&, bool over, bool down) override;

private:
    const Kind kind;
    const String target;
    static constexpr float chevronGap = 6.0f, chevronW = 7.0f;
};

// An area of painted readouts that carries a tooltip (clicks pass to the window).
struct TipZone final : juce::Component, juce::SettableTooltipClient
{
    TipZone() { setInterceptsMouseClicks (true, false); }
};
} // namespace ui
