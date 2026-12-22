#pragma once

#include <JuceHeader.h>

namespace lt
{

namespace te = tracktion::engine;

//==============================================================================
/**
    A slicing sampler (Tracktion plugin).

    - The sample is cut into up to 128 slices (slice 0 always starts at the sample start,
      each slice ends where the next begins).
    - CC 20 (settable: setSliceCC) selects the slice that following notes play (value = slice index, clamped).
    - The note sets the pitch: rootNote (C-3 = MIDI 60) plays the slice at its original pitch.
    - Channel pitch bend: +/- 2 semitones (setBendRange).  CC 123: all notes off.
    - Tune (setTuneCents): a fixed transpose on top, e.g. from REPITCH (fit a loop to the song tempo).
*/
class SlicerSamplerPlugin  : public te::Plugin
{
public:
    static constexpr int maxSlices = 128;
    static constexpr int sliceSelectCC = 20;   // default slice select CC (per channel: setSliceCC)
    static constexpr int rootNote = 60;

    using SampleBuffer = std::shared_ptr<const juce::AudioBuffer<float>>;

    SlicerSamplerPlugin (te::PluginCreationInfo);
    ~SlicerSamplerPlugin() override;

    static const char* getPluginName()      { return "Soft Computing Tracker Slicer"; }
    static const char* xmlTypeName;

    //==============================================================================
    /** Message thread. Replaces the sample (stops all voices). */
    void setSample (SampleBuffer, double sampleRate);

    /** Message thread. Replaces the sample, its slices and start / end points in one go, keeping the
        selected slice: auditioning files under the running pattern, and going back afterwards. */
    void swapSample (SampleBuffer, double sampleRate, const std::vector<int>& sliceStarts, int start, int end);

    /** Message thread. Slice start positions in samples; sorted, first must be 0. */
    void setSlices (const std::vector<int>& sliceStarts);

    /** Message thread. Start / end points: only [start, end) ever plays. Slices are clipped to it
        (slice 0 starts at the start point, the last one ends at the end point; a slice wholly
        outside is silent). Reset to the whole sample by setSample(). */
    void setRange (int start, int end);

    /** Message thread. Preview: plays the sample at original pitch from `startSample` to the end
        (slice editor click); stopPreview() fades it out. Independent of MIDI and slices. */
    void startPreview (int startSample)                      { pendingPreviewStart.store (juce::jmax (0, startSample)); }
    void stopPreview()                                       { pendingPreviewStop.store (true); }

    /** Any thread. Bitcrusher: quantises the output to `bits` and sample-and-holds it down to a
        vintage rate, unfiltered (12 bit = SP-1200 26.04 kHz, 8 bit = Amiga C-3 16.574 kHz); 0 = off. */
    void setCrushBits (int bits)                             { crushBits.store (bits == 12 || bits == 8 ? bits : 0); }
    int getCrushBits() const noexcept                        { return crushBits.load(); }

    /** Any thread. The CC number (0..119) that selects the slice. */
    void setSliceCC (int cc)                                 { sliceCC.store (juce::jlimit (0, 119, cc)); }
    int getSliceCC() const noexcept                          { return sliceCC.load(); }

    /** Any thread. Channel pitch bend range in semitones (default 2). */
    void setBendRange (int semitones)                        { bendRange.store (juce::jlimit (1, 48, semitones)); }

    /** Any thread. Tune in cents (-2400..+2400 = +/-2 octaves, 0 = original pitch): transposes
        every voice (notes and the click preview), including the ones already sounding. */
    static constexpr int maxTuneCents = 2400;
    void setTuneCents (int cents)                            { tuneCents.store (juce::jlimit (-maxTuneCents, maxTuneCents, cents)); }
    int getTuneCents() const noexcept                        { return tuneCents.load(); }

    /** Any thread. Sample gain in dB (-24..+24, 0 = unity), applied to every voice. */
    static constexpr int maxGainDb = 24;
    void setGainDb (int db)                                  { gainDb.store (juce::jlimit (-maxGainDb, maxGainDb, db)); }
    int getGainDb() const noexcept                           { return gainDb.load(); }

