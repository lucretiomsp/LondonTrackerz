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
    constexpr float clickMarkerFadePerTick = 1.0f / 12.0f;   // ~400 ms at 30 Hz
}

//==============================================================================
SliceWaveform::SliceWaveform (TrackerEngine& e) : engine (e)
{
    engine.addChangeListener (this);
    setOpaque (true);
    lastBuffer = engine.getSampleBuffer (channel).get();
    viewLength = juce::jmax (1, getLength());
}

void SliceWaveform::setChannel (int newChannel)
{
    if (newChannel == channel)
        return;

    if (auditioningSlice >= 0)
        engine.stopAuditionFrom (channel);

    channel = newChannel;
    hoverSlice = draggingSlice = auditioningSlice = clickMarkerSample = -1;
    clickMarkerAlpha = 0.0f;
    stopTimer();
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

    const double anchorProportion = juce::jlimit (0.0, 1.0, (anchorX - r.getX()) / (double) r.getWidth());
    const double anchorSample = viewStart + anchorProportion * viewLength;

    // At most 8 pixels per sample when fully zoomed in
    const double minLength = juce::jmin ((double) len, juce::jmax (8.0, r.getWidth() / 8.0));
    viewLength = juce::jlimit (minLength, (double) len, viewLength * factor);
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
    return (int) juce::jlimit (-100000.0, 100000.0, std::floor (x));
}

int SliceWaveform::xToSample (int x) const
{
    const int len = getLength();
    const double s = viewStart + (x - getWaveArea().getX()) * samplesPerPixel();
    return juce::jlimit (0, juce::jmax (0, len - 1), (int) std::round (s));
}

int SliceWaveform::findLineNear (int x, int tolerance) const
{
    const auto& s = engine.getSlices (channel);
    int best = -1, bestDist = tolerance + 1;

    for (int i = 1; i < (int) s.size(); ++i)
    {
        const int d = std::abs (sampleToX (s[(size_t) i]) - x);

        if (d < bestDist)  { bestDist = d; best = i; }
    }

    return best;
}

int SliceWaveform::findSliceAt (int x) const
{
    const auto& s = engine.getSlices (channel);
    const int pos = xToSample (x);
    int index = 0;

    for (int i = 0; i < (int) s.size(); ++i)
        if (s[(size_t) i] <= pos)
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
    peaks.resize ((size_t) r.getWidth());

    for (int x = 0; x < r.getWidth(); ++x)
    {
        const int s0 = juce::jlimit (0, len - 1, (int) (viewStart + x * spp));
        const int s1 = juce::jlimit (s0 + 1, len, (int) (viewStart + (x + 1) * spp));
        float lo = 1.0f, hi = -1.0f;

        for (int ch = 0; ch < buffer->getNumChannels(); ++ch)
        {
            auto range = juce::FloatVectorOperations::findMinAndMax (buffer->getReadPointer (ch, s0), juce::jmin (s1, len) - s0);
            lo = juce::jmin (lo, range.getStart());
            hi = juce::jmax (hi, range.getEnd());
        }

        peaks[(size_t) x] = { lo, hi };
    }
}

