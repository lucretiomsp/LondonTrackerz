#include "MainComponent.h"
#include "SelfTests.h"

//==============================================================================
class SoftComputingTrackerApplication  : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override       { return ProjectInfo::projectName; }
    const juce::String getApplicationVersion() override    { return ProjectInfo::versionString; }
    // Single instance, except for the plugin-scanner child process Tracktion launches from this same binary
    // and the offline self-tests (UI snapshots, plugin renders) so they can run while the app is open
    bool moreThanOneInstanceAllowed() override
    {
        const auto cl = getCommandLineParameters();
        return isPluginScanProcess (cl) || cl.contains ("--snapshot") || cl.contains ("--helpsnapshot")
                || cl.contains ("--plugintest") || cl.contains ("--fxtest") || cl.contains ("--projecttest")
                || cl.contains ("--cctest") || cl.contains ("--mutesolotest") || cl.contains ("--rangetest")
                || cl.contains ("--scopetest") || cl.contains ("--projectload") || cl.contains ("--undotest") || cl.contains ("--transposetest") || cl.contains ("--fadetest") || cl.contains ("--randomtest")
                || cl.contains ("--duplicatetest") || cl.contains ("--swingtest") || cl.contains ("--patternmutetest") || cl.contains ("--sliceundotest") || cl.contains ("--appendtest") || cl.contains ("--samplepreviewtest") || cl.contains ("--cmajorviewtest") || cl.contains ("--cmajortest") || cl.contains ("--scaletest")
                || cl.contains ("--filltest") || cl.contains ("--menuhovertest") || cl.contains ("--mixertest") || cl.contains ("--monotest") || cl.contains ("--liveplugintest")
                || cl.contains ("--melodictest") || cl.contains ("--chordtest") || cl.contains ("--playheadtest") || cl.contains ("--tunetest")
                || cl.contains ("--detecttest") || cl.contains ("--midiexporttest") || cl.contains ("--autoscantest") || cl.contains ("--auwindowtest");
    }

    static bool isPluginScanProcess (const juce::String& commandLine)
    {
        return commandLine.contains ("PluginScan");   // = PluginScanHelpers::commandLineUID (private to Tracktion)
    }

    /** The app used to be called LondonTracker: on the first run under the new name, carry over its
        settings (audio device, plugin list, MIDI input) from Tracktion's old prefs folder. */
    static void migrateSettingsFromOldName()
    {
        const auto appData = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
        const auto oldSettings = appData.getChildFile ("LondonTracker").getChildFile ("Settings.xml");
        const auto newSettings = appData.getChildFile (ProjectInfo::projectName).getChildFile ("Settings.xml");

        if (oldSettings.existsAsFile() && ! newSettings.exists())
        {
            newSettings.getParentDirectory().createDirectory();
            oldSettings.copyFileTo (newSettings);
        }
    }

    void initialise (const juce::String& commandLine) override
    {
        if (isPluginScanProcess (commandLine) && te::PluginManager::startChildProcessPluginScan (commandLine))
            return;

        migrateSettingsFromOldName();
        trackerEngine = std::make_unique<lt::TrackerEngine>();

        if (runSelfTest (juce::StringArray::fromTokens (commandLine, true)))
            return;

        trackerEngine->startPluginAutoScan();   // new / changed VST3 + AU plugins, in the background
        mainWindow = std::make_unique<MainWindow> (getApplicationName(), *trackerEngine);
        openProjectsIn (commandLine);   // "Soft Computing Tracker" song.ltproj
    }

    /** macOS sends documents opened from the Finder (double-click, dropped on the Dock icon) here too. */
    void anotherInstanceStarted (const juce::String& commandLine) override
    {
        openProjectsIn (commandLine);
    }

    void shutdown() override
    {
        midiTest = nullptr;
        midiFxTest = nullptr;
        midiInTest = nullptr;
        bankTest = nullptr;
        recordTest = nullptr;
        mainWindow = nullptr;
        trackerEngine = nullptr;
    }

    void systemRequestedQuit() override
    {
        // Offer to save first (Cancel keeps the app running)
        if (auto* mc = mainWindow != nullptr ? mainWindow->getMainComponent() : nullptr)
            mc->askToSaveChanges ([] { quit(); });
        else
            quit();
    }

    //==============================================================================
    class MainWindow  : public juce::DocumentWindow
    {
    public:
        MainWindow (const juce::String& name, lt::TrackerEngine& e)
            : DocumentWindow (name, lt::Palette::panel, DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new lt::MainComponent (e), true);
            setResizable (true, true);
            setResizeLimits (900, 480, 4000, 3000);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);

           #if JUCE_MAC
            juce::MenuBarModel::setMacMainMenu (getMainComponent());   // File: New / Open / Save / Save As
           #else
            setMenuBar (getMainComponent());   // Windows / Linux: the same File menu in the window
           #endif
        }

        ~MainWindow() override
        {
           #if JUCE_MAC
            juce::MenuBarModel::setMacMainMenu (nullptr);
           #else
            setMenuBar (nullptr);
           #endif
        }

        lt::MainComponent* getMainComponent()   { return dynamic_cast<lt::MainComponent*> (getContentComponent()); }

        void closeButtonPressed() override
        {
            JUCEApplication::getInstance()->systemRequestedQuit();
        }

    private:
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
    };

