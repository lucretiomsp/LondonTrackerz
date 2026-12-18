#pragma once

#include "TrackerLookAndFeel.h"

namespace lt
{

//==============================================================================
/** Small bevelled arrow button with auto-repeat, ProTracker style. */
class ArrowButton  : public juce::Button
{
public:
    ArrowButton (bool pointsUp) : juce::Button (pointsUp ? "up" : "down"), up (pointsUp)
    {
        setRepeatSpeed (350, 60);
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
    }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        auto r = getLocalBounds();
        g.setColour (highlighted ? Palette::panel.brighter (0.08f) : Palette::panel);
        g.fillRect (r);
        drawAmigaBevel (g, r, down);

        auto a = r.toFloat().reduced (static_cast<float> (r.getWidth()) * 0.3f, static_cast<float> (r.getHeight()) * 0.32f);

        if (down)
            a.translate (1.0f, 1.0f);

        juce::Path p;

        if (up)  p.addTriangle (a.getCentreX(), a.getY(), a.getRight(), a.getBottom(), a.getX(), a.getBottom());
        else     p.addTriangle (a.getX(), a.getY(), a.getRight(), a.getY(), a.getCentreX(), a.getBottom());

        g.setColour (Palette::panelText);
        g.fillPath (p);
    }

private:
    bool up;
};

//==============================================================================
/**
    "BPM  125 ▲▼" — a labelled numeric box with up/down arrows.
    Also: mouse wheel / vertical drag to change, shift for coarse steps, double-click to type.
*/
class ValueBox  : public juce::Component
{
public:
    ValueBox (juce::String labelText, int minValue, int maxValue, int defaultValue,
              int smallStep = 1, int bigStep = 10)
        : label (std::move (labelText)), minV (minValue), maxV (maxValue), value (defaultValue),
          step (smallStep), coarseStep (bigStep)
    {
        addAndMakeVisible (upButton);
        addAndMakeVisible (downButton);
        upButton.onClick   = [this] { nudge (+1); };
        downButton.onClick = [this] { nudge (-1); };

        editor.setJustification (juce::Justification::centred);
        editor.setFont (trackerFont (15.0f));
        editor.onReturnKey = [this] { commitEditor(); };
        editor.onEscapeKey = [this] { editor.setVisible (false); };
        editor.onFocusLost = [this] { commitEditor(); };
        addChildComponent (editor);

        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
    }

    std::function<void (int)> onValueChange;
    std::function<juce::String (int)> formatter = [] (int v) { return juce::String (v); };
    std::function<int (const juce::String&)> parser = [] (const juce::String& s) { return s.getIntValue(); };

    int getValue() const noexcept       { return value; }

    void setValue (int newValue, juce::NotificationType n = juce::sendNotificationSync)
    {
        newValue = juce::jlimit (minV, maxV, newValue);

        if (newValue == value)
            return;

        value = newValue;
        repaint();

        if (n != juce::dontSendNotification && onValueChange)
            onValueChange (value);
    }

    void setLabelWidth (int w)          { labelWidth = w; resized(); }

    //==============================================================================
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds();
        drawPanel (g, r);

        g.setColour (Palette::panelText);
        g.setFont (trackerFont (14.0f));
        g.drawText (label, r.removeFromLeft (labelWidth).withTrimmedLeft (6), juce::Justification::centredLeft);

        auto vb = getValueArea();
        g.setColour (Palette::valueBg);
        g.fillRect (vb);
        drawAmigaBevel (g, vb, true, 1);
        g.setColour (Palette::valueText);
        g.setFont (trackerFont (15.0f));
        g.drawText (formatter (value), vb, juce::Justification::centred);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (2);
        auto arrows = r.removeFromRight (r.getHeight() * 2);
        upButton.setBounds (arrows.removeFromLeft (arrows.getWidth() / 2));
        downButton.setBounds (arrows);
        editor.setBounds (getValueArea());
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (w.deltaY != 0.0f)
            nudge (w.deltaY > 0 ? 1 : -1, e.mods.isShiftDown());
    }

    void mouseDown (const juce::MouseEvent&) override       { dragStartValue = value; }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const int delta = -e.getDistanceFromDragStartY() / 4;
        setValue (dragStartValue + delta * (e.mods.isShiftDown() ? coarseStep : step));
    }

    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        editor.setText (formatter (value), false);
        editor.setVisible (true);
        editor.grabKeyboardFocus();
        editor.selectAll();
    }

private:
    juce::String label;
    int minV, maxV, value, step, coarseStep, dragStartValue = 0;
    int labelWidth = 80;
    ArrowButton upButton { true }, downButton { false };
    juce::TextEditor editor;

    juce::Rectangle<int> getValueArea() const
    {
        auto r = getLocalBounds().reduced (3);
        r.removeFromLeft (labelWidth);
        r.removeFromRight (r.getHeight() * 2 + 2);
        return r;
    }

    void nudge (int direction, bool coarse = false)
    {
        const bool shift = coarse || juce::ModifierKeys::currentModifiers.isShiftDown();
        setValue (value + direction * (shift ? coarseStep : step));
    }

    void commitEditor()
    {
        if (! editor.isVisible())
            return;

        editor.setVisible (false);
        setValue (parser (editor.getText()));
    }
};

//==============================================================================
/** Bevelled grey panel with a sunken black text display, e.g. the sample name. */
class InfoBox  : public juce::Component
{
public:
    InfoBox (juce::String labelText) : label (std::move (labelText)) {}

    void setText (const juce::String& t)    { if (t != text) { text = t; repaint(); } }
    void setTextColour (juce::Colour c)     { colour = c; repaint(); }
    void setLabelWidth (int w)              { labelWidth = w; repaint(); }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds();
        drawPanel (g, r);

        g.setFont (trackerFont (14.0f));
        g.setColour (Palette::panelText);
        g.drawText (label, r.removeFromLeft (labelWidth).withTrimmedLeft (6), juce::Justification::centredLeft);

        auto vb = r.reduced (3);
        g.setColour (Palette::valueBg);
        g.fillRect (vb);
        drawAmigaBevel (g, vb, true, 1);
        g.setColour (colour);
        g.setFont (trackerFont (15.0f));
        g.drawText (text, vb.reduced (6, 0), juce::Justification::centredLeft, true);
    }

private:
    juce::String label, text;
    juce::Colour colour = Palette::valueText;
    int labelWidth = 80;
};

} // namespace lt
