import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {join, resolve} from "node:path";
import {pathToFileURL} from "node:url";
import {runInNewContext} from "node:vm";

const root = resolve(process.argv[2]);
const shared = join(root, "__flashstudio");
const load = name => import(pathToFileURL(join(shared, name)));
globalThis.fetch = async url => new Response(readFileSync(url), {
    headers: {"Content-Type": "application/wasm"},
});
const {imageKernels, loadWasmMovie} = await load("wasm.js");
// Observe the real exported memory, without exposing test hooks in the runtime.
const instantiate = WebAssembly.instantiateStreaming;
let scratch, kernels;
try {
    WebAssembly.instantiateStreaming = async (...args) => {
        const result = await instantiate(...args);
        scratch = result.instance.exports.memory;
        return result;
    };
    kernels = await imageKernels();
} finally {
    WebAssembly.instantiateStreaming = instantiate;
}
assert(scratch instanceof WebAssembly.Memory);
assert(kernels);
const catalog = JSON.parse(readFileSync(join(shared, "catalog.json"), "utf8"));
const moduleUrl = pathToFileURL(join(root, decodeURIComponent(catalog.entry).replace(/\.html$/i, ".wasm")));
const execute = source => {
    let scripts;
    runInNewContext(new TextDecoder().decode(source), {
        document: {currentScript: {dispatchEvent: event => { scripts = event.detail; }}},
        CustomEvent: class { constructor(type, {detail}) { this.detail = detail; } },
        console,
        Math,
        Number,
        WebAssembly,
        performance,
    });
    return scripts;
};
const {scene, definitions, actions, wasm: program} = await loadWasmMovie(moduleUrl, {execute});
assert(WebAssembly.validate(readFileSync(moduleUrl)));
assert.equal(scene.byteSize > 8, true);

