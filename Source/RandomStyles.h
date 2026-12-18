#pragma once

#include <JuceHeader.h>
#include <array>
#include <vector>

namespace lt
{

//==============================================================================
/**
    Styles for the pattern's right-click > Random > <style> (see docs/RANDOM.md).
    A style is just a set of numbers; PatternEditor::randomFillStyle turns it into notes.
    Rows are 1/16 notes, so onset[i] is the chance that a note starts on 16th i of the bar
    (row % 16). To add a style: append a line to all() — the menu order is the table order.
*/
struct RandomStyle
{
    enum class Mode
    {
        random,    // each note picked freely from the pool
        walk,      // each note a few scale steps from the previous one
        arp,       // up and down through the pool
        motif      // one bar of rhythm + pitches, repeated with a few mutations
    };

    const char* name;
    int low, high;                 // MIDI note range
    const char* scale;             // used when no SCALE is selected ("Chromatic" = anything)
    Mode mode;
    std::array<float, 16> onset;   // chance of a note per 16th of the bar
    float noteOff;                 // chance that a note is cut on the following empty row (staccato)
    float rootBias;                // chance the note is the scale root instead of a free pick
    float octaveJump;              // chance the note jumps an octave up/down
    float accent;                  // chance of an accented (loud) note
    int velNormal, velAccent;      // 0 for velNormal = random 40..127 (Chaos)
    int walkStep;                  // walk: max scale steps per note
};

struct RandomStyles
{
    static const std::vector<RandomStyle>& all()
    {
        using M = RandomStyle::Mode;

        //                                               low high scale                 mode        onset on each 16th of the bar                                        off  root oct  acc  vel  acc  walk
        static const std::vector<RandomStyle> styles
        {
            { "Chiptune",  60, 84, "Major Pentatonic", M::walk,   { .9f,.9f,.9f,.9f, .9f,.9f,.9f,.9f, .9f,.9f,.9f,.9f, .9f,.9f,.9f,.9f },        0.f, .10f, .25f, .20f, 100, 127, 2 },
            { "Electro",   36, 60, "Minor Pentatonic", M::motif,  { 1,0,0,.6f, 0,0,.7f,0, .9f,0,0,.5f, 0,.6f,0,.4f },                  .6f, .35f, .10f, .30f,  95, 127, 0 },
            { "House",     36, 60, "Dorian",           M::motif,  { 0,0,.9f,0, 0,0,.9f,0, 0,0,.9f,0, 0,.3f,.9f,0 },                  .5f, .30f, .15f, .30f,  95, 120, 0 },
            { "DnB",       28, 52, "Minor Pentatonic", M::random, { .9f,0,.2f,0, 0,.1f,.6f,0, .1f,0,.8f,0, 0,.2f,.4f,0 },         .5f, .50f, .10f, .25f, 100, 127, 0 },
            { "Dubstep",   24, 48, "Phrygian",         M::random, { .9f,0,0,0, 0,0,0,.3f, .6f,0,0,0, 0,0,.3f,0 },                 0.f, .60f, .15f, .30f, 105, 127, 0 },
            { "Breakbeat", 36, 60, "Minor Pentatonic", M::random, { .9f,0,.3f,0, 0,.5f,0,.6f, 0,.5f,.4f,0, .3f,0,.6f,.3f },       .3f, .35f, .10f, .25f, 100, 127, 0 },
            { "Arp",       48, 84, "Aeolian (Minor)",  M::arp,    { 1,1,1,1, 1,1,1,1, 1,1,1,1, 1,1,1,1 },                        0.f, 0.f,  0.f,  .15f,  95, 120, 1 },
            { "Chaos",     24, 96, "Chromatic",        M::random, { .5f,.5f,.5f,.5f, .5f,.5f,.5f,.5f, .5f,.5f,.5f,.5f, .5f,.5f,.5f,.5f },        .3f, .05f, .30f, .50f,   0, 127, 0 },
            { "Techno",    36, 60, "Minor Pentatonic", M::motif,  { .95f,.4f,.9f,.4f, .95f,.4f,.9f,.4f, .95f,.4f,.9f,.4f, .95f,.4f,.9f,.5f }, .2f, .50f, .15f, .25f, 100, 127, 0 },
            { "Acid",      36, 60, "Phrygian",         M::motif,  { .9f,.7f,.8f,.7f, .9f,.7f,.8f,.7f, .9f,.7f,.8f,.7f, .9f,.7f,.8f,.7f },        .15f, .30f, .30f, .35f,  95, 127, 0 },
            { "Trance",    48, 84, "Aeolian (Minor)",  M::walk,   { 1,1,1,1, 1,1,1,1, 1,1,1,1, 1,1,1,1 },                        0.f, .20f, .10f, .20f,  95, 120, 1 },
            { "Ambient",   36, 84, "Lydian",           M::random, { .8f,0,0,0, .3f,0,0,0, .4f,0,0,0, .2f,0,0,0 },                 0.f, .25f, .20f, 0.f,   75,  75, 0 },
        };

        return styles;
    }

    static int numStyles()    { return static_cast<int> (all().size()); }
};

} // namespace lt
