# Writing Cmajor patches for Soft Computing Tracker (for the Pharo / Phausto patch generator)

Audience: whoever (or whatever) generates `.cmajor` + `.cmajorpatch` files from Pharo/Phausto
(Faust → `-lang cmajor-poly`). Everything the app shows for a patch is derived from the Cmajor
source, so the generator controls the UI purely through **endpoints and their `[[ annotations ]]`**.
For how to restyle the view itself see `README.md` in this folder.

---

## 1. How the UI is generated today

A patch with **no `"view"` in its `.cmajorpatch` manifest** gets the app's generic view,
`cmajorViews/generic-patch-view.js` (ProTracker-styled). It replaces Cmajor's built-in generic view.
A patch that declares its own `"view"` (TX81Z, Pro54) keeps its own GUI — so a generator should
**not** emit a `view` unless it ships a full custom GUI.

The view asks the patch for its endpoint list and builds controls from it:

| Cmajor endpoint | UI result |
|---|---|
| `input event float32 x [[ ... ]]` / `input value float32 x` (a *parameter*, i.e. not `hidden`) | one row: label + control |
| `... [[ boolean ]]` | ON/OFF button with LED |
| `... [[ text: "a\|b\|c", min:, max: ]]` | list: arrows + click-for-menu |
| anything else numeric | horizontal bar: drag (shift = fine), wheel, arrows, double-click to type, alt/cmd-click = reset |
| `input stream` / `output stream` | **no UI** (audio) |
| `output event float32 x [[ meter: true ]]` | read-only **meter bar** at the top (see §3) |

### Annotations the view understands

All on the endpoint, e.g. `[[ name: "Cutoff", min: 20.0f, max: 20000.0f, init: 1000.0f, step: 1.0f, unit: "Hz", group: "Filter" ]]`

| Key | Meaning | Default if missing |
|---|---|---|
| `name` | label (shown UPPER-CASE; tooltip has the original) | the endpoint ID |
| `min`, `max` | range | 0 … 1 |
| `init` | default / alt-click reset value | `min` |
| `step` | quantisation; also decides the number of decimals shown | 0 (continuous; `discrete` ⇒ 1) |
| `unit` | suffix on the value, e.g. `"dB"`, `"Hz"`, `"s"` | none |
| `group` | parameters with the same `group` are put under one header (keep them contiguous in the source) | none |
| `boolean` | render as ON/OFF button | off |
| `text: "a\|b\|c"` | choice list; item *i* ↔ value `min + i*(max-min)/(n-1)` | none |
| `hidden` | not shown at all | shown |
| `meter` | on an **output event**: draw a meter (§3) | — |

Rules of thumb for the generator:
- Always emit `name`, `min`, `max`, `init`, and `step` (Faust sliders already provide them).
  Without `step` the bar is continuous; with it the displayed decimals follow `step`.
- Give every parameter a human `name` (the Faust label) — the endpoint ID (`event_CompressorAttack`)
  is ugly.
- Keep one parameter per endpoint; the app stores parameter values by endpoint ID, so **don't rename
  IDs between versions** (saved projects would lose the values).
- Footer text: "MADE WITH PHARO, FAUST AND CMAJOR" is fixed; `V<version>` comes from the manifest `version`.
  Title strip: manifest `name`; tag INSTR / FX comes from `isInstrument` / `"category": "effect"`.
  `"manufacturer": "Soft Computing"` shows the Soft Computing logo there; any other shows Cmajor's.

### Manifest (`<Name>.cmajorpatch`)

```json
{ "CmajorVersion": 1, "ID": "pharo.Dynamiks", "version": "1.0", "name": "Dynamiks",
  "description": "…", "manufacturer": "Pharo Association",
  "isInstrument": false, "source": [ "Dynamiks.cmajor" ] }
```

Effects: `isInstrument: false`, one `input stream` (the app feeds the track audio; the engine makes
mono-output plugins stereo itself, see the project memory "Mono policy").

### Where patches go

Put the folder in the repo's `cmajorPatches/<Name>/`. Every build rsyncs `cmajorPatches/` into
`Contents/Resources/CmajorPatches` and scans it at startup. Test an effect offline with

```sh
APP="build/SoftComputingTracker_artefacts/Release/Soft Computing Tracker.app/Contents/MacOS/Soft Computing Tracker"
"$APP" --fxtest cmajorPatches/TX81Z/TX81Z.cmajorpatch cmajorPatches/<Name>/<Name>.cmajorpatch /tmp/out.wav
```

(prints `wet rms` / `wet-dry rms` and writes `/tmp/out_ui.png`; "PASSED" = it compiled and made sound).

