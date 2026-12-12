"""Loopback HTTP, TCP and XMLSocket fixtures for Flash Studio AVM2 Lab."""

import argparse
from contextlib import ExitStack
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import runpy
from pathlib import Path
import re
import socketserver
import struct
import subprocess
from threading import Thread
from urllib.parse import urlsplit
import zlib
from io import BytesIO
from rtmp_fixture import FixtureServer, PORT as SESSION_PORT


HOST = "127.0.0.1"
HTTP, TCP, XML = 8765, 8766, 8767
RTMP_PORT = 19350
PUBLISH_PORT = 19351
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


def amf_echo(request):
    source = BytesIO(request)

    def integer(width):
        data = source.read(width)
        if len(data) != width:
            raise ValueError("Truncated AMF envelope")
        return int.from_bytes(data, "big")

    def string():
        return source.read(integer(2)).decode()

    def value(last=False):
        length = integer(4)
        if length == 0xffffffff:
            if last:
                return source.read()
            marker = integer(1)
            if marker == 2:
                return string().encode()
            if marker == 17 and integer(1) == 6:
                descriptor = integer(1)
                if descriptor & 128 or not descriptor & 1:
                    raise ValueError("Fixture expects a short inline AMF3 string")
                return source.read(descriptor >> 1)
            raise ValueError("Unrecognized AMF header value")
        data = source.read(length)
        if len(data) != length:
            raise ValueError("Truncated AMF value")
        return data

    def utf(text):
        data = text.encode()
        return struct.pack(">H", len(data)) + data

    version = integer(2)
    header_count = integer(2)
    if version not in (0, 3) or header_count != 1:
        raise ValueError(f"Unexpected AMF version {version} or header count {header_count}")
    header = string()
    required = integer(1)
    header_data = value()
    if header != "labTrace" or required != 1 or b"lab-packet" not in header_data or integer(2) != 1:
        raise ValueError("Missing or invalid AMF header")
    method, response = string(), string()
    body = value(last=True)
    if not body.startswith(b"\x0a") and not (version == 3 and body.startswith(b"\x11\x09")):
        raise ValueError("Wrong encoding of AMF arguments")
    if method == "lab.echo":
        target = response + "/onResult"
    else:
        target = response + "/onStatus"
        body = b"\x02" + utf("unknown method")
    return struct.pack(">HHH", version, 0, 1) + utf(target) + utf("null") + struct.pack(">I", len(body)) + body


class FixtureHTTP(BaseHTTPRequestHandler):
    movie: Path
    publication_available = False
    rtmp_session: FixtureServer

    def reply(self, status, content_type, data=b"", headers=()):
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Access-Control-Allow-Origin", "*")
        self.send_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS")
        self.send_header("Access-Control-Allow-Headers", "Content-Type")
        self.send_header("Cache-Control", "no-store")
        for name, value in headers:
            self.send_header(name, value)
        self.end_headers()
        if data:
            self.wfile.write(data)

    def video(self):
        data = Path(__file__).with_name("probe.mp4").read_bytes()
        content_type = "video/mp4"
        accepts_range = ("Accept-Ranges", "bytes")
        match = re.fullmatch(r"bytes=([0-9]{0,20})-([0-9]{0,20})", self.headers.get("Range", ""))
        if not match or not any(match.groups()):
            self.reply(200, content_type, data, headers=(accepts_range,))
            return
        start, end = match.groups()
        size = len(data)
        first = int(start) if start else max(0, size - int(end))
        last = min(size - 1, int(end)) if start and end else size - 1
        if first > last:
            self.reply(416, content_type, headers=(accepts_range, ("Content-Range", f"bytes */{size}")))
            return
        self.reply(206, content_type, data[first:last + 1],
                   headers=(accepts_range, ("Content-Range", f"bytes {first}-{last}/{size}")))

    def do_GET(self):
        path = urlsplit(self.path).path
        if path in ("/", "/FlashStudio-Lab.swf"):
            self.reply(200, "application/x-shockwave-flash", self.movie.read_bytes())
        elif path == "/probe.json":
            payload = json.dumps({"lab": "avm2", "checksum": 48127, "text": "Écho"}, ensure_ascii=False).encode()
            self.reply(200, "application/json; charset=utf-8", payload)
        elif path == "/probe.bin":
            self.reply(200, "application/octet-stream", TCP_PROBE)
        elif path == "/publish.json":
            payload = json.dumps({"ready": self.publication_available, "recording": self.rtmp_session.recorded is not None}).encode()
            self.reply(200, "application/json", payload)
        elif path == "/recording.json":
            with self.rtmp_session.lock:
                payload = json.dumps(self.rtmp_session.recordings).encode()
            self.reply(200, "application/json", payload)
        elif path == "/probe.png":
            self.reply(200, "image/png", image())
        elif path == "/probe.mp4":
            self.video()
        elif path in ("/probe.flv", "/probe-legacy.flv", "/probe-screen.flv"):
            self.reply(200, "video/x-flv", Path(__file__).with_name(path[1:]).read_bytes())
        elif path == "/crossdomain.xml":
            self.reply(200, "text/xml", HTTP_POLICY)
        else:
            self.reply(404, "text/plain", b"Unknown lab fixture")

    def do_POST(self):
        length = self.headers.get("Content-Length", "")
        if urlsplit(self.path).path == "/amf" and length.isdecimal() and int(length) <= 65536:
            try:
                body = amf_echo(self.rfile.read(int(length)))
            except (ValueError, UnicodeError) as error:
                self.log_error("AMF fixture rejected request: %s", error)
                self.reply(400, "text/plain", b"Invalid AMF fixture packet")
                return
            self.reply(200, "application/x-amf", body)
            return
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