const stage = readFileSync(join(shared, "stage.js"), "utf8");
{
    const body = stage.slice(stage.indexOf("function gradientRamp("), stage.indexOf("let gradientTile;"));
    const sample = new Function(body + "return sampleGradientTile;")();
    // Sample on both sides of the gradient origin, including the wrap boundary.
    const row = (spread, radial = false, interpolation = "rgb") => {
        const data = new Uint32Array(14);
        sample(data, 14, 14, 1, {a:1, b:0, c:0, d:1, e:-4.25, f:-0.25}, {
            radial, axis:{x1:0, x2:4, fx:0, r:4}, spread, interpolation,
            stops:[[0, "#000000", 1], [1, "#ffffff", 1]]
        });
        return Array.from(new Uint8Array(data.buffer).filter((_, i) => i % 4 === 0));
    };
    assert.deepEqual(row("repeat").slice(0, 8), [0,64,128,192,0,64,128,192]);
    assert.deepEqual(row("reflect").slice(0, 9), [255,192,128,64,0,64,128,192,255]);
    assert.deepEqual(row("reflect", true), row("reflect"));
    assert.equal(row("pad", false, "linearRGB")[6], 187);
}
{
    const body = stage.slice(stage.indexOf("function displayStroke("), stage.indexOf("function asset("));
    const {displayStroke, rectangularStroke} = new Function(body + "return {displayStroke, rectangularStroke};")();
    const path = {style:{}, setAttribute(key, value) { this[key] = value; }};
    displayStroke(path, 1 / 20, rectangularStroke("M-1 0L10 0L10 10L-1 10L-1 0Z"));
    assert.equal(path.style.strokeWidth, "1");
    assert.equal(path.style.vectorEffect, "non-scaling-stroke");
    assert.equal(path["shape-rendering"], "crispEdges");
    assert.equal(rectangularStroke("M0 0L10 1L10 10L0 10L0 0Z"), false);
    const thick = {style:{}};
    displayStroke(thick, 2, true);
    assert.deepEqual(thick.style, {});
}
{
    const body = stage.slice(stage.indexOf("function appendColorTransfer("), stage.indexOf("const gradientFilterTables"));
    const element = (type, attrs) => ({type, attrs, children:[], append(...nodes) { this.children.push(...nodes); }});
    const effects = new Function("element", body + "return appendFilterEffects;")(element);
    const filter = element("filter");
    const tint = [256, 200, 80, 256, 0, 0, 0, 42];
    assert.equal(effects(filter, tint, [[2, 4, 4, 0, 0, "#ffeedd", 1, 32, 1]]), "covered");
    const [shadow, transfer, mask] = filter.children;
    assert.equal(shadow.type, "feDropShadow");
    assert.equal(shadow.attrs.in, "SourceGraphic");
    assert.equal(transfer.attrs.in, shadow.attrs.result);
    assert.equal(mask.attrs.in, shadow.attrs.result);
}
{
    // Replay a tab switch without waiting for the browser to throttle its timers.
    const body = stage.slice(stage.indexOf("const heldKeys = "), stage.indexOf("function animate(time)"));
    const display = new EventTarget(), host = new EventTarget(), doc = {hidden:false};
    let time = 0, id = 0;
    const paints = new Map(), timers = new Map();
    const queue = events => fn => { events.set(++id, fn); return id; };
    const fire = (events, delta) => {
        assert.equal(events.size, 1);
        const [key, fn] = events.entries().next().value;
        events.delete(key);
        time += delta;
        fn(time);
    };
    class Key extends Event {
        constructor(type, data) { super(type); this.keyCode = data.keyCode; this.code = data.code; }
    }
    const makeClock = new Function("stage", "window", "document", "KeyboardEvent", "performance", "Worker",
        "requestAnimationFrame", "cancelAnimationFrame", "setTimeout", "clearTimeout", `
        ${stage.slice(stage.indexOf("const scratchLayers ="), stage.indexOf("function solidTint("))}
        const unused = {width:64,height:64};
        releaseScratchLayer("tint", unused);
        const data = {fps:25}, stageView = {frameRate:25};
        const root = {node:{isConnected:true}, tick(){ ticks++; }};
        const frameListeners = [], frameDispatch = [], legacy = {tick(){}}, legacyFrameActions = new Set(), scriptedNodes = [];
        let previous = 0, accumulated = 0, ticks = 0, running = true, systemPaused = false;
        function animate(now) {
            scheduleFrame();
            if (!systemPaused) advanceTimeline(now, document.hidden);
            previous = now;
        }
        ${body}
        scheduleFrame();
        return {unused, switchFrameDriver, pause(value) { systemPaused = value; }, get ticks() { return ticks; }};
    `);
    const start = Worker => makeClock(display, host, doc, Key, {now:() => time}, Worker,
        queue(paints), key => paints.delete(key), queue(timers), key => timers.delete(key));
    const clock = start(undefined);
    const released = [];
    display.addEventListener("keyup", event => released.push(event.keyCode));
    display.dispatchEvent(new Key("keydown", {code:"ArrowRight", keyCode:39}));
    host.dispatchEvent(new Event("blur"));
    doc.hidden = true;
    clock.switchFrameDriver();
    assert.equal(clock.unused.width, 0);
    assert.deepEqual(released, [39]);
    assert.equal(paints.size, 0);
    for (let i = 0; i < 180; ++i) fire(timers, 1000);
    assert.equal(clock.ticks, 4500);
    clock.pause(true);
    fire(timers, 1000);
    assert.equal(clock.ticks, 4500);
    clock.pause(false);
    time += 200;
    doc.hidden = false;
    clock.switchFrameDriver();
    assert.equal(timers.size, 0);
    assert.equal(clock.ticks, 4505);
    fire(paints, 40);
    assert.equal(clock.ticks, 4506);
    paints.clear();
    time = 0;
    let active;
    class TestWorker {
        constructor() { active = this; }
        postMessage(delay) { this.delay = delay; }
        terminate() { active = null; }
    }
    const workerClock = start(TestWorker);
    doc.hidden = true;
    workerClock.switchFrameDriver();
    const worker = active;
    for (let i = 0; i < 10; ++i) {
        time += worker.delay;
        worker.onmessage();
    }
    assert.equal(workerClock.ticks, Math.floor(time / 40));
    assert.equal(timers.size + paints.size, 0);
    doc.hidden = false;
    workerClock.switchFrameDriver();
    assert.equal(active, null);
    worker.onmessage();
    assert.equal(paints.size, 1);
    doc.hidden = true;
    workerClock.switchFrameDriver();
    active.onerror();
    assert.equal(active, null);
    assert.equal(timers.size, 1);
}
{
    const body = stage.slice(stage.indexOf("function tileBacking("), stage.indexOf("class Clip {"));
    const element = (type, attrs) => ({type, attrs, children: [], append(node) { this.children.push(node); }});
    const backing = new Function("element", "scriptColors", body + "return tileBacking;")(element, new WeakMap());
    const layer = (x, y, side) => ({
        tile: {bounds:[0, 0, 80, 80], tileEdges:[[side, side & 1 ? 4 : 0, 0, 4]]},
        node: {style:{}}, asset: {cloneNode: () => ({})}, maskKey:"", overrides:{},
        row:[1, 1, [1, 0, 0, 1, x, y], 1, "", 0, true, 1],
    });
    const top = layer(0, 0, 3), bottom = layer(20, 80, 2);
    const joined = backing([top, bottom]);
    assert.deepEqual(joined.owners, new Set([top, bottom]));
    assert.equal(joined.node.attrs["pointer-events"], "none");
    assert.deepEqual(joined.node.children[0].attrs,
        {x:20, y:60, width:60, height:40, viewBox:"0 0 60 40", overflow:"hidden"});
    assert.equal(backing([layer(0, 0, 1), layer(80, 0, 0)]).node.children[0].attrs.x, 60);
    assert.equal(backing([top, layer(0, 81, 2)]), null);
    assert.equal(backing([top, layer(1, 80, 2)]), null);
    assert.equal(backing([top, {...bottom, maskKey:"clip"}]), null);
    const wrapped = (inner, x, y) => ({
        ...layer(x, y, 0), tile:undefined, tileWrapper:true, child:{layers:new Map([[1, inner]])},
        node:{style:{}, childElementCount:1, firstElementChild:inner.node}
    });
    const nested = wrapped(wrapped(layer(-20, 10, 2), 20, 20), 20, 50);
    const seam = backing([top, nested]);
    assert.deepEqual(seam.owners, new Set([top, nested]));
    assert.deepEqual(seam.node.children[0].attrs, joined.node.children[0].attrs);
    nested.child.layers.get(1).overrides.alpha = 0.6;
    assert.equal(backing([top, nested]), null);
    assert.equal(backing([top, wrapped({...bottom, maskKey:"inner"}, 0, 0)]), null);
    assert.equal(backing([top, wrapped({...bottom, node:{style:{filter:"blur(2px)"}}}, 0, 0)]), null);
    assert.equal(backing([top, {...bottom, overrides:{visible:false}}]), null);
}
{
    // A movie clip can place a filtered symbol next to an empty graphics
    // container. Keep its shadow inside the inherited RGB transfer.
    const body = stage.slice(stage.indexOf("    const mergeChildEffect = "), stage.indexOf("    const visit = (node, outer)"));
    const active = new Set(), applied = new Map(), shadow = [[0, 0x112233]];
    const merge = new Function("active", "priorUrl", "filterPlan", "apply", "colorUrl",
        body + "return mergeChildEffect;")(active, node => node.style.filter,
        url => url === "shadow" ? {effects: shadow} : null, (node, filter) => applied.set(node, filter),
        (...args) => args);
    const group = (...children) => ({
        localName: "g", children, get childElementCount() { return this.children.length; },
        style: {}, hasAttribute(key) { return key in this; }, getAttribute(key) { return this[key]; },
    });
    const symbol = group();
    symbol.style.filter = "shadow";
    const wrapper = group(symbol), graphics = group(), parent = group(graphics, wrapper);
    const rgb = [128, 128, 128, 256, 0, 0, 0, 0];
    assert(merge(parent, rgb));
    assert.equal(applied.get(parent), "");
    assert.deepEqual(applied.get(symbol), [null, shadow, true, rgb]);
    applied.clear();
    graphics.children.push({localName: "path", style: {}});
    assert(!merge(parent, rgb));
    graphics.children.pop();
    for (const [attribute, value] of [["mask","url(#mask)"], ["clip-path","url(#clip)"], ["opacity","0.5"]]) {
        wrapper[attribute] = value;
        assert(!merge(parent, rgb));
        delete wrapper[attribute];
    }
    active.add(symbol);
    assert(!merge(parent, rgb));
    assert.equal(applied.size, 0);
}
{
    // A reentrant change can instantiate, remove and replace an animated child
    // within one call stack. Exercise the exported dispatcher and real AVM2 bindings.
    const {ConvertedClasses, convertedMethodReceiver, boundMethodOn} = await load("as3.js");
    const code = stage.slice(stage.indexOf("const eventListenersByNode"), stage.indexOf("function reconcileChildren"));
    const harness = new Function("convertedMethodReceiver", "boundMethodOn", `
        class SVGElement extends EventTarget {
            attributes = new Set();
            hasAttribute(key) { return this.attributes.has(key); }
            setAttribute(key) { this.attributes.add(key); }
            removeAttribute(key) { this.attributes.delete(key); }
            contains(other) { return other.parentNode === this; }
        }
        const displayNodes = new WeakMap(), displayViews = new WeakMap(), displayOwners = new WeakMap();
        const stage = null, pointerEvents = new Set(["click","mouseover"]), domEvent = type => type;
        const clickTargets = new WeakSet();
        const frameListeners = new Set(), frameReferences = new WeakMap();
        ${code}
        const parent = new SVGElement(), events = eventView(parent);
        function mount(view, slot = 0) {
            let node = displayNodes.get(view);
            if (!node) {
                node = new SVGElement();
                displayViews.set(node, view);
                displayNodes.set(view, node);
                eventView(node).addEventListener("enterFrame", view.tick);
            }
            node.parentNode = parent;
            resumePlacement(parent, node, slot);
        }
        function remove(view, slot = 0) {
            const node = displayNodes.get(view);
            rememberRemoval(parent, node, slot);
            node.parentNode = null;
        }
        return {mount, remove, events, clickable: () => clickTargets.has(parent),
            pointer: () => parent.hasAttribute("data-flash-pointer-listener"), active: view => frameListeners.has(frameReferences.get(displayNodes.get(view))),
            subscribed: fn => eventListenersByNode.get(parent).get(listenerKey("impact", false))?.has(fn)};
    `)(convertedMethodReceiver, boundMethodOn);
    const types = {Actor: {base: "Object", slots: {}, staticSlots: {}, statics: {}, methods: {
        tick: {call() {}}, impact: {call() {}}, other: {call() {}},
    }}};
    const classes = new ConvertedClasses(types);
    const spawn = () => classes.create("Actor");
    const {mount, remove, events, active, subscribed} = harness;
    const first = spawn(), second = spawn(), other = spawn();
    const noop = () => {};
    events.addEventListener("click", noop);
    events.addEventListener("click", noop, true);
    events.addEventListener("mouseover", noop);
    events.removeEventListener("click", noop);
    assert(harness.clickable() && harness.pointer(), "capture still observes clicks");
    events.removeEventListener("click", noop, true);
    assert(!harness.clickable() && harness.pointer(), "other pointer listeners remain");
    events.removeEventListener("mouseover", noop);
    assert(!harness.pointer());
    mount(first);
    events.addEventListener("impact", first.impact);
    events.addEventListener("impact", first.other);
    remove(first);
    mount(other, 1);
    events.addEventListener("impact", other.impact);
    assert(active(first) && subscribed(first.impact));
    mount(second);
    events.addEventListener("impact", second.impact);
    assert(!active(first) && !subscribed(first.impact));
    assert(active(second) && subscribed(second.impact) && subscribed(first.other) && subscribed(other.impact));
    mount(first, 2);
    assert(active(first) && subscribed(first.impact));
    remove(second);
    const third = spawn();
    mount(third);
    events.addEventListener("impact", third.impact);
    assert(!active(second));
    events.removeEventListener("impact", second.impact);
    mount(second, 3);
    assert(active(second) && !subscribed(second.impact));
    await Promise.resolve();
    remove(third);
    const fourth = spawn();
    mount(fourth);
    events.addEventListener("impact", fourth.impact);
    assert(active(third) && subscribed(third.impact), "normal off-stage listeners must survive");
}
{
    const {as3Errors} = await load("builtins.js");
    const code = stage.slice(stage.indexOf("const timelineLayouts"), stage.indexOf("const emptyMovieTimeline"));
    const createView = new Function("as3Errors", code + "\nreturn movieTimelineView;")(as3Errors);
    const timeline = {
        data: {frames: Array(8), scenes: [[0, "A"], [4, "B"]], frameLabels: [[1, "3"], [6, "pose"]]},
        frame: 1,
        jump(frame, play) { this.frame = frame; this.playing = play; },
    };
    const view = createView(timeline);
    // Decimal strings take precedence over a label of the same name in Flash Player 32.
    view.gotoAndStop("button_3".split("_").pop());
    assert.equal(timeline.frame, 3);
    assert.equal(view.isPlaying, false);
    view.gotoAndPlay(" +03 ", "B");
    assert.equal(timeline.frame, 7);
    assert.equal(view.isPlaying, true);
    view.gotoAndStop("pose");
    assert.equal(timeline.frame, 6);
    assert.throws(() => view.gotoAndStop(1, "missing"), {name: "ArgumentError", errorID: 2108});
    for (const label of ["missing", "3.0", "2x", "0x02", "", "2e0"])
        assert.throws(() => view.gotoAndPlay(label), {name: "ArgumentError", errorID: 2109});
    assert.equal(timeline.frame, 6);
}
const filters = stage.slice(stage.indexOf("const displacementBuffers"), stage.indexOf("function rasterFilterPadding"));
const reference = new Function("imageKernels", filters + "\nreturn {displacePixels, tintPixels};");
let filtersRun = 0;
const js = reference(null), wasm = reference({
    displace: (...args) => {const used = kernels.displace(...args); filtersRun += Number(used); return used;},
    tint: (...args) => {const used = kernels.tint(...args); filtersRun += Number(used); return used;},
});
const pixels = (width, height) => ({
    width, height, sample: Uint8ClampedArray.from({length: width * height * 4}, (_, i) => (i * 13 + (i >>> 4)) & 255),
});
const source = pixels(256, 224), map = pixels(192, 180);
const createImageData = (width, height) => ({width, height, data: new Uint8ClampedArray(width * height * 4)});
const rect = {x: 4, y: 8, width: 220, height: 190};
for (const mode of ["wrap", "clamp", "ignore", "color"]) {
    const effect = {mapBitmap: map, mapPoint: {x: -3, y: 7}, componentX: 2, componentY: 8,
        scaleX: -244.5, scaleY: 182, color: 0x123456, alpha: 0.3, mode};
    assert.deepEqual(wasm.displacePixels({createImageData}, source, rect, effect),
        js.displacePixels({createImageData}, source, rect, effect));
}
assert.equal(kernels.displace(source.sample, map.sample, new Uint8ClampedArray(4), 256, 224, 192, 180,
    0, 0, 1, 1, 0, 0, 1, 2, 1, 1, "wrap", [0, 0, 0, 0]), false);

