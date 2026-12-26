#pragma once

#include "MainComponent.h"
#include "CmajorSupport.h"
#include "FillExpression.h"

/*  Headless self-tests, run from the command line:

      <app>         --render <out.wav>      offline render of the demo pattern (all sampler tracks)
      <app>         --snapshot <out.png>    UI image with the demo pattern
      <app>         --helpsnapshot <out.png>  the help window's content
      <app>         --slicetest <dir>       auto-slice accuracy + CC20 slice playback + slice screen PNG
      <app>         --miditest <out.txt>    MIDI OUT end to end through a virtual CoreMIDI port (live playback)
      <app>         --banktest <out.txt>    pattern banks: queued switches land at the pattern end (live playback) + <out.png>
      <app>         --rectest <out.txt>     REC: take opens on PLAY, closes 5 s after STOP (WAV checked), PLAY in the
                                            tail = new take, disarm closes at once (live playback, takes in <out>_takes/);
                                            multitrack take: files in sync, tracks add up to the master, silent ones dropped
      <app>         --slicekeystest <out.png>  slice keys mode: typed keys -> C-3 + C14 xx
      <app>         --midiintest <out.txt>  MIDI IN note entry through the IAC loopback
      <app>         --plugintest <plugin.vst3> <out.wav>
                                            VST3/AU instrument on tracks 1-3, offline render, checks it isn't silent
      <app>         --fxtest <instrument.vst3> <effect.vst3> <out.wav>
                                            instrument + insert FX: chain order, and wet render differs from dry (FX bypassed)
      <app>         --monotest <out.wav> [instrument]
                                            mono policy: a mono-output instrument (default: bundled TX81Z) renders centred
                                            (L == R, neither silent) and the mixer pan still places it
      <app>         --cmajortest <out.txt>  the bundled Cmajor engine loads, every bundled patch is in the plugin menus
                                            and builds, TX81Z is audible in a render (<out.wav>)
      <app>         --projecttest <out.ltproj> [instrument.vst3 [effect.vst3]]
                                            .ltproj save -> reset -> load round trip: state, sample audio, plugin params, render
      <app>         --projectload <in.ltproj> <out.wav>
                                            loads an existing project: all plugins back, Cmajor patches found (e.g. bundled
                                            ones saved by an app copy elsewhere), render not silent
      <app>         --cctest <instrument.vst3> <out.png>
                                            MIDI CC -> plugin parameter mappings: pattern + MIDI IN, project round trip, plugin window
      <app>         --mutesolotest <out.png>
                                            track mute / solo: header M / S clicks, render honours solo, project round trip
      <app>         --mixertest <out.png> [effect.vst3]
                                            mixer: track / master faders and pan in the render, MIXER strip clicks + keys,
                                            optional effect on master FX 1, project round trip, mixer snapshot
      <app>         --scopetest <out.png>   header scopes: a short render feeds the scope taps, then a UI snapshot;
                                            the playing tracks' scopes show a trace, the empty ones stay flat
      <app>         --undotest <out.txt>    10-level undo / redo of pattern edits
      <app>         --transposetest <out.txt>  Transpose...: semitone shift of the selection, clamped to 0..127, undo
      <app>         --fadetest <out.txt>       Fade: velocity / FX1 / FX2 MIN..MAX ramps over the selection, undo
      <app>         --randomtest <out.txt>     Random > styles: notes in range / scale, undo
      <app>         --duplicatetest <out.txt>  DUPLICATE: pattern + copy of itself (32 -> 64, capped at 256), undo
      <app>         --swingtest <out.txt>      per-pattern MPC swing: playback timing, undo, clipboard, project, MIDI export
      <app>         --sliceundotest <out.txt>  SLICE screen undo / redo (per track, 10 levels) + project round trip of its settings
      <app>         --appendtest <out.txt>     audio files dropped on the SLICE waveform join the end of the sample; undo
      <app>         --samplepreviewtest <out.txt>  LOAD SAMPLE preview: the highlighted file plays with the track's notes,
                                            cancelling puts the old sample back; the file window's strip (<out.png>)
      <app>         --melodictest <out.txt> Y chance / I loop condition / J arpeggio / S slide / V vibrato: the MIDI
                                            a stand-alone sequencer produces (offline), bend range per track
      <app>         --chordtest <out.txt>   K / H chords (3..5 notes), voice limits, X / R on chords, MIDI export (offline)
      <app>         --midifxtest <out.txt>  J arpeggio / S slide / V vibrato on a MIDI OUT track, through the IAC
                                            loopback (live playback)
      <app>         --filltest <out.txt>    Fill > Expression prompt: keeps the focus through the menu closing,
                                            typed "#(5 16) euclidean" fills a Euclidean rhythm (opens a window briefly)
      <app>         --menuhovertest <out.txt> popup menus with real cursor moves (the mouse is warped): hover each row
                                            with a submenu (FX menu, track menu > Insert FX > slots), glide into the
                                            submenu straight / curving up late / early - it must stay open (opens a window)
      <app>         --rangetest <out.png>
                                            sample start / end points: clamping, renders, S / E marker drag, project round trip
      <app>         --tunetest <out.png>    sampler TUNE (playback speed), DETECT BPM on a synthetic loop, REPITCH to the
                                            song tempo (octave folding), SLICE screen boxes, project round trip
      <app>         --playheadtest <out.png> SLICE screen playheads: sampler voice positions after offline renders
                                            (pattern notes, click preview), drawn on the waveform
*/

