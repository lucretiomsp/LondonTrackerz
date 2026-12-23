#pragma once

#include "TrackerEngine.h"
#include "TrackerLookAndFeel.h"

namespace lt
{

//==============================================================================
/** One tab of the help window. */
struct HelpPage
{
    juce::String tab;    // tab button label
    juce::String text;   // drawn line by line; unindented all-caps first word = heading
};

/** The help, split into tabs: START (the basics) first, then one page per topic.
    (Not called getHelpText: inside a Component that name resolves to juce::Component::getHelpText(),
    the empty accessibility help string.) */
inline std::vector<HelpPage> getHelpPages()
{
    std::vector<HelpPage> pages;

    //==========================================================================
    pages.push_back ({ "START",
        "SOFT COMPUTING TRACKER\n"
        "\n"
        "A ProTracker-style pattern sequencer. 8 tracks, each one plays its own sample (sampler\n"
        "with slices), a VST3 / AU / Cmajor instrument, or an external synth over MIDI.\n"
        "8 banks x 16 patterns, a mixer with insert and master FX, and the whole thing is saved\n"
        "in one project file.\n"
        "\n"
        "THE SCREEN\n"
        "  Title bar          transport, BPM and the pattern banks (BANK A-H, PATT 1-16)\n"
        "  Buttons            TRACK, LOAD SAMPLE, INSTR, FX, SLICE, MIXER, AUDIO/MIDI, HELP\n"
        "  Track headers      track name and mode, M / S (mute / solo), live scope\n"
        "                     (click it: instrument window / SLICE screen)\n"
        "  Pattern            one column group per track:  NOTE  VELOCITY  CMD INDEX VALUE\n"
        "                     the playing row is green, the edit line is in the middle\n"
        "\n"
        "QUICK START\n"
        "  1. Pick a track    click its header or press TAB\n"
        "  2. Add a sound     LOAD SAMPLE (or drop an audio file on the window), or pick a\n"
        "                     plugin with INSTR\n"
        "  3. ESC             turn EDIT mode on (the centre bar turns red)\n"
        "  4. A W S E D ...   type notes like on a piano;  Z / X octave down / up\n"
        "  5. SPACE           play / stop\n"
        "  6. Cmd+S           save the project\n"
        "\n"
        "ESSENTIAL KEYS\n"
        "  SPACE / RETURN     play / stop from the top / from the cursor row\n"
        "  ESC                EDIT (record) mode on / off\n"
        "  Arrows, TAB        move the cursor, next track\n"
        "  DEL / BKSP         clear\n"
        "  Cmd+Z, Cmd+Shift+Z undo / redo\n"
        "  Right-click        context menu: Fill, Transpose, Fade, clipboard\n"
        "  Cmd+E              EDIT mode on / off (same as ESC)\n"
        "  CAPS LOCK          EDIT mode on / off (every press flips it)\n"
        "  LIVE REC / Cmd+L   live recording on / off\n"
        "  SLICE / Cmd+R      rows view <-> slice editor\n"
        "  MIXER / Cmd+M / F3 the mixer on / off (ESC: back to the pattern)\n"
        "  INSTR / Cmd+I      load an instrument;  FX / Cmd+F: an effect (first empty slot)\n"
        "  HELP / Cmd+/       this window\n"
        "\n"
        "  Every shortcut on one page: the SHORTCUTS tab (press 2)\n"
        "\n"
        "THIS WINDOW\n"
        "  Tabs               click one, or press Left / Right or 1-9\n"
        "  Up/Dn, PgUp/PgDn   scroll (or the mouse wheel)\n"
        "  ESC                close\n" });

    //==========================================================================
    pages.push_back ({ "SHORTCUTS",
        "ALL SHORTCUTS  (Cmd = the Command key;  details on the KEYS / SLICE / MIXER tabs)\n"
        "\n"
        "GLOBAL  (pattern, slice screen and mixer)\n"
        "  SPACE              play / stop from the top\n"
        "  Cmd+E              EDIT mode on / off\n"
        "  CAPS LOCK          EDIT mode on / off (every press flips it)\n"
        "  Cmd+L              LIVE REC on / off\n"
        "  Cmd+Shift+E        LIVE REC overdub <-> replace\n"
        "  Cmd+R              rows view <-> SLICE screen\n"
        "  Cmd+M / F3         MIXER on / off\n"
        "  Alt+TAB            pattern <-> MIXER\n"
        "  Cmd+I              load an instrument on the current track\n"
        "  Cmd+F              load an effect into the current track's first empty FX slot\n"
        "  Cmd+/              help (this window)\n"
        "  Cmd+N              new project\n"
        "  Cmd+O              open project\n"
        "  Cmd+S              save\n"
        "  Cmd+Shift+S        save as\n"
        "\n"
        "PATTERN - TRANSPORT & MODES\n"
        "  RETURN             play / stop from the cursor row\n"
        "  ESC                EDIT mode on / off\n"
        "\n"
        "PATTERN - MOVING\n"
        "  Up / Down          1 row  (while playing: only in EDIT)\n"
        "  PgUp / PgDn        16 rows  (while playing: only in EDIT)\n"
        "  Home / End         first / last row\n"
        "  Left / Right       previous / next column\n"
        "  TAB / Shift+TAB    next / previous track\n"
        "\n"
        "PATTERN - SELECTION & CLIPBOARD\n"
        "  Shift+arrows       extend the selection (Left / Right: by track)\n"
        "  Shift+PgUp/PgDn    extend the selection by 16 rows\n"
        "  Cmd+A              select the cursor column (whole track)\n"
        "  Cmd+C / X / V      copy / cut / paste the selection\n"
        "  Cmd+C / V          with the mouse over a PATT button: copy / paste that pattern\n"
        "  Cmd+Z              undo\n"
        "  Cmd+Shift+Z, Cmd+Y redo\n"
        "  DEL / BKSP         clear the selection\n"
        "\n"
        "PATTERN - EDITING  (EDIT mode)\n"
        "  BKSP               clear the cell and move down (note column: note, FX1 and FX2)\n"
        "  DEL (Fn+BKSP)      the same, but on the note column it keeps the FX\n"
        "  Shift+BKSP         delete row (rows below move up)\n"
        "  Cmd+Shift+I/Insert insert row\n"
        "  Cmd+Up / Cmd+Dn    transpose the note +1 / -1 semitone\n"
        "  Cmd+Shift+Up / Dn  transpose +12 / -12\n"
        "  Cmd+K              slice keys (SK) on / off for the cursor track\n"
        "\n"
        "NOTE COLUMN\n"
        "  A W S E D F T G Y H U J K O L P ; '\n"
        "                     piano keys  C C# D D# E F F# G G# A A# B C C# D D# E F\n"
        "  0-8                on a row with a note: set its octave (C-3, 5 -> C-5)\n"
        "  =                  note off (===): stops the note playing on this track\n"
        "                     (also ` and \\, and 1 on a row without a note)\n"
        "  Z / X              octave down / up\n"
        "  F1 / F2            octave down / up (any column)\n"
        "  C / V              default velocity -20 / +20\n"
        "  In a plugin window the note keys play that window's track, SPACE = play / stop\n"
        "                     (written to the pattern only while LIVE REC is recording)\n"
        "\n"
        "FX COMMAND COLUMN\n"
        "  C N P B A G D X R  enter that command (see the FX tab)\n"
        "  Y I J K H S V\n"
        "  .                  clear\n"
        "\n"
        "VELOCITY / FX INDEX / FX VALUE COLUMNS\n"
        "  0-9 A-F            hex digit (00-7F)\n"
        "\n"
        "SLICE SCREEN\n"
        "  + / -              zoom in / out\n"
        "  0                  show the whole sample\n"
        "  Cmd+K              slice keys on / off\n"
        "  Cmd+Z, Cmd+Shift+Z undo / redo slice screen edits (also Cmd+Y)\n"
        "  Note keys, Z X C V audition (nothing is written)\n"
        "  ESC                back to the pattern\n"
        "\n"
        "MIXER\n"
        "  Left / Right, TAB  previous / next track (Shift+TAB: previous)\n"
        "  Up / Down          gain +1 / -1 dB  (Shift: 0.1 dB)\n"
        "  M / S              mute / solo the selected track\n"
        "  ESC                back to the pattern\n"
        "\n"
        "PROMPTS  (Fill, Transpose, Fade, MIDI learn CC box)\n"
        "  RETURN             apply\n"
        "  ESC                close / stop learning\n"
        "\n"
        "HELP WINDOW\n"
        "  Left / Right, 1-9  previous / next tab, go to tab\n"
        "  Up / Dn, PgUp/PgDn scroll;  Home / End: top / bottom\n"
        "  ESC                close\n"
        "\n"
        "MOUSE MODIFIERS\n"
        "  Shift+click / drag select a block of steps\n"
        "  Right-click        context menu (Fill, Transpose, Fade, Random, clipboard)\n"
        "  Cmd/Alt-click S    solo this track only\n"
        "  Shift+drag / wheel fine (faders, PAN) / coarse (value boxes)\n"
        "  Shift+wheel        scroll tracks sideways\n"
        "  Double-click       value box: type a value;  fader / PAN: reset\n" });

    //==========================================================================
    pages.push_back ({ "KEYS",
        "TRANSPORT\n"
        "  SPACE              play / stop from the top\n"
        "  RETURN             play / stop from the cursor row\n"
        "  ESC / Cmd+E        toggle EDIT (record) mode - red centre bar when on\n"
        "  Cmd+L              toggle LIVE REC (replaces EDIT while armed)\n"
        "  Cmd+R              toggle rows view <-> SLICE screen\n"
        "  Cmd+M / F3         toggle the MIXER\n"
        "\n"
        "NAVIGATION\n"
        "  Arrows             move cursor (rows / columns)\n"
        "  PgUp / PgDn        move 16 rows\n"
        "  Home / End         first / last row\n"
        "  TAB / Shift+TAB    next / previous track\n"
        "  Mouse wheel        move rows;  sideways or Shift+wheel: scroll tracks\n"
        "  Click              move cursor to that cell (also while playing;\n"
        "                     plain play: the row keeps following playback)\n"
        "                     click a track header: track menu\n"
        "  Right-click        context menu for the step / selection\n"
        "\n"
        "NOTE COLUMN (in EDIT mode)\n"
        "  A W S E D F T G Y H U J K O L P ; '\n"
        "                     piano keys  C C# D D# E F F# G G# A A# B C C# D D# E F\n"
        "                     (octave 3: A = C-3 = MIDI 60)\n"
        "  0-8                on a row with a note: set its octave (C-3, 5 -> C-5)\n"
        "  =                  note off (===): stops the note playing on this track\n"
        "                     (also ` and \\, and 1 on a row without a note)\n"
        "  Z / X  (F1 / F2)   octave down / up\n"
        "  C / V              default velocity down / up by 20\n"
        "  SCALE button       scale lock: root + scale (modes, pentatonics, blues, bebop,\n"
        "                     Japanese, Chinese, Arabic, Java/Bali...). Typed and MIDI IN\n"
        "                     notes outside it go to the nearest scale note (tie: lower).\n"
        "                     Chromatic = off. Not applied to slice keys tracks\n"
        "\n"
        "VELOCITY / FX INDEX / FX VALUE COLUMNS\n"
        "  0-9 A-F            hex digits (00-7F)\n"
        "\n"
        "FX COMMAND COLUMN\n"
        "  C N P B A G D X R  enter a command (see the FX tab)\n"
        "  Y I J K H S V\n"
        "  .                  clear\n"
        "\n"
        "EDITING\n"
        "  BKSP               clear at cursor (or the whole selection); on the note column\n"
        "                     it clears the note, FX1 and FX2\n"
        "  DEL (Fn+BKSP)      the same, but on the note column it keeps the FX\n"
        "  Shift+BKSP         delete row (pull the rows below up)\n"
        "  Cmd+Shift+I/Insert insert row\n"
        "  Cmd+Up / Cmd+Dn    transpose +1 / -1 semitone   (Shift: +12 / -12)\n"
        "  Right-click > Transpose...   type any number of semitones (e.g. -5, 7)\n"
        "  Right-click > Fade > Velocity / FX1 value / FX2 value > Fade in... / Fade out...\n"
        "                     ramps that value over the selected rows, per track. Asks MIN MAX\n"
        "                     in hex (e.g. 10 7F). FX fades also take a command first:\n"
        "                     C1B 01 7F  writes C 1B on EVERY selected row, values 01..7F\n"
        "                     Y 10 7F    the same for a command without an index\n"
        "                     01 7F      no command: only rows that already have one in that slot\n"
        "  Right-click > Random > Plain   a random note on every row of the selection (C-2..C-4)\n"
        "  Right-click > Random > <style> Chiptune, Electro, House, DnB, Dubstep, Breakbeat, Arp,\n"
        "                     Chaos, Techno, Acid, Trance, Ambient: rhythm, range and motif of the style.\n"
        "                     With a SCALE selected only notes of that scale (else the style's own);\n"
        "                     one undo step, Cmd+Z undoes it\n"
        "  Right-click a pattern box (title strip) > Random (all tracks): the same, for ALL 8 tracks\n"
        "                     and every row of that pattern\n"
        "  DUPLICATE button   append a copy of the pattern (32 rows -> 64, max 256; undoable)\n"
        "\n"
        "SELECTION & CLIPBOARD\n"
        "  Shift+arrows       extend selection (Shift+PgUp/PgDn: 16 rows)\n"
        "  Shift+click / drag select a block of steps (works while playing too;\n"
        "                     the view holds still while the button is down)\n"
        "  Cmd+A              select the cursor column (whole track)\n"
        "  Cmd+K              slice keys (SK) on/off for the cursor track\n"
        "  Cmd+C / X / V      copy / cut / paste\n"
        "  Cmd+Z              undo (10 levels; any pattern edit, CLEAR, DUPLICATE, LENGTH, SWING,\n"
        "                     pattern Cut / Paste / Delete)\n"
        "  Cmd+Shift+Z / Y    redo\n"
        "\n"
        "FILL  (right-click > Fill)\n"
        "  1/1 .. 1/16        C-3 hits over the selection (no selection: cursor to pattern end)\n"
        "  Expression...      #(5 16) euclidean  or  '56 , ~ , 32*3' asDirtNotes\n"
        "                     (rhythms and melodies typed as text - see the FILL tab)\n"
        "\n"
        "VALUE BOXES (BPM, LENGTH, SWING, OCTAVE, VELOCITY)\n"
        "  Drag or wheel to change (Shift: coarse), or double-click and type\n" });

    //==========================================================================
    pages.push_back ({ "FILL",
        "FILL   (right-click in the pattern > Fill)\n"
        "  Writes notes down the selected rows of the selected tracks. With no selection it\n"
        "  fills the cursor track from the cursor row to the end of the pattern. Cmd+A selects\n"
        "  the whole cursor track. Every fill is one undo step (Cmd+Z).\n"
        "\n"
        "  1/1 .. 1/16        a C-3 at full velocity every N rows; the rows between are cleared\n"
        "\n"
        "EXPRESSION...   (a prompt: type, RETURN applies, ESC closes)\n"
        "  You type one CYCLE of steps, one step per row. The cycle starts at the top of the\n"
        "  selection and repeats until the selection ends. Rests clear their row. Notes are\n"
        "  written at full velocity (7F). The prompt remembers the last expression. A mistake\n"
        "  is reported in the prompt and the pattern stays unchanged.\n"
        "  The syntax is Smalltalk, as in Coypu (live coding in Pharo): a value, then a message.\n"
        "  https://lucretiomsp.github.io/musicwithpharo/coypuFloss/index.html\n"
        "\n"
        "  #(k n) euclidean     a Euclidean rhythm: k C-3 hits spread as evenly as possible\n"
        "                       over n steps (n = 1-256), as in Tidal / Strudel\n"
        "      #(3 8) euclidean     x..x..x.\n"
        "      #(5 16) euclidean    x..x..x..x..x...\n"
        "\n"
        "  '...' asDirtNotes    a melody, written like Coypu's asDirtNotes. The quotes and\n"
        "                       the word asDirtNotes are optional: 56, ~, 32*3 also works.\n"
        "    Entries are separated by commas. Spaces around them don't matter.\n"
        "    A note is either\n"
        "      a MIDI number  0-127      60 = C-3 in the pattern, 72 = C-4, 48 = C-2\n"
        "      a note name    c4 f#3 bb2 cs5 e   letter, accidental, octave (default 4).\n"
        "                     Coypu counts octaves one up from the pattern: c4 = 60 = C-3.\n"
        "                     Sharps: # or s. Flats: b or f. Doubles: ## x ss / bb ff.\n"
        "    ~ or -           a rest: an empty row\n"
        "    x*n              x repeated n times            32*3   = 32 32 32\n"
        "    x/n              x, then n-1 rests (a long one) 56/16  = 56 and 15 empty rows\n"
        "    several notes    one entry may hold several notes: they are repeated together\n"
        "                     0 3 * 2 = 0 3 0 3\n"
        "\n"
        "  Example:  '56 , 45 , ~ , 32*3 , 56/16 , ~*2' asDirtNotes\n"
        "    = 56 45 ~ 32 32 32 56, then 15 + 2 rests: a 24-row cycle\n"
        "      row  0  G#2       row  3  G#0       row  6  G#2\n"
        "      row  1  A-1       row  4  G#0       rows 7-23 empty\n"
        "      row  2  ---       row  5  G#0       row 24 starts the cycle again\n"
        "\n"
        "  A cycle shorter than the selection wraps around (row modulo cycle length):\n"
        "  '42/2 , 36 , ~ , 51*2' asDirtNotes  = a 6-row cycle  42 ~ 36 ~ 51 51\n"
        "      rows 0-5   F#1 --- C-1 --- D#2 D#2\n"
        "      rows 6-11  F#1 --- C-1 --- D#2 D#2   (again, until the selection ends)\n"
        "  To write the cycle only once, select just as many rows as it has.\n"
        "\n"
        "  The fill writes notes as they are: SCALE lock does not apply to it.\n" });

    //==========================================================================
    pages.push_back ({ "FX",
        "FX COMMANDS   (cell = CMD INDEX VALUE, values 00-7F hex, 6 ticks per row)\n"
        "  C xx vv   control change: CC xx = vv  (if CC xx is mapped to a plugin knob on\n"
        "            this track, it turns that knob instead - see the MIDI LEARN tab)\n"
        "  C14 vv    slice select (default slice CC = 20 = hex 14, per track in the track menu)\n"
        "  N xx vv   MIDI 2.0 per-note controller xx on this row's note\n"
        "  P -- vv   MIDI 2.0 per-note pitch bend   (40 = centre)\n"
        "  B -- vv   channel pitch bend             (40 = centre)\n"
        "  A -- vv   poly pressure (aftertouch) on this row's note\n"
        "  G -- vv   program change\n"
        "  D -- vv   delay the row by vv ticks\n"
        "  X -- vv   cut the note after vv ticks\n"
        "  R -- vv   retrigger the note every vv ticks\n"
        "  C1E vv    roll: repeat the row's note at vv hits per beat through the row\n"
        "            (at 4 rows/beat: 08 = 1/32, 0C = 1/32 triplets, 10 = 1/64, 06/0A = in\n"
        "            between). Roll CC = 30 = hex 1E, per track in the track menu; the roll\n"
        "            CC itself is not sent on\n"
        "\n"
        "CONDITIONAL ROWS   (a row that doesn't pass is skipped whole: note, note-off, FX)\n"
        "  Y -- vv   chance: the row plays with probability vv / 7F\n"
        "            (7F = always, 60 = 75%, 40 = 50%, 20 = 25%, 00 = never)\n"
        "  I xx yy   loop condition: plays on pass xx of every yy passes through the\n"
        "            pattern - I 01 02 = 1st, 3rd, 5th... pass;  I 04 04 = every 4th pass\n"
        "            (fills!);  I 02 04 = 2nd of 4.  Passes count from 1 at Play and\n"
        "            restart when another pattern takes over. Y and I together: both must pass\n"
        "\n"
        "MELODIC FX\n"
        "  J xx yy   arpeggio: tick by tick the note, +xx, +yy semitones, note, +xx, +yy\n"
        "            (J 04 07 = major, J 03 07 = minor, J 0C 00 = octave). On a row without\n"
        "            a note it arpeggiates the sounding note; repeat J on the next rows to\n"
        "            keep going (the last tick's pitch keeps sounding otherwise)\n"
        "  K xx yy   chord: the row's note plus +xx and +yy semitones, all at once (K 04 07 =\n"
        "            major, K 03 07 = minor, K 0C 00 = octave; 00 adds nothing)\n"
        "  H tt yy   chord from the table, tt = type (hex), yy = inversion (00 = root\n"
        "            position, 01 = first, 02 = second...).  Up to 5 notes:\n"
        "            tt  chord notes (on C)    tt  chord notes (on C)\n"
        "            00  maj   C E G         0B  mmaj7 C Eb G B\n"
        "            01  min   C Eb G        0C  m7b5  C Eb Gb Bb\n"
        "            02  dim   C Eb Gb       0D  dim7  C Eb Gb A\n"
        "            03  aug   C E G#        0E  7sus4 C F G Bb\n"
        "            04  sus2  C D G         0F  add9  C E G D\n"
        "            05  sus4  C F G         10  madd9 C Eb G D\n"
        "            06  6     C E G A       11  9     C E G Bb D\n"
        "            07  m6    C Eb G A      12  maj9  C E G B D\n"
        "            08  7     C E G Bb      13  m9    C Eb G Bb D\n"
        "            09  maj7  C E G B       14  6/9   C E G A D\n"
        "            0A  m7    C Eb G Bb     15  power C G C\n"
        "            Chords play on instrument (VST3 / AU / Cmajor) and MIDI OUT tracks, up to\n"
        "            5 notes. Sample tracks stay mono: K and H are ignored there. A new note, ===,\n"
        "            X, or stop ends the whole chord; R and the roll strike it again. Too many\n"
        "            notes for a track: the highest drop. Don't combine with J (it takes over)\n"
        "  S -- vv   slide: the row's note starts at the previous note's pitch and glides to\n"
        "            its own over vv ticks (06 = one row, 18 = 4 rows)\n"
        "  V xx yy   vibrato: speed xx cycles per bar (10 = 4 per beat), depth yy in 1/16\n"
        "            semitone (10 = +/- 1 semitone).  Lasts its row: put V on every row\n"
        "            it should cover (it carries on smoothly)\n"
        "\n"
        "PITCH BEND RANGE\n"
        "  S and V play through channel pitch bend, so they move the whole track (and\n"
        "  override a B bend while they run). They need the track's 'Pitch bend range'\n"
        "  (track menu, default +/-2) to match the instrument's - slides further than the\n"
        "  range start from the range's edge. The sampler follows the setting; for plugins\n"
        "  and MIDI out set the same range in the synth\n" });

    //==========================================================================
    pages.push_back ({ "PATTERNS",
        "PATTERNS  (8 banks A-H x 16 patterns, buttons in the title bar)\n"
        "  BANK A-H           show that bank's patterns\n"
        "  PATT 1-16          select the pattern. Playing: it's queued (blinks) and\n"
        "                     starts when the playing pattern reaches its end;\n"
        "                     click the playing one to cancel. Stop drops a queued change\n"
        "  Colours            green = playing, dark = has notes, grey = empty\n"
        "  LENGTH             each pattern has its own length (rows)\n"
        "  SWING              each pattern has its own swing, MPC style: 50% = straight,\n"
        "                     66% = triplet feel, 70% = max. Rows go in pairs (two 16ths);\n"
        "                     the odd rows (01, 03, 05...) play late, with their FX (undoable)\n"
        "  CLEAR              clear the pattern (undoable)\n"
        "\n"
        "PATTERN CLIPBOARD\n"
        "  Right-click PATT   Copy / Cut / Paste / Delete the whole pattern\n"
        "                     (notes, FX, LENGTH and SWING; paste overwrites the target)\n" });

    //==========================================================================
    juce::String tracks;
    tracks << "TRACK MODES  (8 channels; TRACK button or click a track header)\n"
        "  Sampler            plays the track's sample; LOAD SAMPLE or drag & drop an\n"
        "                     audio file onto the window (goes into the current track)\n"
        "                     LOAD SAMPLE plays the highlighted file before you load it:\n"
        "                     with the track's notes while the song plays, once at its\n"
        "                     own pitch when stopped. Cancel keeps the old sample;\n"
        "                     PREVIEW in the file window turns this off\n"
        "  MIDI out           sends the track to the MIDI OUT port (choose it in the\n"
        "                     AUDIO/MIDI settings); MIDI channel 1-16 per track\n"
        "  Instrument         a VST3 / AU / Cmajor instrument per track - INSTR button:\n"
        "                     load, open editor, remove (header shows VST / CMJ)\n"
        "                     Cmd+I: the plugin list straight away (current track)\n"
        "                     New plugins in ~/Library or /Library/Audio/Plug-Ins are\n"
        "                     found by themselves at launch (in the background); 'Scan\n"
        "                     for plugins...' adds other folders, clears blacklisted ones\n"
        "                     Cmajor patches without a GUI of their own get a tracker-\n"
        "                     style panel: drag / wheel / arrows (shift = fine/coarse),\n"
        "                     double-click to type, alt-click resets to the default\n"
        "                     No Cmajor patches in the list? 'Cmajor patches\n"
        "                     unavailable' in the same menu says why\n"
        "\n"
        "TRACK SETTINGS\n"
        "  FX                 up to " << TrackerEngine::maxEffects << " insert effects after the instrument\n"
        "                     (load / editor / bypass / remove; bypassed in MIDI out mode)\n"
        "                     Cmd+F: load one into the first empty slot (all full: the\n"
        "                     FX menu, to replace one)\n"
        "  Slice keys mode    C-3 = slice 00, C#3 = slice 01 ... (SK in the header)\n"
        "                     always starts at C-3 (octaves below 3 act as octave 3)\n"
        "  Bitcrush           off / 12 / 8 bit (sampler only)\n"
        "  Pitch bend range   +/-1..48 semitones (default 2): what the slide (S) and\n"
        "                     vibrato (V) commands assume; saved with the project\n"
        "\n"
        "MUTE / SOLO  (per pattern)\n"
        "  M / S              in the track header (or the track menu, or the MIXER)\n"
        "  Solo               while any track is soloed only soloed tracks play\n"
        "  Cmd/Alt-click S    solo this track only (again = clear)\n"
        "  Per pattern        each pattern has its own mutes / solos: they switch with\n"
        "                     the pattern, right on its first row, and are copied,\n"
        "                     saved and undone (Cmd+Z) together with its notes\n"
        "\n"
        "MIDI IN  (choose it in AUDIO/MIDI)\n"
        "  Note entry         MIDI keyboard: all inputs (default), one device or none.\n"
        "                     Notes play on the current track as played (no octave\n"
        "                     offset, chords sound) and, in EDIT, are written at the\n"
        "                     cursor with the played velocity (or the VELOCITY box);\n"
        "                     with a SCALE set, wrong keys snap to the nearest scale note\n"
        "  Slice keys tracks  C-3 = slice 00\n"
        "  Controllers        CCs from it turn mapped plugin knobs (see MIDI LEARN)\n"
        "                     The selection is remembered between runs\n";
    pages.push_back ({ "TRACKS", tracks });

    //==========================================================================
    pages.push_back ({ "MIDI LEARN",
        "MIDI LEARN  (map plugin knobs to MIDI CCs - strip at the top of every plugin window)\n"
        "  1. LEARN           click it to start learning\n"
        "  2. Touch a knob    turn any knob / slider in the plugin's own window\n"
        "  3. Pick the CC     move a knob on your MIDI controller (MIDI IN), or type the\n"
        "                     CC number in hex and press Enter\n"
        "                     -> shows e.g. CC 4A (74) -> CUTOFF. Learning stays on: touch\n"
        "                     the next control, or click LEARN again (ESC) to finish\n"
        "  CC MAP             lists the plugin's mappings: remove one, or clear all\n"
        "\n"
        "CONTROLLING IT\n"
        "  Live               your controller moves the knob live (any MIDI channel,\n"
        "                     playing or stopped)\n"
        "  Pattern            C xx vv in that track's pattern automates it: 00-7F = the\n"
        "                     knob's whole range. A mapped CC isn't also sent to the\n"
        "                     instrument as MIDI\n"
        "  See the value      stopped, with the cursor on that C xx vv: the STATUS box shows\n"
        "                     what it sets, e.g. WAVEFORM = 2\n"
        "\n"
        "KNOBS WITH ONLY A FEW VALUES  (waveform, mode, on/off...)\n"
        "  00-7F is split into equal zones, one per value, lowest value first:\n"
        "  2 values           00-3F   40-7F\n"
        "  3 values           00-2A   2B-55   56-7F         e.g. -1, 0, 1\n"
        "  4 values           00-1F   20-3F   40-5F   60-7F\n"
        "  Example            WAVEFORM (0-3) on CC 50: C 50 00 = 0, C 50 20 = 1,\n"
        "                     C 50 40 = 2, C 50 60 = 3\n"
        "  The plugin decides how many values a knob has. In a Cmajor patch it comes from\n"
        "  min, max and step: min 0, max 3, step 1 = 4 values. With no step, a tiny one\n"
        "  (0.001) or a plugin that doesn't report it, 00-7F is a smooth sweep\n"
        "\n"
        "RULES\n"
        "  One CC can turn several knobs, a knob has one CC. Mappings belong to their\n"
        "  plugin and track, are saved with the project and go when the plugin is removed.\n"
        "  Not allowed: the track's roll CC, its slice CC (sampler), CC 78-7F.\n"
        "  Off in MIDI out mode\n" });

    //==========================================================================
    pages.push_back ({ "SLICE",
        "SLICE SCREEN  (SLICE button)\n"
        "  Click & hold       audition from that point\n"
        "  Drag a line        move a slice point\n"
        "  Double-click       add a slice;  on a line: delete it\n"
        "  S / E markers      drag: start / end point - only that part plays (slices are\n"
        "                     clipped to it, AUTO SLICE works inside it);  double-click: reset\n"
        "  White line         playhead: follows every note the sampler is playing - from\n"
        "                     the pattern, the keyboard or a click (one line per voice)\n"
        "  Right-click        menu: undo / redo, auto slice, clear, detect, repitch, reset tune\n"
        "  Drop audio files   on the waveform: added to the END of the sample, each file a new\n"
        "                     slice. Up to 30 seconds in all, always stereo, never resampled (a\n"
        "                     file with another sample rate changes pitch). Anywhere else on\n"
        "                     the window a drop replaces the sample\n"
        "\n"
        "UNDO\n"
        "  Cmd+Z / UNDO       undo the last change on this track's slice screen: slices, S / E,\n"
        "                     AUTO SLICE, CLEAR, TUNE, FINE, GAIN, CRUSH, BPM, DETECT, REPITCH, SK,\n"
        "                     files dropped on the waveform\n"
        "  Cmd+Shift+Z / REDO redo (also Cmd+Y).  10 levels per track; a drag is one step.\n"
        "                     Loading a new sample starts its history afresh\n"
        "  Saved              every setting here is saved in the project (.ltproj)\n"
        "\n"
        "TUNE & TEMPO\n"
        "  TUNE / FINE        transpose the sampler: semitones (+/-24) and cents (+/-99);\n"
        "                     applies to every note and the click preview, saved per track\n"
        "  BPM                the sample's tempo (between S and E): type it, or DETECT\n"
        "  DETECT             guesses it (Tracktion / SoundTouch tempo detection, snapped to a\n"
        "                     whole number of beats for loops)\n"
        "  REPITCH            sets TUNE so the sample plays at the song tempo - faster = higher,\n"
        "                     like a turntable; folded by octaves (85 BPM in a 170 song: as is)\n"
        "\n"
        "VIEW\n"
        "  Wheel              zoom around the pointer;  sideways: scroll\n"
        "  + / -  /  0        zoom in / out / show all\n"
        "\n"
        "KEYS\n"
        "  Note keys          audition the track (A W S E ...; Z / X octave, C / V velocity);\n"
        "                     slice keys tracks play the slices (C-3 = 00). Nothing is written\n"
        "  SPACE              play / stop\n"
        "  ESC                back to the pattern\n"
        "\n"
        "PLAYING SLICES FROM THE PATTERN\n"
        "  Slice keys mode    (track menu) C-3 = slice 00, C#3 = slice 01 ...\n"
        "  C14 vv             or select the slice with the slice CC (see the FX tab)\n" });

    //==========================================================================
    pages.push_back ({ "MIXER",
        "MIXER  (MIXER button, Cmd+M or F3)\n"
        "  Track strips       name (click: select, right-click: track menu), pan mini fader,\n"
        "                     FX + its 4 insert slots, fader, post-fader meter (L / R), M / S\n"
        "  MASTER             4 master insert FX slots (before the master fader), fader, meter\n"
        "  FX                 all slots;  click an effect's name: open its editor\n"
        "  FX slot            click an effect: open its editor;  click an empty slot: load\n"
        "                     right-click: replace / editor / bypass / remove\n"
        "\n"
        "MOUSE\n"
        "  Fader / PAN        drag (Shift: fine), click: jump there, wheel\n"
        "                     double-click: 0 dB / centre\n"
        "\n"
        "KEYS\n"
        "  Left / Right, TAB  select track\n"
        "  Up / Down          gain +-1 dB (Shift: 0.1)\n"
        "  M / S              mute / solo the selected track (Cmd/Alt-click S: solo only)\n"
        "  SPACE              play / stop\n"
        "  ESC / Cmd+M / F3   back to the pattern\n"
        "\n"
        "  Levels, pan and master FX are saved with the project; M / S are the\n"
        "  current pattern's (each pattern keeps its own, see TRACKS)\n" });

    //==========================================================================
    pages.push_back ({ "LIVE REC",
        "LIVE RECORDING  (LIVE REC button, Cmd+L)\n"
        "  LIVE REC replaces EDIT (arming it switches EDIT off, EDIT switches it off).\n"
        "  PLAY, then typed notes, MIDI IN notes (key-up = note off ===) and MIDI IN\n"
        "  CCs (as C xx vv) are written on the PLAYING row of the current track.\n"
        "  Status bar shows RECORDING. With EDIT, notes go to the cursor row instead.\n"
        "\n"
        "  Cmd+L              LIVE REC on / off\n"
        "  Right-click LIVE REC  overdub (OVR: keep the row's FX) / replace (REPL)\n"
        "  Cmd+Shift+E        the same toggle from the keyboard\n"
        "  Cmd+Z              undo a take\n" });

    //==========================================================================
    pages.push_back ({ "REC OUT",
        "RECORDING TO WAV  (REC OUT button)\n"
        "  1. Click REC OUT and choose Arm\n"
        "  2. PLAY starts a new take; the button turns red and shows the time\n"
        "  3. STOP ends it after a 5 s tail, so reverbs and delays ring out\n"
        "  It stays armed: every PLAY is a new take. Disarm in the menu (this also ends a\n"
        "  running take at once).\n"
        "\n"
        "STEREO MIX OR MULTITRACK  (REC OUT > Record)\n"
        "  Stereo mix         one WAV of what you hear: master FX + fader, live tweaks,\n"
        "                     MIDI IN playing\n"
        "  Multitrack         a folder with Master.wav plus Track1.wav ... Track8.wav, all in\n"
        "                     sync and the same length, ready to drop into a DAW. The button\n"
        "                     then says REC MULTI\n"
        "  The track files are post fader: with volume, pan, mutes and insert FX, but\n"
        "  without the master FX + fader. Tracks silent for the whole take leave no file.\n"
        "  The metronome is only in the master.\n"
        "\n"
        "FILE NAME AND FORMAT  (REC OUT menu, locked while a take runs)\n"
        "  Save as...         folder and name (multitrack: the name of the take's folder)\n"
        "  Bit depth          16 or 24 bit\n"
        "  Sample rate        11025, 22050, 44100 or 48000 Hz\n"
        "  Channels           stereo or mono\n"
        "  Default: 24-bit 44100 Hz stereo, in ~/Music/LondonTracker. Later takes get a\n"
        "  number appended, so nothing is overwritten by accident.\n"
        "  Reveal last take, Open takes folder and Change takes folder... are there too.\n"
        "\n"
        "GOOD TO KNOW\n"
        "  Disk space         ~16 MB/min per file at the default format: a multitrack take\n"
        "                     with all 8 tracks is ~143 MB/min\n"
        "  MIDI OUT tracks    sound on external gear, so they aren't recorded\n" });

    //==========================================================================
    pages.push_back ({ "EXPORT",
        "EXPORT MIDI  (File menu)\n"
        "  Writes a Standard MIDI File: one track per channel (MIDI channels 1-8) plus a\n"
        "  tempo track.\n"
        "\n"
        "PATTERNS AND REPETITIONS\n"
        "  Patterns           names A01 B03, ranges A01-A04, per-pattern repeats A02x2;\n"
        "                     played one after the other\n"
        "  Repetitions        how many times the whole list repeats (1-99)\n"
        "  Then you choose where to save the .mid file.\n"
        "\n"
        "WHAT IS EXPORTED\n"
        "  Notes, note-offs and the D X R J Y I C B G A effects. Slide (S), vibrato (V) and\n"
        "  the MIDI 2.0 per-note messages (N, P) are not.\n" });

    //==========================================================================
    pages.push_back ({ "PROJECT",
        "PROJECT  (File menu)\n"
        "  Cmd+N              new project\n"
        "  Cmd+O              open a project (.ltproj) - or drop one on the window\n"
        "  Cmd+S              save\n"
        "  Shift+Cmd+S        save as\n"
        "  Export MIDI...     see the EXPORT tab\n"
        "\n"
        "WHAT'S IN THE FILE\n"
        "  One file holds everything: all 128 patterns, BPM, track settings, the samples\n"
        "  themselves (FLAC) with their slices, instruments and FX with their settings,\n"
        "  MIDI learn mappings and the mixer. Quitting or opening another project asks to\n"
        "  save unsaved changes.\n"
        "\n"
        "RECORDING\n"
        "  Recording to WAV   see the REC OUT tab\n"
        "\n"
        "SETTINGS  (AUDIO/MIDI button)\n"
        "  Audio device       output device, sample rate, buffer size\n"
        "  MIDI OUT           the port used by MIDI out tracks\n"
        "  MIDI IN            keyboard / controller input (see the TRACKS tab)\n" });

    //==========================================================================
    pages.push_back ({ "CREDITS",
        "MADE WITH PHARO\n"
        "  Soft Computing Tracker shares its ideas and its sounds with two Pharo projects\n"
        "  for making music with code: Coypu and Phausto. Both are free, libre and open source,\n"
        "  and come in the Pharo Music Image: get the Pharo Launcher here and pick it from the\n"
        "  list of images.\n"
        "  https://pharo.org/download\n"
        "\n"
        "COYPU\n"
        "  Live coding music in Pharo. The live coding expressions of the tracker\n"
        "  (right-click > Fill > Expression..., see the FILL tab) were prototyped with Coypu.\n"
        "  https://lucretiomsp.github.io/musicwithpharo/coypuFloss/index.html\n"
        "\n"
        "PHAUSTO\n"
        "  Sound synthesis and DSP programming in Pharo. The Soft Computing instruments and\n"
        "  effects (QuattroSynth, Degrader, DJFilter, Dynamiks) were made with Phausto, which\n"
        "  exports them to Cmajor thanks to its embedded Faust compiler.\n"
        "  https://lucretiomsp.github.io/musicwithpharo/phaustoFloss/index.html\n"
        "\n"
        "CMAJOR\n"
        "  The language and runtime that play the bundled instruments and effects.\n"
        "  https://cmajor.dev/\n"
        "\n"
        "FAUST\n"
        "  The functional language for sound synthesis and audio processing, by GRAME.\n"
        "  https://faust.grame.fr/\n" });

    //==========================================================================
    pages.push_back ({ "LICENSE",
        "SOFT COMPUTING TRACKER\n"
        "  Copyright (C) 2026 Domenico Cipriani / Soft Computing\n"
        "\n"
        "  This program is free software: you can redistribute it and/or modify it\n"
        "  under the terms of the GNU General Public License as published by the Free\n"
        "  Software Foundation, either version 3 of the License, or (at your option)\n"
        "  any later version.\n"
        "\n"
        "  It comes with ABSOLUTELY NO WARRANTY; without even the implied warranty of\n"
        "  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.\n"
        "\n"
        "SOURCE CODE\n"
        "  https://github.com/lucretiomsp/LondonTrackerz\n"
        "\n"
        "LICENSE TEXTS\n"
        "  Inside the app: Resources/Licenses  (LICENSE = GNU GPL v3,\n"
        "  LICENSING.md, THIRD_PARTY_NOTICES.md, licenses/)\n"
        "  Online: https://www.gnu.org/licenses/gpl-3.0.html\n"
        "\n"
        "BUILT WITH\n"
        "  Tracktion Engine   (C) Tracktion Software Corp. - GPLv3 (modified)\n"
        "  JUCE 9             (C) Raw Material Software Ltd - AGPLv3\n"
        "  Cmajor             (C) Cmajor Software Ltd - GPLv3 + Cmajor EULA\n"
        "                     runtime libCmajPerformer, patches Pro54, TX81Z, StereoDelay\n"
        "  VST3 SDK           (C) Steinberg Media Technologies GmbH - MIT\n"
        "  FLAC, Ogg Vorbis, zlib, libpng and others - see THIRD_PARTY_NOTICES.md\n"
        "\n"
        "  Cmajor is a trademark of Cmajor Software Ltd. VST is a registered\n"
        "  trademark of Steinberg Media Technologies GmbH. The Soft Computing name\n"
        "  and logo are not licensed under the GPL (GPLv3 section 7e).\n" });

    return pages;
}

//==============================================================================
/** One help page drawn line by line, pattern-screen style (headings in the accent colour).
    A web address in the text (at most one per line) is a link: click it to open the browser. */
class HelpText  : public juce::Component
{
public:
    static constexpr int defaultWidth = 760;

