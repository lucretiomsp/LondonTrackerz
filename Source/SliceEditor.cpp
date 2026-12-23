#include "SliceEditor.h"

namespace lt
{

namespace
{
    const juce::Colour waveColour   { 0xff88dd88 };
    const juce::Colour waveCentre   { 0xff2a3a2a };
    const juce::Colour sliceLine    { 0xffffdd55 };
    const juce::Colour sliceHover   { 0xffffffff };
    const juce::Colour sliceShade   { 0x18ffffff };
    const juce::Colour clickMarker  { 0xff4488ff };
    const juce::Colour rangeMarker  { 0xff55ddff };
    const juce::Colour outsideShade { 0xa0000000 };   // dims what's outside the start / end points
    const juce::Colour playhead     { 0xe0ffffff };
    constexpr int timerHz = 40;                              // playhead polling + marker fade
    constexpr int noticeSeconds = 4;                         // messages after a file drop
    constexpr float clickMarkerFadePerTick = 1.0f / 16.0f;   // ~400 ms at 40 Hz
}

//==============================================================================
SliceWaveform::SliceWaveform (TrackerEngine& e, SliceUndo& u) : engine (e), undo (u)
{
    engine.addChangeListener (this);
    setOpaque (true);
    lastBuffer = engine.getSampleBuffer (channel).get();
    viewLength = juce::jmax (1, getLength());
    startTimerHz (timerHz);
}

void SliceWaveform::setChannel (int newChannel)
{
    if (newChannel == channel)
        return;

    if (auditioningSlice >= 0)
        engine.stopAuditionFrom (channel);

    channel = newChannel;
    hoverSlice = draggingSlice = auditioningSlice = clickMarkerSample = -1;
    hoverMarker = draggingMarker = Marker::none;
    clickMarkerAlpha = 0.0f;
    noticeTicks = 0;
    playheadSamples.clear();
    lastBuffer = engine.getSampleBuffer (channel).get();
    zoomAll();
}

void SliceWaveform::changeListenerCallback (juce::ChangeBroadcaster*)
{
    // A new sample: show all of it. Slice edits keep the current zoom.
    if (engine.getSampleBuffer (channel).get() != lastBuffer)
    {
        lastBuffer = engine.getSampleBuffer (channel).get();
        zoomAll();
    }

    peaksDirty = true;
    repaint();
}

//==============================================================================
void SliceWaveform::zoom (double factor, int anchorX)
{
    const int len = getLength();
    auto r = getWaveArea();

    if (len == 0 || r.getWidth() <= 0)
        return;

    if (anchorX < 0)
        anchorX = r.getCentreX();

    const double anchorProportion = juce::jlimit (0.0, 1.0, (anchorX - r.getX()) / static_cast<double> (r.getWidth()));
    const double anchorSample = viewStart + anchorProportion * viewLength;

    // At most 8 pixels per sample when fully zoomed in
    const double minLength = juce::jmin (static_cast<double> (len), juce::jmax (8.0, r.getWidth() / 8.0));
    viewLength = juce::jlimit (minLength, static_cast<double> (len), viewLength * factor);
    setViewStart (anchorSample - anchorProportion * viewLength);
}

void SliceWaveform::zoomAll()
{
    viewStart = 0.0;
    viewLength = juce::jmax (1, getLength());
    viewChanged();
}

void SliceWaveform::setViewStart (double newStart)
{
    viewStart = juce::jlimit (0.0, juce::jmax (0.0, getLength() - viewLength), newStart);
    viewChanged();
}

void SliceWaveform::viewChanged()
{
    peaksDirty = true;
    repaint();

    if (onViewChanged)
        onViewChanged();
}

void SliceWaveform::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const float dy = w.isReversed ? -w.deltaY : w.deltaY;
    const float dx = w.isReversed ? -w.deltaX : w.deltaX;

    if (std::abs (dx) > std::abs (dy))
        setViewStart (viewStart - dx * viewLength * 0.5);        // sideways: scroll
    else if (dy != 0.0f)
        zoom (std::pow (2.0, -dy * 4.0), e.x);                   // up = zoom in, around the pointer
}

SliceWaveform::~SliceWaveform()
{
    engine.removeChangeListener (this);
}

int SliceWaveform::getLength() const
{
    auto b = engine.getSampleBuffer (channel);
    return b != nullptr ? b->getNumSamples() : 0;
}

double SliceWaveform::samplesPerPixel() const
{
    return viewLength / juce::jmax (1, getWaveArea().getWidth());
}

int SliceWaveform::sampleToX (int sample) const
{
    const double x = getWaveArea().getX() + (sample - viewStart) / samplesPerPixel();
    return static_cast<int> (juce::jlimit (-100000.0, 100000.0, std::floor (x)));
}

