//
//  Soft Computing Tracker's generic Cmajor patch view
//  ------------------------------------------
//  Shown for every Cmajor patch that has no GUI of its own (no "view" in its manifest), in place
//  of Cmajor's built-in generic view (cmaj_api/cmaj-generic-patch-view.js). The app serves this
//  file under that name - see lt::cmajor::initialise() in Source/CmajorSupport.cpp and the
//  readJavascriptResource() patch in CMakeLists.txt. A patch can still override it by shipping
//  its own cmaj_api/cmaj-generic-patch-view.js, or by declaring a "view" in its manifest.
//
//  Styled like the rest of the app (ProTracker 2.x): grey bevelled panels, black sunken value
//  displays, bold monospaced capitals. The title strip shows the Soft Computing logo for patches
//  whose manifest "manufacturer" is Soft Computing, and the Cmajor wordmark for all others.
//
//  Controls, per parameter endpoint:
//    - numbers:  a bar - drag (shift = fine), mouse wheel, the arrows (hold to repeat, shift =
//                coarse), double-click to type a value, alt/cmd-click to reset to the default
//    - booleans: an ON/OFF button with an LED
//    - lists ("a|b|c" text annotation): arrows to step, click the value for a menu
//    - envelopes: four numbers of one group named Attack, Decay, Sustain and Release (optionally
//                all with the same prefix, "Filter Attack"...) also get an envelope graph with
//                draggable points (shift = fine, alt/cmd-click = reset)
//  The display at the bottom shows the control under the mouse, like the tracker's info boxes.
//

const palette =
{
    panel:       "#888888",
    bevelLight:  "#bbbbbb",
    bevelDark:   "#555555",
    panelText:   "#000000",
    panelTextHi: "#ffffff",
    valueBg:     "#000000",
    valueText:   "#eeeeee",
    accent:      "#ffdd55",
    centreBar:   "#3a3a5a",
    fxValue:     "#99ee99",
    velocity:    "#88ccff",
    error:       "#ff6655",
};

//==============================================================================
function getOptions (annotation)
{
    const text = annotation?.text;

    if (typeof text !== "string" || ! text.includes ("|"))
        return null;

    const items = text.split ("|");
    const min = annotation.min ?? 0;
    const max = annotation.max ?? (items.length - 1);
    const step = items.length > 1 ? (max - min) / (items.length - 1) : 1;
    return { items, min, step };
}

function decimalsFor (range, step)
{
    if (step > 0)
    {
        const s = String (step);
        return s.includes (".") ? Math.min (4, s.length - s.indexOf (".") - 1) : 0;
    }

    return range >= 50 ? 0 : range >= 5 ? 1 : 2;
}

function clamp (v, lo, hi)      { return Math.min (hi, Math.max (lo, v)); }

/** True for Soft Computing's own patches (manifest "manufacturer", ignoring case and spaces). */
function isSoftComputingPatch (manifest)
{
    return String (manifest.manufacturer ?? "").toLowerCase().replace (/\s+/g, "") === "softcomputing";
}

//==============================================================================
/** One parameter: knows its range and how to show its value. */
class Parameter
{
    constructor (endpoint)
    {
        const a = endpoint.annotation ?? {};
        this.id = endpoint.endpointID;
        this.name = String (a.name ?? endpoint.endpointID);
        this.unit = a.unit ? String (a.unit) : "";
        this.isBoolean = !! a.boolean;
        this.options = getOptions (a);
        this.min = Number (a.min ?? (this.isBoolean ? 0 : 0));
        this.max = Number (a.max ?? (this.isBoolean ? 1 : 1));
        this.step = Number (a.step ?? (a.discrete ? 1 : 0));
        this.init = Number (a.init ?? this.min);
        this.group = a.group ? String (a.group) : "";
        this.value = this.init;
        this.decimals = decimalsFor (this.max - this.min, this.step);
    }

    quantise (v)
    {
        v = clamp (v, this.min, this.max);

        if (this.step > 0)
            v = clamp (this.min + Math.round ((v - this.min) / this.step) * this.step, this.min, this.max);

        return v;
    }

    toNormalised (v)     { return this.max > this.min ? (v - this.min) / (this.max - this.min) : 0; }

    optionIndex (v)
    {
        const o = this.options;
        return clamp (Math.round ((v - o.min) / (o.step || 1)), 0, o.items.length - 1);
    }

    format (v)
    {
        if (this.isBoolean)
            return v >= 0.5 ? "ON" : "OFF";

        if (this.options)
            return this.options.items[this.optionIndex (v)];

        return v.toFixed (this.decimals) + (this.unit ? " " + this.unit : "");
    }
}

