# SoftComputing Tracker

SoftComputing Tracker is an experimental device made with Tracktion Engine and with Cmajor patches inside it.

All logos and products are the property of their respective owners.

**No online support. No refunds.**

## License and source code

Copyright (C) 2026 Domenico Cipriani / Soft Computing. SoftComputing Tracker is free software, released under the GNU General Public License v3 or (at your option) any later version. Copies may be sold; every recipient has the full GPL rights.

The complete source code of every release is public, with one tag per version (`v<version>`):

**https://github.com/lucretiomsp/LondonTrackerz**

See `LICENSE` (GPLv3 text), `LICENSING.md` (scope, source offer, modifications, trademarks) and `THIRD_PARTY_NOTICES.md` (bundled components and their licenses).

## Supported systems

| | |
|---|---|
| **OS** | macOS (built with minimum target 12.0 Monterey; tested on macOS 14.8 Sonoma) |
| **Processor** | Apple Silicon (arm64) only. Tested on an Apple M1. Intel Macs are not supported: the app binary is arm64-only. |

---

# New FX commands

You type them in the FX command column like the existing ones.

| Cell | What it does |
|------|--------------|
| `Y -- vv` | **Chance:** the row plays with probability vv/7F (7F always, 40 ≈ 50%, 00 never). |
| `I xx yy` | **Loop condition:** the row plays on pass xx of every yy loops of the pattern. `I 04 04` is a fill every 4th loop. The count starts at Play and restarts when another pattern takes over. |
| `J xx yy` | **Arpeggio:** each tick plays the note, then +xx, then +yy semitones (`J 04 07` = major chord). On a row with no note it arpeggiates the note that's already playing. |
| `S -- vv` | **Slide:** the note starts at the previous note's pitch and glides to its own over vv ticks (06 = one row). |
| `V xx yy` | **Vibrato:** xx = cycles per bar, yy = depth in 1/16 semitone. It lasts one row; put V on several rows in a row and it continues smoothly. |

## How they behave

- A row that fails Y or I is skipped completely: its note, note-off and all its effects. If a row has both Y and I, it has to pass both.
- Slide and vibrato bend the whole track. They work through channel pitch bend, so they affect every note on that track. While they run they override a manual B bend, and they put the bend back to centre when they finish, on Stop, or when you jump the playhead.
- There's a new track-menu setting, **"Pitch bend range"** (±1 to 48 semitones, default 2). Slide and vibrato need it to match the instrument's own bend range. The built-in sampler now follows this setting instead of its fixed ±2. For plugins and MIDI out you have to set the same range in the synth yourself, or slides and vibrato will come out the wrong size. It's saved in the .ltproj.

## Choices worth knowing about

- **Arpeggio and slide retrigger the note.** The arpeggio plays a new note-on for each step rather than bending the pitch, so each step re-attacks. Steps that land on the note already playing are skipped, so you don't get doubled hits.
- **Slides are limited by the bend range.** If the jump is bigger than the range, the slide starts from the edge of the range instead of the true previous pitch.
- **After an arpeggio, its last step keeps sounding.** Trackers usually snap back to the base note on the next row; here the pitch stays on the last step unless the next row plays something.
