#pragma once

#include "SliceUndo.h"
#include "TrackerEngine.h"
#include "Widgets.h"

namespace lt
{

//==============================================================================
/** The waveform with its slice lines.
    Double-click: add a slice (or delete the line under the mouse).
    Drag a line: move it.  Click anywhere: play from that point while the button is held.
    Drag the S / E markers: start / end points (only that part plays); double-click one: reset it.
    Right-click: the menu (undo / redo...). Every edit is undoable (SliceUndo, a drag = one step).
    A thin white playhead follows every note the sampler is playing (pattern, keys or click).
    Mouse wheel: zoom around the pointer.  Horizontal wheel / trackpad: scroll.
    Drop audio files: they're joined onto the end of the sample, each one a new slice.
*/
class SliceWaveform  : public juce::Component,
                       public juce::FileDragAndDropTarget,
                       private juce::ChangeListener,
                       private juce::Timer
{
public:
    SliceWaveform (TrackerEngine&, SliceUndo&);
    ~SliceWaveform() override;

    void paint (juce::Graphics&) override;
    void resized() override                                 { peaksDirty = true; }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    /** Audio files only: a project falls through to the window, which opens it. */
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override    { setDropHighlight (true); }
    void fileDragExit (const juce::StringArray&) override               { setDropHighlight (false); }
    void filesDropped (const juce::StringArray&, int, int) override;

    //==============================================================================
    /** Zoom by a factor (< 1 = in) keeping the sample under anchorX in place; anchorX < 0 = centre. */
    void zoom (double factor, int anchorX = -1);
    void zoomAll();
    void setViewStart (double newStart);

    /** Which tracker channel's sample is shown and edited. */
    void setChannel (int channel);
    int getChannel() const noexcept                 { return channel; }

    double getViewStart() const noexcept            { return viewStart; }
    double getViewLength() const noexcept           { return viewLength; }
    int getLength() const;

    /** Called whenever the visible range changes (for the scrollbar). */
    std::function<void()> onViewChanged;

    /** Right-click: the slice screen's menu. */
    std::function<void()> onContextMenu;

private:
    TrackerEngine& engine;
    SliceUndo& undo;
    int channel = 0;
    std::vector<std::pair<float, float>> peaks;   // min/max per pixel column
    bool peaksDirty = true;
    int draggingSlice = -1, auditioningSlice = -1, hoverSlice = -1;

    // Start / end point markers (S / E flags at the bottom)
    enum class Marker { none, start, end };
    Marker hoverMarker = Marker::none, draggingMarker = Marker::none;
    Marker findMarkerNear (int x, int tolerance) const;

    // Blue marker where the user clicked to audition: solid while held, then fades out
    int clickMarkerSample = -1;
    float clickMarkerAlpha = 0.0f;
    void timerCallback() override;

    // Dropping files: highlight while they hover, then a short notice if something needs saying
    bool dropHighlight = false;
    juce::String notice;
    int noticeTicks = 0;
    void setDropHighlight (bool);

    // Playheads: a thin line per sounding sampler voice (pattern, keyboard or click), polled by the timer
    std::vector<int> playheadSamples;
    void updatePlayheads();

public:
    /** Polls the sampler right away (tests); the timer does it ~40 times a second. */
    const std::vector<int>& refreshPlayheads()      { updatePlayheads(); return playheadSamples; }

private:

    // Visible range in samples
    double viewStart = 0.0, viewLength = 1.0;
    const void* lastBuffer = nullptr;

    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    void rebuildPeaks();
    void viewChanged();
    juce::Rectangle<int> getWaveArea() const        { return getLocalBounds().reduced (2).withTrimmedTop (18); }
    double samplesPerPixel() const;
    int sampleToX (int sample) const;
    int xToSample (int x) const;
    int xToPosition (int x) const;                  // like xToSample, but can reach the length (an end point)
    int findLineNear (int x, int tolerance) const;  // slice index (>0) whose line is near x, or -1
    int findSliceAt (int x) const;
};

//==============================================================================
/** The SLICE screen: tool bar + waveform. Replaces the pattern view, ProTracker-style. */
class SliceEditor  : public juce::Component,
                     private juce::ChangeListener,
                     private juce::ScrollBar::Listener
{
public:
    SliceEditor (TrackerEngine&);
    ~SliceEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool isKeyDown) override;
    void focusLost (FocusChangeType) override;

