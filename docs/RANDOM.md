# Random pattern — implementation notes

Right-click in the pattern editor > **Random** (submenu).

## Behaviour

Common to everything:
- Works on the selection (rows x tracks); no selection = the whole pattern on the cursor track.
- Slice-key tracks are skipped. Existing content in the filled rows is replaced.
- One undo step (`performUndoable`).
- **Scale lock**: if a SCALE is selected (SCALE button), only notes of that scale + root are used.
  Without one, a style uses its own default scale (on the selected root).

### Pattern box (title strip): Random (all tracks)
Right-click a pattern cell in the bank bar > **Random (all tracks)** — same list (Plain + styles),
but fills the whole pattern: all 8 tracks, every row (`randomFillStyle (style, patternIndex)`).
Undoable per pattern (`PatternBankBar::onRandom`, set in MainComponent).

### Random > Plain (every row)
A random note on every row, C-2..C-4 (MIDI 36..72), default velocity.

### Random > styles (menu order)
Chiptune, Electro, House, DnB, Dubstep, Breakbeat, Arp, Chaos, Techno, Acid, Trance, Ambient.

Each style is one line in `RandomStyles::all()` (`Source/RandomStyles.h`):
note range, default scale, mode, onset chance per 16th of the bar, note-off (staccato) chance,
root bias, octave-jump chance, accent chance + velocities, walk step.

| Style | Range | Default scale | Mode | Feel |
|---|---|---|---|---|
| Chiptune | 60..84 | Major Pentatonic | walk | dense 16ths, small steps, octave hops |
| Electro | 36..60 | Minor Pentatonic | motif | syncopated, staccato |
| House | 36..60 | Dorian | motif | offbeat stabs |
| DnB | 28..52 | Minor Pentatonic | random | sparse broken bass |
| Dubstep | 24..48 | Phrygian | random | very sparse, long low notes |
| Breakbeat | 36..60 | Minor Pentatonic | random | uneven syncopation |
| Arp | 48..84 | Aeolian | arp | steady 16ths up/down the scale |
| Chaos | 24..96 | Chromatic | random | 50% density, random velocity |
| Techno | 36..60 | Minor Pentatonic | motif | steady 16ths, root heavy |
| Acid | 36..60 | Phrygian | motif | dense, accents, octave leaps |
| Trance | 48..84 | Aeolian | walk | constant 16ths, 1-step walk |
| Ambient | 36..84 | Lydian | random | few soft notes |

Modes: **random** = free pick; **walk** = a few scale steps from the previous note;
**arp** = up/down through the pool; **motif** = one bar (rhythm + pitches) repeated, with 10 %
mutation per step so bars don't loop identically.

## Code

- `PatternEditor::randomFillSelection` (plain) and `PatternEditor::randomFillStyle (index)` — `Source/PatternEditor.cpp`
- `Source/RandomStyles.h` — the style table (add styles here; menu follows table order).
- `PatternEditor::seedRandom` — deterministic tests.
- Menu in `PatternEditor::showContextMenu`; help text in `Source/HelpWindow.h` (EDITING).
- Test: `--randomtest out.txt` (offline, no single-instance): notes in range/scale per style, selected scale wins, one undo.

## Ideas to increment

- Tune the styles by ear (onset tables, ranges); more styles (Trap, Garage, Jungle, Synthwave...).
- Style intensity / density slider; "re-roll" with the same settings; fixed seed.
- Configurable range via a prompt (like Transpose...).
- Random FX per style (chance `Y`, arp `J`, slide `S`), velocity shaping, note lengths via note-offs.
- Chord-aware / multi-track styles (bass on track 1, lead on track 2) when several tracks are selected.
- Save user styles.
