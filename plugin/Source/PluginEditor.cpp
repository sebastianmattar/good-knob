#include "PluginEditor.h"
#include "BinaryData.h"
#include "GitSha.h"

namespace
{
using juce::Colour;
using juce::Graphics;
using juce::Justification;
using juce::Rectangle;
using juce::String;

// ---- palette: a milk ground, one full-strength hue per stage board, ink controls ----
// Vermilion is reserved for overs.
const Colour milk (0xffeeebe3), ink (0xff16171a), inkQuiet (0xff5a554c), vermilion (0xffc22d17);
const Colour hueIn (0xffe2702a), hueEq (0xfff0c232), hueCh (0xff4c9844), hueLim (0xff17979a), hueOut (0xff2a4bb0);

// Secondary text on a leaf: ink leaning toward the board's hue.
Colour quiet (Colour hue) { return ink.interpolatedWith (hue, 0.32f); }
// The acetate leaf over a board: near-white, carrying a little of the board through.
Colour leafColour (Colour hue) { return milk.interpolatedWith (hue, 0.1f); }

// ---- type: Barlow Semi Condensed for names, Overpass Mono for values the plugin reports.
// Both embedded, so macOS and Windows render alike. ----
enum class Face { label, labelBold, mono, monoBold };

juce::Font font (Face f, float height, float tracking = 0.0f)
{
    static const juce::Typeface::Ptr faces[] = {
        juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensed500_ttf, BinaryData::BarlowSemiCondensed500_ttfSize),
        juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensed700_ttf, BinaryData::BarlowSemiCondensed700_ttfSize),
        juce::Typeface::createSystemTypefaceFor (BinaryData::OverpassMono500_ttf, BinaryData::OverpassMono500_ttfSize),
        juce::Typeface::createSystemTypefaceFor (BinaryData::OverpassMono700_ttf, BinaryData::OverpassMono700_ttfSize),
    };
    return juce::Font (juce::FontOptions (faces[(int) f]).withHeight (height).withKerningFactor (tracking));
}
juce::Font capsFont (float h) { return font (Face::labelBold, h, 0.08f); }
// Face down, a leaf's settings stay live and readable: dimmed only this far.
constexpr float faceDownAlpha = 0.86f;
float textWidth (const juce::Font& f, const String& s) { return juce::GlyphArrangement::getStringWidth (f, s); }

// ---- numbers ----
const String minus = String::fromUTF8 ("\xe2\x88\x92"), plusMinus = String::fromUTF8 ("\xc2\xb1");
String signedNumber (double v)   // to 0.1, with "+" or a true minus
{
    const double r = std::round (v * 10.0) / 10.0;
    if (std::abs (r) < 0.05) return "0.0";
    return (r > 0.0 ? String ("+") : minus) + String (std::abs (r), 1);
}
String signedDb (double v) { return signedNumber (v) + " dB"; }
double parseNumber (const String& t) { return t.replace (minus, "-").retainCharacters ("+-0123456789.").getDoubleValue(); }
float dbFraction (float db) { return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f); }   // -60..0 dB meter scale
String peakText (float lin)
{
    if (lin < 0.001f) return String::fromUTF8 ("\xe2\x80\x94");   // below -60 dB: an em dash
    const float db = juce::Decibels::gainToDecibels (lin);
    return (db >= 0.05f ? "+" : "") + String (db, 1).replace ("-", minus);
}

// ---- stages and the base layout (960 x 600) ----
enum Stage { sIn, sEq, sCharacter, sLimiter, sOut, numStages };
const Colour stageHue[] = { hueIn, hueEq, hueCh, hueLim, hueOut };
const char* const stageName[] = { "IN", "EQ", "CHARACTER", "LIMITER", "OUT" };

constexpr int boardX[] = { 24, 148, 350, 616, 818 }, boardW[] = { 118, 196, 260, 196, 118 };
constexpr int tabH[] = { 28, 32, 38, 32, 28 };   // stepped up toward Character
constexpr int boardTop = 98, boardBottom = 576;
// Rows every board shares, so knobs, meters and bypasses line up along the chain.
constexpr int rowCaption = 140, rowKnob = 158, rowMeterCaption = 312, meterTop = 330, meterBottom = 488,
              rowNames = 492, rowReadout = 507, rowFoot = 532, footH = 26;
static_assert (rowCaption == rowKnob - 18, "a knob's caption sits 18 px above it (paintLeafContent)");
// The limiter's mode switch: between its drive value and its meter, level with Character's amount value.
constexpr int rowMode = 276, modeH = 24;
constexpr int eqTop[] = { 140, 262, 384 };

Rectangle<int> boardRect (int s) { return { boardX[s], boardTop, boardW[s], boardBottom - boardTop }; }
Rectangle<int> leafRect (int s) { return boardRect (s).reduced (10); }
int centreX (int s) { return boardX[s] + boardW[s] / 2; }
Colour tabInk (int s) { return s == sOut ? milk : ink; }
juce::Font tabFont() { return font (Face::labelBold, 14.0f, 0.06f); }
float tabWidth (int s) { return std::ceil (textWidth (tabFont(), stageName[s])) + 40.0f; }

// An index tab: one edge flush with its board, the other a sloped shoulder. Its foot runs
// on under the board, which is painted over it.
constexpr float shoulder = 12.0f;
juce::Path tabPath (Rectangle<float> r, bool shoulderRight)
{
    const float foot = r.getBottom() + 8.0f, run = shoulder * 8.0f / r.getHeight();
    juce::Path p;
    if (shoulderRight)
    {
        p.startNewSubPath (r.getX(), foot);
        p.lineTo (r.getX(), r.getY());
        p.lineTo (r.getRight() - shoulder, r.getY());
        p.lineTo (r.getRight() + run, foot);
    }
    else
    {
        p.startNewSubPath (r.getRight(), foot);
        p.lineTo (r.getRight(), r.getY());
        p.lineTo (r.getX() + shoulder, r.getY());
        p.lineTo (r.getX() - run, foot);
    }
    p.closeSubPath();
    return p.createPathWithRoundedCorners (5.0f);
}

// Two punched holes: the board shows through, with the leaf's own shadow inside the upper-left rim.
void punchHoles (Graphics& g, Rectangle<float> leaf, Colour board)
{
    for (int i = 0; i < 2; ++i)
    {
        const Rectangle<float> hole (leaf.getCentreX() - 13.5f + 18.0f * (float) i, leaf.getY() + 8.5f, 9.0f, 9.0f);
        juce::Path clip;
        clip.addEllipse (hole);
        Graphics::ScopedSaveState keep (g);
        g.reduceClipRegion (clip);
        g.setColour (board.darker (0.45f)); g.fillEllipse (hole);
        g.setColour (board);                g.fillEllipse (hole.translated (1.75f, 1.75f));
    }
}

void focusRing (Graphics& g, Rectangle<float> r, Colour c = ink) { g.setColour (c); g.drawRect (r, 1.5f); }

// ---- look and feel: ink knobs and bypass keys on acetate ----
struct Look final : juce::LookAndFeel_V4
{
    Look()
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

    void drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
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

