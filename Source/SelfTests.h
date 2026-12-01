#pragma once

#include "MainComponent.h"

/*  Headless self-tests, run from the command line:

      LondonTracker --render <out.wav>      offline render of the demo pattern (all sampler tracks)
      LondonTracker --snapshot <out.png>    UI image with the demo pattern
      LondonTracker --helpsnapshot <out.png>  the help window's content
      LondonTracker --slicetest <dir>       auto-slice accuracy + CC20 slice playback + slice screen PNG
      LondonTracker --miditest <out.txt>    MIDI OUT end to end through a virtual CoreMIDI port (live playback)
      LondonTracker --banktest <out.txt>    pattern banks: queued switches land at the pattern end (live playback) + <out.png>
      LondonTracker --slicekeystest <out.png>  slice keys mode: typed keys -> C-3 + C14 xx
      LondonTracker --midiintest <out.txt>  MIDI IN note entry through the IAC loopback
      LondonTracker --plugintest <plugin.vst3> <out.wav>
                                            VST3/AU instrument on tracks 1-3, offline render, checks it isn't silent
      LondonTracker --fxtest <instrument.vst3> <effect.vst3> <out.wav>
                                            instrument + insert FX: chain order, and wet render differs from dry (FX bypassed)
      LondonTracker --projecttest <out.ltproj> [instrument.vst3 [effect.vst3]]
                                            .ltproj save -> reset -> load round trip: state, sample audio, plugin params, render
      LondonTracker --cctest <instrument.vst3> <out.png>
                                            MIDI CC -> plugin parameter mappings: pattern + MIDI IN, project round trip, plugin window
*/

