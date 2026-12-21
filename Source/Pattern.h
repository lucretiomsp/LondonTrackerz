#pragma once

#include <JuceHeader.h>
#include <array>
#include <atomic>

namespace lt
{

inline juce::String hex2 (int v)    { return juce::String::toHexString (v & 0xff).toUpperCase().paddedLeft ('0', 2); }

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
        probability     = 'Y',   ///< Y -- vv : the row plays with probability vv / 7F
        loopCondition   = 'I',   ///< I xx yy : the row plays on pass xx of every yy passes through the pattern
        arpeggio        = 'J',   ///< J xx yy : arpeggio, ticks cycle note / +xx / +yy semitones
        slide           = 'S',   ///< S -- vv : slide (portamento) from the previous note over vv ticks
        vibrato         = 'V',   ///< V xx yy : vibrato, xx cycles per bar, yy depth in 1/16 semitone
        chordIntervals  = 'K',   ///< K xx yy : chord, the note plus +xx and +yy semitones (instrument / MIDI OUT tracks)
        chordType       = 'H',   ///< H tt yy : chord from the chord table (tt = type, yy = inversion)
    };

    inline bool isValid (int c) noexcept
    {
        switch (c)
        {
            case controlChange: case perNoteCC: case perNotePitch: case pitchBend: case polyPressure:
            case programChange: case noteDelay: case noteCut: case retrigger:
            case probability: case loopCondition: case arpeggio: case slide: case vibrato:
            case chordIntervals: case chordType:
                return true;
            default:
                return false;
        }
    }

    /** True for commands that use the INDEX field (otherwise it shows as "--"). */
    inline bool usesIndex (int c) noexcept
    {
        return c == controlChange || c == perNoteCC || c == loopCondition || c == arpeggio || c == vibrato
                || c == chordIntervals || c == chordType;
    }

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
        const uint64_t code = isNote() ? static_cast<uint64_t> (note + 1) : (isNoteOff() ? 255u : 0u);
        uint64_t v = code | (static_cast<uint64_t> (velocity & 0x7f) << 8);

        for (int i = 0; i < numFx; ++i)
        {
            const auto& f = fx[static_cast<size_t> (i)];
            const uint64_t slot = static_cast<uint64_t> (f.command) | (static_cast<uint64_t> (f.index & 0x7f) << 8) | (static_cast<uint64_t> (f.value & 0x7f) << 16);
            v |= slot << (16 + 24 * i);
        }

        return v;
    }

    static Step unpack (uint64_t v) noexcept
    {
        Step s;
        const auto code = static_cast<unsigned> (v & 0xffu);
        s.note = code == 0 ? empty : (code == 255 ? noteOff : static_cast<int> (code) - 1);
        s.velocity = static_cast<uint8_t> ((v >> 8) & 0x7f);

        for (int i = 0; i < numFx; ++i)
        {
            const auto slot = v >> (16 + 24 * i);
            auto& f = s.fx[static_cast<size_t> (i)];
            f.command = static_cast<uint8_t> (slot & 0xff);
            f.index   = static_cast<uint8_t> ((slot >> 8) & 0x7f);
            f.value   = static_cast<uint8_t> ((slot >> 16) & 0x7f);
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

    /** Swing, MPC style: the share of each pair of rows (two 16ths) taken by the first row.
        50 = straight, 66 = triplet feel, 70 = the maximum. The odd rows (01, 03, 05...) come late. */
    static constexpr int noSwing  = 50;
    static constexpr int maxSwing = 70;

    /** How late row `row` plays, in rows, at swing `percent`. */
    static constexpr double swingDelayRows (int percent, int row) noexcept
    {
        return (row & 1) != 0 ? static_cast<double> (2 * percent - 100) / 100.0 : 0.0;
    }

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

        return Step::unpack (steps[static_cast<size_t> (track)][static_cast<size_t> (row)].load (std::memory_order_acquire));
    }

    int getSwing() const noexcept                  { return swing.load (std::memory_order_acquire); }

    void setSwing (int percent)
    {
        percent = juce::jlimit (noSwing, maxSwing, percent);

        if (percent != getSwing())
        {
            swing.store (percent, std::memory_order_release);
            sendChangeMessage();
        }
    }

    //==============================================================================
    /** Mute / solo of the tracks, one bit per track: part of the pattern, so each pattern has its own
        mix (they switch with the pattern, and are copied, saved and undone with its notes).
        While any track is soloed only soloed tracks play; a muted track never plays. */
    uint32_t getMuteMask() const noexcept          { return muteMask.load (std::memory_order_acquire); }
    uint32_t getSoloMask() const noexcept          { return soloMask.load (std::memory_order_acquire); }

    bool isMuted (int track) const noexcept        { return juce::isPositiveAndBelow (track, numTracks) && (getMuteMask() & (1u << track)) != 0; }
    bool isSoloed (int track) const noexcept       { return juce::isPositiveAndBelow (track, numTracks) && (getSoloMask() & (1u << track)) != 0; }
    bool isAnySoloed() const noexcept              { return getSoloMask() != 0; }

    /** False when the track is muted, or silenced because other tracks are soloed. Any thread. */
    bool isAudible (int track) const noexcept
    {
        if (! juce::isPositiveAndBelow (track, numTracks))
            return false;

        const auto bit = 1u << track;
        const auto solo = getSoloMask();
        return (getMuteMask() & bit) == 0 && (solo == 0 || (solo & bit) != 0);
    }

    void setMuted (int track, bool shouldMute)     { setMaskBit (muteMask, track, shouldMute); }
    void setSoloed (int track, bool shouldSolo)    { setMaskBit (soloMask, track, shouldSolo); }

    void setMuteSoloMasks (uint32_t mutes, uint32_t solos)
    {
        mutes &= allTracksMask;
        solos &= allTracksMask;

        if (mutes != getMuteMask() || solos != getSoloMask())
        {
            muteMask.store (mutes, std::memory_order_release);
            soloMask.store (solos, std::memory_order_release);
            sendChangeMessage();
        }
    }

    void setStep (int track, int row, const Step& s)
    {
        if (! juce::isPositiveAndBelow (track, numTracks) || ! juce::isPositiveAndBelow (row, maxLength))
            return;

        steps[static_cast<size_t> (track)][static_cast<size_t> (row)].store (s.pack(), std::memory_order_release);
        sendChangeMessage();
    }

    void clear()
    {
        for (auto& track : steps)
            for (auto& s : track)
                s.store (Step{}.pack(), std::memory_order_release);

        sendChangeMessage();
    }

    /** Appends a copy of the pattern to itself (32 rows -> 64), capped at maxLength:
        only the rows that fit are copied. Returns false if the pattern is already full. */
    bool duplicate()
    {
        const int len = getLength();
        const int newLength = juce::jmin (maxLength, len * 2);

        if (newLength == len)
            return false;

        for (auto& track : steps)
            for (int r = len; r < newLength; ++r)
                track[static_cast<size_t> (r)].store (track[static_cast<size_t> (r - len)].load (std::memory_order_acquire), std::memory_order_release);

        length.store (newLength, std::memory_order_release);
        sendChangeMessage();
        return true;
    }

    /** True if no step holds a note or an effect (the length doesn't count). */
    bool isEmpty() const noexcept
    {
        const auto emptyWord = Step{}.pack();

        for (auto& track : steps)
            for (auto& s : track)
                if (s.load (std::memory_order_relaxed) != emptyWord)
                    return false;

        return true;
    }

    //==============================================================================
    /** Whole-pattern clipboard text: a header line with the length, swing and mute / solo masks (hex), then one line per row
        with one packed step (16 hex digits) per track, separated by spaces. */
    static inline const juce::String clipboardHeaderPrefix = "SOFTCOMPUTINGTRACKER-PATTERN";

    juce::String toClipboardText() const
    {
        const int len = getLength();
        juce::String text = clipboardHeaderPrefix + " 1 " + juce::String (len) + " " + juce::String (getSwing())
                             + " " + hex2 (static_cast<int> (getMuteMask())) + " " + hex2 (static_cast<int> (getSoloMask())) + "\n";

        for (int r = 0; r < len; ++r)
        {
            juce::StringArray cells;

            for (int t = 0; t < numTracks; ++t)
                cells.add (juce::String::toHexString (static_cast<juce::int64> (getStep (t, r).pack())).paddedLeft ('0', 16));

            text << cells.joinIntoString (" ") << "\n";
        }

        return text;
    }

    static bool isPatternClipboardText (const juce::String& text)
    {
        return text.trimStart().startsWith (clipboardHeaderPrefix);
    }

    /** Replaces the whole pattern (steps, length, swing, mutes and solos). Returns false if the text isn't a pattern. */
    bool pasteFromClipboardText (const juce::String& text)
    {
        auto lines = juce::StringArray::fromLines (text.trim());

        if (lines.isEmpty() || ! lines[0].trim().startsWith (clipboardHeaderPrefix))
            return false;

        auto header = juce::StringArray::fromTokens (lines[0].trim(), " ", {});
        header.removeEmptyStrings();
        const int newLength = header.size() >= 3 ? header[2].getIntValue() : lines.size() - 1;
        const int newSwing = header.size() >= 4 ? header[3].getIntValue() : noSwing;   // older copies: straight
        const auto newMutes = header.size() >= 5 ? static_cast<uint32_t> (header[4].getHexValue32()) : 0u;   // older copies: all on
        const auto newSolos = header.size() >= 6 ? static_cast<uint32_t> (header[5].getHexValue32()) : 0u;

        for (auto& track : steps)
            for (auto& s : track)
                s.store (Step{}.pack(), std::memory_order_release);

        for (int r = 0; r + 1 < lines.size() && r < maxLength; ++r)
        {
            auto cells = juce::StringArray::fromTokens (lines[r + 1].trim(), " ", {});
            cells.removeEmptyStrings();

            for (int t = 0; t < cells.size() && t < numTracks; ++t)
                if (cells[t].containsOnly ("0123456789abcdefABCDEF"))
                    steps[static_cast<size_t> (t)][static_cast<size_t> (r)].store (Step::unpack (static_cast<uint64_t> (cells[t].getHexValue64())).pack(),
                                                         std::memory_order_release);
        }

        length.store (juce::jlimit (1, maxLength, newLength), std::memory_order_release);
        swing.store (juce::jlimit (noSwing, maxSwing, newSwing), std::memory_order_release);
        muteMask.store (newMutes & allTracksMask, std::memory_order_release);
        soloMask.store (newSolos & allTracksMask, std::memory_order_release);
        sendChangeMessage();
        return true;
    }

    //==============================================================================
    /** A copy of the whole pattern (steps + length + swing + mutes / solos), for undo. Message thread. */
    struct Snapshot
    {
        std::vector<uint64_t> steps;   // numTracks * maxLength packed steps, track-major
        int length = defaultLength;
        int swing = noSwing;
        uint32_t mutes = 0, solos = 0;

        bool operator== (const Snapshot& other) const
        {
            return length == other.length && swing == other.swing && mutes == other.mutes && solos == other.solos && steps == other.steps;
        }

        bool operator!= (const Snapshot& other) const   { return ! operator== (other); }
    };

    Snapshot getSnapshot() const
    {
        Snapshot s;
        s.length = getLength();
        s.swing = getSwing();
        s.mutes = getMuteMask();
        s.solos = getSoloMask();
        s.steps.reserve (static_cast<size_t> (numTracks * maxLength));

        for (auto& track : steps)
            for (auto& step : track)
                s.steps.push_back (step.load (std::memory_order_acquire));

        return s;
    }

    void restore (const Snapshot& s)
    {
        if (s.steps.size() != static_cast<size_t> (numTracks * maxLength))
            return;

        size_t i = 0;

        for (auto& track : steps)
            for (auto& step : track)
                step.store (s.steps[i++], std::memory_order_release);

        length.store (juce::jlimit (1, maxLength, s.length), std::memory_order_release);
        swing.store (juce::jlimit (noSwing, maxSwing, s.swing), std::memory_order_release);
        muteMask.store (s.mutes & allTracksMask, std::memory_order_release);
        soloMask.store (s.solos & allTracksMask, std::memory_order_release);
        sendChangeMessage();
    }

private:
    std::array<std::array<std::atomic<uint64_t>, maxLength>, numTracks> steps;
    std::atomic<int> length { defaultLength };
    std::atomic<int> swing { noSwing };
    std::atomic<uint32_t> muteMask { 0 }, soloMask { 0 };

    static constexpr uint32_t allTracksMask = (1u << numTracks) - 1;

    void setMaskBit (std::atomic<uint32_t>& mask, int track, bool on)
    {
        if (! juce::isPositiveAndBelow (track, numTracks))
            return;

        const auto bit = 1u << track;
        const auto old = mask.load (std::memory_order_acquire);
        const auto now = on ? (old | bit) : (old & ~bit);

        if (now != old)
        {
            mask.store (now, std::memory_order_release);
            sendChangeMessage();
        }
    }

    JUCE_DECLARE_NON_COPYABLE (Pattern)
};

