# LondonTracker scales reference

Generated from `Source/Scales.h` (the SCALE button list). All scales are 12-TET; note names use the tracker's sharp spelling.

**Scale lock behaviour:** a typed or MIDI-played note outside the scale is moved to the nearest scale note; on a tie, the lower note wins. Slice-key tracks are exempt.

## Overview (root C)

| # | Group | Scale | Semitones | Intervals | Steps | Notes in C |
|---|---|---|---|---|---|---|
| 0 | — | Chromatic | 0 1 2 3 4 5 6 7 8 9 10 11 | 1 b2 2 b3 3 4 b5 5 b6 6 b7 7 | 1-1-1-1-1-1-1-1-1-1-1-1 | C C# D D# E F F# G G# A A# B |
| 1 | Greek modes | Ionian (Major) | 0 2 4 5 7 9 11 | 1 2 3 4 5 6 7 | 2-2-1-2-2-2-1 | C D E F G A B |
| 2 | Greek modes | Dorian | 0 2 3 5 7 9 10 | 1 2 b3 4 5 6 b7 | 2-1-2-2-2-1-2 | C D D# F G A A# |
| 3 | Greek modes | Phrygian | 0 1 3 5 7 8 10 | 1 b2 b3 4 5 b6 b7 | 1-2-2-2-1-2-2 | C C# D# F G G# A# |
| 4 | Greek modes | Lydian | 0 2 4 6 7 9 11 | 1 2 3 #4 5 6 7 | 2-2-2-1-2-2-1 | C D E F# G A B |
| 5 | Greek modes | Mixolydian | 0 2 4 5 7 9 10 | 1 2 3 4 5 6 b7 | 2-2-1-2-2-1-2 | C D E F G A A# |
| 6 | Greek modes | Aeolian (Minor) | 0 2 3 5 7 8 10 | 1 2 b3 4 5 b6 b7 | 2-1-2-2-1-2-2 | C D D# F G G# A# |
| 7 | Greek modes | Locrian | 0 1 3 5 6 8 10 | 1 b2 b3 4 b5 b6 b7 | 1-2-2-1-2-2-2 | C C# D# F F# G# A# |
| 8 | Greek modes | Harmonic Minor | 0 2 3 5 7 8 11 | 1 2 b3 4 5 b6 7 | 2-1-2-2-1-3-1 | C D D# F G G# B |
| 9 | Greek modes | Melodic Minor | 0 2 3 5 7 9 11 | 1 2 b3 4 5 6 7 | 2-1-2-2-2-2-1 | C D D# F G A B |
| 10 | Pentatonic | Major Pentatonic | 0 2 4 7 9 | 1 2 3 5 6 | 2-2-3-2-3 | C D E G A |
| 11 | Pentatonic | Minor Pentatonic | 0 3 5 7 10 | 1 b3 4 5 b7 | 3-2-2-3-2 | C D# F G A# |
| 12 | Pentatonic | Ritusen | 0 2 5 7 9 | 1 2 4 5 6 | 2-3-2-2-3 | C D F G A |
| 13 | Pentatonic | Egyptian | 0 2 5 7 10 | 1 2 4 5 b7 | 2-3-2-3-2 | C D F G A# |
| 14 | Jazz / Blues | Bebop Dominant | 0 2 4 5 7 9 10 11 | 1 2 3 4 5 6 b7 7 | 2-2-1-2-2-1-1-1 | C D E F G A A# B |
| 15 | Jazz / Blues | Bebop Major | 0 2 4 5 7 8 9 11 | 1 2 3 4 5 b6 6 7 | 2-2-1-2-1-1-2-1 | C D E F G G# A B |
| 16 | Jazz / Blues | Blues | 0 3 5 6 7 10 | 1 b3 4 b5 5 b7 | 3-2-1-1-3-2 | C D# F F# G A# |
| 17 | Jazz / Blues | Major Blues | 0 2 3 4 7 9 | 1 2 b3 3 5 6 | 2-1-1-3-2-3 | C D D# E G A |
| 18 | Mediterranean | Flamenco | 0 1 4 5 7 8 10 | 1 b2 3 4 5 b6 b7 | 1-3-1-2-1-2-2 | C C# E F G G# A# |
| 19 | Mediterranean | Neapolitan Major | 0 1 3 5 7 9 11 | 1 b2 b3 4 5 6 7 | 1-2-2-2-2-2-1 | C C# D# F G A B |
| 20 | Mediterranean | Neapolitan Minor | 0 1 3 5 7 8 11 | 1 b2 b3 4 5 b6 7 | 1-2-2-2-1-3-1 | C C# D# F G G# B |
| 21 | Arabic | Hijaz Kar | 0 1 4 5 7 8 11 | 1 b2 3 4 5 b6 7 | 1-3-1-2-1-3-1 | C C# E F G G# B |
| 22 | Arabic | Arabian | 0 2 4 5 6 8 10 | 1 2 3 4 b5 b6 b7 | 2-2-1-1-2-2-2 | C D E F F# G# A# |
| 23 | Arabic | Nikriz | 0 2 3 6 7 9 10 | 1 2 b3 b5 5 6 b7 | 2-1-3-1-2-1-2 | C D D# F# G A A# |
| 24 | Japanese | Hirajoshi | 0 2 3 7 8 | 1 2 b3 5 b6 | 2-1-4-1-4 | C D D# G G# |
| 25 | Japanese | Sakura (In) | 0 1 5 7 8 | 1 b2 4 5 b6 | 1-4-2-1-4 | C C# F G G# |
| 26 | Japanese | Iwato | 0 1 5 6 10 | 1 b2 4 b5 b7 | 1-4-1-4-2 | C C# F F# A# |
| 27 | Japanese | Kumoi | 0 2 3 7 9 | 1 2 b3 5 6 | 2-1-4-2-3 | C D D# G A |
| 28 | Chinese | Chinese | 0 4 6 7 11 | 1 3 #4 5 7 | 4-2-1-4-1 | C E F# G B |
| 29 | Chinese | Jiao | 0 3 5 8 10 | 1 b3 4 b6 b7 | 3-2-3-2-2 | C D# F G# A# |
| 30 | Chinese | Zhi | 0 2 5 7 9 | 1 2 4 5 6 | 2-3-2-2-3 | C D F G A |
| 31 | Java / Bali | Pelog | 0 1 3 7 8 | 1 b2 b3 5 b6 | 1-2-4-1-4 | C C# D# G G# |
| 32 | Java / Bali | Slendro | 0 2 5 7 10 | 1 2 4 5 b7 | 2-3-2-3-2 | C D F G A# |

