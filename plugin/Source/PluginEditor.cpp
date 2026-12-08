#include "PluginEditor.h"
#include "BinaryData.h"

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
const Colour hueIn (0xffe2702a), hueEq (0xfff0c232), hueCh (0xff4c9844), hueLim (0xff17979a), hueOut (0xff2a4bb0),
             hueInfo (0xff5f41d6);

// Secondary text on a leaf: ink leaning toward the board's hue.
Colour quiet (Colour hue) { return ink.interpolatedWith (hue, 0.32f); }
// The acetate leaf over a board: near-white, carrying a little of the board through.
Colour leafColour (Colour hue) { return milk.interpolatedWith (hue, 0.1f); }

// ---- type: Barlow Semi Condensed for names, Overpass Mono for values the plugin reports,
// Literata only in the Measured panel. All embedded, so macOS and Windows render alike. ----
enum class Face { label, labelBold, mono, monoBold, serif, serifBold };

juce::Font font (Face f, float height, float tracking = 0.0f)
{
    static const juce::Typeface::Ptr faces[] = {
        juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensed500_ttf, BinaryData::BarlowSemiCondensed500_ttfSize),
        juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensed700_ttf, BinaryData::BarlowSemiCondensed700_ttfSize),
        juce::Typeface::createSystemTypefaceFor (BinaryData::OverpassMono500_ttf, BinaryData::OverpassMono500_ttfSize),
        juce::Typeface::createSystemTypefaceFor (BinaryData::OverpassMono700_ttf, BinaryData::OverpassMono700_ttfSize),
        juce::Typeface::createSystemTypefaceFor (BinaryData::Literata400_ttf, BinaryData::Literata400_ttfSize),
        juce::Typeface::createSystemTypefaceFor (BinaryData::Literata600_ttf, BinaryData::Literata600_ttfSize),
    };
    return juce::Font (juce::FontOptions (faces[(int) f]).withHeight (height).withKerningFactor (tracking));
}
juce::Font capsFont (float h) { return font (Face::labelBold, h, 0.08f); }
// Face down, a leaf's settings stay live and readable: dimmed only this far.
constexpr float faceDownAlpha = 0.86f;
float textWidth (const juce::Font& f, const String& s) { return juce::GlyphArrangement::getStringWidth (f, s); }

// ---- numbers ----
const String minus = String::fromUTF8 ("\xe2\x88\x92");
String signedDb (double v)
{
    const double r = std::round (v * 10.0) / 10.0;
    if (std::abs (r) < 0.05) return "0.0 dB";
    return (r > 0.0 ? String ("+") : minus) + String (std::abs (r), 1) + " dB";
}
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
constexpr int boardTop = 98, boardBottom = 576, panelTop = 60;
// Rows every board shares, so knobs, meters and bypasses line up along the chain.
constexpr int rowCaption = 140, rowKnob = 158, rowMeterCaption = 312, meterTop = 330, meterBottom = 488,
              rowNames = 492, rowReadout = 507, rowFoot = 532, footH = 26;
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
        setValue (getValue() + dir * (k.getModifiers().isShiftDown() ? fine : step), juce::sendNotificationSync);
        return true;
    }
};

// One segment of the window-size control.
struct SizeButton final : juce::Button
{
    explicit SizeButton (float s) : Button (String (juce::roundToInt (s * 100.0f))), scale (s)
    {
        setTitle ("Window size " + getButtonText() + " percent");
        setWantsKeyboardFocus (true);
    }
    const float scale;
    void paintButton (Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat();
        const bool on = getToggleState() || down;
        if (on || over) { g.setColour (on ? ink : ink.withAlpha (0.1f)); g.fillRect (r); }
        g.setColour (ink); g.drawRect (r, 1.5f);
        g.setColour (on ? milk : ink); g.setFont (font (Face::monoBold, 12.0f));
        g.drawText (getButtonText(), r, Justification::centred);
        if (hasKeyboardFocus (false)) focusRing (g, r.reduced (3.5f), on ? milk : ink);
    }
};

// One segment of the limiter's mode switch: abutting ink-outlined segments like the size
// control's, in key type because the modes are names, not numbers.
struct ModeButton final : juce::Button
{
    ModeButton (const String& name, int i) : Button (name), index (i) { setWantsKeyboardFocus (true); }
    const int index;   // the Limiter Mode choice this segment selects
    void paintButton (Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat();
        const bool on = getToggleState() || down;
        if (on || over) { g.setColour (on ? ink : ink.withAlpha (0.1f)); g.fillRect (r); }
        g.setColour (ink); g.drawRect (r, 1.5f);
        g.setColour (on ? milk : ink); g.setFont (capsFont (13.0f));
        g.drawText (getButtonText().toUpperCase(), r, Justification::centred);
        if (hasKeyboardFocus (false)) focusRing (g, r.reduced (3.5f), on ? milk : ink);
    }
};