    void drawToggleButton (Graphics& g, juce::ToggleButton& b, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (4.0f);   // 4 px for the focus ring
        const bool on = b.getToggleState();                     // on = bypassed
        if (on) { g.setColour (ink); g.fillRect (r); }
        g.setColour (ink); g.drawRect (r, over || down ? 2.25f : 1.5f);
        g.setColour (on ? milk : ink); g.setFont (capsFont (13.0f));
        g.drawText (on ? "BYPASSED" : "BYPASS", r, Justification::centred);
        if (b.hasKeyboardFocus (false)) focusRing (g, r.expanded (3.0f));
    }

    juce::Label* createSliderTextBox (juce::Slider& s) override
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
    juce::Font getLabelFont (juce::Label& l) override { return l.getFont(); }

    juce::Font getPopupMenuFont() override { return font (Face::monoBold, 12.0f); }
    void drawPopupMenuBackground (Graphics& g, int w, int h) override
    {
        g.fillAll (milk);
        g.setColour (ink); g.drawRect (0, 0, w, h, 1);
    }
    int getPopupMenuBorderSize() override { return 1; }

    // Tooltips: a slip of milk with a 1 px ink rule, like the size menu; sentences in the
    // label face (the window has no serif), at most 240 px wide, the lines balanced: the
    // narrowest width that still needs no more lines. No shadow.
    static juce::TextLayout tipLayout (const String& text)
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
    static float tipWidth (const juce::TextLayout& l)
    {
        float w = 0.0f;
        for (int i = 0; i < l.getNumLines(); ++i) w = juce::jmax (w, l.getLine (i).getLineBoundsX().getLength());
        return w;
    }
    // Above the pointer, so the slip never covers the value under a knob; below it only where
    // there is no room above (the header). The readouts' slips go under their zone and beside
    // their board, 6 px clear of its edge (the leaf is inset 10 px), so they cover neither the
    // numbers nor the meters: left of the Out board (tipBelow), right of the In board (tipBeside).
    Rectangle<int> tipBelow, tipBeside;
    Rectangle<int> getTooltipBounds (const String& text, juce::Point<int> at, Rectangle<int> area) override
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
    void drawTooltip (Graphics& g, const String& text, int w, int h) override
    {
        g.fillAll (milk);
        g.setColour (ink); g.drawRect (0, 0, w, h, 1);
        tipLayout (text).draw (g, Rectangle<float> (10.0f, 6.0f, (float) w - 20.0f, (float) h - 12.0f));
    }

    void drawCornerResizer (Graphics& g, int w, int h, bool over, bool dragging) override
    {
        g.setColour (ink.withAlpha (over || dragging ? 0.9f : 0.4f));
        for (float f : { 0.25f, 0.55f, 0.85f })
            g.drawLine ((float) w * (1.0f - f), (float) h, (float) w, (float) h * (1.0f - f), 1.5f);
    }
};

// A knob whose arrow keys move in useful steps (Shift for fine) instead of the parameter's 0.001.
struct KnobSlider final : juce::Slider
{
    double step = 0.5, fine = 0.1;
    bool keyPressed (const juce::KeyPress& k) override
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
};

// One segment of the window-size control.
// The window size: one ink-outlined box showing the current size, with a drawn chevron; it
// opens a menu of preset sizes. The corner still resizes freely; this is the keyboard's way,
// the way to an exact (crisp) size, and the way back.
struct SizeButton final : juce::Button
{
    SizeButton() : Button ("Window size")
    {
        setTitle ("Window size");
        setDescription ("Opens a menu of window sizes; the corner also resizes freely");
        setWantsKeyboardFocus (true);
    }
    float scale = 1.0f;
    void paintButton (Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat();
        if (down || over) { g.setColour (down ? ink : ink.withAlpha (0.1f)); g.fillRect (r); }
        g.setColour (ink); g.drawRect (r, 1.5f);
        const auto c = down ? milk : ink;
        g.setColour (c); g.setFont (font (Face::monoBold, 12.0f));
        g.drawText (String (juce::roundToInt (scale * 100.0f)) + " %", r.withTrimmedLeft (8.0f).withTrimmedRight (20.0f), Justification::centredLeft);
        juce::Path chevron;
        const float cx = r.getRight() - 12.0f, cy = r.getCentreY();
        chevron.startNewSubPath (cx - 4.0f, cy - 2.0f);
        chevron.lineTo (cx, cy + 2.0f);
        chevron.lineTo (cx + 4.0f, cy - 2.0f);
        g.strokePath (chevron, juce::PathStrokeType (1.5f));
        if (hasKeyboardFocus (false)) focusRing (g, r.reduced (3.5f), c);
    }
};

// One segment of a choice parameter (the limiter's mode, oversampling): abutting ink-outlined
// segments like the size control's. Names in key type, numbers in mono.
struct ModeButton final : juce::Button
{
    ModeButton (const String& name, int i, bool numeric = false) : Button (name), index (i), mono (numeric)
    {
        setWantsKeyboardFocus (true);
    }
    const int index;   // the choice this segment selects
    const bool mono;
    void paintButton (Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat();
        const bool on = getToggleState() || down;
        if (on || over) { g.setColour (on ? ink : ink.withAlpha (0.1f)); g.fillRect (r); }
        g.setColour (ink); g.drawRect (r, 1.5f);
        g.setColour (on ? milk : ink); g.setFont (mono ? font (Face::monoBold, 12.0f) : capsFont (13.0f));
        g.drawText (mono ? getButtonText() : getButtonText().toUpperCase(), r, Justification::centred);
        if (hasKeyboardFocus (false)) focusRing (g, r.reduced (3.5f), on ? milk : ink);
    }
};

// A one-shot header key (the compare copy): ink-outlined like the size box, key type.
struct HeaderKey final : juce::Button
{
    explicit HeaderKey (const String& name) : Button (name) { setWantsKeyboardFocus (true); }
    void paintButton (Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat();
        if (down || over) { g.setColour (down ? ink : ink.withAlpha (0.1f)); g.fillRect (r); }
        g.setColour (ink); g.drawRect (r, 1.5f);
        g.setColour (down ? milk : ink); g.setFont (capsFont (13.0f));
        g.drawText (getButtonText(), r, Justification::centred);
        if (hasKeyboardFocus (false)) focusRing (g, r.reduced (3.5f), down ? milk : ink);
    }
};

// Bypass, the whole plugin's: a header toggle key worded like the stage bypass keys, "BYPASS"
// off; on, ink-filled, "BYPASSED", and every leaf turns face down.
struct BypassKey final : juce::Button
{
    BypassKey() : Button ("Bypass all")
    {
        setTitle ("Bypass all");
        setClickingTogglesState (true);
        setWantsKeyboardFocus (true);
    }
    void paintButton (Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat();
        const bool on = getToggleState(), filled = on || down;
        if (filled || over) { g.setColour (filled ? ink : ink.withAlpha (0.1f)); g.fillRect (r); }
        g.setColour (ink); g.drawRect (r, 1.5f);
        g.setColour (filled ? milk : ink); g.setFont (capsFont (13.0f));
        g.drawText (on ? "BYPASSED" : "BYPASS", r, Justification::centred);
        if (hasKeyboardFocus (false)) focusRing (g, r.reduced (3.5f), filled ? milk : ink);
    }
};

