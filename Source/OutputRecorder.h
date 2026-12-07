#pragma once

#include <JuceHeader.h>

namespace lt
{

namespace te = tracktion::engine;

//==============================================================================
/**
    REC: records exactly what goes to the audio device (master FX, master volume, live tweaks,
    MIDI IN playing - everything but MIDI OUT tracks, which sound on external gear).

    Armed, it opens a new WAV take when the transport starts (TrackerEngine::play) and closes
    it `tailSeconds` after the transport stops, so reverb / delay tails ring out. Pressing play
    during the tail closes that take and starts a new one.

    The audio is streamed to disk: a tap installed as Tracktion's global output processor copies
    each device block into a ThreadedWriter FIFO (~2 s), a background thread writes the file.
    Memory stays at the FIFO size however long the take; disk is ~17 MB/min (24-bit stereo, 48 kHz).
*/
class OutputRecorder  : private juce::Timer
{
public:
    static constexpr double tailSeconds = 5.0;

    explicit OutputRecorder (te::DeviceManager& dm)
        : deviceManager (dm)
    {
        writerThread.startThread();
        deviceManager.setGlobalOutputAudioProcessor (std::make_unique<Tap> (state));
    }

    ~OutputRecorder() override
    {
        stopTimer();
        onTakeFinished = nullptr;
        closeTake();
        deviceManager.setGlobalOutputAudioProcessor (nullptr);
        writerThread.stopThread (2000);
    }

    //==============================================================================
    /** REC button: armed = the next play starts a take. Disarming closes a running take at once. */
    void setArmed (bool shouldBeArmed)
    {
        if (armed == shouldBeArmed)
            return;

        armed = shouldBeArmed;

        if (! armed)
            closeTake();
    }

    bool isArmed() const noexcept                   { return armed; }

    /** True while a take is being written (also during the tail after stop). */
    bool isRecording() const noexcept               { return threadedWriter != nullptr; }
    bool isInTail() const noexcept                  { return isRecording() && tailing; }

    /** Length of the running take (or of the last one when stopped), in seconds. */
    double getTakeSeconds() const noexcept
    {
        const double sr = state->sampleRate.load();
        const auto end = isRecording() ? state->samplesSeen.load() : takeEndSample;
        return sr > 0 ? (double) juce::jmax ((juce::int64) 0, end - takeStartSample) / sr : 0.0;
    }

    /** Takes go here (default ~/Music/LondonTracker), named LondonTracker-<date>-<time>.wav. */
    juce::File getFolder() const                    { return folder; }
    void setFolder (const juce::File& f)            { folder = f; }

    /** The last finished take (or the running one). */
    juce::File getLastTake() const                  { return lastTake; }

    /** Called (message thread) when a take has been closed and is complete on disk. */
    std::function<void (const juce::File&)> onTakeFinished;

    //==============================================================================
    /** Transport about to start: opens a new take when armed. Returns an error, or empty. */
    juce::String transportStarted()
    {
        if (! armed)
            return {};

        closeTake();
        return openTake();
    }

    /** Transport stopped: the take keeps going for tailSeconds, then closes itself. */
    void transportStopped()
    {
        if (! isRecording() || tailing)
            return;

        tailing = true;
        tailStartSample = state->samplesSeen.load();
        tailStartMs = juce::Time::getMillisecondCounterHiRes();
        startTimerHz (20);
    }

private:
    //==============================================================================
    struct State
    {
        juce::SpinLock lock;                                        // guards writer (held briefly by open/close)
        juce::AudioFormatWriter::ThreadedWriter* writer = nullptr;
        std::atomic<juce::int64> samplesSeen { 0 };                  // device samples since start (rec or not)
        std::atomic<juce::int64> samplesDropped { 0 };               // FIFO full (disk too slow)
        std::atomic<double> sampleRate { 44100.0 };
    };

    /** Runs at the very end of Tracktion's device callback, on the final output buffer. */
    struct Tap  : public juce::AudioProcessor
    {
        explicit Tap (std::shared_ptr<State> s) : state (std::move (s)) {}

        const juce::String getName() const override              { return "LondonTracker REC"; }
        void prepareToPlay (double sr, int) override             { if (sr > 0) state->sampleRate = sr; }
        void releaseResources() override                         {}