Steps = semitones between consecutive scale notes, wrapping to the octave.

### Notes

- **Flamenco**: Phrygian dominant = SC "spanish", maqam Hijaz
- **Hijaz Kar**: double harmonic
- **Arabian**: major Locrian
- **Pelog**: 12-TET approximation (Bali selisir)
- **Slendro**: 12-TET approximation

## Each scale in all 12 roots

### —

#### Chromatic

Intervals: 1 b2 2 b3 3 4 b5 5 b6 6 b7 7 · Steps: 1-1-1-1-1-1-1-1-1-1-1-1

| Root | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| **C** | C | C# | D | D# | E | F | F# | G | G# | A | A# | B |
| **C#** | C# | D | D# | E | F | F# | G | G# | A | A# | B | C |
| **D** | D | D# | E | F | F# | G | G# | A | A# | B | C | C# |
| **D#** | D# | E | F | F# | G | G# | A | A# | B | C | C# | D |
| **E** | E | F | F# | G | G# | A | A# | B | C | C# | D | D# |
| **F** | F | F# | G | G# | A | A# | B | C | C# | D | D# | E |
| **F#** | F# | G | G# | A | A# | B | C | C# | D | D# | E | F |
| **G** | G | G# | A | A# | B | C | C# | D | D# | E | F | F# |
| **G#** | G# | A | A# | B | C | C# | D | D# | E | F | F# | G |
| **A** | A | A# | B | C | C# | D | D# | E | F | F# | G | G# |
| **A#** | A# | B | C | C# | D | D# | E | F | F# | G | G# | A |
| **B** | B | C | C# | D | D# | E | F | F# | G | G# | A | A# |

### Greek modes

#### Ionian (Major)

