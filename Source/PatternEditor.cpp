#include "PatternEditor.h"
#include "FillExpression.h"

namespace lt
{

namespace
{
    constexpr float maxFontHeight = 17.0f, minFontHeight = 12.0f;
    constexpr float cellPadChars = 0.75f;

    // Clipboard: a header line, then one line per row with one packed step (16 hex digits)
    // per track, separated by spaces. Version 1 (single column) pastes fine too.
    const juce::String clipboardHeaderPrefix = "SOFTCOMPUTINGTRACKER-STEPS";
}

//==============================================================================
const std::vector<PatternEditor::Column>& PatternEditor::getColumns()
{
    // Cell text:  C-3 7F C4A 7F D-- 03
    //             0   4  7      14
    static const std::vector<Column> columns
    {
        { Column::note,      0, 3 },
        { Column::velocity,  4, 1, -1, 1 },
        { Column::velocity,  5, 1, -1, 0 },

        { Column::fxCommand, 7, 1, 0 },
        { Column::fxIndex,   8, 1, 0, 1 },
        { Column::fxIndex,   9, 1, 0, 0 },
        { Column::fxValue,  11, 1, 0, 1 },
        { Column::fxValue,  12, 1, 0, 0 },

        { Column::fxCommand, 14, 1, 1 },
        { Column::fxIndex,   15, 1, 1, 1 },
        { Column::fxIndex,   16, 1, 1, 0 },
        { Column::fxValue,   18, 1, 1, 1 },
        { Column::fxValue,   19, 1, 1, 0 },
    };

    return columns;
}

juce::String PatternEditor::describeCcAtCursor() const
{
    const int slot = getColumns()[static_cast<size_t> (cursorColumn)].fx;

    if (slot < 0)
        return {};

    const auto fx = getCursorStep().fx[static_cast<size_t> (slot)];
    return fx.command == Fx::controlChange ? engine.describeMappedCc (cursorTrack, fx.index, fx.value) : juce::String();
}

PatternEditor::PatternEditor (TrackerEngine& e)
    : engine (e), pattern (&e.getPattern())
{
    setWantsKeyboardFocus (true);
    setOpaque (true);
    pattern->addChangeListener (this);
    engine.addChangeListener (this);
    startTimerHz (60);
}

PatternEditor::~PatternEditor()
{
    stopAudition();
    midiAllNotesOff();
    engine.removeChangeListener (this);
    pattern->removeChangeListener (this);
}

//==============================================================================
void PatternEditor::setOctave (int o)
{
    octave = juce::jlimit (0, 8, o);
}

juce::String PatternEditor::describeScale() const
{
    if (scaleIndex == Scales::chromatic)
        return "OFF";

    return juce::String (Scales::rootName (scaleRoot)) + " " + juce::String (Scales::get (scaleIndex).name).toUpperCase();
}

void PatternEditor::setEditMode (bool shouldEdit)
{
    editMode = shouldEdit;

    if (editMode)
        liveArmed = false;   // LIVE and EDIT exclude each other
    repaint();
}

void PatternEditor::setCursorTrack (int track)
{
    track = juce::jlimit (0, numTracks - 1, track);

    if (track != cursorTrack)
    {
        stopAudition();
        cursorTrack = track;
        ensureCursorTrackVisible();
        repaint();

        if (onStateChange)
            onStateChange();
    }
}

void PatternEditor::togglePlay (bool fromCursor)
{
    if (engine.isPlaying())
        engine.stop();
    else
        engine.play (fromCursor ? cursorRow : 0);

    if (onStateChange)
        onStateChange();
}

//==============================================================================
int PatternEditor::getEditedPatternIndex() const
{
    // `pattern` follows the engine's current pattern from the timer, so it can lag a tick behind
    for (int i = 0; i < PatternBank::numPatterns; ++i)
        if (&engine.getPattern (i) == pattern)
            return i;

    return engine.getCurrentPattern();
}

PatternEditor::UndoState PatternEditor::captureState (int patternIndex) const
{
    UndoState s;
    s.patternIndex = patternIndex;
    s.data = engine.getPattern (patternIndex).getSnapshot();
    s.cursorRow = cursorRow;
    s.cursorTrack = cursorTrack;
    s.cursorColumn = cursorColumn;
    return s;
}

void PatternEditor::performUndoable (const std::function<void()>& edit, int patternIndex, int mergeId)
{
    if (patternIndex < 0)
        patternIndex = getEditedPatternIndex();

    auto before = captureState (patternIndex);
    before.mergeId = mergeId;
    before.time = juce::Time::getMillisecondCounter();

    edit();

    if (engine.getPattern (patternIndex).getSnapshot() == before.data)
        return;   // navigation, auditioning... nothing to undo

    redoStack.clear();

    if (mergeId != 0 && ! undoStack.empty())
    {
        auto& last = undoStack.back();

        if (last.mergeId == mergeId && last.patternIndex == patternIndex && before.time - last.time < 1000)
        {
            last.time = before.time;   // same gesture: keep the state from before it started
            return;
        }
    }

    undoStack.push_back (std::move (before));

    while (static_cast<int> (undoStack.size()) > maxUndoLevels)
        undoStack.pop_front();
}

PatternEditor::UndoState PatternEditor::applyState (const UndoState& state)
{
    auto replaced = captureState (state.patternIndex);
    auto& target = engine.getPattern (state.patternIndex);
    target.restore (state.data);

    // Show the pattern that changed (stopped: switches at once; playing: it'd only be queued)
    if (state.patternIndex != engine.getCurrentPattern() && ! engine.isPlaying())
        engine.selectPattern (state.patternIndex);

    stopAudition();
    clearSelection();
    cursorRow = juce::jlimit (0, target.getLength() - 1, state.cursorRow);
    cursorColumn = juce::jlimit (0, static_cast<int> (getColumns().size()) - 1, state.cursorColumn);
    setCursorTrack (state.cursorTrack);
    repaint();

    if (onStateChange)
        onStateChange();   // LENGTH box, pattern name

    return replaced;
}

void PatternEditor::undo()
{
    if (undoStack.empty())
        return;

    const auto state = std::move (undoStack.back());
    undoStack.pop_back();
    redoStack.push_back (applyState (state));
}

void PatternEditor::redo()
{
    if (redoStack.empty())
        return;

    const auto state = std::move (redoStack.back());
    redoStack.pop_back();
    undoStack.push_back (applyState (state));
}

void PatternEditor::clearUndoHistory()
{
    undoStack.clear();
    redoStack.clear();
}

//==============================================================================
int PatternEditor::getCentreRow() const
{
    // Frozen while a mouse drag is in progress (even while playing), so the rows stay under the mouse
    if (dragStartRow >= 0)
        return dragCentreRow;

    const auto playing = engine.getPlayingRow();

    // Plain play: the view follows the play position.  Rec (edit) mode: the view stays on the cursor.
    if (playing >= 0 && ! isEditMode())
        return playing;

    return cursorRow;
}

//==============================================================================
void PatternEditor::timerCallback()
{
    // Pattern change (selected while stopped, or a queued one has started)
    if (auto* current = &engine.getPattern(); current != pattern)
    {
        pattern->removeChangeListener (this);
        pattern = current;
        pattern->addChangeListener (this);
        repaint();

        if (onStateChange)
            onStateChange();
    }

    const auto playRow = engine.getPlayingRow();

    if (playRow != lastPlayingRow)
    {
        // While playing (not recording), the cursor rides the play position.
        // In rec (edit) mode the cursor stays where the user put it; the play row is still highlighted.
        if (playRow >= 0 && ! isEditMode())
            cursorRow = playRow;

        const bool stateChanged = (playRow < 0) != (lastPlayingRow < 0);
        lastPlayingRow = playRow;
        repaint();

        if (stateChanged && onStateChange)
            onStateChange();
    }

    if (cursorRow >= pattern->getLength())
    {
        cursorRow = pattern->getLength() - 1;
        repaint();
    }

    if (++scopeTickCount >= scopeTicks)
    {
        scopeTickCount = 0;
        updateScopes();
    }

    // Drag-select past the top / bottom edge: scroll the frozen view and keep extending
    if (dragStartRow >= 0 && dragAutoScroll != 0 && ++autoScrollTicks >= 3)
    {
        autoScrollTicks = 0;
        dragCentreRow = juce::jlimit (0, pattern->getLength() - 1, dragCentreRow + dragAutoScroll);
        updateDragSelection (lastDragPos);
        repaint();
    }
}

//==============================================================================
void PatternEditor::resized()
{
    // Pick the largest font that fits all tracks; below the minimum, scroll sideways instead
    for (fontHeight = maxFontHeight; ; fontHeight -= 0.5f)
    {
        charWidth = juce::GlyphArrangement::getStringWidth (trackerFont (fontHeight), "0");
        rowNumberWidth = juce::roundToInt (charWidth * 5.0f);
        trackWidth = juce::roundToInt (charWidth * (static_cast<float> (cellTextChars) + 2.0f * cellPadChars));

        if (fontHeight <= minFontHeight || rowNumberWidth + trackWidth * numTracks <= getWidth())
            break;
    }

    rowHeight = juce::roundToInt (fontHeight * 1.2f);
    headerLineHeight = juce::roundToInt (fontHeight * 1.15f);
    controlsHeight = headerLineHeight * 2 + 8;

    // Scopes: near-square, in the black band between the grey strip and the rows - but never
    // more than a quarter of the editor, so short windows still show plenty of rows
    scopeHeight = juce::jlimit (30, juce::jmax (30, (getHeight() - controlsHeight) / 4),
                                juce::roundToInt (static_cast<float> (trackWidth) * 0.62f));
    headerHeight = controlsHeight + scopeHeight + scopeBandPad * 2;

    // Centre the table when every track fits, otherwise start at the left
    const int fullWidth = rowNumberWidth + trackWidth * numTracks;
    tableX = fullWidth <= getWidth() ? (getWidth() - fullWidth) / 2 : 0;

    ensureCursorTrackVisible();
}

int PatternEditor::getNumVisibleTracks() const
{
    return juce::jlimit (1, numTracks, (getWidth() - tableX - rowNumberWidth) / juce::jmax (1, trackWidth));
}

int PatternEditor::trackX (int track) const
{
    return tableX + rowNumberWidth + (track - firstVisibleTrack) * trackWidth;
}

int PatternEditor::charX (int track, float charPos) const
{
    return trackX (track) + juce::roundToInt (charWidth * (cellPadChars + charPos));
}

int PatternEditor::trackAtX (int x) const
{
    if (x < tableX + rowNumberWidth)
        return -1;

    const int t = firstVisibleTrack + (x - tableX - rowNumberWidth) / juce::jmax (1, trackWidth);
    return t < juce::jmin (numTracks, firstVisibleTrack + getNumVisibleTracks()) ? t : -1;
}

juce::Rectangle<int> PatternEditor::getSliceKeysButton (int track) const
{
    // Right end of the column-label line, after "FX2"
    const int headerLine = headerLineHeight;
    const int x = charX (track, 17.5f);
    const int right = trackX (track) + trackWidth - 4;
    return { x, 4 + headerLine + 1, juce::jmax (12, right - x), juce::jmax (8, headerLine - 2) };
}

juce::Rectangle<int> PatternEditor::getPluginUIButton (int track) const
{
    // Right end of the title line, lined up with the "SK" toggle below it
    const int headerLine = headerLineHeight;
    const auto sk = getSliceKeysButton (track);
    return { sk.getX(), 4 + 1, sk.getWidth(), juce::jmax (8, headerLine - 2) };
}

juce::Rectangle<int> PatternEditor::getSoloButton (int track) const
{
    // Title line, just left of the "UI" button (lined up over FX2)
    const auto ui = getPluginUIButton (track);
    const int w = juce::jmax (10, juce::roundToInt (charWidth * 2.5f) - 2);
    return { ui.getX() - 2 - w, ui.getY(), w, ui.getHeight() };
}

juce::Rectangle<int> PatternEditor::getMuteButton (int track) const
{
    const auto s = getSoloButton (track);
    return s.withX (s.getX() - 2 - s.getWidth());
}

juce::Rectangle<int> PatternEditor::getScopeArea (int track) const
{
    // In the black band under the grey strip, one per track column
    return { trackX (track) + 4, controlsHeight + scopeBandPad, trackWidth - 8, scopeHeight };
}

bool PatternEditor::hasPluginUI (int track) const
{
    return engine.getInstrument (track) != nullptr || engine.getNumEffects (track) > 0;
}

void PatternEditor::showPluginUIs (int track)
{
    auto* instrument = engine.getInstrument (track);
    juce::Array<int> slots;

    for (int slot = 0; slot < TrackerEngine::maxEffects; ++slot)
        if (engine.getEffect (track, slot) != nullptr)
            slots.add (slot);

    // Just one plugin: open it straight away
    if (instrument != nullptr && slots.isEmpty())   return engine.showInstrumentEditor (track);
    if (instrument == nullptr && slots.size() == 1) return engine.showEffectEditor (track, slots[0]);

    juce::PopupMenu m;
    m.addSectionHeader ("TRACK " + juce::String (track + 1).paddedLeft ('0', 2) + " PLUGIN WINDOWS");

    if (instrument != nullptr)
        m.addItem ("Instrument: " + instrument->getName(), [this, track] { engine.showInstrumentEditor (track); });

    for (int slot : slots)
        m.addItem ("FX " + juce::String (slot + 1) + ": " + engine.getEffect (track, slot)->getName()
                     + (engine.isEffectBypassed (track, slot) ? "  (bypassed)" : ""),
                   [this, track, slot] { engine.showEffectEditor (track, slot); });

    m.addSeparator();
    m.addItem ("Show all", [this, track]
    {
        for (int slot = 0; slot < TrackerEngine::maxEffects; ++slot)
            engine.showEffectEditor (track, slot);   // no-op for empty slots

        engine.showInstrumentEditor (track);         // last, so the instrument ends up on top
    });

    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (getPluginUIButton (track))),
                     [sp = juce::Component::SafePointer<PatternEditor> (this)] (int)
                     {
                         if (sp != nullptr)
                             sp->grabKeyboardFocus();
                     });
}