const tint = [128, 497.125, -64, 291, -5, 1.5, 28, -10.5];
for (const crisp of [false, true]) {
    const tintWith = runtime => {
        const image = {data: source.sample.slice()};
        runtime.tintPixels({getImageData: () => image, putImageData() {}}, 256, 224, tint, false, crisp);
        return image.data;
    };
    assert.deepEqual(tintWith(wasm), tintWith(js));
}
assert.equal(filtersRun, 6);

const coverage = pixels(65, 67).sample;
const expectedCoverage = coverage.slice();
const fill = [0, 0, 0, 256, 255, 96, 0, 0];
js.tintPixels({getImageData: () => ({data: expectedCoverage}), putImageData() {}}, 65, 67, fill, false, true);
assert(kernels.tint(coverage, fill, true));
assert.deepEqual(coverage, expectedCoverage);

const perlin = stage.slice(stage.indexOf("    perlinNoise("), stage.indexOf("    colorTransform(rect"));
const lattice = stage.slice(stage.indexOf("let perlinSeed"), stage.indexOf("class BitmapData {"));
const noise = new Function("imageKernels", lattice + "\nreturn ({" + perlin + "}).perlinNoise");
let nativeNoiseRuns = 0;
const sampleNoise = (method, transparent, args, width = 173, height = 118) => {
    const output = new Uint8ClampedArray(width * height * 4);
    let nextRow = 0, updates = 0;
    method.call({width, height, transparent, update() { ++updates; },
        context: {createImageData, putImageData(image, x, y, sx, sy, w, rows) {
            assert(image.data.byteLength <= 256 * 1024);
            assert.deepEqual([x, y, sx, sy, w], [0, nextRow, 0, 0, width]);
            output.set(image.data.subarray(0, width * rows * 4), y * width * 4);
            nextRow += rows;
        }}}, ...args);
    assert.deepEqual([nextRow, updates], [height, 1]);
    return output;
};
const fastNoise = noise({perlin: (...args) => {
    const used = kernels.perlin(...args);
    nativeNoiseRuns += Number(used);
    return used;
}});
const referenceNoise = noise(null);
for (const [transparent, stitch, fractal, channels, grayscale] of [
    [true, false, false, 15, false], [true, true, true, 8, true],
    [false, true, false, 5, false], [false, false, true, 0, true], [false, true, true, 7, true],
]) {
    const args = [23.9, -17.5, 5, -81237891, stitch, fractal, channels, grayscale, [{x:-3.5, y:11.2}]];
    assert.deepEqual(sampleNoise(fastNoise, transparent, args), sampleNoise(referenceNoise, transparent, args));
}
assert.equal(nativeNoiseRuns, 5);
// Cover single-pixel cells, odd run lengths, stitched boundaries and empty octaves.
for (const [x, y, passes] of [[0, 0, 0], [1, 0.125, 3], [3.7, 17.9, 8], [72, 0, 2]]) {
    for (const channels of [1, 2, 4, 6, 7, 8, 11, 15]) {
        const args = [x, y, passes, channels * 957, channels % 2, passes % 2, channels, false, [{x: 8, y: -4}]];
        assert.deepEqual(sampleNoise(fastNoise, true, args), sampleNoise(referenceNoise, true, args));
    }
}
assert.equal(nativeNoiseRuns, 37);
// Reuse the same kernel memory with every possible SIMD tail and channel mask.
for (const width of [127, 128, 129, 130]) {
    for (let mask = 0; mask <= 15; ++mask) {
        const args = [7.75, 4.5, 3, 701, mask % 2, mask & 2, mask, (width + mask) % 2, [{x:-2, y:7}]];
        const sample = method => sampleNoise(method, true, args, width, 75);
        assert.deepEqual(sample(fastNoise), sample(referenceNoise));
    }
}
assert.equal(nativeNoiseRuns, 101);

