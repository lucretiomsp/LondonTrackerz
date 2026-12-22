#pragma once

#include "Pattern.h"
#include "Chords.h"
#include "Midi2.h"
#include "TrackGate.h"

namespace lt
{

namespace te = tracktion::engine;

//==============================================================================
/**
    One track's CC -> plugin parameter mappings, as the audio thread sees them.
    Immutable once built (on the message thread); the sequencer swaps whole maps.
    The plugins are held so they outlive any map that refers to them.
*/
class CcMap  : public juce::ReferenceCountedObject
{
public:
    using Ptr = juce::ReferenceCountedObjectPtr<CcMap>;

    struct Target
    {
        int cc = 0;
        te::ExternalPlugin::Ptr plugin;
        int paramIndex = 0;
    };

    explicit CcMap (std::vector<Target> t)  : targets (std::move (t))
    {
        for (auto& target : targets)
            mapped[static_cast<size_t> (target.cc & 0x7f)] = true;
    }

    bool isMapped (int cc) const noexcept        { return juce::isPositiveAndBelow (cc, 128) && mapped[static_cast<size_t> (cc)]; }

    /** The parameter value (0..1) a CC value sets. 0..127 sweeps the whole range; a parameter with
        few values (2..128 steps) gets equal zones instead, e.g. 4 values: 00-1F, 20-3F, 40-5F, 60-7F. */
    static float toParamValue (const juce::AudioProcessorParameter& param, int value)
    {
        value = juce::jlimit (0, 127, value);
        const int numSteps = param.getNumSteps();

        if (numSteps >= 2 && numSteps <= 128)
            return static_cast<float> (value * numSteps / 128) / static_cast<float> (numSteps - 1);

        return static_cast<float> (value) / 127.0f;
    }

    /** Sets every parameter mapped to `cc` (see toParamValue).
        Returns false (and does nothing) for an unmapped CC. Any thread. */
    bool apply (int cc, int value) const
    {
        if (! isMapped (cc))
            return false;

        for (auto& t : targets)
        {
            if (t.cc != cc)
                continue;

            // By index each time: a plugin may rebuild its parameter list (e.g. a recompiled Cmajor patch)
            if (auto* instance = t.plugin->getAudioPluginInstance())
            {
                const auto& params = instance->getParameters();

                if (juce::isPositiveAndBelow (t.paramIndex, params.size()))
                {
                    auto* param = params.getUnchecked (t.paramIndex);
                    param->setValue (toParamValue (*param, value));
                }
            }
        }

        return true;
    }

private:
    std::vector<Target> targets;
    std::array<bool, 128> mapped {};
};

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

    static const char* getPluginName()      { return "Soft Computing Tracker Sequencer"; }
    static const char* xmlTypeName;

    //==============================================================================
    /** The patterns to play. The sequencer plays the bank's requested pattern from the start,
        and only switches to a newly requested one when the current pattern ends. */
    void setPatternBank (PatternBank* b) noexcept   { patternBank.store (b, std::memory_order_release); }

    /** The track's mute gate (owned by the engine, shared with the scope tap). The sequencer plays
        nothing while the pattern it plays mutes this track (or solos others), and tells the gate. */
    void setGate (TrackGate* g) noexcept            { gate.store (g, std::memory_order_release); }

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

    /** The instrument's pitch bend range in semitones (what a full bend means), used by the
        slide (S) and vibrato (V) commands, which play through channel pitch bend. */
    static constexpr int defaultBendRange = 2;
    void setBendRange (int semitones) noexcept      { bendRange.store (juce::jlimit (1, 48, semitones)); }
    int getBendRange() const noexcept               { return bendRange.load(); }

    /** How many notes a row can sound at once on this track: 1 = mono (sample tracks: the chord
        commands K / H are ignored), up to Chords::maxVoices for instruments and MIDI OUT. */
    void setChordVoices (int n) noexcept            { chordVoices.store (juce::jlimit (1, Chords::maxVoices, n)); }
    int getChordVoices() const noexcept             { return chordVoices.load(); }

    /** Seeds the dice of the probability (Y) command (tests: reproducible renders). Call while stopped. */
    void setRandomSeed (juce::int64 seed) noexcept  { random.setSeed (seed); }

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

    /** CC -> plugin parameter mappings of this track (message thread). A pattern "C xx vv" whose
        CC is mapped sets the parameters instead of being sent on as MIDI. */
    void setCcMap (CcMap::Ptr newMap)
    {
        {
            const juce::SpinLock::ScopedLockType sl (ccMapLock);
            std::swap (ccMap, newMap);
        }
        // the previous map is released here, on the message thread
    }

