#pragma once

#include "TrackerEngine.h"
#include "MidiInputHandler.h"
#include "PatternEditor.h"

namespace lt
{

//==============================================================================
/**
    Content of the AUDIO/MIDI dialog: the tracker's own MIDI settings on top (MIDI OUT port
    for tracks in MIDI out mode, MIDI IN for note entry / CCs, played velocity), then the
    audio device selector.

    JUCE's own MIDI options in the device selector are hidden: the tracker doesn't use them
    (MIDI IN goes through MidiInputHandler, MIDI OUT through TrackerEngine::setMidiOutputPort).
*/
class AudioMidiSettings  : public juce::Component
{
public:
    AudioMidiSettings (TrackerEngine& e, MidiInputHandler& in, PatternEditor& editor, std::function<void()> onSettingsChanged)
        : engine (e), midiInput (in), patternEditor (editor), onChange (std::move (onSettingsChanged)),
          audioSelector (e.getEngine().getDeviceManager().deviceManager, 0, 256, 1, 256, false, false, true, false)
    {
        for (auto* l : { &midiHeader, &outLabel, &inLabel })
        {
            l->setColour (juce::Label::textColourId, juce::Colours::black);
            addAndMakeVisible (l);
        }

        midiHeader.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        outLabel.setJustificationType (juce::Justification::centredRight);
        inLabel.setJustificationType (juce::Justification::centredRight);

        addAndMakeVisible (outBox);
        addAndMakeVisible (inBox);
        addAndMakeVisible (velocityToggle);
        addAndMakeVisible (rescanButton);
        addAndMakeVisible (audioSelector);

        velocityToggle.setColour (juce::ToggleButton::textColourId, juce::Colours::black);
        velocityToggle.setColour (juce::ToggleButton::tickColourId, juce::Colours::black);
        velocityToggle.setColour (juce::ToggleButton::tickDisabledColourId, juce::Colours::black);

        outBox.onChange = [this]
        {
            const int i = outBox.getSelectedItemIndex();

            if (i >= 0 && i < outIds.size())
            {
                engine.setMidiOutputPort (outIds[i]);
                midiInput.setExcludedName (engine.getMidiOutputPortName());   // no feedback through a loopback port
                refreshLists();   // "All inputs (except ...)" follows the port
                changed();
            }
        };

        inBox.onChange = [this]
        {
            const int i = inBox.getSelectedItemIndex();

            if (i >= 0 && i < inIds.size() && inIds[i] != midiInput.getSelection())
            {
                midiInput.setSelection (inIds[i]);
                changed();
            }
        };

        velocityToggle.onClick = [this]
        {
            patternEditor.setUsingMidiVelocity (velocityToggle.getToggleState());
            changed();
        };

        rescanButton.onClick = [this]
        {
            midiInput.refresh();
            refreshLists();
            changed();
        };

        refreshLists();
        setSize (520, 680);
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillRect (divider);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (12, 8);
        midiHeader.setBounds (r.removeFromTop (24));

        auto row = [&r] { r.removeFromTop (4); return r.removeFromTop (26); };

        auto out = row();
        outLabel.setBounds (out.removeFromLeft (110));
        outBox.setBounds (out.withTrimmedLeft (8));

        auto in = row();
        inLabel.setBounds (in.removeFromLeft (110));
        inBox.setBounds (in.withTrimmedLeft (8));

        auto opts = row().withTrimmedLeft (118);
        rescanButton.setBounds (opts.removeFromRight (130));
        velocityToggle.setBounds (opts);

        r.removeFromTop (8);
        divider = r.removeFromTop (1);
        r.removeFromTop (4);
        audioSelector.setBounds (r);
    }

private:
    TrackerEngine& engine;
    MidiInputHandler& midiInput;
    PatternEditor& patternEditor;
    std::function<void()> onChange;

    juce::Label midiHeader { {}, "MIDI" },
                outLabel { {}, "MIDI OUT port" },
                inLabel { {}, "MIDI IN" };
    juce::ComboBox outBox, inBox;
    juce::ToggleButton velocityToggle { "Use played velocity (else the VELOCITY box)" };
    juce::TextButton rescanButton { "Rescan devices" };
    juce::AudioDeviceSelectorComponent audioSelector;
    juce::Rectangle<int> divider;

    juce::StringArray outIds, inIds;

    void changed()      { if (onChange) onChange(); }

    void refreshLists()
    {
        // MIDI OUT: used by tracks in MIDI out mode
        outBox.clear (juce::dontSendNotification);
        outIds.clear();
        const auto currentOut = engine.getMidiOutputPortName();

        outBox.addItem ("None", 1);
        outIds.add ({});

        for (const auto& p : engine.getMidiOutputPorts())
        {
            outBox.addItem (p.name, outIds.size() + 1);
            outIds.add (p.id);

            if (p.name == currentOut)
                outBox.setSelectedItemIndex (outIds.size() - 1, juce::dontSendNotification);
        }

        if (currentOut.isEmpty())
            outBox.setSelectedItemIndex (0, juce::dontSendNotification);

        // MIDI IN: note entry into the current track + CCs for mapped plugin knobs
        inBox.clear (juce::dontSendNotification);
        inIds.clear();
        const auto selection = midiInput.getSelection();

        inBox.addItem ("All inputs" + (currentOut.isNotEmpty() ? "  (except " + currentOut + ")" : juce::String()), 1);
        inIds.add ({});
        inBox.addItem ("None", 2);
        inIds.add (MidiInputHandler::noneID);

        for (const auto& d : juce::MidiInput::getAvailableDevices())
        {
            inBox.addItem (d.name, inIds.size() + 1);
            inIds.add (d.identifier);
        }

        const int selected = inIds.indexOf (selection);

        if (selected < 0)   // remembered device isn't plugged in
        {
            inBox.addItem ("(missing device)", inIds.size() + 1);
            inIds.add (selection);
        }

        inBox.setSelectedItemIndex (selected >= 0 ? selected : inIds.size() - 1, juce::dontSendNotification);
        velocityToggle.setToggleState (patternEditor.isUsingMidiVelocity(), juce::dontSendNotification);
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioMidiSettings)
};

} // namespace lt
