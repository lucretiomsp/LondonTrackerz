#include "ProjectFile.h"
#include "CmajorSupport.h"

namespace lt::ProjectFile
{

const juce::Identifier rootType   { "SoftComputingTrackerProject" };
const juce::Identifier legacyRootType { "LondonTrackerProject" };   // projects saved before the rename

static bool isProjectTree (const juce::ValueTree& t)    { return t.hasType (rootType) || t.hasType (legacyRootType); }
const juce::Identifier editorType { "Editor" };

namespace
{
    namespace ids
    {
        #define LT_ID(name)  const juce::Identifier name { #name };
        LT_ID (version)  LT_ID (app)  LT_ID (bpm)  LT_ID (pattern)  LT_ID (midiOutId)  LT_ID (midiOutName)
        LT_ID (Samples)  LT_ID (Sample)  LT_ID (id)  LT_ID (name)  LT_ID (sampleRate)  LT_ID (numChannels)
        LT_ID (length)  LT_ID (swing)  LT_ID (format)  LT_ID (data)  LT_ID (hash)
        LT_ID (Channels)  LT_ID (Channel)  LT_ID (index)  LT_ID (mode)  LT_ID (midiChannel)  LT_ID (muted)  LT_ID (solo)  LT_ID (mutes)  LT_ID (solos)
        LT_ID (sliceKeys)  LT_ID (sliceCC)  LT_ID (rollCC)  LT_ID (bendRange)  LT_ID (crushBits)  LT_ID (sample)  LT_ID (slices)
        LT_ID (tune)  LT_ID (sampleGainDb)  LT_ID (sampleBpm)
        LT_ID (sampleStart)  LT_ID (sampleEnd)  LT_ID (gain)  LT_ID (pan)  LT_ID (Master)
        LT_ID (Instrument)  LT_ID (Effect)  LT_ID (slot)  LT_ID (bypassed)  LT_ID (state)  LT_ID (PLUGIN)
        LT_ID (Patterns)  LT_ID (Pattern)  LT_ID (Step)  LT_ID (track)  LT_ID (row)  LT_ID (note)  LT_ID (vel)
        LT_ID (fx1)  LT_ID (fx2)  LT_ID (Parameters)  LT_ID (P)  LT_ID (v)  LT_ID (CCMap)  LT_ID (Map)  LT_ID (cc)
        #undef LT_ID
    }

    using Mode = TrackerEngine::Mode;
    using SampleBuffer = SlicerSamplerPlugin::SampleBuffer;

    //==============================================================================
    juce::String toString (Mode m)
    {
        switch (m)
        {
            case Mode::midiOut:  return "midiOut";
            case Mode::plugin:   return "plugin";
            case Mode::sampler:  break;
        }

        return "sampler";
    }

    Mode modeFromString (const juce::String& s)
    {
        if (s == "midiOut")  return Mode::midiOut;
        if (s == "plugin")   return Mode::plugin;
        return Mode::sampler;
    }

    //==============================================================================
    // Steps: fx as "C4A40" = command letter, index, value (hex), like in the pattern
    juce::String toString (const FxSlot& f)
    {
        return juce::String::charToString (static_cast<juce::juce_wchar> (f.command)) + hex2 (f.index) + hex2 (f.value);
    }

    FxSlot fxFromString (const juce::String& s)
    {
        FxSlot f;

        if (s.length() >= 5 && Fx::isValid (static_cast<int> (s[0])))
        {
            f.command = static_cast<uint8_t> (s[0]);
            f.index   = static_cast<uint8_t> (s.substring (1, 3).getHexValue32() & 0x7f);
            f.value   = static_cast<uint8_t> (s.substring (3, 5).getHexValue32() & 0x7f);
        }

        return f;
    }

    /** A pattern's mute / solo mask as track numbers 1..8 ("2 5"), and back. */
    juce::String maskToString (uint32_t mask)
    {
        juce::StringArray tracks;

        for (int t = 0; t < Pattern::numTracks; ++t)
            if ((mask & (1u << t)) != 0)
                tracks.add (juce::String (t + 1));

        return tracks.joinIntoString (" ");
    }

