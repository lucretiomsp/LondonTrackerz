#pragma once

#include "TrackerSequencerPlugin.h"
#include "SlicerSamplerPlugin.h"

namespace lt
{

//==============================================================================
/**
    Owns the Tracktion Engine, the Edit and the tracker's channels.

    Each of the Pattern::numTracks channels is a Tracktion AudioTrack:

        [TrackerSequencerPlugin (column n)] -> MIDI -> [SlicerSamplerPlugin] -> volume -> output

    In SAMPLER mode the track outputs audio to the master; in MIDI OUT mode the track's
    output is the selected MIDI port, so the sequencer's MIDI (on the channel's MIDI
    channel) goes to the hardware/virtual port, timed by Tracktion.

    Listeners (ChangeBroadcaster) are told when samples, slices or channel settings change.
*/
class TrackerEngine  : public juce::ChangeBroadcaster
{
public:
    static constexpr int numChannels = Pattern::numTracks;
    static constexpr int rootNote = SlicerSamplerPlugin::rootNote;   // C-4

    enum class Mode { sampler, midiOut };

    TrackerEngine();
    ~TrackerEngine() override;

    te::Engine& getEngine() noexcept                { return engine; }
    Pattern& getPattern() noexcept                  { return pattern; }

    //==============================================================================
    void play (int fromRow = 0);
    void stop();
    bool isPlaying() const;

    void setBpm (double bpm);
    double getBpm() const;

    int getPlayingRow() const;

    //==============================================================================
    // Per channel
    Mode getMode (int channel) const                { return channels[(size_t) channel].mode; }
    void setMode (int channel, Mode);

    /** MIDI channel 1..16 used by this channel (for MIDI OUT and for the sampler). */
    int getMidiChannel (int channel) const          { return channels[(size_t) channel].midiChannel; }
    void setMidiChannel (int channel, int midiChannel);

    bool isMuted (int channel) const;
    void setMuted (int channel, bool);

    /** Loads an audio file into a channel's slicer (one slice = whole sample). Returns an error or {}. */
    juce::String loadSample (int channel, const juce::File&);
    juce::String getSampleName (int channel) const                      { return channels[(size_t) channel].sampleName; }
    SlicerSamplerPlugin::SampleBuffer getSampleBuffer (int channel) const { return channels[(size_t) channel].sample; }
    double getSampleRate (int channel) const                            { return channels[(size_t) channel].sampleRate; }

    /** Slice start positions in samples; always sorted and starting with 0. */
    const std::vector<int>& getSlices (int channel) const               { return channels[(size_t) channel].slices; }
    void setSlices (int channel, std::vector<int>);
    void autoSlice (int channel, int numSlices);

    /** Plays slice `index` of a channel at original pitch (CC20 + note). */
    void auditionSlice (int channel, int index, bool start);

    /** Slice-editor click: plays the sample from `startSample` (to the end) while held.
        In MIDI OUT mode it falls back to auditionSlice() of the slice containing startSample. */
    void auditionFrom (int channel, int startSample);
    void stopAuditionFrom (int channel);

    /** Plays a note immediately through the channel's MIDI 2.0 path (velocity 0..127). */
    void auditionNoteOn (int channel, int note, uint8_t velocity);
    void auditionNoteOff (int channel, int note);

    /** Short description for headers: "SMP name" or "MIDI CH 3". */
    juce::String describeChannel (int channel) const;

    //==============================================================================
    // MIDI output port (shared by all channels in MIDI OUT mode)
    struct MidiPort { juce::String id, name; };
    juce::Array<MidiPort> getMidiOutputPorts() const;
    void setMidiOutputPort (const juce::String& deviceId);   // empty = none
    juce::String getMidiOutputPortName() const;

    //==============================================================================
    /** Offline-renders `seconds` of the pattern (all sampler channels) to a WAV file. */
    bool renderToFile (const juce::File&, double seconds);

    void showAudioSettings();

private:
    struct Channel
    {
        te::AudioTrack* track = nullptr;
        juce::ReferenceCountedObjectPtr<TrackerSequencerPlugin> sequencer;
        juce::ReferenceCountedObjectPtr<SlicerSamplerPlugin> slicer;

        Mode mode = Mode::sampler;
        int midiChannel = 1;

        SlicerSamplerPlugin::SampleBuffer sample;
        double sampleRate = 44100.0;
        juce::String sampleName;
        std::vector<int> slices { 0 };
        int previewSlice = -1;      // slice held by auditionFrom() in MIDI OUT mode
    };

    te::Engine engine { ProjectInfo::projectName };
    Pattern pattern;
    std::unique_ptr<te::Edit> edit;
    std::array<Channel, numChannels> channels;
    juce::String midiOutputId;

    Channel& ch (int i)                             { return channels[(size_t) juce::jlimit (0, numChannels - 1, i)]; }
    void updateOutputRouting();
    juce::File createDefaultSample();

    JUCE_DECLARE_NON_COPYABLE (TrackerEngine)
};

} // namespace lt
