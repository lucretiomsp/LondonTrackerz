#include "MainComponent.h"
#include "CmajorSupport.h"

#if JUCE_MAC
 // Declared by hand: <CoreGraphics/CoreGraphics.h> clashes with juce::Point (MacTypes.h).
 extern "C" uint64_t CGEventSourceFlagsState (int32_t stateID);
 static bool isCapsLockOn()
 {
     return (CGEventSourceFlagsState (0 /* kCGEventSourceStateCombinedSessionState */) & 0x10000 /* kCGEventFlagMaskAlphaShift */) != 0;
 }
#endif

namespace lt
{

MainComponent::MainComponent (TrackerEngine& e)
    : engine (e), bankBar (e), patternEditor (e), sliceEditor (e), mixerView (e),
      midiInput (&e.getEngine().getPropertyStorage().getPropertiesFile())
{
    setLookAndFeel (&lookAndFeel);
    // Popup menus (and other top-level windows) don't inherit a component's LAF — they use the default one.
    juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
    tooltipWindow = std::make_unique<juce::TooltipWindow> (this, 500);

    for (auto* b : { &playButton, &playRowButton, &stopButton, &editButton, &clearButton, &duplicateButton, &loadButton,
                     &sliceButton, &audioButton, &trackButton, &instrumentButton, &fxButton, &mixerButton, &scaleButton, &recButton, &liveButton, &takeButton })
    {
        b->setWantsKeyboardFocus (false);
        b->setMouseClickGrabsKeyboardFocus (false);
        addAndMakeVisible (b);
    }

    for (auto* v : { &bpmBox, &lengthBox, &swingBox, &octaveBox, &velocityBox })
        addAndMakeVisible (v);

    for (auto* i : { &trackBox, &statusBox })
    {
        i->setLabelWidth (72);
        addAndMakeVisible (i);
    }

    addAndMakeVisible (bankBar);
    addAndMakeVisible (metronomeButton);
    metronomeButton.setTooltip ("Metronome (4/4 click at the song tempo while playing)");
    metronomeButton.onClick = [this] { engine.setMetronome (metronomeButton.getToggleState()); restorePatternFocus(); };
    addAndMakeVisible (patternEditor);
    addChildComponent (sliceEditor);
    addChildComponent (mixerView);

    // --- transport
    // (these take the keyboard back from a plugin window, so the note keys play right away)
    playButton.onClick    = [this] { engine.play (0); syncFromEditor(); restorePatternFocus(); };
    playRowButton.onClick = [this] { engine.play (patternEditor.getCursorRow()); syncFromEditor(); restorePatternFocus(); };
    stopButton.onClick    = [this] { engine.stop(); syncFromEditor(); restorePatternFocus(); };
    recButton.setTooltip ("Record the master output to a WAV file, or every track to its own file - click for stereo mix / multitrack, file name, format and arming");
    recButton.onClick     = [this]
    {
        recRightClick = false;
        showRecordMenu();
    };
    liveButton.onClick    = [this]
    {
        if (std::exchange (liveRightClick, false))
            return showLiveMenu();

        patternEditor.setLiveArmed (! patternEditor.isLiveArmed());
        syncFromEditor();
        restorePatternFocus();
    };
    editButton.onClick    = [this] { patternEditor.setEditMode (! patternEditor.isEditMode()); syncFromEditor(); restorePatternFocus(); };
    clearButton.onClick   = [this] { patternEditor.performUndoable ([this] { engine.getPattern().clear(); }, engine.getCurrentPattern()); };
    duplicateButton.onClick = [this]
    {
        // 32 rows -> 64: the pattern followed by a copy of itself (one undo step)
        patternEditor.performUndoable ([this] { engine.getPattern().duplicate(); }, engine.getCurrentPattern());
        syncFromEditor();
    };
    loadButton.onClick    = [this] { browseForSample (currentTrack()); };
    audioButton.onClick   = [this] { showAudioSettings(); };
    sliceButton.onClick   = [this] { showView (view == View::slice ? View::pattern : View::slice); };
    takeButton.onClick    = [this] { toggleSampleTake(); };
    takeButton.setTooltip ("Record the audio input into the current sampler track (press again to stop)");
    mixerButton.onClick   = [this] { showView (view == View::mixer ? View::pattern : View::mixer); };
    sliceButton.setTooltip ("Slice, repitch and edit the sample of the current track (Cmd+R: rows / slice)");
    liveButton.setTooltip ("Live recording on / off (Cmd+L); right-click: overdub / replace");
    loadButton.setTooltip ("Load a sample into the current track");
    instrumentButton.setTooltip ("Load an instrument (VST3 / AU / Cmajor patch) into the current track");
    fxButton.setTooltip ("Load an effect (VST3 / AU / Cmajor patch) on the current track");
    mixerButton.setTooltip ("Mixer: levels, pan and master effects (F3)");
    sliceEditor.onClose   = [this] { showSliceScreen (false); };
    sliceEditor.onNoteKey = [this] (const juce::KeyPress& k) { return patternEditor.handleNoteKey (k, false); };
    sliceEditor.onNoteKeyRelease = [this] (bool force) { patternEditor.releaseNoteKey (force); };
    trackButton.onClick   = [this] { showTrackMenu (currentTrack()); };
    instrumentButton.onClick = [this] { showInstrumentMenu (currentTrack()); };
    fxButton.onClick         = [this] { showEffectsMenu (currentTrack()); };
    scaleButton.onClick      = [this] { showScaleMenu(); };

    // --- mixer
    mixerView.onClose       = [this] { showView (View::pattern); };
    mixerView.onSelectTrack = [this] (int track) { patternEditor.setCursorTrack (track); syncFromEditor(); };
    mixerView.onTrackMenu   = [this] (int track) { showTrackMenu (track); };
    mixerView.onEffectsMenu = [this] (int track, int slot, juce::Rectangle<int> area) { showEffectsMenu (track, slot, area); };
    mixerView.onPatternEdit = [this] (const std::function<void()>& f) { patternEditor.performUndoable (f, engine.getCurrentPattern()); };

    // --- values
    bpmBox.setValue (static_cast<int> (engine.getBpm()), juce::dontSendNotification);
    bpmBox.onValueChange = [this] (int v) { engine.setBpm (v); };

    lengthBox.formatter = [] (int v) { return juce::String (v).paddedLeft ('0', 3); };
    lengthBox.onValueChange = [this] (int v)
    {
        // a drag on the box = one undo step
        patternEditor.performUndoable ([this, v] { engine.getPattern().setLength (v); }, engine.getCurrentPattern(), lengthUndoId);
    };

    // Swing (MPC style, per pattern): 50% straight .. 70%, the odd rows come late
    lengthBox.setLabelWidth (66);
    swingBox.setLabelWidth (54);
    swingBox.formatter = [] (int v) { return juce::String (v) + "%"; };
    swingBox.parser    = [] (const juce::String& s) { return s.retainCharacters ("0123456789").getIntValue(); };
    swingBox.onValueChange = [this] (int v)
    {
        patternEditor.performUndoable ([this, v] { engine.getPattern().setSwing (v); }, engine.getCurrentPattern(), swingUndoId);
    };

    octaveBox.onValueChange = [this] (int v) { patternEditor.setOctave (v); };

    // Velocity 00-7F, hex like in the pattern (upscaled to 16-bit on the MIDI 2.0 wire)
    velocityBox.formatter = [] (int v) { return hex2 (v); };
    velocityBox.parser    = [] (const juce::String& s) { return s.trim().getHexValue32(); };
    velocityBox.onValueChange = [this] (int v) { patternEditor.setDefaultVelocity (v); };

    bankBar.performEdit = [this] (int index, const std::function<void()>& edit)
    {
        patternEditor.performUndoable (edit, index);
        syncFromEditor();   // LENGTH box (a pasted pattern brings its own length)
    };

    bankBar.onRandom = [this] (int index, int style)
    {
        patternEditor.performUndoable ([this, index, style]
        {
            if (style < 0)  patternEditor.randomFillSelection (36, 72, index);
            else            patternEditor.randomFillStyle (style, index);
        }, index);
        syncFromEditor();
    };

    patternEditor.preKeyHandler = [this] (const juce::KeyPress& k) { return bankBar.handleClipboardKey (k); };
    patternEditor.onStateChange = [this] { syncFromEditor(); };
    patternEditor.onTrackHeaderClicked = [this] (int track) { showTrackMenu (track); };
    patternEditor.onScopeClicked = [this] (int) { showView (View::slice); };

    // --- keys typed in a plugin window: SPACE = play / stop, note keys play that window's track
    // (written only by live recording: EDIT mode never writes from another window)
    engine.onPluginWindowKey = [this] (int track, const juce::KeyPress& k)
    {
        if (k == juce::KeyPress (juce::KeyPress::spaceKey))
        {
            patternEditor.togglePlay (false);
            return true;
        }

        const auto mods = k.getModifiers();

        if (mods.isCommandDown() || mods.isCtrlDown() || mods.isAltDown()
             || ! juce::CharacterFunctions::isLetterOrDigit (k.getTextCharacter()))
            return false;

        if (track >= 0)
            patternEditor.setCursorTrack (track);

        bool handled = false;
        patternEditor.performUndoable ([&] { handled = patternEditor.handleNoteKey (k, patternEditor.isLiveRecording()); },
                                       engine.getCurrentPattern());
        return handled;
    };
    engine.onPluginWindowKeyRelease = [this] (bool force) { patternEditor.releaseNoteKey (force); };

    // --- MIDI keyboard: notes go to the cursor's track (only written while the pattern view is up)
    midiInput.onNoteOn  = [this] (int note, int velocity) { patternEditor.midiNoteOn (note, velocity, patternEditor.isVisible()); };
    midiInput.onNoteOff = [this] (int note) { patternEditor.midiNoteOff (note); };

    // Controllers drive mapped plugin parameters (and feed MIDI learn in the plugin windows)
    midiInput.onControllerRealtime = [&e = engine] (int cc, int value) { e.handleLiveCC (cc, value); };
    midiInput.onController = [this] (int cc, int value)
    {
        if (engine.onLearnCC)
            engine.onLearnCC (cc);

        if (patternEditor.isVisible())
            patternEditor.midiControl (cc, value);   // live recording (PLAY + EDIT)
    };
    midiInput.setExcludedName (engine.getMidiOutputPortName());
    midiInput.refresh();

    recButton.addMouseListener (this, false);   // mouseDown: tells a right-click from a click
    liveButton.addMouseListener (this, false);

    // REC takes folder (a machine setting, like the MIDI ports)
    if (auto* props = &engine.getEngine().getPropertyStorage().getPropertiesFile())
        if (auto saved = props->getValue (recFolderKey); saved.isNotEmpty() && juce::File::isAbsolutePath (saved))
            engine.getRecorder().setFolder (juce::File (saved));

    // REC OUT format
    if (auto* props = &engine.getEngine().getPropertyStorage().getPropertiesFile())
    {
        auto f = engine.getRecorder().getFormat();
        f.fileName   = props->getValue (recNameKey, f.fileName);
        f.bitsPerSample = props->getIntValue (recBitsKey, f.bitsPerSample);
        f.sampleRate = props->getIntValue (recRateKey, f.sampleRate);
        f.stereo     = props->getBoolValue (recStereoKey, f.stereo);
        f.multitrack = props->getBoolValue (recMultiKey, f.multitrack);

        if (! std::any_of (std::begin (lt::OutputRecorder::sampleRates), std::end (lt::OutputRecorder::sampleRates),
                           [&] (int r) { return r == f.sampleRate; }))
            f.sampleRate = 44100;

        engine.getRecorder().setFormat (f);
    }

    engine.addChangeListener (this);
    engine.onPluginError = [this] (const juce::String& error) { showError (error); };

    setSize (1400, 760);
    syncFromEditor();
    markSaved();   // a fresh session counts as "nothing to save"
   #if JUCE_MAC
    capsLockState = isCapsLockOn();
   #endif
    startTimerHz (15);

    juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<PatternEditor> (&patternEditor)]
    {
        if (sp != nullptr)
            sp->grabKeyboardFocus();
    });
}

