// node tests/web-bitmap-text.cjs <JS export directory> <WASM export directory>
// Exercise the exported text renderer in Edge. No Flash movie needs to run.
const assert = require("node:assert/strict");
const { chromium } = require("playwright-core");
const { readFile } = require("node:fs/promises");
const { join } = require("node:path");

async function check(browser, folder) {
    const page = await browser.newPage();
    try {
        await page.route("**/*", async route => {
            const url = new URL(route.request().url());
            if (url.origin !== "http://localhost") return route.abort();
            if (url.pathname === "/") return route.fulfill({ contentType:"text/html", body:"<!doctype html><body>" });
            if (!/^\/[\w.-]+\.js$/.test(url.pathname)) return route.abort();
            const body = await readFile(join(folder, "__flashstudio", url.pathname.slice(1)));
            return route.fulfill({ contentType:"text/javascript", body });
        });
        await page.goto("http://localhost/");
        const samples = await page.evaluate(async () => {
            const { createTextField, TextFormat, paintTextField } = await import("/text.js");
            const field = createTextField();
            field.width = 120;
            field.height = 60;
            field.multiline = true;
            field.defaultTextFormat = new TextFormat("Arial", 16, 0x0000ff);
            field.background = true;
            field.backgroundColor = 0xffffff;
            field.border = true;
            field.borderColor = 0x00ff00;
            field.htmlText = '<font color="#ff0000">First</font><br>Second';
            const canvas = document.createElement("canvas");
            const ctx = canvas.getContext("2d", {willReadFrequently:true});
            function sample() {
                ctx.clearRect(0, 0, canvas.width, canvas.height);
                ctx.save();
                ctx.translate(4, 3);
                paintTextField(field.node, ctx);
                ctx.restore();
                const { data } = ctx.getImageData(4, 3, 120, 60);
                const red = [], blue = [];
                for (let i = 0; i < data.length; i += 4) {
                    if (data[i] - data[i + 2] > 64) red.push(i / 4);
                    if (data[i + 2] - data[i] > 64) blue.push(i / 4);
                }
                return {
                    red:red.length, blue:blue.length,
                    separateLines:red.at(-1) < blue[0],
                    corner:Array.from(data.slice(0, 4)),
                    outside:ctx.getImageData(124, 3, 1, 1).data[3]
                };
            }
            const first = sample(), second = sample();
            field.text = "Changed";
            const updated = sample();
            field.text = "";
            return { first, second, updated, empty:sample(), remaining:document.body.childElementCount };
        });
        const { first, second, updated, empty, remaining } = samples;
        assert(first.red && first.blue && first.separateLines);
        assert.deepEqual(first.corner, [0, 255, 0, 255]);
        assert.equal(first.outside, 0);
        assert.deepEqual(second, first);
        assert.equal(updated.red, 0);
        assert(updated.blue > 0);
        assert.equal(empty.blue + empty.red, 0);
        assert.equal(remaining, 0);
        return samples;
    } finally { await page.close(); }
}

(async () => {
    assert.equal(process.argv.length, 4);
    const browser = await chromium.launch({channel:"msedge", headless:true});
    try {
        assert.deepEqual(await check(browser, process.argv[2]), await check(browser, process.argv[3]));
        console.log("JS and WASM bitmap text, colors, bounds and invalidation OK");
    } finally { await browser.close(); }
})().catch(error => { console.error(error); process.exitCode = 1; });
