#pragma once

#include "TrackerEngine.h"
#include "TrackerLookAndFeel.h"

namespace lt
{

//==============================================================================
/** The full help text: keys, FX commands, channel modes, slice editor.
    (Not called getHelpText: inside a Component that name resolves to juce::Component::getHelpText(),
    the empty accessibility help string.) */
inline juce::String getHelpPageText()
{
    juce::String t;

    t << "LONDONTRACKER  -  HELP\n"
         "=====================\n"
         "\n"
         "TRANSPORT\n"
         "  SPACE              play / stop from the top\n"
         "  RETURN             play / stop from the cursor row\n"
         "  ESC                toggle EDIT (record) mode - red centre bar when on\n"
         "\n"
         "NAVIGATION\n"
         "  Arrows             move cursor (rows / columns)\n"
         "  PgUp / PgDn        move 16 rows\n"
         "  Home / End         first / last row\n"
         "  TAB / Shift+TAB    next / previous track\n"
         "  Mouse wheel        move rows;  sideways or Shift+wheel: scroll tracks\n"
         "  Click              move cursor;  click a track header: track menu\n"
         "  Right-click        context menu for the step / selection\n"
         "\n"
         "NOTE COLUMN (in EDIT mode)\n"
         "  A W S E D F T G Y H U J K O L P ; '\n"
         "                     piano keys  C C# D D# E F F# G G# A A# B C C# D D# E F\n"
         "                     (octave 3: A = C-3 = MIDI 60)\n"
         "  1  `  \\            note off (===)\n"
         "  Z / X  (F1 / F2)   octave down / up\n"
         "  C / V              default velocity down / up by 20\n"
         "\n"
         "VELOCITY / FX INDEX / FX VALUE COLUMNS\n"
         "  0-9 A-F            hex digits (00-7F)\n"
         "\n"
         "FX COMMAND COLUMN\n"
         "  C N P B A G D X R  enter a command (see FX COMMANDS below)\n"
         "  Y I J S V\n"
         "  .                  clear\n"
         "\n"
         "EDITING\n"
         "  DEL / BKSP         clear at cursor (or the whole selection)\n"
         "  Shift+BKSP         delete row (pull the rows below up)\n"
         "  Cmd+I / Insert     insert row\n"
         "  Cmd+Up / Cmd+Dn    transpose +1 / -1 semitone   (Shift: +12 / -12)\n"
         "\n"
         "SELECTION & CLIPBOARD\n"
         "  Shift+arrows       extend selection (Shift+PgUp/PgDn: 16 rows)\n"
         "  Shift+click / drag select a block of steps\n"
         "  Cmd+A              select all\n"
         "  Cmd+C / X / V      copy / cut / paste\n"
         "  Cmd+Z              undo (10 levels; any pattern edit, CLEAR, LENGTH,\n"
         "                     pattern Cut / Paste / Delete)\n"
         "  Cmd+Shift+Z / Y    redo\n"
         "  Right-click > Fill 1/4, 1/8, 1/16 or Expression...: C-3 hits over the\n"
         "                     selection (no selection: cursor to pattern end)\n"
         "                     Expressions:  #(5 16) euclidean   5 hits over 16 steps\n"
         "                     (the cycle repeats over the rows; RETURN applies, ESC closes)\n"
         "\n"
         "FX COMMANDS   (cell = CMD INDEX VALUE, values 00-7F hex, 6 ticks per row)\n"
         "  C xx vv   control change: CC xx = vv  (if CC xx is mapped to a plugin knob on\n"
         "            this track, it turns that knob instead - see MIDI LEARN below)\n"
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
         "            between). Roll CC = 30 = hex 1E, per track in the track menu; not sent on\n"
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
         "  S -- vv   slide: the row's note starts at the previous note's pitch and glides to\n"
         "            its own over vv ticks (06 = one row, 18 = 4 rows)\n"
         "  V xx yy   vibrato: speed xx cycles per bar (10 = 4 per beat), depth yy in 1/16\n"
         "            semitone (10 = +/- 1 semitone).  Lasts its row: put V on every row\n"
         "            it should cover (it carries on smoothly)\n"
         "  S and V play through channel pitch bend, so they move the whole track (and\n"
         "  override a B bend while they run). They need the track's 'Pitch bend range'\n"
         "  (track menu, default +/-2) to match the instrument's - slides further than the\n"
         "  range start from the range's edge. The sampler follows the setting; for plugins\n"
         "  and MIDI out set the same range in the synth\n"
         "\n"
         "PATTERNS  (8 banks A-H x 16 patterns, buttons in the title bar)\n"
         "  BANK A-H           show that bank's patterns\n"
         "  PATT 1-16          select the pattern. Playing: it's queued (blinks) and\n"
         "                     starts when the playing pattern reaches its end;\n"
         "                     click the playing one to cancel. Stop drops a queued change\n"
         "                     Green = playing, dark = has notes, grey = empty;\n"
         "                     each pattern has its own LENGTH\n"
         "  Right-click PATT   Copy / Cut / Paste / Delete the whole pattern\n"
         "                     (notes, FX and LENGTH; paste overwrites the target)\n"
         "\n"
         "TRACKS  (8 channels; TRACK button or click a track header)\n"
         "  Sampler            plays the track's sample; LOAD SAMPLE or drag & drop an\n"
         "                     audio file onto the window (goes into the current track)\n"
         "  MIDI out           sends the track to the MIDI OUT port (choose it in the\n"
         "                     AUDIO/MIDI settings); MIDI channel 1-16 per track\n"
         "  Instrument         a VST3 / AU / Cmajor instrument per track - INSTR button:\n"
         "                     load, open editor, remove;  'Scan for plugins...' finds new\n"
         "                     ones (header shows VST / CMJ)\n"
         "  FX                 up to " << TrackerEngine::maxEffects << " insert effects after the instrument\n"
         "                     (load / editor / bypass / remove; bypassed in MIDI out mode)\n"
         "  Slice keys mode    C-3 = slice 00, C#3 = slice 01 ... (SK in the header)\n"
         "                     always starts at C-3 (octaves below 3 act as octave 3)\n"
         "  Bitcrush           off / 12 / 8 bit (sampler only)\n"
         "  Pitch bend range   +/-1..48 semitones (default 2): what the slide (S) and\n"
         "                     vibrato (V) commands assume; saved with the project\n"
         "  Mute / solo        M / S in the track header (or the track menu); clicking\n"
         "                     a track's scope also mutes it.  While any track is soloed\n"
         "                     only soloed tracks play;  Cmd/Alt-click S = solo this\n"
         "                     track only (again = clear)\n"
         "\n"
         "MIDI LEARN  (map plugin knobs to MIDI CCs - strip at the top of every plugin window)\n"
         "  1. LEARN           click it to start learning\n"
         "  2. Touch a knob    turn any knob / slider in the plugin's own window\n"
         "  3. Pick the CC     move a knob on your MIDI controller (MIDI IN), or type the\n"
         "                     CC number in hex and press Enter\n"
         "                     -> shows e.g. CC 4A (74) -> CUTOFF. Learning stays on: touch\n"
         "                     the next control, or click LEARN again (ESC) to finish\n"
         "  CC MAP             lists the plugin's mappings: remove one, or clear all\n"
         "  Controlling it     your controller moves the knob live (any MIDI channel,\n"
         "                     playing or stopped), and C xx vv in that track's pattern\n"
         "                     automates it: 00-7F = the knob's whole range. A mapped CC\n"
         "                     isn't also sent to the instrument as MIDI\n"
         "  Rules              one CC can turn several knobs, a knob has one CC; mappings\n"
         "                     belong to their plugin and track, are saved with the project\n"
         "                     and go when the plugin is removed. Not allowed: the track's\n"
         "                     roll CC, its slice CC (sampler), CC 78-7F. Off in MIDI out mode\n"
         "\n"
         "SLICE SCREEN  (SLICE button)\n"
         "  Click & hold       audition from that point\n"
         "  Drag a line        move a slice point\n"
         "  Double-click       add a slice;  on a line: delete it\n"
         "  S / E markers      drag: start / end point - only that part plays (slices are\n"
         "                     clipped to it, AUTO SLICE works inside it);  double-click: reset\n"
         "  Wheel              zoom around the pointer;  sideways: scroll\n"
         "  + / -  /  0        zoom in / out / show all\n"
         "  Note keys          audition the track (A W S E ...; Z / X octave, C / V velocity);\n"
         "                     slice keys tracks play the slices (C-3 = 00). Nothing is written\n"
         "  SPACE              play / stop\n"
         "  ESC                back to the pattern\n"
         "\n"
         "MIXER  (MIXER button or F3)\n"
         "  Track strips       name (click: select, right-click: track menu), PAN, FX + its 4\n"
         "                     insert slots, fader, post-fader meter (L / R), M / S\n"
         "  MASTER             4 master insert FX slots (before the master fader), fader, meter\n"
         "  FX / slot          FX: all slots;  click a slot: load / editor / bypass / remove\n"
         "  Fader / PAN        drag (Shift: fine), wheel;  double-click: 0 dB / centre\n"
         "  Left / Right, TAB  select track          Up / Down  gain +-1 dB (Shift: 0.1)\n"
         "  M / S              mute / solo the selected track (Cmd/Alt-click S: solo only)\n"
         "  SPACE              play / stop           ESC / F3   back to the pattern\n"
         "                     Levels, pan and master FX are saved with the project\n"
         "\n"
         "VALUE BOXES (BPM, LENGTH, OCTAVE, EDITSTEP, VELOCITY)\n"
         "  Drag or wheel to change (Shift: coarse), or double-click and type\n"
         "\n"
         "PROJECT  (File menu)\n"
         "  Cmd+N              new project\n"
         "  Cmd+O              open a project (.ltproj) - or drop one on the window\n"
         "  Cmd+S              save                  Shift+Cmd+S  save as\n"
         "                     One file holds everything: all 128 patterns, BPM, track\n"
         "                     settings, the samples themselves (FLAC) with their slices,\n"
         "                     instruments and FX with their settings. Quitting or opening\n"
         "                     another project asks to save unsaved changes.\n"
         "\n"
         "OTHER\n"
         "  AUDIO/MIDI         audio device, MIDI OUT port and MIDI IN\n"
         "  MIDI IN            (in AUDIO/MIDI) MIDI keyboard for note entry: all inputs\n"
         "                     (default), one device or none. Notes play on the current\n"
         "                     track as played (no octave offset, chords sound) and, in\n"
         "                     EDIT, are written\n"
         "                     at the cursor with the played velocity (or VELOCITY box).\n"
         "                     Slice keys tracks: C-3 = slice 00. Remembered between runs.\n"
         "                     Controllers (CCs) from it turn mapped plugin knobs (MIDI LEARN)\n"
         "  HELP / Cmd+/       this help (ESC closes it)\n";

    return t;
}

//==============================================================================
/** The help text drawn line by line, pattern-screen style (headings in the accent colour). */
class HelpText  : public juce::Component
{
public:
    HelpText()
    {
        lines.addLines (getHelpPageText());
        setSize (760, margin * 2 + lines.size() * lineHeight);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Palette::patternBg);