MainComponent::~MainComponent()
{
    engine.removeChangeListener (this);
    engine.onPluginError = nullptr;
    engine.onPluginWindowKey = nullptr;
    engine.onPluginWindowKeyRelease = nullptr;
    juce::PopupMenu::dismissAllActiveMenus();
    tooltipWindow.reset();
    helpWindow.reset();   // before the look-and-feel goes away

    if (&juce::LookAndFeel::getDefaultLookAndFeel() == &lookAndFeel)
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);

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
    drawLogoBadge (g, logoArea);
    g.drawText (appDisplayName, titleTextArea, juce::Justification::centredLeft);
    g.setFont (trackerFont (13.0f));
    g.drawFittedText (getProjectName().toUpperCase() + "     v" + juce::String (ProjectInfo::versionString)
                          + "  -  8 CHANNELS  -  TRACKTION ENGINE  -  MIDI 2.0",
                      versionArea.withTrimmedBottom (versionArea.getHeight() / 2 - 2), juce::Justification::centredRight, 1, 1.0f);
    g.setFont (trackerFont (22.0f));
    g.setColour (juce::Colours::black);
    g.drawFittedText ("CLICK LOGO FOR HELP", versionArea.withTrimmedTop (versionArea.getHeight() / 2 - 6),
                      juce::Justification::centredRight, 1, 0.7f);

}

void MainComponent::resized()
{
    auto r = getLocalBounds();
    titleArea = r.removeFromTop (68);
    footerArea = {};

    // Title strip: logo + SOFT COMPUTING TRACKER | bank / pattern buttons | version (if there's room)
    versionArea = titleArea.reduced (6, 0);
    logoArea = versionArea.removeFromLeft (90).reduced (0, 4);
    versionArea.removeFromLeft (8);
    titleTextArea = versionArea.removeFromLeft (juce::GlyphArrangement::getStringWidthInt (trackerFont (18.0f), appDisplayName) + 4);
    versionArea.removeFromLeft (12);
    bankBar.setBounds (versionArea.removeFromLeft (PatternBankBar::getIdealWidth()).reduced (0, 2));
    versionArea.removeFromLeft (8);
    metronomeButton.setBounds (versionArea.removeFromLeft (28).withSizeKeepingCentre (28, 22));
    versionArea.removeFromLeft (10);

    auto controls = r.removeFromTop (3 * 30 + 8).reduced (4);
    const int rowH = 30;

    auto split = [] (juce::Rectangle<int> row, juce::Component& a, juce::Component& b, int numerator = 1, int denominator = 2)
    {
        a.setBounds (row.removeFromLeft (row.getWidth() * numerator / denominator).reduced (1));
        b.setBounds (row.reduced (1));
    };

    // Column 1: transport buttons (ProTracker keeps them stacked on the left)
    auto col1 = controls.removeFromLeft (220);
    split (col1.removeFromTop (rowH), playButton, playRowButton);
    {
        auto row = col1.removeFromTop (rowH);
        const int w = row.getWidth() / 3;
        stopButton.setBounds (row.removeFromLeft (w).reduced (1));
        recButton.setBounds (row.removeFromLeft (w).reduced (1));
        editButton.setBounds (row.reduced (1));
    }
    {
        auto row = col1.removeFromTop (rowH);
        const int w = row.getWidth() / 3;
        clearButton.setBounds (row.removeFromLeft (w).reduced (1));
        audioButton.setBounds (row.removeFromLeft (w).reduced (1));
        liveButton.setBounds (row.reduced (1));
    }

    controls.removeFromLeft (4);

    // Column 2: values
    auto col2 = controls.removeFromLeft (310);
    bpmBox.setBounds (col2.removeFromTop (rowH).reduced (1));
    split (col2.removeFromTop (rowH), lengthBox, swingBox, 11, 20);
    octaveBox.setBounds (col2.removeFromTop (rowH).reduced (1));

    controls.removeFromLeft (4);

    auto col3 = controls.removeFromLeft (230);
    split (col3.removeFromTop (rowH), duplicateButton, scaleButton, 2, 5);
    velocityBox.setBounds (col3.removeFromTop (rowH).reduced (1));
    split (col3.removeFromTop (rowH), loadButton, sliceButton, 1, 2);

    controls.removeFromLeft (4);

    // Column 4: current track, status, track menu (free space left of HELP for more buttons)
    trackBox.setBounds (controls.removeFromTop (rowH).reduced (1));
    statusBox.setBounds (controls.removeFromTop (rowH).reduced (1));
    auto row3 = controls.removeFromTop (rowH);
    const int row3W = row3.getWidth();
    trackButton.setBounds (row3.removeFromLeft (row3W / 4).reduced (1));
    instrumentButton.setBounds (row3.removeFromLeft (row3W / 6).reduced (1));
    fxButton.setBounds (row3.removeFromLeft (row3W / 6).reduced (1));
    mixerButton.setBounds (row3.removeFromRight (row3W / 6).reduced (1));
    takeButton.setBounds (row3.removeFromRight (row3W / 5).reduced (1));

    patternEditor.setBounds (r.reduced (4, 2));
    sliceEditor.setBounds (r.reduced (4, 2));
    mixerView.setBounds (r.reduced (4, 2));
}

