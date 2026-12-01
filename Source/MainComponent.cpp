#include "MainComponent.h"

namespace lt
{

MainComponent::MainComponent (TrackerEngine& e)
    : engine (e), bankBar (e), patternEditor (e), sliceEditor (e),
      midiInput (&e.getEngine().getPropertyStorage().getPropertiesFile())
{
    setLookAndFeel (&lookAndFeel);
    // Popup menus (and other top-level windows) don't inherit a component's LAF — they use the default one.
    juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);

    for (auto* b : { &playButton, &playRowButton, &stopButton, &editButton, &clearButton, &loadButton,
                     &sliceButton, &audioButton, &trackButton, &midiOutButton, &midiInButton, &instrumentButton, &fxButton, &helpButton })
    {
        b->setWantsKeyboardFocus (false);
        b->setMouseClickGrabsKeyboardFocus (false);
        addAndMakeVisible (b);
    }

    for (auto* v : { &bpmBox, &lengthBox, &octaveBox, &stepBox, &velocityBox })
        addAndMakeVisible (v);

    for (auto* i : { &trackBox, &statusBox })
    {
        i->setLabelWidth (72);
        addAndMakeVisible (i);
    }

    addAndMakeVisible (bankBar);
    addAndMakeVisible (patternEditor);
    addChildComponent (sliceEditor);

    // --- transport
    playButton.onClick    = [this] { engine.play (0); syncFromEditor(); };
    playRowButton.onClick = [this] { engine.play (patternEditor.getCursorRow()); syncFromEditor(); };
    stopButton.onClick    = [this] { engine.stop(); syncFromEditor(); };
    editButton.onClick    = [this] { patternEditor.setEditMode (! patternEditor.isEditMode()); syncFromEditor(); };
    clearButton.onClick   = [this] { engine.getPattern().clear(); };
    loadButton.onClick    = [this] { browseForSample (currentTrack()); };
    audioButton.onClick   = [this] { engine.showAudioSettings(); };
    sliceButton.onClick   = [this] { showSliceScreen (! sliceEditor.isVisible()); };
    sliceEditor.onClose   = [this] { showSliceScreen (false); };
    sliceEditor.onNoteKey = [this] (const juce::KeyPress& k) { return patternEditor.handleNoteKey (k, false); };
    sliceEditor.onNoteKeyRelease = [this] (bool force) { patternEditor.releaseNoteKey (force); };
    trackButton.onClick   = [this] { showTrackMenu (currentTrack()); };
    midiOutButton.onClick = [this] { showMidiOutMenu(); };
    midiInButton.onClick  = [this] { showMidiInMenu(); };
    instrumentButton.onClick = [this] { showInstrumentMenu (currentTrack()); };
    fxButton.onClick         = [this] { showEffectsMenu (currentTrack()); };
    helpButton.onClick       = [this] { showHelp(); };

    // --- values
    bpmBox.setValue ((int) engine.getBpm(), juce::dontSendNotification);
    bpmBox.onValueChange = [this] (int v) { engine.setBpm (v); };

    lengthBox.formatter = [] (int v) { return juce::String (v).paddedLeft ('0', 3); };
    lengthBox.onValueChange = [this] (int v) { engine.getPattern().setLength (v); };

    octaveBox.onValueChange = [this] (int v) { patternEditor.setOctave (v); };
    stepBox.onValueChange   = [this] (int v) { patternEditor.setEditStep (v); };

    // Velocity 00-7F, hex like in the pattern (upscaled to 16-bit on the MIDI 2.0 wire)
    velocityBox.formatter = [] (int v) { return hex2 (v); };
    velocityBox.parser    = [] (const juce::String& s) { return s.trim().getHexValue32(); };
    velocityBox.onValueChange = [this] (int v) { patternEditor.setDefaultVelocity (v); };

    patternEditor.onStateChange = [this] { syncFromEditor(); };
    patternEditor.onTrackHeaderClicked = [this] (int track) { showTrackMenu (track); };

