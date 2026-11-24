#pragma once

#include <JuceHeader.h>
#include <array>
#include <atomic>

namespace lt
{

//==============================================================================
/** Effect commands available in the FX columns.  Cell format:  CMD  INDEX  VALUE
    (index and value are MIDI 1.0 ranges, 00..7F, entered as two hex digits).
*/
namespace Fx
{
    enum Command : uint8_t
    {
        none            = 0,
        controlChange   = 'C',   ///< C xx vv : CC xx = vv
        perNoteCC       = 'N',   ///< N xx vv : MIDI 2.0 per-note controller xx on this row's note
        perNotePitch    = 'P',   ///< P -- vv : MIDI 2.0 per-note pitch bend (40 = centre)
        pitchBend       = 'B',   ///< B -- vv : channel pitch bend (40 = centre)
        polyPressure    = 'A',   ///< A -- vv : poly aftertouch on this row's note
        programChange   = 'G',   ///< G -- vv : program change
        noteDelay       = 'D',   ///< D -- vv : delay this row by vv ticks
        noteCut         = 'X',   ///< X -- vv : cut the note after vv ticks
        retrigger       = 'R',   ///< R -- vv : retrigger the note every vv ticks
    };

    inline bool isValid (int c) noexcept
    {
        switch (c)
        {
            case controlChange: case perNoteCC: case perNotePitch: case pitchBend: case polyPressure:
            case programChange: case noteDelay: case noteCut: case retrigger:
                return true;
            default:
                return false;
        }
    }

    /** True for commands that use the INDEX field (otherwise it shows as "--"). */
    inline bool usesIndex (int c) noexcept    { return c == controlChange || c == perNoteCC; }

    constexpr int ticksPerRow = 6;   // ProTracker's default "speed"
}

struct FxSlot
{
    uint8_t command = Fx::none;
    uint8_t index = 0;   // 0..127
    uint8_t value = 0;   // 0..127

    bool isEmpty() const noexcept   { return command == Fx::none; }
};

//==============================================================================
/** One row of a track. All values use MIDI 1.0 ranges (0..127). */
struct Step
{
    static constexpr int empty   = -1;   ///< "---"  nothing happens on this row
    static constexpr int noteOff = -2;   ///< "==="  release the currently playing note
    static constexpr int numFx   = 2;

    int note = empty;
    uint8_t velocity = 0;
    std::array<FxSlot, numFx> fx {};

    bool isEmpty() const noexcept    { return note == empty; }
    bool isNoteOff() const noexcept  { return note == noteOff; }
    bool isNote() const noexcept     { return note >= 0 && note <= 127; }

    const FxSlot* findFx (uint8_t command) const noexcept
    {
        for (auto& f : fx)
            if (f.command == command)
                return &f;

        return nullptr;
    }

    /** Packs into 64 bits so a step can be shared lock-free with the audio thread.
        [fx1 cmd|idx|val : 24][fx0 cmd|idx|val : 24][velocity : 8][noteCode : 8]
        noteCode 0 = empty, 1..128 = note + 1, 255 = off
    */
    uint64_t pack() const noexcept
    {
        const uint64_t code = isNote() ? (uint64_t) (note + 1) : (isNoteOff() ? 255u : 0u);
        uint64_t v = code | ((uint64_t) (velocity & 0x7f) << 8);

        for (int i = 0; i < numFx; ++i)
        {
            const auto& f = fx[(size_t) i];
            const uint64_t slot = (uint64_t) f.command | ((uint64_t) (f.index & 0x7f) << 8) | ((uint64_t) (f.value & 0x7f) << 16);
            v |= slot << (16 + 24 * i);
        }

        return v;
    }

    static Step unpack (uint64_t v) noexcept
    {
        Step s;
        const auto code = (unsigned) (v & 0xffu);
        s.note = code == 0 ? empty : (code == 255 ? noteOff : (int) code - 1);
        s.velocity = (uint8_t) ((v >> 8) & 0x7f);

        for (int i = 0; i < numFx; ++i)
        {
            const auto slot = v >> (16 + 24 * i);
            auto& f = s.fx[(size_t) i];
            f.command = (uint8_t) (slot & 0xff);
            f.index   = (uint8_t) ((slot >> 8) & 0x7f);
            f.value   = (uint8_t) ((slot >> 16) & 0x7f);
        }

        return s;
    }
};

//==============================================================================
/** The pattern: numTracks columns x up to maxLength rows.
    Written by the message thread, read by the audio thread. Every step is an independent
    atomic word, so edits are glitch-free and wait-free.
*/
class Pattern  : public juce::ChangeBroadcaster
{
public:
    static constexpr int numTracks     = 8;
    static constexpr int maxLength     = 256;
    static constexpr int defaultLength = 32;

    static_assert (std::atomic<uint64_t>::is_always_lock_free);

    Pattern()
    {
        for (auto& track : steps)
            for (auto& s : track)
                s.store (Step{}.pack(), std::memory_order_relaxed);
    }

    int getLength() const noexcept                 { return length.load (std::memory_order_acquire); }

    void setLength (int newLength)
    {
        newLength = juce::jlimit (1, maxLength, newLength);

        if (newLength != getLength())
        {
            length.store (newLength, std::memory_order_release);
            sendChangeMessage();
        }
    }

    Step getStep (int track, int row) const noexcept
    {
        if (! juce::isPositiveAndBelow (track, numTracks) || ! juce::isPositiveAndBelow (row, maxLength))
            return {};

        return Step::unpack (steps[(size_t) track][(size_t) row].load (std::memory_order_acquire));
    }

    void setStep (int track, int row, const Step& s)
    {
        if (! juce::isPositiveAndBelow (track, numTracks) || ! juce::isPositiveAndBelow (row, maxLength))
            return;

        steps[(size_t) track][(size_t) row].store (s.pack(), std::memory_order_release);
        sendChangeMessage();
    }

    void clear()
    {
        for (auto& track : steps)
            for (auto& s : track)
                s.store (Step{}.pack(), std::memory_order_release);

        sendChangeMessage();
    }

private:
    std::array<std::array<std::atomic<uint64_t>, maxLength>, numTracks> steps;
    std::atomic<int> length { defaultLength };

    JUCE_DECLARE_NON_COPYABLE (Pattern)
};

//==============================================================================
namespace NoteNames
{
    /** "C-3", "C#3" ... tracker style, MIDI note 60 = C-3 (Ableton / Yamaha convention) */
    inline juce::String toString (const Step& s)
    {
        if (s.isNoteOff())  return "===";
        if (! s.isNote())   return "---";

        static const char* names[] = { "C-", "C#", "D-", "D#", "E-", "F-", "F#", "G-", "G#", "A-", "A#", "B-" };
        const int octave = s.note / 12 - 2;
        return juce::String (names[s.note % 12]) + (octave < 0 ? juce::String ("-") : juce::String (octave));
    }
}

inline juce::String hex2 (int v)    { return juce::String::toHexString (v & 0xff).toUpperCase().paddedLeft ('0', 2); }

} // namespace lt
