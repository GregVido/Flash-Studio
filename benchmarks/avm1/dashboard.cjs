// node benchmarks/avm1/dashboard.cjs <JS export directory> <WASM export directory> <screenshots>
const {chromium} = require("playwright-core");
const {resolve, sep, extname} = require("node:path");
const {readFile,mkdir} = require("node:fs/promises");
const assert = require("node:assert/strict");

async function inspect(browser, engine, root, out) {
    const page = await browser.newPage({viewport:{width:960,height:540}});
    const errors = [];
    await page.addInitScript(() => {
        window.commandLog = [];
        document.addEventListener("flashstudio:fscommand", event => window.commandLog.push(event.detail),true);
    });
    page.on("pageerror", e => errors.push(e.message));
    page.on("console", event => { if (event.type()==="error") errors.push(event.text()); });
    const types = {".js":"text/javascript",".wasm":"application/wasm",".html":"text/html",".json":"application/json"};
    await page.route("**/*", async route => {
        const url = new URL(route.request().url()), file = resolve(root,"."+url.pathname);
        if (url.origin !== "http://localhost" || !file.startsWith(root+sep) || !types[extname(file)]) return route.abort();
        await route.fulfill({contentType:types[extname(file)],body:await readFile(file)});
    });
    try {
        await page.goto("http://localhost/AvmLab.html");
        await page.waitForTimeout(600);
        const snapshot = async name => {
            const text = await page.locator("#art").textContent();
            console.log(name, text.slice(0,200));
            await page.screenshot({path:resolve(out,engine+"-"+name+".png")});
            return text;
        };
        const start = await snapshot('tests');
        assert.match(start,/Functional tests/);
        const reference = require("./reference.json");
        const count = Object.keys(reference.tests).length;
        assert.ok(start.includes("Actions in movie"+count+" / "+count+Object.keys(reference.members).length));
        const result = await page.evaluate(() => {
            const api = document.getElementById("stage").flashStudioCallbacks;
            return [api.scaled(5),api.CallFunction('<invoke name="scaled"><arguments><number>6</number></arguments></invoke>')];
        });
        assert.deepEqual(result,[35,"<number>42</number>"]);
        assert.match(start,/Actions in movie(\d+) \/ \1/);
        const commands = await page.evaluate(() => window.commandLog);
        assert.deepEqual(commands, ["direct","stack","invoked"].map(value =>
            ({command:"avm1Probe",args:[value]})));
        await page.mouse.click(197,495);
        await page.waitForTimeout(100);
        assert.match(await snapshot('catalogue'),/API catalogue/);
        await page.keyboard.press("ArrowRight");
        await page.waitForTimeout(100);
        assert.match(await snapshot('page2'),/Page\s+2\s+\//);
        await page.keyboard.press("3");
        await page.waitForTimeout(100);
        assert.match(await snapshot('actions'),/0x00\s+End/);
        await page.keyboard.press("4");
        await page.waitForTimeout(100);
        assert.match(await snapshot('differences'),/Differences/);
        assert.deepEqual(errors,[]);
    } finally { if (errors.length) console.log(errors.slice(0,4)); await page.close(); }
}

(async()=>{
    const [js,wasm,out]=process.argv.slice(2).map(p=>resolve(p));
    await mkdir(out,{recursive:true});
    const browser = await chromium.launch({channel:"msedge",headless:true});
    try { await inspect(browser,"js",js,out); await inspect(browser,"wasm",wasm,out); }
    finally { await browser.close(); }
})().catch(error=>{console.error(error);process.exitCode=1;});
