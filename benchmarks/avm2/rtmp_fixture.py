"""Loopback RTMP command and recording fixture for the AVM2 Lab."""

import json
import os
import socketserver
import struct
from threading import Lock


PORT = 19352


def shared_text(value):
    data = value.encode()
    return struct.pack(">H", len(data)) + data


def read_shared_text(data, offset=0):
    length = struct.unpack_from(">H", data, offset)[0]
    start = offset + 2
    end = start + length
    if end > len(data):
        raise ValueError("Truncated shared object name")
    return data[start:end].decode(), end


def shared_events(data, offset):
    while offset < len(data):
        code, size = struct.unpack_from(">BI", data, offset)
        offset += 5
        if offset + size > len(data):
            raise ValueError("Truncated shared object event")
        yield code, data[offset:offset + size]
        offset += size


def u24(value):
    return (value & 0xFFFFFF).to_bytes(3, "big")


def amf(value):
    if value is None:
        return b"\x05"
    if isinstance(value, (int, float)):
        return b"\x00" + struct.pack(">d", value)
    if isinstance(value, str):
        data = value.encode()
        return b"\x02" + struct.pack(">H", len(data)) + data
    fields = b"".join(amf(name)[1:] + amf(item) for name, item in value.items())
    return b"\x03" + fields + b"\x00\x00\x09"


def read_amf(data, offset):
    marker = data[offset]
    offset += 1
    if marker == 0:
        return struct.unpack_from(">d", data, offset)[0], offset + 8
    if marker == 1:
        return bool(data[offset]), offset + 1
    if marker in (5, 6):
        return None, offset
    if marker == 2:
        size = int.from_bytes(data[offset:offset + 2], "big")
        return data[offset + 2:offset + 2 + size].decode(), offset + 2 + size
    if marker == 3:
        result = {}
        while data[offset:offset + 3] != b"\x00\x00\x09":
            size = int.from_bytes(data[offset:offset + 2], "big")
            offset += 2
            name = data[offset:offset + size].decode()
            result[name], offset = read_amf(data, offset + size)
        return result, offset + 3
    if marker == 17 and data[offset] in (4, 6):
        kind = data[offset]
        value = 0
        for index in range(4):
            part = data[offset + 1 + index]
            value = (value << (8 if index == 3 else 7)) | (part if index == 3 else part & 0x7F)
            if index == 3 or part < 0x80:
                end = offset + 2 + index
                if kind == 4:
                    return value - (1 << 29) if value >= 1 << 28 else value, end
                if not value & 1:
                    raise ValueError("Fixture AMF3 string reference is unavailable")
                length = value >> 1
                return data[end:end + length].decode(), end + length
    raise ValueError(f"Unknown fixture AMF marker {marker}")


def flv_tags(data):
    offset = int.from_bytes(data[5:9], "big") + 4
    while offset + 15 <= len(data):
        length = int.from_bytes(data[offset + 1:offset + 4], "big")
        end = offset + 11 + length
        timestamp = int.from_bytes(data[offset + 4:offset + 7], "big") | data[offset + 7] << 24
        if end + 4 > len(data):
            raise ValueError("Incomplete recorded FLV")
        yield data[offset], timestamp, data[offset + 11:end]
        offset = end + 4


