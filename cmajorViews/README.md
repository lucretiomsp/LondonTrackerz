# Modifying the Cmajor generic view

`generic-patch-view.js` is the GUI Soft Computing Tracker shows for every Cmajor patch that has **no GUI of
its own** (no `"view"` in its `.cmajorpatch` manifest). It replaces Cmajor's built-in generic view.
Patches with their own GUI (e.g. TX81Z, Pro54) are not affected.

Line numbers below refer to the file as of 2026-12-03 — search for the quoted names if they drift.

---

## 1. Workflow

### Fast loop: browser preview (no build)

```sh
cd cmajorViews && python3 -m http.server 8000
open http://localhost:8000/preview.html        # Chrome/Safari; reload after each edit
```

`preview.html` creates the view with a fake patch (a handful of parameters with groups, units, a
list, a boolean, a hidden one). Edit its `inputs` array to try other cases. Value changes are
logged to the browser console. The logos are missing there (served only inside the app). The
preview box can be resized from its bottom-right corner to check the layout at different window
sizes.

### In the app

```sh
export PATH=/opt/homebrew/bin:$PATH; cmake --build build -j10
```

Every build rsyncs `cmajorViews/` into `Soft Computing Tracker.app/Contents/Resources/CmajorViews/`
(target `SoftComputingTrackerCmajorViews`; `*.md` and `preview.html` are excluded). Then load a
GUI-less Cmajor patch (e.g. bundled *StereoDelay*) as instrument/FX and open its window.

### Check nothing broke

```sh
build/SoftComputingTracker_artefacts/Release/Soft\ Computing\ Tracker.app/Contents/MacOS/Soft\ Computing\ Tracker --cmajorviewtest /tmp/cv.txt
```

It checks the file is bundled and served in place of Cmajor's. **Keep the string
`lt-generic-patch-view` in the file** — the test looks for it.

---

## 2. How the file is organised

| Part | Lines | What it does |
|---|---|---|
| `palette` | 21–35 | All named colours |
| `getOptions`, `decimalsFor` | 38–61 | Parses `"a\|b\|c"` lists; picks how many decimals to show |
| `class Parameter` | 67–114 | One parameter: range, step, default, unit, **`format()` = how the value is printed** |
| `build()` | 170–236 | Reads the patch's parameters, makes group headers + grids + rows |
| `createRow()` | 280–304 | One row = label + control; picks the control type |
| `createBar()` | 336–420 | Number control: bar, drag, wheel, arrows, double-click edit |
| `createToggle()` | 462–493 | Boolean control: ON/OFF button with LED |
| `createOptions()` | 495–540 | List control: box + arrows + pop-up menu |
| `openMenu()` | 545–594 | The pop-up list |
| `getHTML()` | 608–968 | **All CSS** (`<style>`) + the page skeleton (header / params / footer) |
| `createPatchView()` | 977 | Entry point Cmajor calls |

Each control returns `{ element, update(value) }`: `element` goes into the row, `update` is
called whenever the value changes (from the mouse *or* from the patch/host).

The view lives in a **shadow DOM**, so its CSS can't leak into or be affected by anything else.

---

## 3. Colours

### The palette (lines 21–35)

| Key | Default | Used for |
|---|---|---|
| `panel` | `#888888` | Background grey of panels, rows, buttons |
| `bevelLight` / `bevelDark` | `#bbbbbb` / `#555555` | 3-D bevel edges (top-left light, bottom-right dark = raised) |
| `panelText` | `#000000` | Labels, arrow triangles, logo tint |
| `panelTextHi` | `#ffffff` | Text on dark/pressed things (toggle ON, menu hover) |
| `valueBg` | `#000000` | Sunken boxes (bars, displays, title) |
| `valueText` | `#eeeeee` | Text in sunken boxes (bar values, title) |
| `accent` | `#ffdd55` | Yellow: bar fill edge, group headers, tag, typing editor |
| `centreBar` | `#3a3a5a` | Bar fill, menu hover |
| `fxValue` | `#99ee99` | Green: LED on, footer value, menu tick |
| `velocity` | `#88ccff` | Blue: list (option) values |
| `error` | `#ff6655` | (spare) |

Change a value there and it changes everywhere it's used. The palette is pasted into the CSS via
`${p.name}` in `getHTML()`.

### Colours that are NOT in the palette (hard-coded in the CSS)

- `#929292` — hover background of `.arrow:hover` and `.toggle:hover`
- `#4a4a7a` — bar fill while dragging (`.bar.dragging .fill`)

Move them into the palette if you change them often (`hover: "#929292"` → `${p.hover}`).

