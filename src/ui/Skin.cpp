#include "Skin.h"

#include "LookAndFeel.h"

#include "ArtFreqAssets.h"

#include <cmath>

// The two typefaces of the Ember look, from the fonts embedded in the plug-in.
ember::FontSources ember::fontSources()
{
    namespace assets = ArtFreqAssets;

    FontSources sources;
    sources.labelRegular  = { assets::SpaceGroteskRegular_ttf,  static_cast<size_t> (assets::SpaceGroteskRegular_ttfSize) };
    sources.labelMedium   = { assets::SpaceGroteskMedium_ttf,   static_cast<size_t> (assets::SpaceGroteskMedium_ttfSize) };
    sources.labelSemibold = { assets::SpaceGroteskSemiBold_ttf, static_cast<size_t> (assets::SpaceGroteskSemiBold_ttfSize) };
    sources.monoLight     = { assets::DMMonoLight_ttf,          static_cast<size_t> (assets::DMMonoLight_ttfSize) };
    sources.monoRegular   = { assets::DMMonoRegular_ttf,        static_cast<size_t> (assets::DMMonoRegular_ttfSize) };
    sources.monoMedium    = { assets::DMMonoMedium_ttf,         static_cast<size_t> (assets::DMMonoMedium_ttfSize) };
    return sources;
}

namespace artfreq::ui::skin
{
namespace
{
    juce::Colour white (float alpha) noexcept   { return juce::Colours::white.withAlpha (alpha); }
    juce::Colour black (float alpha) noexcept   { return juce::Colours::black.withAlpha (alpha); }

    /** Draws at reduced strength while alive: a disabled control. */
    struct Dimmed
    {
        Dimmed (juce::Graphics& graphics, bool shouldDim, float opacity = 0.45f) : g (graphics), active (shouldDim)
        {
            if (active)
                g.beginTransparencyLayer (opacity);
        }

        ~Dimmed()
        {
            if (active)
                g.endTransparencyLayer();
        }

        juce::Graphics& g;
        const bool active;
    };

    /** The whole window, in `component`'s coordinates. */
    juce::Rectangle<float> windowArea (const juce::Component& component)
    {
        auto& start = const_cast<juce::Component&> (component);
        auto* root = ArtFreqLookAndFeel::findPopupParent (start);

        if (root == nullptr)
            root = start.getTopLevelComponent();

        return component.getLocalArea (root, root->getLocalBounds()).toFloat();
    }

