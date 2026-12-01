#pragma once

#include "TrackerLookAndFeel.h"

namespace lt
{

//==============================================================================
/** The little "Fill > Expression..." prompt: a grey bevelled panel with one text field,
    shown on top of the pattern editor. RETURN applies (stays open showing the error if the
    expression is bad), ESC or clicking elsewhere closes it. */
class FillPrompt  : public juce::Component
{
public:
    /** Returns an error message, or an empty string when the expression was applied. */
    std::function<juce::String (const juce::String&)> onSubmit;
    std::function<void (bool returnFocus)> onClose;   // returnFocus: closed by RETURN / ESC

    explicit FillPrompt (const juce::String& initialText)
    {
        editor.setFont (trackerFont (15.0f));
        editor.setText (initialText, false);
        editor.setSelectAllWhenFocused (true);
        editor.setIndents (4, 3);
        editor.onReturnKey = [this] { submit(); };
        editor.onEscapeKey = [this] { close (true); };
        editor.onFocusLost = [this] { close (false); };
        editor.onTextChange = [this] { setMessage ({}, false); };
        addAndMakeVisible (editor);

        setMessage ({}, false);
        setSize (300, 74);
    }

    void focus()
    {
        editor.grabKeyboardFocus();
        editor.selectAll();
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds();
        g.setColour (Palette::panel);
        g.fillRect (r);
        drawAmigaBevel (g, r, false);

        g.setColour (Palette::panelText);
        g.setFont (trackerFont (13.0f));
        g.drawText ("FILL EXPRESSION", r.reduced (8, 4).removeFromTop (16), juce::Justification::centredLeft);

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
    juce::String message;
    bool isError = false;
    bool closing = false;

    void setMessage (const juce::String& text, bool error)
    {
        message = text.isNotEmpty() ? text : juce::String ("#(5 16) = Euclidean, 5 hits over 16 steps");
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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FillPrompt)
};

} // namespace lt
