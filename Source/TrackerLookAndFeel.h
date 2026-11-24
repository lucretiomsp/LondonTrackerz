#pragma once

#include <JuceHeader.h>

namespace lt
{

//==============================================================================
/** The ProTracker 2.x palette: grey bevelled panels, black pattern area. */
namespace Palette
{
    const juce::Colour panel        { 0xff888888 };
    const juce::Colour bevelLight   { 0xffbbbbbb };
    const juce::Colour bevelDark    { 0xff555555 };
    const juce::Colour panelText    { 0xff000000 };
    const juce::Colour panelTextHi  { 0xffffffff };

    const juce::Colour patternBg    { 0xff000000 };
    const juce::Colour beatRow      { 0xff121216 };
    const juce::Colour barRow       { 0xff1e1e26 };
    const juce::Colour rowNumber    { 0xff8a8a8a };
    const juce::Colour rowNumberBar { 0xffcccccc };
    const juce::Colour noteText     { 0xffeeeeee };
    const juce::Colour velocityText { 0xff88ccff };
    const juce::Colour emptyText    { 0xff4a4a4a };
    const juce::Colour noteOffText  { 0xffbbbbbb };
    const juce::Colour fxCommand    { 0xffffcc55 };
    const juce::Colour fxIndex      { 0xffcc99ff };
    const juce::Colour fxValue      { 0xff99ee99 };

    const juce::Colour centreBar    { 0xff3a3a5a };   // the PT centre "edit line"
    const juce::Colour centreBarRec { 0xff6a2a2a };   // red tint when EDIT (record) mode is on
    const juce::Colour playRow      { 0xff2c5a2c };
    const juce::Colour cursor       { 0xffaaaaff };
    const juce::Colour selection    { 0x553366ff };
    const juce::Colour separator    { 0xff555555 };

    const juce::Colour valueBg      { 0xff000000 };
    const juce::Colour valueText    { 0xffeeeeee };
    const juce::Colour accent       { 0xffffdd55 };
}

inline juce::Font trackerFont (float height, bool bold = true)
{
    return juce::Font (juce::FontOptions()
                         .withName (juce::Font::getDefaultMonospacedFontName())
                         .withHeight (height)
                         .withStyle (bold ? "Bold" : "Regular"));
}

/** Classic raised (or sunken) Amiga bevel. */
inline void drawAmigaBevel (juce::Graphics& g, juce::Rectangle<int> r, bool sunken, int thickness = 2)
{
    const auto tl = sunken ? Palette::bevelDark : Palette::bevelLight;
    const auto br = sunken ? Palette::bevelLight : Palette::bevelDark;

    for (int i = 0; i < thickness; ++i)
    {
        auto b = r.reduced (i);
        g.setColour (tl);
        g.fillRect (b.getX(), b.getY(), b.getWidth() - 1, 1);
        g.fillRect (b.getX(), b.getY(), 1, b.getHeight() - 1);
        g.setColour (br);
        g.fillRect (b.getX() + 1, b.getBottom() - 1, b.getWidth() - 1, 1);
        g.fillRect (b.getRight() - 1, b.getY() + 1, 1, b.getHeight() - 1);
    }
}

inline void drawPanel (juce::Graphics& g, juce::Rectangle<int> r)
{
    g.setColour (Palette::panel);
    g.fillRect (r);
    drawAmigaBevel (g, r, false);
}

//==============================================================================
class TrackerLookAndFeel  : public juce::LookAndFeel_V4
{
public:
    TrackerLookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, Palette::panel);
        setColour (juce::DocumentWindow::backgroundColourId, Palette::panel);
        setColour (juce::TextButton::textColourOffId, Palette::panelText);
        setColour (juce::TextButton::textColourOnId, Palette::panelTextHi);
        setColour (juce::Label::textColourId, Palette::panelText);
        setColour (juce::TextEditor::backgroundColourId, Palette::valueBg);
        setColour (juce::TextEditor::textColourId, Palette::valueText);
        setColour (juce::TextEditor::highlightColourId, Palette::bevelDark);
        setColour (juce::TextEditor::outlineColourId, Palette::bevelDark);
        setColour (juce::TextEditor::focusedOutlineColourId, Palette::bevelLight);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                               bool isHighlighted, bool isDown) override
    {
        auto r = b.getLocalBounds();
        const bool on = b.getToggleState();

        g.setColour (on ? Palette::bevelDark : (isHighlighted ? Palette::panel.brighter (0.08f) : Palette::panel));
        g.fillRect (r);
        drawAmigaBevel (g, r, isDown || on);
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool isDown) override
    {
        const bool on = b.getToggleState();
        g.setFont (trackerFont (juce::jmin (15.0f, (float) b.getHeight() * 0.6f)));
        g.setColour (b.findColour (on ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId)
                       .withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f));

        auto r = b.getLocalBounds().reduced (4, 2);

        if (isDown || on)
            r.translate (1, 1);

        g.drawFittedText (b.getButtonText(), r, juce::Justification::centred, 1);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int h) override   { return trackerFont (juce::jmin (15.0f, h * 0.6f)); }
    juce::Font getLabelFont (juce::Label&) override                     { return trackerFont (14.0f); }

    void fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor&) override
    {
        g.fillAll (Palette::valueBg);
        drawAmigaBevel (g, { 0, 0, w, h }, true, 1);
    }

    void drawTextEditorOutline (juce::Graphics&, int, int, juce::TextEditor&) override {}

    void drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int width, int height,
                        bool isVertical, int thumbStart, int thumbSize, bool isMouseOver, bool isMouseDown) override
    {
        const juce::Rectangle<int> track (x, y, width, height);
        g.setColour (Palette::patternBg);
        g.fillRect (track);
        drawAmigaBevel (g, track, true, 1);

        auto thumb = isVertical ? juce::Rectangle<int> (x, thumbStart, width, thumbSize)
                                : juce::Rectangle<int> (thumbStart, y, thumbSize, height);
        thumb = thumb.reduced (1);

        g.setColour (isMouseOver || isMouseDown ? Palette::panel.brighter (0.1f) : Palette::panel);
        g.fillRect (thumb);
        drawAmigaBevel (g, thumb, isMouseDown, 2);
    }

    int getMinimumScrollbarThumbSize (juce::ScrollBar&) override    { return 24; }
};

} // namespace lt
