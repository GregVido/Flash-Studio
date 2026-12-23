// Run with Node 22+, playwright-core and an exported AVM2 Lab inventory.
// node inspect.cjs inventory.json reflection.json old-js old-wasm new-js new-wasm
// The four directories contain the same SWF. Only loopback files are served.
const assert = require("node:assert/strict");
const {createHash} = require("node:crypto");
const {readFile, writeFile} = require("node:fs/promises");
const {extname, resolve, sep} = require("node:path");
const {chromium} = require("playwright-core");
const [inventory, output, ...projects] = process.argv.slice(2);
const origin = "http://127.0.0.1:8124";
const mime = {".html":"text/html", ".wasm":"application/wasm", ".js":"text/javascript",
    ".json":"application/json", ".svg":"image/svg+xml", ".png":"image/png", ".ttf":"font/ttf"};
const digest = value => createHash("sha256").update(value).digest("hex");

async function inspect(browser, project, sdk) {
    const root = resolve(project);
    const page = await browser.newPage({serviceWorkers:"block"});
    const errors = [];
    page.on("pageerror", e => errors.push(e.message));
    try {
        await page.context().routeWebSocket("**/*", socket => socket.close());
        await page.context().route("**/*", async route => {
            const url = new URL(route.request().url());
            const file = resolve(root, "." + decodeURIComponent(url.pathname));
            if (url.origin !== origin || !file.startsWith(root + sep)) return route.abort();
            try {
                let body = await readFile(file);
                // Expose these runtime internals only in this in-memory test response.
                if (url.pathname === "/__flashstudio/stage.js")
                    body = body.toString() + "\nexport {mainDomain, describeType, BitmapData};\n";
                await route.fulfill({body,contentType:mime[extname(file)] || "application/octet-stream"});
            } catch { await route.fulfill({status:404}); }
        });
        const {entry} = JSON.parse(await readFile(resolve(root,"__flashstudio/catalog.json"),"utf8"));
        await page.goto(new URL(entry, origin).href, {waitUntil:"networkidle"});
        const result = await page.evaluate(async ({types}) => {
            const {mainDomain,describeType,BitmapData} = await import("/__flashstudio/stage.js");
            function keys(description) {
                if (!description) return null;
                const found = new Set(), children = description.children();
                for (let i = 0, n = children.length(); i < n; ++i) {
                    const name = String(children[i].attribute("name"));
                    if (name.length) found.add(name);
                }
                return found;
            }
            const rounds = [], metadata = [], reports = [], unavailable = [];
            for (let round = 0; round < 8; ++round) {
                const results = [];
                const start = performance.now();
                for (const {name,members} of types) {
                    let xml;
                    try { xml = describeType(mainDomain.getDefinition(name)); }
                    catch (e) {
                        if (!members.every(m => m.status === "skip")) throw e;
                        if (round === 7) {
                            metadata.push([name, e.name, e.message]);
                            unavailable.push({type:name, members:members.length});
                        }
                    }
                    const statics = xml && keys(xml), instance = xml && keys(xml.child("factory")[0]);
                    for (const member of members) {
                        const set = member.scope === "static" ? statics : instance;
                        const status = !set ? "skip" : set.has(member.name) ? "pass" : "fail";
                        if (status !== member.status)
                            throw Error(name+"."+member.name+" expected "+member.status+" got "+status);
                        results.push(status);
                    }
                    if (round === 7 && xml) {
                        const description = xml.toXMLString();
                        metadata.push(description);
                        xml["@name"] = "modified";
                        if (describeType(mainDomain.getDefinition(name)).toXMLString() !== description)
                            throw Error("Reflected XML shared mutable state for "+name);
                    }
                }
                if (round === 7) reports.push(...results);
                else if (round >= 2) rounds.push(Math.round((performance.now()-start)*10)/10);
            }
            // Exercise the same lazy E4X reads with mutable leaf nodes and
            // adjacent nodes that the default XML settings must discard.
            const {scriptXml} = await import("/__flashstudio/text.js");
            const xml = scriptXml('<r> <!--x--><?p z?> <e n="abc"> foo </e>  <e n="def"/> <!--tail--></r>');
            const children = xml.children(), item = children[0], attr = item.attribute;
            if (children.length() !== 2 || String(item) !== "foo" || String(attr("n")) !== "abc")
                throw Error("XML filtering or attribute lookup changed");
            const snapshot = xml.copy();
            item["@n"] = "changed";
            if (item.attribute !== attr || String(attr("n")) !== "changed" ||
                String(snapshot.children()[0].attribute("n")) !== "abc")
                throw Error("XML references or copies changed");
            // Compare against a cleared canvas, including clipped, fractional
            // and reversed rectangles, with and without an alpha channel.
            for (const transparent of [true,false]) {
                const bitmap = new BitmapData(17,11,transparent,0xff653219);
                const canvas = document.createElement("canvas");
                canvas.width = bitmap.width;
                canvas.height = bitmap.height;
                const reference = canvas.getContext("2d",{alpha:transparent, willReadFrequently:true});
                reference.drawImage(bitmap.canvas,0,0);
                for (const rect of [[1,1,7,5], [0.25,2.5,13,8], [-3,4,12,10], [10,8,-7,-5]]) {
                    for (const color of [0xff234561,0x890010ff,0,0xffffffff]) {
                        const [x,y,width,height] = rect;
                        bitmap.fillRect({x,y,width,height},color);
                        reference.clearRect(...rect);
                        const alpha = transparent ? (color >>> 24)/255 : 1;
                        reference.fillStyle = "rgba("+[color>>>16&255,color>>>8&255,color&255,alpha].join(",")+")";
                        reference.fillRect(...rect);
                        const expected = reference.getImageData(0,0,17,11).data;
                        const actual = bitmap.context.getImageData(0,0,17,11).data;
                        if (!actual.every((v,i)=>v === expected[i])) throw Error("Bitmap fill mismatch");
                    }
                }
                bitmap.dispose();
            }
            return {rounds, metadata, reports, unavailable};
        },sdk);
        assert.equal(result.reports.length, sdk.memberCount);
        assert.deepEqual(errors,[]);
        return {rounds:result.rounds, unavailable:result.unavailable,
            status:digest(JSON.stringify(result.reports)), metadata:digest(JSON.stringify(result.metadata))};
    } finally { await page.close(); }
}

