#include "LicenseTestSupport.h"
#include "TestFramework.h"
#include "UpdateTestSupport.h"

#include "ui/ShellExport.h"

#include <juce_events/juce_events.h>

int main (int argc, char* argv[])
{
   #if JUCE_LINUX || JUCE_BSD
    // The key focus tests put the editor in a real window on the (virtual) display. As a
    // standalone app JUCE installs X error handlers that tolerate a display without a window
    // manager (Xlib's own would end the process). No application object is created.
    juce::JUCEApplicationBase::createInstance = [] () -> juce::JUCEApplicationBase* { return nullptr; };
   #endif

    // Every plug-in instance the tests make is activated, in a folder of the runner's own,
    // unless a test says otherwise: none reads the user's real licence file or reaches the
    // real server (see LicenseTestSupport.h).
    licensetest::installRunnerLicensing();

    // And none makes an update check unless a test gives it a fake to check against (see
    // UpdateTestSupport.h): none reaches the store or touches the user's settings file.
    updatetest::installRunnerUpdates();

    // The release build sets ARTFREQ_NO_UPDATE_CHECK=1 for the whole job (pluginval opens the
    // plug-ins' windows). The tests check against fakes only and set the variable themselves
    // where they test it, so it is cleared for them while they run.
    const updatetest::ScopedEnvironmentVariable noSwitch (anymeans::update::DISABLE_VARIABLE, "");

    // A bounce dragged out is kept in the Music folder: here, in a folder of the runner's own.
    const auto keptBounces = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                 .getNonexistentChildFile ("ArtFreqKeptBouncesTest", {}, false);
    artfreq::ui::shell::ExportPanel::setKeptBounceFolderForTesting (keptBounces);

    const auto result = test::runAll (argc, argv);

    artfreq::ui::shell::ExportPanel::setKeptBounceFolderForTesting ({});
    keptBounces.deleteRecursively();
    updatetest::removeRunnerUpdates();
    licensetest::removeRunnerLicensing();
    return result;
}