    // --- MIDI keyboard: notes go to the cursor's track (only written while the pattern view is up)
    midiInput.onNoteOn  = [this] (int note, int velocity) { patternEditor.midiNoteOn (note, velocity, patternEditor.isVisible()); };
    midiInput.onNoteOff = [this] (int note) { patternEditor.midiNoteOff (note); };

    // Controllers drive mapped plugin parameters (and feed MIDI learn in the plugin windows)
    midiInput.onControllerRealtime = [&e = engine] (int cc, int value) { e.handleLiveCC (cc, value); };
    midiInput.onController = [this] (int cc, int) { if (engine.onLearnCC) engine.onLearnCC (cc); };
    midiInput.setExcludedName (engine.getMidiOutputPortName());
    midiInput.refresh();

    engine.addChangeListener (this);
    engine.onPluginError = [this] (const juce::String& error) { showError (error); };

    setSize (1400, 760);
    syncFromEditor();
    markSaved();   // a fresh session counts as "nothing to save"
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
    juce::PopupMenu::dismissAllActiveMenus();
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
    g.drawText ("LONDONTRACKER", titleArea.reduced (10, 0), juce::Justification::centredLeft);
    g.setFont (trackerFont (13.0f));
    g.drawFittedText (getProjectName().toUpperCase() + "     v0.2  -  8 CHANNELS  -  TRACKTION ENGINE  -  MIDI 2.0",
                      versionArea, juce::Justification::centredRight, 1, 1.0f);

    // Footer: key help
    drawPanel (g, footerArea);
    g.setFont (trackerFont (12.0f, false));
    g.setColour (Palette::panelText);
    g.drawFittedText ("SPACE play  RET from row  ESC edit  A-' keys  Z/X oct  C/V vel  TAB track  1 off  0-F hex  DEL clear  Cmd+I ins  "
                      "Shift+BKSP del row  Shift+arrows select  Cmd+C/X/V  Cmd+Up/Dn transpose  header click: track menu  SK: slice keys\n"
                      "FX:  Cxx vv CC   C14 vv slice   Nxx vv per-note CC   P pn-bend   B bend   A poly-pressure   G program   "
                      "D delay   X cut   R retrig   (ticks: 6 per row, 40 = bend centre)",
                      footerArea.reduced (8, 2), juce::Justification::centred, 3);
}

void MainComponent::resized()
{
    auto r = getLocalBounds();
    titleArea = r.removeFromTop (30);
    footerArea = r.removeFromBottom (44);

    // Title strip: LONDONTRACKER | bank / pattern buttons | version (if there's room)
    versionArea = titleArea.reduced (10, 0);
    versionArea.removeFromLeft (180);
    bankBar.setBounds (versionArea.removeFromLeft (PatternBankBar::getIdealWidth()).reduced (0, 2));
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
    split (col1.removeFromTop (rowH), stopButton, editButton);
    split (col1.removeFromTop (rowH), clearButton, audioButton);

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
    split (col3.removeFromTop (rowH), loadButton, sliceButton, 3, 5);

    controls.removeFromLeft (4);

    // Column 4: current track, status, track menu + MIDI port
    trackBox.setBounds (controls.removeFromTop (rowH).reduced (1));
    statusBox.setBounds (controls.removeFromTop (rowH).reduced (1));
    auto row3 = controls.removeFromTop (rowH);
    const int row3W = row3.getWidth();
    trackButton.setBounds (row3.removeFromLeft (row3W / 4).reduced (1));
    instrumentButton.setBounds (row3.removeFromLeft (row3W / 6).reduced (1));
    fxButton.setBounds (row3.removeFromLeft (row3W / 6).reduced (1));
    helpButton.setBounds (row3.removeFromRight (row3W / 8).reduced (1));
    split (row3, midiOutButton, midiInButton);

    patternEditor.setBounds (r.reduced (4, 2));
    sliceEditor.setBounds (r.reduced (4, 2));
}

