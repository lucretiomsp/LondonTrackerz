#pragma once

#include <JuceHeader.h>
#include <array>
#include <atomic>

namespace lt
{

//==============================================================================
/** One row of a track: a note event with MIDI 2.0 resolution data.

    note:      0..127 MIDI note, or one of the special values below
    velocity:  full MIDI 2.0 16-bit note velocity (0x0000..0xFFFF)
*/
struct Step
{
    static constexpr int empty   = -1;   ///< "---"  nothing happens on this row
    static constexpr int noteOff = -2;   ///< "==="  release the currently playing note

    int note = empty;
    uint16_t velocity = 0;

    bool isEmpty() const noexcept    { return note == empty; }
    bool isNoteOff() const noexcept  { return note == noteOff; }
    bool isNote() const noexcept     { return note >= 0 && note <= 127; }

    /** Packs into 32 bits so a step can be shared lock-free with the audio thread.
        Layout: [velocity:16][unused:8][noteCode:8]  noteCode 0 = empty, 1..128 = note + 1, 255 = off
    */
    uint32_t pack() const noexcept
    {
        const uint32_t code = isNote() ? (uint32_t) (note + 1) : (isNoteOff() ? 255u : 0u);
        return ((uint32_t) velocity << 16) | code;
    }

    static Step unpack (uint32_t v) noexcept
    {
        Step s;
        const auto code = v & 0xffu;
        s.note = code == 0 ? empty : (code == 255 ? noteOff : (int) code - 1);
        s.velocity = (uint16_t) (v >> 16);
        return s;
    }
};

//==============================================================================
/** A single-track pattern. Written by the message thread, read by the audio thread.
    Every step is an independent atomic word, so edits are glitch-free and wait-free.
*/
class Pattern  : public juce::ChangeBroadcaster
{
public:
    static constexpr int maxLength     = 256;
    static constexpr int defaultLength = 32;

    Pattern()
    {
        for (auto& s : steps)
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

    Step getStep (int index) const noexcept
    {
        if (! juce::isPositiveAndBelow (index, maxLength))
            return {};

        return Step::unpack (steps[(size_t) index].load (std::memory_order_acquire));
    }

    void setStep (int index, Step s)
    {
        if (! juce::isPositiveAndBelow (index, maxLength))
            return;

        steps[(size_t) index].store (s.pack(), std::memory_order_release);
        sendChangeMessage();
    }

    void clear()
    {
        for (auto& s : steps)
            s.store (Step{}.pack(), std::memory_order_release);

        sendChangeMessage();
    }

private:
    std::array<std::atomic<uint32_t>, maxLength> steps;
    std::atomic<int> length { defaultLength };

    JUCE_DECLARE_NON_COPYABLE (Pattern)
};

//==============================================================================
namespace NoteNames
{
    /** "C-4", "C#4" ... tracker style, MIDI note 60 = C-4 */
    inline juce::String toString (const Step& s)
    {
        if (s.isNoteOff())  return "===";
        if (! s.isNote())   return "---";

        static const char* names[] = { "C-", "C#", "D-", "D#", "E-", "F-", "F#", "G-", "G#", "A-", "A#", "B-" };
        const int octave = s.note / 12 - 1;
        return juce::String (names[s.note % 12]) + (octave < 0 ? juce::String ("-") : juce::String (octave));
    }
}

} // namespace lt
