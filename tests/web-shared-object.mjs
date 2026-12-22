import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {resolve} from "node:path";
import {pathToFileURL} from "node:url";

const [exportDirectory, nativeSol] = process.argv.slice(2);
assert.ok(exportDirectory, "Usage: node tests/web-shared-object.mjs <export directory> [native .sol]");
const moduleUrl = pathToFileURL(resolve(exportDirectory, "__flashstudio/media.js"));
const {ByteArray, encodeSharedObject, decodeSharedObject, registerClassAlias} = await import(moduleUrl.href);
const {ConvertedClasses} = await import(new URL("as3.js", moduleUrl));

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

// A converted class exposes its declared state through a proxy, not Object.keys().
// Compare the anonymous SharedObject record with the typed, aliased round trip.
const classes = new ConvertedClasses({
    Base: {
        base: "Object", sealed: true, interfaces: [], staticSlots: {}, statics: {}, methods: {},
        slots: {inherited: {type:"int"}, internal: {type:"int"}}, nonpublic: ["internal"],
    },
    Preferences: {
        base: "Base", sealed: true, interfaces: [], staticSlots: {}, statics: {},
        slots: {amount: {type:"Number", hidden:true}, revision: {type:"int", constant:true},
            temporary: {type:"int"}, quality: {type:"int"}, link: {type:"Object"}},
        metadata: {temporary: [["Transient", []]]},
        methods: {
            "get:volume": {call: clip => clip.view.amount},
            "set:volume": {call: (clip, value) => { clip.view.amount = value; }},
            "get:readOnly": {call: () => assert.fail("AMF must not evaluate read-only properties")},
        },
    },
});
const preferences = classes.create("Preferences");
preferences.inherited = 5;
preferences.quality = 2;
preferences.volume = 0.35;
preferences.link = preferences;
assert.deepEqual(Object.keys(preferences), []);
for (const alias of [false, true]) {
    if (alias) registerClassAlias("test.Preferences", classes.definition("Preferences"));
    for (const encoding of [0, 3]) {
        const bytes = encodeSharedObject("Settings", {nested: {preferences}, again: preferences}, encoding);
        const {nested, again} = decodeSharedObject(bytes).data;
        assert.equal(nested.preferences, again);
        assert.equal(again.link, again);
        assert.equal(again.quality, 2);
        assert.equal(again.volume, 0.35);
        assert.equal(again.inherited, 5);
        assert.equal(again instanceof classes.definition("Preferences"), alias);
        if (alias) {
            assert.deepEqual(Object.keys(again), []);
            again.volume = 0;
            assert.equal(again.volume, 0);
        } else assert.deepEqual(Object.keys(again).sort(), ["inherited", "link", "quality", "volume"]);
    }
}

if (nativeSol) {
    const native = decodeSharedObject(readFileSync(nativeSol));
    assert.equal(native.name, "StudioLabPersistGraph");
    assert.equal(native.encoding, 3);
    verifyGraph(native.data);
}