namespace lt::selftest
{

inline Step makeStep (int note, int vel, FxSlot fx0 = {}, FxSlot fx1 = {})
{
    Step s;
    s.note = note;
    s.velocity = (uint8_t) vel;
    s.fx = { fx0, fx1 };
    return s;
}

/** Track 1: FX showcase. Track 2: a bass line an octave down. Track 3: off-beat hats (high notes). */
inline void fillDemoPattern (Pattern& p)
{
    p.setStep (0, 0,  makeStep (60, 0x7f, { Fx::controlChange, 0x4a, 0x40 }));    // C-3, CC74 = 40
    p.setStep (0, 4,  makeStep (63, 0x64, { Fx::noteDelay, 0, 3 }));              // D#4 delayed 3 ticks
    p.setStep (0, 8,  makeStep (67, 0x50, { Fx::noteCut, 0, 2 }));                // G-4 cut after 2 ticks
    p.setStep (0, 12, makeStep (72, 0x40, { Fx::retrigger, 0, 2 }));              // C-5 retrig every 2 ticks
    p.setStep (0, 16, makeStep (60, 0x7f, { Fx::perNotePitch, 0, 0x50 }, { Fx::perNoteCC, 0x4a, 0x7f }));
    p.setStep (0, 18, makeStep (Step::empty, 0, { Fx::controlChange, 0x4a, 0x60 }));
    p.setStep (0, 20, makeStep (63, 0x30, { Fx::pitchBend, 0, 0x40 }, { Fx::polyPressure, 0, 0x22 }));
    p.setStep (0, 22, makeStep (Step::noteOff, 0));
    p.setStep (0, 24, makeStep (67, 0x7f, { Fx::programChange, 0, 0x05 }));
    p.setStep (0, 28, makeStep (60, 0x60, { Fx::controlChange, TrackerSequencerPlugin::defaultRollCC, 0x10 }));   // C-3 rolled, 16/beat = 4 hits (C1E 10)

    for (int r = 0; r < 32; r += 8)
        p.setStep (1, r, makeStep (48 + (r / 8 == 2 ? 5 : 0), 0x70));

    for (int r = 2; r < 32; r += 4)
        p.setStep (2, r, makeStep (84, 0x30, { Fx::noteCut, 0, 1 }));
}

//==============================================================================
inline void writePng (juce::Component& c, const juce::File& file)
{
    const auto image = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    file.deleteFile();
    juce::FileOutputStream os (file);
    juce::PNGImageFormat().writeImageToStream (image, os);
}

inline void writeWav (const juce::AudioBuffer<float>& b, double sr, const juce::File& file)
{
    file.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (file.createOutputStream().release());

    if (auto w = wav.createWriterFor (os, juce::AudioFormatWriterOptions{}.withSampleRate (sr)
                                                                         .withNumChannels (b.getNumChannels())
                                                                         .withBitsPerSample (24)))
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

//==============================================================================
inline void runSliceTest (TrackerEngine& engine, const juce::File& dir)
{
    const double sr = 44100.0;
    juce::AudioBuffer<float> loop (1, (int) (sr * 2.0));
    loop.clear();
    juce::Random rng (1);
    std::vector<int> truth;

    // 8 hits at slightly irregular positions, hit k = 200 * (k + 1) Hz
    for (int k = 0; k < 8; ++k)
    {
        const int start = (int) (sr * (k * 0.24 + 0.011 * (k % 3)));
        const double hz = 200.0 * (k + 1);
        truth.push_back (start);

        for (int n = 0; n < (int) (sr * 0.2) && start + n < loop.getNumSamples(); ++n)
        {
            const double t = n / sr;
            const double env = std::exp (-t * 18.0);
            const double click = n < 200 ? (rng.nextFloat() * 2.0 - 1.0) * (1.0 - n / 200.0) * 0.5 : 0.0;
            loop.addSample (0, start + n, (float) (0.7 * env * std::sin (juce::MathConstants<double>::twoPi * hz * t) + click));
        }
    }

    const auto wavFile = dir.getChildFile ("slicetest_loop.wav");
    writeWav (loop, sr, wavFile);

    std::cout << "load: " << (engine.loadSample (0, wavFile).isEmpty() ? "ok" : "FAILED") << std::endl;
    engine.autoSlice (0, 8);

    juce::String found, expected;
    for (auto s : engine.getSlices (0))  found << s << " ";
    for (auto s : truth)                 expected << s << " ";
    std::cout << "truth : " << expected << std::endl << "slices: " << found << std::endl;

    // Slice k holds hit k; play them backwards: 7, 6 ... 0
    auto& p = engine.getPattern();
    p.clear();

    for (int k = 0; k < 8; ++k)
        p.setStep (0, k * 4, makeStep (60, 0x7f, { Fx::controlChange, (uint8_t) SlicerSamplerPlugin::sliceSelectCC, (uint8_t) (7 - k) }));

    const auto out = dir.getChildFile ("slicetest_render.wav");
    std::cout << "render: " << (engine.renderToFile (out, 4.0) ? "ok " : "FAILED ") << out.getFullPathName() << std::endl;

    MainComponent mc (engine);
    mc.showSliceScreen (true);
    auto& wave = mc.getSliceEditor().getWaveform();
    writePng (mc, dir.getChildFile ("slicetest_ui.png"));
    wave.zoom (1.0 / 8.0, wave.getWidth() / 3);
    writePng (mc, dir.getChildFile ("slicetest_zoom.png"));
    wave.zoom (1.0 / 512.0, juce::roundToInt (wave.getWidth() * 0.553));
    writePng (mc, dir.getChildFile ("slicetest_zoom_max.png"));
}

//==============================================================================
/** Slice keys mode on track 1: types A W S K (C-3 C#3 D-3 C-4) and checks each row became
    C-3 with "C14 00/01/02/0C"; then at octave 1 types A and expects slice 00 (SK starts at C-3). Also writes a UI snapshot with the SK button lit. */
inline bool runSliceKeysTest (TrackerEngine& engine, const juce::File& png)
{
    engine.getPattern().clear();
    engine.setSliceKeys (0, true);

    MainComponent mc (engine);
    PatternEditor pe (engine);
    pe.setSize (1200, 600);
    pe.setEditMode (true);

    const char keys[] = { 'a', 'w', 's', 'k' };
    const int expected[] = { 0x00, 0x01, 0x02, 0x0c };
    bool ok = true;

    for (int i = 0; i < 4; ++i)
    {
        pe.keyPressed (juce::KeyPress (keys[i], 0, keys[i]));
        pe.keyStateChanged (false);
    }

    for (int i = 0; i < 4; ++i)
    {
        const auto s = engine.getPattern().getStep (0, i);
        const auto* f = s.findFx (Fx::controlChange);
        const bool rowOk = s.note == TrackerEngine::rootNote && f != nullptr
                            && f->index == SlicerSamplerPlugin::sliceSelectCC && f->value == expected[i];
        std::cout << "row " << i << ": " << NoteNames::toString (s) << "  "
                  << (f != nullptr ? "C" + hex2 (f->index) + " " + hex2 (f->value) : juce::String ("(no fx)"))
                  << (rowOk ? "  ok" : "  FAILED") << std::endl;
        ok = ok && rowOk;
    }

    engine.setSliceKeys (0, false);
    pe.keyPressed (juce::KeyPress ('a', 0, 'a'));   // normal mode again: plain C-3, no FX added
    pe.keyStateChanged (false);
    const auto normal = engine.getPattern().getStep (0, 4);
    const bool normalOk = normal.note == 60 && normal.findFx (Fx::controlChange) == nullptr;
    std::cout << "row 4 (SK off): " << NoteNames::toString (normal) << (normalOk ? "  ok" : "  FAILED") << std::endl;

    engine.setSliceKeys (0, true);

    // Custom slice CC: typed slice uses it
    engine.setSliceCC (0, 0x30);
    pe.keyStateChanged (false);
    pe.keyPressed (juce::KeyPress ('s', 0, 's'));   // D-3 = slice 02
    pe.keyStateChanged (false);
    const auto custom = engine.getPattern().getStep (0, 5);
    const auto* cf = custom.findFx (Fx::controlChange);
    const bool customOk = custom.note == TrackerEngine::rootNote && cf != nullptr && cf->index == 0x30 && cf->value == 0x02;
    std::cout << "row 5 (slice CC 30): " << NoteNames::toString (custom) << "  "
              << (cf != nullptr ? "C" + hex2 (cf->index) + " " + hex2 (cf->value) : juce::String ("(no fx)"))
              << (customOk ? "  ok" : "  FAILED") << std::endl;
    engine.setSliceCC (0, SlicerSamplerPlugin::sliceSelectCC);

    // Low octave: SK still starts at C-3, so A = slice 00
    pe.setOctave (1);
    pe.keyPressed (juce::KeyPress ('a', 0, 'a'));
    pe.keyStateChanged (false);
    const auto low = engine.getPattern().getStep (0, 6);
    const auto* lf = low.findFx (Fx::controlChange);
    const bool lowOk = low.note == TrackerEngine::rootNote && lf != nullptr && lf->value == 0x00;
    std::cout << "row 6 (octave 1, A): " << NoteNames::toString (low) << "  "
              << (lf != nullptr ? "C" + hex2 (lf->index) + " " + hex2 (lf->value) : juce::String ("(no fx)"))
              << (lowOk ? "  ok" : "  FAILED") << std::endl;
    pe.setOctave (3);

    writePng (mc, png);
    ok = ok && normalOk && customOk && lowOk;
    std::cout << "slicekeys " << (ok ? "PASSED" : "FAILED") << std::endl;
    return ok;
}

//==============================================================================
/** Scans one plugin file, puts a separate instance of its instrument on tracks 1-3 (the demo
    pattern's tracks) and renders offline. Passes if the render isn't silent. */
inline bool runPluginTest (TrackerEngine& engine, const juce::File& pluginFile, const juce::File& outWav)
{
    auto& pm = engine.getEngine().getPluginManager();
    juce::OwnedArray<juce::PluginDescription> found;

    for (auto* format : pm.pluginFormatManager.getFormats())
        if (format->fileMightContainThisPluginType (pluginFile.getFullPathName()))
            format->findAllTypesForFile (found, pluginFile.getFullPathName());

    const juce::PluginDescription* instrument = nullptr;

    for (auto* d : found)
    {
        pm.knownPluginList.addType (*d);
        std::cout << "found: " << d->name << " (" << d->pluginFormatName << (d->isInstrument ? ", instrument)" : ", effect)") << std::endl;

        if (instrument == nullptr && d->isInstrument)
            instrument = d;
    }

    if (instrument == nullptr)
    {
        std::cout << "plugintest FAILED: no instrument found in " << pluginFile.getFullPathName() << std::endl;
        return false;
    }

    std::cout << "plugin: " << instrument->name << " (" << instrument->pluginFormatName << ", "
              << instrument->manufacturerName << ")" << std::endl;

    fillDemoPattern (engine.getPattern());

    for (int t = 0; t < 3; ++t)
    {
        const auto error = engine.loadInstrument (t, *instrument);
        std::cout << "track " << (t + 1) << ": " << (error.isEmpty() ? engine.describeChannel (t) : "FAILED " + error) << std::endl;

        if (error.isNotEmpty())
            return false;
    }

    const bool rendered = engine.renderToFile (outWav, 4.0);   // (waits for Cmajor patches to build)

    if (auto* p = engine.getInstrument (0))
        if (auto compileError = te::getCmajorPatchCompileError (*p); compileError.isNotEmpty())
        {
            std::cout << "plugintest FAILED: Cmajor patch didn't compile: " << compileError << std::endl;
            return false;
        }

    if (! rendered)
    {
        std::cout << "plugintest FAILED: render" << std::endl;
        return false;
    }

    float peak = 0.0f;
    juce::WavAudioFormat wav;

    if (auto reader = std::unique_ptr<juce::AudioFormatReader> (wav.createReaderFor (outWav.createInputStream().release(), true)))
    {
        juce::AudioBuffer<float> b ((int) reader->numChannels, (int) reader->lengthInSamples);
        reader->read (&b, 0, b.getNumSamples(), 0, true, true);
        peak = b.getMagnitude (0, b.getNumSamples());
    }

    const bool ok = peak > 0.001f;
    std::cout << "render: " << outWav.getFullPathName() << "  peak " << juce::String (peak, 4)
              << (ok ? "  ok" : "  FAILED (silent)") << std::endl;
    return ok;
}

//==============================================================================
inline juce::AudioBuffer<float> readWav (const juce::File& f)
{
    juce::AudioBuffer<float> b;
    juce::WavAudioFormat wav;

    if (auto reader = std::unique_ptr<juce::AudioFormatReader> (wav.createReaderFor (f.createInputStream().release(), true)))
    {
        b.setSize ((int) reader->numChannels, (int) reader->lengthInSamples);
        reader->read (&b, 0, b.getNumSamples(), 0, true, true);
    }

    return b;
}

/** Scans a plugin file and returns its first instrument (or effect), added to the known list. */
inline std::optional<juce::PluginDescription> scanFirstPlugin (TrackerEngine& engine, const juce::File& file, bool instrument)
{
    auto& pm = engine.getEngine().getPluginManager();
    juce::OwnedArray<juce::PluginDescription> found;

    for (auto* format : pm.pluginFormatManager.getFormats())
        if (format->fileMightContainThisPluginType (file.getFullPathName()))
            format->findAllTypesForFile (found, file.getFullPathName());

    for (auto* d : found)
    {
        pm.knownPluginList.addType (*d);

        if (d->isInstrument == instrument)
            return *d;
    }

    return std::nullopt;
}

/** Instrument on tracks 1-3 followed by the effect in FX slot 1. Checks the chain order
    (instrument before the FX, FX in slot order, also after replacing the instrument) and
    that the effect changes the render compared with the same render with the FX bypassed. */
inline bool runFxTest (TrackerEngine& engine, const juce::File& instrumentFile, const juce::File& fxFile, const juce::File& outWav)
{
    const auto instrument = scanFirstPlugin (engine, instrumentFile, true);
    const auto fx = scanFirstPlugin (engine, fxFile, false);

    if (! instrument || ! fx)
    {
        std::cout << "fxtest FAILED: " << (! instrument ? "no instrument" : "no effect") << " found" << std::endl;
        return false;
    }

    std::cout << "instrument: " << instrument->name << "   fx: " << fx->name << " (" << fx->pluginFormatName << ")" << std::endl;
    fillDemoPattern (engine.getPattern());

    // --- order: FX loaded into slots 3 then 1, then the instrument replaced, must read Instr < FX1 < FX3
    bool orderOk = true;

    auto check = [&] (const char* what, std::initializer_list<te::Plugin*> expected)
    {
        auto* list = engine.getEffect (0, 0)->getOwnerList();
        int last = -1;
        bool ok = true;

        for (auto* p : expected)
        {
            const int index = list->indexOf (p);
            ok = ok && index > last;
            last = index;
        }

        std::cout << "order " << what << ": " << (ok ? "ok" : "FAILED") << std::endl;
        orderOk = orderOk && ok;
    };

    for (const auto& error : { engine.loadInstrument (0, *instrument), engine.loadEffect (0, 2, *fx), engine.loadEffect (0, 0, *fx) })
        if (error.isNotEmpty())
        {
            std::cout << "fxtest FAILED: " << error << std::endl;
            return false;
        }

    check ("after loading FX 3 then FX 1", { engine.getInstrument (0), engine.getEffect (0, 0), engine.getEffect (0, 2) });
    engine.loadInstrument (0, *instrument);
    check ("after replacing the instrument", { engine.getInstrument (0), engine.getEffect (0, 0), engine.getEffect (0, 2) });
    engine.removeEffect (0, 2);
    orderOk = orderOk && engine.getNumEffects (0) == 1;

    for (int t = 1; t < 3; ++t)
        for (const auto& error : { engine.loadInstrument (t, *instrument), engine.loadEffect (t, 0, *fx) })
            if (error.isNotEmpty())
            {
                std::cout << "fxtest FAILED: " << error << std::endl;
                return false;
            }

    // --- sound: dry (FX bypassed) vs wet
    const auto dryWav = outWav.getSiblingFile (outWav.getFileNameWithoutExtension() + "_dry.wav");

    for (int t = 0; t < 3; ++t)
        engine.setEffectBypassed (t, 0, true);

    const bool dryRendered = engine.renderToFile (dryWav, 4.0);

    for (int t = 0; t < 3; ++t)
        engine.setEffectBypassed (t, 0, false);

    if (! dryRendered || ! engine.renderToFile (outWav, 4.0))
    {
        std::cout << "fxtest FAILED: render" << std::endl;
        return false;
    }

    const auto dry = readWav (dryWav), wet = readWav (outWav);
    const int n = std::min (dry.getNumSamples(), wet.getNumSamples());
    const int numCh = std::min (dry.getNumChannels(), wet.getNumChannels());
    double diff = 0.0, energy = 0.0;

    for (int c = 0; c < numCh; ++c)
        for (int i = 0; i < n; ++i)
        {
            const double d = wet.getSample (c, i) - dry.getSample (c, i);
            diff += d * d;
            energy += (double) wet.getSample (c, i) * wet.getSample (c, i);
        }

    const auto rms = [n, numCh] (double sum) { return std::sqrt (sum / std::max (1, n * numCh)); };
    const bool soundOk = rms (energy) > 0.0005 && rms (diff) > 0.0005;

    std::cout << "render: " << outWav.getFullPathName() << "  wet rms " << juce::String (rms (energy), 5)
              << "  wet-dry rms " << juce::String (rms (diff), 5) << (soundOk ? "  ok" : "  FAILED (FX made no difference / silent)")
              << std::endl;

    // UI: tracks 1-3 have plugins, so their headers show the "UI" (reopen plugin windows) button
    {
        MainComponent mc (engine);
        const auto png = outWav.getSiblingFile (outWav.getFileNameWithoutExtension() + "_ui.png");
        writePng (mc, png);
        std::cout << "ui: " << png.getFullPathName() << std::endl;
    }

    const bool ok = orderOk && soundOk;
    std::cout << "fxtest " << (ok ? "PASSED" : "FAILED") << std::endl;
    return ok;
}

//==============================================================================
/** Project save / load round trip. Builds a project that touches everything (patterns in several
    banks, fx and note-offs, a non-default length, a stereo sample with slices shared by two tracks,
    channel settings, BPM, the selected pattern, editor settings, and optionally an instrument and
    insert FX with changed parameters / bypass), renders it, saves it, resets the engine, loads the file and
    checks that the state, the audio and the render all come back. */
inline bool runProjectTest (TrackerEngine& engine, const juce::File& projectFile,
                            const juce::File& instrumentFile, const juce::File& fxFile)
{
    bool ok = true;

    auto check = [&ok] (bool cond, const juce::String& what)
    {
        std::cout << (cond ? "  ok      " : "  FAILED  ") << what << std::endl;
        ok = ok && cond;
    };

    MainComponent mc (engine);

    // --- patterns
    fillDemoPattern (engine.getPattern (0));
    fillDemoPattern (engine.getPattern (17));                       // B02
    engine.getPattern (17).setLength (64);
    engine.getPattern (17).setStep (7, 63, makeStep (Step::noteOff, 0));
    engine.getPattern (17).setStep (6, 40, makeStep (Step::empty, 0, {}, { Fx::controlChange, 0x07, 0x22 }));
    engine.getPattern (127).setLength (5);                          // H16: empty but not the default length

    // --- a stereo 48 kHz sample (via a 24-bit WAV, like a real file) on track 2, shared with track 5
    {
        const double sr = 48000.0;
        juce::AudioBuffer<float> b (2, (int) (sr * 0.5));

        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double t = i / sr, env = std::exp (-t * 6.0);
            b.setSample (0, i, (float) (0.6 * env * std::sin (juce::MathConstants<double>::twoPi * 110.0 * t)));
            b.setSample (1, i, (float) (0.5 * env * std::sin (juce::MathConstants<double>::twoPi * 165.0 * t)));
        }

        const auto wav = projectFile.getSiblingFile (projectFile.getFileNameWithoutExtension() + "_sample.wav");
        writeWav (b, sr, wav);
        check (engine.loadSample (1, wav).isEmpty(), "load test sample");
        engine.setSlices (1, { 0, 4800, 9600, 20000 });
        engine.setSample (4, engine.getSampleBuffer (1), engine.getSampleRate (1), engine.getSampleName (1));
        engine.setSlices (4, { 0, 12000 });
    }

    // --- channel settings
    engine.setCrushBits (0, 12);
    engine.setSliceKeys (1, true);
    engine.setSliceCC (1, 21);
    engine.setRollCC (2, 31);
    engine.setMuted (2, true);
    engine.setMode (3, TrackerEngine::Mode::midiOut);
    engine.setMidiChannel (3, 10);
    engine.setBpm (123.0);
    engine.selectPattern (17);
    mc.getPatternEditor().setOctave (5);

    // --- plugins (optional): instrument on track 6, FX in its slot 2 (bypassed), first parameter moved
    // (how to find the plugin again after the reload, the value it should come back with)
    std::vector<std::pair<std::function<te::ExternalPlugin*()>, float>> movedParams;

    // The first real parameter (a VST3 bypass parameter follows the FX bypass, not the saved state)
    auto firstParam = [] (te::ExternalPlugin* p) -> juce::AudioProcessorParameter*
    {
        if (auto* instance = p != nullptr ? p->getAudioPluginInstance() : nullptr)
            for (auto* param : instance->getParameters())
                if (param != instance->getBypassParameter() && ! param->getName (64).containsIgnoreCase ("bypass"))
                    return param;

        return nullptr;
    };

    auto moveFirstParam = [&movedParams, firstParam] (std::function<te::ExternalPlugin*()> find, float value)
    {
        if (auto* param = firstParam (find()))
        {
            param->setValueNotifyingHost (value);
            movedParams.push_back ({ find, param->getValue() });
        }
    };

    const bool withInstrument = instrumentFile.existsAsFile() || instrumentFile.isDirectory();
    const bool withFx = fxFile.existsAsFile() || fxFile.isDirectory();

    if (withInstrument)
    {
        const auto desc = scanFirstPlugin (engine, instrumentFile, true);
        check (desc && engine.loadInstrument (5, *desc).isEmpty(), "load instrument on track 6");
        moveFirstParam ([&engine] { return engine.getInstrument (5); }, 0.37f);

        if (auto* param = firstParam (engine.getInstrument (5)))   // a CC mapping (checked via the state compare)
            check (engine.addCcMapping (*engine.getInstrument (5), param->getParameterIndex(), 0x4b).isEmpty(), "map CC 4B on the instrument");
    }

    if (withFx)
    {
        // Slot 2 active with a moved parameter, slot 3 bypassed. (A VST3 parameter moved while the
        // plugin is bypassed only reaches its processor - and so its saved state - once it processes audio.)
        const auto desc = scanFirstPlugin (engine, fxFile, false);
        check (desc && engine.loadEffect (5, 1, *desc).isEmpty() && engine.loadEffect (5, 2, *desc).isEmpty(),
               "load FX into track 6 slots 2 and 3");
        moveFirstParam ([&engine] { return engine.getEffect (5, 1); }, 0.61f);
        engine.setEffectBypassed (5, 2, true);
    }

    // Plugin state blobs aren't always byte-identical after a reload; they're checked through the parameters
    auto comparable = [] (juce::ValueTree t)
    {
        std::function<void (juce::ValueTree&)> strip = [&strip] (juce::ValueTree& node)
        {
            node.removeProperty ("state", nullptr);
            node.removeProperty ("hash", nullptr);   // audio is compared with a tolerance below

            for (auto child : node)
                strip (child);
        };

        strip (t);
        return t.toXmlString();
    };

    const auto before = comparable (ProjectFile::createState (engine, false));
    const auto originalAudio = engine.getSampleBuffer (1);
    const auto renderBefore = projectFile.getSiblingFile (projectFile.getFileNameWithoutExtension() + "_before.wav");
    const auto renderAfter  = projectFile.getSiblingFile (projectFile.getFileNameWithoutExtension() + "_after.wav");
    check (engine.renderToFile (renderBefore, 4.0), "render before saving");

    // --- save
    const auto saveError = mc.writeProjectFile (projectFile);
    check (saveError.isEmpty(), "save " + projectFile.getFullPathName() + "  (" + juce::File::descriptionOfSizeInBytes (projectFile.getSize()) + ")"
                                  + (saveError.isNotEmpty() ? "  " + saveError : juce::String()));
    check (! mc.hasUnsavedChanges(), "nothing unsaved right after saving");

    {
        juce::ValueTree saved;
        check (ProjectFile::readFile (projectFile, saved).isEmpty(), "file parses as a project");
        check (saved.getChildWithName ("Samples").getNumChildren() == 2, "sample pool: pluck + test sample stored once each ("
                                                                           + juce::String (saved.getChildWithName ("Samples").getNumChildren()) + ")");
        check (saved.getChildWithName ("Patterns").getNumChildren() == 3, "3 patterns stored (A01, B02, H16)");
    }

    // --- forget everything, then load
    engine.resetToDefaults();
    mc.getPatternEditor().setOctave (3);
    check (engine.getPattern (0).isEmpty() && engine.getBpm() == 136.0 && engine.getInstrument (5) == nullptr, "reset to defaults");
    check (mc.hasUnsavedChanges(), "reset counts as a change");

    const auto result = mc.loadProjectFile (projectFile);
    check (result.error.isEmpty(), "load" + (result.error.isNotEmpty() ? ": " + result.error : juce::String()));

    for (const auto& w : result.warnings)
        std::cout << "  warning " << w << std::endl;

    const auto after = comparable (ProjectFile::createState (engine, false));
    check (before == after, "state identical after the round trip");

    if (before != after)
    {
        projectFile.getSiblingFile ("projecttest_before.xml").replaceWithText (before);
        projectFile.getSiblingFile ("projecttest_after.xml").replaceWithText (after);
        std::cout << "          (diff projecttest_before.xml projecttest_after.xml)" << std::endl;
    }

    check (! mc.hasUnsavedChanges(), "nothing unsaved right after loading");
    check (mc.getPatternEditor().getOctave() == 5, "editor settings restored (octave)");
    check (engine.getSampleBuffer (1) != nullptr && engine.getSampleBuffer (1) == engine.getSampleBuffer (4), "tracks 2 and 5 share one sample buffer");

    if (auto loaded = engine.getSampleBuffer (1); loaded != nullptr && originalAudio != nullptr
         && loaded->getNumChannels() == originalAudio->getNumChannels() && loaded->getNumSamples() == originalAudio->getNumSamples())
    {
        float maxDiff = 0.0f;

        for (int c = 0; c < loaded->getNumChannels(); ++c)
            for (int i = 0; i < loaded->getNumSamples(); ++i)
                maxDiff = std::max (maxDiff, std::abs (loaded->getSample (c, i) - originalAudio->getSample (c, i)));

        check (maxDiff < 1.0e-6f, "sample audio matches (max diff " + juce::String (maxDiff, 9) + ")");
    }
    else
    {
        check (false, "sample audio size matches");
    }

    for (const auto& [find, savedValue] : movedParams)
    {
        auto* p = find();
        auto* param = firstParam (p);
        const float value = param != nullptr ? param->getValue() : -1.0f;
        check (std::abs (value - savedValue) < 1.0e-3f,
               (p != nullptr ? p->getName() : juce::String ("plugin")) + " parameter \"" + (param != nullptr ? param->getName (64) : juce::String())
                 + "\" restored (" + juce::String (value, 3)
                 + ", saved " + juce::String (savedValue, 3) + ")");
    }

    // --- the render must come out the same
    check (engine.renderToFile (renderAfter, 4.0), "render after loading");

    auto relativeDiff = [] (const juce::File& fa, const juce::File& fb)
    {
        const auto a = readWav (fa), b = readWav (fb);
        double diff = 0.0, energy = 0.0;

        for (int c = 0; c < std::min (a.getNumChannels(), b.getNumChannels()); ++c)
            for (int i = 0; i < std::min (a.getNumSamples(), b.getNumSamples()); ++i)
            {
                diff += std::pow (a.getSample (c, i) - b.getSample (c, i), 2.0);
                energy += std::pow (a.getSample (c, i), 2.0);
            }

        return energy > 0.0 ? diff / energy : 1.0;
    };

    // Two renders of the same, unchanged project as a reference: the engine may not be bit-exact itself
    const auto renderAgain = projectFile.getSiblingFile (projectFile.getFileNameWithoutExtension() + "_after2.wav");
    engine.renderToFile (renderAgain, 4.0);
    const auto baseline = relativeDiff (renderAfter, renderAgain);
    const auto roundTrip = relativeDiff (renderBefore, renderAfter);

    check (roundTrip <= baseline * 2.0 + 1.0e-6, "render identical (diff/energy " + juce::String (roundTrip, 9)
                                                   + ", same project rendered twice " + juce::String (baseline, 9) + ")");

    std::cout << "projecttest " << (ok ? "PASSED" : "FAILED") << std::endl;
    return ok;
}

//==============================================================================
/** MIDI CC -> plugin parameter mappings: reserved CCs refused, pattern "C xx vv" and MIDI IN
    controllers set the mapped parameters (only on their own track), project round trip,
    mappings dropped with their plugin, and a snapshot of the plugin window's learn strip. */
inline bool runCcMapTest (TrackerEngine& engine, const juce::File& instrumentFile, const juce::File& png)
{
    bool ok = true;

    auto check = [&ok] (bool cond, const juce::String& what)
    {
        std::cout << (cond ? "  ok      " : "  FAILED  ") << what << std::endl;
        ok = ok && cond;
    };

    const auto desc = scanFirstPlugin (engine, instrumentFile, true);

    if (! desc || engine.loadInstrument (0, *desc).isNotEmpty())
    {
        std::cout << "cctest FAILED: couldn't load an instrument from " << instrumentFile.getFullPathName() << std::endl;
        return false;
    }

    MainComponent mc (engine);   // (the engine-side path is what's tested; this sets up the look-and-feel)
    auto* plugin = engine.getInstrument (0);
    auto* instance = plugin->getAudioPluginInstance();
    std::vector<int> mappable;

    for (auto* param : instance->getParameters())
        if (TrackerEngine::isMappableParameter (*instance, *param) && ! param->getName (64).containsIgnoreCase ("bypass"))
            mappable.push_back (param->getParameterIndex());

    if (mappable.size() < 2)
    {
        std::cout << "cctest FAILED: " << plugin->getName() << " needs 2+ parameters" << std::endl;
        return false;
    }

    auto* paramA = instance->getParameters()[mappable[0]];
    auto* paramB = instance->getParameters()[mappable[1]];
    std::cout << "plugin: " << plugin->getName() << "   A = \"" << paramA->getName (64) << "\"   B = \"" << paramB->getName (64) << "\"" << std::endl;

    // --- reserved CCs
    check (engine.addCcMapping (*plugin, mappable[0], engine.getRollCC (0)).isNotEmpty(), "roll CC refused");
    check (engine.addCcMapping (*plugin, mappable[0], 121).isNotEmpty(), "CC 121 (channel mode) refused");

    // --- map A -> CC 50, B -> CC 51 (then A remapped from 52 to 50: one mapping per parameter)
    check (engine.addCcMapping (*plugin, mappable[0], 0x52).isEmpty()
             && engine.addCcMapping (*plugin, mappable[0], 0x50).isEmpty()
             && engine.addCcMapping (*plugin, mappable[1], 0x51).isEmpty(), "map A -> CC 50, B -> CC 51");

    const auto mappings = engine.getCcMappings (*plugin);
    check (mappings.size() == 2 && mappings[0].cc == 0x50 && mappings[0].paramIndex == mappable[0]
             && mappings[1].cc == 0x51, "getCcMappings: 2, sorted, A remapped (" + juce::String ((int) mappings.size()) + ")");

    // --- pattern: track 1 sets A to 7F then 20; track 2 sends C 50 00 later (another track: no effect)
    auto& pattern = engine.getPattern();
    pattern.clear();
    pattern.setStep (0, 0, makeStep (60, 0x7f, { Fx::controlChange, 0x50, 0x7f }));
    pattern.setStep (0, 4, makeStep (Step::empty, 0, { Fx::controlChange, 0x50, 0x20 }));
    pattern.setStep (1, 8, makeStep (Step::empty, 0, { Fx::controlChange, 0x50, 0x00 }));
    paramA->setValue (0.5f);
    paramB->setValue (0.5f);

    const auto wav = png.getSiblingFile (png.getFileNameWithoutExtension() + ".wav");
    check (engine.renderToFile (wav, 1.0), "render");
    check (std::abs (paramA->getValue() - 0x20 / 127.0f) < 0.01f, "pattern C50 20 set A (" + juce::String (paramA->getValue(), 3)
                                                                      + ", expected " + juce::String (0x20 / 127.0f, 3) + ")");
    check (std::abs (paramB->getValue() - 0.5f) < 0.01f, "B untouched by the pattern");

    // --- MIDI IN: CC 51 = 7F reaches B on the next block; an unmapped CC does nothing
    engine.handleLiveCC (0x51, 0x7f);
    engine.handleLiveCC (0x33, 0x7f);
    pattern.clear();
    check (engine.renderToFile (wav, 0.2), "render (empty pattern)");
    check (std::abs (paramB->getValue() - 1.0f) < 0.01f, "MIDI IN CC 51 7F set B (" + juce::String (paramB->getValue(), 3) + ")");

    // --- project round trip
    const auto state = ProjectFile::createState (engine, true);
    const auto savedMap = state.getChildWithName ("Channels").getChild (0).getChildWithName ("Instrument").getChildWithName ("CCMap");
    check (savedMap.getNumChildren() == 2, "project stores 2 mappings");

    const auto result = ProjectFile::restoreState (engine, state);
    plugin = engine.getInstrument (0);

    for (const auto& w : result.warnings)
        std::cout << "  warning " << w << std::endl;

    const auto restored = plugin != nullptr ? engine.getCcMappings (*plugin) : std::vector<TrackerEngine::CcMapping>();
    check (restored.size() == 2 && restored[0].cc == 0x50 && restored[0].paramIndex == mappable[0]
             && restored[1].cc == 0x51 && restored[1].paramIndex == mappable[1], "mappings restored after load");

    // --- the restored mapping works (the restored plugin is a new instance)
    if (plugin != nullptr)
    {
        auto* restoredA = plugin->getAudioPluginInstance()->getParameters()[mappable[0]];
        engine.handleLiveCC (0x50, 0x00);
        engine.renderToFile (wav, 0.2);
        check (restoredA->getValue() < 0.01f, "restored mapping: MIDI IN CC 50 00 set A (" + juce::String (restoredA->getValue(), 3) + ")");

        // --- plugin window: learn strip on top of the editor
        engine.showInstrumentEditor (0);

        if (auto* w = plugin->windowState->pluginWindow.get())
        {
            writePng (*w, png);
            check (w->getHeight() > 28, "plugin window " + juce::String (w->getWidth()) + "x" + juce::String (w->getHeight()) + ": " + png.getFullPathName());
            plugin->windowState->closeWindowExplicitly();
        }
        else
        {
            check (false, "plugin window opened");
        }
    }

    // --- mappings go with their plugin
    engine.loadInstrument (0, *desc);
    check (engine.getCcMappings (*engine.getInstrument (0)).empty(), "a replaced instrument has no mappings");

    std::cout << "cctest " << (ok ? "PASSED" : "FAILED") << std::endl;
    return ok;
}

//==============================================================================
/** Routes track 2 to the macOS IAC bus (a loopback), plays live and logs what comes back in. */
class MidiOutTest  : private juce::MidiInputCallback,
                     private juce::Timer
{
public:
    MidiOutTest (TrackerEngine& e, juce::File out, std::function<void()> done)
        : engine (e), outFile (std::move (out)), onDone (std::move (done))
    {
        startTimer (1500);   // let Tracktion finish opening its devices
    }

private:
    static constexpr const char* portPrefix = "IAC";
    juce::String portName;

    TrackerEngine& engine;
    juce::File outFile;
    std::function<void()> onDone;
    std::unique_ptr<juce::MidiInput> input;
    int stage = 0, attempts = 0;
    double playStartMs = 0;

    juce::CriticalSection lock;
    juce::StringArray log;
    juce::Array<double> noteOnTimes;

    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m) override
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        const juce::ScopedLock sl (lock);
        log.add (juce::String (now - playStartMs, 1) + " ms  " + m.getDescription());

