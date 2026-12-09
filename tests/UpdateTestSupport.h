#pragma once

// The update check without the network: a fake fetcher that answers as a test tells it (at once,
// slowly, or not at all), a settings file in a folder of the test's own, a clock the test sets, and
// a list of the URLs Download opened instead of a browser. Used by UpdateTests.cpp and
// UpdateUiTests.cpp, and by the snapshot tool for its update states.
//
// The test runner and the snapshot tool install an environment where the check is off
// (installRunnerUpdates), so the editors of every other test never check; anything built outside
// the plug-ins has no real server, settings file or browser to reach anyway (UpdateChecker.h).

#include "update/UpdateChecker.h"

#include <juce_events/juce_events.h>

#include <atomic>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

namespace updatetest
{

inline constexpr const char* productArtFreq = "prod_Ve87TF5PUEzRgj";
inline constexpr const char* productPro = "prod_Ve87k69rq5fkZN";

/** The server's example answer, byte for byte. */
inline constexpr const char* exampleReply =
    R"({"ok": true, "product": "ArtFreq", "latestVersion": "0.10.2", "downloadUrl": "https://downloads.anymeansaudio.com/ArtFreq-0.10.2-Windows.exe", "downloadUrlMac": "https://dl.anymeansaudio.com/ArtFreq-0.10.2-macOS.pkg", "notesUrl": "https://anymeansaudio.com/artfreq", "message": null})";

inline const juce::String windowsUrl ("https://downloads.anymeansaudio.com/ArtFreq-99.1.0-Windows.exe");
inline const juce::String macUrl ("https://dl.anymeansaudio.com/ArtFreq-99.1.0-macOS.pkg");
inline const juce::String notesUrl ("https://anymeansaudio.com/artfreq");

/** An answer like the example's for `version` (null if empty), from `product` (no "product" field
    if empty), with `messageJson` as the message's JSON ("null", or a quoted string). */
inline juce::String replyFor (const juce::String& version, const juce::String& product = "ArtFreq",
                              const juce::String& messageJson = "null")
{
    const auto quoted = [] (const juce::String& s) { return "\"" + s + "\""; };
    juce::String reply ("{\"ok\": true, ");

    if (product.isNotEmpty())
        reply << "\"product\": " << quoted (product) << ", ";

    reply << "\"latestVersion\": " << (version.isEmpty() ? juce::String ("null") : quoted (version)) << ", "
          << "\"downloadUrl\": " << quoted (windowsUrl) << ", "
          << "\"downloadUrlMac\": " << quoted (macUrl) << ", "
          << "\"notesUrl\": " << quoted (notesUrl) << ", "
          << "\"message\": " << messageJson << "}";
    return reply;
}

/** The URL the plug-in would open: the Mac download on macOS, the Windows one elsewhere. */
inline juce::String platformDownloadUrl()
{
   #if JUCE_MAC
    return macUrl;
   #else
    return windowsUrl;
   #endif
}

/** Answers every request with what it was told, after an optional delay (which the checker can
    cut short by cancelling, as it does when its editor closes). A delay as long as the request's
    timeout ends as a real request would: with nothing. Keeps the URLs it was asked for. */
class FakeFetcher final : public anymeans::update::Fetcher
{
public:
    void answer (std::optional<juce::String> body, int delayMs = 0)
    {
        const std::lock_guard<std::mutex> lock (mutex);
        reply = std::move (body);
        delay = delayMs;
    }

    std::optional<juce::String> get (const juce::URL& url, int timeoutMs, anymeans::update::Cancel& cancel) override
    {
        std::optional<juce::String> body;
        int wait = 0;

        {
            const std::lock_guard<std::mutex> lock (mutex);
            urls.add (url.toString (true));
            body = reply;
            wait = delay;
        }

        ++requests;

        if (wait > 0)
        {
            if (cancel.wait (juce::jmin (wait, timeoutMs)))
                return std::nullopt;   // stopped

            if (wait >= timeoutMs)
                return std::nullopt;   // timed out
        }

        return body;
    }

    int getNumRequests() const noexcept   { return requests.load(); }

