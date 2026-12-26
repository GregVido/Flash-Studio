// Run the version SWF again with opt-in services supplied by the embedding
// page. Check actual AVM1 arguments, receivers, mutations and return values.
const {chromium} = require("playwright-core");
const {resolve, sep, extname} = require("node:path");
const {readFile} = require("node:fs/promises");
const assert = require("node:assert/strict");
const root = resolve(process.argv[2]);
const origin = "http://localhost";

async function inspect(page) {
    const errors = [];
    page.on("pageerror", e => errors.push(e.message));
    const types = {".js":"text/javascript",".wasm":"application/wasm",".html":"text/html",".json":"application/json"};
    await page.route("**/*", async route => {
        const url = new URL(route.request().url()), file = resolve(root,"."+url.pathname);
        if (url.origin !== origin || !file.startsWith(root+sep)) return route.abort();
        if (url.pathname === "/__bench/variables")
            return route.fulfill({contentType:"application/x-www-form-urlencoded",body:"verb="+route.request().method()});
        if (url.pathname === "/__bench/pixel.png")
            return route.fulfill({contentType:"image/png",body:Buffer.from("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAIAAACQd1PeAAAADElEQVR4nGNgYGAAAAAEAAH2FzhVAAAAAElFTkSuQmCC","base64")});
        if (!types[extname(file)]) return route.abort();
        await route.fulfill({contentType:types[extname(file)],body:await readFile(file)});
    });
    await page.addInitScript(() => {
        const results = window.results = {};
        window.flashStudioCallbacks = {benchMark(value) {
            const [type,name,reading] = value.split("|");
            if (type === "read" && name.startsWith("host:")) results[name.slice(5)] = reading;
            if (type === "done") window.complete = true;
        }};
        const assets = new Uint8Array(57);
        const files = new WeakSet();
        let pointer, active;
        const services = {
            "AssetCache.getDiskUsage"() { return assets.byteLength; },
            "AssetCache.purge"() { assets.fill(0); window.purged = true; },
            "RemoteLSOUsage.getURLPageSupport"(key) { return key === "local"; },
            "Mouse.setTrailer"(clip) { pointer = clip; },
            "Mouse.setTrailerMode"(flag) { active = flag; },
            "Mouse.setTrailerPosition"(x,y) { if (active) { pointer._x=x; pointer._y=y; } },
            "System.security.escapeDomain"(domain) { return domain.split(".")[0]; },
            "flash.net.FileReference.convertToPPT"() { files.add(this); return true; },
            "flash.net.FileReference.deleteConvertedPPT"() { return files.delete(this); },
            "MovieClip.beginMeshFill"() { this.beginFill(0x123456,100); this.endFill(); return this===pointer; },
            "MovieClip.meth"(verb) { return verb ? 1 : this._x + this._y; }
        };
        // Inherited entries must never become callable host capabilities.
        window.flashStudioAvm1Services = Object.assign(Object.create({
            "System.security.chooseLocalSwfPath"() { return "forbidden"; }
        }),services);
    });
    await page.goto(origin+"/"+process.argv[3]+".html");
    await page.waitForFunction(()=>window.complete,undefined,{timeout:10000});
    assert.deepEqual(errors,[]);
    const [results,purged] = await page.evaluate(()=>[window.results,window.purged]);
    assert.equal(purged,true);
    assert.deepEqual(results,{
        "AssetCache.getDiskUsage":"57","AssetCache.purge":"undefined",
        "RemoteLSOUsage.getURLPageSupport":"true",
        "Mouse.setTrailer":"undefined","Mouse.setTrailerMode":"undefined","Mouse.setTrailerPosition":"undefined",
        "System.security.escapeDomain":"example","System.security.chooseLocalSwfPath":"undefined",
        "flash.net.FileReference.prototype.convertToPPT":"true",
        "flash.net.FileReference.prototype.deleteConvertedPPT":"true",
        "MovieClip.prototype.beginMeshFill":"true","MovieClip.prototype.meth":"46"
    });
}

(async()=>{
    const browser = await chromium.launch({channel:"msedge",headless:true});
    try { await inspect(await browser.newPage()); }
    finally { await browser.close(); }
})().catch(error=>{ console.error(error); process.exitCode = 1; });
