#include "MainComponent.h"

namespace lt
{

MainComponent::MainComponent (TrackerEngine& e)
    : engine (e), patternEditor (e)
{
    setLookAndFeel (&lookAndFeel);

    for (auto* b : { &playButton, &playRowButton, &stopButton, &editButton, &clearButton, &loadButton, &audioButton })
    {
        b->setWantsKeyboardFocus (false);
        b->setMouseClickGrabsKeyboardFocus (false);
        addAndMakeVisible (b);
    }

    for (auto* v : { &bpmBox, &lengthBox, &octaveBox, &stepBox, &velocityBox })
        addAndMakeVisible (v);

    for (auto* i : { &sampleBox, &statusBox, &midiBox })
        addAndMakeVisible (i);

    addAndMakeVisible (patternEditor);

    // --- transport
    playButton.onClick    = [this] { engine.play (0); syncFromEditor(); };
    playRowButton.onClick = [this] { engine.play (patternEditor.getCursorRow()); syncFromEditor(); };
    stopButton.onClick    = [this] { engine.stop(); syncFromEditor(); };
    editButton.onClick    = [this] { patternEditor.setEditMode (! patternEditor.isEditMode()); syncFromEditor(); };
    clearButton.onClick   = [this] { engine.getPattern().clear(); };
    loadButton.onClick    = [this] { browseForSample(); };
    audioButton.onClick   = [this] { engine.showAudioSettings(); };

    // --- values
    bpmBox.setValue ((int) engine.getBpm(), juce::dontSendNotification);
    bpmBox.onValueChange = [this] (int v) { engine.setBpm (v); };

    lengthBox.formatter = [] (int v) { return juce::String (v).paddedLeft ('0', 3); };
    lengthBox.onValueChange = [this] (int v) { engine.getPattern().setLength (v); };

    octaveBox.onValueChange = [this] (int v) { patternEditor.setOctave (v); };
    stepBox.onValueChange   = [this] (int v) { patternEditor.setEditStep (v); };

    // MIDI 2.0 velocity: 16-bit, shown as 4 hex digits like in the pattern
    velocityBox.formatter = [] (int v) { return juce::String::toHexString (v).toUpperCase().paddedLeft ('0', 4); };
    velocityBox.parser    = [] (const juce::String& s) { return s.trim().getHexValue32(); };
    velocityBox.onValueChange = [this] (int v) { patternEditor.setDefaultVelocity ((uint16_t) v); };

    patternEditor.onStateChange = [this] { syncFromEditor(); };

    midiBox.setText ("2.0 UMP  GRP 1  CH 1  16-BIT VEL");
    midiBox.setTextColour (Palette::accent);
    sampleBox.setText (engine.getSampleName());

    for (auto* i : { &sampleBox, &statusBox, &midiBox })
        i->setLabelWidth (72);

    setSize (1060, 720);
    syncFromEditor();
    startTimerHz (15);

    juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<PatternEditor> (&patternEditor)]
    {
        if (sp != nullptr)
            sp->grabKeyboardFocus();
    });
}

MainComponent::~MainComponent()
{
    setLookAndFeel (nullptr);
}

//==============================================================================
void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (Palette::panel);

    // Title strip
    drawPanel (g, titleArea);
    g.setFont (trackerFont (18.0f));
    g.setColour (Palette::panelText);
    g.drawText ("LONDONTRACKER", titleArea.reduced (10, 0), juce::Justification::centredLeft);
    g.setFont (trackerFont (13.0f));
    g.drawText ("v0.1  -  TRACKTION ENGINE  -  MIDI 2.0", titleArea.reduced (10, 0), juce::Justification::centredRight);

    // Footer: key help
    drawPanel (g, footerArea);
    g.setFont (trackerFont (12.0f, false));
    g.setColour (Palette::panelText);
    g.drawFittedText ("SPACE play/stop   RET play from row   ESC edit on/off   F1/F2 octave   Z..M / Q..P notes   1 note-off   "
                      "0-F velocity   DEL clear   INS/Cmd+I insert   Shift+BKSP delete row   Cmd+Up/Dn transpose",
                      footerArea.reduced (8, 2), juce::Justification::centred, 2);
}

