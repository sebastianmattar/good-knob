#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
using juce::Colour;
const Colour milk (0xffeeebe3), ink (0xff16171a), ink2 (0xff55575c), vermilion (0xffd8381f);
const Colour hueIn (0xffe2702a), hueEq (0xfff0c232), hueCh (0xff4c9844), hueLim (0xff17979a), hueOut (0xff2a4bb0), hueInfo (0xff6a4ce2);

juce::Typeface::Ptr face (bool bold)
{
    static auto medium = juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensed500_ttf, BinaryData::BarlowSemiCondensed500_ttfSize);
    static auto heavy = juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensed700_ttf, BinaryData::BarlowSemiCondensed700_ttfSize);
    return bold ? heavy : medium;
}
juce::Font font (float h, bool bold = false) { return juce::Font (juce::FontOptions (face (bold)).withHeight (h)); }

enum Stage { sIn, sEq, sCharacter, sLimiter, sOut, numStages };
const Colour stageHue[] = { hueIn, hueEq, hueCh, hueLim, hueOut };
const char* stageName[] = { "IN", "EQ", "CHARACTER", "LIMITER", "OUT" };
constexpr int boardX[] = { 24, 148, 350, 616, 818 }, boardW[] = { 118, 196, 260, 196, 118 };
constexpr int tabH[] = { 30, 34, 40, 34, 30 }, railBottom = 78, boardTop = 78, boardBottom = 590;

// ---- look and feel: ink-on-acetate knobs and bypass buttons ----
struct Look : juce::LookAndFeel_V4
{
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
        const float d = juce::jmin (b.getWidth(), b.getHeight()), r = d * 0.5f;
        auto c = b.getCentre();
        const float tr = r - d * 0.06f, th = d * 0.1f, ang = a0 + pos * (a1 - a0);
        juce::Path track, val;
        track.addCentredArc (c.x, c.y, tr, tr, 0, a0, a1, true);
        const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
        const float zero = bipolar ? a0 + 0.5f * (a1 - a0) : a0;
        val.addCentredArc (c.x, c.y, tr, tr, 0, zero, ang, true);
        g.setColour (ink.withAlpha (0.16f)); g.strokePath (track, juce::PathStrokeType (th));
        g.setColour (ink);                   g.strokePath (val, juce::PathStrokeType (th));
        const float cr = r * 0.64f;
        g.setColour (juce::Colours::white); g.fillEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2);
        g.setColour (ink);                  g.drawEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2, 1.5f);
        juce::Path tick;
        tick.startNewSubPath (c.x, c.y - cr * 0.45f); tick.lineTo (c.x, c.y - cr * 0.9f);
        g.strokePath (tick, juce::PathStrokeType (th * 0.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                      juce::AffineTransform::rotation (ang, c.x, c.y));
    }
    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        const bool on = b.getToggleState();   // toggle state = bypassed
        g.setColour (on ? ink : juce::Colours::transparentBlack); g.fillRect (r);
        g.setColour (ink); g.drawRect (r, over ? 2.5f : 1.5f);
        g.setColour (on ? milk : ink);
        g.setFont (font (r.getHeight() * 0.52f, true));
        g.drawText (on ? "BYPASSED" : "BYPASS", r, juce::Justification::centred);
        if (b.hasKeyboardFocus (true)) { g.setColour (vermilion); g.drawRect (r.expanded (2.0f), 1.5f); }
    }
    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (s);
        l->setColour (juce::Label::textColourId, ink); l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
        l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
        l->setFont (font (17, true)); l->setJustificationType (juce::Justification::centred);
        return l;
    }
    juce::Font getLabelFont (juce::Label&) override { return font (17, true); }
};