int PatternEditor::getFirstVisibleRow (int centreRow) const
{
    // The edit line stays centred while scrolling, except near the top: there the rows start
    // right under the scopes and the edit line walks down until it reaches the middle
    const int centreIndex = ((getHeight() - headerHeight) / rowHeight) / 2;
    return juce::jmax (0, centreRow - centreIndex);
}

int PatternEditor::rowAtY (int y, int centreRow) const
{
    const int offset = static_cast<int> (std::floor ((y - headerHeight) / static_cast<double> (rowHeight)));
    return getFirstVisibleRow (centreRow) + offset;
}

void PatternEditor::ensureCursorTrackVisible()
{
    const int visible = getNumVisibleTracks();

    if (cursorTrack < firstVisibleTrack)
        firstVisibleTrack = cursorTrack;
    else if (cursorTrack >= firstVisibleTrack + visible)
        firstVisibleTrack = cursorTrack - visible + 1;

    firstVisibleTrack = juce::jlimit (0, juce::jmax (0, numTracks - visible), firstVisibleTrack);
}

//==============================================================================
void PatternEditor::drawCell (juce::Graphics& g, const Step& step, int track, int y, bool dim) const
{
    auto text = [&] (const juce::String& s, float pos, juce::Colour c)
    {
        g.setColour (dim ? c.withMultipliedAlpha (0.35f) : c);
        g.drawText (s, charX (track, pos), y, juce::roundToInt (charWidth * (static_cast<float> (s.length()) + 0.5f)), rowHeight,
                    juce::Justification::centredLeft, false);
    };

    text (NoteNames::toString (step),
          0, step.isNote() ? Palette::noteText : (step.isNoteOff() ? Palette::noteOffText : Palette::emptyText));

    if (step.isNote())  text (hex2 (step.velocity), 4, Palette::velocityText);
    else                text ("..", 4, Palette::emptyText);

    for (int i = 0; i < Step::numFx; ++i)
    {
        const auto& f = step.fx[static_cast<size_t> (i)];
        const float base = 7.0f + 7.0f * static_cast<float> (i);

        if (f.isEmpty())
        {
            text ("...", base, Palette::emptyText);
            text ("..", base + 4.0f, Palette::emptyText);
            continue;
        }

        text (juce::String::charToString (static_cast<juce::juce_wchar> (f.command)), base, Palette::fxCommand);
        text (Fx::usesIndex (f.command) ? hex2 (f.index) : juce::String ("--"), base + 1.0f,
              Fx::usesIndex (f.command) ? Palette::fxIndex : Palette::emptyText);
        text (hex2 (f.value), base + 4.0f, Palette::fxValue);
    }
}

//==============================================================================
void PatternEditor::updateScopes()
{
    ++scopeFrame;

    const int lastTrack = juce::jmin (numTracks, firstVisibleTrack + getNumVisibleTracks());

    for (int t = firstVisibleTrack; t < lastTrack; ++t)
    {
        auto& d = scopeData[static_cast<size_t> (t)];
        bool silent = true;

        // A tap that stopped moving (device stopped) or is off (MIDI OUT) reads as silence,
        // so a frozen waveform never hangs around
        auto* tap = engine.getScopeTap (t);
        const int writePos = tap != nullptr ? tap->getWritePosition() : 0;
        const bool moving = std::exchange (scopeWritePos[static_cast<size_t> (t)], writePos) != writePos;

        if (tap != nullptr && tap->isEnabled() && moving)
        {
            tap->getLatest (d.data(), scopeSamples);

            for (auto s : d)
                if (std::abs (s) > 1.0e-4f) { silent = false; break; }
        }

        if (silent)
            d.fill (0.0f);

        // Flat and still flat: nothing to redraw (the grain only crawls while there's sound)
        const bool wasSilent = std::exchange (scopeSilent[static_cast<size_t> (t)], silent);

        if (! (silent && wasSilent))
            repaint (getScopeArea (t));
    }
}

void PatternEditor::drawScope (juce::Graphics& g, int track) const
{
    const auto area = getScopeArea (track);

    if (! g.clipRegionIntersects (area))
        return;

    g.setColour (Palette::scopeBg);
    g.fillRect (area);
    drawAmigaBevel (g, area, true, 1);

    // Chunky 3x3 "Amiga pixels", drawn 3x2 so there's a black line between rows: scanlines for free
    constexpr int px = 3;
    const auto inner = area.reduced (1);
    const int cols = inner.getWidth() / px, rows = inner.getHeight() / px;

    if (cols < 2 || rows < 3)
        return;

    const int x0 = inner.getX() + (inner.getWidth() - cols * px) / 2;
    const int y0 = inner.getY() + (inner.getHeight() - rows * px) / 2;
    const int mid = rows / 2;
    const bool muted = ! engine.isAudible (track);   // muted, or silenced by another track's solo
    const auto& d = scopeData[static_cast<size_t> (track)];

    juce::RectangleList<int> grain, trace, clipped;

    // Grain: sparse noise that crawls a little every frame (cheap LCG)
    uint32_t seed = (scopeFrame * 2654435761u) ^ (static_cast<uint32_t> (track + 1) * 40503u);

    for (int i = 0, n = cols * rows / 40; i < n; ++i)
    {
        seed = seed * 1664525u + 1013904223u;
        grain.addWithoutMerging ({ x0 + static_cast<int> ((seed >> 8) % static_cast<uint32_t> (cols)) * px,
                                   y0 + static_cast<int> ((seed >> 20) % static_cast<uint32_t> (rows)) * px, px, px - 1 });
    }

    // Trace: nearest sample per column (no interpolation, no smoothing), snapped to the
    // pixel grid - single dots, like PT's scopes. Overdriven dots go red at the edges.
    for (int c = 0; c < cols; ++c)
    {
        const float s = d[static_cast<size_t> (c * scopeSamples / cols)] * 1.5f;
        const int y = juce::jlimit (0, rows - 1, mid - static_cast<int> (std::floor (s * static_cast<float> (mid))));
        const juce::Rectangle<int> dot { x0 + c * px, y0 + y * px, px, px - 1 };

        if (std::abs (s) >= 1.0f)  clipped.addWithoutMerging (dot);
        else                       trace.addWithoutMerging (dot);
    }

    const float alpha = muted ? 0.25f : 1.0f;
    g.setColour (Palette::scopeGrain.withMultipliedAlpha (alpha));
    g.fillRectList (grain);
    g.setColour (Palette::scopeTrace.withMultipliedAlpha (alpha));
    g.fillRectList (trace);
    g.setColour (Palette::scopeClip.withMultipliedAlpha (alpha));
    g.fillRectList (clipped);
}

