#include "CmajorSupport.h"

#if TRACKTION_ENABLE_CMAJOR
 #include "cmajor/COM/cmaj_Library.h"
#endif

namespace lt::cmajor
{

namespace
{
    juce::File loadedRuntime;

    juce::Array<juce::File> getRuntimeCandidates()
    {
        const auto dylib = juce::String ("libCmajPerformer.dylib");
        const auto app = juce::File::getSpecialLocation (juce::File::currentApplicationFile);
        const auto home = juce::File::getSpecialLocation (juce::File::userHomeDirectory);

        return { app.getChildFile ("Contents/Frameworks").getChildFile (dylib),
                 home.getChildFile ("Library/Audio/Plug-Ins/VST3").getChildFile (dylib),
                 juce::File ("/Library/Audio/Plug-Ins/VST3").getChildFile (dylib),
                 juce::File ("/usr/local/lib").getChildFile (dylib),
                 juce::File ("/opt/homebrew/lib").getChildFile (dylib) };
    }
}

#if TRACKTION_ENABLE_CMAJOR

bool isCompiledIn()     { return true; }

bool initialise()
{
    if (isAvailable())
        return true;

    for (const auto& f : getRuntimeCandidates())
    {
        if (f.existsAsFile() && ::cmaj::Library::initialise (f.getFullPathName().toStdString()))
        {
            loadedRuntime = f;
            DBG ("Cmajor " << getVersion() << " loaded from " << f.getFullPathName());
            return true;
        }
    }

    DBG ("Cmajor runtime (libCmajPerformer.dylib) not found - Cmajor patches disabled");
    return false;
}

bool isAvailable()              { return ::cmaj::Library::getSharedLibraryPtr() != nullptr; }
juce::String getVersion()       { return isAvailable() ? juce::String (::cmaj::Library::getVersion()) : juce::String(); }

#else

bool isCompiledIn()             { return false; }
bool initialise()               { return false; }
bool isAvailable()              { return false; }
juce::String getVersion()       { return {}; }

#endif

juce::File getRuntimeFile()     { return loadedRuntime; }

bool isPatch (const juce::PluginDescription& d)
{
    return te::isCmajorPatchPluginFormat (d);
}

int scanDefaultLocations (te::PluginManager& pm)
{
    if (! isAvailable())
        return 0;

    for (auto* format : pm.pluginFormatManager.getFormats())
    {
        if (! te::isCmajorPatchPluginFormat (format->getName()))
            continue;

        juce::PluginDirectoryScanner scanner (pm.knownPluginList, *format, format->getDefaultLocationsToSearch(),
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