//==============================================================================
void MainComponent::syncFromEditor()
{
    const int t = currentTrack();

    octaveBox.setValue (patternEditor.getOctave(), juce::dontSendNotification);
    lengthBox.setValue (engine.getPattern().getLength(), juce::dontSendNotification);
    velocityBox.setValue (patternEditor.getDefaultVelocity(), juce::dontSendNotification);
    editButton.setToggleState (patternEditor.isEditMode(), juce::dontSendNotification);
    playButton.setToggleState (engine.isPlaying(), juce::dontSendNotification);
    sliceEditor.setChannel (t);

    trackBox.setText (juce::String (t + 1).paddedLeft ('0', 2) + "  " + engine.describeChannel (t).toUpperCase()
                      + (engine.isMuted (t) ? "  (MUTED)" : "") + (engine.isSoloed (t) ? "  (SOLO)" : ""));
    trackBox.setTextColour (engine.getMode (t) == TrackerEngine::Mode::midiOut ? Palette::accent : Palette::valueText);
    trackButton.setButtonText ("TRACK " + juce::String (t + 1).paddedLeft ('0', 2));

    const auto port = engine.getMidiOutputPortName();
    midiOutButton.setButtonText ("MIDI OUT: " + (port.isEmpty() ? juce::String ("NONE") : port.toUpperCase()));
    midiInput.setExcludedName (port);   // no feedback through a loopback port
    midiInButton.setButtonText ("MIDI IN: " + midiInput.describe().toUpperCase());
    instrumentButton.setToggleState (engine.getMode (t) == TrackerEngine::Mode::plugin, juce::dontSendNotification);

    const int numFx = engine.getNumEffects (t);
    fxButton.setButtonText (numFx > 0 ? "FX " + juce::String (numFx) + "/" + juce::String (TrackerEngine::maxEffects)
                                      : juce::String ("FX"));
    fxButton.setToggleState (numFx > 0, juce::dontSendNotification);

    loadButton.setEnabled (engine.getMode (t) == TrackerEngine::Mode::sampler);
    timerCallback();
}

void MainComponent::timerCallback()
{
    const auto row = engine.getPlayingRow();
    const auto length = engine.getPattern().getLength();
    const auto name = PatternBank::getName (engine.getCurrentPattern());

    if (row >= 0)
    {
        const auto queued = engine.getQueuedPattern();
        statusBox.setText ("PLAYING  " + name + "  " + juce::String (row + 1).paddedLeft ('0', 3) + "/" + juce::String (length).paddedLeft ('0', 3)
                           + (queued >= 0 ? "  > " + PatternBank::getName (queued) : juce::String()));
        statusBox.setTextColour (juce::Colour (0xff66ff66));
    }
    else
    {
        statusBox.setText ((patternEditor.isEditMode() ? "STOPPED  EDIT  " : "STOPPED  ") + name);
        statusBox.setTextColour (patternEditor.isEditMode() ? juce::Colour (0xffff7777) : Palette::valueText);
    }

    playButton.setToggleState (engine.isPlaying(), juce::dontSendNotification);
}

//==============================================================================
void MainComponent::showSliceScreen (bool shouldShow)
{
    sliceEditor.setChannel (currentTrack());
    sliceEditor.setVisible (shouldShow);
    patternEditor.setVisible (! shouldShow);
    sliceButton.setToggleState (shouldShow, juce::dontSendNotification);

    if (shouldShow)  sliceEditor.grabKeyboardFocus();
    else             patternEditor.grabKeyboardFocus();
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
            showMidiOutMenu();   // no port yet: ask for one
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
    m.addItem ("Mute", true, engine.isMuted (track), [this, track] { engine.setMuted (track, ! engine.isMuted (track)); });
    m.addItem ("Solo", true, engine.isSoloed (track), [this, track] { engine.setSoloed (track, ! engine.isSoloed (track)); });
    m.addItem ("Solo this track only", [this, track] { engine.setSoloExclusive (track); });
    m.addItem ("Clear all mutes and solos", [this] { for (int i = 0; i < TrackerEngine::numChannels; ++i) { engine.setMuted (i, false); engine.setSoloed (i, false); } });
    m.addItem ("MIDI output port...", [this] { showMidiOutMenu(); });
    m.addItem ("MIDI input (note entry)...", [this] { showMidiInMenu(); });

    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [this] (int) { restorePatternFocus(); });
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
    // Unhandled keys bubble up here from the pattern / slice editors
    const auto mods = key.getModifiers();

    if (! mods.isCommandDown())
        return false;

    // Cmd+/ (or Cmd+?)
    if (key.getKeyCode() == '/' || key.getTextCharacter() == '?')
    {
        showHelp();
        return true;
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
        default: break;
    }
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
        window->setName (getProjectName() + " - LondonTracker");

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
    t.setProperty ("editStep", patternEditor.getEditStep(), nullptr);
    t.setProperty ("velocity", patternEditor.getDefaultVelocity(), nullptr);
    t.setProperty ("midiVelocity", patternEditor.isUsingMidiVelocity(), nullptr);
    t.setProperty ("track", patternEditor.getCursorTrack(), nullptr);
    return t;
}