//==============================================================================
/** Finds the complete ADSR sets: a list of { title, attack, decay, sustain, release } (Parameters). */
function findEnvelopes (params)
{
    const sets = new Map();

    for (const param of params)
    {
        const match = /^(.*?)[\s_-]*(attack|decay|sustain|release)$/i.exec (param.name.trim());

        if (! match || param.isBoolean || param.options || param.min < 0 || param.max <= param.min)
            continue;

        const key = param.group + "|" + match[1].toLowerCase();

        if (! sets.has (key))
            sets.set (key, { title: (match[1] + " envelope").trim() });

        sets.get (key)[match[2].toLowerCase()] ??= param;
    }

    return [...sets.values()].filter (e => e.attack && e.decay && e.sustain && e.release);
}

//==============================================================================
class SoftComputingTrackerGenericView extends HTMLElement
{
    constructor (patchConnection)
    {
        super();
        this.patchConnection = patchConnection;
        this.controls = new Map();     // endpointID -> { param, update (value) }
        this.listeners = [];

        this.statusListener = (status) =>
        {
            this.status = status;
            this.build();
        };

        this.attachShadow ({ mode: "open" });
        this.shadowRoot.innerHTML = this.getHTML();
        this.headerElement = this.shadowRoot.getElementById ("header");
        this.titleElement = this.shadowRoot.getElementById ("title");
        this.tagElement = this.shadowRoot.getElementById ("tag");
        this.paramsElement = this.shadowRoot.getElementById ("params");
        this.displayName = this.shadowRoot.getElementById ("display-name");
        this.displayValue = this.shadowRoot.getElementById ("display-value");
    }

    /** Tells Cmajor's wrapper code not to add a title bar of its own. */
    hasOwnTitleBar()    { return true; }

    connectedCallback()
    {
        // createPatchView() pins the view to a fixed size: fill the window instead
        this.style.width = "100%";
        this.style.height = "100%";

        this.patchConnection.addStatusListener (this.statusListener);
        this.patchConnection.requestStatusUpdate();
    }

    disconnectedCallback()
    {
        this.patchConnection.removeStatusListener (this.statusListener);
        this.removeParameterListeners();
        this.closeMenu();
    }

    //==============================================================================
    removeParameterListeners()
    {
        for (const [id, fn] of this.listeners)
            this.patchConnection.removeParameterListener (id, fn);

        this.listeners = [];

        for (const [id, fn] of this.meterListeners ?? [])
            this.patchConnection.removeEndpointListener (id, fn);

        this.meterListeners = [];
    }

    /** Output events annotated [[ meter: true ]] (e.g. a compressor's gain reduction) get a read-only meter. */
    addMeters()
    {
        const outputs = (this.status?.details?.outputs ?? [])
                          .filter (e => e.endpointType === "event" && e.annotation?.meter);

        for (const endpoint of outputs)
        {
            const min = endpoint.annotation.min ?? -24, max = endpoint.annotation.max ?? 0;
            const unit = endpoint.annotation.unit ? " " + endpoint.annotation.unit : "";

            const row = document.createElement ("div");
            row.className = "row meter-row";
            row.innerHTML = `<div class="label"></div><div class="control"><div class="bar meter sunken"><div class="fill"></div><div class="bar-text"></div></div></div>`;
            row.querySelector (".label").textContent = (endpoint.annotation.name ?? endpoint.endpointID).toUpperCase();
            const fill = row.querySelector (".fill"), text = row.querySelector (".bar-text");

            // Reduction grows from the right edge towards the left, like a hardware GR meter
            const listener = (value) =>
            {
                if (typeof value !== "number")
                    return;

                const amount = clamp ((max - value) / (max - min), 0, 1);
                fill.style.width = (amount * 100) + "%";
                text.textContent = value.toFixed (1) + unit;
            };

            listener (max);
            this.paramsElement.appendChild (row);
            this.patchConnection.addEndpointListener (endpoint.endpointID, listener);
            this.meterListeners.push ([endpoint.endpointID, listener]);
        }
    }

