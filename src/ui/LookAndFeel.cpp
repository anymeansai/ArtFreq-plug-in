#include "LookAndFeel.h"

#include "ShellControls.h"
#include "Skin.h"

#include <cmath>

namespace artfreq::ui
{
namespace
{
    const juce::Identifier popupParentProperty { "artfreqPopupParent" };
    const juce::Identifier dangerProperty { "artfreqDanger" };

    constexpr int menuItemHeight = 28;
    constexpr int menuBorder = 4;
    constexpr float menuCorner = 8.0f;
} // namespace

ArtFreqLookAndFeel::ArtFreqLookAndFeel()
{
    const auto none = juce::Colours::transparentBlack;

    setColour (juce::ResizableWindow::backgroundColourId, theme::bg);
    setColour (juce::DocumentWindow::backgroundColourId, theme::bg);

    setColour (juce::Label::textColourId, theme::text);
    setColour (juce::Label::textWhenEditingColourId, theme::text);
    setColour (juce::Label::backgroundColourId, none);
    setColour (juce::Label::backgroundWhenEditingColourId, none);
    setColour (juce::Label::outlineColourId, none);
    setColour (juce::Label::outlineWhenEditingColourId, none);

    setColour (juce::TextEditor::textColourId, theme::text);
    setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff090a0d));
    setColour (juce::TextEditor::outlineColourId, theme::line);
    setColour (juce::TextEditor::focusedOutlineColourId, theme::accent);
    setColour (juce::TextEditor::shadowColourId, none);
    setColour (juce::TextEditor::highlightColourId, theme::accent.withAlpha (0.38f));
    setColour (juce::TextEditor::highlightedTextColourId, theme::text);
    setColour (juce::CaretComponent::caretColourId, theme::accent.brighter (0.3f));

    setColour (juce::TextButton::buttonColourId, theme::raised);
    setColour (juce::TextButton::buttonOnColourId, theme::accent);
    setColour (juce::TextButton::textColourOffId, theme::text);
    setColour (juce::TextButton::textColourOnId, ember::col::lit);
    setColour (juce::ToggleButton::textColourId, theme::text);
    setColour (juce::ToggleButton::tickColourId, theme::accent);
    setColour (juce::ToggleButton::tickDisabledColourId, theme::textFaint);

    setColour (juce::ComboBox::backgroundColourId, theme::raised);
    setColour (juce::ComboBox::outlineColourId, theme::line);
    setColour (juce::ComboBox::textColourId, theme::text);
    setColour (juce::ComboBox::arrowColourId, theme::textDim);
    setColour (juce::ComboBox::focusedOutlineColourId, theme::accent);
    setColour (juce::ComboBox::buttonColourId, theme::raised);

    setColour (juce::PopupMenu::backgroundColourId, none);   // translucent: rounded corners
    setColour (juce::PopupMenu::textColourId, theme::text);
    setColour (juce::PopupMenu::headerTextColourId, theme::textFaint);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, theme::raisedHover);
    setColour (juce::PopupMenu::highlightedTextColourId, theme::text);

    setColour (juce::Slider::backgroundColourId, theme::line);
    setColour (juce::Slider::trackColourId, theme::accent);
    setColour (juce::Slider::thumbColourId, ember::col::pointer);
    setColour (juce::Slider::rotarySliderFillColourId, theme::accent);
    setColour (juce::Slider::rotarySliderOutlineColourId, theme::line);
    setColour (juce::Slider::textBoxTextColourId, theme::textDim);
    setColour (juce::Slider::textBoxBackgroundColourId, none);
    setColour (juce::Slider::textBoxOutlineColourId, none);
    setColour (juce::Slider::textBoxHighlightColourId, theme::accent.withAlpha (0.38f));

    setColour (juce::ScrollBar::thumbColourId, theme::textFaint);
    setColour (juce::ScrollBar::trackColourId, none);
    setColour (juce::ScrollBar::backgroundColourId, none);

    setColour (juce::TooltipWindow::backgroundColourId, theme::raised);
    setColour (juce::TooltipWindow::textColourId, theme::text);
    setColour (juce::TooltipWindow::outlineColourId, theme::line);

    setColour (juce::ListBox::backgroundColourId, theme::panel);
    setColour (juce::ListBox::outlineColourId, theme::line);
    setColour (juce::ListBox::textColourId, theme::text);

    setColour (juce::GroupComponent::outlineColourId, theme::line);
    setColour (juce::GroupComponent::textColourId, theme::textDim);
}