// Match Loudness, a toggle key like the bypass keys: "MATCH LOUDNESS" off; on, ink-filled,
// "MATCHED" and the correction it applies now, in mono.
struct MatchKey final : juce::Button
{
    MatchKey() : Button ("Match loudness")
    {
        setTitle ("Match loudness");
        setClickingTogglesState (true);
        setWantsKeyboardFocus (true);
    }
    float correctionDb = 0.0f;   // as heard, rounded to 0.1 dB
    void paintButton (Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat();
        const bool on = getToggleState(), filled = on || down;
        if (filled || over) { g.setColour (filled ? ink : ink.withAlpha (0.1f)); g.fillRect (r); }
        g.setColour (ink); g.drawRect (r, 1.5f);
        g.setColour (filled ? milk : ink);
        if (on)
        {
            const auto name = capsFont (13.0f), value = font (Face::monoBold, 12.0f);
            const String v = signedDb (correctionDb);
            const float wn = textWidth (name, "MATCHED"), wv = textWidth (value, v), gap = 6.0f;
            const float x = r.getCentreX() - (wn + gap + wv) * 0.5f;
            const float baseline = r.getCentreY() + (name.getAscent() - name.getDescent()) * 0.5f;   // where centred caps sit
            g.setFont (name);  g.drawSingleLineText ("MATCHED", juce::roundToInt (x), juce::roundToInt (baseline));
            g.setFont (value); g.drawSingleLineText (v, juce::roundToInt (x + wn + gap), juce::roundToInt (baseline));
        }
        else
        {
            g.setFont (capsFont (13.0f));
            g.drawText ("MATCH LOUDNESS", r, Justification::centred);
        }
        if (hasKeyboardFocus (false)) focusRing (g, r.reduced (3.5f), filled ? milk : ink);
    }
};

// An area of painted readouts that carries a tooltip (clicks pass to the window).
struct TipZone final : juce::Component, juce::SettableTooltipClient
{
    TipZone() { setInterceptsMouseClicks (true, false); }
};

// The header's source link: an underlined caps label that opens the repository in the browser.
juce::Font linkFont() { return capsFont (11.0f); }
struct LinkButton final : juce::Button
{
    LinkButton (const String& text, const String& url) : Button (text), target (url)
    {
        setWantsKeyboardFocus (true);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        onClick = [this] { juce::URL (target).launchInDefaultBrowser(); };
    }
    const String target;
    void paintButton (Graphics& g, bool over, bool down) override
    {
        const float w = textWidth (linkFont(), getButtonText());
        const auto r = getLocalBounds().toFloat().reduced (3.0f);   // 3 px for the focus ring
        g.setColour (ink); g.setFont (linkFont());
        g.drawText (getButtonText(), r, Justification::centredLeft);
        g.fillRect (r.getX(), r.getBottom() - 1.5f, w, over || down ? 1.5f : 1.0f);
        if (hasKeyboardFocus (false)) focusRing (g, r.expanded (3.0f));
    }
};

// A command in the bottom strip (undo, redo): caps like the source link, but underlined only
// under the pointer; quiet when there is nothing to do.
struct FootKey final : juce::Button
{
    explicit FootKey (const String& text) : Button (text) { setWantsKeyboardFocus (true); }
    void paintButton (Graphics& g, bool over, bool down) override
    {
        const float w = textWidth (linkFont(), getButtonText());
        const auto r = getLocalBounds().toFloat().reduced (3.0f);   // 3 px for the focus ring
        g.setColour (isEnabled() ? ink : ink.withAlpha (0.3f)); g.setFont (linkFont());
        g.drawText (getButtonText(), r, Justification::centredLeft);
        if (isEnabled() && (over || down)) g.fillRect (r.getX(), r.getBottom() - 1.5f, w, down ? 1.5f : 1.0f);
        if (hasKeyboardFocus (false)) focusRing (g, r.expanded (3.0f));
    }
};

// Peak ballistics: the bar falls about 39 dB/s; the number holds a new peak for 1.5 s.
struct Peak
{
    float bar = 0.0f, number = 0.0f;
    int hold = 0;
    void feed (float now)
    {
        bar = now > bar ? now : bar * 0.86f;
        if (bar >= number) { number = bar; hold = 45; }
        else if (hold > 0) --hold;
        else number = bar;
    }
};

} // namespace

// ---- the content, laid out at 960x600 ----
class GoodKnobEditor::Content final : public juce::Component, private juce::Timer, private juce::FocusChangeListener
{
public:
    explicit Content (GoodKnobProcessor& p) : proc (p)
    {
        setOpaque (true);
        setLookAndFeel (&look);
        setFocusContainerType (FocusContainerType::keyboardFocusContainer);
        int order = 1;
        auto& v = proc.apvts;

        enum Kind { gain, eq, amount, drive };
        auto knob = [&] (const char* id, Stage st, const char* caption, const char* detail, const char* title,
                         int size, int boxH, double valueSize, int top, Kind kind, const String& about)
        {
            auto& k = *knobs.emplace_back (std::make_unique<Knob>());
            k.stage = st; k.caption = caption; k.detail = detail;
            k.face = { centreX (st) - size / 2, top, size, size };
            auto& s = k.s;
            describe (s, about + String::fromUTF8 (". A double\xc2\xa0" "click resets it."));   // before the value box is made, which copies the tooltip
            s.getProperties().set ("valueSize", valueSize);
            s.getProperties().set ("bipolar", kind == gain || kind == eq);
            addAndMakeVisible (s);   // first, so the value box below is made by this window's look
            s.setSliderStyle (juce::Slider::RotaryVerticalDrag);
            const int w = juce::jmax (size, 104);
            s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, w, boxH);
            s.setBounds (centreX (st) - w / 2, top, w, size + boxH);
            s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
            s.setTitle (title);
            s.setWantsKeyboardFocus (true);
            s.setExplicitFocusOrder (order++);
            k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (v, id, s);
            auto* prm = v.getParameter (id);
            s.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
            if (kind == amount)
            {
                s.step = 0.025; s.fine = 0.005;   // 5 % and 1 %
                s.textFromValueFunction = [] (double x) { return String (juce::roundToInt (x * 200.0)) + " %"; };
                s.valueFromTextFunction = [] (const String& t) { return parseNumber (t) / 200.0; };
            }
            else
            {
                s.textFromValueFunction = kind == drive ? std::function<String (double)> ([] (double x) { return String (x, 1) + " dB"; })
                                                        : std::function<String (double)> (signedDb);
                s.valueFromTextFunction = parseNumber;
            }
            s.updateText();
        };
        auto bypass = [&] (const char* id, Stage st)
        {
            auto& b = *bypasses.emplace_back (std::make_unique<Bypass>());
            b.stage = st;
            const String name = st == sEq ? "EQ" : st == sCharacter ? "Character" : "Limiter";
            b.b.setTitle (name + " bypass");
            describe (b.b, "Bypasses " + String (st == sCharacter ? "" : "the ") + name + ". Its settings stay as they are.");
            const auto leaf = leafRect (st);
            b.b.setBounds (leaf.getX() + 12, rowFoot - 4, leaf.getWidth() - 24, footH + 8);
            b.b.setExplicitFocusOrder (order++);
            b.b.onClick = [this] { animate(); };
            b.att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (v, id, b.b);
            addAndMakeVisible (b.b);
        };

