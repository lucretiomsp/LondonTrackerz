#include "MixerView.h"

namespace lt
{

namespace
{
    constexpr int capHeight = 26;
    constexpr int panCapWidth = 12;
    constexpr float panSnap = 0.04f;   // this close to the centre = centre
    constexpr float meterFloorDb = -60.0f;
    constexpr int peakHoldTicks = 30;   // ~1 s at 30 Hz

    juce::String formatDb (float dB)
    {
        if (dB <= -99.0f)
            return "-INF";

        const float rounded = std::round (dB * 10.0f) / 10.0f;

        if (rounded == 0.0f)
            return "0.0 DB";   // (not "-0.0")

        return (rounded > 0.0f ? "+" : "") + juce::String (rounded, 1) + " DB";
    }

    juce::String formatPan (float pan)
    {
        const int v = juce::roundToInt (pan * 100.0f);
        return v == 0 ? juce::String ("C") : (v < 0 ? "L" : "R") + juce::String (std::abs (v));
    }
}

//==============================================================================
MixerView::MixerView (TrackerEngine& e)  : engine (e)
{
    setWantsKeyboardFocus (true);
    engine.addChangeListener (this);

    for (auto& s : meterDb)  s.fill (meterFloorDb);
    for (auto& s : peakDb)   s.fill (meterFloorDb);
}

MixerView::~MixerView()
{
    engine.removeChangeListener (this);
}

float MixerView::gainToPos (float dB)   { return te::decibelsToVolumeFaderPosition (dB); }
float MixerView::posToGain (float pos)  { return te::volumeFaderPositionToDB (juce::jlimit (0.0f, 1.0f, pos)); }

float MixerView::getGain (int strip) const
{
    return strip == master ? engine.getMasterGainDb() : engine.getChannelGainDb (strip);
}

void MixerView::setGain (int strip, float dB)
{
    if (dB < -99.0f)
        dB = TrackerEngine::minGainDb;   // -INF

    if (strip == master)
        engine.setMasterGainDb (dB);
    else
        engine.setChannelGainDb (strip, dB);
}

void MixerView::setSelectedTrack (int track)
{
    track = juce::jlimit (0, TrackerEngine::numChannels - 1, track);

    if (track != selectedTrack)
    {
        selectedTrack = track;
        repaint();
    }
}

void MixerView::visibilityChanged()
{
    if (isVisible())
        startTimerHz (30);
    else
        stopTimer();
}

//==============================================================================
void MixerView::resized()
{
    auto area = getLocalBounds().reduced (2);

    // INPUT row along the bottom
    inputRow = area.removeFromBottom (40);
    area.removeFromBottom (4);
    {
        auto r = inputRow.reduced (4, 6);
        inputLabel = r.removeFromLeft (70);
        r.removeFromLeft (6);
        inputValue = r.removeFromRight (80);
        r.removeFromRight (6);
        inputSlider = r.removeFromRight (juce::jlimit (120, 260, r.getWidth() / 3));
        r.removeFromRight (10);
        inputMeter = r;
    }

    constexpr int masterGap = 8;
    const int stripW = (area.getWidth() - masterGap) / numStrips;

    for (int i = 0; i < numStrips; ++i)
    {
        if (i == master)
            area.removeFromLeft (masterGap);

        auto& s = strips[static_cast<size_t> (i)];
        s.bounds = i == master ? area : area.removeFromLeft (stripW);

        auto r = s.bounds.reduced (4);
        s.name = r.removeFromTop (38);
        r.removeFromTop (5);
        s.pan = r.removeFromTop (20);
        s.panValue = s.pan.removeFromRight (34);
        s.pan.removeFromRight (4);
        r.removeFromTop (6);
        s.fxButton = r.removeFromTop (22);
        r.removeFromTop (3);

        for (auto& slot : s.slots)
        {
            slot = r.removeFromTop (17);
            r.removeFromTop (1);
        }

        r.removeFromTop (8);

        auto buttons = r.removeFromBottom (24);
        s.mute = buttons.removeFromLeft (buttons.getWidth() / 2).reduced (1, 0);
        s.solo = buttons.reduced (1, 0);
        r.removeFromBottom (5);
        s.value = r.removeFromBottom (18);
        r.removeFromBottom (5);

        // fader | dB scale | meter
        s.meter = r.removeFromRight (juce::jlimit (12, 22, r.getWidth() / 6)).reduced (0, capHeight / 2);
        s.fader = r.removeFromLeft (r.getWidth() / 2);
    }
}

juce::Rectangle<int> MixerView::faderTrack (int strip) const
{
    // the range the cap's centre travels: same vertical range as the meter, so the scale fits both
    const auto& s = getStrip (strip);
    return s.fader.reduced (0, capHeight / 2);
}

juce::Rectangle<int> MixerView::faderCap (int strip) const
{
    const auto track = faderTrack (strip);
    const int y = track.getBottom() - juce::roundToInt (gainToPos (getGain (strip)) * static_cast<float> (track.getHeight()));
    return { track.getX() + 3, y - capHeight / 2, track.getWidth() - 6, capHeight };
}

juce::Rectangle<int> MixerView::panTrack (int strip) const
{
    // the range the cap's centre travels
    return getStrip (strip).pan.reduced (panCapWidth / 2, 0);
}

juce::Rectangle<int> MixerView::panCap (int strip) const
{
    const auto track = panTrack (strip);
    const int x = track.getX() + juce::roundToInt ((engine.getChannelPan (strip) + 1.0f) * 0.5f * static_cast<float> (track.getWidth()));
    return { x - panCapWidth / 2, track.getY(), panCapWidth, track.getHeight() };
}

int MixerView::stripAt (juce::Point<int> p) const
{
    for (int i = 0; i < numStrips; ++i)
        if (strips[static_cast<size_t> (i)].bounds.contains (p))
            return i;

    return -1;
}

//==============================================================================
void MixerView::paint (juce::Graphics& g)
{
    g.fillAll (Palette::panel);

    for (int i = 0; i < numStrips; ++i)
        paintStrip (g, i);

    paintInput (g);
}

void MixerView::paintInput (juce::Graphics& g)
{
    auto& in = engine.getInput();

    g.setColour (Palette::bevelDark.withAlpha (0.25f));
    g.fillRect (inputRow);
    drawAmigaBevel (g, inputRow, false, 1);

    g.setColour (Palette::panelTextHi);
    g.setFont (trackerFont (14.0f));
    g.drawText ("INPUT", inputLabel, juce::Justification::centredLeft, false);

    // horizontal L/R meter, -60..+6 dB
    g.setColour (Palette::valueBg);
    g.fillRect (inputMeter);
    drawAmigaBevel (g, inputMeter, true, 1);

    const auto inner = inputMeter.reduced (2);
    const int barH = juce::jmax (2, (inner.getHeight() - 1) / 2);
    auto xFor = [&] (float dB) { return inner.getX() + juce::roundToInt (juce::jlimit (0.0f, 1.0f, (dB + 60.0f) / 66.0f) * static_cast<float> (inner.getWidth())); };
    const int xWarn = xFor (-6.0f), xZero = xFor (0.0f);

    for (int side = 0; side < 2; ++side)
    {
        const int y = inner.getY() + side * (barH + 1);
        const int right = xFor (inputDb[static_cast<size_t> (side)]);
        auto band = [&] (int from, int to, juce::Colour c)
        {
            const int b = std::min (to, right);

            if (b > from)
            {
                g.setColour (c);
                g.fillRect (from, y, b - from, barH);
            }
        };

        band (inner.getX(), xWarn, Palette::scopeTrace);
        band (xWarn, xZero, Palette::accent);
        band (xZero, inner.getRight(), Palette::scopeClip);

        const float peak = inputPeakDb[static_cast<size_t> (side)];

        if (peak > -60.0f)
        {
            g.setColour (peak > 0.0f ? Palette::scopeClip : Palette::valueText);
            g.fillRect (xFor (peak), y, 1, barH);
        }
    }

    // gain slider
    g.setColour (Palette::valueBg);
    g.fillRect (inputSlider);
    drawAmigaBevel (g, inputSlider, true, 1);
    const float pos = (in.getGainDb() - inputMinDb) / (inputMaxDb - inputMinDb);
    const int capX = inputSlider.getX() + 3 + juce::roundToInt (pos * static_cast<float> (inputSlider.getWidth() - 12));
    auto cap = juce::Rectangle<int> (capX, inputSlider.getY() + 2, 6, inputSlider.getHeight() - 4);
    g.setColour (Palette::panel);
    g.fillRect (cap);
    drawAmigaBevel (g, cap, false, 1);

    g.setColour (Palette::valueBg);
    g.fillRect (inputValue);
    drawAmigaBevel (g, inputValue, true, 1);
    g.setColour (Palette::valueText);
    g.setFont (trackerFont (12.0f));
    g.drawText (formatDb (in.getGainDb()), inputValue, juce::Justification::centred, false);
}

void MixerView::setInputGainFromX (int x)
{
    const float pos = static_cast<float> (x - inputSlider.getX() - 6) / static_cast<float> (juce::jmax (1, inputSlider.getWidth() - 12));
    float dB = inputMinDb + juce::jlimit (0.0f, 1.0f, pos) * (inputMaxDb - inputMinDb);

    if (std::abs (dB) < 0.6f)
        dB = 0.0f;   // snap to unity

    engine.getInput().setGainDb (dB);
    repaint (inputSlider.getUnion (inputValue));
}

void MixerView::paintStrip (juce::Graphics& g, int i)
{
    const auto& s = strips[static_cast<size_t> (i)];
    const bool isMaster = i == master;
    const bool selected = ! isMaster && i == selectedTrack;
    const bool midiOut = ! isMaster && engine.getMode (i) == TrackerEngine::Mode::midiOut;
    const bool silent = ! isMaster && ! engine.isAudible (i);

    drawPanel (g, s.bounds);

    // --- name
    if (selected || isMaster)
    {
        g.setColour (Palette::bevelDark);
        g.fillRect (s.name);
    }

    drawAmigaBevel (g, s.name, selected || isMaster, 1);
    auto textColour = selected || isMaster ? Palette::panelTextHi : Palette::panelText;

    if (silent)
        textColour = textColour.withMultipliedAlpha (0.4f);

    g.setColour (isMaster ? Palette::accent : textColour);
    auto name = s.name.reduced (5, 3);
    g.setFont (trackerFont (15.0f));
    g.drawText (isMaster ? juce::String ("MASTER") : "TRACK " + juce::String (i + 1).paddedLeft ('0', 2),
                name.removeFromTop (name.getHeight() / 2), juce::Justification::centredLeft, true);
    g.setColour (textColour);
    g.setFont (trackerFont (11.0f, false));
    g.drawText (isMaster ? juce::String ("STEREO OUT") : engine.describeChannel (i).toUpperCase(),
                name, juce::Justification::centredLeft, true);

    // --- pan mini fader + value (the master's row stays empty)
    if (! isMaster)
    {
        const auto track = panTrack (i);
        const auto cap = panCap (i);
        const float panAlpha = midiOut ? 0.35f : 1.0f;
        const int cx = track.getX() + juce::roundToInt (static_cast<float> (track.getWidth()) * 0.5f);
        const int px = cap.getCentreX();

        // groove, filled from the centre to the cap
        const auto groove = juce::Rectangle<int> (s.pan.getX() + 1, s.pan.getCentreY() - 3, s.pan.getWidth() - 2, 6);
        g.setColour (Palette::valueBg);
        g.fillRect (groove);
        g.setColour (Palette::fxValue.withMultipliedAlpha (panAlpha));
        g.fillRect (juce::Rectangle<int>::leftTopRightBottom (std::min (cx, px), groove.getY() + 1, std::max (cx, px), groove.getBottom() - 1));
        drawAmigaBevel (g, groove, true, 1);

        // centre marks above and below the groove
        g.setColour (Palette::panelText.withMultipliedAlpha (panAlpha));
        g.fillRect (cx, s.pan.getY(), 1, 5);
        g.fillRect (cx, s.pan.getBottom() - 5, 1, 5);

        // rectangular cap, like the gain fader's
        g.setColour (Palette::panel.brighter (0.15f).withMultipliedAlpha (panAlpha));
        g.fillRect (cap);
        drawAmigaBevel (g, cap, drag == Drag::pan && dragStrip == i, 2);
        g.setColour (Palette::panelText.withMultipliedAlpha (panAlpha));
        g.fillRect (px - 1, cap.getY() + 4, 2, cap.getHeight() - 8);

        g.setColour (Palette::valueBg);
        g.fillRect (s.panValue);
        drawAmigaBevel (g, s.panValue, true, 1);
        g.setColour (Palette::valueText.withMultipliedAlpha (midiOut ? 0.4f : 1.0f));
        g.setFont (trackerFont (11.0f));
        g.drawText (formatPan (engine.getChannelPan (i)), s.panValue, juce::Justification::centred, false);
    }

    // --- FX button + slots
    const int numFx = isMaster ? engine.getNumMasterEffects() : engine.getNumEffects (i);
    {
        const bool on = numFx > 0;
        g.setColour (on ? Palette::bevelDark : Palette::panel);
        g.fillRect (s.fxButton);
        drawAmigaBevel (g, s.fxButton, on, 2);
        g.setColour (on ? Palette::panelTextHi : Palette::panelText);
        g.setFont (trackerFont (13.0f));
        g.drawText (numFx > 0 ? "FX " + juce::String (numFx) + "/" + juce::String (TrackerEngine::maxEffects) : juce::String ("FX"),
                    s.fxButton, juce::Justification::centred, false);
    }

    for (int slot = 0; slot < TrackerEngine::maxEffects; ++slot)
    {
        const auto r = s.slots[static_cast<size_t> (slot)];
        auto* fx = isMaster ? engine.getMasterEffect (slot) : engine.getEffect (i, slot);
        const bool bypassed = isMaster ? engine.isMasterEffectBypassed (slot) : engine.isEffectBypassed (i, slot);

        g.setColour (Palette::valueBg);
        g.fillRect (r);
        drawAmigaBevel (g, r, true, 1);

        g.setFont (trackerFont (11.0f));
        auto text = r.reduced (4, 0);
        g.setColour (Palette::rowNumber);
        g.drawText (juce::String (slot + 1), text.removeFromLeft (10), juce::Justification::centredLeft, false);

        if (fx != nullptr)
        {
            g.setColour (bypassed || midiOut ? Palette::emptyText.brighter (0.4f) : Palette::fxCommand);
            g.drawText (fx->getName().toUpperCase() + (bypassed ? " (BYP)" : ""), text, juce::Justification::centredLeft, true);
        }
        else
        {
            g.setColour (Palette::emptyText);
            g.drawText ("--", text, juce::Justification::centredLeft, false);
        }
    }

    // --- fader slot, dB scale, cap
    const auto track = faderTrack (i);
    const float alpha = midiOut ? 0.35f : 1.0f;
    {
        const auto groove = juce::Rectangle<int> (track.getCentreX() - 2, track.getY() - 2, 4, track.getHeight() + 4);
        g.setColour (Palette::valueBg);
        g.fillRect (groove);
        drawAmigaBevel (g, groove.expanded (1), true, 1);

        // scale between the fader and the meter
        const auto scale = juce::Rectangle<int>::leftTopRightBottom (s.fader.getRight(), track.getY(), s.meter.getX() - 2, track.getBottom());
        g.setFont (trackerFont (10.0f, false));

        for (float mark : { 6.0f, 0.0f, -6.0f, -12.0f, -24.0f, -48.0f })
        {
            const int y = track.getBottom() - juce::roundToInt (gainToPos (mark) * static_cast<float> (track.getHeight()));
            g.setColour (mark == 0.0f ? Palette::panelText : Palette::bevelDark);
            g.fillRect (s.fader.getRight() - 6, y, 5, 1);
            g.drawText (mark > 0 ? "+" + juce::String (static_cast<int> (mark)) : juce::String (static_cast<int> (mark)),
                        scale.getX(), y - 6, scale.getWidth(), 12, juce::Justification::centredRight, false);
        }

        const auto cap = faderCap (i);
        g.setColour (Palette::panel.brighter (0.15f).withMultipliedAlpha (alpha));
        g.fillRect (cap);
        drawAmigaBevel (g, cap, drag == Drag::fader && dragStrip == i, 2);
        g.setColour (Palette::panelText.withMultipliedAlpha (alpha));
        g.fillRect (cap.getX() + 4, cap.getCentreY() - 1, cap.getWidth() - 8, 2);
        g.setColour (Palette::bevelDark.withMultipliedAlpha (alpha));
        g.fillRect (cap.getX() + 6, cap.getCentreY() - 6, cap.getWidth() - 12, 1);
        g.fillRect (cap.getX() + 6, cap.getCentreY() + 5, cap.getWidth() - 12, 1);
    }

    // --- meter: two bars (L / R), green -> yellow -> red, with a peak line
    {
        g.setColour (Palette::valueBg);
        g.fillRect (s.meter.expanded (1, 2));
        drawAmigaBevel (g, s.meter.expanded (2, 3), true, 1);

        const auto inner = s.meter;
        const int barW = juce::jmax (2, (inner.getWidth() - 1) / 2);

        auto yFor = [&] (float dB) { return inner.getBottom() - juce::roundToInt (gainToPos (juce::jlimit (meterFloorDb, 6.0f, dB)) * static_cast<float> (inner.getHeight())); };
        const int yZero = yFor (0.0f), yWarn = yFor (-6.0f);

        for (int side = 0; side < 2; ++side)
        {
            const int x = inner.getX() + side * (barW + 1);
            const float level = meterDb[static_cast<size_t> (i)][static_cast<size_t> (side)];

            if (level > meterFloorDb)
            {
                const int top = yFor (level);
                auto fillBand = [&] (int from, int to, juce::Colour c)   // from > to (screen y)
                {
                    const int a = std::max (top, to), b = from;

                    if (b > a)
                    {
                        g.setColour (c);
                        g.fillRect (x, a, barW, b - a);
                    }
                };

                fillBand (inner.getBottom(), yWarn, Palette::scopeTrace);
                fillBand (yWarn, yZero, Palette::accent);
                fillBand (yZero, inner.getY(), Palette::scopeClip);
            }

            const float peak = peakDb[static_cast<size_t> (i)][static_cast<size_t> (side)];

            if (peak > meterFloorDb)
            {
                g.setColour (peak > 0.0f ? Palette::scopeClip : Palette::valueText);
                g.fillRect (x, yFor (peak), barW, 1);
            }
        }
    }

    // --- gain value
    g.setColour (Palette::valueBg);
    g.fillRect (s.value);
    drawAmigaBevel (g, s.value, true, 1);
    g.setColour (midiOut ? Palette::emptyText.brighter (0.4f) : Palette::valueText);
    g.setFont (trackerFont (12.0f));
    g.drawText (midiOut ? juce::String ("MIDI OUT") : formatDb (getGain (i)), s.value, juce::Justification::centred, false);

    // --- M / S
    if (! isMaster)
    {
        auto toggle = [&] (juce::Rectangle<int> r, const char* text, bool on, juce::Colour onColour)
        {
            g.setColour (on ? onColour : Palette::bevelDark.withAlpha (0.35f));
            g.fillRect (r);
            drawAmigaBevel (g, r, on, 1);
            g.setColour (on ? juce::Colours::black : Palette::panelText);
            g.setFont (trackerFont (14.0f));
            g.drawText (text, r, juce::Justification::centred, false);
        };

        toggle (s.mute, "M", engine.isMuted (i), Palette::muteOn);
        toggle (s.solo, "S", engine.isSoloed (i), Palette::accent);
    }
}

//==============================================================================
void MixerView::timerCallback()
{
    constexpr float fallDbPerTick = 1.5f;   // ~45 dB/s

    // Mute / solo belong to the pattern: redraw when the next pattern starts with its own
    {
        uint32_t muteSolo = 0;

        for (int t = 0; t < TrackerEngine::numChannels; ++t)
            muteSolo |= (engine.isMuted (t) ? 1u << t : 0u) | (engine.isSoloed (t) ? 1u << (t + 16) : 0u);

        if (muteSolo != shownMuteSolo)
        {
            shownMuteSolo = muteSolo;
            repaint();
        }
    }

    {
        const auto lv = engine.getInput().getAndClearLevels();
        bool changed = false;

        for (int side = 0; side < 2; ++side)
        {
            const float level = juce::jmax (-100.0f, side == 0 ? lv.first : lv.second);
            auto& shown = inputDb[static_cast<size_t> (side)];
            auto& peak = inputPeakDb[static_cast<size_t> (side)];
            auto& hold = inputHold[static_cast<size_t> (side)];
            const float newShown = juce::jmax (level, shown - fallDbPerTick * 2.0f, -100.0f);
            float newPeak = peak;

            if (level >= peak)                { newPeak = level; hold = peakHoldTicks; }
            else if (hold > 0)                { --hold; }
            else                              { newPeak = juce::jmax (-100.0f, peak - fallDbPerTick * 0.5f); }

            changed = changed || ! juce::exactlyEqual (newShown, shown) || ! juce::exactlyEqual (newPeak, peak);
            shown = newShown;
            peak = newPeak;
        }

        if (changed)
            repaint (inputMeter.expanded (2));
    }

    for (int i = 0; i < numStrips; ++i)
    {
        const auto levels = engine.getAndClearLevels (i == master ? -1 : i);
        const auto& s = strips[static_cast<size_t> (i)];
        bool changed = false;

        for (int side = 0; side < 2; ++side)
        {
            const float level = juce::jmax (meterFloorDb, side == 0 ? levels.first : levels.second);
            auto& shown = meterDb[static_cast<size_t> (i)][static_cast<size_t> (side)];
            auto& peak = peakDb[static_cast<size_t> (i)][static_cast<size_t> (side)];
            auto& hold = peakHold[static_cast<size_t> (i)][static_cast<size_t> (side)];

            const float newShown = juce::jmax (level, shown - fallDbPerTick, meterFloorDb);
            float newPeak = peak;

            if (level >= peak)                { newPeak = level; hold = peakHoldTicks; }
            else if (hold > 0)                { --hold; }
            else                              { newPeak = juce::jmax (meterFloorDb, peak - fallDbPerTick * 0.5f); }

            changed = changed || ! juce::exactlyEqual (newShown, shown) || ! juce::exactlyEqual (newPeak, peak);
            shown = newShown;
            peak = newPeak;
        }

        if (changed)
            repaint (s.meter.expanded (3, 4));
    }
}

//==============================================================================
void MixerView::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.getPosition();