        if (m.isNoteOn())
            noteOnTimes.add (now);
    }

    void timerCallback() override
    {
        stopTimer();

        if (stage == 0)
        {
            juce::String id;

            for (auto& port : engine.getMidiOutputPorts())
                if (port.name.startsWith (portPrefix))
                {
                    id = port.id;
                    portName = port.name;
                    break;
                }

            // Listen on the input side of the same loopback bus
            for (auto& d : juce::MidiInput::getAvailableDevices())
                if (d.name == portName && portName.isNotEmpty())
                    input = juce::MidiInput::openDevice (d.identifier, this);

            if (input != nullptr)
                input->start();
            else
                id = {};

            // Tracktion scans MIDI devices asynchronously at startup: keep polling for a while
            if (id.isEmpty() && ++attempts < 20)
            {
                startTimer (500);
                return;
            }

            if (id.isEmpty())
            {
                juce::StringArray names, juceNames;

                for (auto& port : engine.getMidiOutputPorts())
                    names.add (port.name);

                for (auto& d : juce::MidiOutput::getAvailableDevices())
                    juceNames.add (d.name);

                finish ("FAILED: no IAC loopback port available\ntracktion ports: " + names.joinIntoString (", ")
                        + "\njuce outputs: " + juceNames.joinIntoString (", "));
                return;
            }

            auto& p = engine.getPattern();
            p.clear();

            for (int r = 0; r < 32; r += 4)
                p.setStep (1, r, makeStep (60 + r / 4, 0x40 + r, { Fx::controlChange, 0x4a, (uint8_t) (r * 4) }));

            p.setStep (1, 30, makeStep (Step::noteOff, 0));

            engine.setMode (1, TrackerEngine::Mode::midiOut);
            engine.setMidiChannel (1, 2);
            engine.setMidiOutputPort (id);
            stage = 1;
            startTimer (1500);
        }
        else if (stage == 1)
        {
            playStartMs = juce::Time::getMillisecondCounterHiRes();
            engine.play (0);
            stage = 2;
            startTimer (4200);   // 4 s = a bit over one 32-row loop at 136 BPM (3.53 s)
        }
        else if (stage == 2)
        {
            engine.stop();
            stage = 3;
            startTimer (500);
        }
        else
        {
            const juce::ScopedLock sl (lock);
            juce::String summary;
            summary << "messages received: " << log.size() << "\n";

            if (noteOnTimes.size() > 1)
            {
                double minGap = 1.0e9, maxGap = 0;

                for (int i = 1; i < noteOnTimes.size(); ++i)
                {
                    const double gap = noteOnTimes[i] - noteOnTimes[i - 1];
                    minGap = std::min (minGap, gap);
                    maxGap = std::max (maxGap, gap);
                }

                summary << "note-on gaps: min " << juce::String (minGap, 1) << " ms, max " << juce::String (maxGap, 1)
                        << " ms (expected 480.0)\n";
            }

            finish (summary + log.joinIntoString ("\n"));
        }
    }

    void finish (const juce::String& text)
    {
        outFile.replaceWithText (text);
        std::cout << text.upToFirstOccurrenceOf ("\n", false, false) << std::endl;

        if (input != nullptr)
            input->stop();

        if (onDone)
            juce::MessageManager::callAsync (onDone);
    }
};