        knob (params::inputGain, sIn, "GAIN", "", "Input gain", 72, 22, 15, rowKnob, gain,
              "Level into Good Knob, " + plusMinus + "12 dB. It sets how hard Character and the limiter work");
        knob (params::eqLow, sEq, "LOW", "180 Hz", "EQ low, 180 hertz", 60, 20, 14, eqTop[0] + 18, eq, "Low shelf at 180 Hz, " + plusMinus + "6 dB");
        knob (params::eqMid, sEq, "MID", "637 Hz", "EQ mid, 637 hertz", 60, 20, 14, eqTop[1] + 18, eq, "Wide bell at 637 Hz, " + plusMinus + "6 dB");
        knob (params::eqHigh, sEq, "HIGH", "10 kHz", "EQ high, 10 kilohertz", 60, 20, 14, eqTop[2] + 18, eq, "High shelf at 10 kHz, " + plusMinus + "6 dB");
        bypass (params::eqBypass, sEq);
        knob (params::character, sCharacter, "AMOUNT", "", "Character amount", 116, 30, 22, rowKnob, amount,
              "Compression, saturation and width in three bands, 0 to 200 %. At 0 % the sound passes flat");
        bypass (params::characterBypass, sCharacter);
        knob (params::limiterDrive, sLimiter, "INPUT GAIN", "", "Limiter input gain", 84, 22, 16, rowKnob, drive,
              "Drive into the limiter, 0 to 12 dB: louder, with more limiting");
        {
            // Fitted | Clean, as wide as the bypass key below and sharing their middle edge
            const auto leaf = leafRect (sLimiter);
            const int x = leaf.getX() + 16, half = (leaf.getWidth() - 32) / 2;
            const char* const names[] = { "Fitted", "Clean" };
            const char* const about[] = { "The limiter as measured: loud and punchy",
                                          "Steady on bass, no tail after a hit, true peaks at or below " "\xe2\x88\x92" "0.1 dBTP" };
            for (int i = 0; i < 2; ++i)
            {
                auto& m = *modes.emplace_back (std::make_unique<ModeButton> (names[i], i));
                m.setTitle (String ("Limiter mode ") + names[i]);
                describe (m, String::fromUTF8 (about[i]));
                m.setBounds (x + i * half, rowMode, half + (i == 0 ? 1 : 0), modeH);
                m.setExplicitFocusOrder (order++);
                m.onClick = [this, i] { modeAttachment->setValueAsCompleteGesture ((float) i); };
                addAndMakeVisible (m);
            }
            modeAttachment = std::make_unique<juce::ParameterAttachment> (*v.getParameter (params::limiterMode), [this] (float value)
            {
                for (auto& m : modes) m->setToggleState (juce::roundToInt (value) == m->index, juce::dontSendNotification);
            });
            modeAttachment->sendInitialUpdate();
        }
        bypass (params::limiterBypass, sLimiter);
        knob (params::outputGain, sOut, "GAIN", "", "Output gain", 72, 22, 15, rowKnob, gain,
              "Level out of Good Knob, after the limiter, " + plusMinus + "12 dB");
        inReadouts.setTitle ("Input loudness");
        describe (inReadouts, String::fromUTF8 ("The input's short-term loudness (the last 3 s) and its integrated loudness since "
                                                "playback started. OUT" "\xe2\x88\x92" "IN is how much louder the output is now, in LU. "
                                                "Click to measure from now."));
        inReadouts.setBounds (readoutArea (sIn));
        look.tipBeside = readoutArea (sIn);
        addAndMakeVisible (inReadouts);
        readouts.setTitle ("Output loudness and true peak");
        describe (readouts, "The output's short-term loudness (the last 3 s), and its integrated loudness and highest true peak "
                            "since playback started. Click to measure from now.");
        readouts.setBounds (readoutArea (sOut));
        look.tipBelow = readoutArea (sOut);
        addAndMakeVisible (readouts);

        {
            // the header's listening group: A | B with its copy key, then BYPASS and MATCH LOUDNESS
            const auto h = headerLayout();
            for (int i = 0; i < 2; ++i)
            {
                const String name = i == 0 ? "A" : "B";
                auto& b = *compare.emplace_back (std::make_unique<ModeButton> (name, i));
                b.setTitle ("Compare " + name);
                describe (b, "Settings " + name + ". Oversampling, Match Loudness and Bypass stay as they are when you switch.");
                b.setBounds (h.compareX + i * (abW - 1), headerY, abW, headerH);
                b.setExplicitFocusOrder (order++);
                b.onClick = [this, i] { proc.selectCompareSlot (i); syncCompare(); };
                addAndMakeVisible (b);
            }
            copyKey.setBounds (h.copyX, headerY, copyW, headerH);
            copyKey.setExplicitFocusOrder (order++);
            copyKey.onClick = [this]
            {
                proc.copyToOtherSlot();
                copiedUntil = juce::Time::getMillisecondCounter() + 1200;
                syncCompare();
            };
            addAndMakeVisible (copyKey);
            syncCompare();

            describe (bypassKey, "Bypasses all of Good Knob: you hear the input, delayed by the plugin's latency so it stays in time.");
            bypassKey.setBounds (h.bypassX, headerY, bypassW, headerH);
            bypassKey.setExplicitFocusOrder (order++);
            bypassKey.onClick = [this] { animate(); };
            bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (v, params::bypass, bypassKey);
            addAndMakeVisible (bypassKey);

            describe (matchKey, "Turns the output down to the loudness of the input, so bypassing compares like with like. "
                                "It never turns the output up.");
            matchKey.setBounds (h.matchX, headerY, matchW, headerH);
            matchKey.setExplicitFocusOrder (order++);
            matchAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (v, params::matchLoudness, matchKey);
            addAndMakeVisible (matchKey);
        }
        {
            // Oversampling 1x | 2x, built like the size segments, left of them
            const char* const about[] = { "Character's saturation at the sample rate",
                                          "Character's saturation at twice the sample rate: less aliasing, 31 samples more latency" };
            for (int i = 0; i < 2; ++i)
            {
                auto& b = *oversampling.emplace_back (std::make_unique<ModeButton> (String (i + 1) + String::fromUTF8 ("\xc3\x97"), i, true));
                b.setTitle ("Oversampling " + String (i + 1) + "x");
                describe (b, about[i]);
                b.setBounds (oversamplingX() + i * 38, 20, 39, 24);
                b.setExplicitFocusOrder (order++);
                b.onClick = [this, i] { oversamplingAttachment->setValueAsCompleteGesture ((float) i); };
                addAndMakeVisible (b);
            }
            oversamplingAttachment = std::make_unique<juce::ParameterAttachment> (*v.getParameter (params::oversampling), [this] (float value)
            {
                for (auto& b : oversampling) b->setToggleState (juce::roundToInt (value) == b->index, juce::dontSendNotification);
            });
            oversamplingAttachment->sendInitialUpdate();
        }
        sizeButton.setBounds (sizeX, 20, sizeW, 24);
        sizeButton.setExplicitFocusOrder (order++);
        sizeButton.onClick = [this] { showSizeMenu(); };
        describe (sizeButton, sizeButton.getDescription());
        addAndMakeVisible (sizeButton);

        sourceLink.setTitle ("Source code on GitHub");
        describe (sourceLink, "Opens Good Knob's source code on GitHub. Good Knob is free software under the GNU Affero General Public License v3.");
        sourceLink.setExplicitFocusOrder (order++);
        sourceLink.setBounds (juce::roundToInt (footLinkX()) - 3, footBaseline - 14, juce::roundToInt (textWidth (linkFont(), sourceLink.getButtonText())) + 7, 21);
        addAndMakeVisible (sourceLink);

