#include "TrackerEngine.h"
#include "TransientSlicer.h"

namespace lt
{

TrackerEngine::TrackerEngine()
{
    engine.getPluginManager().createBuiltInType<TrackerSequencerPlugin>();
    engine.getPluginManager().createBuiltInType<SlicerSamplerPlugin>();

    edit = te::Edit::createSingleTrackEdit (engine);
    edit->playInStopEnabled = true;   // keep the graph running while stopped, for note audition
    edit->ensureNumberOfAudioTracks (numChannels);

    const auto tracks = te::getAudioTracks (*edit);
    jassert (tracks.size() >= numChannels);
    const auto defaultSample = createDefaultSample();

    for (int i = 0; i < numChannels; ++i)
    {
        auto& c = channels[(size_t) i];
        c.track = tracks[i];
        c.track->setName ("Track " + juce::String (i + 1));
        c.midiChannel = i + 1;   // channel n -> MIDI channel n

        // [Sequencer] -> [Slicer] -> volume/meter
        if (auto p = edit->getPluginCache().createNewPlugin (SlicerSamplerPlugin::xmlTypeName, {}))
        {
            c.track->pluginList.insertPlugin (p, 0, nullptr);
            c.slicer = dynamic_cast<SlicerSamplerPlugin*> (p.get());
        }

        if (auto p = edit->getPluginCache().createNewPlugin (TrackerSequencerPlugin::xmlTypeName, {}))
        {
            c.track->pluginList.insertPlugin (p, 0, nullptr);
            c.sequencer = dynamic_cast<TrackerSequencerPlugin*> (p.get());
        }

        jassert (c.slicer != nullptr && c.sequencer != nullptr);

        c.sequencer->setPattern (&pattern);
        c.sequencer->setTrackIndex (i);
        c.sequencer->setDestination (0, (uint8_t) (c.midiChannel - 1));

        loadSample (i, defaultSample);
    }

    setBpm (125.0);   // the ProTracker default
    updateOutputRouting();
    edit->getTransport().ensureContextAllocated();
}

TrackerEngine::~TrackerEngine()
{
    edit->getTransport().stop (false, true);

    for (auto& c : channels)
    {
        if (c.sequencer != nullptr)
            c.sequencer->setPattern (nullptr);

        c.slicer = nullptr;
        c.sequencer = nullptr;
    }

    edit = nullptr;
}

//==============================================================================
void TrackerEngine::play (int fromRow)
{
    auto& transport = edit->getTransport();

    if (transport.isPlaying())
        transport.stop (false, false);

    for (auto& c : channels)
        c.sequencer->setStartRow (juce::jlimit (0, pattern.getLength() - 1, fromRow));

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

    for (auto& c : channels)
        c.sequencer->setBpm (bpm);

    // Keep the Edit's tempo in sync so tempo-aware plugins/effects follow along
    if (auto tempo = edit->tempoSequence.getTempo (0))
        tempo->setBpm (bpm);
}

double TrackerEngine::getBpm() const
{
    return channels[0].sequencer->getBpm();
}

int TrackerEngine::getPlayingRow() const
{
    return channels[0].sequencer->getPlayingRow();
}

//==============================================================================
void TrackerEngine::setMode (int channel, Mode m)
{
    ch (channel).mode = m;
    ch (channel).sequencer->setDeferOnAllNotesOff (m == Mode::midiOut);

    // MIDI out: the internal sampler is switched off (a disabled plugin passes MIDI straight through)
    ch (channel).slicer->setEnabled (m == Mode::sampler);
    updateOutputRouting();
    sendChangeMessage();
}

void TrackerEngine::setMidiChannel (int channel, int midiChannel)
{
    auto& c = ch (channel);
    c.midiChannel = juce::jlimit (1, 16, midiChannel);
    c.sequencer->setDestination (0, (uint8_t) (c.midiChannel - 1));
    sendChangeMessage();
}

bool TrackerEngine::isMuted (int channel) const
{
    return channels[(size_t) channel].track->isMuted (false);
}

void TrackerEngine::setMuted (int channel, bool shouldMute)
{
    ch (channel).track->setMute (shouldMute);
    sendChangeMessage();
}

juce::String TrackerEngine::describeChannel (int channel) const
{
    const auto& c = channels[(size_t) channel];

    if (c.mode == Mode::midiOut)
        return "MIDI CH " + juce::String (c.midiChannel);

    return "SMP " + c.sampleName;
}

//==============================================================================
juce::String TrackerEngine::loadSample (int channel, const juce::File& file)
{
    if (! file.existsAsFile())
        return "File not found";

    std::unique_ptr<juce::AudioFormatReader> reader (engine.getAudioFileFormatManager()
                                                           .readFormatManager.createReaderFor (file));

    if (reader == nullptr)
        return "Unsupported audio file";

    constexpr double maxSeconds = 600.0;
    const auto numSamples = (int) std::min<juce::int64> (reader->lengthInSamples,
                                                         (juce::int64) (maxSeconds * reader->sampleRate));
    const int numChannelsInFile = (int) juce::jlimit (1u, 2u, reader->numChannels);

    if (numSamples <= 0)
        return "Empty audio file";

    auto buffer = std::make_shared<juce::AudioBuffer<float>> (numChannelsInFile, numSamples);
    reader->read (buffer.get(), 0, numSamples, 0, true, numChannelsInFile > 1);

    auto& c = ch (channel);
    c.sample = buffer;
    c.sampleRate = reader->sampleRate;
    c.sampleName = file.getFileNameWithoutExtension();
    c.slices = { 0 };

    c.slicer->setSample (c.sample, c.sampleRate);
    sendChangeMessage();
    return {};
}

void TrackerEngine::setSlices (int channel, std::vector<int> newSlices)
{
    auto& c = ch (channel);
    const int length = c.sample != nullptr ? c.sample->getNumSamples() : 0;

    newSlices.push_back (0);
    std::sort (newSlices.begin(), newSlices.end());
    newSlices.erase (std::unique (newSlices.begin(), newSlices.end()), newSlices.end());
    newSlices.erase (std::remove_if (newSlices.begin(), newSlices.end(),
                                     [length] (int s) { return s < 0 || (s > 0 && s >= length); }),
                     newSlices.end());

    if ((int) newSlices.size() > SlicerSamplerPlugin::maxSlices)
        newSlices.resize ((size_t) SlicerSamplerPlugin::maxSlices);

    c.slices = std::move (newSlices);
    c.slicer->setSlices (c.slices);
    sendChangeMessage();
}

void TrackerEngine::autoSlice (int channel, int numSlices)
{
    auto& c = ch (channel);

    if (c.sample != nullptr)
        setSlices (channel, findTransientSlices (*c.sample, c.sampleRate,
                                                 juce::jlimit (2, SlicerSamplerPlugin::maxSlices, numSlices)));
}

void TrackerEngine::auditionSlice (int channel, int index, bool start)
{
    auto& seq = *ch (channel).sequencer;

    if (start)
    {
        seq.sendLivePacket (midi2::controlChange (seq.getGroup(), seq.getChannel(), SlicerSamplerPlugin::sliceSelectCC,
                                                  midi2::value7To32 ((uint8_t) juce::jlimit (0, 127, index))));
        seq.sendLivePacket (midi2::noteOn (seq.getGroup(), seq.getChannel(), (uint8_t) rootNote, midi2::velocity7To16 (0x7f)));
    }
    else
    {
        seq.sendLivePacket (midi2::noteOff (seq.getGroup(), seq.getChannel(), (uint8_t) rootNote));
    }
}

void TrackerEngine::auditionFrom (int channel, int startSample)
{
    auto& c = ch (channel);

    if (c.mode == Mode::sampler)
    {
        c.slicer->startPreview (startSample);
        return;
    }

    int index = 0;

    for (int i = 0; i < (int) c.slices.size(); ++i)
        if (c.slices[(size_t) i] <= startSample)
            index = i;

    c.previewSlice = index;
    auditionSlice (channel, index, true);
}

void TrackerEngine::stopAuditionFrom (int channel)
{
    auto& c = ch (channel);

    c.slicer->stopPreview();

    if (c.previewSlice >= 0)
    {
        auditionSlice (channel, c.previewSlice, false);
        c.previewSlice = -1;
    }
}

void TrackerEngine::auditionNoteOn (int channel, int note, uint8_t velocity)
{
    auto& seq = *ch (channel).sequencer;
    seq.sendLivePacket (midi2::noteOn (seq.getGroup(), seq.getChannel(),
                                       (uint8_t) juce::jlimit (0, 127, note), midi2::velocity7To16 (velocity)));
}

void TrackerEngine::auditionNoteOff (int channel, int note)
{
    auto& seq = *ch (channel).sequencer;
    seq.sendLivePacket (midi2::noteOff (seq.getGroup(), seq.getChannel(), (uint8_t) juce::jlimit (0, 127, note)));
}

//==============================================================================
juce::Array<TrackerEngine::MidiPort> TrackerEngine::getMidiOutputPorts() const
{
    juce::Array<MidiPort> ports;
    auto& dm = engine.getDeviceManager();

    for (int i = 0; i < dm.getNumMidiOutDevices(); ++i)
        if (auto d = dm.getMidiOutDevice (i))
            ports.add ({ d->getDeviceID(), d->getName() });

    return ports;
}

void TrackerEngine::setMidiOutputPort (const juce::String& deviceId)
{
    midiOutputId = deviceId;

    if (deviceId.isNotEmpty())
        if (auto d = engine.getDeviceManager().findOutputDeviceForID (deviceId))
            if (! d->isEnabled())
                d->setEnabled (true);   // the device list is rebuilt asynchronously...

    updateOutputRouting();

    // ...so route again once the enabled device exists in the playback context
    juce::Timer::callAfterDelay (400, [this] { updateOutputRouting(); edit->restartPlayback(); });
    sendChangeMessage();
}

juce::String TrackerEngine::getMidiOutputPortName() const
{
    if (midiOutputId.isEmpty())
        return {};

    if (auto d = engine.getDeviceManager().findOutputDeviceForID (midiOutputId))
        return d->getName();

    return {};
}

void TrackerEngine::updateOutputRouting()
{
    for (auto& c : channels)
    {
        auto& out = c.track->getOutput();

        if (c.mode == Mode::midiOut)
        {
            if (midiOutputId.isEmpty())
            {
                if (! out.outputsToNone())
                    out.setOutputToNone();   // MIDI mode without a port: silent
            }
            else if (out.getOutputDeviceID() != midiOutputId)
            {
                out.setOutputToDeviceID (midiOutputId);
            }
        }
        else if (! out.usesDefaultAudioOut())
        {
            out.setOutputToDefaultDevice (false);
        }
    }
}

//==============================================================================
bool TrackerEngine::renderToFile (const juce::File& file, double seconds)
{
    stop();

    juce::BigInteger tracksToDo;
    const auto allTracks = te::getAllTracks (*edit);

    for (auto& c : channels)
    {
        c.sequencer->setStartRow (0);

        if (c.mode == Mode::sampler)
            tracksToDo.setBit (allTracks.indexOf (c.track));
    }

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
