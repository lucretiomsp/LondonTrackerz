#pragma once

#include "TrackerEngine.h"
#include "PatternEditor.h"
#include "Widgets.h"

namespace lt
{

class MainComponent  : public juce::Component,
                       public juce::FileDragAndDropTarget,
                       private juce::Timer
{
public:
    MainComponent (TrackerEngine&);
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

private:
    TrackerEngine& engine;
    TrackerLookAndFeel lookAndFeel;

    juce::TextButton playButton { "PLAY" }, playRowButton { "PLAY ROW" }, stopButton { "STOP" },
                     editButton { "EDIT" }, clearButton { "CLEAR" },
                     loadButton { "LOAD SAMPLE" }, audioButton { "AUDIO/MIDI" };

    ValueBox bpmBox      { "BPM",      20, 999, 125, 1, 10 };
    ValueBox lengthBox   { "LENGTH",    1, Pattern::maxLength, Pattern::defaultLength, 1, 16 };
    ValueBox octaveBox   { "OCTAVE",    0, 8, 4, 1, 1 };
    ValueBox stepBox     { "EDITSTEP",  0, 16, 1, 1, 4 };
    ValueBox velocityBox { "VELOCITY",  0, 0xffff, 0xffff, 0x100, 0x1000 };

    InfoBox sampleBox { "SAMPLE" }, statusBox { "STATUS" }, midiBox { "MIDI" };

    PatternEditor patternEditor;
    std::shared_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> titleArea, footerArea;

    void timerCallback() override;
    void syncFromEditor();
    void loadSampleFile (const juce::File&);
    void browseForSample();
};

} // namespace lt
