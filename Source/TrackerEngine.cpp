#include "TrackerEngine.h"
#include "TransientSlicer.h"
#include "CmajorSupport.h"

// Tracktion keeps TempoDetect (SoundTouch BPMDetect, compiled into the module) out of its public header
#include <tracktion_engine/timestretch/tracktion_TempoDetect.h>

namespace lt
{

TrackerEngine::TrackerEngine()
{
    engine.getPluginManager().createBuiltInType<TrackerSequencerPlugin>();
    engine.getPluginManager().createBuiltInType<SlicerSamplerPlugin>();
    engine.getPluginManager().createBuiltInType<ScopeTapPlugin>();
    engine.getPluginManager().createBuiltInType<StemTapPlugin>();

    if (auto* ui = dynamic_cast<PluginUIBehaviour*> (&engine.getUIBehaviour()))
        ui->tracker = this;   // plugin windows: MIDI learn

    // Cmajor patches: load the JIT runtime and pick up the patches in the default folders
    if (cmajor::initialise())
        cmajor::scanDefaultLocations (engine.getPluginManager());

    edit = te::Edit::createSingleTrackEdit (engine);
    edit->playInStopEnabled = true;   // keep the graph running while stopped, for note audition
    edit->ensureNumberOfAudioTracks (numChannels);

    const auto tracks = te::getAudioTracks (*edit);
    jassert (tracks.size() >= numChannels);

    for (int i = 0; i < numChannels; ++i)
    {
        auto& c = channels[static_cast<size_t> (i)];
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

        // Scope tap right after the slicer; the instrument and the FX are always inserted
        // between the two, so it stays the last plugin before volume/pan
        if (auto p = edit->getPluginCache().createNewPlugin (ScopeTapPlugin::xmlTypeName, {}))
        {
            c.track->pluginList.insertPlugin (p, c.track->pluginList.indexOf (c.slicer.get()) + 1, nullptr);
            c.scope = dynamic_cast<ScopeTapPlugin*> (p.get());
        }

        // Stem tap right after volume/pan: the multitrack REC records post-fader
        if (auto p = edit->getPluginCache().createNewPlugin (StemTapPlugin::xmlTypeName, {}))
        {
            c.track->pluginList.insertPlugin (p, c.track->pluginList.indexOf (c.track->getVolumePlugin()) + 1, nullptr);
            c.stem = dynamic_cast<StemTapPlugin*> (p.get());
        }

        jassert (c.slicer != nullptr && c.sequencer != nullptr && c.scope != nullptr && c.stem != nullptr);

        c.sequencer->setPatternBank (&patterns);
        c.sequencer->setTrackIndex (i);
        c.sequencer->setGate (&gates[static_cast<size_t> (i)]);
        c.scope->setGate (&gates[static_cast<size_t> (i)]);
        c.stem->setTarget (&stemBuffers, i);
        c.sequencer->setDestination (0, static_cast<uint8_t> (c.midiChannel - 1));
    }

    loadDefaultSamples();
    setBpm (136.0);   // default tempo
    ensureStereoOutput();
    updateOutputRouting();
    edit->getTransport().ensureContextAllocated();
    recorder = std::make_unique<OutputRecorder> (engine.getDeviceManager(), stemBuffers);
    sampleRecorder = std::make_unique<SampleRecorder> (engine.getDeviceManager().deviceManager);

    if (cmajor::isAvailable())
        startTimer (500);
}

// A saved device layout can leave the audio output as a single mono channel ("Output 1"):
// the stereo tracks then play on the left only. Always run the outputs as stereo pairs.
void TrackerEngine::ensureStereoOutput()
{
    auto& dm = engine.getDeviceManager();
    auto* def = dm.getDefaultWaveOutDevice();

    // Stereo already (or no audio device at all): nothing to do
    if (def != nullptr && def->getChannels().getNumChannels() >= 2)
        return;

    if (dm.getWaveOutputDevices().empty())
        return;

    dm.setAllWaveOutputsToNumChannels (2);

    // The default may now be gone or still mono: pick the first stereo output
    auto* now = dm.getDefaultWaveOutDevice();

    if (now == nullptr || now->getChannels().getNumChannels() < 2)
        for (auto* d : dm.getWaveOutputDevices())
            if (d->getChannels().getNumChannels() >= 2)
            {
                dm.setDefaultWaveOutDevice (d->getDeviceID());
                break;
            }
}

TrackerEngine::~TrackerEngine()
{
    autoScan = nullptr;   // waits for the scan thread (aborts the plugin being scanned)
    stopTimer();
    onLearnCC = nullptr;
    pendingCcMappings.clear();
    sampleRecorder = nullptr;
    recorder = nullptr;   // closes a running take, removes the output tap
    detachMeters();
    edit->getTransport().stop (false, true);

    for (auto& fx : masterEffects)
    {
        if (fx != nullptr)
            fx->hideWindowForShutdown();

        fx = nullptr;
    }

    for (auto& c : channels)
    {
        c.ccTargets.clear();

        if (c.sequencer != nullptr)
        {
            c.sequencer->setPatternBank (nullptr);
            c.sequencer->setGate (nullptr);
            c.sequencer->setCcMap (nullptr);
        }

        if (c.instrument != nullptr)
            c.instrument->hideWindowForShutdown();

        for (auto& fx : c.effects)
        {
            if (fx != nullptr)
                fx->hideWindowForShutdown();

            fx = nullptr;
        }

        c.instrument = nullptr;
        c.slicer = nullptr;

        if (c.scope != nullptr)
            c.scope->setGate (nullptr);

        if (c.stem != nullptr)
            c.stem->setTarget (nullptr, 0);

        c.stem = nullptr;
        c.scope = nullptr;
        c.sequencer = nullptr;
    }

    edit = nullptr;
}

//==============================================================================
void TrackerEngine::play (int fromRow)
{
    auto& transport = edit->getTransport();

    if (transport.isPlaying())
        stop();

    const auto& startPattern = patterns.get (patterns.getRequested());

    for (auto& c : channels)
        c.sequencer->setStartRow (juce::jlimit (0, startPattern.getLength() - 1, fromRow));

    patterns.resetLatch();
    transport.setPosition (tracktion::TimePosition());

    // REC armed: a new take starts right before the transport does
    if (auto error = recorder->transportStarted (getStemDelays()); error.isNotEmpty() && onPluginError != nullptr)
        onPluginError (error);

    transport.play (false);
}

void TrackerEngine::stop()
{
    // A change still waiting for the end of the pattern is dropped: we stay on what was playing
    if (getPlayingRow() >= 0)
        patterns.setRequested (getLeadSequencer().getPlayingPattern());

    edit->getTransport().stop (false, false);
    recorder->transportStopped();   // a running take rings out for its tail, then closes
}

// Tracktion delays the tracks with less plugin latency to line them up when it sums them, and the
// master FX add theirs: both happen after the stem taps, so the recorder has to do the same
OutputRecorder::StemDelays TrackerEngine::getStemDelays() const
{
    const double sr = engine.getDeviceManager().getSampleRate();

    const auto getLatency = [sr] (const te::PluginList& list)
    {
        int samples = 0;

        for (auto* p : list)
            samples += juce::roundToInt (p->getLatencySeconds() * sr);   // (rounded per plugin, like PluginNode)

        return samples;
    };

    OutputRecorder::StemDelays delays {};
    int longest = 0;

    for (size_t i = 0; i < channels.size(); ++i)
    {
        delays[i] = getLatency (channels[i].track->pluginList);

        if (channels[i].mode != Mode::midiOut)   // (not part of the audio mix)
            longest = juce::jmax (longest, delays[i]);
    }

    const int total = longest + getLatency (edit->getMasterPluginList());

    for (auto& d : delays)
        d = juce::jmax (0, total - d);

    return delays;
}

const TrackerSequencerPlugin& TrackerEngine::getLeadSequencer() const
{
    // Every track keeps running (a muted one is only silenced, see TrackGate), so they all agree
    return *channels[0].sequencer;
}

int TrackerEngine::getCurrentPattern() const
{
    const auto& seq = getLeadSequencer();
    return getPlayingRow() >= 0 ? seq.getPlayingPattern() : patterns.getRequested();
}

int TrackerEngine::getQueuedPattern() const
{
    const auto& seq = getLeadSequencer();
    const auto requested = patterns.getRequested();
    return getPlayingRow() >= 0 && seq.getPlayingPattern() != requested ? requested : -1;
}

void TrackerEngine::selectPattern (int index)
{
    patterns.setRequested (index);
}

bool TrackerEngine::isPlaying() const
{
    return edit->getTransport().isPlaying();
}

void TrackerEngine::setMetronome (bool on)
{
    edit->clickTrackEnabled = on;
    edit->clickTrackEmphasiseBars = true;   // accent on beat 1 of every 4/4 bar
    edit->clickTrackRecordingOnly = false;
}

bool TrackerEngine::isMetronome() const
{
    return edit->clickTrackEnabled.get();
}

void TrackerEngine::setBpm (double bpm)
{
    bpm = juce::jlimit (20.0, 999.0, bpm);

    for (auto& c : channels)
        c.sequencer->setBpm (bpm);

    // Keep the Edit's tempo in sync so tempo-aware plugins/effects follow along
    if (auto tempo = edit->tempoSequence.getTempo (0))
        tempo->setBpm (bpm);

    sendChangeMessage();   // (the slice screen shows the song tempo next to the sample's)
}

double TrackerEngine::getBpm() const
{
    return channels[0].sequencer->getBpm();
}

int TrackerEngine::getPlayingRow() const
{
    return isPlaying() ? getLeadSequencer().getPlayingRow() : -1;
}

//==============================================================================
void TrackerEngine::setMode (int channel, Mode m)
{
    ch (channel).mode = m;
    ch (channel).sequencer->setDeferOnAllNotesOff (m == Mode::midiOut);
    ch (channel).sequencer->setChordVoices (getChordVoices (channel));

    updatePluginEnablement (ch (channel));
    updateCcMap (ch (channel));
    updateOutputRouting();
    sendChangeMessage();
}

void TrackerEngine::updatePluginEnablement (Channel& c)
{
    // Only the active sound source runs; a disabled plugin is bypassed and passes MIDI
    // (and audio) straight through, so MIDI OUT gets the sequencer's MIDI untouched.
    c.slicer->setEnabled (c.mode == Mode::sampler);

    if (c.instrument != nullptr)
        c.instrument->setEnabled (c.mode == Mode::plugin);

    // Insert FX colour the audio of the sampler or the instrument; MIDI OUT has no audio
    for (size_t i = 0; i < c.effects.size(); ++i)
        if (c.effects[i] != nullptr)
            c.effects[i]->setEnabled (c.mode != Mode::midiOut && ! c.effectBypassed[i]);

    // No audio in MIDI OUT mode, and a disabled plugin can't get in the way of the MIDI
    if (c.scope != nullptr)
        c.scope->setEnabled (c.mode != Mode::midiOut);
}

void TrackerEngine::setMidiChannel (int channel, int midiChannel)
{
    auto& c = ch (channel);
    c.midiChannel = juce::jlimit (1, 16, midiChannel);
    c.sequencer->setDestination (0, static_cast<uint8_t> (c.midiChannel - 1));
    sendChangeMessage();
}

// Mute / solo live in the pattern (see Pattern::isAudible): these act on the current one
bool TrackerEngine::isMuted (int channel) const
{
    return patterns.get (getCurrentPattern()).isMuted (channel);
}

void TrackerEngine::setMuted (int channel, bool shouldMute)
{
    getPattern().setMuted (juce::jlimit (0, numChannels - 1, channel), shouldMute);
    sendChangeMessage();
}

bool TrackerEngine::isSoloed (int channel) const
{
    return patterns.get (getCurrentPattern()).isSoloed (channel);
}

void TrackerEngine::setSoloed (int channel, bool shouldSolo)
{
    getPattern().setSoloed (juce::jlimit (0, numChannels - 1, channel), shouldSolo);
    sendChangeMessage();
}

void TrackerEngine::setSoloExclusive (int channel)
{
    channel = juce::jlimit (0, numChannels - 1, channel);
    auto& pattern = getPattern();
    const auto only = 1u << channel;
    const bool alreadyExclusive = pattern.getSoloMask() == only;

    pattern.setMuteSoloMasks (pattern.getMuteMask(), alreadyExclusive ? 0u : only);
    sendChangeMessage();
}

bool TrackerEngine::isAnySoloed() const
{
    return patterns.get (getCurrentPattern()).isAnySoloed();
}

bool TrackerEngine::isAudible (int channel) const
{
    return patterns.get (getCurrentPattern()).isAudible (channel);
}

void TrackerEngine::setSliceKeys (int channel, bool shouldBeOn)
{
    ch (channel).sliceKeys = shouldBeOn;
    sendChangeMessage();
}

void TrackerEngine::setSliceCC (int channel, int cc)
{
    auto& c = ch (channel);
    c.sliceCC = juce::jlimit (0, 119, cc);

    if (c.slicer != nullptr)
        c.slicer->setSliceCC (c.sliceCC);

    sendChangeMessage();
}

void TrackerEngine::setRollCC (int channel, int cc)
{
    ch (channel).sequencer->setRollCC (cc);
    sendChangeMessage();
}

void TrackerEngine::setBendRange (int channel, int semitones)
{
    auto& c = ch (channel);
    c.sequencer->setBendRange (semitones);

    if (c.slicer != nullptr)
        c.slicer->setBendRange (semitones);

    sendChangeMessage();
}

void TrackerEngine::setCrushBits (int channel, int bits)
{
    if (auto& s = ch (channel).slicer)
        s->setCrushBits (bits);

    sendChangeMessage();
}

void TrackerEngine::setGainDb (int channel, int db)
{
    if (auto& s = ch (channel).slicer)
        s->setGainDb (db);

    sendChangeMessage();
}

void TrackerEngine::setTuneCents (int channel, int cents)
{
    if (auto& s = ch (channel).slicer)
        s->setTuneCents (cents);

    sendChangeMessage();
}

void TrackerEngine::setSampleBpm (int channel, double bpm)
{
    ch (channel).sampleBpm = bpm > 0.0 ? juce::jlimit (1.0, 999.0, bpm) : 0.0;
    sendChangeMessage();
}

double TrackerEngine::detectSampleBpm (int channel)
{
    auto& c = ch (channel);

    if (c.sample == nullptr || c.sample->getNumSamples() == 0 || c.sampleRate <= 0.0)
        return 0.0;

    const int start = juce::jlimit (0, c.sample->getNumSamples() - 1, c.rangeStart);
    const int end = juce::jlimit (start + 1, c.sample->getNumSamples(), c.rangeEnd > 0 ? c.rangeEnd : c.sample->getNumSamples());
    const int length = end - start;
    const double seconds = length / c.sampleRate;
    const int chans = juce::jmin (2, c.sample->getNumChannels());

    // SoundTouch needs several seconds of audio: a short range (a loop) is fed repeatedly
    te::TempoDetect detect (chans, c.sampleRate);
    const int total = juce::jmax (length, juce::roundToInt (c.sampleRate * 16.0));
    constexpr int blockSize = 16384;

    for (int fed = 0; fed < total;)
    {
        const int offset = fed % length;
        const int num = juce::jmin (blockSize, length - offset, total - fed);
        const std::array<const float*, 2> ptrs { c.sample->getReadPointer (0, start + offset),
                                                  c.sample->getReadPointer (chans - 1, start + offset) };
        detect.processSection (ptrs.data(), num);
        fed += num;
    }

    double bpm = detect.finishAndDetect();

    bool snapped = false;

    if (bpm > 0.0 && te::TempoDetect::getSensibleRange().contains (static_cast<float> (bpm)))
    {
        // A loop: a whole number of beats over the range gives the exact tempo
        if (const auto beats = std::round (seconds * bpm / 60.0); beats >= 1.0)
            if (const double loopBpm = beats * 60.0 / seconds; std::abs (loopBpm / bpm - 1.0) < 0.04)
            {
                bpm = loopBpm;
                snapped = true;
            }
    }

    if (! snapped)
    {
        // No usable detection (SoundTouch is unreliable on short breaks, and a loop is a whole number
        // of beats anyway): the range as 1, 2, 4 ... beats, nearest the song tempo
        const double song = getBpm();
        bpm = 60.0 / seconds;

        while (bpm < song / std::sqrt (2.0) && bpm < 999.0)  bpm *= 2.0;
        while (bpm >= song * std::sqrt (2.0) && bpm > 1.0)   bpm *= 0.5;
    }

    setSampleBpm (channel, bpm);
    return getSampleBpm (channel);
}

bool TrackerEngine::repitchToTempo (int channel)
{
    double sampleBpm = getSampleBpm (channel);

    if (sampleBpm <= 0.0)
        sampleBpm = detectSampleBpm (channel);

    const double song = getBpm();

    if (sampleBpm <= 0.0 || song <= 0.0)
        return false;

    // Speed ratio, folded by octaves into [1/sqrt 2, sqrt 2): the smallest pitch change
    double ratio = song / sampleBpm;

    while (ratio < 1.0 / std::sqrt (2.0))  ratio *= 2.0;
    while (ratio >= std::sqrt (2.0))       ratio *= 0.5;

    setTuneCents (channel, juce::roundToInt (1200.0 * std::log2 (ratio)));
    return true;
}

juce::String TrackerEngine::describeChannel (int channel) const
{
    const auto& c = channels[static_cast<size_t> (channel)];

    if (c.mode == Mode::midiOut)
        return "MIDI CH " + juce::String (c.midiChannel);

    if (c.mode == Mode::plugin)
        return (c.instrument != nullptr && cmajor::isPatch (c.instrument->desc) ? "CMJ " : "VST ")
                 + (c.instrument != nullptr ? c.instrument->getName() : juce::String ("(none)"));

    return "SMP " + c.sampleName;
}

//==============================================================================
juce::Array<juce::PluginDescription> TrackerEngine::getAvailableInstruments() const  { return getAvailablePlugins (true); }
juce::Array<juce::PluginDescription> TrackerEngine::getAvailableEffects() const      { return getAvailablePlugins (false); }

namespace
{
    /** The file a scanned plugin was found at ({} for AUs, whose identifier isn't a path). */
    juce::File getPluginFile (const juce::PluginDescription& d)
    {
        if (cmajor::isPatch (d))
            return cmajor::getPatchFile (d);

        return juce::File::isAbsolutePath (d.fileOrIdentifier) ? juce::File (d.fileOrIdentifier) : juce::File();
    }

