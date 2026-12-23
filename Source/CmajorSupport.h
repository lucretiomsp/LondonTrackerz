#pragma once

#include <JuceHeader.h>

namespace te = tracktion::engine;

/** Cmajor patch (.cmajorpatch) hosting.

    The patch format itself is Tracktion's (TRACKTION_ENABLE_CMAJOR): patches appear in the
    plugin list with format "Cmajor" and load as te::ExternalPlugin, exactly like VST3 / AU.
    What this adds is the JIT runtime (libCmajPerformer.dylib / CmajPerformer.dll), which has to be loaded before
    any patch can be instantiated. It is looked for, in order:
        1. Soft Computing Tracker.app/Contents/Frameworks   (bundled by the build)
        2. ~/Library/Audio/Plug-Ins/VST3, /Library/Audio/Plug-Ins/VST3   (Cmajor's installer)
        3. /usr/local/lib, /opt/homebrew/lib
    On Windows: next to the exe (bundled by the build, with the VC++ runtime DLLs it needs), then
    where Cmajor's installer puts it (Common Files/VST3/CmajPlugin.vst3) and Program Files/Cmajor.
    Without it the app runs as before, just without Cmajor patches; the plugin menus say why
    (getUnavailableReason()).

    Patches are picked up from ~/Library/Audio/Plug-Ins/Cmajor, /Library/Audio/Plug-Ins/Cmajor and
    the ones bundled in Soft Computing Tracker.app/Contents/Resources/CmajorPatches (copied from the repo's
    cmajorPatches/ folder by the build) - searched recursively, scanned at startup; other folders
    can be added in the plugin list.

    A patch is identified by its manifest's absolute path (in the PluginDescription and in its
    state blob), so a project saved with the app elsewhere finds it again by name, and
    relocateState() points the saved state at the patch actually loaded.
*/
namespace lt::cmajor
{
    /** True if the app was built with Cmajor support. */
    bool isCompiledIn();

    /** Loads the runtime (idempotent). Returns true if Cmajor patches can be played. */
    bool initialise();

    bool isAvailable();
    juce::String getVersion();          // runtime version, or {} if not loaded
    juce::File getRuntimeFile();        // the dylib / DLL that was loaded, or {}

    /** Why Cmajor patches can't be used, as a message for the user; {} if they can. */
    juce::String getUnavailableReason();

    bool isPatch (const juce::PluginDescription&);

    /** Contents/Resources/CmajorPatches in the running app (may not exist). */
    /** Where the build puts the app's data: <app>/Contents/Resources on macOS, <exe folder>/Resources elsewhere. */
    juce::File getResourcesFolder();

    juce::File getBundledPatchesFolder();

    /** Contents/Resources/CmajorViews (copied from the repo's cmajorViews/ folder): the app's own
        patch GUIs. generic-patch-view.js is shown, in the app's style, for every patch that has
        no "view" in its manifest, instead of Cmajor's generic view (see initialise()). */
    juce::File getViewsFolder();

    /** What a patch GUI gets when it asks for `path` (e.g. "cmaj_api/cmaj-generic-patch-view.js"),
        as served for the patch whose manifest is given (or none). {} if nothing. For tests. */
    juce::String readWebResource (const juce::String& path, const juce::File& patchManifest = {});

    /** True if a patch GUI asking for `path` gets exactly the bytes of `expected` (works for images). For tests. */
    bool hasWebResource (const juce::String& path, const juce::File& expected);

    /** The .cmajorpatch manifest a patch description refers to, or {} if it isn't one. */
    juce::File getPatchFile (const juce::PluginDescription&);

    /** A patch's state blob carries its manifest path, and restoring it reloads the patch from
        there. Rewrites that path to the patch `loaded` refers to (for state saved with the patch
        at another location). Returns true if the blob was changed. */
    bool relocateState (juce::MemoryBlock& state, const juce::PluginDescription& loaded);

    /** Patches JIT-compile in the background after loading, and are silent until that's done.
        True if the plugin isn't a Cmajor patch, or its patch is built and ready to play. */
    bool isPlayable (te::Plugin&);

    /** Runs the message loop until isPlayable() (false on timeout or a compile error). For offline renders / tests. */
    bool waitUntilPlayable (te::Plugin&, int timeoutMs = 30000);

    /** Adds/updates the patches found in the default Cmajor folders in the known-plugin list.
        Patch scanning only reads the manifests, so this is quick. Returns the number found. */
    int scanDefaultLocations (te::PluginManager&);
}