void MainComponent::restoreEditorState (const juce::ValueTree& t)
{
    if (! t.isValid())
        return;

    patternEditor.setOctave (t.getProperty ("octave", patternEditor.getOctave()));
    patternEditor.setEditStep (t.getProperty ("editStep", patternEditor.getEditStep()));
    patternEditor.setDefaultVelocity (t.getProperty ("velocity", patternEditor.getDefaultVelocity()));
    patternEditor.setUsingMidiVelocity (t.getProperty ("midiVelocity", patternEditor.isUsingMidiVelocity()));
    patternEditor.setCursorTrack (juce::jlimit (0, TrackerEngine::numChannels - 1, (int) t.getProperty ("track", 0)));
    stepBox.setValue (patternEditor.getEditStep(), juce::dontSendNotification);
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
        chooser = std::make_shared<juce::FileChooser> ("Open a LondonTracker project...", start, ProjectFile::fileWildcard);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  restorePatternFocus();

                                  if (fc.getResult().existsAsFile())
                                  {
                                      // (already asked: load it directly)
                                      const auto file = fc.getResult();
                                      const auto result = loadProjectFile (file);

                                      if (result.error.isNotEmpty())
                                          showAlert ("Couldn't open the project", result.error);
                                      else if (! result.warnings.isEmpty())
                                          showAlert ("Project opened with problems", result.warnings.joinIntoString ("\n"));
                                  }
                              });
    });
}

void MainComponent::openProjectFile (const juce::File& file)
{
    askToSaveChanges ([this, file]
    {
        const auto result = loadProjectFile (file);

        if (result.error.isNotEmpty())
            showAlert ("Couldn't open the project", result.error);
        else if (! result.warnings.isEmpty())
            showAlert ("Project opened with problems", result.warnings.joinIntoString ("\n"));
    });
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
    if (patternEditor.isVisible())
        patternEditor.grabKeyboardFocus();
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

    if (plugins.isEmpty())
        pluginMenu.addItem ("(none found - scan first)", false, false, nullptr);

    pluginMenu.addSeparator();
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
void MainComponent::addEffectItems (juce::PopupMenu& m, int track)
{
    const auto effects = engine.getAvailableEffects();

    for (int slot = 0; slot < TrackerEngine::maxEffects; ++slot)
    {
        auto* fx = engine.getEffect (track, slot);
        const bool bypassed = engine.isEffectBypassed (track, slot);

        juce::PopupMenu slotMenu;
        slotMenu.addSubMenu (fx != nullptr ? "Replace with" : "Load effect",
                             createPluginMenu (effects, fx != nullptr ? fx->getName() : juce::String(),
                                               [this, track, slot] (const juce::PluginDescription& d) { loadEffect (track, slot, d); }));
        slotMenu.addItem ("Open editor", fx != nullptr, false, [this, track, slot] { engine.showEffectEditor (track, slot); });
        slotMenu.addItem ("Bypass", fx != nullptr, bypassed, [this, track, slot]
                          { engine.setEffectBypassed (track, slot, ! engine.isEffectBypassed (track, slot)); });
        slotMenu.addItem ("Remove", fx != nullptr, false, [this, track, slot] { engine.removeEffect (track, slot); });

        const auto name = fx != nullptr ? fx->getName() + (bypassed ? "  (bypassed)" : "") : juce::String ("(empty)");
        m.addSubMenu ("FX " + juce::String (slot + 1) + ": " + name, slotMenu);
    }

    if (engine.getMode (track) == TrackerEngine::Mode::midiOut)
    {
        m.addSeparator();
        m.addItem ("(bypassed in MIDI out mode)", false, false, nullptr);
    }
}

void MainComponent::showEffectsMenu (int track)
{
    juce::PopupMenu m;
    m.addSectionHeader ("TRACK " + juce::String (track + 1).paddedLeft ('0', 2) + " INSERT FX  (after the instrument)");
    addEffectItems (m, track);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&fxButton), [this] (int) { restorePatternFocus(); });
}

