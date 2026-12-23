#pragma once

#include "TrackerEngine.h"
#include "TrackerLookAndFeel.h"

namespace lt
{

//==============================================================================
/** The MIXER screen: one strip per track plus the master, replacing the pattern view
    (like the SLICE screen).

    Each track strip: name (click: select the track, right-click: track menu), pan mini fader,
    FX button + its 4 insert slots (click a loaded slot: the effect's editor, right-click
    or an empty slot: that slot's menu), gain fader with a post-fader stereo meter, and M / S (Cmd/Alt-click S: solo this track only) - the
    current pattern's mute / solo, so they follow the pattern that plays.
    The MASTER strip has the 4 master insert FX slots, the master fader and meter.

    Fader / pan: drag the cap (Shift = fine) or click beside it to jump there, mouse wheel,
    double-click resets (0 dB / centre). Pan snaps to the centre (not with Shift).
    Keys: Left/Right (or Tab) track, Up/Down gain +-1 dB (Shift 0.1), M mute, S solo,
    SPACE play / stop, ESC back to the pattern (F3 is handled by MainComponent).
*/
class MixerView  : public juce::Component,
                   private juce::ChangeListener,
                   private juce::Timer
{
public:
    static constexpr int numStrips = TrackerEngine::numChannels + 1;
    static constexpr int master = TrackerEngine::numChannels;   // strip index of the master

    explicit MixerView (TrackerEngine&);
    ~MixerView() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void visibilityChanged() override;

    /** The highlighted track strip (follows the pattern cursor's track). */
    void setSelectedTrack (int track);
    int getSelectedTrack() const noexcept           { return selectedTrack; }

    std::function<void (int track)> onSelectTrack;
    std::function<void (int track)> onTrackMenu;
    /** FX menu for a track (or -1 = master): slot -1 = all slots, else just that slot's menu. */
    std::function<void (int track, int slot, juce::Rectangle<int> screenArea)> onEffectsMenu;
    std::function<void()> onClose;
    /** Runs a change to the current pattern (M / S: mute and solo belong to the pattern) as an
        undoable edit; unset = just runs it. */
    std::function<void (const std::function<void()>&)> onPatternEdit;

    //==============================================================================
    // Geometry (also used by the self-test to click things)
    struct Strip
    {
        juce::Rectangle<int> bounds, name, pan, panValue, fxButton, fader, meter, value, mute, solo;
        std::array<juce::Rectangle<int>, TrackerEngine::maxEffects> slots;
    };

    const Strip& getStrip (int index) const         { return strips[static_cast<size_t> (juce::jlimit (0, numStrips - 1, index))]; }

    /** Gain fader position 0..1 for a dB value (Tracktion's fader law) and back. */
    static float gainToPos (float dB);
    static float posToGain (float pos);

private:
    TrackerEngine& engine;
    std::array<Strip, numStrips> strips;
    int selectedTrack = 0;
    uint32_t shownMuteSolo = 0;   // the M / S states last painted (bits 0..7 mute, 16..23 solo)

    // Meters: displayed level (dB) per strip and side, with a falling peak
    std::array<std::array<float, 2>, numStrips> meterDb {}, peakDb {};
    std::array<std::array<int, 2>, numStrips> peakHold {};

    // INPUT row (bottom): label, L/R horizontal meter, input gain slider + value
    juce::Rectangle<int> inputRow, inputLabel, inputMeter, inputSlider, inputValue;
    std::array<float, 2> inputDb { -100.0f, -100.0f }, inputPeakDb { -100.0f, -100.0f };
    std::array<int, 2> inputHold {};
    static constexpr float inputMinDb = -40.0f, inputMaxDb = 12.0f;
    void paintInput (juce::Graphics&);
    void setInputGainFromX (int x);

    enum class Drag { none, fader, pan, inputGain };
    Drag drag = Drag::none;
    int dragStrip = -1;
    float dragStartValue = 0.0f;

    float getGain (int strip) const;
    void setGain (int strip, float dB);
    juce::Rectangle<int> faderCap (int strip) const;
    juce::Rectangle<int> faderTrack (int strip) const;
    juce::Rectangle<int> panCap (int strip) const;
    juce::Rectangle<int> panTrack (int strip) const;
    int stripAt (juce::Point<int>) const;

    void patternEdit (const std::function<void()>& f)
    {
        if (onPatternEdit != nullptr)
            onPatternEdit (f);
        else
            f();
    }

    void paintStrip (juce::Graphics&, int index);
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override  { repaint(); }
};

} // namespace lt