// Flash Player samples at x=30, y=0..9. Unstitched noise is independent of
// bitmap size. Exercise the same coordinates on both sides of the SIMD threshold.
for (const [args, expected] of [
    [[22, 14, 1, 100, false, true, 7, true, [{x:0, y:-1048576.25}]],
        [106, 112, 118, 123, 128, 132, 137, 141, 145, 147]],
    [[3, 15, 2, 507, false, true, 7, true, [{x:-32771.7, y:300}]],
        [115, 115, 110, 103, 96, 90, 87, 88, 92, 96]],
    [[30, 30, 1, 330, false, true, 8, false, [{x:-21, y:-970033797}]],
        [148, 149, 150, 149, 149, 148, 146, 145, 143, 141]],
    [[30, 30, 1, 410, false, false, 7, true, [{x:-21, y:-970033797}]],
        [17, 13, 10, 6, 3, 1, 4, 7, 10, 13]],
]) {
    const alpha = args[6] === 8;
    for (const width of [60, 160]) {
        const pixels = sampleNoise(fastNoise, alpha, args, width, 60);
        assert.deepEqual(pixels, sampleNoise(referenceNoise, alpha, args, width, 60));
        assert.deepEqual(expected.map((_, y) => pixels[4 * (y * width + 30) + (alpha ? 3 : 0)]), expected);
    }
}
assert.equal(nativeNoiseRuns, 105);