//==============================================================================
/** MIDI IN note entry through the IAC loopback: sends notes into the bus and checks that the
    UI's MIDI input wrote them at the cursor (track 1: C-3 64 / E-3 32 / G-3 7F on rows 0-2),
    then a slice keys track (track 2, row 3 - the cursor keeps its row: D-3 -> C-3 + C14 02) and that note on vel 0 counts as off. */
class MidiInTest  : private juce::Timer
{
public:
    MidiInTest (TrackerEngine& e, juce::File out, std::function<void()> done)
        : engine (e), outFile (std::move (out)), onDone (std::move (done))
    {
        startTimer (500);
    }

private:
    TrackerEngine& engine;
    juce::File outFile;
    std::function<void()> onDone;
    std::unique_ptr<MainComponent> ui;
    std::unique_ptr<juce::MidiOutput> output;
    int stage = 0, attempts = 0;

    void send (const juce::MidiMessage& m)      { output->sendMessageNow (m); }

    void timerCallback() override
    {
        stopTimer();

        if (stage == 0)
        {
            juce::String inID, outID;

            for (auto& d : juce::MidiInput::getAvailableDevices())
                if (d.name.startsWith ("IAC"))
                {
                    inID = d.identifier;

                    for (auto& o : juce::MidiOutput::getAvailableDevices())
                        if (o.name == d.name)
                            outID = o.identifier;

                    break;
                }

            if (outID.isEmpty())
            {
                if (++attempts < 10)
                    return startTimer (500);

                return finish ("FAILED: no IAC loopback bus (enable it in Audio MIDI Setup)");
            }

            for (int t : { 0, 1 })
                for (int r = 0; r < 8; ++r)
                    engine.getPattern().setStep (t, r, {});

            engine.setSliceKeys (1, true);
            ui = std::make_unique<MainComponent> (engine);
            ui->setSize (1400, 760);
            ui->getMidiInput().setSelection (inID, false);   // don't touch the user's saved choice
            ui->getPatternEditor().setEditMode (true);

            output = juce::MidiOutput::openDevice (outID);

            // Note on, note off; vel-0 note on also releases
            send (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100));
            send (juce::MidiMessage::noteOff (1, 60));
            send (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 50));
            send (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 0));
            send (juce::MidiMessage::noteOn (3, 67, (juce::uint8) 127));   // any channel
            send (juce::MidiMessage::noteOff (3, 67));
            stage = 1;
            startTimer (500);
        }
        else if (stage == 1)
        {
            ui->getPatternEditor().setCursorTrack (1);
            send (juce::MidiMessage::noteOn (1, 62, (juce::uint8) 90));
            send (juce::MidiMessage::noteOff (1, 62));
            send (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 90));    // below C-3: ignored in SK mode
            send (juce::MidiMessage::noteOff (1, 48));
            stage = 2;
            startTimer (500);
        }
        else
        {
            auto& p = engine.getPattern();
            juce::String report;
            bool ok = true;

            auto check = [&] (int track, int row, int note, int vel)
            {
                const auto s = p.getStep (track, row);
                const bool rowOk = s.note == note && (vel < 0 || s.velocity == vel);
                report << "track " << (track + 1) << " row " << row << ": " << NoteNames::toString (s) << " " << hex2 (s.velocity)
                       << (rowOk ? "  ok" : "  FAILED") << "\n";
                ok = ok && rowOk;
                return s;
            };

            check (0, 0, 60, 100);
            check (0, 1, 64, 50);
            check (0, 2, 67, 127);
            check (0, 3, Step::empty, -1);

            const auto sk = check (1, 3, TrackerEngine::rootNote, 90);   // cursor kept row 3
            const auto* f = sk.findFx (Fx::controlChange);
            const bool fxOk = f != nullptr && f->index == SlicerSamplerPlugin::sliceSelectCC && f->value == 0x02;
            report << "track 2 row 3 fx: " << (f != nullptr ? "C" + hex2 (f->index) + " " + hex2 (f->value) : juce::String ("(none)"))
                   << (fxOk ? "  ok" : "  FAILED") << "\n";
            ok = ok && fxOk;
            check (1, 4, Step::empty, -1);

            engine.setSliceKeys (1, false);
            juce::JUCEApplicationBase::getInstance()->setApplicationReturnValue (ok ? 0 : 1);
            finish ("midiin " + juce::String (ok ? "PASSED" : "FAILED") + "\n" + report);
        }
    }

    void finish (const juce::String& text)
    {
        outFile.replaceWithText (text);
        std::cout << text << std::endl;
        ui = nullptr;
        output = nullptr;

        if (onDone)
            juce::MessageManager::callAsync (onDone);
    }
};