### Recipes

- **Dark theme**: `panel: "#2b2b2b"`, `bevelLight: "#444"`, `bevelDark: "#111"`,
  `panelText: "#ccc"`, and change the two hard-coded hovers to something like `#353535`.
- **Different bar fill**: `.fill` → `background` (fill colour) and `border-right` (the
  yellow "needle"). For a gradient: `background: linear-gradient(90deg, #224, #66a);`
- **Flat look (no bevels)**: in `.raised`, `.sunken`, `.row`, `.arrow` replace the
  `border-color: …` lines by a single colour, or set `border: none`.
- **Each group its own colour**: in `build()` where the group header is made, add
  e.g. `grid.style.setProperty ("--group-colour", colourFor (currentGroup))`, then use
  `var(--group-colour)` in the `.fill` CSS.

---

## 4. Fonts and text

All in `getHTML()`:

- Font family/weight/size for everything: the `*` rule (line ~614):
  `font-family: Menlo, Monaco, Consolas, monospace; font-weight: bold; font-size: 12px;`
- Title size: `#title { font-size: 14px }`; tag (INSTR/FX): `#tag`; group headers: `.group`.
- **Upper-case**: done in JavaScript, not CSS — search for `.toUpperCase()` (labels in
  `createRow`, title in `build`, groups, list values, menu items, footer). Remove those calls to
  show names as the patch author wrote them.
- Label column width: `.label { width: 96px }`. Long names are cut with `…`
  (`text-overflow: ellipsis`); the full name is in the tooltip (`label.title`).

---

## 5. Sizes and layout ("orientation")

### Columns of the parameter grid

`.grid` (line ~719):

```css
grid-template-columns: repeat(auto-fill, minmax(230px, 1fr));
```

= "as many columns as fit, each at least 230 px wide". So:

- **Always one column (a vertical list)**: `grid-template-columns: 1fr;`
- **Exactly 2 / 3 / 4 columns**: `grid-template-columns: repeat(3, 1fr);`
- **Narrower cells, more per line**: lower `230px`.
- **Space between cells**: `gap: 4px`.

### Groups side by side instead of stacked

`#params` stacks group header + grid pairs vertically. To put groups in columns next to each
other, wrap each header + grid in a container in `build()`:

```js
// in build(), where a new group starts:
const section = document.createElement ("div");
section.className = "section";
if (currentGroup) { /* append header to section instead of paramsElement */ }
grid = document.createElement ("div");
grid.className = "grid";
section.appendChild (grid);
this.paramsElement.appendChild (section);
```

```css
#params  { display: flex; flex-direction: row; gap: 8px; align-items: flex-start; }
.section { flex: 1; min-width: 200px; }
.grid    { grid-template-columns: 1fr; }
```

### Row height, label on top instead of on the left

- Row height: `.row { height: 30px }`, control height: `.control { height: 22px }`.
- **Label above the control** (good for narrow cells):

```css
.row   { flex-direction: column; align-items: stretch; height: auto; padding: 4px 6px; gap: 3px; }
.label { width: auto; padding-right: 0; text-align: center; }
```

### Vertical faders instead of horizontal bars

Three small changes:

1. CSS — make the cells tall and narrow and the fill grow from the bottom:

```css
.grid   { grid-template-columns: repeat(auto-fill, minmax(70px, 1fr)); }
.row    { flex-direction: column; height: 180px; padding: 4px; gap: 4px; }
.label  { width: auto; padding: 0; text-align: center; }
.control{ flex-direction: column; height: auto; flex: 1; width: 100%; }
.bar    { cursor: ns-resize; }
.fill   { left: 0; right: 0; bottom: 0; top: auto; border-right: none; border-top: 2px solid ${p.accent}; }
.arrow  { width: auto; height: 18px; margin: 2px 0 0 0; }
```

2. `createBar()` → `update`: set the height instead of the width:

```js
fill.style.height = (param.toNormalised (value) * 100).toFixed (2) + "%";
```

3. `createBar()` → `pointermove`: base the sensitivity on the bar's height:

```js
const width = Math.max (60, bar.clientHeight);
```

(The drag already reacts to both directions: `pixels = dx - dy`, so up/right = increase.)

Toggles and lists stay horizontal; give `.toggle` `width: 100%` if they look odd in a tall cell.

### Header and footer

- Remove the footer info display: delete the `<div class="footer raised">…</div>` line at the
  end of `getHTML()` **and** make `showParameter()` / `showIdle()` return early (they write into
  it).
- Header height: `.header { height: 32px }`. Logo size: `.logo { width: 64px; height: 19px }`.
  The logo is an SVG used as a mask, so its colour is `background-color` (currently `panelText`).
