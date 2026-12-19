#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view local_server = R"PY(import argparse
import base64
import gzip
import hashlib
import http.client
import io
import json
import lzma
import os
import re
import socket
import ssl
import struct
import subprocess
import threading
import zlib
from functools import lru_cache
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, unquote, urlsplit

ROOT = Path(__file__).resolve().parent
WS_GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"
MAX_FRAME = 2 ** 20
MAX_MOVIE = 256 * 1024 * 1024
SOURCE_PREFIX = "/__flashstudio_source"
RTMP_PREFIX = "/__flashstudio_rtmp/"
PUBLISH_PREFIX = "/__flashstudio_publish/"
FLV_CONVERT_PATH = "/__flashstudio_flv"
WEBM_CONVERT_PATH = "/__flashstudio_webm"
RTMP_SESSION_PREFIX = "/__flashstudio_rtmp_session/"
RTMP_SLOTS = threading.BoundedSemaphore(4)
NETWORK_FILE = ROOT / "__flashstudio" / "network.json"
if not NETWORK_FILE.exists():
    NETWORK_FILE = ROOT / "network.json"
CATALOG_FILE = ROOT / "__flashstudio" / "catalog.json"


@lru_cache(maxsize=4)
def read_json_version(path, modified_ns, size):
    return json.loads(path.read_text("utf-8"))


def read_json(path):
    version = path.stat()
    return read_json_version(path, version.st_mtime_ns, version.st_size)


def pack_frame(opcode, payload):
    size = len(payload)
    if size < 126:
        header = bytes([size])
    elif size <= 65535:
        header = bytes([126]) + struct.pack("!H", size)
    else:
        header = bytes([127]) + struct.pack("!Q", size)
    return bytes([128 | opcode]) + header + payload


def unpack_movie(data):
    if len(data) < 8 or data[:3] not in (b"FWS", b"CWS", b"ZWS"):
        raise ValueError("Invalid SWF header")
    size, = struct.unpack_from("<I", data, 4)
    if not 15 <= size <= MAX_MOVIE:
        raise ValueError("Invalid SWF length")
    if data[:3] == b"FWS":
        if len(data) < size:
            raise ValueError("Truncated SWF")
        return data[:size]
    if data[:3] == b"CWS":
        decoder = zlib.decompressobj()
        body = decoder.decompress(memoryview(data)[8:], size - 7)
        if not decoder.eof:
            raise ValueError("Invalid compressed SWF")
    else:
        if len(data) < 17:
            raise ValueError("Truncated LZMA header")
        packed, = struct.unpack_from("<I", data, 8)
        if packed not in (len(data) - 12, len(data) - 17):
            raise ValueError("Invalid LZMA length")
        stream = data[12:17] + b"\xff" * 8 + data[17:]
        body = lzma.LZMADecompressor(format=lzma.FORMAT_ALONE, memlimit=MAX_MOVIE).decompress(stream, size - 7)
    if len(body) != size - 8:
        raise ValueError("Invalid SWF body")
    return b"FWS" + data[3:8] + body


