#pragma once

#include "TrackerSequencerPlugin.h"

namespace lt
{

//==============================================================================
/**
    Owns the Tracktion Engine, the Edit and the single tracker track:

        [TrackerSequencerPlugin] -> MIDI -> [SamplerPlugin] -> volume -> master
*/
class TrackerEngine
{
public:
    TrackerEngine();
    ~TrackerEngine();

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
    /** Loads an audio file into the sampler, mapped across the keyboard with root C-4. Returns an error or {}. */
    juce::String loadSample (const juce::File&);
    juce::String getSampleName() const              { return sampleName; }

    /** Plays a note immediately through the MIDI 2.0 path (velocity is 16-bit). */
    void auditionNoteOn (int note, uint16_t velocity);
    void auditionNoteOff (int note);

    /** Offline-renders `seconds` of the pattern to a WAV file (used for testing). */
    bool renderToFile (const juce::File&, double seconds);

    void showAudioSettings();

    static constexpr int rootNote = 60;   // C-4

private:
    te::Engine engine { ProjectInfo::projectName };
    Pattern pattern;
    std::unique_ptr<te::Edit> edit;
    te::AudioTrack* track = nullptr;
    juce::ReferenceCountedObjectPtr<TrackerSequencerPlugin> sequencer;
    juce::ReferenceCountedObjectPtr<te::SamplerPlugin> sampler;
    juce::String sampleName;

    juce::File createDefaultSample();

    JUCE_DECLARE_NON_COPYABLE (TrackerEngine)
};

} // namespace lt
