// The update notice in both plug-ins, driven through the editor against a fake fetcher (the
// checker's own schedule is tested in UpdateTests.cpp): it appears a moment after the window opens
// when the store has a newer version, says so, sits where it covers nothing (ArtFreq's header,
// between Canvas | Live and undo; ArtFreq FX's strip under its top bar), Download opens this
// platform's URL, the x dismisses that version for good, an older or the same version shows nothing,
// and a window closed while the request is on its way closes at once. Which product a window asks
// about: ArtFreq Pro's in ArtFreq FX, and in ArtFreq when the key it is activated with is an
// ArtFreq Pro one (else ArtFreq's), decided as each check begins.
//
// These need JUCE's GUI classes, so on Linux run them under a virtual display (xvfb-run -a).

#include "LicenseTestSupport.h"
#include "ProcessorTestUtils.h"
#include "TestFramework.h"
#include "UpdateTestSupport.h"
#include "WaitFor.h"

#include "PluginProcessor.h"
#include "ui/Editor.h"
#include "ui/ShellPanels.h"
#include "ui/UpdateNotice.h"
#include "ui/Widgets.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

using namespace artfreq;
using namespace updatetest;
using licensetest::ScopedLockedLicensing;
using Variant = ArtFreqProcessor::Variant;

namespace
{

constexpr juce::int64 dayAndAnHourMs = 25 * 60 * 60 * 1000;

juce::Component* findComponent (juce::Component& root, const juce::String& id)
{
    if (root.getComponentID() == id)
        return &root;

    for (auto* child : root.getChildren())
        if (auto* found = findComponent (*child, id))
            return found;

    return nullptr;
}

/** Shown: visible, and so is everything it is in (the editor is on no screen here). */
bool isShown (juce::Component& root, const juce::String& id)
{
    auto* component = findComponent (root, id);

    for (auto* c = component; c != nullptr && c != &root; c = c->getParentComponent())
        if (! c->isVisible())
            return false;

    return component != nullptr;
}

/** A plug-in instance and its editor, made in whatever update environment is the default. */
struct Instance
{
    explicit Instance (Variant variant)
        : processor (std::make_unique<ArtFreqProcessor> (variant))
    {
        processor->setPlayConfigDetails (variant == Variant::effect ? 2 : 0, 2, 48000.0, 512);
        processor->prepareToPlay (48000.0, 512);
        openEditor();
    }

    void openEditor()
    {
        editor.reset();
        editor.reset (dynamic_cast<ArtFreqEditor*> (processor->createEditor()));
    }

    ui::UpdateNotice* notice() const   { return dynamic_cast<ui::UpdateNotice*> (findComponent (*editor, "update-notice")); }
    bool noticeShown() const           { return isShown (*editor, "update-notice"); }
    juce::Component& part (const juce::String& id) const   { return *findComponent (*editor, id); }