// The Measured panel's index tab, in the header. It rises like a stage tab and, when open,
// reaches down to join its violet board.
struct MeasuredTab final : juce::Button
{
    MeasuredTab() : Button ("Measured")
    {
        setTitle ("Measured");
        setDescription ("How closely each stage matches, the licence and the version");
        setWantsKeyboardFocus (true);
    }
    int rise = 0;   // 0..2, stepped by the editor
    void paintButton (Graphics& g, bool, bool) override
    {
        const auto r = getLocalBounds().toFloat().withTrimmedTop (6.0f - 3.0f * (float) rise);
        g.setColour (hueInfo); g.fillPath (tabPath (r, false));
        const auto text = r.withTrimmedLeft (shoulder + 8.0f).withTrimmedRight (12.0f).withHeight (32.0f);
        g.setColour (milk); g.setFont (tabFont());
        g.drawText ("MEASURED", text, Justification::centredLeft);
        if (hasKeyboardFocus (false))
            focusRing (g, text.withSizeKeepingCentre (text.getWidth() + 8.0f, 22.0f).translated (-4.0f, 0.0f), milk);
    }
};

// An outlined ink button: the Measured panel's way back.
struct InkButton final : juce::Button
{
    explicit InkButton (const String& text) : Button (text) { setWantsKeyboardFocus (true); }
    void paintButton (Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (4.0f);
        if (down) { g.setColour (ink); g.fillRect (r); }
        g.setColour (ink); g.drawRect (r, over ? 2.25f : 1.5f);
        g.setColour (down ? milk : ink); g.setFont (capsFont (13.0f));
        g.drawText (getButtonText().toUpperCase(), r, Justification::centred);
        if (hasKeyboardFocus (false)) focusRing (g, r.expanded (3.0f));
    }
};

// A link on the Measured panel: mono ink text, underlined, that opens the browser.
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
        const auto f = font (Face::monoBold, 12.0f);
        const float w = textWidth (f, getButtonText());
        const auto r = getLocalBounds().toFloat();
        g.setColour (ink); g.setFont (f);
        g.drawText (getButtonText(), r.withWidth (w + 1.0f), Justification::centredLeft);
        g.fillRect (0.0f, r.getBottom() - 2.5f, w, over || down ? 1.5f : 1.0f);
        if (hasKeyboardFocus (false)) focusRing (g, r.withWidth (w).expanded (3.0f, 1.0f));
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

