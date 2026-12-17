# Continuous integration (Windows)

`.github/workflows/windows.yml` builds Soft Computing Tracker for Windows x64 on every push to
main/master, every pull request, every `v*` tag and on demand (Actions -> Windows -> Run workflow).

## What it does

1. Checks out this repo, Tracktion Engine at the pinned commit (with JUCE) and, for the Cmajor build,
   the Cmajor headers (tag `1.0.2616`).
2. Applies `patches/tracktion_engine-<sha>.patch` (our local Tracktion changes).
3. Configures with the Visual Studio 2022 generator and builds Release (static MSVC runtime, so the
   exe needs no VC++ redistributable).
4. Runs `scripts/ci-tests.sh` against the built exe (below).
5. Uploads a portable zip (`Soft Computing Tracker.exe` + `Resources/` + licenses) as an artifact;
   on `v*` tags the Cmajor-off zip is also attached to a GitHub release.

Two matrix entries: **Cmajor off** (the gate) and **Cmajor on** (experimental, `continue-on-error`:
compiles in Cmajor patch hosting; the JIT runtime `CmajPerformer.dll` is not bundled - Cmajor only ships
it inside its Windows installer - so it is found in an installed Cmajor / next to the exe).

## Tests

`scripts/ci-tests.sh <exe> [outdir]` runs the app's own headless self-tests (`Source/SelfTests.h`):
undo, transpose, duplicate, scale lock, melodic FX, slice keys, range, mute/solo, scopes, mixer,
project save + reload, UI snapshots, and an offline render that must not be silent. Every test runs;
the script exits 1 if any gating one failed. Tests listed in `LT_TEST_OPTIONAL` only warn
(currently `playhead tune`, which also fail on macOS: the sampler playhead reads -1). Outputs
(PNG/WAV/logs) are uploaded as the `test-output-cmajor-*` artifact.

The same script runs locally:

    scripts/ci-tests.sh "build/SoftComputingTracker_artefacts/Release/Soft Computing Tracker.app/Contents/MacOS/Soft Computing Tracker"

Tests that need a plugin (`--plugintest`, `--fxtest`, `--cctest`, `--monotest`) or live MIDI / audio
devices (`--miditest`, `--rectest`, ...) are not run in CI.

## Windows differences

- Data folders live in `Resources/` next to the exe (`CmajorPatches`, `CmajorViews`, `Licenses`);
  on macOS they are in `Contents/Resources` of the bundle.
- Audio Units are macOS-only; VST3 hosting works on both.
- The File menu is a menu bar in the window (macOS: the system menu bar). `Ctrl` replaces `Cmd`.
- Caps Lock -> EDIT is macOS-only.
- The exe is unsigned: SmartScreen will warn on first run.
