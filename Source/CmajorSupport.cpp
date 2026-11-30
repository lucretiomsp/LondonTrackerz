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
            juce::Logger::writeToLog ("Cmajor " + getVersion() + " runtime: " + f.getFullPathName());
            return true;
        }
    }

    juce::Logger::writeToLog ("Cmajor runtime (libCmajPerformer.dylib) not found - Cmajor patches disabled");
    return false;
}

bool isAvailable()              { return ::cmaj::Library::getSharedLibraryPtr() != nullptr; }
juce::String getVersion()       { return isAvailable() ? juce::String (::cmaj::Library::getVersion()) : juce::String(); }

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

#endif

juce::File getRuntimeFile()     { return loadedRuntime; }

bool waitUntilPlayable (te::Plugin& p, int timeoutMs)
{
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;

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
