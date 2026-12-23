// Compare exported projects under identical input and virtual time.
// node tests/compare-web-exports.cjs <before> <after> <output> <movie> [movie...]
// Each input contains js/<movie>/<movie>.html and wasm/<movie>/<movie>.html.
// The browser receives local files only. No live game sessions or external URLs.
const {chromium} = require("playwright-core");
const {createHash} = require("node:crypto");
const {extname, resolve, sep} = require("node:path");
const {readFile, mkdir, writeFile} = require("node:fs/promises");
const assert = require("node:assert/strict");

const [before, after, output, ...movies] = process.argv.slice(2);
assert(movies.length && movies.every(name => /^[\w -]+$/.test(name)), "Supply at least one movie name");
const mime = {".html":"text/html", ".wasm":"application/wasm", ".js":"text/javascript", ".json":"application/json",
    ".svg":"image/svg+xml", ".jpg":"image/jpeg", ".png":"image/png", ".mp3":"audio/mpeg", ".wav":"audio/wav",
    ".woff":"font/woff", ".ttf":"font/ttf", ".gif":"image/gif", ".webp":"image/webp"};
const origin = "http://127.0.0.1:8123";
const hash = data => createHash("sha256").update(data).digest("hex");

async function observe(browser, directory, movie, label) {
    const page = await browser.newPage({viewport:{width:960,height:540}, deviceScaleFactor:1,
        serviceWorkers:"block", timezoneId:"UTC", locale:"fr-FR"});
    const errors = [], frames = [], navigation = [];
    const root = resolve(directory);
    page.on("pageerror", e => errors.push(e.message));
    page.on("console", m => { if (m.type() === "error") errors.push(m.text()); });
    try {
        await page.context().route("**/*", async route => {
            const url = new URL(route.request().url());
            if (route.request().isNavigationRequest() && page.url() !== "about:blank") {
                navigation.push(url.href);
                return route.fulfill({status:204});
            }
            const file = resolve(root,"." + decodeURIComponent(url.pathname));
            if (url.origin !== origin || !file.startsWith(root + sep)) return route.abort();
            try {
                const body = await readFile(file);
                await route.fulfill({body,contentType:mime[extname(file)] || "application/octet-stream"});
            } catch { await route.fulfill({status:404}); }
        });
        await page.context().routeWebSocket("**/*", socket => socket.close());
        const start = Date.UTC(2025,0,1);
        await page.clock.install({time:new Date(start)});
        await page.clock.pauseAt(new Date(start + 3000));
        await page.addInitScript(() => {
            // The browser's next vsync may start at a different phase on each
            // navigation. Drive every callback from the same virtual epoch.
            const now = performance.now.bind(performance), epoch = now();
            performance.now = () => now() - epoch;
            window.requestAnimationFrame = fn => setTimeout(() => fn(performance.now()), 16);
            window.cancelAnimationFrame = id => clearTimeout(id);
            let seed = 0x17091;
            Math.random = () => ((seed = (Math.imul(seed,1664525) + 1013904223) >>> 0) / 4294967296);
        });
        await page.goto(origin + "/" + encodeURIComponent(movie) + ".html", {waitUntil:"networkidle"});
        await page.waitForFunction(() => document.getElementById("art")?.childNodes.length > 0, null,
            {timeout:8000, polling:100});
        for (const [i, ms] of [96, 352, 624, 1280].entries()) {
            if (i === 1) { await page.mouse.click(408,257); await page.keyboard.down("ArrowRight"); }
            if (i === 2) { await page.keyboard.press("Space"); await page.mouse.move(610,154); }
            if (i === 3) await page.keyboard.up("ArrowRight");
            await page.clock.runFor(ms);
            await page.evaluate(() => document.fonts.ready);
            const state = await page.evaluate(() => {
                const art = document.getElementById("art");
                return {nodes:art.querySelectorAll("*").length, text:art.textContent,
                    tree:art.innerHTML.replace(/ rotate\(0\) scale\(1 1\)"/g, '"')};
            });
            assert(state.nodes > 0);
            if (process.env.SAVE_FRAME_DOM) await writeFile(resolve(output,label+"-"+movie+"-"+i+".txt"),state.tree);
            const image = await page.screenshot({fullPage:true, path:resolve(output,label+"-"+movie+"-"+i+".png")});
            frames.push({image:hash(image), tree:hash(state.tree), text:hash(state.text), nodes:state.nodes});
        }
        return {frames,errors,navigation};
    } finally { await page.close(); }
}

(async()=>{
    await mkdir(output,{recursive:true});
    const browser = await chromium.launch({channel:"msedge",headless:true, args:[
        "--disable-gpu", "--num-raster-threads=1", "--disable-partial-raster", "--disable-skia-runtime-opts"
    ]});
    const results = {};
    let failed = false;
    try {
        for (const movie of movies) {
            for (const engine of ["js","wasm"]) {
                const key = movie+"-"+engine;
                try {
                    const old = await observe(browser,resolve(before,engine,movie),movie,"before-"+engine);
                    const current = await observe(browser,resolve(after,engine,movie),movie,"after-"+engine);
                    results[key] = {old,current};
                    assert.deepEqual(current,old);
                    assert.deepEqual(current.errors,[]);
                    console.log(key, current.frames.length, "identical frames");
                } catch (e) {
                    failed = true;
                    console.error(key,e.message.slice(0,440));
                }
                await writeFile(resolve(output,"frames.json"),JSON.stringify(results,null,2));
            }
        }
        if (failed) process.exitCode = 1;
    } finally { await browser.close(); }
})().catch(error=>{console.error(error);process.exitCode=1;});