def stop_process(process):
    if process.poll() is None:
        process.kill()
    process.wait()


def serve(movie, export=None, port=8000, rtmp=False, published=None, recorded=None):
    FixtureHTTP.movie = movie.resolve(strict=True)
    FixtureHTTP.publication_available = bool(published)
    with ExitStack() as stack:
        http = stack.enter_context(ThreadingHTTPServer((HOST, HTTP), FixtureHTTP))
        tcp = stack.enter_context(FixtureTCP((HOST, TCP), FixtureSocket))
        xml = stack.enter_context(FixtureTCP((HOST, XML), FixtureSocket))
        if recorded:
            recorded = recorded.resolve()
            if recorded.exists():
                raise ValueError(f"Choose a new FLV for the recording fixture: {recorded}")
            recorded.parent.mkdir(parents=True, exist_ok=True)
        session = stack.enter_context(FixtureServer((HOST, SESSION_PORT), recorded))
        FixtureHTTP.rtmp_session = session
        if rtmp:
            origin = subprocess.Popen(
                ["ffmpeg", "-nostdin", "-loglevel", "error", "-re", "-stream_loop", "5",
                 "-i", str(Path(__file__).with_name("probe-legacy.flv")),
                 "-c", "copy", "-f", "flv", "-flvflags", "no_duration_filesize", "-rtmp_listen", "1",
                 f"rtmp://{HOST}:{RTMP_PORT}/live/lab"],
                creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
            stack.callback(stop_process, origin)
        if published:
            published = published.resolve()
            published.parent.mkdir(parents=True, exist_ok=True)
            sink = subprocess.Popen(
                ["ffmpeg", "-nostdin", "-loglevel", "error", "-n", "-rtmp_listen", "1", "-timeout", "25",
                 "-i", f"rtmp://{HOST}:{PUBLISH_PORT}/live/lab", "-c", "copy", "-f", "flv", str(published)],
                creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
            stack.callback(stop_process, sink)
        preview = None
        if export:
            export = export.resolve(strict=True)
            catalog = json.loads((export / "__flashstudio/catalog.json").read_text("utf-8"))
            handler = runpy.run_path(str(export / "serve.py"))["SiteHandler"]
            preview = stack.enter_context(ThreadingHTTPServer((HOST, port), handler))
            print(f"http://{HOST}:{preview.server_port}/{catalog['entry'].lstrip('/')}", flush=True)
        listeners = [tcp, xml, session] + ([preview] if preview else [])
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
    parser.add_argument("--rtmp", action="store_true", help="Serve one RTMP playback session using FFmpeg")
    parser.add_argument("--published", type=Path, help="Record one RTMP publication into a new FLV file")
    parser.add_argument("--recorded", type=Path, help="Save the RTMP record/append scenario in a new FLV file")
    options = parser.parse_args()
    serve(options.swf, options.export, options.port, options.rtmp, options.published, options.recorded)