private:
    std::unique_ptr<lt::TrackerEngine> trackerEngine;
    std::unique_ptr<MainWindow> mainWindow;
    std::unique_ptr<lt::selftest::MidiOutTest> midiTest;
    std::unique_ptr<lt::selftest::MidiOutFxTest> midiFxTest;
    std::unique_ptr<lt::selftest::MidiInTest> midiInTest;
    std::unique_ptr<lt::selftest::PatternBankTest> bankTest;
    std::unique_ptr<lt::selftest::RecordTest> recordTest;

    /** Opens the first .ltproj named on a command line (asks to save changes first); a .wav is a loop sent
        from MiniDaw: it goes into track 1, auto-sliced. */
    void openProjectsIn (const juce::String& commandLine)
    {
        auto* mc = mainWindow != nullptr ? mainWindow->getMainComponent() : nullptr;

        if (mc == nullptr)
            return;

        for (const auto& token : juce::StringArray::fromTokens (commandLine, true))
        {
            const auto file = juce::File::getCurrentWorkingDirectory().getChildFile (token.unquoted());

            if (file.hasFileExtension (lt::ProjectFile::fileExtension) && file.existsAsFile())
            {
                mc->openProjectFile (file);
                return;
            }

            if (file.hasFileExtension ("wav") && file.existsAsFile())   // "Send to Tracker" from MiniDaw
            {
                // the slice count is in the name: "loop_s<count>.wav"
                const auto count = file.getFileNameWithoutExtension().fromLastOccurrenceOf ("_s", false, false).getIntValue();
                mc->importLoop (file, count >= 2 ? count : 16);
                return;
            }
        }
    }

    /** Handles the --render / --snapshot / --slicetest / --plugintest / --miditest options (see SelfTests.h). */
    bool runSelfTest (const juce::StringArray& args)
    {
        auto argFile = [&] (int i) { return juce::File::getCurrentWorkingDirectory().getChildFile (args[i + 1].unquoted()); };

        if (auto i = args.indexOf ("--render"); i >= 0)
        {
            lt::selftest::fillDemoPattern (trackerEngine->getPattern());

            if (auto c = args.indexOf ("--crush"); c >= 0)   // optional: --crush 12|8 on every channel
                for (int ch = 0; ch < lt::TrackerEngine::numChannels; ++ch)
                    trackerEngine->setCrushBits (ch, args[c + 1].getIntValue());

            const bool ok = trackerEngine->renderToFile (argFile (i), 4.0);
            std::cout << (ok ? "Rendered " : "Render FAILED ") << argFile (i).getFullPathName() << std::endl;
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--snapshot"); i >= 0)
        {
            lt::selftest::fillDemoPattern (trackerEngine->getPattern());
            trackerEngine->setMode (3, lt::TrackerEngine::Mode::midiOut);
            trackerEngine->setMuted (2, true);
            lt::MainComponent mc (*trackerEngine);
            lt::selftest::writePng (mc, argFile (i));
            std::cout << "Snapshot " << argFile (i).getFullPathName() << std::endl;
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--helpsnapshot"); i >= 0)
        {
            lt::MainComponent mc (*trackerEngine);   // installs the tracker look-and-feel as default
            lt::HelpWindow hw;
            auto& help = hw.getContent();
            const auto out = argFile (i);

            // One PNG per tab, each with the tab strip and the whole page:
            // out.png = START, out_<tab>.png for the others
            for (int p = 0; p < help.getNumPages(); ++p)
            {
                help.showPage (p);
                help.setSize (help.getWidth(), help.getFullHeight());

                const auto file = p == 0 ? out
                                         : out.getSiblingFile (out.getFileNameWithoutExtension() + "_"
                                                                 + help.getPageName (p).toLowerCase().replaceCharacter (' ', '-')
                                                                 + out.getFileExtension());
                lt::selftest::writePng (help, file);
                std::cout << "Help snapshot " << file.getFullPathName()
                          << "  (" << help.getPageName (p) << ", " << help.getHeight() << " px)" << std::endl;
            }
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--slicetest"); i >= 0)
        {
            argFile (i).createDirectory();
            lt::selftest::runSliceTest (*trackerEngine, argFile (i));
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--slicekeystest"); i >= 0)
        {
            setApplicationReturnValue (lt::selftest::runSliceKeysTest (*trackerEngine, argFile (i)) ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--plugintest"); i >= 0)
        {
            const bool ok = lt::selftest::runPluginTest (*trackerEngine, argFile (i), argFile (i + 1));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--cmajortest"); i >= 0)
        {
            setApplicationReturnValue (lt::selftest::runCmajorTest (*trackerEngine, argFile (i)) ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--cmajorviewtest"); i >= 0)
        {
            // Patches without a GUI get the app's generic view (cmajorViews/generic-patch-view.js)
            // in place of Cmajor's; Cmajor's other web assets are left alone
            namespace cm = lt::cmajor;
            const auto patches = cm::getBundledPatchesFolder();
            const auto generic = juce::String ("cmaj_api/cmaj-generic-patch-view.js");
            const auto ours = cm::getViewsFolder().getChildFile ("generic-patch-view.js").loadFileAsString();
            juce::StringArray report;
            bool ok = true;

            auto check = [&] (bool condition, const juce::String& what)
            {
                report.add ((condition ? "ok    " : "FAIL  ") + what);
                ok = ok && condition;
            };

            check (ours.contains ("lt-generic-patch-view"), "CmajorViews/generic-patch-view.js is bundled");
            check (cm::readWebResource (generic) == ours, "generic view = the app's (no patch)");
            check (cm::readWebResource (generic, patches.getChildFile ("StereoDelay/StereoDelay.cmajorpatch")) == ours,
                   "generic view = the app's (StereoDelay)");
            check (cm::readWebResource ("cmaj_api/cmaj-patch-view.js").contains ("createPatchView"),
                   "cmaj_api/cmaj-patch-view.js is still Cmajor's");
            check (cm::readWebResource ("cmaj_api/assets/cmajor-logo.svg").contains ("<svg"),
                   "Cmajor logo still served");
            check (cm::hasWebResource ("cmaj_api/assets/softcomputing-logo.png", cm::getViewsFolder().getChildFile ("softcomputing-logo.png")),
                   "Soft Computing logo served byte for byte");
            check (cm::readWebResource ("gui/index.js", patches.getChildFile ("TX81Z/TX81Z.cmajorpatch")).contains ("TX81ZView"),
                   "a patch's own GUI (TX81Z) is untouched");

            report.add (ok ? "cmajorviewtest PASSED" : "cmajorviewtest FAILED");
            argFile (i).replaceWithText (report.joinIntoString ("\n") + "\n");
            std::cout << report.joinIntoString ("\n") << std::endl;
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--monotest"); i >= 0)
        {
            // optional instrument file after the WAV (default: the bundled TX81Z patch)
            const auto instr = args[i + 2].isNotEmpty() && ! args[i + 2].startsWith ("--") ? argFile (i + 1) : juce::File();
            const bool ok = lt::selftest::runMonoTest (*trackerEngine, argFile (i), instr);
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--liveplugintest"); i >= 0)
        {
            // Once launched: macOS only gives the app the keyboard after initialise() has returned
            juce::Timer::callAfterDelay (1000, [this, file = argFile (i)]
            {
                // (not inside the timer callback: the test runs the message loop, which would fire it again)
                juce::MessageManager::callAsync ([this, file]
                {
                    const bool ok = lt::selftest::runLivePluginTest (*trackerEngine, file);
                    setApplicationReturnValue (ok ? 0 : 1);
                    quit();
                });
            });
            return true;
        }

        if (auto i = args.indexOf ("--auwindowtest"); i >= 0)
        {
            const bool ok = lt::selftest::runAudioUnitWindowTest (*trackerEngine, argFile (i));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--fxtest"); i >= 0)
        {
            const bool ok = lt::selftest::runFxTest (*trackerEngine, argFile (i), argFile (i + 1), argFile (i + 2));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--projecttest"); i >= 0)
        {
            // optional instrument / effect plugin files after the project file
            auto optionalFile = [&] (int k) { return args[k].isNotEmpty() && ! args[k].startsWith ("--") ? argFile (k - 1) : juce::File(); };
            const bool ok = lt::selftest::runProjectTest (*trackerEngine, argFile (i), optionalFile (i + 2), optionalFile (i + 3));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--projectload"); i >= 0)
        {
            const bool ok = lt::selftest::runProjectLoadTest (*trackerEngine, argFile (i), argFile (i + 1));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--cctest"); i >= 0)
        {
            const bool ok = lt::selftest::runCcMapTest (*trackerEngine, argFile (i), argFile (i + 1));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--scopetest"); i >= 0)
        {
            const bool ok = lt::selftest::runScopeTest (*trackerEngine, argFile (i));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--mixertest"); i >= 0)
        {
            // optional effect plugin file after the PNG: goes on master FX slot 1
            const auto fx = args[i + 2].isNotEmpty() && ! args[i + 2].startsWith ("--") ? argFile (i + 1) : juce::File();
            const bool ok = lt::selftest::runMixerTest (*trackerEngine, argFile (i), fx);
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--mutesolotest"); i >= 0)
        {
            const bool ok = lt::selftest::runMuteSoloTest (*trackerEngine, argFile (i));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--patternmutetest"); i >= 0)
        {
            const bool ok = lt::selftest::runPatternMuteTest (*trackerEngine, argFile (i));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--undotest"); i >= 0)
        {
            const bool ok = lt::selftest::runUndoTest (*trackerEngine, argFile (i));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--midiexporttest"); i >= 0)
        {
            const bool ok = lt::selftest::runMidiExportTest (*trackerEngine, argFile (i));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--duplicatetest"); i >= 0)
        {
            const bool ok = lt::selftest::runDuplicateTest (*trackerEngine, argFile (i));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--swingtest"); i >= 0)
        {
            const bool ok = lt::selftest::runSwingTest (*trackerEngine, argFile (i));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--sliceundotest"); i >= 0)
        {
            const bool ok = lt::selftest::runSliceUndoTest (*trackerEngine, argFile (i));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--appendtest"); i >= 0)
        {
            const bool ok = lt::selftest::runAppendTest (*trackerEngine, argFile (i));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--samplepreviewtest"); i >= 0)
        {
            const bool ok = lt::selftest::runSamplePreviewTest (*trackerEngine, argFile (i));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--scaletest"); i >= 0)
        {
            const bool ok = lt::selftest::runScaleTest (*trackerEngine, argFile (i));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--randomtest"); i >= 0)
        {
            const bool ok = lt::selftest::runRandomTest (*trackerEngine, argFile (i));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--fadetest"); i >= 0)
        {
            const bool ok = lt::selftest::runFadeTest (*trackerEngine, argFile (i));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--transposetest"); i >= 0)
        {
            const bool ok = lt::selftest::runTransposeTest (*trackerEngine, argFile (i));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--melodictest"); i >= 0)
        {
            const bool ok = lt::selftest::runMelodicFxTest (*trackerEngine, argFile (i));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--autoscantest"); i >= 0)
        {
            const bool ok = lt::selftest::runAutoScanTest (*trackerEngine, argFile (i));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--chordtest"); i >= 0)
        {
            const bool ok = lt::selftest::runChordTest (*trackerEngine, argFile (i));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--menuhovertest"); i >= 0)
        {
            const bool ok = lt::selftest::runMenuHoverTest (*trackerEngine, argFile (i));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--filltest"); i >= 0)
        {
            const bool ok = lt::selftest::runFillTest (*trackerEngine, argFile (i));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--rangetest"); i >= 0)
        {
            const bool ok = lt::selftest::runRangeTest (*trackerEngine, argFile (i));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--tunetest"); i >= 0)
        {
            const bool ok = lt::selftest::runTuneTest (*trackerEngine, argFile (i));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--detecttest"); i >= 0)
        {
            // --detecttest <sample> [songBpm]: what DETECT / REPITCH make of any sample (prints to stdout)
            const auto sample = argFile (i);
            const double song = args.size() > i + 2 ? args[i + 2].getDoubleValue() : 0.0;
            const bool ok = lt::selftest::runDetectTest (*trackerEngine, sample, song);
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--playheadtest"); i >= 0)
        {
            const bool ok = lt::selftest::runPlayheadTest (*trackerEngine, argFile (i));
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--banktest"); i >= 0)
        {
            bankTest = std::make_unique<lt::selftest::PatternBankTest> (*trackerEngine, argFile (i), [] { quit(); });
            return true;
        }

        if (auto i = args.indexOf ("--rectest"); i >= 0)
        {
            recordTest = std::make_unique<lt::selftest::RecordTest> (*trackerEngine, argFile (i), [] { quit(); });
            return true;
        }

        if (auto i = args.indexOf ("--miditest"); i >= 0)
        {
            midiTest = std::make_unique<lt::selftest::MidiOutTest> (*trackerEngine, argFile (i), [] { quit(); });
            return true;
        }

        if (auto i = args.indexOf ("--midifxtest"); i >= 0)
        {
            midiFxTest = std::make_unique<lt::selftest::MidiOutFxTest> (*trackerEngine, argFile (i), [] { quit(); });
            return true;
        }

        if (auto i = args.indexOf ("--midiintest"); i >= 0)
        {
            midiInTest = std::make_unique<lt::selftest::MidiInTest> (*trackerEngine, argFile (i), [] { quit(); });
            return true;
        }

        return false;
    }
};

START_JUCE_APPLICATION (SoftComputingTrackerApplication)