    /** Of two copies of the same plugin (found in different folders), the one to offer:
        the copy inside this app first, then the most recently modified one. */
    bool isPreferredCopy (const juce::PluginDescription& a, const juce::PluginDescription& b)
    {
        const auto appBundle = juce::File::getSpecialLocation (juce::File::currentApplicationFile);
        const auto fa = getPluginFile (a), fb = getPluginFile (b);
        const bool inA = fa.isAChildOf (appBundle), inB = fb.isAChildOf (appBundle);

        if (inA != inB)
            return inA;

        return fa.getLastModificationTime() > fb.getLastModificationTime();
    }
}

juce::Array<juce::PluginDescription> TrackerEngine::getAvailablePlugins (bool instruments) const
{
    juce::Array<juce::PluginDescription> result;

    // The same plugin can be registered from several folders (a patch bundled in the app and
    // installed in ~/Library/Audio/Plug-Ins/Cmajor, a VST3 in both /Library and ~/Library) -
    // list it once
    for (const auto& d : engine.getPluginManager().knownPluginList.getTypes())
    {
        if (d.isInstrument != instruments)
            continue;

        auto same = std::find_if (result.begin(), result.end(), [&d] (const auto& r)
        {
            return r.pluginFormatName == d.pluginFormatName && r.name == d.name
                     && r.manufacturerName == d.manufacturerName;
        });

        if (same == result.end())
            result.add (d);
        else if (isPreferredCopy (d, *same))
            *same = d;
    }

    std::sort (result.begin(), result.end(), [] (const auto& a, const auto& b)
    {
        const auto ma = a.manufacturerName.toLowerCase(), mb = b.manufacturerName.toLowerCase();
        return ma != mb ? ma < mb : a.name.toLowerCase() < b.name.toLowerCase();
    });

    return result;
}

te::ExternalPlugin::Ptr TrackerEngine::createExternalPlugin (const juce::PluginDescription& desc, juce::String& error)
{
    if (cmajor::isPatch (desc) && ! cmajor::isAvailable())
    {
        error = "Cmajor runtime (libCmajPerformer.dylib) not found - install Cmajor to play " + desc.name;
        return {};
    }

    auto p = edit->getPluginCache().createNewPlugin (te::ExternalPlugin::xmlTypeName, desc);
    te::ExternalPlugin::Ptr ext = dynamic_cast<te::ExternalPlugin*> (p.get());

    if (ext == nullptr)
    {
        error = "Couldn't create plugin";
        return {};
    }

    if (ext->getAudioPluginInstance() == nullptr)
    {
        error = ext->getLoadError();

        if (error.isEmpty())
            error = "Couldn't load " + desc.name;

        return {};
    }

    // A Cmajor patch that fails to compile still loads (and rebuilds itself when its files
    // change), but it would be silent - report the compiler error instead
    if (auto compileError = te::getCmajorPatchCompileError (*ext); compileError.isNotEmpty())
    {
        error = desc.name + ": " + compileError;
        return {};
    }

    return ext;
}

juce::String TrackerEngine::loadInstrument (int channel, const juce::PluginDescription& desc)
{
    auto& c = ch (channel);
    juce::String error;
    auto ext = createExternalPlugin (desc, error);

    if (ext == nullptr)
        return error;

    removeInstrument (channel);

    // Right after the slicer, before the insert FX and Tracktion's volume/pan and meter
    const int index = c.track->pluginList.indexOf (c.slicer.get()) + 1;
    c.track->pluginList.insertPlugin (te::Plugin::Ptr (ext.get()), index, nullptr);
    c.instrument = ext;

    c.mode = Mode::plugin;
    c.sequencer->setDeferOnAllNotesOff (false);
    updatePluginEnablement (c);
    updateOutputRouting();
    sendChangeMessage();
    return {};
}

void TrackerEngine::removeInstrument (int channel)
{
    auto& c = ch (channel);

    if (c.instrument == nullptr)
        return;

    forgetCcMappings (c, c.instrument.get());
    c.instrument->hideWindowForShutdown();
    c.instrument->deleteFromParent();
    c.instrument = nullptr;

    if (c.mode == Mode::plugin)
        setMode (channel, Mode::sampler);
    else
        sendChangeMessage();
}

void TrackerEngine::showPluginEditor (te::Plugin* p)
{
    if (p == nullptr)
        return;

    // showWindowExplicitly() is a no-op for a window that is already open (e.g. lost behind the
    // main window), so also bring it to the front, un-minimising it if needed
    p->showWindowExplicitly();

    if (auto* w = p->windowState->pluginWindow.get())
    {
        if (auto* peer = w->getPeer(); peer != nullptr && peer->isMinimised())
            peer->setMinimised (false);

        w->setVisible (true);
        w->toFront (true);
    }
}

void TrackerEngine::showInstrumentEditor (int channel)
{
    showPluginEditor (getInstrument (channel));
}

//==============================================================================
juce::String TrackerEngine::loadEffect (int channel, int slot, const juce::PluginDescription& desc)
{
    if (! juce::isPositiveAndBelow (slot, maxEffects))
        return "Bad FX slot";

    auto& c = ch (channel);
    juce::String error;
    auto ext = createExternalPlugin (desc, error);

    if (ext == nullptr)
        return error;

    if (c.effects[static_cast<size_t> (slot)] != nullptr)
    {
        forgetCcMappings (c, c.effects[static_cast<size_t> (slot)].get());
        c.effects[static_cast<size_t> (slot)]->hideWindowForShutdown();
        c.effects[static_cast<size_t> (slot)]->deleteFromParent();
    }

    // After the sound source and any filled earlier slot, so the chain order is the slot order
    te::Plugin* anchor = c.slicer.get();

    if (c.instrument != nullptr)
        anchor = c.instrument.get();

    for (int i = 0; i < slot; ++i)
        if (c.effects[static_cast<size_t> (i)] != nullptr)
            anchor = c.effects[static_cast<size_t> (i)].get();

    const int index = c.track->pluginList.indexOf (anchor) + 1;
    c.track->pluginList.insertPlugin (te::Plugin::Ptr (ext.get()), index, nullptr);
    c.effects[static_cast<size_t> (slot)] = ext;
    c.effectBypassed[static_cast<size_t> (slot)] = false;

    updatePluginEnablement (c);
    sendChangeMessage();
    return {};
}

void TrackerEngine::removeEffect (int channel, int slot)
{
    if (! juce::isPositiveAndBelow (slot, maxEffects))
        return;

    auto& fx = ch (channel).effects[static_cast<size_t> (slot)];

    if (fx == nullptr)
        return;

    forgetCcMappings (ch (channel), fx.get());
    fx->hideWindowForShutdown();
    fx->deleteFromParent();
    fx = nullptr;
    ch (channel).effectBypassed[static_cast<size_t> (slot)] = false;
    sendChangeMessage();
}

te::ExternalPlugin* TrackerEngine::getEffect (int channel, int slot) const
{
    if (! juce::isPositiveAndBelow (slot, maxEffects))
        return nullptr;

    return channels[static_cast<size_t> (channel)].effects[static_cast<size_t> (slot)].get();
}

int TrackerEngine::getNumEffects (int channel) const
{
    int n = 0;

    for (auto& fx : channels[static_cast<size_t> (channel)].effects)
        n += fx != nullptr ? 1 : 0;

    return n;
}

bool TrackerEngine::isEffectBypassed (int channel, int slot) const
{
    return juce::isPositiveAndBelow (slot, maxEffects) && channels[static_cast<size_t> (channel)].effectBypassed[static_cast<size_t> (slot)];
}

void TrackerEngine::setEffectBypassed (int channel, int slot, bool shouldBypass)
{
    if (! juce::isPositiveAndBelow (slot, maxEffects))
        return;

    auto& c = ch (channel);
    c.effectBypassed[static_cast<size_t> (slot)] = shouldBypass;
    updatePluginEnablement (c);
    sendChangeMessage();
}

void TrackerEngine::showEffectEditor (int channel, int slot)
{
    showPluginEditor (getEffect (channel, slot));
}

//==============================================================================
float TrackerEngine::getChannelGainDb (int channel) const
{
    if (auto* v = channels[static_cast<size_t> (juce::jlimit (0, numChannels - 1, channel))].track->getVolumePlugin())
        return v->getVolumeDb();

    return 0.0f;
}

void TrackerEngine::setChannelGainDb (int channel, float dB)
{
    if (auto* v = ch (channel).track->getVolumePlugin())
    {
        v->setVolumeDb (juce::jlimit (minGainDb, maxGainDb, dB));
        sendChangeMessage();
    }
}

float TrackerEngine::getChannelPan (int channel) const
{
    if (auto* v = channels[static_cast<size_t> (juce::jlimit (0, numChannels - 1, channel))].track->getVolumePlugin())
        return v->getPan();

    return 0.0f;
}

void TrackerEngine::setChannelPan (int channel, float pan)
{
    if (auto* v = ch (channel).track->getVolumePlugin())
    {
        v->setPan (juce::jlimit (-1.0f, 1.0f, pan));
        sendChangeMessage();
    }
}

float TrackerEngine::getMasterGainDb() const
{
    if (auto v = edit->getMasterVolumePlugin())
        return v->getVolumeDb();

    return 0.0f;
}

void TrackerEngine::setMasterGainDb (float dB)
{
    if (auto v = edit->getMasterVolumePlugin())
    {
        v->setVolumeDb (juce::jlimit (minGainDb, maxGainDb, dB));
        sendChangeMessage();
    }
}

std::pair<float, float> TrackerEngine::getAndClearLevels (int channel)
{
    const bool isMaster = channel < 0 || channel >= numChannels;
    auto& m = meters[isMaster ? static_cast<size_t> (numChannels) : static_cast<size_t> (channel)];

    te::LevelMeasurer* measurer = nullptr;

    if (isMaster)
    {
        if (auto* ctx = edit->getCurrentPlaybackContext())
            measurer = &ctx->masterLevels;
    }
    else if (auto* meter = ch (channel).track->getLevelMeterPlugin())
    {
        measurer = &meter->measurer;
    }

    if (m.measurer.get() != measurer)
    {
        if (auto* old = m.measurer.get())
            old->removeClient (m.client);

        m.measurer = measurer;
        m.client.reset();

        if (measurer != nullptr)
            measurer->addClient (m.client);
    }

    if (measurer == nullptr)
        return { minGainDb, minGainDb };

    const auto left = m.client.getAndClearAudioLevel (0).dB;
    const auto right = m.client.getNumChannelsUsed() > 1 ? m.client.getAndClearAudioLevel (1).dB : left;
    return { left, right };
}

void TrackerEngine::detachMeters()
{
    for (auto& m : meters)
    {
        if (auto* measurer = m.measurer.get())
            measurer->removeClient (m.client);

        m.measurer = nullptr;
    }
}

juce::String TrackerEngine::loadMasterEffect (int slot, const juce::PluginDescription& desc)
{
    if (! juce::isPositiveAndBelow (slot, maxEffects))
        return "Bad FX slot";

    juce::String error;
    auto ext = createExternalPlugin (desc, error);

    if (ext == nullptr)
        return error;

    auto& list = edit->getMasterPluginList();

    if (auto& old = masterEffects[static_cast<size_t> (slot)]; old != nullptr)
    {
        old->hideWindowForShutdown();
        old->deleteFromParent();
        old = nullptr;
    }

    // After any filled earlier slot, so the chain order is the slot order
    int index = 0;

    for (int i = 0; i < slot; ++i)
        if (auto& fx = masterEffects[static_cast<size_t> (i)]; fx != nullptr)
            index = list.indexOf (fx.get()) + 1;

    list.insertPlugin (te::Plugin::Ptr (ext.get()), index, nullptr);
    masterEffects[static_cast<size_t> (slot)] = ext;
    masterEffectBypassed[static_cast<size_t> (slot)] = false;
    ext->setEnabled (true);

    sendChangeMessage();
    return {};
}

void TrackerEngine::removeMasterEffect (int slot)
{
    if (! juce::isPositiveAndBelow (slot, maxEffects))
        return;

    auto& fx = masterEffects[static_cast<size_t> (slot)];

    if (fx == nullptr)
        return;

    fx->hideWindowForShutdown();
    fx->deleteFromParent();
    fx = nullptr;
    masterEffectBypassed[static_cast<size_t> (slot)] = false;
    sendChangeMessage();
}

te::ExternalPlugin* TrackerEngine::getMasterEffect (int slot) const
{
    return juce::isPositiveAndBelow (slot, maxEffects) ? masterEffects[static_cast<size_t> (slot)].get() : nullptr;
}

int TrackerEngine::getNumMasterEffects() const
{
    int n = 0;

    for (auto& fx : masterEffects)
        n += fx != nullptr ? 1 : 0;

    return n;
}

bool TrackerEngine::isMasterEffectBypassed (int slot) const
{
    return juce::isPositiveAndBelow (slot, maxEffects) && masterEffectBypassed[static_cast<size_t> (slot)];
}

void TrackerEngine::setMasterEffectBypassed (int slot, bool shouldBypass)
{
    if (! juce::isPositiveAndBelow (slot, maxEffects))
        return;

    masterEffectBypassed[static_cast<size_t> (slot)] = shouldBypass;

    if (auto& fx = masterEffects[static_cast<size_t> (slot)]; fx != nullptr)
        fx->setEnabled (! shouldBypass);

    sendChangeMessage();
}

void TrackerEngine::showMasterEffectEditor (int slot)
{
    showPluginEditor (getMasterEffect (slot));
}

//==============================================================================
int TrackerEngine::getChannelOf (const te::Plugin& p) const
{
    for (int i = 0; i < numChannels; ++i)
    {
        const auto& c = channels[static_cast<size_t> (i)];

        if (c.instrument.get() == &p)
            return i;

        for (auto& fx : c.effects)
            if (fx.get() == &p)
                return i;
    }

    return -1;
}

bool TrackerEngine::isMappableParameter (juce::AudioPluginInstance& instance, juce::AudioProcessorParameter& param)
{
    const auto name = param.getName (64);
    return &param != instance.getBypassParameter() && ! (name.startsWith ("MIDI CC ") && name.containsChar ('|'));
}

std::vector<TrackerEngine::CcMapping> TrackerEngine::getCcMappings (const te::Plugin& p) const
{
    std::vector<CcMapping> result;
    const int channel = getChannelOf (p);

    if (channel < 0)
        return result;

    for (auto& t : channels[static_cast<size_t> (channel)].ccTargets)
    {
        if (t.plugin.get() != &p)
            continue;

        CcMapping m { t.cc, t.paramIndex, {} };

        if (auto* instance = t.plugin->getAudioPluginInstance())
            if (auto* param = instance->getParameters()[t.paramIndex])
                m.paramName = param->getName (64);

        result.push_back (m);
    }

    std::stable_sort (result.begin(), result.end(), [] (auto& a, auto& b) { return a.cc < b.cc; });
    return result;
}

juce::String TrackerEngine::addCcMapping (te::ExternalPlugin& p, int paramIndex, int cc)
{
    const int channel = getChannelOf (p);
    auto* instance = p.getAudioPluginInstance();

    if (channel < 0 || instance == nullptr)
        return "Plugin not on a track";

    auto* param = instance->getParameters()[paramIndex];

    if (param == nullptr || ! isMappableParameter (*instance, *param))
        return "This parameter can't be mapped";

    auto& c = ch (channel);

    if (! juce::isPositiveAndBelow (cc, 120))
        return "CC " + hex2 (cc) + " is a channel mode message (use 00-77)";

    if (cc == getRollCC (channel))
        return "CC " + hex2 (cc) + " is this track's roll CC";

    if (cc == c.sliceCC && c.mode == Mode::sampler)
        return "CC " + hex2 (cc) + " is this track's slice CC";

    std::erase_if (c.ccTargets, [&] (auto& t) { return t.plugin.get() == &p && t.paramIndex == paramIndex; });
    c.ccTargets.push_back ({ cc, te::ExternalPlugin::Ptr (&p), paramIndex });
    updateCcMap (c);
    sendChangeMessage();
    return {};
}

juce::String TrackerEngine::getParameterID (const juce::AudioProcessorParameter& param)
{
    if (auto* hosted = dynamic_cast<const juce::HostedAudioProcessorParameter*> (&param))
        return hosted->getParameterID();

    return juce::String (param.getParameterIndex());
}

int TrackerEngine::findParameter (const juce::AudioPluginInstance& instance, const juce::String& paramID, const juce::String& paramName)
{
    const auto& params = instance.getParameters();

    for (int i = 0; i < params.size(); ++i)
        if (getParameterID (*params[i]) == paramID)
            return i;

    for (int i = 0; i < params.size(); ++i)   // a plugin version with other ids
        if (params[i]->getName (64) == paramName)
            return i;

    return -1;
}

void TrackerEngine::addCcMappingWhenBuilt (te::ExternalPlugin& p, int cc, const juce::String& paramID, const juce::String& paramName)
{
    pendingCcMappings.push_back ({ te::ExternalPlugin::Ptr (&p), cc, paramID, paramName });
}

std::vector<TrackerEngine::PendingCcMapping> TrackerEngine::getPendingCcMappings (const te::Plugin& p) const
{
    std::vector<PendingCcMapping> result;
    std::copy_if (pendingCcMappings.begin(), pendingCcMappings.end(), std::back_inserter (result),
                  [&p] (auto& m) { return m.plugin.get() == &p; });
    return result;
}

void TrackerEngine::resolvePendingCcMappings()
{
    // (moved out first: addCcMapping tells listeners)
    for (auto& m : std::exchange (pendingCcMappings, {}))
    {
        auto* instance = m.plugin->getAudioPluginInstance();
        const int index = instance != nullptr ? findParameter (*instance, m.paramID, m.paramName) : -1;

        if (index < 0)
            pendingCcMappings.push_back (m);   // still building (or it failed to: kept, so saving doesn't lose it)
        else
            addCcMapping (*m.plugin, index, m.cc);
    }
}

void TrackerEngine::removeCcMapping (te::ExternalPlugin& p, int paramIndex)
{
    if (const int channel = getChannelOf (p); channel >= 0)
    {
        auto& c = ch (channel);
        std::erase_if (c.ccTargets, [&] (auto& t) { return t.plugin.get() == &p && t.paramIndex == paramIndex; });
        updateCcMap (c);
        sendChangeMessage();
    }
}

void TrackerEngine::clearCcMappings (te::Plugin& p)
{
    if (const int channel = getChannelOf (p); channel >= 0)
    {
        forgetCcMappings (ch (channel), &p);
        sendChangeMessage();
    }
}

juce::String TrackerEngine::describeMappedCc (int channel, int cc, int value) const
{
    if (! juce::isPositiveAndBelow (channel, numChannels))
        return {};

    const auto& c = channels[static_cast<size_t> (channel)];
    juce::StringArray result;

    if (c.mode != Mode::midiOut)
        for (auto& t : c.ccTargets)
            if (t.cc == cc)
                if (auto* instance = t.plugin->getAudioPluginInstance())
                    if (auto* param = instance->getParameters()[t.paramIndex])
                    {
                        auto text = param->getText (CcMap::toParamValue (*param, value), 12).trim();

                        if (text.containsOnly ("-0123456789.") && text.containsChar ('.'))   // "2.0" -> "2"
                            text = text.trimCharactersAtEnd ("0").trimCharactersAtEnd (".");

                        result.add (param->getName (24) + " = " + text);
                    }

    return result.joinIntoString (", ");
}

void TrackerEngine::forgetCcMappings (Channel& c, te::Plugin* p)
{
    const auto numBefore = c.ccTargets.size();
    std::erase_if (c.ccTargets, [p] (auto& t) { return t.plugin.get() == p; });
    std::erase_if (pendingCcMappings, [p] (auto& m) { return m.plugin.get() == p; });

    if (c.ccTargets.size() != numBefore)
        updateCcMap (c);   // the sequencer lets go of the plugin before it's deleted
}

void TrackerEngine::updateCcMap (Channel& c)
{
    // In MIDI OUT mode the CCs go out to the port untouched
    if (c.mode == Mode::midiOut || c.ccTargets.empty())
        c.sequencer->setCcMap (nullptr);
    else
        c.sequencer->setCcMap (new CcMap (c.ccTargets));
}

void TrackerEngine::handleLiveCC (int cc, int value) noexcept
{
    for (auto& c : channels)
        if (auto* seq = c.sequencer.get())
            seq->pushLiveCC (cc, value);
}

void TrackerEngine::timerCallback()
{
    resolvePendingCcMappings();

    std::map<te::Plugin*, juce::String> errors;

    auto check = [&] (te::ExternalPlugin* p)
    {
        if (p == nullptr || ! cmajor::isPatch (p->desc))
            return;

        const auto error = te::getCmajorPatchCompileError (*p);
        errors[p] = error;

        if (error.isNotEmpty() && pluginErrors[p] != error && onPluginError != nullptr)
            onPluginError (p->getName() + ": " + error);
    };

    for (auto& c : channels)
    {
        check (c.instrument.get());

        for (auto& fx : c.effects)
            check (fx.get());
    }

    for (auto& fx : masterEffects)
        check (fx.get());

    pluginErrors = std::move (errors);
}

void TrackerEngine::startPluginAutoScan()
{
    if (autoScan == nullptr)
    {
        autoScan = std::make_unique<PluginAutoScanner> (engine);
        autoScan->onFinished = [this]
        {
            auto callbacks = std::move (pluginScanDoneCallbacks);
            pluginScanDoneCallbacks.clear();

            for (auto& f : callbacks)
                f();
        };
    }

    autoScan->start();
}

bool TrackerEngine::isScanningPlugins() const
{
    return autoScan != nullptr && autoScan->isScanning();
}

void TrackerEngine::callWhenPluginScanDone (std::function<void()> f)
{
    if (isScanningPlugins())
        pluginScanDoneCallbacks.push_back (std::move (f));
    else
        f();
}

void TrackerEngine::showPluginList()
{
    auto& pm = engine.getPluginManager();

    if (autoScan != nullptr)
        autoScan->stop();   // the window's own scan uses the same scanner

    juce::DialogWindow::LaunchOptions o;
    o.dialogTitle = cmajor::isAvailable() ? "Plugins (scan for VST3 / AU / Cmajor instruments and effects)"
                                          : "Plugins (scan for VST3 / AU instruments and effects)";
    o.dialogBackgroundColour = juce::Colour (0xff888888);
    o.content.setOwned (new juce::PluginListComponent (pm.pluginFormatManager, pm.knownPluginList,
                                                       engine.getTemporaryFileManager().getTempFile ("PluginScanDeadMansPedal"),
                                                       std::addressof (engine.getPropertyStorage().getPropertiesFile()),
                                                       true));
    o.content->setSize (800, 600);
    o.resizable = true;
    o.useNativeTitleBar = false;   // Amiga-style title bar from TrackerLookAndFeel
    o.escapeKeyTriggersCloseButton = true;
    o.launchAsync();
}

//==============================================================================
TrackerEngine::DecodedSample TrackerEngine::decodeSample (juce::AudioFormatManager& formats, const juce::File& file,
                                                          const std::function<bool()>& shouldStop)
{
    DecodedSample result;

    if (! file.existsAsFile())
    {
        result.error = "File not found";
        return result;
    }

    const std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

    if (reader == nullptr)
    {
        result.error = "Unsupported audio file";
        return result;
    }

    constexpr double maxSeconds = 600.0;
    const auto numSamples = static_cast<int> (std::min<juce::int64> (reader->lengthInSamples,
                                                         static_cast<juce::int64> (maxSeconds * reader->sampleRate)));
    const int numChannelsInFile = static_cast<int> (juce::jlimit (1u, 2u, reader->numChannels));

    if (numSamples <= 0)
    {
        result.error = "Empty audio file";
        return result;
    }

    auto buffer = std::make_shared<juce::AudioBuffer<float>> (numChannelsInFile, numSamples);
    constexpr int blockSize = 1 << 18;   // a few seconds: how often shouldStop is asked

    for (int pos = 0; pos < numSamples; pos += blockSize)
    {
        if (shouldStop != nullptr && shouldStop())
            return result;

        reader->read (buffer.get(), pos, juce::jmin (blockSize, numSamples - pos), pos, true, numChannelsInFile > 1);
    }

    result.buffer = std::move (buffer);
    result.sampleRate = reader->sampleRate;
    return result;
}

juce::String TrackerEngine::loadSample (int channel, const juce::File& file)
{
    auto decoded = decodeSample (engine.getAudioFileFormatManager().readFormatManager, file);

    if (decoded.buffer == nullptr)
        return decoded.error;

    setSample (channel, std::move (decoded.buffer), decoded.sampleRate, file.getFileNameWithoutExtension());
    return {};
}

int TrackerEngine::getNumPreviewSlices (int channel) const
{
    const auto& c = channels[static_cast<size_t> (channel)];

    if (c.slices.size() > 1)
        for (int i = 0; i < PatternBank::numPatterns; ++i)
        {
            const auto& p = patterns.get (i);

            for (int row = 0; row < p.getLength(); ++row)
            {
                const auto step = p.getStep (channel, row);

                for (const auto& fx : step.fx)
                    if (fx.command == Fx::controlChange && fx.index == c.sliceCC)
                        return static_cast<int> (c.slices.size());
            }
        }

    return 1;
}

std::vector<int> TrackerEngine::getEqualSlices (int numSamples, int numSlices)
{
    std::vector<int> starts { 0 };

    for (int i = 1; i < numSlices; ++i)
        starts.push_back (static_cast<int> (static_cast<juce::int64> (numSamples) * i / numSlices));

    return starts;
}

void TrackerEngine::previewSample (int channel, SlicerSamplerPlugin::SampleBuffer buffer, double sampleRate)
{
    auto& c = ch (channel);

    if (buffer == nullptr || c.mode != Mode::sampler || (isTakingSample() && takeChannel == channel))
        return;

    const int length = buffer->getNumSamples();
    c.slicer->swapSample (std::move (buffer), sampleRate, getEqualSlices (length, getNumPreviewSlices (channel)), 0, length);
    c.previewingSample = true;

    auto hasNotes = [this, channel]
    {
        const auto& p = getPattern();

        for (int row = 0; row < p.getLength(); ++row)
            if (p.getStep (channel, row).isNote())
                return true;

        return false;
    };

    if (! isPlaying() || ! hasNotes())
        c.slicer->startPreview (0);
}

void TrackerEngine::endSamplePreview (int channel)
{
    auto& c = ch (channel);

    if (std::exchange (c.previewingSample, false))
        c.slicer->swapSample (c.sample, c.sampleRate, c.slices, c.rangeStart, c.rangeEnd);
}

void TrackerEngine::setSample (int channel, SlicerSamplerPlugin::SampleBuffer buffer, double sampleRate, const juce::String& name)
{
    auto& c = ch (channel);
    c.sample = std::move (buffer);
    c.sampleRate = sampleRate;
    c.sampleName = name;
    c.slices = { 0 };
    c.rangeStart = 0;
    c.rangeEnd = c.sample != nullptr ? c.sample->getNumSamples() : 0;
    c.sampleBpm = 0.0;
    c.previewingSample = false;

    c.slicer->setSample (c.sample, c.sampleRate);   // (resets the slicer's slices and range too)
    sendChangeMessage();
}

TrackerEngine::AppendResult TrackerEngine::appendSamples (int channel, const juce::StringArray& files)
{
    AppendResult result;
    auto& c = ch (channel);

    if (isTakingSample() && takeChannel == channel)
    {
        result.message = "STOP SAMPLING FIRST";
        return result;
    }

    const auto old = c.sample;
    const int oldLength = old != nullptr ? old->getNumSamples() : 0;
    double rate = oldLength > 0 ? c.sampleRate : 0.0;   // 0: the first file sets it
    auto name = c.sampleName;

    struct Part
    {
        SlicerSamplerPlugin::SampleBuffer buffer;
        int start = 0, length = 0;
    };

    std::vector<Part> parts;
    juce::StringArray unreadable;
    int total = oldLength;
    bool cut = false;

    auto getRoom = [&] { return static_cast<int> (maxAppendedSeconds * rate) - total; };

    for (const auto& path : files)
    {
        if (rate > 0.0 && getRoom() <= 0)
        {
            cut = true;
            break;
        }

        const juce::File file (path);
        auto decoded = decodeSample (engine.getAudioFileFormatManager().readFormatManager, file);

        if (decoded.buffer == nullptr)
        {
            unreadable.add (file.getFileName());
            continue;
        }

        if (rate <= 0.0)
        {
            rate = decoded.sampleRate;
            name = file.getFileNameWithoutExtension();
        }

        const int fileLength = decoded.buffer->getNumSamples();
        const int length = juce::jmin (fileLength, getRoom());
        cut = cut || length < fileLength;
        parts.push_back ({ std::move (decoded.buffer), total, length });
        total += length;
    }

    juce::StringArray messages;

    if (cut)
        messages.add (parts.empty() ? "SAMPLE IS FULL (30 SECONDS)" : "CUT AT 30 SECONDS");

    if (! unreadable.isEmpty())
        messages.add ("CAN'T READ " + unreadable.joinIntoString (", "));

    if (! parts.empty())
    {
        auto joined = std::make_shared<juce::AudioBuffer<float>> (2, total);

        // Mono goes to both sides
        auto copyIn = [&joined] (const juce::AudioBuffer<float>& source, int start, int length)
        {
            for (int side = 0; side < 2; ++side)
                joined->copyFrom (side, start, source, juce::jmin (side, source.getNumChannels() - 1), 0, length);
        };

        if (oldLength > 0)
            copyIn (*old, 0, oldLength);

        auto slices = c.slices;

        for (const auto& p : parts)
        {
            copyIn (*p.buffer, p.start, p.length);

            if (p.start > 0)
                slices.push_back (p.start);
        }

        const int start = c.rangeStart;
        const bool trimmedEnd = c.rangeEnd < oldLength;
        const int end = trimmedEnd ? c.rangeEnd : total;
        const double bpm = c.sampleBpm;

        if (static_cast<int> (slices.size()) > SlicerSamplerPlugin::maxSlices)
            messages.add ("NO SLICES LEFT (" + juce::String (SlicerSamplerPlugin::maxSlices) + ")");

        if (trimmedEnd)
            messages.add ("MOVE THE E MARKER TO HEAR IT");

        setSample (channel, std::move (joined), rate, name);
        c.sampleBpm = bpm;
        setSlices (channel, std::move (slices));
        setSampleRange (channel, start, end);
    }

    result.numAdded = static_cast<int> (parts.size());
    result.message = messages.joinIntoString (" - ");
    return result;
}

juce::String TrackerEngine::startSampleTake (int channel)
{
    if (getMode (channel) != Mode::sampler)
        return "Track is not a sampler track";

    if (auto err = sampleRecorder->start(); err.isNotEmpty())
        return err;

    takeChannel = channel;
    updateSampleTake();
    return {};
}

void TrackerEngine::updateSampleTake()
{
    if (sampleRecorder == nullptr || sampleRecorder->getSeconds() <= 0.0)
        return;

    auto b = sampleRecorder->snapshot();
    setSample (takeChannel, b, sampleRecorder->getSampleRate(), "TAKE");
}

void TrackerEngine::stopSampleTake()
{
    if (! isTakingSample())
        return;

    sampleRecorder->stop();
    updateSampleTake();
}

void TrackerEngine::loadDefaultSamples()
{
    if (loadSample (0, createDefaultSample()).isNotEmpty())
        return;

    for (int i = 1; i < numChannels; ++i)
        setSample (i, channels[0].sample, channels[0].sampleRate, channels[0].sampleName);
}

//==============================================================================
void TrackerEngine::resetToDefaults()
{
    stop();

    for (int i = 0; i < PatternBank::numPatterns; ++i)
    {
        auto& p = patterns.get (i);
        p.clear();
        p.setLength (Pattern::defaultLength);
        p.setSwing (Pattern::noSwing);
        p.setMuteSoloMasks (0, 0);
    }

    patterns.setRequested (0);
    patterns.resetLatch();

    for (int i = 0; i < numChannels; ++i)
    {
        for (int slot = 0; slot < maxEffects; ++slot)
            removeEffect (i, slot);

        removeInstrument (i);

        auto& c = channels[static_cast<size_t> (i)];
        setChannelGainDb (i, 0.0f);
        setChannelPan (i, 0.0f);
        c.sliceKeys = false;
        setMidiChannel (i, i + 1);
        setSliceCC (i, SlicerSamplerPlugin::sliceSelectCC);
        setRollCC (i, TrackerSequencerPlugin::defaultRollCC);
        setBendRange (i, TrackerSequencerPlugin::defaultBendRange);
        setCrushBits (i, 0);
        setTuneCents (i, 0);
        setGainDb (i, 0);
        setMode (i, Mode::sampler);
    }

    for (int slot = 0; slot < maxEffects; ++slot)
        removeMasterEffect (slot);

    setMasterGainDb (defaultMasterGainDb);
    loadDefaultSamples();
    setBpm (136.0);
    sendChangeMessage();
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

    if (static_cast<int> (newSlices.size()) > SlicerSamplerPlugin::maxSlices)
        newSlices.resize (static_cast<size_t> (SlicerSamplerPlugin::maxSlices));

    c.slices = std::move (newSlices);
    c.slicer->setSlices (c.slices);
    sendChangeMessage();
}

void TrackerEngine::setSampleRange (int channel, int start, int end)
{
    auto& c = ch (channel);
    const int length = c.sample != nullptr ? c.sample->getNumSamples() : 0;

    if (length <= 0)
        return;

    c.rangeStart = juce::jlimit (0, length - 1, start);
    c.rangeEnd = juce::jlimit (c.rangeStart + 1, length, end);
    c.slicer->setRange (c.rangeStart, c.rangeEnd);
    sendChangeMessage();
}

void TrackerEngine::autoSlice (int channel, int numSlices)
{
    auto& c = ch (channel);

    if (c.sample == nullptr || c.rangeEnd <= c.rangeStart)
        return;

    // Analyse only the part between the start / end points (a view, no copy)
    const int start = c.rangeStart;
    const juce::AudioBuffer<float> range (const_cast<float* const*> (c.sample->getArrayOfReadPointers()),
                                          c.sample->getNumChannels(), start, c.rangeEnd - start);

    auto found = findTransientSlices (range, c.sampleRate, juce::jlimit (2, SlicerSamplerPlugin::maxSlices, numSlices));

    for (auto& s : found)
        s += start;   // the first (start) is slice 0's audible start: setSlices keeps 0 too

    if (start > 0)
        found.erase (found.begin());

    setSlices (channel, std::move (found));
}

void TrackerEngine::auditionSlice (int channel, int index, bool start)
{
    auto& seq = *ch (channel).sequencer;

    if (start)
    {
        seq.sendLivePacket (midi2::controlChange (seq.getGroup(), seq.getChannel(), static_cast<uint8_t> (ch (channel).sliceCC),
                                                  midi2::value7To32 (static_cast<uint8_t> (juce::jlimit (0, 127, index)))));
        seq.sendLivePacket (midi2::noteOn (seq.getGroup(), seq.getChannel(), static_cast<uint8_t> (rootNote), midi2::velocity7To16 (0x7f)));
    }
    else
    {
        seq.sendLivePacket (midi2::noteOff (seq.getGroup(), seq.getChannel(), static_cast<uint8_t> (rootNote)));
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

    for (int i = 0; i < static_cast<int> (c.slices.size()); ++i)
        if (c.slices[static_cast<size_t> (i)] <= startSample)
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
                                       static_cast<uint8_t> (juce::jlimit (0, 127, note)), midi2::velocity7To16 (velocity)));
}

