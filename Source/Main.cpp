#include "MainComponent.h"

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

        // Headless self-test:  LondonTracker --render <out.wav>
        // Writes a short demo pattern and renders it offline through the full engine path.
        auto args = juce::StringArray::fromTokens (commandLine, true);

        if (auto i = args.indexOf ("--render"); i >= 0)
        {
            const auto out = juce::File::getCurrentWorkingDirectory().getChildFile (args[i + 1].unquoted());
            auto& p = trackerEngine->getPattern();
            const int notes[] = { 60, 63, 67, 72 };

            for (int r = 0; r < 32; r += 4)
                p.setStep (r, { notes[(r / 4) % 4], (uint16_t) (0xffff - r * 0x0600) });

            p.setStep (30, { lt::Step::noteOff, 0 });

            const bool ok = trackerEngine->renderToFile (out, 4.0);
            std::cout << (ok ? "Rendered " : "Render FAILED ") << out.getFullPathName() << std::endl;
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return;
        }

        // UI snapshot for docs / visual checks:  LondonTracker --snapshot <out.png>
        if (auto i = args.indexOf ("--snapshot"); i >= 0)
        {
            const auto out = juce::File::getCurrentWorkingDirectory().getChildFile (args[i + 1].unquoted());
            auto& p = trackerEngine->getPattern();

            for (int r = 0; r < 32; r += 2)
                p.setStep (r, { 48 + (r * 5) % 24, (uint16_t) (0xffff - r * 0x0700) });

            p.setStep (7, { lt::Step::noteOff, 0 });

            lt::MainComponent mc (*trackerEngine);
            const auto image = mc.createComponentSnapshot (mc.getLocalBounds(), true, 1.0f);
            out.deleteFile();
            juce::FileOutputStream os (out);
            juce::PNGImageFormat().writeImageToStream (image, os);
            std::cout << "Snapshot " << out.getFullPathName() << std::endl;
            quit();
            return;
        }

        mainWindow = std::make_unique<MainWindow> (getApplicationName(), *trackerEngine);
    }

    void shutdown() override
    {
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
};

START_JUCE_APPLICATION (LondonTrackerApplication)
