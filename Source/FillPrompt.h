#pragma once

#include "TrackerLookAndFeel.h"

namespace lt
{

//==============================================================================
/** The little one-line prompt ("Fill > Expression...", "Transpose..."): a grey bevelled
    panel with a title, one text field and a hint / error line, shown on top of the pattern editor. RETURN applies (stays open showing the error if the
    expression is bad), ESC closes it; PatternEditor closes it on a click in the pattern.
    It deliberately does not close on focus loss: the closing context menu and the app's
    "refocus the pattern after a menu" calls bounce the focus around while it opens -
    PatternEditor hands the focus back to it instead (focusGained). */
class FillPrompt  : public juce::Component
{
public:
    /** Returns an error message, or an empty string when the expression was applied. */
    std::function<juce::String (const juce::String&)> onSubmit;
    std::function<void (bool returnFocus)> onClose;   // returnFocus: closed by RETURN / ESC

    explicit FillPrompt (const juce::String& initialText,
                         const juce::String& titleText = "FILL EXPRESSION",
                         const juce::String& hintText = "#(5 16) euclidean = 5 hits over 16 steps")
        : title (titleText), hint (hintText)
    {
        editor.setFont (trackerFont (15.0f));
        editor.setText (initialText, false);
        editor.setSelectAllWhenFocused (true);
        editor.setIndents (4, 3);
        editor.onReturnKey = [this] { submit(); };
        editor.onEscapeKey = [this] { close (true); };
        editor.onTextChange = [this] { setMessage ({}, false); };
        addAndMakeVisible (editor);

        setMessage ({}, false);
        setSize (300, 74);
    }

    void focus()
    {
        if (closing || ! isShowing())
            return;

        if (! editor.hasKeyboardFocus (false))
        {
            editor.grabKeyboardFocus();
            editor.selectAll();
        }
    }

    bool isClosing() const noexcept     { return closing; }
    bool isTyping() const               { return editor.hasKeyboardFocus (false); }
    juce::String getText() const        { return editor.getText(); }

    void close (bool returnFocus)
    {
        if (closing)
            return;

        closing = true;

        // onClose deletes this component, so do it once the callbacks have unwound
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<FillPrompt> (this), returnFocus]
        {
            if (safe != nullptr && safe->onClose)
                safe->onClose (returnFocus);
        });
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds();
        g.setColour (Palette::panel);
        g.fillRect (r);
        drawAmigaBevel (g, r, false);

        g.setColour (Palette::panelText);
        g.setFont (trackerFont (13.0f));
        g.drawText (title, r.reduced (8, 4).removeFromTop (16), juce::Justification::centredLeft);

        g.setColour (isError ? juce::Colour (0xff990000) : Palette::panelText);
        g.setFont (trackerFont (12.0f, false));
        g.drawFittedText (message, r.reduced (8, 4).removeFromBottom (16), juce::Justification::centredLeft, 1, 0.8f);
    }

    void resized() override
    {
        editor.setBounds (getLocalBounds().reduced (8, 0).withTrimmedTop (22).withHeight (26));
    }

private:
    juce::TextEditor editor;
    juce::String title, hint;
    juce::String message;
    bool isError = false;
    bool closing = false;

    void setMessage (const juce::String& text, bool error)
    {
        message = text.isNotEmpty() ? text : hint;
        isError = error;
        repaint();
    }

    void submit()
    {
        const auto error = onSubmit ? onSubmit (editor.getText()) : juce::String();

        if (error.isNotEmpty())
            setMessage (error, true);
        else
            close (true);
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FillPrompt)
};

} // namespace lt
