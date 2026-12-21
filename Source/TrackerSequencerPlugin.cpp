#include "TrackerSequencerPlugin.h"

namespace lt
{

const char* TrackerSequencerPlugin::xmlTypeName = "softComputingTrackerSequencer";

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
    {
        activeNote = -1;
        numExtraNotes = 0;
    }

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
                const auto word = liveCCs[static_cast<size_t> (i.first + k)];
                applyMappedCC (word >> 8, word & 0x7f);
            }
    }

    // 2. Pattern playback
    auto* bank = patternBank.load (std::memory_order_acquire);
    const bool playing = fc.isPlaying && bank != nullptr;

    const auto samplesPerRow = currentSampleRate * 60.0 / (bpm.load() * static_cast<double> (rowsPerBeat.load()));
    const auto blockStart = fc.editTime.getStart().inSeconds();
    currentSamplesPerRow = samplesPerRow;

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

            resetModulation (offset);

            const auto rowsElapsed = blockStart * currentSampleRate / samplesPerRow;
            const auto nextRowIndex = std::max (0.0, std::ceil (rowsElapsed - 1.0e-9));

            // Playback start: play the requested pattern (a relocation keeps the current one)
            if (! wasPlaying)
            {
                currentPattern = bank->latch (static_cast<int64_t> (nextRowIndex));
                patternPass = 0;
                lastPatternNote = -1;
            }

            const int length = bank->get (currentPattern).getLength();

            samplesUntilNextRow = (nextRowIndex - rowsElapsed) * samplesPerRow;
            currentRow = static_cast<int> ((startRow.load() + static_cast<int64_t> (nextRowIndex)) % length) - 1;
            timelineRow = static_cast<int64_t> (nextRowIndex) - 1;
        }
    }
    else if (wasPlaying)
    {
        numEvents = 0;
        releaseActiveNote (offset);
        resetModulation (offset);
        currentRow = -1;
    }

    wasPlaying = playing;
    expectedBlockStart = fc.editTime.getEnd().inSeconds();

    // Mute / solo come from the pattern: the playing one (or, stopped, the selected one).
    // Checked every block (a live M / S click) and on every row (a pattern change).
    const int track = trackIndex.load();
    gateChangeAt = -1;

    if (bank != nullptr)
        setSilenced (! bank->get (playing ? currentPattern : bank->getRequested()).isAudible (track), 0.0);
    else
        setSilenced (false, 0.0);

    if (playing)
    {
        const auto numSamples = static_cast<double> (fc.bufferNumSamples);

        while (samplesUntilNextRow < numSamples)
        {
            ++timelineRow;

            if (currentRow >= 0 && currentRow + 1 >= bank->get (currentPattern).getLength())
            {
                // End of the pattern: this is where a queued pattern change happens
                const auto next = bank->latch (timelineRow);
                patternPass = next == currentPattern ? patternPass + 1 : 0;
                currentPattern = next;
                currentRow = 0;
            }
            else
            {
                currentRow = currentRow < -1 ? 0 : currentRow + 1;
            }

            const auto& pattern = bank->get (currentPattern);
            setSilenced (! pattern.isAudible (track), samplesUntilNextRow);

            if (! silenced)
                scheduleRow (pattern, currentRow, samplesUntilNextRow, samplesPerRow);

            samplesUntilNextRow += samplesPerRow;
        }

        samplesUntilNextRow -= numSamples;
    }

    dispatchEvents (fc.bufferNumSamples, offset, midi->isAllNotesOff && deferOnAllNotesOff.load());

    if (auto* g = gate.load (std::memory_order_acquire))
    {
        g->open.store (! silenced, std::memory_order_relaxed);
        g->changeAt.store (gateChangeAt < 0 ? -1 : juce::jlimit (0, std::max (0, fc.bufferNumSamples - 1), static_cast<int> (gateChangeAt)),
                           std::memory_order_release);
    }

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

    // Yxx / Ixxyy: a row that doesn't pass is skipped whole (note, note-off and effects)
    if (! rowPasses (step))
        return;

    // The pattern's swing (MPC style): the odd rows come late, everything on them moves along
    pos += Pattern::swingDelayRows (pat.getSwing(), row) * samplesPerRow;

    // Dxx delays the whole row (note and its effects) by xx ticks
    if (auto d = step.findFx (Fx::noteDelay))
        pos += std::min<int> (d->value, Fx::ticksPerRow - 1) * tick;

    // K / H: the row's chord. The lowest note is the track's main note (what X, A, N, P act on), the
    // others are extra notes; repeat hits (R, roll) use "the sounding note" so they re-strike all of it.
    std::array<int, Chords::maxVoices> chord {};
    const int chordSize = step.isNote() ? Chords::build (step, step.note, chordVoices.load(), chord) : 1;
    const int8_t rowNote = step.isNote() ? static_cast<int8_t> (chordSize > 1 ? chord[0] : step.note) : static_cast<int8_t> (-1);
    const int8_t hitNote = chordSize > 1 ? static_cast<int8_t> (-1) : rowNote;
    const int roll = rollCC.load();
    const auto retrigVelocity = step.isNote() ? step.velocity : static_cast<uint8_t> (0xff);   // 0xff = the sounding note's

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
    {
        // Sxx: the note starts bent to the previous note's pitch and glides home in xx ticks
        // (as far as the bend range reaches). Any other note cancels a slide still going.
        // Scheduled first, so the bend is already there when the note starts.
        const auto* s = step.findFx (Fx::slide);
        const int range = bendRange.load();

        if (s != nullptr && s->value > 0 && lastPatternNote >= 0 && lastPatternNote != step.note)
            schedule ({ pos, Event::slide, -1, 0, 0, static_cast<float> (juce::jlimit (-range, range, lastPatternNote - step.note)), s->value * tick });
        else
            schedule ({ pos, Event::slide, -1, 0, 0, 0.0f, 0.0 });

        schedule ({ pos, Event::noteOn, rowNote, step.velocity, 0 });

        for (int k = 1; k < chordSize; ++k)
            schedule ({ pos, Event::chordNote, static_cast<int8_t> (chord[static_cast<size_t> (k)]), step.velocity, 0 });

        lastPatternNote = step.note;
    }
    else if (step.isNoteOff())
    {
        schedule ({ pos, Event::releaseActive, -1, 0, 0 });
    }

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
                        schedule ({ pos + t * tick, Event::noteOn, hitNote, retrigVelocity, 0 });
                break;

            case Fx::controlChange:
                // Roll CC (default 30 = "C1E vv"): a roll at vv hits per *beat*, starting with the row's note
                // and repeating through the row. Not tied to the 6-tick grid; at 4 rows per beat
                // 08 = 1/32, 0C = 1/32 triplets, 10 = 1/64. Values up to rows-per-beat give just the note.
                if (f.index == roll && f.value > 0)
                {
                    const auto interval = samplesPerRow * rowsPerBeat.load() / f.value;

                    for (int k = 1; k < maxRollHits && k * interval < samplesPerRow - 0.5; ++k)
                        schedule ({ pos + k * interval, Event::noteOn, hitNote, retrigVelocity, 0 });
                }
                break;

            case Fx::arpeggio:
                // Jxxyy: tick by tick note, +xx, +yy, note, +xx, +yy  (on the row's note, or the
                // track's last note if the row has none; only while a note is sounding)
                if (lastPatternNote >= 0 && (f.index > 0 || f.value > 0))
                {
                    const std::array<int, 3> offsets { 0, f.index, f.value };

                    for (int t = 0; t < Fx::ticksPerRow; ++t)
                        if (const int n = lastPatternNote + offsets[static_cast<size_t> (t % 3)]; n <= 127)
                            schedule ({ pos + t * tick, Event::arpNote, static_cast<int8_t> (n), retrigVelocity, 0 });
                }
                break;

            case Fx::vibrato:
                // Vxxyy: lasts this row; a V on the next row carries on in phase
                schedule ({ pos, Event::vibrato, -1, f.index, f.value, 0.0f, samplesPerRow });
                break;

            default:
                break;
        }
    }
}