//==============================================================================
void MainComponent::syncFromEditor()
{
    const int t = currentTrack();

    octaveBox.setValue (patternEditor.getOctave(), juce::dontSendNotification);
    lengthBox.setValue (engine.getPattern().getLength(), juce::dontSendNotification);
    swingBox.setValue (engine.getPattern().getSwing(), juce::dontSendNotification);
    velocityBox.setValue (patternEditor.getDefaultVelocity(), juce::dontSendNotification);
    editButton.setToggleState (patternEditor.isEditMode(), juce::dontSendNotification);
    liveButton.setToggleState (patternEditor.isLiveArmed(), juce::dontSendNotification);
    scaleButton.setButtonText ("SCALE " + patternEditor.describeScale());
    scaleButton.setToggleState (patternEditor.getScale() != Scales::chromatic, juce::dontSendNotification);
    playButton.setToggleState (engine.isPlaying(), juce::dontSendNotification);
    sliceEditor.setChannel (t);
    mixerView.setSelectedTrack (t);

    trackBox.setText (juce::String (t + 1).paddedLeft ('0', 2) + "  " + engine.describeChannel (t).toUpperCase()
                      + (engine.isMuted (t) ? "  (MUTED)" : "") + (engine.isSoloed (t) ? "  (SOLO)" : ""));
    trackBox.setTextColour (engine.getMode (t) == TrackerEngine::Mode::midiOut ? Palette::accent : Palette::valueText);
    trackButton.setButtonText ("TRACK " + juce::String (t + 1).paddedLeft ('0', 2));

    midiInput.setExcludedName (engine.getMidiOutputPortName());   // no feedback through a loopback port
    instrumentButton.setToggleState (engine.getMode (t) == TrackerEngine::Mode::plugin, juce::dontSendNotification);

    const int numFx = engine.getNumEffects (t);
    fxButton.setButtonText (numFx > 0 ? "FX " + juce::String (numFx) + "/" + juce::String (TrackerEngine::maxEffects)
                                      : juce::String ("FX"));
    fxButton.setToggleState (numFx > 0, juce::dontSendNotification);

    loadButton.setEnabled (engine.getMode (t) == TrackerEngine::Mode::sampler);
    timerCallback();
}

void MainComponent::toggleSampleTake()
{
    if (engine.isTakingSample())
    {
        engine.stopSampleTake();
        takeStatus = {};
    }
    else
    {
        const int t = currentTrack();

        if (auto err = engine.startSampleTake (t); err.isNotEmpty())
        {
            takeStatus = err;
            takeStatusUntil = juce::Time::getMillisecondCounter() + 4000;
        }
        else
        {
            showView (View::slice);   // watch the waveform grow
        }
    }

    takeButton.setToggleState (engine.isTakingSample(), juce::dontSendNotification);
}

void MainComponent::timerCallback()
{
    if (engine.isTakingSample())
    {
        engine.updateSampleTake();
        takeStatus = "TAKING SAMPLE  " + juce::String (engine.getTakeSeconds(), 1) + " S";
        takeStatusUntil = juce::Time::getMillisecondCounter() + 1000;
        takeButton.setButtonText ("STOP TAKE");
    }
    else if (takeButton.getButtonText() != "TAKE SAMPLE")
    {
        takeButton.setButtonText ("TAKE SAMPLE");
        takeButton.setToggleState (false, juce::dontSendNotification);
    }

   #if JUCE_MAC
    // Caps Lock toggles EDIT: every flip of the key flips EDIT (the LED state itself is ignored,
    // so it can never get out of sync). JUCE has no Caps Lock modifier, so poll the OS flag.
    {
        const bool capsNow = isCapsLockOn();

        if (capsNow != capsLockState)
        {
            capsLockState = capsNow;

            if (juce::Process::isForegroundProcess())
            {
                patternEditor.setEditMode (! patternEditor.isEditMode());
                syncFromEditor();
            }
        }
    }
   #endif

    const auto row = engine.getPlayingRow();
    const auto length = engine.getPattern().getLength();
    const auto name = PatternBank::getName (engine.getCurrentPattern());

    if (row >= 0)
    {
        const auto queued = engine.getQueuedPattern();
        const bool recording = patternEditor.isLiveArmed();
        statusBox.setText ((recording ? "RECORDING" : "PLAYING") + juce::String ("  ") + name + "  " + juce::String (row + 1).paddedLeft ('0', 3) + "/" + juce::String (length).paddedLeft ('0', 3)
                           + (recording ? (patternEditor.isOverdub() ? "  OVR" : "  REPL") : juce::String())
                           + (queued >= 0 ? "  > " + PatternBank::getName (queued) : juce::String()));
        statusBox.setTextColour (recording ? juce::Colour (0xffff7777) : juce::Colour (0xff66ff66));
    }
    else
    {
        // On a "C xx vv" mapped to a plugin knob: the value it sets
        const auto mapped = patternEditor.describeCcAtCursor();
        statusBox.setText (mapped.isNotEmpty() ? mapped.toUpperCase()
                                               : (patternEditor.isEditMode() ? "STOPPED  EDIT  " : "STOPPED  ") + name);
        statusBox.setTextColour (patternEditor.isEditMode() ? juce::Colour (0xffff7777) : Palette::valueText);
    }

    if (takeStatus.isNotEmpty() && juce::Time::getMillisecondCounter() < takeStatusUntil)
    {
        statusBox.setText (takeStatus);
        statusBox.setTextColour (juce::Colour (0xffff7777));
    }

    playButton.setToggleState (engine.isPlaying(), juce::dontSendNotification);
    updateRecButton();
}

juce::String MainComponent::getTooltip()
{
    if (logoArea.contains (getMouseXYRelative()))
        return "Click for help";
    return {};
}

void MainComponent::mouseDown (const juce::MouseEvent& e)
{
    if (e.eventComponent == &recButton)
        recRightClick = e.mods.isPopupMenu();
    else if (e.eventComponent == &liveButton)
        liveRightClick = e.mods.isPopupMenu();
    else if (e.eventComponent == this && logoArea.contains (e.getPosition()))
        showHelp();
}

void MainComponent::updateRecButton()
{
    const auto& rec = engine.getRecorder();
    juce::String text (rec.getFormat().multitrack ? "REC MULTI" : "REC OUT");

    if (rec.isRecording())
    {
        const int secs = static_cast<int> (rec.getTakeSeconds());
        text = "REC " + juce::String (secs / 60) + ":" + juce::String (secs % 60).paddedLeft ('0', 2);
    }

    recButton.setButtonText (text);
    recButton.setToggleState (rec.isArmed(), juce::dontSendNotification);
    recButton.setColour (juce::TextButton::textColourOnId, rec.isRecording() ? juce::Colour (0xffff5555)
                                                                             : lookAndFeel.findColour (juce::TextButton::textColourOnId));
}

void MainComponent::showLiveMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader ("LIVE  -  record notes / CCs while playing");
    m.addItem ("Overdub (keep the row's FX)", true, patternEditor.isOverdub(), [this] { patternEditor.setOverdub (true);  syncFromEditor(); });
    m.addItem ("Replace (a note replaces the row)", true, ! patternEditor.isOverdub(), [this] { patternEditor.setOverdub (false); syncFromEditor(); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&liveButton), [this] (int) { restorePatternFocus(); });
}

