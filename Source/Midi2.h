#pragma once

#include <JuceHeader.h>

/*  MIDI 2.0 layer
    ==============
    The sequencer speaks *only* MIDI 2.0 Universal MIDI Packets (UMP, message type 0x4,
    "MIDI 2.0 Channel Voice"). Everything downstream is a Midi2Sink:

      - Midi1Bridge   : down-converts to MIDI 1.0 for Tracktion's internal plugins
                        (Tracktion's graph still carries juce::MidiMessage), e.g. the Sampler.
      - (later)       : a juce::ump::Endpoint / Session sink that sends the packets unchanged
                        to real MIDI 2.0 synths, or a native MIDI 2.0 sampler voice.

    Keeping the musical data in MIDI 2.0 form (16-bit velocity, 32-bit controllers,
    per-note attributes) means nothing is lost when native MIDI 2.0 targets arrive.
*/

namespace lt::midi2
{
namespace ump = juce::universal_midi_packets;

//==============================================================================
/** MIDI 2.0 spec "Min-Center-Max" upscaling (M2-104-UM, 3.3.3): 0 -> 0, centre -> centre, max -> max,
    so a 7-bit value round-trips exactly through the MIDI 1.0 down-conversion.
*/
constexpr uint32_t scaleUp (uint32_t srcVal, uint8_t srcBits, uint8_t dstBits) noexcept
{
    const uint8_t scaleBits = static_cast<uint8_t> (dstBits - srcBits);
    uint32_t bitShiftedValue = srcVal << scaleBits;
    const uint32_t srcCenter = 1u << (srcBits - 1);

    if (srcVal <= srcCenter)
        return bitShiftedValue;

    const uint8_t repeatBits = static_cast<uint8_t> (srcBits - 1);
    const uint32_t repeatMask = (1u << repeatBits) - 1;
    uint32_t repeatValue = srcVal & repeatMask;

    if (scaleBits > repeatBits)  repeatValue <<= scaleBits - repeatBits;
    else                         repeatValue >>= repeatBits - scaleBits;

    while (repeatValue != 0)
    {
        bitShiftedValue |= repeatValue;
        repeatValue >>= repeatBits;
    }

    return bitShiftedValue;
}

constexpr uint16_t velocity7To16 (uint8_t v) noexcept   { return static_cast<uint16_t> (scaleUp (v & 0x7fu, 7, 16)); }
constexpr uint32_t value7To32 (uint8_t v) noexcept      { return scaleUp (v & 0x7fu, 7, 32); }

static_assert (value7To32 (0x7f) == 0xffffffffu && value7To32 (0x40) == 0x80000000u && value7To32 (0) == 0);
static_assert (velocity7To16 (0x7f) == 0xffff && (velocity7To16 (0x64) >> 9) == 0x64);

//==============================================================================
inline ump::PacketX2 noteOn (uint8_t group, uint8_t channel, uint8_t note, uint16_t velocity) noexcept
{
    return ump::Factory::makeNoteOnV2 (group, channel, note, ump::Factory::NoteAttributeKind::none, velocity, 0);
}

inline ump::PacketX2 noteOff (uint8_t group, uint8_t channel, uint8_t note, uint16_t velocity = 0) noexcept
{
    return ump::Factory::makeNoteOffV2 (group, channel, note, ump::Factory::NoteAttributeKind::none, velocity, 0);
}

inline ump::PacketX2 controlChange (uint8_t group, uint8_t channel, uint8_t controller, uint32_t value) noexcept
{
    return ump::Factory::makeControlChangeV2 (group, channel, controller, value);
}

inline ump::PacketX2 perNoteController (uint8_t group, uint8_t channel, uint8_t note, uint8_t controller, uint32_t value) noexcept
{
    return ump::Factory::makeAssignablePerNoteControllerV2 (group, channel, note, controller, value);
}

inline ump::PacketX2 perNotePitchBend (uint8_t group, uint8_t channel, uint8_t note, uint32_t value) noexcept
{
    return ump::Factory::makePerNotePitchBendV2 (group, channel, note, value);
}

inline ump::PacketX2 polyPressure (uint8_t group, uint8_t channel, uint8_t note, uint32_t value) noexcept
{
    return ump::Factory::makePolyPressureV2 (group, channel, note, value);
}

inline ump::PacketX2 pitchBend (uint8_t group, uint8_t channel, uint32_t value) noexcept
{
    return ump::Factory::makePitchBendV2 (group, channel, value);
}

inline ump::PacketX2 programChange (uint8_t group, uint8_t channel, uint8_t program) noexcept
{
    return ump::Factory::makeProgramChangeV2 (group, channel, 0, program, 0, 0);
}

//==============================================================================
/** MIDI 2.0 spec "Min-Center-Max" downscaling (simple bit shift for downscale). */
constexpr uint8_t  scale16To7  (uint16_t v) noexcept { return static_cast<uint8_t> (v >> 9); }
constexpr uint8_t  scale32To7  (uint32_t v) noexcept { return static_cast<uint8_t> (v >> 25); }
constexpr uint16_t scale32To14 (uint32_t v) noexcept { return static_cast<uint16_t> (v >> 18); }

//==============================================================================
/** Anything that can receive MIDI 2.0 packets. Called on the audio thread. */
struct Sink
{
    virtual ~Sink() = default;

