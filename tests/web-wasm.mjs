import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {join, resolve} from "node:path";
import {pathToFileURL} from "node:url";

const root = resolve(process.argv[2]);
const shared = join(root, "__flashstudio");
const load = name => import(pathToFileURL(join(shared, name)));
globalThis.fetch = async url => new Response(readFileSync(url), {
    headers: {"Content-Type": "application/wasm"},
});
const {imageKernels, loadWasm} = await load("wasm.js");
const kernels = await imageKernels();
assert(kernels);

const stage = readFileSync(join(shared, "stage.js"), "utf8");
const filters = stage.slice(stage.indexOf("const displacementBuffers"), stage.indexOf("function paintTinted"));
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

if (process.argv[3]) {
    const bundle = join(shared, "movies/00001");
    const {definitions} = await import(pathToFileURL(join(bundle, "classes.js")));
    const program = await loadWasm(pathToFileURL(join(bundle, "program.wasm")));
    const {ConvertedClasses} = await load("as3.js");
    const legacy = new ConvertedClasses(definitions).definition("demo.WebHelper");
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
}
