#include "UpdateCheck.h"

#include "license/SafeJson.h"

#include <juce_data_structures/juce_data_structures.h>

#include <utility>

namespace anymeans::update
{

bool isDisabledByEnvironment()
{
    return juce::SystemStats::getEnvironmentVariable (DISABLE_VARIABLE, {}).trim() == "1";
}

//==============================================================================
std::optional<Version> parseVersion (const juce::String& text)
{
    auto t = text.trim();

    if (t.startsWithIgnoreCase ("v"))
        t = t.substring (1);

    // "-beta.1" and "+build.7" are not compared.
    const auto suffix = t.indexOfAnyOf ("-+");

    if (suffix >= 0)
        t = t.substring (0, suffix);

    const auto parts = juce::StringArray::fromTokens (t, ".", {});

    if (t.isEmpty() || parts.size() < 1 || parts.size() > 3)
        return std::nullopt;

    int numbers[3] = { 0, 0, 0 };

    for (int i = 0; i < parts.size(); ++i)
    {
        const auto& part = parts[i];

        // Digits only, and few enough to fit an int.
        if (part.isEmpty() || part.length() > 9 || ! part.containsOnly ("0123456789"))
            return std::nullopt;

        numbers[i] = part.getIntValue();
    }

    return Version { numbers[0], numbers[1], numbers[2] };
}

int compareVersions (const Version& a, const Version& b) noexcept
{
    if (a.major != b.major) return a.major < b.major ? -1 : 1;
    if (a.minor != b.minor) return a.minor < b.minor ? -1 : 1;
    if (a.patch != b.patch) return a.patch < b.patch ? -1 : 1;
    return 0;
}

bool isNewerVersion (const juce::String& candidate, const juce::String& current)
{
    const auto a = parseVersion (candidate);
    const auto b = parseVersion (current);
    return a.has_value() && b.has_value() && compareVersions (*a, *b) > 0;
}

bool isSameVersion (const juce::String& a, const juce::String& b)
{
    const auto va = parseVersion (a);
    const auto vb = parseVersion (b);

    if (va.has_value() && vb.has_value())
        return compareVersions (*va, *vb) == 0;

    return ! va.has_value() && ! vb.has_value() && a.trim() == b.trim();
}

//==============================================================================
bool Release::operator== (const Release& other) const
{
    return product == other.product && version == other.version && downloadUrl == other.downloadUrl
        && downloadUrlMac == other.downloadUrlMac && notesUrl == other.notesUrl && message == other.message;
}

namespace
{
    // The server's answers are a few hundred bytes; anything far bigger is not one of them.
    constexpr int maxReplyBytes = 64 * 1024;
    constexpr int maxUrlLength = 2048;
    constexpr int maxMessageLength = 160;
    constexpr int maxProductLength = 60;

    /** Text from the server for one line on screen: no line breaks or control characters, runs of
        spaces made one, at most `maxLength` characters (cut with an ellipsis). */
    juce::String cleanLine (const juce::String& text, int maxLength)
    {
        juce::String cleaned;
        auto lastWasSpace = true;

        for (auto p = text.getCharPointer(); ! p.isEmpty();)
        {
            auto c = p.getAndAdvance();

            if (c < 0x20 || c == 0x7f || juce::CharacterFunctions::isWhitespace (c))
                c = ' ';

            if (c == ' ' && lastWasSpace)
                continue;

            cleaned << juce::String::charToString (c);
            lastWasSpace = c == ' ';
        }

        cleaned = cleaned.trim();

        if (cleaned.length() > maxLength)
            cleaned = cleaned.substring (0, maxLength - 1).trimEnd() + juce::String::charToString (0x2026);

        return cleaned;
    }

    juce::String stringField (const juce::NamedValueSet& fields, const char* name)
    {
        const auto* value = fields.getVarPointer (name);
        return value != nullptr && value->isString() ? value->toString() : juce::String();
    }