    /** A controller from MIDI IN (single producer: the MIDI input thread). Applied at the start
        of the next block if this track maps it, dropped otherwise. */
    void pushLiveCC (int cc, int value) noexcept
    {
        const auto scope = liveCCFifo.write (1);

        if (scope.blockSize1 > 0)
            liveCCs[static_cast<size_t> (scope.startIndex1)] = static_cast<uint16_t> (((cc & 0x7f) << 8) | (value & 0x7f));
    }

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
                              polyPressure, pitchBend, programChange,
                              arpNote,     // note-on unless that note is already sounding (a = velocity)
                              slide,       // bend from `semitones` back to 0 over `duration` samples (0 = cancel)
                              vibrato,     // a = cycles per bar, b = depth (1/16 semitone), for `duration` samples
                              chordNote }; // an extra note of the row's chord: note-on, kept with the main note (a = velocity)

        double samplePos = 0;
        Type type = noteOn;
        int8_t note = -1;
        uint8_t a = 0, b = 0;
        float semitones = 0;
        double duration = 0;
    };

    static constexpr int maxEvents = 256;

    std::atomic<PatternBank*> patternBank { nullptr };
    std::atomic<TrackGate*> gate { nullptr };
    std::atomic<int> trackIndex { 0 };
    std::atomic<bool> deferOnAllNotesOff { false };
    std::atomic<double> bpm { 136.0 };
    std::atomic<int> rowsPerBeat { 4 };
    std::atomic<int> startRow { 0 };
    std::atomic<int> rollCC { defaultRollCC };
    std::atomic<int> bendRange { defaultBendRange };
    std::atomic<int> chordVoices { Chords::maxVoices };
    std::atomic<int> playingRow { -1 }, playingPattern { 0 };
    std::atomic<uint8_t> umpGroup { 0 }, umpChannel { 0 };

    midi2::PacketFifo liveFifo;
    midi2::Midi1Bridge midi1Bridge;

    juce::SpinLock ccMapLock;      // held only to swap the map, or while the audio thread applies a CC
    CcMap::Ptr ccMap;
    juce::AbstractFifo liveCCFifo { 256 };
    std::array<uint16_t, 256> liveCCs {};

    bool applyMappedCC (int cc, int value);
    te::MPESourceID midiSourceID = te::createUniqueMPESourceID();

    // Audio-thread state
    double currentSampleRate = 44100.0;
    double samplesUntilNextRow = 0.0;
    double currentSamplesPerRow = 1.0;
    double expectedBlockStart = 0.0;
    int currentRow = -1;
    int currentPattern = 0;
    int64_t timelineRow = -1;      // row index on the timeline (from 0 at the playback start): the latch key
    int activeNote = -1;
    uint8_t activeVelocity = 0;
    std::array<int, Chords::maxVoices - 1> extraNotes {};   // the other notes of a chord sounding with activeNote
    int numExtraNotes = 0;
    bool wasPlaying = false;
    bool silenced = false;         // the pattern mutes this track (or solos others)
    double gateChangeAt = -1;      // where `silenced` changed in this block (-1 = it didn't)
    int patternPass = 0;           // how many times the current pattern has looped (loop condition I)
    int lastPatternNote = -1;      // the last note the pattern played on this track (slide start, arpeggio base)
    juce::Random random;

    // Pitch modulation (slide + vibrato), sent as channel pitch bend every modInterval
    static constexpr double modRateHz = 200.0;
    double slideOffset = 0, slideDuration = 0, slideElapsed = 0;   // semitones, samples
    double vibratoCyclesPerSample = 0, vibratoDepth = 0, vibratoPhase = 0, vibratoRemaining = 0;
    double samplesUntilModUpdate = 0;
    int lastBend14 = 8192;         // the last bend sent (8192 = centre, -1 = unknown)

    std::array<Event, maxEvents> events;
    int numEvents = 0;

    void scheduleRow (const Pattern&, int row, double samplePos, double samplesPerRow);
    void setSilenced (bool, double samplePos);
    bool rowPasses (const Step&) noexcept;
    void schedule (Event) noexcept;
    void dispatchEvents (int numSamples, double timeOffset, bool holdBack);
    void runModulation (double fromSample, double toSample, double timeOffset);
    void advanceModulation (double samples) noexcept;
    void sendModulation (double timeInBlock, bool force);
    void resetModulation (double timeInBlock);
    bool isModulating() const noexcept      { return ! juce::exactlyEqual (slideOffset, 0.0) || vibratoRemaining > 0; }
    void perform (const Event&, double timeInBlock);
    void releaseActiveNote (double timeInBlock);
    void emit (const midi2::ump::PacketX2&, double timeInBlock);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrackerSequencerPlugin)
};

} // namespace lt