// Exceed a scratch band with an odd width, multiple complete bands and a
// short tail. Compare all bytes including transparent pixels at the seams.
{
    const src = pixels(533, 419), offsets = pixels(453, 281);
    const crop = {x: 17, y: 9, width: 513, height: 407};
    for (const [mode, y] of [["wrap", -51], ["clamp", 60], ["color", 245], ["ignore", -330]]) {
        const effect = {mapBitmap: offsets, mapPoint: {x: 25, y}, componentX: 1, componentY: 4,
            scaleX: -172.25, scaleY: 547, mode, color: 0x126599, alpha: 0.6};
        assert.deepEqual(wasm.displacePixels({createImageData}, src, crop, effect),
            js.displacePixels({createImageData}, src, crop, effect));
    }
    for (const color of [fill, tint]) {
        const render = runtime => {
            const image = {data: src.sample.slice()};
            runtime.tintPixels({getImageData: () => image, putImageData() {}}, src.width, src.height, color, false, true);
            return image.data;
        };
        assert.deepEqual(render(wasm), render(js));
    }
    assert.equal(filtersRun, 12);
    for (const passes of [0, 1, 5]) {
        const args = [38, 17.25, passes, 271, true, true, 15, false, [{x: 12.5, y: -3.25}]];
        const sample = method => sampleNoise(method, true, args, 513, 407);
        assert.deepEqual(sample(fastNoise), sample(referenceNoise));
    }
    assert.equal(nativeNoiseRuns, 108);
    // Keeping a full map and a full output next to this source took 35 pages.
    // Once grown, the WebAssembly memory cannot shrink between frames.
    const pages = Math.ceil(src.sample.byteLength / 65536) + 4;
    assert(scratch.buffer.byteLength <= pages * 65536);
    const capacity = scratch.buffer.byteLength;
    const large = pixels(1031, 773).sample;
    const expected = large.slice();
    assert(kernels.tint(large, tint, false));
    js.tintPixels({getImageData: () => ({data: expected}), putImageData() {}}, 1031, 773, tint, false, false);
    assert.deepEqual(large, expected);
    assert.equal(scratch.buffer.byteLength, capacity);
}


{
    const {ConvertedClasses, instrumentation, typedVector, boundMethodOn} = await load("as3.js");
    const methods = {
        echo: {call: (clip, value) => [clip.view, value]},
        recurse: {call: (clip, depth) => depth ? clip.view.recurse(depth - 1) : 0}
    };
    const types = {Counter: {base:"Object", slots:{}, staticSlots:{}, statics:{}, methods}};
    const classes = new ConvertedClasses(types);
    const a = classes.create("Counter"), b = classes.create("Counter");
    const echo = a.echo, obj = {n: 9};
    assert.equal(echo, a.echo);
    assert.equal(boundMethodOn(echo, b), undefined, "a lookup must not bind an unused method");
    assert.notEqual(echo, b.echo);
    assert.equal(boundMethodOn(echo, b), b.echo);
    assert.deepEqual(b.echo.call(a, obj), [b, obj]);
    const peer = new ConvertedClasses(types).create("Counter");
    assert.deepEqual(peer.echo(obj), [peer, obj]);
    assert.equal(boundMethodOn(echo, peer), undefined, "keep independent application domains isolated");
    assert.deepEqual(echo.call(b, obj), [a, obj]);
    const trace = [];
    try {
        instrumentation.trace = (owner, {name}, args) => trace.push([owner, name, args]);
        assert.deepEqual(echo(0), [a, 0]);
        assert.deepEqual(trace, [["Counter", "echo", [0]]]);
    } finally { instrumentation.trace = null; }
    assert.throws(() => a.recurse(128), RangeError);
    assert.equal(a.recurse(2), 0);
    methods.echo.call = (_, value) => value;
    assert.equal(echo(obj), obj);
    const vector = typedVector("int", 2, true);
    assert.equal(vector[1], 0);
    assert.throws(() => vector[2], RangeError);
    assert.throws(() => vector.push(3), RangeError);
    assert.equal(vector.push, vector.push);
}

// Check wrapped edges, a partial last band, clipped maps and negative scales.
// The source must not be copied in full for a bounded vertical displacement.
{
    const src = pixels(353, 1097), map = pixels(317, 1063);
    const crop = {x: 7, y: 1, width: 339, height: 1095};
    for (const mode of ["wrap", "clamp", "color", "ignore"]) {
        for (const scaleY of [0, -158.25, 402.5]) {
            const effect = {mapBitmap: map, mapPoint: {x: -3, y: 8}, componentX: 2, componentY: 4,
                scaleX: -117.75, scaleY, mode, color: 0x126599, alpha: 0.6};
            const before = filtersRun;
            assert.deepEqual(wasm.displacePixels({createImageData}, src, crop, effect),
                js.displacePixels({createImageData}, src, crop, effect));
            assert.equal(filtersRun, before + 1);
            if (!scaleY) assert(scratch.buffer.byteLength < src.sample.byteLength);
        }
    }
    const original = src.sample.slice();
    const args = [src.width, src.height, map.width, map.height, 0, 0, src.width, src.height,
        2, -11, 1, 4, -.4, -.65, "wrap", [0, 0, 0, 0]];
    const expected = new Uint8ClampedArray(original.length);
    assert(kernels.displace(original, map.sample, expected, ...args));
    assert(kernels.displace(src.sample, map.sample, src.sample, ...args));
    assert.deepEqual(src.sample, expected);
}

