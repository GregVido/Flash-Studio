// node tests/web-menu.cjs <JS export directory> <WASM export directory>
// Requires playwright-core and an installed Edge browser. The fixture is examples/web/MenuActions.as.
const assert = require("node:assert/strict");
const { chromium } = require("playwright-core");
const { createServer } = require("node:http");
const { readFile } = require("node:fs/promises");
const { extname, resolve, sep } = require("node:path");

async function test(browser, directory, backend) {
    const root = resolve(directory);
    const mime = {".html":"text/html", ".wasm":"application/wasm", ".js":"text/javascript", ".json":"application/json"};
    const server = createServer(async (req, res) => {
        try {
            if (req.url === "/favicon.ico") {res.writeHead(204);res.end();return;}
            const file = resolve(root, "." + new URL(req.url,"http://localhost").pathname);
            assert(file.startsWith(root + sep));
            const data = await readFile(file);
            res.writeHead(200, {"Content-Type":mime[extname(file)] || "application/octet-stream"});
            res.end(data);
        } catch { res.writeHead(404); res.end(); }
    });
    await new Promise(ok => server.listen(0,"127.0.0.1",ok));
    const page = await browser.newPage({locale:"en-US", viewport:{width:960,height:540}});
    const errors = [];
    page.on("pageerror", e => errors.push(e.message));
    page.on("console", e => { if (e.type()==="error") errors.push(e.text()); });
    page.setDefaultTimeout(4000);
    const click = (x,y) => page.mouse.click(x,y,{button:"right"});
    const command = name => page.getByRole("menuitem", {name,exact:true});
    const menu = page.getByRole("menu");
    try {
        await page.goto("http://127.0.0.1:"+server.address().port+"/MenuActions.html");
        await page.getByText("Right-click the green card",{exact:true}).first().waitFor();
        await click(90,160);
        await command("Increment 1").waitFor();
        if (process.env.MENU_SNAPSHOT) await page.screenshot({path:resolve(process.env.MENU_SNAPSHOT,backend+"-actions.png")});
        assert(await command("Disabled action").isDisabled());
        assert.equal(await command("Hidden action").count(),0);
        assert.equal(await command("Zoom In").count(),0);
        await command("Increment 1").click();
        await page.getByText("Count 1 / opened 1",{exact:true}).first().waitFor();
        await click(90,160);
        await command("Increment 2").waitFor();
        await page.keyboard.press("Home");
        await page.keyboard.press("Enter");
        await page.getByText("Count 2 / opened 2",{exact:true}).first().waitFor();
        await click(90,160);
        await command("Reset count").click();
        await page.getByText("Reset",{exact:true}).first().waitFor();
        await click(100,300);
        await page.getByText("Cancelled",{exact:true}).first().waitFor();
        assert.equal(await menu.count(),0);
        await click(958,538);
        const zoom = command("Zoom In");
        await zoom.waitFor();
        const bounds=await menu.first().boundingBox();
        assert(bounds.x>=0 && bounds.y>=0 && bounds.x+bounds.width<=960 && bounds.y+bounds.height<=540);
        await command("Quality").hover();
        const low=page.getByRole("menuitemradio",{name:"Low"});
        await low.waitFor();
        if (process.env.MENU_SNAPSHOT) await page.screenshot({path:resolve(process.env.MENU_SNAPSHOT,backend+"-quality.png")});
        await low.click();
        assert.equal(await page.locator("svg[data-flash-quality]").first().getAttribute("data-flash-quality"),"low");
        const box = () => page.locator("svg[data-flash-quality]").first().getAttribute("viewBox");
        const original=await box();
        await click(510,280);
        await zoom.click();
        assert.notEqual(await box(), original);
        await click(510,280);
        await command("Show All").click();
        assert.deepEqual((await box()).split(/[ ,]+/).map(Number),original.split(/[ ,]+/).map(Number));
        await click(510,280);
        await page.keyboard.press("Escape");
        assert.equal(await menu.count(),0);
        assert.deepEqual(errors,[]);
        console.log(backend,"AS3 menu click, target, owner, keyboard, reset, quality and zoom OK");
    } catch (e) {
        console.error(errors,(await page.locator("body").innerText()).slice(0,400));
        throw e;
    } finally { await page.close(); server.close(); }
}

(async()=>{
    assert.equal(process.argv.length,4);
    const browser=await chromium.launch({channel:"msedge",headless:true});
    try {
        await test(browser,process.argv[2],"JS");
        await test(browser,process.argv[3],"WASM");
    } finally { await browser.close(); }
})().catch(error=>{console.error(error);process.exitCode=1;});