namespace lt::selftest
{

inline Step makeStep (int note, int vel, FxSlot fx0 = {}, FxSlot fx1 = {})
{
    Step s;
    s.note = note;
    s.velocity = static_cast<uint8_t> (vel);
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
/** Renders the first ~0.1 s of the demo pattern (tracks 1 and 2 sound at row 0, track 3 is
    still silent) so the scope taps hold real audio, then snapshots the UI. */
inline bool runScopeTest (TrackerEngine& engine, const juce::File& png)
{
    fillDemoPattern (engine.getPattern());
    const auto wav = png.getSiblingFile (png.getFileNameWithoutExtension() + "_render.wav");
    const bool rendered = engine.renderToFile (wav, 0.1);

    MainComponent mc (engine);
    auto& editor = mc.getPatternEditor();
    editor.refreshScopes();
    writePng (mc, png);

    const bool ok = rendered && ! editor.isScopeSilent (0) && ! editor.isScopeSilent (1)
                      && editor.isScopeSilent (2) && editor.isScopeSilent (5);

    std::cout << "scopes 1-8 silent:";

    for (int t = 0; t < TrackerEngine::numChannels; ++t)
        std::cout << " " << (editor.isScopeSilent (t) ? "-" : "#");

    std::cout << std::endl << (ok ? "SCOPE TEST PASSED " : "SCOPE TEST FAILED ") << png.getFullPathName() << std::endl;
    return ok;
}

//==============================================================================
/** Undo / redo of pattern edits: typed notes, the 10-level limit, redo, a new edit dropping the
    redo steps, navigation not recorded, merged LENGTH changes, an edit of another bank pattern. */
inline bool runUndoTest (TrackerEngine& engine, const juce::File& txt)
{
    engine.resetToDefaults();
    MainComponent mc (engine);
    auto& editor = mc.getPatternEditor();
    editor.setEditMode (true);
    editor.setEditStep (1);

    juce::String log;
    bool ok = true;

    auto check = [&] (bool condition, const juce::String& what)
    {
        log << (condition ? "  ok      " : "  FAILED  ") << what << "\n";
        ok = ok && condition;
    };

    auto press = [&] (int code, juce::ModifierKeys mods = {}, juce::juce_wchar ch = 0)
    {
        editor.keyPressed (juce::KeyPress (code, mods, ch));
    };

    auto typeNote = [&] { press ('a', {}, 'a'); editor.releaseNoteKey (true); };   // C-3 at the cursor, cursor down
    auto cmd = juce::ModifierKeys (juce::ModifierKeys::commandModifier);
    auto cmdShift = juce::ModifierKeys (juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier);
    auto& p = engine.getPattern();
    auto notesWritten = [&] { int n = 0; for (int r = 0; r < Pattern::maxLength; ++r) n += p.getStep (0, r).isNote() ? 1 : 0; return n; };

    // 12 typed notes on rows 0..11: only the last 10 can be undone
    for (int i = 0; i < 12; ++i)
        typeNote();

    check (notesWritten() == 12 && editor.getCursorRow() == 12, "12 notes typed, cursor on row 13");
    check (editor.getNumUndoLevels() == PatternEditor::maxUndoLevels, "undo history capped at 10 (has " + juce::String (editor.getNumUndoLevels()) + ")");

    press (juce::KeyPress::downKey);
    press (juce::KeyPress::upKey);
    check (editor.getNumUndoLevels() == 10, "navigation isn't recorded");

    for (int i = 0; i < 12; ++i)   // 2 more than there are
        press ('Z', cmd);

    check (notesWritten() == 2 && ! editor.canUndo(), "10 undos leave the first 2 notes (" + juce::String (notesWritten()) + " left)");
    check (editor.getCursorRow() == 2, "cursor back where the 3rd note went (row " + juce::String (editor.getCursorRow() + 1) + ")");

    press ('Z', cmdShift);
    press ('Y', cmd);
    check (notesWritten() == 4 && editor.canRedo(), "Cmd+Shift+Z and Cmd+Y redo (" + juce::String (notesWritten()) + " notes)");

    typeNote();
    check (! editor.canRedo() && notesWritten() == 5, "a new edit drops the redo steps");
    press ('Z', cmd);
    check (notesWritten() == 4, "undo the new edit");

    // Delete row (Shift+Backspace) then undo restores the rows
    const auto before = p.getSnapshot();
    editor.keyPressed (juce::KeyPress (juce::KeyPress::homeKey));
    press (juce::KeyPress::backspaceKey, juce::ModifierKeys (juce::ModifierKeys::shiftModifier));
    check (p.getSnapshot() != before, "Shift+BKSP deleted a row");
    press ('Z', cmd);
    check (p.getSnapshot() == before, "undo brings the row back");

    // LENGTH: a quick series of changes merges into one step
    const int levels = editor.getNumUndoLevels();

    for (int len : { 33, 34, 35, 36 })
        editor.performUndoable ([&p, len] { p.setLength (len); }, engine.getCurrentPattern(), 1);

    check (editor.getNumUndoLevels() == juce::jmin (10, levels + 1), "4 LENGTH changes = one undo step");
    press ('Z', cmd);
    check (p.getLength() == Pattern::defaultLength, "undo LENGTH -> " + juce::String (p.getLength()));

    // Edit of another bank pattern (as the PATT menu does): undo selects it and restores it
    auto& other = engine.getPattern (5);
    editor.performUndoable ([&other] { other.setStep (3, 7, makeStep (50, 0x40)); }, 5);
    check (engine.getCurrentPattern() == 0, "edited A06 while A01 is shown");
    press ('Z', cmd);
    check (other.isEmpty() && engine.getCurrentPattern() == 5, "undo empties A06 again and shows it");

    // Note column: 0-9 on a note change only its octave, BKSP clears the FX too, DEL keeps them
    {
        engine.selectPattern (0);   // the pattern the editor still shows (it follows the engine from its timer)
        auto& q = engine.getPattern();
        const int track = editor.getCursorTrack();
        press (juce::KeyPress::homeKey);

        auto step = makeStep (61, 0x50);
        step.fx[0] = { Fx::controlChange, 0x14, 0x22 };
        step.fx[1] = { Fx::noteDelay, 0, 3 };
        q.setStep (track, 0, step);

        auto expectNote = [&] (juce::juce_wchar ch, int note)
        {
            press (static_cast<int> (ch), {}, ch);
            const auto s = q.getStep (track, 0);
            check (s.note == note && s.velocity == 0x50 && s.fx[0].value == 0x22 && s.fx[1].value == 3 && editor.getCursorRow() == 0,
                   "key " + juce::String::charToString (ch) + " on a note -> " + NoteNames::toString (s));
        };

        expectNote ('5', 85);
        expectNote ('1', 37);
        expectNote ('0', 25);
        expectNote ('8', 121);
        expectNote ('9', 121);   // no such MIDI note: unchanged
        press ('Z', cmd);
        check (q.getStep (track, 0).note == 25, "undo the octave change");

        press (juce::KeyPress::deleteKey);
        check (q.getStep (track, 0).isEmpty() && ! q.getStep (track, 0).fx[0].isEmpty() && ! q.getStep (track, 0).fx[1].isEmpty(), "DEL keeps the FX");
        press ('Z', cmd);
        press (juce::KeyPress::homeKey);
        press (juce::KeyPress::backspaceKey);
        check (q.getStep (track, 0).pack() == Step().pack() && editor.getCursorRow() == 1, "BKSP clears note, FX1 and FX2, cursor down");
        press ('Z', cmd);
        check (q.getStep (track, 0).note == 25 && q.getStep (track, 0).fx[1].value == 3, "undo brings note and FX back");

        q.setStep (track, 1, {});
        press (juce::KeyPress::homeKey);
        press (juce::KeyPress::downKey);
        press ('1', {}, '1');
        check (q.getStep (track, 1).isNoteOff(), "1 on an empty row is still a note off");

        q.setStep (track, 1, makeStep (60, 0x50));
        press (juce::KeyPress::homeKey);
        press (juce::KeyPress::downKey);
        press ('=', {}, '=');
        check (q.getStep (track, 1).isNoteOff(), "= is a note off, also on a row with a note");
    }

    // A new project forgets the history
    editor.clearUndoHistory();
    check (! editor.canUndo() && ! editor.canRedo(), "clearUndoHistory");

    log << (ok ? "UNDO TEST PASSED" : "UNDO TEST FAILED") << "\n";
    std::cout << log;
    txt.replaceWithText (log);
    return ok;
}

//==============================================================================
/** Conditional rows (Y chance, I loop condition) and melodic FX (J arpeggio, S slide, V vibrato):
    stand-alone sequencers play their own pattern bank block by block, offline, and the MIDI they
    produce is checked event by event. 120 BPM, 4 rows per beat: a row = 0.125 s, a tick = 1/48 s. */
inline bool runMelodicFxTest (TrackerEngine& engine, const juce::File& txt)
{
    juce::String log;
    bool ok = true;

    auto check = [&] (bool condition, const juce::String& what)
    {
        log << (condition ? "  ok      " : "  FAILED  ") << what << "\n";
        ok = ok && condition;
    };

    struct Msg { double time; juce::MidiMessage m; };
    constexpr double sr = 48000.0, rowTime = 0.125, tickTime = rowTime / Fx::ticksPerRow;
    constexpr int block = 512;

    auto makeSequencer = [&] (PatternBank& bank) -> juce::ReferenceCountedObjectPtr<TrackerSequencerPlugin>
    {
        auto p = engine.getEdit().getPluginCache().createNewPlugin (TrackerSequencerPlugin::xmlTypeName, {});
        juce::ReferenceCountedObjectPtr<TrackerSequencerPlugin> seq (dynamic_cast<TrackerSequencerPlugin*> (p.get()));

        if (seq != nullptr)
        {
            seq->setPatternBank (&bank);
            seq->setTrackIndex (0);
            seq->setBpm (120.0);
            seq->setRowsPerBeat (4);
            seq->initialise ({ tracktion::TimePosition(), sr, block });
        }

        return seq;
    };

    auto play = [&] (TrackerSequencerPlugin& seq, double seconds)
    {
        std::vector<Msg> out;
        juce::AudioBuffer<float> audio (2, block);

        for (juce::int64 s = 0; s < static_cast<juce::int64> (seconds * sr); s += block)
        {
            te::MidiMessageArray midi;
            const auto t0 = static_cast<double> (s) / sr;
            te::PluginRenderContext rc (&audio, 0, block, &midi, 0.0,
                                        { tracktion::TimePosition::fromSeconds (t0), tracktion::TimePosition::fromSeconds (static_cast<double> (s + block) / sr) },
                                        true, false, true, false);
            seq.applyToBuffer (rc);

            for (auto& m : midi)
                out.push_back ({ t0 + m.getTimeStamp(), m });
        }

        return out;
    };

    auto noteOnsBetween = [] (const std::vector<Msg>& msgs, double from, double to)
    {
        std::vector<std::pair<double, int>> v;

        for (auto& e : msgs)
            if (e.m.isNoteOn() && e.time >= from - 1.0e-6 && e.time < to - 1.0e-6)
                v.push_back ({ e.time, e.m.getNoteNumber() });

        return v;
    };

    auto bendsBetween = [] (const std::vector<Msg>& msgs, double from, double to)
    {
        std::vector<std::pair<double, int>> v;

        for (auto& e : msgs)
            if (e.m.isPitchWheel() && e.time >= from - 1.0e-6 && e.time < to - 1.0e-6)
                v.push_back ({ e.time, e.m.getPitchWheelValue() });

        return v;
    };

    //==============================================================================
    // 1. Melodic FX + loop condition (16-row pattern = 2 s, played 4 times)
    {
        PatternBank bank;
        auto& p = bank.get (0);
        p.setLength (16);
        p.setStep (0, 0,  makeStep (60, 0x7f, { Fx::arpeggio, 0x04, 0x07 }));    // C-3 J 04 07
        p.setStep (0, 2,  makeStep (62, 0x7f));                                  // D-3
        p.setStep (0, 4,  makeStep (67, 0x7f, { Fx::slide, 0, 0x0c }));          // G-3 S -- 0C: slide from D-3 over 2 rows
        p.setStep (0, 8,  makeStep (60, 0x7f, { Fx::vibrato, 0x10, 0x10 }));     // C-3 V 10 10: 1 cycle per row, +/-1 semitone
        p.setStep (0, 9,  makeStep (Step::empty, 0, { Fx::vibrato, 0x10, 0x10 }));
        p.setStep (0, 12, makeStep (72, 0x7f, { Fx::loopCondition, 0x02, 0x04 }));   // C-4 only on pass 2 of 4

        auto seq = makeSequencer (bank);
        check (seq != nullptr, "stand-alone sequencer created");

        if (seq != nullptr)
        {
            seq->setBendRange (12);
            const auto msgs = play (*seq, 8.0);

            // Arpeggio: 60 64 67 60 64 67 on the 6 ticks of row 0
            const auto arp = noteOnsBetween (msgs, 0.0, rowTime);
            juce::String arpText;
            bool arpTimes = arp.size() == 6;

            for (size_t i = 0; i < arp.size(); ++i)
            {
                arpText << arp[i].second << " ";
                arpTimes = arpTimes && std::abs (arp[i].first - static_cast<double> (i) * tickTime) < 0.001;
            }

            check (arpText.trim() == "60 64 67 60 64 67" && arpTimes, "J 04 07 arpeggio, one note per tick: " + arpText.trim());

            // J on a row whose arp pitch equals the sounding note: no doubled note-ons (checked above: 6, not 7)
            const auto row2 = noteOnsBetween (msgs, 2 * rowTime, 3 * rowTime);
            check (row2.size() == 1 && row2[0].second == 62, "plain note after the arpeggio");

            // Slide: G-3 starts 5 semitones down (range 12 -> 8192 - 5/12 * 8192) and reaches the centre after 12 ticks
            const auto slide = bendsBetween (msgs, 4 * rowTime, 8 * rowTime);
            const int expectedStart = juce::roundToInt (8192.0 - 5.0 / 12.0 * 8192.0);
            bool rising = ! slide.empty();

            for (size_t i = 1; i < slide.size(); ++i)
                rising = rising && slide[i].second >= slide[i - 1].second;

            check (! slide.empty() && std::abs (slide.front().first - 4 * rowTime) < 0.001 && slide.front().second == expectedStart,
                   "S 0C: bend starts at the previous note's pitch (" + juce::String (slide.empty() ? -1 : slide.front().second)
                     + ", expected " + juce::String (expectedStart) + ") with the note");
            check (rising && slide.back().second == 8192 && std::abs (slide.back().first - 6 * rowTime) < 0.01,
                   "slide rises to the centre in 12 ticks (" + juce::String (slide.size()) + " bends, last at "
                     + juce::String (slide.empty() ? 0.0 : slide.back().first, 3) + " s)");

            const auto slideNote = noteOnsBetween (msgs, 4 * rowTime, 5 * rowTime);
            const auto firstSlideBend = std::find_if (msgs.begin(), msgs.end(), [] (const Msg& e) { return e.m.isPitchWheel(); });
            const auto slideNoteOn = std::find_if (msgs.begin(), msgs.end(), [] (const Msg& e) { return e.m.isNoteOn() && e.m.getNoteNumber() == 67 && e.time > 4 * rowTime - 0.001; });   // (the arpeggio plays 67 too)
            check (slideNote.size() == 1 && firstSlideBend < slideNoteOn, "the bend is sent before the slid note starts");

            // Vibrato: 2 rows of +/- 1 semitone (= 683 at range 12), then back at rest
            const auto vib = bendsBetween (msgs, 8 * rowTime, 10.5 * rowTime);
            int lo = 16383, hi = 0;

            for (auto& b : vib)
                if (b.first < 10 * rowTime)
                {
                    lo = std::min (lo, b.second);
                    hi = std::max (hi, b.second);
                }

            check (std::abs (hi - (8192 + 683)) < 40 && std::abs (lo - (8192 - 683)) < 40,
                   "V 10 10 swings +/- 1 semitone (" + juce::String (lo) + " .. " + juce::String (hi) + ")");
            check (! vib.empty() && vib.back().second == 8192 && vib.back().first < 10.2 * rowTime,
                   "vibrato stops after its 2 rows, bend back at the centre");
            check (bendsBetween (msgs, 10.5 * rowTime, 16 * rowTime).empty(), "no bends while nothing modulates");

            // Loop condition: C-4 only on the 2nd of the 4 passes
            juce::String passes;
            for (int pass = 0; pass < 4; ++pass)
                passes << static_cast<int> (noteOnsBetween (msgs, pass * 16 * rowTime + 12 * rowTime, pass * 16 * rowTime + 13 * rowTime).size());

            check (passes == "0100", "I 02 04 plays on pass 2 of 4 only (passes: " + passes + ")");

            // The arpeggio repeats every pass (the pattern restarts it)
            check (noteOnsBetween (msgs, 32 * rowTime, 33 * rowTime).size() == 6, "arpeggio again on pass 3");
        }
    }

    //==============================================================================
    // 2. Probability: 256 rows, Y 7F on note 60, Y 00 on note 61, Y 40 (~50%) on note 62
    {
        PatternBank bank;
        auto& p = bank.get (0);
        p.setLength (Pattern::maxLength);

        for (int r = 0; r < Pattern::maxLength; ++r)
            p.setStep (0, r, makeStep (60 + r % 3, 0x60, { Fx::probability, 0, static_cast<uint8_t> (r % 3 == 0 ? 0x7f : (r % 3 == 1 ? 0 : 0x40)) }));

        if (auto seq = makeSequencer (bank))
        {
            seq->setRandomSeed (1234);
            const auto msgs = play (*seq, Pattern::maxLength * rowTime);
            std::array<int, 3> counts {};

            for (auto& n : noteOnsBetween (msgs, 0.0, Pattern::maxLength * rowTime))
                if (n.second >= 60 && n.second <= 62)
                    ++counts[static_cast<size_t> (n.second - 60)];

            check (counts[0] == 86, "Y 7F always plays (" + juce::String (counts[0]) + " / 86)");
            check (counts[1] == 0, "Y 00 never plays (" + juce::String (counts[1]) + " / 85)");
            check (counts[2] > 25 && counts[2] < 61, "Y 40 plays about half the time (" + juce::String (counts[2]) + " / 85)");
        }
    }

    //==============================================================================
    // 3. The commands are typeable, show their INDEX where they use it, and the bend range is per track
    {
        check (Fx::isValid ('Y') && Fx::isValid ('I') && Fx::isValid ('J') && Fx::isValid ('S') && Fx::isValid ('V'), "Y I J S V are FX commands");
        check (Fx::usesIndex ('I') && Fx::usesIndex ('J') && Fx::usesIndex ('V') && ! Fx::usesIndex ('Y') && ! Fx::usesIndex ('S'), "INDEX used by I J V only");

        engine.resetToDefaults();
        check (engine.getBendRange (3) == TrackerSequencerPlugin::defaultBendRange, "bend range defaults to 2");
        engine.setBendRange (3, 12);
        check (engine.getBendRange (3) == 12 && engine.getBendRange (2) == 2, "bend range set per track");
        engine.resetToDefaults();
        check (engine.getBendRange (3) == 2, "new project resets the bend range");
    }

    log << (ok ? "MELODIC FX TEST PASSED" : "MELODIC FX TEST FAILED") << "\n";
    std::cout << log;
    txt.replaceWithText (log);
    return ok;
}

//==============================================================================
/** Plugin auto-scan (PluginAutoScanner): a plugin missing from the list is found again by the startup scan,
    a second scan has nothing to do, an uninstalled plugin's entry is dropped, a project's plugin saved at
    another path (/Library instead of ~/Library) loads the copy the scan found, a background scan stops
    within milliseconds and blacklists nothing, and a project opened during a scan waits for it without
    blocking. Uses the real plugin list and the known-good SqrSynthPolySimo.vst3 in
    ~/Library/Audio/Plug-Ins/VST3 (left in the list as found). */
inline bool runAutoScanTest (TrackerEngine& engine, const juce::File& txt)
{
    auto& pm = engine.getEngine().getPluginManager();
    auto& list = pm.knownPluginList;
    const auto plugin = juce::File::getSpecialLocation (juce::File::userHomeDirectory)
                            .getChildFile ("Library/Audio/Plug-Ins/VST3/SqrSynthPolySimo.vst3");
    const auto path = plugin.getFullPathName();

    juce::String log;
    bool ok = true;

    auto check = [&] (bool condition, const juce::String& what)
    {
        log << (condition ? "  ok      " : "  FAILED  ") << what << "\n";
        std::cout << (condition ? "  ok      " : "  FAILED  ") << what << std::endl;
        ok = ok && condition;
    };

    auto known = [&] (const juce::String& file)
    {
        for (const auto& d : list.getTypes())
            if (d.fileOrIdentifier == file)
                return std::optional<juce::PluginDescription> (d);

        return std::optional<juce::PluginDescription>();
    };

    auto forget = [&] (const juce::String& file)
    {
        for (const auto& d : list.getTypes())
            if (d.fileOrIdentifier == file)
                list.removeType (d);

        list.removeFromBlacklist (file);
    };

    if (! plugin.exists())
    {
        txt.replaceWithText ("autoscantest FAILED: " + path + " not installed\n");
        std::cout << "autoscantest FAILED: " << path << " not installed" << std::endl;
        return false;
    }

    PluginAutoScanner scanner (engine.getEngine());

    // 1. not in the list -> the startup scan finds it (along with anything else not scanned yet)
    forget (path);
    auto t0 = juce::Time::getMillisecondCounterHiRes();
    const int first = scanner.scanNow();
    check (known (path).has_value(), "missing plugin found by the scan (" + juce::String (first) + " files scanned, "
             + juce::String ((juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0, 1) + " s)");
    const auto desc = known (path);

    // 2. nothing new -> nothing scanned
    check (scanner.scanNow() == 0, "second scan: nothing new or changed, nothing scanned");

    // 3. an uninstalled plugin's entry is dropped
    juce::PluginDescription gone;
    gone.name = "LT gone";
    gone.pluginFormatName = juce::VST3PluginFormat::getFormatName();
    gone.fileOrIdentifier = "/Library/Audio/Plug-Ins/VST3/__lt_uninstalled__.vst3";
    gone.uniqueId = gone.deprecatedUid = 0x4c54;
    list.addType (gone);
    check (known (gone.fileOrIdentifier).has_value(), "(stale entry added)");
    scanner.scanNow();
    check (! known (gone.fileOrIdentifier).has_value(), "uninstalled plugin dropped from the list");

    auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };

    auto waitForEngineScan = [&]
    {
        const auto start = juce::Time::getMillisecondCounterHiRes();

        while (engine.isScanningPlugins() && juce::Time::getMillisecondCounterHiRes() - start < 120000.0)
            pump (20);

        return (juce::Time::getMillisecondCounterHiRes() - start) / 1000.0;
    };

    // 4. a project saved where the plugin was in the shared folder (/Library): loads the copy the scan
    //    found in ~/Library (matched by format, name and manufacturer) - nothing scanned during the load
    const auto projectFile = txt.getSiblingFile (txt.getFileNameWithoutExtension() + "_moved.ltproj");

    if (desc)
    {
        engine.resetToDefaults();
        check (engine.loadInstrument (0, *desc).isEmpty(), "(instrument loaded on track 1)");
        auto state = ProjectFile::createState (engine);

        int rewritten = 0;
        std::function<void (juce::ValueTree)> movePlugin = [&] (juce::ValueTree t)
        {
            if (t.getType().toString() == "PLUGIN" && t["file"].toString() == path)
            {
                t.setProperty ("file", "/Library/Audio/Plug-Ins/VST3/SqrSynthPolySimo.vst3", nullptr);
                ++rewritten;
            }

            for (auto child : t)
                movePlugin (child);
        };
        movePlugin (state);
        check (rewritten == 1 && ProjectFile::writeFile (state, projectFile).isEmpty(),
               "(project written with the plugin at /Library/Audio/Plug-Ins/VST3/SqrSynthPolySimo.vst3)");

        engine.resetToDefaults();
        const auto result = ProjectFile::restoreState (engine, state);
        check (result.error.isEmpty() && result.warnings.isEmpty() && engine.getInstrument (0) != nullptr
                 && engine.getInstrument (0)->desc.fileOrIdentifier == path,
               "project's plugin loaded from " + (engine.getInstrument (0) != nullptr ? engine.getInstrument (0)->desc.fileOrIdentifier
                                                                                     : juce::String ("(nothing: ") + result.warnings.joinIntoString ("; ") + ")"));
    }

    // 5. background scan, stopped half-way: nothing blacklisted, the plugin is found by the next one
    forget (path);
    const auto blacklisted = list.getBlacklistedFiles().size();
    scanner.start();
    check (scanner.isScanning(), "background scan running");
    juce::Thread::sleep (50);   // into the child-process scan
    t0 = juce::Time::getMillisecondCounterHiRes();
    scanner.stop();             // = what the plugin list window does
    const auto stopMs = juce::Time::getMillisecondCounterHiRes() - t0;
    pump (50);
    check (! scanner.isScanning() && stopMs < 1000.0, "stopped in " + juce::String (stopMs, 1) + " ms");
    check (list.getBlacklistedFiles().size() == blacklisted && ! list.getBlacklistedFiles().contains (path),
           "nothing blacklisted by the stop");

    // 6. a project opened while the scan runs waits for it (UI not blocked), then opens with its plugin
    if (desc)
    {
        engine.resetToDefaults();
        forget (path);   // (in case the stopped scan got to it first)
        MainComponent mc (engine);
        engine.startPluginAutoScan();
        check (engine.isScanningPlugins(), "engine's background scan running");

        t0 = juce::Time::getMillisecondCounterHiRes();
        mc.openProjectFile (projectFile);
        const auto openMs = juce::Time::getMillisecondCounterHiRes() - t0;
        check (openMs < 200.0 && engine.getInstrument (0) == nullptr,
               "open returns at once (" + juce::String (openMs, 1) + " ms), project waits for the scan");

        const auto scanSeconds = waitForEngineScan();
        pump (300);   // the posted open
        check (! engine.isScanningPlugins() && known (path).has_value(), "scan done (" + juce::String (scanSeconds, 1) + " s)");
        check (engine.getInstrument (0) != nullptr && engine.getInstrument (0)->desc.fileOrIdentifier == path,
               "then the project opened, with its plugin");

        engine.resetToDefaults();
    }

    projectFile.deleteFile();

    log << (ok ? "autoscantest PASSED\n" : "autoscantest FAILED\n");
    std::cout << (ok ? "autoscantest PASSED" : "autoscantest FAILED") << std::endl;
    txt.replaceWithText (log);
    return ok;
}

//==============================================================================
/** Chords (K intervals, H chord table): stand-alone sequencers play their own pattern bank offline and
    the MIDI they produce is checked event by event. 120 BPM, 4 rows per beat: a row = 0.125 s, a tick = 1/48 s. */
inline bool runChordTest (TrackerEngine& engine, const juce::File& txt)
{
    juce::String log;
    bool ok = true;

    auto check = [&] (bool condition, const juce::String& what)
    {
        log << (condition ? "  ok      " : "  FAILED  ") << what << "\n";
        ok = ok && condition;
    };

    struct Msg { double time; juce::MidiMessage m; };
    constexpr double sr = 48000.0, rowTime = 0.125, tickTime = rowTime / Fx::ticksPerRow;
    constexpr int block = 512;

    auto makeSequencer = [&] (PatternBank& bank, int voices) -> juce::ReferenceCountedObjectPtr<TrackerSequencerPlugin>
    {
        auto p = engine.getEdit().getPluginCache().createNewPlugin (TrackerSequencerPlugin::xmlTypeName, {});
        juce::ReferenceCountedObjectPtr<TrackerSequencerPlugin> seq (dynamic_cast<TrackerSequencerPlugin*> (p.get()));

        if (seq != nullptr)
        {
            seq->setPatternBank (&bank);
            seq->setTrackIndex (0);
            seq->setBpm (120.0);
            seq->setRowsPerBeat (4);
            seq->setChordVoices (voices);
            seq->initialise ({ tracktion::TimePosition(), sr, block });
        }

        return seq;
    };

    auto play = [&] (TrackerSequencerPlugin& seq, double seconds)
    {
        std::vector<Msg> out;
        juce::AudioBuffer<float> audio (2, block);

        for (juce::int64 s = 0; s < static_cast<juce::int64> (seconds * sr); s += block)
        {
            te::MidiMessageArray midi;
            const auto t0 = static_cast<double> (s) / sr;
            te::PluginRenderContext rc (&audio, 0, block, &midi, 0.0,
                                        { tracktion::TimePosition::fromSeconds (t0), tracktion::TimePosition::fromSeconds (static_cast<double> (s + block) / sr) },
                                        true, false, true, false);
            seq.applyToBuffer (rc);

            for (auto& m : midi)
                out.push_back ({ t0 + m.getTimeStamp(), m });
        }

        return out;
    };

    // The notes of the note-ons (or note-offs) in [from, to), sorted, as "60 64 67"
    auto notes = [] (const std::vector<Msg>& msgs, bool on, double from, double to)
    {
        std::vector<int> v;

        for (auto& e : msgs)
            if ((on ? e.m.isNoteOn() : e.m.isNoteOff()) && e.time >= from - 1.0e-6 && e.time < to - 1.0e-6)
                v.push_back (e.m.getNoteNumber());

        std::sort (v.begin(), v.end());
        juce::String s;

        for (auto n : v)
            s << n << " ";

        return s.trim();
    };

    // True when every such message in [from, to) is at time `at`
    auto allAt = [] (const std::vector<Msg>& msgs, bool on, double from, double to, double at)
    {
        for (auto& e : msgs)
            if ((on ? e.m.isNoteOn() : e.m.isNoteOff()) && e.time >= from - 1.0e-6 && e.time < to - 1.0e-6 && std::abs (e.time - at) > 0.0006)
                return false;

        return true;
    };

    //==============================================================================
    // 1. The chord builder itself
    {
        std::array<int, Chords::maxVoices> out {};
        const auto text = [&] (int n) { juce::String s; for (int i = 0; i < n; ++i) s << out[static_cast<size_t> (i)] << " "; return s.trim(); };

        check (Fx::isValid ('K') && Fx::isValid ('H') && Fx::usesIndex ('K') && Fx::usesIndex ('H'), "K and H are FX commands using INDEX");

        check (Chords::build (makeStep (60, 0x7f), 60, 5, out) == 1 && text (1) == "60", "no chord command: just the note");
        check (Chords::build (makeStep (60, 0x7f, { Fx::chordIntervals, 4, 7 }), 60, 5, out) == 3 && text (3) == "60 64 67", "K 04 07 = major triad");
        check (Chords::build (makeStep (60, 0x7f, { Fx::chordIntervals, 3, 7 }), 60, 5, out) == 3 && text (3) == "60 63 67", "K 03 07 = minor triad");
        check (Chords::build (makeStep (60, 0x7f, { Fx::chordIntervals, 12, 0 }), 60, 5, out) == 2 && text (2) == "60 72", "K 0C 00 = octave (00 adds nothing)");
        check (Chords::build (makeStep (60, 0x7f, { Fx::chordIntervals, 7, 7 }), 60, 5, out) == 2 && text (2) == "60 67", "K with equal intervals: no doubled note");
        check (Chords::build (makeStep (60, 0x7f, { Fx::chordType, 0x08, 0 }), 60, 5, out) == 4 && text (4) == "60 64 67 70", "H 08 = dominant 7th (4 notes)");
        check (Chords::build (makeStep (48, 0x7f, { Fx::chordType, 0x11, 0 }), 48, 5, out) == 5 && text (5) == "48 52 55 58 62", "H 11 = 9th (5 notes)");
        check (Chords::build (makeStep (60, 0x7f, { Fx::chordType, 0x00, 1 }), 60, 5, out) == 3 && text (3) == "64 67 72", "H 00 01 = first inversion");
        check (Chords::build (makeStep (60, 0x7f, { Fx::chordType, 0x00, 2 }), 60, 5, out) == 3 && text (3) == "67 72 76", "H 00 02 = second inversion");
        check (Chords::build (makeStep (60, 0x7f, { Fx::chordType, 0x00, 9 }), 60, 5, out) == 3 && text (3) == "67 72 76", "inversion beyond the chord clamps");
        check (Chords::build (makeStep (60, 0x7f, { Fx::chordType, 0x7f, 0 }), 60, 5, out) == 3 && text (3) == "60 67 72", "unknown chord type clamps to the last one");
        check (Chords::build (makeStep (48, 0x7f, { Fx::chordType, 0x11, 0 }), 48, 3, out) == 3 && text (3) == "48 52 55", "voice cap 3: the highest notes drop");
        check (Chords::build (makeStep (48, 0x7f, { Fx::chordType, 0x11, 0 }), 48, 1, out) == 1 && text (1) == "48", "voice cap 1 (sample tracks): the root only");
        check (Chords::build (makeStep (125, 0x7f, { Fx::chordIntervals, 4, 7 }), 125, 5, out) == 1 && text (1) == "125", "notes above 127 are dropped");
        check (Chords::build (makeStep (60, 0x7f, { Fx::controlChange, 4, 7 }, { Fx::chordIntervals, 5, 0 }), 60, 5, out) == 2 && text (2) == "60 65", "K in the second FX slot");
    }

    //==============================================================================
    // 2. Playback: chords sound together, end together, re-strike on R, and nothing hangs
    {
        PatternBank bank;
        auto& p = bank.get (0);
        p.setLength (16);
        p.setStep (0, 0,  makeStep (60, 0x7f, { Fx::chordIntervals, 0x04, 0x07 }));        // C-3 K 04 07
        p.setStep (0, 2,  makeStep (62, 0x7f));                                            // D-3: ends the chord
        p.setStep (0, 4,  makeStep (60, 0x7f, { Fx::chordType, 0x01, 0x00 }));             // C-3 H 01 00: minor
        p.setStep (0, 6,  makeStep (Step::noteOff, 0));                                    // ===
        p.setStep (0, 8,  makeStep (48, 0x7f, { Fx::chordType, 0x11, 0x00 }));             // C-2 H 11 00: 9th, 5 notes
        p.setStep (0, 9,  makeStep (Step::noteOff, 0));
        p.setStep (0, 10, makeStep (60, 0x7f, { Fx::chordType, 0x00, 0x01 }));             // C-3 H 00 01: first inversion
        p.setStep (0, 11, makeStep (Step::noteOff, 0));
        p.setStep (0, 12, makeStep (60, 0x7f, { Fx::chordType, 0x00, 0x00 }, { Fx::noteCut, 0, 3 }));   // C-3 H 00 00 X -- 03
        p.setStep (0, 14, makeStep (60, 0x7f, { Fx::chordIntervals, 0x04, 0x07 }, { Fx::retrigger, 0, 3 }));   // C-3 K 04 07 R -- 03
        p.setStep (0, 15, makeStep (Step::noteOff, 0));

        auto seq = makeSequencer (bank, Chords::maxVoices);
        check (seq != nullptr, "stand-alone sequencer created");

        if (seq != nullptr)
        {
            const auto msgs = play (*seq, 1.95);   // (the pattern is 2 s: stay inside the first pass)
            auto row = [&] (int r) { return std::make_pair (r * rowTime, (r + 1) * rowTime); };

            auto [a0, a1] = row (0);
            check (notes (msgs, true, a0, a1) == "60 64 67" && allAt (msgs, true, a0, a1, 0.0), "K 04 07: three note-ons at the same instant: " + notes (msgs, true, a0, a1));

            auto [b0, b1] = row (2);
            check (notes (msgs, false, b0, b1) == "60 64 67" && allAt (msgs, false, b0, b1, b0), "the next note releases the whole chord: " + notes (msgs, false, b0, b1));
            check (notes (msgs, true, b0, b1) == "62", "...and plays alone");

            auto [c0, c1] = row (4);
            check (notes (msgs, true, c0, c1) == "60 63 67", "H 01 00 = C minor: " + notes (msgs, true, c0, c1));

            auto [d0, d1] = row (6);
            check (notes (msgs, false, d0, d1) == "60 63 67" && notes (msgs, true, d0, d1).isEmpty(), "=== releases every chord note");

            auto [e0, e1] = row (8);
            check (notes (msgs, true, e0, e1) == "48 52 55 58 62" && allAt (msgs, true, e0, e1, e0), "H 11 00: five-note 9th: " + notes (msgs, true, e0, e1));
            check (notes (msgs, false, row (9).first, row (9).second) == "48 52 55 58 62", "...released together");

            auto [f0, f1] = row (10);
            check (notes (msgs, true, f0, f1) == "64 67 72", "H 00 01: first inversion: " + notes (msgs, true, f0, f1));

            // X cut: all three notes end on tick 3
            auto [g0, g1] = row (12);
            check (notes (msgs, false, g0, g1) == "60 64 67" && allAt (msgs, false, g0, g1, g0 + 3 * tickTime), "X -- 03 cuts every chord note on tick 3");

            // R retrigger: the chord is struck again every 3 ticks
            auto [h0, h1] = row (14);
            check (notes (msgs, true, h0, h0 + 2 * tickTime) == "60 64 67", "R: first hit is the chord");
            check (notes (msgs, true, h0 + 2 * tickTime, h1) == "60 64 67" && notes (msgs, false, h0, h1) == "60 64 67",
                   "R -- 03: the chord is struck again on tick 3, the old one released first");

            // Nothing hangs: per note, note-ons == note-offs over the whole pattern
            std::map<int, int> balance;

            for (auto& e : msgs)
            {
                if (e.m.isNoteOn()) ++balance[e.m.getNoteNumber()];
                if (e.m.isNoteOff()) --balance[e.m.getNoteNumber()];
            }

            bool balanced = true;

            for (auto& [n, v] : balance)
                balanced = balanced && v == 0;

            check (balanced, "every note-on has its note-off (no hanging chord notes)");
        }
    }

    //==============================================================================
    // 3. Mono / limited tracks
    {
        PatternBank bank;
        auto& p = bank.get (0);
        p.setLength (16);
        p.setStep (0, 0, makeStep (48, 0x7f, { Fx::chordType, 0x11, 0x00 }));   // a 5-note chord

        auto mono = makeSequencer (bank, 1);
        auto three = makeSequencer (bank, 3);

        if (mono != nullptr && three != nullptr)
        {
            check (notes (play (*mono, 0.2), true, 0.0, rowTime) == "48", "voice limit 1 (sample track): K / H ignored, root only");
            check (notes (play (*three, 0.2), true, 0.0, rowTime) == "48 52 55", "voice limit 3: the highest notes of the 5-note chord drop");
        }
    }

    //==============================================================================
    // 4. The engine: sample tracks mono, instruments and MIDI OUT polyphonic; MIDI export carries the chord
    {
        engine.resetToDefaults();
        check (engine.getMode (0) == TrackerEngine::Mode::sampler && engine.getChordVoices (0) == 1, "sampler track: 1 voice");

        engine.setMode (1, TrackerEngine::Mode::midiOut);
        check (engine.getChordVoices (1) == Chords::maxVoices, "MIDI OUT track: " + juce::String (Chords::maxVoices) + " voices");

        engine.setBpm (120);
        auto& pat = engine.getPattern (0);
        pat.setLength (16);
        pat.setStep (0, 0, makeStep (60, 0x7f, { Fx::chordIntervals, 0x04, 0x07 }));
        pat.setStep (1, 0, makeStep (60, 0x7f, { Fx::chordIntervals, 0x04, 0x07 }));
        pat.setStep (0, 4, makeStep (Step::noteOff, 0));
        pat.setStep (1, 4, makeStep (Step::noteOff, 0));

        const auto file = txt.withFileExtension ("mid");
        check (MidiExport::write (engine, { 0 }, file).isEmpty() && file.existsAsFile(), "MIDI file written");

        juce::MidiFile mf;
        juce::FileInputStream in (file);

        if (! in.failedToOpen() && mf.readFrom (in) && mf.getNumTracks() == 9)
        {
            auto count = [&] (int track, bool on)
            {
                int n = 0;
                auto* seq = mf.getTrack (track);

                for (int i = 0; i < seq->getNumEvents(); ++i)
                {
                    auto& m = seq->getEventPointer (i)->message;

                    if (on ? m.isNoteOn() : m.isNoteOff())
                        ++n;
                }

                return n;
            };

            check (count (1, true) == 1 && count (1, false) == 1, "export, sampler track: the root only");
            check (count (2, true) == 3 && count (2, false) == 3, "export, MIDI OUT track: three notes, three note-offs");
        }
        else
            check (false, "MIDI file reads back");

        engine.resetToDefaults();
        check (engine.getChordVoices (1) == 1, "new project: back to a sample track (1 voice)");
    }

    //==============================================================================
    // 5. Load: eight instrument tracks, each holding a five-note chord on every other row
    {
        std::vector<std::unique_ptr<PatternBank>> banks;
        std::vector<juce::ReferenceCountedObjectPtr<TrackerSequencerPlugin>> seqs;

        for (int t = 0; t < 8; ++t)
        {
            banks.push_back (std::make_unique<PatternBank>());
            auto& p = banks.back()->get (0);
            p.setLength (16);

            for (int r = 0; r < 16; r += 2)
                p.setStep (0, r, makeStep (36 + t * 3 + r, 0x7f, { Fx::chordType, 0x11, 0x00 }, { Fx::retrigger, 0, 3 }));

            seqs.push_back (makeSequencer (*banks.back(), Chords::maxVoices));
        }

        const auto start = juce::Time::getMillisecondCounterHiRes();
        size_t events = 0;

        for (auto& s : seqs)
            if (s != nullptr)
                events += play (*s, 10.0).size();

        const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
        log << "  info    8 tracks x 10 s with 5-note chords + retriggers: " << static_cast<int> (events) << " MIDI events, " << juce::String (ms, 1) << " ms to generate\n";
        check (events > 0 && ms < 1000.0, "the sequencer side of 40 voices is negligible (" + juce::String (ms, 1) + " ms for 80 s of music)");
    }

    log << (ok ? "CHORD TEST PASSED" : "CHORD TEST FAILED") << "\n";
    std::cout << log;
    txt.replaceWithText (log);
    return ok;
}

//==============================================================================
/** Random fills: plain (scale-locked) and every style (notes in the style's scale and range, some
    notes present); a selected scale wins over the style's; one undo step restores the pattern. */
inline bool runRandomTest (TrackerEngine& engine, const juce::File& txt)
{
    engine.resetToDefaults();
    MainComponent mc (engine);
    auto& editor = mc.getPatternEditor();
    auto& p = engine.getPattern();

    juce::String log;
    bool ok = true;

    auto check = [&] (bool condition, const juce::String& what)
    {
        log << (condition ? "  ok      " : "  FAILED  ") << what << "\n";
        ok = ok && condition;
    };

    editor.seedRandom (1234);
    // No selection: the fills cover the whole pattern on the cursor track (track 0)
    const juce::Range<int> rows { 0, p.getLength() }, tracks { 0, 1 };

    auto forSelection = [&] (auto&& fn)
    {
        for (int t = tracks.getStart(); t < tracks.getEnd(); ++t)
            for (int r = rows.getStart(); r < rows.getEnd(); ++r)
                fn (p.getStep (t, r));
    };

    // Plain, chromatic: a note on every row, 36..72
    editor.randomFillSelection();
    int plain = 0, plainBad = 0;
    forSelection ([&] (const Step& s) { ++plain; plainBad += (! s.isNote() || s.note < 36 || s.note > 72) ? 1 : 0; });
    check (plain > 0 && plainBad == 0, "plain: " + juce::String (plain) + " steps all notes 36..72");

    // Plain with a scale: only C Major Pentatonic
    const int pent = Scales::indexOf ("Major Pentatonic");
    editor.setScale (pent, 0);
    editor.randomFillSelection();
    int off = 0;
    forSelection ([&] (const Step& s) { off += (! s.isNote() || ! Scales::contains (pent, 0, s.note)) ? 1 : 0; });
    check (off == 0, "plain + Major Pentatonic: every note in the scale");

    // Each style with its own scale
    editor.setScale (Scales::chromatic, 0);

    for (int i = 0; i < RandomStyles::numStyles(); ++i)
    {
        const auto& st = RandomStyles::all()[static_cast<size_t> (i)];
        const int scale = Scales::indexOf (st.scale);
        editor.randomFillStyle (i);

        int notes = 0, bad = 0;
        forSelection ([&] (const Step& s)
        {
            if (! s.isNote())
                return;

            ++notes;
            bad += (s.note < st.low - 12 || s.note > st.high + 12 || ! Scales::contains (scale, 0, s.note)) ? 1 : 0;
        });

        check (notes > 0 && bad == 0, juce::String (st.name) + ": " + juce::String (notes) + " notes, "
                                         + juce::String (bad) + " outside range/scale");
    }

    // A selected scale wins over the style's (Chaos = the 8th style)
    editor.setScale (pent, 0);
    editor.randomFillStyle (7);
    int chaosBad = 0;
    forSelection ([&] (const Step& s) { chaosBad += (s.isNote() && ! Scales::contains (pent, 0, s.note)) ? 1 : 0; });
    check (chaosBad == 0, "Chaos + selected scale: notes in the selected scale");

    // One undo step restores the pattern
    editor.setScale (Scales::chromatic, 0);
    const auto before = p.getSnapshot();
    editor.performUndoable ([&] { editor.randomFillStyle (0); });
    check (p.getSnapshot() != before, "style fill changed the pattern");
    editor.keyPressed (juce::KeyPress ('Z', juce::ModifierKeys (juce::ModifierKeys::commandModifier), 0));
    check (p.getSnapshot() == before, "one undo restores the previous pattern");

    log << (ok ? "RANDOM TEST PASSED" : "RANDOM TEST FAILED") << "\n";
    std::cout << log;
    txt.replaceWithText (log);
    return ok;
}

/** Transpose...: the selection's notes shift by the typed semitones, clamped to MIDI 0..127;
    empty steps, note-offs, velocities and FX untouched; bad text rejected; one undo step. */
inline bool runTransposeTest (TrackerEngine& engine, const juce::File& txt)
{
    engine.resetToDefaults();
    MainComponent mc (engine);
    auto& editor = mc.getPatternEditor();
    auto& p = engine.getPattern();

    juce::String log;
    bool ok = true;

    auto check = [&] (bool condition, const juce::String& what)
    {
        log << (condition ? "  ok      " : "  FAILED  ") << what << "\n";
        ok = ok && condition;
    };

    auto notes = [&] (int track)
    {
        juce::String s;
        for (int r = 0; r < 5; ++r)
            s << NoteNames::toString (p.getStep (track, r)) << " ";
        return s.trim();
    };

    p.setStep (0, 0, makeStep (60, 0x40, { Fx::controlChange, 0x4a, 0x10 }));
    p.setStep (0, 1, makeStep (120, 0x7f));
    p.setStep (0, 2, makeStep (5, 0x7f));
    p.setStep (0, 4, makeStep (Step::noteOff, 0));
    p.setStep (3, 0, makeStep (64, 0x7f));
    const auto before = p.getSnapshot();

    for (int i = 0; i < 4; ++i)               // from the cursor (row 0, track 1): extend down to rows 0..4
        editor.keyPressed (juce::KeyPress (juce::KeyPress::downKey, juce::ModifierKeys (juce::ModifierKeys::shiftModifier), 0));
    for (int i = 0; i < Pattern::numTracks - 1; ++i)   // and right to all tracks (Cmd+A selects one track only)
        editor.keyPressed (juce::KeyPress (juce::KeyPress::rightKey, juce::ModifierKeys (juce::ModifierKeys::shiftModifier), 0));

    check (editor.transposeWithText ("+12").isEmpty(), "\"+12\" accepted");
    check (p.getStep (0, 0).note == 72 && p.getStep (0, 1).note == 127 && p.getStep (0, 2).note == 17
             && p.getStep (3, 0).note == 76, "+12: C-3 -> C-4, 120 clamped to 127, 5 -> 17 (" + notes (0) + ")");
    check (p.getStep (0, 3).isEmpty() && p.getStep (0, 4).isNoteOff(), "empty step and note-off untouched");
    check (p.getStep (0, 0).velocity == 0x40 && p.getStep (0, 0).fx[0].command == Fx::controlChange, "velocity / FX kept");

    check (editor.transposeWithText ("-24").isEmpty(), "\"-24\" accepted");
    check (p.getStep (0, 0).note == 48 && p.getStep (0, 1).note == 103 && p.getStep (0, 2).note == 0,
           "-24: 72 -> 48, 127 -> 103, 17 clamped to 0 (" + notes (0) + ")");

    check (editor.transposeWithText ("abc").isNotEmpty() && editor.transposeWithText ("").isNotEmpty()
             && editor.transposeWithText ("1.5").isNotEmpty(), "bad text rejected");
    check (editor.transposeWithText (" 7 ").isEmpty() && p.getStep (0, 0).note == 55, "\" 7 \" = +7");

    editor.keyPressed (juce::KeyPress ('Z', juce::ModifierKeys (juce::ModifierKeys::commandModifier), 0));
    editor.keyPressed (juce::KeyPress ('Z', juce::ModifierKeys (juce::ModifierKeys::commandModifier), 0));
    editor.keyPressed (juce::KeyPress ('Z', juce::ModifierKeys (juce::ModifierKeys::commandModifier), 0));
    check (p.getSnapshot() == before, "3 undos restore the original notes (" + notes (0) + ")");

    log << (ok ? "TRANSPOSE TEST PASSED" : "TRANSPOSE TEST FAILED") << "\n";
    std::cout << log;
    txt.replaceWithText (log);
    return ok;
}

/** Fade: a linear MIN..MAX ramp down the selected rows, per track. Velocity changes notes only;
    FX1 / FX2 change the slot's value wherever it holds a command (also on empty rows); bad text
    rejected; each fade is one undo step. */
inline bool runFadeTest (TrackerEngine& engine, const juce::File& txt)
{
    engine.resetToDefaults();
    MainComponent mc (engine);
    auto& editor = mc.getPatternEditor();
    auto& p = engine.getPattern();

    juce::String log;
    bool ok = true;

    auto check = [&] (bool condition, const juce::String& what)
    {
        log << (condition ? "  ok      " : "  FAILED  ") << what << "\n";
        ok = ok && condition;
    };

    using FT = PatternEditor::FadeTarget;
    const FxSlot cc { Fx::controlChange, 0x4a, 0x00 };

    p.setStep (0, 0, makeStep (60, 0x7f, cc));
    p.setStep (0, 1, makeStep (62, 0x7f));
    p.setStep (0, 2, makeStep (Step::empty, 0, cc));       // FX only, no note
    p.setStep (0, 3, makeStep (64, 0x7f, {}, cc));         // FX in slot 2 only
    p.setStep (0, 4, makeStep (Step::noteOff, 0));
    p.setStep (3, 0, makeStep (67, 0x7f));
    const auto before = p.getSnapshot();

    for (int i = 0; i < 4; ++i)               // from the cursor (row 0, track 1): extend down to rows 0..4
        editor.keyPressed (juce::KeyPress (juce::KeyPress::downKey, juce::ModifierKeys (juce::ModifierKeys::shiftModifier), 0));
    for (int i = 0; i < Pattern::numTracks - 1; ++i)   // and right to all tracks (Cmd+A selects one track only)
        editor.keyPressed (juce::KeyPress (juce::KeyPress::rightKey, juce::ModifierKeys (juce::ModifierKeys::shiftModifier), 0));

    // Velocity fade in 00..40 over 5 rows: 00 10 20 30 40
    editor.openFadePromptAsync (true, FT::velocity, {});
    check (editor.fadeWithText ("00 40").isEmpty(), "\"00 40\" accepted");
    check (p.getStep (0, 0).velocity == 0x00 && p.getStep (0, 1).velocity == 0x10 && p.getStep (0, 3).velocity == 0x30,
           "velocity fade in: rows 0/1/3 = 00/10/30");
    check (p.getStep (3, 0).velocity == 0x00, "every selected track faded (track 4 row 0 = 00)");
    check (p.getStep (0, 2).isEmpty() && p.getStep (0, 2).velocity == 0 && p.getStep (0, 4).isNoteOff(),
           "empty step and note-off untouched");
    check (p.getStep (0, 0).fx[0].value == 0x00 && p.getStep (0, 0).note == 60, "velocity fade leaves notes / FX alone");

    // FX1 fade out 10..70: row 0 = 70, row 2 = 40; row 3 has no FX1 command
    editor.openFadePromptAsync (false, FT::fx1, {});
    check (editor.fadeWithText ("10,70").isEmpty(), "\"10,70\" accepted");
    check (p.getStep (0, 0).fx[0].value == 0x70 && p.getStep (0, 2).fx[0].value == 0x40,
           "FX1 fade out: row 0 = 70, row 2 (FX on an empty row) = 40");
    check (p.getStep (0, 3).fx[0].isEmpty() && p.getStep (0, 1).fx[0].isEmpty(), "rows without an FX1 command untouched");
    check (p.getStep (0, 0).velocity == 0x00, "FX fade leaves velocity alone");

    // FX2 fade in 00..7F: row 3 = 5F (0.75 * 7F = 95.25)
    editor.openFadePromptAsync (true, FT::fx2, {});
    check (editor.fadeWithText ("0 7f").isEmpty() && p.getStep (0, 3).fx[1].value == 0x5f
             && p.getStep (0, 3).fx[1].command == Fx::controlChange, "FX2 fade in: row 3 = 5F, command kept");

    check (editor.fadeWithText ("80 10").isNotEmpty() && editor.fadeWithText ("10").isNotEmpty()
             && editor.fadeWithText ("xy 10").isNotEmpty() && editor.fadeWithText ("").isNotEmpty(),
           "bad text rejected (over 7F, one value, not hex, empty)");

    // FX1 with a command: "C1B 01 7F" writes C 1B on every selected row (also rows 1, 3, 4)
    editor.openFadePromptAsync (true, FT::fx1, {});
    check (editor.fadeWithText ("c1b 01 7f").isEmpty(), "\"c1b 01 7f\" accepted");
    bool allWritten = true;
    for (int r = 0; r < 5; ++r)
        allWritten = allWritten && p.getStep (0, r).fx[0].command == Fx::controlChange && p.getStep (0, r).fx[0].index == 0x1b;
    check (allWritten && p.getStep (3, 4).fx[0].command == Fx::controlChange, "C 1B written on every row of every selected track");
    check (p.getStep (0, 0).fx[0].value == 0x01 && p.getStep (0, 4).fx[0].value == 0x7f && p.getStep (0, 2).fx[0].value == 0x40,
           "values ramp 01 .. 40 .. 7F");
    check (p.getStep (0, 1).isNote() && p.getStep (0, 2).isEmpty() && p.getStep (0, 4).isNoteOff() && p.getStep (0, 3).fx[1].command == Fx::controlChange,
           "notes and the other FX slot untouched");

    // FX2 out with "Y -- 10 7F" (tracker spelling, no index), and the 4-token form
    editor.openFadePromptAsync (false, FT::fx2, {});
    check (editor.fadeWithText ("Y -- 10 7F").isEmpty() && p.getStep (0, 0).fx[1].command == Fx::probability
             && p.getStep (0, 0).fx[1].value == 0x7f && p.getStep (0, 4).fx[1].value == 0x10,
           "\"Y -- 10 7F\": Y 7F .. 10 in FX2 (got " + juce::String::charToString (p.getStep (0, 0).fx[1].command)
             + " " + juce::String::toHexString (p.getStep (0, 0).fx[1].value) + " .. " + juce::String::toHexString (p.getStep (0, 4).fx[1].value) + ")");
    check (editor.fadeWithText ("V 04 00 20").isEmpty() && p.getStep (0, 1).fx[1].command == Fx::vibrato
             && p.getStep (0, 1).fx[1].index == 0x04, "\"V 04 00 20\" (command, index separate) accepted");
    check (editor.fadeWithText ("C 01 7F").isNotEmpty() && editor.fadeWithText ("Y1B 01 7F").isNotEmpty()
             && editor.fadeWithText ("Q1B 01 7F").isNotEmpty() && editor.fadeWithText ("C80 01 7F").isNotEmpty(),
           "rejected: C without index, Y with index, unknown command, index over 7F");

    editor.openFadePromptAsync (true, FT::velocity, {});
    check (editor.fadeWithText ("C1B 01 7F").isNotEmpty(), "velocity fade takes no command");

    for (int i = 0; i < 6; ++i)
        editor.keyPressed (juce::KeyPress ('Z', juce::ModifierKeys (juce::ModifierKeys::commandModifier), 0));
    check (p.getSnapshot() == before, "6 undos restore the original pattern");

    log << (ok ? "FADE TEST PASSED" : "FADE TEST FAILED") << "\n";
    std::cout << log;
    txt.replaceWithText (log);
    return ok;
}

//==============================================================================
/** Scale lock: Scales::quantise snaps to the nearest scale note (ties down, clamped 0..127);
    typed keys and MIDI IN notes are written snapped; chromatic leaves them alone; slice keys
    tracks are not affected; the scale is saved / restored with the editor state. */
inline bool runScaleTest (TrackerEngine& engine, const juce::File& txt)
{
    engine.resetToDefaults();
    MainComponent mc (engine);
    auto& editor = mc.getPatternEditor();
    auto& p = engine.getPattern();

    juce::String log;
    bool ok = true;

    auto check = [&] (bool condition, const juce::String& what)
    {
        log << (condition ? "  ok      " : "  FAILED  ") << what << "\n";
        ok = ok && condition;
    };

    // table sanity: ascending degrees from 0, below 12, unique names
    bool tableOk = true;
    for (int i = 0; i < Scales::numScales(); ++i)
    {
        const auto& s = Scales::get (i);
        tableOk = tableOk && ! s.degrees.empty() && s.degrees.front() == 0 && Scales::indexOf (s.name) == i;
        for (size_t d = 1; d < s.degrees.size(); ++d)
            tableOk = tableOk && s.degrees[d] > s.degrees[d - 1] && s.degrees[d] < 12;
    }
    check (tableOk, juce::String (Scales::numScales()) + " scales: degrees ascending from 0, names unique");

    const int major = Scales::indexOf ("Ionian (Major)"), hira = Scales::indexOf ("Hirajoshi"), dorian = Scales::indexOf ("Dorian");
    check (major > 0 && hira > 0 && dorian > 0, "Ionian / Hirajoshi / Dorian found");
    check (Scales::quantise (61, major, 0) == 60 && Scales::quantise (63, major, 0) == 62 && Scales::quantise (66, major, 0) == 65
             && Scales::quantise (64, major, 0) == 64, "C major: C# -> C, D# -> D, F# -> F (ties down), E stays");
    // C hirajoshi = C D Eb G Ab: E -> Eb, F -> G (G is 2 away, Eb 2 away: tie down -> Eb), F# -> G, B -> C
    check (Scales::quantise (64, hira, 0) == 63 && Scales::quantise (65, hira, 0) == 63 && Scales::quantise (66, hira, 0) == 67
             && Scales::quantise (71, hira, 0) == 72, "C hirajoshi: E -> Eb, F -> Eb, F# -> G, B -> C");
    check (Scales::quantise (63, major, 2) == 62 && Scales::quantise (60, major, 2) == 59 && Scales::quantise (61, major, 2) == 61,
           "D major: D# -> D, C -> B (ties down), C# stays");
    check (Scales::quantise (200, Scales::chromatic, 0) == 127 && Scales::quantise (-5, major, 0) == 0
             && Scales::quantise (127, major, 1) == 126, "clamped to 0..127");

    // Typed keys (octave 3: A = C-3 = 60, W = C#3, E = D#3)
    editor.setScale (major, 0);
    editor.setEditMode (true);
    editor.keyPressed (juce::KeyPress ('w', {}, 'w'));
    editor.releaseNoteKey (true);
    editor.keyPressed (juce::KeyPress ('e', {}, 'e'));
    editor.releaseNoteKey (true);
    check (p.getStep (0, 0).note == 60 && p.getStep (0, 1).note == 62, "C major, typed W (C#3) -> C-3, E (D#3) -> D-3 ("
             + NoteNames::toString (p.getStep (0, 0)) + " " + NoteNames::toString (p.getStep (0, 1)) + ")");

    // MIDI IN: snapped, written, and the note off of the played key releases it
    editor.midiNoteOn (66, 100);
    editor.midiNoteOn (65, 100);   // F# and F both sound F: releasing one keeps it held
    editor.midiNoteOff (66);
    editor.midiNoteOff (65);
    check (p.getStep (0, 2).note == 65 && p.getStep (0, 3).note == 65, "MIDI F#3 -> F-3 written");

    editor.setScale (Scales::chromatic, 0);
    editor.midiNoteOn (61, 100);
    editor.midiNoteOff (61);
    check (p.getStep (0, 4).note == 61, "chromatic: C#3 stays");
    check (editor.describeScale() == "OFF", "chromatic shows OFF");

    editor.setScale (dorian, 14);
    check (editor.getScaleRoot() == 2 && editor.describeScale() == "D DORIAN", "root wraps (14 -> D), \"D DORIAN\"");

    // Saved with the project's editor state
    const auto file = txt.getSiblingFile ("scaletest.ltproj");
    check (mc.writeProjectFile (file).isEmpty(), "project written");
    editor.setScale (Scales::chromatic, 0);
    check (mc.loadProjectFile (file).error.isEmpty() && editor.getScale() == dorian && editor.getScaleRoot() == 2,
           "scale restored from the project (" + editor.describeScale() + ")");
    file.deleteFile();

    log << (ok ? "SCALE TEST PASSED" : "SCALE TEST FAILED") << "\n";
    std::cout << log;
    txt.replaceWithText (log);
    return ok;
}

/** --midiexporttest: File > Export MIDI (pattern list parsing, 8 tracks, timing, repetitions). */
inline bool runMidiExportTest (TrackerEngine& engine, const juce::File& txt)
{
    engine.resetToDefaults();
    juce::String log;
    bool ok = true;

    auto check = [&] (bool condition, const juce::String& what)
    {
        log << (condition ? "  ok      " : "  FAILED  ") << what << "\n";
        ok = ok && condition;
    };

    std::vector<int> list;
    check (MidiExport::parsePatternList ("A01 B03,A02x2 C01-C03", list).isEmpty()
             && list == std::vector<int> { 0, 18, 1, 1, 32, 33, 34 }, "pattern list: names, repeats, ranges");
    check (MidiExport::parsePatternList ("A01 Z99", list).isNotEmpty() && MidiExport::parsePatternList ("", list).isNotEmpty(),
           "bad names / empty list rejected");

    engine.setBpm (120);
    auto& a = engine.getPattern (0);
    auto& b = engine.getPattern (1);
    a.setLength (16);
    b.setLength (8);
    a.setStep (0, 0, makeStep (60, 0x60));
    a.setStep (0, 4, makeStep (64, 0x50));              // ends the first note
    a.setStep (0, 8, makeStep (Step::noteOff, 0));
    a.setStep (7, 2, makeStep (72, 0x7f, { Fx::controlChange, 0x4a, 0x10 }));
    b.setStep (3, 0, makeStep (48, 0x40));

    const auto file = txt.withFileExtension ("mid");
    check (MidiExport::write (engine, { 0, 1, 0, 1 }, file).isEmpty() && file.existsAsFile(), "file written");

    juce::MidiFile mf;
    juce::FileInputStream in (file);
    check (! in.failedToOpen() && mf.readFrom (in), "file reads back");
    check (mf.getNumTracks() == 9 && mf.getTimeFormat() == MidiExport::ticksPerQuarter, "conductor + 8 tracks, 960 PPQ");

    if (mf.getNumTracks() == 9)
    {
        auto* t1 = mf.getTrack (1);
        std::vector<std::pair<int, int>> ons;   // tick, note
        int offs = 0;

        for (int i = 0; i < t1->getNumEvents(); ++i)
        {
            auto& m = t1->getEventPointer (i)->message;
            if (m.isNoteOn())  ons.push_back ({ static_cast<int> (m.getTimeStamp()), m.getNoteNumber() });
            if (m.isNoteOff()) ++offs;
        }

        // pattern A twice (16 rows each) + B twice (8 rows): 2 x (60 at row 0, 64 at row 4)
        check (ons.size() == 4 && ons[0] == std::make_pair (0, 60) && ons[1] == std::make_pair (4 * MidiExport::ticksPerRow, 64)
                 && ons[2] == std::make_pair (24 * MidiExport::ticksPerRow, 60), "track 1: notes at the right ticks");
        check (offs == 4, "track 1: every note ends (" + juce::String (offs) + " note-offs)");

        int channel8Notes = 0, ccs = 0;
        auto* t8 = mf.getTrack (8);

        for (int i = 0; i < t8->getNumEvents(); ++i)
        {
            auto& m = t8->getEventPointer (i)->message;
            if (m.isNoteOn() && m.getChannel() == 8)  ++channel8Notes;
            if (m.isController() && m.getControllerNumber() == 0x4a && m.getChannel() == 8) ++ccs;
        }

        check (channel8Notes == 2 && ccs == 2, "track 8 on MIDI channel 8: notes + CC");
    }

    txt.replaceWithText (log);
    return ok;
}

inline bool runDuplicateTest (TrackerEngine& engine, const juce::File& txt)
{
    engine.resetToDefaults();
    MainComponent mc (engine);
    auto& editor = mc.getPatternEditor();
    auto& p = engine.getPattern();

    juce::String log;
    bool ok = true;

    auto check = [&] (bool condition, const juce::String& what)
    {
        log << (condition ? "  ok      " : "  FAILED  ") << what << "\n";
        ok = ok && condition;
    };

    // same call as the DUPLICATE button
    auto duplicate = [&] { editor.performUndoable ([&] { p.duplicate(); }, engine.getCurrentPattern()); };

    p.setLength (32);
    p.setStep (0, 0, makeStep (60, 0x40, { Fx::controlChange, 0x4a, 0x10 }));
    p.setStep (2, 31, makeStep (Step::noteOff, 0));
    p.setStep (7, 17, makeStep (72, 0x7f));
    const auto before = p.getSnapshot();

    duplicate();
    check (p.getLength() == 64, "32 rows -> 64 (" + juce::String (p.getLength()) + ")");
    bool same = true;
    for (int t = 0; t < Pattern::numTracks; ++t)
        for (int r = 0; r < 32; ++r)
            same = same && p.getStep (t, r).pack() == p.getStep (t, r + 32).pack();
    check (same && p.getStep (0, 32).note == 60 && p.getStep (0, 32).fx[0].command == Fx::controlChange
             && p.getStep (2, 63).isNoteOff() && p.getStep (7, 49).note == 72, "rows 32-63 = copy of rows 0-31 (notes, FX, note-offs)");

    duplicate();
    duplicate();
    check (p.getLength() == 256 && p.getStep (7, 241).note == 72, "64 -> 128 -> 256");
    check (! p.duplicate() && p.getLength() == 256, "full pattern: no change");

    p.setLength (200);
    p.setStep (1, 199, makeStep (50, 0x7f));
    check (p.duplicate() && p.getLength() == 256 && p.getStep (0, 200).note == 60 && p.getStep (1, 255).isEmpty(),
           "200 rows: capped at 256, only the rows that fit are copied");

    p.restore (before);
    duplicate();
    editor.keyPressed (juce::KeyPress ('Z', juce::ModifierKeys (juce::ModifierKeys::commandModifier), 0));
    check (p.getSnapshot() == before, "undo restores the 32-row pattern");

    log << (ok ? "DUPLICATE TEST PASSED" : "DUPLICATE TEST FAILED") << "\n";
    std::cout << log;
    txt.replaceWithText (log);
    return ok;
}

/** --swingtest: per-pattern MPC swing (50 = straight .. 70). A stand-alone sequencer plays a
    pattern offline at 120 BPM: odd rows come (2 * swing - 100) % of a row late, D delays add
    on top, even rows stay put. Also: clamping, undo, clipboard, project round trip, MIDI export. */
inline bool runSwingTest (TrackerEngine& engine, const juce::File& txt)
{
    engine.resetToDefaults();
    MainComponent mc (engine);
    auto& editor = mc.getPatternEditor();

    juce::String log;
    bool ok = true;

    auto check = [&] (bool condition, const juce::String& what)
    {
        log << (condition ? "  ok      " : "  FAILED  ") << what << "\n";
        ok = ok && condition;
    };

    constexpr double sr = 48000.0, rowTime = 0.125, tickTime = rowTime / Fx::ticksPerRow;
    constexpr int block = 512;

    // Note-on times (seconds) of a stand-alone sequencer playing pattern 0 of `bank`
    auto noteOns = [&] (PatternBank& bank, double seconds)
    {
        std::vector<std::pair<double, int>> ons;
        auto plugin = engine.getEdit().getPluginCache().createNewPlugin (TrackerSequencerPlugin::xmlTypeName, {});
        juce::ReferenceCountedObjectPtr<TrackerSequencerPlugin> seq (dynamic_cast<TrackerSequencerPlugin*> (plugin.get()));

        if (seq == nullptr)
            return ons;

        seq->setPatternBank (&bank);
        seq->setTrackIndex (0);
        seq->setBpm (120.0);
        seq->setRowsPerBeat (4);
        seq->initialise ({ tracktion::TimePosition(), sr, block });
        juce::AudioBuffer<float> audio (2, block);

        for (juce::int64 s = 0; s < static_cast<juce::int64> (seconds * sr); s += block)
        {
            te::MidiMessageArray midi;
            const auto t0 = static_cast<double> (s) / sr;
            te::PluginRenderContext rc (&audio, 0, block, &midi, 0.0,
                                        { tracktion::TimePosition::fromSeconds (t0), tracktion::TimePosition::fromSeconds (static_cast<double> (s + block) / sr) },
                                        true, false, true, false);
            seq->applyToBuffer (rc);

            for (auto& m : midi)
                if (m.isNoteOn())
                    ons.push_back ({ t0 + m.getTimeStamp(), m.getNoteNumber() });
        }

        return ons;
    };

    auto near = [] (double a, double b) { return std::abs (a - b) < 1.0e-4; };

    // 1. Playback
    {
        PatternBank bank;
        auto& p = bank.get (0);
        p.setLength (8);

        for (int r = 0; r < 4; ++r)
            p.setStep (0, r, makeStep (60 + r, 0x60));

        p.setStep (0, 5, makeStep (65, 0x60, { Fx::noteDelay, 0, 2 }));

        auto ons = noteOns (bank, 0.9);
        check (ons.size() == 5 && near (ons[1].first, rowTime) && near (ons[3].first, 3 * rowTime),
               "50% = straight (row 1 at " + juce::String (ons.size() > 1 ? ons[1].first : -1.0, 4) + " s)");

        for (const int swing : { 66, 70 })
        {
            p.setSwing (swing);
            const double late = (2 * swing - 100) / 100.0 * rowTime;
            ons = noteOns (bank, 0.9);

            check (ons.size() == 5
                     && near (ons[0].first, 0.0) && near (ons[2].first, 2 * rowTime)
                     && near (ons[1].first, rowTime + late) && near (ons[3].first, 3 * rowTime + late)
                     && ons[1].second == 61 && ons[3].second == 63,
                   juce::String (swing) + "%: even rows on the grid, odd rows " + juce::String (late * 1000.0, 1) + " ms late (row 1 at "
                     + juce::String (ons.size() > 1 ? ons[1].first : -1.0, 4) + " s)");
            check (ons.size() == 5 && near (ons[4].first, 5 * rowTime + late + 2 * tickTime),
                   juce::String (swing) + "%: D02 on a swung row adds to the swing");
        }

        p.setSwing (90);
        check (p.getSwing() == Pattern::maxSwing, "swing clamped to 70% max");
        p.setSwing (10);
        check (p.getSwing() == Pattern::noSwing, "swing clamped to 50% min");
    }

    // 2. Undo (same call as the SWING box), clipboard, project round trip
    {
        auto& p = engine.getPattern();
        p.setStep (0, 0, makeStep (60, 0x60));
        const auto before = p.getSnapshot();
        editor.performUndoable ([&] { p.setSwing (62); }, engine.getCurrentPattern(), 2);
        editor.performUndoable ([&] { p.setSwing (64); }, engine.getCurrentPattern(), 2);
        check (p.getSwing() == 64 && p.getSnapshot() != before, "SWING edit changes the pattern");
        editor.keyPressed (juce::KeyPress ('Z', juce::ModifierKeys (juce::ModifierKeys::commandModifier), 0));
        check (p.getSwing() == Pattern::noSwing && p.getSnapshot() == before, "one undo restores straight timing (box drag = one step)");

        p.setSwing (67);
        const auto clip = p.toClipboardText();
        auto& other = engine.getPattern (5);
        check (other.pasteFromClipboardText (clip) && other.getSwing() == 67, "pattern copy / paste keeps the swing");
        check (other.pasteFromClipboardText (Pattern::clipboardHeaderPrefix + " 1 4\n0 0 0 0 0 0 0 0\n") && other.getSwing() == Pattern::noSwing,
               "old clipboard text (no swing) pastes straight");

        engine.getPattern (9).setSwing (58);   // an otherwise empty pattern: saved for its swing alone
        const auto state = ProjectFile::createState (engine, false);
        engine.resetToDefaults();
        check (engine.getPattern().getSwing() == Pattern::noSwing, "new project: no swing");
        check (ProjectFile::restoreState (engine, state).error.isEmpty() && engine.getPattern().getSwing() == 67
                 && engine.getPattern (9).getSwing() == 58 && engine.getPattern (1).getSwing() == Pattern::noSwing,
               "project round trip keeps each pattern's swing");
    }

    // 3. MIDI export: the odd rows come late there too
    {
        engine.resetToDefaults();
        engine.setBpm (120);
        auto& p = engine.getPattern (0);
        p.setLength (4);
        p.setSwing (70);
        p.setStep (0, 0, makeStep (60, 0x60));
        p.setStep (0, 1, makeStep (62, 0x60));

        const auto file = txt.withFileExtension ("mid");
        juce::MidiFile mf;
        std::vector<int> ticks;

        if (MidiExport::write (engine, { 0 }, file).isEmpty())
            if (juce::FileInputStream in (file); ! in.failedToOpen() && mf.readFrom (in) && mf.getNumTracks() > 1)
                for (int i = 0; i < mf.getTrack (1)->getNumEvents(); ++i)
                    if (auto& m = mf.getTrack (1)->getEventPointer (i)->message; m.isNoteOn())
                        ticks.push_back (static_cast<int> (m.getTimeStamp()));

        const int expected = MidiExport::ticksPerRow + MidiExport::ticksPerRow * 4 / 10;
        check (ticks == std::vector<int> { 0, expected }, "MIDI export: 70% puts row 1 at tick " + juce::String (expected)
                 + " (got " + (ticks.size() > 1 ? juce::String (ticks[1]) : juce::String ("-")) + ")");
        file.deleteFile();
    }

    engine.resetToDefaults();
    log << (ok ? "SWING TEST PASSED" : "SWING TEST FAILED") << "\n";
    std::cout << log;
    txt.replaceWithText (log);
    return ok;
}

//==============================================================================
/** The open popup-menu windows (top level first), and the item rows of one. */
inline juce::Array<juce::Component*> openMenuWindows()
{
    juce::Array<juce::Component*> windows;
    auto& desktop = juce::Desktop::getInstance();

    for (int i = 0; i < desktop.getNumComponents(); ++i)
        if (auto* c = desktop.getComponent (i); c->isVisible() && juce::String (typeid (*c).name()).contains ("MenuWindow"))
            windows.add (c);

    return windows;
}

inline juce::Array<juce::Component*> menuItemRows (juce::Component& window)
{
    juce::Array<juce::Component*> rows;

    for (auto* c : window.getChildren())
        if (juce::String (typeid (*c).name()).contains ("ItemComponent"))
            rows.add (c);

    std::sort (rows.begin(), rows.end(), [] (auto* a, auto* b) { return a->getY() < b->getY(); });
    return rows;
}

/** Real mouse moves (the cursor is warped; JUCE menus poll the mouse position) over the FX
    menu: hover a slot row, then move right into its submenu - it must stay open on every row. */
inline bool runMenuHoverTest (TrackerEngine& engine, const juce::File& txt)
{
    engine.resetToDefaults();
    MainComponent mc (engine);

    juce::String log;
    bool ok = true;

    auto check = [&] (bool condition, const juce::String& what)
    {
        log << (condition ? "  ok      " : "  FAILED  ") << what << "\n";
        ok = ok && condition;
    };

    auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    const auto oldMouse = juce::Desktop::getMousePosition();

    juce::Process::makeForegroundProcess();
    mc.addToDesktop (juce::ComponentPeer::windowHasTitleBar);
    mc.setVisible (true);
    mc.toFront (true);
    pump (500);

    juce::Button* fxButton = nullptr;

    for (auto* c : mc.getChildren())
        if (auto* b = dynamic_cast<juce::TextButton*> (c); b != nullptr && b->getButtonText().startsWith ("FX"))
            fxButton = b;

    check (fxButton != nullptr, "FX button found");

    if (fxButton == nullptr)
        return false;

    auto rowText = [] (juce::Component* row)
    {
        auto* h = row != nullptr ? row->getAccessibilityHandler() : nullptr;
        return h != nullptr ? h->getTitle() : juce::String ("?");
    };

    // Opens the menu, walks into the rows of `prefix` (one per level), then for every row of the
    // deepest menu that opens a submenu: hover it, glide sideways into the submenu, check it stays
    auto probe = [&] (const juce::String& name, std::function<void()> open, juce::StringArray prefix, int diagonal = 0)
    {
        for (int row = 0;; ++row)
        {
            // (menus close and open asynchronously: wait for it, and try the opening again if a
            // click landed while the last menu was still going away)
            for (int attempt = 0; attempt == 0 || (attempt < 3 && openMenuWindows().size() != 1); ++attempt)
            {
                juce::PopupMenu::dismissAllActiveMenus();

                for (int i = 0; i < 50 && ! openMenuWindows().isEmpty(); ++i)
                    pump (20);

                pump (200);
                open();

                for (int i = 0; i < 50 && openMenuWindows().size() != 1; ++i)
                    pump (20);

                pump (300);
            }

            juce::String path = name;
            bool walked = openMenuWindows().size() == 1;

            for (int level = 0; walked && level < prefix.size(); ++level)
            {
                auto windows = openMenuWindows();
                juce::Component* item = nullptr;

                for (auto* r : menuItemRows (*windows.getLast()))
                    if (item == nullptr && rowText (r).startsWith (prefix[level]))
                        item = r;

                walked = item != nullptr;

                if (walked)
                {
                    path << " > " << rowText (item);
                    juce::Desktop::setMousePosition (item->getScreenBounds().getCentre());
                    pump (400);
                    walked = openMenuWindows().size() == windows.size() + 1;
                }
            }

            if (! walked)
            {
                check (false, path + ": walked into the submenus");
                return;
            }

            auto windows = openMenuWindows();
            auto* menu = windows.getLast();
            auto rows = menuItemRows (*menu);

            if (row >= rows.size())
                return;

            auto* item = rows[row];
            const auto start = item->getScreenBounds().getCentre();
            juce::Desktop::setMousePosition (start);
            pump (400);

            if (openMenuWindows().size() != windows.size() + 1)
                continue;   // (no submenu on this row)

            auto* sub = openMenuWindows().getLast();

            if (! sub->getScreenBounds().getVerticalRange().contains (start.y))
                continue;   // (a submenu left over from before the jump, not this row's)
            const bool right = sub->getScreenX() > menu->getScreenX();
            const auto subArea = sub->getScreenBounds();
            auto target = juce::Point<int> (right ? subArea.getX() + 20 : subArea.getRight() - 20, start.y);

            if (diagonal)   // to the submenu's first row, along a curve (mostly sideways first, as a hand does)
                if (auto* first = menuItemRows (*sub)[0])
                    target.y = first->getScreenBounds().getCentreY();
            const int steps = juce::jmax (1, std::abs (target.x - start.x) / 4);
            juce::String trace = "menu " + menu->getScreenBounds().toString() + " row " + item->getScreenBounds().toString()
                                   + " sub " + subArea.toString();
            bool stayed = true;

            for (int s = 1; s <= steps && stayed; ++s)
            {
                const float t = static_cast<float> (s) / static_cast<float> (steps);
                const auto p = juce::Point<int> (start.x + juce::roundToInt (static_cast<float> (target.x - start.x) * t),
                                                 start.y + juce::roundToInt (static_cast<float> (target.y - start.y) * (diagonal == 1 ? t * t : diagonal == 2 ? std::sqrt (t) : t)));
                juce::Desktop::setMousePosition (p);
                pump (16);

                if (! openMenuWindows().contains (sub))
                {
                    stayed = false;
                    trace << "  closed at " << p.toString();
                }
            }

            pump (300);
            stayed = stayed && openMenuWindows().contains (sub);
            check (stayed, path + " > " + rowText (item) + (right ? " (right" : " (left") + (diagonal == 1 ? ", to its first row)" : diagonal == 2 ? ", to its first row, rising early)" : ")") + "  [" + trace + "]");
        }
    };

    auto openFx = [&] { juce::Desktop::setMousePosition (fxButton->getScreenBounds().getCentre()); pump (100); fxButton->triggerClick(); };
    auto openTrack = [&]
    {
        juce::Desktop::setMousePosition (mc.getScreenBounds().getTopLeft() + juce::Point<int> (120, 150));
        pump (100);
        if (mc.getPatternEditor().onTrackHeaderClicked != nullptr)
            mc.getPatternEditor().onTrackHeaderClicked (0);
    };

    for (auto pos : { juce::Point<int> (40, 60), juce::Point<int> (400, 300) })
    {
        mc.setTopLeftPosition (pos);
        pump (300);
        log << "window at " << pos.toString() << "\n";
        probe ("FX", openFx, {});
        probe ("FX", openFx, { "FX 4" });
        probe ("FX", openFx, { "FX 4", "Load effect" });
        probe ("TRACK", openTrack, {});
        probe ("TRACK", openTrack, { "Insert FX" });
        probe ("TRACK", openTrack, { "Insert FX", "FX 4" });
        for (int curve : { 1, 2 })
        {
            probe ("FX", openFx, {}, curve);
            probe ("TRACK", openTrack, {}, curve);
            probe ("TRACK", openTrack, { "Insert FX" }, curve);
            probe ("TRACK", openTrack, { "Insert FX", "FX 4" }, curve);
        }
    }

    juce::PopupMenu::dismissAllActiveMenus();
    pump (300);

    juce::Desktop::setMousePosition (oldMouse);
    mc.removeFromDesktop();
    txt.replaceWithText (log);
    return ok;
}

/** Fill > Expression...: the prompt opens in a real on-screen window and keeps the keyboard
    while the focus bounces around as it does when the context menu closes (another window
    takes the focus, then the pattern editor is refocused). Then "#(5 16 ) euclidean" is typed through the
    window's peer - the real key path - and must fill a Euclidean rhythm; a bad expression
    leaves the prompt open, ESC closes it. */
inline bool runFillTest (TrackerEngine& engine, const juce::File& txt)
{
    engine.resetToDefaults();
    MainComponent mc (engine);
    auto& editor = mc.getPatternEditor();

    juce::String log;
    bool ok = true;

    auto check = [&] (bool condition, const juce::String& what)
    {
        log << (condition ? "  ok      " : "  FAILED  ") << what << "\n";
        ok = ok && condition;
    };

    auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };

    juce::Process::makeForegroundProcess();
    mc.addToDesktop (juce::ComponentPeer::windowHasTitleBar);
    mc.setVisible (true);
    mc.toFront (true);
    pump (500);

    auto* peer = mc.getPeer();
    check (peer != nullptr, "window on screen");

    if (peer == nullptr)
        return false;

    auto type = [&] (const juce::String& text)
    {
        for (auto ch : text)
            peer->handleKeyPress (juce::KeyPress (static_cast<int> (ch), {}, ch));

        pump (50);
    };

    auto key = [&] (int code, juce::ModifierKeys mods = {}) { peer->handleKeyPress (juce::KeyPress (code, mods, 0)); pump (50); };

    auto focusInfo = [&]
    {
        auto* f = juce::Component::getCurrentlyFocusedComponent();
        return juce::String (" [window active: ") + (peer->isFocused() ? "yes" : "no") + ", focus: "
                 + (f == nullptr ? juce::String ("none") : f->getName().isNotEmpty() ? f->getName() : juce::String (typeid (*f).name())) + "]";
    };

    // Like the context menu: another window has the focus while the item callback runs,
    // then it goes away and the pattern editor is refocused
    auto openLikeTheMenu = [&]
    {
        juce::Component fakeMenu;
        fakeMenu.setSize (120, 80);
        fakeMenu.setWantsKeyboardFocus (true);
        fakeMenu.addToDesktop (0);
        fakeMenu.setVisible (true);
        fakeMenu.toFront (true);
        fakeMenu.grabKeyboardFocus();
        pump (100);

        editor.openFillPromptAsync ({ 200, 150 });
        pump (10);
        fakeMenu.removeFromDesktop();
        editor.grabKeyboardFocus();   // MainComponent::restorePatternFocus does this after menus
        pump (600);
    };

    editor.grabKeyboardFocus();
    key ('A', juce::ModifierKeys::commandModifier);   // select all rows
    auto& p = engine.getPattern();

    openLikeTheMenu();
    auto* prompt = editor.getFillPrompt();
    check (prompt != nullptr, "prompt open after the menu closed");
    check (prompt != nullptr && prompt->isTyping(), "prompt has the keyboard focus" + focusInfo());

    key ('A', juce::ModifierKeys::commandModifier);   // in the prompt: select its text
    type ("#(5 16 ) euclidean");
    check (prompt != nullptr && editor.getFillPrompt() == prompt && prompt->getText() == "#(5 16 ) euclidean",
           "typed text arrived: '" + (editor.getFillPrompt() != nullptr ? editor.getFillPrompt()->getText() : juce::String ("<closed>")) + "'");

    key (juce::KeyPress::returnKey);
    pump (200);
    check (editor.getFillPrompt() == nullptr, "RETURN applied and closed it");

    juce::String row0;
    bool euclid = true;
    const juce::String cycle = "x..x..x..x..x...";

    for (int r = 0; r < p.getLength(); ++r)
    {
        const bool hit = p.getStep (0, r).isNote();
        euclid = euclid && hit == (cycle[r % 16] == 'x');

        if (r < 32)
            row0 << (hit ? "x" : ".");
    }

    check (euclid && p.getLength() >= 16, "track 1 = E(5,16) repeated: " + row0);
    check (! p.getStep (7, 0).isNote() && ! p.getStep (7, 3).isNote(), "only the selected track filled (Cmd+A = cursor track)");

    // A bad expression keeps the prompt open and changes nothing; ESC closes it
    const auto before = p.getSnapshot();
    openLikeTheMenu();
    prompt = editor.getFillPrompt();
    check (prompt != nullptr && prompt->isTyping() && prompt->getText() == "#(5 16 ) euclidean",
           "reopens with the last expression, focused: '" + (prompt != nullptr ? prompt->getText() : juce::String ("<closed>")) + "'" + focusInfo());
    key ('A', juce::ModifierKeys::commandModifier);
    type ("#(5 16)");   // no message
    key (juce::KeyPress::returnKey);
    check (editor.getFillPrompt() != nullptr && p.getSnapshot() == before, "bad expression: prompt stays open, pattern unchanged");
    key (juce::KeyPress::escapeKey);
    pump (200);
    check (editor.getFillPrompt() == nullptr && editor.hasKeyboardFocus (false), "ESC closes it, focus back on the pattern" + focusInfo());

    // Coypu's asDirtNotes: the parser on its own...
    auto notesOf = [] (const std::string& text)
    {
        const auto r = FillExpression::parse (text);
        juce::String s;

        if (! r.ok())
            return "error: " + juce::String (r.error);

        for (auto n : r.notes)
            s << (n == FillExpression::rest ? juce::String ("~") : juce::String (n)) << " ";

        return s.trim();
    };

    const juce::String dirtExpected = "56 45 ~ 32 32 32 56 ~ ~ ~ ~ ~ ~ ~ ~ ~ ~ ~ ~ ~ ~ ~ ~ ~";
    check (notesOf ("'56 , 45 , ~ , 32*3 , 56/16 , ~*2' asDirtNotes") == dirtExpected,
           "asDirtNotes: " + notesOf ("'56 , 45 , ~ , 32*3 , 56/16 , ~*2' asDirtNotes"));
    check (notesOf ("56, 45, ~, 32*3, 56/16, ~*2") == dirtExpected, "bare dirt notes (no quotes / message)");
    check (notesOf ("'c4 , f#3 , Bb2 , cs5 , e , - , 0 3 * 2 , 7 / 2' asDirtNotes") == "60 54 46 73 64 ~ 0 3 0 3 7 ~",
           "note names, '-' rest, several notes per entry: " + notesOf ("'c4 , f#3 , Bb2 , cs5 , e , - , 0 3 * 2 , 7 / 2' asDirtNotes"));
    check (notesOf ("'56 , 200' asDirtNotes").startsWith ("error: Note 200"), "out of range note rejected");
    check (notesOf ("'56 , , 3' asDirtNotes").startsWith ("error: Empty entry"), "empty entry rejected");
    check (notesOf ("'56 , h2' asDirtNotes").startsWith ("error: Unknown note"), "unknown note rejected");
    check (notesOf ("'56' foo").startsWith ("error: doesNotUnderstand: #foo"), "unknown message on a string");
    check (notesOf ("'56 , 32*x' asDirtNotes").startsWith ("error: Expected a number"), "bad count rejected");

    // ...and typed into the prompt, filling the selection
    openLikeTheMenu();
    key ('A', juce::ModifierKeys::commandModifier);
    type ("'56 , 45 , ~ , 32*3 , 56/16 , ~*2' asDirtNotes");
    key (juce::KeyPress::returnKey);
    pump (200);
    check (editor.getFillPrompt() == nullptr, "asDirtNotes applied and closed the prompt");

    const auto cycleNotes = FillExpression::parse ("56, 45, ~, 32*3, 56/16, ~*2").notes;
    bool dirt = ! cycleNotes.empty();
    juce::String rows;

    for (int r = 0; r < p.getLength() && dirt; ++r)
    {
        const auto& st = p.getStep (0, r);
        const int want = cycleNotes[static_cast<size_t> (r) % cycleNotes.size()];
        dirt = want == FillExpression::rest ? st.isEmpty() : (st.isNote() && st.note == want && st.velocity == 127);

        if (r < 24)
            rows << (st.isNote() ? juce::String (st.note) : juce::String ("~")) << " ";
    }

    check (dirt && p.getLength() > static_cast<int> (cycleNotes.size()), "track 1 = the dirt notes repeated: " + rows.trim());

    mc.removeFromDesktop();

    log << (ok ? "FILL TEST PASSED" : "FILL TEST FAILED") << "\n";
    std::cout << log;
    txt.replaceWithText (log);
    return ok;
}

//==============================================================================
inline void runSliceTest (TrackerEngine& engine, const juce::File& dir)
{
    const double sr = 44100.0;
    juce::AudioBuffer<float> loop (1, static_cast<int> (sr * 2.0));
    loop.clear();
    juce::Random rng (1);
    std::vector<int> truth;

    // 8 hits at slightly irregular positions, hit k = 200 * (k + 1) Hz
    for (int k = 0; k < 8; ++k)
    {
        const int start = static_cast<int> (sr * (k * 0.24 + 0.011 * (k % 3)));
        const double hz = 200.0 * (k + 1);
        truth.push_back (start);

        for (int n = 0; n < static_cast<int> (sr * 0.2) && start + n < loop.getNumSamples(); ++n)
        {
            const double t = n / sr;
            const double env = std::exp (-t * 18.0);
            const double click = n < 200 ? (rng.nextFloat() * 2.0 - 1.0) * (1.0 - n / 200.0) * 0.5 : 0.0;
            loop.addSample (0, start + n, static_cast<float> (0.7 * env * std::sin (juce::MathConstants<double>::twoPi * hz * t) + click));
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
        p.setStep (0, k * 4, makeStep (60, 0x7f, { Fx::controlChange, static_cast<uint8_t> (SlicerSamplerPlugin::sliceSelectCC), static_cast<uint8_t> (7 - k) }));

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

    constexpr std::array<char, 4> keys { 'a', 'w', 's', 'k' };
    constexpr std::array<int, 4> expected { 0x00, 0x01, 0x02, 0x0c };
    bool ok = true;

    for (const char key : keys)
    {
        pe.keyPressed (juce::KeyPress (key, 0, static_cast<juce::juce_wchar> (key)));
        pe.keyStateChanged (false);
    }

    for (int i = 0; i < 4; ++i)
    {
        const auto s = engine.getPattern().getStep (0, i);
        const auto* f = s.findFx (Fx::controlChange);
        const bool rowOk = s.note == TrackerEngine::rootNote && f != nullptr
                            && f->index == SlicerSamplerPlugin::sliceSelectCC && f->value == expected[static_cast<size_t> (i)];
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
        juce::AudioBuffer<float> b (static_cast<int> (reader->numChannels), static_cast<int> (reader->lengthInSamples));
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
        b.setSize (static_cast<int> (reader->numChannels), static_cast<int> (reader->lengthInSamples));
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

/** Cmajor as shipped: the engine in the app itself loads (not one installed on this machine), the
    startup scan put every bundled patch in the instrument / FX menus, all of them build, and TX81Z
    is heard in an offline render. */
inline bool runCmajorTest (TrackerEngine& engine, const juce::File& outTxt)
{
    juce::StringArray report;
    bool ok = true;

    auto check = [&] (bool condition, const juce::String& what)
    {
        report.add ((condition ? "ok    " : "FAIL  ") + what);
        std::cout << report[report.size() - 1] << std::endl;
        ok = ok && condition;
        return condition;
    };

    auto finish = [&]
    {
        report.add (ok ? "cmajortest PASSED" : "cmajortest FAILED");
        std::cout << report[report.size() - 1] << std::endl;
        outTxt.replaceWithText (report.joinIntoString ("\n") + "\n");
        return ok;
    };

    constexpr int buildTimeoutMs = 120000;   // CI machines are slow

    if (! check (cmajor::isAvailable(), "engine loaded" + (cmajor::isAvailable() ? " (" + cmajor::getVersion() + ")"
                                                                                 : ": " + cmajor::getUnavailableReason())))
        return finish();

    const auto runtime = cmajor::getRuntimeFile();
    const auto appFolder = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
   #if JUCE_MAC
    check (runtime.isAChildOf (appFolder.getParentDirectory()), "it is the bundled one: " + runtime.getFullPathName());
   #else
    check (runtime.getParentDirectory() == appFolder, "it is the bundled one: " + runtime.getFullPathName());
   #endif

    // --- every bundled patch was found by the startup scan and is offered in the menus
    const auto manifests = cmajor::getBundledPatchesFolder().findChildFiles (juce::File::findFiles, true, "*.cmajorpatch");
    const auto known = engine.getEngine().getPluginManager().knownPluginList.getTypes();
    const auto instruments = engine.getAvailableInstruments();
    const auto effects = engine.getAvailableEffects();
    juce::Array<juce::PluginDescription> bundled;
    std::optional<juce::PluginDescription> tx81z;

    check (! manifests.isEmpty(), juce::String (manifests.size()) + " patches bundled");

    for (const auto& manifest : manifests)
    {
        const auto found = std::find_if (known.begin(), known.end(), [&manifest] (const auto& d)
        {
            return cmajor::isPatch (d) && cmajor::getPatchFile (d) == manifest;
        });

        if (! check (found != known.end(), manifest.getFileName() + " scanned"))
            continue;

        const auto& menu = found->isInstrument ? instruments : effects;
        const bool offered = std::any_of (menu.begin(), menu.end(), [&found] (const auto& d)
        {
            return cmajor::isPatch (d) && d.name == found->name;
        });

        check (offered, found->name + (found->isInstrument ? " in the instrument menu" : " in the FX menu"));
        bundled.add (*found);

        if (manifest.getFileName() == "TX81Z.cmajorpatch")
            tx81z = *found;
    }

    // --- TX81Z plays
    if (check (tx81z.has_value(), "TX81Z is bundled"))
    {
        fillDemoPattern (engine.getPattern());

        for (int t = 0; t < 3; ++t)
        {
            const auto error = engine.loadInstrument (t, *tx81z);
            check (error.isEmpty(), "TX81Z on track " + juce::String (t + 1) + (error.isEmpty() ? juce::String() : ": " + error));

            if (auto* p = engine.getInstrument (t))
                check (cmajor::waitUntilPlayable (*p, buildTimeoutMs), "built");
        }

        const auto wav = outTxt.withFileExtension ("wav");
        wav.deleteFile();
        const bool rendered = ok && engine.renderToFile (wav, 4.0);

        if (check (rendered, "render"))
        {
            const auto audio = readWav (wav);
            const auto peak = audio.getMagnitude (0, audio.getNumSamples());
            check (peak > 0.001f, "TX81Z is audible (peak " + juce::String (peak, 4) + ")");
        }
    }

    // --- all the others build too
    for (const auto& d : bundled)
    {
        const auto error = d.isInstrument ? engine.loadInstrument (0, d) : engine.loadEffect (0, 0, d);
        auto* p = d.isInstrument ? engine.getInstrument (0) : engine.getEffect (0, 0);

        check (error.isEmpty() && p != nullptr && cmajor::waitUntilPlayable (*p, buildTimeoutMs),
               d.name + " builds" + (error.isEmpty() ? juce::String() : ": " + error));
    }

    return finish();
}

/** Live notes (typed / MIDI IN) on a Cmajor instrument, with real playback and the plugin window: they must
    sound stopped and playing, without LIVE REC, whether or not the plugin window is (or was) open.
    The levels are read at the track's scope tap; the master is turned down. */
inline bool runLivePluginTest (TrackerEngine& engine, const juce::File& txt)
{
    engine.resetToDefaults();
    engine.setMasterGainDb (TrackerEngine::minGainDb);

    juce::String log;
    bool ok = true;
    int skipped = 0;

    auto check = [&] (bool condition, const juce::String& what)
    {
        log << (condition ? "  ok      " : "  FAILED  ") << what << "\n";
        ok = ok && condition;
    };

    auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };

    MainComponent mc (engine);
    auto& editor = mc.getPatternEditor();
    juce::Process::makeForegroundProcess();
    mc.addToDesktop (juce::ComponentPeer::windowHasTitleBar);
    mc.setVisible (true);
    mc.toFront (true);
    pump (500);
    editor.grabKeyboardFocus();
    editor.setEditMode (false);   // (on by default: the notes would be written, and play along)

    const auto patch = cmajor::getBundledPatchesFolder().getChildFile ("TX81Z/TX81Z.cmajorpatch");
    const auto desc = scanFirstPlugin (engine, patch, true);
    check (desc.has_value(), "TX81Z patch found");
    pump (500);

    auto contextActive = [&] { return engine.getEdit().getTransport().isPlayContextActive(); };

    auto focusInfo = [&]
    {
        auto* f = juce::Component::getCurrentlyFocusedComponent();
        return juce::String (" [main window active: ") + (mc.getPeer()->isFocused() ? "yes" : "no")
                 + ", pattern focus: " + (editor.hasKeyboardFocus (true) ? "yes" : "no")
                 + ", focus: " + (f == nullptr ? "none" : typeid (*f).name())
                 + ", app in front: " + (juce::Process::isForegroundProcess() ? "yes" : "no")
                 + ", context: " + (contextActive() ? "yes" : "no") + "]";
    };

    // Plays a note the way MIDI IN does; the level is the loudest scope sample while it is held
    auto playNote = [&] (int track, int note)
    {
        pump (900);   // the previous note's release
        editor.setCursorTrack (track);
        editor.midiNoteOn (note, 110);
        float peak = 0;

        for (int i = 0; i < 8; ++i)
        {
            pump (50);
            std::array<float, 1024> samples {};
            engine.getScopeTap (track)->getLatest (samples.data(), static_cast<int> (samples.size()));

            for (auto s : samples)
                peak = std::max (peak, std::abs (s));
        }

        editor.midiNoteOff (note);
        return peak;
    };

    // Types A (= C) into whichever window has the keyboard
    auto expectTyped = [&] (int track, const juce::String& when)
    {
        pump (900);

        // No window has the keyboard while another app is in front: nothing to test then
        if (! juce::Process::isForegroundProcess())
        {
            log << "  SKIPPED typed key, track " << (track + 1) << ", " << when << " (app not in front)\n";
            ++skipped;
            return;
        }

        const auto info = focusInfo();
        auto* focused = juce::Component::getCurrentlyFocusedComponent();
        auto* peer = focused != nullptr ? focused->getPeer() : nullptr;
        float peak = 0;

        if (peer != nullptr)
            peer->handleKeyPress (juce::KeyPress ('a', {}, 'a'));

        for (int i = 0; i < 8; ++i)
        {
            pump (50);
            std::array<float, 1024> samples {};
            engine.getScopeTap (track)->getLatest (samples.data(), static_cast<int> (samples.size()));

            for (auto s : samples)
                peak = std::max (peak, std::abs (s));
        }

        if (peer != nullptr && juce::ComponentPeer::isValidPeer (peer))
            peer->handleKeyUpOrDown (false);

        check (peak > 0.005f, "typed key, track " + juce::String (track + 1) + ", " + when + ": " + juce::String (peak, 3) + info);
    };

    auto clickButton = [&] (const juce::String& text)
    {
        for (auto* child : mc.getChildren())
            if (auto* button = dynamic_cast<juce::Button*> (child); button != nullptr && button->getButtonText() == text)
            {
                button->triggerClick();
                pump (100);
                return;
            }

        check (false, "button " + text + " found");
    };

    auto expectSound = [&] (int track, const juce::String& when)
    {
        juce::String levels;
        bool all = true;

        for (int note : { 60, 64, 60 })
        {
            const auto peak = playNote (track, note);
            levels << " " << juce::String (peak, 3);
            all = all && peak > 0.005f;
        }

        check (all, "track " + juce::String (track + 1) + ", " + when + ":" + levels + focusInfo());
    };

    expectTyped (0, "sampler track, before loading");

    if (desc.has_value())
    {
        for (int track : { 0, 2 })
        {
            editor.setCursorTrack (track);

            // Like picking it in the menu: load, open the window, then the menu hands the focus back
            check (engine.loadInstrument (track, *desc).isEmpty(), "loaded on track " + juce::String (track + 1));
            engine.showInstrumentEditor (track);
            editor.grabKeyboardFocus();
            check (cmajor::waitUntilPlayable (*engine.getInstrument (track)), "patch built" + focusInfo());
            pump (3000);
            log << "  info    settled" << focusInfo() << "\n";

            expectTyped (track, "stopped, window just opened");
            engine.play (0);
            expectTyped (track, "playing, window just opened");
            clickButton ("PLAY");
            check (editor.hasKeyboardFocus (true), "PLAY gives the keyboard back to the pattern" + focusInfo());
            expectTyped (track, "PLAY clicked");
            engine.showInstrumentEditor (track);
            expectTyped (track, "playing, plugin window brought to the front");
            clickButton ("STOP");
            check (editor.hasKeyboardFocus (true), "STOP gives the keyboard back to the pattern" + focusInfo());
            expectSound (track, "stopped");
            engine.play (0);
            expectSound (track, "playing");
            editor.setLiveArmed (true);
            expectSound (track, "playing, LIVE REC");
            editor.setLiveArmed (false);
            engine.getPattern().clear();
            engine.getInstrument (track)->windowState->closeWindowExplicitly();
            expectSound (track, "playing, window closed");
            engine.showInstrumentEditor (track);
            expectSound (track, "playing, window opened again");
            engine.stop();
            expectSound (track, "stopped again");
            engine.getInstrument (track)->windowState->closeWindowExplicitly();
        }

        // Play pressed while the patch is still compiling
        check (engine.loadInstrument (4, *desc).isEmpty(), "loaded on track 5");
        engine.showInstrumentEditor (4);
        engine.play (0);
        check (cmajor::waitUntilPlayable (*engine.getInstrument (4)), "patch built while playing" + focusInfo());
        pump (2000);
        check (engine.isPlaying(), "still playing after the build");
        expectSound (4, "played during the build");
        engine.stop();
    }

    mc.removeFromDesktop();

    if (skipped > 0)
        log << "  " << skipped << " typed key checks skipped: run it with the app left in front\n";

    log << (ok ? "LIVE PLUGIN TEST PASSED\n" : "LIVE PLUGIN TEST FAILED\n");
    txt.replaceWithText (log);
    std::cout << log << std::endl;
    return ok;
}

/** Mono policy: every track is stereo. A mono-output instrument (default: the bundled TX81Z
    Cmajor patch, which has a single audio output) must come out centred - L == R, neither
    silent - not left-only; and the mixer pan must still place it (hard left -> right silent). */
inline bool runMonoTest (TrackerEngine& engine, const juce::File& outWav, juce::File instrumentFile)
{
    if (instrumentFile == juce::File())
        instrumentFile = lt::cmajor::getBundledPatchesFolder()
                             .getChildFile ("TX81Z/TX81Z.cmajorpatch");

    const auto instrument = scanFirstPlugin (engine, instrumentFile, true);

    if (! instrument)
    {
        std::cout << "monotest FAILED: no instrument found in " << instrumentFile.getFullPathName() << std::endl;
        return false;
    }

    std::cout << "instrument: " << instrument->name << " (" << instrument->pluginFormatName << ")" << std::endl;
    fillDemoPattern (engine.getPattern());

    for (int t = 0; t < 3; ++t)
        if (auto error = engine.loadInstrument (t, *instrument); error.isNotEmpty())
        {
            std::cout << "monotest FAILED: load on track " << (t + 1) << ": " << error << std::endl;
            return false;
        }

    bool ok = true;
    auto check = [&] (bool cond, const juce::String& what)
    {
        std::cout << (cond ? "  ok    " : "  FAIL  ") << what << std::endl;
        ok = ok && cond;
    };

    struct Levels { float rmsL = 0, rmsR = 0, maxDiff = 0; };

    auto render = [&] (const juce::File& f) -> std::optional<Levels>
    {
        if (! engine.renderToFile (f, 4.0))
            return std::nullopt;

        const auto b = readWav (f);

        if (b.getNumChannels() < 2 || b.getNumSamples() == 0)
            return std::nullopt;

        Levels l { b.getRMSLevel (0, 0, b.getNumSamples()), b.getRMSLevel (1, 0, b.getNumSamples()) };

        for (int i = 0; i < b.getNumSamples(); ++i)
            l.maxDiff = std::max (l.maxDiff, std::abs (b.getSample (0, i) - b.getSample (1, i)));

        return l;
    };

    // --- centred
    const auto centre = render (outWav);
    check (centre.has_value(), "stereo render");

    if (! centre)
        return false;

    std::cout << "  centre: rms L " << centre->rmsL << "  R " << centre->rmsR << "  max |L-R| " << centre->maxDiff << std::endl;
    check (centre->rmsL > 0.001f, "left not silent");
    check (centre->rmsR > 0.001f, "right not silent");
    check (centre->maxDiff < 1.0e-4f, "L == R (mono centred)");

    // --- hard left on the mixer: the pan still places the mono source
    for (int t = 0; t < 3; ++t)
        engine.setChannelPan (t, -1.0f);

    const auto left = render (outWav.getSiblingFile (outWav.getFileNameWithoutExtension() + "-left.wav"));

    for (int t = 0; t < 3; ++t)
        engine.setChannelPan (t, 0.0f);

    check (left.has_value(), "hard-left render");

    if (left)
    {
        std::cout << "  hard left: rms L " << left->rmsL << "  R " << left->rmsR << std::endl;
        check (left->rmsL > 0.001f && left->rmsR < left->rmsL * 0.01f, "pan hard left -> right (almost) silent");
    }

    std::cout << (ok ? "monotest passed" : "monotest FAILED") << std::endl;
    return ok;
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

    auto check = [&] (const char* what)
    {
        auto* list = engine.getEffect (0, 0)->getOwnerList();
        const int instrumentIndex = list->indexOf (engine.getInstrument (0));
        const int fx1Index = list->indexOf (engine.getEffect (0, 0));
        const int fx3Index = list->indexOf (engine.getEffect (0, 2));
        const bool ok = instrumentIndex >= 0 && instrumentIndex < fx1Index && fx1Index < fx3Index;

        std::cout << "order " << what << ": " << (ok ? "ok" : "FAILED") << std::endl;
        orderOk = orderOk && ok;
    };

    // (no range-for over a braced list of juce::String temporaries here: it crashes MSVC 14.44, C1001)
    const auto loadedOk = [] (const juce::String& error)
    {
        if (error.isNotEmpty())
            std::cout << "fxtest FAILED: " << error << std::endl;

        return error.isEmpty();
    };

    if (! loadedOk (engine.loadInstrument (0, *instrument))
         || ! loadedOk (engine.loadEffect (0, 2, *fx))
         || ! loadedOk (engine.loadEffect (0, 0, *fx)))
        return false;

    check ("after loading FX 3 then FX 1");
    engine.loadInstrument (0, *instrument);
    check ("after replacing the instrument");
    engine.removeEffect (0, 2);
    orderOk = orderOk && engine.getNumEffects (0) == 1;

    for (int t = 1; t < 3; ++t)
        if (! loadedOk (engine.loadInstrument (t, *instrument)) || ! loadedOk (engine.loadEffect (t, 0, *fx)))
            return false;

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
            energy += static_cast<double> (wet.getSample (c, i)) * wet.getSample (c, i);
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
        juce::AudioBuffer<float> b (2, static_cast<int> (sr * 0.5));

        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double t = i / sr, env = std::exp (-t * 6.0);
            b.setSample (0, i, static_cast<float> (0.6 * env * std::sin (juce::MathConstants<double>::twoPi * 110.0 * t)));
            b.setSample (1, i, static_cast<float> (0.5 * env * std::sin (juce::MathConstants<double>::twoPi * 165.0 * t)));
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

/** Loads an existing project (e.g. one saved by an app copy at another path, with patches bundled
    there): every saved plugin comes back, Cmajor patches point at manifests that exist, and the
    render isn't silent. */
inline bool runProjectLoadTest (TrackerEngine& engine, const juce::File& projectFile, const juce::File& outWav)
{
    bool ok = true;

    auto check = [&ok] (bool cond, const juce::String& what)
    {
        std::cout << (cond ? "  ok      " : "  FAILED  ") << what << std::endl;
        ok = ok && cond;
    };

    MainComponent mc (engine);
    const auto result = mc.loadProjectFile (projectFile);
    check (result.error.isEmpty(), "load " + projectFile.getFullPathName() + (result.error.isNotEmpty() ? ": " + result.error : juce::String()));

    for (const auto& w : result.warnings)
        std::cout << "  warning " << w << std::endl;

    check (result.warnings.isEmpty(), "no warnings");

    juce::ValueTree saved;
    ProjectFile::readFile (projectFile, saved);

    std::function<int (const juce::ValueTree&)> countSaved = [&countSaved] (const juce::ValueTree& t)
    {
        int n = t.hasType ("PLUGIN") ? 1 : 0;

        for (const auto& child : t)
            n += countSaved (child);

        return n;
    };

    int loaded = 0;

    for (int ch = 0; ch < TrackerEngine::numChannels; ++ch)
    {
        std::vector<te::ExternalPlugin*> plugins { engine.getInstrument (ch) };

        for (int slot = 0; slot < TrackerEngine::maxEffects; ++slot)
            plugins.push_back (engine.getEffect (ch, slot));

        for (auto* p : plugins)
        {
            if (p == nullptr)
                continue;

            ++loaded;

            if (cmajor::isPatch (p->desc))
            {
                const auto patch = cmajor::getPatchFile (p->desc);
                check (patch.existsAsFile() && cmajor::waitUntilPlayable (*p),
                       "track " + juce::String (ch + 1) + ": " + p->getName() + " plays from " + patch.getFullPathName());
            }
        }
    }

    check (loaded == countSaved (saved), juce::String (loaded) + " of " + juce::String (countSaved (saved)) + " saved plugins loaded");

    check (engine.renderToFile (outWav, 4.0), "render " + outWav.getFullPathName());
    const auto audio = readWav (outWav);
    check (audio.getNumSamples() > 0 && audio.getMagnitude (0, audio.getNumSamples()) > 0.001f,
           "render not silent (peak " + juce::String (audio.getMagnitude (0, audio.getNumSamples()), 4) + ")");

    std::cout << "projectload " << (ok ? "PASSED" : "FAILED") << std::endl;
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

    if (cmajor::isPatch (plugin->desc))
        check (cmajor::waitUntilPlayable (*plugin), "patch built");   // (its parameters appear then)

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
             && mappings[1].cc == 0x51, "getCcMappings: 2, sorted, A remapped (" + juce::String (static_cast<int> (mappings.size())) + ")");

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

    if (plugin != nullptr && cmajor::isPatch (plugin->desc))
    {
        // Its mappings wait for the build; a save made meanwhile must still have them
        const auto early = ProjectFile::createState (engine, true).getChildWithName ("Channels").getChild (0)
                               .getChildWithName ("Instrument").getChildWithName ("CCMap");
        check (early.isEquivalentTo (savedMap), "saving while the patch builds keeps the mappings");
        check (cmajor::waitUntilPlayable (*plugin), "restored patch built");

        for (int i = 0; i < 50 && ! engine.getPendingCcMappings (*plugin).empty(); ++i)
            juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
    }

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

    // --- parameters with few values: equal zones, each value reached, lowest first
    if (plugin != nullptr)
    {
        for (auto* param : plugin->getAudioPluginInstance()->getParameters())
        {
            const int numSteps = param->getNumSteps();

            if (numSteps < 2 || numSteps > 127 || ! TrackerEngine::isMappableParameter (*plugin->getAudioPluginInstance(), *param))
                continue;

            const CcMap map ({ { 0x50, te::ExternalPlugin::Ptr (plugin), param->getParameterIndex() } });
            bool zonesOk = true;

            for (int v = 0; v < 128; ++v)
            {
                map.apply (0x50, v);
                const auto expected = static_cast<float> (v * numSteps / 128) / static_cast<float> (numSteps - 1);
                zonesOk = zonesOk && std::abs (param->getValue() - expected) < 0.01f;
            }

            check (zonesOk, param->getName (64) + ": " + juce::String (numSteps) + " values in equal zones");
        }

        for (auto* param : plugin->getAudioPluginInstance()->getParameters())
        {
            if (plugin->getName() != "QuattroSynth" || param->getName (64) != "Waveform")
                continue;

            check (engine.addCcMapping (*plugin, param->getParameterIndex(), 0x53).isEmpty(), "map Waveform -> CC 53");
            juce::StringArray shown;

            for (const int v : { 0x00, 0x1f, 0x20, 0x40, 0x5f, 0x60, 0x7f })
                shown.add (engine.describeMappedCc (0, 0x53, v).fromLastOccurrenceOf ("= ", false, false));

            check (shown.joinIntoString (" ") == "0 0 1 2 2 3 3", "C 53 00/1F/20/40/5F/60/7F shown as Waveform = " + shown.joinIntoString (" "));
            check (engine.describeMappedCc (1, 0x53, 0).isEmpty(), "nothing shown on another track");
        }
    }

    // --- mappings go with their plugin
    engine.loadInstrument (0, *desc);
    check (engine.getCcMappings (*engine.getInstrument (0)).empty(), "a replaced instrument has no mappings");

    std::cout << "cctest " << (ok ? "PASSED" : "FAILED") << std::endl;
    return ok;
}

//==============================================================================
/** Mixer: track faders / pan and the master fader change the render by the right amount, MIXER
    strip clicks (M, S, Cmd-S, fader, double-click), an optional effect on master FX slot 1 (wet
    differs from bypassed), project round trip, live meters (master at -INF, so it's silent), and a
    snapshot of the MIXER view (<out.png>). */
inline bool runMixerTest (TrackerEngine& engine, const juce::File& png, const juce::File& fxFile)
{
    bool ok = true;
    auto check = [&ok] (bool cond, const juce::String& what)
    {
        std::cout << (cond ? "  ok      " : "  FAILED  ") << what << std::endl;
        ok = ok && cond;
    };

    fillDemoPattern (engine.getPattern());
    const auto dir = png.getParentDirectory();
    const auto base = png.getFileNameWithoutExtension();

    auto render = [&] (const juce::String& name)
    {
        const auto f = dir.getChildFile (base + "_" + name + ".wav");
        engine.renderToFile (f, 2.0);
        return readWav (f);
    };

    auto rms = [] (const juce::AudioBuffer<float>& b, int channel = -1)
    {
        double sum = 0.0;
        int count = 0;

        for (int c = 0; c < b.getNumChannels(); ++c)
        {
            if (channel >= 0 && c != channel)
                continue;

            for (int s = 0; s < b.getNumSamples(); ++s)
                sum += static_cast<double> (b.getSample (c, s)) * b.getSample (c, s);

            count += b.getNumSamples();
        }

        return count > 0 ? static_cast<float> (std::sqrt (sum / count)) : 0.0f;
    };

    check (std::abs (engine.getMasterGainDb() - TrackerEngine::defaultMasterGainDb) < 0.01f,
           "master starts at " + juce::String (engine.getMasterGainDb(), 2) + " dB");
    check (std::abs (engine.getChannelGainDb (0)) < 0.01f && std::abs (engine.getChannelPan (0)) < 0.001f, "tracks start at 0 dB, centre");

    // --- levels
    const auto dry = render ("ref");
    const float ref = rms (dry);
    check (ref > 0.001f, "reference render isn't silent (rms " + juce::String (ref, 4) + ")");

    for (int i = 0; i < TrackerEngine::numChannels; ++i)
        engine.setChannelGainDb (i, -12.0f);

    const float down12 = rms (render ("tracks-12")) / ref;
    check (std::abs (down12 - 0.2512f) < 0.02f, "all tracks -12 dB -> x" + juce::String (down12, 4) + " (expect 0.2512)");

    for (int i = 0; i < TrackerEngine::numChannels; ++i)
        engine.setChannelGainDb (i, 0.0f);

    engine.setMasterGainDb (TrackerEngine::defaultMasterGainDb - 6.0f);
    const float down6 = rms (render ("master-6")) / ref;
    check (std::abs (down6 - 0.5012f) < 0.03f, "master 6 dB down -> x" + juce::String (down6, 4) + " (expect 0.5012)");
    engine.setMasterGainDb (TrackerEngine::defaultMasterGainDb);

    // --- pan: track 1 alone, hard left
    engine.setSoloed (0, true);
    engine.setChannelPan (0, -1.0f);
    const auto left = render ("panL");
    engine.setChannelPan (0, 0.0f);
    engine.setSoloed (0, false);

    if (left.getNumChannels() >= 2)
    {
        const float l = rms (left, 0), r = rms (left, 1);
        check (l > 0.001f && r < l * 0.05f, "pan hard left: L rms " + juce::String (l, 4) + ", R rms " + juce::String (r, 5));
    }
    else
    {
        check (false, "render is stereo");
    }

    // --- MIXER strip clicks
    MixerView mv (engine);
    mv.setSize (1400, 560);
    int selected = -1;
    mv.onSelectTrack = [&] (int t) { selected = t; mv.setSelectedTrack (t); };

    auto mouse = [&mv] (juce::Point<int> p, juce::ModifierKeys mods = {}, std::optional<juce::Point<int>> downAt = {})
    {
        const auto pos = p.toFloat();
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), pos, mods.withFlags (juce::ModifierKeys::leftButtonModifier),
                                 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &mv, &mv, now, downAt.value_or (p).toFloat(), now, 1, false);
    };
    auto click = [&] (juce::Rectangle<int> r, juce::ModifierKeys mods = {})
    {
        mv.mouseDown (mouse (r.getCentre(), mods));
        mv.mouseUp (mouse (r.getCentre(), mods));
    };

    for (int i = 0; i < MixerView::numStrips; ++i)
    {
        const auto& s = mv.getStrip (i);
        check (! s.bounds.isEmpty() && s.fader.getHeight() > 100 && ! s.fader.intersects (s.meter) && ! s.mute.intersects (s.solo)
                 && s.bounds.contains (s.fader) && s.bounds.contains (s.solo) && s.bounds.contains (s.slots.back()),
               "strip " + juce::String (i + 1) + " layout (fader height " + juce::String (s.fader.getHeight()) + ")");
    }

    click (mv.getStrip (3).mute);
    check (engine.isMuted (3) && selected == 3, "click M mutes track 4 (and selects it)");
    click (mv.getStrip (3).mute);
    check (! engine.isMuted (3), "click M again unmutes it");
    click (mv.getStrip (1).solo);
    click (mv.getStrip (2).solo);
    check (engine.isSoloed (1) && engine.isSoloed (2), "click S solos tracks 2 and 3");
    click (mv.getStrip (5).solo, juce::ModifierKeys::commandModifier);
    check (engine.isSoloed (5) && ! engine.isSoloed (1) && ! engine.isSoloed (2), "Cmd-click S = solo track 6 only");
    click (mv.getStrip (5).solo, juce::ModifierKeys::commandModifier);
    check (! engine.isAnySoloed(), "Cmd-click again clears the solo");

    // fader: click near the top jumps there, drag down lowers it, double-click = 0 dB
    {
        const auto fader = mv.getStrip (0).fader;
        const auto top = juce::Point<int> (fader.getCentreX(), fader.getY() + 14);
        mv.mouseDown (mouse (top));
        mv.mouseUp (mouse (top));
        const float atTop = engine.getChannelGainDb (0);
        check (atTop > 5.0f, "click at the top of the fader -> " + juce::String (atTop, 2) + " dB");

        const auto cap = mv.getStrip (0).fader.getCentre().withY (top.y);   // the cap is under the pointer now
        mv.mouseDown (mouse (cap));
        mv.mouseDrag (mouse (cap.translated (0, 80), {}, cap));
        mv.mouseUp (mouse (cap.translated (0, 80), {}, cap));
        const float dragged = engine.getChannelGainDb (0);
        check (dragged < atTop - 3.0f && dragged > -40.0f, "drag the cap down 80 px -> " + juce::String (dragged, 2) + " dB");

        mv.mouseDoubleClick (mouse (fader.getCentre()));
        check (std::abs (engine.getChannelGainDb (0)) < 0.01f, "double-click resets the fader to 0 dB");

        const auto masterFader = mv.getStrip (MixerView::master).fader;
        mv.mouseDown (mouse ({ masterFader.getCentreX(), masterFader.getBottom() - 3 }));
        mv.mouseUp (mouse ({ masterFader.getCentreX(), masterFader.getBottom() - 3 }));
        check (engine.getMasterGainDb() < -60.0f, "click at the bottom of the master fader -> " + juce::String (engine.getMasterGainDb(), 1) + " dB");
        mv.mouseDoubleClick (mouse (masterFader.getCentre()));
        check (std::abs (engine.getMasterGainDb()) < 0.01f, "double-click resets the master to 0 dB");
        engine.setMasterGainDb (TrackerEngine::defaultMasterGainDb);
    }

    // pan mini fader: click beside the cap jumps there, drag moves it, near the middle snaps, double-click = centre
    {
        const auto pan = mv.getStrip (4).pan;
        const auto leftEnd = juce::Point<int> (pan.getX() + 2, pan.getCentreY());
        mv.mouseDown (mouse (leftEnd));
        mv.mouseUp (mouse (leftEnd));
        check (engine.getChannelPan (4) < -0.99f, "click at the left end of the pan fader -> " + juce::String (engine.getChannelPan (4), 2));

        const auto quarter = leftEnd.translated (pan.getWidth() / 4, 0);
        mv.mouseDown (mouse (leftEnd));
        mv.mouseDrag (mouse (quarter, {}, leftEnd));
        mv.mouseUp (mouse (quarter, {}, leftEnd));
        const float dragged = engine.getChannelPan (4);
        check (dragged > -0.6f && dragged < -0.3f, "drag the pan cap right by a quarter -> " + juce::String (dragged, 2));

        const auto nearCentre = pan.getCentre().translated (1, 0);
        mv.mouseDown (mouse (nearCentre));
        mv.mouseUp (mouse (nearCentre));
        check (juce::exactlyEqual (engine.getChannelPan (4), 0.0f), "click next to the middle snaps to the centre");

        engine.setChannelPan (4, 0.7f);
        mv.mouseDoubleClick (mouse (pan.getCentre()));
        check (juce::exactlyEqual (engine.getChannelPan (4), 0.0f), "double-click resets the pan to the centre");
    }

    // keys: Up = +1 dB on the selected track, Right = next track, M = mute
    mv.setSelectedTrack (2);
    mv.keyPressed (juce::KeyPress (juce::KeyPress::upKey));
    mv.keyPressed (juce::KeyPress (juce::KeyPress::upKey));
    check (std::abs (engine.getChannelGainDb (2) - 2.0f) < 0.01f, "Up Up on track 3 -> +2 dB");
    mv.keyPressed (juce::KeyPress (juce::KeyPress::rightKey));
    mv.keyPressed (juce::KeyPress ('m', {}, 'm'));
    check (selected == 3 && engine.isMuted (3), "Right then M mutes track 4");
    engine.setMuted (3, false);
    engine.setChannelGainDb (2, 0.0f);

    // --- master FX (optional)
    juce::String fxName;

    if (fxFile != juce::File())
    {
        if (const auto fx = scanFirstPlugin (engine, fxFile, false))
        {
            check (engine.loadMasterEffect (0, *fx).isEmpty() && engine.getNumMasterEffects() == 1, "load " + fx->name + " on master FX 1");
            fxName = fx->name;

            // click a loaded slot = its editor, right-click / an empty slot = the slot's menu
            {
                int menus = 0, menuSlot = -1;
                mv.onEffectsMenu = [&] (int, int slot, juce::Rectangle<int>) { ++menus; menuSlot = slot; };
                const auto& slots = mv.getStrip (MixerView::master).slots;
                auto& window = *engine.getMasterEffect (0)->windowState;

                click (slots[0], juce::ModifierKeys::rightButtonModifier);
                check (menus == 1 && menuSlot == 0 && ! window.isWindowShowing(), "right-click on a loaded slot opens its menu");
                click (slots[1]);
                check (menus == 2 && menuSlot == 1, "click on an empty slot opens its menu");
                click (slots[0]);
                check (menus == 2 && window.isWindowShowing(), "click on a loaded slot opens the effect's editor");
                window.closeWindowExplicitly();
                mv.onEffectsMenu = nullptr;
            }

            const auto wet = render ("masterfx");
            engine.setMasterEffectBypassed (0, true);
            const auto bypassed = render ("masterfx_bypassed");
            engine.setMasterEffectBypassed (0, false);

            float diff = 0.0f, diffDry = 0.0f;
            const int n = juce::jmin (wet.getNumSamples(), bypassed.getNumSamples(), dry.getNumSamples());

            for (int c = 0; c < juce::jmin (wet.getNumChannels(), bypassed.getNumChannels(), dry.getNumChannels()); ++c)
                for (int s = 0; s < n; ++s)
                {
                    diff = juce::jmax (diff, std::abs (wet.getSample (c, s) - bypassed.getSample (c, s)));
                    diffDry = juce::jmax (diffDry, std::abs (bypassed.getSample (c, s) - dry.getSample (c, s)));
                }

            check (diff > 0.01f, "master FX changes the render (max diff " + juce::String (diff, 3) + ")");
            check (diffDry < 1.0e-4f, "bypassed master FX == no FX (max diff " + juce::String (diffDry, 6) + ")");
        }
        else
        {
            check (false, "no effect found in " + fxFile.getFullPathName());
        }
    }

    // --- project round trip
    engine.setChannelGainDb (1, -7.5f);
    engine.setChannelPan (1, 0.4f);
    engine.setChannelGainDb (6, TrackerEngine::minGainDb);
    engine.setMasterGainDb (-1.5f);

    if (fxName.isNotEmpty())
        engine.setMasterEffectBypassed (0, true);

    const auto state = ProjectFile::createState (engine, true);
    engine.resetToDefaults();
    check (std::abs (engine.getChannelGainDb (1)) < 0.01f && std::abs (engine.getChannelPan (1)) < 0.001f
             && std::abs (engine.getMasterGainDb() - TrackerEngine::defaultMasterGainDb) < 0.01f && engine.getNumMasterEffects() == 0,
           "reset puts the mixer back to defaults");

    const auto loaded = ProjectFile::restoreState (engine, state);
    check (loaded.error.isEmpty() && loaded.warnings.isEmpty(), "project restored " + loaded.warnings.joinIntoString ("; "));
    check (std::abs (engine.getChannelGainDb (1) + 7.5f) < 0.01f && std::abs (engine.getChannelPan (1) - 0.4f) < 0.001f
             && engine.getChannelGainDb (6) < -99.0f && std::abs (engine.getMasterGainDb() + 1.5f) < 0.01f,
           "gains, pan and master restored (" + juce::String (engine.getChannelGainDb (1), 2) + " dB, pan "
             + juce::String (engine.getChannelPan (1), 2) + ", master " + juce::String (engine.getMasterGainDb(), 2) + ")");

    if (fxName.isNotEmpty())
        check (engine.getMasterEffect (0) != nullptr && engine.getMasterEffect (0)->getName() == fxName && engine.isMasterEffectBypassed (0),
               "master FX 1 restored (bypassed)");

    // --- live meters: play with the master at -INF (silent), the track meters are post-fader
    {
        MainComponent mc (engine);
        mc.setSize (1400, 760);
        mc.showMixer (true);
        check (mc.getMixerView().isVisible() && ! mc.getPatternEditor().isVisible() && ! mc.getSliceEditor().isVisible(),
               "showMixer swaps the pattern for the mixer");

        fillDemoPattern (engine.getPattern());
        const float savedMaster = engine.getMasterGainDb();
        engine.setMasterGainDb (TrackerEngine::minGainDb);
        // (the audio device list gets rebuilt shortly after startup, which can stop a transport started too early)
        juce::MessageManager::getInstance()->runDispatchLoopUntil (1000);
        engine.play();

        for (int k = 0; k < 20 && engine.getPlayingRow() < 0; ++k)
            juce::MessageManager::getInstance()->runDispatchLoopUntil (100);

        float peak = TrackerEngine::minGainDb, masterPeak = TrackerEngine::minGainDb;

        for (int k = 0; k < 8; ++k)
        {
            juce::MessageManager::getInstance()->runDispatchLoopUntil (150);

            for (int t = 0; t < 2; ++t)
                peak = juce::jmax (peak, engine.getAndClearLevels (t).first);

            const auto m = engine.getAndClearLevels (-1);
            masterPeak = juce::jmax (masterPeak, m.first, m.second);
        }

        const std::pair<float, float> masterLevels { masterPeak, masterPeak };
        auto* device = engine.getEngine().getDeviceManager().deviceManager.getCurrentAudioDevice();
        std::cout << "  info    audio device: " << (device != nullptr ? device->getName() + (device->isPlaying() ? " (running)" : " (stopped)") : juce::String ("none"))
                  << ", playing row " << engine.getPlayingRow() << std::endl;
        std::cout << "  info    live track 1-2 meter peak " << juce::String (peak, 1) << " dB, master (at -INF) "
                  << juce::String (juce::jmax (masterLevels.first, masterLevels.second), 1)
                  << " dB" << std::endl;

        // (only with a working audio device: CI runners have none, and a null/dummy device doesn't pull audio)
        const bool realDevice = device != nullptr && device->isPlaying()
                                  && ! device->getTypeName().containsIgnoreCase ("null")
                                  && ! device->getTypeName().containsIgnoreCase ("dummy");

        if (engine.getPlayingRow() >= 0 && realDevice)
            check (peak > -40.0f && juce::jmax (masterLevels.first, masterLevels.second) < -90.0f,
                   "live: track meters move, master meter is post-fader (silent at -INF)");
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);   // the view's meters too
        writePng (mc, png);
        engine.stop();
        engine.setMasterGainDb (savedMaster);

        mc.showMixer (false);
        check (mc.getPatternEditor().isVisible() && ! mc.getMixerView().isVisible(), "and back");
    }

    std::cout << (ok ? "MIXER TEST PASSED " : "MIXER TEST FAILED ") << png.getFullPathName() << std::endl;
    return ok;
}

//==============================================================================
/** Mute / solo: header M / S clicks (plain and Cmd = exclusive), audibility, the render honours
    solo (solo track 1 == mute tracks 2-8), project round trip; writes a UI snapshot (<out.png>)
    and the solo render next to it. */
inline bool runMuteSoloTest (TrackerEngine& engine, const juce::File& png)
{
    bool ok = true;
    auto check = [&ok] (bool cond, const juce::String& what)
    {
        std::cout << (cond ? "  ok      " : "  FAILED  ") << what << std::endl;
        ok = ok && cond;
    };

    fillDemoPattern (engine.getPattern());

    MainComponent mc (engine);
    PatternEditor pe (engine);
    pe.setSize (1600, 600);

    auto click = [&pe] (juce::Rectangle<int> r, juce::ModifierKeys mods = {})
    {
        const auto pos = r.getCentre().toFloat();
        const auto now = juce::Time::getCurrentTime();
        pe.mouseDown (juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), pos, mods.withFlags (juce::ModifierKeys::leftButtonModifier),
                                        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &pe, &pe, now, pos, now, 1, false));
    };

    // --- header buttons
    check (! pe.getMuteButton (0).intersects (pe.getSoloButton (0))
             && ! pe.getSoloButton (0).intersects (pe.getPluginUIButton (0)), "M / S / UI buttons don't overlap");

    click (pe.getMuteButton (1));
    check (engine.isMuted (1) && ! engine.isAudible (1), "click M mutes track 2");
    click (pe.getMuteButton (1));
    check (! engine.isMuted (1) && engine.isAudible (1), "click M again unmutes it");

    click (pe.getSoloButton (0));
    check (engine.isSoloed (0) && engine.isAudible (0) && ! engine.isAudible (1) && ! engine.isAudible (7),
           "click S solos track 1 (others silent)");
    click (pe.getSoloButton (2));
    check (engine.isSoloed (0) && engine.isSoloed (2) && engine.isAudible (2) && ! engine.isAudible (1), "S on track 3 adds to the solo");

    click (pe.getSoloButton (1), juce::ModifierKeys::commandModifier);
    check (engine.isSoloed (1) && ! engine.isSoloed (0) && ! engine.isSoloed (2), "Cmd-click S = solo track 2 only");
    click (pe.getSoloButton (1), juce::ModifierKeys::commandModifier);
    check (! engine.isAnySoloed() && engine.isAudible (0), "Cmd-click again clears the solo");

    engine.setSoloed (0, true);
    engine.setMuted (0, true);
    check (! engine.isAudible (0), "muted beats soloed");
    engine.setMuted (0, false);

    // --- the render honours solo: solo 1 == tracks 2-8 muted
    const auto dir = png.getParentDirectory();
    const auto soloWav = dir.getChildFile (png.getFileNameWithoutExtension() + "_solo.wav");
    const auto muteWav = dir.getChildFile (png.getFileNameWithoutExtension() + "_mute.wav");
    const auto fullWav = dir.getChildFile (png.getFileNameWithoutExtension() + "_solo2.wav");

    check (engine.renderToFile (soloWav, 2.0), "render with track 1 soloed");
    engine.setSoloed (0, false);

    for (int i = 1; i < TrackerEngine::numChannels; ++i)
        engine.setMuted (i, true);

    check (engine.renderToFile (muteWav, 2.0), "render with tracks 2-8 muted");

    for (int i = 1; i < TrackerEngine::numChannels; ++i)
        engine.setMuted (i, false);

    engine.setSoloed (1, true);
    check (engine.renderToFile (fullWav, 2.0), "render with track 2 soloed");
    engine.setSoloed (1, false);

    const auto solo = readWav (soloWav), muted = readWav (muteWav), full = readWav (fullWav);
    const int n = juce::jmin (solo.getNumSamples(), muted.getNumSamples(), full.getNumSamples());
    float diffMute = 0.0f, diffFull = 0.0f;

    for (int c = 0; c < juce::jmin (solo.getNumChannels(), muted.getNumChannels(), full.getNumChannels()); ++c)
        for (int s = 0; s < n; ++s)
        {
            diffMute = juce::jmax (diffMute, std::abs (solo.getSample (c, s) - muted.getSample (c, s)));
            diffFull = juce::jmax (diffFull, std::abs (solo.getSample (c, s) - full.getSample (c, s)));
        }

    check (n > 0 && solo.getMagnitude (0, n) > 0.01f, "solo render isn't silent (peak " + juce::String (solo.getMagnitude (0, n), 3) + ")");
    check (diffMute < 1.0e-4f, "solo render == other tracks muted (max diff " + juce::String (diffMute, 6) + ")");
    check (full.getMagnitude (0, n) > 0.01f, "track 2 solo render isn't silent (peak " + juce::String (full.getMagnitude (0, n), 3) + ")");
    check (diffFull > 0.01f, "track 1 solo differs from track 2 solo (max diff " + juce::String (diffFull, 3) + ")");

    // --- project round trip
    engine.setSoloed (2, true);
    engine.setMuted (5, true);
    const auto state = ProjectFile::createState (engine, true);
    engine.resetToDefaults();
    check (! engine.isAnySoloed() && ! engine.isMuted (5), "reset clears mutes and solos");
    ProjectFile::restoreState (engine, state);
    check (engine.isSoloed (2) && ! engine.isSoloed (0) && engine.isMuted (5), "solo + mute restored from the project");

    // Snapshot: track 3 soloed, track 6 muted (others dimmed)
    fillDemoPattern (engine.getPattern());
    writePng (mc, png);

    engine.setSoloed (2, false);
    engine.setMuted (5, false);

    std::cout << "mutesolotest " << (ok ? "PASSED" : "FAILED") << std::endl;
    return ok;
}