    /** @param timeInBlock  seconds from the start of the current audio block */
    virtual void handlePacket (const ump::PacketX2& packet, double timeInBlock) = 0;
};

//==============================================================================
/** Converts MIDI 2.0 channel-voice packets to MIDI 1.0 messages and appends them to a
    Tracktion MidiMessageArray (the buffer handed to downstream plugins).
*/
class Midi1Bridge  : public Sink
{
public:
    void setTarget (tracktion::engine::MidiMessageArray* dest, tracktion::engine::MPESourceID source) noexcept
    {
        target = dest;
        sourceID = source;
    }

    void handlePacket (const ump::PacketX2& p, double timeInBlock) override
    {
        if (target == nullptr)
            return;

        const auto w0 = p[0];
        const auto w1 = p[1];

        if (ump::Utils::getMessageType (w0) != ump::Utils::MessageKind::channelVoice2)
            return;

        const int channel = static_cast<int> (ump::Utils::getChannel (w0)) + 1;   // MidiMessage channels are 1-based
        const auto status = static_cast<uint8_t> (ump::Utils::getStatus (w0));
        const int index   = static_cast<int> ((w0 >> 8) & 0x7f);

        switch (status)
        {
            case 0x9:
            {
                // MIDI 2.0 allows velocity 0 note-ons; MIDI 1.0 would read that as note-off
                const auto v = std::max<uint8_t> (1, scale16To7 (static_cast<uint16_t> (w1 >> 16)));
                add (juce::MidiMessage::noteOn (channel, index, static_cast<juce::uint8> (v)), timeInBlock);
                break;
            }
            case 0x8:  add (juce::MidiMessage::noteOff (channel, index, static_cast<juce::uint8> (scale16To7 (static_cast<uint16_t> (w1 >> 16)))), timeInBlock); break;
            case 0xa:  add (juce::MidiMessage::aftertouchChange (channel, index, scale32To7 (w1)), timeInBlock); break;
            case 0xb:  add (juce::MidiMessage::controllerEvent (channel, index, scale32To7 (w1)), timeInBlock); break;
            case 0xc:  add (juce::MidiMessage::programChange (channel, static_cast<int> ((w1 >> 24) & 0x7f)), timeInBlock); break;
            case 0xd:  add (juce::MidiMessage::channelPressureChange (channel, scale32To7 (w1)), timeInBlock); break;
            case 0xe:  add (juce::MidiMessage::pitchWheel (channel, scale32To14 (w1)), timeInBlock); break;
            default:   break;   // per-note / registered controllers etc. have no MIDI 1.0 equivalent
        }
    }

private:
    tracktion::engine::MidiMessageArray* target = nullptr;
    tracktion::engine::MPESourceID sourceID {};

    void add (const juce::MidiMessage& m, double time)
    {
        target->addMidiMessage (m, time, sourceID);
    }
};

//==============================================================================
/** Single-producer / single-consumer queue to pass packets from the UI to the audio thread
    (e.g. auditioning notes while typing).
*/
class PacketFifo
{
public:
    bool push (const ump::PacketX2& p) noexcept
    {
        const auto scope = fifo.write (1);

        if (scope.blockSize1 > 0)       buffer[static_cast<size_t> (scope.startIndex1)] = p;
        else if (scope.blockSize2 > 0)  buffer[static_cast<size_t> (scope.startIndex2)] = p;
        else                            return false;

        return true;
    }

    template <typename Fn>
    void popAll (Fn&& fn) noexcept
    {
        const auto scope = fifo.read (fifo.getNumReady());

        for (int i = 0; i < scope.blockSize1; ++i)  fn (buffer[static_cast<size_t> (scope.startIndex1 + i)]);
        for (int i = 0; i < scope.blockSize2; ++i)  fn (buffer[static_cast<size_t> (scope.startIndex2 + i)]);
    }

private:
    static constexpr int capacity = 512;
    juce::AbstractFifo fifo { capacity };
    std::array<ump::PacketX2, capacity> buffer;
};

} // namespace lt::midi2
