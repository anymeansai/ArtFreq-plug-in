#include "Fonts.h"

#include "ArtFreqAssets.h"

#include <array>

namespace artfreq::fonts
{

namespace
{

enum class Face
{
    interBold,
    spaceGroteskRegular,
    spaceGroteskMedium,
    spaceGroteskSemiBold,
    jostMedium,
    frauncesSemiBold,
    dmMonoLight,
    dmMonoRegular,
    dmMonoMedium,
    count
};

constexpr auto numFaces = static_cast<size_t> (Face::count);

juce::Typeface::Ptr defaultSansSerif()
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultSansSerifFontName(), 12.0f, juce::Font::plain)).getTypefacePtr();
}

/** Every embedded face, created once on first use (thread-safe function-local static). A face
    that fails to load is replaced by the default sans-serif so text never disappears. */
const std::array<juce::Typeface::Ptr, numFaces>& faces()
{
    static const auto table = []
    {
        std::array<juce::Typeface::Ptr, numFaces> result;

        const auto load = [&result] (Face face, const char* data, int size)
        {
            auto typeface = juce::Typeface::createSystemTypefaceFor (data, static_cast<size_t> (size));
            jassert (typeface != nullptr);
            result[static_cast<size_t> (face)] = typeface;
        };

        load (Face::interBold,            ArtFreqAssets::InterBold_ttf,            ArtFreqAssets::InterBold_ttfSize);
        load (Face::spaceGroteskRegular,  ArtFreqAssets::SpaceGroteskRegular_ttf,  ArtFreqAssets::SpaceGroteskRegular_ttfSize);
        load (Face::spaceGroteskMedium,   ArtFreqAssets::SpaceGroteskMedium_ttf,   ArtFreqAssets::SpaceGroteskMedium_ttfSize);
        load (Face::spaceGroteskSemiBold, ArtFreqAssets::SpaceGroteskSemiBold_ttf, ArtFreqAssets::SpaceGroteskSemiBold_ttfSize);
        load (Face::jostMedium,           ArtFreqAssets::JostMedium_ttf,           ArtFreqAssets::JostMedium_ttfSize);
        load (Face::frauncesSemiBold,     ArtFreqAssets::FrauncesSemiBold_ttf,     ArtFreqAssets::FrauncesSemiBold_ttfSize);
        load (Face::dmMonoLight,          ArtFreqAssets::DMMonoLight_ttf,          ArtFreqAssets::DMMonoLight_ttfSize);
        load (Face::dmMonoRegular,        ArtFreqAssets::DMMonoRegular_ttf,        ArtFreqAssets::DMMonoRegular_ttfSize);
        load (Face::dmMonoMedium,         ArtFreqAssets::DMMonoMedium_ttf,         ArtFreqAssets::DMMonoMedium_ttfSize);

        for (auto& typeface : result)
            if (typeface == nullptr)
                typeface = defaultSansSerif();

        return result;
    }();

    return table;
}

juce::Typeface::Ptr face (Face which)
{
    return faces()[static_cast<size_t> (which)];
}

juce::Font makeFont (const juce::Typeface::Ptr& typeface, float height)
{
    const auto size = juce::jmax (0.1f, height);
    auto options = typeface != nullptr ? juce::FontOptions (typeface) : juce::FontOptions();
    return juce::Font (options.withPointHeight (size));
}

struct ArtFont
{
    const char* name;
    Face face;
};

constexpr ArtFont artFonts[] = {
    { "Inter Bold",    Face::interBold },
    { "Space Grotesk", Face::spaceGroteskSemiBold },
    { "Jost",          Face::jostMedium },
    { "Fraunces",      Face::frauncesSemiBold },
    { "DM Mono",       Face::dmMonoMedium }
};

constexpr int numArt = static_cast<int> (sizeof (artFonts) / sizeof (artFonts[0]));

const ArtFont& artFont (int index) noexcept
{
    return artFonts[index >= 0 && index < numArt ? index : 0];
}

} // namespace

juce::Font ui (float height, UiWeight weight)
{
    auto which = Face::spaceGroteskRegular;

    switch (weight)
    {
        case UiWeight::regular:  which = Face::spaceGroteskRegular;  break;
        case UiWeight::medium:   which = Face::spaceGroteskMedium;   break;
        case UiWeight::semiBold: which = Face::spaceGroteskSemiBold; break;
        case UiWeight::bold:     which = Face::spaceGroteskSemiBold; break;   // the heaviest weight embedded
    }

    // Every layout here was measured with a face a little narrower and with shorter lines than
    // Space Grotesk. The same line metrics (ascent 1984 / 2048, descent 494 / 2048 of the size) and a hair
    // less letter spacing (0.015 em) keep the same words in the same room.
    const auto size = juce::jmax (0.1f, height);
    const auto typeface = face (which);
    const auto options = (typeface != nullptr ? juce::FontOptions (typeface) : juce::FontOptions())
                             .withPointHeight (size).withAscentOverride (1984.0f / 2048.0f).withDescentOverride (494.0f / 2048.0f);
    const juce::Font font (options);
    return font.getHeight() > 0.0f ? font.withExtraKerningFactor (-0.015f * size / font.getHeight()) : font;
}

juce::Font mono (float height, bool medium)
{
    return makeFont (face (medium ? Face::dmMonoMedium : Face::dmMonoRegular), height);
}

int numArtFonts() noexcept
{
    return numArt;
}

juce::String artFontName (int index)
{
    return artFont (index).name;
}

juce::Font art (int index, float height)
{
    return makeFont (artTypeface (index), height);
}

juce::Typeface::Ptr artTypeface (int index)
{
    return face (artFont (index).face);
}

juce::Typeface::Ptr emojiTypeface()
{
    // Loaded on first use (a text with a character its art font lacks), not with the UI's faces:
    // most drawings never need it.
    static const auto typeface = juce::Typeface::createSystemTypefaceFor (ArtFreqAssets::NotoEmojiBold_ttf,
                                                                          static_cast<size_t> (ArtFreqAssets::NotoEmojiBold_ttfSize));
    return typeface;
}

juce::Font emoji (float height)
{
    // Its own glyphs or none: a fallback to the system's emoji would differ per machine (and a
    // colour font has no outlines to draw).
    const auto typeface = emojiTypeface();
    auto options = typeface != nullptr ? juce::FontOptions (typeface) : juce::FontOptions();
    return juce::Font (options.withPointHeight (juce::jmax (0.1f, height)).withFallbackEnabled (false));
}

} // namespace artfreq::fonts
