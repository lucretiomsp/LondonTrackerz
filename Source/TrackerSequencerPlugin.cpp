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

    // ...and MIDI IN controllers set the plugin parameters mapped to them
    if (const auto numCCs = liveCCFifo.getNumReady(); numCCs > 0)
    {
        const auto scope = liveCCFifo.read (numCCs);

        for (auto i : { std::make_pair (scope.startIndex1, scope.blockSize1), std::make_pair (scope.startIndex2, scope.blockSize2) })
            for (int k = 0; k < i.second; ++k)
            {
                const auto word = liveCCs[(size_t) (i.first + k)];
                applyMappedCC (word >> 8, word & 0x7f);
            }
    }

    // 2. Pattern playback
    auto* bank = patternBank.load (std::memory_order_acquire);
    const bool playing = fc.isPlaying && bank != nullptr;

    const auto samplesPerRow = currentSampleRate * 60.0 / (bpm.load() * (double) rowsPerBeat.load());
    const auto blockStart = fc.editTime.getStart().inSeconds();

    if (playing)
    {
        // The row clock free-runs (so tempo changes land smoothly on the next row), but it is
        // re-synchronised to the Edit timeline whenever playback starts or the playhead jumps
        // (pre-roll, relocation...). Playback always starts at timeline 0 = startRow.
        const bool continuous = wasPlaying && std::abs (blockStart - expectedBlockStart) * currentSampleRate < 0.5;

        if (! continuous)
        {
            numEvents = 0;

            if (wasPlaying)
                releaseActiveNote (offset);

            const auto rowsElapsed = blockStart * currentSampleRate / samplesPerRow;
            const auto nextRowIndex = std::max (0.0, std::ceil (rowsElapsed - 1.0e-9));

            // Playback start: play the requested pattern (a relocation keeps the current one)
            if (! wasPlaying)
                currentPattern = bank->latch ((int64_t) nextRowIndex);

            const int length = bank->get (currentPattern).getLength();

            samplesUntilNextRow = (nextRowIndex - rowsElapsed) * samplesPerRow;
            currentRow = (int) ((startRow.load() + (int64_t) nextRowIndex) % length) - 1;
            timelineRow = (int64_t) nextRowIndex - 1;
        }
    }
    else if (wasPlaying)
    {
        numEvents = 0;
        releaseActiveNote (offset);
        currentRow = -1;
    }

    wasPlaying = playing;
    expectedBlockStart = fc.editTime.getEnd().inSeconds();

    if (playing)
    {
        const auto numSamples = (double) fc.bufferNumSamples;

        while (samplesUntilNextRow < numSamples)
        {
            ++timelineRow;

            if (currentRow >= 0 && currentRow + 1 >= bank->get (currentPattern).getLength())
            {
                // End of the pattern: this is where a queued pattern change happens
                currentPattern = bank->latch (timelineRow);
                currentRow = 0;
            }
            else
            {
                currentRow = currentRow < -1 ? 0 : currentRow + 1;
            }

            scheduleRow (bank->get (currentPattern), currentRow, samplesUntilNextRow, samplesPerRow);
            samplesUntilNextRow += samplesPerRow;
        }

        samplesUntilNextRow -= numSamples;
    }

    dispatchEvents (fc.bufferNumSamples, offset, midi->isAllNotesOff && deferOnAllNotesOff.load());

    playingPattern.store (currentPattern, std::memory_order_release);
    playingRow.store (playing ? currentRow : -1, std::memory_order_release);

    if (hadMessages)
        midi->sortByTimestamp();
}

