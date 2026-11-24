#include "TrackerSequencerPlugin.h"

namespace lt
{

const char* TrackerSequencerPlugin::xmlTypeName = "londonTrackerSequencer";

TrackerSequencerPlugin::TrackerSequencerPlugin (te::PluginCreationInfo info)
    : te::Plugin (info)
{
}

TrackerSequencerPlugin::~TrackerSequencerPlugin()
{
    notifyListenersOfDeletion();
}

void TrackerSequencerPlugin::initialise (const te::PluginInitialisationInfo& info)
{
    currentSampleRate = info.sampleRate;
}

//==============================================================================
void TrackerSequencerPlugin::applyToBuffer (const te::PluginRenderContext& fc)
{
    auto* midi = fc.bufferForMidiMessages;

    if (midi == nullptr)
        return;

    midi1Bridge.setTarget (midi, midiSourceID);

    // The engine asks for silence (playhead jump, mute...): downstream voices get killed
    if (midi->isAllNotesOff)
        activeNote = -1;

    const auto hadMessages = midi->isNotEmpty();
    const auto offset = fc.midiBufferOffset;

    // 1. Live packets from the UI (note audition) go out at the start of the block
    liveFifo.popAll ([this, offset] (const midi2::ump::PacketX2& p) { emit (p, offset); });

    // 2. Pattern playback
    auto* pat = pattern.load (std::memory_order_acquire);
    const bool playing = fc.isPlaying && pat != nullptr;

    if (playing && ! wasPlaying)
    {
        currentRow = startRow.load() - 1;
        samplesUntilNextRow = 0.0;
    }
    else if (! playing && wasPlaying)
    {
        releaseActiveNote (offset);
        currentRow = -1;
    }

    wasPlaying = playing;

    if (playing)
    {
        const auto numSamples = (double) fc.bufferNumSamples;
        const auto samplesPerRow = currentSampleRate * 60.0 / (bpm.load() * (double) rowsPerBeat.load());

        while (samplesUntilNextRow < numSamples)
        {
            const int length = pat->getLength();
            currentRow = (currentRow + 1 >= length || currentRow < -1) ? 0 : currentRow + 1;

            triggerRow (*pat, currentRow, offset + samplesUntilNextRow / currentSampleRate);
            samplesUntilNextRow += samplesPerRow;
        }

        samplesUntilNextRow -= numSamples;
    }

    playingRow.store (playing ? currentRow : -1, std::memory_order_release);

    if (hadMessages)
        midi->sortByTimestamp();
}

//==============================================================================
void TrackerSequencerPlugin::triggerRow (const Pattern& pat, int row, double time)
{
    const auto step = pat.getStep (row);

    if (step.isEmpty())
        return;

    // Tracker semantics: a new note (or an explicit note-off) ends the previous one
    releaseActiveNote (time);

    if (step.isNote())
    {
        emit (midi2::noteOn (umpGroup.load(), umpChannel.load(), (uint8_t) step.note, step.velocity), time);
        activeNote = step.note;
    }
}

void TrackerSequencerPlugin::releaseActiveNote (double time)
{
    if (activeNote >= 0)
    {
        emit (midi2::noteOff (umpGroup.load(), umpChannel.load(), (uint8_t) activeNote), time);
        activeNote = -1;
    }
}

void TrackerSequencerPlugin::emit (const midi2::ump::PacketX2& p, double timeInBlock)
{
    // Every destination is a MIDI 2.0 sink. For now only the bridge to Tracktion's
    // internal (MIDI 1.0) plugin chain; native MIDI 2.0 outputs plug in here later.
    midi1Bridge.handlePacket (p, timeInBlock);
}

} // namespace lt