Intervals: 1 2 3 4 5 6 7 · Steps: 2-2-1-2-2-2-1

| Root | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|
| **C** | C | D | E | F | G | A | B |
| **C#** | C# | D# | F | F# | G# | A# | C |
| **D** | D | E | F# | G | A | B | C# |
| **D#** | D# | F | G | G# | A# | C | D |
| **E** | E | F# | G# | A | B | C# | D# |
| **F** | F | G | A | A# | C | D | E |
| **F#** | F# | G# | A# | B | C# | D# | F |
| **G** | G | A | B | C | D | E | F# |
| **G#** | G# | A# | C | C# | D# | F | G |
| **A** | A | B | C# | D | E | F# | G# |
| **A#** | A# | C | D | D# | F | G | A |
| **B** | B | C# | D# | E | F# | G# | A# |

#### Dorian

Intervals: 1 2 b3 4 5 6 b7 · Steps: 2-1-2-2-2-1-2

| Root | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|
| **C** | C | D | D# | F | G | A | A# |
| **C#** | C# | D# | E | F# | G# | A# | B |
| **D** | D | E | F | G | A | B | C |
| **D#** | D# | F | F# | G# | A# | C | C# |
| **E** | E | F# | G | A | B | C# | D |
| **F** | F | G | G# | A# | C | D | D# |
| **F#** | F# | G# | A | B | C# | D# | E |
| **G** | G | A | A# | C | D | E | F |
| **G#** | G# | A# | B | C# | D# | F | F# |
| **A** | A | B | C | D | E | F# | G |
| **A#** | A# | C | C# | D# | F | G | G# |
| **B** | B | C# | D | E | F# | G# | A |

#### Phrygian

Intervals: 1 b2 b3 4 5 b6 b7 · Steps: 1-2-2-2-1-2-2

| Root | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|
| **C** | C | C# | D# | F | G | G# | A# |
| **C#** | C# | D | E | F# | G# | A | B |
| **D** | D | D# | F | G | A | A# | C |
| **D#** | D# | E | F# | G# | A# | B | C# |
| **E** | E | F | G | A | B | C | D |
| **F** | F | F# | G# | A# | C | C# | D# |
| **F#** | F# | G | A | B | C# | D | E |
| **G** | G | G# | A# | C | D | D# | F |
| **G#** | G# | A | B | C# | D# | E | F# |
| **A** | A | A# | C | D | E | F | G |
| **A#** | A# | B | C# | D# | F | F# | G# |
| **B** | B | C | D | E | F# | G | A |

#### Lydian

Intervals: 1 2 3 #4 5 6 7 · Steps: 2-2-2-1-2-2-1

| Root | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|
| **C** | C | D | E | F# | G | A | B |
| **C#** | C# | D# | F | G | G# | A# | C |
| **D** | D | E | F# | G# | A | B | C# |
| **D#** | D# | F | G | A | A# | C | D |
| **E** | E | F# | G# | A# | B | C# | D# |
| **F** | F | G | A | B | C | D | E |
| **F#** | F# | G# | A# | C | C# | D# | F |
| **G** | G | A | B | C# | D | E | F# |
| **G#** | G# | A# | C | D | D# | F | G |
| **A** | A | B | C# | D# | E | F# | G# |
| **A#** | A# | C | D | E | F | G | A |
| **B** | B | C# | D# | F | F# | G# | A# |

#### Mixolydian

Intervals: 1 2 3 4 5 6 b7 · Steps: 2-2-1-2-2-1-2

| Root | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|
| **C** | C | D | E | F | G | A | A# |
| **C#** | C# | D# | F | F# | G# | A# | B |
| **D** | D | E | F# | G | A | B | C |
| **D#** | D# | F | G | G# | A# | C | C# |
| **E** | E | F# | G# | A | B | C# | D |
| **F** | F | G | A | A# | C | D | D# |
| **F#** | F# | G# | A# | B | C# | D# | E |
| **G** | G | A | B | C | D | E | F |
| **G#** | G# | A# | C | C# | D# | F | F# |
| **A** | A | B | C# | D | E | F# | G |
| **A#** | A# | C | D | D# | F | G | G# |
| **B** | B | C# | D# | E | F# | G# | A |

#### Aeolian (Minor)

