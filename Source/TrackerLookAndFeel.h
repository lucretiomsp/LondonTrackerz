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
    const juce::Colour columnSelection { 0x804a1a8c };   // purple: a whole column selected (Cmd+A)
    const juce::Colour separator    { 0xff555555 };

    const juce::Colour valueBg      { 0xff000000 };
    const juce::Colour valueText    { 0xffeeeeee };
    const juce::Colour accent       { 0xffffdd55 };
    const juce::Colour muteOn       { 0xffff6655 };   // lit "M" track header toggle

    const juce::Colour scopeBg      { 0xff000000 };
    const juce::Colour scopeTrace   { 0xff66ff33 };   // green phosphor
    const juce::Colour scopeClip    { 0xffff3322 };
    const juce::Colour scopeGrain   { 0xff1f5a14 };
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
inline constexpr const char* appDisplayName = "SOFT COMPUTING TRACKER";

/** The Soft Computing logo (assets/SoftComputing-logo-640.png, embedded as binary data). */
inline juce::Image getSoftComputingLogo()
{
    return juce::ImageCache::getFromMemory (BinaryData::SoftComputinglogo640_png, BinaryData::SoftComputinglogo640_pngSize);
}

/** The logo fitted (aspect kept) into r. */
inline void drawSoftComputingLogo (juce::Graphics& g, juce::Rectangle<int> r)
{
    const juce::Graphics::ScopedSaveState state (g);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (getSoftComputingLogo(), r.toFloat(), juce::RectanglePlacement::centred);
}