// Two receivers of the same class share lookup machinery. Fields, private
// views, accessors and completed constructors must still stay independent.
{
    const {ConvertedClasses} = await load("as3.js");
    const types = {
        Base: {
            base: "Object", staticSlots: {}, statics: {}, slots: {x: {type:"int", hidden:true}},
            construct: {call(c, n) { c.superInit(); c.view.x = n; }},
            methods: {
                read: {call(c) { return c.self.x; }},
                "get:amount": {call(c) { return c.view.x; }},
                "set:amount": {call(c, n) { c.view.x = n; }},
            },
        },
        Sub: {
            base: "Base", staticSlots: {}, statics: {},
            slots: {x: {type:"int", hidden:true}, y: {type:"int", value:c => c.view.amount + 2}},
            construct: {call(c, n) { c.superInit(n); c.view.x = 2 * n; }},
            methods: {
                both: {call(c) { return [c.view.x, c.superView.read(), c.self.x, c.view.y]; }},
                repeat: {call(c) { c.superInit(1); }},
            },
        },
    };
    const typesInUse = new ConvertedClasses(types);
    const a = typesInUse.create("Sub", [3]), b = typesInUse.create("Sub", [7]);
    const read = b.both;
    a.amount = 5;
    assert.deepEqual(a.both(), [6, 5, 6, 2]);
    assert.deepEqual(read(), [14, 7, 14, 2]);
    assert.throws(() => b.repeat(), /Constructeur/);
    const parent = typesInUse.create("Base", [9]);
    assert.equal(parent.read(), 9);
    assert.equal(a.amount, 5);
    assert.equal(b.amount, 7);
}

// BitmapData returns independent, mutable copies in the requested byte order.
{
    const {typedVector} = await load("as3.js");
    const {ByteArray} = await load("media.js");
    const methods = stage.slice(stage.indexOf("    pixelRegion(rect)"), stage.indexOf("    writeRegion(area, read)"));
    const pixel = stage.slice(stage.indexOf("function argbPixel"), stage.indexOf("function storeArgb"));
    const Reader = new Function("ByteArray", "typedVector", pixel + "\nreturn class {" + methods + "}")(
        ByteArray, typedVector);
    const rgba = [1, 2, 3, 0, 33, 99, 254, 128, 45, 37, 89, 255];
    const reader = Object.assign(new Reader(), {width: 3, height: 1, context: {
        getImageData(x,y,w,h) {
            assert.deepEqual([x,y,w,h], [0,0,3,1]);
            return {data: new Uint8ClampedArray([0, ...rgba, 0]).subarray(1, 13)};
        }
    }});
    const area = {x:-1, y:0, width:6, height:1};
    const expected = [0x00010203, 0x802163fe, 0xff2d2559];
    const vector = reader.getVector(area);
    assert.deepEqual([...vector], expected);
    vector[0] = -1;
    assert.equal(vector[0], 0xffffffff);
    assert.equal(vector.fixed, false);
    assert.equal(reader.getVector({...area, y:3}).length, 0);
    for (const little of [true, false]) {
        const bytes = new ByteArray();
        if (little) bytes.endian = "littleEndian";
        reader.copyPixelsToByteArray(area, bytes);
        assert.equal(bytes.position, 12);
        bytes.position = 0;
        assert.deepEqual(expected.map(() => bytes.readUnsignedInt()), expected);
    }
    assert.equal(reader.getPixels(area).readUnsignedInt(), expected[0]);
}

// Truncating a large buffer must retain its prefix, clamp its cursor and
// zero the tail if it grows again, without detaching aliased storage.
{
    const {ByteArray} = await load("media.js");
    for (const borrowed of [true, false]) {
        const original = new Uint8Array(2 ** 21 + 6).fill(173);
        const bytes = new ByteArray(original.subarray(3, -3), borrowed);
        bytes.position = bytes.length;
        bytes.length = 99;
        assert.equal(bytes.position, 99);
        assert.equal(bytes[98], 173);
        bytes.length = 201;
        assert.equal(bytes[99], 0);
        bytes.position = 0;
        bytes.writeByte(21);
        assert.equal(original[3], 173);
        bytes.length = 2 ** 20;
        bytes.clear();
        assert.equal(bytes.length, 0);
        assert.equal(bytes.position, 0);
        bytes.length = 24;
        assert.deepEqual(bytes.bytes(), new Uint8Array(24));
    }
}

// Exercise the exported BitmapData class with observable canvas allocation.
const bitmap = stage.slice(stage.indexOf("class BitmapData {"), stage.indexOf("const displacementBuffers"));
let full = 0, reads = 0, surfaces = 0;
const paints = [];
const context = {
    clearRect(...bounds) { paints.push(["clear", ...bounds]); },
    fillRect(...bounds) { paints.push([this.fillStyle, ...bounds]); },
    getImageData(x, y, w, h) {
        ++reads;
        if (w === sparse.width && h === sparse.height) ++full;
        const data = new Uint8ClampedArray(w*h*4);
        for (let i=0; i<w*h; i++) data.set([(x+i%w)&255, (y+Math.floor(i/w))&255, 67, 200], i*4);
        return {data};
    }
};
const bitmapClass = new Function("littleEndianPixels", "bitmapDataViews", "document", "Rectangle", "rgba",
    "return " + bitmap)(true, new WeakMap(), {
    createElement(tag) {
        assert.equal(tag, "canvas");
        ++surfaces;
        return {getContext: () => context};
    }
}, class { constructor(x, y, width, height) { Object.assign(this, {x,y,width,height}); } }, n => n);
{
    const a = new bitmapClass(624, 245, true, 0x00123456);
    const rect = {x: 4, y: 7, width: 10, height: 15};
    a.fillRect(rect, 0xffabcdef);
    const b = a.clone();
    a.fillRect(a.rect, 0xff112233);
    assert.equal(a.getPixel32(5, 8), 0xff112233);
    assert.equal(b.getPixel32(5, 8), 0xffabcdef);
    assert.equal(b.getPixel32(14, 8), 0);
    const opaque = new bitmapClass(64, 64, false, 0x11aabbcc);
    assert.equal(opaque.getPixel32(0, 0), 0xffaabbcc);
    opaque.dispose();
    a.dispose();
    assert.equal(surfaces, 0);
    assert.equal(b.canvas.width, 624);
    assert.equal(b.context, context);
    assert.equal(surfaces, 1);
    assert.deepEqual(paints, [["clear",0,0,624,245], [0x00123456,0,0,624,245], [0xffabcdef,4,7,10,15]]);
    b.fillRect({...rect, x:1.5}, 0x7f223344);
    assert.deepEqual(paints.at(-2), ["clear",1.5,7,10,15]);
    const busy = new bitmapClass(64, 64);
    for (let i=0; i<128; ++i) busy.fillRect(rect, 0xff000000 + i);
    assert.equal(surfaces, 2, "bounded deferred paint list");
}
// A few lookups in a rasterized image must not force a full RGBA readback.
const sparse = new bitmapClass(769, 257, true, 0x80123456);
assert.equal(sparse.getPixel(768, 256), 67);
assert.equal(sparse.getPixel32(768, 256), 0xc8000043);
assert.equal(reads, 1);
assert.equal(full, 0);
for (let x=0; x<769; x+=32) assert.equal(sparse.getPixel(x, 123), ((x&255)<<16) | 0x7b43);
assert.equal(full, 1);
sparse.update();
assert.equal(sparse.getPixel(39, 3), 0x270343);
assert.equal(full, 1);

