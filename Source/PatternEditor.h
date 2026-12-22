#pragma once

#include "TrackerEngine.h"
#include "TrackerLookAndFeel.h"
#include "FillPrompt.h"
#include "Scales.h"
#include "RandomStyles.h"
#include <deque>

namespace lt
{

//==============================================================================
/**
    The pattern view. ProTracker-style: the active row is locked to the vertical
    centre of the view and the pattern scrolls underneath it. Tracks scroll sideways
    to keep the cursor's track in view.

    A track cell reads   C-3 7F C4A 7F D-- 03
                         |   |  |      `- FX2: command, index, value
                         |   |  `- FX1: command, index, value
                         |   `- velocity (00-7F)
                         `- note
*/
class PatternEditor  : public juce::Component,
                       public juce::TooltipClient,
                       private juce::Timer,
                       private juce::ChangeListener
{
public:
    PatternEditor (TrackerEngine&);
    ~PatternEditor() override;

    //==============================================================================
    int getOctave() const noexcept                  { return octave; }
    void setOctave (int o);

    int getEditStep() const noexcept                { return editStep; }
    void setEditStep (int s)                        { editStep = juce::jlimit (0, 16, s); }

    uint8_t getDefaultVelocity() const noexcept     { return defaultVelocity; }
    void setDefaultVelocity (int v)                 { defaultVelocity = static_cast<uint8_t> (juce::jlimit (0, 127, v)); }

    bool isEditMode() const noexcept                { return editMode; }
    void setEditMode (bool);

    int getCursorRow() const noexcept               { return cursorRow; }
    int getCursorTrack() const noexcept             { return cursorTrack; }

    /** The plugin knob value set by the "C xx vv" under the cursor, e.g. "Waveform = 2" (empty if
        the cursor isn't on an FX column holding a mapped CC). */
    juce::String describeCcAtCursor() const;
    void setCursorTrack (int track);
    int getTrackAtX (int x) const                   { return trackAtX (x); }   // editor-local x; -1 if none

    void togglePlay (bool fromCursor);

    //==============================================================================
    /** MIDI keyboard input (message thread). The note is used as played (no octave offset);
        it sounds on the cursor's track and, in edit mode, is written at the cursor like a
        typed note. Held notes sound polyphonically until their note off. Slice keys tracks:
        C-3 = slice 00, C#3 = 01... (notes below C-3 are ignored).
        writeToPattern = false only auditions (e.g. while the SLICE screen is up). */
    void midiNoteOn (int note, int velocity, bool writeToPattern = true);
    void midiNoteOff (int note);
    void midiAllNotesOff();

    /** Live recording (PLAY + EDIT): notes, MIDI note offs and CCs from MIDI IN, and typed notes,
        are written at the playing row of the playing pattern on the cursor track. A CC is written
        as "C xx vv" (one per row, the last value wins). Overdub on = the row's other data is kept;
        off = a recorded note replaces the whole row. */
    void midiControl (int cc, int value);
    bool isLiveArmed() const noexcept               { return liveArmed; }
    void setLiveArmed (bool b)                      { liveArmed = b; if (b) editMode = false; repaint(); }   // LIVE and EDIT exclude each other
    bool isOverdub() const noexcept                 { return overdub; }
    void setOverdub (bool b) noexcept               { overdub = b; }
    bool isLiveRecording() const                    { return getLiveRow() >= 0; }

    /** Computer keyboard note keys: piano layout (A = C), Z / X octave, C / V velocity.
        Sounds on the cursor's track (slice keys tracks play slices); written at the cursor
        only in edit mode with writeToPattern. Also used by the SLICE screen (audition only).
        Returns false if the key isn't a note key (or Cmd / Ctrl / Alt is held). */
    bool handleNoteKey (const juce::KeyPress&, bool writeToPattern = true);

    /** Stops the key-held audition once its key is up (force: stop it regardless). */
    void releaseNoteKey (bool force = false);

    /** Write the played velocity (true, default) or the VELOCITY box value. */
    bool isUsingMidiVelocity() const noexcept       { return useMidiVelocity; }
    void setUsingMidiVelocity (bool b) noexcept     { useMidiVelocity = b; }

    /** Scale lock (Scales.h): typed and MIDI IN notes outside the scale are forced to the
        nearest scale note (ties: the lower one). Chromatic = off. Slice keys tracks are not affected. */
    int getScale() const noexcept                   { return scaleIndex; }
    int getScaleRoot() const noexcept               { return scaleRoot; }
    void setScale (int index, int root)             { scaleIndex = juce::jlimit (0, Scales::numScales() - 1, index); scaleRoot = ((root % 12) + 12) % 12; }
    int quantiseToScale (int note) const            { return Scales::quantise (note, scaleIndex, scaleRoot); }
    juce::String describeScale() const;             ///< "OFF" or e.g. "D DORIAN"

    //==============================================================================
    /** Undo / redo of pattern edits (Cmd+Z / Cmd+Shift+Z), maxUndoLevels deep. Each step
        stores the whole pattern it changed (and the cursor), so undo works on any pattern
        of the bank: undoing an edit of another pattern selects it again (when stopped). */
    static constexpr int maxUndoLevels = 10;

    void undo();
    void redo();
    bool canUndo() const noexcept                   { return ! undoStack.empty(); }
    bool canRedo() const noexcept                   { return ! redoStack.empty(); }
    int getNumUndoLevels() const noexcept           { return static_cast<int> (undoStack.size()); }

    /** Forget all undo / redo steps (new / loaded project). */
    void clearUndoHistory();

    /** Runs an edit as one undo step, recorded only if it changed the pattern.
        patternIndex: the bank pattern it edits (-1 = the one shown in the editor).
        mergeId != 0: consecutive edits with the same id within a second become one step
        (e.g. dragging the LENGTH box). */
    void performUndoable (const std::function<void()>& edit, int patternIndex = -1, int mergeId = 0);

    /** Gets every key first; returning true consumes it (used for Cmd+C/V over a pattern button). */
    std::function<bool (const juce::KeyPress&)> preKeyHandler;

    /** Fill > Expression...: opens the prompt once the current event (the menu) has finished. */
    void openFillPromptAsync (juce::Point<int> near);
    FillPrompt* getFillPrompt() const noexcept      { return fillPrompt.get(); }   // nullptr when closed (also the transpose prompt)

    /** Transpose...: opens the semitones prompt once the current event (the menu) has finished. */
    void openTransposePromptAsync (juce::Point<int> near);

    /** Random fill (context menu "Random"): every row of the selection gets a random note in
        lowNote..highNote (default C-2..C-4 = 36..72), at default velocity; with a scale selected
        only notes of the scale. No selection = the whole pattern on the cursor track. Slice-key
        tracks are skipped. Not wrapped in an undo step. See docs/RANDOM.md. */
    void randomFillSelection (int lowNote = 36, int highNote = 72, int patternIndex = -1);
    /** Random > <style>: like randomFillSelection but shaped by RandomStyles::all()[styleIndex]
        (rhythm, note range, motif/walk/arp, staccato note-offs, accents). Scale selected = that
        scale, else the style's own. Rows empty by the rhythm are cleared. Not an undo step. */
    void randomFillStyle (int styleIndex, int patternIndex = -1);   // patternIndex >= 0: that whole pattern (all tracks, all rows)
    void seedRandom (juce::int64 seed)              { rng.setSeed (seed); }

    /** Shifts every note in the selection (or the cursor step) by semitones, clamped to MIDI 0..127.
        Empty steps and note-offs are left alone. Not wrapped in an undo step. */
    void transposeSelection (int semitones);

    enum class FadeTarget { velocity, fx1, fx2 };

    /** Linear ramp of one value down the selected rows, per track: fadeIn = lo to hi, otherwise
        hi to lo (both 0..127). velocity changes notes only; fx1/fx2 change the value of every
        step that has a command in that slot, or, when write has a command, put write (command +
        index) in that slot on every row. Not wrapped in an undo step. */
    void fadeSelection (bool fadeIn, FadeTarget target = FadeTarget::velocity, int lo = 1, int hi = 127, FxSlot write = {});

    /** Fade... > opens the prompt once the menu has finished: "MIN MAX" for velocity, and
        "[CMD[IDX]] MIN MAX" for FX1 / FX2 (hex, e.g. "C1B 01 7F", "C 1B 01 7F", "Y 10 7F", "01 7F"). */
    void openFadePromptAsync (bool fadeIn, FadeTarget target, juce::Point<int> near);
    /** The fade prompt's handler (see openFadePromptAsync); returns an error or "". */
    juce::String fadeWithText (const juce::String&);

    /** The transpose prompt's handler: parses an integer ("+12", "-5", "7"); returns an error or "". */
    juce::String transposeWithText (const juce::String&);

    /** Takes a scope snapshot now instead of at the next scope tick (self-tests). */
    void refreshScopes()                            { updateScopes(); }

    /** True if the track's scope currently shows a flat line (self-tests). */
    bool isScopeSilent (int track) const            { return scopeSilent[static_cast<size_t> (track)]; }

    /** Called when octave / edit mode / play state / current track change. */
    std::function<void()> onStateChange;

    /** Called when a track header is clicked (the track becomes current first). */
    std::function<void (int track)> onTrackHeaderClicked;

    /** Called when a sampler track's scope is clicked (the track becomes current first). */
    std::function<void (int track)> onScopeClicked;

    //==============================================================================
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool isKeyDown) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::String getTooltip() override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void focusLost (FocusChangeType) override;
    void focusGained (FocusChangeType) override;     // hands the focus on to an open fill prompt