void PatternEditor::paint (juce::Graphics& g)
{
    g.fillAll (Palette::patternBg);

    const auto font = trackerFont (fontHeight);
    const float smallFont = juce::jmax (10.0f, fontHeight - 3.0f);
    const int headerLine = headerLineHeight;
    const int visibleTracks = getNumVisibleTracks();
    const int lastTrack = juce::jmin (numTracks, firstVisibleTrack + visibleTracks);
    const int tableRight = trackX (lastTrack);

    // --- header: per-track name/mode + column labels
    {
        auto header = getLocalBounds().removeFromTop (controlsHeight);
        drawPanel (g, header);

        const int line1Y = header.getY() + 4, line2Y = line1Y + headerLine;

        g.setColour (Palette::panelText);
        g.setFont (trackerFont (smallFont));
        g.drawText ("ROW", tableX, line2Y, rowNumberWidth, headerLine, juce::Justification::centred);

        // Scroll hints when tracks are hidden
        if (firstVisibleTrack > 0)
            g.drawText ("<", 2, line1Y, 12, headerLine, juce::Justification::centred);

        if (lastTrack < numTracks)
            g.drawText (">", getWidth() - 14, line1Y, 12, headerLine, juce::Justification::centred);

        for (int t = firstVisibleTrack; t < lastTrack; ++t)
        {
            auto box = juce::Rectangle<int> (trackX (t) + 1, header.getY() + 2, trackWidth - 2, header.getHeight() - 4);
            const bool current = t == cursorTrack;
            const bool silent = ! engine.isAudible (t);   // muted, or another track is soloed

            if (current)
            {
                g.setColour (Palette::bevelDark);
                g.fillRect (box);
            }

            drawAmigaBevel (g, box, current, 1);

            const auto textColour = current ? Palette::panelTextHi : Palette::panelText;
            g.setColour (silent ? textColour.withMultipliedAlpha (0.4f) : textColour);
            g.setFont (trackerFont (smallFont + 0.5f));

            const auto title = juce::String (t + 1).paddedLeft ('0', 2) + "  " + engine.describeChannel (t).toUpperCase();
            const bool hasUI = hasPluginUI (t);
            const auto ui = getPluginUIButton (t);
            const auto muteButton = getMuteButton (t), soloButton = getSoloButton (t);
            const int titleRight = muteButton.getX() - 3;
            g.drawText (title, box.getX() + 5, line1Y, titleRight - box.getX() - 5, headerLine, juce::Justification::centredLeft, true);

            // Mute / solo toggles: lit when on
            auto toggle = [&] (juce::Rectangle<int> r, const char* text, bool on, juce::Colour onColour)
            {
                g.setColour (on ? onColour : Palette::bevelDark.withAlpha (0.35f));
                g.fillRect (r);
                drawAmigaBevel (g, r, on, 1);
                g.setColour (on ? juce::Colours::black : textColour);
                g.setFont (trackerFont (smallFont - 1.0f));
                g.drawText (text, r, juce::Justification::centred, false);
            };

            toggle (muteButton, "M", engine.isMuted (t), Palette::muteOn);
            toggle (soloButton, "S", engine.isSoloed (t), Palette::accent);

            // Plugin windows: reopen / bring to front
            if (hasUI)
            {
                g.setColour (Palette::bevelDark.withAlpha (0.35f));
                g.fillRect (ui);
                drawAmigaBevel (g, ui, false, 1);
                g.setColour (textColour);
                g.setFont (trackerFont (smallFont - 1.0f));
                g.drawText ("UI", ui, juce::Justification::centred, false);
            }

            g.setFont (trackerFont (smallFont - 1.0f));
            auto label = [&] (const char* s, float pos)
            {
                g.drawText (s, charX (t, pos), line2Y, juce::roundToInt (charWidth * 6), headerLine,
                            juce::Justification::centredLeft, false);
            };

            label ("NOTE", 0);
            label ("VL", 4);
            label ("FX1", 7);
            label ("FX2", 14);

            // Slice keys toggle: lit when on
            const auto sk = getSliceKeysButton (t);
            const bool on = engine.isSliceKeys (t);
            g.setColour (on ? Palette::accent : Palette::bevelDark.withAlpha (0.35f));
            g.fillRect (sk);
            drawAmigaBevel (g, sk, on, 1);
            g.setColour (on ? juce::Colours::black : textColour);
            g.drawText ("SK", sk, juce::Justification::centred, false);
        }
    }

    // --- scope band: black, between the grey strip and the rows; the column lines run through it
    {
        const auto band = juce::Rectangle<int> (0, controlsHeight, getWidth(), headerHeight - controlsHeight);

        if (g.clipRegionIntersects (band))
        {
            g.setColour (Palette::separator);
            g.fillRect (tableX, band.getY(), 1, band.getHeight());

            for (int t = firstVisibleTrack; t <= lastTrack; ++t)
                g.fillRect (trackX (t), band.getY(), 1, band.getHeight());

            for (int t = firstVisibleTrack; t < lastTrack; ++t)
                drawScope (g, t);
        }
    }

    g.setFont (font);

    auto body = getLocalBounds().withTrimmedTop (headerHeight);

    // A scope-only repaint (several times a second) mustn't redraw the whole pattern
    if (! g.clipRegionIntersects (body))
        return;

    const int visibleRows = body.getHeight() / rowHeight + 1;
    const int centreRow = getCentreRow();
    const int firstRow = getFirstVisibleRow (centreRow);
    const int length = pattern->getLength();
    const int playRow = engine.getPlayingRow();
    const int rowsPerBeat = 4;
    const auto& columns = getColumns();
    const auto selRows = getSelectedRows();
    const auto selTracks = getSelectedTracks();

    std::array<bool, numTracks> muted {};

    for (int t = 0; t < numTracks; ++t)
        muted[static_cast<size_t> (t)] = ! engine.isAudible (t);   // muted, or silenced by another track's solo

    g.saveState();
    g.reduceClipRegion (body);

    for (int i = 0; i < visibleRows; ++i)
    {
        const int row = firstRow + i;
        const int y = body.getY() + i * rowHeight;

        if (row < 0 || row >= length)
            continue;

        auto rowArea = juce::Rectangle<int> (tableX, y, tableRight - tableX, rowHeight);

        // Backgrounds: bars & beats, then the centre "edit line"
        if (row == centreRow)
        {
            g.setColour ((isEditMode() || isLiveArmed()) ? Palette::centreBarRec : Palette::centreBar);
            g.fillRect (rowArea);
        }
        else if (row % (rowsPerBeat * 4) == 0)
        {
            g.setColour (Palette::barRow);
            g.fillRect (rowArea);
        }
        else if (row % rowsPerBeat == 0)
        {
            g.setColour (Palette::beatRow);
            g.fillRect (rowArea);
        }

        // Selected block
        if (hasSelection() && selRows.contains (row))
        {
            const int t0 = juce::jmax (selTracks.getStart(), firstVisibleTrack);
            const int t1 = juce::jmin (selTracks.getEnd(), lastTrack);

            if (t1 > t0)
            {
                // A whole column (every row of a track, e.g. Cmd+A) shows in purple so it stands out
                const bool wholeColumn = selRows.getStart() == 0 && selRows.getEnd() >= length;
                g.setColour (wholeColumn ? Palette::columnSelection : Palette::selection);
                g.fillRect (trackX (t0), y, trackX (t1) - trackX (t0), rowHeight);
            }
        }

        // Row number
        if (row == playRow)
        {
            g.setColour (Palette::playRow.brighter (0.4f));
            g.fillRect (tableX + 3, y + 2, 3, rowHeight - 4);
        }

        g.setColour (row % rowsPerBeat == 0 ? Palette::rowNumberBar : Palette::rowNumber);
        g.drawText (juce::String (row + 1).paddedLeft ('0', 3),   // rows are shown 1-based
                    tableX + juce::roundToInt (charWidth), y, rowNumberWidth, rowHeight, juce::Justification::centredLeft, false);

        // Cursor
        if (row == cursorRow && hasKeyboardFocus (true) && cursorTrack >= firstVisibleTrack && cursorTrack < lastTrack)
        {
            const auto& c = columns[static_cast<size_t> (cursorColumn)];
            const int cx = charX (cursorTrack, static_cast<float> (c.charPos));
            const int cw = juce::roundToInt (charWidth * static_cast<float> (c.width));
            g.setColour (Palette::cursor.withAlpha (0.55f));
            g.fillRect (cx - 1, y + 1, cw + 2, rowHeight - 2);
        }

        for (int t = firstVisibleTrack; t < lastTrack; ++t)
            drawCell (g, pattern->getStep (t, row), t, y, muted[static_cast<size_t> (t)]);
    }

    // Column separators
    g.setColour (Palette::separator);
    g.fillRect (tableX, body.getY(), 1, body.getHeight());

    for (int t = firstVisibleTrack; t <= lastTrack; ++t)
        g.fillRect (trackX (t), body.getY(), 1, body.getHeight());

    g.restoreState();
}

//==============================================================================
void PatternEditor::moveCursor (int delta)
{
    const int length = pattern->getLength();
    cursorRow = ((cursorRow + delta) % length + length) % length;
    repaint();
}

void PatternEditor::moveColumn (int delta)
{
    // Left/right walk through every column of every track
    const int numColumns = static_cast<int> (getColumns().size());
    const int total = numColumns * numTracks;
    const int pos = ((cursorTrack * numColumns + cursorColumn + delta) % total + total) % total;

    cursorColumn = pos % numColumns;
    setCursorTrack (pos / numColumns);
    repaint();
}

void PatternEditor::advance()
{
    // While playing, the play position drives the cursor: don't advance
    if (! engine.isPlaying())
        moveCursor (editStep);
}

void PatternEditor::enterNote (int note, int keyCode, bool writeToPattern)
{
    if (engine.isSliceKeys (cursorTrack))
    {
        enterSliceKey (note, keyCode, writeToPattern);
        return;
    }

    note = quantiseToScale (note);   // scale lock (chromatic: unchanged)
    auditionSlice = -1;

    // Audition through the track's MIDI 2.0 path (skip auto-repeats of a held key)
    const bool repeat = auditionNote == note && auditionKeyCode == keyCode && auditionTrack == cursorTrack;

    if (! repeat)
    {
        stopAudition();
        engine.auditionNoteOn (cursorTrack, note, defaultVelocity);
        auditionNote = note;
        auditionKeyCode = keyCode;
        auditionTrack = cursorTrack;
    }

    if (repeat || ! (canWrite() && writeToPattern))   // a held key writes only on its first press
        return;

    auto s = getRecordStep();   // keep the row's FX (live recording: the playing row)
    s.note = note;
    s.velocity = defaultVelocity;
    setRecordStep (s);
    advance();
}