// Short, repeated hit tests on a large collision surface should retain just
// the touched tiles, even if they are interleaved by several display objects.
{
    const large = new bitmapClass(2048, 1024, true, 0x7f123456);
    const start = reads;
    for (let i=0; i<128; ++i) {
        const x = (i%16)*97;
        assert.equal(large.getPixel32(x, 512), (0xc8000043 | ((x&255)<<16)) >>> 0);
    }
    assert.equal(reads-start, 16);
    assert.equal(large.sample, null);
    large.update();
    assert.equal(large.getPixel(0,512), 67);
    assert.equal(reads-start, 17);
}

// Temporary render targets must not be shared by active nested draws, nor
// pinned indefinitely after a large effect or while the document is hidden.
{
    const pool = stage.slice(stage.indexOf("const scratchLayers ="), stage.indexOf("function solidTint("));
    const {take,release,drop} = new Function("document", pool +
        "\nreturn {take:takeScratchLayer,release:releaseScratchLayer,drop:dropScratchLayers};")({
        createElement(tag) { assert.equal(tag,"canvas"); return {width:300,height:150}; }
    });
    const first = take("tint",512,512), second = take("tint",512,512);
    assert.notEqual(first,second);
    release("tint",first);
    release("tint",second);
    const third = take("mesh",512,512);
    assert.notEqual(third,second);
    release("mesh",third);
    assert.equal(first.width,0);
    assert.equal(take("tint",512,512),second);
    const large = take("effect",2048,1024);
    release("effect",large);
    assert.equal(large.width,0);
    drop();
    assert.equal(third.width,0);
    assert.equal(second.width,512);
}

// Device discovery may create a browser service process. Never probe at module
// evaluation, share in-flight discovery, and tolerate denied or absent devices.
{
    const code = stage.slice(stage.indexOf("const mediaNames ="), stage.indexOf("const registeredFonts ="));
    const loadDevices = new Function("navigator", code + "\nreturn {prepareMediaDevices, mediaNames, mediaDeviceIds};");
    let requests = 0;
    const devices = loadDevices({mediaDevices: {async enumerateDevices() {
        ++requests;
        return [{kind:"videoinput", label:"", deviceId:"v1"}, {kind:"audioinput", label:"Mic", deviceId:"a1"}];
    }}});
    assert.equal(requests, 0);
    await Promise.all([devices.prepareMediaDevices(), devices.prepareMediaDevices()]);
    await devices.prepareMediaDevices();
    assert.equal(requests, 1);
    assert.deepEqual(devices.mediaNames.get("videoinput"), ["Camera 1"]);
    assert.deepEqual(devices.mediaNames.get("audioinput"), ["Mic"]);
    assert.deepEqual(devices.mediaDeviceIds.get("videoinput"), ["v1"]);
    for (const navigator of [{}, {mediaDevices:{enumerateDevices() { throw new Error("Permission denied"); }}}]) {
        const denied = loadDevices(navigator);
        await denied.prepareMediaDevices();
        assert.equal(denied.mediaNames.size, 0);
    }
}

// Compare in-place channel transfers with an immutable source snapshot, even
// when the destination overwrites rows still needed by the next working band.
{
    const methods = new Function(lattice + "\nreturn " + bitmap)().prototype;
    const width = 391, height = 573, size = width * height * 4;
    const input = Uint8ClampedArray.from({length:size}, (_, i) => (i * 13 + (i >>> 9)) & 255);
    for (const [sx,sy,dx,dy] of [[0,0,3,7],[3,7,0,0],[0,2,3,2],[0,0,0,0]]) {
        const image = input.slice(), expected = input.slice();
        const rect = {x:sx, y:sy, width:width-3, height:height-7};
        for (let y=0; y<rect.height; ++y)
            for (let x=0; x<rect.width; ++x)
                expected[((dy+y)*width+dx+x)*4+2] = input[((sy+y)*width+sx+x)*4];
        let updates = 0, reads = 0, writes = 0;
        const pixels = {width, height, update() { ++updates; }, context: {
            getImageData(x,y,w,h) {
                ++reads;
                assert(w*h*4 <= 256*1024);
                const block = createImageData(w,h);
                for (let i=0; i<h; ++i) {
                    const start = ((y+i)*width+x)*4;
                    block.data.set(image.subarray(start, start+w*4), i*w*4);
                }
                return block;
            },
            putImageData(block,x,y) {
                ++writes;
                const stride = block.width*4;
                for (let i=0; i<block.height; ++i)
                    image.set(block.data.subarray(i*stride,(i+1)*stride), ((y+i)*width+x)*4);
            }
        }};
        methods.copyChannel.call(pixels,pixels,rect,{x:dx,y:dy},1,4);
        assert.equal(updates, 1);
        assert(writes > 1);
        assert.equal(reads, writes * (sx === dx && sy === dy ? 1 : 2));
        assert.deepEqual(image,expected);
    }
}

