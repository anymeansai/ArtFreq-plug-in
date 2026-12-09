// The update check's parts (src/update/): versions, the server's answer, the settings file, and the
// checker's schedule (once a day, what an earlier check found, dismissals, failures, the switch in
// the environment), against a fake fetcher and a clock of the test's own. Nothing here reaches the
// network. The notice in the editors is tested in UpdateUiTests.cpp.

#include "TestFramework.h"
#include "UpdateTestSupport.h"
#include "WaitFor.h"

#include "update/UpdateCheck.h"
#include "update/UpdateChecker.h"

#include <juce_data_structures/juce_data_structures.h>

#include <iostream>
#include <iterator>

using namespace anymeans::update;
using namespace updatetest;

namespace
{

constexpr juce::int64 hourMs = 60 * 60 * 1000;

bool parsesAs (const juce::String& text, int major, int minor, int patch)
{
    const auto version = parseVersion (text);
    return version.has_value() && version->major == major && version->minor == minor && version->patch == patch;
}

UpdateChecker::Product artFreq()   { return { productArtFreq, "ArtFreq", "0.11.0" }; }

/** A checker started, waited for until it has looked (and finished any request it made). */
std::unique_ptr<UpdateChecker> startedChecker (const TestUpdates& updates, UpdateChecker::Product product = artFreq())
{
    auto checker = std::make_unique<UpdateChecker> (std::move (product), updates.environment);
    checker->start();
    testwait::pumpUntil ([&] { return checker->hasBegun() && ! checker->isRequestInProgress(); });
    return checker;
}

} // namespace

//==============================================================================
ARTFREQ_TEST (updateVersionsAreComparedAsNumbers)
{
    CHECK (parsesAs ("0.10.2", 0, 10, 2));
    CHECK (parsesAs (" 0.11.0 ", 0, 11, 0));
    CHECK (parsesAs ("v1.2", 1, 2, 0));          // a "v", missing parts
    CHECK (parsesAs ("V3", 3, 0, 0));
    CHECK (parsesAs ("1.4.0-beta.1", 1, 4, 0));  // a suffix and a build are not compared
    CHECK (parsesAs ("1.4.0+42", 1, 4, 0));
    CHECK (parsesAs ("v2.0.1-rc.1+build.7", 2, 0, 1));
    CHECK (parsesAs ("010.02.0003", 10, 2, 3));

    for (const auto* garbage : { "", " ", "v", "abc", "1.a", "1..2", "1.2.3.4", "-1.2", "1.2.", ".1", "1 2",
                                 "1234567890.0", "one.two", "0x10", "1,2,3", "null" })
        CHECK_MSG (! parseVersion (garbage).has_value(), juce::String ("not a version: \"") + garbage + "\"");

    // Newer and older in each part; 0.10.2 is newer than 0.9.9 (numbers, not text).
    CHECK (isNewerVersion ("0.10.2", "0.9.9"));
    CHECK (! isNewerVersion ("0.9.9", "0.10.2"));
    CHECK (isNewerVersion ("1.0.0", "0.99.99"));
    CHECK (! isNewerVersion ("0.99.99", "1.0.0"));
    CHECK (isNewerVersion ("0.12.0", "0.11.9"));
    CHECK (! isNewerVersion ("0.11.9", "0.12.0"));
    CHECK (isNewerVersion ("0.11.1", "0.11.0"));
    CHECK (! isNewerVersion ("0.11.0", "0.11.1"));

    // The same version, however it is written, is not newer.
    CHECK (! isNewerVersion ("0.11.0", "0.11.0"));
    CHECK (! isNewerVersion ("0.11", "0.11.0"));
    CHECK (! isNewerVersion ("v0.11.0", "0.11.0"));
    CHECK (! isNewerVersion ("0.11.0-beta", "0.11.0"));
    CHECK (! isNewerVersion ("0.11.0+7", "0.11.0"));
    CHECK (isNewerVersion ("v0.12", "0.11.0"));
    CHECK (isNewerVersion ("0.12.0-beta", "0.11.0"));
    CHECK (isSameVersion ("v0.12", "0.12.0") && isSameVersion ("0.12.0-rc", "0.12.0") && ! isSameVersion ("0.12.1", "0.12.0"));

    // Garbage on either side is never an update.
    CHECK (! isNewerVersion ("banana", "0.11.0"));
    CHECK (! isNewerVersion ("", "0.11.0"));
    CHECK (! isNewerVersion ("99.0.0", "garbage"));
    CHECK (! isNewerVersion ("1.2.3.4", "0.11.0"));

    CHECK (compareVersions ({ 1, 2, 3 }, { 1, 2, 3 }) == 0);
    CHECK (compareVersions ({ 1, 2, 3 }, { 1, 3, 0 }) < 0);
    CHECK (compareVersions ({ 2, 0, 0 }, { 1, 9, 9 }) > 0);

    // This build's own version is one.
    CHECK (parseVersion (ARTFREQ_VERSION_STRING).has_value());
}