int SliceWaveform::xToSample (int x) const
{
    const int len = getLength();
    const double s = viewStart + (x - getWaveArea().getX()) * samplesPerPixel();
    return juce::jlimit (0, juce::jmax (0, len - 1), static_cast<int> (std::round (s)));
}

int SliceWaveform::xToPosition (int x) const
{
    const double s = viewStart + (x - getWaveArea().getX()) * samplesPerPixel();
    return juce::jlimit (0, getLength(), static_cast<int> (std::round (s)));
}

SliceWaveform::Marker SliceWaveform::findMarkerNear (int x, int tolerance) const
{
    if (getLength() == 0)
        return Marker::none;

    const int ds = std::abs (sampleToX (engine.getSampleStart (channel)) - x);
    const int de = std::abs (sampleToX (engine.getSampleEnd (channel)) - x);

    if (ds > tolerance && de > tolerance)
        return Marker::none;

    return ds <= de ? Marker::start : Marker::end;
}

int SliceWaveform::findLineNear (int x, int tolerance) const
{
    const auto& s = engine.getSlices (channel);
    int best = -1, bestDist = tolerance + 1;

    for (int i = 1; i < static_cast<int> (s.size()); ++i)
    {
        const int d = std::abs (sampleToX (s[static_cast<size_t> (i)]) - x);

        if (d < bestDist)  { bestDist = d; best = i; }
    }

    return best;
}

int SliceWaveform::findSliceAt (int x) const
{
    const auto& s = engine.getSlices (channel);
    const int pos = xToSample (x);
    int index = 0;

    for (int i = 0; i < static_cast<int> (s.size()); ++i)
        if (s[static_cast<size_t> (i)] <= pos)
            index = i;

    return index;
}

void SliceWaveform::rebuildPeaks()
{
    peaksDirty = false;
    peaks.clear();

    auto buffer = engine.getSampleBuffer (channel);
    auto r = getWaveArea();

    if (buffer == nullptr || r.getWidth() <= 0 || buffer->getNumSamples() == 0)
        return;

    const int len = buffer->getNumSamples();
    const double spp = samplesPerPixel();
    peaks.resize (static_cast<size_t> (r.getWidth()));

    for (int x = 0; x < r.getWidth(); ++x)
    {
        const int s0 = juce::jlimit (0, len - 1, static_cast<int> (viewStart + x * spp));
        const int s1 = juce::jlimit (s0 + 1, len, static_cast<int> (viewStart + (x + 1) * spp));
        float lo = 1.0f, hi = -1.0f;

        for (int ch = 0; ch < buffer->getNumChannels(); ++ch)
        {
            auto range = juce::FloatVectorOperations::findMinAndMax (buffer->getReadPointer (ch, s0), juce::jmin (s1, len) - s0);
            lo = juce::jmin (lo, range.getStart());
            hi = juce::jmax (hi, range.getEnd());
        }

        peaks[static_cast<size_t> (x)] = { lo, hi };
    }
}