if (process.argv[3] === "lab") {
    const {ConvertedClasses} = await load("as3.js");
    const interpreted = new ConvertedClasses(definitions).definition("studio.lab.Lab");
    let calls = 0;
    const tracked = Object.fromEntries(Object.entries(program).map(([name, fn]) => [name, new Proxy(fn, {
        apply(target, receiver, args) {
            ++calls;
            return Reflect.apply(target, receiver, args);
        },
    })]));
    const accelerated = new ConvertedClasses(definitions, {wasm: tracked}).definition("studio.lab.Lab");
    const values = [[2, 5], [5, 2], [-0, 0], [NaN, 2], [Infinity, Infinity], [-Infinity, 4]];
    for (const [a, b] of values)
        assert(Object.is(accelerated.chooseNumber(a, b), interpreted.chooseNumber(a, b)));
    assert.equal(calls, values.length);
    const {flvPlayback} = await load("flv.js");
    const originalMediaSource = globalThis.MediaSource;
    globalThis.MediaSource = class extends Blob {
        readyState = "closed";
        addEventListener() {}
    };
    const points = [];
    const player = flvPlayback({}, {
        fail: error => { throw error; },
        metadata() {},
        readMetadata() {},
        seekPoint: (...point) => points.push(point),
    });
    try {
        const fixture = readFileSync(new URL("../benchmarks/avm2/probe.flv", import.meta.url));
        for (let offset = 0; offset < fixture.length; offset += 313)
            player.append(fixture.subarray(offset, offset + 313));
        assert.deepEqual(points, [[0.167, 486], [0.417, 2776], [0.917, 7248],
            [1.417, 11611], [1.917, 16179]]);
    } finally {
        player.close();
        globalThis.MediaSource = originalMediaSource;
    }
} else if (process.argv[3]) {
    const {ConvertedClasses, scriptDictionary} = await load("as3.js");
    const legacy = new ConvertedClasses(definitions).definition("demo.WebHelper");
    const counter = new ConvertedClasses(definitions).create("demo.WebHelper", [2]);
    assert.equal(counter.repeat(0), 2);
    assert.equal(counter.repeat(4), 12);
    assert.equal(counter.repeat(2), 15);
    const object = {marker: 17};
    assert.deepEqual(legacy.asObject(null), {});
    assert.deepEqual(legacy.asObject(undefined), {});
    assert.notEqual(legacy.asObject(null), legacy.asObject(null));
    assert.equal(legacy.asObject(object), object);
    assert.equal(legacy.asObject(0), 0);
    assert.deepEqual(legacy.createObject(), {});
    assert.notEqual(legacy.createObject(), legacy.createObject());
    const cursor = {text: "abc", position: 0};
    assert.equal(legacy.advance(cursor), "a");
    assert.equal(cursor.position, 1);
    const withDictionary = new ConvertedClasses(definitions, {
        native: (name, weak) => {
            assert.equal(name, "Dictionary");
            return scriptDictionary(weak);
        },
    }).definition("demo.WebHelper");
    assert.equal(withDictionary.dictionary(false), 26);
    assert.equal(withDictionary.dictionary(true), 26);
    assert.equal(legacy.walk(4), 8);
    let calls = 0;
    const tracked = Object.fromEntries(Object.entries(program).map(([name, fn]) => [name, new Proxy(fn, {
        apply(target, receiver, args) {
            ++calls;
            return Reflect.apply(target, receiver, args);
        },
    })]));
    const optimized = new ConvertedClasses(definitions, {wasm: tracked}).definition("demo.WebHelper");
    for (const [x, y] of [[3, 4], [-0, 0], [1e30, -0.5], [NaN, 5], [Infinity, -Infinity]]) {
        assert(Object.is(optimized.energy(x, y), legacy.energy(x, y)));
        assert(Object.is(optimized.cap(x, y), legacy.cap(x, y)));
    }
    assert.equal(calls, 10);
    let conversions = 0;
    assert.equal(optimized.energy({valueOf: () => { ++conversions; return 3; }}, 4), 6.25);
    assert.equal(conversions, 1);
    assert.equal(calls, 10);
    assert(Object.is(optimized.smaller(0, -0), -0));
    assert.equal(calls, 11);
    const min = Math.min;
    try {
        Math.min = (x, y) => x + y;
        assert.equal(optimized.smaller(2, 3), 5);
        assert.equal(calls, 11);
    } finally { Math.min = min; }
    const before = calls;
    for (const limit of [0, 1, 4095, 4096, 4097, 15000]) {
        assert.equal(optimized.integrate(limit, 3.75), legacy.integrate(limit, 3.75));
        assert.equal(optimized.shiftLoop(limit, 2147483647), legacy.shiftLoop(limit, 2147483647));
    }
    assert(calls > before && calls - before < 50, "numeric loops must run in bounded batches");
    // A speculative integer conversion may trap part way through a batch.
    // The fallback must replay from the original locals with normal JS coercion.
    for (const seed of [2147483620, NaN, -Infinity, 2 ** 48])
        assert.equal(optimized.integrate(40, seed), legacy.integrate(40, seed));
    const sqrt = Math.sqrt;
    try {
        Math.sqrt = x => x * 2;
        assert.equal(optimized.integrate(200, 1), legacy.integrate(200, 1));
    } finally { Math.sqrt = sqrt; }
} else {
    const arithmetic = program?.[0];
    assert.equal(typeof arithmetic, "function");
    let numericCalls = 0;
    const wasm = {0: (...args) => { ++numericCalls; return arithmetic(...args); }};
    const trace = [];
    const {createLegacyRuntime} = await load("avm1.js");
    const runtime = createLegacyRuntime({writeVariable() {}, owner() {}});
    const clip = {started: true, view: {}, variables: Object.create(null), bundle: {scene, wasm}, namedLayer() {}};
    clip.legacyContext = () => runtime.context(clip);
    const log = console.log;
    try { console.log = value => trace.push(value); actions[0](clip); }
    finally { console.log = log; }
    assert.deepEqual(trace, [9, 4, 1, "caught", "finally", 12, 8]);
    assert.equal(numericCalls, 1);
}
