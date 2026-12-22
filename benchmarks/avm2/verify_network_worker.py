"""Compile an AS3 worker round trip and check the JS and WASM exports in Chromium."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import os
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory
from threading import Event, Thread

from build import HERE, ROOT, sdk_blocks, abc_tag, tag, wrap_swf


def compile_probe(tools, work):
    args = ["java", "-jar", tools / "asc.jar", "-AS3", "-strict", "-md"]
    for i, block in enumerate(sdk_blocks(tools / "playerglobal.swc")):
        filename = f"lib{i}.abc"
        (work / filename).write_bytes(block)
        args.extend(["-import", filename])
    shutil.copyfile(HERE / "fixtures/ChannelProbe.as", work / "ChannelProbe.as")
    subprocess.run(args + ["ChannelProbe.as"], cwd=work, check=True, timeout=60)
    movie = work / "ChannelProbe.swf"
    movie.write_bytes(wrap_swf(tag(69, bytes([9, 0, 0, 0])) + abc_tag((work / "ChannelProbe.abc").read_bytes())
                               + tag(76, b"\x01\0\0\0ChannelProbe\0") + tag(1)))
    return movie


def verify(browser, output, profile):
    received = Event()

    class Handler(SimpleHTTPRequestHandler):
        def end_headers(self):
            self.send_header("Cross-Origin-Opener-Policy", "same-origin")
            self.send_header("Cross-Origin-Embedder-Policy", "require-corp")
            super().end_headers()

        def do_POST(self):
            if self.path != "/result/42":
                self.send_error(400)
                return
            received.set()
            self.send_response(204)
            self.end_headers()

        def log_message(self, *_):
            pass

    html = output / "ChannelProbe.html"
    callback = "<script>window.flashStudioCallbacks={result:n=>fetch('/result/'+n,{method:'POST'})}</script>"
    html.write_text(html.read_text(encoding="utf-8").replace("</head>", callback + "</head>"), encoding="utf-8")
    with ThreadingHTTPServer(("127.0.0.1", 0), partial(Handler, directory=str(output))) as server:
        Thread(target=server.serve_forever, daemon=True).start()
        url = f"http://127.0.0.1:{server.server_port}/{html.name}"
        try:
            with subprocess.Popen([browser, "--headless=new", "--no-first-run", "--disable-background-networking",
                                   "--user-data-dir=" + str(profile), url], stdout=subprocess.DEVNULL,
                                  stderr=subprocess.DEVNULL) as process:
                try:
                    if not received.wait(15):
                        raise RuntimeError(f"No worker response for {output.name}")
                    print(f"{output.name}: channel (21) + shared buffer (19 + 2) = 42")
                finally:
                    process.terminate()
                    process.wait(timeout=10)
        finally:
            server.shutdown()


def main():
    release = ROOT / "artifacts/bin/x64/Release"
    edge = Path(os.environ.get("ProgramFiles(x86)", "")) / "Microsoft/Edge/Application/msedge.exe"
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--browser", default=str(edge) if edge.exists() else "chromium")
    parser.add_argument("--tools", type=Path, default=release / "FlashStudio/tools/as3")
    parser.add_argument("--flash-tool", type=Path, default=release / "FlashTool/FlashTool.exe")
    args = parser.parse_args()
    with TemporaryDirectory(prefix="worker-", dir=ROOT / "artifacts", ignore_cleanup_errors=True) as temp:
        path = Path(temp)
        movie = compile_probe(args.tools.resolve(), path)
        for backend in ("js", "wasm"):
            output = path / backend
            subprocess.run([args.flash_tool, "--owner", "export-html5", movie, output, "--" + backend], check=True)
            verify(args.browser, output, path / ("profile-" + backend))


if __name__ == "__main__":
    main()