    HelpText()      { setSize (defaultWidth, margin * 2); }

    /** withLogo: the Soft Computing logo as a banner above the text (the START page). */
    void setText (const juce::String& text, bool withLogo = false)
    {
        lines.clear();
        lines.addLines (text);
        top = margin + (withLogo ? logoBannerHeight : 0);
        setSize (getWidth(), top + margin + lines.size() * lineHeight);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Palette::patternBg);

        const auto font = trackerFont (13.0f, false);
        const auto headingFont = trackerFont (13.0f, true);
        const auto clip = g.getClipBounds();

        if (top > margin)
            drawSoftComputingLogo (g, { margin, margin, getWidth() - margin * 2, logoBannerHeight - margin });

        for (int i = 0; i < lines.size(); ++i)
        {
            const juce::Rectangle<int> r (margin, top + i * lineHeight, getWidth() - margin * 2, lineHeight);

            if (! r.intersects (clip))
                continue;

            const auto& line = lines[i];
            // Section titles: unindented, first word all caps
            const auto firstWord = line.upToFirstOccurrenceOf (" ", false, false);
            const bool heading = firstWord.length() > 1 && ! line.startsWithChar (' ')
                                  && firstWord == firstWord.toUpperCase()
                                  && firstWord.containsAnyOf ("ABCDEFGHIJKLMNOPQRSTUVWXYZ");

            g.setFont (heading ? headingFont : font);
            g.setColour (heading ? Palette::accent : Palette::valueText);
            g.drawText (line, r, juce::Justification::centredLeft, false);

            if (const auto link = getLink (i); link.url.isNotEmpty())
            {
                // Over the plain text: the same glyphs in the link colour, underlined
                g.setColour (Palette::patternBg);
                g.fillRect (link.area);
                g.setColour (Palette::velocityText);
                g.drawText (link.url, link.area, juce::Justification::centredLeft, false);
                g.fillRect (link.area.withTop (link.area.getBottom() - 2).withHeight (1));
            }
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        setMouseCursor (getLinkAt (e.getPosition()).isNotEmpty() ? juce::MouseCursor::PointingHandCursor
                                                                 : juce::MouseCursor::NormalCursor);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (const auto url = getLinkAt (e.getPosition()); url.isNotEmpty() && e.mouseWasClicked())
            juce::URL (url).launchInDefaultBrowser();
    }

