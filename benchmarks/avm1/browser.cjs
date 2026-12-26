// Load the generated movie in a fresh profile. Only intercept HTTP traffic.
// No implementation of any AVM1 method is supplied by the embedding page.
const {chromium} = require("playwright-core");
const {resolve,sep,extname} = require("node:path");
const {readFile,writeFile} = require("node:fs/promises");
const assert = require("node:assert/strict");
const dir = resolve(process.argv[2]);
const origin = "http://localhost";
const png = Buffer.from("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAIAAACQd1PeAAAADElEQVR4nGNgYGAAAAAEAAH2FzhVAAAAAElFTkSuQmCC","base64");

async function inspect(page) {
    const errors = [], sent = [], checks = [];
    let requests = 0;
    page.setDefaultTimeout(4500);
    page.on("pageerror",error=>errors.push(String(error)));
    page.on("console",event=>{ if(event.type()==="error") errors.push(event.text()); });
    const types = {".js":"text/javascript",".wasm":"application/wasm",".html":"text/html",".json":"application/json"};
    await page.route("**/*",async route=>{
        const req=route.request(), url = new URL(req.url());
        if (url.protocol === "blob:") return route.continue();
        const file=resolve(dir,"."+url.pathname);
        if (url.origin !== origin || !file.startsWith(dir+sep)) return route.abort();
        if (url.pathname==="/submit") {
            sent.push([req.method(),new URLSearchParams(req.postData() || url.search).get("marker")]);
            return route.fulfill({contentType:"text/plain",body:"received=yes"});
        }
        if (url.pathname==="/private.png" || url.pathname==="/tile.png") {
            requests++;
            const policy=url.pathname==="/tile.png"?"public, immutable, max-age=600":"private, no-store";
            return route.fulfill({contentType:"image/png",body:png,headers:{"cache-control":policy}});
        }
        if (!types[extname(file)]) return route.abort();
        return route.fulfill({contentType:types[extname(file)],body:await readFile(file)});
    });
    const ready = async()=>{
        await page.goto(origin+"/Browser.html");
        await page.waitForFunction(()=>typeof document.getElementById("stage")?.flashStudioCallbacks?.bytes==="function");
        assert.ok(await page.evaluate(()=>!window.flashStudioAvm1Services));
    };
    const call=(key,...args)=>page.evaluate(([k,a])=>document.getElementById("stage").flashStudioCallbacks[k](...a),[key,args]);
    const wait = (key,n)=>page.waitForFunction(([k,n])=>document.getElementById("stage").flashStudioCallbacks[k]()===n,[key,n]);
    const load = async (path,n)=>{ await call("loadTile",path); await wait("tiles",n); };
    await ready();
    assert.equal(await call("domain","Bücher.EXAMPLE"),"xn--bcher-kva.example");
    assert.equal(await call("domain","bad.invalid/user"),undefined);
    checks.push("domain");
    await page.evaluate(()=>{
        const key = "flashstudio:shared-remote:";
        localStorage.setItem(key+JSON.stringify([location.origin,"rtmp://example.invalid","secret",false,true,"/"]),"sol:AQID");
        localStorage.setItem(key+JSON.stringify([location.origin,"rtmp://example.invalid","other",false,true,"/elsewhere"]),"sol:AQID");
    });
    const report = await call("storage");
    assert.deepEqual(await page.evaluate(async url=>(await fetch(url)).json(),report),{available:true,count:1,bytes:3});
    checks.push("scopedStorage");
    for (const verb of ["gEt","PoSt"]) {
        const response = page.waitForResponse(r=>new URL(r.url()).pathname==="/submit");
        await call("variables",verb);
        await response;
    }
    assert.deepEqual(sent,[["GET","sent"],["POST","sent"]]);
    checks.push("requestMethods");
    await call("attach"); await call("offset"); await call("enable",true);
    await page.mouse.move(111,118); await page.mouse.move(122,105);
    const point = (await call("pointer")).split(",").map(Number);
    const location = await call("coords");
    assert.deepEqual(location.split(",").map(Number),[point[0]+12,point[1]-3]);
    await call("enable",false);
    await page.mouse.move(190,123);
    assert.equal(await call("coords"),location);
    checks.push("pointerOffset","pointerStop");
    const canvas=page.locator("#art foreignObject canvas");
    const before = await canvas.count();
    await call("mesh");
    await canvas.nth(before).waitFor({state:"attached"});
    const pixel = await canvas.nth(before).evaluate(c=>Array.from(c.getContext("2d").getImageData(3,3,1,1).data));
    assert.deepEqual(pixel,[69,137,237,255]);
    checks.push("texturePixel");
    assert.equal(await call("usage"),0);
    await load("/private.png",1);
    assert.equal(await call("usage"),0);
    await load("/tile.png",2);
    assert.equal(await call("usage"),png.length);
    await load("/tile.png",3);
    assert.equal(requests,2);
    checks.push("privateBypass","cacheHit");
    await ready();
    assert.equal(await call("usage"),png.length);
    await load("/tile.png",1);
    assert.equal(requests,2);
    await page.evaluate(async()=>{ await caches.open("unrelated"); });
    await call("purge");
    assert.equal(await call("usage"),0);
    await load("/tile.png",2);
    assert.equal(requests,3);
    assert.ok(await page.evaluate(()=>caches.has("unrelated")));
    checks.push("cacheReload","scopedPurge");

    async function select(key,name,mimeType,buffer) {
        const picker = page.waitForEvent("filechooser");
        await call(key);
        await (await picker).setFiles({name,mimeType,buffer});
    }
    await select("choose","example.swf","application/x-shockwave-flash",await readFile(resolve(dir,"../Browser.swf")));
    await wait("chosen","example.swf");
    await select("choose","fake.swf","application/x-shockwave-flash",png);
    await wait("chosen",null);
    checks.push("pickerName","pickerReject");
    await select("browse","image.png","image/png",png);
    await wait("selected","image.png");
    await call("convertToPPT");
    await wait("selected","image.pptx");
    await call("load");
    await page.waitForFunction(()=>document.getElementById("stage").flashStudioCallbacks.bytes()?.length>0);
    const deck = await page.evaluate(()=>Array.from(document.getElementById("stage").flashStudioCallbacks.bytes().bytes()));
    await writeFile(resolve(dir,"result.pptx"), Buffer.from(deck));
    await writeFile(resolve(dir,"result.png"),png);
    await call("deleteConvertedPPT");
    assert.equal(await call("selected"),"image.png");
    assert.equal(await call("bytes"),null);
    checks.push("imageDeck","restoreOriginal");
    assert.deepEqual(errors,[]);
    await writeFile(resolve(dir,"checks.json"),JSON.stringify(checks));
}
(async()=>{
    const browser = await chromium.launch({channel:"msedge",headless:true});
    const page = await browser.newPage({viewport:{width:960,height:540},serviceWorkers:"block"});
    page.on("pageerror",err=>console.error(err.message));
    page.on("console",msg=>{ if(msg.type()==="error") console.error(msg.text()); });
    try { await inspect(page); }
    finally { await browser.close(); }
})().catch(err=>{console.error(err);process.exitCode=1;});