    uint32_t maskFromString (const juce::String& text)
    {
        uint32_t mask = 0;

        for (const auto& token : juce::StringArray::fromTokens (text, false))
            if (const int t = token.getIntValue() - 1; juce::isPositiveAndBelow (t, Pattern::numTracks))
                mask |= 1u << t;

        return mask;
    }

    juce::ValueTree stepToTree (int track, int row, const Step& s)
    {
        juce::ValueTree t (ids::Step);
        t.setProperty (ids::track, track, nullptr);
        t.setProperty (ids::row, row, nullptr);

        if (s.isNote())         t.setProperty (ids::note, s.note, nullptr);
        else if (s.isNoteOff()) t.setProperty (ids::note, "off", nullptr);

        if (s.velocity != 0)
            t.setProperty (ids::vel, hex2 (s.velocity), nullptr);

        const std::array<const juce::Identifier*, Step::numFx> fxIds { &ids::fx1, &ids::fx2 };

        for (int i = 0; i < Step::numFx; ++i)
            if (! s.fx[static_cast<size_t> (i)].isEmpty())
                t.setProperty (*fxIds[static_cast<size_t> (i)], toString (s.fx[static_cast<size_t> (i)]), nullptr);

        return t;
    }

    Step stepFromTree (const juce::ValueTree& t)
    {
        Step s;

        if (t.hasProperty (ids::note))
        {
            const auto note = t[ids::note].toString();
            s.note = note == "off" ? Step::noteOff : juce::jlimit (0, 127, note.getIntValue());
        }

        s.velocity = static_cast<uint8_t> (t[ids::vel].toString().getHexValue32() & 0x7f);
        s.fx[0] = fxFromString (t[ids::fx1].toString());
        s.fx[1] = fxFromString (t[ids::fx2].toString());
        return s;
    }

