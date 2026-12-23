#include "CmajorSupport.h"

#if TRACKTION_ENABLE_CMAJOR
 JUCE_BEGIN_IGNORE_DEPRECATION_WARNINGS
 #include "cmajor/helpers/cmaj_JUCEPlugin.h"
 JUCE_END_IGNORE_DEPRECATION_WARNINGS
#endif

namespace lt::cmajor
{

namespace
{
    juce::File loadedRuntime;
    juce::File unloadableRuntime;   // found, but the system refused to load it

    juce::Array<juce::File> getRuntimeCandidates()
    {
       #if JUCE_WINDOWS
        // CmajPerformer.dll: next to the exe, or where Cmajor's installer / plugins put it
        const auto dll = juce::String ("CmajPerformer.dll");
        const auto exeFolder = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
        const auto programs = juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory);
        const auto vst3 = programs.getChildFile ("Common Files").getChildFile ("VST3");

        return { exeFolder.getChildFile (dll),
                 vst3.getChildFile ("CmajPlugin.vst3/Contents/x86_64-win").getChildFile (dll),   // Cmajor's installer
                 vst3.getChildFile (dll),
                 programs.getChildFile ("Cmajor").getChildFile (dll),
                 programs.getChildFile ("Cmajor").getChildFile ("bin").getChildFile (dll) };
       #else
        const auto dylib = juce::String ("libCmajPerformer.dylib");
        const auto app = juce::File::getSpecialLocation (juce::File::currentApplicationFile);
        const auto home = juce::File::getSpecialLocation (juce::File::userHomeDirectory);

        return { app.getChildFile ("Contents/Frameworks").getChildFile (dylib),
                 home.getChildFile ("Library/Audio/Plug-Ins/VST3").getChildFile (dylib),
                 juce::File ("/Library/Audio/Plug-Ins/VST3").getChildFile (dylib),
                 juce::File ("/usr/local/lib").getChildFile (dylib),
                 juce::File ("/opt/homebrew/lib").getChildFile (dylib) };
       #endif
    }
}

#if TRACKTION_ENABLE_CMAJOR

bool isCompiledIn()     { return true; }

namespace
{
    /** Patch GUIs ask for Cmajor's web assets (cmaj_api/...); hand out the app's own versions
        where it has one. Patches without a view of their own load cmaj_api/cmaj-generic-patch-view.js,
        so they get Soft Computing Tracker's styled view. (A patch's own files are still looked up first.)
        Read on every request: the file is small, and editing it shows on the next window open. */
    std::optional<std::string> getResourceOverride (const std::string& path)
    {
        if (path == "cmaj_api/cmaj-generic-patch-view.js")
        {
            const auto f = getViewsFolder().getChildFile ("generic-patch-view.js");

            if (f.existsAsFile())
                return f.loadFileAsString().toStdString();
        }

        // The logo that view shows for Soft Computing's own patches (binary: not via juce::String)
        if (path == "cmaj_api/assets/softcomputing-logo.png")
        {
            juce::MemoryBlock data;

            if (getViewsFolder().getChildFile ("softcomputing-logo.png").loadFileAsData (data))
                return std::string (static_cast<const char*> (data.getData()), data.getSize());
        }

        return {};
    }
}

namespace
{
    bool loadRuntime (const juce::File& f)
    {
       #if JUCE_WINDOWS
        // Cmajor opens the DLL with LoadLibraryA, which fails on paths with characters outside the
        // system code page (e.g. a user name). Load it by its Unicode path first; its plain name then
        // refers to the module already loaded.
        static juce::DynamicLibrary preloaded;

        return preloaded.open (f.getFullPathName())
                && ::cmaj::Library::initialise (f.getFileName().toStdString());
       #else
        return ::cmaj::Library::initialise (f.getFullPathName().toStdString());
       #endif
    }
}

bool initialise()
{
    ::cmaj::softComputingTrackerResourceOverride = getResourceOverride;

    if (isAvailable())
        return true;

    for (const auto& f : getRuntimeCandidates())
    {
        if (! f.existsAsFile())
            continue;

        if (loadRuntime (f))
        {
            loadedRuntime = f;
            juce::Logger::writeToLog ("Cmajor " + getVersion() + " runtime: " + f.getFullPathName());
            return true;
        }

        if (unloadableRuntime == juce::File())
            unloadableRuntime = f;
    }

    juce::Logger::writeToLog (getUnavailableReason());
    return false;
}

bool isAvailable()              { return ::cmaj::Library::getSharedLibraryPtr() != nullptr; }
juce::String getVersion()       { return isAvailable() ? juce::String (::cmaj::Library::getVersion()) : juce::String(); }

juce::String readWebResource (const juce::String& path, const juce::File& patchManifest)
{
    try
    {
        ::cmaj::PatchManifest manifest;

        if (patchManifest.existsAsFile())
            manifest.initialiseWithFile (patchManifest.getFullPathName().toStdString());

        if (auto content = ::cmaj::readJavascriptResource (path.toStdString(), patchManifest.existsAsFile() ? &manifest : nullptr))
            return juce::String::fromUTF8 (content->data(), static_cast<int> (content->size()));
    }
    catch (...) {}

    return {};
}

bool hasWebResource (const juce::String& path, const juce::File& expected)
{
    juce::MemoryBlock data;
    const auto content = ::cmaj::readJavascriptResource (path.toStdString(), nullptr);

    return content && expected.loadFileAsData (data) && data.matches (content->data(), content->size());
}