void drawRich (Graphics& g, const String& text, const juce::Font& f, Colour c, Rectangle<float> area, float lineGap)
{
    juce::AttributedString a;
    a.append (text, f, c);
    a.setLineSpacing (lineGap);
    a.setWordWrap (juce::AttributedString::byWord);
    a.setJustification (Justification::topLeft);
    a.draw (g, area);
}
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
                         int size, int boxH, double valueSize, int top, Kind kind)
        {
            auto& k = *knobs.emplace_back (std::make_unique<Knob>());
            k.stage = st; k.caption = caption; k.detail = detail;
            k.face = { centreX (st) - size / 2, top, size, size };
            auto& s = k.s;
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
            b.b.setTitle (String (st == sEq ? "EQ" : st == sCharacter ? "Character" : "Limiter") + " bypass");
            const auto leaf = leafRect (st);
            b.b.setBounds (leaf.getX() + 12, rowFoot - 4, leaf.getWidth() - 24, footH + 8);
            b.b.setExplicitFocusOrder (order++);
            b.b.onClick = [this] { animate(); };
            b.att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (v, id, b.b);
            addAndMakeVisible (b.b);
        };

        knob (params::inputGain, sIn, "GAIN", "", "Input gain", 72, 22, 15, rowKnob, gain);
        knob (params::eqLow, sEq, "LOW", "180 Hz", "EQ low, 180 hertz", 60, 20, 14, eqTop[0] + 18, eq);
        knob (params::eqMid, sEq, "MID", "637 Hz", "EQ mid, 637 hertz", 60, 20, 14, eqTop[1] + 18, eq);
        knob (params::eqHigh, sEq, "HIGH", "10 kHz", "EQ high, 10 kilohertz", 60, 20, 14, eqTop[2] + 18, eq);
        bypass (params::eqBypass, sEq);
        knob (params::character, sCharacter, "AMOUNT", "", "Character amount", 116, 30, 22, rowKnob, amount);
        bypass (params::characterBypass, sCharacter);
        knob (params::limiterDrive, sLimiter, "INPUT GAIN", "", "Limiter input gain", 84, 22, 16, rowKnob, drive);
        {
            // Fitted | Clean, as wide as the bypass key below and sharing their middle edge
            const auto leaf = leafRect (sLimiter);
            const int x = leaf.getX() + 16, half = (leaf.getWidth() - 32) / 2;
            const char* const names[] = { "Fitted", "Clean" };
            const char* const about[] = { "The limiter as measured: loud and punchy",
                                          "Steady on bass, no tail after a hit, true peaks at or below â" "0.1 dBTP" };
            for (int i = 0; i < 2; ++i)
            {
                auto& m = *modes.emplace_back (std::make_unique<ModeButton> (names[i], i));
                m.setTitle (String ("Limiter mode ") + names[i]);
                m.setDescription (String::fromUTF8 (about[i]));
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
        knob (params::outputGain, sOut, "GAIN", "", "Output gain", 72, 22, 15, rowKnob, gain);

        for (int i = 0; i < 4; ++i)
        {
            auto& b = *sizes.emplace_back (std::make_unique<SizeButton> (std::array { 0.75f, 1.0f, 1.5f, 2.0f }[(size_t) i]));
            b.setBounds (664 + i * 38, 20, 39, 24);
            b.setExplicitFocusOrder (order++);
            b.onClick = [this, &b] { if (onScale) onScale (b.scale); };
            addAndMakeVisible (b);
        }
        measuredTab.setExplicitFocusOrder (order++);
        measuredTab.onClick = [this] { setInfo (! showInfo); };
        measuredTab.onStateChange = [this] { measuredHover = measuredTab.isOver(); animate(); };
        addAndMakeVisible (measuredTab);
        sourceLink.setTitle ("Source code on GitHub");
        sourceLink.setExplicitFocusOrder (order++);
        sourceLink.setBounds (66, 428, 300, 18);
        addChildComponent (sourceLink);
        backButton.setTitle ("Back to the controls");
        backButton.setExplicitFocusOrder (order++);
        backButton.onClick = [this] { setInfo (false); };
        backButton.setBounds (62, 492, 196, 40);
        addChildComponent (backButton);

        setInfo (false);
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

    void syncScale()
    {
        for (auto& b : sizes) b->setToggleState (std::abs (b->scale - proc.editorScale) < 0.01f, juce::dontSendNotification);
        repaint();   // small print sizes depend on the scale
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
        const float gr[] = { proc.meters.grLow.load(), proc.meters.grMid.load(), proc.meters.grHigh.load(), proc.meters.grLimiter.load() };
        for (int i = 0; i < 4; ++i) grHeld[i] = gr[i] > grHeld[i] ? gr[i] : grHeld[i] * 0.9f;

        if (motionPending()) animate();   // also catches bypass changes made by host automation
        if (panelStep == 0)
            for (int s : { (int) sIn, (int) sCharacter, (int) sLimiter, (int) sOut })
                repaint (leafRect (s).withTop (meterTop - 4).withBottom (rowFoot + footH + 2));
    }

    void paint (Graphics& g) override
    {
        g.fillAll (milk);
        paintHeader (g);
        if (panelStep < 2)
        {
            for (int s = 0; s < numStages; ++s) paintStage (g, s);
            paintWires (g);
        }
        if (panelStep > 0) paintPanel (g);
    }

    void mouseMove (const juce::MouseEvent& e) override { hoverStage = stageAt (e.getEventRelativeTo (this).getPosition()); updateActive(); }
    void mouseExit (const juce::MouseEvent& e) override
    {
        if (! getLocalBounds().contains (e.getEventRelativeTo (this).getPosition())) { hoverStage = -1; updateActive(); }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto p = e.getEventRelativeTo (this).getPosition();
        if (overLatched && panelStep == 0 && leafRect (sOut).withTop (meterTop).contains (p)) { overLatched = false; repaint(); }
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::escapeKey && showInfo) { setInfo (false); return true; }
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
    int tabTarget (int s) const { return activeStage == s && ! bypassed (s) ? 2 : 0; }
    int leafTarget (int s) const { return bypassed (s) ? 2 : 0; }
    bool motionPending() const
    {
        for (int s = 0; s < numStages; ++s) if (tabStep[s] != tabTarget (s) || leafStep[s] != leafTarget (s)) return true;
        return panelStep != (showInfo ? 2 : 0) || measuredTab.rise != (measuredHover || showInfo ? 2 : 0);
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
        toward (panelStep, showInfo ? 2 : 0);
        toward (measuredTab.rise, measuredHover || showInfo ? 2 : 0);
        applyVisibility();
        repaint();
        measuredTab.repaint();
        if (! motionPending()) stopTimer();
    }
    void applyVisibility()
    {
        const bool controls = panelStep == 0;
        for (auto& k : knobs)
        {
            k->s.setVisible (controls);
            // edge-on mid-flip the leaf carries nothing; face down its settings stay readable and live
            k->s.setAlpha (leafStep[k->stage] == 1 ? 0.0f : leafStep[k->stage] == 2 ? faceDownAlpha : 1.0f);
        }
        for (auto& b : bypasses) b->b.setVisible (controls);
        for (auto& m : modes)
        {
            m->setVisible (controls);
            m->setAlpha (leafStep[sLimiter] == 1 ? 0.0f : leafStep[sLimiter] == 2 ? faceDownAlpha : 1.0f);
        }
        backButton.setVisible (panelStep == 2);
        sourceLink.setVisible (panelStep == 2);
    }
    void setInfo (bool open)
    {
        const bool backHadFocus = backButton.hasKeyboardFocus (false);
        showInfo = open;
        measuredTab.setBounds (836, 10, 100, open ? panelTop - 10 : 42);
        measuredTab.setToggleState (open, juce::dontSendNotification);
        if (open) { hoverStage = -1; updateActive(); }
        animate();
        if (! open && backHadFocus) measuredTab.grabKeyboardFocus();
    }
    int stageAt (juce::Point<int> p) const
    {
        if (showInfo || p.y < boardTop - 44 || p.y >= boardBottom) return -1;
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
        const auto title = font (Face::labelBold, 28.0f, 0.02f);
        g.setColour (ink); g.setFont (title);
        g.drawSingleLineText (String (ui::productName).toUpperCase(), 24, 42);
        g.setColour (inkQuiet); g.setFont (font (Face::mono, 12.0f));
        g.drawSingleLineText ("v" JucePlugin_VersionString, 24 + juce::roundToInt (textWidth (title, String (ui::productName).toUpperCase())) + 10, 42);
        g.setFont (capsFont (11.0f));
        g.drawText ("SIZE %", Rectangle<int> (596, 20, 60, 24), Justification::centredRight);
    }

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

    void paintPanel (Graphics& g)
    {
        const Rectangle<int> board (24, panelTop, 912, boardBottom - panelTop);
        g.setColour (hueInfo);
        if (panelStep == 1) { g.fillRect (board.withTrimmedTop (board.getHeight() / 2)); return; }
        g.fillRect (board);
        const auto leaf = board.reduced (14).toFloat();
        g.setColour (hueInfo.darker (0.4f)); g.fillRect (leaf.translated (2.0f, 2.0f));
        g.setColour (leafColour (hueInfo).interpolatedWith (milk, 0.4f)); g.fillRect (leaf);
        punchHoles (g, leaf, hueInfo);
        const auto q = inkQuiet;   // never violet: tinted text on this panel reads as a link

        // left column: what the numbers are, licence, version
        g.setColour (ink); g.setFont (font (Face::serifBold, 27.0f));
        g.drawText ("Measured", Rectangle<int> (66, 100, 300, 36), Justification::centredLeft);
        drawRich (g, String::fromUTF8 ("Good Knob\xe2\x80\x99s sound is fitted to a commercial mix-bus processor by measurement "
                                       "alone: test signals in, outputs compared, nothing copied. Each figure is how deeply "
                                       "Good Knob nulls against renders of that processor. Lower is closer."),
                  font (Face::serif, 14.5f), ink, { 66.0f, 146.0f, 300.0f, 160.0f }, 5.0f);
        drawRich (g, "Measured at 48 kHz only. Not measured yet: 44.1 and 96 kHz, and real music.",
                  font (Face::serif, 14.5f), ink, { 66.0f, 262.0f, 300.0f, 50.0f }, 5.0f);
        drawRich (g, "Free software under the GNU Affero General Public License v3. Made by Sebastian Mattar.",
                  font (Face::serif, 13.0f), q, { 66.0f, 356.0f, 300.0f, 44.0f }, 3.0f);
        g.setColour (ink); g.setFont (capsFont (12.0f));
        g.drawText ("SOURCE CODE", Rectangle<int> (66, 410, 300, 16), Justification::centredLeft);   // the link below is a component
        g.setColour (q); g.setFont (font (Face::mono, 12.0f));
        g.drawText ("Version " JucePlugin_VersionString, Rectangle<int> (66, 452, 300, 16), Justification::centredLeft);

        // right column: null depth per stage, then what is still open
        const int x0 = 410, w = 484, cStage = 104, cDepth = 144;
        g.setColour (q); g.setFont (capsFont (11.0f));
        g.drawText ("STAGE", x0, 104, cStage, 14, Justification::centredLeft);
        g.drawText ("NULL DEPTH", x0 + cStage, 104, cDepth, 14, Justification::centredLeft);
        g.setColour (ink.withAlpha (0.25f)); g.fillRect (x0, 123, w, 1);
        struct Row { const char* stage; const char* depth; const char* note; };
        const Row rows[] = {
            { "Bypass path", "\xe2\x88\x92" "127 dB", "Latency and fractional delay." },
            { "EQ", "\xe2\x88\x92" "124 to \xe2\x88\x92" "128 dB", "Each band, across \xc2\xb1" "6 dB." },
            { "Limiter", "\xe2\x88\x92" "107 dB", "Fitted mode, default drive. At +12 dB: \xe2\x88\x92" "98 dB on tones, \xe2\x88\x92" "51 dB on noise." },
            { "Character", "\xe2\x88\x92" "48 to \xe2\x88\x92" "61 dB", "Four test renders. Each amount, 0 to 200\xc2\xa0%: \xe2\x88\x92" "56 to\xc2\xa0\xe2\x88\x92" "61\xc2\xa0" "dB." },
        };
        int y = 132;
        for (auto& r : rows)
        {
            g.setColour (ink); g.setFont (font (Face::labelBold, 15.0f));
            g.drawText (r.stage, x0, y, cStage, 20, Justification::centredLeft);
            g.setFont (font (Face::monoBold, 13.5f));
            g.drawText (String::fromUTF8 (r.depth), x0 + cStage, y, cDepth, 20, Justification::centredLeft);
            drawRich (g, String::fromUTF8 (r.note), font (Face::serif, 13.0f), ink,
                      { (float) (x0 + cStage + cDepth), (float) y + 1.0f, (float) (w - cStage - cDepth), 40.0f }, 2.0f);
            y += 46;
            g.setColour (ink.withAlpha (0.12f)); g.fillRect (x0, y - 8, w, 1);
        }

        g.setColour (ink); g.setFont (font (Face::serifBold, 16.0f));
        g.drawText ("Still open", x0, y + 4, w, 22, Justification::centredLeft);
        const char* open[] = {
            "Character above 20 kHz: \xe2\x88\x92" "50.5 dB on sweeps and impulses.",
            "Character on a 250 Hz pump: \xe2\x88\x92" "40 dB.",
            "The attack of a 5 kHz level step: 0.2 to 0.4 dB off for 2 ms.",
            "The high band\xe2\x80\x99s release, fitted as a compromise between two tests.",
            "Input above 0 dBFS into Character: \xe2\x88\x92" "24 to \xe2\x88\x92" "38 dB at +12 dBFS.",
        };
        y += 34;
        for (auto* line : open)
        {
            const Rectangle<float> tag ((float) x0, (float) y + 2.0f, 40.0f, 16.0f);
            g.setColour (ink); g.drawRect (tag, 1.0f);
            g.setFont (capsFont (10.0f)); g.drawText ("OPEN", tag, Justification::centred);
            drawRich (g, String::fromUTF8 (line), font (Face::serif, 13.0f), ink, { (float) x0 + 50.0f, (float) y + 1.0f, (float) w - 50.0f, 22.0f }, 0.0f);
            y += 26;
        }
    }

    GoodKnobProcessor& proc;
    Look look;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<Bypass>> bypasses;
    std::vector<std::unique_ptr<SizeButton>> sizes;
    std::vector<std::unique_ptr<ModeButton>> modes;
    std::unique_ptr<juce::ParameterAttachment> modeAttachment;
    MeasuredTab measuredTab;
    InkButton backButton { "Back to controls" };
    LinkButton sourceLink { ui::sourceText, ui::sourceUrl };

    Peak inPeak[2], outPeak[2], inNumber, outNumber;
    float grHeld[4] {};
    bool overLatched = false, showInfo = false, measuredHover = false;
    int hoverStage = -1, focusStage = -1, activeStage = -1;
    int tabStep[numStages] {}, leafStep[numStages] {}, panelStep = 0;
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