    juce::StringArray getUrls() const
    {
        const std::lock_guard<std::mutex> lock (mutex);
        return urls;
    }

private:
    mutable std::mutex mutex;
    std::optional<juce::String> reply;
    int delay = 0;
    juce::StringArray urls;
    std::atomic<int> requests { 0 };
};

/** A folder of the test's own, removed with everything in it. */
struct UpdateFolder
{
    UpdateFolder()
        : folder (juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("AnyMeansUpdateTest", {}, false))
    {
        folder.createDirectory();
    }

    ~UpdateFolder()   { folder.deleteRecursively(); }

    juce::File folder;

    JUCE_DECLARE_NON_COPYABLE (UpdateFolder)
};

/** An environment that never leaves the test: the fake fetcher, a settings file in a folder of its
    own, the test's clock (it starts on 1 Dec 2026) and a list of opened URLs. */
struct TestUpdates
{
    TestUpdates()
    {
        environment.enabled = true;
        environment.fetcher = fetcher;
        environment.settingsFile = folder.folder.getChildFile ("AnyMeans").getChildFile ("ArtFreq").getChildFile ("Settings.settings");
        environment.clock = [clock = time] { return clock->load(); };
        environment.openUrl = [list = opened, lock = openedLock] (const juce::String& url)
        {
            const std::lock_guard<std::mutex> guard (*lock);
            list->add (url);
        };
        environment.startDelayMs = 20;
    }

    anymeans::update::Settings settings() const   { return anymeans::update::Settings (environment.settingsFile); }

    void advance (juce::int64 milliseconds) const   { time->store (time->load() + milliseconds); }

    juce::StringArray openedUrls() const
    {
        const std::lock_guard<std::mutex> guard (*openedLock);
        return *opened;
    }

    UpdateFolder folder;
    std::shared_ptr<FakeFetcher> fetcher = std::make_shared<FakeFetcher>();
    std::shared_ptr<std::atomic<juce::int64>> time = std::make_shared<std::atomic<juce::int64>> (juce::int64 (1796083200000));
    std::shared_ptr<juce::StringArray> opened = std::make_shared<juce::StringArray>();
    std::shared_ptr<std::mutex> openedLock = std::make_shared<std::mutex>();
    anymeans::update::UpdateChecker::Environment environment;

    JUCE_DECLARE_NON_COPYABLE (TestUpdates)
};

/** The environment of the test runner and the snapshot tool: the check off. */
inline anymeans::update::UpdateChecker::Environment runnerEnvironment()
{
    anymeans::update::UpdateChecker::Environment environment;
    environment.enabled = false;
    return environment;
}

inline void installRunnerUpdates()   { anymeans::update::UpdateChecker::setDefaultEnvironmentForTesting (runnerEnvironment()); }
inline void removeRunnerUpdates()    { anymeans::update::UpdateChecker::setDefaultEnvironmentForTesting (std::nullopt); }

/** For one test: editors made while this exists check against its fake (and the runner's
    environment comes back after). */
struct ScopedTestUpdates : TestUpdates
{
    ScopedTestUpdates()    { anymeans::update::UpdateChecker::setDefaultEnvironmentForTesting (environment); }
    ~ScopedTestUpdates()   { installRunnerUpdates(); }
};

/** Sets an environment variable for one test, and puts back what was there. */
struct ScopedEnvironmentVariable
{
    ScopedEnvironmentVariable (const char* variableName, const char* value)
        : name (variableName),
          previous (juce::SystemStats::getEnvironmentVariable (variableName, {})),
          hadValue (std::getenv (variableName) != nullptr)
    {
        set (value);
    }

    ~ScopedEnvironmentVariable()
    {
        if (hadValue)
            set (previous.toRawUTF8());
        else
            unset();
    }

    void set (const char* value)
    {
       #if JUCE_WINDOWS
        _putenv_s (name, value);
       #else
        setenv (name, value, 1);
       #endif
    }

    void unset()
    {
       #if JUCE_WINDOWS
        _putenv_s (name, "");
       #else
        unsetenv (name);
       #endif
    }

    const char* name;
    const juce::String previous;
    const bool hadValue;

    JUCE_DECLARE_NON_COPYABLE (ScopedEnvironmentVariable)
};

} // namespace updatetest
