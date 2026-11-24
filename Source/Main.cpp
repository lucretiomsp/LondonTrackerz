#include "MainComponent.h"
#include "SelfTests.h"

//==============================================================================
class LondonTrackerApplication  : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override       { return ProjectInfo::projectName; }
    const juce::String getApplicationVersion() override    { return ProjectInfo::versionString; }
    bool moreThanOneInstanceAllowed() override             { return false; }

    void initialise (const juce::String& commandLine) override
    {
        trackerEngine = std::make_unique<lt::TrackerEngine>();

        if (runSelfTest (juce::StringArray::fromTokens (commandLine, true)))
            return;

        mainWindow = std::make_unique<MainWindow> (getApplicationName(), *trackerEngine);
    }

    void shutdown() override
    {
        midiTest = nullptr;
        mainWindow = nullptr;
        trackerEngine = nullptr;
    }

    void systemRequestedQuit() override                    { quit(); }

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
        }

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

    /** Handles the --render / --snapshot / --slicetest / --miditest options (see SelfTests.h). */
    bool runSelfTest (const juce::StringArray& args)
    {
        auto argFile = [&] (int i) { return juce::File::getCurrentWorkingDirectory().getChildFile (args[i + 1].unquoted()); };

        if (auto i = args.indexOf ("--render"); i >= 0)
        {
            lt::selftest::fillDemoPattern (trackerEngine->getPattern());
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

        if (auto i = args.indexOf ("--slicetest"); i >= 0)
        {
            argFile (i).createDirectory();
            lt::selftest::runSliceTest (*trackerEngine, argFile (i));
            quit();
            return true;
        }

        if (auto i = args.indexOf ("--miditest"); i >= 0)
        {
            midiTest = std::make_unique<lt::selftest::MidiOutTest> (*trackerEngine, argFile (i), [this] { quit(); });
            return true;
        }

        return false;
    }
};

START_JUCE_APPLICATION (LondonTrackerApplication)
