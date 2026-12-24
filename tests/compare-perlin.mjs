// Compare every RGBA byte from both paths in two exports of the same WASM project.
// node tests/compare-perlin.mjs <before-export> <after-export>
import {readFileSync} from "node:fs";
import {resolve} from "node:path";
import {pathToFileURL} from "node:url";
import assert from "node:assert/strict";
import {createHash} from "node:crypto";

globalThis.fetch = async url => new Response(readFileSync(url), {
    headers:{"Content-Type":"application/wasm"}
});

async function load(path) {
    const base = pathToFileURL(resolve(path, "__flashstudio") + "/");
    const {imageKernels} = await import(new URL("wasm.js",base));
    const kernels = await imageKernels();
    const src = readFileSync(new URL("stage.js",base),"utf8");
    const section = src.slice(src.indexOf("let perlinSeed"),src.indexOf("class BitmapData {"));
    const code = src.slice(src.indexOf("    perlinNoise("),src.indexOf("    colorTransform(rect"));
    const noise = new Function("imageKernels",section+"\nreturn ({"+code+"}).perlinNoise");
    let accelerated = 0;
    const methods = [noise(null),noise({perlin(...args) {
        const used = kernels.perlin(...args);
        if (used) ++accelerated;
        return used;
    }})];
    return {methods, accelerated:() => accelerated};
}

assert.equal(process.argv.length,4,"Supply two WASM project directories");
const before = await load(process.argv[2]), after = await load(process.argv[3]);
const hash = createHash("sha256");
let bytes = 0, count = 0;
const sizes = [
    [1,8192,0,50,3], [3,2800,1.3,1,1], [4,2048,3,7,0],
    [129,65,21.6,15,7], [130,69,-2,4,4], [131,66,2.1,-13,5],
    [132,69,250,0.5,16], [59,19,78,13,2], [1024,576,84,48,5]
];
for (const [width,height,baseX,baseY,passes] of sizes) {
    for (let mask = 0; mask < 16; ++mask) {
        const args = [baseX,baseY,passes,mask*60001-255543,!!(mask&4),!!(mask&2),mask,!!(mask&1),[{x:-3.3,y:7.8}]];
        const work = {width,height,transparent:true,update(){},context:{
            createImageData(w,h) { return {data:new Uint8ClampedArray(w*h*4)}; },
            putImageData(image, x, y, sx, sy, w, rows = height) {
                this.out ??= new Uint8ClampedArray(width * height * 4);
                this.out.set(image.data.subarray(0, width * rows * 4), y * width * 4);
            }
        }};
        let reference;
        for (const method of [...before.methods,...after.methods]) {
            work.context.out = null;
            method.call(work,...args);
            const pixels = Buffer.from(work.context.out);
            assert.equal(pixels.length,width*height*4);
            reference ??= pixels;
            assert(reference.equals(pixels),JSON.stringify({width,height,args}));
        }
        hash.update(reference);
        bytes += reference.length;
        ++count;
    }
}
assert(before.accelerated() > 0);
assert.equal(before.accelerated(),after.accelerated());
console.log(count,"fields,",bytes/4,"pixels per path,",after.accelerated(),"WASM calls, SHA256",hash.digest("hex"));
