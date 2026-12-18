# Chords — implementation notes

Companion to the `J` arpeggio: write a real chord on one row of one track.

## Musical interface

Two new FX commands (both in the normal FX columns, on a row **with a note**):

| FX | Meaning |
|----|---------|
| `K xx yy` | **Intervals.** The row's note plus `+xx` and `+yy` semitones (a value of `00` adds nothing). `K 04 07` = major triad, `K 03 07` = minor triad, `K 0C 00` = octave. |
| `H tt yy` | **Chord type.** `tt` = index into the built-in chord table (hex), `yy` = inversion (`00` root position, `01` first inversion, ...). Gives 3, 4 and 5 note chords. |

Chord table (`Source/Chords.h`, one place to extend it):

```
00 maj   0 4 7         0A m7     0 3 7 10        14 6/9   0 4 7 9 14
01 min   0 3 7         0B mmaj7  0 3 7 11        15 power 0 7 12
02 dim   0 3 6         0C m7b5   0 3 6 10
03 aug   0 4 8         0D dim7   0 3 6 9
04 sus2  0 2 7         0E 7sus4  0 5 7 10
05 sus4  0 5 7         0F add9   0 4 7 14
06 6     0 4 7 9       10 madd9  0 3 7 14
07 m6    0 3 7 9       11 9      0 4 7 10 14
08 7     0 4 7 10      12 maj9   0 4 7 11 14
09 maj7  0 4 7 11      13 m9     0 3 7 10 14
```

If a row carries both `K` and `H`, the first one in the FX columns wins.

## Polyphony rule

* **Sample tracks (slicer / sampler mode): mono.** `K` and `H` are ignored, the row plays its
  single note (so a pattern can move between track types without breaking).
* **Instrument tracks (VST3 / AU / Cmajor) and MIDI OUT: up to 5 voices** (`Chords::maxVoices`).
  If a chord has more notes than the track allows, the **highest** notes are dropped (root and
  bass are kept). Notes above 127 are dropped too.

Worst case is 8 tracks x 5 voices = 40 voices, but spread over 8 separate plugin instances
(5 voices each — normal for a synth), and sample tracks add nothing.

## Engine changes

* `Source/Chords.h` (new) — table + `Chords::build()`: FX slot + root note + voice cap -> sorted,
  de-duplicated pitch list, `[0]` = the "main" note.
* `Pattern.h` — `Fx::chordIntervals = 'K'`, `Fx::chordType = 'H'`; both use the INDEX field.
* `TrackerSequencerPlugin` — still one *main* note (`activeNote`, it is what per-note messages,
  note-cut and arp refer to) plus up to 4 *extra* chord notes (`extraNotes`).
  * `Event::chordNote` — note-on for an extra note (same time as the main note-on).
  * `releaseActiveNote()` releases the main note and all extras, so a new note, a note-off,
    `X` cut, stop, relocation and "all notes off" all end the whole chord.
  * Retrigger (`R`) and roll hits on a chord row use "the sounding note" (`note = -1`) and
    **re-strike the whole chord**.
  * `setChordVoices(n)` — 1 for sample tracks, 5 otherwise; `TrackerEngine::setMode` sets it.
  * `maxEvents` 128 -> 256 (a 32-hit roll of a 5-note chord is 160 events).
  * `J` on a chord row replaces the chord by the arpeggio from the first tick that changes
    pitch — don't combine them.
* `TrackerEngine::getChordVoices(channel)` — used by the MIDI export.
* `MidiExport.h` — mirrors the sequencer (`Kind::chordNote`, extras released with the main note).

## UI

* Help window: FX page (`K`, `H`, chord list + polyphony rule).
* FX columns show `K`/`H` with an INDEX like `J` (`Fx::usesIndex`).
* Project files already store FX as command + index + value, nothing to migrate.

## Tests

`--chordtest out.txt` (offline, no single-instance), in `Source/SelfTests.h`:

1. `K 04 07` -> three simultaneous note-ons, one note-off per note on the next note.
2. `H 01 00` (min) / `H 09 00` (maj7, 4 notes) / `H 11 00` (9, 5 notes) / inversion.
3. Voice cap: a sample-style sequencer (`setChordVoices(1)`) plays the root only; cap 3 drops the highest.
4. Note-off `===`, `X` cut and stop release every chord note (nothing hangs).
5. `R` retrigger on a chord row re-strikes the chord.
6. MIDI export contains the chord notes.
7. CPU check: 8 stand-alone sequencers playing 5-note chords for 10 s of audio — event count and
   time the MIDI generation took (the sequencer side is negligible; the plugin side is what costs).