ArtFreqLookAndFeel::~ArtFreqLookAndFeel() = default;

void ArtFreqLookAndFeel::setPopupParent (juce::Component& component)
{
    component.getProperties().set (popupParentProperty, true);
}

juce::Component* ArtFreqLookAndFeel::findPopupParent (juce::Component& start)
{
    for (auto* c = &start; c != nullptr; c = c->getParentComponent())
        if (c->getProperties().contains (popupParentProperty))
            return c;

    return nullptr;
}

void ArtFreqLookAndFeel::setDanger (juce::Component& component, bool isDanger)
{
    component.getProperties().set (dangerProperty, isDanger);
    component.repaint();
}

bool ArtFreqLookAndFeel::isDanger (const juce::Component& component)
{
    return static_cast<bool> (component.getProperties().getWithDefault (dangerProperty, false));
}

juce::Font ArtFreqLookAndFeel::controlFont()
{
    return fonts::ui (theme::controlSize);
}

//==============================================================================
void ArtFreqLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                           float sliderPos, float, float, juce::Slider& slider)
{
    // A dark knob with a ring of LEDs that shows the value (the angles are Ember's own: 7:30 to 4:30).
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat();
    const auto size = juce::jmin (bounds.getWidth(), bounds.getHeight());
    const auto dial = juce::Rectangle<float> (size, size).withCentre (bounds.getCentre());
    const auto enabled = slider.isEnabled();

    skin::knob (g, dial, sliderPos, enabled, enabled && slider.isMouseOverOrDragging());

    if (slider.hasKeyboardFocus (false))
    {
        g.setColour (theme::accent.withAlpha (0.7f));
        g.drawEllipse (dial.reduced (size * 0.17f), 1.0f);
    }
}

void ArtFreqLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                                           float sliderPos, float minSliderPos, float maxSliderPos,
                                           juce::Slider::SliderStyle style, juce::Slider& slider)
{
    const auto enabled = slider.isEnabled();
    const auto hot = enabled && slider.isMouseOverOrDragging();

    if (style == juce::Slider::LinearBar || style == juce::Slider::LinearBarVertical)
    {
        const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat();
        skin::field (g, bounds, slider.hasKeyboardFocus (true), hot);

        const auto inner = bounds.withTrimmedBottom (1.0f);
        auto filled = inner;

        if (style == juce::Slider::LinearBar)
        {
            // A range either side of 0 (a rotation) fills from 0 to the value.
            if (slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0)
            {
                const auto zero = static_cast<float> (slider.getPositionOfValue (0.0));
                filled.setLeft (juce::jmin (zero, sliderPos));
                filled.setRight (juce::jmax (zero, sliderPos));
            }
            else
            {
                filled.setRight (sliderPos);
            }
        }
        else
        {
            filled.setTop (sliderPos);
        }

        const auto colour = enabled ? theme::accent : theme::textFaint;

        if (! filled.isEmpty())
        {
            // The fill is clipped to the bar's rounded shape, so a small value shows as a sliver
            // rather than a squashed pill. The number on top is drawn in full text colour.
            juce::Graphics::ScopedSaveState saved (g);
            juce::Path shape;
            shape.addRoundedRectangle (inner.reduced (1.0f), theme::controlCorner - 1.0f);
            g.reduceClipRegion (shape);

            // Lit along the heat ramp, dimly: the number is read on top of it.
            if (enabled)
            {
                juce::ColourGradient heat (ember::heat (0.0f), inner.getX(), 0.0f, ember::heat (0.7f), inner.getRight(), 0.0f, false);
                g.setGradientFill (heat);
                g.setOpacity (hot ? 0.5f : 0.4f);
            }
            else
            {
                g.setColour (colour.withAlpha (0.3f));
            }

            g.fillRect (filled);
            g.setOpacity (1.0f);
        }

        return;
    }

    if (style == juce::Slider::TwoValueHorizontal || style == juce::Slider::TwoValueVertical
        || style == juce::Slider::ThreeValueHorizontal || style == juce::Slider::ThreeValueVertical)
    {
        juce::LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider);
        return;
    }

    const auto horizontal = slider.isHorizontal();
    const auto trackThickness = 4.0f;
    const auto thumbRadius = static_cast<float> (getSliderThumbRadius (slider)) + (hot ? 1.0f : 0.0f);
    const auto area = juce::Rectangle<int> (x, y, width, height).toFloat();

    juce::Rectangle<float> track, fill;
    juce::Point<float> thumb;

    if (horizontal)
    {
        const auto cy = std::round (area.getCentreY());
        track = { area.getX(), cy - trackThickness * 0.5f, area.getWidth(), trackThickness };
        fill = track.withRight (sliderPos);
        thumb = { sliderPos, cy };
    }
    else
    {
        const auto cx = std::round (area.getCentreX());
        track = { cx - trackThickness * 0.5f, area.getY(), trackThickness, area.getHeight() };
        fill = track.withTop (sliderPos);
        thumb = { cx, sliderPos };
    }

    juce::ignoreUnused (fill, thumbRadius);

    if (horizontal)
    {
        skin::sliderTrack (g, track, sliderPos, enabled);
        skin::sliderCap (g, thumb, enabled, hot);
        return;
    }

    g.setColour (juce::Colour (0xff040506));
    g.fillRoundedRectangle (track, trackThickness * 0.5f);
    g.setColour (enabled ? theme::accent : theme::textFaint);
    g.fillRoundedRectangle (fill, trackThickness * 0.5f);
    g.setColour (enabled ? ember::col::pointer : theme::textFaint);
    g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre (thumb));
}

