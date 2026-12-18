#pragma once

#include <JuceHeader.h>

namespace te = tracktion::engine;

namespace lt
{

//==============================================================================
/** Keeps the plugin list up to date without anyone pressing "Scan for plugins...".

    At startup a background thread goes through the VST3 / AU search paths - the system defaults
    (~/Library/Audio/Plug-Ins/... and the shared /Library/Audio/Plug-Ins/...) plus any folder
    added in the plugin list window - and scans only what's new or changed since the last run.
    The scan itself is Tracktion's (te::PluginManager's custom scanner), so each plugin is opened
    in the child process: one that crashes is blacklisted, the tracker carries on. Entries whose
    plugin has been uninstalled are dropped from the list.

    Cmajor patches aren't handled here: they're scanned synchronously at startup
    (cmajor::scanDefaultLocations).

    scanFor() is the on-demand half: a project names a plugin that isn't in the list (not scanned
    yet, or installed in another folder than on the machine that saved it) - it's looked for in the
    search paths by file name and scanned right away.

    Tracktion has one scanner, which can't run twice at once: stop() before any other scan
    (the plugin list window, scanFor()).
*/
class PluginAutoScanner  : private juce::Thread,
                           private juce::AsyncUpdater
{
public:
    explicit PluginAutoScanner (te::Engine& e)
        : juce::Thread ("Plugin auto-scan"), engine (e) {}

    ~PluginAutoScanner() override
    {
        stop();
        handleUpdateNowIfNeeded();   // save what was found so far
    }

    /** Message thread: drops uninstalled plugins from the list and starts scanning the new / changed ones. */
    void start()
    {
        stop();
        pending = collectPending (engine, true);

        if (! pending.empty())
            startThread (juce::Thread::Priority::low);
    }

    /** Blocks until the scan thread has stopped (the plugin being scanned is abandoned, not blacklisted). */
    void stop()
    {
        if (! isThreadRunning())
            return;

        signalThreadShouldExit();

        if (auto& abort = engine.getPluginManager().abortCurrentPluginScan)
            abort();

        stopThread (10000);
    }

    bool isScanning() const     { return isThreadRunning(); }

    /** Synchronous version of start() (self-tests). Returns the number of files scanned. */
    int scanNow()
    {
        stop();
        pending = collectPending (engine, true);
        const auto n = static_cast<int> (pending.size());
        scanPending();
        handleUpdateNowIfNeeded();
        return n;
    }

    //==============================================================================
    /** The formats scanned automatically. */
    static bool isAutoScanned (const juce::AudioPluginFormat& format)
    {
        const auto name = format.getName();

        return name == juce::VST3PluginFormat::getFormatName()
              #if JUCE_PLUGINHOST_AU && JUCE_MAC
                || name == juce::AudioUnitPluginFormat::getFormatName()
              #endif
                ;
    }

    /** The system default folders plus the ones set in the plugin list window. */
    static juce::FileSearchPath getSearchPath (te::Engine& engine, juce::AudioPluginFormat& format)
    {
        auto path = format.getDefaultLocationsToSearch();
        const auto custom = juce::PluginListComponent::getLastSearchPath (engine.getPropertyStorage().getPropertiesFile(), format);

        for (int i = 0; i < custom.getNumPaths(); ++i)
            path.addIfNotAlreadyThere (custom[i]);

        path.removeNonExistentPaths();
        return path;
    }

    /** Message thread. Finds and scans a plugin a project names but the list doesn't have: the saved
        file itself if it's still there (or, for an AU, its identifier), else a file of the same name
        anywhere in the format's search path. Returns the match by name and manufacturer, if any.
        The caller must stop() the auto-scan first. */
    static std::optional<juce::PluginDescription> scanFor (te::Engine& engine, const juce::PluginDescription& saved)
    {
        auto& pm = engine.getPluginManager();
        juce::AudioPluginFormat* format = nullptr;

        for (auto* f : pm.pluginFormatManager.getFormats())
            if (f->getName() == saved.pluginFormatName && isAutoScanned (*f))
                format = f;

        if (format == nullptr || saved.fileOrIdentifier.isEmpty())
            return std::nullopt;

        juce::StringArray candidates;
        const auto& id = saved.fileOrIdentifier;

        if (! juce::File::isAbsolutePath (id))
        {
            candidates.add (id);   // AU: the identifier doesn't depend on where it's installed
        }
        else
        {
            const juce::File savedFile (id);

            if (savedFile.exists())
                candidates.add (id);

            const auto search = getSearchPath (engine, *format);

            for (int i = 0; i < search.getNumPaths(); ++i)
            {
                const auto folder = search[i];

                if (folder.isDirectory())
                    for (const auto& f : folder.findChildFiles (juce::File::findFilesAndDirectories | juce::File::ignoreHiddenFiles,
                                                                             true, savedFile.getFileName()))
                        candidates.addIfNotAlreadyThere (f.getFullPathName());
            }
        }

        auto matches = [&saved] (const juce::PluginDescription& d)
        {
            return d.pluginFormatName == saved.pluginFormatName && d.name == saved.name
                     && d.manufacturerName == saved.manufacturerName;
        };

        for (const auto& file : candidates)
        {
            juce::OwnedArray<juce::PluginDescription> found;
            pm.knownPluginList.scanAndAddFile (file, true, found, *format);

            for (auto* d : found)
                if (matches (*d))
                {
                    pm.knownPluginList.scanFinished();
                    return *d;
                }
        }

        pm.knownPluginList.scanFinished();
        return std::nullopt;
    }

private:
    te::Engine& engine;
    std::vector<std::pair<juce::AudioPluginFormat*, juce::String>> pending;   // set before the thread starts

    // Files that held no plugin when scanned (a VST3 bundle with nothing usable, an AU that won't
    // describe itself): KnownPluginList neither lists nor blacklists them, so without this they'd be
    // scanned again at every launch. Saved as "<mod time ms>\t<file or AU id>" lines; a file is
    // tried again once its modification time changes.
    static constexpr const char* emptyFilesKey = "londonTrackerEmptyPluginFiles";
    juce::CriticalSection emptyLock;
    juce::StringArray newEmptyFiles;   // scan thread -> handleAsyncUpdate

    static juce::String emptyFileEntry (const juce::String& fileOrIdentifier)
    {
        const auto time = juce::File::isAbsolutePath (fileOrIdentifier)
                            ? juce::File (fileOrIdentifier).getLastModificationTime().toMilliseconds() : static_cast<juce::int64> (0);
        return juce::String (time) + "\t" + fileOrIdentifier;
    }

    static juce::StringArray loadEmptyFiles (te::Engine& engine)
    {
        return juce::StringArray::fromLines (engine.getPropertyStorage().getPropertiesFile().getValue (emptyFilesKey));
    }

    /** Message thread, after a scan: saves the plugin list, adds the files found empty to the saved
        ones (dropping their older entries). */
    void handleAsyncUpdate() override
    {
        // Tracktion saves the list from a change message, which never comes if the app quits first
        if (auto xml = engine.getPluginManager().knownPluginList.createXml())
            engine.getPropertyStorage().setXmlProperty (
                                                       #if JUCE_64BIT
                                                        te::SettingID::knownPluginList64,
                                                       #else
                                                        te::SettingID::knownPluginList,
                                                       #endif
                                                        *xml);

        juce::StringArray added;

        {
            const juce::ScopedLock sl (emptyLock);
            added.swapWith (newEmptyFiles);
        }

        if (added.isEmpty())
            return;

        auto saved = loadEmptyFiles (engine);

        for (const auto& entry : added)
        {
            const auto file = entry.fromFirstOccurrenceOf ("\t", false, false);

            for (int i = saved.size(); --i >= 0;)
                if (saved[i].fromFirstOccurrenceOf ("\t", false, false) == file)
                    saved.remove (i);

            saved.add (entry);
        }

        saved.removeEmptyStrings();
        engine.getPropertyStorage().getPropertiesFile().setValue (emptyFilesKey, saved.joinIntoString ("\n"));
    }

    /** Every plugin file / AU in the search paths that isn't in the list or has changed since it was
        scanned (blacklisted ones skipped). With removeMissing, also drops the list's entries whose
        plugin is gone. Message thread (AU enumeration). */
    static std::vector<std::pair<juce::AudioPluginFormat*, juce::String>> collectPending (te::Engine& engine, bool removeMissing)
    {
        std::vector<std::pair<juce::AudioPluginFormat*, juce::String>> result;
        auto& pm = engine.getPluginManager();
        auto& list = pm.knownPluginList;
        const auto blacklist = list.getBlacklistedFiles();
        const auto empty = loadEmptyFiles (engine);

        for (auto* format : pm.pluginFormatManager.getFormats())
        {
            if (! isAutoScanned (*format))
                continue;

            const auto files = format->searchPathsForPlugins (getSearchPath (engine, *format), true, false);

            if (removeMissing)
            {
                // Uninstalled: an AU no longer registered, a plugin file that's gone. (A file outside the
                // search path that still exists - dropped on the plugin list - stays.)
                for (const auto& d : list.getTypes())
                    if (d.pluginFormatName == format->getName() && ! files.contains (d.fileOrIdentifier)
                         && (! juce::File::isAbsolutePath (d.fileOrIdentifier) || ! juce::File (d.fileOrIdentifier).exists()))
                        list.removeType (d);
            }

            for (const auto& f : files)
                if (! blacklist.contains (f) && ! list.isListingUpToDate (f, *format) && ! empty.contains (emptyFileEntry (f)))
                    result.emplace_back (format, f);
        }

        return result;
    }

    void scanPending()
    {
        auto& list = engine.getPluginManager().knownPluginList;

        for (const auto& [format, file] : pending)
        {
            if (threadShouldExit())
                break;

            juce::OwnedArray<juce::PluginDescription> found;
            list.scanAndAddFile (file, true, found, *format);

            // A scan cut short by stop() counts as a failure, and KnownPluginList blacklists failures:
            // the plugin did nothing wrong, so it's tried again next time
            if (threadShouldExit())
            {
                list.removeFromBlacklist (file);
            }
            else if (found.isEmpty() && ! list.getBlacklistedFiles().contains (file))
            {
                const juce::ScopedLock sl (emptyLock);
                newEmptyFiles.add (emptyFileEntry (file));
            }
        }

        pending.clear();
        list.scanFinished();   // ends the child process, resets the scanner's abort flag
        triggerAsyncUpdate();  // -> save
    }

    void run() override     { scanPending(); }

    JUCE_DECLARE_NON_COPYABLE (PluginAutoScanner)
};

} // namespace lt
