#pragma once

// The update check: what the AnyMeans store says is the newest version of a product, compared with
// this build's, at most once a day, shown as a small notice in the editor. See docs/DESIGN.md,
// "Update check".
//
// This file holds the parts that need no thread and no window: versions, the server's answer, the
// settings file, and how a request is made (an interface, so tests and tools use a fake that never
// reaches the network). UpdateChecker.h puts them together. Like src/license/, it knows nothing of
// ArtFreq beyond what it is given: the product ID, a name and a version.

#include <juce_core/juce_core.h>

#include <atomic>
#include <functional>
#include <memory>
#include <optional>

namespace anymeans::update
{

//==============================================================================
// Constants

/** The store's version endpoint: GET ?product=<product ID> answers with the newest release. */
inline constexpr const char* VERSION_ENDPOINT = "https://anymeans-store.selfiat-marketing.workers.dev/api/version";

/** How long one request may take before it is given up (silently). */
inline constexpr int REQUEST_TIMEOUT_MS = 5000;

/** At most one check per product in this long (the time of the last one is in the settings file). */
inline constexpr juce::int64 CHECK_INTERVAL_MS = 24 * 60 * 60 * 1000;

/** How long after the editor opens the check starts (never while it is being made). */
inline constexpr int START_DELAY_MS = 1500;

/** Set to 1 in the environment, no update check is made and no notice shown (CI, pluginval). */
inline constexpr const char* DISABLE_VARIABLE = "ARTFREQ_NO_UPDATE_CHECK";

/** True if DISABLE_VARIABLE is set to 1. */
bool isDisabledByEnvironment();

//==============================================================================
// Versions

/** major.minor.patch. */
struct Version
{
    int major = 0, minor = 0, patch = 0;
};

/** "0.10.2", "v1.2", "2", "1.4.0-beta.1", "1.4.0+42": one to three whole numbers separated by dots
    (missing ones are 0), after an optional "v" and before an optional "-suffix" or "+build", which
    are ignored. Anything else (empty, letters, four parts, a number too large) is not a version. */
std::optional<Version> parseVersion (const juce::String& text);

/** Negative if a is older than b, 0 if they are the same version, positive if a is newer. */
int compareVersions (const Version& a, const Version& b) noexcept;

/** True only if both parse and `candidate` is newer than `current`. */
bool isNewerVersion (const juce::String& candidate, const juce::String& current);

/** True if both parse to the same version ("v0.12.0" is "0.12"), or neither parses and they are the
    same text. */
bool isSameVersion (const juce::String& a, const juce::String& b);

//==============================================================================
// The server's answer

/** The newest release of a product, as the server described it. */
struct Release
{
    juce::String product;          // the server's name for the product ("ArtFreq"); may be empty
    juce::String version;          // latestVersion as sent; empty: nothing released yet
    juce::String downloadUrl;      // the Windows (and Linux) download; http(s) only, else empty
    juce::String downloadUrlMac;   // the macOS download; http(s) only, else empty
    juce::String notesUrl;         // the product's page; http(s) only, else empty
    juce::String message;          // the server's own text for the notice; empty: none