void SliceWaveform::paint (juce::Graphics& g)
{
    g.fillAll (Palette::patternBg);
    drawAmigaBevel (g, getLocalBounds(), true);

    if (peaksDirty)
        rebuildPeaks();

    auto r = getWaveArea();
    const float mid = static_cast<float> (r.getCentreY());
    const float halfH = static_cast<float> (r.getHeight()) * 0.48f;
    const float gainLin = std::pow (10.0f, static_cast<float> (engine.getGainDb (channel)) / 20.0f);   // the waveform shows the gain
    const auto& slices = engine.getSlices (channel);
    const int len = getLength();

    // Alternate slice shading + hover
    for (int i = 0; i < static_cast<int> (slices.size()); ++i)
    {
        const int x0 = sampleToX (slices[static_cast<size_t> (i)]);
        const int x1 = i + 1 < static_cast<int> (slices.size()) ? sampleToX (slices[static_cast<size_t> (i) + 1]) : r.getRight();

        if (i % 2 == 1 || i == auditioningSlice)
        {
            g.setColour (i == auditioningSlice ? sliceLine.withAlpha (0.18f) : sliceShade);
            g.fillRect (x0, r.getY(), x1 - x0, r.getHeight());
        }
    }

    g.setColour (waveCentre);
    g.fillRect (r.getX(), static_cast<int> (mid), r.getWidth(), 1);

    g.setColour (waveColour);

    if (auto buffer = engine.getSampleBuffer (channel); buffer != nullptr && samplesPerPixel() < 1.0)
    {
        // Zoomed in past one sample per pixel: draw the actual (interpolated) curve
        const auto* data = buffer->getReadPointer (0);
        juce::Path p;

        for (int x = 0; x < r.getWidth(); ++x)
        {
            const double pos = viewStart + x * samplesPerPixel();
            const int i0 = juce::jlimit (0, len - 1, static_cast<int> (pos));
            const int i1 = juce::jmin (i0 + 1, len - 1);
            const float v = data[i0] + static_cast<float> (pos - i0) * (data[i1] - data[i0]);
            const float y = mid - juce::jlimit (-1.0f, 1.0f, v * gainLin) * halfH;

            if (x == 0) p.startNewSubPath (static_cast<float> (r.getX()), y);
            else        p.lineTo (static_cast<float> (r.getX() + x), y);
        }

        g.strokePath (p, juce::PathStrokeType (1.5f));

        // Individual samples once they're far enough apart
        if (samplesPerPixel() < 0.25)
            for (int s = static_cast<int> (viewStart); s <= juce::jmin (len - 1, static_cast<int> (viewStart + viewLength) + 1); ++s)
                g.fillRect (static_cast<float> (sampleToX (s)) - 1.5f, mid - juce::jlimit (-1.0f, 1.0f, data[s] * gainLin) * halfH - 1.5f, 3.0f, 3.0f);
    }
    else
    {
        for (int x = 0; x < static_cast<int> (peaks.size()); ++x)
        {
            const auto [lo, hi] = peaks[static_cast<size_t> (x)];
            const float y0 = mid - juce::jlimit (-1.0f, 1.0f, hi * gainLin) * halfH;
            const float y1 = mid - juce::jlimit (-1.0f, 1.0f, lo * gainLin) * halfH;
            g.fillRect (static_cast<float> (r.getX() + x), y0, 1.0f, juce::jmax (1.0f, y1 - y0));
        }
    }

    // Slice lines + numbers (hex, as typed in the pattern: C14 xx)
    g.setFont (trackerFont (12.0f));

    for (int i = 0; i < static_cast<int> (slices.size()); ++i)
    {
        const int x = sampleToX (slices[static_cast<size_t> (i)]);

        if (x < r.getX() - 1 || x > r.getRight())
            continue;

        const bool hot = (i == hoverSlice || i == draggingSlice) && i > 0;

        g.setColour (hot ? sliceHover : sliceLine);
        g.fillRect (x, r.getY() - 16, i > 0 ? 1 : 2, r.getHeight() + 16);
        g.drawText (hex2 (i), x + 3, r.getY() - 17, 30, 16, juce::Justification::centredLeft, false);
    }

    // Audition click marker
    if (clickMarkerSample >= 0 && clickMarkerAlpha > 0.0f)
    {
        const int x = sampleToX (clickMarkerSample);

        if (x >= r.getX() && x <= r.getRight())
        {
            g.setColour (clickMarker.withAlpha (clickMarkerAlpha));
            g.fillRect (x, r.getY(), 2, r.getHeight());
        }
    }

    // Playheads: one thin line per sounding voice
    g.setColour (playhead);

    for (auto s : playheadSamples)
        if (const int x = sampleToX (s); x >= r.getX() && x < r.getRight())
            g.fillRect (x, r.getY(), 1, r.getHeight());

    // Start / end points: dim what never plays, S / E flags at the bottom
    if (len > 0)
    {
        const int xs = sampleToX (engine.getSampleStart (channel));
        const int xe = sampleToX (engine.getSampleEnd (channel));

        g.setColour (outsideShade);

        if (xs > r.getX())      g.fillRect (r.getX(), r.getY(), juce::jmin (xs, r.getRight()) - r.getX(), r.getHeight());
        if (xe < r.getRight())  g.fillRect (juce::jmax (xe, r.getX()), r.getY(), r.getRight() - juce::jmax (xe, r.getX()), r.getHeight());

        g.setFont (trackerFont (12.0f));

        for (auto m : { Marker::start, Marker::end })
        {
            const bool isStart = m == Marker::start;
            const int x = isStart ? xs : xe - 1;

            if (x < r.getX() - 1 || x > r.getRight())
                continue;

            const bool hot = m == hoverMarker || m == draggingMarker;
            g.setColour (hot ? sliceHover : rangeMarker);
            g.fillRect (x, r.getY(), 2, r.getHeight());

            const juce::Rectangle<int> flag (isStart ? x : x - 12, r.getBottom() - 14, 14, 14);
            g.fillRect (flag);
            g.setColour (Palette::patternBg);
            g.drawText (isStart ? "S" : "E", flag, juce::Justification::centred, false);
        }
    }

    if (len == 0)
    {
        g.setColour (Palette::valueText);
        g.drawText ("NO SAMPLE LOADED", r, juce::Justification::centred);
    }

    // Files hovering over the waveform / what became of the last drop
    if (dropHighlight || noticeTicks > 0)
    {
        if (dropHighlight)
        {
            g.setColour (rangeMarker);
            g.drawRect (r, 3);
        }

        const auto box = r.withSizeKeepingCentre (juce::jmin (r.getWidth(), 640), 36);
        g.setColour (Palette::patternBg.withAlpha (0.9f));
        g.fillRect (box);
        g.setColour (rangeMarker);
        g.drawRect (box, 1);
        g.setFont (trackerFont (16.0f));
        g.drawFittedText (dropHighlight ? juce::String (len > 0 ? "ADD TO THE END" : "LOAD") : notice,
                          box.reduced (8, 2), juce::Justification::centred, 2);
    }
}