    constexpr float screenMargin = 2.0f;   // chassis round a screen's bezel
    constexpr float screenBezel = 3.0f;
    constexpr float screenCorner = 8.0f;   // of the glass
} // namespace

//==============================================================================
void panel (juce::Graphics& g, const juce::Component& component)
{
    const auto window = windowArea (component);
    const auto clip = g.getClipBounds().toFloat();

    if (clip.isEmpty())
        return;

    // An ellipse of light from the top edge of the window: 130 % of its width, 95 % of its height.
    const auto centreX = window.getCentreX();
    const auto radiusY = juce::jmax (1.0f, window.getHeight() * 0.95f);
    const auto radiusX = window.getWidth() * 1.3f;

    juce::ColourGradient light (ember::col::chassisHi, centreX, window.getY(),
                                ember::col::chassisLo, centreX, window.getY() + radiusY, true);
    light.addColour (0.52, ember::col::chassis);

    juce::FillType fill (light);
    fill.transform = juce::AffineTransform::scale (radiusX / radiusY, 1.0f, centreX, window.getY());
    g.setFillType (fill);
    g.fillRect (clip);

    // Brushing: a faint vertical line every third unit, in step across the window.
    g.setColour (white (0.013f));
    const auto first = window.getX() + std::ceil ((clip.getX() - window.getX()) / 3.0f) * 3.0f;

    for (auto x = first; x < clip.getRight(); x += 3.0f)
        g.fillRect (x, clip.getY(), 1.0f, clip.getHeight());
}

void grooveH (juce::Graphics& g, int y, int left, int right)
{
    g.setColour (juce::Colour (0xff06070a));
    g.fillRect (left, y, right - left, 1);
    g.setColour (white (0.055f));
    g.fillRect (left, y + 1, right - left, 1);
}

void grooveV (juce::Graphics& g, int x, int top, int bottom)
{
    g.setColour (juce::Colour (0xff06070a));
    g.fillRect (x, top, 1, bottom - top);
    g.setColour (white (0.05f));
    g.fillRect (x + 1, top, 1, bottom - top);
}

//==============================================================================
void key (juce::Graphics& g, juce::Rectangle<float> bounds, KeyState state, float corner)
{
    const Dimmed dimmed (g, ! state.enabled);

    // The face, with a unit of edge round it and the start of its shadow underneath.
    const auto face = bounds.reduced (1.0f).withTrimmedBottom (1.0f);
    ember::key (g, face, { state.on, state.hot && state.enabled, state.down && state.enabled }, juce::jmax (1.0f, corner - 1.0f));
}

void colourKey (juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour, KeyState state, float corner)
{
    const Dimmed dimmed (g, ! state.enabled);

    const auto face = bounds.reduced (1.0f).withTrimmedBottom (1.0f);
    const auto radius = juce::jmax (1.0f, corner - 1.0f);
    const auto base = state.down ? colour.darker (0.25f) : state.hot ? colour.brighter (0.12f) : colour;

    juce::Path shape;
    shape.addRoundedRectangle (face, radius);

    if (! state.down)
        ember::shadow (g, shape, black (0.55f), 4, { 0, 2 });

    g.setColour (black (0.75f));
    g.fillRoundedRectangle (face.expanded (1.0f), radius + 1.0f);

    g.setGradientFill (juce::ColourGradient (base.brighter (0.18f), 0.0f, face.getY(), base.darker (0.14f), 0.0f, face.getBottom(), false));
    g.fillPath (shape);

    g.setGradientFill (juce::ColourGradient (white (state.down ? 0.0f : 0.38f), 0.0f, face.getY(), white (0.0f), 0.0f, face.getY() + 3.0f, false));
    g.drawRoundedRectangle (face.reduced (0.5f), juce::jmax (0.5f, radius - 0.5f), 1.0f);
}

juce::Colour keyInk (KeyState state) noexcept
{
    if (! state.enabled)
        return theme::textFaint;

    return state.on ? ember::col::lit : (state.hot || state.down) ? ember::col::ink : ember::col::keyText;
}

void keyCap (juce::Graphics& g, juce::Rectangle<float> face)
{
    ember::key (g, face, {}, 4.0f);
}

void roundKey (juce::Graphics& g, juce::Rectangle<float> bounds, KeyState state)
{
    const Dimmed dimmed (g, ! state.enabled);

    // A circle with the same unit of edge and start of shadow as key().
    const auto size = juce::jmin (bounds.getWidth() - 2.0f, bounds.getHeight() - 3.0f);
    const auto face = juce::Rectangle<float> (size, size).withCentre ({ bounds.getCentreX(), bounds.getY() + 1.0f + size * 0.5f });
    ember::key (g, face, { state.on, state.hot && state.enabled, state.down && state.enabled }, size * 0.5f);
}

//==============================================================================
namespace
{
    constexpr float wordmarkTracking = 0.14f;

    juce::Font wordmarkFont (float size, bool bold)
    {
        return theme::tracked (fonts::ui (size, bold ? fonts::UiWeight::semiBold : fonts::UiWeight::regular), size, wordmarkTracking);
    }