bool isPlayable (te::Plugin& p)
{
    if (auto ext = dynamic_cast<te::ExternalPlugin*> (&p))
        if (auto jit = dynamic_cast<::cmaj::plugin::SinglePatchJITPlugin*> (ext->getAudioPluginInstance()))
            return jit->patch != nullptr && jit->patch->isPlayable();

    return true;
}

#else

bool isCompiledIn()             { return false; }
bool initialise()               { return false; }
bool isAvailable()              { return false; }
juce::String getVersion()       { return {}; }
bool isPlayable (te::Plugin&)   { return true; }
juce::String readWebResource (const juce::String&, const juce::File&)   { return {}; }
bool hasWebResource (const juce::String&, const juce::File&)            { return false; }

#endif

juce::File getRuntimeFile()     { return loadedRuntime; }

juce::String getUnavailableReason()
{
    if (isAvailable())
        return {};

    if (! isCompiledIn())
        return "This version of Soft Computing Tracker was built without Cmajor support, so Cmajor "
               "instruments and effects can't be used. Download the version with Cmajor.";

    if (unloadableRuntime != juce::File())
        return "The Cmajor engine was found but couldn't be loaded:\n" + unloadableRuntime.getFullPathName()
                 + "\n\nReinstall Soft Computing Tracker."
                #if JUCE_WINDOWS
                 + " If that doesn't help, install the Microsoft Visual C++ Redistributable (x64)."
                #endif
                 ;

    const auto candidates = getRuntimeCandidates();

    return "The Cmajor engine (" + candidates.getFirst().getFileName() + ") is missing, so Cmajor instruments "
           "and effects can't be used.\n\nIt should be here:\n" + candidates.getFirst().getFullPathName()
             + "\n\nReinstall Soft Computing Tracker, or install Cmajor from https://cmajor.dev, then restart.";
}

bool waitUntilPlayable (te::Plugin& p, int timeoutMs)
{
    const auto end = juce::Time::getMillisecondCounter() + static_cast<juce::uint32> (timeoutMs);

    while (! isPlayable (p))
    {
        if (juce::Time::getMillisecondCounter() > end || te::getCmajorPatchCompileError (p).isNotEmpty())
            return false;

        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
    }

    // let Tracktion pick up the built patch's buses/parameters (onPatchChange -> reinitialise)
    juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
    return true;
}

bool isPatch (const juce::PluginDescription& d)
{
    return te::isCmajorPatchPluginFormat (d);
}

juce::File getResourcesFolder()
{
   #if JUCE_MAC
    return juce::File::getSpecialLocation (juce::File::currentApplicationFile).getChildFile ("Contents/Resources");
   #else
    // Windows / Linux: a "Resources" folder next to the executable (copied there by the build)
    return juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory().getChildFile ("Resources");
   #endif
}

juce::File getBundledPatchesFolder()    { return getResourcesFolder().getChildFile ("CmajorPatches"); }
juce::File getViewsFolder()             { return getResourcesFolder().getChildFile ("CmajorViews"); }

juce::File getPatchFile (const juce::PluginDescription& d)
{
    // fileOrIdentifier = "Cmajor:" + {"ID":..., "name":..., "location": <manifest path>}
    const auto json = d.fileOrIdentifier.fromFirstOccurrenceOf (":", false, false);
    const auto location = juce::JSON::parse (json)["location"].toString();

    return juce::File::isAbsolutePath (location) ? juce::File (location) : juce::File();
}

bool relocateState (juce::MemoryBlock& state, const juce::PluginDescription& loaded)
{
    const auto patchFile = getPatchFile (loaded);

    if (! isPatch (loaded) || patchFile == juce::File())
        return false;

    auto tree = juce::ValueTree::readFromData (state.getData(), state.getSize());
    static const juce::Identifier location ("location");

    if (! tree.isValid() || ! tree.hasProperty (location) || juce::File (tree[location].toString()) == patchFile)
        return false;

    tree.setProperty (location, patchFile.getFullPathName(), nullptr);
    state.reset();
    juce::MemoryOutputStream out (state, false);
    tree.writeToStream (out);
    return true;
}

int scanDefaultLocations (te::PluginManager& pm)
{
    if (! isAvailable())
        return 0;

    // Forget patches that are gone, e.g. one bundled in an app copy that has since moved -
    // otherwise the menu lists it twice and the stale entry fails to load
    for (const auto& d : pm.knownPluginList.getTypes())
        if (isPatch (d) && ! getPatchFile (d).existsAsFile())
            pm.knownPluginList.removeType (d);

    for (auto* format : pm.pluginFormatManager.getFormats())
    {
        if (! te::isCmajorPatchPluginFormat (format->getName()))
            continue;

        auto locations = format->getDefaultLocationsToSearch();

        if (getBundledPatchesFolder().isDirectory())
            locations.add (getBundledPatchesFolder());

        juce::PluginDirectoryScanner scanner (pm.knownPluginList, *format, locations,
                                              true, juce::File(), false);
        juce::String name;

        while (scanner.scanNextFile (true, name)) {}

        int n = 0;

        for (const auto& d : pm.knownPluginList.getTypes())
            n += isPatch (d) ? 1 : 0;

        return n;
    }

    return 0;
}

} // namespace lt::cmajor