void MainComponent::showRecordMenu()
{
    auto& rec = engine.getRecorder();
    const auto last = rec.getLastTake();

    const auto fmt = rec.getFormat();
    const bool idle = ! rec.isRecording();

    auto setFormat = [this, &rec] (lt::OutputRecorder::Format f)
    {
        rec.setFormat (f);
        f = rec.getFormat();

        if (auto* props = &engine.getEngine().getPropertyStorage().getPropertiesFile())
        {
            props->setValue (recNameKey, f.fileName);
            props->setValue (recBitsKey, f.bitsPerSample);
            props->setValue (recRateKey, f.sampleRate);
            props->setValue (recStereoKey, f.stereo);
            props->setValue (recMultiKey, f.multitrack);
        }

        updateRecButton();
    };

    juce::PopupMenu m;
    m.addSectionHeader ("REC OUT  -  " + rec.getFolder().getFullPathName());
    m.addItem (rec.isArmed() ? "Disarm" : "Arm (record from the next PLAY)", [this, &rec]
    {
        rec.setArmed (! rec.isArmed());
        updateRecButton();
    });
    m.addSeparator();

    // a stereo mix is a .wav file, a multitrack take a folder of them
    m.addItem ("Save as:  " + (fmt.fileName.isNotEmpty() ? fmt.fileName : juce::String ("LondonTracker-<date>-<time>"))
                   + (fmt.multitrack ? "/" : ".wav") + "...",
               idle, false, [this, &rec, fmt, setFormat]
    {
        // native save dialog: picks the folder and the file name in one go
        const auto start = rec.getFolder().getChildFile ((fmt.fileName.isNotEmpty() ? fmt.fileName : juce::String ("LondonTracker"))
                                                             + (fmt.multitrack ? "" : ".wav"));
        rec.getFolder().createDirectory();

        chooser = std::make_shared<juce::FileChooser> (fmt.multitrack ? "REC OUT - folder name for the multitrack recording"
                                                                           : "REC OUT - save the recording as",
                                                       start, fmt.multitrack ? "*" : "*.wav");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this, &rec, fmt, setFormat] (const juce::FileChooser& fc)
        {
            const auto file = fc.getResult();

            if (file != juce::File())
            {
                auto f = fmt;
                f.fileName = file.getFileName();   // (setFormat drops ".wav")
                setFormat (f);
                rec.setFolder (file.getParentDirectory());
                engine.getEngine().getPropertyStorage().getPropertiesFile().setValue (recFolderKey, file.getParentDirectory().getFullPathName());
                rec.setOverwrite (! fmt.multitrack);   // the user confirmed the name in the dialog
            }

            restorePatternFocus();
        });
    });

    juce::PopupMenu tracks, bits, rates, chans;

    tracks.addItem ("Stereo mix (one file)", idle, ! fmt.multitrack, [fmt, setFormat] { auto f = fmt; f.multitrack = false; setFormat (f); });
    tracks.addItem ("Multitrack (master + one file per track)", idle, fmt.multitrack, [fmt, setFormat] { auto f = fmt; f.multitrack = true; setFormat (f); });

    for (int b : { 16, 24 })
        bits.addItem (juce::String (b) + " bit", idle, fmt.bitsPerSample == b, [fmt, setFormat, b] { auto f = fmt; f.bitsPerSample = b; setFormat (f); });

    for (int r : lt::OutputRecorder::sampleRates)
        rates.addItem (juce::String (r) + " Hz", idle, fmt.sampleRate == r, [fmt, setFormat, r] { auto f = fmt; f.sampleRate = r; setFormat (f); });

    chans.addItem ("Stereo", idle, fmt.stereo,  [fmt, setFormat] { auto f = fmt; f.stereo = true;  setFormat (f); });
    chans.addItem ("Mono (L+R)", idle, ! fmt.stereo, [fmt, setFormat] { auto f = fmt; f.stereo = false; setFormat (f); });

    m.addSubMenu (juce::String ("Record:  ") + (fmt.multitrack ? "multitrack" : "stereo mix"), tracks, idle);
    m.addSubMenu ("Bit depth:  " + juce::String (fmt.bitsPerSample) + " bit", bits, idle);
    m.addSubMenu ("Sample rate:  " + juce::String (fmt.sampleRate) + " Hz", rates, idle);
    m.addSubMenu (juce::String ("Channels:  ") + (fmt.stereo ? "stereo" : "mono"), chans, idle);
    m.addSeparator();
    m.addItem ("Reveal last take" + (last != juce::File() ? "  (" + last.getFileName() + ")" : juce::String()),
               last.exists() && ! rec.isRecording(), false, [last] { last.revealToUser(); });
    m.addItem ("Open takes folder", [&rec]
    {
        rec.getFolder().createDirectory();
        rec.getFolder().startAsProcess();
    });
    m.addItem ("Change takes folder...", ! rec.isRecording(), false, [this, &rec]
    {
        chooser = std::make_shared<juce::FileChooser> ("Folder for REC takes", rec.getFolder());
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [this, &rec] (const juce::FileChooser& fc)
        {
            const auto dir = fc.getResult();

            if (dir == juce::File())
                return;

            rec.setFolder (dir);
            engine.getEngine().getPropertyStorage().getPropertiesFile().setValue (recFolderKey, dir.getFullPathName());
            restorePatternFocus();
        });
    });

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&recButton), [this] (int) { restorePatternFocus(); });
}

//==============================================================================
void MainComponent::showView (View newView)
{
    view = newView;
    sliceEditor.setChannel (currentTrack());
    mixerView.setSelectedTrack (currentTrack());

    patternEditor.setVisible (view == View::pattern);
    sliceEditor.setVisible (view == View::slice);
    mixerView.setVisible (view == View::mixer);
    sliceButton.setToggleState (view == View::slice, juce::dontSendNotification);
    mixerButton.setToggleState (view == View::mixer, juce::dontSendNotification);

    restorePatternFocus();
}