//==============================================================================
/** Mute / solo belong to the pattern: a stand-alone sequencer silences / un-silences its track
    exactly on the row where the next pattern (with other mutes / solos) starts, and a live M stops
    the sounding note; the scope tap fades the audio from where the gate changed. M / S clicks are
    undo steps, copy / paste and the project file keep each pattern's mutes, old projects (mute /
    solo on the channel) load into every pattern, and a render of a pattern with every track muted
    is silent. Writes <out.txt>. */
inline bool runPatternMuteTest (TrackerEngine& engine, const juce::File& txt)
{
    engine.resetToDefaults();

    juce::String log;
    bool ok = true;

    auto check = [&] (bool condition, const juce::String& what)
    {
        log << (condition ? "  ok      " : "  FAILED  ") << what << "\n";
        ok = ok && condition;
    };

    constexpr double sr = 48000.0, rowTime = 0.125;
    constexpr int block = 512;
    const int boundary = juce::roundToInt (4 * rowTime * sr);   // patterns of 4 rows: the switch at 0.5 s
    auto near = [] (double a, double b) { return std::abs (a - b) < 1.0e-4; };

    struct NoteEvent { double time; bool on; int note; };
    struct GateLog { juce::int64 blockStart; bool open; int changeAt; };

    // A stand-alone sequencer for track 0 of `bank`; beforeBlock (sample position) can queue patterns,
    // toggle mutes...
    auto run = [&] (PatternBank& bank, double seconds, std::function<void (juce::int64)> beforeBlock,
                    std::vector<NoteEvent>& notes, std::vector<GateLog>& gateLog)
    {
        auto plugin = engine.getEdit().getPluginCache().createNewPlugin (TrackerSequencerPlugin::xmlTypeName, {});
        juce::ReferenceCountedObjectPtr<TrackerSequencerPlugin> seq (dynamic_cast<TrackerSequencerPlugin*> (plugin.get()));

        if (seq == nullptr)
            return;

        TrackGate gate;
        bank.resetLatch();
        seq->setPatternBank (&bank);
        seq->setGate (&gate);
        seq->setTrackIndex (0);
        seq->setBpm (120.0);
        seq->setRowsPerBeat (4);
        seq->initialise ({ tracktion::TimePosition(), sr, block });
        juce::AudioBuffer<float> audio (2, block);

        for (juce::int64 s = 0; s < static_cast<juce::int64> (seconds * sr); s += block)
        {
            if (beforeBlock != nullptr)
                beforeBlock (s);

            te::MidiMessageArray midi;
            const auto t0 = static_cast<double> (s) / sr;
            te::PluginRenderContext rc (&audio, 0, block, &midi, 0.0,
                                        { tracktion::TimePosition::fromSeconds (t0), tracktion::TimePosition::fromSeconds (static_cast<double> (s + block) / sr) },
                                        true, false, true, false);
            seq->applyToBuffer (rc);

            for (auto& m : midi)
                if (m.isNoteOn() || m.isNoteOff())
                    notes.push_back ({ t0 + m.getTimeStamp(), m.isNoteOn(), m.getNoteNumber() });

            gateLog.push_back ({ s, gate.open.load(), gate.changeAt.load() });
        }

        seq->setGate (nullptr);
        seq->setPatternBank (nullptr);
    };

    auto countOns = [] (const std::vector<NoteEvent>& notes, double from, double to)
    {
        return static_cast<int> (std::count_if (notes.begin(), notes.end(), [&] (const NoteEvent& e) { return e.on && e.time >= from - 1.0e-6 && e.time < to - 1.0e-6; }));
    };

    // Where the gate changed: the sample position on the timeline, -1 = never
    auto gateChange = [] (const std::vector<GateLog>& gateLog, bool toOpen)
    {
        for (size_t i = 1; i < gateLog.size(); ++i)
            if (gateLog[i].open == toOpen && gateLog[i - 1].open != toOpen)
                return gateLog[i].changeAt >= 0 ? gateLog[i].blockStart + gateLog[i].changeAt : static_cast<juce::int64> (-1);

        return static_cast<juce::int64> (-1);
    };

    auto makeBank = [] (PatternBank& bank)
    {
        for (int index : { 0, 1 })
        {
            auto& p = bank.get (index);
            p.setLength (4);

            for (int r = 0; r < 4; ++r)
                p.setStep (0, r, makeStep (60 + index * 12 + r, 0x60));
        }
    };

    // 1. Playback: A01 mutes track 1, A02 doesn't -> the first note is A02's row 0, right on the switch
    {
        PatternBank bank;
        makeBank (bank);
        bank.get (0).setMuted (0, true);
        bank.setRequested (0);

        std::vector<NoteEvent> notes;
        std::vector<GateLog> gateLog;
        run (bank, 1.0, [&] (juce::int64 s) { if (s == block) bank.setRequested (1); }, notes, gateLog);

        check (countOns (notes, 0.0, 0.5) == 0, "muted in A01: no notes while it plays");
        check (! notes.empty() && notes.front().on && notes.front().note == 72 && near (notes.front().time, 0.5),
               "A02 unmutes it: its row 0 plays right on the switch (first note at "
                 + juce::String (notes.empty() ? -1.0 : notes.front().time, 4) + " s)");
        check (countOns (notes, 0.5, 1.0) == 4, "...and all of A02 plays");
        check (! gateLog.empty() && ! gateLog.front().open && gateChange (gateLog, true) == boundary,
               "gate closed in A01, opens at sample " + juce::String (gateChange (gateLog, true)) + " (switch at " + juce::String (boundary) + ")");
    }

    // 2. The other way round: A02 mutes it -> the sounding note ends on the switch, then nothing
    for (const bool bySolo : { false, true })
    {
        PatternBank bank;
        makeBank (bank);

        if (bySolo)
            bank.get (1).setSoloed (1, true);   // another track soloed silences this one
        else
            bank.get (1).setMuted (0, true);

        bank.setRequested (0);
        std::vector<NoteEvent> notes;
        std::vector<GateLog> gateLog;
        run (bank, 1.0, [&] (juce::int64 s) { if (s == block) bank.setRequested (1); }, notes, gateLog);

        const auto offAtSwitch = std::any_of (notes.begin(), notes.end(), [&] (const NoteEvent& e) { return ! e.on && e.note == 63 && near (e.time, 0.5); });
        const juce::String how (bySolo ? "solo on another track" : "mute");

        check (countOns (notes, 0.0, 0.5) == 4, "A01 plays (" + how + " in A02)");
        check (offAtSwitch && countOns (notes, 0.5, 1.0) == 0, "A02's " + how + ": the last note ends on the switch, then silence");
        check (gateChange (gateLog, false) == boundary, "gate closes at sample " + juce::String (gateChange (gateLog, false)));
    }

    // 3. A live M while the pattern plays: the note stops at the next block, the rest of the pattern is silent
    {
        PatternBank bank;
        makeBank (bank);
        bank.setRequested (0);
        const juce::int64 muteAt = 10 * block;   // ~0.107 s, during row 0

        std::vector<NoteEvent> notes;
        std::vector<GateLog> gateLog;
        run (bank, 0.5, [&] (juce::int64 s) { if (s == muteAt) bank.get (0).setMuted (0, true); }, notes, gateLog);

        const auto t = static_cast<double> (muteAt) / sr;
        check (countOns (notes, 0.0, 0.5) == 1 && std::any_of (notes.begin(), notes.end(), [&] (const NoteEvent& e) { return ! e.on && e.note == 60 && near (e.time, t); }),
               "live mute: the sounding note ends at once and the next rows are silent");
        check (gateChange (gateLog, false) == muteAt, "gate closes at the start of that block");
    }

    // 4. The scope tap fades by the gate: untouched before the change, silent a fade length after it
    {
        auto plugin = engine.getEdit().getPluginCache().createNewPlugin (ScopeTapPlugin::xmlTypeName, {});
        juce::ReferenceCountedObjectPtr<ScopeTapPlugin> tap (dynamic_cast<ScopeTapPlugin*> (plugin.get()));
        TrackGate gate;

        if (tap != nullptr)
        {
            tap->setGate (&gate);
            tap->initialise ({ tracktion::TimePosition(), sr, block });
            juce::AudioBuffer<float> audio (2, block);
            auto process = [&] (bool open, int changeAt)
            {
                for (int c = 0; c < 2; ++c)
                    juce::FloatVectorOperations::fill (audio.getWritePointer (c), 1.0f, block);

                gate.open = open;
                gate.changeAt = changeAt;
                te::PluginRenderContext rc (&audio, 0, block, nullptr, 0.0, { tracktion::TimePosition(), tracktion::TimePosition::fromSeconds (block / sr) },
                                            true, false, true, false);
                tap->applyToBuffer (rc);
            };

            process (true, -1);
            const bool openPasses = juce::exactlyEqual (audio.getMagnitude (0, block), 1.0f) && juce::exactlyEqual (audio.getSample (1, 0), 1.0f);

            process (false, 100);
            const int fade = juce::roundToInt (ScopeTapPlugin::gateFadeSeconds * sr);
            const bool closes = juce::exactlyEqual (audio.getSample (0, 99), 1.0f) && audio.getSample (0, 100 + fade / 2) < 0.6f
                                  && audio.getMagnitude (0, 100 + fade + 1, block - 100 - fade - 1) < 1.0e-6f;
            process (false, -1);
            const bool staysShut = audio.getMagnitude (0, block) < 1.0e-6f;
            process (true, 0);
            const bool reopens = audio.getSample (0, 0) < 0.1f && juce::exactlyEqual (audio.getSample (1, block - 1), 1.0f);

            check (openPasses, "open gate: audio untouched");
            check (closes, "closing gate: untouched before the change, faded out " + juce::String (fade) + " samples after");
            check (staysShut && reopens, "closed gate stays silent, reopening fades back in");
            tap->setGate (nullptr);
        }
        else
        {
            check (false, "create a scope tap");
        }
    }

    // 5. The engine reads the current pattern; M / S clicks are undo steps of that pattern
    {
        engine.resetToDefaults();
        fillDemoPattern (engine.getPattern (0));
        engine.getPattern (1).setMuted (3, true);

        check (! engine.isMuted (3), "A01 current: track 4 not muted");
        engine.selectPattern (1);
        check (engine.isMuted (3) && ! engine.isAudible (3), "select A02: its mute shows (track 4 muted)");
        engine.selectPattern (0);

        PatternEditor pe (engine);
        pe.setSize (1600, 600);
        auto click = [&pe] (juce::Rectangle<int> r, juce::ModifierKeys mods = {})
        {
            const auto pos = r.getCentre().toFloat();
            const auto now = juce::Time::getCurrentTime();
            pe.mouseDown (juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), pos, mods.withFlags (juce::ModifierKeys::leftButtonModifier),
                                            0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &pe, &pe, now, pos, now, 1, false));
        };
        auto undo = [&pe] { pe.keyPressed (juce::KeyPress ('Z', juce::ModifierKeys (juce::ModifierKeys::commandModifier), 0)); };
        auto& p = engine.getPattern (0);

        click (pe.getMuteButton (2));
        check (p.isMuted (2) && ! engine.getPattern (1).isMuted (2), "click M mutes track 3 in A01 only");
        pe.performUndoable ([&] { p.setStep (5, 0, makeStep (40, 0x40)); }, 0);
        undo();
        check (p.getStep (5, 0).isEmpty() && p.isMuted (2), "undo of a later note edit keeps the mute");
        undo();
        check (! p.isMuted (2), "undo again takes the mute back");

        click (pe.getSoloButton (6), juce::ModifierKeys::commandModifier);
        check (p.getSoloMask() == (1u << 6), "Cmd-click S: solo track 7 only (in A01)");
        undo();
        check (p.getSoloMask() == 0, "undo clears the solo");
    }

    // 6. Copy / paste and the project file keep each pattern's mutes / solos
    {
        auto& a = engine.getPattern (0);
        a.setMuteSoloMasks ((1u << 1) | (1u << 4), 1u << 7);
        auto& other = engine.getPattern (20);
        check (other.pasteFromClipboardText (a.toClipboardText()) && other.getMuteMask() == a.getMuteMask() && other.getSoloMask() == a.getSoloMask(),
               "pattern copy / paste takes the mutes and solos along");
        check (other.pasteFromClipboardText (Pattern::clipboardHeaderPrefix + " 1 4 50\n0 0 0 0 0 0 0 0\n") && other.getMuteMask() == 0 && other.getSoloMask() == 0,
               "old clipboard text (no masks) pastes with everything on");

        engine.getPattern (9).setMuted (5, true);   // an otherwise empty pattern: saved for its mute alone
        const auto state = ProjectFile::createState (engine, false);
        const auto xml = state.toXmlString();
        engine.resetToDefaults();
        check (engine.getPattern (0).getMuteMask() == 0 && engine.getPattern (9).getMuteMask() == 0, "new project: no mutes");
        check (ProjectFile::restoreState (engine, state).error.isEmpty()
                 && engine.getPattern (0).getMuteMask() == ((1u << 1) | (1u << 4)) && engine.getPattern (0).getSoloMask() == (1u << 7)
                 && engine.getPattern (9).getMuteMask() == (1u << 5) && engine.getPattern (1).getMuteMask() == (1u << 3)   // (from part 5)
                 && engine.getPattern (2).getMuteMask() == 0 && engine.getPattern (20).getMuteMask() == 0,
               "project round trip keeps each pattern's mutes / solos");
        check (xml.contains ("mutes=\"2 5\"") && xml.contains ("solos=\"8\"") && ! xml.contains ("muted=\""), "saved as Pattern mutes=\"2 5\" solos=\"8\" (no Channel muted)");

        // An older project: mute / solo on the channel -> every pattern
        auto legacy = state.createCopy();
        legacy.getChildWithName ("Channels").getChild (2).setProperty ("muted", true, nullptr);
        legacy.getChildWithName ("Channels").getChild (6).setProperty ("solo", true, nullptr);

        for (auto p : legacy.getChildWithName ("Patterns"))
        {
            p.removeProperty ("mutes", nullptr);
            p.removeProperty ("solos", nullptr);
        }

        ProjectFile::restoreState (engine, legacy);
        bool everyPattern = true;

        for (int i = 0; i < PatternBank::numPatterns; ++i)
            everyPattern = everyPattern && engine.getPattern (i).getMuteMask() == (1u << 2) && engine.getPattern (i).getSoloMask() == (1u << 6);

        check (everyPattern, "old project: the channel's mute / solo goes into every pattern");
    }

    // 7. Rendering follows the pattern's mutes: everything muted = silence
    {
        engine.resetToDefaults();
        fillDemoPattern (engine.getPattern());
        const auto wav = txt.getSiblingFile (txt.getFileNameWithoutExtension() + "_allmuted.wav");
        const auto loud = txt.getSiblingFile (txt.getFileNameWithoutExtension() + "_open.wav");

        check (engine.renderToFile (loud, 1.0) && readWav (loud).getMagnitude (0, readWav (loud).getNumSamples()) > 0.01f, "render of A01: sound");

        for (int t = 0; t < TrackerEngine::numChannels; ++t)
            engine.getPattern().setMuted (t, true);

        const auto silent = engine.renderToFile (wav, 1.0) ? readWav (wav) : juce::AudioBuffer<float>();
        check (silent.getNumSamples() > 0 && silent.getMagnitude (0, silent.getNumSamples()) < 1.0e-4f,
               "render of A01 with every track muted: silent (peak " + juce::String (silent.getNumSamples() > 0 ? silent.getMagnitude (0, silent.getNumSamples()) : -1.0f, 6) + ")");
        wav.deleteFile();
        loud.deleteFile();
    }

    engine.resetToDefaults();
    log << (ok ? "PATTERN MUTE TEST PASSED" : "PATTERN MUTE TEST FAILED") << "\n";
    std::cout << log;
    txt.replaceWithText (log);
    return ok;
}