    int widthOf (const juce::Font& font, const char* words)
    {
        return static_cast<int> (std::ceil (juce::GlyphArrangement::getStringWidth (font, words)));
    }
} // namespace

int wordmark (juce::Graphics& g, int x, int baseline, float size)
{
    const auto light = wordmarkFont (size, false);
    const auto bold = wordmarkFont (size, true);

    g.setColour (theme::text);
    g.setFont (light);
    g.drawSingleLineText ("ART", x, baseline);
    x += widthOf (light, "ART");
    g.setFont (bold);
    g.drawSingleLineText ("FREQ", x, baseline);
    return x + widthOf (bold, "FREQ");
}

int wordmarkWidth (float size)
{
    return widthOf (wordmarkFont (size, false), "ART") + widthOf (wordmarkFont (size, true), "FREQ");
}

juce::Font wordmarkTagFont (float size)
{
    return theme::tracked (fonts::ui (size, fonts::UiWeight::semiBold), size, 0.16f);
}

//==============================================================================
void well (juce::Graphics& g, juce::Rectangle<float> bounds, float corner)
{
    ember::well (g, bounds.withTrimmedBottom (1.0f), corner);   // its lit lower edge takes the last unit
}

void segment (juce::Graphics& g, juce::Rectangle<float> bounds, bool enabled, float corner)
{
    const Dimmed dimmed (g, ! enabled);
    ember::wellSegment (g, bounds, corner);
}

void field (juce::Graphics& g, juce::Rectangle<float> bounds, bool focused, bool hot, float corner)
{
    const auto inner = bounds.withTrimmedBottom (1.0f);

    g.setColour (white (0.075f));
    g.fillRoundedRectangle (inner.translated (0.0f, 1.0f), corner);
    g.setColour (juce::Colour (hot && ! focused ? 0xff0d0f13 : 0xff090a0d));
    g.fillRoundedRectangle (inner, corner);

    {
        const juce::Graphics::ScopedSaveState saved (g);
        juce::Path shape;
        shape.addRoundedRectangle (inner, corner);
        g.reduceClipRegion (shape);
        g.setGradientFill (juce::ColourGradient (black (0.9f), 0.0f, inner.getY(), black (0.0f), 0.0f, inner.getY() + 4.0f, false));
        g.fillRect (inner.withHeight (5.0f));
    }

    if (focused)
    {
        g.setColour (theme::accent.withAlpha (0.9f));
        g.drawRoundedRectangle (inner.reduced (0.5f), juce::jmax (0.5f, corner - 0.5f), 1.0f);
    }
    else if (hot)
    {
        g.setColour (white (0.14f));
        g.drawRoundedRectangle (inner.reduced (0.5f), juce::jmax (0.5f, corner - 0.5f), 1.0f);
    }
}

void card (juce::Graphics& g, juce::Rectangle<float> bounds, float corner)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1b1e25), 0.0f, bounds.getY(),
                                             juce::Colour (0xff14161b), 0.0f, bounds.getBottom(), false));
    g.fillRoundedRectangle (bounds, corner);
    g.setColour (ember::col::panelEdge);
    g.drawRoundedRectangle (bounds.reduced (0.5f), juce::jmax (0.5f, corner - 0.5f), 1.0f);

    g.setGradientFill (juce::ColourGradient (white (0.1f), 0.0f, bounds.getY(), white (0.0f), 0.0f, bounds.getY() + corner, false));
    g.drawRoundedRectangle (bounds.reduced (0.5f), juce::jmax (0.5f, corner - 0.5f), 1.0f);
}

//==============================================================================
void screen (juce::Graphics& g, const juce::Component& component, juce::Rectangle<int> bounds, juce::Rectangle<float> picture)
{
    const juce::Graphics::ScopedSaveState saved (g);

    // The picture covers its own part: nothing is drawn under it.
    if (! picture.isEmpty())
        g.excludeClipRegion (picture.getSmallestIntegerContainer());

    if (g.isClipEmpty())
        return;

    panel (g, component);

    const auto frame = bounds.toFloat().reduced (screenMargin);
    const auto glassArea = frame.reduced (screenBezel);
    const auto frameCorner = screenCorner + screenBezel;

    // The bezel: black, lit along its lower edge.
    g.setColour (white (0.1f));
    g.fillRoundedRectangle (frame.translated (0.0f, 1.0f), frameCorner);
    g.setColour (black (0.7f));
    g.fillRoundedRectangle (frame.expanded (1.0f), frameCorner + 1.0f);
    g.setColour (juce::Colour (0xff020203));
    g.fillRoundedRectangle (frame, frameCorner);

    ember::glass (g, glassArea, screenCorner);

    // The edge of the glass catches a little light.
    g.setColour (white (0.05f));
    g.drawRoundedRectangle (glassArea.reduced (0.5f), screenCorner - 0.5f, 1.0f);
    g.setGradientFill (juce::ColourGradient (white (0.11f), 0.0f, glassArea.getY(), white (0.0f), 0.0f, glassArea.getY() + 5.0f, false));
    g.drawRoundedRectangle (glassArea.reduced (0.5f), screenCorner - 0.5f, 1.0f);
}

