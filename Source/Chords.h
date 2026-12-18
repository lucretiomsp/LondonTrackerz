#pragma once

#include "Pattern.h"
#include <algorithm>
#include <array>

namespace lt::Chords
{

/** The most notes a chord can have (the root included). Sample tracks are mono, see TrackerEngine::getChordVoices. */
constexpr int maxVoices = 5;

struct Type
{
    const char* name;
    int count;
    std::array<int, maxVoices> offsets;   // semitones above the root, ascending
};

/** The chord table of the H command (index = the INDEX field, shown in hex). */
inline const std::array<Type, 22>& types() noexcept
{
    static const std::array<Type, 22> table { {
        { "maj",   3, { 0, 4, 7 } },              // 00
        { "min",   3, { 0, 3, 7 } },              // 01
        { "dim",   3, { 0, 3, 6 } },              // 02
        { "aug",   3, { 0, 4, 8 } },              // 03
        { "sus2",  3, { 0, 2, 7 } },              // 04
        { "sus4",  3, { 0, 5, 7 } },              // 05
        { "6",     4, { 0, 4, 7, 9 } },           // 06
        { "m6",    4, { 0, 3, 7, 9 } },           // 07
        { "7",     4, { 0, 4, 7, 10 } },          // 08
        { "maj7",  4, { 0, 4, 7, 11 } },          // 09
        { "m7",    4, { 0, 3, 7, 10 } },          // 0A
        { "mmaj7", 4, { 0, 3, 7, 11 } },          // 0B
        { "m7b5",  4, { 0, 3, 6, 10 } },          // 0C
        { "dim7",  4, { 0, 3, 6, 9 } },           // 0D
        { "7sus4", 4, { 0, 5, 7, 10 } },          // 0E
        { "add9",  4, { 0, 4, 7, 14 } },          // 0F
        { "madd9", 4, { 0, 3, 7, 14 } },          // 10
        { "9",     5, { 0, 4, 7, 10, 14 } },      // 11
        { "maj9",  5, { 0, 4, 7, 11, 14 } },      // 12
        { "m9",    5, { 0, 3, 7, 10, 14 } },      // 13
        { "6/9",   5, { 0, 4, 7, 9, 14 } },       // 14
        { "power", 3, { 0, 7, 12 } },             // 15
    } };

    return table;
}

/** True for the chord commands (K xx yy intervals, H tt yy type + inversion). */
inline bool isChordCommand (int c) noexcept     { return c == Fx::chordIntervals || c == Fx::chordType; }

/** The chord a row asks for: its notes for the root `rootNote`, ascending, no duplicates, none above 127,
    cut to `maxNotes` (the highest go first). Returns how many were written into `out`; out[0] is the
    note that plays as the track's main note (the lowest). 1 = just the root: no chord command,
    or `maxNotes` is 1 (sample tracks are mono).
*/
inline int build (const Step& step, int rootNote, int maxNotes, std::array<int, maxVoices>& out) noexcept
{
    out[0] = rootNote;
    int n = 1;

    const FxSlot* slot = nullptr;

    for (auto& f : step.fx)
        if (isChordCommand (f.command)) { slot = &f; break; }

    if (slot == nullptr || maxNotes <= 1)
        return 1;

    std::array<int, maxVoices> pitches {};
    int count = 0;

    if (slot->command == Fx::chordIntervals)
    {
        pitches[0] = rootNote;
        count = 1;

        for (int offset : { static_cast<int> (slot->index), static_cast<int> (slot->value) })
            if (offset > 0)
                pitches[static_cast<size_t> (count++)] = rootNote + offset;
    }
    else
    {
        const auto& table = types();
        const auto& type = table[static_cast<size_t> (std::min<int> (slot->index, static_cast<int> (table.size()) - 1))];
        std::array<int, maxVoices> notes {};

        for (int i = 0; i < type.count; ++i)
            notes[static_cast<size_t> (i)] = rootNote + type.offsets[static_cast<size_t> (i)];

        // Inversion: the lowest `inv` notes move up an octave
        const int inv = std::min<int> (slot->value, type.count - 1);

        for (int i = 0; i < inv; ++i)
            notes[static_cast<size_t> (i)] += 12;

        count = type.count;
        std::copy (notes.begin(), notes.begin() + count, pitches.begin());
    }

    std::sort (pitches.begin(), pitches.begin() + count);

    // Drop what the MIDI range, duplicates and the voice limit don't allow
    n = 0;

    for (int i = 0; i < count && n < std::min (maxNotes, maxVoices); ++i)
    {
        const int p = pitches[static_cast<size_t> (i)];

        if (p < 0 || p > 127 || (n > 0 && out[static_cast<size_t> (n) - 1] == p))
            continue;

        out[static_cast<size_t> (n++)] = p;
    }

    if (n == 0)   // (root above the range: nothing left, keep the plain note)
    {
        out[0] = rootNote;
        return 1;
    }

    return n;
}

} // namespace lt::Chords
