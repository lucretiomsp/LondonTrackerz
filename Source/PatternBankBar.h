#pragma once

#include "RandomStyles.h"

#include "TrackerEngine.h"
#include "TrackerLookAndFeel.h"

namespace lt
{

//==============================================================================
/**
    A compact strip of little buttons:   BANK [A][B]..[H]   PATTERN [1][2]..[16]

    A bank button shows that bank's 16 patterns; a pattern button selects the pattern,
    right-click (or Ctrl-click) opens Copy / Cut / Paste / Delete for that pattern.
    While playing, the change is queued (the button blinks) and happens at the end of the
    playing pattern. The playing pattern is green; patterns with content have dark text,
    empty ones grey.
*/
class PatternBankBar  : public juce::Component,
                        private juce::Timer
{
public:
    static constexpr int cellW = 17, cellH = 17, gap = 2, groupGap = 8, labelW = 34;

    explicit PatternBankBar (TrackerEngine& e)  : engine (e)
    {
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
        viewBank = engine.getCurrentPattern() / PatternBank::patternsPerBank;
        startTimerHz (8);
    }

    /** Width needed for all the buttons. */
    static int getIdealWidth()
    {
        return 2 * labelW + PatternBank::numBanks * (cellW + gap) + groupGap
                 + PatternBank::patternsPerBank * (cellW + gap);
    }

    void paint (juce::Graphics& g) override
    {
        const auto current = engine.getCurrentPattern();
        const auto queued = engine.getQueuedPattern();
        const bool playing = engine.getPlayingRow() >= 0;
        const bool blinkOn = (juce::Time::getMillisecondCounter() / 250) % 2 == 0;

        g.setFont (trackerFont (11.0f));
        g.setColour (Palette::panelText);
        g.drawText ("BANK", labelArea (false), juce::Justification::centredRight);
        g.drawText ("PATT", labelArea (true), juce::Justification::centredRight);

        for (int b = 0; b < PatternBank::numBanks; ++b)
        {
            bool hasContent = false;

            for (int p = 0; p < PatternBank::patternsPerBank && ! hasContent; ++p)
                hasContent = ! engine.getPattern (b * PatternBank::patternsPerBank + p).isEmpty();

            const bool holdsCurrent = current / PatternBank::patternsPerBank == b;
            const bool holdsQueued  = queued >= 0 && queued / PatternBank::patternsPerBank == b;

            drawCell (g, bankCell (b), juce::String::charToString (static_cast<juce::juce_wchar> ('A' + b)),
                      b == viewBank, hasContent,
                      holdsCurrent ? (playing ? playingColour : Palette::valueText) : juce::Colour(),
                      holdsQueued && blinkOn);
        }

        for (int p = 0; p < PatternBank::patternsPerBank; ++p)
        {
            const int index = viewBank * PatternBank::patternsPerBank + p;
            const bool isCurrent = index == current;

            drawCell (g, patternCell (p), juce::String (p + 1),
                      isCurrent, ! engine.getPattern (index).isEmpty(),
                      isCurrent ? (playing ? playingColour : Palette::valueText) : juce::Colour(),
                      index == queued && blinkOn);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto pos = e.getPosition();

        for (int b = 0; b < PatternBank::numBanks; ++b)
            if (bankCell (b).contains (pos))
            {
                viewBank = b;
                repaint();
                return;
            }

        for (int p = 0; p < PatternBank::patternsPerBank; ++p)
            if (patternCell (p).contains (pos))
            {
                const int index = viewBank * PatternBank::patternsPerBank + p;

                if (e.mods.isPopupMenu())
                    showPatternMenu (index, p);
                else
                    engine.selectPattern (index);

                repaint();
                return;
            }
    }

    /** Cmd+C / Cmd+V while the mouse is over a pattern button copies / pastes that pattern.
        Returns true if the key was used. */
    bool handleClipboardKey (const juce::KeyPress& key)
    {
        const auto mods = key.getModifiers();

        if (! mods.isCommandDown() || mods.isShiftDown() || ! isMouseOver (true))
            return false;

        const int c = key.getKeyCode();

        if (c != 'C' && c != 'V')
            return false;

        const auto pos = getMouseXYRelative();

        for (int p = 0; p < PatternBank::patternsPerBank; ++p)
            if (patternCell (p).contains (pos))
            {
                const int index = viewBank * PatternBank::patternsPerBank + p;

                if (c == 'C')
                    copyPattern (index);
                else if (Pattern::isPatternClipboardText (juce::SystemClipboard::getTextFromClipboard()))
                {
                    auto doPaste = [this, index] { pastePattern (index); };

                    if (performEdit != nullptr)  performEdit (index, doPaste);
                    else                         doPaste();
                }
                else
                    return false;

                return true;
            }

        return false;
    }

    //==============================================================================
    /** Whole-pattern clipboard (system clipboard, so it works across projects/instances). */
    void copyPattern (int index)
    {
        juce::SystemClipboard::copyTextToClipboard (engine.getPattern (index).toClipboardText());
    }

    /** Overwrites pattern `index` (steps + length) with the clipboard's pattern, if it holds one. */
    void pastePattern (int index)
    {
        engine.getPattern (index).pasteFromClipboardText (juce::SystemClipboard::getTextFromClipboard());
        repaint();
    }

    /** Empties the pattern and gives it the default length and no swing again. */
    void deletePattern (int index)
    {
        auto& pattern = engine.getPattern (index);
        pattern.clear();
        pattern.setLength (Pattern::defaultLength);
        pattern.setSwing (Pattern::noSwing);
        repaint();
    }

    /** Runs a menu edit of pattern `index` (Cut / Paste / Delete), so it can be made undoable.
        Not set: the edit just runs. */
    std::function<void (int index, const std::function<void()>& edit)> performEdit;

    /** Random fill of the whole pattern `index` (all tracks, all rows); style -1 = plain, else an
        index into RandomStyles::all(). Set by MainComponent (needs the editor's scale + undo). */
    std::function<void (int index, int style)> onRandom;

private:
    void showPatternMenu (int index, int cell)
    {
        const bool empty = engine.getPattern (index).isEmpty();
        const bool canPaste = Pattern::isPatternClipboardText (juce::SystemClipboard::getTextFromClipboard());

        juce::PopupMenu m;
        m.addSectionHeader ("Pattern " + PatternBank::getName (index));
        auto edit = [this, index] (std::function<void()> f)
        {
            if (performEdit != nullptr)  performEdit (index, f);
            else                         f();
        };

        m.addItem ("Copy",   [this, index] { copyPattern (index); });
        m.addItem ("Cut",    ! empty, false, [this, index, edit] { copyPattern (index); edit ([this, index] { deletePattern (index); }); });
        m.addItem ("Paste",  canPaste, false, [this, index, edit] { edit ([this, index] { pastePattern (index); }); });
        m.addSeparator();
        m.addItem ("Delete", [this, index, edit] { edit ([this, index] { deletePattern (index); }); });

        if (onRandom != nullptr)
        {
            juce::PopupMenu random;
            random.addItem ("Plain (every row)", [this, index] { onRandom (index, -1); });
            random.addSeparator();

            for (int i = 0; i < RandomStyles::numStyles(); ++i)
                random.addItem (RandomStyles::all()[static_cast<size_t> (i)].name, [this, index, i] { onRandom (index, i); });

            m.addSeparator();
            m.addSubMenu ("Random (all tracks)", random);
        }

        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (patternCell (cell))));
    }