//==============================================================================
/** Pattern banks, live playback: A01 (8 rows) plays, A02 (4 rows) is queued on row 2 and must
    start exactly after row 7; then B05 is queued and cancelled (re-selecting A02), C16 is queued
    and must start after A02's row 3; a change queued just before Stop is dropped. Writes a log
    and a UI snapshot (taken while a change is queued). */
class PatternBankTest  : private juce::Timer
{
public:
    PatternBankTest (TrackerEngine& e, juce::File out, std::function<void()> done)
        : engine (e), outFile (std::move (out)), onDone (std::move (done))
    {
        for (int i : { 0, 1, 20, 47 })
            engine.getPattern (i).clear();

        engine.getPattern (0).setLength (8);    // A01
        engine.getPattern (1).setLength (4);    // A02
        engine.getPattern (20).setLength (4);   // B05
        engine.getPattern (47).setLength (4);   // C16

        for (int i : { 0, 1, 20, 47 })
            engine.getPattern (i).setStep (0, 0, makeStep (60 + i % 12, 0x7f));

        engine.selectPattern (0);
        engine.setBpm (300.0);   // 50 ms per row
        startTimer (1500);       // let Tracktion open its devices
    }

private:
    TrackerEngine& engine;
    juce::File outFile;
    std::function<void()> onDone;
    std::unique_ptr<MainComponent> ui;