int ArtFreqLookAndFeel::getSliderThumbRadius (juce::Slider& slider)
{
    return slider.isBar() ? 0 : 6;
}

juce::Slider::SliderLayout ArtFreqLookAndFeel::getSliderLayout (juce::Slider& slider)
{
    if (auto* knob = dynamic_cast<shell::Knob*> (&slider))
    {
        juce::Slider::SliderLayout layout;
        layout.sliderBounds = knob->getDialBounds();
        layout.textBoxBounds = knob->getValueBounds();
        return layout;
    }

    return juce::LookAndFeel_V4::getSliderLayout (slider);
}

juce::Label* ArtFreqLookAndFeel::createSliderTextBox (juce::Slider& slider)
{
    if (dynamic_cast<shell::Knob*> (&slider) != nullptr)
        return new shell::ValueLabel();

    // Any other slider's value (a bar's): coloured as JUCE colours its own, typed into a
    // shell::NumberTextBox, which hands the space bar on to the DAW.
    const std::unique_ptr<juce::Label> model (juce::LookAndFeel_V4::createSliderTextBox (slider));
    auto* label = new shell::ValueLabel (true);
    model->copyAllExplicitColoursTo (*label);
    label->setFont (fonts::mono (12.0f));
    label->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    label->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);

    // A bar's number sits on the bar itself: full text colour, so it reads over the fill (a
    // disabled label dims itself).
    if (slider.isBar())
        label->setColour (juce::Label::textColourId, theme::text);

    return label;
}

//==============================================================================
void ArtFreqLookAndFeel::fillTextEditorBackground (juce::Graphics& g, int width, int height, juce::TextEditor& editor)
{
    const auto fill = editor.findColour (juce::TextEditor::backgroundColourId);

    if (fill.isTransparent())
        return;

    // A field inside a value label fills the label: no rounded box of its own.
    if (dynamic_cast<juce::Label*> (editor.getParentComponent()) != nullptr)
    {
        g.setColour (juce::Colour (0xff090a0d));
        g.fillRoundedRectangle (juce::Rectangle<int> (width, height).toFloat(), 4.0f);
        return;
    }

    // A recessed field; its ring is drawn by drawTextEditorOutline.
    const juce::Graphics::ScopedSaveState saved (g);

    if (! editor.isEnabled())
        g.setOpacity (0.5f);

    skin::field (g, juce::Rectangle<int> (width, height).toFloat(), false, false);
}

void ArtFreqLookAndFeel::drawTextEditorOutline (juce::Graphics& g, int width, int height, juce::TextEditor& editor)
{
    const auto bounds = juce::Rectangle<int> (width, height).toFloat().reduced (0.5f);

    if (dynamic_cast<juce::Label*> (editor.getParentComponent()) != nullptr)
    {
        g.setColour (theme::accent);
        g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
        return;
    }

    const auto outline = editor.findColour (juce::TextEditor::outlineColourId);
    const auto focused = editor.findColour (juce::TextEditor::focusedOutlineColourId);

    if (outline.isTransparent() && focused.isTransparent())
        return;

    if (editor.isEnabled() && editor.hasKeyboardFocus (true) && ! editor.isReadOnly())
        g.setColour (focused);
    else if (editor.isEnabled() && editor.isMouseOver (true))
        g.setColour (juce::Colours::white.withAlpha (0.14f));
    else
        return;   // at rest the field's own recess is its edge

    g.drawRoundedRectangle (bounds.withTrimmedBottom (1.0f), theme::controlCorner - 0.5f, 1.0f);
}