//==============================================================================
/** numBanks banks of patternsPerBank patterns ("A01".."H16"). The patterns live as long as
    the bank, so the audio thread can hold on to any of them.

    Switching is queued: the message thread sets the requested pattern, and each track's
    sequencer picks it up when the pattern it's playing reaches its end (or when playback starts).
    latch() makes sure all tracks take the same decision for the same row, even if the request
    changes while the tracks of one audio block are being processed.
*/
class PatternBank
{
public:
    static constexpr int numBanks        = 8;
    static constexpr int patternsPerBank = 16;
    static constexpr int numPatterns     = numBanks * patternsPerBank;

    PatternBank()
    {
        for (int i = 0; i < numPatterns; ++i)
            patterns.add (new Pattern());
    }

    static int clampIndex (int index) noexcept      { return juce::jlimit (0, numPatterns - 1, index); }

    Pattern& get (int index) noexcept               { return *patterns.getUnchecked (clampIndex (index)); }
    const Pattern& get (int index) const noexcept   { return *patterns.getUnchecked (clampIndex (index)); }

    /** "A01" .. "H16" */
    static juce::String getName (int index)
    {
        index = clampIndex (index);
        return juce::String::charToString (static_cast<juce::juce_wchar> ('A' + index / patternsPerBank))
                 + juce::String (index % patternsPerBank + 1).paddedLeft ('0', 2);
    }