    /** Any thread (the slice screen's playheads). Appends where each sounding voice (notes from
        the pattern / keyboard and the click preview) is in the sample, in samples, as of the
        last rendered block. Empty when nothing plays. */
    void getPlayPositions (std::vector<int>& positions) const
    {
        for (auto& p : playPositions)
            if (const int pos = p.load (std::memory_order_relaxed); pos >= 0)
                positions.push_back (pos);
    }

    //==============================================================================
    juce::String getName() const override                    { return getPluginName(); }
    juce::String getPluginType() override                    { return xmlTypeName; }
    juce::String getShortName (int) override                 { return "Slicer"; }
    juce::String getSelectableDescription() override         { return getName(); }

    BusLayout getBusses() const override                     { return BusLayout::singleStereoInOut(); }
    int getNumOutputChannelsGivenInputs (int) override       { return 2; }
    bool isSynth() override                                  { return true; }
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
    struct Voice
    {
        bool active = false;
        int note = -1;
        double pos = 0, end = 0;
        double pitchRatio = 1.0;      // note pitch * file/output rate, without bend
        float gain = 1.0f;
        int fadeInPos = 0;
        int releaseLeft = -1;         // -1 = not releasing
        uint64_t age = 0;
    };

    // At most maxPolyphony notes sound at once; the extra slot only lets a note pushed out by
    // a new one finish its short release fade instead of being cut (no click)
    static constexpr int maxPolyphony = 2;
    static constexpr int numVoices = maxPolyphony + 1;

    juce::CriticalSection lock;
    SampleBuffer sample;
    double sampleFileRate = 44100.0;
    std::vector<int> slices;
    int rangeStart = 0, rangeEnd = std::numeric_limits<int>::max();   // clamped to the sample length on use

    std::array<Voice, numVoices> voices;
    double outputRate = 44100.0;
    int fadeSamples = 64;
    int currentSlice = 0;
    double bendFactor = 1.0;
    uint64_t noteCounter = 0;

    static constexpr int previewNote = -2;    // marks the preview voice (never a MIDI note)
    std::atomic<int> pendingPreviewStart { -1 };
    std::atomic<bool> pendingPreviewStop { false };
    std::atomic<int> crushBits { 0 };
    std::atomic<int> sliceCC { sliceSelectCC };
    std::atomic<int> bendRange { 2 };
    std::atomic<int> tuneCents { 0 };
    std::atomic<int> gainDb { 0 };
    int appliedTuneCents = 0;                  // audio thread: what tuneFactor was computed for
    double tuneFactor = 1.0;
    double crushPhase = 1.0;                   // sample & hold rate reduction state
    std::array<float, 2> crushHeld {};

    // Replacing the sample cuts its voices at once (the old audio may be freed): the output glides
    // from its last value to zero instead of jumping there (no click)
    std::array<float, 2> lastOutput {};
    std::array<float, 2> glideFrom {};
    int glideLeft = 0;
    void smoothSampleChange (juce::AudioBuffer<float>&, int startSample, int numSamples);
    void replaceSample (SampleBuffer, double sampleRate, const std::vector<int>& sliceStarts, int start, int end, bool keepSlice);
    void assignSlices (const std::vector<int>& starts);   // lock held

    // Voice positions published for the UI after each block (-1 = voice silent)
    std::array<std::atomic<int>, numVoices> playPositions;
    void publishPlayPositions();

    void crush (juce::AudioBuffer<float>&, int startSample, int numSamples);

    void handlePendingPreview();
    Voice& allocateVoice();

    void handleMidi (const juce::MidiMessage&);
    void startNote (int note, float velocity);
    void stopNote (int note);
    void killAllVoices();
    void render (juce::AudioBuffer<float>&, int startSample, int numSamples);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SlicerSamplerPlugin)
};

} // namespace lt