void MainComponent::showTrackMenu (int track)
{
    using Mode = TrackerEngine::Mode;
    const auto mode = engine.getMode (track);
    const bool isSampler = mode == Mode::sampler;
    auto* instrument = engine.getInstrument (track);

    juce::PopupMenu channelMenu;

    for (int c = 1; c <= 16; ++c)
        channelMenu.addItem ("Channel " + juce::String (c), true, engine.getMidiChannel (track) == c,
                             [this, track, c] { engine.setMidiChannel (track, c); });

    juce::PopupMenu m;
    m.addSectionHeader ("TRACK " + juce::String (track + 1).paddedLeft ('0', 2));
    m.addItem ("Sampler", true, isSampler, [this, track] { engine.setMode (track, Mode::sampler); });
    m.addItem ("MIDI out", true, mode == Mode::midiOut, [this, track]
    {
        engine.setMode (track, Mode::midiOut);

        if (engine.getMidiOutputPortName().isEmpty())
            showAudioSettings();   // no port yet: ask for one
    });
    m.addItem ("Instrument: " + (instrument != nullptr ? instrument->getName() : juce::String ("(none loaded)")),
               instrument != nullptr, mode == Mode::plugin, [this, track] { engine.setMode (track, Mode::plugin); });
    m.addSubMenu ("MIDI channel: " + juce::String (engine.getMidiChannel (track)), channelMenu);
    m.addSeparator();
    m.addItem ("Load sample...", isSampler, false, [this, track] { browseForSample (track); });
    m.addItem ("Slice editor", isSampler, false, [this] { showSliceScreen (true); });
    m.addItem ("Slice keys mode (C-3 = slice 00, C#3 = 01...)", true, engine.isSliceKeys (track),
               [this, track] { engine.setSliceKeys (track, ! engine.isSliceKeys (track)); });

    // Slice select / roll CC: decimal + the FX column's hex form ("C14" = CC 20), grouped by 16
    auto describeCC = [] (int cc) { return juce::String (cc) + "  (C" + juce::String::toHexString (cc).toUpperCase().paddedLeft ('0', 2) + ")"; };

    auto makeCCMenu = [&describeCC] (int current, int defaultCC, std::function<void (int)> set)
    {
        juce::PopupMenu menu;
        menu.addItem ("Default: " + describeCC (defaultCC), true, current == defaultCC, [set, defaultCC] { set (defaultCC); });
        menu.addSeparator();

        for (int first = 0; first < 120; first += 16)
        {
            const int last = juce::jmin (119, first + 15);
            juce::PopupMenu group;

            for (int cc = first; cc <= last; ++cc)
                group.addItem (describeCC (cc), true, current == cc, [set, cc] { set (cc); });

            menu.addSubMenu ("CC " + juce::String (first) + "-" + juce::String (last), group, true, nullptr,
                             current >= first && current <= last);
        }

        return menu;
    };

    const int sliceCC = engine.getSliceCC (track);
    m.addSubMenu ("Slice CC: " + describeCC (sliceCC),
                  makeCCMenu (sliceCC, SlicerSamplerPlugin::sliceSelectCC, [this, track] (int cc) { engine.setSliceCC (track, cc); }));

    const int rollCC = engine.getRollCC (track);
    m.addSubMenu ("Roll CC: " + describeCC (rollCC),
                  makeCCMenu (rollCC, TrackerSequencerPlugin::defaultRollCC, [this, track] (int cc) { engine.setRollCC (track, cc); }));

    // Pitch bend range: how far slide (S) and vibrato (V) bend - must match the instrument's
    juce::PopupMenu bendMenu;
    const int bendRange = engine.getBendRange (track);

    for (int semis : { 1, 2, 3, 4, 5, 7, 12, 24, 48 })
        bendMenu.addItem (juce::String (semis) + (semis == 1 ? " semitone" : " semitones")
                            + (semis == TrackerSequencerPlugin::defaultBendRange ? "  (default)" : ""),
                          true, bendRange == semis, [this, track, semis] { engine.setBendRange (track, semis); });

    m.addSubMenu ("Pitch bend range: +/-" + juce::String (bendRange), bendMenu);
    juce::PopupMenu crushMenu;

    for (int bits : { 0, 12, 8 })
        crushMenu.addItem (bits == 0 ? juce::String ("Off") : juce::String (bits) + " bit", true,
                           engine.getCrushBits (track) == bits, [this, track, bits] { engine.setCrushBits (track, bits); });

    const int crushBits = engine.getCrushBits (track);
    m.addSubMenu ("Bitcrush: " + (crushBits == 0 ? juce::String ("off") : juce::String (crushBits) + " bit"), crushMenu, isSampler);
    m.addSeparator();
    addInstrumentItems (m, track);
    juce::PopupMenu fxMenu;
    addEffectItems (fxMenu, track);
    m.addSubMenu ("Insert FX (" + juce::String (engine.getNumEffects (track)) + "/" + juce::String (TrackerEngine::maxEffects) + ")", fxMenu);
    m.addSeparator();
    // (mute / solo belong to the current pattern, and are undone with it)
    const auto patternEdit = [this] (std::function<void()> f) { patternEditor.performUndoable (f, engine.getCurrentPattern()); };
    m.addItem ("Mute (this pattern)", true, engine.isMuted (track), [this, track, patternEdit] { patternEdit ([this, track] { engine.setMuted (track, ! engine.isMuted (track)); }); });
    m.addItem ("Solo (this pattern)", true, engine.isSoloed (track), [this, track, patternEdit] { patternEdit ([this, track] { engine.setSoloed (track, ! engine.isSoloed (track)); }); });
    m.addItem ("Clear all mutes and solos", [this, patternEdit] { patternEdit ([this] { engine.getPattern().setMuteSoloMasks (0, 0); engine.sendChangeMessage(); }); });

    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [this] (int) { restorePatternFocus(); });
}

void MainComponent::showScaleMenu()
{
    const int current = patternEditor.getScale();
    const int root = patternEditor.getScaleRoot();

    auto pick = [this] (int scale, int newRoot)
    {
        patternEditor.setScale (scale, newRoot);
        syncFromEditor();
    };

    juce::PopupMenu rootMenu;

    for (int r = 0; r < 12; ++r)
        rootMenu.addItem (Scales::rootName (r), true, root == r, [pick, current, r] { pick (current, r); });

    juce::PopupMenu m;
    m.addSectionHeader ("SCALE LOCK  (keys outside the scale go to the nearest scale note)");
    m.addSubMenu ("Root: " + juce::String (Scales::rootName (root)), rootMenu);
    m.addSeparator();

    // One submenu per group, in table order; ungrouped scales (Chromatic = off) at the top level
    juce::StringArray groups;

    for (auto& s : Scales::all())
        groups.addIfNotAlreadyThere (s.group);

    for (auto& group : groups)
    {
        juce::PopupMenu sub;
        bool containsCurrent = false;

        for (int i = 0; i < Scales::numScales(); ++i)
        {
            if (group != Scales::all()[static_cast<size_t> (i)].group)
                continue;

            juce::String name (Scales::all()[static_cast<size_t> (i)].name);

            if (i == Scales::chromatic)
                name << "  (off)";

            containsCurrent = containsCurrent || i == current;

            if (group.isEmpty())
                m.addItem (name, true, i == current, [pick, i, root] { pick (i, root); });
            else
                sub.addItem (name, true, i == current, [pick, i, root] { pick (i, root); });
        }

        if (group.isNotEmpty())
            m.addSubMenu (group, sub, true, nullptr, containsCurrent);
    }

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&scaleButton), [this] (int) { restorePatternFocus(); });
}

void MainComponent::showHelp()
{
    if (helpWindow == nullptr)
    {
        helpWindow = std::make_unique<HelpWindow>();
        helpWindow->centreAroundComponent (this, helpWindow->getWidth(), helpWindow->getHeight());
    }

    helpWindow->setVisible (true);
    helpWindow->toFront (true);
}

bool MainComponent::keyPressed (const juce::KeyPress& key)
{
    // Unhandled keys bubble up here from the pattern / slice editors and the mixer
    const auto mods = key.getModifiers();

    // F3: mixer on / off
    if (key.getKeyCode() == juce::KeyPress::F3Key && ! mods.isAnyModifierKeyDown())
    {
        showView (view == View::mixer ? View::pattern : View::mixer);
        return true;
    }

    // Alt+Tab: switch between the pattern editor and the mixer
    if (key.getKeyCode() == juce::KeyPress::tabKey && mods.isAltDown() && ! mods.isCommandDown())
    {
        showView (view == View::mixer ? View::pattern : View::mixer);
        return true;
    }

    if (! mods.isCommandDown())
        return false;

    // Cmd+M: mixer on / off
    if ((key.getKeyCode() == 'M' || key.getKeyCode() == 'm') && ! mods.isShiftDown() && ! mods.isAltDown())
    {
        showView (view == View::mixer ? View::pattern : View::mixer);
        return true;
    }

    // Cmd+/ (or Cmd+?)
    if (key.getKeyCode() == '/' || key.getTextCharacter() == '?')
    {
        showHelp();
        return true;
    }

    // Cmd+Shift+E: live recording overdub (keep the row's data) / replace
    if (mods.isShiftDown() && ! mods.isAltDown() && key.getKeyCode() == 'E')
    {
        patternEditor.setOverdub (! patternEditor.isOverdub());
        syncFromEditor();
        return true;
    }

    // Cmd+E: EDIT mode on / off, Cmd+L: LIVE REC on / off, Cmd+R: rows / slice screen
    if (! mods.isShiftDown() && ! mods.isAltDown())
    {
        if (key.getKeyCode() == 'E')
        {
            patternEditor.setEditMode (! patternEditor.isEditMode());
            syncFromEditor();
            return true;
        }

        // Cmd+L: LIVE REC arm / disarm
        if (key.getKeyCode() == 'L')
        {
            patternEditor.setLiveArmed (! patternEditor.isLiveArmed());
            syncFromEditor();
            return true;
        }

        // Cmd+R: rows (pattern) <-> slice screen
        if (key.getKeyCode() == 'R')
        {
            showView (view == View::slice ? View::pattern : View::slice);
            return true;
        }

        // Cmd+I: load an instrument on the current track
        if (key.getKeyCode() == 'I')
        {
            showLoadInstrumentList (currentTrack());
            return true;
        }

        // Cmd+F: load an effect into the current track's first empty insert slot
        if (key.getKeyCode() == 'F')
        {
            showLoadEffectList (currentTrack());
            return true;
        }
    }

    // Project: Cmd+N new, Cmd+O open, Cmd+S save, Cmd+Shift+S save as
    switch (key.getKeyCode())
    {
        case 'N':  newProject();  return true;
        case 'O':  openProject(); return true;
        case 'S':  if (mods.isShiftDown()) saveProjectAs(); else saveProject();  return true;
        default:   break;
    }

    return false;
}