    //==============================================================================
    // Audio: FLAC 24 bit (lossless for 16/24 bit sources), 32-bit float WAV when that can't
    // hold it (overs above 0 dBFS or an unusual sample rate)
    juce::String encodeAudio (const juce::AudioBuffer<float>& buffer, double sampleRate, juce::String& format)
    {
        juce::MemoryBlock block;

        {
            std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::MemoryOutputStream> (block, false);
            const auto options = juce::AudioFormatWriterOptions{}.withSampleRate (sampleRate)
                                                                 .withNumChannels (buffer.getNumChannels());
            std::unique_ptr<juce::AudioFormatWriter> writer;

            if (buffer.getMagnitude (0, buffer.getNumSamples()) <= 1.0f)
            {
                writer = juce::FlacAudioFormat().createWriterFor (stream, options.withBitsPerSample (24));
                format = "flac";
            }

            if (writer == nullptr)
            {
                writer = juce::WavAudioFormat().createWriterFor (stream, options.withBitsPerSample (32)
                                                                                .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint));
                format = "wav";
            }

            if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples()))
                return {};
        }   // the writer flushes into `block` here

        return juce::Base64::toBase64 (block.getData(), block.getSize());
    }

    SampleBuffer decodeAudio (const juce::String& base64, const juce::String& format)
    {
        juce::MemoryOutputStream decoded;

        if (! juce::Base64::convertFromBase64 (decoded, base64))
            return {};

        const auto block = decoded.getMemoryBlock();
        std::unique_ptr<juce::AudioFormat> audioFormat;

        if (format == "flac")       audioFormat = std::make_unique<juce::FlacAudioFormat>();
        else if (format == "wav")   audioFormat = std::make_unique<juce::WavAudioFormat>();
        else                        return {};

        std::unique_ptr<juce::AudioFormatReader> reader (audioFormat->createReaderFor (new juce::MemoryInputStream (block, false), true));

        if (reader == nullptr || reader->lengthInSamples <= 0)
            return {};

        const int numChannels = static_cast<int> (juce::jlimit (1u, 2u, reader->numChannels));
        auto buffer = std::make_shared<juce::AudioBuffer<float>> (numChannels, static_cast<int> (reader->lengthInSamples));
        reader->read (buffer.get(), 0, buffer->getNumSamples(), 0, true, numChannels > 1);
        return buffer;
    }

    /** FNV-1a over the sample data: a cheap identity for the "anything changed?" check. */
    juce::String fingerprint (const juce::AudioBuffer<float>& b)
    {
        uint64_t h = 14695981039346656037ull;

        for (int c = 0; c < b.getNumChannels(); ++c)
        {
            auto* bytes = reinterpret_cast<const uint8_t*> (b.getReadPointer (c));

            for (size_t i = 0; i < static_cast<size_t> (b.getNumSamples()) * sizeof (float); ++i)
                h = (h ^ bytes[i]) * 1099511628211ull;
        }

        return juce::String::toHexString (static_cast<juce::int64> (h));
    }

    bool sameAudio (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
    {
        if (a.getNumChannels() != b.getNumChannels() || a.getNumSamples() != b.getNumSamples())
            return false;

        for (int c = 0; c < a.getNumChannels(); ++c)
            if (std::memcmp (a.getReadPointer (c), b.getReadPointer (c), sizeof (float) * static_cast<size_t> (a.getNumSamples())) != 0)
                return false;

        return true;
    }

    //==============================================================================
    // Plugins: the description (to find it again) + the plugin's own state blob
    juce::String getPluginState (te::ExternalPlugin& p)
    {
        if (auto* instance = p.getAudioPluginInstance())
        {
            juce::MemoryBlock mb;
            instance->getStateInformation (mb);
            return juce::Base64::toBase64 (mb.getData(), mb.getSize());
        }

        return {};
    }

    /** The plugin's parameters, minus its bypass switch (the FX bypass is ours) and the 16 x 130
        "MIDI CC n|m" placeholders JUCE-built VST3s publish to receive MIDI CCs (not settings). */
    juce::Array<juce::AudioProcessorParameter*> getStoredParameters (juce::AudioPluginInstance& instance)
    {
        juce::Array<juce::AudioProcessorParameter*> result;

        for (auto* param : instance.getParameters())
        {
            const auto name = param->getName (64);

            if (param != instance.getBypassParameter() && ! (name.startsWith ("MIDI CC ") && name.containsChar ('|')))
                result.add (param);
        }

        return result;
    }

    juce::String getParameterID (const juce::AudioProcessorParameter& param)    { return TrackerEngine::getParameterID (param); }

    /** Every parameter value as well as the state blob: some plugins (e.g. VST3s whose edit
        controller doesn't follow a restored component state) come back with default parameters
        from the blob alone, so - like DAWs do - the values are re-applied after it. */
    juce::ValueTree parametersToTree (te::ExternalPlugin& p)
    {
        juce::ValueTree t (ids::Parameters);

        if (auto* instance = p.getAudioPluginInstance())
        {
            for (auto* param : getStoredParameters (*instance))
            {
                juce::ValueTree v (ids::P);
                v.setProperty (ids::id, getParameterID (*param), nullptr);
                v.setProperty (ids::name, param->getName (64), nullptr);
                v.setProperty (ids::v, param->getValue(), nullptr);
                t.appendChild (v, nullptr);
            }
        }

        return t;
    }

    void setPluginState (te::ExternalPlugin& p, const juce::ValueTree& saved)
    {
        auto* instance = p.getAudioPluginInstance();

        if (instance == nullptr)
            return;

        if (const auto base64 = saved[ids::state].toString(); base64.isNotEmpty())
        {
            juce::MemoryBlock mb;
            juce::MemoryOutputStream mo (mb, false);

            if (juce::Base64::convertFromBase64 (mo, base64) && mo.getDataSize() > 0)
            {
                mo.flush();
                mb.setSize (mo.getDataSize());
                cmajor::relocateState (mb, p.desc);   // a patch saved at another path (e.g. bundled in a moved app)
                instance->setStateInformation (mb.getData(), static_cast<int> (mb.getSize()));
            }
        }

        // Then any parameter the blob didn't bring back (matched by id; notifying the host keeps
        // Tracktion's cached parameter values in step)
        std::map<juce::String, juce::AudioProcessorParameter*> byID;

        for (auto* param : getStoredParameters (*instance))
            byID[getParameterID (*param)] = param;

        for (const auto& v : saved.getChildWithName (ids::Parameters))
        {
            if (auto it = byID.find (v[ids::id].toString()); it != byID.end() && v.hasProperty (ids::v))
            {
                const auto value = juce::jlimit (0.0f, 1.0f, static_cast<float> (v[ids::v]));

                if (std::abs (it->second->getValue() - value) > 1.0e-6f)
                    it->second->setValueNotifyingHost (value);
            }
        }
    }

    /** The plugin's CC -> parameter mappings; parameters by id (and name, for reading). */
    juce::ValueTree ccMappingsToTree (TrackerEngine& engine, te::ExternalPlugin& p)
    {
        juce::ValueTree t (ids::CCMap);
        auto* instance = p.getAudioPluginInstance();

        for (const auto& m : engine.getCcMappings (p))
        {
            if (auto* param = instance != nullptr ? instance->getParameters()[m.paramIndex] : nullptr)
            {
                juce::ValueTree map (ids::Map);
                map.setProperty (ids::cc, m.cc, nullptr);
                map.setProperty (ids::id, getParameterID (*param), nullptr);
                map.setProperty (ids::name, m.paramName, nullptr);
                t.appendChild (map, nullptr);
            }
        }

        for (const auto& m : engine.getPendingCcMappings (p))   // saved before the patch finished building
        {
            juce::ValueTree map (ids::Map);
            map.setProperty (ids::cc, m.cc, nullptr);
            map.setProperty (ids::id, m.paramID, nullptr);
            map.setProperty (ids::name, m.paramName, nullptr);
            t.appendChild (map, nullptr);
        }

        return t;
    }

    void restoreCcMappings (TrackerEngine& engine, te::ExternalPlugin& p, const juce::ValueTree& saved, const juce::String& context,
                            juce::StringArray& warnings)
    {
        auto* instance = p.getAudioPluginInstance();

        if (instance == nullptr)
            return;

        for (const auto& map : saved.getChildWithName (ids::CCMap))
        {
            const int index = TrackerEngine::findParameter (*instance, map[ids::id].toString(), map[ids::name].toString());

            if (index < 0 && cmajor::isPatch (p.desc))   // a patch builds in the background: no parameters yet
            {
                engine.addCcMappingWhenBuilt (p, map[ids::cc], map[ids::id].toString(), map[ids::name].toString());
                continue;
            }

            const auto error = index >= 0 ? engine.addCcMapping (p, index, map[ids::cc])
                                          : juce::String ("parameter not found");

            if (error.isNotEmpty())
                warnings.add (context + "CC " + hex2 (map[ids::cc]) + " -> \"" + map[ids::name].toString() + "\" - " + error);
        }
    }

    juce::ValueTree pluginToTree (TrackerEngine& engine, const juce::Identifier& type, te::ExternalPlugin& p)
    {
        juce::ValueTree t (type);
        t.setProperty (ids::name, p.getName(), nullptr);
        t.setProperty (ids::state, getPluginState (p), nullptr);

        if (auto xml = p.desc.createXml())
            t.appendChild (juce::ValueTree::fromXml (*xml), nullptr);

        t.appendChild (parametersToTree (p), nullptr);

        if (auto map = ccMappingsToTree (engine, p); map.getNumChildren() > 0)
            t.appendChild (map, nullptr);

        return t;
    }

    /** The saved plugin as scanned on this machine (it may live elsewhere now), else as saved. */
    std::optional<juce::PluginDescription> findPlugin (TrackerEngine& engine, const juce::ValueTree& t)
    {
        const auto descTree = t.getChildWithName (ids::PLUGIN);
        juce::PluginDescription saved;

        if (! descTree.isValid())
            return std::nullopt;

        if (auto xml = descTree.createXml(); xml == nullptr || ! saved.loadFromXml (*xml))
            return std::nullopt;

        const auto& known = engine.getEngine().getPluginManager().knownPluginList;

        if (auto match = known.getTypeForIdentifierString (saved.createIdentifierString()))
            return *match;

        // (the de-duplicated lists, so a patch that moved resolves to the copy in the app)
        auto candidates = engine.getAvailableInstruments();
        candidates.addArray (engine.getAvailableEffects());

        for (const auto& d : candidates)
            if (d.pluginFormatName == saved.pluginFormatName && d.name == saved.name
                 && d.manufacturerName == saved.manufacturerName)
                return d;

        return saved;
    }

}