- Patches whose manifest `manufacturer` is "Soft Computing" (case and spaces ignored) show
  `softcomputing-logo.png` instead, in a taller strip: `.header.soft-computing` / `.sc-logo`.

### Window size

The view fills whatever window the app gives it (`connectedCallback` sets 100 %). The window size
itself is decided by the app/Cmajor, not by this file; for patches with their own view it comes
from the manifest's `"view": { "width", "height" }`.

---

## 6. Numbers: how values are shown and edited

### Decimals

`decimalsFor (range, step)` (line 52):

- If the parameter has a `step`, the decimals of the step are used (`0.01` → 2, max 4).
- Otherwise by range: range ≥ 50 → 0 decimals, ≥ 5 → 1, smaller → 2.

To always show e.g. 2 decimals: `function decimalsFor() { return 2; }`.

### Formatting — `Parameter.format()` (line 104)

```js
return v.toFixed (this.decimals) + (this.unit ? " " + this.unit : "");
```

Ideas (put them before that line):

```js
// kHz above 1000 Hz
if (this.unit === "Hz" && v >= 1000)
    return (v / 1000).toFixed (2) + " kHz";

// ms for seconds below 1
if (this.unit === "s" && v < 1)
    return (v * 1000).toFixed (0) + " ms";

// dB: show -INF at the bottom
if (this.unit === "dB" && v <= this.min)
    return "-INF";

// percent for 0..1 parameters without a unit
if (! this.unit && this.min === 0 && this.max === 1)
    return Math.round (v * 100) + " %";

// tracker style: hex, 00..FF / 00..7F
if (this.unit === "hex")
    return Math.round (v).toString (16).toUpperCase().padStart (2, "0");
```

