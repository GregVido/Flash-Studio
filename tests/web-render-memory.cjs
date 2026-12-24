// node tests/web-render-memory.cjs <JS export> <WASM export> [previous JS export] [previous WASM export]
// Run the generated display pipeline with an isolated, deterministic animated filter.
const assert = require("node:assert/strict");
const { chromium } = require("playwright-core");
const { readFile } = require("node:fs/promises");
const { join } = require("node:path");
const { createHash } = require("node:crypto");

async function check(browser, folder, backend) {
    const page = await browser.newPage({viewport:{width:160, height:128}});
    const errors = [];
    page.on("pageerror", e => errors.push(String(e)));
    try {
        await page.route("**/*", async route => {
            const url = new URL(route.request().url());
            if (url.origin !== "http://localhost") return route.abort();
            if (url.pathname === "/") return route.fulfill({ contentType:"text/html", body:
                '<!doctype html><html data-backend="' + backend + '"><body style="margin:0">' +
                '<svg id="stage" data-bundle="./" width="160" height="128" viewBox="0 0 3200 2560">' +
                '<defs id="symbols"></defs><g id="art"></g></svg></body></html>' });
            if (!/^\/[\w.-]+\.(js|wasm)$/.test(url.pathname)) return route.abort();
            let body = await readFile(join(folder, "__flashstudio", url.pathname.slice(1)));
            if (url.pathname === "/stage.js") {
                // Expose the renderer in this test page only, without starting a movie.
                const source = body.toString().replaceAll("\r\n","\n");
                const end = source.lastIndexOf("\ntry {\n    const configuration = Promise.all([");
                assert(end > 0);
                body = source.slice(0, end) + [
                    "imageKernels = await wasmImages;",
                    "export {BitmapData, Point, Rectangle, nativeObject, scriptBitmap, displayNodes, pendingBitmapDraws};"
                ].join("\n");
            }
            return route.fulfill({ contentType:url.pathname.endsWith(".js") ? "text/javascript" : "application/wasm", body });
        });
        await page.goto("http://localhost/");
        const profile = await page.evaluate(async () => {
            const {BitmapData, Point, Rectangle, nativeObject, scriptBitmap, displayNodes, pendingBitmapDraws} = await import("/stage.js");
            const pixels = new BitmapData(128,96,true,0);
            pixels.fillRect(new Rectangle(20,18,80,54), 0xff4076ab);
            const view = scriptBitmap(pixels);
            const node = displayNodes.get(view);
            document.querySelector("#art").append(node);
            view.x = view.y = 16;
            const ctx = node.querySelector("canvas").getContext("2d");
            const draw = ctx.drawImage.bind(ctx);
            let copies = 0;
            ctx.drawImage = (...args) => { ++copies; return draw(...args); };
            const flush = () => {
                for (const f of pendingBitmapDraws) f();
                pendingBitmapDraws.clear();
            };
            const sample = () => Array.from(ctx.getImageData(48,48,1,1).data);
            const dest = new BitmapData(128,96,true,0);
            const samples = [];
            for (let i=0; i<300; ++i) {
                const effect = nativeObject("GlowFilter", (i * 37891) & 0xffffff, 1, 8, 8, 2);
                view.filters = [effect];
                dest.applyFilter(pixels, pixels.rect, new Point(), effect);
                flush();
                if (i%10 === 0 || i === 299) {
                    const bytes = dest.context.getImageData(0,0,128,96).data;
                    samples.push(Array.from(new Uint8Array(await crypto.subtle.digest("SHA-256", bytes))));
                }
            }
            const definitions = document.querySelectorAll("#symbols filter").length;
            const initialCopies = copies;
            const colors = [sample()];
            pixels.setPixel32(48,48,0xff930e54);
            flush();
            colors.push(sample());
            // Replace the source object at the exact same revision and size.
            const next = new BitmapData(128,96,true,0xffbce274);
            next.fillRect(new Rectangle(0,0,1,1),0xffbce274);
            next.setPixel32(48,48,0xffbce274);
            if (next.revision !== pixels.revision) throw Error("Mismatching test revisions");
            view.bitmapData = next;
            flush();
            colors.push(sample());
            view.bitmapData = pixels;
            flush();
            colors.push(sample());
            const copiesAfterSwap = copies;
            const displacement = new BitmapData(128,96,true,0xffff8080);
            const glow = view.filters;
            view.filters = [nativeObject("DisplacementMapFilter", displacement, new Point(), 1, 2, 8, 0)];
            flush();
            colors.push(sample());
            view.filters = glow;
            flush();
            colors.push(sample());
            view.bitmapData = new BitmapData(57,208,true,0xff332255);
            flush();
            colors.push(sample());
            view.bitmapData = pixels;
            flush();
            colors.push(sample());

            // Exercise partial final bands and overlap in both directions.
            const buffer = new BitmapData(513,391,true,0);
            const mask = new BitmapData(513,391,true,0);
            const origin = new Point();
            buffer.fillRect(new Rectangle(497,386,5,4), 0xff2367ab);
            mask.setPixel32(501,389,0xffffffff);
            const context = buffer.context;
            const read = context.getImageData.bind(context);
            let maxRead = 0;
            context.getImageData = (x,y,w,h) => {
                maxRead = Math.max(maxRead, w*h*4);
                return read(x,y,w,h);
            };
            const bounds = buffer.getColorBoundsRect(0xffffffff,0xff2367ab);
            const hits = [
                buffer.hitTest(origin,1,mask,origin),
                buffer.hitTest(origin,1,mask,new Point(1,1)),
                buffer.hitTest(origin,1,buffer,origin),
                buffer.hitTest(origin,1,new Rectangle(0,0,500,390))
            ];
            const histogram = buffer.histogram();
            const sum = [histogram[0][0x23], histogram[3][0], histogram[3][255]];
            const checks = [];
            const color = async () => {
                const bytes = read(0,0,513,391).data;
                checks.push(Array.from(new Uint8Array(await crypto.subtle.digest("SHA-256",bytes))));
            };
            for (let y=0; y<391; ++y)
                buffer.fillRect(new Rectangle(y%11,y,448,1), (0xff537ab3 + y*3571) >>> 0);
            await color();
            for (const [x,y] of [[4,17],[-2,-1],[-3,0],[0,-133],[27,59]]) {
                buffer.scroll(x,y);
                await color();
            }
            return {definitions, initialCopies, copies:copiesAfterSwap, samples, colors, maxRead, checks, hits, sum,
                bounds:[bounds.x,bounds.y,bounds.width,bounds.height]};
        });
        const frame = createHash("sha256").update(await page.screenshot()).digest("hex");
        assert.deepEqual(errors, []);
        const {definitions, initialCopies, copies, samples, colors} = profile;
        const {maxRead, checks, hits, sum, bounds} = profile;
        console.log(backend, {definitions, initialCopies, copies, maxRead, frame});
        assert.deepEqual(hits, [true,false,true,true]);
        assert.deepEqual(bounds,[497,386,5,4]);
        assert.deepEqual(sum,[20,513*391-20,20]);
        const red = [147,14,84,255], blue = [64,118,171,255];
        assert.deepEqual(colors, [blue, red, [188,226,116,255], red, blue, red, [51,34,85,255], red]);
        assert.notEqual(samples[0].join(),samples.at(-1).join());
        return {definitions, initialCopies, copies, maxRead, visual:{samples, checks, frame}};
    } finally { await page.close(); }
}

(async () => {
    const paths = process.argv.slice(2);
    assert([2,4].includes(paths.length));
    const browser = await chromium.launch({channel:"msedge", headless:true});
    try {
        let expected;
        for (const [i,path] of paths.entries()) {
            const result = await check(browser,path,i%2 ? "wasm" : "js");
            if (i<2) {
                assert(result.definitions <= 33);
                assert(result.maxRead <= 256 * 1024);
                assert.equal(result.initialCopies, 1);
                assert.equal(result.copies, 4);
            }
            expected ??= result.visual;
            assert.deepEqual(result.visual, expected);
        }
    } finally { await browser.close(); }
})().catch(error => { console.error(error); process.exitCode = 1; });
