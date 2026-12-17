#pragma once

#include <JuceHeader.h>

namespace lt
{

//==============================================================================
/**
    TAKE SAMPLE: records the audio input device (1 or 2 channels) into RAM, up to maxSeconds.

    The device callback appends into a buffer allocated up front (no allocation on the audio
    thread); the message thread reads the part written so far with snapshot(), so the waveform
    can grow live while recording.
*/
class SampleRecorder  : private juce::AudioIODeviceCallback
{
public:
    static constexpr double maxSeconds = 120.0;

    explicit SampleRecorder (juce::AudioDeviceManager& dm) : deviceManager (dm) {}
    ~SampleRecorder() override                      { stop(); }

    /** Starts recording. Returns an error text, or empty on success. */
    juce::String start()
    {
        if (recording)
            return {};

        auto* device = deviceManager.getCurrentAudioDevice();

        if (device == nullptr)
            return "No audio device";

        const int numIn = juce::jmin (2, device->getActiveInputChannels().countNumberOfSetBits());

        if (numIn == 0)
            return "No audio input - pick one in AUDIO";

        sampleRate = device->getCurrentSampleRate();
        numChannels = numIn;
        capacity = (int) (maxSeconds * sampleRate);
        data.setSize (numChannels, capacity);
        data.clear();
        written = 0;
        recording = true;
        deviceManager.addAudioCallback (this);
        return {};
    }

    /** Stops recording; what was captured stays available through snapshot(). */
    void stop()
    {
        if (! recording)
            return;

        deviceManager.removeAudioCallback (this);
        recording = false;
    }

    bool isRecording() const noexcept               { return recording; }
    double getSampleRate() const noexcept           { return sampleRate; }
    double getSeconds() const noexcept              { return sampleRate > 0 ? written.load() / sampleRate : 0.0; }

    /** Copy of everything captured so far (empty buffer when nothing yet). */
    std::shared_ptr<juce::AudioBuffer<float>> snapshot() const
    {
        const int n = written.load();
        auto b = std::make_shared<juce::AudioBuffer<float>> (juce::jmax (1, numChannels), n);

        for (int c = 0; c < b->getNumChannels(); ++c)
            b->copyFrom (c, 0, data, c, 0, n);

        return b;
    }

private:
    void audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut,
                                           int numSamples, const juce::AudioIODeviceCallbackContext&) override
    {
        for (int c = 0; c < numOut; ++c)
            if (out[c] != nullptr)
                juce::FloatVectorOperations::clear (out[c], numSamples);   // (other callbacks mix in their own)

        const int pos = written.load();
        const int n = juce::jmin (numSamples, capacity - pos);

        if (n <= 0)
            return;

        for (int c = 0; c < numChannels; ++c)
        {
            const float* src = c < numIn ? in[c] : (numIn > 0 ? in[0] : nullptr);

            if (src != nullptr)
                std::memcpy (data.getWritePointer (c) + pos, src, (size_t) n * sizeof (float));
        }

        written.store (pos + n);
    }

    void audioDeviceAboutToStart (juce::AudioIODevice*) override {}
    void audioDeviceStopped() override {}

    juce::AudioDeviceManager& deviceManager;
    juce::AudioBuffer<float> data;
    std::atomic<int> written { 0 };
    int capacity = 0, numChannels = 2;
    double sampleRate = 44100.0;
    std::atomic<bool> recording { false };
};

} // namespace lt