    build()
    {
        this.removeParameterListeners();
        this.closeMenu();
        this.controls.clear();
        this.paramsElement.innerHTML = "";

        const manifest = this.status?.manifest ?? this.patchConnection.manifest ?? {};
        this.titleElement.textContent = String (manifest.name ?? "Cmajor patch").toUpperCase();
        this.headerElement.classList.toggle ("soft-computing", isSoftComputingPatch (manifest));
        this.tagElement.textContent = manifest.isInstrument ? "INSTR" : (manifest.category === "effect" ? "FX" : "PATCH");
        this.showIdle();

        this.addMeters();

        const inputs = (this.status?.details?.inputs ?? [])
                         .filter (e => e.purpose === "parameter" && ! e.annotation?.hidden);

        if (inputs.length === 0)
        {
            const empty = document.createElement ("div");
            empty.className = "empty";
            empty.textContent = "THIS PATCH HAS NO PARAMETERS";
            this.paramsElement.appendChild (empty);
            return;
        }

        const params = inputs.map (endpoint => new Parameter (endpoint));
        const envelopes = findEnvelopes (params);
        let currentGroup = null, grid = null;

        for (const param of params)
        {
            if (grid === null || param.group !== currentGroup)
            {
                currentGroup = param.group;

                if (currentGroup)
                {
                    const header = document.createElement ("div");
                    header.className = "group";
                    header.textContent = currentGroup.toUpperCase();
                    this.paramsElement.appendChild (header);
                }

                grid = document.createElement ("div");
                grid.className = "grid";
                this.paramsElement.appendChild (grid);
            }

            const envelope = envelopes.find (e => [e.attack, e.decay, e.sustain, e.release].includes (param));

            // An envelope's panel holds the rows of all four parameters, and goes above the group's others
            if (! envelope)
                grid.appendChild (this.createRow (param));
            else if (! this.controls.has (param.id))
                this.paramsElement.insertBefore (this.createEnvelope (envelope), grid);

            const listener = (value) =>
            {
                if (typeof value !== "number")
                    return;

                param.value = value;
                this.controls.get (param.id)?.update (value);

                if (this.hovered === param)
                    this.showParameter (param);
            };

            this.patchConnection.addParameterListener (param.id, listener);
            this.listeners.push ([param.id, listener]);
            this.patchConnection.requestParameterValue (param.id);
        }
    }

    //==============================================================================
    // Talking to the patch

    setValue (param, value)
    {
        value = param.quantise (value);

        if (value === param.value)
            return;

        param.value = value;
        this.controls.get (param.id)?.update (value);
        this.patchConnection.sendEventOrValue (param.id, value);
        this.showParameter (param);
    }

    /** Wraps a change in a host gesture, so the host records it as one undoable move. */
    withGesture (param, fn)
    {
        this.patchConnection.sendParameterGestureStart (param.id);
        fn();
        this.patchConnection.sendParameterGestureEnd (param.id);
    }

    showParameter (param)
    {
        this.displayName.textContent = param.name.toUpperCase();
        this.displayValue.textContent = param.format (param.value);
        this.displayValue.classList.remove ("idle");
    }

    showIdle()
    {
        const manifest = this.status?.manifest ?? {};
        this.displayName.textContent = "MADE WITH PHARO, FAUST AND CMAJOR";
        this.displayValue.textContent = manifest.version ? "V" + manifest.version : "";
        this.displayValue.classList.add ("idle");
    }

    //==============================================================================
    // Building the controls

    createRow (param)
    {
        const row = document.createElement ("div");
        row.className = "row";

        const label = document.createElement ("div");
        label.className = "label";
        label.textContent = param.name.toUpperCase();
        label.title = param.name;
        row.appendChild (label);

        let control;

        if (param.isBoolean)        control = this.createToggle (param);
        else if (param.options)     control = this.createOptions (param);
        else                        control = this.createBar (param);

        row.appendChild (control.element);
        this.controls.set (param.id, control);
        control.update (param.value);

        row.addEventListener ("pointerenter", () => { this.hovered = param; this.showParameter (param); });
        row.addEventListener ("pointerleave", () => { this.hovered = null; this.showIdle(); });
        return row;
    }

    /** A bevelled arrow button that repeats while held, like the tracker's ValueBox arrows. */
    createArrow (direction, onStep)
    {
        const button = document.createElement ("div");
        button.className = "arrow " + direction;
        let timer = null;

        const stop = () =>
        {
            clearTimeout (timer);
            timer = null;
            button.classList.remove ("pressed");
        };

        button.addEventListener ("pointerdown", (e) =>
        {
            e.preventDefault();
            button.setPointerCapture (e.pointerId);
            button.classList.add ("pressed");
            onStep (e.shiftKey);

            const repeat = (delay) => { timer = setTimeout (() => { onStep (e.shiftKey); repeat (60); }, delay); };
            repeat (350);
        });

        button.addEventListener ("pointerup", stop);
        button.addEventListener ("pointercancel", stop);
        return button;
    }

