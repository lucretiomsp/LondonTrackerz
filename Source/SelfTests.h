#pragma once

#include "MainComponent.h"

/*  Headless self-tests, run from the command line:

      LondonTracker --render <out.wav>      offline render of the demo pattern (all sampler tracks)
      LondonTracker --snapshot <out.png>    UI image with the demo pattern
      LondonTracker --slicetest <dir>       auto-slice accuracy + CC20 slice playback + slice screen PNG
      LondonTracker --miditest <out.txt>    MIDI OUT end to end through a virtual CoreMIDI port (live playback)
      LondonTracker --slicekeystest <out.png>  slice keys mode: typed keys -> C-3 + C14 xx
      LondonTracker --plugintest <plugin.vst3> <out.wav>
                                            VST3/AU instrument on tracks 1-3, offline render, checks it isn't silent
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
/** Slice keys mode on track 1: types Z S X Q (C-3 C#3 D-3 C-4) and checks each row became
    C-3 with "C14 00/01/02/0C". Also writes a UI snapshot with the SK button lit. */
inline bool runSliceKeysTest (TrackerEngine& engine, const juce::File& png)
{
    engine.getPattern().clear();
    engine.setSliceKeys (0, true);

    MainComponent mc (engine);
    PatternEditor pe (engine);
    pe.setSize (1200, 600);
    pe.setEditMode (true);

    const char keys[] = { 'z', 's', 'x', 'q' };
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
    pe.keyPressed (juce::KeyPress ('z', 0, 'z'));   // normal mode again: plain C-3, no FX added
    const auto normal = engine.getPattern().getStep (0, 4);
    const bool normalOk = normal.note == 60 && normal.findFx (Fx::controlChange) == nullptr;
    std::cout << "row 4 (SK off): " << NoteNames::toString (normal) << (normalOk ? "  ok" : "  FAILED") << std::endl;

    engine.setSliceKeys (0, true);
    writePng (mc, png);
    std::cout << "slicekeys " << (ok && normalOk ? "PASSED" : "FAILED") << std::endl;
    return ok && normalOk;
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

    if (! engine.renderToFile (outWav, 4.0))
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
            startTimer (4200);   // 4 s = a bit over one 32-row loop at 125 BPM (3.84 s)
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

} // namespace lt::selftest