//==============================================================================
/** SLICE screen playheads on track 1 (a 1 s sine): after rendering part of a note offline, the
    sampler reports where its voice is (pattern note at original pitch, an octave up, the click
    preview) and the waveform picks it up. Writes <out.png> (the SLICE screen with a playhead). */
inline bool runPlayheadTest (TrackerEngine& engine, const juce::File& png)
{
    bool ok = true;
    auto check = [&ok] (bool cond, const juce::String& what)
    {
        std::cout << (cond ? "  ok      " : "  FAILED  ") << what << std::endl;
        ok = ok && cond;
    };

    const double sr = 44100.0;
    const int len = static_cast<int> (sr);
    auto sine = std::make_shared<juce::AudioBuffer<float>> (1, len);

    for (int i = 0; i < len; ++i)
        sine->setSample (0, i, 0.5f * static_cast<float> (std::sin (juce::MathConstants<double>::twoPi * 440.0 * i / sr)));

    engine.setSample (0, sine, sr, "sine");

    for (int i = 1; i < TrackerEngine::numChannels; ++i)
        engine.setMuted (i, true);

    check (engine.getPlayPositions (0).empty(), "nothing playing: no playhead");

    const auto dir = png.getParentDirectory();
    const auto wav = dir.getChildFile (png.getFileNameWithoutExtension() + "_render.wav");
    auto& p = engine.getPattern();
    const double tolerance = sr * 0.06;   // renders round up to whole blocks (and C-4 runs twice as fast)

    auto positionAfter = [&] (int note, double seconds) -> int
    {
        p.clear();

        if (note >= 0)
            p.setStep (0, 0, makeStep (note, 0x7f, {}));

        if (! engine.renderToFile (wav, seconds))
            return -2;

        const auto pos = engine.getPlayPositions (0);
        return pos.size() == 1 ? pos[0] : -1;
    };

    const int c3 = positionAfter (60, 0.3);
    check (std::abs (c3 - 0.3 * sr) < tolerance, "C-3 after 0.3 s: playhead at " + juce::String (c3) + " (~" + juce::String (static_cast<int> (0.3 * sr)) + ")");

    const int c4 = positionAfter (72, 0.3);
    check (std::abs (c4 - 0.6 * sr) < tolerance, "C-4 (double speed) after 0.3 s: playhead at " + juce::String (c4) + " (~" + juce::String (static_cast<int> (0.6 * sr)) + ")");

    const int ended = positionAfter (72, 0.7);
    check (ended == -1, "the note has played to the end: no playhead (" + juce::String (ended) + ")");

    // Slice-screen click preview from 0.5 s: the live device plays it (only if audio is running)
    engine.auditionFrom (0, len / 2);
    juce::Thread::sleep (100);
    const auto first = engine.getPlayPositions (0);
    juce::Thread::sleep (100);
    const auto second = engine.getPlayPositions (0);
    engine.stopAuditionFrom (0);

    if (first.empty() && second.empty())
        std::cout << "  skipped click preview (no live audio device)" << std::endl;
    else
        check (first.size() == 1 && second.size() == 1 && first[0] >= len / 2 && second[0] > first[0],
               "click preview from 0.5 s moves: " + juce::String (first.empty() ? -1 : first[0]) + " -> " + juce::String (second.empty() ? -1 : second[0]));

    // The SLICE screen shows a voice in the middle of the sample
    positionAfter (60, 0.5);
    MainComponent mc (engine);
    mc.showSliceScreen (true);
    auto& wave = mc.getSliceEditor().getWaveform();
    wave.setChannel (0);
    wave.zoomAll();
    const auto& heads = wave.refreshPlayheads();
    check (heads.size() == 1 && std::abs (heads[0] - 0.5 * sr) < tolerance, "the waveform has the playhead at " + juce::String (heads.empty() ? -1 : heads[0]));
    writePng (mc, png);

    for (int i = 1; i < TrackerEngine::numChannels; ++i)
        engine.setMuted (i, false);

    std::cout << "playheadtest " << (ok ? "PASSED" : "FAILED") << std::endl;
    return ok;
}

