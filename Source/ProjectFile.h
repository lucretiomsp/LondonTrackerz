#pragma once

#include "TrackerEngine.h"

namespace lt
{

//==============================================================================
/**
    The .ltproj project file: one self-contained ValueTree written as XML.

        <SoftComputingTrackerProject version="1" bpm="136" pattern="0" midiOutId=".." midiOutName="..">
          <Samples>                        audio pool, each distinct buffer once (FLAC 24 bit, base64)
            <Sample id="0" name="kick" sampleRate="44100" numChannels="1" length="12345" format="flac" data="..."/>
          </Samples>
          <Channels>
            <Channel index="0" mode="sampler|midiOut|plugin" midiChannel="1" sliceKeys="0"
                     sliceCC="20" rollCC="30" crushBits="0" sample="0" slices="0 2205 4410"
                     sampleStart="0" sampleEnd="12345"     start / end points (only that part plays)
                     gain="0" pan="0">                     mixer: fader dB (-100 = -inf), pan -1..1
              <Instrument name=".." state="base64">        state = the plugin's own blob
                <PLUGIN .../>                              PluginDescription XML (to find it again)
                <Parameters> <P id=".." name=".." v="0.5"/> ... </Parameters>   re-applied after the blob
              </Instrument>
              <Effect slot="0" bypassed="0" ...> same as Instrument </Effect>
            </Channel>
          </Channels>
          <Master gain="-3">               master fader (dB) + master insert FX
            <Effect slot="0" bypassed="0" ...> same as a channel's </Effect>
          </Master>
          <Patterns>                       only patterns with content or non-default settings
            <Pattern index="0" name="A01" length="32" swing="58" mutes="2 5" solos="1">   mutes / solos: track numbers
              <Step track="0" row="0" note="60" vel="7F" fx1="C4A40" fx2="D0003"/>
            </Pattern>
          </Patterns>
          <Editor .../>                    UI settings, added by MainComponent
        </SoftComputingTrackerProject>

    Step: note = MIDI note number or "off" (absent = empty), vel = hex, fx1/fx2 = command letter
    + index + value in hex (absent = empty), exactly as shown in the pattern.
    Older files kept mute / solo on the Channel (muted="1" solo="1"): loaded into every pattern.
*/
namespace ProjectFile
{
    inline constexpr const char* fileExtension = ".ltproj";
    inline constexpr const char* fileWildcard  = "*.ltproj";
    inline constexpr int currentVersion = 1;

    extern const juce::Identifier rootType, editorType;

    /** The whole project. With includeAudio = false the sample data is replaced by a cheap
        fingerprint: used to tell whether anything changed since the last save. */
    juce::ValueTree createState (TrackerEngine&, bool includeAudio = true);

    struct LoadResult
    {
        juce::String error;           ///< not empty = nothing was loaded
        juce::StringArray warnings;   ///< loaded, but something is missing (e.g. a plugin not installed)
    };

    /** Replaces everything in the engine with the project (resets to defaults first). */
    LoadResult restoreState (TrackerEngine&, const juce::ValueTree&);

    /** Returns an error or {}. Written via a temporary file, so a failed save never damages the old one. */
    juce::String writeFile (const juce::ValueTree&, const juce::File&);

    /** Returns an error or {}. */
    juce::String readFile (const juce::File&, juce::ValueTree& result);
}

} // namespace lt