    std::unique_ptr<ArtFreqProcessor> processor;
    std::unique_ptr<ArtFreqEditor> editor;
};

const char* productOf (Variant variant)   { return variant == Variant::effect ? productPro : productArtFreq; }

juce::String urlFor (const juce::String& productId)   { return juce::String (anymeans::update::VERSION_ENDPOINT) + "?product=" + productId; }

/** The key each plug-in's buyer has here: an ArtFreq key for the instrument and an ArtFreq Pro
    key for ArtFreq FX (the only one it takes), so each asks the store about productOf (variant).
    Made before the instances, so it outlives them. */
struct KeyFor : ScopedLockedLicensing
{
    explicit KeyFor (Variant variant)
    {
        CHECK (variant == Variant::effect ? activatePro() : activateArtFreq());
    }
};

/** The notice lies over none of the top bar's controls and none of the canvas, and fits: in
    ArtFreq's header, beside Canvas | Live and clear of undo; in ArtFreq FX, a strip from edge to
    edge right under the top bar, the canvas under it. */
void checkPlace (const Instance& instance, Variant variant)
{
    auto* notice = instance.notice();
    auto& content = instance.part ("content");
    auto& header = instance.part ("header");
    auto& canvas = instance.part ("canvas");

    if (notice == nullptr)
    {
        CHECK (false);
        return;
    }

    const auto bounds = notice->getBounds();
    CHECK (notice->getParentComponent() == &content);

    for (auto* control : header.getChildren())
        if (control->isVisible())
            CHECK_MSG (! (control->getBounds() + header.getPosition()).intersects (bounds),
                       "the notice covers " << control->getComponentID() << " (" << bounds.toString() << ")");

    CHECK (! canvas.getBounds().intersects (bounds));
    CHECK (content.getLocalBounds().contains (bounds));

    if (variant == Variant::effect)
    {
        CHECK (bounds.getY() == header.getBottom() && bounds.getX() == 0 && bounds.getWidth() == content.getWidth()
               && bounds.getHeight() == ui::UpdateNotice::stripHeight);
        CHECK (canvas.getY() >= bounds.getBottom());
        CHECK (bounds.contains (notice->getPlateBounds() + bounds.getPosition()));
    }
    else
    {
        auto& viewSwitch = instance.part ("view-switch");
        auto& undo = instance.part ("undo");
        CHECK (header.getBounds().contains (bounds));
        CHECK (bounds.getX() > viewSwitch.getRight() + header.getX() && bounds.getRight() < undo.getX() + header.getX());
    }

    // It never takes the keyboard: a click on it leaves the focus where it was.
    for (auto* c : { static_cast<juce::Component*> (notice), static_cast<juce::Component*> (&notice->downloadButton),
                     static_cast<juce::Component*> (&notice->dismissButton) })
        CHECK (! c->getWantsKeyboardFocus() && ! c->getMouseClickGrabsKeyboardFocus());
}

void checkNoticeIn (Variant variant)
{
    const KeyFor key (variant);
    const auto effect = variant == Variant::effect;
    const juce::String product (effect ? "ArtFreq Pro" : "ArtFreq");
    const ScopedTestUpdates updates;
    updates.fetcher->answer (replyFor ("99.1.0", product));

    Instance instance (variant);
    auto& canvas = instance.part ("canvas");
    const auto canvasHeight = canvas.getHeight();

    // Not while the window is being made: a moment after.
    CHECK (! instance.noticeShown() && updates.fetcher->getNumRequests() == 0);
    CHECK_EVENTUALLY (instance.noticeShown());

    auto* notice = instance.notice();

    if (notice == nullptr)
        return;

    CHECK (notice->getText() == product + " 99.1.0 is available" && notice->getTitle() == notice->getText());
    CHECK_MSG (notice->isTextWhole() && notice->getWidth() >= notice->getIdealWidth(),
               "the words fit (the notice needs " << notice->getIdealWidth() << ", has " << notice->getBounds().toString() << ")");
    CHECK (notice->downloadButton.isVisible() && notice->dismissButton.isVisible());
    CHECK (updates.fetcher->getUrls() == juce::StringArray { urlFor (productOf (variant)) });
    checkPlace (instance, variant);

    // ArtFreq FX's canvas made room for the strip (at its shape); ArtFreq's did not move.
    CHECK (effect ? canvas.getHeight() < canvasHeight : canvas.getHeight() == canvasHeight);

    // Download: this platform's download in the browser (here, the list), and the notice stays.
    notice->downloadButton.triggerClick();
    CHECK_EVENTUALLY (updates.openedUrls().size() == 1);
    CHECK (updates.openedUrls() == juce::StringArray { platformDownloadUrl() });
    CHECK (instance.noticeShown());

    // The x: gone, the version remembered, the canvas as it was.
    notice->dismissButton.triggerClick();
    CHECK_EVENTUALLY (! instance.noticeShown());
    CHECK (updates.settings().read (productOf (variant)).dismissedVersion == "99.1.0");
    CHECK (canvas.getHeight() == canvasHeight);

    // A new window a day later, the store still on 99.1.0: no notice for it.
    updates.advance (dayAndAnHourMs);
    updates.fetcher->answer (replyFor ("99.1.0", product, "\"" + product + " 99.1.0 is still the newest\""));
    instance.openEditor();
    CHECK_EVENTUALLY (updates.settings().read (productOf (variant)).lastRelease.value_or (anymeans::update::Release()).message.endsWith ("still the newest"));
    CHECK (testwait::pumpPosted() && ! instance.noticeShown());

    // A newer version shows, in the server's words when it has some, cut to the room with all of
    // it in the tooltip; without a URL to open, without Download.
    const auto longWords = product + " 99.2.0 is out, with new brushes, a new carving mode and many smaller improvements";
    updates.advance (dayAndAnHourMs);
    updates.fetcher->answer ("{\"ok\": true, \"latestVersion\": \"99.2.0\", \"message\": \"" + longWords + "\"}");
    instance.openEditor();
    CHECK_EVENTUALLY (instance.noticeShown());

    if ((notice = instance.notice()) != nullptr)
    {
        CHECK (notice->getText() == longWords && ! notice->downloadButton.isVisible() && notice->dismissButton.isVisible());
        CHECK (notice->isTextWhole() == effect && notice->getTooltip() == (effect ? juce::String() : longWords));
        checkPlace (instance, variant);
    }
}

void checkNothingForOlderOrTheSame (Variant variant)
{
    const KeyFor key (variant);
    const ScopedTestUpdates updates;
    const auto productId = productOf (variant);

    for (const auto* version : { "0.9.9", ARTFREQ_VERSION_STRING, "v" ARTFREQ_VERSION_STRING })
    {
        updates.advance (dayAndAnHourMs);
        updates.fetcher->answer (replyFor (version));
        const Instance instance (variant);

        // Once the answer is in (and remembered), the notice has been decided: none.
        CHECK_EVENTUALLY (updates.settings().read (productId).lastRelease.value_or (anymeans::update::Release()).version == version);
        CHECK_MSG (testwait::pumpPosted() && ! instance.noticeShown(), "no notice for " << version);
    }
}

void checkClosingDuringARequest (Variant variant)
{
    const KeyFor key (variant);
    const ScopedTestUpdates updates;
    updates.fetcher->answer (replyFor ("99.1.0"), 60000);   // far slower than the request's 5 s timeout

    Instance instance (variant);
    CHECK_EVENTUALLY (updates.fetcher->getNumRequests() == 1);

    // The window closes at once (the request is stopped), and nothing arrives anywhere after it.
    const auto before = juce::Time::getMillisecondCounterHiRes();
    instance.editor.reset();
    const auto took = juce::Time::getMillisecondCounterHiRes() - before;
    CHECK_MSG (took < 1000.0, "the window closed in " << took << " ms");
    CHECK (testwait::pumpPosted());
    CHECK (! updates.settings().read (productOf (variant)).lastRelease.has_value());

    // The plug-in goes too, mid-request in a new window.
    updates.advance (dayAndAnHourMs);
    instance.openEditor();
    CHECK_EVENTUALLY (updates.fetcher->getNumRequests() == 2);
    const auto beforeUnload = juce::Time::getMillisecondCounterHiRes();
    instance.editor.reset();
    instance.processor.reset();
    CHECK (juce::Time::getMillisecondCounterHiRes() - beforeUnload < 1000.0);
    CHECK (testwait::pumpPosted());
}

juce::MouseEvent mouseEventAt (juce::Component& c, juce::Point<float> position, juce::ModifierKeys mods)
{
    const auto time = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), position, mods, juce::MouseInputSource::defaultPressure,
             0.0f, 0.0f, 0.0f, 0.0f, &c, &c, time, position, time, 1, false };
}