(async()=>{
    assert.equal(projects.length, 4, "Supply inventory.json, output.json, old-js, old-wasm, new-js, new-wasm");
    const sdk = JSON.parse(await readFile(inventory,"utf8"));
    assert.equal(sdk.types.reduce((n, type) => n + type.members.length, 0), sdk.memberCount);
    const browser = await chromium.launch({channel:"msedge",headless:true});
    const cases = [["before","js"], ["before","wasm"], ["after","js"], ["after","wasm"]];
    const data = {browser:browser.version(), types:sdk.types.length, members:sdk.memberCount,
        before:{js:[],wasm:[]}, after:{js:[],wasm:[]}};
    try {
        for (let round = 0; round < 3; ++round) {
            for (let i = 0; i < projects.length; ++i) {
                const index = (i + round) % projects.length;
                const [version,engine] = cases[index];
                const project = projects[index];
                const file = resolve(project,"__flashstudio/catalog.json");
                const {entry} = JSON.parse(await readFile(file,"utf8"));
                const page = await readFile(resolve(project,"."+entry),"utf8");
                assert.equal(page.includes('data-backend="wasm"'),engine === "wasm");
                const {rounds, ...signature} = await inspect(browser,project,sdk);
                data.signature ??= signature;
                assert.deepEqual(signature,data.signature);
                data[version][engine].push(rounds);
                console.log(version,engine,round+1,rounds.toSorted((a,b)=>a-b)[2],"ms");
            }
        }
        await writeFile(output,JSON.stringify(data,null,2)+"\n");
    } finally { await browser.close(); }
})().catch(error=>{console.error(error);process.exitCode=1;});
