#pragma once

#include "TrackerEngine.h"
#include "TrackerLookAndFeel.h"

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
    void setDefaultVelocity (int v)                 { defaultVelocity = (uint8_t) juce::jlimit (0, 127, v); }

    bool isEditMode() const noexcept                { return editMode; }
    void setEditMode (bool);

    int getCursorRow() const noexcept               { return cursorRow; }
    int getCursorTrack() const noexcept             { return cursorTrack; }
    void setCursorTrack (int track);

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

    /** Write the played velocity (true, default) or the VELOCITY box value. */
    bool isUsingMidiVelocity() const noexcept       { return useMidiVelocity; }
    void setUsingMidiVelocity (bool b) noexcept     { useMidiVelocity = b; }

    /** Called when octave / edit mode / play state / current track change. */
    std::function<void()> onStateChange;

    /** Called when a track header is clicked (the track becomes current first). */
    std::function<void (int track)> onTrackHeaderClicked;

    //==============================================================================
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool isKeyDown) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void focusLost (FocusChangeType) override;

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
    int lastPlayingRow = -1;

    int auditionNote = -1, auditionKeyCode = 0, auditionTrack = 0;
    int auditionSlice = -1;   // slice keys mode: slice being auditioned (auditionNote is then the root note)

    // MIDI keyboard: notes held on the controller, and what each one is sounding where
    struct HeldMidiNote { int key, track, sounding; bool slice; };
    std::vector<HeldMidiNote> heldMidiNotes;
    bool useMidiVelocity = true;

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
    int headerHeight = 42;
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
    juce::Rectangle<int> getSliceKeysButton (int track) const;   // "SK" toggle in the track header
    juce::Rectangle<int> getPluginUIButton (int track) const;    // "UI" button: reopen the track's plugin windows
    bool hasPluginUI (int track) const;                          // instrument or any insert FX loaded
    void showPluginUIs (int track);
    void ensureCursorTrackVisible();
    void drawCell (juce::Graphics&, const Step&, int track, int y, bool dim) const;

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
    void showContextMenu();

    // Editing
    int getCentreRow() const;
    void moveCursor (int deltaRows);
    void moveColumn (int delta);
    void advance();
    Step getCursorStep() const                      { return pattern->getStep (cursorTrack, cursorRow); }
    void setCursorStep (const Step& s)              { pattern->setStep (cursorTrack, cursorRow, s); }
    void enterNote (int note, int keyCode);
    void enterSliceKey (int note, int keyCode);
    void setSliceSelect (Step&, int slice) const;   // root note + "Cnn xx" slice select FX
    void enterNoteOff();
    void enterHexDigit (const Column&, int digit);
    void enterFxCommand (const Column&, uint8_t command);
    void clearAtCursor();
    void insertRow();
    void deleteRow();
    void transpose (int semitones);
    void stopAudition();

    static int pianoKeyToSemitone (juce::juce_wchar);
    static int hexDigit (juce::juce_wchar);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PatternEditor)
};

} // namespace lt