void PatternEditor::enterSliceKey (int note, int keyCode, bool writeToPattern)
{
    // Slice keys mode: C-3 = slice 00, C#3 = 01, D-3 = 02 ... The row always gets the root
    // note (original pitch) and a "Cnn xx" slice select (nn = the track's slice CC, default
    // 14 hex = 20). The slice range always starts at C-3: below octave 3 the keys are
    // lifted to octave 3, so the bottom key (A) is slice 00; higher octaves step by 12.
    if (octave < 3)
        note += (3 - octave) * 12;

    const int slice = note - TrackerEngine::rootNote;

    if (slice < 0 || slice > 0x7f)
        return;

    const bool repeat = auditionSlice == slice && auditionKeyCode == keyCode && auditionTrack == cursorTrack;

    if (! repeat)
    {
        stopAudition();
        engine.auditionSlice (cursorTrack, slice, true);   // CC20 + root note
        auditionNote = TrackerEngine::rootNote;
        auditionSlice = slice;
        auditionKeyCode = keyCode;
        auditionTrack = cursorTrack;
    }

    if (repeat || ! (canWrite() && writeToPattern))   // a held key writes only on its first press
        return;

    auto s = getRecordStep();
    setSliceSelect (s, slice);
    s.velocity = defaultVelocity;
    setRecordStep (s);
    advance();
}

void PatternEditor::setSliceSelect (Step& s, int slice) const
{
    s.note = TrackerEngine::rootNote;

    // Reuse an existing slice-select slot, else the first free one, else FX1
    const auto cc = static_cast<uint8_t> (engine.getSliceCC (cursorTrack));
    FxSlot* target = nullptr;

    for (auto& f : s.fx)
        if (target == nullptr && f.command == Fx::controlChange && f.index == cc)
            target = &f;

    for (auto& f : s.fx)
        if (target == nullptr && f.isEmpty())
            target = &f;

    if (target == nullptr)
        target = &s.fx[0];

    *target = { Fx::controlChange, cc, static_cast<uint8_t> (slice) };
}

//==============================================================================
void PatternEditor::midiNoteOn (int note, int velocity, bool writeToPattern)
{
    note = juce::jlimit (0, 127, note);
    const auto vel = static_cast<uint8_t> (juce::jlimit (1, 127, useMidiVelocity ? velocity : static_cast<int> (defaultVelocity)));

    midiNoteOff (note);   // same key again without a note off in between: retrigger

    auto s = getRecordStep();   // keep the row's FX (live recording: the playing row)
    HeldMidiNote held { note, cursorTrack, note, false, false };

    if (engine.isSliceKeys (cursorTrack))
    {
        const int slice = note - TrackerEngine::rootNote;

        if (slice < 0 || slice > 0x7f)
            return;

        // One root note plays the slice: a new slice cuts the previous one on this track
        for (auto it = heldMidiNotes.begin(); it != heldMidiNotes.end();)
        {
            if (it->slice && it->track == cursorTrack)
            {
                engine.auditionSlice (it->track, 0, false);
                it = heldMidiNotes.erase (it);
            }
            else
            {
                ++it;
            }
        }

        engine.auditionSlice (cursorTrack, slice, true);
        held.sounding = TrackerEngine::rootNote;
        held.slice = true;
        setSliceSelect (s, slice);
    }
    else
    {
        // Scale lock: the key stays the played note (for its note off), the sound / pattern get the scale note
        const int scaled = quantiseToScale (note);
        engine.auditionNoteOn (cursorTrack, scaled, vel);
        held.sounding = scaled;
        s.note = static_cast<uint8_t> (scaled);
    }

    held.recorded = writeToPattern && isLiveRecording();
    heldMidiNotes.push_back (held);

    if (! (canWrite() && writeToPattern))
        return;

    performUndoable ([&]
    {
        s.velocity = vel;
        setRecordStep (s);
        advance();
    }, getRecordPatternIndex());
}

void PatternEditor::midiNoteOff (int note)
{
    for (auto it = heldMidiNotes.begin(); it != heldMidiNotes.end();)
    {
        if (it->key == note)
        {
            const auto released = *it;
            it = heldMidiNotes.erase (it);

            // Live recording: the key coming up ends the note (only on a free cell: never over data)
            if (released.recorded && ! released.slice && isLiveRecording())
            {
                const int row = getRecordRow();
                auto& p = getRecordPattern();

                if (p.getStep (released.track, row).isEmpty())
                {
                    performUndoable ([&]
                    {
                        Step off;
                        off.note = Step::noteOff;
                        off.velocity = 0;
                        p.setStep (released.track, row, off);
                    }, getRecordPatternIndex());
                }
            }

            // With the scale lock two keys can sound the same note: keep it while the other is held
            const bool stillHeld = std::any_of (heldMidiNotes.begin(), heldMidiNotes.end(), [&] (const HeldMidiNote& h)
            {
                return ! h.slice && ! released.slice && h.track == released.track && h.sounding == released.sounding;
            });

            if (released.slice)  engine.auditionSlice (released.track, 0, false);
            else if (! stillHeld) engine.auditionNoteOff (released.track, released.sounding);
        }
        else
        {
            ++it;
        }
    }
}

void PatternEditor::midiAllNotesOff()
{
    while (! heldMidiNotes.empty())
        midiNoteOff (heldMidiNotes.front().key);
}

void PatternEditor::enterNoteOff()
{
    if (! canWrite())
        return;

    auto s = getRecordStep();
    s.note = Step::noteOff;
    s.velocity = 0;
    setRecordStep (s);
    advance();
}

void PatternEditor::midiControl (int cc, int value)
{
    if (! isLiveRecording())
        return;

    cc &= 0x7f;
    value &= 0x7f;
    const int row = getRecordRow();

    // Controllers stream: write only a changed value
    if (row == lastRecCcRow && cc == lastRecCc && value == lastRecCcValue)
        return;

    lastRecCcRow = row;
    lastRecCc = cc;
    lastRecCcValue = value;

    auto& p = getRecordPattern();

    performUndoable ([&]
    {
        auto s = p.getStep (cursorTrack, row);
        FxSlot* target = nullptr;

        for (auto& f : s.fx)       // same CC already on the row: update it
            if (target == nullptr && f.command == Fx::controlChange && f.index == static_cast<uint8_t> (cc))
                target = &f;

        for (auto& f : s.fx)       // else a free slot
            if (target == nullptr && f.isEmpty())
                target = &f;

        if (target == nullptr)     // else the second one
            target = &s.fx[1];

        *target = { Fx::controlChange, static_cast<uint8_t> (cc), static_cast<uint8_t> (value) };
        p.setStep (cursorTrack, row, s);
    }, getRecordPatternIndex(), 0x6363);
}

void PatternEditor::enterHexDigit (const Column& c, int digit)
{
    if (! isEditMode())
        return;

    auto s = getCursorStep();

    auto setNibble = [&] (uint8_t& target)
    {
        const int shift = c.nibble * 4;
        const int v = (target & ~(0xf << shift)) | (digit << shift);
        target = static_cast<uint8_t> (juce::jmin (0x7f, v));   // MIDI 1.0 range
    };

    if (c.kind == Column::velocity)
    {
        if (! s.isNote())
            return;

        setNibble (s.velocity);
    }
    else
    {
        auto& f = s.fx[static_cast<size_t> (c.fx)];

        if (f.isEmpty() || (c.kind == Column::fxIndex && ! Fx::usesIndex (f.command)))
            return;

        setNibble (c.kind == Column::fxIndex ? f.index : f.value);
    }

    setCursorStep (s);

    // Values are typed horizontally: each digit moves to the next place on the same row.
    // Only notes move the cursor down.
    cursorColumn = juce::jmin (cursorColumn + 1, static_cast<int> (getColumns().size()) - 1);
    repaint();
}

void PatternEditor::enterFxCommand (const Column& c, uint8_t command)
{
    if (! isEditMode())
        return;

    auto s = getCursorStep();
    auto& f = s.fx[static_cast<size_t> (c.fx)];

    if (f.isEmpty())
        f = {};

    f.command = command;

    if (! Fx::usesIndex (command))
        f.index = 0;

    setCursorStep (s);

    // A command alone does nothing: hop straight to its first parameter digit
    cursorColumn += Fx::usesIndex (command) ? 1 : 3;
    repaint();
}

void PatternEditor::clearAtCursor (bool wholeStep)
{
    if (! isEditMode())
        return;

    const auto& c = getColumns()[static_cast<size_t> (cursorColumn)];
    auto s = getCursorStep();

    if (wholeStep && c.kind == Column::note)
    {
        s = {};
    }
    else if (c.fx >= 0)
    {
        s.fx[static_cast<size_t> (c.fx)] = {};
    }
    else
    {
        s.note = Step::empty;
        s.velocity = 0;
    }

    setCursorStep (s);
    advance();
}

void PatternEditor::insertRow()
{
    if (! isEditMode())
        return;

    for (int r = pattern->getLength() - 1; r > cursorRow; --r)
        pattern->setStep (cursorTrack, r, pattern->getStep (cursorTrack, r - 1));

    setCursorStep ({});
}

void PatternEditor::deleteRow()
{
    if (! isEditMode())
        return;

    const int length = pattern->getLength();

    for (int r = cursorRow; r < length - 1; ++r)
        pattern->setStep (cursorTrack, r, pattern->getStep (cursorTrack, r + 1));

    pattern->setStep (cursorTrack, length - 1, {});
}

void PatternEditor::transpose (int semitones)
{
    if (! isEditMode())
        return;

    auto s = getCursorStep();

    if (s.isNote())
    {
        s.note = juce::jlimit (0, 127, s.note + semitones);
        setCursorStep (s);
        stopAudition();
        engine.auditionNoteOn (cursorTrack, s.note, s.velocity);
        engine.auditionNoteOff (cursorTrack, s.note);
    }
}

void PatternEditor::setNoteOctave (int newOctave)
{
    const auto s = getCursorStep();

    if (! s.isNote())
        return;

    const int note = (newOctave + 2) * 12 + s.note % 12;   // octave 3: C-3 = MIDI 60

    if (note <= 127)   // above G-8 there is no such MIDI note: leave the row alone
        transpose (note - s.note);
}