def save_media(recorded, mode, samples):
    previous = recorded.read_bytes() if mode == "append" and recorded.exists() else b""
    prior = list(flv_tags(previous)) if previous else []
    shift = max((time for _, time, _ in prior), default=-1) + 1
    packets = []
    markers = 0
    for kind, timestamp, payload in samples:
        if kind in (15, 18):
            if kind == 15 and payload[0] != 0:
                raise ValueError("Unknown fixture data encoding")
            name, offset = read_amf(payload, int(kind == 15))
            if name == "labMarker":
                marker, end = read_amf(payload, offset)
                if marker == 48127 and end == len(payload):
                    markers += 1
            if name in ("@setDataFrame", "onMetaData"):
                if previous:
                    continue
                if name == "@setDataFrame":
                    payload = (b"\x00" if kind == 15 else b"") + payload[offset:]
        timestamp += shift
        packets.append(bytes([kind]) + u24(len(payload)) + u24(timestamp) +
                       bytes([timestamp >> 24]) + b"\0\0\0" + payload + struct.pack(">I", 11 + len(payload)))
    kinds = {kind for kind, _, _ in samples}
    flags = (4 if 8 in kinds else 0) | (1 if 9 in kinds else 0)
    if previous:
        header = previous[:4] + bytes([previous[4] | flags]) + previous[5:]
    else:
        header = b"FLV\x01" + bytes([flags]) + b"\0\0\0\x09\0\0\0\0"
    output = header + b"".join(packets)
    temporary = recorded.with_suffix(".partial")
    temporary.write_bytes(output)
    os.replace(temporary, recorded)
    return {"mode": mode, "previousBytes": len(previous), "totalBytes": len(output), "timestampBase": shift,
            "audio": sum(kind == 8 for kind, _, _ in samples), "video": sum(kind == 9 for kind, _, _ in samples),
            "markers": markers}


class FixtureServer(socketserver.ThreadingTCPServer):
    allow_reuse_address = True
    daemon_threads = True

    def __init__(self, address, recorded):
        self.recorded = recorded
        self.recordings = []
        self.lock = Lock()
        self.shared_objects = {}
        super().__init__(address, FixtureSession)

    def update_shared(self, member, kind, packet):
        prefix = int(kind == 16)
        if prefix and packet[0] != 0:
            raise ValueError("Unknown fixture shared object encoding")
        name, offset = read_shared_text(packet, prefix)
        _, flags, _ = struct.unpack_from(">III", packet, offset)
        key = member.application, name
        with self.lock:
            for code, body in shared_events(packet, offset + 12):
                if code == 1:
                    state = self.shared_objects.setdefault(key, {"version": 1, "flags": flags, "slots": {}, "members": {}})
                    state["members"][member] = kind
                    member.shared(kind, name, state, [(11, b""), (8, b"")] + [(4, slot) for slot in state["slots"].values()])
                    continue
                state = self.shared_objects.get(key)
                if not state or member not in state["members"]:
                    continue
                if code == 2:
                    del state["members"][member]
                    if not state["members"] and not state["flags"] & 2:
                        del self.shared_objects[key]
                elif code in (3, 10):
                    slot, end = read_shared_text(body)
                    if code == 3:
                        state["slots"][slot] = body
                    else:
                        state["slots"].pop(slot, None)
                    state["version"] += 1
                    member.shared(kind, name, state, [(5, body[:end])])
                    for peer, peer_kind in state["members"].items():
                        if peer is not member:
                            peer.shared(peer_kind, name, state, [(4 if code == 3 else 9, body)])
                elif code == 6:
                    for peer, peer_kind in state["members"].items():
                        peer.shared(peer_kind, name, state, [(6, body)])

    def remove_shared_member(self, member):
        with self.lock:
            for key, state in list(self.shared_objects.items()):
                state["members"].pop(member, None)
                if not state["members"] and not state["flags"] & 2:
                    del self.shared_objects[key]

    def peer_shared_events(self, peer, name):
        with self.lock:
            state = self.shared_objects.get((peer.application, name))
            if not state or "score" not in state["slots"] or peer in state["members"]:
                return False
            slot = shared_text("transient")
            state["version"] += 1
            for member, kind in state["members"].items():
                member.shared(kind, name, state, [(4, slot + amf("échange"))])
            state["version"] += 1
            for member, kind in state["members"].items():
                member.shared(kind, name, state, [(9, slot)])
            return True

    def update_persistent_shared(self, peer, name):
        with self.lock:
            state = self.shared_objects.get((peer.application, name))
            if not state or not state["flags"] & 2 or "score" not in state["slots"]:
                return False
            state["slots"]["held"] = shared_text("held") + amf("repris")
            state["version"] += 1
            return True

    def commit(self, mode, samples):
        if not self.recorded:
            raise ValueError("Recording fixture disabled")
        with self.lock:
            result = save_media(self.recorded, mode, samples)
            self.recordings.append(result)
            self.recorded.with_suffix(".json").write_text(json.dumps(self.recordings), "utf-8")