        const auto font = trackerFont (13.0f, false);
        const auto headingFont = trackerFont (13.0f, true);
        const auto clip = g.getClipBounds();

        for (int i = 0; i < lines.size(); ++i)
        {
            const juce::Rectangle<int> r (margin, margin + i * lineHeight, getWidth() - margin * 2, lineHeight);

            if (! r.intersects (clip))
                continue;

            const auto& line = lines[i];
            // Section titles: unindented, first word all caps
            const auto firstWord = line.upToFirstOccurrenceOf (" ", false, false);
            const bool heading = firstWord.isNotEmpty() && ! line.startsWithChar (' ')
                                  && firstWord == firstWord.toUpperCase();

            g.setFont (heading ? headingFont : font);
            g.setColour (heading ? Palette::accent : Palette::valueText);
            g.drawText (line, r, juce::Justification::centredLeft, false);
        }
    }

private:
    static constexpr int margin = 10, lineHeight = 17;
    juce::StringArray lines;
};

//==============================================================================
/** Non-modal, reusable help window (closing just hides it). */
class HelpWindow  : public juce::DocumentWindow
{
public:
    HelpWindow()
        : juce::DocumentWindow ("LondonTracker Help", Palette::panel, juce::DocumentWindow::closeButton)
    {
        viewport.setViewedComponent (&text, false);
        viewport.setScrollBarsShown (true, false);
        viewport.setWantsKeyboardFocus (false);
        viewport.setSize (text.getWidth() + viewport.getScrollBarThickness(), 680);

        setContentNonOwned (&viewport, true);
        setUsingNativeTitleBar (true);
        setResizable (true, false);
        setResizeLimits (400, 300, 4000, 4000);
        setWantsKeyboardFocus (true);   // so ESC reaches keyPressed
    }

    /** For the headless snapshot: the whole text, not just the visible part. */
    juce::Component& getTextComponent() noexcept    { return text; }

    void resized() override
    {
        juce::DocumentWindow::resized();
        text.setSize (juce::jmax (760, viewport.getMaximumVisibleWidth()), text.getHeight());
    }

    void closeButtonPressed() override   { setVisible (false); }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::escapeKey)
        {
            closeButtonPressed();
            return true;
        }

        return juce::DocumentWindow::keyPressed (key);
    }

private:
    HelpText text;
    juce::Viewport viewport;
};

} // namespace lt
