#include "TrackerEngine.h"

namespace lt
{

TrackerEngine::TrackerEngine()
{
    engine.getPluginManager().createBuiltInType<TrackerSequencerPlugin>();

    edit = te::Edit::createSingleTrackEdit (engine);
    edit->playInStopEnabled = true;   // keep the graph running while stopped, for note audition

    track = te::getAudioTracks (*edit).getFirst();
    jassert (track != nullptr);
    track->setName ("Track 1");

    // Sampler first, then the sequencer in front of it: [Sequencer] -> [Sampler] -> volume/meter
    if (auto p = edit->getPluginCache().createNewPlugin (te::SamplerPlugin::xmlTypeName, {}))
    {
        track->pluginList.insertPlugin (p, 0, nullptr);
        sampler = dynamic_cast<te::SamplerPlugin*> (p.get());
    }

    if (auto p = edit->getPluginCache().createNewPlugin (TrackerSequencerPlugin::xmlTypeName, {}))
    {
        track->pluginList.insertPlugin (p, 0, nullptr);
        sequencer = dynamic_cast<TrackerSequencerPlugin*> (p.get());
    }

    jassert (sampler != nullptr && sequencer != nullptr);

    sequencer->setPattern (&pattern);
    setBpm (125.0);   // the ProTracker default

    loadSample (createDefaultSample());

    edit->getTransport().ensureContextAllocated();
}

TrackerEngine::~TrackerEngine()
{
    edit->getTransport().stop (false, true);

    if (sequencer != nullptr)
        sequencer->setPattern (nullptr);

    sampler = nullptr;
    sequencer = nullptr;
    edit = nullptr;
}

//==============================================================================
void TrackerEngine::play (int fromRow)
{
    auto& transport = edit->getTransport();

    if (transport.isPlaying())
        transport.stop (false, false);

    sequencer->setStartRow (juce::jlimit (0, pattern.getLength() - 1, fromRow));
    transport.setPosition (tracktion::TimePosition());
    transport.play (false);
}

void TrackerEngine::stop()
{
    edit->getTransport().stop (false, false);
}

bool TrackerEngine::isPlaying() const
{
    return edit->getTransport().isPlaying();
}

void TrackerEngine::setBpm (double bpm)
{
    bpm = juce::jlimit (20.0, 999.0, bpm);
    sequencer->setBpm (bpm);

    // Keep the Edit's tempo in sync so tempo-aware plugins/effects follow along
    if (auto tempo = edit->tempoSequence.getTempo (0))
        tempo->setBpm (bpm);
}

double TrackerEngine::getBpm() const
{
    return sequencer->getBpm();
}

int TrackerEngine::getPlayingRow() const
{
    return sequencer->getPlayingRow();
}

//==============================================================================
juce::String TrackerEngine::loadSample (const juce::File& file)
{
    if (! file.existsAsFile())
        return "File not found";

    if (! te::AudioFile (engine, file).isValid())
        return "Unsupported audio file";

    while (sampler->getNumSounds() > 0)
        sampler->removeSound (0);

    auto error = sampler->addSound (file.getFullPathName(), file.getFileNameWithoutExtension(), 0.0, 0.0, 0.0f);

    if (error.isNotEmpty())
        return error;

    // One sample across the whole keyboard, C-4 plays it at its original pitch
    sampler->setSoundParams (0, rootNote, 0, 127);
    sampler->flushPendingUpdates();

    sampleName = file.getFileNameWithoutExtension();
    return {};
}

void TrackerEngine::auditionNoteOn (int note, uint16_t velocity)
{
    sequencer->sendLivePacket (midi2::noteOn (sequencer->getGroup(), sequencer->getChannel(),
                                              (uint8_t) juce::jlimit (0, 127, note), velocity));
}

void TrackerEngine::auditionNoteOff (int note)
{
    sequencer->sendLivePacket (midi2::noteOff (sequencer->getGroup(), sequencer->getChannel(),
                                               (uint8_t) juce::jlimit (0, 127, note)));
}

//==============================================================================
bool TrackerEngine::renderToFile (const juce::File& file, double seconds)
{
    stop();
    sequencer->setStartRow (0);

    juce::BigInteger tracksToDo;
    tracksToDo.setBit (te::getAllTracks (*edit).indexOf (track));

    return te::Renderer::renderToFile ("Render", file, *edit,
                                       { tracktion::TimePosition(), tracktion::TimeDuration::fromSeconds (seconds) },
                                       tracksToDo, true, false, {}, false);
}

void TrackerEngine::showAudioSettings()
{
    juce::DialogWindow::LaunchOptions o;
    o.dialogTitle = "Audio / MIDI Settings";
    o.dialogBackgroundColour = juce::Colour (0xff888888);
    o.content.setOwned (new juce::AudioDeviceSelectorComponent (engine.getDeviceManager().deviceManager,
                                                                0, 256, 1, 256, true, true, true, false));
    o.content->setSize (500, 550);
    o.resizable = true;
    o.launchAsync();
}

//==============================================================================
/** Synthesises a small chip-style pluck tuned to C-4 so there's something to play right away. */
juce::File TrackerEngine::createDefaultSample()
{
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("LondonTracker");
    dir.createDirectory();

    auto file = dir.getChildFile ("default_pluck_C4.wav");

    if (file.existsAsFile())
        return file;

    const double sr = 44100.0;
    const int numSamples = (int) (sr * 1.2);
    const double hz = juce::MidiMessage::getMidiNoteInHertz (rootNote);

    juce::AudioBuffer<float> buffer (1, numSamples);
    auto* d = buffer.getWritePointer (0);
    double phase = 0.0;

    for (int i = 0; i < numSamples; ++i)
    {
        const double t = i / sr;
        const double env = std::exp (-t * 4.0) * std::min (1.0, t * 400.0);
        const double pulseWidth = 0.5 - 0.35 * std::exp (-t * 6.0);   // a little PWM sweep
        const double square = phase < pulseWidth ? 1.0 : -1.0;
        const double sine = std::sin (phase * juce::MathConstants<double>::twoPi);
        d[i] = (float) (env * (0.35 * square + 0.45 * sine));

        phase += hz / sr;
        phase -= std::floor (phase);
    }

    juce::WavAudioFormat wav;

    if (auto out = std::unique_ptr<juce::OutputStream> (file.createOutputStream()))
    {
        auto writer = wav.createWriterFor (out, juce::AudioFormatWriterOptions{}
                                                    .withSampleRate (sr)
                                                    .withNumChannels (1)
                                                    .withBitsPerSample (24));

        if (writer != nullptr)
            writer->writeFromAudioSampleBuffer (buffer, 0, numSamples);
    }

    return file;
}

} // namespace lt