    bool operator== (const Release& other) const;
    bool operator!= (const Release& other) const   { return ! operator== (other); }
};

/** The server's answer read: {"ok": true, "latestVersion": "0.10.2" or null, ...}. Nothing for
    anything else: not JSON, not an object, ok not true, latestVersion missing, not a string or
    null, or not a version. A URL that is not http(s) is dropped; extra fields are ignored. */
std::optional<Release> parseReply (const juce::String& body);

/** An absolute http:// or https:// URL with a host, and nothing that has no place in one. */
bool isWebUrl (const juce::String& text);

enum class Platform { mac, windows, linux };

/** The platform this was built for. */
Platform currentPlatform() noexcept;

/** What Download opens: the platform's download (downloadUrlMac on macOS, downloadUrl elsewhere),
    else the notes page; only an http(s) URL. Empty: Download is not offered. */
juce::String downloadUrlFor (const Release& release, Platform platform);

/** The notice's words: the server's message, else "<product> <version> is available", the product
    named as the server names it, else `pluginName`. */
juce::String noticeText (const Release& release, const juce::String& pluginName);

//==============================================================================
// The settings file

/** The plug-ins' own settings, per user, in one small file both plug-ins share:
    <user application data>/AnyMeans/ArtFreq/Settings.settings (a juce::PropertiesFile, XML):
    ~/Library/Application Support/AnyMeans/ArtFreq on macOS, %APPDATA%\AnyMeans\ArtFreq on Windows,
    ~/.config/AnyMeans/ArtFreq on Linux.

    Keys (per product ID, so each product is checked once a day, and two instances of a plug-in
    share the check and the dismissal):
        checkForUpdates                      0 turns the check off (default: on)
        update.<productId>.lastCheck         when the last check started, ms since 1970
        update.<productId>.dismissedVersion  the version whose notice was dismissed
        update.<productId>.latestVersion     the last good answer: its version ("" for none),
        update.<productId>.product           ... the server's product name,
        update.<productId>.downloadUrl       ... its URLs
        update.<productId>.downloadUrlMac
        update.<productId>.notesUrl
        update.<productId>.message           ... and its message

    Use it on the message thread only. Every read reads the file, and every change reads it, changes
    one thing and writes it at once (under a lock other processes take too), so instances and the
    other plug-in never undo each other's changes. A Settings with no file reads nothing and writes
    nothing. */
class Settings
{
public:
    explicit Settings (juce::File file);

    /** The real file. */
    static juce::File defaultFile();

    struct ProductState
    {
        juce::int64 lastCheckMs = 0;           // 0: never
        juce::String dismissedVersion;
        std::optional<Release> lastRelease;    // the last good answer
    };

    ProductState read (const juce::String& productId) const;
    bool isCheckingEnabled() const;

    bool setLastCheck (const juce::String& productId, juce::int64 timeMs);
    bool setLastRelease (const juce::String& productId, const Release& release);
    bool setDismissedVersion (const juce::String& productId, const juce::String& version);
    bool setCheckingEnabled (bool enabled);

    const juce::File& getFile() const noexcept   { return file; }

private:
    bool change (const std::function<void (juce::PropertySet&)>& changeIt);

    juce::File file;
};

//==============================================================================
// Requests

/** Lets the owner stop a request a background thread waits on: cancel() (any thread) runs the
    action the fetcher registered (stopping its connection) and wakes wait(). */
class Cancel
{
public:
    Cancel() = default;

    void cancel();
    bool isCancelled() const noexcept   { return cancelled.load(); }

    /** Waits until cancelled or `milliseconds` have passed; returns isCancelled(). For fetchers
        that wait (a fake that answers slowly). */
    bool wait (int milliseconds) const;

    /** For fetchers: what cancel() must do to stop the wait about to start. False (and nothing is
        kept) if already cancelled. Clear it before what it refers to goes away. */
    bool setAbortAction (std::function<void()> action);
    void clearAbortAction();

private:
    juce::CriticalSection lock;
    std::function<void()> abortAction;
    std::atomic<bool> cancelled { false };
    juce::WaitableEvent event { true };

    JUCE_DECLARE_NON_COPYABLE (Cancel)
};

/** How a check asks the server. The plug-ins use HTTPS (makeHttpsFetcher); tests and tools a fake. */
class Fetcher
{
public:
    virtual ~Fetcher() = default;

    /** GETs `url` and returns the body of a 200 answer; nothing on any failure (offline, timeout,
        another status, too large, not UTF-8). Called on a background thread. Returns within about
        `timeoutMs`, and soon after `cancel` is cancelled. */
    virtual std::optional<juce::String> get (const juce::URL& url, int timeoutMs, Cancel& cancel) = 0;
};

/** The real thing: juce::WebInputStream (NSURLSession on macOS, WinINet on Windows), stopped
    through the Cancel by WebInputStream::cancel(). Sends nothing but the URL. */
std::shared_ptr<Fetcher> makeHttpsFetcher();

} // namespace anymeans::update
