#pragma once

// How ArtFreq's parts are drawn in the Ember look (Ember.h): the chassis behind every panel,
// keys, wells, fields, cards and the glass screens. The controls (LookAndFeel.cpp, Widgets.cpp,
// the shell) lay themselves out as before and call these to draw.
//
// Everything is drawn inside the bounds it is given: a control's shadow is part of its own
// rectangle, so a control repaints without touching its neighbours.

#include "Ember.h"
#include "Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace artfreq::ui::skin
{

/** The chassis, as the background of a panel. One light falls over the whole window: each panel
    draws its own part of it, so the panels join without a seam. */
void panel (juce::Graphics&, const juce::Component& component);

/** An engraved line. */
void grooveH (juce::Graphics&, int y, int left, int right);
void grooveV (juce::Graphics&, int x, int top, int bottom);

//==============================================================================
struct KeyState
{
    bool on = false, hot = false, down = false, enabled = true;
};

/** A raised key filling `bounds` (its edge and the shadow under it included); pressed in while
    on or down. */
void key (juce::Graphics&, juce::Rectangle<float> bounds, KeyState, float corner = theme::controlCorner);

/** A key that is a colour of its own: the one action that matters (accent) or a destructive
    one (danger). Its legend is theme::onAccent. */
void colourKey (juce::Graphics&, juce::Rectangle<float> bounds, juce::Colour colour, KeyState,
                float corner = theme::controlCorner);

/** The colour of a key's legend and icon. */
juce::Colour keyInk (KeyState) noexcept;

/** A printed key cap (a keyboard shortcut in a list): `face` is the cap itself. */
void keyCap (juce::Graphics&, juce::Rectangle<float> face);

/** A round key (the Preview button), drawn inside the square of `bounds`. */
void roundKey (juce::Graphics&, juce::Rectangle<float> bounds, KeyState);

/** The family wordmark, "ART" light and "FREQ" bold in tracked capitals, with its left edge at
    `x` on `baseline`. Returns the x just after it. */
int wordmark (juce::Graphics&, int x, int baseline, float size);
int wordmarkWidth (float size);

/** The small tracked capitals that go beside it: "ANYMEANS", "FX". */
juce::Font wordmarkTagFont (float size);

/** The recessed well a row of segments sits in, and the raised segment of the chosen one. */
void well (juce::Graphics&, juce::Rectangle<float> bounds, float corner = theme::controlCorner);
void segment (juce::Graphics&, juce::Rectangle<float> bounds, bool enabled, float corner = theme::controlCorner - 2.0f);

/** A recessed field: a number, typed text, a value bar. Ringed in the ember while focused. */
void field (juce::Graphics&, juce::Rectangle<float> bounds, bool focused, bool hot, float corner = theme::controlCorner);

/** A card over the chassis: a menu, a tooltip, a dialog. */
void card (juce::Graphics&, juce::Rectangle<float> bounds, float corner);

//==============================================================================
/** A glass screen in its bezel, filling `bounds` but for a narrow margin of chassis. `picture`
    is left untouched: the spectrogram is drawn there by its owner, exactly as measured. */
void screen (juce::Graphics&, const juce::Component& component, juce::Rectangle<int> bounds, juce::Rectangle<float> picture);

/** The frame round the picture on a screen. */
void pictureFrame (juce::Graphics&, juce::Rectangle<float> picture);

//==============================================================================
/** A knob: body, LED ring and pointer, in the square `dial`. */
void knob (juce::Graphics&, juce::Rectangle<float> dial, float proportion, bool enabled, bool hot);

/** A horizontal slider: a recessed track lit up to `position`, and a cap. */
void sliderTrack (juce::Graphics&, juce::Rectangle<float> track, float position, bool enabled);
void sliderCap (juce::Graphics&, juce::Point<float> centre, bool enabled, bool hot);

} // namespace artfreq::ui::skin