//==============================================================================
juce::ValueTree createState (TrackerEngine& engine, bool includeAudio)
{
    juce::ValueTree root (rootType);
    root.setProperty (ids::version, currentVersion, nullptr);
    root.setProperty (ids::app, ProjectInfo::versionString, nullptr);
    root.setProperty (ids::bpm, engine.getBpm(), nullptr);
    root.setProperty (ids::pattern, engine.getCurrentPattern(), nullptr);
    root.setProperty (ids::midiOutId, engine.getMidiOutputPortId(), nullptr);
    root.setProperty (ids::midiOutName, engine.getMidiOutputPortName(), nullptr);

    // --- sample pool: channels sharing the same audio store it once
    juce::ValueTree samples (ids::Samples);
    std::vector<SampleBuffer> pool;
    std::array<int, TrackerEngine::numChannels> sampleIds;
    sampleIds.fill (-1);

    for (int i = 0; i < TrackerEngine::numChannels; ++i)
    {
        const auto buffer = engine.getSampleBuffer (i);

        if (buffer == nullptr)
            continue;

        for (size_t k = 0; k < pool.size() && sampleIds[static_cast<size_t> (i)] < 0; ++k)
            if (pool[k] == buffer || sameAudio (*pool[k], *buffer))
                sampleIds[static_cast<size_t> (i)] = static_cast<int> (k);

        if (sampleIds[static_cast<size_t> (i)] >= 0)
            continue;

        sampleIds[static_cast<size_t> (i)] = static_cast<int> (pool.size());
        pool.push_back (buffer);

        juce::ValueTree s (ids::Sample);
        s.setProperty (ids::id, sampleIds[static_cast<size_t> (i)], nullptr);
        s.setProperty (ids::name, engine.getSampleName (i), nullptr);
        s.setProperty (ids::sampleRate, engine.getSampleRate (i), nullptr);
        s.setProperty (ids::numChannels, buffer->getNumChannels(), nullptr);
        s.setProperty (ids::length, buffer->getNumSamples(), nullptr);

        if (includeAudio)
        {
            juce::String format;
            s.setProperty (ids::data, encodeAudio (*buffer, engine.getSampleRate (i), format), nullptr);
            s.setProperty (ids::format, format, nullptr);
        }
        else
        {
            s.setProperty (ids::hash, fingerprint (*buffer), nullptr);
        }

        samples.appendChild (s, nullptr);
    }

    root.appendChild (samples, nullptr);

    // --- channels
    juce::ValueTree channels (ids::Channels);

    for (int i = 0; i < TrackerEngine::numChannels; ++i)
    {
        juce::ValueTree c (ids::Channel);
        c.setProperty (ids::index, i, nullptr);
        c.setProperty (ids::mode, toString (engine.getMode (i)), nullptr);
        c.setProperty (ids::midiChannel, engine.getMidiChannel (i), nullptr);
        c.setProperty (ids::sliceKeys, engine.isSliceKeys (i), nullptr);
        c.setProperty (ids::sliceCC, engine.getSliceCC (i), nullptr);
        c.setProperty (ids::rollCC, engine.getRollCC (i), nullptr);
        c.setProperty (ids::bendRange, engine.getBendRange (i), nullptr);
        c.setProperty (ids::crushBits, engine.getCrushBits (i), nullptr);
        c.setProperty (ids::tune, engine.getTuneCents (i), nullptr);
        c.setProperty (ids::sampleGainDb, engine.getGainDb (i), nullptr);
        c.setProperty (ids::sampleBpm, engine.getSampleBpm (i), nullptr);
        c.setProperty (ids::sample, sampleIds[static_cast<size_t> (i)], nullptr);

        juce::StringArray slices;

        for (auto s : engine.getSlices (i))
            slices.add (juce::String (s));

        c.setProperty (ids::slices, slices.joinIntoString (" "), nullptr);
        c.setProperty (ids::sampleStart, engine.getSampleStart (i), nullptr);
        c.setProperty (ids::sampleEnd, engine.getSampleEnd (i), nullptr);
        c.setProperty (ids::gain, engine.getChannelGainDb (i), nullptr);
        c.setProperty (ids::pan, engine.getChannelPan (i), nullptr);

        if (auto* instrument = engine.getInstrument (i))
            c.appendChild (pluginToTree (engine, ids::Instrument, *instrument), nullptr);

        for (int slot = 0; slot < TrackerEngine::maxEffects; ++slot)
        {
            if (auto* fx = engine.getEffect (i, slot))
            {
                auto t = pluginToTree (engine, ids::Effect, *fx);
                t.setProperty (ids::slot, slot, nullptr);
                t.setProperty (ids::bypassed, engine.isEffectBypassed (i, slot), nullptr);
                c.appendChild (t, nullptr);
            }
        }

        channels.appendChild (c, nullptr);
    }

    root.appendChild (channels, nullptr);

    // --- master bus: fader + insert FX
    juce::ValueTree master (ids::Master);
    master.setProperty (ids::gain, engine.getMasterGainDb(), nullptr);

    for (int slot = 0; slot < TrackerEngine::maxEffects; ++slot)
    {
        if (auto* fx = engine.getMasterEffect (slot))
        {
            auto t = pluginToTree (engine, ids::Effect, *fx);
            t.setProperty (ids::slot, slot, nullptr);
            t.setProperty (ids::bypassed, engine.isMasterEffectBypassed (slot), nullptr);
            master.appendChild (t, nullptr);
        }
    }

    root.appendChild (master, nullptr);

    // --- patterns (only the used ones, only the filled steps)
    juce::ValueTree patterns (ids::Patterns);
    const auto emptyStep = Step{}.pack();

    for (int index = 0; index < PatternBank::numPatterns; ++index)
    {
        const auto& pattern = engine.getPattern (index);

        if (pattern.isEmpty() && pattern.getLength() == Pattern::defaultLength && pattern.getSwing() == Pattern::noSwing
             && pattern.getMuteMask() == 0 && pattern.getSoloMask() == 0)
            continue;

        juce::ValueTree p (ids::Pattern);
        p.setProperty (ids::index, index, nullptr);
        p.setProperty (ids::name, PatternBank::getName (index), nullptr);
        p.setProperty (ids::length, pattern.getLength(), nullptr);

        if (pattern.getSwing() != Pattern::noSwing)
            p.setProperty (ids::swing, pattern.getSwing(), nullptr);

        // Mutes / solos belong to the pattern: track numbers 1..8, e.g. mutes="2 5"
        if (pattern.getMuteMask() != 0)
            p.setProperty (ids::mutes, maskToString (pattern.getMuteMask()), nullptr);

        if (pattern.getSoloMask() != 0)
            p.setProperty (ids::solos, maskToString (pattern.getSoloMask()), nullptr);

        // Steps beyond the length are kept too: shortening a pattern doesn't erase them in the app
        for (int track = 0; track < Pattern::numTracks; ++track)
            for (int row = 0; row < Pattern::maxLength; ++row)
                if (const auto step = pattern.getStep (track, row); step.pack() != emptyStep)
                    p.appendChild (stepToTree (track, row, step), nullptr);

        patterns.appendChild (p, nullptr);
    }

    root.appendChild (patterns, nullptr);
    return root;
}