//==============================================================================
juce::PopupMenu MainComponent::getMenuForIndex (int, const juce::String&)
{
    // (the shortcuts Cmd+N / O / S / Shift+S are handled in keyPressed(): macOS menu items
    //  only show key equivalents when driven by an ApplicationCommandManager)
    juce::PopupMenu m;
    m.addItem (1, "New Project");
    m.addItem (2, "Open Project...");
    m.addSeparator();
    m.addItem (3, "Save Project");
    m.addItem (4, "Save Project As...");
    m.addSeparator();
    m.addItem (5, "Export MIDI...");
    return m;
}

void MainComponent::menuItemSelected (int itemID, int)
{
    switch (itemID)
    {
        case 1:  newProject();    break;
        case 2:  openProject();   break;
        case 3:  saveProject();   break;
        case 4:  saveProjectAs(); break;
        case 5:  exportMidi();    break;
        default: break;
    }
}

void MainComponent::exportMidi()
{
    auto* w = new juce::AlertWindow ("Export MIDI",
                                     "Patterns to export, played one after the other: names (A01 B03), ranges (A01-A04) "
                                     "and per-pattern repeats (A02x2). The whole list is then repeated as often as you say.\n"
                                     "Each of the 8 channels becomes one MIDI track (MIDI channels 1-8).",
                                     juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("patterns", PatternBank::getName (engine.getCurrentPattern()), "Patterns:");
    w->addTextEditor ("reps", "1", "Repetitions:");
    w->addButton ("Export...", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int result)
    {
        if (result != 1)
        {
            restorePatternFocus();
            return;
        }

        std::vector<int> list;
        const auto error = MidiExport::parsePatternList (w->getTextEditorContents ("patterns"), list);
        const int reps = w->getTextEditorContents ("reps").getIntValue();

        if (error.isNotEmpty())
            return showAlert ("Export MIDI", error);

        if (reps < 1 || reps > MidiExport::maxRepetitions)
            return showAlert ("Export MIDI", "Repetitions must be between 1 and " + juce::String (MidiExport::maxRepetitions) + ".");

        std::vector<int> sequence;

        for (int r = 0; r < reps; ++r)
            sequence.insert (sequence.end(), list.begin(), list.end());

        const auto folder = projectFile != juce::File() ? projectFile.getParentDirectory()
                                                        : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
        const auto start = folder.getChildFile (getProjectName() + ".mid");

        chooser = std::make_shared<juce::FileChooser> ("Export MIDI file as...", start, "*.mid");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this, sequence] (const juce::FileChooser& fc)
                              {
                                  restorePatternFocus();

                                  if (auto file = fc.getResult(); file != juce::File())
                                      if (auto err = MidiExport::write (engine, sequence, file.withFileExtension ("mid")); err.isNotEmpty())
                                          showAlert ("Couldn't export the MIDI file", err);
                              });
    }), true);
}

//==============================================================================
juce::String MainComponent::getProjectName() const
{
    return projectFile == juce::File() ? juce::String ("Untitled") : projectFile.getFileNameWithoutExtension();
}

juce::String MainComponent::computeFingerprint()
{
    auto state = ProjectFile::createState (engine, false);
    state.removeProperty ("pattern", nullptr);   // just looking at another pattern isn't a change
    return state.toXmlString();
}

void MainComponent::markSaved()
{
    savedFingerprint = computeFingerprint();
}

bool MainComponent::hasUnsavedChanges()
{
    return computeFingerprint() != savedFingerprint;
}

void MainComponent::updateWindowTitle()
{
    if (auto* window = findParentComponentOfClass<juce::DocumentWindow>())
    {
        window->setName (getProjectName() + " - Soft Computing Tracker");

        if (auto* peer = window->getPeer())
            peer->setRepresentedFile (projectFile);   // macOS: title bar proxy icon
    }

    repaint (titleArea);
}

void MainComponent::showAlert (const juce::String& title, const juce::String& message)
{
    const auto options = juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::WarningIcon)
                                                  .withTitle (title)
                                                  .withMessage (message)
                                                  .withButton ("OK", 0)
                                                  .withAssociatedComponent (this);

    juce::NativeMessageBox::showForOptionsAsync (options, [this] (int) { restorePatternFocus(); });
}

juce::ValueTree MainComponent::createEditorState() const
{
    juce::ValueTree t (ProjectFile::editorType);
    t.setProperty ("octave", patternEditor.getOctave(), nullptr);
    t.setProperty ("velocity", patternEditor.getDefaultVelocity(), nullptr);
    t.setProperty ("midiVelocity", patternEditor.isUsingMidiVelocity(), nullptr);
    t.setProperty ("track", patternEditor.getCursorTrack(), nullptr);
    t.setProperty ("scale", Scales::get (patternEditor.getScale()).name, nullptr);
    t.setProperty ("scaleRoot", patternEditor.getScaleRoot(), nullptr);
    return t;
}

void MainComponent::restoreEditorState (const juce::ValueTree& t)
{
    if (! t.isValid())
        return;

    patternEditor.setOctave (t.getProperty ("octave", patternEditor.getOctave()));
    patternEditor.setDefaultVelocity (t.getProperty ("velocity", patternEditor.getDefaultVelocity()));
    patternEditor.setUsingMidiVelocity (t.getProperty ("midiVelocity", patternEditor.isUsingMidiVelocity()));
    patternEditor.setCursorTrack (juce::jlimit (0, TrackerEngine::numChannels - 1, static_cast<int> (t.getProperty ("track", 0))));

    // Older projects have no scale: off (unknown names too)
    patternEditor.setScale (juce::jmax (0, Scales::indexOf (t.getProperty ("scale").toString())), t.getProperty ("scaleRoot", 0));
}

ProjectFile::LoadResult MainComponent::loadProjectFile (const juce::File& file)
{
    juce::ValueTree state;
    ProjectFile::LoadResult result;
    result.error = ProjectFile::readFile (file, state);

    if (result.error.isEmpty())
        result = ProjectFile::restoreState (engine, state);

    if (result.error.isNotEmpty())
        return result;

    restoreEditorState (state.getChildWithName (ProjectFile::editorType));
    patternEditor.clearUndoHistory();
    sliceEditor.clearUndoHistory();
    projectFile = file;
    markSaved();
    updateWindowTitle();
    syncFromEditor();
    return result;
}

juce::String MainComponent::writeProjectFile (const juce::File& file)
{
    auto state = ProjectFile::createState (engine);
    state.appendChild (createEditorState(), nullptr);

    if (auto error = ProjectFile::writeFile (state, file); error.isNotEmpty())
        return error;

    projectFile = file;
    markSaved();
    updateWindowTitle();
    return {};
}

void MainComponent::askToSaveChanges (std::function<void()> then)
{
    if (! hasUnsavedChanges())
    {
        then();
        return;
    }

    if (saveChangesDialogOpen)
        return;

    saveChangesDialogOpen = true;

    const auto options = juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                                                  .withTitle ("Save changes?")
                                                  .withMessage ("Do you want to save the changes to \"" + getProjectName() + "\"?")
                                                  .withButton ("Save", 1)
                                                  .withButton ("Don't Save", 2)
                                                  .withButton ("Cancel", 0)
                                                  .withAssociatedComponent (this);

    juce::NativeMessageBox::showForOptionsAsync (options, [this, then] (int result)
    {
        saveChangesDialogOpen = false;
        restorePatternFocus();

        if (result == 1)
            saveProject ([then] (bool saved) { if (saved) then(); });
        else if (result == 2)
            then();
    });
}

void MainComponent::newProject()
{
    askToSaveChanges ([this]
    {
        engine.resetToDefaults();
        patternEditor.clearUndoHistory();
        sliceEditor.clearUndoHistory();
        projectFile = juce::File();
        markSaved();
        updateWindowTitle();
        syncFromEditor();
    });
}

