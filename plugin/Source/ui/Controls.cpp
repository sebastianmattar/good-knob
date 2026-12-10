#include "Controls.h"

namespace ui
{
bool KnobSlider::keyPressed (const juce::KeyPress& k)
{
    const int code = k.getKeyCode();
    const int dir = (code == juce::KeyPress::upKey || code == juce::KeyPress::rightKey) ? 1
                  : (code == juce::KeyPress::downKey || code == juce::KeyPress::leftKey) ? -1 : 0;
    if (dir == 0 || k.getModifiers().isCommandDown() || k.getModifiers().isAltDown())
        return Slider::keyPressed (k);
    const ScopedDragNotification gesture (*this);   // one step for the host and the undo history
    setValue (getValue() + dir * (k.getModifiers().isShiftDown() ? fine : step), juce::sendNotificationSync);
    return true;
}

// ---- ink keys ----

InkKey::InkKey (const String& name, bool toggles) : Button (name)
{
    setClickingTogglesState (toggles);
    setWantsKeyboardFocus (true);
}

void InkKey::paintButton (Graphics& g, bool over, bool down)
{
    const auto r = getLocalBounds().toFloat();
    const float a = isEnabled() ? 1.0f : 0.3f;
    const bool filled = getToggleState() || down;
    if (filled || over) { g.setColour ((filled ? ink : ink.withAlpha (0.1f)).withMultipliedAlpha (a)); g.fillRect (r); }
    g.setColour (ink.withMultipliedAlpha (a)); g.drawRect (r, 1.5f);
    g.setColour ((filled ? milk : ink).withMultipliedAlpha (a));
    paintFace (g, r, filled);
    if (hasKeyboardFocus (false)) focusRing (g, r.reduced (3.5f), filled ? milk : ink);
}

void InkKey::paintFace (Graphics& g, Rectangle<float> r, bool)
{
    const String label = getToggleState() && onText.isNotEmpty() ? onText : getButtonText();
    g.setFont (mono ? font (Face::monoBold, 12.0f) : capsFont (13.0f));
    g.drawText (mono ? label : label.toUpperCase(), r, Justification::centred);
}

SizeKey::SizeKey() : InkKey ("Window size")
{
    setTitle ("Window size");
    setDescription ("Opens a menu of window sizes; the corner also resizes freely");
}

void SizeKey::paintFace (Graphics& g, Rectangle<float> r, bool)
{
    g.setFont (font (Face::monoBold, 12.0f));
    g.drawText (String (juce::roundToInt (scale * 100.0f)) + " %", r.withTrimmedLeft (8.0f).withTrimmedRight (20.0f), Justification::centredLeft);
    juce::Path chevron;
    const float cx = r.getRight() - 12.0f, cy = r.getCentreY();
    chevron.startNewSubPath (cx - 4.0f, cy - 2.0f);
    chevron.lineTo (cx, cy + 2.0f);
    chevron.lineTo (cx + 4.0f, cy - 2.0f);
    g.strokePath (chevron, juce::PathStrokeType (1.5f));
}

MatchKey::MatchKey() : InkKey ("Match loudness", true)
{
    setTitle ("Match loudness");
    setButtonText ("MATCH LOUDNESS");
}

void MatchKey::paintFace (Graphics& g, Rectangle<float> r, bool filled)
{
    if (! getToggleState())
        return InkKey::paintFace (g, r, filled);
    const auto name = capsFont (13.0f), value = font (Face::monoBold, 12.0f);
    const String v = signedDb (correctionDb);
    const float wn = textWidth (name, "MATCHED"), wv = textWidth (value, v), gap = 6.0f;
    const float x = r.getCentreX() - (wn + gap + wv) * 0.5f;
    const float baseline = r.getCentreY() + (name.getAscent() - name.getDescent()) * 0.5f;   // where centred caps sit
    g.setFont (name);  g.drawSingleLineText ("MATCHED", juce::roundToInt (x), juce::roundToInt (baseline));
    g.setFont (value); g.drawSingleLineText (v, juce::roundToInt (x + wn + gap), juce::roundToInt (baseline));
}

// ---- the bottom strip ----

FootKey::FootKey (const String& label, Kind k, const String& url) : Button (label), kind (k), target (url)
{
    setWantsKeyboardFocus (true);
    if (kind == Kind::link)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        onClick = [this] { juce::URL (target).launchInDefaultBrowser(); };
    }
}

int FootKey::menuWidth (const String& label)
{
    return juce::roundToInt (textWidth (linkFont(), label) + chevronGap + chevronW) + 7;
}

void FootKey::paintButton (Graphics& g, bool over, bool down)
{
    const float w = textWidth (linkFont(), getButtonText());
    const auto r = getLocalBounds().toFloat().reduced (3.0f);   // 3 px for the focus ring
    g.setColour (isEnabled() ? ink : ink.withAlpha (0.3f)); g.setFont (linkFont());
    g.drawText (getButtonText(), r, Justification::centredLeft);
    if (kind == Kind::link)
        g.fillRect (r.getX(), r.getBottom() - 1.5f, w, over || down ? 1.5f : 1.0f);
    else if (isEnabled() && (over || down))
        g.fillRect (r.getX(), r.getBottom() - 1.5f, w, down ? 1.5f : 1.0f);
    if (kind == Kind::menu)
    {
        juce::Path chevron;
        const float cx = r.getX() + w + chevronGap + chevronW / 2.0f, cy = r.getCentreY() - 0.5f;
        chevron.startNewSubPath (cx - 3.5f, cy - 1.75f);
        chevron.lineTo (cx, cy + 1.75f);
        chevron.lineTo (cx + 3.5f, cy - 1.75f);
        g.strokePath (chevron, juce::PathStrokeType (1.5f));
    }
    if (hasKeyboardFocus (false)) focusRing (g, r.expanded (3.0f));
}
} // namespace ui