    if (inputSlider.contains (p) || inputValue.contains (p))
    {
        drag = Drag::inputGain;
        dragStrip = 0;
        setInputGainFromX (p.x);
        return;
    }
    const int i = stripAt (p);

    if (i < 0)
        return;

    const auto& s = strips[static_cast<size_t> (i)];
    const bool isMaster = i == master;

    if (! isMaster && onSelectTrack != nullptr)
        onSelectTrack (i);

    if (s.name.contains (p))
    {
        if (! isMaster && e.mods.isPopupMenu() && onTrackMenu != nullptr)
            onTrackMenu (i);

        return;
    }

    if (! isMaster && (s.pan.contains (p) || s.panValue.contains (p)))
    {
        // Like the gain fader: grab the cap where it is, a click beside it jumps there first
        if (s.pan.contains (p) && ! panCap (i).contains (p))
        {
            const auto track = panTrack (i);
            const float pan = 2.0f * static_cast<float> (p.x - track.getX()) / static_cast<float> (juce::jmax (1, track.getWidth())) - 1.0f;
            engine.setChannelPan (i, std::abs (pan) < panSnap ? 0.0f : pan);
        }

        drag = Drag::pan;
        dragStrip = i;
        dragStartValue = engine.getChannelPan (i);
        repaint (s.pan);
        return;
    }

