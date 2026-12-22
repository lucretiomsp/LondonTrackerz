#pragma once

#include "TrackerEngine.h"
#include "TrackerLookAndFeel.h"

namespace lt
{

//==============================================================================
/**
    The strip inside the LOAD SAMPLE file window: plays the highlighted file in the track
    (TrackerEngine::previewSample) and has the PREVIEW on / off switch (remembered).

    Files are read on a background thread; highlighting another file drops the one being read.
    Deleting it puts the track's own sample back.
*/
class SamplePreview  : public juce::FilePreviewComponent
{
public:
    SamplePreview (TrackerEngine& e, int trackToUse)  : engine (e), track (trackToUse)
    {
        onButton.setToggleState (getSettings().getBoolValue (settingsKey, true), juce::dontSendNotification);
        onButton.setWantsKeyboardFocus (false);   // the arrow keys stay with the file list
        onButton.setMouseClickGrabsKeyboardFocus (false);
        onButton.onClick = [this]
        {
            getSettings().setValue (settingsKey, isOn());
            update();
        };

        addAndMakeVisible (onButton);
        setOpaque (true);
        setSize (420, 34);
        update();
    }

    ~SamplePreview() override
    {
        ++*request;   // the file being read is dropped
        engine.endSamplePreview (track);
    }

    bool isOn() const                                       { return onButton.getToggleState(); }
    void setOn (bool on)                                    { onButton.setToggleState (on, juce::sendNotificationSync); }
    const juce::String& getStatus() const noexcept          { return status; }

    void selectedFileChanged (const juce::File& newFile) override
    {
        if (newFile != file)   // (also called when the window changes folder)
        {
            file = newFile;
            update();
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Palette::panel);
        g.setColour (Palette::panelText);
        g.setFont (trackerFont (13.0f));
        g.drawFittedText (status, getStatusArea(), juce::Justification::centredLeft, 1);
    }

    void resized() override
    {
        onButton.setBounds (8, 5, 100, 24);
    }

private:
    static constexpr const char* settingsKey = "londonTrackerSamplePreview";

    TrackerEngine& engine;
    const int track;
    juce::File file;
    juce::String status;
    juce::ToggleButton onButton { "PREVIEW" };

    // Counts the files asked for: a reader whose number is no longer the latest one gives up
    std::shared_ptr<std::atomic<int>> request = std::make_shared<std::atomic<int>> (0);
    juce::ThreadPool reader { 1 };   // last: its job ends before the rest goes

    juce::PropertiesFile& getSettings() const               { return engine.getEngine().getPropertyStorage().getPropertiesFile(); }
    juce::Rectangle<int> getStatusArea() const              { return { 116, 5, getWidth() - 124, 24 }; }

    void setStatus (const juce::String& text)
    {
        status = text;
        repaint();
    }

    void update()
    {
        const int number = ++*request;

        if (engine.getMode (track) != TrackerEngine::Mode::sampler)
        {
            onButton.setEnabled (false);
            setStatus ("NOT A SAMPLER TRACK");
            return;
        }

        if (! isOn() || ! file.existsAsFile())
        {
            engine.endSamplePreview (track);
            setStatus ({});
            return;
        }

        setStatus ("...");

        // What plays now goes on until the new file is ready
        reader.addJob ([safeThis = juce::Component::SafePointer<SamplePreview> (this), latest = request, number, f = file,
                        &formats = engine.getEngine().getAudioFileFormatManager().readFormatManager]
        {
            auto decoded = TrackerEngine::decodeSample (formats, f, [&latest, number] { return latest->load() != number; });

            juce::MessageManager::callAsync ([safeThis, latest, number, sample = std::move (decoded)]
            {
                if (safeThis != nullptr && latest->load() == number)
                    safeThis->play (sample);
            });
        });
    }

    void play (const TrackerEngine::DecodedSample& sample)
    {
        if (sample.buffer == nullptr)
        {
            engine.endSamplePreview (track);
            setStatus (sample.error.toUpperCase());
            return;
        }

        engine.previewSample (track, sample.buffer, sample.sampleRate);
        setStatus (juce::String (sample.buffer->getNumSamples() / sample.sampleRate, 2) + " S  "
                    + juce::String (sample.sampleRate / 1000.0, 1) + " KHZ  "
                    + (sample.buffer->getNumChannels() > 1 ? "STEREO" : "MONO"));
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SamplePreview)
};

} // namespace lt