    // Track header buttons (public for the self-tests)
    juce::Rectangle<int> getPluginUIButton (int track) const;    // "UI" button: reopen the track's plugin windows
    juce::Rectangle<int> getMuteButton (int track) const;        // "M" toggle in the title line
    juce::Rectangle<int> getSoloButton (int track) const;        // "S" toggle in the title line

private:
    //==============================================================================
    /** What a cursor position edits within a track. */
    struct Column
    {
        enum Kind { note, velocity, fxCommand, fxIndex, fxValue };

        Kind kind;
        int charPos;      // position within the cell text
        int width;        // characters highlighted by the cursor
        int fx = -1;      // FX slot for fx columns
        int nibble = 0;   // 1 = high hex digit, 0 = low
    };

    static const std::vector<Column>& getColumns();
    static constexpr int cellTextChars = 20;   // "C-3 7F C4A 7F D-- 03"
    static constexpr int numTracks = Pattern::numTracks;

    TrackerEngine& engine;
    Pattern* pattern;   // the engine's current pattern (followed in timerCallback)

    int cursorRow = 0, cursorColumn = 0, cursorTrack = 0;
    int firstVisibleTrack = 0;
    int octave = 3, editStep = 1;   // octave 3: A = C-3 = MIDI 60
    uint8_t defaultVelocity = 0x7f;
    bool editMode = true;
    bool liveArmed = false;   // LIVE button: record at the playing row while playing
    bool overdub = true;   // live recording: keep the row's FX (true) or replace the whole row (false)
    int lastRecCcRow = -1, lastRecCc = -1, lastRecCcValue = -1;
    int lastPlayingRow = -1;