    createBar (param)
    {
        const element = document.createElement ("div");
        element.className = "control";

        const bar = document.createElement ("div");
        bar.className = "bar sunken";
        const fill = document.createElement ("div");
        fill.className = "fill";
        const text = document.createElement ("div");
        text.className = "bar-text";
        bar.append (fill, text);

        const smallStep = param.step > 0 ? param.step : (param.max - param.min) / 100;
        const nudge = (direction, coarse) =>
            this.withGesture (param, () => this.setValue (param, param.value + direction * smallStep * (coarse ? 10 : 1)));

        const up = this.createArrow ("up", (shift) => nudge (1, shift));
        const down = this.createArrow ("down", (shift) => nudge (-1, shift));
        element.append (bar, up, down);

        // Dragging: relative, so a click doesn't make the value jump
        let dragStart = null;

        bar.addEventListener ("pointerdown", (e) =>
        {
            if (e.button !== 0 || this.editor)
                return;

            e.preventDefault();

            if (e.altKey || e.metaKey)
            {
                this.withGesture (param, () => this.setValue (param, param.init));
                return;
            }

            bar.setPointerCapture (e.pointerId);
            dragStart = { x: e.clientX, y: e.clientY, value: param.value };
            this.patchConnection.sendParameterGestureStart (param.id);
            bar.classList.add ("dragging");
        });

        bar.addEventListener ("pointermove", (e) =>
        {
            if (! dragStart)
                return;

            const pixels = (e.clientX - dragStart.x) - (e.clientY - dragStart.y);
            const width = Math.max (60, bar.clientWidth);
            const delta = pixels / width * (param.max - param.min) * (e.shiftKey ? 0.1 : 1);
            this.setValue (param, dragStart.value + delta);
        });

        const endDrag = () =>
        {
            if (! dragStart)
                return;

            dragStart = null;
            bar.classList.remove ("dragging");
            this.patchConnection.sendParameterGestureEnd (param.id);
        };

        bar.addEventListener ("pointerup", endDrag);
        bar.addEventListener ("pointercancel", endDrag);
        bar.addEventListener ("dblclick", () => this.editValue (param, bar));

        bar.addEventListener ("wheel", (e) =>
        {
            e.preventDefault();

            if (e.deltaY !== 0)
                nudge (e.deltaY < 0 ? 1 : -1, e.shiftKey);
        }, { passive: false });

        return {
            element,
            update: (value) =>
            {
                fill.style.width = (param.toNormalised (value) * 100).toFixed (2) + "%";
                text.textContent = param.format (value);
            }
        };
    }

    /** Double-click on a bar: type a value, Enter keeps it, Escape cancels. */
    editValue (param, bar)
    {
        const input = document.createElement ("input");
        input.className = "editor";
        input.value = param.value.toFixed (param.decimals);
        bar.appendChild (input);
        this.editor = input;
        input.focus();
        input.select();

        let done = false;

        const finish = (keep) =>
        {
            if (done)
                return;

            done = true;
            const v = parseFloat (input.value);

            if (keep && ! isNaN (v))
                this.withGesture (param, () => this.setValue (param, v));

            input.remove();
            this.editor = null;
        };

        input.addEventListener ("keydown", (e) =>
        {
            e.stopPropagation();

            if (e.key === "Enter")   finish (true);
            if (e.key === "Escape")  finish (false);
        });

        input.addEventListener ("blur", () => finish (true));
        input.addEventListener ("pointerdown", (e) => e.stopPropagation());
    }

