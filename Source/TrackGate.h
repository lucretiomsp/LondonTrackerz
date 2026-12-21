#pragma once

#include <atomic>

namespace lt
{

//==============================================================================
/**
    A track's mute gate: whether the track may sound, as decided by its sequencer from the
    mutes / solos of the pattern it is playing (so a pattern change mutes or unmutes on the row).

    The sequencer (top of the track's chain) writes it every block; the scope tap (end of the
    same chain, so later in the same block) reads it and fades the audio out / in from
    `changeAt`. The tracks keep running while silenced: no notes, no sound, but the sequencer
    keeps its place, ready for the next pattern.
*/
struct TrackGate
{
    std::atomic<bool> open { true };
    std::atomic<int> changeAt { -1 };   // sample in the current block where `open` changed, -1 = no change
};

} // namespace lt