void TrackerSequencerPlugin::setSilenced (bool shouldBeSilent, double pos)
{
    if (shouldBeSilent == silenced)
        return;

    silenced = shouldBeSilent;
    gateChangeAt = pos;

    if (! silenced)
        return;

    // Muted from here on: what the track still had to play (delayed rows, retriggers, cuts...)
    // is dropped, and the sounding note ends; slide / vibrato bends go back to rest
    int keep = 0;

    while (keep < numEvents && events[static_cast<size_t> (keep)].samplePos < pos)
        ++keep;

    numEvents = keep;
    schedule ({ pos, Event::releaseActive, -1, 0, 0 });
    schedule ({ pos, Event::slide, -1, 0, 0, 0.0f, 0.0 });
    schedule ({ pos, Event::vibrato, -1, 0, 0 });
}

bool TrackerSequencerPlugin::rowPasses (const Step& step) noexcept
{
    bool passes = true;

    // Ixxyy: pass xx (01..yy) of every yy passes through the pattern; yy = 00: always
    if (auto* c = step.findFx (Fx::loopCondition); c != nullptr && c->value > 0)
    {
        const int every = c->value;
        const int which = juce::jlimit (1, every, static_cast<int> (c->index));
        passes = patternPass % every == which - 1;
    }

    // Yvv: chance vv / 7F (7F = always, 00 = never)
    if (auto* p = step.findFx (Fx::probability))
        passes = random.nextInt (127) < p->value && passes;

    return passes;
}

