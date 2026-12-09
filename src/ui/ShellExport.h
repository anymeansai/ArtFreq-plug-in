#pragma once

// The footer's Export column: "Bounce WAV" renders one pass of the drawing on a background
// thread; the result is offered as a chip to drag into the DAW, and as "Save..." (an async file
// chooser). From then on the file follows the drawing: each change renders a new file of its
// own a moment later. See docs/DESIGN.md, "Footer".
//
// In ArtFreq FX, Carve and Stencil change the song, which only the DAW has: the column then says
// "Bounce the track in your DAW" instead. In the Draw modes it bounces the drawing's sines.

#include "PluginProcessor.h"
#include "ShellControls.h"
#include "Widgets.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>
#include <optional>
#include <vector>

namespace artfreq::ui::shell
{

class ExportPanel final : public juce::Component
{
public:
    explicit ExportPanel (ArtFreqProcessor& processor);
    ~ExportPanel() override;

    /** How long the drawing, length, tempo and level must stay as they are before the file is
        rendered again: long enough that a drag or a run of typing renders once, at the end. */
    static constexpr int updateDelayMilliseconds = 400;

    /** Where bounces go: <temp>/ArtFreq. Every bounce is a file of its own there, named after
        the drawing and the time (see reserveBounceFile), so no later bounce, from this instance
        or another, ever replaces a file that was handed out. */
    static juce::File getBounceFolder();

    /** Where a bounce goes when it is dragged out: <Music>/ArtFreq/Bounces (~/Music on a Mac, the
        Music folder on Windows). A DAW such as Ableton Live or FL Studio plays a dropped file from
        where it lies, so a dragged bounce must outlive the temporary folder, which is swept (and
        on macOS also cleared by the system). Nothing here is ever deleted by ArtFreq. */
    static juce::File getKeptBounceFolder();

    /** For test code and tools only: where dragged bounces are kept instead (an empty File goes
        back to the real folder). Shipping plug-ins never call it. */
    static void setKeptBounceFolderForTesting (const juce::File& folder);

    /** The newest finished bounce (none before the first). It may be of an older drawing:
        getFileToHandOut() says whether it is current. */
    juce::File getBounceFile() const;

    /** The file the chip hands out: the bounce if it is of what is drawn right now (checked
        first, so an edit a moment ago counts), else none. */
    juce::File getFileToHandOut();

    /** What a drag of the chip hands out: the file getFileToHandOut() gives, moved first into
        getKeptBounceFolder() (under a name of its own there), so it stays where the DAW finds it.
        From then on the panel never deletes it. Dragged again, the same file. If it cannot be
        moved, the file stays in the temporary folder and is handed out from there. */
    juce::File handOutForDrag();

    /** "Bounce WAV": renders the current drawing to a new file in the background, and from now
        on (until the panel goes) renders again by itself after every change. */
    void startBounce();

    /** True while a render is running. */
    bool isBouncing() const noexcept;

    /** True once "Bounce WAV" has been pressed: the file follows the drawing from then on. */
    bool isFollowing() const noexcept;

    /** True while the newest bounce matches what is drawn now (plan, length, level, sample
        rate): false from the moment of an edit until the new file is in. */
    bool hasCurrentFile() const;

    /** What the chip says: the file's name when it is current, "Updating..." while a new one is
        on its way, "Nothing drawn" for an empty drawing; empty while the button shows. */
    juce::String getChipText() const;

    /** The file the running render writes (it exists, empty, from the start: the name is
        reserved), or none. */
    juce::File getRenderingFile() const;

    /** Copies the bounce to `target`: now if it is current, else as soon as the update that is
        on its way is ready. What "Save..." does with the chosen file. */
    void saveTo (const juce::File& target);

    /** Picks up a finished render, notices changes to the drawing (the chip then shows
        "Updating..."), and starts the next render once they settle. The editor calls this from
        its timer. */
    void refresh();

    /** For the snapshot tool and tests: blocks until the running bounce (if any) has finished,
        then refreshes. Returns false on timeout. */
    bool waitForBounce (int timeoutMilliseconds);

    /** The last error, empty if the last bounce worked. */
    juce::String getLastError() const;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class Chip;
    struct Job;

    /** What a file is rendered from: if any of it changes, the file no longer matches. */
    struct Take
    {
        uint64_t planVersion = 0;   // 0: no settled plan
        double seconds = 0.0;
        float gain = 0.0f;
        double sampleRate = 0.0;

        bool sameAs (const Take& other) const noexcept;
    };

    enum class Look
    {
        button,     // "Bounce WAV" (or "Rendering..." for the first file, or after an error)
        ready,      // the chip with the current file
        updating,   // the chip waiting for the next file
        empty       // the chip with nothing to export
    };

    Take takeFor (const ArtPlan& plan) const;
    void startRender (std::shared_ptr<const ArtPlan> plan, const Take& take);
    void stopRender();
    void collectFinishedRenders();
    void finishPendingSave();
    bool isOnShow() const;
    void updateLook();
    juce::String hintText() const;
    void chooseSaveTarget();
    void discardBounceFile();

    ArtFreqProcessor& processor;
    IconButton bounceButton;
    std::unique_ptr<Chip> chip;
    ShellButton saveButton { "Save..." };
    std::unique_ptr<juce::FileChooser> chooser;

    std::unique_ptr<Job> job;                       // the render in progress
    std::vector<std::unique_ptr<Job>> stopping;     // renders told to stop, until their threads end

    // The newest finished file, what it was rendered from, and whether it was dragged out (a
    // DAW may then be reading it where it is, so it is never deleted from here: it was moved
    // into the kept folder, which nothing sweeps).
    juce::File bounceFile;
    Take bounceTake;
    bool bounceDraggedOut = false;

    bool following = false;           // "Bounce WAV" was pressed: keep the file up to date
    bool fileReady = false;           // bounceFile is of what is drawn now
    bool settledSilent = false;       // the drawing is settled and empty
    std::optional<Take> failedTake;   // not tried again by itself (it would fail again)
    Take lastSeen;                    // the drawing as the last refresh saw it
    juce::uint32 lastChange = 0;      // when it last changed (ms counter)
    juce::File pendingSave;           // "Save..." chosen while an update was on its way

    Look look = Look::button;
    juce::String lastError;           // of the last render (the button shows again)
    juce::String saveError;           // of the last "Save..." (the chip stays)
    juce::String shownHint;
    float shownProgress = -1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExportPanel)
};

} // namespace artfreq::ui::shell
