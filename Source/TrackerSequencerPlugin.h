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

    Pattern data uses MIDI 1.0 ranges (0..127); values are upscaled to MIDI 2.0
    resolution with the spec's min-centre-max rule when packets are built.
*/
class TrackerSequencerPlugin  : public te::Plugin
{
public:
    TrackerSequencerPlugin (te::PluginCreationInfo);
    ~TrackerSequencerPlugin() override;

    static const char* getPluginName()      { return "LondonTracker Sequencer"; }
    static const char* xmlTypeName;

    //==============================================================================
    /** The patterns to play. The sequencer plays the bank's requested pattern from the start,
        and only switches to a newly requested one when the current pattern ends. */
    void setPatternBank (PatternBank* b) noexcept   { patternBank.store (b, std::memory_order_release); }

    /** Which pattern column (track) this sequencer plays. */
    void setTrackIndex (int t) noexcept             { trackIndex.store (juce::jlimit (0, Pattern::numTracks - 1, t)); }
    int getTrackIndex() const noexcept              { return trackIndex.load(); }

    void setBpm (double newBpm) noexcept            { bpm.store (juce::jlimit (20.0, 999.0, newBpm)); }
    double getBpm() const noexcept                  { return bpm.load(); }

    void setRowsPerBeat (int rpb) noexcept          { rowsPerBeat.store (juce::jlimit (1, 32, rpb)); }
    int getRowsPerBeat() const noexcept             { return rowsPerBeat.load(); }

    /** The row playback starts from when the transport starts. */
    void setStartRow (int row) noexcept             { startRow.store (std::max (0, row)); }

    /** Roll CC: a "C xx vv" with xx = this CC isn't sent; it rolls the row's note instead,
        repeating it at vv hits per beat through the row (max maxRollHits per row). Per row only. */
    static constexpr int defaultRollCC = 30;
    static constexpr int maxRollHits = 32;
    void setRollCC (int cc) noexcept                { rollCC.store (juce::jlimit (0, 119, cc)); }
    int getRollCC() const noexcept                  { return rollCC.load(); }

    /** MIDI 2.0 addressing: UMP group (0-15) and channel (0-15). */
    void setDestination (uint8_t group, uint8_t channel) noexcept
    {
        umpGroup.store (group & 0x0f);
        umpChannel.store (channel & 0x0f);
    }

    /** The row being played, or -1 when stopped. Safe to call from any thread. */
    int getPlayingRow() const noexcept              { return playingRow.load (std::memory_order_acquire); }

    /** The bank index of the pattern being played (meaningful while getPlayingRow() >= 0). */
    int getPlayingPattern() const noexcept          { return playingPattern.load (std::memory_order_acquire); }

    /** Queue a MIDI 2.0 packet from the message thread (e.g. note audition). */
    bool sendLivePacket (const midi2::ump::PacketX2& p) noexcept   { return liveFifo.push (p); }

    uint8_t getGroup() const noexcept               { return umpGroup.load(); }
    uint8_t getChannel() const noexcept             { return umpChannel.load(); }

    /** For tracks routed to a MIDI output device. Tracktion's MIDI dispatcher keeps re-sending
        note-offs while a block flagged "all notes off" (e.g. the first block after Play) is still
        queued, which would kill notes from that same block. With this on, events of such a block
        are held back and played at the start of the next one.
    */
    void setDeferOnAllNotesOff (bool shouldDefer) noexcept      { deferOnAllNotesOff.store (shouldDefer); }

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
    /** A musical event scheduled at a sample position relative to the current block.
        Note-relative events use note = -1 to mean "whatever note is sounding then".
    */
    struct Event
    {
        enum Type : uint8_t { noteOn, noteOff, releaseActive, cc, perNoteCC, perNotePitch,
                              polyPressure, pitchBend, programChange };

        double samplePos = 0;
        Type type = noteOn;
        int8_t note = -1;
        uint8_t a = 0, b = 0;
    };

    static constexpr int maxEvents = 128;

    std::atomic<PatternBank*> patternBank { nullptr };
    std::atomic<int> trackIndex { 0 };
    std::atomic<bool> deferOnAllNotesOff { false };
    std::atomic<double> bpm { 136.0 };
    std::atomic<int> rowsPerBeat { 4 };
    std::atomic<int> startRow { 0 };
    std::atomic<int> rollCC { defaultRollCC };
    std::atomic<int> playingRow { -1 }, playingPattern { 0 };
    std::atomic<uint8_t> umpGroup { 0 }, umpChannel { 0 };

    midi2::PacketFifo liveFifo;
    midi2::Midi1Bridge midi1Bridge;
    te::MPESourceID midiSourceID = te::createUniqueMPESourceID();

    // Audio-thread state
    double currentSampleRate = 44100.0;
    double samplesUntilNextRow = 0.0;
    double expectedBlockStart = 0.0;
    int currentRow = -1;
    int currentPattern = 0;
    int64_t timelineRow = -1;      // row index on the timeline (from 0 at the playback start): the latch key
    int activeNote = -1;
    uint8_t activeVelocity = 0;
    bool wasPlaying = false;

    std::array<Event, maxEvents> events;
    int numEvents = 0;

    void scheduleRow (const Pattern&, int row, double samplePos, double samplesPerRow);
    void schedule (Event) noexcept;
    void dispatchEvents (int numSamples, double timeOffset, bool holdBack);
    void perform (const Event&, double timeInBlock);
    void releaseActiveNote (double timeInBlock);
    void emit (const midi2::ump::PacketX2&, double timeInBlock);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrackerSequencerPlugin)
};

} // namespace lt