    juce::String urlField (const juce::NamedValueSet& fields, const char* name)
    {
        const auto url = stringField (fields, name).trim();
        return isWebUrl (url) ? url : juce::String();
    }
} // namespace

bool isWebUrl (const juce::String& text)
{
    if (text.isEmpty() || text.length() > maxUrlLength)
        return false;

    const auto lower = text.toLowerCase();

    if (! lower.startsWith ("https://") && ! lower.startsWith ("http://"))
        return false;

    // No spaces, control characters, backslashes or quotes: none belongs in a URL to be opened.
    for (auto p = text.getCharPointer(); ! p.isEmpty();)
    {
        const auto c = p.getAndAdvance();

        if (c <= 0x20 || c == 0x7f || c == '\\' || c == '"' || c == '<' || c == '>')
            return false;
    }

    return juce::URL (text).getDomain().isNotEmpty();
}

std::optional<Release> parseReply (const juce::String& body)
{
    if (body.getNumBytesAsUTF8() > static_cast<size_t> (maxReplyBytes))
        return std::nullopt;

    juce::var root;

    if (anymeans::license::parseShallowJson (body, root).failed())
        return std::nullopt;

    const auto* object = root.getDynamicObject();

    if (object == nullptr)
        return std::nullopt;

    const auto& fields = object->getProperties();
    const auto* ok = fields.getVarPointer ("ok");

    if (ok == nullptr || ! ok->isBool() || ! static_cast<bool> (*ok))
        return std::nullopt;

    // latestVersion is required: a version, or null for a product with nothing released yet.
    const auto* latest = fields.getVarPointer ("latestVersion");

    if (latest == nullptr)
        return std::nullopt;

    Release release;

    if (latest->isString())
    {
        release.version = latest->toString().trim();

        if (! parseVersion (release.version).has_value() || release.version.length() > 40)
            return std::nullopt;
    }
    else if (! latest->isVoid())   // (JSON's null)
    {
        return std::nullopt;
    }

    release.product = cleanLine (stringField (fields, "product"), maxProductLength);
    release.downloadUrl = urlField (fields, "downloadUrl");
    release.downloadUrlMac = urlField (fields, "downloadUrlMac");
    release.notesUrl = urlField (fields, "notesUrl");
    release.message = cleanLine (stringField (fields, "message"), maxMessageLength);
    return release;
}

Platform currentPlatform() noexcept
{
   #if JUCE_MAC
    return Platform::mac;
   #elif JUCE_WINDOWS
    return Platform::windows;
   #else
    return Platform::linux;
   #endif
}

juce::String downloadUrlFor (const Release& release, Platform platform)
{
    const auto& download = platform == Platform::mac ? release.downloadUrlMac : release.downloadUrl;

    // The store's spec: no installer link for this platform, no Download button (the notes page is
    // not a download).
    return isWebUrl (download) ? download : juce::String();
}

juce::String noticeText (const Release& release, const juce::String& pluginName)
{
    if (release.message.isNotEmpty())
        return release.message;

    return (release.product.isNotEmpty() ? release.product : pluginName) + " " + release.version + " is available";
}

//==============================================================================
namespace
{
    /** Taken around every read and write of the settings file, so another process (a second DAW,
        a host that runs plug-ins in processes of their own) never reads it half written or writes
        over a change made since it read. Within one process the message thread does all of it. */
    juce::InterProcessLock& settingsLock()
    {
        static juce::InterProcessLock lock ("AnyMeansArtFreqSettings");
        return lock;
    }

    constexpr int lockTimeoutMs = 500;

    juce::PropertiesFile::Options fileOptions()
    {
        // (The file is given, so the options that would make its name are not needed.)
        juce::PropertiesFile::Options options;
        options.storageFormat = juce::PropertiesFile::storeAsXML;
        options.millisecondsBeforeSaving = -1;   // written at once, by change()
        options.processLock = &settingsLock();
        return options;
    }

    struct ScopedSettingsLock
    {
        ScopedSettingsLock() : locked (settingsLock().enter (lockTimeoutMs)) {}
        ~ScopedSettingsLock() { if (locked) settingsLock().exit(); }

        const bool locked;

        JUCE_DECLARE_NON_COPYABLE (ScopedSettingsLock)
    };

    juce::String key (const juce::String& productId, const char* name)
    {
        return "update." + productId + "." + name;
    }

    constexpr const char* checkingKey = "checkForUpdates";
} // namespace

Settings::Settings (juce::File fileToUse)
    : file (std::move (fileToUse))
{
}

juce::File Settings::defaultFile()
{
    // JUCE's user application data folder is ~/Library on macOS (application data lives one level
    // down there), %APPDATA% on Windows and ~/.config on Linux: the folder of the account's own
    // licence file (src/license/LicenseStore.cpp), and of the other AnyMeans plug-ins' settings.
    const auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);

   #if JUCE_MAC
    const auto anyMeans = base.getChildFile ("Application Support").getChildFile ("AnyMeans");
   #else
    const auto anyMeans = base.getChildFile ("AnyMeans");
   #endif

    return anyMeans.getChildFile ("ArtFreq").getChildFile ("Settings.settings");
}

Settings::ProductState Settings::read (const juce::String& productId) const
{
    ProductState state;

    if (file == juce::File() || ! file.existsAsFile())
        return state;

    const ScopedSettingsLock lock;

    if (! lock.locked)
        return state;

    const juce::PropertiesFile properties (file, fileOptions());

    state.lastCheckMs = properties.getValue (key (productId, "lastCheck")).getLargeIntValue();
    state.dismissedVersion = properties.getValue (key (productId, "dismissedVersion")).trim();

    // The last good answer, checked again as it was when it came (the file can be edited by hand).
    if (properties.containsKey (key (productId, "latestVersion")))
    {
        Release release;
        release.version = properties.getValue (key (productId, "latestVersion")).trim();
        release.product = properties.getValue (key (productId, "product"));
        release.downloadUrl = properties.getValue (key (productId, "downloadUrl"));
        release.downloadUrlMac = properties.getValue (key (productId, "downloadUrlMac"));
        release.notesUrl = properties.getValue (key (productId, "notesUrl"));
        release.message = properties.getValue (key (productId, "message"));

        for (auto* url : { &release.downloadUrl, &release.downloadUrlMac, &release.notesUrl })
            if (! isWebUrl (*url))
                url->clear();

        if (release.version.isEmpty() || parseVersion (release.version).has_value())
            state.lastRelease = release;
    }

    return state;
}