    if (s.fxButton.contains (p))
    {
        if (onEffectsMenu != nullptr)
            onEffectsMenu (isMaster ? -1 : i, -1, localAreaToGlobal (s.fxButton));

        return;
    }

    for (int slot = 0; slot < TrackerEngine::maxEffects; ++slot)
    {
        if (s.slots[static_cast<size_t> (slot)].contains (p))
        {
            const int track = isMaster ? -1 : i;
            const bool loaded = (isMaster ? engine.getMasterEffect (slot) : engine.getEffect (i, slot)) != nullptr;

            // Click on a loaded effect: open its editor; right-click (or an empty slot): the slot's menu
            if (loaded && ! e.mods.isPopupMenu())
            {
                if (isMaster) engine.showMasterEffectEditor (slot);
                else          engine.showEffectEditor (i, slot);
            }
            else if (onEffectsMenu != nullptr)
            {
                onEffectsMenu (track, slot, localAreaToGlobal (s.slots[static_cast<size_t> (slot)]));
            }

            return;
        }
    }

    if (s.fader.contains (p))
    {
        // Grab the cap where it is; a click elsewhere on the fader jumps the cap there first
        if (! faderCap (i).contains (p))
        {
            const auto track = faderTrack (i);
            setGain (i, posToGain (static_cast<float> (track.getBottom() - p.y) / static_cast<float> (track.getHeight())));
        }

        drag = Drag::fader;
        dragStrip = i;
        dragStartValue = getGain (i);
        repaint (s.fader);
        return;
    }

