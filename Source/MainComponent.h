#pragma once

#include "TrackerEngine.h"
#include "PatternEditor.h"
#include "SliceEditor.h"
#include "Widgets.h"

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

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

private:
    TrackerEngine& engine;
    TrackerLookAndFeel lookAndFeel;

    juce::TextButton playButton { "PLAY" }, playRowButton { "PLAY ROW" }, stopButton { "STOP" },
                     editButton { "EDIT" }, clearButton { "CLEAR" },
                     loadButton { "LOAD SAMPLE" }, sliceButton { "SLICE" }, audioButton { "AUDIO/MIDI" },
                     trackButton { "TRACK" }, midiOutButton { "MIDI OUT" }, instrumentButton { "VST" };

    ValueBox bpmBox      { "BPM",      20, 999, 125, 1, 10 };
    ValueBox lengthBox   { "LENGTH",    1, Pattern::maxLength, Pattern::defaultLength, 1, 16 };
    ValueBox octaveBox   { "OCTAVE",    0, 8, 4, 1, 1 };
    ValueBox stepBox     { "EDITSTEP",  0, 16, 1, 1, 4 };
    ValueBox velocityBox { "VELOCITY",  0, 0x7f, 0x7f, 1, 0x10 };

    InfoBox trackBox { "TRACK" }, statusBox { "STATUS" };

    PatternEditor patternEditor;
    SliceEditor sliceEditor;
    std::shared_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> titleArea, footerArea;

    int currentTrack() const                        { return patternEditor.getCursorTrack(); }

    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override  { syncFromEditor(); }
    void syncFromEditor();
    void loadSampleFile (int track, const juce::File&);
    void browseForSample (int track);
    void showTrackMenu (int track);
    void showMidiOutMenu();
    void showInstrumentMenu (int track);
    void addInstrumentItems (juce::PopupMenu&, int track);
    void loadInstrument (int track, const juce::PluginDescription&);
    void restorePatternFocus();
};

} // namespace lt
