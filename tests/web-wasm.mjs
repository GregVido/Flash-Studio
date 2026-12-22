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
const kernels = await imageKernels();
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
    // A reentrant change can instantiate, remove and replace an animated child
    // within one call stack. Exercise the exported dispatcher and real AVM2 bindings.
    const {ConvertedClasses, convertedMethodReceiver, boundMethodOn} = await load("as3.js");
    const code = stage.slice(stage.indexOf("const eventListenersByNode"), stage.indexOf("function reconcileChildren"));
    const harness = new Function("convertedMethodReceiver", "boundMethodOn", `
        class SVGElement extends EventTarget {
            contains(other) { return other.parentNode === this; }
        }
        const displayNodes = new WeakMap(), displayViews = new WeakMap(), displayOwners = new WeakMap();
        const stage = null, pointerEvents = new Set(), domEvent = type => type;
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
        return {mount, remove, events, active: view => frameListeners.has(frameReferences.get(displayNodes.get(view))),
            subscribed: fn => eventListenersByNode.get(parent).get(listenerKey("impact", false))?.has(fn)};
    `)(convertedMethodReceiver, boundMethodOn);
    const types = {Actor: {base: "Object", slots: {}, staticSlots: {}, statics: {}, methods: {
        tick: {call() {}}, impact: {call() {}}, other: {call() {}},
    }}};
    const classes = new ConvertedClasses(types);
    const spawn = () => classes.create("Actor");
    const {mount, remove, events, active, subscribed} = harness;
    const first = spawn(), second = spawn(), other = spawn();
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
const sampleNoise = (method, transparent, args) => {
    let output;
    method.call({width: 173, height: 118, transparent, update() {},
        context: {createImageData, putImageData: image => { output = image.data; }}}, ...args);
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

// A few lookups in a large bitmap must not force a full RGBA readback.
const bitmap = stage.slice(stage.indexOf("class BitmapData {"), stage.indexOf("    pixelRegion(rect)"));
const bitmapClass = new Function("littleEndianPixels", "return " + bitmap + "}")(true);
const sparse = Object.create(bitmapClass.prototype);
let full = 0, reads = 0;
Object.assign(sparse, {pixelWidth: 769, pixelHeight: 257, listeners: new Set(), context: {
    getImageData(x, y, w, h) {
        ++reads;
        if (w === sparse.width && h === sparse.height) ++full;
        const data = new Uint8ClampedArray(w*h*4);
        for (let i=0; i<w*h; i++) data.set([(x+i%w)&255, (y+Math.floor(i/w))&255, 67, 200], i*4);
        return {data};
    }
}});
sparse.update();
assert.equal(sparse.getPixel(768, 256), 67);
assert.equal(sparse.getPixel32(768, 256), 0xc8000043);
assert.equal(reads, 1);
assert.equal(full, 0);
for (let x=0; x<769; x+=32) assert.equal(sparse.getPixel(x, 123), ((x&255)<<16) | 0x7b43);
assert.equal(full, 1);
sparse.update();
assert.equal(sparse.getPixel(39, 3), 0x270343);
assert.equal(full, 1);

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
