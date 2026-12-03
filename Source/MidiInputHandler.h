#pragma once

#include <JuceHeader.h>

namespace lt
{

//==============================================================================
/**
    MIDI keyboard / controller input. Opens one or all of the system's MIDI inputs with plain
    juce::MidiInput and hands note on / off (note entry) to the message thread. Controllers
    (CC 0-119, any channel) go to onControllerRealtime on the MIDI thread (plugin parameter
    mappings) and to onController on the message thread (MIDI learn).

    Selection:  "" = all inputs (the default),  "-" = none,  otherwise a device identifier.
    It is remembered in the given properties file.

    In "all inputs" mode an input with the same name as the MIDI OUT port is skipped, so a
    loopback (e.g. the IAC Driver) doesn't feed the tracker's own output back into the pattern.
*/
class MidiInputHandler  : private juce::MidiInputCallback
{
public:
    static constexpr const char* noneID = "-";

    MidiInputHandler (juce::PropertiesFile* settingsToUse)  : settings (settingsToUse)
    {
        if (settings != nullptr)
            selection = settings->getValue (settingsKey, {});
    }

    ~MidiInputHandler() override         { close(); }

    /** Message thread: note on (velocity 1-127) and note off. */
    std::function<void (int note, int velocity)> onNoteOn;
    std::function<void (int note)> onNoteOff;

    /** MIDI input thread: controller cc (0-119) = value (0-127). Set before refresh(). */
    std::function<void (int cc, int value)> onControllerRealtime;

    /** Message thread: the same controllers. */
    std::function<void (int cc, int value)> onController;

    /** Name of the MIDI OUT port: an input with this name is skipped in "all inputs" mode. */
    void setExcludedName (const juce::String& name)
    {
        if (name != excludedName)
        {
            excludedName = name;
            refresh();
        }
    }

    juce::String getSelection() const    { return selection; }

    void setSelection (const juce::String& id, bool remember = true)
    {
        selection = id;

        if (remember && settings != nullptr)
        {
            settings->setValue (settingsKey, selection);
            settings->saveIfNeeded();
        }

        refresh();
    }

    /** (Re)open the selected inputs - also picks up devices plugged in since. */
    void refresh()
    {
        close();

        if (selection == noneID)
            return;

        for (const auto& d : juce::MidiInput::getAvailableDevices())
        {
            const bool wanted = selection.isEmpty() ? d.name != excludedName
                                                    : d.identifier == selection;
            if (! wanted)
                continue;

            if (auto in = juce::MidiInput::openDevice (d.identifier, this))
            {
                in->start();
                openInputs.push_back (std::move (in));
            }
        }
    }

    /** Short label for the button: "ALL", "NONE", the device name, or "... (missing)". */
    juce::String describe() const
    {
        if (selection.isEmpty())  return "ALL";
        if (selection == noneID)  return "NONE";

        for (const auto& d : juce::MidiInput::getAvailableDevices())
            if (d.identifier == selection)
                return d.name;

        return "(MISSING)";
    }

private:
    static constexpr const char* settingsKey = "londonTrackerMidiInput";   // pre-rename name, kept so saved settings still apply

    juce::PropertiesFile* settings;
    juce::String selection, excludedName;
    std::vector<std::unique_ptr<juce::MidiInput>> openInputs;

    // Guards against callbacks queued just before destruction
    std::shared_ptr<MidiInputHandler*> alive { std::make_shared<MidiInputHandler*> (this) };

    void close()
    {
        for (auto& in : openInputs)
            in->stop();

        openInputs.clear();
    }

    // MIDI thread
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m) override
    {
        if (m.isController() && m.getControllerNumber() < 120)   // (120+ are channel mode messages)
        {
            const int cc = m.getControllerNumber(), value = m.getControllerValue();

            if (onControllerRealtime)
                onControllerRealtime (cc, value);

            std::weak_ptr<MidiInputHandler*> weak = alive;

            juce::MessageManager::callAsync ([weak, cc, value]
            {
                if (auto p = weak.lock(); p != nullptr && (*p)->onController)
                    (*p)->onController (cc, value);
            });

            return;
        }

        if (! (m.isNoteOn() || m.isNoteOff()))   // isNoteOn() is false for velocity 0 - that's a note off
            return;

        const bool on = m.isNoteOn();
        const int note = m.getNoteNumber(), velocity = m.getVelocity();
        std::weak_ptr<MidiInputHandler*> weak = alive;

        juce::MessageManager::callAsync ([weak, on, note, velocity]
        {
            if (auto p = weak.lock())
            {
                auto& self = **p;

                if (on && self.onNoteOn)          self.onNoteOn (note, juce::jlimit (1, 127, velocity));
                else if (! on && self.onNoteOff)  self.onNoteOff (note);
            }
        });
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MidiInputHandler)
};

} // namespace lt