    TrackerEngine& engine;
    int viewBank = 0;
    int lastCurrent = -1;

    static inline const juce::Colour playingColour { 0xff66ff66 };

    int top() const                                 { return (getHeight() - cellH) / 2; }

    juce::Rectangle<int> labelArea (bool patterns) const
    {
        const int x = patterns ? labelW + PatternBank::numBanks * (cellW + gap) + groupGap : 0;
        return { x, 0, labelW - 4, getHeight() };
    }

    juce::Rectangle<int> bankCell (int b) const     { return { labelW + b * (cellW + gap), top(), cellW, cellH }; }

    juce::Rectangle<int> patternCell (int p) const
    {
        return { labelArea (true).getX() + labelW + p * (cellW + gap), top(), cellW, cellH };
    }

    /** selected: sunken black cell; marker: text colour of the selected cell (transparent = default);
        flash: queued, drawn highlighted. */
    static void drawCell (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& text,
                          bool selected, bool hasContent, juce::Colour marker, bool flash)
    {
        if (flash)
        {
            g.setColour (Palette::accent);
            g.fillRect (r);
            drawAmigaBevel (g, r, false, 1);
            g.setColour (Palette::panelText);
        }
        else if (selected)
        {
            g.setColour (Palette::valueBg);
            g.fillRect (r);
            drawAmigaBevel (g, r, true, 1);
            g.setColour (marker.isTransparent() ? Palette::accent : marker);
        }
        else
        {
            g.setColour (Palette::panel);
            g.fillRect (r);
            drawAmigaBevel (g, r, false, 1);
            // A bank holding the current pattern (not shown): dark green when playing, white when stopped
            g.setColour (marker == playingColour   ? juce::Colour (0xff0e5a0e)
                         : ! marker.isTransparent() ? Palette::panelTextHi
                         : hasContent               ? Palette::panelText
                                                    : juce::Colour (0xff5e5e5e));
        }

        g.setFont (trackerFont (text.length() > 1 ? 10.0f : 11.0f));
        g.drawText (text, r, juce::Justification::centred, false);
    }

    void timerCallback() override
    {
        // Follow the current pattern's bank when it changes (queued switch, or picked elsewhere)
        if (const auto current = engine.getCurrentPattern(); current != lastCurrent)
        {
            lastCurrent = current;
            viewBank = current / PatternBank::patternsPerBank;
        }

        repaint();
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PatternBankBar)
};

} // namespace lt