---

## 2. Gain-reduction meter: what was done by hand in Dynamiks

Goal: show how many dB the compressor is currently taking off.

### 2.1 Find the signal

In the Faust-generated code the compressor's gain (dB, ≤ 0) is the smoothed state `fRec0[0]`:

```
fSlow1 = 1/max(eps, ratio) - 1                                   // ≤ 0
fRec0[0] = fSlow1 * max(20*log10(env) - threshold, 0) * (1-c) + c * fRec0[1]
fTemp3 = input * pow(10, 0.05 * fRec0[0])                        // applied to the audio
```

i.e. `fRec0[0]` = gain change in dB (0 = no reduction, −6 = 6 dB reduction). For a generator the
equivalent is "the dB value that is converted with `pow(10, 0.05 * x)` and multiplied into the
signal".

### 2.2 Add an output event (the actual change in `Dynamiks.cmajor`)

Declaration next to the other outputs:

```cmajor
// Gain reduction meter (dB, 0 = none): sent ~every 512 samples, drawn by the generic patch view
output event float32 event_GainReduction [[ name: "Gain reduction", unit: "dB", min: -24.0f, max: 0.0f, meter: true ]];
int32 meterCount;
```

In `main()`'s `loop`, right after the `output0 <- …; output1 <- …;` lines:

```cmajor
meterCount = meterCount + 1;
if (meterCount >= 512) { meterCount = 0; event_GainReduction <- fRec0[0]; }
```

Why throttled: an event per sample would flood the host→GUI message queue. 512 samples ≈ 11 ms at
44.1 kHz, plenty for a meter. Do not send from `control()` — that only runs on parameter change.

Notes:
- `min`/`max` define the bar scale: the bar fills from the right as the value goes from `max`
  (empty) to `min` (full). Use `min: -24` for a compressor; widen it for limiters.
- Values outside the range are clamped on the bar but the number printed is the true value.
- No `init` needed. The meter shows `max` until the first event arrives.
- Same recipe works for any one-number readout: input level, output peak, LFO position, gate
  open/closed — emit a throttled `output event float32` with `meter: true` and the right range/unit.
  (The view currently draws every meter as a right-anchored bar; a left-anchored/peak-style
  meter would need a small change in `addMeters()` in `generic-patch-view.js`.)

### 2.3 What the view does with it (`generic-patch-view.js`, `addMeters()`)

1. `status.details.outputs` is filtered to `endpointType === "event"` with `annotation.meter`.
2. One `.row.meter-row` per meter is inserted at the top of `#params`.
3. `patchConnection.addEndpointListener(endpointID, cb)`; `cb(value)` sets the fill width to
   `(max - value)/(max - min)` and the text to `value.toFixed(1) + " " + unit`.
4. Listeners are removed in `removeParameterListeners()` (called from `build()` and on disconnect).

Meter bars are styled by `.meter`, `.meter .fill`, `.meter-row` in `getHTML()` (red fill growing
from the right, 60 ms CSS transition for smoothing).

---

## 3. Instructions for the generator (checklist)

When generating an **effect with a compressor/limiter/gate/expander**:

1. Identify the dB gain value applied to the signal (the exponent in `pow(10, 0.05*x)`), per
   channel if linked-stereo is not used — use the minimum (largest reduction) for a single meter.
2. Add `output event float32 event_GainReduction [[ name: "Gain reduction", unit: "dB", min: -24.0f, max: 0.0f, meter: true ]];`
3. Add the `int32 meterCount;` state variable and the throttled send (§2.2) inside the sample loop,
   after the stream outputs are written and before `advance()`.
4. Do not add `view` to the manifest; do not hide the endpoint.
5. Run `--fxtest` (§1); it must still print `PASSED`.
6. Open the patch window in the app, play loud material through it: the meter must move. (Not yet
   verified for Dynamiks at the time of writing — only compile + audio render were tested.)

**Faust side (unverified idea):** a Faust `hbargraph("Gain reduction[unit:dB]", -24, 0)` driven by
the gain signal may be emitted by the Cmajor backend as an output endpoint; if so, the generator
only needs to add the `meter: true` annotation (or post-process the generated text). If the
backend's output is not usable, post-process the generated `.cmajor` text as in §2.2 — the
patterns (`output1 <- …;` line, `advance();`) are stable in Faust's `cmajor-poly` output.

**Regeneration warning:** `Dynamiks.cmajor` is overwritten every time Pharo regenerates it, so the
meter lines must come from the generator (or a post-processing step), not from hand-edits.