    static constexpr int lineHeight = 17;

private:
    struct Link
    {
        juce::String url;             // empty = no link on the line
        juce::Rectangle<int> area;
    };

    Link getLink (int lineIndex) const
    {
        const auto& line = lines[lineIndex];
        const int start = line.indexOf ("https://");

        if (start < 0)
            return {};

        const auto url = line.substring (start).upToFirstOccurrenceOf (" ", false, false);
        const auto font = trackerFont (13.0f, false);
        const int x = margin + juce::GlyphArrangement::getStringWidthInt (font, juce::String::repeatedString ("0", start));   // monospaced

        return { url, { x, top + lineIndex * lineHeight,
                        juce::GlyphArrangement::getStringWidthInt (font, url) + 1, lineHeight } };
    }

    juce::String getLinkAt (juce::Point<int> pos) const
    {
        if (pos.y < top)
            return {};

        const auto link = getLink ((pos.y - top) / lineHeight);
        return link.area.contains (pos) ? link.url : juce::String();
    }

    static constexpr int margin = 10;
    static constexpr int logoBannerHeight = 200;
    juce::StringArray lines;
    int top = margin;
};

//==============================================================================
/** The tab strip (START first) above a scrolling page. */
class HelpContent  : public juce::Component
{
public:
    static constexpr int tabRowHeight = 32;