//==============================================================================
bool SliceWaveform::isInterestedInFileDrag (const juce::StringArray& files)
{
    const auto& fm = engine.getEngine().getAudioFileFormatManager().readFormatManager;

    return ! files.isEmpty() && std::all_of (files.begin(), files.end(), [&fm] (const juce::String& f)
    {
        return fm.findFormatForFileExtension (juce::File (f).getFileExtension()) != nullptr;
    });
}

void SliceWaveform::setDropHighlight (bool shouldShow)
{
    dropHighlight = shouldShow;
    repaint();
}

void SliceWaveform::filesDropped (const juce::StringArray& files, int, int)
{
    setDropHighlight (false);
    undo.performSampleChange (channel, [this, &files] { notice = engine.appendSamples (channel, files).message; });
    noticeTicks = notice.isEmpty() ? 0 : noticeSeconds * timerHz;
}

//==============================================================================
void SliceWaveform::mouseMove (const juce::MouseEvent& e)
{
    // The start / end markers win over a slice line under the mouse
    const auto m = findMarkerNear (e.x, 5);
    const int h = m == Marker::none ? findLineNear (e.x, 4) : -1;

    if (h != hoverSlice || m != hoverMarker)
    {
        hoverSlice = h;
        hoverMarker = m;
        setMouseCursor (h > 0 || m != Marker::none ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void SliceWaveform::mouseExit (const juce::MouseEvent&)
{
    if (hoverSlice >= 0 || hoverMarker != Marker::none)
    {
        hoverSlice = -1;
        hoverMarker = Marker::none;
        repaint();
    }
}

void SliceWaveform::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        if (onContextMenu)
            onContextMenu();

        return;
    }

    if (getLength() == 0)
        return;

    undo.beginGesture (channel);   // a drag (or a double-click) is one undo step, recorded on mouse up
    draggingMarker = findMarkerNear (e.x, 5);
    draggingSlice = draggingMarker == Marker::none ? findLineNear (e.x, 4) : -1;

    if (draggingMarker != Marker::none)
    {
        repaint();
        return;
    }

    if (draggingSlice < 0 && e.getNumberOfClicks() == 1)
    {
        auditioningSlice = findSliceAt (e.x);
        clickMarkerSample = juce::jlimit (0, getLength() - 1, xToSample (e.x));
        clickMarkerAlpha = 1.0f;
        engine.auditionFrom (channel, clickMarkerSample);   // play from the click
        repaint();
    }
}

void SliceWaveform::mouseDrag (const juce::MouseEvent& e)
{
    if (draggingMarker != Marker::none)
    {
        // Start stays before the end and vice versa (at least one sample plays)
        const int start = engine.getSampleStart (channel), end = engine.getSampleEnd (channel);
        const int pos = xToPosition (e.x);

        if (draggingMarker == Marker::start)  engine.setSampleRange (channel, juce::jmin (pos, end - 1), end);
        else                                  engine.setSampleRange (channel, start, juce::jmax (pos, start + 1));

        return;
    }

    if (draggingSlice <= 0)
        return;

    auto s = engine.getSlices (channel);

    if (draggingSlice >= static_cast<int> (s.size()))
        return;

    // Keep the line between its neighbours
    const int lo = s[static_cast<size_t> (draggingSlice) - 1] + 1;
    const int hi = draggingSlice + 1 < static_cast<int> (s.size()) ? s[static_cast<size_t> (draggingSlice) + 1] - 1 : getLength() - 1;
    s[static_cast<size_t> (draggingSlice)] = juce::jlimit (lo, juce::jmax (lo, hi), xToSample (e.x));
    engine.setSlices (channel, s);
}

void SliceWaveform::mouseUp (const juce::MouseEvent&)
{
    if (auditioningSlice >= 0)
    {
        engine.stopAuditionFrom (channel);
        auditioningSlice = -1;   // the timer fades the click marker out
        repaint();
    }

    draggingSlice = -1;
    undo.endGesture();

    if (draggingMarker != Marker::none)
    {
        draggingMarker = Marker::none;
        repaint();
    }
}

void SliceWaveform::timerCallback()
{
    if (! isShowing())
        return;

    // Click marker: solid while the button is held, then fades out
    if (clickMarkerSample >= 0 && auditioningSlice < 0)
    {
        clickMarkerAlpha -= clickMarkerFadePerTick;

        if (clickMarkerAlpha <= 0.0f)
        {
            clickMarkerAlpha = 0.0f;
            clickMarkerSample = -1;
        }

        repaint();
    }

    if (noticeTicks > 0 && --noticeTicks == 0)
        repaint();

    updatePlayheads();
}

void SliceWaveform::updatePlayheads()
{
    auto positions = engine.getPlayPositions (channel);
    std::sort (positions.begin(), positions.end());

    if (positions == playheadSamples)
        return;

    // Repaint only the thin columns the lines leave and enter
    const auto r = getWaveArea();
    auto dirty = [this, &r] (int sample) { repaint (sampleToX (sample) - 1, r.getY(), 3, r.getHeight()); };

    for (auto s : playheadSamples)  dirty (s);
    for (auto s : positions)        dirty (s);

    playheadSamples = std::move (positions);
}

void SliceWaveform::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (getLength() == 0)
        return;

    undo.perform (channel, [this, &e]
    {
        // On a start / end marker: reset it to the sample start / end
        if (const auto m = findMarkerNear (e.x, 5); m != Marker::none)
        {
            if (m == Marker::start)  engine.setSampleRange (channel, 0, engine.getSampleEnd (channel));
            else                     engine.setSampleRange (channel, engine.getSampleStart (channel), getLength());

            return;
        }

        auto s = engine.getSlices (channel);
        const int line = findLineNear (e.x, 5);

        if (line > 0)
        {
            s.erase (s.begin() + line);     // double-click on a line: delete it
            hoverSlice = -1;
        }
        else if (static_cast<int> (s.size()) < SlicerSamplerPlugin::maxSlices)
        {
            s.push_back (xToSample (e.x));  // elsewhere: add a slice
        }

        engine.setSlices (channel, s);
    });
}