void PatternEditor::stopAudition()
{
    if (auditionNote >= 0)
    {
        engine.auditionNoteOff (auditionTrack, auditionNote);
        auditionNote = -1;
        auditionSlice = -1;
        auditionKeyCode = 0;
    }
}

//==============================================================================
juce::Range<int> PatternEditor::getSelectedRows() const
{
    if (! hasSelection())
        return { cursorRow, cursorRow + 1 };

    return { juce::jmin (anchorRow, endRow), juce::jmax (anchorRow, endRow) + 1 };
}

juce::Range<int> PatternEditor::getSelectedTracks() const
{
    if (! hasSelection())
        return { cursorTrack, cursorTrack + 1 };

    return { juce::jmin (anchorTrack, endTrack), juce::jmax (anchorTrack, endTrack) + 1 };
}

void PatternEditor::clearSelection()
{
    if (hasSelection())
    {
        anchorRow = endRow = -1;
        repaint();
    }
}

void PatternEditor::extendSelection (int deltaRows, int deltaTracks)
{
    if (! hasSelection())
    {
        anchorRow = endRow = cursorRow;
        anchorTrack = endTrack = cursorTrack;
    }

    endRow = juce::jlimit (0, pattern->getLength() - 1, endRow + deltaRows);
    endTrack = juce::jlimit (0, numTracks - 1, endTrack + deltaTracks);
    cursorRow = endRow;

    if (deltaTracks != 0)
    {
        cursorTrack = endTrack;
        ensureCursorTrackVisible();
    }

    repaint();
}

void PatternEditor::selectAll()
{
    // The cursor's track (column), every row of the pattern
    anchorRow = 0;
    endRow = pattern->getLength() - 1;
    anchorTrack = endTrack = cursorTrack;
    repaint();
}

void PatternEditor::copySelection()
{
    const auto rows = getSelectedRows();
    const auto tracks = getSelectedTracks();
    juce::String text = clipboardHeaderPrefix + " 2\n";

    for (int r = rows.getStart(); r < rows.getEnd(); ++r)
    {
        juce::StringArray cells;

        for (int t = tracks.getStart(); t < tracks.getEnd(); ++t)
            cells.add (juce::String::toHexString (static_cast<juce::int64> (pattern->getStep (t, r).pack())).paddedLeft ('0', 16));

        text << cells.joinIntoString (" ") << "\n";
    }

    juce::SystemClipboard::copyTextToClipboard (text);
}

void PatternEditor::cutSelection()
{
    copySelection();
    clearSelectionContents();
}

void PatternEditor::clearSelectionContents()
{
    const auto rows = getSelectedRows();
    const auto tracks = getSelectedTracks();

    for (int t = tracks.getStart(); t < tracks.getEnd(); ++t)
        for (int r = rows.getStart(); r < rows.getEnd(); ++r)
            pattern->setStep (t, r, {});
}

void PatternEditor::paste()
{
    auto lines = juce::StringArray::fromLines (juce::SystemClipboard::getTextFromClipboard().trim());

    if (lines.size() < 2 || ! lines[0].trim().startsWith (clipboardHeaderPrefix))
        return;

    // Paste at the top-left of the selection (or the cursor), overwriting
    const int startRow = hasSelection() ? getSelectedRows().getStart() : cursorRow;
    const int startTrack = hasSelection() ? getSelectedTracks().getStart() : cursorTrack;
    const int length = pattern->getLength();
    int rowsPasted = 0, widest = 0;

    for (int i = 1; i < lines.size() && startRow + rowsPasted < length; ++i)
    {
        auto cells = juce::StringArray::fromTokens (lines[i].trim(), " ", {});
        cells.removeEmptyStrings();

        if (cells.isEmpty())
            continue;

        for (int c = 0; c < cells.size() && startTrack + c < numTracks; ++c)
            if (cells[c].containsOnly ("0123456789abcdefABCDEF"))
                pattern->setStep (startTrack + c, startRow + rowsPasted, Step::unpack (static_cast<uint64_t> (cells[c].getHexValue64())));

        widest = juce::jmax (widest, juce::jmin (cells.size(), numTracks - startTrack));
        ++rowsPasted;
    }

    // Select what was pasted
    if (rowsPasted > 0 && widest > 0)
    {
        anchorRow = startRow;
        endRow = startRow + rowsPasted - 1;
        anchorTrack = startTrack;
        endTrack = startTrack + widest - 1;
        repaint();
    }
}

void PatternEditor::fillSelection (int every)
{
    if (every < 1)
        return;

    std::vector<int> cycle (static_cast<size_t> (every), FillExpression::rest);
    cycle[0] = FillExpression::defaultNote;
    fillWithCycle (cycle);
}

void PatternEditor::fillWithCycle (const std::vector<int>& cycle)
{
    if (cycle.empty())
        return;

    // With no selection, fill from the cursor down to the end of the pattern
    auto rows = getSelectedRows();
    const auto tracks = getSelectedTracks();

    if (! hasSelection())
        rows = { cursorRow, pattern->getLength() };

    // Each step's note at full velocity, the cycle starting at the top of the selection
    // and repeating; rests clear their rows.
    for (int t = tracks.getStart(); t < tracks.getEnd(); ++t)
        for (int r = rows.getStart(); r < rows.getEnd(); ++r)
        {
            const int note = cycle[static_cast<size_t> (r - rows.getStart()) % cycle.size()];
            Step step;

            if (note != FillExpression::rest)
            {
                step.note = note;
                step.velocity = 127;
            }

            pattern->setStep (t, r, step);
        }

    if (! hasSelection())
    {
        anchorRow = rows.getStart();
        endRow = rows.getEnd() - 1;
        anchorTrack = endTrack = cursorTrack;
    }

    repaint();
}

juce::String PatternEditor::fillWithExpression (const juce::String& text)
{
    const auto result = FillExpression::parse (text.toStdString());

    if (! result.ok())
        return juce::String (result.error);

    lastFillExpression = text.trim();
    performUndoable ([this, &result] { fillWithCycle (result.notes); });
    return {};
}

void PatternEditor::openFillPromptAsync (juce::Point<int> near)
{
    // Open it once the menu has closed, so the menu doesn't take the focus from it
    juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<PatternEditor> (this), near]
    {
        if (sp != nullptr)
            sp->showFillPrompt (near);
    });
}

void PatternEditor::randomFillSelection (int lowNote, int highNote, int patternIndex)
{
    auto* target = patternIndex >= 0 ? &engine.getPattern (patternIndex) : pattern;
    lowNote = juce::jlimit (0, 127, lowNote);
    highNote = juce::jlimit (lowNote, 127, highNote);

    // Candidate notes: the range, restricted to the scale when one is selected
    std::vector<int> candidates;

    for (int n = lowNote; n <= highNote; ++n)
        if (scaleIndex == Scales::chromatic || Scales::contains (scaleIndex, scaleRoot, n))
            candidates.push_back (n);

    if (candidates.empty())
        candidates.push_back (quantiseToScale (lowNote));

    auto rows = getSelectedRows();
    auto tracks = getSelectedTracks();

    if (patternIndex >= 0)   // a whole pattern (pattern bank menu): every row, every track
    {
        rows = { 0, target->getLength() };
        tracks = { 0, TrackerEngine::numChannels };
    }
    else if (! hasSelection())
    {
        rows = { 0, pattern->getLength() };
        tracks = { cursorTrack, cursorTrack + 1 };
    }

    for (int t = tracks.getStart(); t < tracks.getEnd(); ++t)
    {
        if (engine.isSliceKeys (t))
            continue;

        for (int r = rows.getStart(); r < rows.getEnd(); ++r)
        {
            Step s;
            s.note = candidates[static_cast<size_t> (rng.nextInt (static_cast<int> (candidates.size())))];
            s.velocity = defaultVelocity;
            target->setStep (t, r, s);
        }
    }

    repaint();
}

void PatternEditor::randomFillStyle (int styleIndex, int patternIndex)
{
    auto* target = patternIndex >= 0 ? &engine.getPattern (patternIndex) : pattern;
    const auto& styles = RandomStyles::all();

    if (styleIndex < 0 || styleIndex >= static_cast<int> (styles.size()))
        return;

    const auto& st = styles[static_cast<size_t> (styleIndex)];

    // The scale: the user's if one is selected, else the style's own (on the same root)
    int scale = scaleIndex;

    if (scale == Scales::chromatic)
        scale = juce::jmax (0, Scales::indexOf (st.scale));

    std::vector<int> pool, roots;

    for (int n = st.low; n <= st.high; ++n)
        if (Scales::contains (scale, scaleRoot, n))
        {
            pool.push_back (n);

            if (((n - scaleRoot) % 12 + 12) % 12 == 0)
                roots.push_back (n);
        }

    if (pool.empty())
        pool.push_back (juce::jlimit (0, 127, st.low));

    if (roots.empty())
        roots.push_back (pool.front());

    auto rows = getSelectedRows();
    auto tracks = getSelectedTracks();

    if (patternIndex >= 0)   // a whole pattern (pattern bank menu): every row, every track
    {
        rows = { 0, target->getLength() };
        tracks = { 0, TrackerEngine::numChannels };
    }
    else if (! hasSelection())
    {
        rows = { 0, pattern->getLength() };
        tracks = { cursorTrack, cursorTrack + 1 };
    }

    const int last = static_cast<int> (pool.size()) - 1;

    auto pickNote = [&] (int& idx, int& dir)
    {
        if (rng.nextFloat() < st.rootBias)
        {
            const int root = roots[static_cast<size_t> (rng.nextInt (static_cast<int> (roots.size())))];
            idx = juce::jlimit (0, last, static_cast<int> (std::find (pool.begin(), pool.end(), root) - pool.begin()));
        }
        else if (st.mode == RandomStyle::Mode::walk)
        {
            idx += rng.nextInt (2 * st.walkStep + 1) - st.walkStep;

            if (idx < 0)    idx = -idx;
            if (idx > last) idx = 2 * last - idx;

            idx = juce::jlimit (0, last, idx);
        }
        else if (st.mode == RandomStyle::Mode::arp)
        {
            idx += dir;

            if (idx > last) { idx = juce::jmax (0, last - 1); dir = -1; }
            if (idx < 0)    { idx = juce::jmin (last, 1);     dir = 1;  }
        }
        else
        {
            idx = rng.nextInt (static_cast<int> (pool.size()));
        }

        return pool[static_cast<size_t> (idx)];
    };

    auto makeNote = [&] (int& idx, int& dir)
    {
        Step s;
        s.note = pickNote (idx, dir);

        if (rng.nextFloat() < st.octaveJump)
        {
            if (s.note + 12 <= st.high)      s.note += 12;
            else if (s.note - 12 >= st.low)  s.note -= 12;
        }

        const bool accented = rng.nextFloat() < st.accent;
        s.velocity = static_cast<uint8_t> (st.velNormal == 0 ? 40 + rng.nextInt (88) : (accented ? st.velAccent : st.velNormal));
        return s;
    };

    for (int t = tracks.getStart(); t < tracks.getEnd(); ++t)
    {
        if (engine.isSliceKeys (t))
            continue;

        int idx = rng.nextInt (static_cast<int> (pool.size())), dir = 1;
        std::array<Step, 16> motif;        // one bar (motif mode); empty steps = rests

        for (int i = 0; i < 16; ++i)
            motif[static_cast<size_t> (i)] = rng.nextFloat() < st.onset[static_cast<size_t> (i)] ? makeNote (idx, dir) : Step {};

        bool previousWasNote = false;

        for (int r = rows.getStart(); r < rows.getEnd(); ++r)
        {
            const int i = r % 16;
            Step s;

            if (st.mode == RandomStyle::Mode::motif)
            {
                s = motif[static_cast<size_t> (i)];

                if (rng.nextFloat() < 0.10f)     // a little mutation so bars don't loop identically
                    s = rng.nextFloat() < st.onset[static_cast<size_t> (i)] ? makeNote (idx, dir) : Step {};
            }
            else if (rng.nextFloat() < st.onset[static_cast<size_t> (i)])
            {
                s = makeNote (idx, dir);
            }

            if (s.isEmpty() && previousWasNote && rng.nextFloat() < st.noteOff)
                s.note = Step::noteOff;

            previousWasNote = s.isNote();
            target->setStep (t, r, s);
        }
    }

    repaint();
}