void MainComponent::openProject()
{
    askToSaveChanges ([this]
    {
        const auto start = projectFile.existsAsFile() ? projectFile
                                                      : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
        chooser = std::make_shared<juce::FileChooser> ("Open a Soft Computing Tracker project...", start, ProjectFile::fileWildcard);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  restorePatternFocus();

                                  if (fc.getResult().existsAsFile())
                                  {
                                      // (already asked: load it directly)
                                      loadProjectWhenPluginsReady (fc.getResult());
                                  }
                              });
    });
}

void MainComponent::openProjectFile (const juce::File& file)
{
    askToSaveChanges ([this, file] { loadProjectWhenPluginsReady (file); });
}

void MainComponent::loadProjectAndReport (const juce::File& file)
{
    const auto result = loadProjectFile (file);

    if (result.error.isNotEmpty())
        showAlert ("Couldn't open the project", result.error);
    else if (! result.warnings.isEmpty())
        showAlert ("Project opened with problems", result.warnings.joinIntoString ("\n"));
}

void MainComponent::loadProjectWhenPluginsReady (const juce::File& file)
{
    // Nothing is ever scanned while a project loads (a plugin could hang it). If the background
    // scan is still looking for new plugins, the project waits for it - the app stays usable,
    // and "Open now" loads it at once (a plugin not found yet is reported missing, as before)
    if (! engine.isScanningPlugins())
    {
        loadProjectAndReport (file);
        return;
    }

    const bool alreadyWaiting = projectAwaitingPlugins != juce::File();
    projectAwaitingPlugins = file;   // (a second open while waiting: the latest wins)

    auto openNow = [safe = juce::Component::SafePointer<MainComponent> (this)]
    {
        if (safe == nullptr || safe->projectAwaitingPlugins == juce::File())
            return;

        const auto f = std::exchange (safe->projectAwaitingPlugins, juce::File());
        safe->pluginScanWaitBox = {};   // closes the box if still open
        safe->restorePatternFocus();
        safe->loadProjectAndReport (f);
    };

    const auto options = juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::InfoIcon)
                                                  .withTitle ("Looking for new plugins...")
                                                  .withMessage ("\"" + file.getFileNameWithoutExtension()
                                                                  + "\" opens as soon as the plugin scan is done.")
                                                  .withButton ("Open now", 0)
                                                  .withAssociatedComponent (this);

    // (posted: openNow() closes the box, which mustn't happen inside the box's own callback)
    pluginScanWaitBox = juce::NativeMessageBox::showScopedAsync (options, [openNow] (int) { juce::MessageManager::callAsync (openNow); });

    if (! alreadyWaiting)
        engine.callWhenPluginScanDone ([openNow] { juce::MessageManager::callAsync (openNow); });
}

void MainComponent::saveProject (std::function<void (bool)> onDone)
{
    if (projectFile == juce::File())
        return saveProjectAs (std::move (onDone));

    const auto error = writeProjectFile (projectFile);

    if (error.isNotEmpty())
        showAlert ("Couldn't save the project", error);

    if (onDone != nullptr)
        onDone (error.isEmpty());
}

void MainComponent::saveProjectAs (std::function<void (bool)> onDone)
{
    const auto start = projectFile != juce::File()
                         ? projectFile
                         : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Untitled.ltproj");

    chooser = std::make_shared<juce::FileChooser> ("Save the project as...", start, ProjectFile::fileWildcard);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                            | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, onDone] (const juce::FileChooser& fc)
                          {
                              restorePatternFocus();
                              bool saved = false;

                              if (auto file = fc.getResult(); file != juce::File())
                              {
                                  const auto error = writeProjectFile (file.withFileExtension (ProjectFile::fileExtension));

                                  if (error.isNotEmpty())
                                      showAlert ("Couldn't save the project", error);

                                  saved = error.isEmpty();
                              }

                              if (onDone != nullptr)
                                  onDone (saved);
                          });
}

void MainComponent::restorePatternFocus()
{
    // (keyboard focus back to whatever fills the main area)
    switch (view)
    {
        case View::pattern:  patternEditor.grabKeyboardFocus(); break;
        case View::slice:    sliceEditor.grabKeyboardFocus();   break;
        case View::mixer:    mixerView.grabKeyboardFocus();     break;
    }
}

//==============================================================================
juce::PopupMenu MainComponent::createPluginMenu (const juce::Array<juce::PluginDescription>& plugins, const juce::String& currentName,
                                                std::function<void (const juce::PluginDescription&)> onPick)
{
    // Scanned plugins, one submenu per manufacturer
    juce::PopupMenu pluginMenu;
    juce::String currentMaker;
    juce::PopupMenu makerMenu;

    auto flushMaker = [&]
    {
        if (makerMenu.getNumItems() > 0)
            pluginMenu.addSubMenu (currentMaker.isEmpty() ? juce::String ("(unknown)") : currentMaker, makerMenu);

        makerMenu = {};
    };

    for (const auto& d : plugins)
    {
        if (d.manufacturerName != currentMaker)
        {
            flushMaker();
            currentMaker = d.manufacturerName;
        }

        makerMenu.addItem (d.name + "  (" + d.pluginFormatName + ")", true, currentName.isNotEmpty() && currentName == d.name,
                           [onPick, d] { onPick (d); });
    }

    flushMaker();

    if (engine.isScanningPlugins())
        pluginMenu.addItem ("(scanning for new plugins...)", false, false, nullptr);
    else if (plugins.isEmpty())
        pluginMenu.addItem ("(none found - scan first)", false, false, nullptr);

    pluginMenu.addSeparator();

    if (! cmajor::isAvailable())
        pluginMenu.addItem ("Cmajor patches unavailable - why?", []
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Cmajor patches unavailable",
                                                    cmajor::getUnavailableReason());
        });

    pluginMenu.addItem ("Scan for plugins...", [this] { engine.showPluginList(); });
    return pluginMenu;
}

void MainComponent::addInstrumentItems (juce::PopupMenu& m, int track)
{
    auto* instrument = engine.getInstrument (track);

    m.addSubMenu ("Load instrument",
                  createPluginMenu (engine.getAvailableInstruments(), instrument != nullptr ? instrument->getName() : juce::String(),
                                    [this, track] (const juce::PluginDescription& d) { loadInstrument (track, d); }));
    m.addItem ("Open instrument editor", instrument != nullptr, false, [this, track] { engine.showInstrumentEditor (track); });
    m.addItem ("Remove instrument", instrument != nullptr, false, [this, track] { engine.removeInstrument (track); });
}

//==============================================================================
juce::PopupMenu MainComponent::createEffectSlotMenu (int track, int slot, const juce::String& header)
{
    // track -1 = the master bus
    const bool isMaster = track < 0;
    auto* fx = isMaster ? engine.getMasterEffect (slot) : engine.getEffect (track, slot);
    const bool bypassed = isMaster ? engine.isMasterEffectBypassed (slot) : engine.isEffectBypassed (track, slot);

    juce::PopupMenu slotMenu;

    if (header.isNotEmpty())
        slotMenu.addSectionHeader (header);

    slotMenu.addSubMenu (fx != nullptr ? "Replace with" : "Load effect",
                         createPluginMenu (engine.getAvailableEffects(), fx != nullptr ? fx->getName() : juce::String(),
                                           [this, track, slot] (const juce::PluginDescription& d) { loadEffect (track, slot, d); }));
    slotMenu.addItem ("Open editor", fx != nullptr, false, [this, track, slot]
    {
        if (track < 0)  engine.showMasterEffectEditor (slot);
        else            engine.showEffectEditor (track, slot);
    });
    slotMenu.addItem ("Bypass", fx != nullptr, bypassed, [this, track, slot]
    {
        if (track < 0)  engine.setMasterEffectBypassed (slot, ! engine.isMasterEffectBypassed (slot));
        else            engine.setEffectBypassed (track, slot, ! engine.isEffectBypassed (track, slot));
    });
    slotMenu.addItem ("Remove", fx != nullptr, false, [this, track, slot]
    {
        if (track < 0)  engine.removeMasterEffect (slot);
        else            engine.removeEffect (track, slot);
    });

    return slotMenu;
}

