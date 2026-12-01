#pragma once

#include <JuceHeader.h>

namespace te = tracktion::engine;

namespace lt
{

class TrackerEngine;

//==============================================================================
/** Lets Tracktion open plugin editor windows: the plugin's own editor under a strip with
    MIDI learn (CC -> parameter mappings). See PluginWindow.cpp. */
struct PluginUIBehaviour  : public te::UIBehaviour
{
    /** Set by the TrackerEngine once it exists (the windows' MIDI learn talks to it). */
    TrackerEngine* tracker = nullptr;

    std::unique_ptr<juce::Component> createPluginWindow (te::PluginWindowState&) override;
    void recreatePluginWindowContentAsync (te::Plugin&) override;
};

/** Scans plugins in a child process (a crashing plugin can't take the tracker down). */
struct TrackerEngineBehaviour  : public te::EngineBehaviour
{
    bool canScanPluginsOutOfProcess() override      { return true; }
};

} // namespace lt