Intervals: 1 2 b3 4 5 b6 b7 · Steps: 2-1-2-2-1-2-2

| Root | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|
| **C** | C | D | D# | F | G | G# | A# |
| **C#** | C# | D# | E | F# | G# | A | B |
| **D** | D | E | F | G | A | A# | C |
| **D#** | D# | F | F# | G# | A# | B | C# |
| **E** | E | F# | G | A | B | C | D |
| **F** | F | G | G# | A# | C | C# | D# |
| **F#** | F# | G# | A | B | C# | D | E |
| **G** | G | A | A# | C | D | D# | F |
| **G#** | G# | A# | B | C# | D# | E | F# |
| **A** | A | B | C | D | E | F | G |
| **A#** | A# | C | C# | D# | F | F# | G# |
| **B** | B | C# | D | E | F# | G | A |

#### Locrian

Intervals: 1 b2 b3 4 b5 b6 b7 · Steps: 1-2-2-1-2-2-2

| Root | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|
| **C** | C | C# | D# | F | F# | G# | A# |
| **C#** | C# | D | E | F# | G | A | B |
| **D** | D | D# | F | G | G# | A# | C |
| **D#** | D# | E | F# | G# | A | B | C# |
| **E** | E | F | G | A | A# | C | D |
| **F** | F | F# | G# | A# | B | C# | D# |
| **F#** | F# | G | A | B | C | D | E |
| **G** | G | G# | A# | C | C# | D# | F |
| **G#** | G# | A | B | C# | D | E | F# |
| **A** | A | A# | C | D | D# | F | G |
| **A#** | A# | B | C# | D# | E | F# | G# |
| **B** | B | C | D | E | F | G | A |

#### Harmonic Minor

Intervals: 1 2 b3 4 5 b6 7 · Steps: 2-1-2-2-1-3-1

| Root | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|
| **C** | C | D | D# | F | G | G# | B |
| **C#** | C# | D# | E | F# | G# | A | C |
| **D** | D | E | F | G | A | A# | C# |
| **D#** | D# | F | F# | G# | A# | B | D |
| **E** | E | F# | G | A | B | C | D# |
| **F** | F | G | G# | A# | C | C# | E |
| **F#** | F# | G# | A | B | C# | D | F |
| **G** | G | A | A# | C | D | D# | F# |
| **G#** | G# | A# | B | C# | D# | E | G |
| **A** | A | B | C | D | E | F | G# |
| **A#** | A# | C | C# | D# | F | F# | A |
| **B** | B | C# | D | E | F# | G | A# |

#### Melodic Minor

Intervals: 1 2 b3 4 5 6 7 · Steps: 2-1-2-2-2-2-1

| Root | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|
| **C** | C | D | D# | F | G | A | B |
| **C#** | C# | D# | E | F# | G# | A# | C |
| **D** | D | E | F | G | A | B | C# |
| **D#** | D# | F | F# | G# | A# | C | D |
| **E** | E | F# | G | A | B | C# | D# |
| **F** | F | G | G# | A# | C | D | E |
| **F#** | F# | G# | A | B | C# | D# | F |
| **G** | G | A | A# | C | D | E | F# |
| **G#** | G# | A# | B | C# | D# | F | G |
| **A** | A | B | C | D | E | F# | G# |
| **A#** | A# | C | C# | D# | F | G | A |
| **B** | B | C# | D | E | F# | G# | A# |

### Pentatonic

#### Major Pentatonic

Intervals: 1 2 3 5 6 · Steps: 2-2-3-2-3

| Root | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| **C** | C | D | E | G | A |
| **C#** | C# | D# | F | G# | A# |
| **D** | D | E | F# | A | B |
| **D#** | D# | F | G | A# | C |
| **E** | E | F# | G# | B | C# |
| **F** | F | G | A | C | D |
| **F#** | F# | G# | A# | C# | D# |
| **G** | G | A | B | D | E |
| **G#** | G# | A# | C | D# | F |
| **A** | A | B | C# | E | F# |
| **A#** | A# | C | D | F | G |
| **B** | B | C# | D# | F# | G# |

#### Minor Pentatonic

Intervals: 1 b3 4 5 b7 · Steps: 3-2-2-3-2