/** The logo in a small black sunken well, as used in the title strip. */
inline void drawLogoBadge (juce::Graphics& g, juce::Rectangle<int> r)
{
    g.setColour (Palette::patternBg);
    g.fillRect (r);
    drawAmigaBevel (g, r, true, 1);
    drawSoftComputingLogo (g, r.reduced (2, 1));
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

        // Lists / tables (plugin list), combo boxes, toggles, alert windows
        setColour (juce::ListBox::backgroundColourId, Palette::valueBg);
        setColour (juce::ListBox::textColourId, Palette::valueText);
        setColour (juce::ListBox::outlineColourId, Palette::bevelDark);
        setColour (juce::TableHeaderComponent::textColourId, Palette::panelText);
        setColour (juce::TableHeaderComponent::backgroundColourId, Palette::panel);
        setColour (juce::TableHeaderComponent::outlineColourId, Palette::bevelDark);
        setColour (juce::TableHeaderComponent::highlightColourId, Palette::centreBar);
        setColour (juce::ComboBox::backgroundColourId, Palette::panel);
        setColour (juce::ComboBox::textColourId, Palette::panelText);
        setColour (juce::ComboBox::arrowColourId, Palette::panelText);
        setColour (juce::ComboBox::outlineColourId, Palette::bevelDark);
        setColour (juce::ToggleButton::textColourId, Palette::panelText);
        setColour (juce::ToggleButton::tickColourId, Palette::panelText);
        setColour (juce::ToggleButton::tickDisabledColourId, Palette::bevelDark);
        setColour (juce::AlertWindow::backgroundColourId, Palette::panel);
        setColour (juce::AlertWindow::textColourId, Palette::panelText);
        setColour (juce::AlertWindow::outlineColourId, Palette::bevelDark);
        setColour (juce::ProgressBar::backgroundColourId, Palette::valueBg);
        setColour (juce::ProgressBar::foregroundColourId, Palette::scopeTrace);
        setColour (juce::DialogWindow::backgroundColourId, Palette::panel);
    }

    //==============================================================================
    // Dialog windows (non-native title bar): Amiga screen-title style bar
    void drawDocumentWindowTitleBar (juce::DocumentWindow& w, juce::Graphics& g, int width, int height,
                                     int titleSpaceX, int titleSpaceW, const juce::Image*, bool) override
    {
        g.setColour (Palette::patternBg);
        g.fillRect (0, 0, width, height);
        g.setColour (Palette::centreBar);
        g.fillRect (1, 1, width - 2, height - 2);
        g.setColour (Palette::bevelLight);
        g.fillRect (0, height - 1, width, 1);

        g.setFont (trackerFont (juce::jmin (15.0f, height * 0.6f)));
        g.setColour (Palette::panelTextHi);
        g.drawText (w.getName().toUpperCase(), titleSpaceX, 0, titleSpaceW, height,
                    juce::Justification::centredLeft, true);
    }

    juce::Button* createDocumentWindowButton (int buttonType) override
    {
        struct Btn  : public juce::Button
        {
            Btn (int t) : juce::Button ({}), type (t) {}

            void paintButton (juce::Graphics& g, bool, bool down) override
            {
                auto r = getLocalBounds().reduced (2);
                g.setColour (Palette::panel);
                g.fillRect (r);
                drawAmigaBevel (g, r, down);
                g.setColour (Palette::panelText);
                auto c = r.reduced (5).toFloat();

                if (type == juce::DocumentWindow::closeButton)
                {
                    g.drawLine (c.getX(), c.getY(), c.getRight(), c.getBottom(), 2.0f);
                    g.drawLine (c.getX(), c.getBottom(), c.getRight(), c.getY(), 2.0f);
                }
                else if (type == juce::DocumentWindow::minimiseButton)
                    g.fillRect (c.getX(), c.getBottom() - 2.0f, c.getWidth(), 2.0f);
                else
                    g.drawRect (c, 2.0f);
            }

            int type;
        };

        return new Btn (buttonType);
    }

    void positionDocumentWindowButtons (juce::DocumentWindow&, int titleBarX, int titleBarY, int titleBarW, int titleBarH,
                                        juce::Button* minimise, juce::Button* maximise, juce::Button* close, bool) override
    {
        const int s = titleBarH;
        auto r = juce::Rectangle<int> (titleBarX, titleBarY, titleBarW, titleBarH);

        if (close != nullptr)     close->setBounds (r.removeFromRight (s));
        if (maximise != nullptr)  maximise->setBounds (r.removeFromRight (s));
        if (minimise != nullptr)  minimise->setBounds (r.removeFromRight (s));
    }

    //==============================================================================
    // Plugin list table
    void drawTableHeaderBackground (juce::Graphics& g, juce::TableHeaderComponent& h) override
    {
        drawPanel (g, h.getLocalBounds());
    }

    void drawTableHeaderColumn (juce::Graphics& g, juce::TableHeaderComponent& h, const juce::String& name, int /*id*/,
                                int width, int height, bool isMouseOver, bool isMouseDown, int columnFlags) override
    {
        auto r = juce::Rectangle<int> (0, 0, width, height);
        const bool sortable = (columnFlags & juce::TableHeaderComponent::sortable) != 0;

        g.setColour (isMouseDown ? Palette::bevelDark : (isMouseOver && sortable ? Palette::panel.brighter (0.08f) : Palette::panel));
        g.fillRect (r);
        drawAmigaBevel (g, r, isMouseDown, 1);

        auto text = r.reduced (6, 0);

        if ((columnFlags & (juce::TableHeaderComponent::sortedForwards | juce::TableHeaderComponent::sortedBackwards)) != 0)
        {
            auto a = text.removeFromRight (12).withSizeKeepingCentre (8, 5).toFloat();
            const bool fwd = (columnFlags & juce::TableHeaderComponent::sortedForwards) != 0;
            juce::Path p;

            if (fwd) p.addTriangle (a.getX(), a.getBottom(), a.getCentreX(), a.getY(), a.getRight(), a.getBottom());
            else     p.addTriangle (a.getX(), a.getY(), a.getRight(), a.getY(), a.getCentreX(), a.getBottom());

            g.setColour (Palette::panelText);
            g.fillPath (p);
        }

        g.setFont (trackerFont (13.0f));
        g.setColour (h.findColour (juce::TableHeaderComponent::textColourId));
        g.drawFittedText (name.toUpperCase(), text, juce::Justification::centredLeft, 1);
    }

    //==============================================================================
    // Combo boxes: raised button with a little arrow
    void drawComboBox (juce::Graphics& g, int width, int height, bool isDown, int, int, int, int, juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<int> (0, 0, width, height);
        g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
        g.fillRect (r);
        drawAmigaBevel (g, r, isDown);

        auto a = r.removeFromRight (height).withSizeKeepingCentre (9, 5).toFloat();
        juce::Path p;
        p.addTriangle (a.getX(), a.getY(), a.getRight(), a.getY(), a.getCentreX(), a.getBottom());
        g.setColour (box.findColour (juce::ComboBox::arrowColourId).withMultipliedAlpha (box.isEnabled() ? 1.0f : 0.4f));
        g.fillPath (p);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override   { return trackerFont (14.0f); }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (4, 2, box.getWidth() - box.getHeight() - 6, box.getHeight() - 4);
        label.setFont (getComboBoxFont (box));
    }

    //==============================================================================
    // Toggle boxes: sunken black well with a lit square, like the menu "LED"
    void drawTickBox (juce::Graphics& g, juce::Component& c, float x, float y, float w, float h,
                      bool ticked, bool isEnabled, bool, bool) override
    {
        auto box = juce::Rectangle<float> (x, y, w, h).withSizeKeepingCentre (14.0f, 14.0f).toNearestInt();
        g.setColour (Palette::valueBg);
        g.fillRect (box);
        drawAmigaBevel (g, box, true, 1);

        if (ticked)
        {
            g.setColour (c.findColour (isEnabled ? juce::ToggleButton::tickColourId : juce::ToggleButton::tickDisabledColourId).isOpaque()
                             ? Palette::fxValue : Palette::fxValue.withAlpha (0.4f));
            g.fillRect (box.reduced (3));
        }
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool) override
    {
        const int h = b.getHeight();
        drawTickBox (g, b, 2.0f, 0.0f, 16.0f, static_cast<float> (h), b.getToggleState(), b.isEnabled(), false, false);
        g.setFont (trackerFont (14.0f));
        g.setColour (b.findColour (juce::ToggleButton::textColourId).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f));
        g.drawFittedText (b.getButtonText(), b.getLocalBounds().withTrimmedLeft (24), juce::Justification::centredLeft, 1);
    }

    //==============================================================================
    // Alert windows (the plugin scan progress / results box)
    void drawAlertBox (juce::Graphics& g, juce::AlertWindow& w, const juce::Rectangle<int>& textArea, juce::TextLayout& layout) override
    {
        drawPanel (g, w.getLocalBounds());
        g.setColour (Palette::panelText);
        layout.draw (g, textArea.toFloat());
    }

    juce::Font getAlertWindowTitleFont() override                        { return trackerFont (16.0f); }
    juce::Font getAlertWindowMessageFont() override                      { return trackerFont (14.0f, false); }
    juce::Font getAlertWindowFont() override                             { return trackerFont (13.0f); }
    int getAlertWindowButtonHeight() override                            { return 26; }

    void drawProgressBar (juce::Graphics& g, juce::ProgressBar& bar, int width, int height, double progress, const juce::String& text) override
    {
        auto r = juce::Rectangle<int> (0, 0, width, height);
        g.setColour (bar.findColour (juce::ProgressBar::backgroundColourId));
        g.fillRect (r);
        drawAmigaBevel (g, r, true, 1);

        auto inner = r.reduced (2);

        if (progress >= 0.0 && progress <= 1.0)
        {
            g.setColour (bar.findColour (juce::ProgressBar::foregroundColourId));
            g.fillRect (inner.withWidth (static_cast<int> (inner.getWidth() * progress)));
        }
        else   // indeterminate: marching block
        {
            const int bw = juce::jmax (12, inner.getWidth() / 6);
            const int x = static_cast<int> ((juce::Time::getMillisecondCounter() / 8) % static_cast<juce::uint32> (inner.getWidth() + bw)) - bw;
            g.setColour (bar.findColour (juce::ProgressBar::foregroundColourId));
            g.fillRect (juce::Rectangle<int> (inner.getX() + x, inner.getY(), bw, inner.getHeight()).getIntersection (inner));
        }

        if (text.isNotEmpty())
        {
            g.setFont (trackerFont (juce::jmin (13.0f, height * 0.7f)));
            g.setColour (Palette::panelTextHi);
            g.drawText (text, r, juce::Justification::centred, true);
        }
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
        g.setFont (trackerFont (juce::jmin (15.0f, static_cast<float> (b.getHeight()) * 0.6f)));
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

    //==============================================================================
    // Popup / context menus: grey raised Amiga panel, highlighted row drawn like the PT edit line.
    static constexpr int menuItemHeight = 20;

    juce::Font getPopupMenuFont() override                          { return trackerFont (14.0f); }
    int getPopupMenuBorderSize() override                           { return 3; }

    void drawPopupMenuBackground (juce::Graphics& g, int width, int height) override
    {
        drawPanel (g, { 0, 0, width, height });
    }

    void getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardMenuItemHeight,
                                    int& idealWidth, int& idealHeight) override
    {
        if (isSeparator)
        {
            idealWidth = 50;
            idealHeight = 8;
            return;
        }

        const auto font = getPopupMenuFont();
        idealHeight = standardMenuItemHeight > 0 ? standardMenuItemHeight : menuItemHeight;
        idealWidth = juce::GlyphArrangement::getStringWidthInt (font, text) + idealHeight * 2 + 8;
    }

    void drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area,
                            bool isSeparator, bool isActive, bool isHighlighted, bool isTicked, bool hasSubMenu,
                            const juce::String& text, const juce::String& shortcutKeyText,
                            const juce::Drawable* icon, const juce::Colour* textColourToUse) override
    {
        if (isSeparator)
        {
            // Etched groove
            auto y = area.getCentreY();
            g.setColour (Palette::bevelDark);
            g.fillRect (area.getX() + 4, y - 1, area.getWidth() - 8, 1);
            g.setColour (Palette::bevelLight);
            g.fillRect (area.getX() + 4, y, area.getWidth() - 8, 1);
            return;
        }

        const bool hot = isHighlighted && isActive;
        auto r = area.reduced (1, 0);

        if (hot)
        {
            g.setColour (Palette::patternBg);
            g.fillRect (r);
            g.setColour (Palette::centreBar);
            g.fillRect (r.reduced (1));
        }

        auto textColour = hot ? Palette::panelTextHi
                              : (textColourToUse != nullptr ? *textColourToUse : Palette::panelText);
        if (! isActive)
            textColour = Palette::bevelDark;

        auto content = r.reduced (4, 0);
        const int h = content.getHeight();
        auto tickArea = content.removeFromLeft (h);

        if (icon != nullptr)
        {
            icon->drawWithin (g, tickArea.reduced (3).toFloat(),
                              juce::RectanglePlacement::centred | juce::RectanglePlacement::onlyReduceInSize, 1.0f);
        }
        else if (isTicked)
        {
            // Little sunken "LED" box, lit in accent colour
            auto box = tickArea.withSizeKeepingCentre (9, 9);
            g.setColour (Palette::valueBg);
            g.fillRect (box);
            drawAmigaBevel (g, box.expanded (1), true, 1);
            g.setColour (hot ? Palette::accent : Palette::fxValue);
            g.fillRect (box.reduced (2));
        }

        if (hasSubMenu)
        {
            auto arrowArea = content.removeFromRight (h / 2 + 4);
            auto a = arrowArea.withSizeKeepingCentre (5, 9).toFloat();
            juce::Path p;
            p.addTriangle (a.getX(), a.getY(), a.getRight(), a.getCentreY(), a.getX(), a.getBottom());
            g.setColour (textColour);
            g.fillPath (p);
        }

        g.setFont (getPopupMenuFont());
        g.setColour (textColour);

        if (hot)   // pressed-in look, like a held button
            content.translate (1, 0);

        g.drawFittedText (text, content, juce::Justification::centredLeft, 1);

        if (shortcutKeyText.isNotEmpty())
        {
            g.setFont (trackerFont (12.0f, false));
            g.setColour (textColour.withMultipliedAlpha (0.75f));
            g.drawText (shortcutKeyText, content.reduced (2, 0), juce::Justification::centredRight, true);
        }
    }

    void drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area,
                                     const juce::String& sectionName) override
    {
        auto r = area.reduced (4, 2);
        g.setColour (Palette::bevelDark);
        g.fillRect (r);
        drawAmigaBevel (g, r, true, 1);
        g.setFont (trackerFont (13.0f));
        g.setColour (Palette::accent);
        g.drawFittedText (sectionName.toUpperCase(), r.reduced (6, 0), juce::Justification::centredLeft, 1);
    }

    void drawPopupMenuUpDownArrow (juce::Graphics& g, int width, int height, bool isScrollUpArrow) override
    {
        drawPanel (g, { 0, 0, width, height });
        auto a = juce::Rectangle<float> (static_cast<float> (width), static_cast<float> (height)).withSizeKeepingCentre (9.0f, 5.0f);
        juce::Path p;

        if (isScrollUpArrow)
            p.addTriangle (a.getX(), a.getBottom(), a.getCentreX(), a.getY(), a.getRight(), a.getBottom());
        else
            p.addTriangle (a.getX(), a.getY(), a.getRight(), a.getY(), a.getCentreX(), a.getBottom());

        g.setColour (Palette::panelText);
        g.fillPath (p);
    }
};

} // namespace lt