class FixtureSession(socketserver.StreamRequestHandler):
    def setup(self):
        super().setup()
        self.application = None
        self.output_lock = Lock()

    def receive(self, size):
        data = self.rfile.read(size)
        if len(data) != size:
            raise EOFError()
        return data

    def messages(self):
        channels = {}
        chunk_size = 128
        while True:
            basic = self.receive(1)[0]
            fmt, channel = basic >> 6, basic & 63
            if channel < 2:
                channel = 64 + int.from_bytes(self.receive(channel + 1), "little")
            state = channels.get(channel)
            if fmt == 3 and state["body"] is not None:
                if state["extended"]:
                    self.receive(4)
            else:
                header = self.receive((11, 7, 3, 0)[fmt])
                if fmt:
                    state = state.copy()
                else:
                    state = {"stream": int.from_bytes(header[7:11], "little")}
                if fmt < 2:
                    state["length"] = int.from_bytes(header[3:6], "big")
                    state["kind"] = header[6]
                if fmt < 3:
                    delta = int.from_bytes(header[:3], "big")
                    state["extended"] = delta == 0xFFFFFF
                    state["delta"] = int.from_bytes(self.receive(4), "big") if state["extended"] else delta
                elif state["extended"]:
                    self.receive(4)
                state["time"] = (state.get("time", 0) if fmt else 0) + state["delta"]
                if state["length"] > 4 * 1024 * 1024:
                    raise ValueError("Fixture message too large")
                state["body"] = bytearray()
                channels[channel] = state
            body = state["body"]
            body.extend(self.receive(min(chunk_size, state["length"] - len(body))))
            if len(body) == state["length"]:
                state["body"] = None
                if state["kind"] == 1:
                    chunk_size = int.from_bytes(body, "big")
                    if not 0 < chunk_size <= 1024 * 1024:
                        raise ValueError("Invalid fixture chunk size")
                else:
                    yield state["kind"], state["stream"], state["time"], bytes(body)

    def send(self, kind, stream, payload, compressed=False):
        channel = 2 if kind < 8 else 3
        header = bytes([channel | (0x40 if compressed else 0)]) + b"\0\0\0" + u24(len(payload)) + bytes([kind])
        if not compressed:
            header += stream.to_bytes(4, "little")
        chunks = [header + payload[:128]]
        for offset in range(128, len(payload), 128):
            chunks.append(bytes([channel | 0xC0]) + payload[offset:offset + 128])
        # Send a few small writes independently of the chunk boundaries.
        with self.output_lock:
            self.wfile.write(chunks[0][:7])
            self.wfile.write(chunks[0][7:])
            for chunk in chunks[1:]:
                self.wfile.write(chunk)

    def shared(self, kind, name, state, events):
        header = shared_text(name) + struct.pack(">III", state["version"], state["flags"], 0)
        payload = b"".join(struct.pack(">BI", code, len(data)) + data for code, data in events)
        self.send(kind, 0, (b"\0" if kind == 16 else b"") + header + payload)

    def command(self, stream, method, transaction, obj, *values, encoding=0, tail=b"", compressed=False):
        body = b"".join(amf(value) for value in (method, transaction, obj, *values)) + tail
        self.send(17 if encoding == 3 else 20, stream, (b"\x00" if encoding == 3 else b"") + body,
                  compressed=compressed)

    def handle(self):
        self.request.settimeout(15)
        try:
            hello = self.receive(1537)
            if hello[0] != 3:
                return
            self.wfile.write(b"\x03" + b"\0" * 1536 + hello[1:])
            self.receive(1536)
            self.conversation()
        except (OSError, EOFError, ValueError, IndexError, UnicodeError, struct.error):
            return
        finally:
            self.server.remove_shared_member(self)

    def conversation(self):
        stream_id = 0
        active = {}
        encoding = 0
        echo = None
        for kind, stream, time, data in self.messages():
            if kind in (16, 19):
                self.server.update_shared(self, kind, data)
                continue
            if kind in (8, 9, 15, 18):
                if stream in active:
                    item = active[stream]
                    item["size"] += len(data)
                    if item["size"] > 16 * 1024 * 1024:
                        raise ValueError("Fixture recording too large")
                    item["samples"].append((kind, time, data))
                continue
            if kind not in (17, 20):
                continue
            if kind == 17 and data[0] != 0:
                raise ValueError("Unknown fixture command encoding")
            method, pos = read_amf(data, int(kind == 17))
            tx, pos = read_amf(data, pos)
            obj, pos = read_amf(data, pos)
            if method == "connect":
                self.application = obj.get("app")
                encoding = int(obj.get("objectEncoding", 0))
                self.send(5, 0, struct.pack(">I", 4096))
                self.send(4, 0, b"\x00\x06\0\0\0\x15")
                self.command(0, "_result", tx, {"fmsVer": "FMS/3,5,0,0"},
                             {"level": "status", "code": "NetConnection.Connect.Success", "objectEncoding": encoding})
            elif method == "lab.echo":
                if kind != (17 if encoding == 3 else 20) or echo is not None:
                    raise ValueError("Expected negotiated AMF command type")
                echo = (tx, data[pos:])
                self.command(0, "labNotice", 501, None, "RTMP local")
            elif method == "_result" and tx == 501 and echo is not None:
                marker, _ = read_amf(data, pos)
                if marker != 763:
                    raise ValueError("Unexpected client callback result")
                request_id, arguments = echo
                echo = None
                self.command(0, "_result", request_id, None, encoding=encoding, tail=arguments, compressed=True)
            elif method == "lab.error":
                self.command(0, "_error", tx, None,
                             {"level": "error", "code": "NetConnection.Call.Failed", "description": "RTMP fixture fault"})
            elif method in ("lab.sharedPeer", "lab.sharedReopen"):
                name, _ = read_amf(data, pos)
                success = (self.server.peer_shared_events(self, name) if method == "lab.sharedPeer"
                           else self.server.update_persistent_shared(self, name))
                self.command(0, "_result", tx, None, tail=b"\x01" + bytes([success]))
            elif method == "createStream":
                stream_id += 1
                self.command(0, "_result", tx, None, stream_id)
            elif method == "publish":
                name, pos = read_amf(data, pos)
                mode, _ = read_amf(data, pos)
                if mode not in ("live", "record", "append"):
                    raise ValueError("Unexpected RTMP publish mode")
                active[stream] = {"name": name, "mode": mode, "samples": [], "size": 0}
                self.send(4, 0, b"\x00\x00" + struct.pack(">I", stream))
                self.command(stream, "onStatus", 0, None, {"level": "status", "code": "NetStream.Publish.Start"})
                if mode != "live":
                    self.command(stream, "onStatus", 0, None, {"level": "status", "code": "NetStream.Record.Start"})
            elif method == "FCUnpublish":
                name, _ = read_amf(data, pos)
                match = next(((sid, item) for sid, item in active.items() if item["name"] == name), None)
                if match is None:
                    continue
                sid, item = match
                del active[sid]
                self.server.commit(item["mode"], item["samples"])
                if item["mode"] != "live":
                    self.command(sid, "onStatus", 0, None, {"level": "status", "code": "NetStream.Record.Stop"})
                self.command(sid, "onStatus", 0, None, {"level": "status", "code": "NetStream.Unpublish.Success"})
                if tx:
                    self.command(0, "_result", tx, None)
            elif method in ("releaseStream", "FCPublish") and tx:
                self.command(0, "_result", tx, None)