//==============================================================================
SliceEditor::SliceEditor (TrackerEngine& e)
    : engine (e), waveform (e, undoHistory)
{
    for (auto* b : { &autoButton, &clearButton, &detectButton, &repitchButton, &saveButton })
    {
        b->setWantsKeyboardFocus (false);
        b->setMouseClickGrabsKeyboardFocus (false);
        addAndMakeVisible (b);
    }

    addAndMakeVisible (countBox);
    addAndMakeVisible (infoBox);
    addAndMakeVisible (waveform);

    addAndMakeVisible (bigKey);
    bigKey.onDown = [this] { engine.auditionFrom (waveform.getChannel(), engine.getSampleStart (waveform.getChannel())); };
    bigKey.onUp   = [this] { engine.stopAuditionFrom (waveform.getChannel()); };

    // SK: this track's keys play slices (C-3 = slice 00) instead of pitching the whole sample
    skButton.setClickingTogglesState (true);
    skButton.setWantsKeyboardFocus (false);
    skButton.setMouseClickGrabsKeyboardFocus (false);
    skButton.setTooltip ("Slice keys: keyboard notes play slices (C-3 = slice 00) - Cmd+K");
    skButton.onClick = [this] { edit ([this] { engine.setSliceKeys (waveform.getChannel(), skButton.getToggleState()); }); };
    addAndMakeVisible (skButton);

    for (auto* b : { &zoomOutButton, &zoomInButton, &zoomAllButton, &undoButton, &redoButton })
    {
        b->setWantsKeyboardFocus (false);
        b->setMouseClickGrabsKeyboardFocus (false);
        addAndMakeVisible (b);
    }

    zoomInButton.onClick  = [this] { waveform.zoom (0.5); };
    zoomOutButton.onClick = [this] { waveform.zoom (2.0); };
    zoomAllButton.onClick = [this] { waveform.zoomAll(); };
    zoomInButton.setRepeatSpeed (400, 80);
    undoButton.onClick = [this] { undo(); };
    redoButton.onClick = [this] { redo(); };
    undoButton.setTooltip ("Undo the last slice / start-end / tune / gain / crush / BPM change on this track - Cmd+Z");
    redoButton.setTooltip ("Redo - Cmd+Shift+Z");
    waveform.onContextMenu = [this] { showMenu(); };
    zoomOutButton.setRepeatSpeed (400, 80);

    scrollBar.setAutoHide (false);
    scrollBar.setColour (juce::ScrollBar::thumbColourId, Palette::panel);
    scrollBar.setColour (juce::ScrollBar::trackColourId, Palette::patternBg);
    scrollBar.addListener (this);
    addAndMakeVisible (scrollBar);

    waveform.onViewChanged = [this] { updateScrollBar(); };
    updateScrollBar();

    autoButton.onClick  = [this] { edit ([this] { engine.autoSlice (waveform.getChannel(), countBox.getValue()); }); };
    clearButton.onClick = [this] { edit ([this] { engine.setSlices (waveform.getChannel(), { 0 }); }); };

    crushBox.formatter = [] (int v) { return v == 1 ? juce::String ("12") : v == 2 ? juce::String ("8") : juce::String ("OFF"); };
    crushBox.parser = [] (const juce::String& s) { const int b = s.getIntValue(); return b == 12 ? 1 : b == 8 ? 2 : 0; };
    crushBox.onValueChange = [this] (int v) { edit ([this, v] { engine.setCrushBits (waveform.getChannel(), v == 1 ? 12 : v == 2 ? 8 : 0); }, crushUndoId); };
    addAndMakeVisible (crushBox);

    countBox.setLabelWidth (64);
    crushBox.setLabelWidth (60);
    infoBox.setLabelWidth (52);

    // Tune: semitones + cents
    auto signedFormat = [] (int v) { return v > 0 ? "+" + juce::String (v) : juce::String (v); };
    tuneBox.formatter = signedFormat;
    fineBox.formatter = signedFormat;
    gainBox.formatter = [] (int v) { return (v > 0 ? "+" + juce::String (v) : juce::String (v)) + " DB"; };
    gainBox.onValueChange = [this] (int v) { edit ([this, v] { engine.setGainDb (waveform.getChannel(), v); }, gainUndoId); };
    tuneBox.onValueChange = [this] (int) { setTuneFromBoxes(); };
    fineBox.onValueChange = [this] (int) { setTuneFromBoxes(); };

    // The sample's tempo: typed, or DETECT; REPITCH fits it to the song tempo
    bpmBox.formatter = [] (int v) { return v <= 0 ? juce::String ("---") : juce::String (v / 10.0, 1); };
    bpmBox.parser = [] (const juce::String& s) { return juce::roundToInt (s.getDoubleValue() * 10.0); };
    bpmBox.onValueChange = [this] (int v) { edit ([this, v] { engine.setSampleBpm (waveform.getChannel(), v / 10.0); }, bpmUndoId); };
    detectButton.onClick  = [this] { edit ([this] { engine.detectSampleBpm (waveform.getChannel()); }); };
    saveButton.onClick    = [this] { saveSample(); };
    saveButton.setTooltip ("Save the part between the start and end markers as a WAV file");
    repitchButton.onClick = [this] { edit ([this] { engine.repitchToTempo (waveform.getChannel()); }); };

    for (auto* b : { &tuneBox, &fineBox, &gainBox, &bpmBox })
        addAndMakeVisible (b);

    addAndMakeVisible (tempoBox);
    tuneBox.setLabelWidth (50);
    fineBox.setLabelWidth (50);
    gainBox.setLabelWidth (50);
    bpmBox.setLabelWidth (42);
    tempoBox.setLabelWidth (52);

    setWantsKeyboardFocus (true);
    engine.addChangeListener (this);
    updateInfo();
}