//==============================================================================
void ArtFreqLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                                               bool isHighlighted, bool isDown)
{
    const auto bounds = button.getLocalBounds().toFloat();
    const auto enabled = button.isEnabled();
    const skin::KeyState state { button.getToggleState(), isHighlighted, isDown, enabled };

    // A destructive button turns the danger colour under the mouse.
    if (isDanger (button) && enabled && ! state.on && (isHighlighted || isDown))
        skin::colourKey (g, bounds, theme::danger, state);
    else
        skin::key (g, bounds, state);
}

void ArtFreqLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool isHighlighted, bool isDown)
{
    const auto enabled = button.isEnabled();
    const auto dangerHot = isDanger (button) && enabled && ! button.getToggleState() && (isHighlighted || isDown);

    g.setFont (getTextButtonFont (button, button.getHeight()));
    g.setColour (dangerHot ? theme::onAccent : skin::keyInk ({ button.getToggleState(), isHighlighted, isDown, enabled }));
    g.drawText (theme::keyLegend (button.getButtonText()), button.getLocalBounds().reduced (8, 0).withTrimmedBottom (1),
                juce::Justification::centred, true);
}

juce::Font ArtFreqLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return theme::keyFont (buttonHeight < 24 ? 12.0f : theme::controlSize);
}

void ArtFreqLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button, bool isHighlighted, bool isDown)
{
    const auto boxSize = 16.0f;
    const auto top = (static_cast<float> (button.getHeight()) - boxSize) * 0.5f;

    drawTickBox (g, button, 0.0f, std::round (top), boxSize, boxSize, button.getToggleState(),
                 button.isEnabled(), isHighlighted, isDown);

    g.setFont (fonts::ui (theme::controlSize));
    g.setColour (button.isEnabled() ? theme::text : theme::textFaint);
    g.drawText (button.getButtonText(), button.getLocalBounds().withTrimmedLeft (24), juce::Justification::centredLeft, true);
}

void ArtFreqLookAndFeel::drawTickBox (juce::Graphics& g, juce::Component&, float x, float y, float w, float h,
                                      bool ticked, bool isEnabled, bool isHighlighted, bool isDown)
{
    // A small recessed window; ticked, a lit mark shows in it.
    const auto box = juce::Rectangle<float> (x, y, w, h);
    const juce::Graphics::ScopedSaveState saved (g);

    if (! isEnabled)
        g.setOpacity (0.5f);

    skin::field (g, box, false, (isHighlighted || isDown) && isEnabled, 4.0f);

    if (ticked)
        shell::drawIcon (g, shell::shellIcons::check(), box.withTrimmedBottom (1.0f).reduced (2.0f),
                         isEnabled ? ember::col::lit : theme::textFaint);
}

//==============================================================================
void ArtFreqLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool isButtonDown,
                                       int, int, int, int, juce::ComboBox& box)
{
    const auto bounds = juce::Rectangle<int> (width, height).toFloat().reduced (0.5f);
    const auto enabled = box.isEnabled();
    const auto hot = enabled && box.isMouseOver (true);
    const auto open = box.isPopupActive();

    juce::ignoreUnused (bounds);
    skin::key (g, juce::Rectangle<int> (width, height).toFloat(), { false, hot, isButtonDown || open, enabled });

    if (open || box.hasKeyboardFocus (false))
    {
        g.setColour (theme::accent.withAlpha (0.85f));
        g.drawRoundedRectangle (juce::Rectangle<int> (width, height).toFloat().reduced (1.5f).withTrimmedBottom (1.0f),
                                theme::controlCorner - 1.5f, 1.0f);
    }

    const auto arrowBox = juce::Rectangle<float> (static_cast<float> (width - 24), (static_cast<float> (height) - 17.0f) * 0.5f, 16.0f, 16.0f);
    shell::drawIcon (g, shell::shellIcons::chevronDown(), arrowBox,
                     ! enabled ? theme::textFaint : hot || open ? theme::text : theme::textDim);
}

