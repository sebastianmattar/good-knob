#include "Style.h"
#include "BinaryData.h"
#include <juce_audio_basics/juce_audio_basics.h>

namespace ui
{
juce::Font font (Face f, float height, float tracking)
{
    static const juce::Typeface::Ptr faces[] = {
        juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensed500_ttf, BinaryData::BarlowSemiCondensed500_ttfSize),
        juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensed700_ttf, BinaryData::BarlowSemiCondensed700_ttfSize),
        juce::Typeface::createSystemTypefaceFor (BinaryData::OverpassMono500_ttf, BinaryData::OverpassMono500_ttfSize),
        juce::Typeface::createSystemTypefaceFor (BinaryData::OverpassMono700_ttf, BinaryData::OverpassMono700_ttfSize),
    };
    return juce::Font (juce::FontOptions (faces[(int) f]).withHeight (height).withKerningFactor (tracking));
}

String signedNumber (double v)
{
    const double r = std::round (v * 10.0) / 10.0;
    if (std::abs (r) < 0.05) return "0.0";
    return (r > 0.0 ? String ("+") : minus) + String (std::abs (r), 1);
}

String peakText (float lin)
{
    if (lin < 0.001f) return String::fromUTF8 ("\xe2\x80\x94");   // below -60 dB: an em dash
    const float db = juce::Decibels::gainToDecibels (lin);
    return (db >= 0.05f ? "+" : "") + String (db, 1).replace ("-", minus);
}
} // namespace ui