void pictureFrame (juce::Graphics& g, juce::Rectangle<float> picture)
{
    g.setColour (white (0.1f));
    g.drawRect (picture.expanded (1.0f), 1.0f);
}

//==============================================================================
void knob (juce::Graphics& g, juce::Rectangle<float> dial, float proportion, bool enabled, bool hot)
{
    const Dimmed dimmed (g, ! enabled);

    const auto size = juce::roundToInt (juce::jmin (dial.getWidth(), dial.getHeight()));
    const auto centre = dial.getCentre();
    const auto segments = size >= 64 ? 17 : size >= 40 ? 13 : 9;

    ember::drawKnobBody (g, centre, size, false);
    ember::ledRing (g, centre, static_cast<float> (size), enabled ? proportion : 0.0f, segments,
                    juce::jmax (1.8f, static_cast<float> (size) * 0.045f), hot && enabled);
    ember::knobPointer (g, centre, static_cast<float> (size), proportion, false);
}

void sliderTrack (juce::Graphics& g, juce::Rectangle<float> track, float position, bool enabled)
{
    const auto radius = track.getHeight() * 0.5f;

    g.setColour (white (0.075f));
    g.fillRoundedRectangle (track.translated (0.0f, 1.0f), radius);
    g.setColour (juce::Colour (0xff040506));
    g.fillRoundedRectangle (track, radius);

    const auto lit = track.withRight (juce::jlimit (track.getX(), track.getRight(), position));

    if (lit.getWidth() < 0.5f)
        return;

    if (! enabled)
    {
        g.setColour (theme::textFaint.withAlpha (0.6f));
        g.fillRoundedRectangle (lit, radius);
        return;
    }

    // Lit along the heat ramp, as a knob's ring is.
    juce::ColourGradient heat (ember::heat (0.0f), track.getX(), 0.0f, ember::heat (0.75f), track.getRight(), 0.0f, false);
    heat.addColour (0.5, ember::heat (0.4f));
    g.setGradientFill (heat);
    g.fillRoundedRectangle (lit, radius);
}

void sliderCap (juce::Graphics& g, juce::Point<float> centre, bool enabled, bool hot)
{
    const Dimmed dimmed (g, ! enabled);

    const auto cap = juce::Rectangle<float> (10.0f, 16.0f).withCentre (centre);

    juce::Path shape;
    shape.addRoundedRectangle (cap, 3.0f);
    ember::shadow (g, shape, black (0.7f), 3, { 0, 1 });

    g.setColour (black (0.7f));
    g.fillRoundedRectangle (cap.expanded (1.0f), 4.0f);

    juce::ColourGradient metal (juce::Colour (hot ? 0xff7b8090 : 0xff6a6f7c), 0.0f, cap.getY(),
                                juce::Colour (0xff17191d), 0.0f, cap.getBottom(), false);
    metal.addColour (0.16, juce::Colour (hot ? 0xff4b505b : 0xff41454f));
    metal.addColour (0.48, juce::Colour (0xff24272e));
    metal.addColour (0.84, juce::Colour (0xff30343d));
    g.setGradientFill (metal);
    g.fillPath (shape);

    g.setGradientFill (juce::ColourGradient (white (0.28f), 0.0f, cap.getY(), white (0.0f), 0.0f, cap.getY() + 3.0f, false));
    g.drawRoundedRectangle (cap.reduced (0.5f), 2.5f, 1.0f);

    // The lit index line.
    const auto line = juce::Rectangle<float> (2.0f, cap.getHeight() - 8.0f).withCentre (centre);

    if (enabled)
    {
        g.setColour (ember::col::glow.withAlpha (0.35f));
        g.fillRoundedRectangle (line.expanded (1.0f), 2.0f);
    }

    g.setColour (juce::Colour (0xfffff3d6));
    g.fillRoundedRectangle (line, 1.0f);
}

} // namespace artfreq::ui::skin