    HelpContent()
        : pages (getHelpPages()), scrollPositions (pages.size(), 0)
    {
        for (int i = 0; i < static_cast<int> (pages.size()); ++i)
        {
            auto* b = tabs.add (new juce::TextButton (pages[static_cast<size_t> (i)].tab));
            b->setRadioGroupId (1);
            b->setWantsKeyboardFocus (false);   // keys stay with the window
            b->onClick = [this, i] { showPage (i); };
            addAndMakeVisible (b);
        }

        viewport.setViewedComponent (&text, false);
        viewport.setScrollBarsShown (true, false);
        viewport.setWantsKeyboardFocus (false);
        addAndMakeVisible (viewport);

        showPage (0);
        setSize (HelpText::defaultWidth + viewport.getScrollBarThickness(), 680);
    }

    int getNumPages() const noexcept            { return static_cast<int> (pages.size()); }
    int getCurrentPage() const noexcept         { return current; }
    const juce::String& getPageName (int i) const   { return pages[static_cast<size_t> (i)].tab; }

    /** Tab strip + the whole current page (for the headless snapshot). */
    int getFullHeight() const                   { return getTabBarHeight() + text.getHeight(); }

    /** The tabs wrap onto more rows when they don't fit the width. */
    int getTabBarHeight() const                 { return tabRowHeight * juce::jmax (1, layoutTabs (getWidth(), false)); }