void MainComponent::loadEffect (int track, int slot, const juce::PluginDescription& d)
{
    const auto error = engine.loadEffect (track, slot, d);

    if (error.isNotEmpty())
        return showError (error);

    engine.showEffectEditor (track, slot);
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

void MainComponent::showMidiOutMenu()
{
    const auto ports = engine.getMidiOutputPorts();
    const auto current = engine.getMidiOutputPortName();

    juce::PopupMenu m;
    m.addSectionHeader ("MIDI OUTPUT PORT  (tracks in MIDI out mode)");
    m.addItem ("None", true, current.isEmpty(), [this] { engine.setMidiOutputPort ({}); });

    if (ports.isEmpty())
        m.addItem ("(no MIDI outputs found)", false, false, nullptr);

    for (const auto& p : ports)
        m.addItem (p.name, true, p.name == current, [this, id = p.id] { engine.setMidiOutputPort (id); });

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&midiOutButton));
}

void MainComponent::showMidiInMenu()
{
    const auto selection = midiInput.getSelection();
    const auto outPort = engine.getMidiOutputPortName();

    auto select = [this] (const juce::String& id)
    {
        midiInput.setSelection (id);
        syncFromEditor();
    };

    juce::PopupMenu m;
    m.addSectionHeader ("MIDI INPUT  (notes into the current track)");
    m.addItem ("All inputs" + (outPort.isNotEmpty() ? "  (except " + outPort + ")" : juce::String()),
               true, selection.isEmpty(), [select] { select ({}); });
    m.addItem ("None", true, selection == MidiInputHandler::noneID, [select] { select (MidiInputHandler::noneID); });
    m.addSeparator();

    const auto devices = juce::MidiInput::getAvailableDevices();

    if (devices.isEmpty())
        m.addItem ("(no MIDI inputs found)", false, false, nullptr);

    for (const auto& d : devices)
        m.addItem (d.name, true, d.identifier == selection, [select, id = d.identifier] { select (id); });

    m.addSeparator();
    m.addItem ("Use played velocity (else the VELOCITY box)", true, patternEditor.isUsingMidiVelocity(),
               [this] { patternEditor.setUsingMidiVelocity (! patternEditor.isUsingMidiVelocity()); });
    m.addItem ("Rescan devices", [this] { midiInput.refresh(); syncFromEditor(); });

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&midiInButton), [this] (int) { restorePatternFocus(); });
}

//==============================================================================
void MainComponent::browseForSample (int track)
{
    chooser = std::make_shared<juce::FileChooser> ("Load a sample into track " + juce::String (track + 1) + "...",
                                                   juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                   engine.getEngine().getAudioFileFormatManager().readFormatManager.getWildcardForAllFormats());

    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this, track] (const juce::FileChooser& fc)
                          {
                              if (fc.getResult().existsAsFile())
                                  loadSampleFile (track, fc.getResult());

                              patternEditor.grabKeyboardFocus();
                          });
}

void MainComponent::loadSampleFile (int track, const juce::File& f)
{
    const auto error = engine.loadSample (track, f);

    if (error.isNotEmpty())
    {
        trackBox.setText ("ERROR: " + error);
        trackBox.setTextColour (juce::Colour (0xffff6666));
    }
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

void MainComponent::filesDropped (const juce::StringArray& files, int, int)
{
    if (files.isEmpty())
        return;

    // A project opens; an audio file goes into the current track
    const juce::File file (files[0]);

    if (file.hasFileExtension (ProjectFile::fileExtension))
        openProjectFile (file);
    else
        loadSampleFile (currentTrack(), file);
}

} // namespace lt
