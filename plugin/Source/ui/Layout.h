#pragma once

#include "Style.h"

// Where everything sits in the window, laid out at 960 x 600 and scaled as a whole.
namespace ui
{
// ---- stages and their boards ----
enum Stage { sIn, sEq, sCharacter, sLimiter, sOut, numStages };
inline const Colour stageHue[] = { hueIn, hueEq, hueCh, hueLim, hueOut };
inline constexpr const char* stageName[] = { "IN", "EQ", "CHARACTER", "LIMITER", "OUT" };

inline constexpr int boardX[] = { 24, 148, 350, 616, 818 }, boardW[] = { 118, 196, 260, 196, 118 };
inline constexpr int tabH[] = { 28, 32, 38, 32, 28 };   // stepped up toward Character
inline constexpr int boardTop = 98, boardBottom = 576;
// Rows every board shares, so knobs, meters and bypasses line up along the chain.
inline constexpr int rowCaption = 140, rowKnob = 158, rowMeterCaption = 312, meterTop = 330, meterBottom = 488,
                     rowNames = 492, rowReadout = 507, rowFoot = 532, footH = 26;
static_assert (rowCaption == rowKnob - 18, "a knob's caption sits 18 px above it (paintLeafContent)");
// The limiter's mode switch: between its drive value and its meter, level with Character's amount value.
inline constexpr int rowMode = 276, modeH = 24;
inline constexpr int eqTop[] = { 140, 262, 384 };
// The In and Out leaves' loudness readouts: three rows between the gain value and the meter
// caption, around the band where the Limiter has its mode row.
inline constexpr int rowLoudness = 254, readoutPitch = 18, readoutRows = 3;

inline Rectangle<int> boardRect (int s) { return { boardX[s], boardTop, boardW[s], boardBottom - boardTop }; }
inline Rectangle<int> leafRect (int s) { return boardRect (s).reduced (10); }
inline int centreX (int s) { return boardX[s] + boardW[s] / 2; }
inline Rectangle<int> readoutArea (int s) { return leafRect (s).withY (rowLoudness - 4).withHeight (readoutRows * readoutPitch + 6); }

// ---- the index tabs over the boards ----
inline Colour tabInk (int s) { return s == sOut ? milk : ink; }
inline juce::Font tabFont() { return font (Face::labelBold, 14.0f, 0.06f); }
inline float tabWidth (int s) { return std::ceil (textWidth (tabFont(), stageName[s])) + 40.0f; }
// An index tab: one edge flush with its board, the other a sloped shoulder. Its foot runs
// on under the board, which is painted over it.
inline constexpr float shoulder = 12.0f;
inline juce::Path tabPath (Rectangle<float> r, bool shoulderRight)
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

// ---- the header: the wordmark at the left; A | B, Bypass, Match Loudness, oversampling and
// size at the right ----
inline juce::Font headerTitle() { return font (Face::labelBold, 28.0f, 0.02f); }
inline constexpr int sizeW = 76, sizeX = 936 - sizeW;   // the size box ends flush with the Out board
// The header's groups, right to left from the size box: each group ends 48 px clear of the
// next one's first mark (a caption's text or a key's edge). A caption sits 8 px before its
// control; the copy key sits 8 px after the compare segments, and BYPASS 8 px before
// MATCH LOUDNESS. The compare segments have no caption: their copy key names them.
inline constexpr int headerY = 20, headerH = 24, abW = 31, copyW = 76, bypassW = 76, matchW = 124, groupGap = 48;
inline int captionX (int controlX, const char* text) { return juce::roundToInt ((float) (controlX - 8) - textWidth (capsFont (11.0f), text)); }
inline int oversamplingX() { return captionX (sizeX, "SIZE") - groupGap - (2 * 38 + 1); }
struct HeaderLayout { int compareX, copyX, bypassX, matchX; };
inline HeaderLayout headerLayout()
{
    const int oversamplingText = captionX (oversamplingX(), "OVERSAMPLING");
    HeaderLayout h {};
    h.matchX = oversamplingText - groupGap - matchW;
    h.bypassX = h.matchX - 8 - bypassW;
    h.copyX = h.bypassX - groupGap - copyW;
    h.compareX = h.copyX - 8 - (2 * abW - 1);
    return h;
}

// ---- the bottom strip: undo, redo and presets at the left; version, licence and source link
// at the right, 14 px apart, ending at the Out board's right edge ----
inline constexpr int footBaseline = 592;
inline juce::Font footSmall() { return font (Face::mono, 12.0f); }
} // namespace ui
