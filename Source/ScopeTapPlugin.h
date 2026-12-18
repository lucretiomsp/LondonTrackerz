#pragma once

#include <JuceHeader.h>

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
*/
class ScopeTapPlugin  : public te::Plugin
{
public:
    static constexpr int ringSize = 1024;   // power of two
    static constexpr int decimation = 4;    // ~11 kHz at 44.1 kHz: a ~90 ms window - plenty, and gritty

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

    void initialise (const te::PluginInitialisationInfo&) override   { phase = 0; }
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
    std::array<std::atomic<float>, ringSize> ring {};
    std::atomic<int> writePos { 0 };
    int phase = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScopeTapPlugin)
};

} // namespace lt