void TrackerSequencerPlugin::schedule (Event e) noexcept
{
    if (numEvents >= maxEvents)
        return;

    // Keep the list sorted by time; equal times keep insertion order
    int i = numEvents;

    while (i > 0 && events[static_cast<size_t> (i - 1)].samplePos > e.samplePos)
    {
        events[static_cast<size_t> (i)] = events[static_cast<size_t> (i - 1)];
        --i;
    }

    events[static_cast<size_t> (i)] = e;
    ++numEvents;
}

void TrackerSequencerPlugin::dispatchEvents (int numSamples, double timeOffset, bool holdBack)
{
    int done = 0;
    double modulatedUpTo = 0;

    // When holding back, nothing is performed now: everything shifts into the next block
    // (events that end up with negative positions are performed at its very start)
    while (! holdBack && done < numEvents && events[static_cast<size_t> (done)].samplePos < numSamples)
    {
        const auto& e = events[static_cast<size_t> (done)];
        const auto at = std::max (0.0, e.samplePos);

        // Slide / vibrato bends run between the events, so an event sees the modulation as of its time
        runModulation (modulatedUpTo, at, timeOffset);
        modulatedUpTo = std::max (modulatedUpTo, at);

        perform (e, timeOffset + at / currentSampleRate);
        ++done;
    }

    if (! holdBack)
        runModulation (modulatedUpTo, numSamples, timeOffset);

    for (int i = done; i < numEvents; ++i)
    {
        events[static_cast<size_t> (i - done)] = events[static_cast<size_t> (i)];
        events[static_cast<size_t> (i - done)].samplePos -= numSamples;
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

            // A repeat of the sounding note (note -1) strikes its whole chord again
            const auto extras = extraNotes;
            const int numExtras = e.note < 0 ? numExtraNotes : 0;

            releaseActiveNote (time);
            emit (midi2::noteOn (group, channel, static_cast<uint8_t> (note), midi2::velocity7To16 (vel)), time);
            activeNote = note;
            activeVelocity = vel;

            for (int k = 0; k < numExtras; ++k)
            {
                emit (midi2::noteOn (group, channel, static_cast<uint8_t> (extras[static_cast<size_t> (k)]), midi2::velocity7To16 (vel)), time);
                extraNotes[static_cast<size_t> (numExtraNotes++)] = extras[static_cast<size_t> (k)];
            }

            break;
        }

        case Event::chordNote:
        {
            // Only alongside the main note, once per pitch, and within the track's voice limit
            if (activeNote < 0 || note == activeNote || numExtraNotes >= static_cast<int> (extraNotes.size())
                 || numExtraNotes + 1 >= chordVoices.load()
                 || std::find (extraNotes.begin(), extraNotes.begin() + numExtraNotes, note) != extraNotes.begin() + numExtraNotes)
                return;

            emit (midi2::noteOn (group, channel, static_cast<uint8_t> (note), midi2::velocity7To16 (e.a <= 0x7f ? e.a : activeVelocity)), time);
            extraNotes[static_cast<size_t> (numExtraNotes++)] = note;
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
                emit (midi2::perNoteController (group, channel, static_cast<uint8_t> (note), e.a, midi2::value7To32 (e.b)), time);
            break;

        case Event::perNotePitch:
            if (note >= 0)
                emit (midi2::perNotePitchBend (group, channel, static_cast<uint8_t> (note), midi2::value7To32 (e.b)), time);
            break;

        case Event::polyPressure:
            if (note >= 0)
                emit (midi2::polyPressure (group, channel, static_cast<uint8_t> (note), midi2::value7To32 (e.b)), time);
            break;

        case Event::pitchBend:
            emit (midi2::pitchBend (group, channel, midi2::value7To32 (e.b)), time);
            lastBend14 = -1;   // set by hand: the next slide / vibrato update always sends
            break;

        case Event::programChange:
            emit (midi2::programChange (group, channel, e.b), time);
            break;

        case Event::arpNote:
        {
            if (activeNote < 0 || note == activeNote)   // nothing sounding, or already this pitch
                return;

            const auto vel = e.a <= 0x7f ? e.a : activeVelocity;
            releaseActiveNote (time);
            emit (midi2::noteOn (group, channel, static_cast<uint8_t> (note), midi2::velocity7To16 (vel)), time);
            activeNote = note;
            activeVelocity = vel;
            break;
        }

        case Event::slide:
            if (e.duration > 0 && ! juce::exactlyEqual (e.semitones, 0.0f))
            {
                slideOffset = e.semitones;
                slideDuration = e.duration;
                slideElapsed = 0;
                sendModulation (time, true);
                samplesUntilModUpdate = currentSampleRate / modRateHz;
            }
            else if (! juce::exactlyEqual (slideOffset, 0.0))   // a plain note cuts a slide short: back to its own pitch
            {
                slideOffset = 0;
                sendModulation (time, false);
            }
            break;

        case Event::vibrato:
        {
            const bool wasVibrating = vibratoRemaining > 0;

            if (e.a == 0 || e.b == 0)
            {
                vibratoRemaining = 0;
            }
            else
            {
                const auto samplesPerBar = 4.0 * rowsPerBeat.load() * currentSamplesPerRow;
                vibratoCyclesPerSample = e.a / samplesPerBar;
                vibratoDepth = e.b / 16.0;
                vibratoRemaining = e.duration * 1.02;   // a little past the row, so the next row's V joins up

                if (! wasVibrating)
                {
                    vibratoPhase = 0;
                    samplesUntilModUpdate = 0;
                }
            }

            if (wasVibrating && vibratoRemaining <= 0)
                sendModulation (time, false);
            break;
        }
    }
}