    int auditionNote = -1, auditionKeyCode = 0, auditionTrack = 0;
    int auditionSlice = -1;   // slice keys mode: slice being auditioned (auditionNote is then the root note)

    // MIDI keyboard: notes held on the controller, and what each one is sounding where
    struct HeldMidiNote { int key, track, sounding; bool slice; bool recorded = false; };
    std::vector<HeldMidiNote> heldMidiNotes;
    bool useMidiVelocity = true;
    int scaleIndex = Scales::chromatic, scaleRoot = 0;

    // Selection: a block of whole steps (rows x tracks), inclusive. anchorRow < 0 = none.
    int anchorRow = -1, anchorTrack = 0, endRow = -1, endTrack = 0;
    // Mouse drag: the view is frozen on dragCentreRow while the button is held (so the rows stay
    // under the mouse); the cursor only moves on release. dragStartRow < 0 = no drag in progress.
    int dragCentreRow = 0, dragStartRow = -1, dragStartTrack = 0, dragStartColumn = 0;
    int dragAutoScroll = 0;            // rows per step while the mouse is above / below the body
    int autoScrollTicks = 0;
    juce::Point<int> lastDragPos;
    bool dragMoved = false;
    void updateDragSelection (juce::Point<int>);

    // Layout
    float fontHeight = 15.0f;     // chosen in resized() so all tracks fit if possible
    float charWidth = 9.0f;
    int rowHeight = 17;
    int headerHeight = 42;        // everything above the rows: the grey control strip + the scope band
    int controlsHeight = 42;      // the grey strip (title / M / S / UI, column labels / SK)
    int headerLineHeight = 17;    // one text line of the grey strip
    int scopeHeight = 96;         // a scope (the band below the grey strip is this + scopeBandPad * 2)
    static constexpr int scopeBandPad = 4;
    int rowNumberWidth = 40;
    int trackWidth = 200;
    int tableX = 0;
    float horizontalWheel = 0.0f;

    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override  { repaint(); }

    // Layout helpers
    int getNumVisibleTracks() const;
    int trackX (int track) const;                   // left edge of a track column
    int charX (int track, float charPos) const;     // x of a character in a track cell
    int trackAtX (int x) const;                     // -1 if outside the tracks
    int rowAtY (int y, int centreRow) const;
    int getFirstVisibleRow (int centreRow) const;   // top row of the body (never above row 0: no blank rows)
    juce::Rectangle<int> getSliceKeysButton (int track) const;   // "SK" toggle in the track header
    juce::Rectangle<int> getScopeArea (int track) const;         // the track's scope (click: instrument / SLICE)
    bool hasPluginUI (int track) const;                          // instrument or any insert FX loaded
    void showPluginUIs (int track);
    void ensureCursorTrackVisible();
    void drawCell (juce::Graphics&, const Step&, int track, int y, bool dim) const;