        // the bottom strip's left end: undo and redo, 14 px apart like the corner's items
        int x = 24;
        for (auto* k : { &undoKey, &redoKey })
        {
            const int w = juce::roundToInt (textWidth (linkFont(), k->getButtonText()));
            k->setBounds (x - 3, footBaseline - 14, w + 7, 21);
            k->setExplicitFocusOrder (order++);
            addAndMakeVisible (*k);
            x += w + 14;
        }
        undoKey.setTitle ("Undo");
        redoKey.setTitle ("Redo");
        undoKey.onClick = [this] { proc.history.undo(); syncHistory(); };
        redoKey.onClick = [this] { proc.history.redo(); syncHistory(); };
        syncHistory();
        addMouseListener (this, true);
        juce::Desktop::getInstance().addFocusChangeListener (this);
        applyVisibility();
    }

    ~Content() override
    {
        juce::Desktop::getInstance().removeFocusChangeListener (this);
        removeMouseListener (this);
        stopTimer();
        setLookAndFeel (nullptr);
    }

    std::function<void (float)> onScale;
    // Small print never renders below `floor` screen pixels, however small the window.
    float small (float base, float floor) const { return juce::jmax (base, floor / juce::jmax (0.5f, proc.editorScale)); }

    // A control's tooltip, which is also its accessible description.
    static void describe (juce::Component& c, const String& rawText)
    {
        // a number stays on one line with its unit, and a range with both ends
        const String nbsp = String::fromUTF8 ("\xc2\xa0");
        String text = rawText;
        for (auto unit : { " %", " dB", " Hz", " kHz", " s)", " to " })
            text = text.replace (unit, String (unit).replace (" ", nbsp));
        c.setDescription (text);
        if (auto* t = dynamic_cast<juce::SettableTooltipClient*> (&c)) t->setTooltip (text);
    }

    // The compare segments and copy key, after a switch or a copy (and from the timer).
    void syncCompare()
    {
        const int slot = proc.compareSlot();
        for (auto& b : compare) b->setToggleState (b->index == slot, juce::dontSendNotification);
        const String other = slot == 0 ? "B" : "A";
        copyKey.setButtonText (juce::Time::getMillisecondCounter() < copiedUntil ? "COPIED" : "COPY TO " + other);
        if (copyKey.getTitle() != "Copy to " + other)
        {
            copyKey.setTitle ("Copy to " + other);
            describe (copyKey, "Copies these settings to " + other + ", replacing what " + other + " held.");
        }
    }

    // The undo and redo keys: enabled when there is a step, which their tooltips name.
    void syncHistory()
    {
       #if JUCE_MAC
        const String undoKeys = "Cmd+Z", redoKeys = "Cmd+Shift+Z";
       #else
        const String undoKeys = "Ctrl+Z", redoKeys = "Ctrl+Y";
       #endif
        auto& h = proc.history;
        auto sync = [] (FootKey& k, bool can, const String& tip)
        {
            if (k.isEnabled() != can) k.setEnabled (can);
            if (k.getProperties()["tip"].toString() != tip) { k.getProperties().set ("tip", tip); describe (k, tip); }
        };
        const bool u = h.canUndo(), r = h.canRedo();
        sync (undoKey, u, u ? "Undoes the last change: " + h.undoName() + " (" + undoKeys + ")." : String ("Nothing to undo."));
        sync (redoKey, r, r ? "Redoes the change you undid: " + h.redoName() + " (" + redoKeys + ")." : String ("Nothing to redo."));
    }

    void syncScale()
    {
        sizeButton.scale = proc.editorScale;
        repaint();   // small print sizes and the size label depend on the scale
    }

    void showSizeMenu()
    {
        juce::PopupMenu menu;
        menu.setLookAndFeel (&look);
        for (float s : { 0.75f, 1.0f, 1.5f, 2.0f })
            menu.addItem (String (juce::roundToInt (s * 100.0f)) + " %", true, std::abs (s - proc.editorScale) < 0.01f,
                          [this, s] { if (onScale) onScale (s); });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&sizeButton).withMinimumWidth (sizeW));
    }

    // 30 Hz, from the editor's timer.
    void tick()
    {
        auto take = [] (std::atomic<float>& a) { return a.exchange (0.0f, std::memory_order_relaxed); };
        for (int ch = 0; ch < 2; ++ch)
        {
            const float o = take (proc.meters.outPeak[ch]);
            inPeak[ch].feed (take (proc.meters.inPeak[ch]));
            outPeak[ch].feed (o);
            if (o >= 1.0f) overLatched = true;
        }
        inNumber.feed (juce::jmax (inPeak[0].bar, inPeak[1].bar));
        outNumber.feed (juce::jmax (outPeak[0].bar, outPeak[1].bar));
        const float gr[] = { take (proc.meters.grLow), take (proc.meters.grMid), take (proc.meters.grHigh), take (proc.meters.grLimiter) };
        for (int i = 0; i < 4; ++i) grHeld[i] = gr[i] > grHeld[i] ? gr[i] : grHeld[i] * 0.9f;
        if (const int r = proc.meters.restarts.load (std::memory_order_relaxed); r != restartsSeen)
        {
            restartsSeen = r;   // playback started: the true peak is measured from here too
            truePeakMax = 0.0f;
        }
        truePeakMax = juce::jmax (truePeakMax, take (proc.meters.outTruePeak));
        auto latest = [] (const std::atomic<float>& a) { return a.load (std::memory_order_relaxed); };
        inLufs = latest (proc.meters.inLufs);
        outLufs = latest (proc.meters.outLufs);
        inIntegrated = latest (proc.meters.inIntegrated);
        outIntegrated = latest (proc.meters.outIntegrated);
        syncHistory();
        if (const float m = std::round (proc.meters.matchDb.load (std::memory_order_relaxed) * 10.0f) / 10.0f;
            ! juce::approximatelyEqual (m, matchKey.correctionDb))
        {
            matchKey.correctionDb = m;
            matchKey.repaint();
        }
        syncCompare();   // a host may load a state with the other slot selected

        if (motionPending()) animate();   // also catches bypass changes made by host automation
        for (int s : { (int) sIn, (int) sCharacter, (int) sLimiter, (int) sOut })
            repaint (leafRect (s).withTop (meterTop - 4).withBottom (rowFoot + footH + 2));
        repaint (readoutArea (sIn));
        repaint (readoutArea (sOut));
    }

    void paint (Graphics& g) override
    {
        g.fillAll (milk);
        paintHeader (g);
        for (int s = 0; s < numStages; ++s) paintStage (g, s);
        paintWires (g);
    }

    void mouseMove (const juce::MouseEvent& e) override { hoverStage = stageAt (e.getEventRelativeTo (this).getPosition()); updateActive(); }
    void mouseExit (const juce::MouseEvent& e) override
    {
        if (! getLocalBounds().contains (e.getEventRelativeTo (this).getPosition())) { hoverStage = -1; updateActive(); }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto p = e.getEventRelativeTo (this).getPosition();
        if (overLatched && leafRect (sOut).withTop (meterTop).contains (p)) { overLatched = false; repaint(); }
        if (readoutArea (sIn).contains (p) || readoutArea (sOut).contains (p))
        {
            proc.restartMeasurement();
            truePeakMax = 0.0f;
            repaint (readoutArea (sOut));
        }
    }

    // Cmd+Z and Cmd+Shift+Z (Ctrl on Windows and Linux, where Ctrl+Y redoes too), when the
    // host passes the keys to the window; the footer keys work either way.
    bool keyPressed (const juce::KeyPress& k) override
    {
        const auto command = juce::ModifierKeys::commandModifier, shift = juce::ModifierKeys::shiftModifier;
        if (k == juce::KeyPress ('z', command, 0)) { proc.history.undo(); syncHistory(); return true; }
        if (k == juce::KeyPress ('z', command | shift, 0) || k == juce::KeyPress ('y', command, 0)) { proc.history.redo(); syncHistory(); return true; }
        return false;
    }
