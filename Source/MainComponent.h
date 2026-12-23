#pragma once

#include "TrackerEngine.h"
#include "PatternEditor.h"
#include "SliceEditor.h"
#include "MixerView.h"
#include "Widgets.h"
#include "HelpWindow.h"
#include "PatternBankBar.h"
#include "MidiInputHandler.h"
#include "ProjectFile.h"
#include "MidiExport.h"
#include "AudioMidiSettings.h"
#include "SamplePreview.h"

namespace lt
{

class MainComponent  : public juce::Component,
                       public juce::FileDragAndDropTarget,
                       public juce::MenuBarModel,
                       public juce::TooltipClient,
                       private juce::Timer,
                       private juce::ChangeListener
{
public:
    MainComponent (TrackerEngine&);
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override          { updateWindowTitle(); }

    //==============================================================================
    // Project (.ltproj) - see ProjectFile.h
    void newProject();                              ///< asks to save changes first
    void openProject();                             ///< file browser, asks to save changes first
    /** "Send to Tracker" from MiniDaw: loads the audio file into track 1 and auto-slices it. */
    void importLoop (const juce::File&, int numSlices = 16);
    void openProjectFile (const juce::File&);       ///< asks to save changes first
    /** Saves to the current file (or asks for one); onDone (true) once it's written. */
    void saveProject (std::function<void (bool saved)> onDone = {});
    void saveProjectAs (std::function<void (bool saved)> onDone = {});
    /** File > Export MIDI...: asks for the patterns and repetitions, then for the file. */
    void exportMidi();

    /** Runs `then` right away if nothing changed since the last save/load, else asks
        Save / Don't Save / Cancel first (Cancel: `then` never runs). */
    void askToSaveChanges (std::function<void()> then);
    bool hasUnsavedChanges();

    const juce::File& getProjectFile() const noexcept   { return projectFile; }

    /** Load / save without asking anything (also used by the self-tests). */
    ProjectFile::LoadResult loadProjectFile (const juce::File&);
    juce::String writeProjectFile (const juce::File&);   ///< returns an error or {}

    // MenuBarModel (the macOS menu bar)
    juce::StringArray getMenuBarNames() override    { return { "File" }; }
    juce::PopupMenu getMenuForIndex (int, const juce::String&) override;
    void menuItemSelected (int, int) override;

    /** What fills the main area: the pattern, the SLICE screen or the MIXER. */
    enum class View { pattern, slice, mixer };
    void showView (View);
    View getView() const noexcept                   { return view; }

    /** Swap the pattern view for the SLICE screen (and back). */
    void showSliceScreen (bool shouldShow)          { showView (shouldShow ? View::slice : View::pattern); }
    /** Swap the pattern view for the MIXER (and back). */
    void showMixer (bool shouldShow)                { showView (shouldShow ? View::mixer : View::pattern); }
    SliceEditor& getSliceEditor() noexcept          { return sliceEditor; }
    MixerView& getMixerView() noexcept              { return mixerView; }
    PatternEditor& getPatternEditor() noexcept      { return patternEditor; }
    MidiInputHandler& getMidiInput() noexcept       { return midiInput; }

    /** Show (or bring to front) the help window. */
    void showHelp();
    bool keyPressed (const juce::KeyPress&) override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

private:
    TrackerEngine& engine;
    TrackerLookAndFeel lookAndFeel;

    juce::TextButton playButton { "PLAY" }, playRowButton { "PLAY ROW" }, stopButton { "STOP" },
                     editButton { "EDIT" }, clearButton { "CLEAR" }, duplicateButton { "DUPLICATE" },
                     loadButton { "LOAD SAMPLE" }, sliceButton { "SLICE/REPITCH" }, audioButton { "AUDIO/MIDI" },
                     trackButton { "TRACK" }, instrumentButton { "INSTR" },
                     fxButton { "FX" }, mixerButton { "MIXER" }, scaleButton { "SCALE OFF" },
                     recButton { "REC" }, liveButton { "LIVE REC" }, takeButton { "TAKE SAMPLE" };

    ValueBox bpmBox      { "BPM",      20, 999, 136, 1, 10 };
    ValueBox lengthBox   { "LENGTH",    1, Pattern::maxLength, Pattern::defaultLength, 1, 16 };
    ValueBox swingBox    { "SWING",     Pattern::noSwing, Pattern::maxSwing, Pattern::noSwing, 1, 4 };
    ValueBox octaveBox   { "OCTAVE",    0, 8, 3, 1, 1 };
    ValueBox velocityBox { "VELOCITY",  0, 0x7f, 0x7f, 1, 0x10 };

    InfoBox trackBox { "TRACK" }, statusBox { "STATUS" };

    PatternBankBar bankBar;

    /** Toggle button drawn as a metronome. */
    struct MetronomeButton  : public juce::Button
    {
        MetronomeButton()  : juce::Button ("metronome") { setClickingTogglesState (true); setWantsKeyboardFocus (false); }

        void paintButton (juce::Graphics& g, bool, bool down) override
        {
            auto r = getLocalBounds();
            const bool on = getToggleState();
            g.setColour (on ? Palette::valueBg : Palette::panel);
            g.fillRect (r);
            drawAmigaBevel (g, r, on || down, 1);

            auto b = r.toFloat().reduced (5.0f, 3.0f);
            const auto col = on ? Palette::accent : Palette::panelText;
            g.setColour (col);

            // body: a trapezoid
            juce::Path body;
            body.startNewSubPath (b.getCentreX() - b.getWidth() * 0.18f, b.getY());
            body.lineTo (b.getCentreX() + b.getWidth() * 0.18f, b.getY());
            body.lineTo (b.getRight(), b.getBottom());
            body.lineTo (b.getX(), b.getBottom());
            body.closeSubPath();
            g.strokePath (body, juce::PathStrokeType (1.3f));

            // pendulum + weight
            const float px = b.getCentreX(), py = b.getBottom() - 2.0f;
            const float tx = px + b.getWidth() * (on ? 0.22f : 0.12f), ty = b.getY() + 1.0f;
            g.drawLine (px, py, tx, ty, 1.3f);
            const float wx = px + (tx - px) * 0.6f, wy = py + (ty - py) * 0.6f;
            g.fillRect (wx - 2.0f, wy - 1.5f, 4.0f, 3.0f);
        }
    } metronomeButton;
    PatternEditor patternEditor;
    SliceEditor sliceEditor;
    MixerView mixerView;
    View view = View::pattern;
    std::unique_ptr<SamplePreview> samplePreview;   // in the LOAD SAMPLE file window: must outlive the chooser
    std::shared_ptr<juce::FileChooser> chooser;
    std::unique_ptr<HelpWindow> helpWindow;
    std::unique_ptr<juce::TooltipWindow> tooltipWindow;
    MidiInputHandler midiInput;   // after the editors: its callbacks use them

    juce::Rectangle<int> titleArea, footerArea, versionArea, logoArea, titleTextArea;

    juce::File projectFile;          // empty = never saved ("Untitled")
    juce::String savedFingerprint;   // project state (without audio data) at the last save / load / new
    bool saveChangesDialogOpen = false;
    juce::File projectAwaitingPlugins;   // opened while the plugin auto-scan runs: loaded when it ends
    juce::ScopedMessageBox pluginScanWaitBox;
    bool recRightClick = false;      // the REC button's current click is a right-click (menu)
    bool liveRightClick = false;     // same for the LIVE button (overdub / replace menu)
    static constexpr int lengthUndoId = 1;
    static constexpr int swingUndoId = 2;
    static constexpr const char* recNameKey = "londonTrackerRecName", *recBitsKey = "londonTrackerRecBits",
                                 *recRateKey = "londonTrackerRecRate", *recStereoKey = "londonTrackerRecStereo",
                                 *recMultiKey = "londonTrackerRecMultitrack";
    static constexpr const char* recFolderKey = "londonTrackerRecFolder";   // PropertiesFile: REC takes folder   // PatternEditor::performUndoable mergeId of LENGTH box changes

    juce::String getProjectName() const;
    juce::String computeFingerprint();
    void showAlert (const juce::String& title, const juce::String& message);
    void loadProjectAndReport (const juce::File&);
    void loadProjectWhenPluginsReady (const juce::File&);
    void markSaved();
    void updateWindowTitle();
    juce::ValueTree createEditorState() const;
    void restoreEditorState (const juce::ValueTree&);

    int currentTrack() const                        { return patternEditor.getCursorTrack(); }

    void timerCallback() override;
    void toggleSampleTake();
    juce::String takeStatus;
    juce::uint32 takeStatusUntil = 0;
    bool capsLockState = false;   // last seen OS Caps Lock flag (macOS)
    void mouseDown (const juce::MouseEvent&) override;
    juce::String getTooltip() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override  { syncFromEditor(); }
    void syncFromEditor();
    bool loadSampleFile (int track, const juce::File&);   ///< false: failed (the error is shown)
    void browseForSample (int track);
    void showTrackMenu (int track);
    void showAudioSettings();   ///< AUDIO/MIDI dialog: MIDI OUT port, MIDI IN, audio device
    void showScaleMenu();       ///< SCALE button: root + scale lock for typed / MIDI IN notes
    void showRecordMenu();      ///< right-click REC: reveal the last take, takes folder
    void updateRecButton();
    void showLiveMenu();        ///< right-click LIVE: overdub / replace
    void showInstrumentMenu (int track);
    void addInstrumentItems (juce::PopupMenu&, int track);
    void loadInstrument (int track, const juce::PluginDescription&);
    // Insert FX menus: track 0..numChannels-1, or -1 = the master bus
    void showEffectsMenu (int track);
    void showEffectsMenu (int track, int slot, juce::Rectangle<int> screenArea);   ///< slot -1 = all slots
    void addEffectItems (juce::PopupMenu&, int track);
    juce::PopupMenu createEffectSlotMenu (int track, int slot, const juce::String& header = {});
    void loadEffect (int track, int slot, const juce::PluginDescription&);
    void showLoadInstrumentList (int track);    ///< Cmd+I: the plugin list straight away
    void showLoadEffectList (int track);        ///< Cmd+F: the plugin list for the first empty FX slot
    void showError (const juce::String&);

    /** Scanned plugins grouped in one submenu per manufacturer (+ "Scan for plugins..."). */
    juce::PopupMenu createPluginMenu (const juce::Array<juce::PluginDescription>&, const juce::String& currentName,
                                      std::function<void (const juce::PluginDescription&)> onPick);
    void restorePatternFocus();
};

} // namespace lt