SliceEditor::~SliceEditor()
{
    engine.removeChangeListener (this);
}

void SliceEditor::setChannel (int channel)
{
    waveform.setChannel (channel);
    updateInfo();
}

void SliceEditor::updateScrollBar()
{
    scrollBar.setRangeLimits (0.0, juce::jmax (1, waveform.getLength()), juce::dontSendNotification);
    scrollBar.setCurrentRange (waveform.getViewStart(), waveform.getViewLength(), juce::dontSendNotification);
}

void SliceEditor::scrollBarMoved (juce::ScrollBar*, double newRangeStart)
{
    waveform.setViewStart (newRangeStart);
}

void SliceEditor::setTuneFromBoxes()
{
    edit ([this] { engine.setTuneCents (waveform.getChannel(), tuneBox.getValue() * 100 + fineBox.getValue()); }, tuneUndoId);
}

void SliceEditor::edit (const std::function<void()>& change, int mergeId)
{
    undoHistory.perform (waveform.getChannel(), change, mergeId);
    updateUndoButtons();
}

void SliceEditor::undo()
{
    undoHistory.undo (waveform.getChannel());
    updateUndoButtons();
}

void SliceEditor::redo()
{
    undoHistory.redo (waveform.getChannel());
    updateUndoButtons();
}

void SliceEditor::clearUndoHistory()
{
    undoHistory.clear();
    updateUndoButtons();
}

void SliceEditor::updateUndoButtons()
{
    undoButton.setEnabled (undoHistory.canUndo (waveform.getChannel()));
    redoButton.setEnabled (undoHistory.canRedo (waveform.getChannel()));
}

void SliceEditor::showMenu()
{
    const int ch = waveform.getChannel();
    const bool hasSample = waveform.getLength() > 0;
    juce::PopupMenu m;
    m.addItem ("Undo          Cmd+Z", undoHistory.canUndo (ch), false, [this] { undo(); });
    m.addItem ("Redo    Cmd+Shift+Z", undoHistory.canRedo (ch), false, [this] { redo(); });
    m.addSeparator();
    m.addItem ("Auto slice", hasSample, false, [this] { autoButton.triggerClick(); });
    m.addItem ("Clear slices", hasSample, false, [this] { clearButton.triggerClick(); });
    m.addItem ("Detect BPM", hasSample, false, [this] { detectButton.triggerClick(); });
    m.addItem ("Repitch to song tempo", hasSample, false, [this] { repitchButton.triggerClick(); });
    m.addItem ("Reset tune", hasSample && engine.getTuneCents (ch) != 0, false,
               [this] { edit ([this] { engine.setTuneCents (waveform.getChannel(), 0); }); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&waveform).withMousePosition());
}

