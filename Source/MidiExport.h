#pragma once

#include "TrackerEngine.h"
#include <algorithm>
#include <vector>

namespace lt::MidiExport
{

/** Export of patterns to a Standard MIDI File (format 1): a tempo track plus one track per
    tracker channel, channel n on MIDI channel n+1. Timing and note rules follow the sequencer
    (TrackerSequencerPlugin::scheduleRow): a new note ends the previous one, "===" releases it,
    D / X / R / J / Y / I and the roll CC are honoured, C / B / G / A are written as MIDI messages.
    Not exported: the pitch-bend modulation of S (slide) and V (vibrato) and the MIDI 2.0 per-note
    messages N / P.
*/
constexpr int ticksPerQuarter = 960;
constexpr int rowsPerBeat = 4;                                 // the sequencer's default (never changed)
constexpr int ticksPerRow = ticksPerQuarter / rowsPerBeat;     // 240 (divisible by Fx::ticksPerRow)
constexpr int maxRepetitions = 99;

/** "A01" .. "H16" -> pattern index, or -1. */
inline int parsePatternName (juce::String s)
{
    s = s.trim().toUpperCase();

    if (s.length() < 2 || s[0] < 'A' || s[0] >= static_cast<juce::juce_wchar> ('A' + PatternBank::numBanks))
        return -1;

    const auto digits = s.substring (1);

    if (! digits.containsOnly ("0123456789"))
        return -1;

    const int n = digits.getIntValue();
    return juce::isPositiveAndBelow (n - 1, PatternBank::patternsPerBank)
             ? static_cast<int> (s[0] - 'A') * PatternBank::patternsPerBank + n - 1 : -1;
}

/** "A01 A02x2, B01-B04": names separated by spaces or commas; "NAMExN" repeats a pattern N times,
    "NAME-NAME" is a range. Returns an error message, or {} on success. */
inline juce::String parsePatternList (const juce::String& text, std::vector<int>& out)
{
    out.clear();
    auto tokens = juce::StringArray::fromTokens (text, " ,;\t", "");
    tokens.removeEmptyStrings();

    if (tokens.isEmpty())
        return "Enter at least one pattern, e.g. A01 or A01-A04.";

    for (auto token : tokens)
    {
        int times = 1;
        const int x = juce::jmax (token.lastIndexOfIgnoreCase ("x"), token.lastIndexOf ("*"));

        if (x > 0 && token.substring (x + 1).isNotEmpty() && token.substring (x + 1).containsOnly ("0123456789"))
        {
            times = juce::jlimit (1, maxRepetitions, token.substring (x + 1).getIntValue());
            token = token.substring (0, x);
        }

        const int dash = token.indexOfChar ('-');
        const int first = parsePatternName (dash < 0 ? token : token.substring (0, dash));
        const int last  = dash < 0 ? first : parsePatternName (token.substring (dash + 1));

        if (first < 0 || last < 0)
            return "\"" + token + "\" is not a pattern (A01 .. H16).";

        for (int t = 0; t < times; ++t)
            for (int p = juce::jmin (first, last); p <= juce::jmax (first, last); ++p)
                out.push_back (p);
    }

    return {};
}

//==============================================================================
namespace detail
{
    enum class Kind { noteOn, noteOff, release, cc, bend, program, polyPressure, arpNote, chordNote };

    struct Ev
    {
        juce::int64 tick;
        Kind kind;
        int note = -1;   // -1 = the sounding note
        int a = 0, b = 0;
    };