//==============================================================================
/** Sample start / end points on track 1 (a 1 s sine): engine clamping, renders that only the
    range plays (and slices are clipped to it), dragging the E marker on the SLICE screen,
    project round trip. Writes <out.png> (the SLICE screen) next to the renders. */
inline bool runRangeTest (TrackerEngine& engine, const juce::File& png)
{
    bool ok = true;
    auto check = [&ok] (bool cond, const juce::String& what)
    {
        std::cout << (cond ? "  ok      " : "  FAILED  ") << what << std::endl;
        ok = ok && cond;
    };

    const double sr = 44100.0;
    const int len = static_cast<int> (sr);
    auto sine = std::make_shared<juce::AudioBuffer<float>> (1, len);

    for (int i = 0; i < len; ++i)
        sine->setSample (0, i, 0.5f * static_cast<float> (std::sin (juce::MathConstants<double>::twoPi * 440.0 * i / sr)));

    engine.setSample (0, sine, sr, "sine");
    check (engine.getSampleStart (0) == 0 && engine.getSampleEnd (0) == len, "a new sample: start 0, end = length");

    engine.setSampleRange (0, 5000, 100);
    check (engine.getSampleStart (0) == 5000 && engine.getSampleEnd (0) == 5001, "end before start is clamped (1 sample plays)");
    engine.setSampleRange (0, -10, len * 2);
    check (engine.getSampleStart (0) == 0 && engine.getSampleEnd (0) == len, "clamped to the sample");

    // --- renders: sounding length of one C-3 (the note plays to the end of its slice / range)
    for (int i = 1; i < TrackerEngine::numChannels; ++i)
        engine.setMuted (i, true);

    const auto dir = png.getParentDirectory();
    auto& p = engine.getPattern();

    auto soundingLength = [&] (const juce::String& name, int slice) -> double
    {
        p.clear();
        p.setStep (0, 0, makeStep (60, 0x7f, { Fx::controlChange, static_cast<uint8_t> (SlicerSamplerPlugin::sliceSelectCC), static_cast<uint8_t> (slice) }));
        const auto f = dir.getChildFile (png.getFileNameWithoutExtension() + "_" + name + ".wav");

        if (! engine.renderToFile (f, 1.5))
            return -1.0;

        const auto b = readWav (f);
        int first = -1, last = -1;

        for (int s = 0; s < b.getNumSamples(); ++s)
            if (std::abs (b.getSample (0, s)) > 1.0e-3f)
            {
                if (first < 0) first = s;
                last = s;
            }

        return first < 0 ? 0.0 : static_cast<double> (last - first);
    };

    const double full = soundingLength ("full", 0);
    check (full > 0.0, "whole sample render isn't silent");

    engine.setSampleRange (0, len / 4, len / 2);
    const double ranged = soundingLength ("range", 0);
    check (std::abs (ranged / full - 0.25) < 0.02, "start 0.25 s / end 0.5 s: plays a quarter (" + juce::String (ranged / full, 3) + ")");

    engine.setSlices (0, { static_cast<int> (len * 0.4), static_cast<int> (len * 0.75) });
    const double slice1 = soundingLength ("slice1", 1);
    check (std::abs (slice1 / full - 0.1) < 0.02, "slice 01 (0.4 s) stops at the end point: 0.1 (" + juce::String (slice1 / full, 3) + ")");
    const double slice2 = soundingLength ("slice2", 2);
    check (slice2 == 0.0, "slice 02 (0.75 s, after the end point) is silent");
    const double slice0 = soundingLength ("slice0", 0);
    check (std::abs (slice0 / full - 0.15) < 0.02, "slice 00 starts at the start point: 0.25..0.4 (" + juce::String (slice0 / full, 3) + ")");

    for (int i = 1; i < TrackerEngine::numChannels; ++i)
        engine.setMuted (i, false);

    // --- the SLICE screen: drag the E marker from 0.5 s to 0.75 s
    MainComponent mc (engine);
    mc.showSliceScreen (true);
    auto& wave = mc.getSliceEditor().getWaveform();
    wave.zoomAll();

    const auto area = wave.getLocalBounds().reduced (2).withTrimmedTop (18);   // (SliceWaveform::getWaveArea)
    auto xAt = [&] (double proportion) { return static_cast<float> (area.getX()) + static_cast<float> (proportion * area.getWidth()); };
    auto mouse = [&wave] (float x, int clicks)
    {
        const juce::Point<float> pos (x, static_cast<float> (wave.getHeight()) / 2);
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), pos, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier),
                                 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &wave, &wave, now, pos, now, clicks, false);
    };

    wave.mouseDown (mouse (xAt (0.5) - 1.0f, 1));
    wave.mouseDrag (mouse (xAt (0.75), 1));
    wave.mouseUp (mouse (xAt (0.75), 1));
    const double samplesPerPixel = static_cast<double> (len) / area.getWidth();
    check (engine.getSampleStart (0) == len / 4 && std::abs (engine.getSampleEnd (0) - len * 0.75) <= 2.0 * samplesPerPixel,
           "drag E to 0.75 s -> end " + juce::String (engine.getSampleEnd (0)) + " (start unchanged)");
    check (engine.getSlices (0).size() == 3, "slices untouched by the range");

    writePng (mc, png);

    wave.mouseDoubleClick (mouse (xAt (0.25), 2));
    check (engine.getSampleStart (0) == 0, "double-click S resets the start");
    engine.setSampleRange (0, len / 4, engine.getSampleEnd (0));

    // --- project round trip
    const int start = engine.getSampleStart (0), end = engine.getSampleEnd (0);
    const auto state = ProjectFile::createState (engine, true);
    engine.resetToDefaults();
    check (engine.getSampleStart (0) == 0, "reset: whole sample again");
    ProjectFile::restoreState (engine, state);
    check (engine.getSampleStart (0) == start && engine.getSampleEnd (0) == end,
           "start / end restored from the project (" + juce::String (engine.getSampleStart (0)) + ".." + juce::String (engine.getSampleEnd (0)) + ")");

    std::cout << "rangetest " << (ok ? "PASSED" : "FAILED") << std::endl;
    return ok;
}

