import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {resolve} from "node:path";
import {pathToFileURL} from "node:url";

const [exportDirectory, nativeSol] = process.argv.slice(2);
assert.ok(exportDirectory, "Usage: node tests/web-shared-object.mjs <export directory> [native .sol]");
const moduleUrl = pathToFileURL(resolve(exportDirectory, "__flashstudio/media.js"));
const {ByteArray, encodeSharedObject, decodeSharedObject} = await import(moduleUrl.href);

assert.equal(encodeSharedObject("StudioLabAmfZero", {score: 8}, 0).length, 55);
assert.equal(encodeSharedObject("StudioLabAmfNext", {score: 8}, 3).length, 47);

function verifyGraph(data) {
    const graph = data.graph;
    assert.equal(graph, data.alias);
    assert.equal(graph, graph.self);
    assert.equal(graph.accent, "été");
    assert.equal(Number(graph.date), 946684800000);
    assert.ok(graph.binary instanceof ByteArray);
    assert.deepEqual([...graph.binary.bytes()], [0x10, 0x20, 0x30, 0x40]);
}

const graph = {accent: "été", date: new Date(946684800000), binary: new ByteArray([0x10, 0x20, 0x30, 0x40])};
graph.self = graph;
const value = {graph, alias: graph, binary: graph.binary};
Object.defineProperty(value, "__proto__", {value: "donnée", enumerable: true});

for (const encoding of [0, 3]) {
    const encoded = encodeSharedObject("Storage", value, encoding);
    const restored = decodeSharedObject(encoded);
    assert.equal(restored.encoding, encoding);
    assert.equal(restored.name, "Storage");
    assert.equal(restored.data.binary, restored.data.graph.binary);
    assert.equal(Object.getPrototypeOf(restored.data), Object.prototype);
    assert.equal(restored.data.__proto__, "donnée");
    verifyGraph(restored.data);
    assert.throws(() => decodeSharedObject(encoded.subarray(0, -1)));
}

if (nativeSol) {
    const native = decodeSharedObject(readFileSync(nativeSol));
    assert.equal(native.name, "StudioLabPersistGraph");
    assert.equal(native.encoding, 3);
    verifyGraph(native.data);
}