/** Clicks segment `index` of the Settings panel's "Check for updates" switch, as the mouse does. */
void clickUpdateSwitch (const Instance& instance, int index)
{
    auto* control = dynamic_cast<ui::SegmentedControl*> (findComponent (*instance.editor, "update-check"));

    if (control == nullptr)
    {
        CHECK (false);
        return;
    }

    const auto at = control->getSegmentBounds (index).toFloat().getCentre();
    control->mouseDown (mouseEventAt (*control, at, juce::ModifierKeys::leftButtonModifier));
    control->mouseUp (mouseEventAt (*control, at, {}));
}

/** "Check for updates" in Settings: Off is written to the settings file (both plug-ins share it),
    the notice goes and no request is made from then on, in this window or a new one; On again lets
    the next check run (at most once a day, as always). */
void checkTheSwitch (Variant variant)
{
    const ScopedTestUpdates updates;
    updates.fetcher->answer (replyFor ("99.1.0"));

    Instance instance (variant);
    CHECK_EVENTUALLY (instance.noticeShown());
    CHECK (updates.fetcher->getNumRequests() == 1);

    instance.editor->showSettings (true);
    CHECK (isShown (*instance.editor, "update-check"));

    auto* panel = dynamic_cast<ui::shell::SettingsPanel*> (findComponent (*instance.editor, "settings-panel"));
    CHECK (panel != nullptr && panel->isUpdateCheckOn());

    // Off: written, and the notice goes at once.
    clickUpdateSwitch (instance, 1);
    CHECK (panel != nullptr && ! panel->isUpdateCheckOn());
    CHECK (! updates.settings().isCheckingEnabled());
    CHECK (updates.settings().getFile().loadFileAsString().contains ("checkForUpdates"));
    CHECK_EVENTUALLY (! instance.noticeShown());

    // A day later, in a new window: no request, no notice; the switch shows Off.
    updates.advance (dayAndAnHourMs);
    instance.openEditor();
    testwait::pumpUntil ([] { return false; }, 300);   // well past the check's start (20 ms here)
    CHECK (updates.fetcher->getNumRequests() == 1 && ! instance.noticeShown());

    instance.editor->showSettings (true);
    panel = dynamic_cast<ui::shell::SettingsPanel*> (findComponent (*instance.editor, "settings-panel"));
    CHECK (panel != nullptr && ! panel->isUpdateCheckOn());

    // On again: the next check runs (it is more than a day since the last one).
    updates.fetcher->answer (replyFor ("99.2.0"));
    clickUpdateSwitch (instance, 0);
    CHECK (updates.settings().isCheckingEnabled());
    CHECK_EVENTUALLY (updates.fetcher->getNumRequests() == 2);
    CHECK_EVENTUALLY (instance.noticeShown());
}