//==============================================================================
/** Sampler tune + tempo on track 1: TUNE +12 doubles the playback speed (playhead after an
    offline render), DETECT on a synthetic 120 BPM drum loop (also with a 2 s range, fed
    repeatedly), REPITCH to 136 BPM (= +217 cents) and octave folding, the SLICE screen boxes
    follow, project round trip. Writes <out.png> (the SLICE screen). */
inline bool runTuneTest (TrackerEngine& engine, const juce::File& png)
{
    bool ok = true;
    auto check = [&ok] (bool cond, const juce::String& what)
    {
        std::cout << (cond ? "  ok      " : "  FAILED  ") << what << std::endl;
        ok = ok && cond;
    };

    const double sr = 44100.0;

    for (int i = 1; i < TrackerEngine::numChannels; ++i)
        engine.setMuted (i, true);

    // --- tune: a 1 s sine, C-3 for 0.3 s plays 0.3 s of it; +12 st plays 0.6 s
    {
        const int len = static_cast<int> (sr);
        auto sine = std::make_shared<juce::AudioBuffer<float>> (1, len);

        for (int i = 0; i < len; ++i)
            sine->setSample (0, i, 0.5f * static_cast<float> (std::sin (juce::MathConstants<double>::twoPi * 440.0 * i / sr)));

        engine.setSample (0, sine, sr, "sine");
        auto& p = engine.getPattern();
        const auto wav = png.getParentDirectory().getChildFile (png.getFileNameWithoutExtension() + "_render.wav");

        auto positionAfter = [&] (double seconds) -> int
        {
            p.clear();
            p.setStep (0, 0, makeStep (60, 0x7f, {}));

            if (! engine.renderToFile (wav, seconds))
                return -2;

            const auto pos = engine.getPlayPositions (0);
            return pos.size() == 1 ? pos[0] : -1;
        };

        const double tolerance = sr * 0.06;
        engine.setTuneCents (0, 1200);
        check (engine.getTuneCents (0) == 1200, "tune set to +1200 cents");
        const int up = positionAfter (0.3);
        check (std::abs (up - 0.6 * sr) < tolerance, "TUNE +12: after 0.3 s the playhead is at " + juce::String (up) + " (~" + juce::String (static_cast<int> (0.6 * sr)) + ")");

        engine.setTuneCents (0, -1200);
        const int down = positionAfter (0.4);
        check (std::abs (down - 0.2 * sr) < tolerance, "TUNE -12: after 0.4 s the playhead is at " + juce::String (down) + " (~" + juce::String (static_cast<int> (0.2 * sr)) + ")");

        engine.setTuneCents (0, 9999);
        check (engine.getTuneCents (0) == SlicerSamplerPlugin::maxTuneCents, "tune clamped to +2400");
        engine.setTuneCents (0, 0);
        p.clear();
    }

    // --- a 120 BPM drum loop, 4 bars (8 s): kick on the beats, hats on the off-beats
    const double loopBpm = 120.0;
    const int beatLen = juce::roundToInt (sr * 60.0 / loopBpm);
    const int loopLen = beatLen * 16;
    auto loop = std::make_shared<juce::AudioBuffer<float>> (2, loopLen);
    loop->clear();
    juce::Random rng (1234);

    for (int beat = 0; beat < 16; ++beat)
    {
        for (int i = 0; i < beatLen / 2; ++i)   // kick: 55 Hz sine with a fast decay
        {
            const float env = std::exp (-static_cast<float> (i) / static_cast<float> (sr * 0.06));
            const float s = 0.9f * env * static_cast<float> (std::sin (juce::MathConstants<double>::twoPi * 55.0 * i / sr));
            loop->addSample (0, beat * beatLen + i, s);
            loop->addSample (1, beat * beatLen + i, s);
        }

        for (int i = 0; i < beatLen / 4; ++i)   // hat: noise burst on the off-beat
        {
            const float env = std::exp (-static_cast<float> (i) / static_cast<float> (sr * 0.01));
            const float s = 0.3f * env * (rng.nextFloat() * 2.0f - 1.0f);
            loop->addSample (0, beat * beatLen + beatLen / 2 + i, s);
            loop->addSample (1, beat * beatLen + beatLen / 2 + i, s);
        }
    }

    engine.setSample (0, loop, sr, "loop120");
    check (engine.getSampleBpm (0) == 0.0, "new sample: BPM unknown");

    const double detected = engine.detectSampleBpm (0);
    check (std::abs (detected - loopBpm) < 0.5, "DETECT on the 8 s loop: " + juce::String (detected, 2) + " BPM");

    engine.setSampleRange (0, 0, beatLen * 4);   // one bar (2 s): fed repeatedly to SoundTouch
    const double detectedBar = engine.detectSampleBpm (0);
    check (std::abs (detectedBar - loopBpm) < 0.5, "DETECT on a 1 bar range: " + juce::String (detectedBar, 2) + " BPM");

    engine.setBpm (136.0);
    check (engine.repitchToTempo (0), "REPITCH to 136 BPM");
    const int expected = juce::roundToInt (1200.0 * std::log2 (136.0 / detectedBar));
    check (engine.getTuneCents (0) == expected, "tune " + juce::String (engine.getTuneCents (0)) + " cents (expected " + juce::String (expected) + ")");

    engine.setSampleBpm (0, 68.0);   // half the song tempo: plays half time, no change
    engine.repitchToTempo (0);
    check (engine.getTuneCents (0) == 0, "68 BPM in a 136 song: folded to 0 cents (" + juce::String (engine.getTuneCents (0)) + ")");

    engine.setSampleBpm (0, 0.0);   // unknown: REPITCH detects first
    engine.repitchToTempo (0);
    check (std::abs (engine.getSampleBpm (0) - loopBpm) < 0.5 && engine.getTuneCents (0) == expected,
           "REPITCH with an unknown BPM detects it first (" + juce::String (engine.getSampleBpm (0), 2) + " BPM, " + juce::String (engine.getTuneCents (0)) + " cents)");

    // --- the SLICE screen shows it
    MainComponent mc (engine);
    mc.showSliceScreen (true);
    mc.getSliceEditor().setChannel (0);
    engine.setTuneCents (0, -437);
    engine.dispatchPendingMessages();
    writePng (mc, png);

    // --- project round trip
    engine.setTuneCents (0, expected);
    const double bpmBefore = engine.getSampleBpm (0);
    const auto state = ProjectFile::createState (engine, true);
    engine.resetToDefaults();
    check (engine.getTuneCents (0) == 0, "reset: tune 0");
    ProjectFile::restoreState (engine, state);
    check (engine.getTuneCents (0) == expected && std::abs (engine.getSampleBpm (0) - bpmBefore) < 0.001,
           "tune + sample BPM restored from the project (" + juce::String (engine.getTuneCents (0)) + " cents, " + juce::String (engine.getSampleBpm (0), 2) + " BPM)");

    for (int i = 1; i < TrackerEngine::numChannels; ++i)
        engine.setMuted (i, false);

    std::cout << "tunetest " << (ok ? "PASSED" : "FAILED") << std::endl;
    return ok;
}

