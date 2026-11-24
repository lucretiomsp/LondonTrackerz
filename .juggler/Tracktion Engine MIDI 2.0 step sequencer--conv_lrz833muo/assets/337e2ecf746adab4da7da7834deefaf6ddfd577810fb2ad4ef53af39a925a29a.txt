#pragma once

#include "Pattern.h"
#include "Midi2.h"

namespace lt
{

namespace te = tracktion::engine;

//==============================================================================
/**
    A Tracktion plugin that plays a tracker Pattern.

    It sits at the top of a track's plugin chain and generates MIDI 2.0 packets
    sample-accurately from its own row clock (so BPM changes apply on the next row,
    like a hardware tracker). The packets go through a midi2::Midi1Bridge into the
    track's MIDI stream, which feeds the SamplerPlugin below it.
*/
class TrackerSequencerPlugin  : public te::Plugin
{
public:
    TrackerSequencerPlugin (te::PluginCreationInfo);
    ~TrackerSequencerPlugin() override;

    static const char* getPluginName()      { return "LondonTracker Sequencer"; }
    static const char* xmlTypeName;

    //==============================================================================
    void setPattern (Pattern* p) noexcept           { pattern.store (p, std::memory_order_release); }

    void setBpm (double newBpm) noexcept            { bpm.store (juce::jlimit (20.0, 999.0, newBpm)); }
    double getBpm() const noexcept                  { return bpm.load(); }

    void setRowsPerBeat (int rpb) noexcept          { rowsPerBeat.store (juce::jlimit (1, 32, rpb)); }
    int getRowsPerBeat() const noexcept             { return rowsPerBeat.load(); }

    /** The row playback starts from when the transport starts. */
    void setStartRow (int row) noexcept             { startRow.store (std::max (0, row)); }

    /** MIDI 2.0 addressing: UMP group (0-15) and channel (0-15). */
    void setDestination (uint8_t group, uint8_t channel) noexcept
    {
        umpGroup.store (group & 0x0f);
        umpChannel.store (channel & 0x0f);
    }

    /** The row being played, or -1 when stopped. Safe to call from any thread. */
    int getPlayingRow() const noexcept              { return playingRow.load (std::memory_order_acquire); }

    /** Queue a MIDI 2.0 packet from the message thread (e.g. note audition). */
    bool sendLivePacket (const midi2::ump::PacketX2& p) noexcept   { return liveFifo.push (p); }

    uint8_t getGroup() const noexcept               { return umpGroup.load(); }
    uint8_t getChannel() const noexcept             { return umpChannel.load(); }

    //==============================================================================
    juce::String getName() const override                    { return getPluginName(); }
    juce::String getPluginType() override                    { return xmlTypeName; }
    juce::String getShortName (int) override                 { return "TrkSeq"; }
    juce::String getSelectableDescription() override         { return getName(); }

    BusLayout getBusses() const override                     { return BusLayout::singleStereoInOut(); }
    bool takesMidiInput() override                           { return true; }
    bool takesAudioInput() override                          { return true; }
    bool producesAudioWhenNoAudioInput() override            { return true; }
    bool canBeAddedToClip() override                         { return false; }

    void initialise (const te::PluginInitialisationInfo&) override;
    void deinitialise() override                             {}
    void applyToBuffer (const te::PluginRenderContext&) override;
    void restorePluginStateFromValueTree (const juce::ValueTree&) override {}

private:
    //==============================================================================
    std::atomic<Pattern*> pattern { nullptr };
    std::atomic<double> bpm { 125.0 };
    std::atomic<int> rowsPerBeat { 4 };
    std::atomic<int> startRow { 0 };
    std::atomic<int> playingRow { -1 };
    std::atomic<uint8_t> umpGroup { 0 }, umpChannel { 0 };

    midi2::PacketFifo liveFifo;
    midi2::Midi1Bridge midi1Bridge;
    te::MPESourceID midiSourceID = te::createUniqueMPESourceID();

    // Audio-thread state
    double currentSampleRate = 44100.0;
    double samplesUntilNextRow = 0.0;
    double expectedBlockStart = 0.0;
    int currentRow = -1;
    int activeNote = -1;
    bool wasPlaying = false;

    void emit (const midi2::ump::PacketX2&, double timeInBlock);
    void triggerRow (const Pattern&, int row, double timeInBlock);
    void releaseActiveNote (double timeInBlock);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrackerSequencerPlugin)
};

} // namespace lt