    inline void schedulePattern (std::vector<Ev>& evs, const Pattern& pat, int track, juce::int64 start,
                                 int rollCC, int chordVoices, int& patternPass, int& lastNote, juce::Random& random)
    {
        constexpr int tickLen = ticksPerRow / Fx::ticksPerRow;

        for (int row = 0; row < pat.getLength(); ++row)
        {
            const auto step = pat.getStep (track, row);
            const juce::int64 rowTick = start + static_cast<juce::int64> (row) * ticksPerRow;
            juce::int64 pos = rowTick;

            // Ixxyy / Yvv: the row is skipped whole
            if (auto* c = step.findFx (Fx::loopCondition); c != nullptr && c->value > 0)
                if (patternPass % c->value != juce::jlimit (1, static_cast<int> (c->value), static_cast<int> (c->index)) - 1)
                    continue;

            if (auto* p = step.findFx (Fx::probability))
                if (! (random.nextInt (127) < p->value))
                    continue;

            // The pattern's swing: the odd rows come late
            pos += static_cast<juce::int64> (std::llround (Pattern::swingDelayRows (pat.getSwing(), row) * ticksPerRow));

            if (auto* d = step.findFx (Fx::noteDelay))
                pos += juce::jmin (static_cast<int> (d->value), Fx::ticksPerRow - 1) * tickLen;

            std::array<int, Chords::maxVoices> chord {};
            const int chordSize = step.isNote() ? Chords::build (step, step.note, chordVoices, chord) : 1;
            const int rowNote = step.isNote() ? (chordSize > 1 ? chord[0] : step.note) : -1;
            const int hitNote = chordSize > 1 ? -1 : rowNote;   // repeat hits re-strike the whole chord
            const int retrigVel = step.isNote() ? step.velocity : -1;   // -1 = the sounding note's

            for (auto& f : step.fx)
            {
                if (f.command == Fx::controlChange && f.index != rollCC)  evs.push_back ({ pos, Kind::cc, -1, f.index, f.value });
                if (f.command == Fx::pitchBend)                            evs.push_back ({ pos, Kind::bend, -1, f.value, 0 });
                if (f.command == Fx::programChange)                        evs.push_back ({ pos, Kind::program, -1, f.value, 0 });
            }

            if (step.isNote())
            {
                evs.push_back ({ pos, Kind::noteOn, rowNote, step.velocity, 0 });

                for (int k = 1; k < chordSize; ++k)
                    evs.push_back ({ pos, Kind::chordNote, chord[static_cast<size_t> (k)], step.velocity, 0 });

                lastNote = step.note;
            }
            else if (step.isNoteOff())
            {
                evs.push_back ({ pos, Kind::release });
            }

            for (auto& f : step.fx)
            {
                switch (f.command)
                {
                    case Fx::polyPressure:
                        evs.push_back ({ pos, Kind::polyPressure, rowNote, f.value, 0 });
                        break;

                    case Fx::noteCut:
                        evs.push_back ({ pos + f.value * tickLen, Kind::noteOff, rowNote, 0, 0 });
                        break;

                    case Fx::retrigger:
                        if (f.value > 0)
                            for (int t = f.value; t < Fx::ticksPerRow; t += f.value)
                                evs.push_back ({ pos + t * tickLen, Kind::noteOn, hitNote, retrigVel, 0 });
                        break;

                    case Fx::controlChange:
                        if (f.index == rollCC && f.value > 0)
                        {
                            // vv hits per beat starting with the row's note
                            const double interval = static_cast<double> (ticksPerRow) * rowsPerBeat / f.value;

                            for (int k = 1; k < TrackerSequencerPlugin::maxRollHits && k * interval < ticksPerRow - 0.5; ++k)
                                evs.push_back ({ pos + static_cast<juce::int64> (std::llround (k * interval)), Kind::noteOn, hitNote, retrigVel, 0 });
                        }
                        break;

                    case Fx::arpeggio:
                        if (lastNote >= 0 && (f.index > 0 || f.value > 0))
                        {
                            const std::array<int, 3> offsets { 0, f.index, f.value };

                            for (int t = 0; t < Fx::ticksPerRow; ++t)
                                if (const int n = lastNote + offsets[static_cast<size_t> (t % 3)]; n <= 127)
                                    evs.push_back ({ pos + t * tickLen, Kind::arpNote, n, retrigVel, 0 });
                        }
                        break;

                    default:
                        break;
                }
            }
        }
    }