//==============================================================================
/** --samplepreviewtest: the LOAD SAMPLE file window's preview. Renders tell what the track plays:
    the samples are constant levels, so the level of a note says which sample (and slice) it is. */
inline bool runSamplePreviewTest (TrackerEngine& engine, const juce::File& txt)
{
    engine.resetToDefaults();
    juce::String log;
    bool ok = true;

    auto check = [&] (bool condition, const juce::String& what)
    {
        log << (condition ? "  ok      " : "  FAILED  ") << what << "\n";
        ok = ok && condition;
    };

    auto near = [] (float a, float b) { return std::abs (a - b) < 0.02f * juce::jmax (0.05f, std::abs (b)); };

    // 4 s: levels[0] in the first quarter, levels[1] in the next...
    constexpr double sr = 48000.0;
    auto makeSample = [&] (std::array<float, 4> levels)
    {
        const int quarter = static_cast<int> (sr);
        auto b = std::make_shared<juce::AudioBuffer<float>> (1, quarter * 4);

        for (int q = 0; q < 4; ++q)
            juce::FloatVectorOperations::fill (b->getWritePointer (0, q * quarter), levels[static_cast<size_t> (q)], quarter);

        return b;
    };

    const auto own = makeSample ({ 0.1f, 0.2f, 0.3f, 0.4f });
    const auto other = makeSample ({ 0.5f, 0.6f, 0.7f, 0.8f });
    engine.setSample (0, own, sr, "own");

    for (int i = 1; i < TrackerEngine::numChannels; ++i)
        engine.setMuted (i, true);

    auto& p = engine.getPattern();
    const auto wav = txt.withFileExtension ("wav");

    // The level early in the render (row 0's note, or a one-shot preview)
    auto level = [&]
    {
        wav.deleteFile();   // (an existing file isn't rendered over)

        if (! engine.renderToFile (wav, 0.3))
            return -1.0f;

        const auto b = readWav (wav);
        return b.getNumSamples() > 4000 ? b.getSample (0, 4000) : -1.0f;
    };

    p.clear();
    p.setStep (0, 0, makeStep (60, 0x7f));
    const float unit = level() / 0.1f;   // the track's gain: level of a sample of 1.0
    check (unit > 0.1f, "the track's own sample plays");

    // --- stopped: once at its own pitch, without any note
    p.clear();
    engine.previewSample (0, other, sr);
    check (engine.isPreviewingSample (0), "previewing");

    // The live output plays it (only if there is an audio device)
    if (engine.getEngine().getDeviceManager().deviceManager.getCurrentAudioDevice() != nullptr)
    {
        engine.getAndClearLevels (0);   // (starts the metering)
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        const float dB = engine.getAndClearLevels (0).first;
        check (std::abs (dB - juce::Decibels::gainToDecibels (0.5f)) < 0.5f, "stopped: the previewed sample plays once (" + juce::String (dB, 1) + " dB)");
    }
    else
    {
        log << "  skipped the live one-shot (no audio device)\n";
    }

    level();   // (without a device, the render takes the one-shot)
    check (near (level(), 0.0f), "... only once");

    // --- with the notes
    p.setStep (0, 0, makeStep (60, 0x7f));
    check (near (level(), 0.5f * unit), "the pattern's note plays the previewed sample");
    check (engine.getSampleBuffer (0) == own && engine.getSampleName (0) == "own", "the track still has its own sample");

    engine.endSamplePreview (0);
    check (! engine.isPreviewingSample (0) && near (level(), 0.1f * unit), "ended: the note plays the own sample again");

    engine.previewSample (0, other, sr);
    engine.endSamplePreview (0);
    p.clear();
    check (near (level(), 0.0f), "ended before it sounded: nothing plays");

    // --- slices and start point: back as they were; equal slices if the notes pick them
    const std::vector<int> ownSlices { 0, 96000, 144000 };
    engine.setSlices (0, ownSlices);
    engine.setSampleRange (0, 48000, 192000);
    p.setStep (0, 0, makeStep (60, 0x7f));
    check (engine.getNumPreviewSlices (0) == 1, "notes that don't pick slices: the whole sample");
    p.setStep (0, 0, makeStep (60, 0x7f, { Fx::controlChange, static_cast<uint8_t> (engine.getSliceCC (0)), 2 }));
    check (engine.getNumPreviewSlices (0) == 3, "notes that pick slices: as many slices as now");
    check (near (level(), 0.4f * unit), "slice 02 of the own sample");
    engine.previewSample (0, other, sr);
    level();   // (the one-shot goes with this one)
    check (near (level(), 0.7f * unit), "slice 02 of 3 equal ones of the previewed sample");
    engine.endSamplePreview (0);
    check (near (level(), 0.4f * unit) && engine.getSlices (0) == ownSlices && engine.getSampleStart (0) == 48000, "ended: own slices and start point");

    // --- loading ends a preview
    engine.previewSample (0, other, sr);
    engine.setSample (0, own, sr, "own");
    p.setStep (0, 0, makeStep (60, 0x7f));
    check (! engine.isPreviewingSample (0) && near (level(), 0.1f * unit), "loading a sample ends the preview");

    // --- no click when the sample is replaced under a sounding note
    {
        constexpr int block = 512;
        auto plugin = engine.getEdit().getPluginCache().createNewPlugin (SlicerSamplerPlugin::xmlTypeName, {});
        const juce::ReferenceCountedObjectPtr<SlicerSamplerPlugin> slicer (dynamic_cast<SlicerSamplerPlugin*> (plugin.get()));
        float biggestStep = 0.0f, before = 0.0f, last = 0.0f;

        if (slicer != nullptr)
        {
            slicer->initialise ({ tracktion::TimePosition(), sr, block });
            slicer->setSample (other, sr);
            slicer->startPreview (0);
            juce::AudioBuffer<float> audio (2, block);

            for (int n = 0; n < 8; ++n)
            {
                if (n == 4)
                {
                    before = last;
                    slicer->swapSample (own, sr, { 0 }, 0, own->getNumSamples());
                }

                const te::PluginRenderContext rc (&audio, 0, block, nullptr, 0.0, { tracktion::TimePosition(), tracktion::TimePosition::fromSeconds (block / sr) },
                                                  true, false, true, false);
                slicer->applyToBuffer (rc);

                for (int i = 0; i < block; ++i)
                {
                    biggestStep = juce::jmax (biggestStep, std::abs (audio.getSample (0, i) - last));
                    last = audio.getSample (0, i);
                }
            }
        }

        check (near (before, 0.5f) && std::abs (last) < 1.0e-6f && biggestStep < 0.02f,
               "swapped under a sounding note: fades, no jump (biggest step " + juce::String (biggestStep, 4) + ")");
    }

    // --- the strip in the file window
    {
        MainComponent mc (engine);   // (its look and feel)
        auto& settings = engine.getEngine().getPropertyStorage().getPropertiesFile();
        const bool wasOn = settings.getBoolValue ("londonTrackerSamplePreview", true);
        const auto fileA = txt.getSiblingFile ("samplepreview_a.wav"), fileB = txt.getSiblingFile ("samplepreview_b.wav"),
                   bad = txt.getSiblingFile ("samplepreview_bad.wav");
        writeWav (*other, sr, fileA);
        writeWav (*makeSample ({ 0.9f, 0.9f, 0.9f, 0.9f }), sr, fileB);
        bad.replaceWithText ("not audio");

        auto strip = std::make_unique<SamplePreview> (engine, 0);
        auto waitUntilRead = [&]
        {
            for (int i = 0; i < 200 && strip->getStatus() == "..."; ++i)
                juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
        };

        strip->setOn (true);
        strip->selectedFileChanged (fileA);
        strip->selectedFileChanged (fileB);   // straight on to the next one
        waitUntilRead();
        level();
        check (near (level(), 0.9f * unit), "highlighting two files quickly: the last one plays (" + strip->getStatus() + ")");
        writePng (*strip, txt.withFileExtension ("png"));

        strip->setOn (false);
        check (! engine.isPreviewingSample (0), "PREVIEW off: the own sample is back");
        strip->setOn (true);
        waitUntilRead();
        check (engine.isPreviewingSample (0), "PREVIEW on: the highlighted file again");

        strip->selectedFileChanged (bad);
        waitUntilRead();
        check (! engine.isPreviewingSample (0) && strip->getStatus().isNotEmpty(), "a file that isn't audio: " + strip->getStatus());

        strip->selectedFileChanged (fileA);
        waitUntilRead();
        strip.reset();
        check (! engine.isPreviewingSample (0) && near (level(), 0.1f * unit), "window closed: the own sample is back");

        strip = std::make_unique<SamplePreview> (engine, 0);
        strip->selectedFileChanged (fileA);
        strip.reset();   // while the file is being read
        juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
        check (! engine.isPreviewingSample (0), "closed while reading: nothing changes");

        settings.setValue ("londonTrackerSamplePreview", wasOn);

        for (const auto* f : { &fileA, &fileB, &bad })
            f->deleteFile();
    }

    for (int i = 1; i < TrackerEngine::numChannels; ++i)
        engine.setMuted (i, false);

    wav.deleteFile();
    log << "samplepreviewtest " << (ok ? "PASSED" : "FAILED") << "\n";
    txt.replaceWithText (log);
    std::cout << log << std::endl;
    return ok;
}

//==============================================================================
/** --sliceundotest: undo / redo on the SLICE screen (per track, 10 levels, Cmd+Z / Cmd+Shift+Z /
    Cmd+Y, merged value-box runs, a drag = one step, only what the step changed is put back,
    steps of an older sample dropped) and the project round trip of every slice screen setting. */
inline bool runSliceUndoTest (TrackerEngine& engine, const juce::File& txt)
{
    engine.resetToDefaults();
    juce::String log;
    bool ok = true;

    auto check = [&] (bool condition, const juce::String& what)
    {
        log << (condition ? "  ok      " : "  FAILED  ") << what << "\n";
        ok = ok && condition;
    };

    // 2 s of noise bursts every 1/8 s: something for AUTO SLICE to find
    constexpr double sr = 48000.0;
    auto makeSample = [&]
    {
        auto b = std::make_shared<juce::AudioBuffer<float>> (2, static_cast<int> (sr * 2.0));
        b->clear();
        juce::Random rng (99);

        for (int hit = 0; hit < 16; ++hit)
            for (int i = 0; i < 2000; ++i)
                for (int c = 0; c < 2; ++c)
                    b->setSample (c, hit * 6000 + i, 0.8f * std::exp (-i / 400.0f) * (rng.nextFloat() * 2.0f - 1.0f));

        return b;
    };

    engine.setSample (0, makeSample(), sr, "hits");
    engine.setSample (1, makeSample(), sr, "hits2");

    MainComponent mc (engine);
    mc.showSliceScreen (true);
    auto& se = mc.getSliceEditor();
    auto& u = se.getUndo();
    se.setChannel (0);
    se.clearUndoHistory();

    auto cmd = juce::ModifierKeys (juce::ModifierKeys::commandModifier);
    auto cmdShift = juce::ModifierKeys (juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier);
    auto press = [&] (int code, juce::ModifierKeys mods) { se.keyPressed (juce::KeyPress (code, mods, 0)); };
    auto numSlices = [&] (int ch) { return static_cast<int> (engine.getSlices (ch).size()); };

    // AUTO SLICE, Cmd+Z, Cmd+Shift+Z, Cmd+Y
    u.perform (0, [&] { engine.autoSlice (0, 8); });
    const auto autoSlices = engine.getSlices (0);
    check (numSlices (0) == 8 && u.canUndo (0), "AUTO SLICE: 8 slices, undoable");
    press ('Z', cmd);
    check (numSlices (0) == 1 && ! u.canUndo (0) && u.canRedo (0), "Cmd+Z: back to one slice");
    press ('Z', cmdShift);
    check (engine.getSlices (0) == autoSlices, "Cmd+Shift+Z: the 8 slices again");
    press ('Z', cmd);
    press ('Y', cmd);
    check (engine.getSlices (0) == autoSlices, "Cmd+Y redoes too");

    // A run of TUNE box changes is one step (REPITCH-like edits too)
    for (int cents : { 100, 200, 300, 437 })
        u.perform (0, [&, cents] { engine.setTuneCents (0, cents); }, 2);

    check (engine.getTuneCents (0) == 437 && u.getNumUndoLevels (0) == 2, "4 quick TUNE changes = one step");
    press ('Z', cmd);
    check (engine.getTuneCents (0) == 0 && engine.getSlices (0) == autoSlices, "undo TUNE -> 0 cents, slices kept");

    engine.setBpm (136.0);
    u.perform (0, [&] { engine.setSampleBpm (0, 120.0); engine.repitchToTempo (0); });
    const int repitched = engine.getTuneCents (0);
    check (repitched != 0, "REPITCH 120 -> 136 BPM: " + juce::String (repitched) + " cents");
    press ('Z', cmd);
    check (engine.getTuneCents (0) == 0 && juce::exactlyEqual (engine.getSampleBpm (0), 0.0), "undo REPITCH: tune 0, BPM unknown again");
    press ('Z', cmdShift);
    check (engine.getTuneCents (0) == repitched && juce::exactlyEqual (engine.getSampleBpm (0), 120.0), "redo REPITCH");

    // Undo puts back only what its step changed: a crush set from the track menu stays
    u.perform (0, [&] { engine.setGainDb (0, 6); });
    engine.setCrushBits (0, 8);
    press ('Z', cmd);
    check (engine.getGainDb (0) == 0 && engine.getCrushBits (0) == 8, "undo GAIN leaves the menu's crush alone");
    engine.setCrushBits (0, 0);

    // A drag of the S marker (many range changes, a double-click inside it) is one step
    const int levelsBefore = u.getNumUndoLevels (0);
    u.beginGesture (0);

    for (int s = 1000; s <= 5000; s += 1000)
        engine.setSampleRange (0, s, engine.getSampleEnd (0));

    u.perform (0, [&] { engine.setSampleRange (0, 6000, engine.getSampleEnd (0)); });   // inside the drag
    u.endGesture();
    check (engine.getSampleStart (0) == 6000 && u.getNumUndoLevels (0) == juce::jmin (SliceUndo::maxUndoLevels, levelsBefore + 1), "a drag = one step");
    press ('Z', cmd);
    check (engine.getSampleStart (0) == 0, "undo the drag: start back at 0");

    // A click that changes nothing isn't recorded
    const int levels = u.getNumUndoLevels (0);
    u.beginGesture (0);
    u.endGesture();
    check (u.getNumUndoLevels (0) == levels, "an audition click isn't a step");

    // Per track
    se.setChannel (1);
    check (! u.canUndo (1), "track 2 has its own (empty) history");
    u.perform (1, [&] { engine.setSlices (1, { 0, 4000 }); });
    press ('Z', cmd);
    check (numSlices (1) == 1 && engine.getTuneCents (0) == repitched, "Cmd+Z on track 2 leaves track 1 alone");
    se.setChannel (0);

    // 10 levels
    for (int i = 1; i <= 12; ++i)
        u.perform (0, [&, i] { engine.setGainDb (0, i); });

    check (u.getNumUndoLevels (0) == SliceUndo::maxUndoLevels, "history capped at 10");

    for (int i = 0; i < 12; ++i)
        se.undo();

    check (engine.getGainDb (0) == 2, "10 undos: gain back to 2 dB (" + juce::String (engine.getGainDb (0)) + ")");

    // A new sample: the old steps can't apply any more
    u.perform (0, [&] { engine.setGainDb (0, 3); });
    engine.setSample (0, makeSample(), sr, "new");
    check (! u.canUndo (0) && ! u.canRedo (0), "a new sample drops the old steps");
    se.undo();
    check (engine.getGainDb (0) == 3 && numSlices (0) == 1, "undo after a new sample does nothing");

    u.perform (0, [&] { engine.setGainDb (0, 4); });
    se.clearUndoHistory();
    check (! u.canUndo (0), "clearUndoHistory (new / loaded project)");

    // --- project round trip of everything on the slice screen
    engine.setSlices (0, { 0, 6000, 12000, 30000 });
    engine.setSampleRange (0, 3000, 90000);
    engine.setTuneCents (0, -437);
    engine.setGainDb (0, -5);
    engine.setCrushBits (0, 12);
    engine.setSampleBpm (0, 97.5);
    engine.setSliceKeys (0, true);

    const auto state = ProjectFile::createState (engine, true);
    engine.resetToDefaults();
    check (engine.getTuneCents (0) == 0 && ! engine.isSliceKeys (0) && engine.getSlices (0).size() == 1, "reset: settings cleared");
    ProjectFile::restoreState (engine, state);

    check (engine.getSampleBuffer (0) != nullptr && engine.getSampleBuffer (0)->getNumSamples() == static_cast<int> (sr * 2.0), "project: sample restored");
    check (engine.getSlices (0) == std::vector<int> { 0, 6000, 12000, 30000 }, "project: slices");
    check (engine.getSampleStart (0) == 3000 && engine.getSampleEnd (0) == 90000, "project: start / end");
    check (engine.getTuneCents (0) == -437, "project: tune (" + juce::String (engine.getTuneCents (0)) + ")");
    check (engine.getGainDb (0) == -5, "project: gain");
    check (engine.getCrushBits (0) == 12, "project: crush");
    check (std::abs (engine.getSampleBpm (0) - 97.5) < 0.001, "project: sample BPM");
    check (engine.isSliceKeys (0), "project: slice keys");

    // The screen with its UNDO / REDO buttons (one undoable step on track 1)
    se.setChannel (0);
    u.perform (0, [&] { engine.setGainDb (0, 0); });
    engine.dispatchPendingMessages();
    writePng (mc, txt.withFileExtension ("png"));

    log << (ok ? "SLICE UNDO TEST PASSED" : "SLICE UNDO TEST FAILED") << "\n";
    std::cout << log;
    txt.replaceWithText (log);
    return ok;
}

//==============================================================================
/** --appendtest: audio files dropped on the SLICE waveform are joined onto the end of the sample
    (stereo, not resampled, 30 s at most, one slice each), with undo / redo. */
inline bool runAppendTest (TrackerEngine& engine, const juce::File& txt)
{
    engine.resetToDefaults();
    juce::String log;
    bool ok = true;

    auto check = [&] (bool condition, const juce::String& what)
    {
        log << (condition ? "  ok      " : "  FAILED  ") << what << "\n";
        ok = ok && condition;
    };

    // Constant levels, so every part is easy to recognise
    auto makeBuffer = [] (int numChannels, int length, float left, float right)
    {
        auto b = std::make_shared<juce::AudioBuffer<float>> (numChannels, length);

        for (int c = 0; c < numChannels; ++c)
            juce::FloatVectorOperations::fill (b->getWritePointer (c), c == 0 ? left : right, length);

        return b;
    };

    auto makeFile = [&] (const juce::String& name, int numChannels, int length, double rate, float left, float right)
    {
        const auto file = txt.getSiblingFile ("append_" + name + ".wav");
        writeWav (*makeBuffer (numChannels, length, left, right), rate, file);
        return file.getFullPathName();
    };

    const auto stereo = makeFile ("stereo", 2, 5000, 48000.0, 0.5f, -0.5f);
    const auto mono   = makeFile ("mono", 1, 3000, 22050.0, 0.25f, 0.0f);
    const auto longer = makeFile ("long", 1, 44100 * 31, 44100.0, 0.125f, 0.0f);
    const auto broken = txt.getSiblingFile ("append_broken.wav");
    broken.replaceWithText ("not audio");

    MainComponent mc (engine);
    mc.showSliceScreen (true);
    auto& se = mc.getSliceEditor();
    auto& wave = se.getWaveform();
    auto& u = se.getUndo();
    se.setChannel (0);
    se.clearUndoHistory();

    auto drop = [&] (const juce::StringArray& files) { wave.filesDropped (files, 10, 10); };
    auto length = [&] { const auto b = engine.getSampleBuffer (0); return b != nullptr ? b->getNumSamples() : 0; };
    auto isAt = [&] (int pos, float left, float right)
    {
        const auto b = engine.getSampleBuffer (0);
        return b != nullptr && b->getNumChannels() == 2 && pos < b->getNumSamples()
            && std::abs (b->getSample (0, pos) - left) < 0.001f && std::abs (b->getSample (1, pos) - right) < 0.001f;
    };

    check (wave.isInterestedInFileDrag ({ stereo, mono }), "the waveform takes audio files");
    check (! wave.isInterestedInFileDrag ({ "/tmp/song.ltproj" }) && mc.isInterestedInFileDrag ({ "/tmp/song.ltproj" }),
           "a project goes to the window");

    // Two files onto a mono sample with slices, tune and BPM
    const auto original = makeBuffer (1, 10000, 0.75f, 0.0f);
    engine.setSample (0, original, 44100.0, "orig");
    u.perform (0, [&] { engine.setSlices (0, { 0, 4000 }); });
    engine.setTuneCents (0, 300);
    engine.setSampleBpm (0, 120.0);
    drop ({ stereo, mono });
    check (length() == 18000, "10000 + 5000 + 3000 samples, nothing resampled (" + juce::String (length()) + ")");
    check (isAt (0, 0.75f, 0.75f) && isAt (9999, 0.75f, 0.75f), "the mono original is on both sides");
    check (isAt (10000, 0.5f, -0.5f) && isAt (14999, 0.5f, -0.5f), "then the stereo file");
    check (isAt (15000, 0.25f, 0.25f) && isAt (17999, 0.25f, 0.25f), "then the mono file, on both sides");
    check (engine.getSlices (0) == std::vector<int> { 0, 4000, 10000, 15000 }, "old slices kept, one new slice per file");
    check (engine.getSampleStart (0) == 0 && engine.getSampleEnd (0) == 18000, "the end point moved along");
    check (juce::exactlyEqual (engine.getSampleRate (0), 44100.0) && engine.getSampleName (0) == "orig"
             && engine.getTuneCents (0) == 300 && juce::exactlyEqual (engine.getSampleBpm (0), 120.0), "rate, name, tune and BPM kept");
    engine.dispatchPendingMessages();
    wave.fileDragEnter ({ stereo }, 10, 10);
    writePng (mc, txt.withFileExtension ("png"));
    wave.fileDragExit ({ stereo });

    // Undo / redo, through to the step from before the drop
    const auto joined = engine.getSampleBuffer (0);
    u.perform (0, [&] { engine.setGainDb (0, 6); });
    se.undo();
    check (engine.getGainDb (0) == 0 && engine.getSampleBuffer (0) == joined, "undo a later edit: still joined");
    se.undo();
    check (engine.getSampleBuffer (0) == original && engine.getSlices (0) == std::vector<int> { 0, 4000 }
             && engine.getSampleEnd (0) == 10000 && juce::exactlyEqual (engine.getSampleBpm (0), 120.0), "undo the drop: the old sample and its slices");
    se.undo();
    check (engine.getSlices (0).size() == 1 && ! u.canUndo (0), "undo the slicing from before the drop");
    se.redo();
    se.redo();
    check (engine.getSampleBuffer (0) == joined && engine.getSlices (0) == std::vector<int> { 0, 4000, 10000, 15000 }
             && engine.getSampleEnd (0) == 18000, "redo both: joined again");
    se.redo();
    check (engine.getGainDb (0) == 6 && ! u.canRedo (0), "redo the later edit");

    // A trimmed end point stays
    se.clearUndoHistory();
    engine.setSample (0, original, 44100.0, "orig");
    engine.setSampleRange (0, 1000, 8000);
    drop ({ stereo });
    check (engine.getSampleStart (0) == 1000 && engine.getSampleEnd (0) == 8000 && length() == 15000, "trimmed S / E points stay");

    // 30 seconds at most
    engine.setSample (0, original, 44100.0, "orig");
    se.clearUndoHistory();
    drop ({ longer, stereo });
    check (length() == 44100 * 30 && engine.getSlices (0).size() == 2, "cut at 30 seconds (" + juce::String (length()) + ")");
    const auto full = engine.getSampleBuffer (0);
    drop ({ stereo });
    check (engine.getSampleBuffer (0) == full && u.getNumUndoLevels (0) == 1, "a full sample takes no more (and no undo step)");
    check (engine.appendSamples (0, { stereo }).message.isNotEmpty(), "... and says so");

    // Unreadable files are skipped
    engine.setSample (0, original, 44100.0, "orig");
    drop ({ broken.getFullPathName() });
    check (engine.getSampleBuffer (0) == original, "an unreadable file changes nothing");
    drop ({ broken.getFullPathName(), stereo });
    check (length() == 15000 && isAt (10000, 0.5f, -0.5f), "... and doesn't stop the others");

    // No sample yet: the first file sets the rate and name
    engine.setSample (0, nullptr, 44100.0, {});
    se.clearUndoHistory();
    drop ({ stereo, mono });
    check (length() == 8000 && juce::exactlyEqual (engine.getSampleRate (0), 48000.0) && engine.getSampleName (0) == "append_stereo"
             && engine.getSlices (0) == std::vector<int> { 0, 5000 } && engine.getSampleEnd (0) == 8000, "empty track: the files become the sample");
    se.undo();
    check (engine.getSampleBuffer (0) == nullptr, "undo: empty again");
    se.redo();

    // Project round trip
    const auto state = ProjectFile::createState (engine, true);
    engine.resetToDefaults();
    ProjectFile::restoreState (engine, state);
    check (length() == 8000 && isAt (0, 0.5f, -0.5f) && isAt (7999, 0.25f, 0.25f)
             && engine.getSlices (0) == std::vector<int> { 0, 5000 }, "the project keeps the joined sample");

    log << (ok ? "APPEND TEST PASSED" : "APPEND TEST FAILED") << "\n";
    std::cout << log;
    txt.replaceWithText (log);
    return ok;
}

