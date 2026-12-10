#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// The window's palette, type and number formats (DESIGN.md).
namespace ui
{
using juce::Colour;
using juce::Graphics;
using juce::Justification;
using juce::Rectangle;
using juce::String;

// ---- palette: a milk ground, one full-strength hue per stage board, ink controls ----
// Vermilion is reserved for overs.
inline const Colour milk (0xffeeebe3), ink (0xff16171a), inkQuiet (0xff5a554c), vermilion (0xffc22d17);
inline const Colour hueIn (0xffe2702a), hueEq (0xfff0c232), hueCh (0xff4c9844), hueLim (0xff17979a), hueOut (0xff2a4bb0);

// Secondary text on a leaf: ink leaning toward the board's hue.
inline Colour quiet (Colour hue) { return ink.interpolatedWith (hue, 0.32f); }
// The acetate leaf over a board: near-white, carrying a little of the board through.
inline Colour leafColour (Colour hue) { return milk.interpolatedWith (hue, 0.1f); }

// ---- type: Barlow Semi Condensed for names, Overpass Mono for values the plugin reports.
// Both embedded, so macOS and Windows render alike. ----
enum class Face { label, labelBold, mono, monoBold };
juce::Font font (Face f, float height, float tracking = 0.0f);
inline juce::Font capsFont (float h) { return font (Face::labelBold, h, 0.08f); }
// The bottom strip's commands and the source link.
inline juce::Font linkFont() { return capsFont (11.0f); }
// Face down, a leaf's settings stay live and readable: dimmed only this far.
inline constexpr float faceDownAlpha = 0.86f;
inline float textWidth (const juce::Font& f, const String& s) { return juce::GlyphArrangement::getStringWidth (f, s); }

inline void focusRing (Graphics& g, Rectangle<float> r, Colour c = ink) { g.setColour (c); g.drawRect (r, 1.5f); }

// ---- numbers ----
inline const String minus = String::fromUTF8 ("\xe2\x88\x92"), plusMinus = String::fromUTF8 ("\xc2\xb1");
String signedNumber (double v);   // to 0.1, with "+" or a true minus
inline String signedDb (double v) { return signedNumber (v) + " dB"; }
inline double parseNumber (const String& t) { return t.replace (minus, "-").retainCharacters ("+-0123456789.").getDoubleValue(); }
inline float dbFraction (float db) { return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f); }   // -60..0 dB meter scale
String peakText (float lin);   // a peak in dBFS to 0.1, or a dash below -60 dB
} // namespace ui