void PatternEditor::transposeSelection (int semitones)
{
    const auto rows = getSelectedRows();
    const auto tracks = getSelectedTracks();

    for (int t = tracks.getStart(); t < tracks.getEnd(); ++t)
        for (int r = rows.getStart(); r < rows.getEnd(); ++r)
        {
            auto s = pattern->getStep (t, r);

            if (! s.isNote())
                continue;

            s.note = juce::jlimit (0, 127, s.note + semitones);
            pattern->setStep (t, r, s);
        }

    repaint();
}

void PatternEditor::fadeSelection (bool fadeIn, FadeTarget target, int lo, int hi, FxSlot write)
{
    const auto rows = getSelectedRows();
    const auto tracks = getSelectedTracks();
    const int span = juce::jmax (1, rows.getLength() - 1);
    lo = juce::jlimit (0, 127, lo);
    hi = juce::jlimit (0, 127, hi);

    for (int t = tracks.getStart(); t < tracks.getEnd(); ++t)
        for (int r = rows.getStart(); r < rows.getEnd(); ++r)
        {
            auto s = pattern->getStep (t, r);
            const float pos = static_cast<float> (r - rows.getStart()) / static_cast<float> (span);   // 0..1 down the selection
            const float level = fadeIn ? pos : 1.0f - pos;
            const auto value = static_cast<uint8_t> (juce::jlimit (0, 127, juce::roundToInt (static_cast<float> (lo) + level * static_cast<float> (hi - lo))));

            if (target == FadeTarget::velocity)
            {
                if (! s.isNote())
                    continue;

                s.velocity = value;
            }
            else
            {
                auto& slot = s.fx[target == FadeTarget::fx1 ? 0 : 1];

                if (! write.isEmpty())
                    slot = write;              // a typed command goes on every row, replacing the slot
                else if (slot.isEmpty())
                    continue;

                slot.value = value;
            }

            pattern->setStep (t, r, s);
        }

    repaint();
}

juce::String PatternEditor::fadeWithText (const juce::String& text)
{
    const bool isFx = pendingFadeTarget != FadeTarget::velocity;
    const juce::String usage = isFx ? "Enter [CMD[IDX]] MIN MAX in hex, e.g. C1B 01 7F, Y 10 7F or 01 7F"
                                    : "Enter MIN and MAX as hex 00..7F, e.g. 10 7F";

    // '-' separates too, so the tracker spelling "Y -- 10 7F" works
    auto parts = juce::StringArray::fromTokens (text.toUpperCase().replaceCharacters (",-;", "   "), " ", "");
    parts.removeEmptyStrings();   // runs of separators leave empty tokens

    auto isHexByte = [] (const juce::String& s)
    {
        return s.isNotEmpty() && s.length() <= 2 && s.containsOnly ("0123456789ABCDEF") && s.getHexValue32() <= 127;
    };

    // Two tokens = MIN MAX only. Three or four = a command first: "C1B" / "Y", or "C" "1B"
    FxSlot write;

    if (parts.size() == 3 || parts.size() == 4)
    {
        if (! isFx)
            return "Velocity fades take no command: " + usage;

        const auto cmd = parts[0];
        const int c = static_cast<int> (cmd[0]);

        if (! Fx::isValid (c))
            return "Unknown FX command " + juce::String::charToString (static_cast<juce::juce_wchar> (c)) + ": " + usage;

        auto index = parts.size() == 4 ? parts[1] : cmd.substring (1);

        if (parts.size() == 4 && cmd.length() != 1)
            return usage;

        if (Fx::usesIndex (c) && ! isHexByte (index))
            return cmd.substring (0, 1) + " needs an index 00..7F, e.g. " + cmd.substring (0, 1) + "1B 01 7F";

        if (! Fx::usesIndex (c) && index.isNotEmpty())
            return cmd.substring (0, 1) + " takes no index, e.g. " + cmd.substring (0, 1) + " 01 7F";

        write.command = static_cast<uint8_t> (c);
        write.index = static_cast<uint8_t> (Fx::usesIndex (c) ? index.getHexValue32() : 0);
        parts.removeRange (0, parts.size() - 2);
    }

    if (parts.size() != 2 || ! isHexByte (parts[0]) || ! isHexByte (parts[1]))
        return usage;

    (isFx ? lastFxFadeText : lastFadeText) = text.trim();
    performUndoable ([this, lo = parts[0].getHexValue32(), hi = parts[1].getHexValue32(), write]
                     { fadeSelection (pendingFadeIn, pendingFadeTarget, lo, hi, write); });
    return {};
}

void PatternEditor::openFadePromptAsync (bool fadeIn, FadeTarget target, juce::Point<int> near)
{
    pendingFadeIn = fadeIn;
    pendingFadeTarget = target;

    juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<PatternEditor> (this), near]
    {
        if (sp == nullptr)
            return;

        const bool isFx = sp->pendingFadeTarget != FadeTarget::velocity;
        const char* what = ! isFx ? "VELOCITY  (MIN MAX)"
                         : sp->pendingFadeTarget == FadeTarget::fx1 ? "FX1  (CMD MIN MAX)" : "FX2  (CMD MIN MAX)";
        auto p = std::make_unique<FillPrompt> (isFx ? sp->lastFxFadeText : sp->lastFadeText,
                                               juce::String (sp->pendingFadeIn ? "FADE IN " : "FADE OUT ") + what,
                                               isFx ? "C1B 01 7F = CC 1B on every row; 01 7F = only rows with a command"
                                                    : "hex 00..7F, e.g. 10 7F");
        p->onSubmit = [sp] (const juce::String& text) { return sp != nullptr ? sp->fadeWithText (text) : juce::String(); };
        sp->showPrompt (std::move (p), near);
    });
}

juce::String PatternEditor::transposeWithText (const juce::String& text)
{
    auto t = text.trim();
    const bool negative = t.startsWithChar ('-');

    if (t.startsWithChar ('+') || negative)
        t = t.substring (1).trim();

    if (t.isEmpty() || ! t.containsOnly ("0123456789") || t.length() > 4)
        return "Enter a whole number of semitones, e.g. 12 or -7";

    const int semitones = (negative ? -1 : 1) * t.getIntValue();
    lastTransposeText = text.trim();
    performUndoable ([this, semitones] { transposeSelection (semitones); });
    return {};
}

void PatternEditor::openTransposePromptAsync (juce::Point<int> near)
{
    juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<PatternEditor> (this), near]
    {
        if (sp != nullptr)
            sp->showTransposePrompt (near);
    });
}

void PatternEditor::showTransposePrompt (juce::Point<int> near)
{
    auto p = std::make_unique<FillPrompt> (lastTransposeText, "TRANSPOSE (SEMITONES)",
                                           "e.g. 12 = octave up, -7 = fifth down (clamped 0..127)");
    p->onSubmit = [this] (const juce::String& text) { return transposeWithText (text); };
    showPrompt (std::move (p), near);
}

void PatternEditor::showFillPrompt (juce::Point<int> near)
{
    auto p = std::make_unique<FillPrompt> (lastFillExpression);
    p->onSubmit = [this] (const juce::String& text) { return fillWithExpression (text); };
    showPrompt (std::move (p), near);
}

void PatternEditor::showPrompt (std::unique_ptr<FillPrompt> p, juce::Point<int> near)
{
    // Replaces an open prompt outright (no close(): its async onClose would reset the new one)
    fillPrompt = std::move (p);
    fillPrompt->onClose = [this] (bool returnFocus)
    {
        fillPrompt.reset();

        if (returnFocus)
            grabKeyboardFocus();
    };

    addAndMakeVisible (*fillPrompt);
    fillPrompt->setTopLeftPosition (near.translated (8, 8));
    fillPrompt->setBounds (fillPrompt->getBounds().constrainedWithin (getLocalBounds().reduced (4)));
    fillPrompt->focus();

    // The context menu's window is still going away and takes the focus with it: grab it
    // again once that has settled (focusGained also forwards it if it lands on the editor)
    for (int delayMs : { 0, 100, 300 })
        juce::Timer::callAfterDelay (delayMs, [sp = juce::Component::SafePointer<PatternEditor> (this)]
        {
            if (sp != nullptr && sp->fillPrompt != nullptr)
                sp->fillPrompt->focus();
        });
}