    /** The pattern to play next. Any thread. */
    int getRequested() const noexcept               { return requested.load (std::memory_order_acquire); }
    void setRequested (int index) noexcept          { requested.store (clampIndex (index), std::memory_order_release); }

    /** Audio thread: the pattern that plays from the row `rowKey` on, where rowKey identifies
        the row on the timeline (identical for all tracks, unique within one playback).
        The first track to ask takes the requested pattern; the others get the same answer.
    */
    int latch (int64_t rowKey) noexcept
    {
        auto current = latched.load (std::memory_order_acquire);

        for (;;)
        {
            if ((current >> 8) == rowKey)
                return static_cast<int> (current & 0xff);

            const auto decided = (rowKey << 8) | static_cast<int64_t> (getRequested());

            if (latched.compare_exchange_weak (current, decided, std::memory_order_acq_rel))
                return static_cast<int> (decided & 0xff);
        }
    }

    /** Forget the previous playback's decisions. Call while the transport is stopped. */
    void resetLatch() noexcept                      { latched.store (-1, std::memory_order_release); }

private:
    juce::OwnedArray<Pattern> patterns;
    std::atomic<int> requested { 0 };
    std::atomic<int64_t> latched { -1 };   // (rowKey << 8) | pattern

    JUCE_DECLARE_NON_COPYABLE (PatternBank)
};

//==============================================================================
namespace NoteNames
{
    /** "C-3", "C#3" ... tracker style, MIDI note 60 = C-3 (Ableton / Yamaha convention) */
    inline juce::String toString (const Step& s)
    {
        if (s.isNoteOff())  return "===";
        if (! s.isNote())   return "---";

        static constexpr std::array<const char*, 12> names { "C-", "C#", "D-", "D#", "E-", "F-", "F#", "G-", "G#", "A-", "A#", "B-" };
        const int octave = s.note / 12 - 2;
        return juce::String (names[static_cast<size_t> (s.note % 12)]) + (octave < 0 ? juce::String ("-") : juce::String (octave));
    }
}

} // namespace lt
