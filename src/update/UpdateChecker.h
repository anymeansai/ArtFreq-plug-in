#pragma once

// One editor's update check: a moment after the editor opens, what the settings file remembers is
// shown (a newer version found earlier and not dismissed), and if the product was not checked in
// the last 24 hours the store is asked on a background thread. Its answer comes back to the
// message thread, is remembered, and decides the notice. See docs/DESIGN.md, "Update check".

#include "UpdateCheck.h"

#include <juce_events/juce_events.h>

#include <functional>
#include <memory>
#include <optional>
#include <thread>

namespace anymeans::update
{

class UpdateChecker final : private juce::Timer
{
public:
    /** What is checked. */
    struct Product
    {
        juce::String id;        // the store's product ID (?product=)
        juce::String name;      // the plug-in's name, for the notice when the server names none
        juce::String version;   // this build's version
    };

    /** What a checker works with. Each part left empty is the real thing; tests and tools replace
        them (a fake fetcher, a settings file in a folder of their own, a clock, a URL opener). */
    struct Environment
    {
        bool enabled = true;                                 // false: no check and no notice, ever
        std::shared_ptr<Fetcher> fetcher;                    // empty: HTTPS (makeHttpsFetcher)
        juce::File settingsFile;                             // empty: Settings::defaultFile()
        std::function<juce::int64()> clock;                  // ms since 1970; empty: the computer's
        std::function<void (const juce::String&)> openUrl;  // empty: juce::URL::launchInDefaultBrowser
                                                             // (the empty parts are real only in the
                                                             // plug-ins: elsewhere no server, no file
                                                             // and no browser)
        juce::String endpoint { VERSION_ENDPOINT };
        int startDelayMs = START_DELAY_MS;
        int timeoutMs = REQUEST_TIMEOUT_MS;
    };

    /** The environment checkers made without one get: the real one in the plug-ins, or the one set
        by setDefaultEnvironmentForTesting(). Anything else built from this code (the tests, the
        tools) has no real one: without a test environment its checkers are off, so they never reach
        the server or touch the user's settings file. */
    static Environment defaultEnvironment();

    /** For test code and tools only: the environment checkers made from now on without one get.
        std::nullopt goes back to the default. Shipping plug-ins never call it. */
    static void setDefaultEnvironmentForTesting (std::optional<Environment> environment);

    explicit UpdateChecker (Product product);
    UpdateChecker (Product product, Environment environment);

    /** Stops a request on its way and waits for its thread, which then ends at once (the request is
        cancelled; at worst it ends at its timeout). Its answer is not used. */
    ~UpdateChecker() override;

    /** Begins startDelayMs from now: the editor calls this as it opens. Nothing at all happens if the
        environment is off, ARTFREQ_NO_UPDATE_CHECK is 1, or the settings file turns checking off. */
    void start();

    /** What the notice shows, while there is an update to show. */
    struct Notice
    {
        juce::String version;   // as the server sent it
        juce::String text;      // "ArtFreq 0.12.0 is available", or the server's message
        juce::String url;       // what Download opens (http(s)); empty: no Download

        bool operator== (const Notice& other) const   { return version == other.version && text == other.text && url == other.url; }
        bool operator!= (const Notice& other) const   { return ! operator== (other); }
    };

    const std::optional<Notice>& getNotice() const noexcept   { return notice; }

    /** Called (on the message thread) whenever the notice comes, goes or changes. */
    std::function<void()> onNoticeChanged;

    /** Download: opens the notice's URL in the browser. The notice stays. */
    void openDownload();

    /** The x: the notice goes, and this version is remembered as dismissed (a newer one shows). */
    void dismiss();

    /** The "Check for updates" switch in Settings, as the settings file has it (on unless it was
        turned off; both plug-ins and every instance share it). */
    bool isCheckingEnabled() const;

    /** The switch: written to the settings file. Off: a request on its way is stopped (its answer
        is not used), the notice goes, and no check is made from then on. On: a check is made a
        moment later, as when the window opens (at most once a day, as always). False if the
        settings file could not be written. */
    bool setCheckingEnabled (bool enabled);

    /** True from the start of a request until its answer has been dealt with. */
    bool isRequestInProgress() const noexcept   { return requestInProgress; }

    /** True once the moment after start() has come and the checker has decided what to do (even
        if that was nothing): for tests, which wait for it before checking that nothing happened. */
    bool hasBegun() const noexcept   { return begun; }

    /** For a plug-in whose product can change while it runs (ArtFreq, whose product is the one of
        the key it is activated with): asked, on the message thread, as each check begins, for the
        ID of the product to ask the store about. The 24-hour schedule, what was found and the
        dismissed version stay per product, as always. When the product changes, a notice about
        the other product's version goes. Empty: always the product given to the constructor; an
        empty answer keeps the product of the last check. */
    std::function<juce::String()> chooseProductId;

    /** The product checked: as given, with the ID of the latest check's product. */
    const Product& getProduct() const noexcept   { return product; }

private:
    void timerCallback() override;
    void begin();
    void startRequest (juce::int64 time);
    void requestDone (const std::optional<juce::String>& body);
    void showFor (const Release& release, const juce::String& dismissedVersion);
    void setNotice (std::optional<Notice> newNotice);
    juce::int64 now() const;

    Product product;   // its ID changes only as a check begins (chooseProductId)
    const Environment environment;
    std::optional<Notice> notice;
    std::shared_ptr<Cancel> cancel;
    std::thread worker;
    bool requestInProgress = false;
    bool begun = false;

    JUCE_DECLARE_WEAK_REFERENCEABLE (UpdateChecker)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UpdateChecker)
};

} // namespace anymeans::update
