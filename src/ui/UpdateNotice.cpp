#include "UpdateNotice.h"

#include "Skin.h"

namespace artfreq::ui
{
namespace
{
    // Inside the plate: the lamp, the text, the keys.
    constexpr int keyHeight = 20;
    constexpr int lampX = 11;           // the lamp's centre from the plate's left
    constexpr int textLeft = 20;        // the text from the plate's left
    constexpr int textToKeys = 10;
    constexpr int legendPad = 10;       // either side of Download's legend
    constexpr int keyGap = 2;
    constexpr int rightPad = 3;

    // The size of the hints on the canvas and under the controls.
    juce::Font noticeFont()   { return fonts::ui (11.0f, fonts::UiWeight::medium); }

    int downloadWidth()   { return shell::textWidth (theme::keyFont(), theme::keyLegend ("Download")) + 2 * legendPad; }

    /** A control that is clicked but never takes the keyboard (see ui/KeyFocus.h). */
    void neverFocus (juce::Component& component)
    {
        component.setWantsKeyboardFocus (false);
        component.setMouseClickGrabsKeyboardFocus (false);
    }
} // namespace

UpdateNotice::UpdateNotice (bool isStrip)
    : dismissButton ("Dismiss", icons::close()),
      strip (isStrip)
{
    setComponentID ("update-notice");
    setOpaque (strip);
    neverFocus (*this);

    downloadButton.setComponentID ("update-download");
    downloadButton.setTooltip ("Open the download in your browser");
    downloadButton.onClick = [this] { if (onDownload != nullptr) onDownload(); };

    dismissButton.setComponentID ("update-dismiss");
    dismissButton.setFlat (true);
    dismissButton.setTooltip ("Dismiss: no reminder about this version again");
    dismissButton.onClick = [this] { if (onDismiss != nullptr) onDismiss(); };

    for (auto* button : { static_cast<juce::Component*> (&downloadButton), static_cast<juce::Component*> (&dismissButton) })
    {
        neverFocus (*button);
        addAndMakeVisible (*button);
    }
}

void UpdateNotice::setNotice (const juce::String& newText, bool canDownload)
{
    if (text == newText && downloadButton.isVisible() == canDownload)
        return;

    text = newText;
    setTitle (text);   // what a screen reader (and a test) reads
    downloadButton.setVisible (canDownload);
    resized();
    repaint();
}

int UpdateNotice::getIdealWidth() const
{
    auto width = textLeft + shell::textWidth (noticeFont(), text) + textToKeys + keyHeight + rightPad;

    if (downloadButton.isVisible())
        width += downloadWidth() + keyGap;

    return width;
}

void UpdateNotice::resized()
{
    const auto bounds = getLocalBounds();

    if (strip)
    {
        // Centred in the strip (above its groove), no wider than the strip allows.
        const auto room = bounds.withTrimmedBottom (1).reduced (shell::metrics::pad, 0);
        const auto width = juce::jmin (getIdealWidth(), room.getWidth());
        plate = juce::Rectangle<int> (width, plateHeight).withCentre (room.getCentre());
    }
    else
    {
        plate = bounds;
    }

    const auto keyY = plate.getY() + (plate.getHeight() - keyHeight) / 2;
    auto right = plate.getRight() - rightPad;

    dismissButton.setBounds (right - keyHeight, keyY, keyHeight, keyHeight);
    right = dismissButton.getX();

    if (downloadButton.isVisible())
    {
        downloadButton.setBounds (right - keyGap - downloadWidth(), keyY, downloadWidth(), keyHeight);
        right = downloadButton.getX();
    }

    textArea = juce::Rectangle<int> (plate.getX() + textLeft, plate.getY(), 0, plate.getHeight())
                   .withRight (juce::jmax (plate.getX() + textLeft, right - textToKeys));

    // A text too long for the room ends in an ellipsis, and the whole of it is the tooltip.
    textWhole = shell::textWidth (noticeFont(), text) <= textArea.getWidth();
    setTooltip (textWhole ? juce::String() : text);
}

void UpdateNotice::paint (juce::Graphics& g)
{
    if (strip)
    {
        skin::panel (g, *this);
        shell::drawHorizontalDivider (g, getHeight() - 1, 0, getWidth());
    }

    // A recessed plate, a lamp lit in the ember (something new), the words.
    skin::well (g, plate.toFloat(), theme::controlCorner);
    ember::lamp (g, { static_cast<float> (plate.getX() + lampX), static_cast<float> (plate.getCentreY()) }, true);

    g.setColour (theme::text);
    g.setFont (noticeFont());
    g.drawText (text, textArea, juce::Justification::centredLeft, true);
}

} // namespace artfreq::ui
