#pragma once

#include "TrackerEngine.h"
#include "PatternEditor.h"
#include "SliceEditor.h"
#include "Widgets.h"
#include "HelpWindow.h"
#include "PatternBankBar.h"
#include "MidiInputHandler.h"

namespace lt
{

class MainComponent  : public juce::Component,
                       public juce::FileDragAndDropTarget,
                       private juce::Timer,
                       private juce::ChangeListener
{
public:
    MainComponent (TrackerEngine&);
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    /** Swap the pattern view for the SLICE screen (and back). */
    void showSliceScreen (bool);
    SliceEditor& getSliceEditor() noexcept          { return sliceEditor; }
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
                     editButton { "EDIT" }, clearButton { "CLEAR" },
                     loadButton { "LOAD SAMPLE" }, sliceButton { "SLICE" }, audioButton { "AUDIO/MIDI" },
                     trackButton { "TRACK" }, midiOutButton { "MIDI OUT" }, midiInButton { "MIDI IN" }, instrumentButton { "INSTR" },
                     fxButton { "FX" }, helpButton { "HELP" };

    ValueBox bpmBox      { "BPM",      20, 999, 136, 1, 10 };
    ValueBox lengthBox   { "LENGTH",    1, Pattern::maxLength, Pattern::defaultLength, 1, 16 };
    ValueBox octaveBox   { "OCTAVE",    0, 8, 3, 1, 1 };
    ValueBox stepBox     { "EDITSTEP",  0, 16, 1, 1, 4 };
    ValueBox velocityBox { "VELOCITY",  0, 0x7f, 0x7f, 1, 0x10 };

    InfoBox trackBox { "TRACK" }, statusBox { "STATUS" };

    PatternBankBar bankBar;
    PatternEditor patternEditor;
    SliceEditor sliceEditor;
    std::shared_ptr<juce::FileChooser> chooser;
    std::unique_ptr<HelpWindow> helpWindow;
    MidiInputHandler midiInput;   // after the editors: its callbacks use them

    juce::Rectangle<int> titleArea, footerArea, versionArea;

    int currentTrack() const                        { return patternEditor.getCursorTrack(); }

    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override  { syncFromEditor(); }
    void syncFromEditor();
    void loadSampleFile (int track, const juce::File&);
    void browseForSample (int track);
    void showTrackMenu (int track);
    void showMidiOutMenu();
    void showMidiInMenu();
    void showInstrumentMenu (int track);
    void addInstrumentItems (juce::PopupMenu&, int track);
    void loadInstrument (int track, const juce::PluginDescription&);
    void showEffectsMenu (int track);
    void addEffectItems (juce::PopupMenu&, int track);
    void loadEffect (int track, int slot, const juce::PluginDescription&);
    void showError (const juce::String&);

    /** Scanned plugins grouped in one submenu per manufacturer (+ "Scan for plugins..."). */
    juce::PopupMenu createPluginMenu (const juce::Array<juce::PluginDescription>&, const juce::String& currentName,
                                      std::function<void (const juce::PluginDescription&)> onPick);
    void restorePatternFocus();
};

} // namespace lt