// ---- meters ----
struct BarMeter : juce::Component
{
    // value in [0,1] filled from the bottom (levels) or from the top (gain reduction)
    float value = 0.0f;
    bool fromTop = false, over = false;
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (ink.withAlpha (0.12f)); g.fillRect (r);
        auto fill = r.reduced (3.0f);
        const float h = fill.getHeight() * juce::jlimit (0.0f, 1.0f, value);
        g.setColour (ink);
        g.fillRect (fromTop ? fill.removeFromTop (h) : fill.removeFromBottom (h));
        if (over) { g.setColour (vermilion); g.fillRect (r.removeFromTop (6.0f)); }
    }
};
struct LevelPair : juce::Component   // two bars, L/R share one value in this version (stereo peak)
{
    BarMeter a, b;
    LevelPair() { addAndMakeVisible (a); addAndMakeVisible (b); }
    void resized() override { auto r = getLocalBounds(); a.setBounds (r.removeFromLeft (r.getWidth() / 2 - 1)); b.setBounds (r.withTrimmedLeft (2)); }
    void set (float v, bool over) { a.value = b.value = v; a.over = b.over = over; repaint(); }
};
float dbToFraction (float db, float lo) { return juce::jlimit (0.0f, 1.0f, (db - lo) / -lo); }   // lo..0 dB
std::pair<float, juce::String> levelText (float lin)
{
    if (lin < 1.0e-5f) return { 0.0f, juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92\xe2\x88\x9e")) };
    const float db = juce::Decibels::gainToDecibels (lin);
    return { dbToFraction (db, -60.0f), juce::String (db, 1).replace ("-", juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92"))) };
}
} // namespace

// ---- the content, laid out at 960x600 ----
class GoodKnobEditor::Content final : public juce::Component, private juce::Button::Listener
{
public:
    explicit Content (GoodKnobProcessor& p) : proc (p)
    {
        setLookAndFeel (&look);
        auto& v = proc.apvts;
        auto knob = [&] (const char* id, Stage st, const char* name, int x, int y, int size, const juce::String& unit)
        {
            auto& k = knobs.emplace_back (std::make_unique<Knob>());
            k->stage = st; k->name = name; k->r = { x, y, size, size };
            k->s.setSliderStyle (juce::Slider::RotaryVerticalDrag);
            k->s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 100, 22);
            k->s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
            k->s.setDoubleClickReturnValue (true, v.getParameter (id)->convertFrom0to1 (v.getParameter (id)->getDefaultValue()));
            k->s.setTitle (name);
            addAndMakeVisible (k->s);
            k->att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (v, id, k->s);
            k->s.setColour (juce::Slider::textBoxTextColourId, ink);
            k->s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            k->s.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
            if (unit == "%") { k->s.textFromValueFunction = [] (double x) { return juce::String (juce::roundToInt (x * 200.0)) + " %"; };
                               k->s.valueFromTextFunction = [] (const juce::String& t) { return t.getDoubleValue() / 200.0; }; }
            else { k->s.textFromValueFunction = [] (double x) { return juce::String (x, 1).replace ("-", juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92"))) + " dB"; };
                   k->s.valueFromTextFunction = [] (const juce::String& t) { return t.retainCharacters ("-0123456789.").getDoubleValue(); }; }
            k->s.updateText();
        };
        knob (params::inputGain, sIn, "Input gain", 24 + 19, 392, 80, "dB");
        knob (params::eqLow, sEq, "EQ Low, 180 hertz", 148 + 72, 158, 64, "dB");
        knob (params::eqMid, sEq, "EQ Mid, 637 hertz", 148 + 72, 268, 64, "dB");
        knob (params::eqHigh, sEq, "EQ High, 10 kilohertz", 148 + 72, 378, 64, "dB");
        knob (params::character, sCharacter, "Character amount", 350 + 70, 130, 120, "%");
        knob (params::limiterDrive, sLimiter, "Limiter input gain", 616 + 56, 140, 84, "dB");
        knob (params::outputGain, sOut, "Output gain", 818 + 19, 392, 80, "dB");

        auto bypass = [&] (const char* id, Stage st)
        {
            auto& b = bypasses.emplace_back (std::make_unique<Bypass>());
            b->stage = st; b->b.setButtonText (juce::String (stageName[st]) + " bypass");
            b->b.setTitle (juce::String (stageName[st]) + " bypass");
            b->b.addListener (this);
            b->b.setBounds (boardX[st] + 22, 538, boardW[st] - 44, 30);
            addAndMakeVisible (b->b);
            b->att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (v, id, b->b);
        };
        bypass (params::eqBypass, sEq); bypass (params::characterBypass, sCharacter); bypass (params::limiterBypass, sLimiter);

        for (auto* m : { &inMeter, &outMeter }) { addAndMakeVisible (*m); }
        inMeter.setBounds (boardX[sIn] + 22, 120, 74, 220);   outMeter.setBounds (boardX[sOut] + 22, 120, 74, 220);
        for (int i = 0; i < 3; ++i) { addAndMakeVisible (grBand[i]); grBand[i].fromTop = true; grBand[i].setBounds (350 + 52 + i * 62, 330, 40, 160); }
        addAndMakeVisible (grLimiter); grLimiter.fromTop = true; grLimiter.setBounds (616 + 78, 290, 40, 200);

        scaleButton.setButtonText ("100 %"); scaleButton.setTitle ("Window size"); scaleButton.onClick = [this] { cycleScale(); };
        infoButton.setButtonText ("Measured"); infoButton.setTitle ("Measured fidelity"); infoButton.onClick = [this] { showInfo = ! showInfo; refreshInfo(); };
        for (auto* b : { &scaleButton, &infoButton }) { b->setColour (juce::TextButton::buttonColourId, milk); b->setColour (juce::TextButton::textColourOffId, ink);
                                                       b->setColour (juce::TextButton::buttonOnColourId, ink); b->setColour (juce::TextButton::textColourOnId, milk);
                                                       b->setClickingTogglesState (false); addAndMakeVisible (*b); }
        scaleButton.setBounds (738, 12, 74, 28); infoButton.setBounds (822, 12, 112, 28);
        refreshInfo();
    }
    ~Content() override { setLookAndFeel (nullptr); }

    std::function<void (float)> onScale;
    void cycleScale()
    {
        static constexpr float steps[] = { 0.75f, 1.0f, 1.5f, 2.0f };
        int i = 0; for (int j = 0; j < 4; ++j) if (std::abs (steps[j] - proc.editorScale) < 0.05f) i = j;
        const float s = steps[(i + 1) % 4]; proc.editorScale = s; if (onScale) onScale (s);
        scaleButton.setButtonText (juce::String (juce::roundToInt (s * 100)) + " %");
    }
    void syncScaleText() { scaleButton.setButtonText (juce::String (juce::roundToInt (proc.editorScale * 100)) + " %"); }

    void tick()
    {
        auto take = [] (std::atomic<float>& a) { return a.exchange (0.0f, std::memory_order_relaxed); };
        auto ballistic = [] (float& held, float now) { held = now > held ? now : held * 0.86f; };
        ballistic (inHeld, take (proc.meters.inPeak)); ballistic (outHeld, take (proc.meters.outPeak));
        auto [fi, ti] = levelText (inHeld); auto [fo, to] = levelText (outHeld);
        if (outHeld >= 1.0f) overLatched = true;
        inMeter.set (fi, false); outMeter.set (fo, overLatched);
        inText = ti; outText = to;
        const float gr[3] = { proc.meters.grLow.load(), proc.meters.grMid.load(), proc.meters.grHigh.load() };
        for (int i = 0; i < 3; ++i) { grHeld[i] = gr[i] > grHeld[i] ? gr[i] : grHeld[i] * 0.9f; grBand[i].value = grHeld[i] / 12.0f; grBand[i].repaint(); }
        limHeld = proc.meters.grLimiter.load() > limHeld ? proc.meters.grLimiter.load() : limHeld * 0.9f; grLimiter.value = limHeld / 12.0f; grLimiter.repaint();
        repaint (0, 0, ui::baseWidth, ui::baseHeight);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (milk);
        g.setColour (ink); g.setFont (font (27, true)); g.drawText (juce::String (ui::productName).toUpperCase(), 24, 6, 200, 34, juce::Justification::centredLeft);
        g.setColour (ink2); g.setFont (font (14)); g.drawText ("v" JucePlugin_VersionString, 190, 14, 60, 18, juce::Justification::centredLeft);

        for (int s = 0; s < numStages; ++s) paintStage (g, s);
        if (showInfo) paintInfo (g);

        if (overLatched)   // vermilion slip: output went over 0 dBFS; click to clear
        {
            juce::Rectangle<int> slip (boardX[sOut] + 8, 346, boardW[sOut] - 16, 22);
            g.setColour (vermilion); g.fillRect (slip); g.setColour (milk); g.setFont (font (13, true));
            g.drawText ("OVER 0 dBFS", slip, juce::Justification::centred);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { setActive (stageAt (e.getEventRelativeTo (this).getPosition())); }
    void mouseExit (const juce::MouseEvent&) override { setActive (-1); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        auto p = e.getEventRelativeTo (this).getPosition();
        if (overLatched && juce::Rectangle<int> (boardX[sOut] + 8, 346, boardW[sOut] - 16, 22).contains (p)) overLatched = false;
    }

private:
    struct Knob { juce::Slider s; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; Stage stage {}; juce::String name; juce::Rectangle<int> r; };
    struct Bypass { juce::ToggleButton b; std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att; Stage stage {}; };

    void resized() override
    {
        for (auto& k : knobs) k->s.setBounds (k->r.withHeight (k->r.getHeight() + 26));   // knob + value text
        // knob rotary area excludes the text box; JUCE places the text below the square
    }
    void buttonClicked (juce::Button*) override { for (auto& b : bypasses) setStageDim (b->stage, b->b.getToggleState()); repaint(); }
    bool bypassed (int st) const { for (auto& b : bypasses) if (b->stage == st) return b->b.getToggleState(); return false; }
    void setStageDim (int st, bool dim) { for (auto& k : knobs) if (k->stage == st) k->s.setAlpha (dim ? 0.45f : 1.0f); }
    void setActive (int s) { if (s != activeStage) { activeStage = s; repaint(); } }
    int stageAt (juce::Point<int> p) const { for (int s = 0; s < numStages; ++s) if (p.x >= boardX[s] && p.x < boardX[s] + boardW[s] && p.y >= 40) return s; return -1; }

    void refreshInfo()
    {
        infoButton.setToggleState (showInfo, juce::dontSendNotification);
        for (auto& k : knobs) k->s.setVisible (! showInfo);
        for (auto& b : bypasses) b->b.setVisible (! showInfo);
        for (auto* m : { &inMeter, &outMeter }) m->setVisible (! showInfo);
        for (auto& m : grBand) m.setVisible (! showInfo);
        grLimiter.setVisible (! showInfo);
        for (auto& b : bypasses) setStageDim (b->stage, b->b.getToggleState());
        infoButton.setColour (juce::TextButton::buttonColourId, showInfo ? ink : milk);
        infoButton.setColour (juce::TextButton::textColourOffId, showInfo ? milk : ink);
        repaint();
    }

    void paintStage (juce::Graphics& g, int s)
    {
        const bool active = activeStage == s, off = bypassed (s);
        const int th = tabH[s] + (active ? 6 : 0) - (off ? 8 : 0);
        auto hue = stageHue[s];
        // tab
        juce::Rectangle<int> tab (boardX[s], boardTop - th, boardW[s], th + 6);
        g.setColour (hue); g.fillRoundedRectangle (tab.toFloat(), 6.0f);
        g.setColour (s == sEq ? ink : milk); g.setFont (font (14, true));
        g.drawText (stageName[s], tab.withHeight (th).reduced (10, 0).withTrimmedTop (2), juce::Justification::centredLeft);
        // board
        juce::Rectangle<int> board (boardX[s], boardTop, boardW[s], boardBottom - boardTop);
        g.setColour (hue); g.fillRect (board);
        // acetate leaf: translucent when live, opaque and face-down when bypassed
        auto leaf = board.reduced (10, 10);
        g.setColour (off ? hue.interpolatedWith (milk, 0.72f) : milk.withAlpha (0.88f)); g.fillRect (leaf);
        g.setColour (juce::Colours::black.withAlpha (0.2f)); g.fillRect (leaf.getX() + 2, leaf.getBottom(), leaf.getWidth(), 2);
        g.setColour (hue.darker (0.1f)); for (int i = 0; i < 2; ++i) g.fillEllipse ((float) leaf.getCentreX() - 14 + i * 18.0f, (float) leaf.getY() + 6, 8.0f, 8.0f);
        g.setColour (milk); for (int i = 0; i < 2; ++i) g.fillEllipse ((float) leaf.getCentreX() - 13 + i * 18.0f, (float) leaf.getY() + 7, 6.0f, 6.0f);

        g.setColour (off ? ink2 : ink); g.setFont (font (13, true));
        auto label = [&] (const juce::String& t, juce::Rectangle<int> r) { g.setColour (off ? ink2 : ink2); g.drawText (t, r, juce::Justification::centred); };
        if (s != sEq) for (auto& k : knobs) if (k->stage == s) label (k->name.upToFirstOccurrenceOf (",", false, false).toUpperCase(), { boardX[s] + 6, k->r.getBottom() + 26, boardW[s] - 12, 16 });
        if (s == sIn || s == sOut)
        {
            auto& txt = s == sIn ? inText : outText;
            g.setColour (off ? ink2 : ink); g.setFont (font (19, true)); g.drawText (txt, boardX[s] + 10, 346, boardW[s] - 20, 24, juce::Justification::centred);
            if (s == sOut && overLatched) {}
            g.setColour (ink2); g.setFont (font (12)); g.drawText (s == sIn ? "PEAK dBFS" : "TRUE PEAK dBFS", boardX[s] + 6, 100, boardW[s] - 12, 16, juce::Justification::centred);
        }
        if (s == sEq) { g.setColour (ink); g.setFont (font (13, true)); const char* f[] = { "LOW  180 Hz", "MID  637 Hz", "HIGH  10 kHz" }; for (int i = 0; i < 3; ++i) g.drawText (f[i], boardX[s] + 6, 158 + i * 110 - 20, boardW[s] - 12, 16, juce::Justification::centred); }
        if (s == sCharacter) { g.setColour (ink2); g.setFont (font (12, true)); const char* n[] = { "LOW", "MID", "HIGH" };
            for (int i = 0; i < 3; ++i) { g.drawText (n[i], 350 + 42 + i * 62, 494, 60, 14, juce::Justification::centred);
                g.setColour (ink); g.drawText (juce::String (grHeld[i], 1) + " dB", 350 + 42 + i * 62, 308, 60, 18, juce::Justification::centred); g.setColour (ink2); }
            g.drawText ("GAIN REDUCTION", 350 + 10, 106, 240, 14, juce::Justification::centred); }
        if (s == sLimiter) { g.setColour (ink2); g.setFont (font (12, true)); g.drawText ("GAIN REDUCTION", boardX[s] + 6, 270, boardW[s] - 12, 14, juce::Justification::centred);
            g.setColour (ink); g.setFont (font (16, true)); g.drawText (juce::String (limHeld, 1) + " dB", boardX[s] + 6, 494, boardW[s] - 12, 20, juce::Justification::centred); }
    }

    void paintInfo (juce::Graphics& g)
    {
        juce::Rectangle<int> board (boardX[0], boardTop, boardX[4] + boardW[4] - boardX[0], boardBottom - boardTop);
        g.setColour (hueInfo); g.fillRect (board);
        auto leaf = board.reduced (14, 14); g.setColour (milk.withAlpha (0.92f)); g.fillRect (leaf);
        auto r = leaf.reduced (28, 18);
        g.setColour (ink); g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultSerifFontName(), 15.0f, juce::Font::plain)));
        g.drawFittedText ("Good Knob is free software under the GNU Affero General Public License v3, made by Sebastian Mattar. "
                          "Its sound is fitted to a commercial mix-bus processor by measurement only: test signals in, outputs compared, "
                          "nothing copied. Below, how closely each stage nulls against renders of that processor. Lower is closer.",
                          r.removeFromTop (64), juce::Justification::topLeft, 3);
        struct Row { const char* stage; const char* depth; const char* note; };
        const Row rows[] = {
            { "Bypass path",  juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92""127 dB")).toRawUTF8(), "latency and fractional delay" },
            { "EQ",           juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92""124 to \xe2\x88\x92""128 dB")).toRawUTF8(), "all three bands, \xc2\xb1""6 dB" },
            { "Limiter",      juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92""107 dB")).toRawUTF8(), "at default drive; \xe2\x88\x92""51 dB on noise at +12 dB drive" },
            { "Character",    juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92""48 to \xe2\x88\x92""61 dB")).toRawUTF8(), "open: amounts between 0, 100 and 200 % are interpolated" } };
        r.removeFromTop (6);
        for (auto& row : rows)
        {
            auto line = r.removeFromTop (34);
            g.setColour (ink); g.setFont (font (18, true)); g.drawText (row.stage, line.removeFromLeft (150), juce::Justification::centredLeft);
            g.drawText (juce::String::fromUTF8 (row.depth), line.removeFromLeft (190), juce::Justification::centredLeft);
            g.setColour (ink2); g.setFont (font (15)); g.drawText (juce::String::fromUTF8 (row.note), line, juce::Justification::centredLeft);
            g.setColour (ink.withAlpha (0.15f)); g.fillRect (r.getX(), line.getBottom(), r.getWidth(), 1);
        }
        r.removeFromTop (14);
        g.setColour (ink2); g.setFont (font (14));
        g.drawFittedText ("Figures were measured at 48 kHz. The high band's release and levels above 0 dBFS into Character are not yet fitted.", r.removeFromTop (40), juce::Justification::topLeft, 2);
        g.setColour (ink); g.setFont (font (15, true)); g.drawText (ui::sourceLine, r.removeFromBottom (24), juce::Justification::centredLeft);
    }

    GoodKnobProcessor& proc;
    Look look;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<Bypass>> bypasses;
    LevelPair inMeter, outMeter;
    BarMeter grBand[3], grLimiter;
    juce::TextButton scaleButton, infoButton;
    float inHeld = 0, outHeld = 0, grHeld[3] {}, limHeld = 0;
    juce::String inText = "-", outText = "-";
    bool overLatched = false, showInfo = false;
    int activeStage = -1;
};

GoodKnobEditor::GoodKnobEditor (GoodKnobProcessor& p) : AudioProcessorEditor (&p), processor (p), content (std::make_unique<Content> (p))
{
    setOpaque (true);
    addAndMakeVisible (*content);
    content->setSize (ui::baseWidth, ui::baseHeight);
    content->addMouseListener (this, true);
    constrainer.setFixedAspectRatio ((double) ui::baseWidth / ui::baseHeight);
    constrainer.setSizeLimits (ui::baseWidth * 3 / 4, ui::baseHeight * 3 / 4, ui::baseWidth * 2, ui::baseHeight * 2);
    setConstrainer (&constrainer);
    setResizable (true, true);
    content->onScale = [this] (float s) { setSize (juce::roundToInt (ui::baseWidth * s), juce::roundToInt (ui::baseHeight * s)); };
    content->syncScaleText();
    setSize (juce::roundToInt (ui::baseWidth * p.editorScale), juce::roundToInt (ui::baseHeight * p.editorScale));
    startTimerHz (30);
}

GoodKnobEditor::~GoodKnobEditor() { stopTimer(); setConstrainer (nullptr); }

void GoodKnobEditor::resized()
{
    const float s = (float) getWidth() / ui::baseWidth;
    content->setTransform (juce::AffineTransform::scale (s));
    processor.editorScale = s; content->syncScaleText();
}

void GoodKnobEditor::timerCallback() { content->tick(); }