//==============================================================================
void TrackerSequencerPlugin::scheduleRow (const Pattern& pat, int row, double pos, double samplesPerRow)
{
    const auto step = pat.getStep (trackIndex.load(), row);
    const auto tick = samplesPerRow / Fx::ticksPerRow;

    // Dxx delays the whole row (note and its effects) by xx ticks
    if (auto d = step.findFx (Fx::noteDelay))
        pos += std::min<int> (d->value, Fx::ticksPerRow - 1) * tick;

    const int8_t rowNote = step.isNote() ? (int8_t) step.note : (int8_t) -1;
    const int roll = rollCC.load();
    const auto retrigVelocity = step.isNote() ? step.velocity : (uint8_t) 0xff;   // 0xff = the sounding note's

    // Channel-wide messages go *before* the row's note, so e.g. a slice select (CC20),
    // program change or bend on the same row already applies to that note
    for (auto& f : step.fx)
    {
        switch (f.command)
        {
            case Fx::controlChange:
                if (f.index != roll)   // the roll CC is a command for us, not sent on
                    schedule ({ pos, Event::cc, -1, f.index, f.value });
                break;

            case Fx::pitchBend:      schedule ({ pos, Event::pitchBend,     -1, 0,       f.value }); break;
            case Fx::programChange:  schedule ({ pos, Event::programChange, -1, 0,       f.value }); break;
            default: break;
        }
    }

    // Tracker semantics: a new note (or an explicit note-off) ends the previous one
    if (step.isNote())
        schedule ({ pos, Event::noteOn, rowNote, step.velocity, 0 });
    else if (step.isNoteOff())
        schedule ({ pos, Event::releaseActive, -1, 0, 0 });

    // Per-note messages and timing effects come after the note they act on
    for (auto& f : step.fx)
    {
        switch (f.command)
        {
            case Fx::perNoteCC:      schedule ({ pos, Event::perNoteCC,     rowNote, f.index, f.value }); break;
            case Fx::perNotePitch:   schedule ({ pos, Event::perNotePitch,  rowNote, 0,       f.value }); break;
            case Fx::polyPressure:   schedule ({ pos, Event::polyPressure,  rowNote, 0,       f.value }); break;

            case Fx::noteCut:
                schedule ({ pos + f.value * tick, Event::noteOff, rowNote, 0, 0 });
                break;

            case Fx::retrigger:
                if (f.value > 0)
                    for (int t = f.value; t < Fx::ticksPerRow; t += f.value)
                        schedule ({ pos + t * tick, Event::noteOn, rowNote, retrigVelocity, 0 });
                break;

            case Fx::controlChange:
                // Roll CC (default 30 = "C1E vv"): a roll at vv hits per *beat*, starting with the row's note
                // and repeating through the row. Not tied to the 6-tick grid; at 4 rows per beat
                // 08 = 1/32, 0C = 1/32 triplets, 10 = 1/64. Values up to rows-per-beat give just the note.
                if (f.index == roll && f.value > 0)
                {
                    const auto interval = samplesPerRow * rowsPerBeat.load() / f.value;

                    for (int k = 1; k < maxRollHits && k * interval < samplesPerRow - 0.5; ++k)
                        schedule ({ pos + k * interval, Event::noteOn, rowNote, retrigVelocity, 0 });
                }
                break;

            default:
                break;
        }
    }
}

void TrackerSequencerPlugin::schedule (Event e) noexcept
{
    if (numEvents >= maxEvents)
        return;

    // Keep the list sorted by time; equal times keep insertion order
    int i = numEvents;

    while (i > 0 && events[(size_t) (i - 1)].samplePos > e.samplePos)
    {
        events[(size_t) i] = events[(size_t) (i - 1)];
        --i;
    }

    events[(size_t) i] = e;
    ++numEvents;
}

void TrackerSequencerPlugin::dispatchEvents (int numSamples, double timeOffset, bool holdBack)
{
    int done = 0;

    // When holding back, nothing is performed now: everything shifts into the next block
    // (events that end up with negative positions are performed at its very start)
    while (! holdBack && done < numEvents && events[(size_t) done].samplePos < numSamples)
    {
        const auto& e = events[(size_t) done];
        perform (e, timeOffset + std::max (0.0, e.samplePos) / currentSampleRate);
        ++done;
    }

    for (int i = done; i < numEvents; ++i)
    {
        events[(size_t) (i - done)] = events[(size_t) i];
        events[(size_t) (i - done)].samplePos -= numSamples;
    }

    numEvents -= done;
}

void TrackerSequencerPlugin::perform (const Event& e, double time)
{
    const auto group = umpGroup.load();
    const auto channel = umpChannel.load();
    const int note = e.note >= 0 ? e.note : activeNote;   // -1 = "the sounding note"

    switch (e.type)
    {
        case Event::noteOn:
        {
            if (note < 0)
                return;

            const auto vel = e.a <= 0x7f ? e.a : activeVelocity;   // 0xff = reuse (retrigger)
            releaseActiveNote (time);
            emit (midi2::noteOn (group, channel, (uint8_t) note, midi2::velocity7To16 (vel)), time);
            activeNote = note;
            activeVelocity = vel;
            break;
        }

        case Event::noteOff:
            if (note >= 0 && note == activeNote)
                releaseActiveNote (time);
            break;

        case Event::releaseActive:
            releaseActiveNote (time);
            break;

        case Event::cc:
            if (! applyMappedCC (e.a, e.b))   // a mapped CC drives plugin parameters instead
                emit (midi2::controlChange (group, channel, e.a, midi2::value7To32 (e.b)), time);
            break;

        case Event::perNoteCC:
            if (note >= 0)
                emit (midi2::perNoteController (group, channel, (uint8_t) note, e.a, midi2::value7To32 (e.b)), time);
            break;

        case Event::perNotePitch:
            if (note >= 0)
                emit (midi2::perNotePitchBend (group, channel, (uint8_t) note, midi2::value7To32 (e.b)), time);
            break;

        case Event::polyPressure:
            if (note >= 0)
                emit (midi2::polyPressure (group, channel, (uint8_t) note, midi2::value7To32 (e.b)), time);
            break;

        case Event::pitchBend:
            emit (midi2::pitchBend (group, channel, midi2::value7To32 (e.b)), time);
            break;

        case Event::programChange:
            emit (midi2::programChange (group, channel, e.b), time);
            break;
    }
}

bool TrackerSequencerPlugin::applyMappedCC (int cc, int value)
{
    // The message thread only holds the lock for a pointer swap
    const juce::SpinLock::ScopedLockType sl (ccMapLock);
    return ccMap != nullptr && ccMap->apply (cc, value);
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
