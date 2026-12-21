#pragma once

#include <JuceHeader.h>
#include "TrackGate.h"

namespace lt
{

namespace te = tracktion::engine;

//==============================================================================
/**
    A do-nothing pass-through plugin at the end of each track's chain (after the sound
    source and the insert FX, before Tracktion's volume/pan) that keeps a tiny ring buffer
    of the track's audio for the header scopes.

    CPU light on purpose: it only keeps every `decimation`-th sample (mono, L+R), so a block
    costs a handful of stores. The UI reads it whenever it feels like it (a few times a second);
    tearing between the writer and the reader is harmless - it's a grainy scope.

    It is also the track's mute: it follows the TrackGate its sequencer sets from the playing
    pattern's mutes / solos, fading the audio out / in over a few ms from where the gate changed
    (the scope then shows silence too).
*/
class ScopeTapPlugin  : public te::Plugin
{
public:
    static constexpr int ringSize = 1024;   // power of two
    static constexpr int decimation = 4;    // ~11 kHz at 44.1 kHz: a ~90 ms window - plenty, and gritty
    static constexpr double gateFadeSeconds = 0.003;

    ScopeTapPlugin (te::PluginCreationInfo info) : te::Plugin (info) {}
    ~ScopeTapPlugin() override                               { notifyListenersOfDeletion(); }

    static const char* getPluginName()                       { return "Soft Computing Tracker Scope"; }
    static inline const char* xmlTypeName = "softComputingTrackerScope";

    //==============================================================================
    /** Message thread: copies the latest `n` samples (n <= ringSize - 64), oldest first. */
    void getLatest (float* out, int n) const noexcept
    {
        n = juce::jmin (n, ringSize - 64);
        const int end = writePos.load (std::memory_order_acquire);

        for (int i = 0; i < n; ++i)
            out[i] = ring[static_cast<size_t> ((end - n + i) & (ringSize - 1))].load (std::memory_order_relaxed);
    }

    /** Message thread: a counter that moves while audio is flowing (to spot a stalled tap). */
    int getWritePosition() const noexcept                    { return writePos.load (std::memory_order_relaxed); }

    /** The track's mute gate (owned by the engine, written by the track's sequencer). */
    void setGate (const TrackGate* g) noexcept               { gate.store (g, std::memory_order_release); }

    //==============================================================================
    juce::String getName() const override                    { return getPluginName(); }
    juce::String getPluginType() override                    { return xmlTypeName; }
    juce::String getShortName (int) override                 { return "Scope"; }
    juce::String getSelectableDescription() override         { return getName(); }

    BusLayout getBusses() const override                     { return BusLayout::singleStereoInOut(); }
    int getNumOutputChannelsGivenInputs (int) override       { return 2; }
    bool takesMidiInput() override                           { return false; }
    bool takesAudioInput() override                          { return true; }
    bool canBeAddedToClip() override                         { return false; }
    bool needsConstantBufferSize() override                  { return false; }

    void initialise (const te::PluginInitialisationInfo& info) override
    {
        phase = 0;
        fadeStep = static_cast<float> (1.0 / std::max (1.0, info.sampleRate * gateFadeSeconds));
    }

    void deinitialise() override                             {}
    void restorePluginStateFromValueTree (const juce::ValueTree&) override {}

    void applyToBuffer (const te::PluginRenderContext& fc) override
    {
        if (fc.destBuffer == nullptr)
            return;

        const auto& buf = *fc.destBuffer;
        const int numCh = buf.getNumChannels();

        if (numCh == 0)
            return;

        applyGate (*fc.destBuffer, fc.bufferStartSample, fc.bufferNumSamples);

        const float* l = buf.getReadPointer (0, fc.bufferStartSample);
        const float* r = buf.getReadPointer (numCh > 1 ? 1 : 0, fc.bufferStartSample);
        const int num = fc.bufferNumSamples;
        int pos = writePos.load (std::memory_order_relaxed);
        int i = phase;

        for (; i < num; i += decimation)
            ring[static_cast<size_t> (pos++ & (ringSize - 1))].store ((l[i] + r[i]) * 0.5f, std::memory_order_relaxed);

        phase = i - num;
        writePos.store (pos, std::memory_order_release);
    }

private:
    void applyGate (juce::AudioBuffer<float>& buf, int start, int num) noexcept
    {
        const auto* g = gate.load (std::memory_order_acquire);
        const float target = g == nullptr || g->open.load (std::memory_order_relaxed) ? 1.0f : 0.0f;

        if (juce::exactlyEqual (gain, target))
        {
            if (juce::exactlyEqual (gain, 0.0f))
                buf.clear (start, num);

            return;
        }

        // The fade starts where the gate changed (a ramp still going carries on from the block start)
        const int changeAt = g != nullptr ? g->changeAt.load (std::memory_order_acquire) : -1;
        const int from = juce::jlimit (0, num, changeAt);
        const float held = gain;

        for (int i = 0; i < num; ++i)
        {
            if (i >= from)
                gain = target > gain ? std::min (target, gain + fadeStep) : std::max (target, gain - fadeStep);

            const float v = i >= from ? gain : held;

            for (int ch = 0; ch < buf.getNumChannels(); ++ch)
                buf.getWritePointer (ch, start)[i] *= v;
        }
    }

    std::atomic<const TrackGate*> gate { nullptr };
    float gain = 1.0f, fadeStep = 0.01f;

    std::array<std::atomic<float>, ringSize> ring {};
    std::atomic<int> writePos { 0 };
    int phase = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScopeTapPlugin)
};

} // namespace lt