`format()` is used by the bar text, the footer and the list box, so all of them stay consistent.
ON/OFF text for booleans is also there (and in `createToggle`'s `update`).

### Typing a value (double-click)

`editValue()` (line 423): the field starts with `param.value.toFixed (param.decimals)` and
`parseFloat` reads it back. If you format as kHz/ms, also convert what is typed, e.g. accept
`"2k"`: `let v = parseFloat (t); if (/k$/i.test (t)) v *= 1000;`.

### Drag / wheel / arrow sensitivity

In `createBar()`:

| What | Where | Default |
|---|---|---|
| Arrow / wheel step | `smallStep` | the param's `step`, or 1/100 of the range |
| Coarse step (shift + arrow/wheel) | `coarse ? 10 : 1` | ×10 |
| Drag: full range per | `width = Math.max (60, bar.clientWidth)` | one bar width |
| Fine drag (shift) | `e.shiftKey ? 0.1 : 1` | ×0.1 |
| Arrow auto-repeat | `createArrow`: `repeat (350)` then `repeat (60)` | 350 ms delay, then every 60 ms |
| Reset to default | `e.altKey \|\| e.metaKey` in `pointerdown` | alt- or cmd-click |

Drag twice as slow: `const width = Math.max (60, bar.clientWidth) * 2;`

### Logarithmic bars (e.g. frequency)

The fill is linear (`toNormalised`). For a log-feeling cutoff knob, make the bar position and the
drag work in log space — in `Parameter`:

```js
get isLog() { return this.unit === "Hz" && this.min > 0; }

toNormalised (v)
{
    if (this.isLog) return Math.log (v / this.min) / Math.log (this.max / this.min);
    return this.max > this.min ? (v - this.min) / (this.max - this.min) : 0;
}

fromNormalised (n)
{
    if (this.isLog) return this.min * Math.pow (this.max / this.min, n);
    return this.min + n * (this.max - this.min);
}
```

and in `createBar()` → `pointermove`, drag in normalised units:

```js
const n = param.toNormalised (dragStart.value) + pixels / width * (e.shiftKey ? 0.1 : 1);
this.setValue (param, param.fromNormalised (clamp (n, 0, 1)));
```

---

## 7. What the *patch* controls (no JS changes needed)

The view reads each parameter's annotation in the patch's `.cmajor` source. Patch authors (you)
can change a lot without touching the view:

```cpp
input value float cutoff  [[ name: "Cutoff", min: 20, max: 20000, init: 2000, unit: "Hz", group: "Filter" ]];
input value float attack  [[ name: "Attack", min: 0, max: 5, step: 0.01, unit: "s" ]];
input value int   voices  [[ name: "Voices", min: 1, max: 16, init: 8, step: 1 ]];
input value bool  mono    [[ name: "Mono", boolean ]];
input value int   mode    [[ name: "Mode", text: "LP|BP|HP|Notch" ]];
input value float debug   [[ name: "Debug", hidden ]];
```

| Annotation | Effect in the view |
|---|---|
| `name` | Label (shown upper-case) |
| `min`, `max` | Range of the bar |
| `init` | Starting value and the alt/cmd-click reset value |
| `step` (or `discrete`) | Snapping, arrow step, number of decimals |
| `unit` | Text after the number (and a hook for custom formatting, see §6) |
| `group` | Parameters with the same group are put under one header. A new header starts whenever the group *changes*, so declare a group's parameters next to each other |
| `boolean` | ON/OFF toggle instead of a bar |
| `text: "a\|b\|c"` | List control (arrows + pop-up menu); `min`/`max` map onto the items |
| `hidden` | Not shown |

Order of parameters in the view = order of declaration in the patch.

**Envelope graph:** four numeric parameters of the same `group` (or all without one) named `Attack`,
`Decay`, `Sustain` and `Release`, optionally all with the same prefix (`Filter Attack`, …), are
shown as one ADSR graph with draggable points instead of four bars, whatever their declaration order. See
`findEnvelopes()` and `createEnvelope()`.

You can also invent your own annotations (e.g. `style: "knob"`, `colour: "#f80"`) and read them in
`Parameter`'s constructor (`a.style`, `a.colour`) to drive the view per parameter.

---

## 8. Adding a new kind of control (e.g. a knob)

1. Write `createKnob (param)` next to `createBar()`. It must return
   `{ element, update (value) }`. Change values only through
   `this.withGesture (param, () => this.setValue (param, v))` (or, for drags,
   `sendParameterGestureStart` on mouse-down, `setValue` while moving, `sendParameterGestureEnd`
   on mouse-up — copy the pattern from `createBar`). That keeps host undo/automation right.
2. Pick it in `createRow()`:

```js
if (param.isBoolean)              control = this.createToggle (param);
else if (param.options)           control = this.createOptions (param);
else if (param.style === "knob")  control = this.createKnob (param);   // from a style annotation
else                              control = this.createBar (param);
```

3. Add its CSS to `getHTML()`. A simple knob can be a `div` with `border-radius: 50%` and a
   pointer line rotated with `transform: rotate(${-135 + 270 * param.toNormalised (value)}deg)`
   in `update`; or draw it in an inline `<svg>`.

---

## 9. Different views for different patches (reuse instead of copy)

To give one patch its own look while reusing all of this:

1. Export the class at the bottom of `generic-patch-view.js`:
   `export { SoftComputingTrackerGenericView, Parameter };`
2. In the patch folder, add `myView.js` and declare it in the manifest:
   `"view": { "src": "myView.js", "width": 600, "height": 400, "resizable": true }`

```js
import { SoftComputingTrackerGenericView } from "/cmaj_api/cmaj-generic-patch-view.js";

class MyView extends SoftComputingTrackerGenericView
{
    getHTML()
    {
        // reuse the base page, add/override CSS rules after it (later rules win)
        return super.getHTML() + `<style> .grid { grid-template-columns: 1fr; } </style>`;
    }

    createRow (param)
    {
        const row = super.createRow (param);
        if (param.id === "cutoff") row.style.gridColumn = "1 / -1";   // full width
        return row;
    }
}

customElements.define ("my-patch-view", MyView);   // each subclass needs its own tag name

export default function createPatchView (patchConnection) { return new MyView (patchConnection); }
```

Overriding `getHTML()` (styles), `createRow()` / `createBar()` (controls) and
`Parameter.prototype.format` (numbers) covers most changes. Not yet verified in the app: whether
the `/cmaj_api/cmaj-generic-patch-view.js` import gets Soft Computing Tracker's file for a patch that has its
own view. Check with the browser dev tools / `--cmajorviewtest`.

Smaller changes don't need a separate view at all: use annotations (§7).

---

## 10. Gotchas

- Keep `hasOwnTitleBar() { return true; }`, or Cmajor adds a second title bar.
- Keep the `if (! window.customElements.get (…))` guard: the file can be loaded twice in one page.
- `build()` runs again on every status update (e.g. patch recompiled): any state that's not in the
  parameters is lost. It removes old listeners first; do the same for anything you add
  (timers, window listeners) — `disconnectedCallback()` is where things get cleaned up.
- `wheel` listeners need `{ passive: false }` to be able to `preventDefault()` (else the panel
  scrolls).
- Changes only show in the app after a **build** (the file is copied into the bundle), and
  the plugin window must be closed and reopened.
- No external URLs / CDNs: the view must work offline inside the app.