| Root | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| **C** | C | D# | F | G | A# |
| **C#** | C# | E | F# | G# | B |
| **D** | D | F | G | A | C |
| **D#** | D# | F# | G# | A# | C# |
| **E** | E | G | A | B | D |
| **F** | F | G# | A# | C | D# |
| **F#** | F# | A | B | C# | E |
| **G** | G | A# | C | D | F |
| **G#** | G# | B | C# | D# | F# |
| **A** | A | C | D | E | G |
| **A#** | A# | C# | D# | F | G# |
| **B** | B | D | E | F# | A |

#### Ritusen

Intervals: 1 2 4 5 6 · Steps: 2-3-2-2-3

| Root | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| **C** | C | D | F | G | A |
| **C#** | C# | D# | F# | G# | A# |
| **D** | D | E | G | A | B |
| **D#** | D# | F | G# | A# | C |
| **E** | E | F# | A | B | C# |
| **F** | F | G | A# | C | D |
| **F#** | F# | G# | B | C# | D# |
| **G** | G | A | C | D | E |
| **G#** | G# | A# | C# | D# | F |
| **A** | A | B | D | E | F# |
| **A#** | A# | C | D# | F | G |
| **B** | B | C# | E | F# | G# |

#### Egyptian

Intervals: 1 2 4 5 b7 · Steps: 2-3-2-3-2

| Root | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| **C** | C | D | F | G | A# |
| **C#** | C# | D# | F# | G# | B |
| **D** | D | E | G | A | C |
| **D#** | D# | F | G# | A# | C# |
| **E** | E | F# | A | B | D |
| **F** | F | G | A# | C | D# |
| **F#** | F# | G# | B | C# | E |
| **G** | G | A | C | D | F |
| **G#** | G# | A# | C# | D# | F# |
| **A** | A | B | D | E | G |
| **A#** | A# | C | D# | F | G# |
| **B** | B | C# | E | F# | A |

### Jazz / Blues

#### Bebop Dominant

Intervals: 1 2 3 4 5 6 b7 7 · Steps: 2-2-1-2-2-1-1-1

| Root | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| **C** | C | D | E | F | G | A | A# | B |
| **C#** | C# | D# | F | F# | G# | A# | B | C |
| **D** | D | E | F# | G | A | B | C | C# |
| **D#** | D# | F | G | G# | A# | C | C# | D |
| **E** | E | F# | G# | A | B | C# | D | D# |
| **F** | F | G | A | A# | C | D | D# | E |
| **F#** | F# | G# | A# | B | C# | D# | E | F |
| **G** | G | A | B | C | D | E | F | F# |
| **G#** | G# | A# | C | C# | D# | F | F# | G |
| **A** | A | B | C# | D | E | F# | G | G# |
| **A#** | A# | C | D | D# | F | G | G# | A |
| **B** | B | C# | D# | E | F# | G# | A | A# |

#### Bebop Major

Intervals: 1 2 3 4 5 b6 6 7 · Steps: 2-2-1-2-1-1-2-1

| Root | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| **C** | C | D | E | F | G | G# | A | B |
| **C#** | C# | D# | F | F# | G# | A | A# | C |
| **D** | D | E | F# | G | A | A# | B | C# |
| **D#** | D# | F | G | G# | A# | B | C | D |
| **E** | E | F# | G# | A | B | C | C# | D# |
| **F** | F | G | A | A# | C | C# | D | E |
| **F#** | F# | G# | A# | B | C# | D | D# | F |
| **G** | G | A | B | C | D | D# | E | F# |
| **G#** | G# | A# | C | C# | D# | E | F | G |
| **A** | A | B | C# | D | E | F | F# | G# |
| **A#** | A# | C | D | D# | F | F# | G | A |
| **B** | B | C# | D# | E | F# | G | G# | A# |

#### Blues

Intervals: 1 b3 4 b5 5 b7 · Steps: 3-2-1-1-3-2

