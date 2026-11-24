#pragma once

#include "TrackerEngine.h"
#include "TrackerLookAndFeel.h"

namespace lt
{

//==============================================================================
/**
    The pattern view. ProTracker-style: the active row is locked to the vertical
    centre of the view and the pattern scrolls underneath it.

    Columns per track:  NOTE (C-4) | VELOCITY (4 hex digits = MIDI 2.0 16-bit)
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

    uint16_t getDefaultVelocity() const noexcept    { return defaultVelocity; }
    void setDefaultVelocity (uint16_t v)            { defaultVelocity = v; }

    bool isEditMode() const noexcept                { return editMode; }
    void setEditMode (bool);

    int getCursorRow() const noexcept               { return cursorRow; }

    void togglePlay (bool fromCursor);

    /** Called when octave / edit mode / play state change from the keyboard. */
    std::function<void()> onStateChange;

    //==============================================================================
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool isKeyDown) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void focusLost (FocusChangeType) override;

    // Column indices within a track
    enum Column { noteColumn = 0, vel1, vel2, vel3, vel4, numColumns };

private:
    TrackerEngine& engine;
    Pattern& pattern;

    int cursorRow = 0, cursorColumn = noteColumn;
    int octave = 4, editStep = 1;
    uint16_t defaultVelocity = 0xffff;
    bool editMode = true;
    int lastPlayingRow = -1;

    int auditionNote = -1, auditionKeyCode = 0;

    // Layout (in characters / pixels)
    float charWidth = 10.0f;
    int rowHeight = 18;
    juce::Rectangle<int> tableArea;
    int rowNumberChars = 3;

    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override  { repaint(); }

    int getCentreRow() const;
    void moveCursor (int deltaRows);
    void advance();
    void enterNote (int note, int keyCode);
    void enterNoteOff();
    void enterVelocityDigit (int digit);
    void clearStep();
    void insertRow();
    void deleteRow();
    void transpose (int semitones);
    void stopAudition();

    int columnX (int column) const;     // x of a column's first character, relative to the track cell
    juce::Rectangle<int> getTrackCellArea() const;

    static int pianoKeyToSemitone (juce::juce_wchar);
    static int hexDigit (juce::juce_wchar);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PatternEditor)
};

} // namespace lt