    void showPage (int index)
    {
        index = juce::jlimit (0, getNumPages() - 1, index);

        if (current >= 0)
            scrollPositions[static_cast<size_t> (current)] = viewport.getViewPositionY();

        current = index;
        text.setText (pages[static_cast<size_t> (index)].text, index == 0);

        for (int i = 0; i < tabs.size(); ++i)
            tabs[i]->setToggleState (i == index, juce::dontSendNotification);

        viewport.setViewPosition (0, scrollPositions[static_cast<size_t> (index)]);
    }

    /** Tab switching and scrolling; returns false for keys it doesn't use. */
    bool handleKey (const juce::KeyPress& key)
    {
        const int code = key.getKeyCode();
        const int page = viewport.getMaximumVisibleHeight() - HelpText::lineHeight * 2;

        if (code == juce::KeyPress::leftKey)      { showPage ((current + getNumPages() - 1) % getNumPages()); return true; }
        if (code == juce::KeyPress::rightKey)     { showPage ((current + 1) % getNumPages()); return true; }
        if (code >= '1' && code <= '9' && ! key.getModifiers().isAnyModifierKeyDown())
        {
            if (code - '1' < getNumPages())
                showPage (code - '1');
            return true;
        }

        if (code == juce::KeyPress::upKey)        { scrollBy (-HelpText::lineHeight * 3); return true; }
        if (code == juce::KeyPress::downKey)      { scrollBy (HelpText::lineHeight * 3); return true; }
        if (code == juce::KeyPress::pageUpKey)    { scrollBy (-page); return true; }
        if (code == juce::KeyPress::pageDownKey)  { scrollBy (page); return true; }
        if (code == juce::KeyPress::homeKey)      { viewport.setViewPosition (0, 0); return true; }
        if (code == juce::KeyPress::endKey)       { viewport.setViewPosition (0, text.getHeight()); return true; }

        return false;
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Palette::patternBg);
        drawPanel (g, getLocalBounds().removeFromTop (getTabBarHeight()));
    }