| Root | 1 | 2 | 3 | 4 | 5 | 6 |
|---|---|---|---|---|---|---|
| **C** | C | D# | F | F# | G | A# |
| **C#** | C# | E | F# | G | G# | B |
| **D** | D | F | G | G# | A | C |
| **D#** | D# | F# | G# | A | A# | C# |
| **E** | E | G | A | A# | B | D |
| **F** | F | G# | A# | B | C | D# |
| **F#** | F# | A | B | C | C# | E |
| **G** | G | A# | C | C# | D | F |
| **G#** | G# | B | C# | D | D# | F# |
| **A** | A | C | D | D# | E | G |
| **A#** | A# | C# | D# | E | F | G# |
| **B** | B | D | E | F | F# | A |

#### Major Blues

Intervals: 1 2 b3 3 5 6 · Steps: 2-1-1-3-2-3

| Root | 1 | 2 | 3 | 4 | 5 | 6 |
|---|---|---|---|---|---|---|
| **C** | C | D | D# | E | G | A |
| **C#** | C# | D# | E | F | G# | A# |
| **D** | D | E | F | F# | A | B |
| **D#** | D# | F | F# | G | A# | C |
| **E** | E | F# | G | G# | B | C# |
| **F** | F | G | G# | A | C | D |
| **F#** | F# | G# | A | A# | C# | D# |
| **G** | G | A | A# | B | D | E |
| **G#** | G# | A# | B | C | D# | F |
| **A** | A | B | C | C# | E | F# |
| **A#** | A# | C | C# | D | F | G |
| **B** | B | C# | D | D# | F# | G# |

### Mediterranean

#### Flamenco

Intervals: 1 b2 3 4 5 b6 b7 · Steps: 1-3-1-2-1-2-2

| Root | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|
| **C** | C | C# | E | F | G | G# | A# |
| **C#** | C# | D | F | F# | G# | A | B |
| **D** | D | D# | F# | G | A | A# | C |
| **D#** | D# | E | G | G# | A# | B | C# |
| **E** | E | F | G# | A | B | C | D |
| **F** | F | F# | A | A# | C | C# | D# |
| **F#** | F# | G | A# | B | C# | D | E |
| **G** | G | G# | B | C | D | D# | F |
| **G#** | G# | A | C | C# | D# | E | F# |
| **A** | A | A# | C# | D | E | F | G |
| **A#** | A# | B | D | D# | F | F# | G# |
| **B** | B | C | D# | E | F# | G | A |

#### Neapolitan Major

Intervals: 1 b2 b3 4 5 6 7 · Steps: 1-2-2-2-2-2-1

| Root | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|
| **C** | C | C# | D# | F | G | A | B |
| **C#** | C# | D | E | F# | G# | A# | C |
| **D** | D | D# | F | G | A | B | C# |
| **D#** | D# | E | F# | G# | A# | C | D |
| **E** | E | F | G | A | B | C# | D# |
| **F** | F | F# | G# | A# | C | D | E |
| **F#** | F# | G | A | B | C# | D# | F |
| **G** | G | G# | A# | C | D | E | F# |
| **G#** | G# | A | B | C# | D# | F | G |
| **A** | A | A# | C | D | E | F# | G# |
| **A#** | A# | B | C# | D# | F | G | A |
| **B** | B | C | D | E | F# | G# | A# |

#### Neapolitan Minor

Intervals: 1 b2 b3 4 5 b6 7 · Steps: 1-2-2-2-1-3-1

| Root | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|
| **C** | C | C# | D# | F | G | G# | B |
| **C#** | C# | D | E | F# | G# | A | C |
| **D** | D | D# | F | G | A | A# | C# |
| **D#** | D# | E | F# | G# | A# | B | D |
| **E** | E | F | G | A | B | C | D# |
| **F** | F | F# | G# | A# | C | C# | E |
| **F#** | F# | G | A | B | C# | D | F |
| **G** | G | G# | A# | C | D | D# | F# |
| **G#** | G# | A | B | C# | D# | E | G |
| **A** | A | A# | C | D | E | F | G# |
| **A#** | A# | B | C# | D# | F | F# | A |
| **B** | B | C | D | E | F# | G | A# |

### Arabic

#### Hijaz Kar

Intervals: 1 b2 3 4 5 b6 7 · Steps: 1-3-1-2-1-3-1