void MainComponent::addEffectItems (juce::PopupMenu& m, int track)
{
    const bool isMaster = track < 0;

    for (int slot = 0; slot < TrackerEngine::maxEffects; ++slot)
    {
        auto* fx = isMaster ? engine.getMasterEffect (slot) : engine.getEffect (track, slot);
        const bool bypassed = isMaster ? engine.isMasterEffectBypassed (slot) : engine.isEffectBypassed (track, slot);

        const auto name = fx != nullptr ? fx->getName() + (bypassed ? "  (bypassed)" : "") : juce::String ("(empty)");
        juce::PopupMenu::Item item ("FX " + juce::String (slot + 1) + ": " + name);
        item.subMenu = std::make_unique<juce::PopupMenu> (createEffectSlotMenu (track, slot));

        if (fx != nullptr)   // clicking the name itself opens the editor, hovering shows the submenu
            item.action = [this, track, slot]
            {
                if (track < 0)  engine.showMasterEffectEditor (slot);
                else            engine.showEffectEditor (track, slot);
            };
        else
            item.itemID = 0;   // empty slot: only opens its submenu

        m.addItem (std::move (item));
    }

    if (! isMaster && engine.getMode (track) == TrackerEngine::Mode::midiOut)
    {
        m.addSeparator();
        m.addItem ("(bypassed in MIDI out mode)", false, false, nullptr);
    }
}

void MainComponent::showEffectsMenu (int track)
{
    showEffectsMenu (track, -1, fxButton.getScreenBounds());
}

void MainComponent::showEffectsMenu (int track, int slot, juce::Rectangle<int> screenArea)
{
    const auto title = track < 0 ? juce::String ("MASTER INSERT FX  (before the master fader)")
                                 : "TRACK " + juce::String (track + 1).paddedLeft ('0', 2) + " INSERT FX  (after the instrument)";
    juce::PopupMenu m;

    if (slot < 0)
    {
        m.addSectionHeader (title);
        addEffectItems (m, track);
    }
    else
    {
        auto* fx = track < 0 ? engine.getMasterEffect (slot) : engine.getEffect (track, slot);
        m = createEffectSlotMenu (track, slot,   // (flat: Load / Editor / Bypass / Remove)
                                  (track < 0 ? juce::String ("MASTER") : "TRACK " + juce::String (track + 1).paddedLeft ('0', 2))
                                    + "  FX " + juce::String (slot + 1) + (fx != nullptr ? ": " + fx->getName() : juce::String()));
        m.addSeparator();
        m.addSubMenu ("All FX slots", [&] { juce::PopupMenu all; addEffectItems (all, track); return all; }());
    }

    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (screenArea), [this] (int) { restorePatternFocus(); });
}

void MainComponent::loadEffect (int track, int slot, const juce::PluginDescription& d)
{
    const auto error = track < 0 ? engine.loadMasterEffect (slot, d) : engine.loadEffect (track, slot, d);

    if (error.isNotEmpty())
        return showError (error);

    if (track < 0)  engine.showMasterEffectEditor (slot);
    else            engine.showEffectEditor (track, slot);
}

void MainComponent::showError (const juce::String& error)
{
    trackBox.setText ("ERROR: " + error);
    trackBox.setTextColour (juce::Colour (0xffff6666));
}

void MainComponent::showInstrumentMenu (int track)
{
    juce::PopupMenu m;
    m.addSectionHeader ("TRACK " + juce::String (track + 1).paddedLeft ('0', 2) + " INSTRUMENT");
    addInstrumentItems (m, track);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&instrumentButton), [this] (int) { restorePatternFocus(); });
}

void MainComponent::loadInstrument (int track, const juce::PluginDescription& d)
{
    const auto error = engine.loadInstrument (track, d);

    if (error.isNotEmpty())
        return showError (error);

    engine.showInstrumentEditor (track);
}

void MainComponent::showLoadInstrumentList (int track)
{
    auto* instrument = engine.getInstrument (track);
    auto m = createPluginMenu (engine.getAvailableInstruments(), instrument != nullptr ? instrument->getName() : juce::String(),
                               [this, track] (const juce::PluginDescription& d) { loadInstrument (track, d); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&instrumentButton), [this] (int) { restorePatternFocus(); });
}

void MainComponent::showLoadEffectList (int track)
{
    for (int slot = 0; slot < TrackerEngine::maxEffects; ++slot)
    {
        if (engine.getEffect (track, slot) == nullptr)
        {
            auto m = createPluginMenu (engine.getAvailableEffects(), {},
                                       [this, track, slot] (const juce::PluginDescription& d) { loadEffect (track, slot, d); });
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&fxButton), [this] (int) { restorePatternFocus(); });
            return;
        }
    }

    // Every slot is taken: show the slots so one can be replaced
    showEffectsMenu (track);
}

void MainComponent::showAudioSettings()
{
    // One dialog for everything device-related: MIDI OUT port, MIDI IN (note entry), audio device
    juce::DialogWindow::LaunchOptions o;
    o.dialogTitle = "Audio / MIDI Settings";
    o.dialogBackgroundColour = juce::Colour (0xff888888);
    o.content.setOwned (new AudioMidiSettings (engine, midiInput, patternEditor,
                                               [sp = juce::Component::SafePointer<MainComponent> (this)]
                                               {
                                                   if (sp != nullptr)
                                                       sp->syncFromEditor();
                                               }));
    o.resizable = true;
    o.launchAsync();
}

//==============================================================================
void MainComponent::browseForSample (int track)
{
    // The highlighted file plays in the track (see SamplePreview). An old window goes before its preview
    chooser.reset();
    samplePreview = std::make_unique<SamplePreview> (engine, track);

    chooser = std::make_shared<juce::FileChooser> ("Load a sample into track " + juce::String (track + 1) + "...",
                                                   juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                   engine.getEngine().getAudioFileFormatManager().readFormatManager.getWildcardForAllFormats());

    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this, track] (const juce::FileChooser& fc)
                          {
                              const bool previewed = samplePreview != nullptr && samplePreview->isOn();
                              samplePreview.reset();   // puts the track's own sample back

                              if (const auto file = fc.getResult(); file.existsAsFile())
                              {
                                  // It stays sliced the way the preview played it
                                  const int numSlices = previewed ? engine.getNumPreviewSlices (track) : 1;

                                  if (loadSampleFile (track, file) && numSlices > 1)
                                      engine.setSlices (track, TrackerEngine::getEqualSlices (engine.getSampleEnd (track), numSlices));
                              }

                              patternEditor.grabKeyboardFocus();
                          },
                          samplePreview.get());
}

bool MainComponent::loadSampleFile (int track, const juce::File& f)
{
    const auto error = engine.loadSample (track, f);

    if (error.isNotEmpty())
    {
        trackBox.setText ("ERROR: " + error);
        trackBox.setTextColour (juce::Colour (0xffff6666));
    }

    return error.isEmpty();
}

void MainComponent::importLoop (const juce::File& f, int numSlices)
{
    loadSampleFile (0, f);
    engine.autoSlice (0, numSlices);
}

bool MainComponent::isInterestedInFileDrag (const juce::StringArray& files)
{
    const auto& fm = engine.getEngine().getAudioFileFormatManager().readFormatManager;

    for (auto& f : files)
        if (juce::File (f).hasFileExtension (ProjectFile::fileExtension)
             || fm.findFormatForFileExtension (juce::File (f).getFileExtension()) != nullptr)
            return true;

    return false;
}

void MainComponent::filesDropped (const juce::StringArray& files, int x, int y)
{
    if (files.isEmpty())
        return;

    // A project opens; an audio file goes into the current track
    const juce::File file (files[0]);

    if (file.hasFileExtension (ProjectFile::fileExtension))
        openProjectFile (file);
    else
    {
        // Into the track under the drop (pattern view), else the current track
        int track = currentTrack();

        if (patternEditor.isShowing())
        {
            const auto p = patternEditor.getLocalPoint (this, juce::Point<int> (x, y));

            if (patternEditor.getLocalBounds().contains (p))
            {
                const int t = patternEditor.getTrackAtX (p.x);

                if (t >= 0)
                {
                    track = t;
                    patternEditor.setCursorTrack (t);
                }
            }
        }

        if (engine.getMode (track) != TrackerEngine::Mode::sampler)
            engine.setMode (track, TrackerEngine::Mode::sampler);

        loadSampleFile (track, file);
    }
}

} // namespace lt
