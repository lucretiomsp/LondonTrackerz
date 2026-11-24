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

//==============================================================================
/** MIDI 2.0 spec "Min-Center-Max" downscaling (simple bit shift for downscale). */
constexpr uint8_t  scale16To7  (uint16_t v) noexcept { return (uint8_t) (v >> 9); }
constexpr uint8_t  scale32To7  (uint32_t v) noexcept { return (uint8_t) (v >> 25); }
constexpr uint16_t scale32To14 (uint32_t v) noexcept { return (uint16_t) (v >> 18); }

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

        const int channel = (int) ump::Utils::getChannel (w0) + 1;   // MidiMessage channels are 1-based
        const auto status = (uint8_t) ump::Utils::getStatus (w0);
        const int index   = (int) ((w0 >> 8) & 0x7f);

        switch (status)
        {
            case 0x9:
            {
                // MIDI 2.0 allows velocity 0 note-ons; MIDI 1.0 would read that as note-off
                const auto v = std::max<uint8_t> (1, scale16To7 ((uint16_t) (w1 >> 16)));
                add (juce::MidiMessage::noteOn (channel, index, (juce::uint8) v), timeInBlock);
                break;
            }
            case 0x8:  add (juce::MidiMessage::noteOff (channel, index, (juce::uint8) scale16To7 ((uint16_t) (w1 >> 16))), timeInBlock); break;
            case 0xa:  add (juce::MidiMessage::aftertouchChange (channel, index, scale32To7 (w1)), timeInBlock); break;
            case 0xb:  add (juce::MidiMessage::controllerEvent (channel, index, scale32To7 (w1)), timeInBlock); break;
            case 0xc:  add (juce::MidiMessage::programChange (channel, (int) ((w1 >> 24) & 0x7f)), timeInBlock); break;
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

        if (scope.blockSize1 > 0)       buffer[(size_t) scope.startIndex1] = p;
        else if (scope.blockSize2 > 0)  buffer[(size_t) scope.startIndex2] = p;
        else                            return false;

        return true;
    }

    template <typename Fn>
    void popAll (Fn&& fn) noexcept
    {
        const auto scope = fifo.read (fifo.getNumReady());

        for (int i = 0; i < scope.blockSize1; ++i)  fn (buffer[(size_t) (scope.startIndex1 + i)]);
        for (int i = 0; i < scope.blockSize2; ++i)  fn (buffer[(size_t) (scope.startIndex2 + i)]);
    }

private:
    static constexpr int capacity = 512;
    juce::AbstractFifo fifo { capacity };
    std::array<ump::PacketX2, capacity> buffer;
};

} // namespace lt::midi2