| Root | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|
| **C** | C | C# | E | F | G | G# | B |
| **C#** | C# | D | F | F# | G# | A | C |
| **D** | D | D# | F# | G | A | A# | C# |
| **D#** | D# | E | G | G# | A# | B | D |
| **E** | E | F | G# | A | B | C | D# |
| **F** | F | F# | A | A# | C | C# | E |
| **F#** | F# | G | A# | B | C# | D | F |
| **G** | G | G# | B | C | D | D# | F# |
| **G#** | G# | A | C | C# | D# | E | G |
| **A** | A | A# | C# | D | E | F | G# |
| **A#** | A# | B | D | D# | F | F# | A |
| **B** | B | C | D# | E | F# | G | A# |

#### Arabian

Intervals: 1 2 3 4 b5 b6 b7 · Steps: 2-2-1-1-2-2-2

| Root | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|
| **C** | C | D | E | F | F# | G# | A# |
| **C#** | C# | D# | F | F# | G | A | B |
| **D** | D | E | F# | G | G# | A# | C |
| **D#** | D# | F | G | G# | A | B | C# |
| **E** | E | F# | G# | A | A# | C | D |
| **F** | F | G | A | A# | B | C# | D# |
| **F#** | F# | G# | A# | B | C | D | E |
| **G** | G | A | B | C | C# | D# | F |
| **G#** | G# | A# | C | C# | D | E | F# |
| **A** | A | B | C# | D | D# | F | G |
| **A#** | A# | C | D | D# | E | F# | G# |
| **B** | B | C# | D# | E | F | G | A |

#### Nikriz

Intervals: 1 2 b3 b5 5 6 b7 · Steps: 2-1-3-1-2-1-2

| Root | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|
| **C** | C | D | D# | F# | G | A | A# |
| **C#** | C# | D# | E | G | G# | A# | B |
| **D** | D | E | F | G# | A | B | C |
| **D#** | D# | F | F# | A | A# | C | C# |
| **E** | E | F# | G | A# | B | C# | D |
| **F** | F | G | G# | B | C | D | D# |
| **F#** | F# | G# | A | C | C# | D# | E |
| **G** | G | A | A# | C# | D | E | F |
| **G#** | G# | A# | B | D | D# | F | F# |
| **A** | A | B | C | D# | E | F# | G |
| **A#** | A# | C | C# | E | F | G | G# |
| **B** | B | C# | D | F | F# | G# | A |

### Japanese

#### Hirajoshi

Intervals: 1 2 b3 5 b6 · Steps: 2-1-4-1-4

| Root | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| **C** | C | D | D# | G | G# |
| **C#** | C# | D# | E | G# | A |
| **D** | D | E | F | A | A# |
| **D#** | D# | F | F# | A# | B |
| **E** | E | F# | G | B | C |
| **F** | F | G | G# | C | C# |
| **F#** | F# | G# | A | C# | D |
| **G** | G | A | A# | D | D# |
| **G#** | G# | A# | B | D# | E |
| **A** | A | B | C | E | F |
| **A#** | A# | C | C# | F | F# |
| **B** | B | C# | D | F# | G |

#### Sakura (In)

Intervals: 1 b2 4 5 b6 · Steps: 1-4-2-1-4

| Root | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| **C** | C | C# | F | G | G# |
| **C#** | C# | D | F# | G# | A |
| **D** | D | D# | G | A | A# |
| **D#** | D# | E | G# | A# | B |
| **E** | E | F | A | B | C |
| **F** | F | F# | A# | C | C# |
| **F#** | F# | G | B | C# | D |
| **G** | G | G# | C | D | D# |
| **G#** | G# | A | C# | D# | E |
| **A** | A | A# | D | E | F |
| **A#** | A# | B | D# | F | F# |
| **B** | B | C | E | F# | G |

#### Iwato

Intervals: 1 b2 4 b5 b7 · Steps: 1-4-1-4-2

| Root | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| **C** | C | C# | F | F# | A# |
| **C#** | C# | D | F# | G | B |
| **D** | D | D# | G | G# | C |
| **D#** | D# | E | G# | A | C# |
| **E** | E | F | A | A# | D |
| **F** | F | F# | A# | B | D# |
| **F#** | F# | G | B | C | E |
| **G** | G | G# | C | C# | F |
| **G#** | G# | A | C# | D | F# |
| **A** | A | A# | D | D# | G |
| **A#** | A# | B | D# | E | G# |
| **B** | B | C | E | F | A |