    void resized() override
    {
        auto r = getLocalBounds();
        layoutTabs (getWidth(), true);
        viewport.setBounds (r.withTrimmedTop (getTabBarHeight()));
        text.setSize (juce::jmax (HelpText::defaultWidth, viewport.getMaximumVisibleWidth()), text.getHeight());
    }

private:
    void scrollBy (int dy)      { viewport.setViewPosition (0, viewport.getViewPositionY() + dy); }

    /** Lays the tabs out left to right, starting a new row when one doesn't fit;
        returns the number of rows (positions the buttons only if apply). */
    int layoutTabs (int width, bool apply) const
    {
        const auto font = trackerFont (13.0f);
        const int left = 5, right = juce::jmax (left + 1, width - 5), gap = 3;
        int x = left, row = 0;

        for (auto* b : tabs)
        {
            const int w = juce::GlyphArrangement::getStringWidthInt (font, b->getButtonText()) + 18;

            if (x > left && x + w > right)
            {
                ++row;
                x = left;
            }

            if (apply)
                b->setBounds (x, row * tabRowHeight + 4, w, tabRowHeight - 8);

            x += w + gap;
        }

        return row + 1;
    }

    std::vector<HelpPage> pages;
    std::vector<int> scrollPositions;
    int current = -1;

    juce::OwnedArray<juce::TextButton> tabs;
    HelpText text;
    juce::Viewport viewport;
};

//==============================================================================
/** Non-modal, reusable help window (closing just hides it; the open tab is kept). */
class HelpWindow  : public juce::DocumentWindow
{
public:
    HelpWindow()
        : juce::DocumentWindow ("Soft Computing Tracker Help", Palette::panel, juce::DocumentWindow::closeButton)
    {
        setContentNonOwned (&content, true);
        setUsingNativeTitleBar (true);
        setResizable (true, false);
        setResizeLimits (480, 300, 4000, 4000);
        setWantsKeyboardFocus (true);   // so ESC / tab keys reach keyPressed
    }

    HelpContent& getContent() noexcept      { return content; }

    void closeButtonPressed() override      { setVisible (false); }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::escapeKey)
        {
            closeButtonPressed();
            return true;
        }

        return content.handleKey (key) || juce::DocumentWindow::keyPressed (key);
    }

private:
    HelpContent content;
};

} // namespace lt
