#include "Look.h"

namespace ui
{
Look::Look()
{
    setColour (juce::Slider::textBoxTextColourId, ink);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, ink.withAlpha (0.18f));
    setColour (juce::PopupMenu::backgroundColourId, milk);
    setColour (juce::PopupMenu::textColourId, ink);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, ink);
    setColour (juce::PopupMenu::highlightedTextColourId, milk);
}

void Look::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const auto area = Rectangle<int> (x, y, w, h).toFloat();
    const float d = juce::jmin (area.getWidth(), area.getHeight());
    const auto c = area.getCentre();
    const float r = d * 0.5f - 5.0f;   // room for the focus ring
    const float th = juce::jmax (4.0f, d * 0.075f), tr = r - th * 0.5f;
    const float ang = a0 + pos * (a1 - a0);
    const float from = (bool) s.getProperties()["bipolar"] ? (a0 + a1) * 0.5f : a0;

    juce::Path track, value;
    track.addCentredArc (c.x, c.y, tr, tr, 0.0f, a0, a1, true);
    value.addCentredArc (c.x, c.y, tr, tr, 0.0f, juce::jmin (from, ang), juce::jmax (from, ang), true);
    g.setColour (ink.withAlpha (0.14f)); g.strokePath (track, juce::PathStrokeType (th));
    g.setColour (ink);                   g.strokePath (value, juce::PathStrokeType (th));

    const float cr = r * 0.64f;
    g.setColour (juce::Colours::white); g.fillEllipse (c.x - cr, c.y - cr, cr * 2.0f, cr * 2.0f);
    g.setColour (ink); g.drawEllipse (c.x - cr, c.y - cr, cr * 2.0f, cr * 2.0f, s.isMouseOverOrDragging() ? 2.5f : 1.5f);
    juce::Path pointer;
    pointer.startNewSubPath (c.x, c.y - cr * 0.4f);
    pointer.lineTo (c.x, c.y - cr * 0.86f);
    g.strokePath (pointer, juce::PathStrokeType (th * 0.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                  juce::AffineTransform::rotation (ang, c.x, c.y));

    if (s.hasKeyboardFocus (false))
        g.drawEllipse (c.x - r - 3.0f, c.y - r - 3.0f, (r + 3.0f) * 2.0f, (r + 3.0f) * 2.0f, 1.5f);
}

// A stage's bypass key, at the foot of its leaf.
void Look::drawToggleButton (Graphics& g, juce::ToggleButton& b, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (4.0f);   // 4 px for the focus ring
    const bool on = b.getToggleState();                     // on = bypassed
    if (on) { g.setColour (ink); g.fillRect (r); }
    g.setColour (ink); g.drawRect (r, over || down ? 2.25f : 1.5f);
    g.setColour (on ? milk : ink); g.setFont (capsFont (13.0f));
    g.drawText (on ? "BYPASSED" : "BYPASS", r, Justification::centred);
    if (b.hasKeyboardFocus (false)) focusRing (g, r.expanded (3.0f));
}

juce::Label* Look::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (font (Face::monoBold, (float) s.getProperties().getWithDefault ("valueSize", 15.0)));
    l->setJustificationType (Justification::centred);
    l->setColour (juce::Label::textColourId, ink);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::textWhenEditingColourId, ink);
    l->setColour (juce::Label::backgroundWhenEditingColourId, juce::Colours::white);
    l->setColour (juce::Label::outlineWhenEditingColourId, ink);
    l->setColour (juce::TextEditor::highlightColourId, ink.withAlpha (0.18f));
    l->setColour (juce::TextEditor::highlightedTextColourId, ink);
    l->setColour (juce::CaretComponent::caretColourId, ink);
    return l;
}

void Look::drawPopupMenuBackground (Graphics& g, int w, int h)
{
    g.fillAll (milk);
    g.setColour (ink); g.drawRect (0, 0, w, h, 1);
}

namespace
{
// Tooltips: a slip of milk with a 1 px ink rule, like the size menu; sentences in the label face
// (the window has no serif), at most 240 px wide, the lines balanced: the narrowest width that
// still needs no more lines. No shadow.
juce::TextLayout tipLayout (const String& text)
{
    juce::AttributedString a;
    a.append (text, font (Face::label, 14.0f), ink);
    juce::TextLayout l;
    l.createLayout (a, 240.0f);
    if (const int lines = l.getNumLines(); lines > 1)
    {
        float narrow = 100.0f, wide = 240.0f;
        for (int i = 0; i < 10; ++i)
        {
            const float w = (narrow + wide) * 0.5f;
            juce::TextLayout t;
            t.createLayout (a, w);
            (t.getNumLines() > lines ? narrow : wide) = w;
        }
        l.createLayout (a, wide);
    }
    return l;
}

float tipWidth (const juce::TextLayout& l)
{
    float w = 0.0f;
    for (int i = 0; i < l.getNumLines(); ++i) w = juce::jmax (w, l.getLine (i).getLineBoundsX().getLength());
    return w;
}
} // namespace

Rectangle<int> Look::getTooltipBounds (const String& text, juce::Point<int> at, Rectangle<int> area)
{
    const auto l = tipLayout (text);
    const int w = (int) std::ceil (tipWidth (l)) + 20, h = (int) std::ceil (l.getHeight()) + 12;
    const int above = at.y - h - 10;
    if (tipBelow.contains (at))   // under the zone and clear of its board, so the meters there stay whole
        return Rectangle<int> (tipBelow.getX() - 16 - w, tipBelow.getBottom() + 6, w, h).constrainedWithin (area);
    if (tipBeside.contains (at))
        return Rectangle<int> (tipBeside.getRight() + 16, tipBeside.getBottom() + 6, w, h).constrainedWithin (area);
    return Rectangle<int> (at.x > area.getCentreX() ? at.x - w - 8 : at.x + 12, above >= area.getY() ? above : at.y + 20, w, h)
               .constrainedWithin (area);
}

void Look::drawTooltip (Graphics& g, const String& text, int w, int h)
{
    g.fillAll (milk);
    g.setColour (ink); g.drawRect (0, 0, w, h, 1);
    tipLayout (text).draw (g, Rectangle<float> (10.0f, 6.0f, (float) w - 20.0f, (float) h - 12.0f));
}

void Look::drawCornerResizer (Graphics& g, int w, int h, bool over, bool dragging)
{
    g.setColour (ink.withAlpha (over || dragging ? 0.9f : 0.4f));
    for (float f : { 0.25f, 0.55f, 0.85f })
        g.drawLine ((float) w * (1.0f - f), (float) h, (float) w, (float) h * (1.0f - f), 1.5f);
}
} // namespace ui
