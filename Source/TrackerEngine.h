#pragma once

#include "TrackerSequencerPlugin.h"
#include "SlicerSamplerPlugin.h"
#include "ScopeTapPlugin.h"
#include "StemTapPlugin.h"
#include "OutputRecorder.h"
#include "SampleRecorder.h"
#include "PluginHosting.h"
#include "PluginAutoScan.h"

namespace lt
{

//==============================================================================
/**
    Owns the Tracktion Engine, the Edit and the tracker's channels.

    Each of the Pattern::numTracks channels is a Tracktion AudioTrack:

        [TrackerSequencerPlugin (column n)] -> MIDI -> [SlicerSamplerPlugin] -> [instrument plugin]
            -> [FX 1..4] -> [scope tap] -> volume/pan -> master: [master FX 1..4] -> master volume -> output

    In SAMPLER mode the track outputs audio to the master; in MIDI OUT mode the track's
    output is the selected MIDI port, so the sequencer's MIDI (on the channel's MIDI
    channel) goes to the hardware/virtual port, timed by Tracktion. In PLUGIN mode the
    slicer is bypassed (MIDI passes through) and the channel's own VST3/AU instrument
    (one mono-timbral instance per channel) makes the sound. Disabled plugins are
    bypassed, so the slicer and the instrument are only enabled in their own mode.

    Listeners (ChangeBroadcaster) are told when samples, slices or channel settings change.
*/
class TrackerEngine  : public juce::ChangeBroadcaster,
                       private juce::Timer
{
public:
    static constexpr int numChannels = Pattern::numTracks;
    static constexpr int rootNote = SlicerSamplerPlugin::rootNote;   // C-3 (MIDI 60)

    enum class Mode { sampler, midiOut, plugin };

    TrackerEngine();
    ~TrackerEngine() override;

    te::Engine& getEngine() noexcept                { return engine; }
    /** The current pattern: the one playing, or (when stopped) the selected one. */
    Pattern& getPattern() noexcept                  { return patterns.get (getCurrentPattern()); }
    Pattern& getPattern (int index) noexcept        { return patterns.get (index); }

    //==============================================================================
    // Pattern banks: PatternBank::numBanks x PatternBank::patternsPerBank patterns
    /** Index (0..numPatterns-1) of the pattern playing, or the selected one when stopped. */
    int getCurrentPattern() const;

    /** The pattern waiting to start at the end of the playing one, or -1. */
    int getQueuedPattern() const;

    /** Stopped: switches now. Playing: queues it, it starts when the playing pattern ends
        (selecting the playing pattern cancels the queue). */
    void selectPattern (int index);

    //==============================================================================
    void play (int fromRow = 0);
    void stop();
    bool isPlaying() const;

    /** Metronome: Tracktion's click track, always 4/4 at the song tempo, audible while playing. */
    void setMetronome (bool on);
    bool isMetronome() const;

    /** REC: when armed, play() starts a WAV take of the device output (multitrack: plus one file
        per track, post-fader) and stop() ends it after a 5 s tail (see OutputRecorder). */
    OutputRecorder& getRecorder() noexcept          { return *recorder; }

    /** TAKE SAMPLE: records the audio input into a sampler channel's sample. The sample is updated
        while recording (updateSampleTake, called from the UI timer) and finalised by stopSampleTake. */
    juce::String startSampleTake (int channel);
    void stopSampleTake();
    void updateSampleTake();
    bool isTakingSample() const noexcept            { return sampleRecorder != nullptr && sampleRecorder->isRecording(); }
    /** The audio input: meter and input gain (the mixer's INPUT row). */
    SampleRecorder& getInput() noexcept             { return *sampleRecorder; }
    int getTakeChannel() const noexcept             { return takeChannel; }
    double getTakeSeconds() const noexcept          { return sampleRecorder != nullptr ? sampleRecorder->getSeconds() : 0.0; }

    void setBpm (double bpm);
    double getBpm() const;

    int getPlayingRow() const;
    /** The sequencer that drives the playhead display: the first audible track's. */
    const TrackerSequencerPlugin& getLeadSequencer() const;

    //==============================================================================
    // Per channel
    Mode getMode (int channel) const                { return channels[static_cast<size_t> (channel)].mode; }
    void setMode (int channel, Mode);

    /** MIDI channel 1..16 used by this channel (for MIDI OUT and for the sampler). */
    int getMidiChannel (int channel) const          { return channels[static_cast<size_t> (channel)].midiChannel; }
    void setMidiChannel (int channel, int midiChannel);

    /** Mute / solo belong to each pattern (Pattern::isMuted...): these read and set the current
        pattern's, so they change when another pattern starts playing. */
    bool isMuted (int channel) const;
    void setMuted (int channel, bool);

    /** Solo: while any track is soloed, only soloed tracks play. */
    bool isSoloed (int channel) const;
    void setSoloed (int channel, bool);
    /** Solo this track alone (clears every other solo); soloing an already exclusive track clears it. */
    void setSoloExclusive (int channel);
    bool isAnySoloed() const;
    /** False when the track is muted, or silenced because other tracks are soloed. */
    bool isAudible (int channel) const;

    /** Slice keys mode: typed notes become C-3 + "C14 xx" (slice xx = semitones above C-3). */
    bool isSliceKeys (int channel) const            { return channels[static_cast<size_t> (channel)].sliceKeys; }
    void setSliceKeys (int channel, bool);

    /** CC number (0..119, default 20) that selects the slice: used by the slicer, slice keys
        entry and slice auditioning (also what's sent to MIDI OUT). */
    int getSliceCC (int channel) const              { return channels[static_cast<size_t> (channel)].sliceCC; }
    void setSliceCC (int channel, int cc);

    /** CC number (0..119, default 30) whose "C xx vv" rolls the row's note (vv hits per row). */
    /** Notes a row can sound at once: sample tracks are mono (chord FX K / H ignored), instruments and MIDI OUT take chords. */
    int getChordVoices (int channel) const          { return getMode (channel) == Mode::sampler ? 1 : Chords::maxVoices; }
    int getRollCC (int channel) const               { return channels[static_cast<size_t> (channel)].sequencer->getRollCC(); }
    void setRollCC (int channel, int cc);

    /** Pitch bend range of the track's instrument in semitones (default 2): how far slide (S) and
        vibrato (V) bend. Also sets the sampler's range; for plugins / MIDI out set the same in the synth. */
    int getBendRange (int channel) const            { return channels[static_cast<size_t> (channel)].sequencer->getBendRange(); }
    void setBendRange (int channel, int semitones);

    /** Sampler bitcrusher: 0 = off, 12 or 8 bit. */
    int getCrushBits (int channel) const            { return channels[static_cast<size_t> (channel)].slicer->getCrushBits(); }
    void setCrushBits (int channel, int bits);

    /** Sampler tune in cents (-2400..+2400, 0 = original pitch). */
    int getTuneCents (int channel) const            { return channels[static_cast<size_t> (channel)].slicer->getTuneCents(); }
    void setTuneCents (int channel, int cents);
    int getGainDb (int channel) const               { return channels[static_cast<size_t> (channel)].slicer->getGainDb(); }
    void setGainDb (int channel, int db);

    /** The tempo of the track's sample in BPM (0 = unknown): set by detectSampleBpm() or typed
        on the slice screen. A new sample resets it to 0. */
    double getSampleBpm (int channel) const         { return channels[static_cast<size_t> (channel)].sampleBpm; }
    void setSampleBpm (int channel, double bpm);

    /** Guesses the tempo of the sample between its start / end points with Tracktion's TempoDetect
        (SoundTouch), snapped to a whole number of beats over the range when that's close (loops)
        and, when detection fails, the range length as a power-of-two number of beats nearest the
        song tempo. Stores it (setSampleBpm) and returns it; 0 = no sample. */
    double detectSampleBpm (int channel);

    /** REPITCH: sets the tune so the sample (at getSampleBpm, detected first if unknown) plays at
        the song tempo, by speed = pitch like a turntable. Folded by octaves to the smallest
        change (an 85 BPM loop in a 170 BPM song stays as it is, half time). Returns false when
        there's no sample / tempo. */
    bool repitchToTempo (int channel);

    /** Loads an audio file into a channel's slicer (one slice = whole sample). Returns an error or {}. */
    juce::String loadSample (int channel, const juce::File&);

    struct DecodedSample
    {
        SlicerSamplerPlugin::SampleBuffer buffer;   // nullptr on error, or when stopped
        double sampleRate = 44100.0;
        juce::String error;
    };

    /** Any thread. Reads an audio file (1 or 2 channels, at most 10 minutes); gives up when shouldStop() says so. */
    static DecodedSample decodeSample (juce::AudioFormatManager&, const juce::File&, const std::function<bool()>& shouldStop = {});

    /** Auditions a sample in a SAMPLER channel without loading it: only the slicer gets it, the
        channel's own sample, slices... stay as they are (and are what gets saved). Playing: the
        pattern's notes play it. Stopped, or no notes on the track: it plays once at original pitch.
        Ends with endSamplePreview() or when a sample is loaded. */
    void previewSample (int channel, SlicerSamplerPlugin::SampleBuffer, double sampleRate);
    void endSamplePreview (int channel);   ///< puts the channel's own sample back
    bool isPreviewingSample (int channel) const                         { return channels[static_cast<size_t> (channel)].previewingSample; }

    /** How many (equal) slices a previewed sample is cut into: as many as the channel has now if its
        notes pick slices ("C 14 xx" in any pattern), else 1. */
    int getNumPreviewSlices (int channel) const;
    static std::vector<int> getEqualSlices (int numSamples, int numSlices);

    /** Puts already-decoded audio (1 or 2 channels) into a channel's slicer (one slice = whole sample). */
    void setSample (int channel, SlicerSamplerPlugin::SampleBuffer, double sampleRate, const juce::String& name);
    juce::String getSampleName (int channel) const                      { return channels[static_cast<size_t> (channel)].sampleName; }
    SlicerSamplerPlugin::SampleBuffer getSampleBuffer (int channel) const { return channels[static_cast<size_t> (channel)].sample; }
    double getSampleRate (int channel) const                            { return channels[static_cast<size_t> (channel)].sampleRate; }

    /** Joins audio files onto the end of a channel's sample (a drop on the slice screen's waveform).
        The samples go in as they are: no resampling, the sample's own rate (the first file's, if
        there was no sample) applies to all of it. The result is stereo and at most
        maxAppendedSeconds long (what doesn't fit is cut). Every file starts a new slice; the
        slices, tune, BPM... already there stay, and an end point at the very end moves along. */
    static constexpr double maxAppendedSeconds = 30.0;

    struct AppendResult
    {
        int numAdded = 0;       ///< files (0 = nothing changed)
        juce::String message;   ///< what the user should know (cut, unreadable file...), or empty
    };

    AppendResult appendSamples (int channel, const juce::StringArray& files);

    /** Slice start positions in samples; always sorted and starting with 0. */
    const std::vector<int>& getSlices (int channel) const               { return channels[static_cast<size_t> (channel)].slices; }
    void setSlices (int channel, std::vector<int>);

    /** Start / end points in samples: only [start, end) plays (slices are clipped to it).
        A new sample resets them to the whole sample (0, length). */
    int getSampleStart (int channel) const                              { return channels[static_cast<size_t> (channel)].rangeStart; }
    int getSampleEnd (int channel) const                                { return channels[static_cast<size_t> (channel)].rangeEnd; }
    void setSampleRange (int channel, int start, int end);

    /** Transient slices within the start / end points. */
    void autoSlice (int channel, int numSlices);

    /** Plays slice `index` of a channel at original pitch (slice CC + note). */
    void auditionSlice (int channel, int index, bool start);

    /** Slice-editor click: plays the sample from `startSample` (to the end) while held.
        In MIDI OUT mode it falls back to auditionSlice() of the slice containing startSample. */
    void auditionFrom (int channel, int startSample);
    void stopAuditionFrom (int channel);

    /** Where the channel's sampler voices are in the sample right now (slice screen playheads):
        pattern, keyboard and click-preview notes alike. Empty when silent or not in sampler mode. */
    std::vector<int> getPlayPositions (int channel) const
    {
        std::vector<int> positions;
        const auto& c = channels[static_cast<size_t> (channel)];

        if (c.mode == Mode::sampler && ! c.previewingSample)
            c.slicer->getPlayPositions (positions);

        return positions;
    }

    /** Plays a note immediately through the channel's MIDI 2.0 path (velocity 0..127). */
    void auditionNoteOn (int channel, int note, uint8_t velocity);
    void auditionNoteOff (int channel, int note);

    /** The channel's scope tap (end of the chain, before volume): what the header scope shows.
        Disabled (silent) in MIDI OUT mode. */
    const ScopeTapPlugin* getScopeTap (int channel) const               { return channels[static_cast<size_t> (channel)].scope.get(); }

    /** Short description for headers: "SMP name", "MIDI CH 3" or "VST name". */
    juce::String describeChannel (int channel) const;

    //==============================================================================
    // Instrument plugins (VST3 / AU), one instance per channel
    /** The scanned instruments, sorted by manufacturer and name. */
    juce::Array<juce::PluginDescription> getAvailableInstruments() const;

    /** Puts a new instance of the plugin on the channel (replacing any previous one) and
        switches the channel to PLUGIN mode. Returns an error or {}. */
    juce::String loadInstrument (int channel, const juce::PluginDescription&);
    void removeInstrument (int channel);
    te::ExternalPlugin* getInstrument (int channel) const               { return channels[static_cast<size_t> (channel)].instrument.get(); }

    void showInstrumentEditor (int channel);

    //==============================================================================
    // Insert effects (VST3 / AU), up to maxEffects per channel, after the sound source:
    //     [Sequencer] -> [Slicer] -> [Instrument] -> [FX 1] -> [FX 2] -> [FX 3] -> [FX 4] -> volume
    // They process whatever the track sounds with (sampler or instrument); in MIDI OUT mode
    // they're bypassed. Slots are fixed: an empty slot is simply skipped.
    static constexpr int maxEffects = 4;

    /** The scanned effect (non-instrument) plugins, sorted by manufacturer and name. */
    juce::Array<juce::PluginDescription> getAvailableEffects() const;

    /** Puts a new instance of the plugin into FX slot 0..maxEffects-1 (replacing any previous one). Returns an error or {}. */
    juce::String loadEffect (int channel, int slot, const juce::PluginDescription&);
    void removeEffect (int channel, int slot);
    te::ExternalPlugin* getEffect (int channel, int slot) const;
    int getNumEffects (int channel) const;

    bool isEffectBypassed (int channel, int slot) const;
    void setEffectBypassed (int channel, int slot, bool);

    void showEffectEditor (int channel, int slot);

    //==============================================================================
    // Mixer: each track's own Tracktion volume/pan (after the insert FX and the scope tap),
    // then the master bus: [master FX 1..4] -> master volume -> output.
    // Gains are in dB: -100 (silent) .. +6; pan -1 (left) .. 0 .. +1 (right).
    static constexpr float minGainDb = -100.0f, maxGainDb = 6.0f;
    static constexpr float defaultMasterGainDb = -3.0f;   // Tracktion's default for a new Edit

    float getChannelGainDb (int channel) const;
    void setChannelGainDb (int channel, float dB);
    float getChannelPan (int channel) const;
    void setChannelPan (int channel, float pan);

    float getMasterGainDb() const;
    void setMasterGainDb (float dB);

    /** Post-fader peak levels (dB, left & right) since the last call: channel 0..numChannels-1,
        or -1 for the master. Message thread (UI meters). */
    std::pair<float, float> getAndClearLevels (int channel);

    /** Master insert FX (VST3 / AU / Cmajor), maxEffects fixed slots like a channel's. */
    juce::String loadMasterEffect (int slot, const juce::PluginDescription&);
    void removeMasterEffect (int slot);
    te::ExternalPlugin* getMasterEffect (int slot) const;
    int getNumMasterEffects() const;
    bool isMasterEffectBypassed (int slot) const;
    void setMasterEffectBypassed (int slot, bool);
    void showMasterEffectEditor (int slot);

    /** Opens a plugin's editor window, or brings it to the front if it's already open. */
    void showPluginEditor (te::Plugin*);

    /** Opens the plugin manager / scanner window (stops a running auto-scan: the window scans itself). */
    void showPluginList();

    /** Scans new / changed VST3 and AU plugins in the background (see PluginAutoScanner).
        Started by the app at launch - not by the self-tests. */
    void startPluginAutoScan();
    bool isScanningPlugins() const;

    /** Message thread: calls f once the running auto-scan has ended (finished or stopped) and the list
        is saved - right away if none is running. */
    void callWhenPluginScanDone (std::function<void()> f);

    /** The channel an instrument / insert FX plugin belongs to, or -1. */
    int getChannelOf (const te::Plugin&) const;

    //==============================================================================
    // MIDI CC -> plugin parameter mappings (MIDI learn). Each mapping belongs to one plugin
    // on one channel. The CC comes from MIDI IN (any input channel) or from that channel's
    // pattern ("C xx vv"); a pattern CC that is mapped on its channel isn't sent on as MIDI.
    // 0..127 covers the parameter's whole range, in equal zones if it only has a few values
    // (CcMap::toParamValue). Not active in MIDI OUT mode.
    struct CcMapping
    {
        int cc = 0;
        int paramIndex = 0;
        juce::String paramName;
    };

    /** The plugin's mappings, sorted by CC. */
    std::vector<CcMapping> getCcMappings (const te::Plugin&) const;

    /** Maps the parameter to `cc` (replacing any mapping that parameter already had; one CC can
        drive several parameters). Returns an error (e.g. the CC is reserved on that channel) or {}. */
    juce::String addCcMapping (te::ExternalPlugin&, int paramIndex, int cc);

    /** A saved mapping of a Cmajor patch that is still building: its parameters don't exist yet. */
    struct PendingCcMapping
    {
        te::ExternalPlugin::Ptr plugin;
        int cc = 0;
        juce::String paramID, paramName;
    };

    /** Maps the parameter as soon as the patch has it (checked in the timer). Until then it's only pending. */
    void addCcMappingWhenBuilt (te::ExternalPlugin&, int cc, const juce::String& paramID, const juce::String& paramName);
    std::vector<PendingCcMapping> getPendingCcMappings (const te::Plugin&) const;

    /** A parameter's stable id, and the index of the one with that id (else that name), or -1. */
    static juce::String getParameterID (const juce::AudioProcessorParameter&);
    static int findParameter (const juce::AudioPluginInstance&, const juce::String& paramID, const juce::String& paramName);

    void removeCcMapping (te::ExternalPlugin&, int paramIndex);
    void clearCcMappings (te::Plugin&);

    /** What "C cc value" sets on that channel, e.g. "Waveform = 2" (empty if the CC isn't mapped). */
    juce::String describeMappedCc (int channel, int cc, int value) const;

    /** True for parameters that make sense to map (not the bypass, not JUCE's "MIDI CC n|m" proxies). */
    static bool isMappableParameter (juce::AudioPluginInstance&, juce::AudioProcessorParameter&);

    /** A controller arrived from MIDI IN. Any thread (called on the MIDI input thread). */
    void handleLiveCC (int cc, int value) noexcept;

    /** Message thread: also given every MIDI IN controller, for the plugin window doing MIDI learn. */
    std::function<void (int cc)> onLearnCC;

    /** Message thread: a key typed in a plugin window that the plugin doesn't use (track -1 = a master
        effect; returns true if handled), and keys coming up there (force = the window lost the keyboard). */
    std::function<bool (int track, const juce::KeyPress&)> onPluginWindowKey;
    std::function<void (bool force)> onPluginWindowKeyRelease;

    /** Called (on the message thread) when a loaded plugin reports an error after loading:
        a Cmajor patch that fails to compile, at first or after its files are edited. */
    std::function<void (const juce::String&)> onPluginError;

    //==============================================================================
    // MIDI output port (shared by all channels in MIDI OUT mode)
    struct MidiPort { juce::String id, name; };
    juce::Array<MidiPort> getMidiOutputPorts() const;
    void setMidiOutputPort (const juce::String& deviceId);   // empty = none
    juce::String getMidiOutputPortId() const                        { return midiOutputId; }
    juce::String getMidiOutputPortName() const;

    //==============================================================================
    /** New project: stops, clears every pattern, removes all plugins and puts every channel
        back to its defaults (sampler with the built-in pluck, MIDI channel n, 136 BPM, A01).
        The MIDI output port is kept (it belongs to the machine, not the song). */
    void resetToDefaults();

    //==============================================================================
    /** Offline-renders `seconds` of the pattern (all sampler channels) to a WAV file. */
    bool renderToFile (const juce::File&, double seconds);

    /** The Tracktion Edit (self-tests: creating stand-alone plugins). */
    te::Edit& getEdit() noexcept                    { return *edit; }

private:
    struct Channel
    {
        te::AudioTrack* track = nullptr;
        juce::ReferenceCountedObjectPtr<TrackerSequencerPlugin> sequencer;
        juce::ReferenceCountedObjectPtr<SlicerSamplerPlugin> slicer;
        juce::ReferenceCountedObjectPtr<ScopeTapPlugin> scope;   // after the slicer: instrument & FX get inserted before it
        juce::ReferenceCountedObjectPtr<StemTapPlugin> stem;     // after volume/pan: multitrack REC
        te::ExternalPlugin::Ptr instrument;
        std::array<te::ExternalPlugin::Ptr, maxEffects> effects;
        std::array<bool, maxEffects> effectBypassed {};
        std::vector<CcMap::Target> ccTargets;   // the channel's CC mappings (the sequencer gets a copy)

        Mode mode = Mode::sampler;
        int midiChannel = 1;
        bool sliceKeys = false;
        int sliceCC = SlicerSamplerPlugin::sliceSelectCC;

        SlicerSamplerPlugin::SampleBuffer sample;
        double sampleRate = 44100.0;
        juce::String sampleName;
        std::vector<int> slices { 0 };
        int rangeStart = 0, rangeEnd = 0;   // start / end points (end = length after setSample)
        double sampleBpm = 0.0;             // 0 = unknown
        int previewSlice = -1;      // slice held by auditionFrom() in MIDI OUT mode
        bool previewingSample = false;   // the slicer holds previewSample()'s sample, not `sample`
    };

    te::Engine engine { ProjectInfo::projectName, std::make_unique<PluginUIBehaviour>(),
                        std::make_unique<TrackerEngineBehaviour>() };
    PatternBank patterns;
    StemBuffers stemBuffers;   // stem taps -> recorder
    std::unique_ptr<te::Edit> edit;
    std::unique_ptr<OutputRecorder> recorder;
    std::unique_ptr<SampleRecorder> sampleRecorder;
    std::unique_ptr<PluginAutoScanner> autoScan;
    std::vector<std::function<void()>> pluginScanDoneCallbacks;
    int takeChannel = 0;
    OutputRecorder::StemDelays getStemDelays() const;
    std::array<Channel, numChannels> channels;
    std::array<TrackGate, numChannels> gates;   // each track's mute gate: sequencer -> scope tap
    juce::String midiOutputId;
    std::vector<PendingCcMapping> pendingCcMappings;
    std::map<te::Plugin*, juce::String> pluginErrors;   // last error seen per loaded Cmajor patch

    std::array<te::ExternalPlugin::Ptr, maxEffects> masterEffects;
    std::array<bool, maxEffects> masterEffectBypassed {};

    // Meter clients: the tracks' LevelMeterPlugins (post-fader) and the playback context's
    // master levels; (re)attached lazily since either measurer can be recreated
    struct MeterClient
    {
        te::LevelMeasurer::Client client;
        juce::WeakReference<te::LevelMeasurer> measurer;
    };
    std::array<MeterClient, numChannels + 1> meters;   // [numChannels] = master

    void detachMeters();

    void timerCallback() override;                      // watches Cmajor patches' (re)builds

    Channel& ch (int i)                             { return channels[static_cast<size_t> (juce::jlimit (0, numChannels - 1, i))]; }
    void updateOutputRouting();
    void ensureStereoOutput();
    void updatePluginEnablement (Channel&);
    void updateCcMap (Channel&);
    void resolvePendingCcMappings();
    void forgetCcMappings (Channel&, te::Plugin*);   // before a plugin leaves the channel
    juce::Array<juce::PluginDescription> getAvailablePlugins (bool instruments) const;
    te::ExternalPlugin::Ptr createExternalPlugin (const juce::PluginDescription&, juce::String& error);
    juce::File createDefaultSample();
    void loadDefaultSamples();   // the built-in pluck on every channel (one shared buffer)

    JUCE_DECLARE_NON_COPYABLE (TrackerEngine)
};

} // namespace lt