void MainComponent::resized()
{
    auto r = getLocalBounds();
    titleArea = r.removeFromTop (30);
    footerArea = r.removeFromBottom (36);

    auto controls = r.removeFromTop (3 * 30 + 8).reduced (4);
    const int rowH = 30;

    // Column 1: transport buttons (ProTracker keeps them stacked on the left)
    auto col1 = controls.removeFromLeft (220);
    {
        auto row = col1.removeFromTop (rowH);
        playButton.setBounds (row.removeFromLeft (row.getWidth() / 2).reduced (1));
        playRowButton.setBounds (row.reduced (1));
        row = col1.removeFromTop (rowH);
        stopButton.setBounds (row.removeFromLeft (row.getWidth() / 2).reduced (1));
        editButton.setBounds (row.reduced (1));
        row = col1.removeFromTop (rowH);
        clearButton.setBounds (row.removeFromLeft (row.getWidth() / 2).reduced (1));
        audioButton.setBounds (row.reduced (1));
    }

    controls.removeFromLeft (4);

    // Column 2: values
    auto col2 = controls.removeFromLeft (230);
    bpmBox.setBounds (col2.removeFromTop (rowH).reduced (1));
    lengthBox.setBounds (col2.removeFromTop (rowH).reduced (1));
    octaveBox.setBounds (col2.removeFromTop (rowH).reduced (1));

    controls.removeFromLeft (4);

    auto col3 = controls.removeFromLeft (230);
    stepBox.setBounds (col3.removeFromTop (rowH).reduced (1));
    velocityBox.setBounds (col3.removeFromTop (rowH).reduced (1));
    loadButton.setBounds (col3.removeFromTop (rowH).reduced (1));

    controls.removeFromLeft (4);

    // Column 4: info
    sampleBox.setBounds (controls.removeFromTop (rowH).reduced (1));
    statusBox.setBounds (controls.removeFromTop (rowH).reduced (1));
    midiBox.setBounds (controls.removeFromTop (rowH).reduced (1));

    patternEditor.setBounds (r.reduced (4, 2));
}

//==============================================================================
void MainComponent::syncFromEditor()
{
    octaveBox.setValue (patternEditor.getOctave(), juce::dontSendNotification);
    editButton.setToggleState (patternEditor.isEditMode(), juce::dontSendNotification);
    playButton.setToggleState (engine.isPlaying(), juce::dontSendNotification);
    timerCallback();
}

void MainComponent::timerCallback()
{
    const auto row = engine.getPlayingRow();
    const auto length = engine.getPattern().getLength();

    if (row >= 0)
    {
        statusBox.setText ("PLAYING  " + juce::String (row).paddedLeft ('0', 3) + "/" + juce::String (length).paddedLeft ('0', 3));
        statusBox.setTextColour (juce::Colour (0xff66ff66));
    }
    else
    {
        statusBox.setText (patternEditor.isEditMode() ? "STOPPED  EDIT" : "STOPPED");
        statusBox.setTextColour (patternEditor.isEditMode() ? juce::Colour (0xffff7777) : Palette::valueText);
    }

    playButton.setToggleState (engine.isPlaying(), juce::dontSendNotification);
}

//==============================================================================
void MainComponent::browseForSample()
{
    chooser = std::make_shared<juce::FileChooser> ("Load a sample...",
                                                   juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                   engine.getEngine().getAudioFileFormatManager().readFormatManager.getWildcardForAllFormats());

    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              if (fc.getResult().existsAsFile())
                                  loadSampleFile (fc.getResult());

                              patternEditor.grabKeyboardFocus();
                          });
}

void MainComponent::loadSampleFile (const juce::File& f)
{
    const auto error = engine.loadSample (f);

    if (error.isNotEmpty())
    {
        sampleBox.setText ("ERROR: " + error);
        sampleBox.setTextColour (juce::Colour (0xffff6666));
        return;
    }

    sampleBox.setText (engine.getSampleName());
    sampleBox.setTextColour (Palette::valueText);
}

bool MainComponent::isInterestedInFileDrag (const juce::StringArray& files)
{
    const auto& fm = engine.getEngine().getAudioFileFormatManager().readFormatManager;

    for (auto& f : files)
        if (fm.findFormatForFileExtension (juce::File (f).getFileExtension()) != nullptr)
            return true;

    return false;
}

void MainComponent::filesDropped (const juce::StringArray& files, int, int)
{
    if (! files.isEmpty())
        loadSampleFile (juce::File (files[0]));
}

} // namespace lt