        void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
        {
            const int num = buffer.getNumSamples();
            state->samplesSeen += num;

            const juce::SpinLock::ScopedTryLockType sl (state->lock);

            if (! sl.isLocked() || state->writer == nullptr || buffer.getNumChannels() == 0)
                return;

            const float* l = buffer.getReadPointer (0);
            const float* r = buffer.getNumChannels() > 1 ? buffer.getReadPointer (1) : l;

            if (l == nullptr) l = r;
            if (r == nullptr) r = l;

            if (l == nullptr)
                return;

            const float* chans[] = { l, r, nullptr };

            if (! state->writer->write (chans, num))
                state->samplesDropped += num;
        }

        double getTailLengthSeconds() const override             { return 0.0; }
        bool acceptsMidi() const override                        { return false; }
        bool producesMidi() const override                       { return false; }
        juce::AudioProcessorEditor* createEditor() override      { return nullptr; }
        bool hasEditor() const override                          { return false; }
        int getNumPrograms() override                            { return 1; }
        int getCurrentProgram() override                         { return 0; }
        void setCurrentProgram (int) override                    {}
        const juce::String getProgramName (int) override         { return {}; }
        void changeProgramName (int, const juce::String&) override {}
        void getStateInformation (juce::MemoryBlock&) override   {}
        void setStateInformation (const void*, int) override     {}

        std::shared_ptr<State> state;
    };

    //==============================================================================
    juce::String openTake()
    {
        if (! folder.createDirectory())
            return "REC: can't create the folder " + folder.getFullPathName();

        auto file = folder.getChildFile ("LondonTracker-" + juce::Time::getCurrentTime().formatted ("%Y-%m-%d-%H%M%S") + ".wav")
                          .getNonexistentSibling();

        const double sr = deviceManager.getSampleRate() > 0 ? deviceManager.getSampleRate() : state->sampleRate.load();
        std::unique_ptr<juce::OutputStream> out (file.createOutputStream());

        if (out == nullptr)
            return "REC: can't write " + file.getFullPathName();

        auto writer = juce::WavAudioFormat().createWriterFor (out, juce::AudioFormatWriterOptions{}
                                                                       .withSampleRate (sr)
                                                                       .withNumChannels (2)
                                                                       .withBitsPerSample (24));
        if (writer == nullptr)
        {
            out.reset();
            file.deleteFile();
            return "REC: can't create a WAV writer at " + juce::String (sr) + " Hz";
        }

        // ~2 s of FIFO: plenty for the disk thread, ~0.8 MB at 48 kHz
        threadedWriter = std::make_unique<juce::AudioFormatWriter::ThreadedWriter> (writer.release(), writerThread,
                                                                                     juce::roundToInt (sr * 2.0));
        state->samplesDropped = 0;
        takeStartSample = state->samplesSeen.load();
        lastTake = file;
        tailing = false;

        const juce::SpinLock::ScopedLockType sl (state->lock);
        state->writer = threadedWriter.get();
        return {};
    }

    void closeTake()
    {
        stopTimer();
        tailing = false;

        if (threadedWriter == nullptr)
            return;

        {
            const juce::SpinLock::ScopedLockType sl (state->lock);
            state->writer = nullptr;
        }

        takeEndSample = state->samplesSeen.load();
        threadedWriter.reset();   // flushes what's left in the FIFO and finalises the WAV header

        if (state->samplesDropped.load() > 0)
            DBG ("REC: " << state->samplesDropped.load() << " samples dropped (disk too slow)");

        if (onTakeFinished != nullptr)
            onTakeFinished (lastTake);
    }

    void timerCallback() override
    {
        if (! tailing)
        {
            stopTimer();
            return;
        }

        const auto tailSamples = (juce::int64) (tailSeconds * state->sampleRate.load());
        const bool tailDone = state->samplesSeen.load() - tailStartSample >= tailSamples;

        // (if the device stops calling back, don't wait forever)
        const bool timedOut = juce::Time::getMillisecondCounterHiRes() - tailStartMs > (tailSeconds + 2.0) * 1000.0;

        if (tailDone || timedOut)
            closeTake();
    }

    //==============================================================================
    te::DeviceManager& deviceManager;
    std::shared_ptr<State> state = std::make_shared<State>();
    juce::TimeSliceThread writerThread { "LondonTracker REC writer" };
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> threadedWriter;

    juce::File folder = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("LondonTracker");
    juce::File lastTake;
    bool armed = false, tailing = false;
    juce::int64 takeStartSample = 0, takeEndSample = 0, tailStartSample = 0;
    double tailStartMs = 0;

    JUCE_DECLARE_NON_COPYABLE (OutputRecorder)
};

} // namespace lt