private:
    struct Knob
    {
        KnobSlider s;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
        Stage stage {};
        String caption, detail;
        Rectangle<int> face;
    };
    struct Bypass
    {
        juce::ToggleButton b;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
        Stage stage {};
    };

    // ---- state and motion: no easing, two frames 45 ms apart ----
    bool bypassed (int st) const { for (auto& b : bypasses) if (b->stage == st) return b->b.getToggleState(); return false; }
    // face down when the stage is bypassed, or the whole plugin is: then all five leaves turn over
    bool faceDown (int st) const { return bypassKey.getToggleState() || bypassed (st); }
    int tabTarget (int s) const { return activeStage == s && ! faceDown (s) ? 2 : 0; }
    int leafTarget (int s) const { return faceDown (s) ? 2 : 0; }
    bool motionPending() const
    {
        for (int s = 0; s < numStages; ++s) if (tabStep[s] != tabTarget (s) || leafStep[s] != leafTarget (s)) return true;
        return false;
    }
    void animate()
    {
        if (isTimerRunning()) return;
        timerCallback();
        if (motionPending()) startTimer (45);
    }
    void timerCallback() override
    {
        auto toward = [] (int& v, int target) { if (v != target) v += v < target ? 1 : -1; };
        for (int s = 0; s < numStages; ++s) { toward (tabStep[s], tabTarget (s)); toward (leafStep[s], leafTarget (s)); }
        applyVisibility();
        repaint();
        if (! motionPending()) stopTimer();
    }
    void applyVisibility()
    {
        for (auto& k : knobs)
        {
            // edge-on mid-flip the leaf carries nothing; face down its settings stay readable and live
            k->s.setAlpha (leafStep[k->stage] == 1 ? 0.0f : leafStep[k->stage] == 2 ? faceDownAlpha : 1.0f);
        }
        for (auto& m : modes)
            m->setAlpha (leafStep[sLimiter] == 1 ? 0.0f : leafStep[sLimiter] == 2 ? faceDownAlpha : 1.0f);
    }
    int stageAt (juce::Point<int> p) const
    {
        if (p.y < boardTop - 44 || p.y >= boardBottom) return -1;
        for (int s = 0; s < numStages; ++s) if (p.x >= boardX[s] && p.x < boardX[s] + boardW[s]) return s;
        return -1;
    }
    void globalFocusChanged (juce::Component* c) override
    {
        focusStage = -1;
        for (auto& k : knobs) if (c == &k->s || (c != nullptr && k->s.isParentOf (c))) focusStage = k->stage;
        for (auto& b : bypasses) if (c == &b->b) focusStage = b->stage;
        for (auto& m : modes) if (c == m.get()) focusStage = sLimiter;
        updateActive();
    }
    void updateActive()
    {
        const int a = hoverStage >= 0 ? hoverStage : focusStage;
        if (a != activeStage) { activeStage = a; animate(); }
    }

    // ---- painting ----
    void paintHeader (Graphics& g)
    {
        const auto title = headerTitle();
        g.setColour (ink); g.setFont (title);
        g.drawSingleLineText (String (ui::productName).toUpperCase(), 24, 42);
        g.setColour (inkQuiet); g.setFont (footSmall());   // the bottom-right corner, under the Out board
        g.drawSingleLineText (versionText(), juce::roundToInt (footVersionX()), footBaseline);
        g.drawSingleLineText (ui::licence, juce::roundToInt (footLicenceX()), footBaseline);
        g.setFont (capsFont (11.0f));
        g.drawText ("SIZE", Rectangle<int> (sizeX - 68, 20, 60, 24), Justification::centredRight);
        g.drawText ("OVERSAMPLING", Rectangle<int> (oversamplingX() - 108, 20, 100, 24), Justification::centredRight);
    }

    // The header: the wordmark at the left; A | B, Bypass, Match Loudness, oversampling and size at the right.
    static juce::Font headerTitle() { return font (Face::labelBold, 28.0f, 0.02f); }
    // The bottom-right corner: version, licence and source link, 14 px apart, ending at the
    // Out board's right edge, on a baseline in the strip below the boards.
    static constexpr int footBaseline = 592;
    static juce::Font footSmall() { return font (Face::mono, 12.0f); }
    static String versionText() { return "v" JucePlugin_VersionString " " + String::fromUTF8 ("\xc2\xb7") + " " GOODKNOB_GIT_SHA; }
    static float footLinkX() { return 936.0f - textWidth (linkFont(), "SOURCE CODE"); }
    static float footLicenceX() { return footLinkX() - 14.0f - textWidth (footSmall(), ui::licence); }
    static float footVersionX() { return footLicenceX() - 14.0f - textWidth (footSmall(), versionText()); }
    static constexpr int sizeW = 76, sizeX = 936 - sizeW;   // the size box ends flush with the Out board
    // The header's groups, right to left from the size box: each group ends 48 px clear of the
    // next one's first mark (a caption's text or a key's edge). A caption sits 8 px before its
    // control; the copy key sits 8 px after the compare segments, and BYPASS 8 px before
    // MATCH LOUDNESS. The compare segments have no caption: their copy key names them.
    static constexpr int headerY = 20, headerH = 24, abW = 31, copyW = 76, bypassW = 76, matchW = 124, groupGap = 48;
    static int captionX (int controlX, const char* text) { return juce::roundToInt ((float) (controlX - 8) - textWidth (capsFont (11.0f), text)); }
    static int oversamplingX() { return captionX (sizeX, "SIZE") - groupGap - (2 * 38 + 1); }
    struct HeaderLayout { int compareX, copyX, bypassX, matchX; };
    static HeaderLayout headerLayout()
    {
        const int oversamplingText = captionX (oversamplingX(), "OVERSAMPLING");
        HeaderLayout h {};
        h.matchX = oversamplingText - groupGap - matchW;
        h.bypassX = h.matchX - 8 - bypassW;
        h.copyX = h.bypassX - groupGap - copyW;
        h.compareX = h.copyX - 8 - (2 * abW - 1);
        return h;
    }
    // The In and Out leaves' loudness readouts: three rows between the gain value and the meter
    // caption, around the band where the Limiter has its mode row.
    static constexpr int rowLoudness = 254, readoutPitch = 18, readoutRows = 3;
    static Rectangle<int> readoutArea (int s) { return leafRect (s).withY (rowLoudness - 4).withHeight (readoutRows * readoutPitch + 6); }

    void paintStage (Graphics& g, int s)
    {
        const auto hue = stageHue[s];
        const auto board = boardRect (s).toFloat();
        const float h = (float) (tabH[s] + 3 * tabStep[s] - (leafStep[s] == 2 ? 6 : 0));
        const Rectangle<float> tab (board.getX(), board.getY() - h, tabWidth (s), h);
        g.setColour (hue); g.fillPath (tabPath (tab, true));
        g.setColour (tabInk (s)); g.setFont (tabFont());
        g.drawText (stageName[s], tab.withTrimmedLeft (12.0f).withTrimmedRight (shoulder + 8.0f).withHeight (juce::jmin (h, 30.0f)),
                    Justification::centredLeft);
        g.setColour (hue); g.fillRect (board);
        paintLeaf (g, s);
    }

    // The chain, drawn as a wire from each tab to the next.
    void paintWires (Graphics& g)
    {
        const float y = (float) boardTop - 12.0f;
        g.setColour (ink);
        for (int s = 0; s + 1 < numStages; ++s)
        {
            const float h = (float) (tabH[s] + 3 * tabStep[s] - (leafStep[s] == 2 ? 6 : 0));
            const float edge = (float) boardX[s] + tabWidth (s) - shoulder * (12.0f / h);
            juce::Path arrow;
            arrow.addArrow ({ edge + 5.0f, y, (float) boardX[s + 1] - 4.0f, y }, 1.5f, 7.0f, 7.0f);
            g.fillPath (arrow);
        }
    }

    void paintLeaf (Graphics& g, int s)
    {
        const auto hue = stageHue[s];
        const auto leaf = leafRect (s).toFloat();
        if (leafStep[s] == 1)   // edge-on, mid-flip
        {
            const auto edge = leaf.withSizeKeepingCentre (leaf.getWidth() * 0.16f, leaf.getHeight());
            g.setColour (hue.darker (0.4f)); g.fillRect (edge.translated (2.0f, 2.0f));
            g.setColour (hue.interpolatedWith (milk, 0.5f)); g.fillRect (edge);
            return;
        }
        const bool faceDown = leafStep[s] == 2;
        g.setColour (hue.darker (0.4f)); g.fillRect (leaf.translated (2.0f, 2.0f));   // one short hard shadow
        g.setColour (faceDown ? hue.interpolatedWith (milk, 0.68f) : leafColour (hue)); g.fillRect (leaf);
        if (faceDown)   // the back of the leaf: frosted, hatched
        {
            Graphics::ScopedSaveState keep (g);
            g.reduceClipRegion (leaf.toNearestInt());
            g.setColour (hue.darker (0.3f).withAlpha (0.22f));
            for (float t = -leaf.getHeight(); t < leaf.getWidth(); t += 9.0f)
                g.drawLine (leaf.getX() + t, leaf.getBottom(), leaf.getX() + t + leaf.getHeight(), leaf.getY(), 1.0f);
        }
        punchHoles (g, leaf, hue);
        if (faceDown) g.beginTransparencyLayer (faceDownAlpha);
        paintLeafContent (g, s);
        if (faceDown) g.endTransparencyLayer();
    }

    void paintLeafContent (Graphics& g, int s)
    {
        const auto hue = stageHue[s];
        const auto leaf = leafRect (s);
        for (auto& k : knobs)
        {
            if (k->stage != s) continue;
            const Rectangle<float> row ((float) leaf.getX(), (float) k->face.getY() - 18.0f, (float) leaf.getWidth(), 14.0f);
            const auto name = capsFont (12.0f), detail = font (Face::mono, small (11.0f, 9.0f));
            const float wName = textWidth (name, k->caption), wDetail = k->detail.isEmpty() ? 0.0f : textWidth (detail, k->detail) + 6.0f;
            const float x = row.getCentreX() - (wName + wDetail) * 0.5f;
            g.setColour (ink); g.setFont (name);
            g.drawText (k->caption, row.withX (x).withWidth (wName + 2.0f), Justification::centredLeft);
            if (wDetail > 0.0f)
            {
                g.setColour (quiet (hue)); g.setFont (detail);
                g.drawText (k->detail, row.withX (x + wName + 6.0f).withWidth (wDetail), Justification::centredLeft);
            }
        }
        if (s == sEq)
        {
            g.setColour (quiet (hue).withAlpha (0.35f));
            for (int i = 1; i < 3; ++i) g.fillRect (leaf.getX() + 18, eqTop[i] - 13, leaf.getWidth() - 36, 1);
        }
        if (s == sIn || s == sOut) paintLevelMeter (g, s);
        if (s == sIn || s == sOut) paintReadouts (g, s);
        if (s == sCharacter || s == sLimiter) paintGainReduction (g, s);
    }

    void meterCaption (Graphics& g, int s, const String& text)
    {
        g.setColour (quiet (stageHue[s])); g.setFont (capsFont (11.0f));
        g.drawText (text, leafRect (s).withY (rowMeterCaption).withHeight (14), Justification::centred);
    }

    void paintLevelMeter (Graphics& g, int s)
    {
        const auto hue = stageHue[s];
        const auto leaf = leafRect (s);
        const auto* peak = s == sIn ? inPeak : outPeak;
        const bool over = s == sOut && overLatched;
        meterCaption (g, s, "PEAK dBFS");
        const float gx = (float) centreX (s) - 27.0f, h = (float) (meterBottom - meterTop);
        for (int ch = 0; ch < 2; ++ch)
        {
            const Rectangle<float> bar (gx + 17.0f * (float) ch, (float) meterTop, 14.0f, h);
            g.setColour (ink.withAlpha (0.1f)); g.fillRect (bar);
            const float lin = peak[ch].bar;
            if (lin > 0.001f)
            {
                g.setColour (ink);
                g.fillRect (bar.withTrimmedTop (h * (1.0f - dbFraction (juce::Decibels::gainToDecibels (lin)))));
            }
            if (over) { g.setColour (vermilion); g.fillRect (bar.withHeight (5.0f)); }
            g.setColour (quiet (hue)); g.setFont (capsFont (11.0f));
            g.drawText (ch == 0 ? "L" : "R", bar.withY ((float) rowNames).withHeight (13.0f), Justification::centred);
        }
        g.setFont (font (Face::mono, small (9.5f, 8.5f)));
        for (int db : { -6, -12, -24, -36, -48 })
        {
            const float y = (float) meterBottom - h * dbFraction ((float) db);
            g.setColour (leafColour (hue)); g.fillRect (gx, y - 0.5f, 31.0f, 1.0f);   // notch across both bars
            g.setColour (quiet (hue));
            g.drawText (String (db).replace ("-", minus), Rectangle<float> (gx + 35.0f, y - 6.0f, 26.0f, 12.0f), Justification::centredLeft);
        }
        g.drawText ("0", Rectangle<float> (gx + 35.0f, (float) meterTop - 4.0f, 26.0f, 12.0f), Justification::centredLeft);
        g.setColour (ink); g.setFont (font (Face::monoBold, 13.0f));
        g.drawText (peakText ((s == sIn ? inNumber : outNumber).number), leaf.withY (rowReadout).withHeight (17), Justification::centred);
        if (over)   // click the Out meter to clear
        {
            const auto box = Rectangle<int> (leaf.getX() + 12, rowFoot, leaf.getWidth() - 24, footH);
            g.setColour (vermilion); g.fillRect (box);
            g.setColour (milk); g.setFont (capsFont (12.0f));
            g.drawText ("OVER 0 dBFS", box, Justification::centred);
        }
    }

    // LUFS: short-term loudness, the last 3 s. dBTP: the highest true peak since the last click
    // here, vermilion when it is over 0 dBTP.
    // In: the input's short-term and integrated loudness, and the output's short-term loudness
    // relative to it. Out: the output's short-term and integrated loudness and highest true peak.
    void paintReadouts (Graphics& g, int s)
    {
        const auto leaf = leafRect (s);
        const String dash = String::fromUTF8 ("\xe2\x80\x94");
        auto lufs = [&] (float v) { return v > -70.0f ? (v >= 0.05f ? "+" : "") + String (v, 1).replace ("-", minus) : dash; };
        const bool over = truePeakMax > 0.0f && juce::Decibels::gainToDecibels (truePeakMax) >= 0.05f;
        const bool both = inLufs > -70.0f && outLufs > -70.0f;
        struct Row { String name, value; Colour colour; };
        const Row rows[] = { { "LUFS", lufs (s == sIn ? inLufs : outLufs), ink },
                             { "INT", lufs (s == sIn ? inIntegrated : outIntegrated), ink },
                             s == sIn ? Row { "OUT" + minus + "IN", both ? signedNumber (outLufs - inLufs) : dash, ink }
                                      : Row { "dBTP", peakText (truePeakMax), over ? vermilion : ink } };
        const auto caption = capsFont (11.0f), value = font (Face::monoBold, 13.0f);
        for (int i = 0; i < readoutRows; ++i)
        {
            // caption and value on one baseline, where the value would sit centred in its row
            const auto r = Rectangle<int> (leaf.getX() + 12, rowLoudness + i * readoutPitch, leaf.getWidth() - 24, 16).toFloat();
            const int baseline = juce::roundToInt (r.getCentreY() + (value.getAscent() - value.getDescent()) * 0.5f);
            g.setColour (quiet (stageHue[s])); g.setFont (caption);
            g.drawSingleLineText (rows[i].name, juce::roundToInt (r.getX()), baseline);
            g.setColour (rows[i].colour); g.setFont (value);
            g.drawSingleLineText (rows[i].value, juce::roundToInt (r.getRight()), baseline, Justification::right);
        }
    }

    void paintGainReduction (Graphics& g, int s)
    {
        const auto hue = stageHue[s];
        const int n = s == sCharacter ? 3 : 1, cx = centreX (s);
        const float h = (float) (meterBottom - meterTop), w = 30.0f, pitch = 62.0f;
        const float left = (float) cx - pitch * (float) (n - 1) * 0.5f - w * 0.5f;
        meterCaption (g, s, "GAIN REDUCTION dB");
        const char* names[] = { "LOW", "MID", "HIGH" };
        for (int i = 0; i < n; ++i)
        {
            const float v = s == sCharacter ? grHeld[i] : grHeld[3];
            const Rectangle<float> bar (left + pitch * (float) i, (float) meterTop, w, h);
            g.setColour (ink.withAlpha (0.1f)); g.fillRect (bar);
            g.setColour (ink); g.fillRect (bar.withHeight (h * juce::jlimit (0.0f, 1.0f, v / 12.0f)));
            const auto column = bar.withSizeKeepingCentre (60.0f, h);
            if (n == 3)
            {
                g.setColour (quiet (hue)); g.setFont (capsFont (11.0f));
                g.drawText (names[i], column.withY ((float) rowNames).withHeight (13.0f), Justification::centred);
            }
            g.setColour (ink); g.setFont (font (Face::monoBold, 13.0f));
            g.drawText (String (v, 1), column.withY ((float) rowReadout).withHeight (17.0f), Justification::centred);
        }
        g.setFont (font (Face::mono, small (9.5f, 8.5f)));
        for (int db : { 0, 3, 6, 9, 12 })
        {
            const float y = juce::jlimit ((float) meterTop + 2.0f, (float) meterBottom - 2.0f, (float) meterTop + h * (float) db / 12.0f);
            if (db > 0 && db < 12)
            {
                g.setColour (leafColour (hue));   // notches across every bar
                for (int i = 0; i < n; ++i) g.fillRect (left + pitch * (float) i, y - 0.5f, w, 1.0f);
            }
            g.setColour (quiet (hue));
            g.drawText (String (db), Rectangle<float> (left - 30.0f, y - 6.0f, 24.0f, 12.0f), Justification::centredRight);
        }
    }

    GoodKnobProcessor& proc;
    Look look;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<Bypass>> bypasses;
    SizeButton sizeButton;
    std::vector<std::unique_ptr<ModeButton>> modes;
    std::unique_ptr<juce::ParameterAttachment> modeAttachment;
    std::vector<std::unique_ptr<ModeButton>> oversampling;
    std::unique_ptr<juce::ParameterAttachment> oversamplingAttachment;
    LinkButton sourceLink { "SOURCE CODE", ui::sourceUrl };
    std::vector<std::unique_ptr<ModeButton>> compare;
    HeaderKey copyKey { "Copy" };
    juce::uint32 copiedUntil = 0;
    BypassKey bypassKey;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;
    MatchKey matchKey;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> matchAttachment;
    TipZone readouts, inReadouts;
    FootKey undoKey { "UNDO" }, redoKey { "REDO" };
    juce::TooltipWindow tooltips { this, 700 };   // a child, so it scales with the window and wears its look

    Peak inPeak[2], outPeak[2], inNumber, outNumber;
    float grHeld[4] {}, truePeakMax = 0.0f;
    float inLufs = -HUGE_VALF, outLufs = -HUGE_VALF, inIntegrated = -HUGE_VALF, outIntegrated = -HUGE_VALF;
    int restartsSeen = 0;
    bool overLatched = false;
    int hoverStage = -1, focusStage = -1, activeStage = -1;
    int tabStep[numStages] {}, leafStep[numStages] {};
};