    /** Called when the user asks to go back to the pattern (ESC). */
    std::function<void()> onClose;

    /** Computer keyboard note keys (audition only): return true if the key was used.
        onNoteKeyRelease (force) stops the audition once its key is up. */
    std::function<bool (const juce::KeyPress&)> onNoteKey;
    std::function<void (bool force)> onNoteKeyRelease;

    SliceWaveform& getWaveform() noexcept           { return waveform; }

    /** Which tracker channel the screen edits. */
    void setChannel (int channel);

    /** Undo / redo of the shown track's slice screen edits (Cmd+Z / Cmd+Shift+Z, menu, buttons). */
    void undo();
    void redo();
    SliceUndo& getUndo() noexcept                   { return undoHistory; }

    /** New / loaded project. */
    void clearUndoHistory();

private:
    TrackerEngine& engine;
    SliceUndo undoHistory { engine };   // before the waveform, which uses it

    // mergeIds: quick repeats on the same box are one undo step
    static constexpr int crushUndoId = 1, tuneUndoId = 2, gainUndoId = 3, bpmUndoId = 4;
    void edit (const std::function<void()>& change, int mergeId = 0);
    void showMenu();
    void updateUndoButtons();

    juce::TextButton autoButton { "AUTO SLICE" }, clearButton { "CLEAR SLICES" };
    ValueBox countBox { "SLICES", 2, SlicerSamplerPlugin::maxSlices, 16, 1, 8 };
    ValueBox crushBox { "CRUSH", 0, 2, 0 };          // 0 = off, 1 = 12 bit, 2 = 8 bit
    InfoBox infoBox { "INFO" };

    // Second row: tune + tempo (BPM in tenths, 0 = unknown)
    ValueBox tuneBox { "TUNE", -24, 24, 0, 1, 12 };       // semitones
    ValueBox fineBox { "FINE", -99, 99, 0, 1, 10 };       // cents
    ValueBox gainBox { "GAIN", -24, 24, 0, 1, 6 };        // dB
    ValueBox bpmBox { "BPM", 0, 9990, 0, 10, 100 };
    juce::TextButton detectButton { "DETECT" }, repitchButton { "REPITCH" }, saveButton { "SAVE SAMPLE" };
    std::shared_ptr<juce::FileChooser> chooser;
    void saveSample();
    InfoBox tempoBox { "SONG" };
    void setTuneFromBoxes();

    SliceWaveform waveform;

    /** The big blue key: hold it to play the sample from its start point, release to stop. */
    class BigKey : public juce::Component
    {
    public:
        std::function<void()> onDown, onUp;
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override  { down = true;  repaint(); if (onDown) onDown(); }
        void mouseUp (const juce::MouseEvent&) override    { down = false; repaint(); if (onUp) onUp(); }
    private:
        bool down = false;
    };
    BigKey bigKey;

    /** Slice keys on/off for this track: big "SK" with a caption underneath. */
    class SkButton : public juce::Button
    {
    public:
        SkButton() : juce::Button ("SK") {}
        void paintButton (juce::Graphics&, bool isOver, bool isDown) override;
    };
    SkButton skButton;

    juce::TextButton zoomOutButton { "-" }, zoomInButton { "+" }, zoomAllButton { "ALL" };
    juce::TextButton undoButton { "UNDO" }, redoButton { "REDO" };
    juce::ScrollBar scrollBar { false };

    void changeListenerCallback (juce::ChangeBroadcaster*) override  { updateInfo(); }
    void scrollBarMoved (juce::ScrollBar*, double newRangeStart) override;
    void updateInfo();
    void updateScrollBar();
};

} // namespace lt