bool Settings::isCheckingEnabled() const
{
    if (file == juce::File() || ! file.existsAsFile())
        return true;

    const ScopedSettingsLock lock;

    if (! lock.locked)
        return true;

    const juce::PropertiesFile properties (file, fileOptions());
    return properties.getBoolValue (checkingKey, true);
}

bool Settings::change (const std::function<void (juce::PropertySet&)>& changeIt)
{
    if (file == juce::File())
        return false;

    const ScopedSettingsLock lock;

    if (! lock.locked || file.getParentDirectory().createDirectory().failed())
        return false;

    // Read again, so what another instance (or the other plug-in) wrote since stays.
    juce::PropertiesFile properties (file, fileOptions());
    changeIt (properties);
    return properties.save();
}

bool Settings::setLastCheck (const juce::String& productId, juce::int64 timeMs)
{
    return change ([&] (juce::PropertySet& p) { p.setValue (key (productId, "lastCheck"), juce::String (timeMs)); });
}

bool Settings::setLastRelease (const juce::String& productId, const Release& release)
{
    return change ([&] (juce::PropertySet& p)
    {
        p.setValue (key (productId, "latestVersion"), release.version);
        p.setValue (key (productId, "product"), release.product);
        p.setValue (key (productId, "downloadUrl"), release.downloadUrl);
        p.setValue (key (productId, "downloadUrlMac"), release.downloadUrlMac);
        p.setValue (key (productId, "notesUrl"), release.notesUrl);
        p.setValue (key (productId, "message"), release.message);
    });
}

bool Settings::setDismissedVersion (const juce::String& productId, const juce::String& version)
{
    return change ([&] (juce::PropertySet& p) { p.setValue (key (productId, "dismissedVersion"), version); });
}

bool Settings::setCheckingEnabled (bool enabled)
{
    return change ([&] (juce::PropertySet& p) { p.setValue (checkingKey, enabled); });
}

//==============================================================================
void Cancel::cancel()
{
    const juce::ScopedLock sl (lock);
    cancelled = true;

    // Run under the lock, so the fetcher cannot destroy what it refers to meanwhile.
    if (abortAction != nullptr)
        abortAction();

    event.signal();
}

bool Cancel::wait (int milliseconds) const
{
    event.wait (static_cast<double> (milliseconds));
    return isCancelled();
}

bool Cancel::setAbortAction (std::function<void()> action)
{
    const juce::ScopedLock sl (lock);

    if (cancelled)
        return false;

    abortAction = std::move (action);
    return true;
}

void Cancel::clearAbortAction()
{
    const juce::ScopedLock sl (lock);
    abortAction = nullptr;
}

//==============================================================================
namespace
{
    class HttpsFetcher final : public Fetcher
    {
    public:
        std::optional<juce::String> get (const juce::URL& url, int timeoutMs, Cancel& cancel) override
        {
            // A plain GET of the URL: no headers but Accept, no cookies, nothing about the computer.
            juce::WebInputStream stream (url, false);
            stream.withExtraHeaders ("Accept: application/json")
                  .withConnectionTimeout (timeoutMs)
                  .withNumRedirectsToFollow (3);

            // WebInputStream::cancel() may be called from another thread: it stops connect() and read().
            if (! cancel.setAbortAction ([&stream] { stream.cancel(); }))
                return std::nullopt;

            const auto deadline = juce::Time::getMillisecondCounter() + static_cast<juce::uint32> (juce::jmax (0, timeoutMs));
            std::optional<juce::String> body;

            if (stream.connect (nullptr) && ! stream.isError() && stream.getStatusCode() == 200)
            {
                juce::MemoryOutputStream received;
                char buffer[4096];
                auto tooLong = false;

                while (! cancel.isCancelled())
                {
                    if (juce::Time::getMillisecondCounter() > deadline || received.getDataSize() > static_cast<size_t> (maxReplyBytes))
                    {
                        tooLong = true;
                        break;
                    }

                    const auto numRead = stream.read (buffer, static_cast<int> (sizeof (buffer)));

                    if (numRead <= 0)
                        break;

                    received.write (buffer, static_cast<size_t> (numRead));
                }

                const auto* bytes = static_cast<const char*> (received.getData());
                const auto numBytes = static_cast<int> (received.getDataSize());

                // (An answer cut short is caught by the JSON parser: it is not a whole object.)
                if (! tooLong && numBytes > 0 && juce::CharPointer_UTF8::isValidString (bytes, numBytes))
                    body = juce::String::fromUTF8 (bytes, numBytes);
            }

            cancel.clearAbortAction();

            if (cancel.isCancelled())
                return std::nullopt;

            return body;
        }
    };
} // namespace

std::shared_ptr<Fetcher> makeHttpsFetcher()
{
    return std::make_shared<HttpsFetcher>();
}

} // namespace anymeans::update