//==============================================================================
LoadResult restoreState (TrackerEngine& engine, const juce::ValueTree& root)
{
    LoadResult result;

    if (! isProjectTree (root))
    {
        result.error = "Not a Soft Computing Tracker project";
        return result;
    }

    if (static_cast<int> (root[ids::version]) > currentVersion)
        result.warnings.add ("Saved by a newer Soft Computing Tracker (format " + root[ids::version].toString()
                               + ") - some settings may not load");

    engine.resetToDefaults();
    engine.setBpm (root.getProperty (ids::bpm, 136.0));

    // --- patterns
    for (const auto& p : root.getChildWithName (ids::Patterns))
    {
        if (! p.hasType (ids::Pattern) || ! juce::isPositiveAndBelow (static_cast<int> (p[ids::index]), PatternBank::numPatterns))
            continue;

        auto& pattern = engine.getPattern (static_cast<int> (p[ids::index]));
        pattern.setLength (p.getProperty (ids::length, Pattern::defaultLength));
        pattern.setSwing (p.getProperty (ids::swing, Pattern::noSwing));
        pattern.setMuteSoloMasks (maskFromString (p[ids::mutes].toString()), maskFromString (p[ids::solos].toString()));

        for (const auto& s : p)
            if (s.hasType (ids::Step))
                pattern.setStep (s[ids::track], s[ids::row], stepFromTree (s));
    }

    // --- sample pool
    struct Decoded { SampleBuffer buffer; double sampleRate; juce::String name; };
    std::map<int, Decoded> pool;

    for (const auto& s : root.getChildWithName (ids::Samples))
    {
        if (! s.hasType (ids::Sample))
            continue;

        if (auto buffer = decodeAudio (s[ids::data].toString(), s[ids::format].toString()))
            pool[static_cast<int> (s[ids::id])] = { buffer, static_cast<double> (s.getProperty (ids::sampleRate, 44100.0)), s[ids::name].toString() };
        else
            result.warnings.add ("Sample \"" + s[ids::name].toString() + "\" couldn't be decoded");
    }

    // --- channels
    for (const auto& c : root.getChildWithName (ids::Channels))
    {
        const int i = c[ids::index];

        if (! c.hasType (ids::Channel) || ! juce::isPositiveAndBelow (i, TrackerEngine::numChannels))
            continue;

        const auto trackName = "Track " + juce::String (i + 1) + ": ";

        if (auto it = pool.find (static_cast<int> (c.getProperty (ids::sample, -1))); it != pool.end())
        {
            engine.setSample (i, it->second.buffer, it->second.sampleRate, it->second.name);

            std::vector<int> slices;

            for (const auto& token : juce::StringArray::fromTokens (c[ids::slices].toString(), false))
                slices.push_back (token.getIntValue());

            engine.setSlices (i, std::move (slices));

            // Start / end points (absent in older files: the whole sample)
            if (c.hasProperty (ids::sampleStart) || c.hasProperty (ids::sampleEnd))
                engine.setSampleRange (i, c.getProperty (ids::sampleStart, 0),
                                       c.getProperty (ids::sampleEnd, it->second.buffer->getNumSamples()));
        }

        engine.setMidiChannel (i, c.getProperty (ids::midiChannel, i + 1));
        // Older files: mute / solo were per track, for the whole song - they now go into every pattern
        if (c.hasProperty (ids::muted) || c.hasProperty (ids::solo))
            for (int index = 0; index < PatternBank::numPatterns; ++index)
            {
                engine.getPattern (index).setMuted (i, c[ids::muted]);
                engine.getPattern (index).setSoloed (i, c[ids::solo]);
            }

        engine.setSliceKeys (i, c[ids::sliceKeys]);
        engine.setSliceCC (i, c.getProperty (ids::sliceCC, SlicerSamplerPlugin::sliceSelectCC));
        engine.setRollCC (i, c.getProperty (ids::rollCC, TrackerSequencerPlugin::defaultRollCC));
        engine.setBendRange (i, c.getProperty (ids::bendRange, TrackerSequencerPlugin::defaultBendRange));
        engine.setCrushBits (i, c[ids::crushBits]);
        engine.setTuneCents (i, c[ids::tune]);              // (absent in older files: 0 cents, BPM unknown)
        engine.setGainDb (i, c[ids::sampleGainDb]);         // (absent in older files: 0 dB)
        engine.setSampleBpm (i, c[ids::sampleBpm]);
        engine.setChannelGainDb (i, c.getProperty (ids::gain, 0.0f));   // (absent in older files: 0 dB, centre)
        engine.setChannelPan (i, c.getProperty (ids::pan, 0.0f));

        if (const auto t = c.getChildWithName (ids::Instrument); t.isValid())
        {
            const auto desc = findPlugin (engine, t);
            const auto error = desc ? engine.loadInstrument (i, *desc) : juce::String ("no plugin description");

            if (error.isEmpty())
            {
                setPluginState (*engine.getInstrument (i), t);
                restoreCcMappings (engine, *engine.getInstrument (i), t, trackName + "instrument: ", result.warnings);
            }
            else
                result.warnings.add (trackName + "instrument \"" + t[ids::name].toString() + "\" - " + error);
        }

        for (const auto& t : c)
        {
            const int slot = t[ids::slot];

            if (! t.hasType (ids::Effect) || ! juce::isPositiveAndBelow (slot, TrackerEngine::maxEffects))
                continue;

            const auto desc = findPlugin (engine, t);
            const auto error = desc ? engine.loadEffect (i, slot, *desc) : juce::String ("no plugin description");

            if (error.isEmpty())
            {
                setPluginState (*engine.getEffect (i, slot), t);
                restoreCcMappings (engine, *engine.getEffect (i, slot), t, trackName + "FX " + juce::String (slot + 1) + ": ", result.warnings);
                engine.setEffectBypassed (i, slot, t[ids::bypassed]);
            }
            else
            {
                result.warnings.add (trackName + "FX " + juce::String (slot + 1) + " \"" + t[ids::name].toString() + "\" - " + error);
            }
        }

        // Last: loading an instrument switches to PLUGIN mode. Without its instrument the track plays the sampler
        auto mode = modeFromString (c[ids::mode].toString());

        if (mode == Mode::plugin && engine.getInstrument (i) == nullptr)
            mode = Mode::sampler;

        engine.setMode (i, mode);
    }

    // --- master bus (absent in older files: the default level, no FX)
    if (const auto master = root.getChildWithName (ids::Master); master.isValid())
    {
        engine.setMasterGainDb (master.getProperty (ids::gain, TrackerEngine::defaultMasterGainDb));

        for (const auto& t : master)
        {
            const int slot = t[ids::slot];

            if (! t.hasType (ids::Effect) || ! juce::isPositiveAndBelow (slot, TrackerEngine::maxEffects))
                continue;

            const auto desc = findPlugin (engine, t);
            const auto error = desc ? engine.loadMasterEffect (slot, *desc) : juce::String ("no plugin description");

            if (error.isEmpty())
            {
                setPluginState (*engine.getMasterEffect (slot), t);
                engine.setMasterEffectBypassed (slot, t[ids::bypassed]);
            }
            else
            {
                result.warnings.add ("Master FX " + juce::String (slot + 1) + " \"" + t[ids::name].toString() + "\" - " + error);
            }
        }
    }

    // --- MIDI output port, if this machine has it (by id, else by name)
    const auto portId = root[ids::midiOutId].toString(), portName = root[ids::midiOutName].toString();

    if (portId.isNotEmpty() || portName.isNotEmpty())
    {
        juce::String found;

        for (const auto& port : engine.getMidiOutputPorts())
            if (port.id == portId || (found.isEmpty() && portName.isNotEmpty() && port.name == portName))
                found = port.id;

        if (found.isNotEmpty())
        {
            if (found != engine.getMidiOutputPortId())
                engine.setMidiOutputPort (found);
        }
        else
        {
            result.warnings.add ("MIDI output \"" + portName + "\" not found");
        }
    }

    engine.selectPattern (root[ids::pattern]);
    return result;
}

//==============================================================================
juce::String writeFile (const juce::ValueTree& state, const juce::File& file)
{
    const auto xml = state.createXml();

    if (xml == nullptr)
        return "Couldn't serialise the project";

    if (! xml->writeTo (file))   // via a TemporaryFile: the old file survives a failed write
        return "Couldn't write " + file.getFullPathName();

    return {};
}

juce::String readFile (const juce::File& file, juce::ValueTree& result)
{
    if (! file.existsAsFile())
        return "File not found: " + file.getFullPathName();

    const auto xml = juce::XmlDocument::parse (file);

    if (xml == nullptr)
        return "Not a valid project file: " + file.getFileName();

    result = juce::ValueTree::fromXml (*xml);

    if (! isProjectTree (result))
        return "Not a Soft Computing Tracker project: " + file.getFileName();

    return {};
}

} // namespace lt::ProjectFile