void SliceEditor::updateInfo()
{
    const int channel = waveform.getChannel();
    const int bits = engine.getCrushBits (channel);
    crushBox.setValue (bits == 12 ? 1 : bits == 8 ? 2 : 0, juce::dontSendNotification);

    // Tune split into semitones + cents of the same sign (-437 = -4 st -37 ct)
    const int cents = engine.getTuneCents (channel);
    gainBox.setValue (engine.getGainDb (channel), juce::dontSendNotification);
    tuneBox.setValue (cents / 100, juce::dontSendNotification);
    fineBox.setValue (cents % 100, juce::dontSendNotification);

    const double sampleBpm = engine.getSampleBpm (channel);
    bpmBox.setValue (juce::roundToInt (sampleBpm * 10.0), juce::dontSendNotification);

    // What the tune makes of the sample's tempo, next to the song tempo
    auto text = juce::String (engine.getBpm(), 1) + " BPM";

    if (sampleBpm > 0.0)
        text << "   ORIGINAL TEMPO " << juce::String (sampleBpm, 1) << " BPM";

    tempoBox.setText (text + "   TUNE " + (cents > 0 ? "+" : "") + juce::String (cents / 100.0, 2) + " ST");

    skButton.setToggleState (engine.isSliceKeys (channel), juce::dontSendNotification);
    updateUndoButtons();

    const auto n = static_cast<int> (engine.getSlices (waveform.getChannel()).size());
    infoBox.setText ("TRACK " + juce::String (waveform.getChannel() + 1).paddedLeft ('0', 2) + "  " + juce::String (n) + (n == 1 ? " SLICE" : " SLICES") + "  CC20: C14 00.." + hex2 (n - 1)
                     + "  DBLCLICK ADD/DEL  DRAG MOVE  CLICK PLAY  S/E START/END");
}

void SliceEditor::paint (juce::Graphics& g)
{
    g.fillAll (Palette::panel);
}

// Writes the trimmed part (start..end markers) of the channel's sample to a 24-bit WAV.
void SliceEditor::saveSample()
{
    const int ch = waveform.getChannel();
    auto buffer = engine.getSampleBuffer (ch);

    if (buffer == nullptr || buffer->getNumSamples() == 0)
        return;

    const int start = juce::jlimit (0, buffer->getNumSamples(), engine.getSampleStart (ch));
    const int end = juce::jlimit (start, buffer->getNumSamples(), engine.getSampleEnd (ch));

    if (end - start < 1)
        return;

    const double sr = engine.getSampleRate (ch);
    auto folder = engine.getRecorder().getFolder().getChildFile ("Samples");
    folder.createDirectory();

    auto name = juce::File::createLegalFileName (engine.getSampleName (ch).trim());

    if (name.isEmpty())
        name = "sample";

    chooser = std::make_shared<juce::FileChooser> ("Save sample", folder.getNonexistentChildFile (name, ".wav"), "*.wav");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [buffer, start, end, sr] (const juce::FileChooser& fc)
    {
        auto file = fc.getResult();

        if (file == juce::File())
            return;

        file = file.withFileExtension ("wav");
        file.deleteFile();
        std::unique_ptr<juce::OutputStream> out (file.createOutputStream());
        std::unique_ptr<juce::AudioFormatWriter> writer;

        if (out != nullptr)
            writer = juce::WavAudioFormat().createWriterFor (out, juce::AudioFormatWriterOptions{}
                                                                      .withSampleRate (sr)
                                                                      .withNumChannels (buffer->getNumChannels())
                                                                      .withBitsPerSample (24));
        if (writer == nullptr)
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Save sample",
                                                    "Can't write " + file.getFullPathName());
            return;
        }

        writer->writeFromAudioSampleBuffer (*buffer, start, end - start);
    });
}

