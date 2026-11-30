#pragma once

#include <JuceHeader.h>

namespace te = tracktion::engine;

/** Cmajor patch (.cmajorpatch) hosting.

    The patch format itself is Tracktion's (TRACKTION_ENABLE_CMAJOR): patches appear in the
    plugin list with format "Cmajor" and load as te::ExternalPlugin, exactly like VST3 / AU.
    What this adds is the JIT runtime, libCmajPerformer.dylib, which has to be loaded before
    any patch can be instantiated. It is looked for, in order:
        1. LondonTracker.app/Contents/Frameworks   (bundled by the build)
        2. ~/Library/Audio/Plug-Ins/VST3, /Library/Audio/Plug-Ins/VST3   (Cmajor's installer)
        3. /usr/local/lib, /opt/homebrew/lib
    Without it the app runs as before, just without Cmajor patches.

    Patches are picked up from ~/Library/Audio/Plug-Ins/Cmajor and /Library/Audio/Plug-Ins/Cmajor
    (searched recursively, scanned at startup); other folders can be added in the plugin list.
*/
namespace lt::cmajor
{
    /** True if the app was built with Cmajor support. */
    bool isCompiledIn();

    /** Loads the runtime (idempotent). Returns true if Cmajor patches can be played. */
    bool initialise();

    bool isAvailable();
    juce::String getVersion();          // runtime version, or {} if not loaded
    juce::File getRuntimeFile();        // the dylib that was loaded, or {}

    bool isPatch (const juce::PluginDescription&);

    /** Patches JIT-compile in the background after loading, and are silent until that's done.
        True if the plugin isn't a Cmajor patch, or its patch is built and ready to play. */
    bool isPlayable (te::Plugin&);

    /** Runs the message loop until isPlayable() (false on timeout or a compile error). For offline renders / tests. */
    bool waitUntilPlayable (te::Plugin&, int timeoutMs = 30000);

    /** Adds/updates the patches found in the default Cmajor folders in the known-plugin list.
        Patch scanning only reads the manifests, so this is quick. Returns the number found. */
    int scanDefaultLocations (te::PluginManager&);
}
