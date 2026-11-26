#pragma once

#include "TrackerEngine.h"
#include "Widgets.h"

namespace lt
{

//==============================================================================
/** The waveform with its slice lines.
    Double-click: add a slice (or delete the line under the mouse).
    Drag a line: move it.  Click anywhere: play from that point while the button is held.
    Mouse wheel: zoom around the pointer.  Horizontal wheel / trackpad: scroll.
*/
class SliceWaveform  : public juce::Component,
                       private juce::ChangeListener,
                       private juce::Timer
{
public:
    SliceWaveform (TrackerEngine&);
    ~SliceWaveform() override;

    void paint (juce::Graphics&) override;
    void resized() override                                 { peaksDirty = true; }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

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

private:
    TrackerEngine& engine;
    int channel = 0;
    std::vector<std::pair<float, float>> peaks;   // min/max per pixel column
    bool peaksDirty = true;
    int draggingSlice = -1, auditioningSlice = -1, hoverSlice = -1;

    // Blue marker where the user clicked to audition: solid while held, then fades out
    int clickMarkerSample = -1;
    float clickMarkerAlpha = 0.0f;
    void timerCallback() override;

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

    /** Called when the user asks to go back to the pattern (ESC). */
    std::function<void()> onClose;

    SliceWaveform& getWaveform() noexcept           { return waveform; }

    /** Which tracker channel the screen edits. */
    void setChannel (int channel);

private:
    TrackerEngine& engine;

    juce::TextButton autoButton { "AUTO SLICE" }, clearButton { "CLEAR SLICES" };
    ValueBox countBox { "SLICES", 2, SlicerSamplerPlugin::maxSlices, 16, 1, 8 };
    ValueBox crushBox { "CRUSH", 0, 2, 0 };          // 0 = off, 1 = 12 bit, 2 = 8 bit
    InfoBox infoBox { "INFO" };
    SliceWaveform waveform;

    juce::TextButton zoomOutButton { "-" }, zoomInButton { "+" }, zoomAllButton { "ALL" };
    juce::ScrollBar scrollBar { false };

    void changeListenerCallback (juce::ChangeBroadcaster*) override  { updateInfo(); }
    void scrollBarMoved (juce::ScrollBar*, double newRangeStart) override;
    void updateInfo();
    void updateScrollBar();
};

} // namespace lt