#### Kumoi

Intervals: 1 2 b3 5 6 · Steps: 2-1-4-2-3

| Root | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| **C** | C | D | D# | G | A |
| **C#** | C# | D# | E | G# | A# |
| **D** | D | E | F | A | B |
| **D#** | D# | F | F# | A# | C |
| **E** | E | F# | G | B | C# |
| **F** | F | G | G# | C | D |
| **F#** | F# | G# | A | C# | D# |
| **G** | G | A | A# | D | E |
| **G#** | G# | A# | B | D# | F |
| **A** | A | B | C | E | F# |
| **A#** | A# | C | C# | F | G |
| **B** | B | C# | D | F# | G# |

### Chinese

#### Chinese

Intervals: 1 3 #4 5 7 · Steps: 4-2-1-4-1

| Root | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| **C** | C | E | F# | G | B |
| **C#** | C# | F | G | G# | C |
| **D** | D | F# | G# | A | C# |
| **D#** | D# | G | A | A# | D |
| **E** | E | G# | A# | B | D# |
| **F** | F | A | B | C | E |
| **F#** | F# | A# | C | C# | F |
| **G** | G | B | C# | D | F# |
| **G#** | G# | C | D | D# | G |
| **A** | A | C# | D# | E | G# |
| **A#** | A# | D | E | F | A |
| **B** | B | D# | F | F# | A# |

#### Jiao

Intervals: 1 b3 4 b6 b7 · Steps: 3-2-3-2-2

| Root | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| **C** | C | D# | F | G# | A# |
| **C#** | C# | E | F# | A | B |
| **D** | D | F | G | A# | C |
| **D#** | D# | F# | G# | B | C# |
| **E** | E | G | A | C | D |
| **F** | F | G# | A# | C# | D# |
| **F#** | F# | A | B | D | E |
| **G** | G | A# | C | D# | F |
| **G#** | G# | B | C# | E | F# |
| **A** | A | C | D | F | G |
| **A#** | A# | C# | D# | F# | G# |
| **B** | B | D | E | G | A |

#### Zhi

Intervals: 1 2 4 5 6 · Steps: 2-3-2-2-3

| Root | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| **C** | C | D | F | G | A |
| **C#** | C# | D# | F# | G# | A# |
| **D** | D | E | G | A | B |
| **D#** | D# | F | G# | A# | C |
| **E** | E | F# | A | B | C# |
| **F** | F | G | A# | C | D |
| **F#** | F# | G# | B | C# | D# |
| **G** | G | A | C | D | E |
| **G#** | G# | A# | C# | D# | F |
| **A** | A | B | D | E | F# |
| **A#** | A# | C | D# | F | G |
| **B** | B | C# | E | F# | G# |

### Java / Bali

#### Pelog

Intervals: 1 b2 b3 5 b6 · Steps: 1-2-4-1-4

| Root | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| **C** | C | C# | D# | G | G# |
| **C#** | C# | D | E | G# | A |
| **D** | D | D# | F | A | A# |
| **D#** | D# | E | F# | A# | B |
| **E** | E | F | G | B | C |
| **F** | F | F# | G# | C | C# |
| **F#** | F# | G | A | C# | D |
| **G** | G | G# | A# | D | D# |
| **G#** | G# | A | B | D# | E |
| **A** | A | A# | C | E | F |
| **A#** | A# | B | C# | F | F# |
| **B** | B | C | D | F# | G |

#### Slendro

Intervals: 1 2 4 5 b7 · Steps: 2-3-2-3-2

| Root | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| **C** | C | D | F | G | A# |
| **C#** | C# | D# | F# | G# | B |
| **D** | D | E | G | A | C |
| **D#** | D# | F | G# | A# | C# |
| **E** | E | F# | A | B | D |
| **F** | F | G | A# | C | D# |
| **F#** | F# | G# | B | C# | E |
| **G** | G | A | C | D | F |
| **G#** | G# | A# | C# | D# | F# |
| **A** | A | B | D | E | G |
| **A#** | A# | C | D# | F | G# |
| **B** | B | C# | E | F# | A |
