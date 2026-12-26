// The same AS3 callback carries results from the Pepper player and the exported page.
const fs = require("fs");
const http = require("http");
const path = require("path");
const [engine, movie, root, profile] = process.argv.slice(2);
const legacy = engine === "flash";
if (!/^[A-Za-z]+$/.test(movie)) throw Error("Bad movie name");
const server = http.createServer((request, response) => {
    const file = decodeURIComponent(new URL(request.url, "http://localhost").pathname);
    if (file === "/__bench/variables") {
        const url = new URL(request.url, "http://localhost");
        let body = "";
        request.setEncoding("utf8");
        request.on("data", chunk => { if (body.length < 4096) body+=chunk; });
        request.on("end", () => {
            const params = request.method === "GET" ? url.searchParams : new URLSearchParams(body);
            response.writeHead(200, {"Content-Type":"application/x-www-form-urlencoded","Cache-Control":"no-store"});
            response.end("verb="+request.method+"&echo="+(params.get("marker")==="sent"?"yes":"no"));
        });
        return;
    }
    if (file === "/favicon.ico") { response.writeHead(204); response.end(); return; }
    if (file === "/__bench/pixel.png") {
        // Fixed one-pixel RGB fixture. Never serve arbitrary files to the plugin.
        response.writeHead(200, {"Content-Type":"image/png"});
        response.end(Buffer.from("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAIAAACQd1PeAAAADElEQVR4nGNgYGAAAAAEAAH2FzhVAAAAAElFTkSuQmCC","base64"));
        return;
    }
    if (legacy && file === "/") {
        response.writeHead(200, {"Content-Type":"text/html"});
        response.end(`<!doctype html><body style="margin:0"><script>
            window.benchMark = message => console.log("MEASURE " + message);
            </script><object width="960" height="540" data="${movie}.swf" type="application/x-shockwave-flash">
            <param name="movie" value="${movie}.swf"><param name="wmode" value="direct">
            <param name="allowScriptAccess" value="sameDomain"></object>`);
        return;
    }
    const mime = {".swf":"application/x-shockwave-flash",".html":"text/html",".js":"text/javascript",
                  ".wasm":"application/wasm",".json":"application/json"};
    const name = path.resolve(root, "." + file);
    if (!name.startsWith(root + path.sep) || !mime[path.extname(name)] ||
        (legacy && file !== "/" + movie + ".swf") || !fs.existsSync(name)) {
        response.writeHead(404); response.end(); return;
    }
    response.writeHead(200, {"Content-Type": mime[path.extname(name)]});
    fs.createReadStream(name).pipe(response);
});

let close, finished = false;
function message(text) {
    if (!text.startsWith("MEASURE ")) return;
    const value = text.slice(8);
    process.stdout.write("BENCH " + Date.now() + " " + value + "\n");
    if (value.startsWith("done|")) finish(0);
}
function fail(error) { console.error(String(error)); finish(1); }
const timeout = setTimeout(() => fail("No result after 45 seconds"), 45000);
async function finish(status) {
    if (finished) return;
    finished = true;
    clearTimeout(timeout);
    server.close();
    if (close) await close();
    process.exit(status);
}
const url = () => "http://127.0.0.1:" + server.address().port + "/";
if (legacy) {
    const {app, BrowserWindow} = require("electron");
    app.setPath("userData", profile);
    app.commandLine.appendSwitch("ppapi-flash-path", process.env.FLASHSTUDIO_TEST_PPAPI);
    let window;
    close = () => app.quit();
    app.whenReady().then(() => server.listen(0,"127.0.0.1",async () => {
        window = new BrowserWindow({width:960,height:540,useContentSize:true,show:false,
            webPreferences:{plugins:true,contextIsolation:true,nodeIntegration:false,backgroundThrottling:false}});
        window.webContents.on("console-message", (event, level, text) => message(text));
        window.webContents.on("render-process-gone", () => fail("Renderer exited"));
        message("MEASURE host|Electron " + process.versions.electron + " / Chromium " + process.versions.chrome);
        await window.loadURL(url());
    })).catch(fail);
} else {
    const {chromium} = require("playwright-core");
    async function run() {
        const browser = await chromium.launch({channel:"msedge",headless:true});
        close = () => browser.close();
        message("MEASURE host|Edge " + browser.version());
        const page = await browser.newPage({viewport:{width:960,height:540},deviceScaleFactor:1});
        page.on("pageerror", fail);
        page.on("console", event => event.type() === "error" ? fail(event.text()) : message(event.text()));
        await page.addInitScript(() => {
            window.flashStudioCallbacks = { benchMark(value){ console.log("MEASURE " + value); } };
        });
        await page.goto(url() + movie + ".html");
    }
    server.listen(0,"127.0.0.1",() => run().catch(fail));
}