    if (! isMaster && s.mute.contains (p))
    {
        patternEdit ([this, i] { engine.setMuted (i, ! engine.isMuted (i)); });
        return;
    }

    if (! isMaster && s.solo.contains (p))
    {
        const bool exclusive = e.mods.isCommandDown() || e.mods.isAltDown();

        patternEdit ([this, i, exclusive]
        {
            if (exclusive)
                engine.setSoloExclusive (i);
            else
                engine.setSoloed (i, ! engine.isSoloed (i));
        });
    }
}

void MixerView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragStrip < 0)
        return;

    const float fine = e.mods.isShiftDown() ? 0.15f : 1.0f;

    if (drag == Drag::inputGain)
        setInputGainFromX (e.getPosition().x);
    else if (drag == Drag::fader)
    {
        const auto track = faderTrack (dragStrip);
        const float startPos = gainToPos (dragStartValue);
        setGain (dragStrip, posToGain (startPos - fine * static_cast<float> (e.getDistanceFromDragStartY()) / static_cast<float> (track.getHeight())));
    }
    else if (drag == Drag::pan)
    {
        const float halfWidth = static_cast<float> (juce::jmax (2, panTrack (dragStrip).getWidth())) * 0.5f;
        const float pan = dragStartValue + fine * static_cast<float> (e.getDistanceFromDragStartX()) / halfWidth;
        engine.setChannelPan (dragStrip, ! e.mods.isShiftDown() && std::abs (pan) < panSnap ? 0.0f : pan);
    }
}

