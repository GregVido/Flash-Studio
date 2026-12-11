"""Loopback HTTP, TCP and XMLSocket fixtures for Flash Studio AVM2 Lab."""

import argparse
from contextlib import ExitStack
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import runpy
from pathlib import Path
import socketserver
import struct
from threading import Thread
from urllib.parse import urlsplit
import zlib


HOST = "127.0.0.1"
HTTP, TCP, XML = 8765, 8766, 8767
POLICY_REQUEST = b"<policy-file-request/>\0"
HTTP_POLICY = b'<cross-domain-policy><allow-access-from domain="127.0.0.1"/><allow-access-from domain="localhost"/></cross-domain-policy>'
TCP_PROBE = b"FLABsample"
XML_PROBE = b"<flashlab id='48127'/>\0"
POST_PROBE = b"flashstudio-avm2:48127"


def image():
    def chunk(name, data):
        return struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))

    pixels = (b"\0" + bytes((83, 232, 206)) * 8) * 8
    header = struct.pack(">IIBBBBB", 8, 8, 8, 2, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(pixels)) + chunk(b"IEND", b"")


class FixtureHTTP(BaseHTTPRequestHandler):
    movie: Path

    def reply(self, status, content_type, data=b""):
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Access-Control-Allow-Origin", "*")
        self.send_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS")
        self.send_header("Access-Control-Allow-Headers", "Content-Type")
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        if data:
            self.wfile.write(data)

    def do_GET(self):
        path = urlsplit(self.path).path
        if path in ("/", "/FlashStudio-Lab.swf"):
            self.reply(200, "application/x-shockwave-flash", self.movie.read_bytes())
        elif path == "/probe.json":
            payload = json.dumps({"lab": "avm2", "checksum": 48127, "text": "Écho"}, ensure_ascii=False).encode()
            self.reply(200, "application/json; charset=utf-8", payload)
        elif path == "/probe.bin":
            self.reply(200, "application/octet-stream", TCP_PROBE)
        elif path == "/probe.png":
            self.reply(200, "image/png", image())
        elif path == "/crossdomain.xml":
            self.reply(200, "text/xml", HTTP_POLICY)
        else:
            self.reply(404, "text/plain", b"Unknown lab fixture")

    def do_POST(self):
        length = self.headers.get("Content-Length", "")
        if urlsplit(self.path).path == "/echo" and length == str(len(POST_PROBE)):
            data = self.rfile.read(len(POST_PROBE))
            if data == POST_PROBE:
                self.reply(200, "text/plain; charset=utf-8", data)
                return
        self.reply(400, "text/plain", b"Unexpected lab payload")

    def do_OPTIONS(self):
        self.reply(204, "text/plain")


class FixtureSocket(socketserver.BaseRequestHandler):
    def handle(self):
        port = self.server.server_address[1]
        probe = TCP_PROBE if port == TCP else XML_PROBE
        self.request.settimeout(2)
        data = bytearray()
        try:
            while len(data) < max(len(POLICY_REQUEST), len(probe)):
                received = self.request.recv(max(len(POLICY_REQUEST), len(probe)) - len(data))
                if not received:
                    return
                data += received
                if data == POLICY_REQUEST:
                    policy = (f'<cross-domain-policy><allow-access-from domain="*" to-ports="{port}"/>'
                              '</cross-domain-policy>\0')
                    self.request.sendall(policy.encode())
                    return
                if data == probe:
                    self.request.sendall(probe)
                    return
                if not POLICY_REQUEST.startswith(data) and not probe.startswith(data):
                    return
        except (ConnectionError, TimeoutError):
            return


class FixtureTCP(socketserver.ThreadingTCPServer):
    allow_reuse_address = True
    daemon_threads = True


def serve(movie, export=None, port=8000):
    FixtureHTTP.movie = movie.resolve(strict=True)
    with ExitStack() as stack:
        http = stack.enter_context(ThreadingHTTPServer((HOST, HTTP), FixtureHTTP))
        tcp = stack.enter_context(FixtureTCP((HOST, TCP), FixtureSocket))
        xml = stack.enter_context(FixtureTCP((HOST, XML), FixtureSocket))
        preview = None
        if export:
            export = export.resolve(strict=True)
            catalog = json.loads((export / "__flashstudio/catalog.json").read_text("utf-8"))
            handler = runpy.run_path(str(export / "serve.py"))["SiteHandler"]
            preview = stack.enter_context(ThreadingHTTPServer((HOST, port), handler))
            print(f"http://{HOST}:{preview.server_port}/{catalog['entry'].lstrip('/')}", flush=True)
        listeners = [tcp, xml] + ([preview] if preview else [])
        for server in listeners:
            Thread(target=server.serve_forever, daemon=True).start()
        print(f"http://{HOST}:{HTTP}/FlashStudio-Lab.swf | TCP {TCP} | XMLSocket {XML}", flush=True)
        try:
            http.serve_forever()
        except KeyboardInterrupt:
            pass


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--swf", type=Path, default=Path(__file__).with_name("FlashStudio-Lab.swf"))
    parser.add_argument("--export", type=Path, help="Also serve a Flash Studio HTML5 export with its WebSocket bridge")
    parser.add_argument("--port", type=int, default=8000, help="HTTP port for --export")
    options = parser.parse_args()
    serve(options.swf, options.export, options.port)
