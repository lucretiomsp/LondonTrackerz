#pragma once

#include <JuceHeader.h>

namespace lt
{

namespace te = tracktion::engine;

//==============================================================================
/**
    Where the tracks' audio waits, during one device block, for the multitrack REC.

    The tracks may be processed on different threads: each one appends its part of the block to
    its own buffer, and the recorder's output tap, which runs after all of them, takes the lot and
    writes it together with the master. So every file starts, runs and ends on the same sample.

    They're filled all the time, recording or not (a small copy per block): PLAY opens the take and
    starts the transport at once, so the very first block already has to be complete.
*/
struct StemBuffers
{
    static constexpr int numTracks = 8;
    static constexpr int maxFrames = 8192;   // longest device block

    struct Track
    {
        std::vector<float> left = std::vector<float> (static_cast<size_t> (maxFrames)),
                           right = std::vector<float> (static_cast<size_t> (maxFrames));
        std::atomic<int> fill { 0 };
    };

    std::array<Track, static_cast<size_t> (numTracks)> tracks;

    /** Audio thread(s): appends to a track's current block. */
    void push (int track, const float* l, const float* r, int num) noexcept
    {
        auto& t = tracks[static_cast<size_t> (track)];
        const int fill = t.fill.load (std::memory_order_relaxed);
        const int n = juce::jmin (num, maxFrames - fill);

        if (n <= 0)
            return;

        juce::FloatVectorOperations::copy (t.left.data() + fill, l, n);
        juce::FloatVectorOperations::copy (t.right.data() + fill, r, n);
        t.fill.store (fill + n, std::memory_order_release);
    }
};

//==============================================================================
/**
    A pass-through plugin right after a track's volume / pan: hands the post-fader audio to the
    multitrack REC (StemBuffers), which uses it while such a take is running.
*/
class StemTapPlugin  : public te::Plugin
{
public:
    StemTapPlugin (te::PluginCreationInfo info) : te::Plugin (info) {}
    ~StemTapPlugin() override                                { notifyListenersOfDeletion(); }

    static const char* getPluginName()                       { return "Soft Computing Tracker Stem"; }
    static inline const char* xmlTypeName = "softComputingTrackerStem";

    /** The buffers are owned by the engine; nullptr detaches. */
    void setTarget (StemBuffers* b, int trackIndex) noexcept
    {
        track.store (trackIndex, std::memory_order_relaxed);
        buffers.store (b, std::memory_order_release);
    }

    //==============================================================================
    juce::String getName() const override                    { return getPluginName(); }
    juce::String getPluginType() override                    { return xmlTypeName; }
    juce::String getShortName (int) override                 { return "Stem"; }
    juce::String getSelectableDescription() override         { return getName(); }

    BusLayout getBusses() const override                     { return BusLayout::singleStereoInOut(); }
    int getNumOutputChannelsGivenInputs (int) override       { return 2; }
    bool takesMidiInput() override                           { return false; }
    bool takesAudioInput() override                          { return true; }
    bool canBeAddedToClip() override                         { return false; }
    bool needsConstantBufferSize() override                  { return false; }

    void initialise (const te::PluginInitialisationInfo&) override {}
    void deinitialise() override                             {}
    void restorePluginStateFromValueTree (const juce::ValueTree&) override {}

    void applyToBuffer (const te::PluginRenderContext& fc) override
    {
        auto* b = buffers.load (std::memory_order_acquire);

        if (b == nullptr || fc.isRendering || fc.destBuffer == nullptr || fc.destBuffer->getNumChannels() == 0)
            return;

        const auto& buf = *fc.destBuffer;
        b->push (track.load (std::memory_order_relaxed),
                 buf.getReadPointer (0, fc.bufferStartSample),
                 buf.getReadPointer (buf.getNumChannels() > 1 ? 1 : 0, fc.bufferStartSample),
                 fc.bufferNumSamples);
    }

private:
    std::atomic<StemBuffers*> buffers { nullptr };
    std::atomic<int> track { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StemTapPlugin)
};

} // namespace lt