ARTFREQ_TEST (updateTheServersAnswerIsRead)
{
    // The example from the server's documentation.
    {
        const auto release = parseReply (exampleReply);
        CHECK (release.has_value());

        if (release.has_value())
        {
            CHECK (release->product == "ArtFreq");
            CHECK (release->version == "0.10.2");
            CHECK (release->downloadUrl == "https://downloads.anymeansaudio.com/ArtFreq-0.10.2-Windows.exe");
            CHECK (release->downloadUrlMac == "https://dl.anymeansaudio.com/ArtFreq-0.10.2-macOS.pkg");
            CHECK (release->notesUrl == "https://anymeansaudio.com/artfreq");
            CHECK (release->message.isEmpty());
            CHECK (noticeText (*release, "ArtFreq FX") == "ArtFreq 0.10.2 is available");
        }
    }

    // latestVersion null: nothing released, which is an answer (no update), not a failure.
    {
        const auto release = parseReply (replyFor ({}));
        CHECK (release.has_value() && release->version.isEmpty());
        CHECK (release.has_value() && ! isNewerVersion (release->version, "0.11.0"));
    }

    // The message: shown as it is when there is one; null, empty or only spaces is none.
    {
        const auto withMessage = parseReply (replyFor ("0.12.0", "ArtFreq", "\"ArtFreq 0.12.0: new brushes\""));
        CHECK (withMessage.has_value() && withMessage->message == "ArtFreq 0.12.0: new brushes");
        CHECK (withMessage.has_value() && noticeText (*withMessage, "ArtFreq") == "ArtFreq 0.12.0: new brushes");

        for (const auto* none : { "null", "\"\"", "\"   \"" })
        {
            const auto release = parseReply (replyFor ("0.12.0", "ArtFreq", none));
            CHECK (release.has_value() && release->message.isEmpty());
            CHECK (release.has_value() && noticeText (*release, "ArtFreq") == "ArtFreq 0.12.0 is available");
        }

        // One line on screen: line breaks and control characters go, a long message is cut.
        const auto multiLine = parseReply (replyFor ("0.12.0", "ArtFreq", "\"New:\\n\\tbrushes\\r\\n and more\""));
        CHECK (multiLine.has_value() && multiLine->message == "New: brushes and more");

        const auto longMessage = parseReply (replyFor ("0.12.0", "ArtFreq", "\"" + juce::String::repeatedString ("word ", 100) + "\""));
        CHECK (longMessage.has_value() && longMessage->message.length() <= 160);
    }

    // The product named by the server, else the plug-in's own name.
    {
        const auto pro = parseReply (replyFor ("0.12.0", "ArtFreq Pro"));
        CHECK (pro.has_value() && noticeText (*pro, "ArtFreq FX") == "ArtFreq Pro 0.12.0 is available");

        const auto unnamed = parseReply (replyFor ("0.12.0", {}));
        CHECK (unnamed.has_value() && unnamed->product.isEmpty() && noticeText (*unnamed, "ArtFreq FX") == "ArtFreq FX 0.12.0 is available");
    }

    // ok must be true.
    CHECK (! parseReply (R"({"ok": false, "latestVersion": "0.12.0"})").has_value());
    CHECK (! parseReply (R"({"ok": false, "error": "unknown product"})").has_value());
    CHECK (! parseReply (R"({"latestVersion": "0.12.0"})").has_value());
    CHECK (! parseReply (R"({"ok": "true", "latestVersion": "0.12.0"})").has_value());
    CHECK (! parseReply (R"({"ok": 1, "latestVersion": "0.12.0"})").has_value());

    // latestVersion: required, a version or null.
    CHECK (! parseReply (R"({"ok": true})").has_value());
    CHECK (! parseReply (R"({"ok": true, "latestVersion": 12})").has_value());
    CHECK (! parseReply (R"({"ok": true, "latestVersion": "banana"})").has_value());
    CHECK (! parseReply (R"({"ok": true, "latestVersion": ""})").has_value());
    CHECK (! parseReply (R"({"ok": true, "latestVersion": ["0.12.0"]})").has_value());
    CHECK (parseReply (R"({"ok": true, "latestVersion": "0.12.0"})").has_value());

    // Not JSON, or not an object.
    for (const auto* bad : { "", "{", "not json", "<html>Sign in to the Wi-Fi</html>", "[1, 2]", "\"0.12.0\"", "null",
                             "{\"ok\": true, \"latestVersion\": \"0.12.0\"", "{\"ok\": true \"latestVersion\": \"0.12.0\"}" })
        CHECK_MSG (! parseReply (bad).has_value(), juce::String ("not an answer: ") + bad);

    CHECK (! parseReply (juce::String::repeatedString ("[", 5000)).has_value());   // nested far too deep

    // Extra fields are ignored.
    {
        const auto release = parseReply (R"({"ok": true, "latestVersion": "0.12.0", "releasedAt": "2026-12-01", "sizes": {"mac": 1, "win": [2, 3]}, "notesUrl": "https://anymeansaudio.com/artfreq"})");
        CHECK (release.has_value() && release->version == "0.12.0" && release->notesUrl == "https://anymeansaudio.com/artfreq");
    }

    // Only http(s) URLs are kept.
    for (const auto* url : { "ftp://downloads.anymeansaudio.com/ArtFreq.exe", "javascript:alert(1)", "file:///etc/passwd",
                             "https://", "http//anymeansaudio.com", "https://anymeans audio.com/x", "anymeansaudio.com/artfreq",
                             "data:text/html,hi", "https://anymeansaudio.com/\"quoted\"", "\\\\server\\share\\ArtFreq.exe" })
    {
        const auto json = juce::JSON::toString (juce::var (juce::String (url)));
        const auto release = parseReply ("{\"ok\": true, \"latestVersion\": \"0.12.0\", \"downloadUrl\": " + json
                                         + ", \"downloadUrlMac\": " + json + ", \"notesUrl\": " + json + "}");
        CHECK_MSG (release.has_value() && release->downloadUrl.isEmpty() && release->downloadUrlMac.isEmpty() && release->notesUrl.isEmpty(),
                   juce::String ("refused: ") + url);
        CHECK (! isWebUrl (url));
    }

    CHECK (isWebUrl ("https://anymeansaudio.com/artfreq") && isWebUrl ("http://anymeansaudio.com") && isWebUrl ("HTTPS://AnyMeansAudio.com/x?y=1"));

    // What Download opens: the platform's download, else nothing (no Download button).
    {
        const auto release = *parseReply (exampleReply);
        CHECK (downloadUrlFor (release, Platform::mac) == release.downloadUrlMac);
        CHECK (downloadUrlFor (release, Platform::windows) == release.downloadUrl);
        CHECK (downloadUrlFor (release, Platform::linux) == release.downloadUrl);

        auto noMac = release;
        noMac.downloadUrlMac.clear();
        CHECK (downloadUrlFor (noMac, Platform::mac).isEmpty());
        CHECK (downloadUrlFor (noMac, Platform::windows) == release.downloadUrl);

        auto notesOnly = noMac;
        notesOnly.downloadUrl.clear();
        CHECK (downloadUrlFor (notesOnly, Platform::windows).isEmpty());

        auto nothing = notesOnly;
        nothing.notesUrl = "javascript:alert(1)";   // (as if from a hand-edited settings file)
        CHECK (downloadUrlFor (nothing, Platform::mac).isEmpty() && downloadUrlFor (nothing, Platform::windows).isEmpty());

        CHECK (downloadUrlFor (release, currentPlatform()) == (currentPlatform() == Platform::mac ? release.downloadUrlMac : release.downloadUrl));
    }
}

ARTFREQ_TEST (updateSettingsAreKeptPerProduct)
{
    const UpdateFolder folder;
    const auto file = folder.folder.getChildFile ("AnyMeans").getChildFile ("ArtFreq").getChildFile ("Settings.settings");
    Settings settings (file);

    // Nothing yet: never checked, nothing dismissed, nothing found, checking on; nothing written.
    const auto empty = settings.read (productArtFreq);
    CHECK (empty.lastCheckMs == 0 && empty.dismissedVersion.isEmpty() && ! empty.lastRelease.has_value());
    CHECK (settings.isCheckingEnabled());
    CHECK (! file.exists());

    // Written at once (the folders made), each product apart.
    const auto release = *parseReply (exampleReply);
    CHECK (settings.setLastCheck (productArtFreq, 1234567890123));
    CHECK (settings.setLastRelease (productArtFreq, release));
    CHECK (settings.setDismissedVersion (productPro, "0.10.1"));
    CHECK (file.existsAsFile());

    const Settings again (file);
    const auto artFreqState = again.read (productArtFreq);
    const auto proState = again.read (productPro);
    CHECK (artFreqState.lastCheckMs == 1234567890123 && artFreqState.dismissedVersion.isEmpty());
    CHECK (artFreqState.lastRelease.has_value() && *artFreqState.lastRelease == release);
    CHECK (proState.lastCheckMs == 0 && proState.dismissedVersion == "0.10.1" && ! proState.lastRelease.has_value());

    // A change by another instance (another Settings on the same file) is kept by the next one's.
    Settings other (file);
    CHECK (other.setDismissedVersion (productArtFreq, "0.10.2"));
    CHECK (settings.setLastCheck (productPro, 42));
    CHECK (Settings (file).read (productArtFreq).dismissedVersion == "0.10.2" && Settings (file).read (productPro).lastCheckMs == 42);

    // The switch, in the same file.
    CHECK (settings.setCheckingEnabled (false) && ! Settings (file).isCheckingEnabled());
    CHECK (settings.setCheckingEnabled (true) && Settings (file).isCheckingEnabled());

    // A URL edited into the file by hand that is not http(s) is not used.
    {
        juce::PropertiesFile::Options options;
        options.storageFormat = juce::PropertiesFile::storeAsXML;
        juce::PropertiesFile edited (file, options);
        edited.setValue ("update." + juce::String (productArtFreq) + ".downloadUrlMac", "file:///Applications/Calculator.app");
        CHECK (edited.save());
        const auto read = Settings (file).read (productArtFreq);
        CHECK (read.lastRelease.has_value() && read.lastRelease->downloadUrlMac.isEmpty() && read.lastRelease->downloadUrl == release.downloadUrl);
    }

    // No file: nothing read, nothing written.
    Settings none ({});
    CHECK (! none.setLastCheck (productArtFreq, 1) && none.read (productArtFreq).lastCheckMs == 0 && none.isCheckingEnabled());

    // The real file's place: the user's application data, under AnyMeans/ArtFreq.
    const auto real = Settings::defaultFile();
    CHECK (real.getFileName() == "Settings.settings" && real.getParentDirectory().getFileName() == "ArtFreq"
           && real.getParentDirectory().getParentDirectory().getFileName() == "AnyMeans");
}

ARTFREQ_TEST (updateChecksAtMostOnceADay)
{
    TestUpdates updates;
    updates.fetcher->answer (replyFor ("99.1.0"));

    // The first time: asked, and the answer remembered with the time of the check.
    const auto start = updates.time->load();
    {
        const auto checker = startedChecker (updates);
        CHECK (checker->hasBegun() && ! checker->isRequestInProgress());
        CHECK (updates.fetcher->getNumRequests() == 1);
        CHECK (checker->getNotice().has_value() && checker->getNotice()->text == "ArtFreq 99.1.0 is available");
        CHECK (checker->getNotice().has_value() && checker->getNotice()->url == platformDownloadUrl());

        const auto state = updates.settings().read (productArtFreq);
        CHECK (state.lastCheckMs == start);
        CHECK (state.lastRelease.has_value() && state.lastRelease->version == "99.1.0" && state.lastRelease->downloadUrlMac == macUrl);
    }

    // The request carries the product ID and nothing else.
    CHECK (updates.fetcher->getUrls() == juce::StringArray { juce::String (VERSION_ENDPOINT) + "?product=" + productArtFreq });

    // 23 hours later: not asked again, but what was found shows at once.
    updates.fetcher->answer (replyFor ("99.2.0"));
    updates.advance (23 * hourMs);
    {
        const auto checker = startedChecker (updates);
        CHECK (checker->hasBegun() && updates.fetcher->getNumRequests() == 1);
        CHECK (checker->getNotice().has_value() && checker->getNotice()->version == "99.1.0");
    }

    // A day after the check: asked again, and the newer answer shows.
    updates.advance (hourMs);
    {
        const auto checker = startedChecker (updates);
        CHECK (updates.fetcher->getNumRequests() == 2);
        CHECK (checker->getNotice().has_value() && checker->getNotice()->version == "99.2.0");
        CHECK (updates.settings().read (productArtFreq).lastCheckMs == start + 24 * hourMs);
    }

    // A clock set back by more than a day does not stop the checks.
    updates.advance (-3 * 24 * hourMs);
    {
        const auto checker = startedChecker (updates);
        CHECK (updates.fetcher->getNumRequests() == 3);
    }

    // Each product has its own day: ArtFreq Pro's check is not ArtFreq's.
    {
        const auto checker = startedChecker (updates, { productPro, "ArtFreq FX", "0.11.0" });
        CHECK (updates.fetcher->getNumRequests() == 4);
        CHECK (updates.fetcher->getUrls()[3] == juce::String (VERSION_ENDPOINT) + "?product=" + productPro);
        CHECK (checker->getNotice().has_value() && checker->getNotice()->text == "ArtFreq 99.2.0 is available");
    }
}

ARTFREQ_TEST (updateNoticeFollowsTheVersionsAndDismissals)
{
    TestUpdates updates;

    // Older and the same version: no notice. Nothing released (null): none either.
    for (const auto* version : { "0.10.9", "0.11.0", "v0.11", "0.11.0-hotfix", "" })
    {
        updates.fetcher->answer (replyFor (version));
        updates.advance (25 * hourMs);
        const auto checker = startedChecker (updates);
        CHECK_MSG (! checker->getNotice().has_value() && updates.settings().read (productArtFreq).lastRelease.has_value(),
                   juce::String ("no notice for ") + version);
    }

    // A newer one: a notice, until it is dismissed.
    updates.fetcher->answer (replyFor ("0.12.0"));
    updates.advance (25 * hourMs);
    {
        auto checker = startedChecker (updates);
        auto changes = 0;
        checker->onNoticeChanged = [&] { ++changes; };
        CHECK (checker->getNotice().has_value() && checker->getNotice()->version == "0.12.0");

        // Download opens the platform's URL, and the notice stays.
        checker->openDownload();
        CHECK (updates.openedUrls() == juce::StringArray { platformDownloadUrl() });
        CHECK (checker->getNotice().has_value() && changes == 0);

        checker->dismiss();
        CHECK (! checker->getNotice().has_value() && changes == 1);
        CHECK (updates.settings().read (productArtFreq).dismissedVersion == "0.12.0");

        checker->openDownload();   // (nothing to open any more)
        CHECK (updates.openedUrls().size() == 1);
    }

    // The dismissed version never shows again: not from what was remembered, nor asked again.
    {
        const auto checker = startedChecker (updates);
        CHECK (checker->hasBegun() && ! checker->getNotice().has_value());
    }

    updates.advance (25 * hourMs);
    {
        const auto requests = updates.fetcher->getNumRequests();
        const auto checker = startedChecker (updates);
        CHECK (updates.fetcher->getNumRequests() == requests + 1 && ! checker->getNotice().has_value());
    }

    // A newer one does.
    updates.fetcher->answer (replyFor ("0.12.1"));
    updates.advance (25 * hourMs);
    {
        const auto checker = startedChecker (updates);
        CHECK (checker->getNotice().has_value() && checker->getNotice()->version == "0.12.1");
    }

    // An answer without any URL: a notice without Download.
    updates.fetcher->answer (R"({"ok": true, "latestVersion": "0.13.0", "downloadUrl": "ftp://x/y"})");
    updates.advance (25 * hourMs);
    {
        const auto checker = startedChecker (updates);
        CHECK (checker->getNotice().has_value() && checker->getNotice()->url.isEmpty()
               && checker->getNotice()->text == "ArtFreq 0.13.0 is available");
        checker->openDownload();
        CHECK (updates.openedUrls().size() == 1);
    }
}

ARTFREQ_TEST (updateFailuresChangeNothing)
{
    TestUpdates updates;

    // Nothing found before: a failure shows nothing and remembers no answer.
    const std::optional<juce::String> failures[] = {
        std::nullopt,                                        // offline, a timeout, a status other than 200
        juce::String ("<html>Sign in to the Wi-Fi</html>"),  // not JSON
        juce::String (R"({"ok": false, "error": "unknown product"})"),
        juce::String (R"({"ok": true})"),                    // latestVersion missing
        juce::String (R"({"ok": true, "latestVersion": "soon"})"),
        juce::String (R"({"ok": true, "latestVersion": "99.1.0")"),   // cut short
    };

    for (const auto& failure : failures)
    {
        updates.fetcher->answer (failure);
        updates.advance (25 * hourMs);
        const auto checker = startedChecker (updates);
        CHECK (checker->hasBegun() && ! checker->getNotice().has_value());
        CHECK (! updates.settings().read (productArtFreq).lastRelease.has_value());
    }

    CHECK (updates.fetcher->getNumRequests() == static_cast<int> (std::size (failures)));

    // A request that runs into its timeout is one too.
    updates.environment.timeoutMs = 100;
    updates.fetcher->answer (replyFor ("99.1.0"), 100);
    updates.advance (25 * hourMs);
    {
        const auto checker = startedChecker (updates);
        CHECK (! checker->getNotice().has_value() && ! updates.settings().read (productArtFreq).lastRelease.has_value());
    }

    updates.environment.timeoutMs = REQUEST_TIMEOUT_MS;

    // Something found before: failures leave it as it was, and its notice showing.
    updates.fetcher->answer (replyFor ("99.1.0"));
    updates.advance (25 * hourMs);
    startedChecker (updates);
    const auto found = updates.settings().read (productArtFreq).lastRelease;
    CHECK (found.has_value() && found->version == "99.1.0");

    for (const auto& failure : failures)
    {
        updates.fetcher->answer (failure);
        updates.advance (25 * hourMs);
        const auto checker = startedChecker (updates);
        CHECK (checker->getNotice().has_value() && checker->getNotice()->version == "99.1.0");
        CHECK (updates.settings().read (productArtFreq).lastRelease == found);
    }
}

ARTFREQ_TEST (updateCheckCanBeTurnedOff)
{
    TestUpdates updates;
    updates.fetcher->answer (replyFor ("99.1.0"));

    // Something found before, so a checker that showed anything would show it.
    CHECK (updates.settings().setLastRelease (productArtFreq, *parseReply (replyFor ("99.1.0"))));

    // ARTFREQ_NO_UPDATE_CHECK=1: no request, no notice, nothing written.
    {
        const ScopedEnvironmentVariable variable (DISABLE_VARIABLE, "1");
        CHECK (isDisabledByEnvironment());
        const auto checker = startedChecker (updates);
        CHECK (checker->hasBegun() && updates.fetcher->getNumRequests() == 0 && ! checker->getNotice().has_value());
        CHECK (updates.settings().read (productArtFreq).lastCheckMs == 0);
    }

    // Any other value does not turn it off.
    {
        const ScopedEnvironmentVariable variable (DISABLE_VARIABLE, "0");
        CHECK (! isDisabledByEnvironment());
    }

    // checkForUpdates = 0 in the settings file: the same.
    CHECK (updates.settings().setCheckingEnabled (false));
    {
        const auto checker = startedChecker (updates);
        CHECK (checker->hasBegun() && updates.fetcher->getNumRequests() == 0 && ! checker->getNotice().has_value());
    }

    CHECK (updates.settings().setCheckingEnabled (true));

    // Outside the plug-ins the default environment, untouched by a test, is off; so is the runner's.
    {
        const auto runner = UpdateChecker::defaultEnvironment();
        CHECK (! runner.enabled);
        UpdateChecker::setDefaultEnvironmentForTesting (std::nullopt);
        CHECK (! UpdateChecker::defaultEnvironment().enabled);
        installRunnerUpdates();
    }

    // An environment that is off never begins, while one that is on, started at the same moment,
    // checks.
    {
        auto off = updates.environment;
        off.enabled = false;
        UpdateChecker quiet (artFreq(), off);
        quiet.start();

        const auto checker = startedChecker (updates);
        CHECK (updates.fetcher->getNumRequests() == 1 && checker->getNotice().has_value());
        CHECK (! quiet.hasBegun() && ! quiet.getNotice().has_value());
    }
}

ARTFREQ_TEST (updateProductIsChosenAsEachCheckBegins)
{
    // A checker whose product can change (ArtFreq's follows the key it is activated with): each
    // check asks about the product chosen as it begins, and the day, what was found and the
    // dismissal stay per product.
    TestUpdates updates;
    juce::String chosen (productArtFreq);
    UpdateChecker checker (artFreq(), updates.environment);
    checker.chooseProductId = [&chosen] { return chosen; };

    auto requests = 0;
    const auto checkNow = [&]
    {
        ++requests;
        CHECK (checker.setCheckingEnabled (true));   // as the switch in Settings: a check a moment later
        CHECK_EVENTUALLY (updates.fetcher->getNumRequests() == requests && ! checker.isRequestInProgress());
    };
    const auto lastUrl = [&] { return updates.fetcher->getUrls()[requests - 1]; };
    const auto urlFor = [] (const char* product) { return juce::String (VERSION_ENDPOINT) + "?product=" + product; };

    // ArtFreq: its notice.
    updates.fetcher->answer (replyFor ("99.1.0"));
    checkNow();
    CHECK (lastUrl() == urlFor (productArtFreq) && checker.getProduct().id == productArtFreq);
    CHECK (checker.getNotice().has_value() && checker.getNotice()->version == "99.1.0");

    // ArtFreq Pro from the next check on (asked at once: its day is its own). ArtFreq's notice goes,
    // even with the store not answering: it was not about this product.
    chosen = productPro;
    updates.fetcher->answer (std::nullopt);
    checkNow();
    CHECK (lastUrl() == urlFor (productPro) && checker.getProduct().id == productPro);
    CHECK (! checker.getNotice().has_value());
    CHECK (updates.settings().read (productPro).lastCheckMs == updates.time->load());
    CHECK (updates.settings().read (productArtFreq).lastRelease.has_value());

    // A day later ArtFreq Pro's answer shows, and its x dismisses it for ArtFreq Pro only.
    updates.advance (25 * hourMs);
    updates.fetcher->answer (replyFor ("99.2.0", "ArtFreq Pro"));
    checkNow();
    CHECK (lastUrl() == urlFor (productPro));
    CHECK (checker.getNotice().has_value() && checker.getNotice()->text == "ArtFreq Pro 99.2.0 is available");
    checker.dismiss();
    CHECK (updates.settings().read (productPro).dismissedVersion == "99.2.0");
    CHECK (updates.settings().read (productArtFreq).dismissedVersion.isEmpty());

    // Back to ArtFreq (offline): what was found for it shows again, undismissed.
    chosen = productArtFreq;
    updates.fetcher->answer (std::nullopt);
    checkNow();
    CHECK (lastUrl() == urlFor (productArtFreq) && checker.getProduct().id == productArtFreq);
    CHECK (checker.getNotice().has_value() && checker.getNotice()->version == "99.1.0");

    // An empty choice keeps the product it has.
    chosen = {};
    updates.advance (25 * hourMs);
    checkNow();
    CHECK (lastUrl() == urlFor (productArtFreq) && checker.getProduct().id == productArtFreq);
}

ARTFREQ_TEST (updateCheckerStopsItsRequestWhenItGoes)
{
    TestUpdates updates;
    updates.fetcher->answer (replyFor ("99.1.0"), 60000);   // an answer that takes far longer than the timeout

    auto checker = std::make_unique<UpdateChecker> (artFreq(), updates.environment);
    checker->start();
    CHECK_EVENTUALLY (updates.fetcher->getNumRequests() == 1 && checker->isRequestInProgress());

    // Gone mid-request: at once (the request is stopped), and its answer never arrives anywhere.
    const auto before = juce::Time::getMillisecondCounterHiRes();
    checker.reset();
    const auto took = juce::Time::getMillisecondCounterHiRes() - before;
    CHECK_MSG (took < 1000.0, "the checker went in " + juce::String (took, 0) + " ms");
    CHECK (testwait::pumpPosted());
    CHECK (! updates.settings().read (productArtFreq).lastRelease.has_value());
}

ARTFREQ_TEST (updateReadsTheLiveStoreReply)
{
    // The store's real answer, fetched by the release build (never by the tests themselves) into
    // the file ARTFREQ_LIVE_VERSION_REPLY names: the plug-in must read it as an answer, with a
    // version it can compare and only web links. Without the variable there is nothing to read.
    const auto path = juce::SystemStats::getEnvironmentVariable ("ARTFREQ_LIVE_VERSION_REPLY", {});

    if (path.isEmpty())
    {
        std::cout << "    (not run here: the release build sets ARTFREQ_LIVE_VERSION_REPLY to the store's answer)" << std::endl;
        return;
    }

    const auto body = juce::File (path).loadFileAsString();
    std::cout << "    store answer: " << body.substring (0, 400) << std::endl;
    const auto release = parseReply (body);
    CHECK (release.has_value());

    if (! release.has_value())
        return;

    // Nothing released yet is an answer too; otherwise the version must compare.
    if (release->version.isNotEmpty())
        CHECK (parseVersion (release->version).has_value());

    for (const auto* url : { &release->downloadUrl, &release->downloadUrlMac, &release->notesUrl })
        CHECK (url->isEmpty() || isWebUrl (*url));
}