    /** An ADSR graph with draggable points, above the bars of its four parameters. */
    createEnvelope (envelope)
    {
        const { attack, decay, sustain, release } = envelope;

        const panel = document.createElement ("div");
        panel.className = "envelope raised";
        panel.innerHTML = `
            <div class="envelope-title"></div>
            <div class="envelope-graph sunken"><div class="envelope-plot">
              <svg viewBox="0 0 100 100" preserveAspectRatio="none">
                <path class="envelope-guides"></path>
                <path class="envelope-area"></path>
                <path class="envelope-line"></path>
              </svg>
            </div></div>
            <div class="grid"></div>`;

        panel.querySelector (".envelope-title").textContent = envelope.title.toUpperCase();
        const plot = panel.querySelector (".envelope-plot");
        const guides = panel.querySelector (".envelope-guides");
        const area = panel.querySelector (".envelope-area");
        const line = panel.querySelector (".envelope-line");

        // Attack, decay and release share one time scale, so equal times are equally wide. It's a
        // square-root scale: short times stay visible. The sustain has no length: its width is fixed.
        const longest = Math.max (attack.max, decay.max, release.max);
        const segmentWidth = 28, sustainWidth = 16;     // percent of the plot
        const timeToWidth = (t) => Math.sqrt (Math.max (0, t) / longest) * segmentWidth;
        const widthToTime = (w) => Math.pow (clamp (w / segmentWidth, 0, 1), 2) * longest;

        const createHandle = (timeParam, levelParam) =>
        {
            const handle = document.createElement ("div");
            handle.className = "envelope-handle" + (levelParam ? " both" : "");
            plot.appendChild (handle);

            const handleParams = levelParam ? [timeParam, levelParam] : [timeParam];
            let dragStart = null;

            const show = () =>
            {
                this.displayName.textContent = handleParams.map (p => p.name.toUpperCase()).join (" / ");
                this.displayValue.textContent = handleParams.map (p => p.format (p.value)).join (" / ");
                this.displayValue.classList.remove ("idle");
            };

            handle.addEventListener ("pointerenter", show);
            handle.addEventListener ("pointerleave", () => this.showIdle());

            handle.addEventListener ("pointerdown", (e) =>
            {
                if (e.button !== 0)
                    return;

                e.preventDefault();

                if (e.altKey || e.metaKey)
                {
                    for (const p of handleParams)
                        this.withGesture (p, () => this.setValue (p, p.init));

                    show();
                    return;
                }

                handle.setPointerCapture (e.pointerId);
                handle.classList.add ("dragging");
                dragStart = { x: e.clientX, y: e.clientY, width: timeToWidth (timeParam.value), level: levelParam?.value };

                for (const p of handleParams)
                    this.patchConnection.sendParameterGestureStart (p.id);
            });

            handle.addEventListener ("pointermove", (e) =>
            {
                if (! dragStart)
                    return;

                const scale = e.shiftKey ? 0.1 : 1;
                const dx = (e.clientX - dragStart.x) / Math.max (1, plot.clientWidth) * 100 * scale;
                const dy = (e.clientY - dragStart.y) / Math.max (1, plot.clientHeight) * scale;
                this.setValue (timeParam, widthToTime (dragStart.width + dx));

                if (levelParam)
                    this.setValue (levelParam, dragStart.level - dy * (levelParam.max - levelParam.min));

                show();
            });

            const endDrag = () =>
            {
                if (! dragStart)
                    return;

                dragStart = null;
                handle.classList.remove ("dragging");

                for (const p of handleParams)
                    this.patchConnection.sendParameterGestureEnd (p.id);
            };

            handle.addEventListener ("pointerup", endDrag);
            handle.addEventListener ("pointercancel", endDrag);
            return handle;
        };

        const attackHandle = createHandle (attack);
        const decayHandle = createHandle (decay, sustain);
        const releaseHandle = createHandle (release);

        const place = (handle, x, y) => { handle.style.left = x + "%"; handle.style.top = y + "%"; };

        const redraw = () =>
        {
            const peakX = timeToWidth (attack.value);
            const sustainX = peakX + timeToWidth (decay.value);
            const releaseX = sustainX + sustainWidth;
            const endX = releaseX + timeToWidth (release.value);
            const sustainY = 100 * (1 - sustain.toNormalised (sustain.value));
            const shape = `M0 100 L${peakX} 0 L${sustainX} ${sustainY} L${releaseX} ${sustainY} L${endX} 100`;

            line.setAttribute ("d", shape);
            area.setAttribute ("d", shape + " Z");
            guides.setAttribute ("d", [peakX, sustainX, releaseX].map (x => `M${x} 0 V100`).join (" "));
            place (attackHandle, peakX, 0);
            place (decayHandle, sustainX, sustainY);
            place (releaseHandle, endX, 100);
        };

        const grid = panel.querySelector (".grid");

        for (const param of [attack, decay, sustain, release])
        {
            grid.appendChild (this.createRow (param));

            // The graph follows every change, whether from the bars, the points or the host
            const control = this.controls.get (param.id);
            const updateBar = control.update;
            control.update = (value) => { updateBar (value); redraw(); };
        }

        redraw();
        return panel;
    }

    createToggle (param)
    {
        const element = document.createElement ("div");
        element.className = "control";

        const button = document.createElement ("div");
        button.className = "toggle raised";
        const led = document.createElement ("span");
        led.className = "led";
        const text = document.createElement ("span");
        button.append (led, text);
        element.appendChild (button);

        button.addEventListener ("pointerdown", (e) =>
        {
            if (e.button !== 0)
                return;

            e.preventDefault();
            this.withGesture (param, () => this.setValue (param, param.value >= 0.5 ? param.min : param.max));
        });

        return {
            element,
            update: (value) =>
            {
                const on = value >= 0.5;
                button.classList.toggle ("on", on);
                text.textContent = on ? "ON" : "OFF";
            }
        };
    }