void MixerView::mouseUp (const juce::MouseEvent&)
{
    if (drag == Drag::fader && dragStrip >= 0)
        repaint (strips[static_cast<size_t> (dragStrip)].fader);
    else if (drag == Drag::pan && dragStrip >= 0)
        repaint (strips[static_cast<size_t> (dragStrip)].pan);

    drag = Drag::none;
    dragStrip = -1;
}

void MixerView::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto p = e.getPosition();

    if (inputSlider.contains (p) || inputValue.contains (p))
    {
        engine.getInput().setGainDb (0.0f);
        repaint (inputSlider.getUnion (inputValue));
        return;
    }
    const int i = stripAt (p);

    if (i < 0)
        return;

    const auto& s = strips[static_cast<size_t> (i)];

    if (s.fader.contains (p))
        setGain (i, 0.0f);
    else if (i != master && (s.pan.contains (p) || s.panValue.contains (p)))
        engine.setChannelPan (i, 0.0f);
}

void MixerView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const auto p = e.getPosition();
    const int i = stripAt (p);

    if (i < 0)
        return;

    const auto& s = strips[static_cast<size_t> (i)];
    const float delta = (std::abs (wheel.deltaY) > std::abs (wheel.deltaX) ? wheel.deltaY : -wheel.deltaX) * (wheel.isReversed ? -1.0f : 1.0f);

    if (s.fader.contains (p) || s.meter.contains (p) || s.value.contains (p))
        setGain (i, posToGain (gainToPos (getGain (i)) + delta * 0.1f));
    else if (i != master && (s.pan.contains (p) || s.panValue.contains (p)))
        engine.setChannelPan (i, engine.getChannelPan (i) + delta * 0.2f);
}