juce::Font ArtFreqLookAndFeel::getComboBoxFont (juce::ComboBox& box)
{
    return fonts::ui (box.getHeight() < 24 ? 12.0f : theme::controlSize);
}

void ArtFreqLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (2, 1, box.getWidth() - 28, box.getHeight() - 3);
    label.setBorderSize ({ 0, 8, 0, 0 });
    label.setFont (getComboBoxFont (box));
    label.setColour (juce::Label::textColourId, box.isEnabled() ? theme::text : theme::textFaint);
}

void ArtFreqLookAndFeel::drawComboBoxTextWhenNothingSelected (juce::Graphics& g, juce::ComboBox& box, juce::Label& label)
{
    g.setColour (theme::textFaint);
    g.setFont (getComboBoxFont (box));
    g.drawText (box.getTextWhenNothingSelected(), label.getBounds().withTrimmedLeft (8),
                juce::Justification::centredLeft, true);
}

juce::PopupMenu::Options ArtFreqLookAndFeel::getOptionsForComboBoxPopupMenu (juce::ComboBox& box, juce::Label& label)
{
    // The menu opens beside the box (below, or above when there is no room), never over it with
    // the ticked item scrolled onto the box: the tick shows the current choice.
    auto options = juce::LookAndFeel_V4::getOptionsForComboBoxPopupMenu (box, label)
                       .withStandardItemHeight (menuItemHeight)
                       .withItemThatMustBeVisible (0);

    // Inside the window: scaled like the rest and never a separate desktop window.
    if (auto* parent = findPopupParent (box))
        options = options.withParentComponent (parent);

    // When its menu closes, JUCE gives a combo box the keyboard focus, and the arrow keys and
    // Return would then be the box's instead of going on to the DAW. A box here is only ever
    // clicked, so it takes no focus (see ui/KeyFocus.h).
    box.setWantsKeyboardFocus (false);

    return options;
}

//==============================================================================
juce::Font ArtFreqLookAndFeel::getPopupMenuFont()
{
    return fonts::ui (theme::controlSize);
}

void ArtFreqLookAndFeel::drawPopupMenuBackgroundWithOptions (juce::Graphics& g, int width, int height,
                                                             const juce::PopupMenu::Options&)
{
    const auto bounds = juce::Rectangle<int> (width, height).toFloat();

    skin::card (g, bounds, menuCorner);
}

void ArtFreqLookAndFeel::drawPopupMenuItemWithOptions (juce::Graphics& g, const juce::Rectangle<int>& area,
                                                       bool isHighlighted, const juce::PopupMenu::Item& item,
                                                       const juce::PopupMenu::Options&)
{
    if (item.isSeparator)
    {
        g.setColour (theme::line);
        g.fillRect (area.getX() + 8, area.getCentreY(), area.getWidth() - 16, 1);
        return;
    }

    const auto row = area.reduced (4, 1).toFloat();

    if (isHighlighted && item.isEnabled)
    {
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillRoundedRectangle (row, 4.0f);
    }

    if (item.isTicked)
        shell::drawIcon (g, shell::shellIcons::check(),
                         { row.getX() + 6.0f, row.getCentreY() - 7.0f, 14.0f, 14.0f }, theme::accent);

    g.setFont (getPopupMenuFont());
    g.setColour (! item.isEnabled ? theme::textFaint : item.isTicked ? ember::col::lit : isHighlighted ? theme::text : theme::textDim);
    g.drawText (item.text, row.withTrimmedLeft (28.0f).withTrimmedRight (8.0f), juce::Justification::centredLeft, true);

    if (item.subMenu != nullptr)
    {
        juce::Path arrow;
        arrow.startNewSubPath (row.getRight() - 14.0f, row.getCentreY() - 4.0f);
        arrow.lineTo (row.getRight() - 10.0f, row.getCentreY());
        arrow.lineTo (row.getRight() - 14.0f, row.getCentreY() + 4.0f);
        g.strokePath (arrow, juce::PathStrokeType (1.5f));
    }
}

void ArtFreqLookAndFeel::drawPopupMenuSectionHeaderWithOptions (juce::Graphics& g, const juce::Rectangle<int>& area,
                                                                const juce::String& sectionName,
                                                                const juce::PopupMenu::Options&)
{
    shell::drawCaps (g, sectionName, area.withTrimmedLeft (10), juce::Justification::bottomLeft, theme::textFaint);
}

