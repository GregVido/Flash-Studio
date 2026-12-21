"""Build the AVM2 Lab showcase with the same compiler and SDK as Flash Studio."""

import argparse
from pathlib import Path
import re
import shutil
import struct
import subprocess
import tempfile
from zipfile import ZipFile
import zlib

import opcode_checks


HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
WIDTH, HEIGHT, FPS = 1120, 700, 60


def bits(*fields):
    value = "".join(f"{number & ((1 << width) - 1):0{width}b}" for number, width in fields)
    return int(value.ljust((len(value) + 7) // 8 * 8, "0"), 2).to_bytes((len(value) + 7) // 8, "big")


def rect(right, bottom):
    width = max(right, bottom).bit_length() + 1
    return bits((width, 5), (0, width), (right, width), (0, width), (bottom, width))


def tag(code, content=b""):
    header = struct.pack("<H", (code << 6) | min(len(content), 63))
    if len(content) >= 63:
        header += struct.pack("<I", len(content))
    return header + content


def translation(x, y):
    width = max(x.bit_length(), y.bit_length()) + 1
    return bits((0, 1), (0, 1), (width, 5), (x, width), (y, width))


def place(character, depth, x, y, name=b"", metadata=b""):
    flags = bytes([38 if name else 6])
    if metadata:
        flags += b"\0"
    placement = flags + struct.pack("<HH", depth, character) + translation(x * 20, y * 20)
    return tag(94 if metadata else 26, placement + (name + b"\0" if name else b"") + metadata)


def authored_shape(character, width, height, color):
    w, h = width * 20, height * 20
    records = [(1, 4), (0, 4), (2, 6), (1, 1)]
    for vertical, delta in [(0, w), (1, h), (0, -w), (1, -h)]:
        size = abs(delta).bit_length() + 1
        records.extend([(1, 1), (1, 1), (size - 2, 4), (0, 1), (vertical, 1), (delta, size)])
    records.append((0, 6))
    return tag(32, struct.pack("<H", character) + rect(w, h) + bytes([1, 0, *color, 255, 0]) + bits(*records))


def place_gradient(character, depth, x, y, kind, stops, distance, flags):
    placement = struct.pack("<BBHH", 6, 1, depth, character) + translation(x * 20, y * 20)
    colors = bytes(channel for stop in stops for channel in stop[1:])
    ratios = bytes(stop[0] for stop in stops)
    effect = bytes([1, kind, len(stops)]) + colors + ratios
    effect += struct.pack("<iiiiHB", 0, 0, 0, distance * 65536, 256, flags)
    return tag(70, placement + effect)


def authored_animation():
    # This native timeline also moves in the inspector's script-free preview.
    shapes = [(224, 120, (14, 30, 48)), (116, 10, (66, 232, 198)), (72, 10, (115, 145, 242)),
              (32, 10, (254, 185, 122)), (10, 10, (213, 252, 243))]
    definitions = b"".join(authored_shape(i, w, h, color) for i, (w, h, color) in enumerate(shapes, 1))
    frames = bytearray()
    for index in range(120):
        x = 24 + 2 * min(index, 119 - index)
        if index in (0, 29):
            frames.extend(tag(43, b"avance\0" if index == 0 else b"pose\0"))
        if index == 0:
            for depth, y in [(1, 0), (2, 28), (3, 52), (4, 76)]:
                frames.extend(place(depth, depth, 0 if depth == 1 else 24, y))
            frames.extend(place(5, 5, x, 99))
        else:
            frames.extend(tag(26, struct.pack("<BH", 5, 5) + translation(x * 20, 1980)))
        if index == 119:
            frames.extend(place_gradient(5, 6, 44, 150, 4, [(0, 0, 0, 0, 0), (255, 57, 176, 240, 255)], 5, 0x21))
            frames.extend(place_gradient(5, 7, 70, 150, 7,
                          [(0, 24, 201, 96, 255), (128, 0, 0, 0, 0), (255, 222, 49, 76, 255)], 2, 0xE1))
        frames.extend(tag(1))
    return definitions + tag(39, struct.pack("<HH", 6, 120) + frames + tag(0))


def authored_static_text():
    outline = [(1, 4), (0, 4), (2, 6), (1, 1)]
    for vertical, advance in [(0, 480), (1, -720), (0, -480), (1, 720)]:
        outline.extend([(1, 1), (1, 1), (9, 4), (0, 1), (vertical, 1), (advance, 11)])
    glyph = bits(*outline, (0, 6))
    font = struct.pack("<HBBBcHHHH", 8, 0x84, 0, 1, b"X", 2, 6, 6 + len(glyph), 6 + 2 * len(glyph))
    font += glyph * 2 + b"A\0B\0" + struct.pack("<hhhhh", 720, 240, 64, 589, 589)
    glyph_bounds = bits((11, 5), (0, 11), (480, 11), (-720, 11), (0, 11))
    font += glyph_bounds * 2 + struct.pack("<H", 0)
    text = struct.pack("<H", 9) + rect(1200, 1100) + translation(0, 0) + bytes([1, 10])
    text += struct.pack("<BHBBBBhhH", 0x8F, 8, 100, 150, 200, 255, 0, 400, 400)
    text += bytes([2]) + bits((0, 1), (230, 10), (1, 1), (230, 10))
    text += struct.pack("<BhhB", 0x83, 0, 850, 2) + bits((1, 1), (230, 10), (0, 1), (230, 10)) + b"\0"
    clip = struct.pack("<HH", 10, 1) + place(9, 1, 50, 30) + place(9, 2, 70, 100) + tag(1) + tag(0)
    return tag(48, font) + tag(33, text) + tag(39, clip)


def scene_table(entries):
    # All fixture offsets fit in the one-byte form of EncodedU32.
    return bytes([len(entries)]) + b"".join(bytes([position]) + label.encode("utf-8") + b"\0"
                                           for position, label in entries)


def make_swf(abc, catalog):
    flags = 0x29  # AS3, GPU hint and network sandbox
    links = [(0, "Lab"), (7, "LabData"), (8, "LabGlyphFont"), (11, "LabCffFont")]
    symbols = struct.pack("<H", len(links)) + b"".join(struct.pack("<H", asset_id) +
        b"studio.lab." + name.encode("ascii") + b"\0" for asset_id, name in links)
    records = tag(69, struct.pack("<I", flags)) + tag(9, bytes((11, 20, 35))) + authored_animation()
    records += authored_static_text()
    records += tag(91, struct.pack("<HB", 11, 4) + b"Studio Lab CFF\0" + (HERE / "StudioLabCff.otf").read_bytes())
    records += tag(87, struct.pack("<HI", 7, 0) + catalog)
    records += abc_tag(abc)
    scenes = scene_table([(0, "Ouverture"), (3, "Suite"), (6, "Conclusion")])
    labels = {0: "départ", 2: "repère", 3: "repère", 5: "pause", 7: "fin"}
    # AMF3 anonymous dynamic object with a string and an integer.
    metadata = b"\x0A\x0B\x01\x0Fcaption\x06\x11Timeline\x0Fversion\x04\x01\x01"
    records += tag(76, symbols) + tag(86, scenes + scene_table(list(labels.items())))
    records += place(6, 1, 448, 290, b"nativeTimeline", metadata)
    records += place(10, 2, WIDTH + 10, 0, b"authoredTextFixture")
    for frame in range(8):
        if frame in labels:
            records += tag(43, labels[frame].encode("utf-8") + b"\0")
        records += tag(1)
    return wrap_swf(records, 8)


def abc_tag(abc):
    return tag(82, struct.pack("<I", 0) + b"studio.lab\0" + abc)


def wrap_swf(records, frames=1):
    body = rect(WIDTH * 20, HEIGHT * 20) + struct.pack("<HH", FPS * 256, frames) + records + tag(0)
    return b"CWS" + bytes([43]) + struct.pack("<I", len(body) + 8) + zlib.compress(body, 9)


def sdk_blocks(swc):
    with ZipFile(swc) as archive:
        yield from abc_blocks(archive.read("library.swf"))


def abc_blocks(data):
    if data[:3] == b"CWS":
        data = data[:8] + zlib.decompress(data[8:])
    elif data[:3] != b"FWS":
        raise ValueError("Unsupported SDK library compression")
    width = data[8] >> 3
    cursor = 8 + (5 + 4 * width + 7) // 8 + 4
    while cursor < len(data):
        key, = struct.unpack_from("<H", data, cursor)
        cursor += 2
        size = key & 63
        if size == 63:
            size, = struct.unpack_from("<I", data, cursor)
            cursor += 4
        if key >> 6 == 82:
            yield data[data.index(b"\0", cursor + 4) + 1:cursor + size]
        cursor += size


def checked(args):
    result = subprocess.run([str(arg) for arg in args], check=True, capture_output=True)
    return result.stdout.replace(b"\r\n", b"\n")


def extend_fixture_pools(abc):
    """ASC emits doubles for large uint literals. Append real uint and namespace
    entries without renumbering any existing references in the compiled ABC."""
    if abc[2:4] != b"\x2e\x00":
        raise ValueError("The fixture compiler must emit ABC 46")
    data = bytearray(abc)
    pos = 4

    def read():
        nonlocal pos
        value = 0
        for offset in range(0, 35, 7):
            byte = data[pos]
            pos += 1
            value |= (byte & 127) << offset
            if byte < 128:
                return value
        raise ValueError("Malformed ABC fixture pool entry")

    def extend(skip, payload):
        nonlocal pos
        start = pos
        count = max(1, read())
        entries = pos
        for _ in range(count - 1):
            skip()
        prefix = opcode_checks.u30(count + 1)
        data[pos:pos] = payload
        data[start:entries] = prefix
        pos += len(payload) + len(prefix) - (entries - start)
        return count

    def skip_string():
        nonlocal pos
        length = read()
        pos += length

    for _ in range(read() - 1):
        read()
    unsigned = extend(read, opcode_checks.u30(0xfedcba98))
    doubles = max(0, read() - 1)
    pos += doubles * 8
    uri = b"urn:studio:measure"
    string = extend(skip_string, opcode_checks.u30(len(uri)) + uri)
    namespace = extend(lambda: (read(), read()), b"\x08" + opcode_checks.u30(string))
    return bytes(data), {"unsignedLiteral": unsigned, "namespaceLiteral": namespace}


def add_opcode_fixtures(cli, work, abc):
    abc, constants = extend_fixture_pools(abc)
    sections = re.split(r"^\[([a-z0-9-]+) ([\w.]+)\][ \t]*$", (HERE / "Opcodes.pcode").read_text("utf-8"), flags=re.M)
    if len(sections) < 4 or sections[0].strip():
        raise ValueError("Invalid bytecode fixture list")
    editable = work / "fixtures.swf"
    editable.write_bytes(wrap_swf(abc_tag(abc)))
    methods = {}
    for row in checked([cli, "abc-list", editable, "0"]).decode().splitlines():
        index, owner, signature, size = row.split("\t")
        name = signature.removeprefix("function ").split("(", 1)[0]
        # ASC leaves initializer names empty. Distinguish the class and instance
        # bodies by their instructions, never by compiler-assigned method IDs.
        if owner and name == f"method_{index}":
            code = checked([cli, "abc-pcode", editable, "0", index]).decode() if size != "-" else ""
            if re.search(r"^L\w+:\s+constructsuper\b", code, re.M):
                name = "iinit"
            elif re.search(r"^L\w+:\s+initproperty\b", code, re.M):
                name = "cinit"
        methods[f"{owner}.{name}" if owner else f"script.{name}"] = index
        if owner == "studio.lab.Lab":
            methods[name] = index

    script = checked([cli, "abc-pcode", editable, "0", methods["script.script_0"]]).decode()
    class_indices = {name: index for index, name in re.findall(r"^L\w+:\s+initproperty (\d+)\s+; (\S+)", script, re.M)}
    pcode = work / "fixture.pcode"
    exercised = {}
    for scenario, method, body in zip(sections[1::3], sections[2::3], sections[3::3], strict=True):
        baseline = checked([cli, "abc-pcode", editable, "0", methods[method]]).decode()
        patch = baseline
        if body.strip() != ".compiled":
            # Use ASC's actual pool indices, which change when other probes are edited.
            def operand(match):
                if match[1] in constants:
                    return str(constants[match[1]])
                keys = set(re.findall(r"^L\w+:\s+" + match[1] + r" (\d+)\b", baseline, re.M))
                if len(keys) != 1:
                    raise ValueError(f"Expected one {match[1]} operand in {method}, found {keys}")
                return keys.pop()

            body = re.sub(r"@class\(([^)]+)\)", lambda match: class_indices[match[1]], body)
            body = re.sub(r"@method\(([^)]+)\)", lambda match: methods[match[1]], body)
            body = re.sub(r"@(\w+)", operand, body)
            frame = [line for line in baseline.splitlines() if line.startswith((".locals ", ".scope "))]
            if len(frame) != 2 or not body.strip().startswith(".stack "):
                raise ValueError(f"Incorrect method frame for {method}")
            pcode.write_text("\n".join(frame) + "\n" + body.strip() + "\n", encoding="utf-8")
            edited = work / "edited.swf"
            checked([cli, "abc-edit", editable, "0", methods[method], pcode, edited])
            edited.replace(editable)
            patch = checked([cli, "abc-pcode", editable, "0", methods[method]]).decode()
        for opcode in re.findall(r"^L[0-9a-fA-F]+:\s+(\w+)", patch, re.M):
            exercised.setdefault(opcode, set()).add(scenario)
    class_source = checked([cli, "abc-class", editable, "0", "0"]).decode()
    current_method = ""
    for line in class_source.splitlines():
        if line.startswith("        ") and "function " in line and len(line) - len(line.lstrip()) == 8:
            current_method = line.strip()
        if 'throw new Error("Corps AVM2 non reconstruit.")' in line:
            raise ValueError(f"The Lab class contains an unreconstructed method in the Scripts view: {current_method}")
    for method in sections[2::3]:
        if "." in method:  # Other classes are not part of the Lab source listing.
            continue
        signature = rf"^        private function {re.escape(method)}\([^\n]*\n        \{{\n"
        reconstructed = re.search(signature + r"(.*?)^        \}", class_source, re.M | re.S)
        if not reconstructed:
            raise ValueError(f"{method} could not be reconstructed in the Scripts view")
    abc, = abc_blocks(editable.read_bytes())
    return abc, exercised


def opcode_index(table, exercised, checks):
    lines = []
    emitted = {row[1] for row in (line.split("\t") for line in table.decode().splitlines()) if int(row[2])}
    if emitted != exercised.keys():
        raise ValueError(f"Mismatch between emitted and targeted opcodes: {sorted(emitted ^ exercised.keys())}")
    for line in table.decode().splitlines():
        opcode = line.split("\t")[1]
        lines.append(line + "\t" + ",".join(sorted(exercised.get(opcode, ()))) + "\t" + checks[opcode])
    return ("\n".join(lines) + "\n").encode()


def build(cli, tools, output):
    swc = tools / "playerglobal.swc"
    catalog = checked([cli, "as3-api", swc])
    if b"T\tflash.display3D.Context3D\n" not in catalog or b"T\tflash.net.Socket\n" not in catalog:
        raise ValueError("The SDK API inventory is incomplete")
    java = shutil.which("java")
    if not java:
        raise ValueError("Java is required to run asc.jar")
    with tempfile.TemporaryDirectory(prefix="avm2-lab-", dir=output.parent) as temp:
        work = Path(temp)
        for source in HERE.glob("*.as"):
            shutil.copyfile(source, work / source.name)
        args = [java, "-jar", tools / "asc.jar", "-AS3", "-strict", "-md"]
        for index, content in enumerate(sdk_blocks(swc)):
            lib = f"lib{index}.abc"
            (work / lib).write_bytes(content)
            args.extend(["-import", lib])
        completed = subprocess.run([str(arg) for arg in args + ["Lab.as"]], cwd=work, capture_output=True)
        abc_path = work / "Lab.abc"
        if completed.returncode or not abc_path.is_file():
            raise RuntimeError((completed.stdout + completed.stderr).decode("utf-8", "replace"))
        abc, exercised = add_opcode_fixtures(cli, work, abc_path.read_bytes())
        inventory = work / "inventory.swf"
        inventory.write_bytes(make_swf(abc, b""))
        opcodes = checked([cli, "abc-opcodes", inventory])
        if b"\tcallproperty\t0\t" in opcodes or b"\treturnvoid\t0\t" in opcodes:
            raise ValueError("No useful AVM2 instructions were observed in the showcase")
        checks = opcode_checks.validate(cli, work, opcodes, lambda code: wrap_swf(abc_tag(code)), abc_blocks)
        output.write_bytes(make_swf(abc, catalog + b"OPCODES\n" + opcode_index(opcodes, exercised, checks)))
    names = [line for line in catalog.splitlines() if line.startswith(b"T\t")]
    members = [line for line in catalog.splitlines() if line.startswith(b"M\t")]
    emitted = sum(int(line.split(b"\t")[2]) > 0 for line in opcodes.splitlines())
    print(f"{output} | {len(names)} API types | {len(members)} API members | "
          f"{len(checks)} codec checks | {emitted} emitted AVM2 instructions | {len(exercised)} targeted opcodes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--flash-tool", type=Path, default=ROOT / "artifacts/bin/x64/Release/FlashTool/FlashTool.exe")
    parser.add_argument("--tools", type=Path, default=ROOT / "artifacts/bin/x64/Release/FlashStudio/tools/as3")
    parser.add_argument("--output", type=Path, default=HERE / "FlashStudio-Lab.swf")
    options = parser.parse_args()
    options.output.resolve().parent.mkdir(parents=True, exist_ok=True)
    build(options.flash_tool.resolve(), options.tools.resolve(), options.output.resolve())