    createOptions (param)
    {
        const element = document.createElement ("div");
        element.className = "control";

        const box = document.createElement ("div");
        box.className = "choice sunken";

        const select = (index) =>
        {
            const o = param.options;
            index = clamp (index, 0, o.items.length - 1);
            this.withGesture (param, () => this.setValue (param, o.min + index * o.step));
        };

        const left = this.createArrow ("up", () => select (param.optionIndex (param.value) + 1));
        const right = this.createArrow ("down", () => select (param.optionIndex (param.value) - 1));
        element.append (box, left, right);

        box.addEventListener ("pointerdown", (e) =>
        {
            if (e.button !== 0)
                return;

            e.preventDefault();
            e.stopPropagation();

            if (this.menu?.owner === box)
                this.closeMenu();
            else
                this.openMenu (box, param, select);
        });

        box.addEventListener ("wheel", (e) =>
        {
            e.preventDefault();

            if (e.deltaY !== 0)
                select (param.optionIndex (param.value) + (e.deltaY < 0 ? 1 : -1));
        }, { passive: false });

        return {
            element,
            update: (value) => { box.textContent = param.format (value).toUpperCase(); }
        };
    }

    //==============================================================================
    // The pop-up list for option parameters, drawn like the app's context menus

    openMenu (owner, param, select)
    {
        this.closeMenu();

        const menu = document.createElement ("div");
        menu.className = "menu raised";
        const current = param.optionIndex (param.value);

        param.options.items.forEach ((item, index) =>
        {
            const entry = document.createElement ("div");
            entry.className = "menu-item" + (index === current ? " ticked" : "");
            const tick = document.createElement ("span");
            tick.className = "tick";
            const text = document.createElement ("span");
            text.textContent = item.toUpperCase();
            entry.append (tick, text);

            entry.addEventListener ("pointerup", (e) =>
            {
                e.stopPropagation();
                select (index);
                this.closeMenu();
            });

            entry.addEventListener ("pointerdown", (e) => e.stopPropagation());
            menu.appendChild (entry);
        });

        const main = this.shadowRoot.querySelector (".main");
        main.appendChild (menu);

        // Below the box, or above it if there's no room
        const mainRect = main.getBoundingClientRect(), r = owner.getBoundingClientRect();
        const height = menu.offsetHeight;
        let top = r.bottom - mainRect.top;

        if (top + height > mainRect.height && r.top - mainRect.top - height >= 0)
            top = r.top - mainRect.top - height;

        menu.style.left = (r.left - mainRect.left) + "px";
        menu.style.minWidth = r.width + "px";
        menu.style.top = Math.max (0, top) + "px";

        const closer = () => this.closeMenu();
        const keyCloser = (e) => { if (e.key === "Escape") this.closeMenu(); };
        this.shadowRoot.addEventListener ("pointerdown", closer);
        window.addEventListener ("keydown", keyCloser);
        this.menu = { element: menu, owner, closer, keyCloser };
    }

    closeMenu()
    {
        if (! this.menu)
            return;

        this.shadowRoot.removeEventListener ("pointerdown", this.menu.closer);
        window.removeEventListener ("keydown", this.menu.keyCloser);
        this.menu.element.remove();
        this.menu = null;
    }