//==============================================================================
void TrackerSequencerPlugin::runModulation (double fromSample, double toSample, double timeOffset)
{
    auto t = fromSample;

    while (isModulating() && t < toSample)
    {
        const auto step = std::min (std::max (0.0, samplesUntilModUpdate), toSample - t);
        advanceModulation (step);
        t += step;
        samplesUntilModUpdate -= step;

        // On the update grid, and once more right when the modulation ends (back to rest)
        if (samplesUntilModUpdate <= 0 || ! isModulating())
        {
            sendModulation (timeOffset + t / currentSampleRate, false);
            samplesUntilModUpdate = currentSampleRate / modRateHz;
        }
    }
}

void TrackerSequencerPlugin::advanceModulation (double samples) noexcept
{
    if (! juce::exactlyEqual (slideOffset, 0.0))
    {
        slideElapsed += samples;

        if (slideElapsed >= slideDuration)
            slideOffset = 0;
    }

    if (vibratoRemaining > 0)
    {
        vibratoPhase = std::fmod (vibratoPhase + samples * vibratoCyclesPerSample, 1.0);
        vibratoRemaining = std::max (0.0, vibratoRemaining - samples);
    }
}

void TrackerSequencerPlugin::sendModulation (double timeInBlock, bool force)
{
    double semitones = 0;

    if (! juce::exactlyEqual (slideOffset, 0.0) && slideDuration > 0)
        semitones += slideOffset * (1.0 - std::min (1.0, slideElapsed / slideDuration));

    if (vibratoRemaining > 0)
        semitones += vibratoDepth * std::sin (juce::MathConstants<double>::twoPi * vibratoPhase);

    const auto bend14 = juce::jlimit (0, 16383, juce::roundToInt (8192.0 + semitones / bendRange.load() * 8192.0));

    if (force || bend14 != lastBend14)
    {
        emit (midi2::pitchBend (umpGroup.load(), umpChannel.load(), static_cast<uint32_t> (bend14) << 18), timeInBlock);
        lastBend14 = bend14;
    }
}

void TrackerSequencerPlugin::resetModulation (double timeInBlock)
{
    slideOffset = 0;
    vibratoRemaining = 0;
    samplesUntilModUpdate = 0;

    // Leave the instrument at rest if a slide / vibrato bent it (a hand-set B bend stays)
    if (lastBend14 >= 0 && lastBend14 != 8192)
        sendModulation (timeInBlock, false);
}

bool TrackerSequencerPlugin::applyMappedCC (int cc, int value)
{
    // The message thread only holds the lock for a pointer swap
    const juce::SpinLock::ScopedLockType sl (ccMapLock);
    return ccMap != nullptr && ccMap->apply (cc, value);
}

void TrackerSequencerPlugin::releaseActiveNote (double time)
{
    for (int k = 0; k < numExtraNotes; ++k)
        emit (midi2::noteOff (umpGroup.load(), umpChannel.load(), static_cast<uint8_t> (extraNotes[static_cast<size_t> (k)])), time);

    numExtraNotes = 0;

    if (activeNote >= 0)
    {
        emit (midi2::noteOff (umpGroup.load(), umpChannel.load(), static_cast<uint8_t> (activeNote)), time);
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
