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

    Safety rules - nothing here may freeze or crash the app:
      - never on the message thread (scanNow() is for the self-tests only);
      - only plugins Tracktion scans in its child process: nothing at all if out-of-process
        scanning is off, and no AU that needs scanning in-process (AUv3);
      - a plugin that doesn't answer within scanTimeoutMs is abandoned and blacklisted;
      - stop() returns within milliseconds (the scanner checks its abort flag every 10 ms).
    A project opened while a scan runs waits for it (MainComponent, with an "Open now" button)
    instead of scanning anything itself.

    Tracktion has one scanner, which can't run twice at once: stop() before any other scan
    (the plugin list window).
*/
class PluginAutoScanner  : private juce::Thread,
                           private juce::AsyncUpdater
{
public:
    explicit PluginAutoScanner (te::Engine& e)
        : juce::Thread ("Plugin auto-scan"), engine (e) {}

    ~PluginAutoScanner() override
    {
        onFinished = nullptr;
        stop();
        handleUpdateNowIfNeeded();   // save what was found so far
    }

    /** Called on the message thread when a scan ends (finished or stopped), after the list is saved. */
    std::function<void()> onFinished;

    /** Message thread: drops uninstalled plugins from the list and starts scanning the new / changed ones. */
    void start()
    {
        stop();
        handleUpdateNowIfNeeded();   // the end of a stopped scan, before this one begins

        if (! engine.getPluginManager().usesSeparateProcessForScanning())
            return;   // would scan in this process: left to the plugin list window

        pending = collectPending (engine, true);

        if (! pending.empty())
        {
            scanning = true;
            startThread (juce::Thread::Priority::low);
        }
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

    /** Message thread: true from start() until onFinished (so a caller who sees true is always called back). */
    bool isScanning() const     { return scanning; }

    /** Synchronous version of start() (self-tests). Returns the number of files scanned. */
    int scanNow()
    {
        stop();
        handleUpdateNowIfNeeded();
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

    /** How long one plugin file may take to describe itself in the scan process. */
    static constexpr int scanTimeoutMs = 45000;

private:
    te::Engine& engine;
    std::vector<std::pair<juce::AudioPluginFormat*, juce::String>> pending;   // set before the thread starts
    bool scanning = false;   // message thread

    /** Aborts the scan if the plugin hasn't answered within scanTimeoutMs. */
    struct ScanTimeout  : private juce::Thread
    {
        explicit ScanTimeout (te::Engine& e)  : juce::Thread ("Plugin scan timeout"), engine (e)   { startThread(); }
        ~ScanTimeout() override     { signalThreadShouldExit(); notify(); stopThread (2000); }

        std::atomic<bool> fired { false };

    private:
        te::Engine& engine;

        void run() override
        {
            if (! wait (scanTimeoutMs) && ! threadShouldExit())
            {
                fired = true;

                if (auto& abort = engine.getPluginManager().abortCurrentPluginScan)
                    abort();
            }
        }
    };

    /** True for a plugin Tracktion would scan in this process rather than its child (an AU that needs
        the message thread free while it's created, i.e. AUv3): out of reach of the time limit. */
    static bool scansInProcess (juce::AudioPluginFormat& format, const juce::String& fileOrIdentifier)
    {
        if (format.getName() == juce::VST3PluginFormat::getFormatName())
            return false;

        juce::PluginDescription d;
        d.fileOrIdentifier = fileOrIdentifier;
        d.uniqueId = d.deprecatedUid = 0;
        return format.requiresUnblockedMessageThreadDuringCreation (d);
    }

    /** KnownPluginList::scanAndAddFile with a time limit: Tracktion waits for the scan process's reply
        without one, so a plugin stuck in there (a licence dialog nobody sees, a hang) would stall the
        scan for good. One that times out is blacklisted, like one that crashes (the plugin list window can clear it). */
    static void scanFile (te::Engine& engine, const juce::String& file, juce::AudioPluginFormat& format,
                          juce::OwnedArray<juce::PluginDescription>& found)
    {
        auto& list = engine.getPluginManager().knownPluginList;
        bool timedOut = false;

        {
            ScanTimeout timeout (engine);
            list.scanAndAddFile (file, true, found, format);
            timedOut = timeout.fired;
        }

        if (timedOut)
        {
            DBG ("Plugin scan timed out, blacklisted: " << file);
            list.addToBlacklist (file);
            list.scanFinished();   // kills the stuck scan process, clears the abort flag for the next file
        }
    }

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
        scanning = false;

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
        {
            notifyFinished();
            return;
        }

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
        notifyFinished();
    }

    void notifyFinished()
    {
        if (onFinished != nullptr)
            onFinished();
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
                if (! blacklist.contains (f) && ! list.isListingUpToDate (f, *format) && ! empty.contains (emptyFileEntry (f))
                     && ! scansInProcess (*format, f))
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
            scanFile (engine, file, *format, found);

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