    // Scopes: ProTracker-style, chunky and grainy. Snapshot of each track's tap taken only every
    // scopeTicks timer ticks (~12 fps), and only the scope strip gets repainted for it.
    static constexpr int scopeSamples = 192;
    static constexpr int scopeTicks = 5;
    std::array<std::array<float, scopeSamples>, numTracks> scopeData {};
    std::array<bool, numTracks> scopeSilent {};
    std::array<int, numTracks> scopeWritePos {};   // each tap's write position at the last snapshot
    int scopeTickCount = 0;
    uint32_t scopeFrame = 0;     // seeds the grain, so it crawls from frame to frame
    void updateScopes();
    void drawScope (juce::Graphics&, int track) const;

    // Selection & clipboard
    bool hasSelection() const noexcept              { return anchorRow >= 0; }
    juce::Range<int> getSelectedRows() const;       // [start, end) - cursor row if nothing selected
    juce::Range<int> getSelectedTracks() const;     // [start, end) - cursor track if nothing selected
    void clearSelection();
    void extendSelection (int deltaRows, int deltaTracks);
    void selectAll();
    void copySelection();
    void cutSelection();
    void paste();
    void clearSelectionContents();
    void fillSelection (int every);                 // C-3 at full velocity every N rows
    void fillWithCycle (const std::vector<int>&);   // a MIDI note per step (FillExpression::rest = empty row), repeated over the rows
    juce::String fillWithExpression (const juce::String&);   // FillExpression.h; returns an error
    void showFillPrompt (juce::Point<int> near);
    void showTransposePrompt (juce::Point<int> near);
    void showPrompt (std::unique_ptr<FillPrompt>, juce::Point<int> near);
    void showContextMenu();

    std::unique_ptr<FillPrompt> fillPrompt;
    juce::Random rng;
    juce::String lastFillExpression { "#(5 16) euclidean" };
    juce::String lastTransposeText { "12" };
    juce::String lastFadeText { "01 7F" };
    juce::String lastFxFadeText { "C01 00 7F" };
    bool pendingFadeIn = true;
    FadeTarget pendingFadeTarget = FadeTarget::velocity;

    // Undo
    struct UndoState
    {
        int patternIndex = 0;
        Pattern::Snapshot data;
        int cursorRow = 0, cursorTrack = 0, cursorColumn = 0;
        int mergeId = 0;
        juce::uint32 time = 0;
    };

    std::deque<UndoState> undoStack, redoStack;   // oldest first
    int getEditedPatternIndex() const;            // bank index of `pattern`
    UndoState captureState (int patternIndex) const;
    UndoState applyState (const UndoState&);      // returns the state it replaced
    bool handleKey (const juce::KeyPress&);       // keyPressed() minus undo, run as one undo step

    // Editing
    int getCentreRow() const;
    void moveCursor (int deltaRows);
    void moveColumn (int delta);
    void advance();
    Step getCursorStep() const                      { return pattern->getStep (cursorTrack, cursorRow); }
    void setCursorStep (const Step& s)              { pattern->setStep (cursorTrack, cursorRow, s); }

    // Live recording: while playing in EDIT mode, entries land on the playing row of the playing
    // pattern (cursor track) instead of the cursor row.
    bool canWrite() const                          { return editMode || getLiveRow() >= 0; }   // EDIT, or LIVE while playing
    int getLiveRow() const                          { return (liveArmed && engine.isPlaying()) ? engine.getPlayingRow() : -1; }
    Pattern& getRecordPattern() const               { return getLiveRow() >= 0 ? engine.getPattern() : *pattern; }
    int getRecordRow() const                        { const auto r = getLiveRow(); return r >= 0 ? r : cursorRow; }
    Step getRecordStep() const                      { return (getLiveRow() >= 0 && ! overdub) ? Step() : getRecordPattern().getStep (cursorTrack, getRecordRow()); }
    void setRecordStep (const Step& s)              { getRecordPattern().setStep (cursorTrack, getRecordRow(), s); }
    int getRecordPatternIndex() const               { return getLiveRow() >= 0 ? engine.getCurrentPattern() : -1; }
    void enterNote (int note, int keyCode, bool writeToPattern = true);
    void enterSliceKey (int note, int keyCode, bool writeToPattern = true);
    void setSliceSelect (Step&, int slice) const;   // root note + "Cnn xx" slice select FX
    void enterNoteOff();
    void enterHexDigit (const Column&, int digit);
    void enterFxCommand (const Column&, uint8_t command);
    void clearAtCursor (bool wholeStep = false);     // wholeStep: from the note column, the row's FX go too
    void insertRow();
    void deleteRow();
    void transpose (int semitones);
    void setNoteOctave (int newOctave);             // the cursor note keeps its name, only the octave changes
    void stopAudition();

    static int pianoKeyToSemitone (juce::juce_wchar);
    static int hexDigit (juce::juce_wchar);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PatternEditor)
};

} // namespace lt