void SliceEditor::resized()
{
    auto r = getLocalBounds();
    auto bar = r.removeFromTop (30).reduced (0, 1);

    autoButton.setBounds (bar.removeFromLeft (120).reduced (1, 0));
    countBox.setBounds (bar.removeFromLeft (170).reduced (1, 0));
    clearButton.setBounds (bar.removeFromLeft (130).reduced (1, 0));
    crushBox.setBounds (bar.removeFromLeft (150).reduced (1, 0));
    infoBox.setBounds (bar.reduced (1, 0));

    auto bar2 = r.removeFromTop (30).reduced (0, 1);
    tuneBox.setBounds (bar2.removeFromLeft (140).reduced (1, 0));
    fineBox.setBounds (bar2.removeFromLeft (140).reduced (1, 0));
    gainBox.setBounds (bar2.removeFromLeft (150).reduced (1, 0));
    bpmBox.setBounds (bar2.removeFromLeft (150).reduced (1, 0));
    detectButton.setBounds (bar2.removeFromLeft (80).reduced (1, 0));
    repitchButton.setBounds (bar2.removeFromLeft (90).reduced (1, 0));
    saveButton.setBounds (bar2.removeFromRight (130).reduced (1, 0));
    tempoBox.setBounds (bar2.reduced (1, 0));

    // Bottom bar: zoom - / + / ALL and the scroll bar
    auto bottom = r.removeFromBottom (28).withTrimmedTop (2);
    zoomOutButton.setBounds (bottom.removeFromLeft (40).reduced (1, 0));
    zoomInButton.setBounds (bottom.removeFromLeft (40).reduced (1, 0));
    zoomAllButton.setBounds (bottom.removeFromLeft (56).reduced (1, 0));
    redoButton.setBounds (bottom.removeFromRight (64).reduced (1, 0));
    undoButton.setBounds (bottom.removeFromRight (64).reduced (1, 0));
    scrollBar.setBounds (bottom.reduced (2, 3));

    auto keyRow = r.removeFromBottom (90).reduced (2, 2);
    skButton.setBounds (keyRow.removeFromRight (260).withTrimmedLeft (4));
    bigKey.setBounds (keyRow);
    waveform.setBounds (r.withTrimmedTop (2));
}

void SliceEditor::BigKey::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const juce::Colour blue { down ? 0xff1f4fc0 : 0xff3a7bff };

    g.setColour (blue);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (blue.brighter (down ? 0.2f : 0.5f));
    g.drawRoundedRectangle (r.reduced (1.5f), 10.0f, 3.0f);
    g.setColour (juce::Colours::white);
    g.setFont (trackerFont (juce::jmin (32.0f, r.getHeight() * 0.4f)));
    g.drawText ("PLAY SAMPLE", getLocalBounds().translated (0, down ? 2 : 0), juce::Justification::centred);
}

void SliceEditor::SkButton::paintButton (juce::Graphics& g, bool isOver, bool isDown)
{
    auto r = getLocalBounds().toFloat();
    const bool on = getToggleState();
    juce::Colour base = on ? juce::Colour (0xff3a7bff) : juce::Colour (0xff3a3a44);

    if (isDown)  base = base.darker (0.2f);
    else if (isOver)  base = base.brighter (0.15f);

    g.setColour (base);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (base.brighter (0.5f));
    g.drawRoundedRectangle (r.reduced (1.5f), 10.0f, 3.0f);

    g.setColour (on ? juce::Colours::white : juce::Colours::white.withAlpha (0.6f));
    auto area = getLocalBounds().reduced (6, 4);
    g.setFont (trackerFont (juce::jmin (36.0f, r.getHeight() * 0.45f)));
    g.drawText ("SK", area.removeFromTop (static_cast<int> (r.getHeight() * 0.58f)), juce::Justification::centredBottom);
    g.setFont (trackerFont (juce::jmin (16.0f, r.getHeight() * 0.18f)));
    g.drawText ("(slice to keyboard note)", area, juce::Justification::centredTop);
}

bool SliceEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        if (onClose)
            onClose();

        return true;
    }

    if (key.getModifiers().isCommandDown() && ! key.getModifiers().isShiftDown()
        && (key.getKeyCode() == 'K' || key.getKeyCode() == 'k'))
    {
        const auto ch = waveform.getChannel();
        edit ([this, ch] { engine.setSliceKeys (ch, ! engine.isSliceKeys (ch)); });
        skButton.setToggleState (engine.isSliceKeys (ch), juce::dontSendNotification);
        return true;
    }

    // Cmd+Z undo, Cmd+Shift+Z (or Cmd+Y) redo: this track's slice screen edits
    if (key.getModifiers().isCommandDown() && key.getKeyCode() == 'Z')
    {
        if (key.getModifiers().isShiftDown())  redo();
        else                                   undo();

        return true;
    }

    if (key.getModifiers().isCommandDown() && key.getKeyCode() == 'Y')   { redo(); return true; }

    const auto c = key.getTextCharacter();

    if (c == '+' || c == '=')  { waveform.zoom (0.5);  return true; }
    if (c == '-' || c == '_')  { waveform.zoom (2.0);  return true; }
    if (c == '0')              { waveform.zoomAll();   return true; }

    if (key == juce::KeyPress::spaceKey)
    {
        if (engine.isPlaying())  engine.stop();
        else                     engine.play (0);

        return true;
    }

    // Piano keys audition the track like in the pattern (slice keys tracks play slices)
    return onNoteKey != nullptr && onNoteKey (key);
}

bool SliceEditor::keyStateChanged (bool)
{
    if (onNoteKeyRelease)
        onNoteKeyRelease (false);

    return false;
}

void SliceEditor::focusLost (FocusChangeType)
{
    if (onNoteKeyRelease)
        onNoteKeyRelease (true);
}

} // namespace lt
