#include "UpdateChecker.h"

#include <cstdlib>
#include <mutex>
#include <utility>

namespace anymeans::update
{
namespace
{
    std::mutex& defaultEnvironmentLock()
    {
        static std::mutex lock;
        return lock;
    }

    std::optional<UpdateChecker::Environment>& defaultEnvironmentOverride()
    {
        static std::optional<UpdateChecker::Environment> environment;
        return environment;
    }

    /** The real environment in the plug-ins (CMake defines ARTFREQ_UPDATE_CHECK_ONLINE for their
        targets only); off in anything else made from this code. */
    UpdateChecker::Environment builtInEnvironment()
    {
        UpdateChecker::Environment environment;
       #if ARTFREQ_UPDATE_CHECK_ONLINE
        environment.enabled = true;
       #else
        environment.enabled = false;
       #endif
        return environment;
    }

    /** A fetcher that never answers: what anything but the plug-ins has for a real one. */
    class NoFetcher final : public Fetcher
    {
    public:
        std::optional<juce::String> get (const juce::URL&, int, Cancel&) override   { return std::nullopt; }
    };

    /** Fills in the real parts the environment left empty. Outside the plug-ins there are none: an
        environment a test or a tool forgot to fill in reaches no server, no settings file and no
        browser. */
    UpdateChecker::Environment completed (UpdateChecker::Environment environment)
    {
       #if ARTFREQ_UPDATE_CHECK_ONLINE
        if (environment.fetcher == nullptr)
            environment.fetcher = makeHttpsFetcher();

        if (environment.settingsFile == juce::File())
            environment.settingsFile = Settings::defaultFile();

        if (environment.openUrl == nullptr)
            environment.openUrl = [] (const juce::String& url) { juce::URL (url).launchInDefaultBrowser(); };
       #else
        if (environment.fetcher == nullptr)
            environment.fetcher = std::make_shared<NoFetcher>();

        if (environment.openUrl == nullptr)
            environment.openUrl = [] (const juce::String&) {};
       #endif

        if (environment.clock == nullptr)
            environment.clock = [] { return juce::Time::currentTimeMillis(); };

        return environment;
    }
} // namespace

UpdateChecker::Environment UpdateChecker::defaultEnvironment()
{
    const std::lock_guard<std::mutex> lock (defaultEnvironmentLock());
    return defaultEnvironmentOverride().value_or (builtInEnvironment());
}

void UpdateChecker::setDefaultEnvironmentForTesting (std::optional<Environment> environment)
{
    const std::lock_guard<std::mutex> lock (defaultEnvironmentLock());
    defaultEnvironmentOverride() = std::move (environment);
}

UpdateChecker::UpdateChecker (Product productToCheck)
    : UpdateChecker (std::move (productToCheck), defaultEnvironment())
{
}

UpdateChecker::UpdateChecker (Product productToCheck, Environment environmentToUse)
    : product (std::move (productToCheck)),
      environment (completed (std::move (environmentToUse)))
{
}

UpdateChecker::~UpdateChecker()
{
    stopTimer();

    if (cancel != nullptr)
        cancel->cancel();

    // The thread ends as soon as the request is stopped. Its answer may already be on its way to
    // the message thread: it finds this checker gone (the weak reference) and does nothing.
    if (worker.joinable())
        worker.join();
}

void UpdateChecker::start()
{
    if (environment.enabled)
        startTimer (juce::jmax (1, environment.startDelayMs));
}

juce::int64 UpdateChecker::now() const
{
    return environment.clock();
}

void UpdateChecker::timerCallback()
{
    stopTimer();
    begin();
    begun = true;
}

void UpdateChecker::begin()
{
    JUCE_ASSERT_MESSAGE_THREAD

    if (! environment.enabled || isDisabledByEnvironment() || requestInProgress)
        return;

    const Settings settings (environment.settingsFile);

    if (! settings.isCheckingEnabled())
        return;

    // The product to ask about, decided now (ArtFreq's depends on the key it is activated with).
    if (chooseProductId != nullptr)
    {
        const auto chosen = chooseProductId();

        if (chosen.isNotEmpty() && chosen != product.id)
        {
            product.id = chosen;
            setNotice (std::nullopt);   // a notice about the other product's version is not this one's
        }
    }

    // What an earlier check found shows at once, whether or not it is time to ask again.
    const auto state = settings.read (product.id);

    if (state.lastRelease.has_value())
        showFor (*state.lastRelease, state.dismissedVersion);

    // Once a day: not within 24 hours of the last check (either way, so a clock set back by a day
    // or more does not stop the checks).
    const auto time = now();

    if (state.lastCheckMs != 0 && std::abs (time - state.lastCheckMs) < CHECK_INTERVAL_MS)
        return;

    startRequest (time);
}

void UpdateChecker::startRequest (juce::int64 time)
{
    // Noted before the request, so the other instances (and a request that never comes back)
    // count as this day's check.
    Settings (environment.settingsFile).setLastCheck (product.id, time);

    cancel = std::make_shared<Cancel>();
    requestInProgress = true;

    // The request carries the product ID and nothing else.
    const auto url = juce::URL (environment.endpoint).withParameter ("product", product.id);
    const juce::WeakReference<UpdateChecker> self (this);

    worker = std::thread ([fetcher = environment.fetcher, url, timeout = environment.timeoutMs, token = cancel, self]
    {
        std::optional<juce::String> body;

        try
        {
            body = fetcher->get (url, timeout, *token);
        }
        catch (...)
        {
            body.reset();
        }

        if (token->isCancelled())
            return;

        juce::MessageManager::callAsync ([self, body]
        {
            if (auto* checker = self.get())
                checker->requestDone (body);
        });
    });
}

void UpdateChecker::requestDone (const std::optional<juce::String>& body)
{
    JUCE_ASSERT_MESSAGE_THREAD

    requestInProgress = false;

    // (The thread has posted this and is ending.)
    if (worker.joinable())
        worker.join();

    // Any failure leaves everything as it was: offline, a timeout, another status, an answer that
    // is not one. What an earlier check found still stands.
    if (! body.has_value())
        return;

    const auto release = parseReply (*body);

    if (! release.has_value())
        return;

    Settings settings (environment.settingsFile);
    settings.setLastRelease (product.id, *release);
    showFor (*release, settings.read (product.id).dismissedVersion);
}

void UpdateChecker::showFor (const Release& release, const juce::String& dismissedVersion)
{
    if (! isNewerVersion (release.version, product.version)
        || (dismissedVersion.isNotEmpty() && isSameVersion (release.version, dismissedVersion)))
    {
        setNotice (std::nullopt);
        return;
    }

    setNotice (Notice { release.version, noticeText (release, product.name), downloadUrlFor (release, currentPlatform()) });
}

void UpdateChecker::setNotice (std::optional<Notice> newNotice)
{
    if (newNotice == notice)
        return;

    notice = std::move (newNotice);

    if (onNoticeChanged != nullptr)
        onNoticeChanged();
}

bool UpdateChecker::isCheckingEnabled() const
{
    return Settings (environment.settingsFile).isCheckingEnabled();
}

bool UpdateChecker::setCheckingEnabled (bool enabled)
{
    JUCE_ASSERT_MESSAGE_THREAD

    const auto written = Settings (environment.settingsFile).setCheckingEnabled (enabled);

    if (enabled)
    {
        start();
        return written;
    }

    stopTimer();

    // A request on its way is stopped; its thread then ends at once, and its answer (if it got
    // one before the stop) is not used: the thread posts nothing once it is cancelled.
    if (cancel != nullptr)
        cancel->cancel();

    if (worker.joinable())
        worker.join();

    requestInProgress = false;
    setNotice (std::nullopt);
    return written;
}

void UpdateChecker::openDownload()
{
    if (notice.has_value() && isWebUrl (notice->url))
        environment.openUrl (notice->url);
}

void UpdateChecker::dismiss()
{
    if (! notice.has_value())
        return;

    Settings (environment.settingsFile).setDismissedVersion (product.id, notice->version);
    setNotice (std::nullopt);
}

} // namespace anymeans::update