//==============================================================================
/** Loads any sample and prints what DETECT and REPITCH make of it (for checking real loops locally). */
inline bool runDetectTest (TrackerEngine& engine, const juce::File& sample, double songBpm)
{
    const auto error = engine.loadSample (0, sample);

    if (error.isNotEmpty())
    {
        std::cout << "load failed: " << error << std::endl;
        return false;
    }

    if (songBpm > 0.0)
        engine.setBpm (songBpm);

    const double bpm = engine.detectSampleBpm (0);
    std::cout << "DETECT: " << juce::String (bpm, 3) << " BPM  (song " << engine.getBpm() << ")" << std::endl;
    engine.repitchToTempo (0);
    std::cout << "REPITCH: " << engine.getTuneCents (0) << " cents" << std::endl;
    return true;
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
                p.setStep (1, r, makeStep (60 + r / 4, 0x40 + r, { Fx::controlChange, 0x4a, static_cast<uint8_t> (r * 4) }));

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
/** Melodic FX on a MIDI OUT track, end to end through the IAC loopback (live playback): track 3
    on MIDI channel 3, bend range 12, 120 BPM (row = 125 ms, tick = 20.8 ms). Checks what arrives
    back at the bus: the J 04 07 arpeggio (one note-on per tick), the S -- 0C slide (bend sent
    before the slid note, rising to the centre), the V 10 10 vibrato (+/- 1 semitone, then back
    at rest), everything on channel 3. Times are relative to the first note-on (row 0, tick 0). */
class MidiOutFxTest  : private juce::MidiInputCallback,
                       private juce::Timer
{
public:
    MidiOutFxTest (TrackerEngine& e, juce::File out, std::function<void()> done)
        : engine (e), outFile (std::move (out)), onDone (std::move (done))
    {
        startTimer (1500);   // let Tracktion finish opening its devices
    }

private:
    static constexpr int track = 2, midiChannel = 3, bendRange = 12;
    static constexpr double rowMs = 125.0, tickMs = rowMs / Fx::ticksPerRow;

    TrackerEngine& engine;
    juce::File outFile;
    std::function<void()> onDone;
    std::unique_ptr<juce::MidiInput> input;
    int stage = 0, attempts = 0;
    double playStartMs = 0;

    struct Msg { double ms; juce::MidiMessage m; };
    juce::CriticalSection lock;
    std::vector<Msg> received;

    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m) override
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        const juce::ScopedLock sl (lock);
        received.push_back ({ now - playStartMs, m });
    }

    void timerCallback() override
    {
        stopTimer();

        if (stage == 0)
        {
            juce::String id, portName;

            for (auto& port : engine.getMidiOutputPorts())
                if (port.name.startsWith ("IAC"))
                {
                    id = port.id;
                    portName = port.name;
                    break;
                }

            for (auto& d : juce::MidiInput::getAvailableDevices())
                if (d.name == portName && portName.isNotEmpty())
                    input = juce::MidiInput::openDevice (d.identifier, this);

            if (input != nullptr)
                input->start();
            else
                id = {};

            if (id.isEmpty() && ++attempts < 20)   // Tracktion scans MIDI devices asynchronously
            {
                startTimer (500);
                return;
            }

            if (id.isEmpty())
            {
                finish ("MIDI OUT FX TEST FAILED: no IAC loopback port available\n");
                return;
            }

            auto& p = engine.getPattern();
            p.clear();
            p.setLength (16);
            p.setStep (track, 0, makeStep (60, 0x7f, { Fx::arpeggio, 0x04, 0x07 }));       // C-3 J 04 07
            p.setStep (track, 2, makeStep (62, 0x7f));                                     // D-3
            p.setStep (track, 4, makeStep (67, 0x7f, { Fx::slide, 0, 0x0c }));             // G-3 S -- 0C: from D-3 over 2 rows
            p.setStep (track, 8, makeStep (60, 0x7f, { Fx::vibrato, 0x10, 0x10 }));        // C-3 V 10 10: 1 cycle / row, +/-1 semi
            p.setStep (track, 9, makeStep (Step::empty, 0, { Fx::vibrato, 0x10, 0x10 }));
            p.setStep (track, 14, makeStep (Step::noteOff, 0));

            engine.setBpm (120.0);
            engine.setMode (track, TrackerEngine::Mode::midiOut);
            engine.setMidiChannel (track, midiChannel);
            engine.setBendRange (track, bendRange);
            engine.setMidiOutputPort (id);
            stage = 1;
            startTimer (1500);
        }
        else if (stage == 1)
        {
            playStartMs = juce::Time::getMillisecondCounterHiRes();
            engine.play (0);
            stage = 2;
            startTimer (2600);   // one 16-row pass = 2 s
        }
        else if (stage == 2)
        {
            engine.stop();
            stage = 3;
            startTimer (500);
        }
        else
        {
            evaluate();
        }
    }

    void evaluate()
    {
        const juce::ScopedLock sl (lock);
        juce::String log;
        bool ok = true;

        auto check = [&] (bool condition, const juce::String& what)
        {
            log << (condition ? "  ok      " : "  FAILED  ") << what << "\n";
            ok = ok && condition;
        };

        const auto firstOn = std::find_if (received.begin(), received.end(), [] (const Msg& e) { return e.m.isNoteOn(); });
        check (firstOn != received.end(), "notes came back through the loopback (" + juce::String (static_cast<int> (received.size())) + " messages)");

        if (firstOn != received.end())
        {
            const double t0 = firstOn->ms;
            auto rowOf = [&] (const Msg& e) { return (e.ms - t0) / rowMs; };
            // Only the first pass (the pattern loops at row 16)
            auto inRows = [&] (const Msg& e, double from, double to) { return rowOf (e) >= from - 0.05 && rowOf (e) < to - 0.05; };

            bool allOnChannel = true;

            for (auto& e : received)
                if (e.m.getChannel() > 0 && rowOf (e) < 15.9)
                    allOnChannel = allOnChannel && e.m.getChannel() == midiChannel;

            check (allOnChannel, "every message on MIDI channel " + juce::String (midiChannel));

            // Arpeggio: 60 64 67 60 64 67, one per tick
            std::vector<Msg> arp;

            for (auto& e : received)
                if (e.m.isNoteOn() && inRows (e, 0, 1))
                    arp.push_back (e);

            juce::String arpText;
            double maxTickError = 0;

            for (size_t i = 0; i < arp.size(); ++i)
            {
                arpText << arp[i].m.getNoteNumber() << " ";
                maxTickError = std::max (maxTickError, std::abs (arp[i].ms - t0 - static_cast<double> (i) * tickMs));
            }

            check (arpText.trim() == "60 64 67 60 64 67", "J 04 07 arpeggio notes: " + arpText.trim());
            check (arp.size() == 6 && maxTickError < 8.0,
                   "arpeggio steps one tick (" + juce::String (tickMs, 1) + " ms) apart, max error " + juce::String (maxTickError, 1) + " ms");

            // Slide: G-3 starts 5 semitones down and rises to the centre within ~2 rows
            std::vector<Msg> slide;

            for (auto& e : received)
                if (e.m.isPitchWheel() && inRows (e, 4, 8))
                    slide.push_back (e);

            const int expectedStart = juce::roundToInt (8192.0 - 5.0 / bendRange * 8192.0);
            bool rising = ! slide.empty();

            for (size_t i = 1; i < slide.size(); ++i)
                rising = rising && slide[i].m.getPitchWheelValue() >= slide[i - 1].m.getPitchWheelValue();

            check (! slide.empty() && slide.front().m.getPitchWheelValue() == expectedStart,
                   "S 0C: first bend at the previous note's pitch (" + juce::String (slide.empty() ? -1 : slide.front().m.getPitchWheelValue())
                     + ", expected " + juce::String (expectedStart) + ")");

            const auto slideBend = std::find_if (received.begin(), received.end(), [&] (const Msg& e) { return e.m.isPitchWheel() && inRows (e, 4, 8); });
            const auto slideNote = std::find_if (received.begin(), received.end(), [&] (const Msg& e) { return e.m.isNoteOn() && e.m.getNoteNumber() == 67 && inRows (e, 4, 5); });
            check (slideBend != received.end() && slideNote != received.end() && slideBend < slideNote,
                   "the bend arrives before the slid G-3 note-on");
            check (rising && ! slide.empty() && slide.back().m.getPitchWheelValue() == 8192 && std::abs (rowOf (slide.back()) - 6.0) < 0.3,
                   "slide rises to the centre in 2 rows (" + juce::String (static_cast<int> (slide.size())) + " bends, last at row "
                     + juce::String (slide.empty() ? 0.0 : rowOf (slide.back()), 2) + ")");

            // Vibrato: +/- 1 semitone (683 at range 12) for 2 rows, then at rest
            int lo = 16383, hi = 0;
            const Msg* lastVib = nullptr;

            for (auto& e : received)
                if (e.m.isPitchWheel() && inRows (e, 8, 11))
                {
                    lo = std::min (lo, e.m.getPitchWheelValue());
                    hi = std::max (hi, e.m.getPitchWheelValue());
                    lastVib = &e;
                }

            check (std::abs (hi - (8192 + 683)) < 40 && std::abs (lo - (8192 - 683)) < 40,
                   "V 10 10 swings +/- 1 semitone (" + juce::String (lo) + " .. " + juce::String (hi) + ")");
            check (lastVib != nullptr && lastVib->m.getPitchWheelValue() == 8192 && rowOf (*lastVib) < 10.3,
                   "vibrato stops after 2 rows with the bend back at the centre");

            int bendsAtRest = 0;

            for (auto& e : received)
                if (e.m.isPitchWheel() && inRows (e, 11, 16))
                    ++bendsAtRest;

            check (bendsAtRest == 0, "no bends while nothing modulates (" + juce::String (bendsAtRest) + ")");
        }

        log << (ok ? "MIDI OUT FX TEST PASSED" : "MIDI OUT FX TEST FAILED") << "\n\nreceived:\n";

        for (auto& e : received)
            log << juce::String (e.ms, 1) << " ms  " << e.m.getDescription() << "\n";

        juce::JUCEApplication::getInstance()->setApplicationReturnValue (ok ? 0 : 1);
        finish (log);
    }

    void finish (const juce::String& text)
    {
        outFile.replaceWithText (text);
        std::cout << text.upToFirstOccurrenceOf ("\n\nreceived:", false, false) << std::endl;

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
            send (juce::MidiMessage::noteOn (1, 60, static_cast<juce::uint8> (100)));
            send (juce::MidiMessage::noteOff (1, 60));
            send (juce::MidiMessage::noteOn (1, 64, static_cast<juce::uint8> (50)));
            send (juce::MidiMessage::noteOn (1, 64, static_cast<juce::uint8> (0)));
            send (juce::MidiMessage::noteOn (3, 67, static_cast<juce::uint8> (127)));   // any channel
            send (juce::MidiMessage::noteOff (3, 67));
            stage = 1;
            startTimer (500);
        }
        else if (stage == 1)
        {
            ui->getPatternEditor().setCursorTrack (1);
            send (juce::MidiMessage::noteOn (1, 62, static_cast<juce::uint8> (90)));
            send (juce::MidiMessage::noteOff (1, 62));
            send (juce::MidiMessage::noteOn (1, 48, static_cast<juce::uint8> (90)));    // below C-3: ignored in SK mode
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

//==============================================================================
/** Delays its track and reports that as latency, like a look-ahead plugin (multitrack REC test). */
class LatencyTestPlugin  : public te::Plugin
{
public:
    static constexpr int delaySamples = 1000;

    LatencyTestPlugin (te::PluginCreationInfo info) : te::Plugin (info) {}
    ~LatencyTestPlugin() override                            { notifyListenersOfDeletion(); }

    static const char* getPluginName()                       { return "Latency Test"; }
    static inline const char* xmlTypeName = "softComputingTrackerLatencyTest";

    juce::String getName() const override                    { return getPluginName(); }
    juce::String getPluginType() override                    { return xmlTypeName; }
    juce::String getSelectableDescription() override         { return getName(); }
    BusLayout getBusses() const override                     { return BusLayout::singleStereoInOut(); }
    int getNumOutputChannelsGivenInputs (int) override       { return 2; }
    bool needsConstantBufferSize() override                  { return false; }
    double getLatencySeconds() override                      { return delaySamples / rate; }
    void initialise (const te::PluginInitialisationInfo& info) override { rate = info.sampleRate; }
    void deinitialise() override                             {}
    void restorePluginStateFromValueTree (const juce::ValueTree&) override {}

    void applyToBuffer (const te::PluginRenderContext& fc) override
    {
        if (fc.destBuffer == nullptr)
            return;

        for (int i = 0; i < fc.bufferNumSamples; ++i)
        {
            for (int ch = 0; ch < juce::jmin (2, fc.destBuffer->getNumChannels()); ++ch)
                std::swap (fc.destBuffer->getWritePointer (ch, fc.bufferStartSample)[i],
                           ring[static_cast<size_t> (ch)][static_cast<size_t> (pos)]);

            pos = (pos + 1) % delaySamples;
        }
    }

private:
    double rate = 44100.0;
    int pos = 0;
    std::array<std::array<float, static_cast<size_t> (delaySamples)>, 2> ring {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LatencyTestPlugin)
};

/** REC, live playback: armed, PLAY opens a take, STOP keeps it going for the 5 s tail and then
    closes it (a stereo WAV at the device rate, ~2 s + 5 s long, sound in the played part);
    PLAY during the tail starts a new take; disarming closes a running take at once.
    Takes go to <out>_takes/ (emptied first). */
class RecordTest  : private juce::Timer
{
public:
    RecordTest (TrackerEngine& e, juce::File out, std::function<void()> done)
        : engine (e), outFile (std::move (out)), onDone (std::move (done)),
          takesDir (outFile.getSiblingFile (outFile.getFileNameWithoutExtension() + "_takes"))
    {
        takesDir.deleteRecursively();
        takesDir.createDirectory();

        auto& rec = engine.getRecorder();
        rec.setFolder (takesDir);
        rec.onTakeFinished = [this] (const juce::File& f) { finished.add (f); };

        auto& p = engine.getPattern (0);
        p.clear();
        p.setLength (16);

        for (int row = 0; row < 16; row += 2)
            p.setStep (0, row, makeStep (60 + (row % 8), 0x30));   // moderate: overlapping plucks at 7F clip

        engine.selectPattern (0);
        engine.setBpm (136.0);
        startTimer (1500);   // let Tracktion open its devices
    }

    ~RecordTest() override
    {
        stopTimer();
        engine.getRecorder().onTakeFinished = nullptr;
    }

private:
    TrackerEngine& engine;
    juce::File outFile;
    std::function<void()> onDone;
    juce::File takesDir;
    juce::Array<juce::File> finished;

    juce::StringArray log;
    bool ok = true;
    int stage = 0;
    double t0 = 0;

    void check (bool cond, const juce::String& what)
    {
        log.add ((cond ? "ok      " : "FAILED  ") + what);
        ok = ok && cond;
    }

    void timerCallback() override
    {
        auto& rec = engine.getRecorder();
        const auto now = juce::Time::getMillisecondCounterHiRes();
        const double elapsed = (now - t0) / 1000.0;

        switch (stage)
        {
            case 0:
                log.add ("device " + juce::String (engine.getEngine().getDeviceManager().getSampleRate()) + " Hz, takes in "
                         + takesDir.getFullPathName());
                check (! rec.isArmed() && ! rec.isRecording(), "starts disarmed, not recording");
                engine.play (0);
                check (! rec.isRecording(), "disarmed: PLAY doesn't record");
                engine.stop();
                check (! rec.isRecording(), "disarmed: STOP leaves nothing open");

                rec.setArmed (true);
                check (rec.isArmed() && ! rec.isRecording(), "armed: waits for PLAY");
                engine.play (0);
                check (rec.isRecording() && ! rec.isInTail(), "armed: PLAY opens a take");
                check (rec.getLastTake().existsAsFile(), "take file created: " + rec.getLastTake().getFileName());
                t0 = now;
                stage = 1;
                startTimer (50);
                break;

            case 1:   // 2 s of playback, then stop
                if (elapsed >= 2.0)
                {
                    engine.stop();
                    check (rec.isRecording() && rec.isInTail(), "STOP: take keeps going (tail)");
                    t0 = now;
                    stage = 2;
                }
                break;

            case 2:
                if (elapsed >= 4.5 && stage == 2)
                {
                    check (rec.isRecording() && finished.isEmpty(), "4.5 s after STOP: still in the tail");
                    stage = 3;
                }
                break;

            case 3:
                if (! rec.isRecording() || elapsed > 9.0)
                {
                    check (! rec.isRecording() && finished.size() == 1, "take closed after the tail ("
                           + juce::String (elapsed, 2) + " s after STOP)");
                    check (elapsed >= 4.9 && elapsed < 6.5, "tail length ~5 s");
                    checkTake (finished.isEmpty() ? juce::File() : finished[0], 7.0);
                    check (rec.isArmed(), "still armed after the take");

                    // PLAY during the tail: a new take
                    engine.play (0);
                    t0 = now;
                    stage = 4;
                }
                break;

            case 4:
                if (elapsed >= 0.5)
                {
                    engine.stop();
                    t0 = now;
                    stage = 5;
                }
                break;

            case 5:
                if (elapsed >= 1.0)
                {
                    const auto firstTake = rec.getLastTake();
                    engine.play (0);
                    check (finished.size() == 2 && finished[1] == firstTake, "PLAY in the tail closes that take");
                    check (rec.isRecording() && rec.getLastTake() != firstTake, "... and starts a new one");

                    if (finished.size() == 2)
                        checkTake (finished[1], 1.5);

                    t0 = now;
                    stage = 6;
                }
                break;

            case 6:
                if (elapsed >= 0.5)
                {
                    rec.setArmed (false);
                    check (! rec.isRecording() && finished.size() == 3, "disarming closes the running take at once");
                    engine.stop();
                    check (! rec.isRecording(), "disarmed: STOP opens nothing");
                    check (takesDir.findChildFiles (juce::File::findFiles, false, "*.wav").size() == 3, "3 takes in the folder");
                    startMultitrack();
                    t0 = now;
                    stage = 7;
                }
                break;

            case 7:
                if (elapsed >= 2.0)
                {
                    engine.stop();
                    rec.setArmed (false);
                    check (finished.size() == 4 && finished[3].isDirectory(), "multitrack: the take is a folder");

                    if (finished.size() == 4)
                        checkMultitrack (finished[3]);

                    finish();
                }
                break;

            default:
                break;
        }
    }

    /** Track 1 plain, track 2 quieter and panned, track 3 with a plugin that adds latency,
        track 4 muted, the others empty. */
    void startMultitrack()
    {
        auto& p = engine.getPattern (0);

        for (int row = 0; row < 16; row += 4)
        {
            p.setStep (1, row + 1, makeStep (67, 0x30));
            p.setStep (2, row + 3, makeStep (72, 0x30));
            p.setStep (3, row + 2, makeStep (48, 0x30));
        }

        p.setMuted (3, true);
        engine.setChannelGainDb (1, -6.0f);
        engine.setChannelPan (1, -0.7f);

        engine.getEngine().getPluginManager().createBuiltInType<LatencyTestPlugin>();
        auto plugin = engine.getEdit().getPluginCache().createNewPlugin (LatencyTestPlugin::xmlTypeName, {});
        te::getAudioTracks (engine.getEdit())[2]->pluginList.insertPlugin (plugin, 2, nullptr);   // behind [Sequencer] [Slicer]

        auto& rec = engine.getRecorder();
        auto f = rec.getFormat();
        f.multitrack = true;
        f.fileName = "multi";
        rec.setFormat (f);
        rec.setArmed (true);
        engine.play (0);
        check (rec.isRecording() && rec.getLastTake().getFileName() == "multi", "multitrack: PLAY opens a folder");
        check (rec.getLastTake().findChildFiles (juce::File::findFiles, false, "*.wav").size() == 9, "master + 8 tracks being written");
    }

    void checkMultitrack (const juce::File& dir)
    {
        juce::StringArray names;

        for (const auto& f : dir.findChildFiles (juce::File::findFiles, false))
            names.add (f.getFileName());

        names.sort (false);
        check (names.joinIntoString (" ") == "Master.wav Track1.wav Track2.wav Track3.wav",
               "silent, muted and empty tracks dropped: " + names.joinIntoString (" "));

        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::vector<juce::AudioBuffer<float>> audio;

        for (const auto& name : names)
        {
            std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (dir.getChildFile (name)));

            if (reader == nullptr)
            {
                check (false, "readable: " + name);
                return;
            }

            const auto length = static_cast<int> (reader->lengthInSamples);
            audio.emplace_back (2, length);
            reader->read (&audio.back(), 0, length, 0, true, true);
            log.add ("        " + name + ": " + juce::String (length) + " samples, peak "
                     + juce::String (juce::Decibels::gainToDecibels (audio.back().getMagnitude (0, length)), 1) + " dB");
        }

        if (audio.size() != 4)
            return;

        const int length = audio[0].getNumSamples();
        const bool sameLength = length > 0 && std::all_of (audio.begin(), audio.end(),
                                                           [length] (const auto& b) { return b.getNumSamples() == length; });
        check (sameLength, "all files the same length");

        if (! sameLength)
            return;

        check (audio[2].getRMSLevel (0, 0, length) > 1.5f * audio[2].getRMSLevel (1, 0, length), "post fader: track 2 is panned left");

        // The tracks add up to the master, but for its fader: any slip or latency error leaves a residue
        juce::AudioBuffer<float> sum (2, length);
        sum.clear();

        for (size_t i = 1; i < audio.size(); ++i)
            for (int ch = 0; ch < 2; ++ch)
                sum.addFrom (ch, 0, audio[i], ch, 0, length);

        const float gain = juce::Decibels::decibelsToGain (TrackerEngine::defaultMasterGainDb);
        double residue = 0, total = 0;

        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < length; ++i)
            {
                const double m = static_cast<double> (audio[0].getSample (ch, i));
                residue += juce::square (m - static_cast<double> (sum.getSample (ch, i) * gain));
                total += m * m;
            }

        const double dB = 10.0 * std::log10 (juce::jmax (1.0e-20, residue) / juce::jmax (1.0e-20, total));
        check (total > 0 && dB < -60.0, "tracks add up to the master, plugin latency included (residue " + juce::String (dB, 1) + " dB)");
    }

    /** Opens a take: stereo, device rate, ~expectedSeconds long, not silent at the start. */
    void checkTake (const juce::File& f, double expectedSeconds)
    {
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (f));

        check (reader != nullptr, "take readable: " + f.getFileName());

        if (reader == nullptr)
            return;

        const double secs = static_cast<double> (reader->lengthInSamples) / reader->sampleRate;
        const double deviceRate = engine.getEngine().getDeviceManager().getSampleRate();
        log.add ("        " + f.getFileName() + ": " + juce::String (secs, 3) + " s, " + juce::String (reader->sampleRate)
                 + " Hz, " + juce::String (static_cast<int> (reader->numChannels)) + " ch, " + juce::String (static_cast<int> (reader->bitsPerSample)) + " bit, "
                 + juce::String (f.getSize() / 1024) + " KB");

        check (reader->numChannels == 2 && reader->bitsPerSample == 24, "stereo 24-bit");
        check (std::abs (reader->sampleRate - deviceRate) < 1.0, "at the device sample rate");
        check (std::abs (secs - expectedSeconds) < 0.35, "length ~" + juce::String (expectedSeconds, 1) + " s");

        const auto played = static_cast<int> (juce::jmin (static_cast<juce::int64> (reader->sampleRate * 1.0), reader->lengthInSamples));
        juce::AudioBuffer<float> buf (2, played);
        reader->read (&buf, 0, played, 0, true, true);
        const float peak = buf.getMagnitude (0, played);
        log.add ("        peak in the first second: " + juce::String (juce::Decibels::gainToDecibels (peak), 1) + " dB");
        check (peak > 0.01f, "sound in the played part");
        check (peak < 0.99f, "no clipping (the tap doesn't double / overload the signal)");
    }

    void finish()
    {
        stopTimer();
        engine.stop();
        log.add (juce::String ("rectest ") + (ok ? "PASSED" : "FAILED"));
        outFile.replaceWithText (log.joinIntoString ("\n"));
        std::cout << log.joinIntoString ("\n") << std::endl;

        if (onDone)
            juce::MessageManager::callAsync (onDone);
    }
};

/** Apple's own Audio Unit editors take being removed from their window as "being deleted": put back in
    another native window they assert, or crash with a use-after-free when that one is closed. So a plugin
    window must have its final native window before the editor goes in. Opens and closes each of them twice
    (mac only; run with NSZombieEnabled=YES to turn any use-after-free into a certain crash). */
inline bool runAudioUnitWindowTest (TrackerEngine& engine, const juce::File& outTxt)
{
    juce::StringArray report;
    bool ok = true;

    auto check = [&] (bool condition, const juce::String& what)
    {
        report.add ((condition ? "ok    " : "FAIL  ") + what);
        std::cout << report[report.size() - 1] << std::endl;
        ok = ok && condition;
        return condition;
    };

   #if JUCE_MAC
    // AUDynamicsProcessor, AUDelay, AUGraphicEQ, AUMultibandCompressor, AUMatrixReverb, AUNBandEQ
    for (const char* type : { "dcmp", "dely", "greq", "mcmp", "mrev", "nbeq" })
    {
        juce::OwnedArray<juce::PluginDescription> found;

        for (auto* format : engine.getEngine().getPluginManager().pluginFormatManager.getFormats())
            if (format->getName() == "AudioUnit")
                format->findAllTypesForFile (found, "AudioUnit:Effects/aufx," + juce::String (type) + ",appl");

        if (! check (! found.isEmpty(), juce::String (type) + " found"))
            continue;

        engine.getEngine().getPluginManager().knownPluginList.addType (*found[0]);

        if (! check (engine.loadMasterEffect (0, *found[0]).isEmpty(), found[0]->name + " loaded"))
            continue;

        auto& state = *engine.getMasterEffect (0)->windowState;

        for (int pass = 1; pass <= 2; ++pass)
        {
            state.showWindowExplicitly();
            juce::MessageManager::getInstance()->runDispatchLoopUntil (300);

            const auto* window = state.pluginWindow.get();
            check (window != nullptr && window->getHeight() > 60,
                   found[0]->name + " window " + juce::String (pass) + ": "
                     + (window != nullptr ? window->getLocalBounds().toString() : juce::String ("none")));

            state.closeWindowExplicitly();
            juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
            check (! state.isWindowShowing(), found[0]->name + " closed");
        }

        engine.removeMasterEffect (0);
    }
   #else
    juce::ignoreUnused (engine);
    report.add ("skipped: Audio Units are mac only");
   #endif

    report.add (ok ? "auwindowtest PASSED" : "auwindowtest FAILED");
    std::cout << report[report.size() - 1] << std::endl;
    outTxt.replaceWithText (report.joinIntoString ("\n") + "\n");
    return ok;
}

} // namespace lt::selftest