bool MixerView::keyPressed (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();
    const int code = key.getKeyCode();

    if (mods.isCommandDown())
        return false;   // Cmd+S etc. bubble up to the main window

    auto select = [this] (int track)
    {
        track = (track + TrackerEngine::numChannels) % TrackerEngine::numChannels;

        if (onSelectTrack != nullptr)
            onSelectTrack (track);
        else
            setSelectedTrack (track);
    };

    if (code == juce::KeyPress::escapeKey)
    {
        if (onClose != nullptr)
            onClose();

        return true;
    }

    if (code == juce::KeyPress::tabKey && mods.isAltDown())
        return false;   // Alt+Tab: MainComponent switches back to the pattern

    if (code == juce::KeyPress::leftKey || (code == juce::KeyPress::tabKey && mods.isShiftDown()))   { select (selectedTrack - 1); return true; }
    if (code == juce::KeyPress::rightKey || code == juce::KeyPress::tabKey)                           { select (selectedTrack + 1); return true; }

    if (code == juce::KeyPress::upKey || code == juce::KeyPress::downKey)
    {
        const float step = (mods.isShiftDown() ? 0.1f : 1.0f) * (code == juce::KeyPress::upKey ? 1.0f : -1.0f);
        const float current = getGain (selectedTrack);
        setGain (selectedTrack, (current <= -99.0f && step > 0) ? meterFloorDb : current + step);
        return true;
    }

    if (code == juce::KeyPress::spaceKey)
    {
        if (engine.isPlaying())  engine.stop();
        else                     engine.play (0);

        return true;
    }

    const auto c = juce::CharacterFunctions::toLowerCase (key.getTextCharacter());

    if (c == 'm')  { patternEdit ([this] { engine.setMuted (selectedTrack, ! engine.isMuted (selectedTrack)); }); return true; }
    if (c == 's')  { patternEdit ([this] { engine.setSoloed (selectedTrack, ! engine.isSoloed (selectedTrack)); }); return true; }

    return false;
}

} // namespace lt
