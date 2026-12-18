#pragma once

#include <JuceHeader.h>
#include <vector>

namespace lt
{

//==============================================================================
/**
    Scale lock for note entry (computer keyboard and MIDI IN). A selection of
    SuperCollider's Scale.directory (12-TET only) plus a few common extras
    (bebop, blues, sakura, flamenco, Arabic maqam approximations).

    A key outside the scale is forced to the nearest scale note; when two scale
    notes are equally close, the lower one wins.
*/
struct Scale
{
    const char* name;        // shown in the SCALE menu / button, saved in projects
    const char* group;       // SCALE menu submenu
    std::vector<int> degrees;   // semitones above the root, ascending, starting at 0
};

struct Scales
{
    static const std::vector<Scale>& all()
    {
        static const std::vector<Scale> scales
        {
            { "Chromatic",          "",              { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } },

            { "Ionian (Major)",     "Greek modes",   { 0, 2, 4, 5, 7, 9, 11 } },
            { "Dorian",             "Greek modes",   { 0, 2, 3, 5, 7, 9, 10 } },
            { "Phrygian",           "Greek modes",   { 0, 1, 3, 5, 7, 8, 10 } },
            { "Lydian",             "Greek modes",   { 0, 2, 4, 6, 7, 9, 11 } },
            { "Mixolydian",         "Greek modes",   { 0, 2, 4, 5, 7, 9, 10 } },
            { "Aeolian (Minor)",    "Greek modes",   { 0, 2, 3, 5, 7, 8, 10 } },
            { "Locrian",            "Greek modes",   { 0, 1, 3, 5, 6, 8, 10 } },
            { "Harmonic Minor",     "Greek modes",   { 0, 2, 3, 5, 7, 8, 11 } },
            { "Melodic Minor",      "Greek modes",   { 0, 2, 3, 5, 7, 9, 11 } },

            { "Major Pentatonic",   "Pentatonic",    { 0, 2, 4, 7, 9 } },
            { "Minor Pentatonic",   "Pentatonic",    { 0, 3, 5, 7, 10 } },
            { "Ritusen",            "Pentatonic",    { 0, 2, 5, 7, 9 } },
            { "Egyptian",           "Pentatonic",    { 0, 2, 5, 7, 10 } },

            { "Bebop Dominant",     "Jazz / Blues",  { 0, 2, 4, 5, 7, 9, 10, 11 } },
            { "Bebop Major",        "Jazz / Blues",  { 0, 2, 4, 5, 7, 8, 9, 11 } },
            { "Blues",              "Jazz / Blues",  { 0, 3, 5, 6, 7, 10 } },
            { "Major Blues",        "Jazz / Blues",  { 0, 2, 3, 4, 7, 9 } },

            { "Flamenco",           "Mediterranean", { 0, 1, 4, 5, 7, 8, 10 } },   // Phrygian dominant = SC "spanish", maqam Hijaz
            { "Neapolitan Major",   "Mediterranean", { 0, 1, 3, 5, 7, 9, 11 } },
            { "Neapolitan Minor",   "Mediterranean", { 0, 1, 3, 5, 7, 8, 11 } },
            { "Hijaz Kar",          "Arabic",        { 0, 1, 4, 5, 7, 8, 11 } },   // double harmonic
            { "Arabian",            "Arabic",        { 0, 2, 4, 5, 6, 8, 10 } },   // major Locrian
            { "Nikriz",             "Arabic",        { 0, 2, 3, 6, 7, 9, 10 } },

            { "Hirajoshi",          "Japanese",      { 0, 2, 3, 7, 8 } },
            { "Sakura (In)",        "Japanese",      { 0, 1, 5, 7, 8 } },
            { "Iwato",              "Japanese",      { 0, 1, 5, 6, 10 } },
            { "Kumoi",              "Japanese",      { 0, 2, 3, 7, 9 } },

            { "Chinese",            "Chinese",       { 0, 4, 6, 7, 11 } },
            { "Jiao",               "Chinese",       { 0, 3, 5, 8, 10 } },
            { "Zhi",                "Chinese",       { 0, 2, 5, 7, 9 } },

            { "Pelog",              "Java / Bali",   { 0, 1, 3, 7, 8 } },          // 12-TET approximation (Bali selisir)
            { "Slendro",            "Java / Bali",   { 0, 2, 5, 7, 10 } },         // 12-TET approximation
        };

        return scales;
    }

    static constexpr int chromatic = 0;

    static int numScales()                          { return static_cast<int> (all().size()); }

    static const Scale& get (int index)
    {
        return all()[static_cast<size_t> (juce::jlimit (0, numScales() - 1, index))];
    }

    /** Index by name (projects), or -1. */
    static int indexOf (const juce::String& name)
    {
        for (int i = 0; i < numScales(); ++i)
            if (name.equalsIgnoreCase (all()[static_cast<size_t> (i)].name))
                return i;

        return -1;
    }

    static const char* rootName (int root)
    {
        static constexpr std::array<const char*, 12> names { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return names[static_cast<size_t> (((root % 12) + 12) % 12)];
    }

    static bool contains (int scaleIndex, int root, int note)
    {
        const int pc = (((note - root) % 12) + 12) % 12;

        for (auto d : get (scaleIndex).degrees)
            if (d == pc)
                return true;

        return false;
    }

    /** The nearest note of the scale (ties: the lower one), kept within MIDI 0..127. */
    static int quantise (int note, int scaleIndex, int root)
    {
        note = juce::jlimit (0, 127, note);

        if (scaleIndex == chromatic)
            return note;

        for (int distance = 0; distance < 12; ++distance)
        {
            if (note - distance >= 0 && contains (scaleIndex, root, note - distance))
                return note - distance;

            if (note + distance <= 127 && contains (scaleIndex, root, note + distance))
                return note + distance;
        }

        return note;
    }
};

} // namespace lt
