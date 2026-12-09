#pragma once

// The update notice: "ArtFreq 0.12.0 is available", a Download key and a dismiss (x) key, on a
// recessed plate with a lit lamp. In ArtFreq it sits in the header, between Canvas | Live and undo;
// in ArtFreq FX, whose top bar has no room, on a strip of its own under the top bar (the canvas
// makes room for it, as for the Sound strip). It never takes the keyboard focus: a click on it
// leaves the focus where it was. See docs/DESIGN.md, "Update check".

#include "ShellControls.h"
#include "Widgets.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace artfreq::ui
{

class UpdateNotice final : public juce::Component,
                           public juce::SettableTooltipClient
{
public:
    /** The plate's height, and the strip's in ArtFreq FX. */
    static constexpr int plateHeight = 26;
    static constexpr int stripHeight = 32;

    /** `strip`: ArtFreq FX's, a strip across the window; else the plate alone (ArtFreq's header). */
    explicit UpdateNotice (bool strip);

    /** What it says, and whether it offers Download (only when there is a URL to open). */
    void setNotice (const juce::String& text, bool canDownload);
    const juce::String& getText() const noexcept   { return text; }

    /** The plate's width with the whole text and its keys. */
    int getIdealWidth() const;

    /** Where the plate is, in this component (the strip: centred in it). */
    juce::Rectangle<int> getPlateBounds() const noexcept   { return plate; }

    /** Whether the text is drawn whole (else it ends in an ellipsis and is the tooltip). */
    bool isTextWhole() const noexcept   { return textWhole; }

    std::function<void()> onDownload;
    std::function<void()> onDismiss;

    shell::ShellButton downloadButton { "Download" };
    IconButton dismissButton;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    const bool strip;
    juce::String text;
    juce::Rectangle<int> plate, textArea;
    bool textWhole = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UpdateNotice)
};

} // namespace artfreq::ui