void TrackerEngine::auditionNoteOff (int channel, int note)
{
    auto& seq = *ch (channel).sequencer;
    seq.sendLivePacket (midi2::noteOff (seq.getGroup(), seq.getChannel(), static_cast<uint8_t> (juce::jlimit (0, 127, note))));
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
    patterns.resetLatch();

    juce::BigInteger tracksToDo;
    const auto allTracks = te::getAllTracks (*edit);

    for (int i = 0; i < numChannels; ++i)
    {
        auto& c = channels[static_cast<size_t> (i)];
        c.sequencer->setStartRow (0);

        // Every audio track: each pattern's mutes / solos silence the tracks as it plays (TrackGate)
        if (c.mode != Mode::midiOut)
            tracksToDo.setBit (allTracks.indexOf (c.track));

        // Cmajor patches JIT-compile in the background after loading and are silent until built
        if (c.instrument != nullptr && ! cmajor::waitUntilPlayable (*c.instrument))
        {
            DBG ("Cmajor patch not built in time: " << c.instrument->getName());
        }

        for (auto& fx : c.effects)
        {
            if (fx != nullptr && ! cmajor::waitUntilPlayable (*fx))
            {
                DBG ("Cmajor patch not built in time: " << fx->getName());
            }
        }
    }

    for (auto& fx : masterEffects)
    {
        if (fx != nullptr && ! cmajor::waitUntilPlayable (*fx))
        {
            DBG ("Cmajor patch not built in time: " << fx->getName());
        }
    }

    // (usePlugins = true also renders the master FX and the master volume)
    return te::Renderer::renderToFile ("Render", file, *edit,
                                       { tracktion::TimePosition(), tracktion::TimeDuration::fromSeconds (seconds) },
                                       tracksToDo, true, false, {}, false);
}

//==============================================================================
/** Synthesises a small chip-style pluck tuned to C-3 (MIDI 60) so there's something to play right away. */
juce::File TrackerEngine::createDefaultSample()
{
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile (ProjectInfo::projectName);
    dir.createDirectory();

    auto file = dir.getChildFile ("default_C3_pulse.wav");

    if (file.existsAsFile())
        return file;

    const double sr = 44100.0;
    const int numSamples = static_cast<int> (sr * 1.2);
    const double hz = juce::MidiMessage::getMidiNoteInHertz (rootNote);

    juce::AudioBuffer<float> buffer (1, numSamples);
    auto* d = buffer.getWritePointer (0);
    double phase = 0.0;

    for (int i = 0; i < numSamples; ++i)
    {
        const double t = i / sr;
        // Plain 8-bit-console pulse: 25% duty, short decay, volume stepped in 16 levels like a chip's 4-bit envelope.
        const double env = std::floor (std::exp (-t * 5.0) * 15.0 + 0.5) / 15.0 * std::min (1.0, t * 400.0);
        const double square = phase < 0.25 ? 1.0 : -1.0;
        d[i] = static_cast<float> (0.5 * env * square);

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