    //==============================================================================
    getHTML()
    {
        const p = palette;

        return `
            <style>
            * {
                box-sizing: border-box;
                margin: 0;
                padding: 0;
                user-select: none;
                -webkit-user-select: none;
                font-family: Menlo, Monaco, Consolas, monospace;
                font-weight: bold;
                font-size: 12px;
            }

            :host {
                display: block;
                width: 100%;
                height: 100%;
                background: ${p.panel};
                color: ${p.panelText};
            }

            /* The classic Amiga bevels */
            .raised {
                background: ${p.panel};
                border: 2px solid;
                border-color: ${p.bevelLight} ${p.bevelDark} ${p.bevelDark} ${p.bevelLight};
            }

            .sunken {
                background: ${p.valueBg};
                border: 1px solid;
                border-color: ${p.bevelDark} ${p.bevelLight} ${p.bevelLight} ${p.bevelDark};
            }

            .main {
                position: relative;
                display: flex;
                flex-direction: column;
                width: 100%;
                height: 100%;
                background: ${p.panel};
            }

            /* Title strip: logo, patch name, kind */
            .header {
                flex: none;
                display: flex;
                align-items: center;
                gap: 8px;
                height: 32px;
                padding: 0 6px;
            }

            .logo {
                flex: none;
                width: 64px;
                height: 19px;
                background-color: ${p.panelText};
                mask: url(cmaj_api/assets/cmajor-logo.svg) center / contain no-repeat;
                -webkit-mask: url(cmaj_api/assets/cmajor-logo.svg) center / contain no-repeat;
            }

            /* Soft Computing's own patches: a taller strip with the logo in a black well */
            .sc-logo { display: none; }

            .header.soft-computing { height: 50px; }
            .header.soft-computing .logo { display: none; }

            .header.soft-computing .sc-logo {
                display: block;
                flex: none;
                width: 60px;
                height: 42px;
                padding: 1px 2px;
                object-fit: contain;
            }

            .title-box {
                flex: 1;
                min-width: 0;
                height: 22px;
                display: flex;
                align-items: center;
                padding: 0 8px;
            }

            #title {
                flex: 1;
                color: ${p.valueText};
                font-size: 14px;
                white-space: nowrap;
                overflow: hidden;
                text-overflow: ellipsis;
            }

            #tag {
                flex: none;
                margin-left: 8px;
                color: ${p.accent};
                font-size: 11px;
            }

            /* Parameters */
            #params {
                flex: 1;
                overflow-y: auto;
                padding: 6px;
                background: ${p.panel};
            }

            .group {
                margin: 6px 0 4px;
                padding: 2px 8px;
                background: ${p.bevelDark};
                color: ${p.accent};
                border: 1px solid;
                border-color: ${p.bevelDark} ${p.bevelLight} ${p.bevelLight} ${p.bevelDark};
                font-size: 11px;
            }

            .group:first-child { margin-top: 0; }

            .grid {
                display: grid;
                grid-template-columns: repeat(auto-fill, minmax(230px, 1fr));
                gap: 4px;
            }

            .row {
                display: flex;
                align-items: center;
                height: 30px;
                padding: 0 3px 0 6px;
                background: ${p.panel};
                border: 2px solid;
                border-color: ${p.bevelLight} ${p.bevelDark} ${p.bevelDark} ${p.bevelLight};
            }

            .label {
                flex: none;
                width: 96px;
                padding-right: 6px;
                white-space: nowrap;
                overflow: hidden;
                text-overflow: ellipsis;
                cursor: default;
            }

            .control {
                flex: 1;
                min-width: 0;
                display: flex;
                align-items: stretch;
                height: 22px;
                gap: 0;
            }

            /* Number: a sunken bar */
            .bar {
                position: relative;
                flex: 1;
                min-width: 0;
                overflow: hidden;
                cursor: ew-resize;
            }

            .fill {
                position: absolute;
                left: 0; top: 0; bottom: 0;
                background: ${p.centreBar};
                border-right: 2px solid ${p.accent};
            }

            .meter { cursor: default; }
            .meter .fill { left: auto; right: 0; border-right: none; border-left: 2px solid ${p.accent}; background: #8a3a3a; transition: width 60ms linear; }
            .meter-row { margin-bottom: 4px; }

            .bar.dragging .fill { background: #4a4a7a; }

            .bar-text, .choice {
                position: relative;
                display: flex;
                align-items: center;
                justify-content: center;
                height: 100%;
                padding: 0 4px;
                color: ${p.valueText};
                font-size: 12px;
                white-space: nowrap;
                overflow: hidden;
            }

            .editor {
                position: absolute;
                inset: 0;
                width: 100%;
                border: none;
                outline: none;
                background: ${p.valueBg};
                color: ${p.accent};
                text-align: center;
                user-select: text;
                -webkit-user-select: text;
            }

            /* Envelope: the graph above its four bars */
            .envelope {
                margin-bottom: 4px;
                padding: 4px;
            }

            .envelope-title {
                padding: 0 2px 3px;
                font-size: 11px;
                cursor: default;
            }

            .envelope-graph {
                height: 120px;
                margin-bottom: 4px;
                padding: 9px 10px;      /* room for the points at the edges */
            }

            .envelope-plot {
                position: relative;
                height: 100%;
            }

            .envelope-plot svg {
                position: absolute;
                width: 100%;
                height: 100%;
                overflow: visible;
            }

            .envelope-plot path { fill: none; vector-effect: non-scaling-stroke; }
            .envelope-plot .envelope-area { fill: ${p.centreBar}; }
            .envelope-line { stroke: ${p.accent}; stroke-width: 2px; stroke-linejoin: round; }
            .envelope-guides { stroke: ${p.bevelDark}; stroke-width: 1px; stroke-dasharray: 2 3; }

            .envelope-handle {
                position: absolute;
                width: 17px;            /* easier to grab than the square that's drawn */
                height: 17px;
                transform: translate(-50%, -50%);
                cursor: ew-resize;
            }

            .envelope-handle.both { cursor: move; }

            .envelope-handle::after {
                content: "";
                position: absolute;
                inset: 4px;
                background: ${p.valueBg};
                border: 2px solid ${p.accent};
            }

            .envelope-handle:hover::after, .envelope-handle.dragging::after { background: ${p.accent}; }

            /* List: a sunken box */
            .choice {
                flex: 1;
                min-width: 0;
                color: ${p.velocity};
                cursor: pointer;
            }

            /* Arrow buttons */
            .arrow {
                position: relative;
                flex: none;
                width: 20px;
                margin-left: 2px;
                background: ${p.panel};
                border: 2px solid;
                border-color: ${p.bevelLight} ${p.bevelDark} ${p.bevelDark} ${p.bevelLight};
                cursor: pointer;
            }

            .arrow:hover { background: #929292; }

            .arrow.pressed {
                border-color: ${p.bevelDark} ${p.bevelLight} ${p.bevelLight} ${p.bevelDark};
            }

            .arrow::after {
                content: "";
                position: absolute;
                left: 50%; top: 50%;
                width: 0; height: 0;
                border-left: 4px solid transparent;
                border-right: 4px solid transparent;
                transform: translate(-50%, -50%);
            }

            .arrow.up::after   { border-bottom: 6px solid ${p.panelText}; }
            .arrow.down::after { border-top: 6px solid ${p.panelText}; }
            .arrow.pressed::after { transform: translate(calc(-50% + 1px), calc(-50% + 1px)); }

            /* Boolean: a toggle button with an LED */
            .toggle {
                flex: none;
                display: flex;
                align-items: center;
                gap: 7px;
                width: 76px;
                padding: 0 8px;
                cursor: pointer;
            }

            .toggle:hover { background: #929292; }

            .toggle.on {
                background: ${p.bevelDark};
                color: ${p.panelTextHi};
                border-color: ${p.bevelDark} ${p.bevelLight} ${p.bevelLight} ${p.bevelDark};
            }

            .led {
                flex: none;
                width: 9px;
                height: 9px;
                background: ${p.valueBg};
                border: 1px solid;
                border-color: ${p.bevelDark} ${p.bevelLight} ${p.bevelLight} ${p.bevelDark};
            }

            .toggle.on .led { background: ${p.fxValue}; box-shadow: 0 0 4px ${p.fxValue}; }

            /* Pop-up list */
            .menu {
                position: absolute;
                z-index: 10;
                padding: 2px;
                max-height: 60%;
                overflow-y: auto;
            }

            .menu-item {
                display: flex;
                align-items: center;
                gap: 6px;
                height: 20px;
                padding: 0 8px 0 4px;
                white-space: nowrap;
                cursor: pointer;
            }

            .menu-item:hover {
                background: ${p.centreBar};
                outline: 1px solid ${p.valueBg};
                outline-offset: -1px;
                color: ${p.panelTextHi};
            }

            .tick {
                width: 9px;
                height: 9px;
                margin: 0 3px;
            }

            .menu-item.ticked .tick {
                background: ${p.fxValue};
                outline: 2px solid ${p.valueBg};
            }

            .menu-item.ticked:hover .tick { background: ${p.accent}; }

            /* Bottom info display */
            .footer {
                flex: none;
                height: 30px;
                display: flex;
                align-items: center;
                padding: 0 4px;
            }

            .display {
                flex: 1;
                height: 20px;
                display: flex;
                align-items: center;
                justify-content: space-between;
                padding: 0 8px;
                min-width: 0;
            }

            #display-name {
                color: ${p.valueText};
                white-space: nowrap;
                overflow: hidden;
                text-overflow: ellipsis;
            }

            #display-value {
                flex: none;
                margin-left: 12px;
                color: ${p.fxValue};
            }

            #display-value.idle { color: ${p.bevelLight}; }

            .empty {
                padding: 16px;
                text-align: center;
            }

            ::-webkit-scrollbar { width: 14px; }
            ::-webkit-scrollbar-track {
                background: ${p.valueBg};
                border: 1px solid;
                border-color: ${p.bevelDark} ${p.bevelLight} ${p.bevelLight} ${p.bevelDark};
            }
            ::-webkit-scrollbar-thumb {
                background: ${p.panel};
                border: 2px solid;
                border-color: ${p.bevelLight} ${p.bevelDark} ${p.bevelDark} ${p.bevelLight};
            }
            </style>

            <div class="main">
              <div class="header raised" id="header">
                <span class="logo" title="Cmajor"></span>
                <img class="sc-logo sunken" src="cmaj_api/assets/softcomputing-logo.png" alt="Soft Computing" title="Soft Computing" draggable="false">
                <div class="title-box sunken"><span id="title"></span><span id="tag"></span></div>
              </div>
              <div id="params"></div>
              <div class="footer raised">
                <div class="display sunken"><span id="display-name"></span><span id="display-value"></span></div>
              </div>
            </div>`;
    }
}

if (! window.customElements.get ("lt-generic-patch-view"))
    window.customElements.define ("lt-generic-patch-view", SoftComputingTrackerGenericView);

//==============================================================================
/** Cmajor's patch-view loader calls this to create the view. */
export default function createPatchView (patchConnection)
{
    return new SoftComputingTrackerGenericView (patchConnection);
}
