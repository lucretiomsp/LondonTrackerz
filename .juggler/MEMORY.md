# Memory

- [2026-11-24] Build: `export PATH=/opt/homebrew/bin:$PATH; cmake --build build -j10` (cmake not on default PATH). Headless tests: app binary `--render out.wav` (offline render of demo pattern) and `--snapshot out.png` (UI image). Tracktion engine at ../../tracktion_engine has 4 local brace-init patches for Xcode 15 clang.
- [2026-11-24] Sampler is our own SlicerSamplerPlugin (Tracktion's SamplerPlugin can't select slices by CC); CC20 selects slice (pattern: C14 xx), C-4 = original pitch. Self-test: app binary `--slicetest <dir>` (auto-slice accuracy + CC20 render + slice-screen PNG).
- [2026-11-24] 8 channels = 8 Tracktion AudioTracks ([TrackerSequencerPlugin col n] -> [SlicerSamplerPlugin]); MIDI OUT mode = track output set to the MIDI port device. Self-tests live in Source/SelfTests.h; `--miditest out.txt` plays live through the IAC Driver loopback (needs app not already running — single instance).