class MediaSlice:
    def __init__(self, stream, remaining):
        self.stream = stream
        self.remaining = remaining

    def read(self, size):
        block = self.stream.read(min(size, self.remaining))
        if self.remaining and not block:
            raise ConnectionError("Truncated media")
        self.remaining -= len(block)
        return block

    def close(self):
        self.stream.close()


)PY" R"PY(class SiteHandler(SimpleHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    disable_nagle_algorithm = True
    extensions_map = {**SimpleHTTPRequestHandler.extensions_map, ".wasm": "application/wasm"}

    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=ROOT, **kwargs)

    def send_response(self, code, message=None):
        super().send_response(code, message)
        path = urlsplit(self.path).path
        if code in (200, 304) and path.startswith("/__flashstudio/assets/"):
            if path.endswith(".svg"):
                self.send_header("Vary", "Accept-Encoding")
            name = Path(path).stem
            if len(name) == 64 and all(char in "0123456789abcdef" for char in name):
                self.send_header("Cache-Control", "public, max-age=31536000, immutable")

    def send_head(self):
        asset = urlsplit(self.path).path
        if Path(asset).suffix.lower() in {".mp3", ".wav", ".ogg", ".m4a", ".mp4", ".webm"}:
            requested = re.fullmatch(r"bytes=([0-9]{0,20})-([0-9]{0,20})", self.headers.get("Range", "").strip())
            if requested and any(requested.groups()) and "If-Range" not in self.headers and "If-Modified-Since" not in self.headers:
                return self.send_media_range(*requested.groups())
        encodings = {value.strip().lower() for value in self.headers.get("Accept-Encoding", "").split(",")}
        if (asset.startswith("/__flashstudio/assets/") and asset.endswith(".svg") and "gzip" in encodings
                and "Range" not in self.headers and "If-Modified-Since" not in self.headers):
            path = Path(self.translate_path(self.path))
            try:
                original = path.stat()
                if 8192 <= original.st_size <= 4 * 1024 * 1024:
                    body = gzip.compress(path.read_bytes(), compresslevel=1, mtime=0)
                    if len(body) < original.st_size:
                        self.send_response(200)
                        self.send_header("Content-Type", "image/svg+xml")
                        self.send_header("Content-Encoding", "gzip")
                        self.send_header("Content-Length", str(len(body)))
                        self.send_header("Last-Modified", self.date_time_string(original.st_mtime))
                        self.end_headers()
                        return io.BytesIO(body)
            except OSError:
                pass
        return super().send_head()

    def send_media_range(self, start, end):
        path = Path(self.translate_path(self.path))
        try:
            stream = path.open("rb")
        except OSError:
            return super().send_head()
        original = os.fstat(stream.fileno())
        size = original.st_size
        first = int(start) if start else max(0, size - int(end))
        last = min(int(end), size - 1) if start and end else size - 1
        if first > last:
            stream.close()
            self.send_response(416)
            self.send_header("Content-Range", f"bytes */{size}")
            self.send_header("Content-Length", "0")
            self.end_headers()
            return None
        stream.seek(first)
        length = last - first + 1
        self.send_response(206)
        self.send_header("Content-Type", self.guess_type(str(path)))
        self.send_header("Content-Range", f"bytes {first}-{last}/{size}")
        self.send_header("Accept-Ranges", "bytes")
        self.send_header("Content-Length", str(length))
        self.send_header("Last-Modified", self.date_time_string(original.st_mtime))
        self.end_headers()
        return MediaSlice(stream, length)

    def handle(self):
        try:
            super().handle()
        except ConnectionError:
            self.close_connection = True

    def do_GET(self):
        path = urlsplit(self.path).path
        if path in (FLV_CONVERT_PATH, WEBM_CONVERT_PATH) or path.startswith(PUBLISH_PREFIX):
            return self.serve_media_socket(path)
        if path.startswith(RTMP_SESSION_PREFIX):
            return self.serve_rtmp_session(path.removeprefix(RTMP_SESSION_PREFIX))
        if path.startswith(RTMP_PREFIX):
            return self.serve_rtmp(unquote(path.removeprefix(RTMP_PREFIX)))
        if path.startswith(SOURCE_PREFIX + "/"):
            return self.serve_movie_source(path.removeprefix(SOURCE_PREFIX))
        if not path.startswith("/__flashstudio_socket/"):
            if self.is_static(path):
                return super().do_GET()
            if self.redirect_movie():
                return
            return self.forward_http()

        key = self.websocket_key()
        if key is None:
            return

        name = unquote(path.removeprefix("/__flashstudio_socket/"))
        try:
            targets = json.loads(NETWORK_FILE.read_text("utf-8")).get("tcp", {})
            target = targets.get(name)
            if not target:
                return self.send_error(404, "Socket route is not configured")
            host, port = target["host"], target["port"]
            if not isinstance(host, str) or not (1 <= port <= 65535):
                raise ValueError()
            remote = socket.create_connection((host, port), timeout=10)
        except (OSError, ValueError, KeyError, TypeError, AttributeError):
            return self.send_error(502, "TCP target unavailable")

        with remote:
            remote.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            self.connection.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            remote.settimeout(None)
            self.upgrade_websocket(key)
            self.relay(remote)

)PY" R"PY(    def websocket_key(self):
        port = self.server.server_port
        if self.headers.get("Origin") not in {f"http://127.0.0.1:{port}", f"http://localhost:{port}"}:
            self.send_error(403, "Expected a loopback origin")
            return None
        if self.headers.get("Upgrade", "").lower() != "websocket" or self.headers.get("Sec-WebSocket-Version") != "13":
            self.send_error(426, "WebSocket required")
            return None
        key = self.headers.get("Sec-WebSocket-Key", "")
        try:
            if len(base64.b64decode(key, validate=True)) == 16:
                return key
        except ValueError:
            pass
        self.send_error(400, "Invalid WebSocket key")
        return None

    def upgrade_websocket(self, key):
        self.close_connection = True
        accept = base64.b64encode(hashlib.sha1((key + WS_GUID).encode("ascii")).digest()).decode("ascii")
        self.send_response(101, "Switching Protocols")
        self.send_header("Upgrade", "websocket")
        self.send_header("Connection", "Upgrade")
        self.send_header("Sec-WebSocket-Accept", accept)
        self.end_headers()
        self.wfile.flush()

    def rtmp_application(self, name, group):
        if not re.fullmatch(r"[A-Za-z0-9_-]{1,64}", name):
            self.send_error(400, "Invalid RTMP route name")
            return None
        try:
            routes = read_json(NETWORK_FILE).get(group, {})
            targets = [uri for uri, alias in routes.items() if alias == name]
            if not targets:
                self.send_error(404, "RTMP route is not configured")
                return None
            if len(targets) != 1:
                raise ValueError()
            session = group == "rtmpSessions"
            target = targets[0] if session else targets[0].rstrip("/")
            source = urlsplit(target)
            if (source.scheme not in ("rtmp", "rtmps") or not source.hostname or
                    (not session and (not source.path.strip("/") or source.query)) or
                    source.fragment or source.username is not None or
                    any(c.isspace() or ord(c) < 32 for c in target)):
                raise ValueError()
            return source, target
        except (OSError, ValueError, TypeError, AttributeError):
            self.send_error(502, "Invalid RTMP route configuration")
            return None

    def rtmp_route(self, path, group="rtmp"):
        name, _, stream = path.partition("/")
        if len(stream) > 512 or any(
                not re.fullmatch(r"[A-Za-z0-9_][A-Za-z0-9_.:-]*", part) for part in stream.split("/")):
            self.send_error(400, "Invalid RTMP stream name")
            return None
        route = self.rtmp_application(name, group)
        if route is None:
            return None
        source, target = route
        return source, target + "/" + stream, stream

    def serve_rtmp_session(self, name):
        key = self.websocket_key()
        if key is None:
            return
        application = self.rtmp_application(name, "rtmpSessions")
        if application is None:
            return
        source, _ = application
        try:
            remote = socket.create_connection((source.hostname, source.port or (443 if source.scheme == "rtmps" else 1935)), timeout=10)
            if source.scheme == "rtmps":
                try:
                    remote = ssl.create_default_context().wrap_socket(remote, server_hostname=source.hostname)
                except Exception:
                    remote.close()
                    raise
        except (OSError, ValueError):
            return self.send_error(502, "RTMP application unavailable")
        with remote:
            remote.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            self.connection.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            remote.settimeout(None)
            self.upgrade_websocket(key)
            self.relay(remote)

    def serve_rtmp(self, path):
        port = self.server.server_port
        origin = self.headers.get("Origin")
        allowed = {None, f"http://127.0.0.1:{port}", f"http://localhost:{port}"}
        if origin not in allowed or self.headers.get("Sec-Fetch-Site") not in (None, "same-origin"):
            return self.send_error(403, "Expected a loopback origin")
        route = self.rtmp_route(path)
        if route is None:
            return
        source, target, stream = route
        if not RTMP_SLOTS.acquire(blocking=False):
            return self.send_error(503, "RTMP relay is busy")
        try:
            args = ["ffmpeg", "-nostdin", "-loglevel", "error", "-rw_timeout", "8000000", "-protocol_whitelist",
                    "rtmp,rtmps,tcp,tls", "-rtmp_app", source.path.lstrip("/"), "-rtmp_playpath", stream]
            if source.scheme == "rtmps":
                args += ["-tls_verify", "1"]
            args += ["-f", "flv", "-analyzeduration", "450000", "-probesize", "65536", "-i", target,
                     "-map", "0:v:0?", "-map", "0:a:0?", "-c", "copy", "-f", "flv",
                     "-flvflags", "no_duration_filesize", "-flush_packets", "1", "pipe:1"]
            try:
                process = subprocess.Popen(args, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                                           creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
            except FileNotFoundError:
                return self.send_error(503, "FFmpeg is missing from PATH")
            except OSError:
                return self.send_error(502, "Unable to start RTMP relay")
            with process:
                try:
                    startup = threading.Timer(12, process.kill)
                    startup.daemon = True
                    startup.start()
                    try:
                        first = process.stdout.read1(65536)
                    finally:
                        startup.cancel()
                    if not first:
                        return self.send_error(502, "RTMP stream unavailable")
                    self.close_connection = True
                    self.connection.settimeout(10)
                    self.send_response(200)
                    self.send_header("Content-Type", "video/x-flv")
                    self.send_header("Cache-Control", "no-store")
                    self.send_header("Connection", "close")
                    self.end_headers()
                    self.wfile.write(first)
                    while block := process.stdout.read1(65536):
                        self.wfile.write(block)
                except (ConnectionError, TimeoutError):
                    self.close_connection = True
                finally:
                    if process.poll() is None:
                        process.kill()
        finally:
            RTMP_SLOTS.release()

)PY" R"PY(    def serve_media_socket(self, path):
        key = self.websocket_key()
        if key is None:
            return
        publishing = path.startswith(PUBLISH_PREFIX)
        args = ["ffmpeg", "-nostdin", "-loglevel", "error", "-max_alloc", "134217728",
                "-protocol_whitelist", "pipe", "-f", "flv" if path == FLV_CONVERT_PATH else "matroska",
                "-analyzeduration", "300000", "-probesize", "65536", "-i", "pipe:0",
                "-map", "0:v:0?", "-map", "0:a:0?",
                "-pix_fmt", "yuv420p", "-c:v", "libx264", "-preset", "ultrafast", "-tune", "zerolatency",
                "-c:a", "aac", "-ar", "44100", "-f", "flv", "-flvflags", "no_duration_filesize", "-flush_packets", "1"]
        # Accept only validated encoder values. Never forward arbitrary ffmpeg options.
        try:
            options = parse_qs(urlsplit(self.path).query, max_num_fields=8) if path != FLV_CONVERT_PATH else {}
            profile = options.get("profile", [None])[0]
            level = options.get("level", [None])[0]
            gop = int(options.get("gop", [0])[0])
            kbps = int(options.get("kbps", [0])[0])
            width = int(options.get("width", [0])[0])
            height = int(options.get("height", [0])[0])
            fps = float(options.get("fps", [0])[0])
            if not (0 <= width <= 1920 and 0 <= height <= 1920 and 0 <= fps <= 60 and
                    0 <= gop <= 300 and 0 <= kbps <= 100000):
                raise ValueError()
            if profile or level:
                if profile not in ("baseline", "main") or level not in (
                        "1", "1b", "1.1", "1.2", "1.3", "2", "2.1", "2.2", "3", "3.1", "3.2",
                        "4", "4.1", "4.2", "5", "5.1"):
                    raise ValueError()
                args += ["-profile:v", profile, "-level:v", level]
                if profile == "main":
                    args += ["-coder:v", "ac"]
        except ValueError:
            return self.send_error(400, "Invalid video settings")
        filters = []
        if fps:
            filters.append(f"fps={fps}")
        if width or height:
            filters.append(f"scale={width or -2}:{height or -2}")
            filters.append("setsar=1")
        filters.append("pad=ceil(iw/2)*2:ceil(ih/2)*2")
        args += ["-vf", ",".join(filters)]
        if kbps:
            args += ["-b:v", f"{kbps}k"]
        args += ["-g", str(gop)] if gop else ["-force_key_frames", "expr:gte(t,n_forced*2)"]
        if publishing:
            route = self.rtmp_route(unquote(path.removeprefix(PUBLISH_PREFIX)), "rtmpPublish")
            if route is None:
                return
            source, target, stream = route
            if source.scheme == "rtmps":
                args += ["-tls_verify", "1"]
            args += ["-rw_timeout", "8000000", "-rtmp_app", source.path.lstrip("/"), "-rtmp_playpath", stream,
                     "-progress", "pipe:1", "-stats_period", "0.25", target]
        else:
            args += ["pipe:1"]
        if not RTMP_SLOTS.acquire(blocking=False):
            return self.send_error(503, "Media relay is busy")
        try:
            try:
                process = subprocess.Popen(args, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                           stderr=subprocess.DEVNULL,
                                           creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
            except OSError:
                return self.send_error(503, "FFmpeg media relay unavailable")
            with process:
                try:
                    self.upgrade_websocket(key)
                    self.connection.settimeout(20)
                    self.relay_media(process, publishing)
                finally:
                    if process.poll() is None:
                        process.kill()
        finally:
            RTMP_SLOTS.release()

    def relay_media(self, process, publishing):
        lock = threading.Lock()

        def send(opcode, payload):
            with lock:
                self.connection.sendall(pack_frame(opcode, payload))

        def output():
            try:
                started = False
                if publishing:
                    for line in process.stdout:
                        if not started and line.startswith(b"out_time_us="):
                            value = line.partition(b"=")[2].strip()
                            if value.isdigit() and int(value) > 0:
                                send(1, b'{"event":"start"}')
                                started = True
                else:
                    while block := process.stdout.read1(65536):
                        send(2, block)
                        started = True
                successful = process.wait() == 0 and started
                send(1, b'{"event":"end"}' if successful else b'{"event":"error"}')
                send(8, struct.pack("!H", 1000))
            except (OSError, ValueError):
                pass
            finally:
                try:
                    self.connection.shutdown(socket.SHUT_RDWR)
                except OSError:
                    pass

        worker = threading.Thread(target=output, daemon=True)
        worker.start()
        try:
            kind = None
            control = bytearray()
            ended = False
            for final, opcode, data in self.websocket_frames():
                if opcode == 8:
                    break
                if opcode == 9:
                    send(10, data)
                if opcode >= 8:
                    continue
                if opcode:
                    kind = opcode
                if ended:
                    raise ValueError("Media input already closed")
                if kind == 2:
                    process.stdin.write(data)
                    process.stdin.flush()
                else:
                    control.extend(data)
                    if len(control) > 8:
                        raise ValueError("Invalid media control")
                    if final:
                        if control != b"end":
                            raise ValueError("Unknown media control")
                        ended = True
                        process.stdin.close()
        except (OSError, ValueError):
            pass
        finally:
            if process.poll() is None:
                process.kill()
            worker.join(timeout=1)

    def is_static(self, path):
        target = Path(self.translate_path(path))
        return target.is_file() or (target.is_dir() and (target / "index.html").is_file())

    def do_HEAD(self):
        if self.is_static(urlsplit(self.path).path):
            return super().do_HEAD()
        if self.redirect_movie():
            return
        return self.forward_http()

    def redirect_movie(self):
        request = urlsplit(self.path)
        path = unquote(request.path)
        if path != "/" and not path.lower().endswith(".swf"):
            return False
        try:
            catalog = json.loads(CATALOG_FILE.read_text("utf-8"))
            movies = catalog["movies"]
            page = catalog["entry"] if path == "/" else movies.get(path)
            if not page and path != "/":
                page = next((value for key, value in movies.items() if key.lower() == path.lower()), None)
        except (OSError, ValueError, KeyError, AttributeError):
            return False
        if not page or not page.startswith("/") or page.startswith("//") or not self.is_static(page):
            return False
        self.send_response(302)
        self.send_header("Location", page + ("?" + request.query if request.query else ""))
        self.send_header("Content-Length", "0")
        self.end_headers()
        return True

    def do_POST(self):
        self.forward_http()

    def serve_movie_source(self, path):
        original = unquote(path)
        if not original.lower().endswith(".swf") or any(
                part in ("", ".", "..") for part in original[1:].split("/")) or any(
                c in original for c in "\\\r\n\x00"):
            return self.send_error(404)
        try:
            movies = read_json(CATALOG_FILE)["movies"]
        except (OSError, ValueError, KeyError):
            return self.send_error(404)
        if original not in movies:
            return self.send_error(404)
        return self.forward_http(movie_source=path)

    def forward_http(self, movie_source=None):
        path = urlsplit(self.path)
        if path.scheme or path.netloc or not path.path.startswith("/") or (
                not movie_source and path.path.startswith("/__flashstudio")):
            return self.send_error(404)
        origin = self.headers.get("Origin")
        local_port = self.server.server_port
        if self.headers.get("Sec-Fetch-Site") == "cross-site" or (
                origin and origin not in {f"http://127.0.0.1:{local_port}", f"http://localhost:{local_port}"}):
            return self.send_error(403, "Expected a loopback origin")
        try:
            port = read_json(NETWORK_FILE).get("backendPort")
        except (OSError, ValueError, AttributeError):
            port = None
        if type(port) is not int or not 1 <= port <= 65535 or port == self.server.server_port:
            return self.send_error(404)
        try:
            size = int(self.headers.get("Content-Length", "0"))
        except ValueError:
            return self.send_error(400)
        if not 0 <= size <= 16 * MAX_FRAME or self.headers.get("Transfer-Encoding"):
            self.close_connection = True
            return self.send_error(413)
        headers = {name: self.headers[name] for name in (
            "Accept", "Authorization", "Content-Type", "Cookie", "If-Modified-Since", "Origin", "Referer"
        ) if name in self.headers}
        if movie_source:
            headers.pop("If-Modified-Since", None)
        else:
            for name in ("Range", "If-Range"):
                if name in self.headers:
                    headers[name] = self.headers[name]
        remote = http.client.HTTPConnection("127.0.0.1", port, timeout=10)
        try:
            remote.request(self.command, movie_source or self.path, self.rfile.read(size) if size else None, headers)
            response = remote.getresponse()
        except (OSError, ValueError, http.client.HTTPException):
            remote.close()
            return self.send_error(502, "HTTP backend unavailable")
        try:
            if movie_source:
                if response.status != 200:
                    return self.send_error(response.status, "Original SWF unavailable")
                incoming = response.read(MAX_MOVIE + 1)
                if len(incoming) > MAX_MOVIE:
                    return self.send_error(413, "Original SWF too large")
                try:
                    movie = unpack_movie(incoming)
                except (ValueError, zlib.error, lzma.LZMAError) as error:
                    return self.send_error(502, str(error))
                self.send_response(200)
                self.send_header("Content-Type", "application/octet-stream")
                self.send_header("Content-Length", str(len(movie)))
                self.send_header("Cache-Control", "no-store")
                self.end_headers()
                self.wfile.write(movie)
                return
            self.send_response(response.status)
            ignore = {"connection", "content-length", "date", "keep-alive", "proxy-authenticate", "proxy-authorization",
                      "server", "te", "trailer", "transfer-encoding", "upgrade"}
            for key, value in response.getheaders():
                if key.lower() not in ignore:
                    self.send_header(key, value)
            length = response.getheader("Content-Length")
            if not response.chunked and length is not None and length.isascii() and length.isdecimal():
                self.send_header("Content-Length", length)
            else:
                self.send_header("Connection", "close")
                self.close_connection = True
            self.end_headers()
            if self.command != "HEAD":
                while block := response.read(65536):
                    self.wfile.write(block)
                if response.length:
                    self.close_connection = True
        except (OSError, http.client.HTTPException):
            self.close_connection = True
        finally:
            remote.close()

)PY" R"PY(    def websocket_frames(self):
        fragmented = False
        message_size = 0
        while True:
            header = self.rfile.read(2)
            if len(header) != 2:
                return
            first, second = header
            final, opcode = bool(first & 128), first & 15
            if not second & 128 or first & 112 or opcode not in (0, 1, 2, 8, 9, 10):
                raise ValueError("Invalid frame")
            length = second & 127
            if length >= 126:
                width = 2 if length == 126 else 8
                extended = self.rfile.read(width)
                if len(extended) != width:
                    return
                length = int.from_bytes(extended, "big")
            if length > MAX_FRAME or (opcode >= 8 and (length > 125 or not final)):
                raise ValueError("Frame too large")
            if opcode < 8:
                if (opcode == 0) != fragmented:
                    raise ValueError("Invalid continuation")
                message_size += length
                if message_size > MAX_FRAME:
                    raise ValueError("Message too large")
                fragmented = not final
                if final:
                    message_size = 0
            key, payload = self.rfile.read(4), self.rfile.read(length)
            if len(key) != 4 or len(payload) != length:
                return
            yield final, opcode, bytes(byte ^ key[index % 4] for index, byte in enumerate(payload))

    def relay(self, remote):
        write_lock = threading.Lock()

        def send(opcode, data):
            with write_lock:
                self.connection.sendall(pack_frame(opcode, data))

        def download():
            try:
                while data := remote.recv(65536):
                    send(2, data)
                send(8, struct.pack("!H", 1000))
            except OSError:
                pass
            finally:
                try:
                    self.connection.shutdown(socket.SHUT_RDWR)
                except OSError:
                    pass

        sender = threading.Thread(target=download, daemon=True)
        sender.start()
        try:
            for _, opcode, data in self.websocket_frames():
                if opcode == 8:
                    send(8, data)
                    break
                if opcode == 9:
                    send(10, data)
                if opcode < 8:
                    remote.sendall(data)
        except ValueError:
            try:
                send(8, struct.pack("!H", 1002))
            except OSError:
                pass
        except OSError:
            pass
        finally:
            try:
                remote.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
            sender.join(timeout=1)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", type=int, default=8000)
    options = parser.parse_args()
    with ThreadingHTTPServer(("127.0.0.1", options.port), SiteHandler) as server:
        print(f"http://127.0.0.1:{server.server_port}/", flush=True)
        server.serve_forever()
)PY";
}
