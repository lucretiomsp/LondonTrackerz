#include "PatternEditor.h"

namespace lt
{

namespace
{
    constexpr float fontHeight = 17.0f;
    constexpr float cellPadChars = 1.5f;
    constexpr float noteToVelGapChars = 1.5f;
    constexpr float cellChars = cellPadChars + 3.0f + noteToVelGapChars + 4.0f + cellPadChars;
}

PatternEditor::PatternEditor (TrackerEngine& e)
    : engine (e), pattern (e.getPattern())
{
    setWantsKeyboardFocus (true);
    setOpaque (true);
    pattern.addChangeListener (this);
    startTimerHz (60);
}

PatternEditor::~PatternEditor()
{
    stopAudition();
    pattern.removeChangeListener (this);
}

//==============================================================================
void PatternEditor::setOctave (int o)
{
    octave = juce::jlimit (0, 8, o);
}

void PatternEditor::setEditMode (bool shouldEdit)
{
    editMode = shouldEdit;
    repaint();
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

int PatternEditor::getCentreRow() const
{
    const auto playing = engine.getPlayingRow();
    return playing >= 0 ? playing : cursorRow;
}

//==============================================================================
void PatternEditor::timerCallback()
{
    const auto playRow = engine.getPlayingRow();

    if (playRow != lastPlayingRow)
    {
        // While playing, the cursor rides the play position (live recording, as in ProTracker)
        if (playRow >= 0)
            cursorRow = playRow;

        const bool stateChanged = (playRow < 0) != (lastPlayingRow < 0);
        lastPlayingRow = playRow;
        repaint();

        if (stateChanged && onStateChange)
            onStateChange();
    }

    if (cursorRow >= pattern.getLength())
    {
        cursorRow = pattern.getLength() - 1;
        repaint();
    }
}

//==============================================================================
void PatternEditor::resized()
{
    auto font = trackerFont (fontHeight);
    charWidth = juce::GlyphArrangement::getStringWidth (font, "0");
    rowHeight = juce::roundToInt (fontHeight * 1.15f);

    const int tableWidth = juce::roundToInt (charWidth * ((float) rowNumberChars + 2.0f + cellChars)) + 8;
    tableArea = getLocalBounds().withSizeKeepingCentre (juce::jmin (getWidth(), tableWidth), getHeight());
}

juce::Rectangle<int> PatternEditor::getTrackCellArea() const
{
    const int rowNumWidth = juce::roundToInt (charWidth * ((float) rowNumberChars + 2.0f));
    return tableArea.withTrimmedLeft (rowNumWidth);
}

int PatternEditor::columnX (int column) const
{
    if (column == noteColumn)
        return juce::roundToInt (charWidth * cellPadChars);

    return juce::roundToInt (charWidth * (cellPadChars + 3.0f + noteToVelGapChars + (float) (column - vel1)));
}

void PatternEditor::paint (juce::Graphics& g)
{
    g.fillAll (Palette::patternBg);

    const auto font = trackerFont (fontHeight);
    g.setFont (font);

    const int headerHeight = rowHeight + 8;
    const auto cell = getTrackCellArea();

    // --- header
    {
        auto header = getLocalBounds().removeFromTop (headerHeight);
        drawPanel (g, header);

        g.setColour (Palette::panelText);
        g.setFont (trackerFont (14.0f));
        g.drawText ("ROW", tableArea.withY (header.getY()).withHeight (header.getHeight()).withWidth (cell.getX() - tableArea.getX()),
                    juce::Justification::centred);
        g.drawText ("TRACK 01", cell.withY (header.getY()).withHeight (header.getHeight()), juce::Justification::centred);
        g.setFont (font);
    }

    auto body = getLocalBounds().withTrimmedTop (headerHeight);
    const int visibleRows = body.getHeight() / rowHeight + 1;
    const int centreIndex = (body.getHeight() / rowHeight) / 2;
    const int centreRow = getCentreRow();
    const int length = pattern.getLength();
    const int playRow = engine.getPlayingRow();
    const int rowsPerBeat = 4;

    g.reduceClipRegion (body);

    for (int i = 0; i < visibleRows; ++i)
    {
        const int row = centreRow + i - centreIndex;
        const int y = body.getY() + i * rowHeight;

        if (row < 0 || row >= length)
            continue;

        auto rowArea = juce::Rectangle<int> (tableArea.getX(), y, tableArea.getWidth(), rowHeight);

        // Backgrounds: bars & beats, then the centre "edit line"
        if (row == centreRow)
        {
            g.setColour (editMode ? Palette::centreBarRec : Palette::centreBar);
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

        // Row number
        auto numArea = rowArea.withRight (cell.getX()).withTrimmedLeft (juce::roundToInt (charWidth * 0.5f));

        if (row == playRow)
        {
            g.setColour (Palette::playRow.brighter (0.4f));
            g.fillRect (numArea.removeFromLeft (3).reduced (0, 2));
        }

        g.setColour (row % rowsPerBeat == 0 ? Palette::rowNumberBar : Palette::rowNumber);
        g.drawText (juce::String (row).paddedLeft ('0', rowNumberChars),
                    rowArea.withRight (cell.getX()).withTrimmedLeft (juce::roundToInt (charWidth)), juce::Justification::centredLeft, false);

        // Cursor
        if (row == cursorRow && hasKeyboardFocus (true))
        {
            const int cx = cell.getX() + columnX (cursorColumn);
            const int cw = juce::roundToInt (charWidth * (cursorColumn == noteColumn ? 3.0f : 1.0f));
            g.setColour (Palette::cursor.withAlpha (0.55f));
            g.fillRect (cx - 1, y + 1, cw + 2, rowHeight - 2);
        }

        // Cell contents
        const auto step = pattern.getStep (row);
        const auto noteText = NoteNames::toString (step);

        g.setColour (step.isNote() ? Palette::noteText : (step.isNoteOff() ? Palette::noteOffText : Palette::emptyText));
        g.drawText (noteText, cell.getX() + columnX (noteColumn), y, juce::roundToInt (charWidth * 3.5f), rowHeight,
                    juce::Justification::centredLeft, false);

        g.setColour (step.isNote() ? Palette::velocityText : Palette::emptyText);
        g.drawText (step.isNote() ? juce::String::toHexString ((int) step.velocity).toUpperCase().paddedLeft ('0', 4) : juce::String ("...."),
                    cell.getX() + columnX (vel1), y, juce::roundToInt (charWidth * 4.5f), rowHeight,
                    juce::Justification::centredLeft, false);
    }

    // Column separators
    g.setColour (Palette::separator);
    g.fillRect (cell.getX(), body.getY(), 1, body.getHeight());
    g.fillRect (cell.getRight() - 1, body.getY(), 1, body.getHeight());
    g.fillRect (tableArea.getX(), body.getY(), 1, body.getHeight());
}

//==============================================================================
void PatternEditor::moveCursor (int delta)
{
    const int length = pattern.getLength();
    cursorRow = ((cursorRow + delta) % length + length) % length;
    repaint();
}

void PatternEditor::advance()
{
    // While playing, the play position drives the cursor: don't advance
    if (! engine.isPlaying())
        moveCursor (editStep);
}

void PatternEditor::enterNote (int note, int keyCode)
{
    note = juce::jlimit (0, 127, note);

    // Audition through the MIDI 2.0 path (skip auto-repeats of a held key)
    if (! (auditionNote == note && auditionKeyCode == keyCode))
    {
        stopAudition();
        engine.auditionNoteOn (note, defaultVelocity);
        auditionNote = note;
        auditionKeyCode = keyCode;
    }

    if (! editMode)
        return;

    Step s;
    s.note = note;
    s.velocity = defaultVelocity;
    pattern.setStep (cursorRow, s);
    advance();
}

void PatternEditor::enterNoteOff()
{
    if (! editMode)
        return;

    Step s;
    s.note = Step::noteOff;
    pattern.setStep (cursorRow, s);
    advance();
}

void PatternEditor::enterVelocityDigit (int digit)
{
    if (! editMode)
        return;

    auto s = pattern.getStep (cursorRow);

    if (! s.isNote())
        return;

    const int shift = (3 - (cursorColumn - vel1)) * 4;
    s.velocity = (uint16_t) ((s.velocity & ~(0xf << shift)) | (digit << shift));
    pattern.setStep (cursorRow, s);

    // Type the 4 hex digits left to right, then drop down a row
    if (cursorColumn < vel4)
    {
        ++cursorColumn;
    }
    else
    {
        cursorColumn = vel1;
        advance();
    }

    repaint();
}

void PatternEditor::clearStep()
{
    if (! editMode)
        return;

    pattern.setStep (cursorRow, {});
    advance();
}

void PatternEditor::insertRow()
{
    if (! editMode)
        return;

    for (int r = pattern.getLength() - 1; r > cursorRow; --r)
        pattern.setStep (r, pattern.getStep (r - 1));

    pattern.setStep (cursorRow, {});
}

void PatternEditor::deleteRow()
{
    if (! editMode)
        return;

    const int length = pattern.getLength();

    for (int r = cursorRow; r < length - 1; ++r)
        pattern.setStep (r, pattern.getStep (r + 1));

    pattern.setStep (length - 1, {});
}

void PatternEditor::transpose (int semitones)
{
    if (! editMode)
        return;

    auto s = pattern.getStep (cursorRow);

    if (s.isNote())
    {
        s.note = juce::jlimit (0, 127, s.note + semitones);
        pattern.setStep (cursorRow, s);
        stopAudition();
        engine.auditionNoteOn (s.note, s.velocity);
        engine.auditionNoteOff (s.note);
    }
}

void PatternEditor::stopAudition()
{
    if (auditionNote >= 0)
    {
        engine.auditionNoteOff (auditionNote);
        auditionNote = -1;
        auditionKeyCode = 0;
    }
}

//==============================================================================
int PatternEditor::pianoKeyToSemitone (juce::juce_wchar c)
{
    // FastTracker / ProTracker layout: two octaves on the QWERTY keyboard
    switch (c)
    {
        case 'z': return 0;   case 's': return 1;   case 'x': return 2;   case 'd': return 3;
        case 'c': return 4;   case 'v': return 5;   case 'g': return 6;   case 'b': return 7;
        case 'h': return 8;   case 'n': return 9;   case 'j': return 10;  case 'm': return 11;
        case ',': return 12;  case 'l': return 13;  case '.': return 14;  case ';': return 15;
        case '/': return 16;

        case 'q': return 12;  case '2': return 13;  case 'w': return 14;  case '3': return 15;
        case 'e': return 16;  case 'r': return 17;  case '5': return 18;  case 't': return 19;
        case '6': return 20;  case 'y': return 21;  case '7': return 22;  case 'u': return 23;
        case 'i': return 24;  case '9': return 25;  case 'o': return 26;  case '0': return 27;
        case 'p': return 28;
        default:  return -1;
    }
}

int PatternEditor::hexDigit (juce::juce_wchar c)
{
    if (c >= '0' && c <= '9') return (int) (c - '0');
    if (c >= 'a' && c <= 'f') return (int) (c - 'a') + 10;
    return -1;
}

bool PatternEditor::keyPressed (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();
    const auto code = key.getKeyCode();
    const auto ch = juce::CharacterFunctions::toLowerCase (key.getTextCharacter());
    const bool cmd = mods.isCommandDown();

    auto notify = [this] { if (onStateChange) onStateChange(); };

    // --- navigation
    if (cmd && code == juce::KeyPress::upKey)        { transpose (mods.isShiftDown() ? 12 : 1);   return true; }
    if (cmd && code == juce::KeyPress::downKey)      { transpose (mods.isShiftDown() ? -12 : -1); return true; }
    if (code == juce::KeyPress::upKey)               { if (! engine.isPlaying()) moveCursor (-1); return true; }
    if (code == juce::KeyPress::downKey)             { if (! engine.isPlaying()) moveCursor (1);  return true; }
    if (code == juce::KeyPress::pageUpKey)           { if (! engine.isPlaying()) moveCursor (-16); return true; }
    if (code == juce::KeyPress::pageDownKey)         { if (! engine.isPlaying()) moveCursor (16);  return true; }
    if (code == juce::KeyPress::homeKey)             { cursorRow = 0; repaint(); return true; }
    if (code == juce::KeyPress::endKey)              { cursorRow = pattern.getLength() - 1; repaint(); return true; }
    if (code == juce::KeyPress::leftKey)             { cursorColumn = (cursorColumn + numColumns - 1) % numColumns; repaint(); return true; }
    if (code == juce::KeyPress::rightKey)            { cursorColumn = (cursorColumn + 1) % numColumns; repaint(); return true; }
    if (code == juce::KeyPress::tabKey)              { cursorColumn = mods.isShiftDown() ? vel1 : noteColumn; repaint(); return true; }

    // --- transport / modes
    if (code == juce::KeyPress::spaceKey)            { togglePlay (false); return true; }
    if (code == juce::KeyPress::returnKey)           { togglePlay (true);  return true; }
    if (code == juce::KeyPress::escapeKey)           { setEditMode (! editMode); notify(); return true; }
    if (code == juce::KeyPress::F1Key)               { setOctave (octave - 1); notify(); return true; }
    if (code == juce::KeyPress::F2Key)               { setOctave (octave + 1); notify(); return true; }

    // --- editing
    if (code == juce::KeyPress::insertKey || (cmd && ch == 'i'))                     { insertRow(); return true; }
    if (code == juce::KeyPress::backspaceKey && mods.isShiftDown())                  { deleteRow(); return true; }
    if (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey)   { clearStep(); return true; }

    if (cmd || mods.isCtrlDown() || mods.isAltDown())
        return false;

    if (cursorColumn == noteColumn)
    {
        if (ch == '1' || ch == '`' || ch == '\\')    { enterNoteOff(); return true; }

        const int semitone = pianoKeyToSemitone (ch);

        if (semitone >= 0)
        {
            enterNote ((octave + 1) * 12 + semitone, code);
            return true;
        }
    }
    else
    {
        const int digit = hexDigit (ch);

        if (digit >= 0)
        {
            enterVelocityDigit (digit);
            return true;
        }
    }

    return false;
}

bool PatternEditor::keyStateChanged (bool)
{
    if (auditionNote >= 0 && ! juce::KeyPress::isKeyCurrentlyDown (auditionKeyCode))
        stopAudition();

    return false;
}

void PatternEditor::focusLost (FocusChangeType)
{
    stopAudition();
    repaint();
}

//==============================================================================
void PatternEditor::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();

    const int headerHeight = rowHeight + 8;
    const int bodyHeight = getHeight() - headerHeight;
    const int centreIndex = (bodyHeight / rowHeight) / 2;

    if (e.y < headerHeight || engine.isPlaying())
        return;

    const int row = getCentreRow() + (e.y - headerHeight) / rowHeight - centreIndex;

    if (juce::isPositiveAndBelow (row, pattern.getLength()))
        cursorRow = row;

    const int relX = e.x - getTrackCellArea().getX();

    if (relX >= 0)
    {
        cursorColumn = noteColumn;

        for (int c = vel1; c <= vel4; ++c)
            if (relX >= columnX (c))
                cursorColumn = c;
    }

    repaint();
}

void PatternEditor::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (! engine.isPlaying() && w.deltaY != 0.0f)
        moveCursor (w.deltaY > 0 ? -1 : 1);
}

} // namespace lt