void ArtFreqLookAndFeel::getIdealPopupMenuItemSizeWithOptions (const juce::String& text, bool isSeparator, int standardMenuItemHeight,
                                                               int& idealWidth, int& idealHeight,
                                                               const juce::PopupMenu::Options&)
{
    if (isSeparator)
    {
        idealWidth = 40;
        idealHeight = 9;
        return;
    }

    idealHeight = standardMenuItemHeight > 0 ? standardMenuItemHeight : menuItemHeight;
    idealWidth = shell::textWidth (getPopupMenuFont(), text) + 28 + 24;
}

int ArtFreqLookAndFeel::getPopupMenuBorderSizeWithOptions (const juce::PopupMenu::Options&)
{
    return menuBorder;
}

void ArtFreqLookAndFeel::preparePopupMenuWindow (juce::Component& window)
{
    // Inside the editor the menu is a child component, so it can be translucent (rounded corners).
    if (window.getParentComponent() != nullptr)
        window.setOpaque (false);
}

void ArtFreqLookAndFeel::drawResizableFrame (juce::Graphics&, int, int, const juce::BorderSize<int>&)
{
    // JUCE draws this frame over a menu shown inside a component; the menu has its own edge.
}

//==============================================================================
void ArtFreqLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height)
{
    const auto bounds = juce::Rectangle<int> (width, height).toFloat();

    skin::card (g, bounds, theme::controlCorner);

    g.setColour (theme::text);
    g.setFont (fonts::ui (12.0f));
    g.drawFittedText (text, juce::Rectangle<int> (width, height).reduced (10, 6), juce::Justification::centredLeft, 4, 1.0f);
}

juce::Rectangle<int> ArtFreqLookAndFeel::getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos,
                                                           juce::Rectangle<int> parentArea)
{
    const auto font = fonts::ui (12.0f);
    const auto maxWidth = 280;
    const auto lineHeight = 16;
    const auto width = juce::jmin (maxWidth, shell::textWidth (font, tipText)) + 20;
    const auto lines = juce::jmax (1, static_cast<int> (std::ceil (static_cast<float> (shell::textWidth (font, tipText))
                                                                    / static_cast<float> (maxWidth))));
    const auto height = lines * lineHeight + 12;

    auto x = screenPos.x - width / 2;
    auto y = screenPos.y + 18;

    if (y + height > parentArea.getBottom())
        y = screenPos.y - height - 10;

    x = juce::jlimit (parentArea.getX() + 4, juce::jmax (parentArea.getX() + 4, parentArea.getRight() - width - 4), x);
    return { x, y, width, height };
}

//==============================================================================
int ArtFreqLookAndFeel::getDefaultScrollbarWidth()
{
    return 10;
}

void ArtFreqLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar& bar, int x, int y, int width, int height,
                                        bool isScrollbarVertical, int thumbStartPosition, int thumbSize,
                                        bool isMouseOver, bool isMouseDown)
{
    juce::ignoreUnused (bar);

    auto thumb = isScrollbarVertical ? juce::Rectangle<int> (x, thumbStartPosition, width, thumbSize)
                                     : juce::Rectangle<int> (thumbStartPosition, y, thumbSize, height);
    const auto thickness = isMouseOver || isMouseDown ? 6.0f : 4.0f;
    auto r = thumb.toFloat();

    r = isScrollbarVertical ? r.withSizeKeepingCentre (thickness, juce::jmax (0.0f, r.getHeight() - 4.0f))
                            : r.withSizeKeepingCentre (juce::jmax (0.0f, r.getWidth() - 4.0f), thickness);

    g.setColour (isMouseDown ? theme::textDim : isMouseOver ? theme::textFaint.brighter (0.2f) : theme::textFaint);
    g.fillRoundedRectangle (r, thickness * 0.5f);
}

//==============================================================================
void ArtFreqLookAndFeel::drawCornerResizer (juce::Graphics& g, int width, int height, bool isMouseOver, bool isMouseDragging)
{
    // Three short diagonal strokes in the corner.
    const auto w = static_cast<float> (width), h = static_cast<float> (height);
    g.setColour (isMouseOver || isMouseDragging ? theme::textDim : theme::textFaint);

    for (int i = 0; i < 3; ++i)
    {
        const auto inset = 3.0f + static_cast<float> (i) * 4.0f;
        g.drawLine (w - inset, h - 2.0f, w - 2.0f, h - inset, 1.0f);
    }
}

} // namespace artfreq::ui