    /** One channel's events -> MIDI messages, with the sequencer's monophonic note handling. */
    inline juce::MidiMessageSequence render (std::vector<Ev>& evs, int midiChannel, juce::int64 endTick)
    {
        std::stable_sort (evs.begin(), evs.end(), [] (const Ev& x, const Ev& y) { return x.tick < y.tick; });

        juce::MidiMessageSequence seq;
        int active = -1, activeVel = 100;
        std::vector<int> extras;   // the other notes of a chord sounding with `active`

        auto add = [&] (juce::MidiMessage m, juce::int64 t) { m.setTimeStamp (static_cast<double> (t)); seq.addEvent (m); };
        auto release = [&] (juce::int64 t)
        {
            for (auto n : extras)
                add (juce::MidiMessage::noteOff (midiChannel, n), t);

            extras.clear();

            if (active >= 0)
                add (juce::MidiMessage::noteOff (midiChannel, active), t);

            active = -1;
        };
        auto start = [&] (int note, int vel, juce::int64 t)
        {
            release (t);
            activeVel = juce::jlimit (1, 127, vel);
            active = note;
            add (juce::MidiMessage::noteOn (midiChannel, note, static_cast<juce::uint8> (activeVel)), t);
        };

        for (auto& e : evs)
        {
            switch (e.kind)
            {
                case Kind::noteOn:
                {
                    const int note = e.note >= 0 ? e.note : active;   // R / roll on a row without a note repeats the sounding one

                    if (note >= 0)
                    {
                        const auto keep = e.note < 0 ? extras : std::vector<int>();   // a repeat strikes the chord again
                        start (note, e.a >= 0 ? e.a : activeVel, e.tick);

                        for (auto n : keep)
                        {
                            add (juce::MidiMessage::noteOn (midiChannel, n, static_cast<juce::uint8> (activeVel)), e.tick);
                            extras.push_back (n);
                        }
                    }

                    break;
                }

                case Kind::chordNote:
                    if (active >= 0 && e.note != active && std::find (extras.begin(), extras.end(), e.note) == extras.end())
                    {
                        add (juce::MidiMessage::noteOn (midiChannel, e.note, static_cast<juce::uint8> (activeVel)), e.tick);
                        extras.push_back (e.note);
                    }

                    break;

                case Kind::noteOff:   if (e.note >= 0 && e.note == active) release (e.tick); break;
                case Kind::release:   release (e.tick); break;
                case Kind::arpNote:   if (active >= 0 && e.note != active) start (e.note, e.a >= 0 ? e.a : activeVel, e.tick); break;

                case Kind::cc:        add (juce::MidiMessage::controllerEvent (midiChannel, e.a, e.b), e.tick); break;
                case Kind::program:   add (juce::MidiMessage::programChange (midiChannel, e.a), e.tick); break;
                case Kind::bend:      add (juce::MidiMessage::pitchWheel (midiChannel, juce::jlimit (0, 16383, e.a * 128)), e.tick); break;

                case Kind::polyPressure:
                    if (const int n = e.note >= 0 ? e.note : active; n >= 0)
                        add (juce::MidiMessage::aftertouchChange (midiChannel, n, e.a), e.tick);
                    break;
            }
        }

        release (endTick);
        seq.updateMatchedPairs();
        return seq;
    }
}

//==============================================================================
/** Writes `sequence` (pattern indices, played one after the other) to `file`. Returns an error or {}. */
inline juce::String write (TrackerEngine& engine, const std::vector<int>& sequence, const juce::File& file)
{
    if (sequence.empty())
        return "Nothing to export.";

    juce::int64 totalRows = 0;

    for (auto p : sequence)
        totalRows += engine.getPattern (p).getLength();

    const juce::int64 endTick = totalRows * ticksPerRow;

    juce::MidiFile midi;
    midi.setTicksPerQuarterNote (ticksPerQuarter);

    // Track 0: tempo, time signature, name
    {
        juce::MidiMessageSequence conductor;
        auto name = juce::MidiMessage::textMetaEvent (3, "Soft Computing Tracker");
        name.setTimeStamp (0);
        conductor.addEvent (name);
        auto tempo = juce::MidiMessage::tempoMetaEvent (static_cast<int> (std::llround (60.0e6 / engine.getBpm())));
        tempo.setTimeStamp (0);
        conductor.addEvent (tempo);
        auto sig = juce::MidiMessage::timeSignatureMetaEvent (4, 4);
        sig.setTimeStamp (0);
        conductor.addEvent (sig);
        midi.addTrack (conductor);
    }

    juce::Random random;

    for (int track = 0; track < TrackerEngine::numChannels; ++track)
    {
        std::vector<detail::Ev> evs;
        int passes = 0, lastNote = -1, previous = -1;
        juce::int64 start = 0;

        for (auto p : sequence)
        {
            passes = p == previous ? passes + 1 : 0;   // the I command counts consecutive passes of a pattern
            previous = p;
            detail::schedulePattern (evs, engine.getPattern (p), track, start, engine.getRollCC (track), engine.getChordVoices (track), passes, lastNote, random);
            start += static_cast<juce::int64> (engine.getPattern (p).getLength()) * ticksPerRow;
        }

        auto seq = detail::render (evs, track + 1, endTick);
        auto name = juce::MidiMessage::textMetaEvent (3, "Track " + juce::String (track + 1));
        name.setTimeStamp (0);
        seq.addEvent (name);
        midi.addTrack (seq);
    }

    if (file.existsAsFile() && ! file.deleteFile())
        return "Couldn't replace " + file.getFullPathName();

    juce::FileOutputStream out (file);

    if (out.failedToOpen())
        return "Couldn't write " + file.getFullPathName();

    if (! midi.writeTo (out, 1))
        return "Writing the MIDI file failed.";

    return {};
}

} // namespace lt::MidiExport
