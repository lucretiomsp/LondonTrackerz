#pragma once

#include <JuceHeader.h>

namespace lt
{

//==============================================================================
/**
    The audio input: always metered (peak per block, read by the mixer's INPUT row) and recorded into
    RAM for TAKE SAMPLE (1 or 2 channels, up to maxSeconds).

    The device callback appends into a buffer allocated up front (no allocation on the audio
    thread); the message thread reads the part written so far with snapshot(), so the waveform
    can grow live while recording.
*/
class SampleRecorder  : private juce::AudioIODeviceCallback
{
public:
    static constexpr double maxSeconds = 60.0;

    explicit SampleRecorder (juce::AudioDeviceManager& dm) : deviceManager (dm)   { deviceManager.addAudioCallback (this); }
    ~SampleRecorder() override                      { deviceManager.removeAudioCallback (this); }

    //==============================================================================
    /** Input trim in dB, applied to the meter and the take. */
    void setGainDb (float dB) noexcept              { gainDb = dB; gain = juce::Decibels::decibelsToGain (dB, -60.0f); }
    float getGainDb() const noexcept                { return gainDb; }

    /** Peak per side since the last call, in dB (-100 = silence / no input). */
    std::pair<float, float> getAndClearLevels() noexcept
    {
        return { juce::Decibels::gainToDecibels (peakL.exchange (0.0f), -100.0f),
                 juce::Decibels::gainToDecibels (peakR.exchange (0.0f), -100.0f) };
    }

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
        capacity = static_cast<int> (maxSeconds * sampleRate);

        if (data.getNumChannels() != numChannels || data.getNumSamples() != capacity)
            data.setSize (numChannels, capacity);

        data.clear();
        written = 0;
        recording = true;
        return {};
    }

    /** Stops recording; what was captured stays available through snapshot(). */
    void stop()
    {
        if (! recording)
            return;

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
        // The input is never played back (no monitoring - a live mic + speakers feeds back). We may be
        // handed the real output buffer, and on some devices it aliases the input: always leave it
        // silent, after the input has been read (every return below runs this).
        struct SilenceOutputs
        {
            float* const* out; int numOut, numSamples;
            ~SilenceOutputs()
            {
                for (int c = 0; c < numOut; ++c)
                    if (out[c] != nullptr)
                        juce::FloatVectorOperations::clear (out[c], numSamples);
            }
        } silence { out, numOut, numSamples };

        const float g = gain.load();
        float pl = 0.0f, pr = 0.0f;

        for (int c = 0; c < numIn && c < 2; ++c)
        {
            if (in[c] == nullptr)
                continue;

            const auto r = juce::FloatVectorOperations::findMinAndMax (in[c], numSamples);
            (c == 0 ? pl : pr) = g * juce::jmax (std::abs (r.getStart()), std::abs (r.getEnd()));
        }

        if (numIn == 1)
            pr = pl;

        if (pl > peakL.load())  peakL.store (pl);
        if (pr > peakR.load())  peakR.store (pr);

        if (! recording.load())
            return;

        const int pos = written.load();
        const int n = juce::jmin (numSamples, capacity - pos);

        if (n <= 0)
            return;

        for (int c = 0; c < numChannels; ++c)
        {
            const float* src = c < numIn ? in[c] : (numIn > 0 ? in[0] : nullptr);

            if (src != nullptr)
                juce::FloatVectorOperations::copyWithMultiply (data.getWritePointer (c) + pos, src, g, n);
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
    std::atomic<float> gain { 1.0f }, peakL { 0.0f }, peakR { 0.0f };
    float gainDb = 0.0f;
};

} // namespace lt
