#pragma once

// Colours, sizes and the spectrogram colour map. See docs/DESIGN.md, "Look".
// How the parts are drawn (keys, wells, knobs, screens) is in Skin.h and Ember.h.

#include "core/Fonts.h"

#include <juce_graphics/juce_graphics.h>

#include <array>

namespace artfreq::ui::theme
{

// The Ember look (Ember.h): a near-black chassis, and colour only as light.
inline const juce::Colour bg          { 0xff0c0d11 };   // behind everything
inline const juce::Colour panel       { 0xff13151a };   // the chassis: header, side panel, footer
inline const juce::Colour raised      { 0xff1d2029 };   // key faces, cards
inline const juce::Colour raisedHover { 0xff272b36 };
inline const juce::Colour line        { 0xff2a2e38 };   // outlines, unlit marks
inline const juce::Colour text        { 0xffe8ebf2 };
inline const juce::Colour textDim     { 0xff98a0b2 };
inline const juce::Colour textFaint   { 0xff687083 };
inline const juce::Colour accent      { 0xfff9a13a };   // the ember: whatever is chosen or focused glows this
inline const juce::Colour accent2     { 0xfffce7a0 };   // lit: playing, live, ready
inline const juce::Colour danger      { 0xffff6a55 };
inline const juce::Colour onAccent    { 0xff17120a };   // text on an accent or danger fill
inline const juce::Colour mark        { 0xfffff6e2 };   // marks over the spectrogram, whose colours are the ember's own

inline constexpr float controlCorner = 6.0f;
inline constexpr float panelCorner = 10.0f;

// Type scale (logical pixels)
inline constexpr float labelSize = 11.0f;    // uppercase labels, +6 % tracking
inline constexpr float controlSize = 13.0f;
inline constexpr float titleSize = 15.0f;

/** The spectrogram colour map: t = 0 silent, t = 1 loudest. Used by the canvas and the live
    view so they look alike. */
inline juce::Colour spectrum (float t) noexcept
{
    static const std::array<juce::uint32, 9> stops {
        0xff07080c, 0xff1b1036, 0xff3d1466, 0xff7a1f7f, 0xffb83a6e,
        0xffe8664a, 0xfff9a13a, 0xfffce7a0, 0xffffffff
    };

    t = juce::jlimit (0.0f, 1.0f, t);
    const auto scaled = t * static_cast<float> (stops.size() - 1);
    const auto index = juce::jmin (static_cast<int> (scaled), static_cast<int> (stops.size()) - 2);
    const auto frac = scaled - static_cast<float> (index);
    return juce::Colour (stops[static_cast<size_t> (index)])
        .interpolatedWith (juce::Colour (stops[static_cast<size_t> (index + 1)]), frac);
}

/** A 256-entry lookup of spectrum() as packed ARGB, for filling images quickly. */
inline const std::array<juce::PixelARGB, 256>& spectrumTable()
{
    static const auto table = []
    {
        std::array<juce::PixelARGB, 256> t {};
        for (size_t i = 0; i < t.size(); ++i)
        {
            const auto c = spectrum (static_cast<float> (i) / 255.0f);
            t[i] = juce::PixelARGB (255, c.getRed(), c.getGreen(), c.getBlue());
        }
        return t;
    }();
    return table;
}

/** `font` with letter spacing of `ems` (as a design tool counts it: JUCE counts in font heights). */
inline juce::Font tracked (const juce::Font& font, float size, float ems)
{
    return font.getHeight() > 0.0f ? font.withExtraKerningFactor (ems * size / font.getHeight()) : font;
}

/** Uppercase label text: what is printed on the chassis. */
inline juce::Font labelFont() { return tracked (fonts::ui (10.0f, fonts::UiWeight::semiBold), 10.0f, 0.13f); }

/** The legend of a key (a button, a segment, a chip): capitals, smaller than other text of the
    same nominal `size`, so that a legend is about as wide as the same words in mixed case.
    Whatever measures a legend uses keyFont() and keyLegend() too. */
inline juce::Font keyFont (float size = controlSize)
{
    const auto capsSize = size * 0.77f;
    return tracked (fonts::ui (capsSize, fonts::UiWeight::semiBold), capsSize, 0.08f);
}

inline juce::String keyLegend (const juce::String& words) { return words.toUpperCase(); }

} // namespace artfreq::ui::theme