using Activate = std::function<bool (const ScopedLockedLicensing&)>;

/** The product a new window's check asks the store about, with this computer activated as
    `activate` leaves it. */
juce::String productAskedBy (Variant variant, const Activate& activate)
{
    const ScopedLockedLicensing licensing;
    CHECK (activate (licensing));
    const ScopedTestUpdates updates;
    updates.fetcher->answer (replyFor ("99.1.0"));

    const Instance instance (variant);
    CHECK_EVENTUALLY (updates.fetcher->getNumRequests() == 1);
    const auto urls = updates.fetcher->getUrls();
    CHECK (urls.size() == 1 && urls[0].startsWith (urlFor ({})));
    return urls[0].fromFirstOccurrenceOf ("?product=", false, false);
}

/** ArtFreq, as its key changes while it is loaded: each new window asks about the product of the
    key in use, at once when that product has not been checked today, and the x dismisses a
    version for that product only. */
void checkArtFreqFollowsItsKey()
{
    const ScopedLockedLicensing licensing;
    CHECK (licensing.activateArtFreq());
    const ScopedTestUpdates updates;
    updates.fetcher->answer (replyFor ("99.1.0"));

    Instance instance (Variant::instrument);
    CHECK_EVENTUALLY (instance.noticeShown());
    CHECK (updates.fetcher->getUrls() == juce::StringArray { urlFor (productArtFreq) });

    // An ArtFreq Pro key instead (entered in ArtFreq FX, say): the next window asks about ArtFreq
    // Pro, though ArtFreq was checked minutes ago, and shows what the store says of it.
    CHECK (licensing.deactivate() && licensing.activatePro());
    instance.processor->getLicense().reload();
    CHECK (instance.processor->getUpdateProductId() == productPro);
    updates.fetcher->answer (replyFor ("99.1.0", "ArtFreq Pro"));
    instance.openEditor();
    CHECK_EVENTUALLY (updates.fetcher->getNumRequests() == 2);
    CHECK (updates.fetcher->getUrls()[1] == urlFor (productPro));
    CHECK_EVENTUALLY (instance.noticeShown() && instance.notice() != nullptr
                      && instance.notice()->getText() == "ArtFreq Pro 99.1.0 is available");

    if (auto* notice = instance.notice())
        notice->dismissButton.triggerClick();

    CHECK_EVENTUALLY (! instance.noticeShown());
    CHECK (updates.settings().read (productPro).dismissedVersion == "99.1.0");
    CHECK (updates.settings().read (productArtFreq).dismissedVersion.isEmpty());

    // The ArtFreq key again: ArtFreq's 99.1.0, found earlier and never dismissed, shows at once.
    CHECK (licensing.deactivate() && licensing.activateArtFreq());
    instance.processor->getLicense().reload();
    CHECK (instance.processor->getUpdateProductId() == productArtFreq);
    instance.openEditor();
    CHECK_EVENTUALLY (instance.noticeShown() && instance.notice() != nullptr
                      && instance.notice()->getText() == "ArtFreq 99.1.0 is available");
    CHECK (updates.fetcher->getNumRequests() == 2);   // (checked today already)
}

} // namespace