void PatternEditor::showContextMenu()
{
    const auto rows = getSelectedRows();
    const auto tracks = getSelectedTracks();
    const int count = rows.getLength() * tracks.getLength();
    const auto what = count == 1 ? "Step " + juce::String (rows.getStart() + 1).paddedLeft ('0', 3)
                                       + "  track " + juce::String (tracks.getStart() + 1)
                                 : juce::String (rows.getLength()) + " rows x " + juce::String (tracks.getLength()) + " tracks";
    const bool canPaste = juce::SystemClipboard::getTextFromClipboard().startsWith (clipboardHeaderPrefix);

    juce::PopupMenu m;
    m.addSectionHeader (what);
    m.addItem ("Undo          Cmd+Z", canUndo(), false, [this] { undo(); });
    m.addItem ("Redo    Cmd+Shift+Z", canRedo(), false, [this] { redo(); });
    m.addSeparator();
    m.addItem ("Copy          Cmd+C", [this] { copySelection(); });
    m.addItem ("Cut           Cmd+X", [this] { performUndoable ([this] { cutSelection(); }); });
    m.addItem ("Paste         Cmd+V", canPaste, false, [this] { performUndoable ([this] { paste(); }); });
    m.addSeparator();

    juce::PopupMenu fill;
    // Note values with one row = a 1/16: 1/1 = every 16 rows, 1/2 = every 8, 1/4 = every 4,
    // 1/8 = every 2, 1/16 = every row
    fill.addItem ("1/1",  [this] { performUndoable ([this] { fillSelection (16); }); });
    fill.addItem ("1/2",  [this] { performUndoable ([this] { fillSelection (8); }); });
    fill.addItem ("1/4",  [this] { performUndoable ([this] { fillSelection (4); }); });
    fill.addItem ("1/8",  [this] { performUndoable ([this] { fillSelection (2); }); });
    fill.addItem ("1/16", [this] { performUndoable ([this] { fillSelection (1); }); });
    fill.addSeparator();
    fill.addItem ("Expression...", [this, at = getMouseXYRelative()] { openFillPromptAsync (at); });
    m.addSubMenu ("Fill", fill);
    m.addItem ("Transpose...", [this, at = getMouseXYRelative()] { openTransposePromptAsync (at); });

    juce::PopupMenu fade;
    const auto at = getMouseXYRelative();

    for (auto [name, target] : { std::pair<const char*, FadeTarget> { "Velocity", FadeTarget::velocity },
                                 { "FX1 value", FadeTarget::fx1 }, { "FX2 value", FadeTarget::fx2 } })
    {
        juce::PopupMenu sub;
        sub.addItem ("Fade in...",  [this, target, at] { openFadePromptAsync (true, target, at); });
        sub.addItem ("Fade out...", [this, target, at] { openFadePromptAsync (false, target, at); });
        fade.addSubMenu (name, sub);
    }

    m.addSubMenu ("Fade", fade);

    juce::PopupMenu random;
    random.addItem ("Plain (every row)", [this] { performUndoable ([this] { randomFillSelection(); }); });
    random.addSeparator();

    for (int i = 0; i < RandomStyles::numStyles(); ++i)
        random.addItem (RandomStyles::all()[static_cast<size_t> (i)].name, [this, i] { performUndoable ([this, i] { randomFillStyle (i); }); });

    m.addSubMenu ("Random", random);


    m.addItem ("Clear           DEL", [this] { performUndoable ([this] { clearSelectionContents(); }); });
    m.addItem ("Select column    Cmd+A", [this] { selectAll(); });

    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
}

//==============================================================================
int PatternEditor::pianoKeyToSemitone (juce::juce_wchar c)
{
    // Ableton Live "Computer MIDI Keyboard" layout: the home row plays the white keys
    // (A = C), the row above the black keys (W E . T Y U . O P)
    switch (c)
    {
        case 'a': return 0;   case 'w': return 1;   case 's': return 2;   case 'e': return 3;
        case 'd': return 4;   case 'f': return 5;   case 't': return 6;   case 'g': return 7;
        case 'y': return 8;   case 'h': return 9;   case 'u': return 10;  case 'j': return 11;
        case 'k': return 12;  case 'o': return 13;  case 'l': return 14;  case 'p': return 15;
        case ';': return 16;  case '\'': return 17;
        default:  return -1;
    }
}

int PatternEditor::hexDigit (juce::juce_wchar c)
{
    if (c >= '0' && c <= '9') return static_cast<int> (c - '0');
    if (c >= 'a' && c <= 'f') return static_cast<int> (c - 'a') + 10;
    return -1;
}

bool PatternEditor::keyPressed (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();

    if (preKeyHandler != nullptr && preKeyHandler (key))
        return true;

    // Cmd+Z undo, Cmd+Shift+Z (or Cmd+Y) redo
    if (mods.isCommandDown() && key.getKeyCode() == 'Z')
    {
        if (mods.isShiftDown())  redo();
        else                     undo();

        return true;
    }

    if (mods.isCommandDown() && key.getKeyCode() == 'Y')   { redo(); return true; }

    // Every other key: whatever it changes in the pattern is one undo step
    bool handled = false;
    performUndoable ([&] { handled = handleKey (key); });
    return handled;
}

bool PatternEditor::handleKey (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();
    const auto code = key.getKeyCode();
    const auto ch = juce::CharacterFunctions::toLowerCase (key.getTextCharacter());
    const bool cmd = mods.isCommandDown();
    const bool shift = mods.isShiftDown();
    const bool playing = engine.isPlaying();

    auto notify = [this] { if (onStateChange) onStateChange(); };

    // --- clipboard & selection
    if (cmd && code == 'C')    { copySelection(); return true; }
    if (cmd && code == 'X')    { cutSelection();  return true; }
    if (cmd && code == 'V')    { paste();         return true; }
    if (cmd && code == 'A')    { selectAll();     return true; }

    if (cmd && ! shift && code == 'K')   // toggle slice keys (SK) on the cursor track
    {
        engine.setSliceKeys (cursorTrack, ! engine.isSliceKeys (cursorTrack));
        repaint();
        notify();
        return true;
    }

    if (shift && ! cmd)   // block selection works while playing too
    {
        if (code == juce::KeyPress::upKey)        { extendSelection (-1, 0);  return true; }
        if (code == juce::KeyPress::downKey)      { extendSelection (1, 0);   return true; }
        if (code == juce::KeyPress::pageUpKey)    { extendSelection (-16, 0); return true; }
        if (code == juce::KeyPress::pageDownKey)  { extendSelection (16, 0);  return true; }
        if (code == juce::KeyPress::leftKey)      { extendSelection (0, -1);  return true; }
        if (code == juce::KeyPress::rightKey)     { extendSelection (0, 1);   return true; }
    }

    if (hasSelection() && (code == juce::KeyPress::deleteKey || (code == juce::KeyPress::backspaceKey && ! shift)))
    {
        clearSelectionContents();
        return true;
    }

    // Alt+Tab: MainComponent switches to the mixer
    if (code == juce::KeyPress::tabKey && key.getModifiers().isAltDown())
        return false;

    // Plain navigation drops the selection
    if (! cmd && (code == juce::KeyPress::upKey || code == juce::KeyPress::downKey
                   || code == juce::KeyPress::pageUpKey || code == juce::KeyPress::pageDownKey
                   || code == juce::KeyPress::leftKey || code == juce::KeyPress::rightKey
                   || code == juce::KeyPress::tabKey))
        clearSelection();

    // --- navigation
    if (cmd && code == juce::KeyPress::upKey)        { transpose (shift ? 12 : 1);   return true; }
    if (cmd && code == juce::KeyPress::downKey)      { transpose (shift ? -12 : -1); return true; }
    // Rows are free to move when stopped, and in edit (rec) mode even while playing
    const bool canMoveRows = ! playing || isEditMode();
    if (code == juce::KeyPress::upKey)               { if (canMoveRows) moveCursor (-1);  return true; }
    if (code == juce::KeyPress::downKey)             { if (canMoveRows) moveCursor (1);   return true; }
    if (code == juce::KeyPress::pageUpKey)           { if (canMoveRows) moveCursor (-16); return true; }
    if (code == juce::KeyPress::pageDownKey)         { if (canMoveRows) moveCursor (16);  return true; }
    if (code == juce::KeyPress::homeKey)             { cursorRow = 0; repaint(); return true; }
    if (code == juce::KeyPress::endKey)              { cursorRow = pattern->getLength() - 1; repaint(); return true; }
    if (code == juce::KeyPress::leftKey)             { moveColumn (-1); return true; }
    if (code == juce::KeyPress::rightKey)            { moveColumn (1);  return true; }

    // Tab / Shift+Tab: next / previous track (cursor to its note column)
    if (code == juce::KeyPress::tabKey)
    {
        cursorColumn = 0;
        setCursorTrack ((cursorTrack + (shift ? numTracks - 1 : 1)) % numTracks);
        repaint();
        return true;
    }

    // --- transport / modes
    if (code == juce::KeyPress::spaceKey)            { togglePlay (false); return true; }
    if (code == juce::KeyPress::returnKey)           { togglePlay (true);  return true; }
    if (code == juce::KeyPress::escapeKey)           { setEditMode (! isEditMode()); notify(); return true; }
    if (code == juce::KeyPress::F1Key)               { setOctave (octave - 1); notify(); return true; }
    if (code == juce::KeyPress::F2Key)               { setOctave (octave + 1); notify(); return true; }

    // --- editing
    // (Cmd+I alone loads an instrument - MainComponent)
    if (code == juce::KeyPress::insertKey || (cmd && shift && code == 'I'))          { insertRow(); return true; }
    if (code == juce::KeyPress::backspaceKey && shift)                               { deleteRow(); return true; }
    if (code == juce::KeyPress::backspaceKey)                                        { clearAtCursor (true); return true; }
    if (code == juce::KeyPress::deleteKey)                                           { clearAtCursor(); return true; }

    if (cmd || mods.isCtrlDown() || mods.isAltDown())
        return false;

    const auto& column = getColumns()[static_cast<size_t> (cursorColumn)];

    switch (column.kind)
    {
        case Column::note:
        {
            // On a note, 0-9 set its octave; anywhere else 1 is a note off (= always is)
            if (ch >= '0' && ch <= '9' && isEditMode() && getCursorStep().isNote())
            {
                setNoteOctave (static_cast<int> (ch - '0'));
                return true;
            }

            if (ch == '=' || ch == '1' || ch == '`' || ch == '\\')    { enterNoteOff(); return true; }

            if (handleNoteKey (key))
                return true;

            break;
        }

        case Column::fxCommand:
        {
            const auto upper = static_cast<int> (juce::CharacterFunctions::toUpperCase (ch));

            if (Fx::isValid (upper))   { enterFxCommand (column, static_cast<uint8_t> (upper)); return true; }
            if (ch == '.')             { clearAtCursor(); return true; }
            break;
        }

        case Column::velocity:
        case Column::fxIndex:
        case Column::fxValue:
        {
            const int digit = hexDigit (ch);

            if (digit >= 0)
            {
                enterHexDigit (column, digit);
                return true;
            }

            break;
        }
    }

    // Swallow other plain typing keys so macOS doesn't play its "bonk" alert for them
    // (function / arrow keys have no text character and still bubble up, e.g. F3)
    return juce::CharacterFunctions::isPrintable (key.getTextCharacter());
}

