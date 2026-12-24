"""Small SWF 8 action assembler. No compiler or dependency on the exporter."""
from struct import pack
import zlib


def u16(n):
    return pack('<H', n)


def string(s):
    return s.encode('utf-8') + b'\0'


def tag(n, b=b''):
    if len(b) < 63:
        return u16(n << 6 | len(b)) + b
    return u16(n << 6 | 63) + pack('<I', len(b)) + b


def movie(frames, library=b''):
    # RECT (0, 960 * 20, 0, 540 * 20), 30 fps.
    bounds = (16 << 67 | 19200 << 35 | 10800 << 3).to_bytes(9, 'big')
    data = bounds + u16(30 << 8) + u16(len(frames))
    data += tag(69, pack('<I', 1)) + tag(9, bytes.fromhex('0b1220')) + library
    for i, frame in enumerate(frames):
        data += tag(43, string('frame' + str(i + 1)))
        data += b''.join(tag(12, body + b'\0') for body in frame) + tag(1)
    data += tag(0)
    return b'CWS\x08' + pack('<I', 8 + len(data)) + zlib.compress(data, 9)


def op(code, data=b''):
    return bytes([code]) + (u16(len(data)) + data if code >= 128 else b'')


def push(value):
    if isinstance(value, bytes):
        return value
    if isinstance(value, bool):
        data = bytes([5, int(value)])
    elif value is None:
        data = b'\x02'
    elif isinstance(value, int):
        data = b'\x07' + pack('<I', value & 0xffffffff)
    elif isinstance(value, float):
        data = b'\x01' + pack('<f', value)
    else:
        data = b'\0' + string(value)
    return op(0x96, data)


def stack(*values):
    return b''.join(map(push, values))


def var(name):
    return push(name) + op(0x1c)


def put(name, value):
    return stack(name, value) + op(0x1d)


def get(target, key):
    return stack(target, key) + op(0x4e)


def path(name):
    first, *rest = name.split('.')
    result = var(first)
    for part in rest:
        result = get(result, part)
    return result


def setprop(target, key, value):
    return stack(target, key, value) + op(0x4f)


def call(name, *args, new=False):
    return stack(*reversed(args), len(args), name) + op(0x40 if new else 0x3d)


def method(target, key, *args, new=False):
    return stack(*reversed(args), len(args), target, key) + op(0x53 if new else 0x52)


def send(message):
    return method(path('flash.external.ExternalInterface'), 'call', 'benchMark', message) + op(0x17)


def concat(*parts):
    return push(parts[0]) + b''.join(push(part) + op(0x21) for part in parts[1:])


def skip_if(condition, block):
    return condition + op(0x9d, pack('<h', len(block))) + block


def function(name, body, args=()):
    return op(0x9b, string(name) + u16(len(args)) + b''.join(map(string, args)) + u16(len(body))) + body