GoodKnobEditor::GoodKnobEditor (GoodKnobProcessor& p)
    : AudioProcessorEditor (&p), proc (p), content (std::make_unique<Content> (p))
{
    setOpaque (true);
    setLookAndFeel (&content->getLookAndFeel());   // for the resize corner
    addAndMakeVisible (*content);
    content->setBounds (0, 0, ui::baseWidth, ui::baseHeight);
    constrainer.setFixedAspectRatio ((double) ui::baseWidth / ui::baseHeight);
    constrainer.setSizeLimits (ui::baseWidth * 3 / 4, ui::baseHeight * 3 / 4, ui::baseWidth * 2, ui::baseHeight * 2);
    setConstrainer (&constrainer);
    setResizable (true, true);
    content->onScale = [this] (float s) { setSize (juce::roundToInt ((float) ui::baseWidth * s), juce::roundToInt ((float) ui::baseHeight * s)); };
    setSize (juce::roundToInt ((float) ui::baseWidth * p.editorScale), juce::roundToInt ((float) ui::baseHeight * p.editorScale));
    startTimerHz (30);
}

GoodKnobEditor::~GoodKnobEditor()
{
    stopTimer();
    setConstrainer (nullptr);
    setLookAndFeel (nullptr);
}

void GoodKnobEditor::paint (juce::Graphics& g) { g.fillAll (milk); }

void GoodKnobEditor::resized()
{
    const float s = (float) getWidth() / (float) ui::baseWidth;
    content->setTransform (juce::AffineTransform::scale (s));
    proc.editorScale = s;
    content->syncScale();
}

void GoodKnobEditor::timerCallback() { content->tick(); }