void SliceWaveform::paint (juce::Graphics& g)
{
    g.fillAll (Palette::patternBg);
    drawAmigaBevel (g, getLocalBounds(), true);

    if (peaksDirty)
        rebuildPeaks();

    auto r = getWaveArea();
    const float mid = (float) r.getCentreY();
    const float halfH = (float) r.getHeight() * 0.48f;
    const auto& slices = engine.getSlices (channel);
    const int len = getLength();

    // Alternate slice shading + hover
    for (int i = 0; i < (int) slices.size(); ++i)
    {
        const int x0 = sampleToX (slices[(size_t) i]);
        const int x1 = i + 1 < (int) slices.size() ? sampleToX (slices[(size_t) i + 1]) : r.getRight();

        if (i % 2 == 1 || i == auditioningSlice)
        {
            g.setColour (i == auditioningSlice ? sliceLine.withAlpha (0.18f) : sliceShade);
            g.fillRect (x0, r.getY(), x1 - x0, r.getHeight());
        }
    }

    g.setColour (waveCentre);
    g.fillRect (r.getX(), (int) mid, r.getWidth(), 1);

    g.setColour (waveColour);

    if (auto buffer = engine.getSampleBuffer (channel); buffer != nullptr && samplesPerPixel() < 1.0)
    {
        // Zoomed in past one sample per pixel: draw the actual (interpolated) curve
        const auto* data = buffer->getReadPointer (0);
        juce::Path p;

        for (int x = 0; x < r.getWidth(); ++x)
        {
            const double pos = viewStart + x * samplesPerPixel();
            const int i0 = juce::jlimit (0, len - 1, (int) pos);
            const int i1 = juce::jmin (i0 + 1, len - 1);
            const float v = data[i0] + (float) (pos - i0) * (data[i1] - data[i0]);
            const float y = mid - v * halfH;

            if (x == 0) p.startNewSubPath ((float) r.getX(), y);
            else        p.lineTo ((float) (r.getX() + x), y);
        }

        g.strokePath (p, juce::PathStrokeType (1.5f));

        // Individual samples once they're far enough apart
        if (samplesPerPixel() < 0.25)
            for (int s = (int) viewStart; s <= juce::jmin (len - 1, (int) (viewStart + viewLength) + 1); ++s)
                g.fillRect ((float) sampleToX (s) - 1.5f, mid - data[s] * halfH - 1.5f, 3.0f, 3.0f);
    }
    else
    {
        for (int x = 0; x < (int) peaks.size(); ++x)
        {
            const auto [lo, hi] = peaks[(size_t) x];
            const float y0 = mid - hi * halfH, y1 = mid - lo * halfH;
            g.fillRect ((float) (r.getX() + x), y0, 1.0f, juce::jmax (1.0f, y1 - y0));
        }
    }

    // Slice lines + numbers (hex, as typed in the pattern: C14 xx)
    g.setFont (trackerFont (12.0f));

    for (int i = 0; i < (int) slices.size(); ++i)
    {
        const int x = sampleToX (slices[(size_t) i]);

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

    if (len == 0)
    {
        g.setColour (Palette::valueText);
        g.drawText ("NO SAMPLE LOADED", r, juce::Justification::centred);
    }
}

//==============================================================================
void SliceWaveform::mouseMove (const juce::MouseEvent& e)
{
    const int h = findLineNear (e.x, 4);

    if (h != hoverSlice)
    {
        hoverSlice = h;
        setMouseCursor (h > 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void SliceWaveform::mouseDown (const juce::MouseEvent& e)
{
    if (getLength() == 0)
        return;

    draggingSlice = findLineNear (e.x, 4);

    if (draggingSlice < 0 && e.getNumberOfClicks() == 1)
    {
        auditioningSlice = findSliceAt (e.x);
        clickMarkerSample = juce::jlimit (0, getLength() - 1, xToSample (e.x));
        clickMarkerAlpha = 1.0f;
        stopTimer();
        engine.auditionFrom (channel, clickMarkerSample);   // play from the click
        repaint();
    }
}

void SliceWaveform::mouseDrag (const juce::MouseEvent& e)
{
    if (draggingSlice <= 0)
        return;

    auto s = engine.getSlices (channel);

    if (draggingSlice >= (int) s.size())
        return;

    // Keep the line between its neighbours
    const int lo = s[(size_t) draggingSlice - 1] + 1;
    const int hi = draggingSlice + 1 < (int) s.size() ? s[(size_t) draggingSlice + 1] - 1 : getLength() - 1;
    s[(size_t) draggingSlice] = juce::jlimit (lo, juce::jmax (lo, hi), xToSample (e.x));
    engine.setSlices (channel, s);
}

void SliceWaveform::mouseUp (const juce::MouseEvent&)
{
    if (auditioningSlice >= 0)
    {
        engine.stopAuditionFrom (channel);
        auditioningSlice = -1;
        startTimerHz (30);   // fade the click marker out
        repaint();
    }

    draggingSlice = -1;
}

void SliceWaveform::timerCallback()
{
    clickMarkerAlpha -= clickMarkerFadePerTick;

    if (clickMarkerAlpha <= 0.0f)
    {
        clickMarkerAlpha = 0.0f;
        clickMarkerSample = -1;
        stopTimer();
    }

    repaint();
}

void SliceWaveform::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (getLength() == 0)
        return;

    auto s = engine.getSlices (channel);
    const int line = findLineNear (e.x, 5);

    if (line > 0)
    {
        s.erase (s.begin() + line);     // double-click on a line: delete it
        hoverSlice = -1;
    }
    else if ((int) s.size() < SlicerSamplerPlugin::maxSlices)
    {
        s.push_back (xToSample (e.x));  // elsewhere: add a slice
    }

    engine.setSlices (channel, s);
}

//==============================================================================
SliceEditor::SliceEditor (TrackerEngine& e)
    : engine (e), waveform (e)
{
    for (auto* b : { &autoButton, &clearButton })
    {
        b->setWantsKeyboardFocus (false);
        b->setMouseClickGrabsKeyboardFocus (false);
        addAndMakeVisible (b);
    }

    addAndMakeVisible (countBox);
    addAndMakeVisible (infoBox);
    addAndMakeVisible (waveform);

    for (auto* b : { &zoomOutButton, &zoomInButton, &zoomAllButton })
    {
        b->setWantsKeyboardFocus (false);
        b->setMouseClickGrabsKeyboardFocus (false);
        addAndMakeVisible (b);
    }

    zoomInButton.onClick  = [this] { waveform.zoom (0.5); };
    zoomOutButton.onClick = [this] { waveform.zoom (2.0); };
    zoomAllButton.onClick = [this] { waveform.zoomAll(); };
    zoomInButton.setRepeatSpeed (400, 80);
    zoomOutButton.setRepeatSpeed (400, 80);

    scrollBar.setAutoHide (false);
    scrollBar.setColour (juce::ScrollBar::thumbColourId, Palette::panel);
    scrollBar.setColour (juce::ScrollBar::trackColourId, Palette::patternBg);
    scrollBar.addListener (this);
    addAndMakeVisible (scrollBar);

    waveform.onViewChanged = [this] { updateScrollBar(); };
    updateScrollBar();

    autoButton.onClick  = [this] { engine.autoSlice (waveform.getChannel(), countBox.getValue()); };
    clearButton.onClick = [this] { engine.setSlices (waveform.getChannel(), { 0 }); };

    crushBox.formatter = [] (int v) { return v == 1 ? juce::String ("12") : v == 2 ? juce::String ("8") : juce::String ("OFF"); };
    crushBox.parser = [] (const juce::String& s) { const int b = s.getIntValue(); return b == 12 ? 1 : b == 8 ? 2 : 0; };
    crushBox.onValueChange = [this] (int v) { engine.setCrushBits (waveform.getChannel(), v == 1 ? 12 : v == 2 ? 8 : 0); };
    addAndMakeVisible (crushBox);

    countBox.setLabelWidth (64);
    crushBox.setLabelWidth (60);
    infoBox.setLabelWidth (52);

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

void SliceEditor::updateInfo()
{
    const int bits = engine.getCrushBits (waveform.getChannel());
    crushBox.setValue (bits == 12 ? 1 : bits == 8 ? 2 : 0, juce::dontSendNotification);

    const auto n = (int) engine.getSlices (waveform.getChannel()).size();
    infoBox.setText ("TRACK " + juce::String (waveform.getChannel() + 1).paddedLeft ('0', 2) + "  " + juce::String (n) + (n == 1 ? " SLICE" : " SLICES") + "  CC20: C14 00.." + hex2 (n - 1)
                     + "  DBLCLICK ADD/DEL  DRAG MOVE  CLICK PLAY");
}

void SliceEditor::paint (juce::Graphics& g)
{
    g.fillAll (Palette::panel);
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

    // Bottom bar: zoom - / + / ALL and the scroll bar
    auto bottom = r.removeFromBottom (28).withTrimmedTop (2);
    zoomOutButton.setBounds (bottom.removeFromLeft (40).reduced (1, 0));
    zoomInButton.setBounds (bottom.removeFromLeft (40).reduced (1, 0));
    zoomAllButton.setBounds (bottom.removeFromLeft (56).reduced (1, 0));
    scrollBar.setBounds (bottom.reduced (2, 3));

    waveform.setBounds (r.withTrimmedTop (2));
}

bool SliceEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        if (onClose)
            onClose();

        return true;
    }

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

    return false;
}

} // namespace lt