//==============================================================================
ARTFREQ_TEST (uiUpdateCheckAsksAboutTheKeysProduct)
{
    const Activate none = [] (const ScopedLockedLicensing&) { return true; };
    const Activate artFreqKey = [] (const ScopedLockedLicensing& l) { return l.activateArtFreq(); };
    const Activate proKey = [] (const ScopedLockedLicensing& l) { return l.activatePro(); };
    const Activate artFreqThenProKey = [] (const ScopedLockedLicensing& l) { return l.activateArtFreqThenPro(); };

    // ArtFreq: ArtFreq Pro's product when the activation that unlocks it is an ArtFreq Pro one
    // (a Pro buyer needs the Pro installer, which brings ArtFreq FX), else ArtFreq's.
    CHECK (productAskedBy (Variant::instrument, none) == productArtFreq);
    CHECK (productAskedBy (Variant::instrument, artFreqKey) == productArtFreq);
    CHECK (productAskedBy (Variant::instrument, proKey) == productPro);
    CHECK (productAskedBy (Variant::instrument, artFreqThenProKey) == productPro);

    // ArtFreq FX: always ArtFreq Pro's, the only product it comes with.
    for (const auto& activate : std::vector<Activate> { none, artFreqKey, proKey, artFreqThenProKey })
        CHECK (productAskedBy (Variant::effect, activate) == productPro);
}

ARTFREQ_TEST (uiUpdateArtFreqFollowsItsKey)   { checkArtFreqFollowsItsKey(); }

ARTFREQ_TEST (uiUpdateCheckSwitchInSettings)
{
    checkTheSwitch (Variant::instrument);
    checkTheSwitch (Variant::effect);
}

ARTFREQ_TEST (uiUpdateNoticeInArtFreq)                 { checkNoticeIn (Variant::instrument); }
ARTFREQ_TEST (uiUpdateNoticeInArtFreqFx)               { checkNoticeIn (Variant::effect); }
ARTFREQ_TEST (uiUpdateNoNoticeForOlderOrSameVersion)
{
    checkNothingForOlderOrTheSame (Variant::instrument);
    checkNothingForOlderOrTheSame (Variant::effect);
}
ARTFREQ_TEST (uiUpdateClosingDuringARequestIsSafe)
{
    checkClosingDuringARequest (Variant::instrument);
    checkClosingDuringARequest (Variant::effect);
}