bool PatternEditor::handleNoteKey (const juce::KeyPress& key, bool writeToPattern)
{
    const auto mods = key.getModifiers();

    if (mods.isCommandDown() || mods.isCtrlDown() || mods.isAltDown())
        return false;

    const auto ch = juce::CharacterFunctions::toLowerCase (key.getTextCharacter());
    auto notify = [this] { if (onStateChange) onStateChange(); };

    // Ableton: Z / X octave down / up, C / V velocity down / up by 20
    if (ch == 'z')  { setOctave (octave - 1); notify(); return true; }
    if (ch == 'x')  { setOctave (octave + 1); notify(); return true; }
    if (ch == 'c')  { setDefaultVelocity (juce::jmax (1, defaultVelocity - 20)); notify(); return true; }
    if (ch == 'v')  { setDefaultVelocity (defaultVelocity + 20); notify(); return true; }

    const int semitone = pianoKeyToSemitone (ch);

    if (semitone < 0)
        return false;

    enterNote ((octave + 2) * 12 + semitone, key.getKeyCode(), writeToPattern);   // octave 3: A = C-3 = MIDI 60
    return true;
}

void PatternEditor::releaseNoteKey (bool force)
{
    if (auditionNote >= 0 && (force || ! juce::KeyPress::isKeyCurrentlyDown (auditionKeyCode)))
        stopAudition();
}

bool PatternEditor::keyStateChanged (bool)
{
    releaseNoteKey();
    return false;
}

void PatternEditor::focusLost (FocusChangeType)
{
    stopAudition();
    repaint();
}

void PatternEditor::focusGained (FocusChangeType)
{
    if (fillPrompt != nullptr && ! fillPrompt->isClosing())
        juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<PatternEditor> (this)]
        {
            if (sp != nullptr && sp->fillPrompt != nullptr)
                sp->fillPrompt->focus();
        });
}

//==============================================================================
juce::String PatternEditor::getTooltip()
{
    const auto p = getMouseXYRelative();

    if (p.y >= headerHeight)
        return {};

    const int track = trackAtX (p.x);

    if (track < 0)
        return {};

    if (getSliceKeysButton (track).contains (p))
        return "Slice keys: keyboard notes play this track's sample slices (C-3 = slice 00) - Cmd+K";

    if (hasPluginUI (track) && getPluginUIButton (track).contains (p))
        return "Open the instrument / effect plugin windows of this track";

    if (getMuteButton (track).contains (p))
        return "Mute this track";

    if (getSoloButton (track).contains (p))
        return "Solo this track (Cmd/Alt-click: solo it alone)";

    if (getScopeArea (track).contains (p))
    {
        const auto mode = engine.getMode (track);

        if (mode == TrackerEngine::Mode::plugin && engine.getInstrument (track) != nullptr)
            return "Click to open the instrument window";

        if (mode == TrackerEngine::Mode::sampler)
            return "Click to open the SLICE screen (slices, tune, repitch)";
    }

    return {};
}

void PatternEditor::mouseDown (const juce::MouseEvent& e)
{
    if (fillPrompt != nullptr)
    {
        fillPrompt->close (false);   // a click in the pattern dismisses the fill prompt
        fillPrompt.reset();
    }

    grabKeyboardFocus();
    dragStartRow = -1;

    const int track = trackAtX (e.x);

    // Header: select the track and open its menu
    if (e.y < headerHeight)
    {
        if (track >= 0)
        {
            setCursorTrack (track);
            cursorColumn = 0;
            repaint();

            if (getSliceKeysButton (track).contains (e.getPosition()))
            {
                engine.setSliceKeys (track, ! engine.isSliceKeys (track));
                return;
            }

            // Click a scope: a plugin track opens its instrument window, a sampler track its SLICE
            // screen (slice / tune / repitch); anything else falls through to the track menu
            if (getScopeArea (track).contains (e.getPosition()))
            {
                const auto mode = engine.getMode (track);

                if (mode == TrackerEngine::Mode::plugin && engine.getInstrument (track) != nullptr)
                {
                    engine.showInstrumentEditor (track);
                    return;
                }

                if (mode == TrackerEngine::Mode::sampler && onScopeClicked)
                {
                    onScopeClicked (track);
                    return;
                }
            }

            // Mute / solo are part of the pattern: undoable like any other pattern edit
            if (getMuteButton (track).contains (e.getPosition()))
            {
                performUndoable ([this, track] { engine.setMuted (track, ! engine.isMuted (track)); }, engine.getCurrentPattern());
                return;
            }

            // S toggles; Cmd/Alt-click solos this track alone
            if (getSoloButton (track).contains (e.getPosition()))
            {
                const bool exclusive = e.mods.isCommandDown() || e.mods.isAltDown();

                performUndoable ([this, track, exclusive]
                {
                    if (exclusive)
                        engine.setSoloExclusive (track);
                    else
                        engine.setSoloed (track, ! engine.isSoloed (track));
                }, engine.getCurrentPattern());

                return;
            }

            if (hasPluginUI (track) && getPluginUIButton (track).contains (e.getPosition()))
            {
                showPluginUIs (track);
                return;
            }

            if (onTrackHeaderClicked)
                onTrackHeaderClicked (track);
        }

        return;
    }

    const int row = rowAtY (e.y, getCentreRow());
    const bool rowValid = juce::isPositiveAndBelow (row, pattern->getLength());

    if (e.mods.isPopupMenu())
    {
        // Right-click outside the selection: act on the clicked step
        if (rowValid && track >= 0
             && ! (hasSelection() && getSelectedRows().contains (row) && getSelectedTracks().contains (track)))
        {
            clearSelection();
            cursorRow = row;
            setCursorTrack (track);
            repaint();
        }

        showContextMenu();
        return;
    }

    // Clicks & drags work while playing too. In plain play the cursor row rides the play
    // position, so a click there only picks the track / column; in rec mode it moves the cursor.
    if (! rowValid || track < 0)
        return;

    if (e.mods.isShiftDown())
    {
        // Shift-click: select from the cursor to here
        anchorRow = cursorRow;
        anchorTrack = cursorTrack;
        endRow = row;
        endTrack = track;
        repaint();
        return;
    }

    clearSelection();

    // Pick the column whose characters are nearest the click
    const auto& cols = getColumns();
    int best = 0, bestDist = std::numeric_limits<int>::max();

    for (int i = 0; i < static_cast<int> (cols.size()); ++i)
    {
        const int cx = charX (track, static_cast<float> (cols[static_cast<size_t> (i)].charPos) + static_cast<float> (cols[static_cast<size_t> (i)].width) * 0.5f);
        const int d = std::abs (e.x - cx);

        if (d < bestDist)  { bestDist = d; best = i; }
    }

    // Hold & drag selects a rectangle of steps. The view stays frozen until the button is
    // released, so the rows stay under the mouse; a plain click moves the cursor on release.
    dragCentreRow = getCentreRow();
    dragStartRow = row;
    dragStartTrack = track;
    dragStartColumn = best;
    dragMoved = false;
    dragAutoScroll = 0;
    lastDragPos = e.getPosition();
    repaint();
}

void PatternEditor::updateDragSelection (juce::Point<int> pos)
{
    const int row = juce::jlimit (0, pattern->getLength() - 1, rowAtY (pos.y, dragCentreRow));
    int track = trackAtX (pos.x);

    if (track < 0)
        track = pos.x < tableX + rowNumberWidth ? firstVisibleTrack
                                                : juce::jmin (numTracks, firstVisibleTrack + getNumVisibleTracks()) - 1;

    if (row != dragStartRow || track != dragStartTrack)
        dragMoved = true;

    if (dragMoved)
    {
        anchorRow = dragStartRow;
        anchorTrack = dragStartTrack;
        endRow = row;
        endTrack = track;
        repaint();
    }
}

void PatternEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (! e.mods.isLeftButtonDown() || dragStartRow < 0)
        return;

    lastDragPos = e.getPosition();

    // Above / below the rows: auto-scroll (faster the further out)
    const int top = headerHeight, bottom = getHeight();

    if (e.y < top)              dragAutoScroll = -(1 + (top - e.y) / (rowHeight * 2));
    else if (e.y >= bottom)     dragAutoScroll = 1 + (e.y - bottom) / (rowHeight * 2);
    else                        dragAutoScroll = 0;

    updateDragSelection (lastDragPos);
}

void PatternEditor::mouseUp (const juce::MouseEvent&)
{
    if (dragStartRow < 0)
        return;

    const int row = dragStartRow;
    dragStartRow = -1;
    dragAutoScroll = 0;

    if (! dragMoved)
    {
        // Plain click: move the cursor there (the view re-centres on it)
        cursorRow = row;
        setCursorTrack (dragStartTrack);
        cursorColumn = dragStartColumn;
    }
    else
    {
        // Keep the view where the drag left it: put the cursor on the centre row
        cursorRow = dragCentreRow;
        setCursorTrack (endTrack);
    }

    repaint();
}

void PatternEditor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    // Sideways (or shift+wheel): scroll tracks.  Up/down: move the cursor row.
    const float dx = e.mods.isShiftDown() ? w.deltaY : w.deltaX;

    if (std::abs (dx) > std::abs (e.mods.isShiftDown() ? 0.0f : w.deltaY))
    {
        // Trackpads send many small deltas: accumulate to whole tracks
        horizontalWheel += dx;

        if (std::abs (horizontalWheel) >= 0.15f)
        {
            const int visible = getNumVisibleTracks();
            firstVisibleTrack = juce::jlimit (0, juce::jmax (0, numTracks - visible),
                                              firstVisibleTrack + (horizontalWheel < 0 ? 1 : -1));
            horizontalWheel = 0.0f;
            repaint();
        }

        return;
    }

    if ((! engine.isPlaying() || isEditMode()) && w.deltaY != 0.0f)
        moveCursor (w.deltaY > 0 ? -1 : 1);
}

} // namespace lt