    juce::StringArray log;
    bool ok = true;
    int stage = 0, lastPattern = -1, lastRow = -1, rowBeforeSwitch = -1;
    int switchFrom = -1, switchTo = -1;
    double deadline = 0;

    static juce::String name (int i)    { return PatternBank::getName (i); }

    void check (bool cond, const juce::String& what)
    {
        log.add ((cond ? "ok      " : "FAILED  ") + what);
        ok = ok && cond;
    }

    void timerCallback() override
    {
        const auto now = juce::Time::getMillisecondCounterHiRes();

        if (stage == 0)
        {
            check (engine.getCurrentPattern() == 0, "stopped: current is A01");
            engine.selectPattern (1);
            check (engine.getCurrentPattern() == 1 && engine.getQueuedPattern() < 0, "stopped: selecting A02 switches at once");
            engine.selectPattern (0);
            engine.play (0);
            stage = 1;
            deadline = now + 5000;
            startTimer (1);
            return;
        }

        // Track transitions of (pattern, row) of the playing sequencer
        const auto row = engine.getPlayingRow();
        const auto pat = engine.getCurrentPattern();

        if (row >= 0 && (row != lastRow || pat != lastPattern))
        {
            if (pat != lastPattern && lastPattern >= 0)
            {
                log.add ("switch " + name (lastPattern) + " row " + juce::String (lastRow) + " -> " + name (pat) + " row " + juce::String (row));
                switchFrom = lastPattern;
                switchTo = pat;
                rowBeforeSwitch = lastRow;
            }

            lastPattern = pat;
            lastRow = row;
        }

        if (now > deadline)
        {
            check (false, "timed out at stage " + juce::String (stage));
            finish();
            return;
        }

        switch (stage)
        {
            case 1:   // A01 playing: queue A02 on row 2
                if (pat == 0 && row == 2)
                {
                    engine.selectPattern (1);
                    check (engine.getQueuedPattern() == 1 && engine.getCurrentPattern() == 0, "playing: A02 queued, A01 still playing");
                    ui = std::make_unique<MainComponent> (engine);
                    writePng (*ui, outFile.withFileExtension ("png"));
                    ui = nullptr;
                    stage = 2;
                }
                break;

            case 2:
                if (switchTo >= 0)
                {
                    check (switchFrom == 0 && switchTo == 1 && rowBeforeSwitch == 7 && row == 0,
                           "A01 -> A02 after A01's last row (7)");
                    check (engine.getQueuedPattern() < 0, "queue empty after the switch");
                    switchTo = -1;
                    stage = 3;
                }
                break;

            case 3:   // A02 playing: queue B05, then cancel by re-selecting A02
                if (pat == 1 && row == 1)
                {
                    engine.selectPattern (20);
                    check (engine.getQueuedPattern() == 20, "B05 queued");
                    engine.selectPattern (1);
                    check (engine.getQueuedPattern() < 0, "re-selecting A02 cancels the queue");
                    stage = 4;
                }
                break;

            case 4:   // A02 must loop: wait for its row 0 again, then queue C16
                if (switchTo >= 0)
                {
                    check (false, "unexpected switch to " + name (switchTo));
                    switchTo = -1;
                }

                if (pat == 1 && row == 0)
                    stage = 5;
                break;

            case 5:
                if (pat == 1 && row == 1)
                {
                    engine.selectPattern (47);
                    stage = 6;
                }
                break;

            case 6:
                if (switchTo >= 0)
                {
                    check (switchFrom == 1 && switchTo == 47 && rowBeforeSwitch == 3 && row == 0,
                           "A02 -> C16 after A02's last row (3)");
                    switchTo = -1;
                    stage = 7;
                }
                break;

            case 7:   // queue A01 and stop before it starts: it's dropped
                if (pat == 47 && row == 1)
                {
                    engine.selectPattern (0);
                    engine.stop();
                    stage = 8;
                    startTimer (300);
                }
                break;

            default:
                check (engine.getPlayingRow() < 0 && engine.getCurrentPattern() == 47, "stop drops the queued change: C16 stays");
                finish();
                break;
        }
    }

    void finish()
    {
        stopTimer();
        engine.stop();
        log.add (juce::String ("banktest ") + (ok ? "PASSED" : "FAILED"));
        outFile.replaceWithText (log.joinIntoString ("\n"));
        std::cout << log.joinIntoString ("\n") << std::endl;

        if (onDone)
            juce::MessageManager::callAsync (onDone);
    }
};

} // namespace lt::selftest
