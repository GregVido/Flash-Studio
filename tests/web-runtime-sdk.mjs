// Run via benchmarks/avm2/verify_runtime_sdk.py with the local SDK.
import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {join, resolve} from "node:path";
import {pathToFileURL} from "node:url";
import {runInNewContext} from "node:vm";

const folder = resolve(process.argv[2]), backend = process.argv[3];
const shared = join(folder, "__flashstudio");
const load = name => import(pathToFileURL(join(shared, name)));
const {ConvertedClasses} = await load("as3.js");
const {moviePermissions} = await load("services.js");
let definitions, wasm;
if (backend === "js") {
    ({definitions} = await load("movies/00001/classes.js"));
} else {
    globalThis.fetch = async url => new Response(readFileSync(url), {headers:{"Content-Type":"application/wasm"}});
    const {loadWasmMovie} = await load("wasm.js");
    const execute = source => {
        let scripts;
        runInNewContext(new TextDecoder().decode(source), {
            document:{currentScript:{dispatchEvent:event => { scripts = event.detail; }}},
            CustomEvent:class {constructor(type, init) { this.detail = init.detail; }},
        });
        return scripts;
    };
    ({definitions, wasm} = await loadWasmMovie(pathToFileURL(join(folder,"library.wasm")), {execute}));
}

const policy = moviePermissions(new URL("https://library.invalid/movie.swf"));
const classes = new ConvertedClasses(definitions, {
    wasm,
    nativeSymbol(name) { assert.equal(name,"Security"); return policy.declarations; },
});
for (const name of ["flash.utils.IDataInput","flash.utils.IDataOutput","flash.utils.IExternalizable",
    "flash.net.IDynamicPropertyOutput","flash.net.IDynamicPropertyWriter"]) {
    const initializer = definitions[name].initialize;
    const run = initializer.call;
    assert.equal(typeof run, "function");
    let calls = 0;
    initializer.call = (...args) => { ++calls; return run(...args); };
    assert.equal(classes.definition(name), classes.definition(name));
    assert.equal(calls, 1, name);
}
const wrapper = Object.keys(definitions).find(key => definitions[key].methods.allowDomainInRSL);
const sprite = classes.create(wrapper);
assert.equal(policy.allows("https://example.invalid"), false);
sprite.allowDomainInRSL("example.invalid", "other.invalid");
assert.equal(policy.allows("https://example.invalid"), true);
assert.equal(policy.allows("https://other.invalid"), true);
assert.equal(policy.allows("https://unrelated.invalid"), false);
assert.equal(policy.allows("http://example.invalid"), false);
sprite.allowInsecureDomainInRSL("example.invalid");
assert.equal(policy.allows("http://example.invalid"), true);
assert.equal(policy.allows("http://other.invalid"), false);
console.log(backend, "SDK library: 5 initializers called once, 2 RSL declarations verified");
