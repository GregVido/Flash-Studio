"""Generate small SWFs and exercise the native CLI with Python's standard library."""

import argparse
import base64
from hashlib import sha256
import json
import lzma
from pathlib import Path
from runpy import run_path
import shutil
import struct
import subprocess
import tempfile
from urllib.parse import unquote
import wave
import xml.etree.ElementTree as etree
import zlib


WEB_BUNDLE = Path("__flashstudio/movies/00001")


def bits(*fields):
    value = "".join(format(number & ((1 << size) - 1), f"0{size}b") for number, size in fields)
    value += "0" * (-len(value) % 8)
    return int(value, 2).to_bytes(len(value) // 8, "big")


def rectangle(right, bottom):
    return bits((15, 5), (0, 15), (right, 15), (0, 15), (bottom, 15))


def tag(code, payload=b""):
    key = (code << 6) | min(len(payload), 63)
    header = struct.pack("<H", key)
    if len(payload) >= 63:
        header += struct.pack("<I", len(payload))
    return header + payload


def shape(character=10, gradient=False, texture=None, repeat=False, smooth=True, transparent=False):
    records = [(1, 4), (0, 4), (2, 6), (1, 1)]
    for vertical, move in [(0, 880), (1, 880), (0, -880), (1, -880)]:
        records.extend([(1, 1), (1, 1), (9, 4), (0, 1), (vertical, 1), (move, 11)])
    records.append((0, 6))
    payload = struct.pack("<H", character) + rectangle(880, 880)
    if texture is not None:
        matrix = bits((1, 1), (24, 5), (20 * 65536, 24), (20 * 65536, 24), (0, 1), (0, 5)) if repeat else b"\0"
        fill_type = (0x40 if repeat else 0x41) + (0 if smooth else 2)
        payload += bytes([1, fill_type]) + struct.pack("<H", texture) + matrix + b"\0"
    elif gradient:
        payload += bytes([1, 0x10, 0, 2, 0, 255, 186, 114, 255, 64, 128, 255, 0])
    elif transparent:
        payload += bytes([1, 0, 255, 186, 114, 0, 0])
    else:
        payload += bytes([1, 0, 255, 186, 114, 0])
    payload += bits(*records)
    return tag(32 if transparent else 2, payload)


def bitmap_pair(character, gap=0, smooth=False):
    # Two 2 x 1 pixel tiles. Each rectangle has its own bitmap fill.
    styles = b""
    records = [(2, 4), (0, 4)]
    for index, x in enumerate([0, 40 + gap]):
        matrix = bits((1, 1), (24, 5), (20 * 65536, 24), (20 * 65536, 24), (0, 1), (8, 5), (x, 8), (0, 8))
        styles += struct.pack("<BH", 0x41 if smooth else 0x43, [9, 23][index]) + matrix
        records.extend([(3, 6), (8, 5), (x, 8), (0, 8), (index + 1, 2)])
        for vertical, distance in ((0, 40), (1, 20), (0, -40), (1, -20)):
            records.extend([(1, 1), (1, 1), (6, 4), (0, 1), (vertical, 1), (distance, 8)])
    records.append((0, 6))
    return tag(2, struct.pack("<H", character) + rectangle(80 + gap, 20) + b"\x02" + styles + b"\0" + bits(*records))


def shape_with_shared_fill_edge(character, texture, far_fill=2):
    matrix = bits((1, 1), (24, 5), (20 * 65536, 24), (20 * 65536, 24), (0, 1), (0, 5))
    fill = b"\x40" + struct.pack("<H", texture) + matrix
    records = [(2, 4), (0, 4), (2, 6), (1, 2)]

    def line(vertical, distance):
        records.extend([(1, 1), (1, 1), (9, 4), (0, 1), (vertical, 1), (distance, 11)])

    line(0, 441)
    records.extend([(4, 6), (far_fill, 2)])  # The seam separates two equivalent fills.
    line(1, 880)
    records.extend([(4, 6), (0, 2)])
    line(0, -441)
    line(1, -880)
    records.extend([(3, 6), (10, 5), (441, 10), (0, 10), (far_fill, 2)])
    line(0, 439)
    line(1, 880)
    line(0, -439)
    records.append((0, 6))
    styles = fill + (b"\x00\x00\x10\x20" if far_fill == 3 else b"") + fill
    return tag(2, struct.pack("<H", character) + rectangle(880, 880) + bytes([far_fill]) + styles + b"\0" + bits(*records))


def demo_body():
    avm1_push = b"\x00Bonjour, SWF Nova !\x00"
    avm1 = bytes([0x96]) + struct.pack("<H", len(avm1_push)) + avm1_push + b"\x26\x00"

    abc = struct.pack("<HH", 16, 46)
    abc += b"\x00\x00\x00\x02\x04demo\x00\x00\x00"
    abc += b"\x01\x00\x00\x01\x00\x00\x00\x00"
    abc += b"\x01\x00\x01\x01\x00\x00\x03\x24\x2a\x48\x00\x00"
    sprite = struct.pack("<HH", 7, 1) + tag(87, struct.pack("<HI", 8, 0) + b"contenu") + tag(0)
    bitmap = struct.pack("<HBHH", 9, 5, 2, 1) + zlib.compress(bytes([255, 240, 100, 60, 128, 0, 0, 128]))
    pcm = struct.pack("<HBI", 11, 0x32, 2) + b"\x83\x13\x00\x00"

    return (
        rectangle(12800, 7200) + struct.pack("<HH", 24 * 256, 1) +
        tag(69, b"\x08\x00\x00\x00") + tag(9, b"\x19\x1c\x22") +
        shape() + tag(12, avm1) + tag(39, sprite) + tag(36, bitmap) +
        tag(82, b"\x00\x00\x00\x00Demo\x00" + abc) + tag(14, pcm) +
        tag(77, b"<metadata>SWF Nova</metadata>\x00") +
        shape(character=17, texture=9) +
        tag(26, struct.pack("<BHHB", 6, 1, 10, 0)) + tag(26, struct.pack("<BHHB", 6, 2, 9, 0)) +
        tag(26, struct.pack("<BHHB", 6, 3, 17, 0)) + tag(1) + tag(0)
    )


def swf(signature, body, stored):
    return signature + bytes([15]) + struct.pack("<I", len(body) + 8) + stored


def animated_sprite(rate=2 * 256):
    frames = tag(26, struct.pack("<BHHB", 6, 1, 10, 0)) + tag(1)
    for index in range(1, 12):
        matrix = bits((0, 1), (0, 1), (13, 5), (index * 320, 13), (0, 13))
        frames += tag(26, struct.pack("<BH", 5, 1) + matrix) + tag(1)
    sprite = tag(39, struct.pack("<HH", 7, 12) + frames + tag(0))
    stage = tag(26, struct.pack("<BHHB", 6, 1, 7, 0)) + tag(1) + tag(0)
    body = rectangle(12800, 7200) + struct.pack("<HH", rate, 1) + shape() + sprite + stage
    return swf(b"FWS", body, body)


def morph_shape(character, version2):
    def edges(size, styled):
        records = [(int(styled), 4), (0, 4)]
        if styled:
            records.extend([(2, 6), (1, 1)])
        for vertical, move in [(0, size), (1, size), (0, -size), (1, -size)]:
            records.extend([(1, 1), (1, 1), (9, 4), (0, 1), (vertical, 1), (move, 11)])
        return bits(*records, (0, 6))

    bounds = rectangle(440, 440) + rectangle(880, 880)
    start = bytes([1, 0, 255, 0, 0, 255, 0, 0, 255, 255, 0]) + edges(440, True)
    extended = bounds + b"\0" if version2 else b""
    return tag(84 if version2 else 46, struct.pack("<H", character) + bounds + extended
               + struct.pack("<I", len(start)) + start + edges(880, False))


def check(exe, folder, asc=None):
    folder.mkdir(parents=True, exist_ok=True)

    def run(*args, ok=True):
        result = subprocess.run([exe, "--owner", *args], capture_output=True, text=True, encoding="utf-8", timeout=15)
        assert (result.returncode == 0) == ok, (args, result.returncode, result.stderr)
        return result.stdout

    def recompile(text, name):
        if not asc:
            return
        sandbox = folder / name
        sandbox.mkdir(exist_ok=True)
        source_file = sandbox / "Probe.as"
        source_file.write_text(text, encoding="utf-8")
        binary = sandbox / "Probe.abc"
        binary.unlink(missing_ok=True)
        parent = sandbox / "Base.as"
        parent.write_text("package library { public class Base {} }\n", encoding="utf-8")
        dependency = sandbox / "Base.abc"
        dependency.unlink(missing_ok=True)
        compile_as = ["java", "-jar", asc / "asc.jar", "-AS3", "-strict", "-import", asc / "builtin.abc"]
        setup = subprocess.run([*compile_as, parent.name], cwd=sandbox, capture_output=True, timeout=30)
        assert setup.returncode == 0 and dependency.is_file(), (setup.stdout, setup.stderr)
        result = subprocess.run([*compile_as, "-import", dependency.name, source_file.name],
                                cwd=sandbox, capture_output=True, timeout=30)
        assert result.returncode == 0 and binary.is_file(), (result.stdout, result.stderr)

    body = demo_body()
    plain = swf(b"FWS", body, body)
    lzma_file = lzma.compress(body, format=lzma.FORMAT_ALONE)
    compressed = zlib.compress(body)
    cases = {
        "Démo": plain,
        "zlib": swf(b"CWS", body, compressed),
        "LZMA": swf(b"ZWS", body, struct.pack("<I", len(lzma_file) - 13) + lzma_file[:5] + lzma_file[13:]),
        "LZMA-props": swf(b"ZWS", body, struct.pack("<I", len(lzma_file) - 8) + lzma_file[:5] + lzma_file[13:]),
        "zlib-stocké": swf(b"CWS", body, zlib.compress(body, level=0)),
    }
    unpacked = folder / "normalisé.swf"
    for name, content in cases.items():
        path = folder / f"{name}.swf"
        path.write_bytes(content)
        assert "640 × 360" in run("info", path)
        tags = run("list", path)
        assert "5\t87\tDefineBinaryData\t13\t4" in tags
        run("unpack", path, unpacked)
        assert unpacked.read_bytes() == plain

    path = folder / "Démo.swf"
    # Piped text is never an ownership declaration. Even an extraction must not replace its input.
    protected = folder / "blocked"
    for args in (["compress", path, protected], ["export-html5", path, protected],
                 ["export-html5-classes", path, protected], ["export-html5-workspace", folder, protected],
                 ["raw", path, "5", path], ["replace-tag", path, "5", path, protected]):
        for flags in ([], ["--read-only"]):
            result = subprocess.run([exe, *flags, *args], input=b"yes\n", capture_output=True, timeout=5)
            assert result.returncode == 3 and b"Read-only" in result.stderr, (args, result.stderr)
            assert not protected.exists() and path.read_bytes() == plain
    assert subprocess.run([exe, "--read-only", "list", path], capture_output=True).returncode == 0
    assert subprocess.run([exe, "--read-only", "--owner", "list", path], capture_output=True).returncode == 2

    animation = folder / "Sprite de test.swf"
    animation.write_bytes(animated_sprite())
    first_frame = folder / "sprite-01.svg"
    last_frame = folder / "sprite-12.svg"
    run("sprite-frame", animation, "1", "1", first_frame)
    run("sprite-frame", animation, "1", "12", last_frame)
    assert 'matrix(1 0 0 1 0 0)' in first_frame.read_text(encoding="utf-8")
    assert 'matrix(1 0 0 1 3520 0)' in last_frame.read_text(encoding="utf-8")
    run("sprite-frame", animation, "1", "13", last_frame, ok=False)

    # Each standalone button state is a separate column, including the hit area.
    # A shape shared by all four states must keep its per-state placement.
    for version in (7, 34):
        records = b""
        for state in range(4):
            matrix = bits((0, 1), (0, 1), (13, 5), (state * 320, 13), (0, 13))
            records += struct.pack("<BHH", 1 << state, 12 if state == 3 else 10, 1) + matrix
            if version == 34:
                records += b"\0"
        button = struct.pack("<H", 11) + (b"\0\0\0" if version == 34 else b"") + records + b"\0"
        button_body = rectangle(12800, 7200) + struct.pack("<HH", 24 * 256, 1)
        button_body += shape() + shape(12, transparent=True) + tag(version, button) + tag(1) + tag(0)
        source = folder / f"button-{version}.swf"
        source.write_bytes(swf(b"FWS", button_body, button_body))
        svg = folder / "button-state.svg"
        for state in range(4):
            run("sprite-frame", source, "2", str(state + 1), svg)
            text = svg.read_text(encoding="utf-8")
            assert f"matrix(1 0 0 1 {state * 320} 0)" in text
            assert ("#ff8b3d" in text.lower()) == (state == 3)
            assert 'fill-opacity="0"' not in text
        run("sprite-frame", source, "2", "5", svg, ok=False)

    web = folder / "html5-sprite"
    run("export-html5", animation, web)
    assert list(web.rglob("*.html")) == [web / animation.with_suffix(".html").name]
    assert not (web / "export-html5.log").exists()
    scene = json.loads((web / WEB_BUNDLE / "scene.json").read_text(encoding="utf-8"))
    assert scene["fps"] == 2 and scene["viewBox"] == [0, 0, 12800, 7200]
    assert scene["clips"]["0"]["frames"][0][0][0][1] == 7
    frames = scene["clips"]["7"]["frames"]
    assert len(frames) == 12 and frames[11][0][0][2] == [1, 0, 0, 1, 3520, 0]
    assert (web / WEB_BUNDLE / scene["assets"]["10"]["url"]).is_file()
    assert scene["assets"]["10"]["solidColor"] == 0xffba72
    commands, color, alpha = scene["assets"]["10"]["paths"][0]
    assert commands.startswith("M") and (color, alpha) == (0xffba72, 255)
    original = (web / WEB_BUNDLE / "scene.json").read_bytes()
    refused = subprocess.run([exe, "--owner", "export-html5", animation, web], capture_output=True,
                             text=True, encoding="utf-8", timeout=15)
    assert refused.returncode == 1 and "Journal d’export : " in refused.stderr
    fallback = Path(refused.stderr.rsplit("Journal d’export : ", 1)[1].strip()).resolve()
    assert fallback.parent == Path(tempfile.gettempdir()).resolve()
    assert fallback.name.startswith("SWFNova-export-html5-") and fallback.suffix == ".log"
    assert "Préparer le dossier de sortie" in fallback.read_text("utf-8")
    fallback.unlink()
    assert not (web / "export-html5.log").exists()
    assert (web / WEB_BUNDLE / "scene.json").read_bytes() == original

    morph = folder / "Morph.swf"
    body = rectangle(4400, 2200) + struct.pack("<HH", 24 * 256, 2)
    body += morph_shape(10, False) + morph_shape(11, True)
    body += tag(36, struct.pack("<HBHH", 182, 5, 1, 1) + zlib.compress(bytes([255, 255, 0, 0])))
    body += tag(26, struct.pack("<BHH", 2, 1, 10)) + tag(26, struct.pack("<BHH", 2, 2, 11))
    body += tag(70, struct.pack("<BBHHB", 6, 16, 3, 182, 0)) + tag(1)
    body += tag(26, struct.pack("<BHH", 17, 1, 32768)) + tag(26, struct.pack("<BHH", 17, 2, 65535)) + tag(1) + tag(0)
    morph.write_bytes(swf(b"FWS", body, body))
    web_morph = folder / "html5-morph"
    run("export-html5", morph, web_morph)
    scene = json.loads((web_morph / WEB_BUNDLE / "scene.json").read_text("utf-8"))
    assert [row[1] for row in scene["clips"]["0"]["frames"][0][0]] == [10, 11, 182]
    updated = scene["clips"]["0"]["frames"][1][0]
    assert [row[11] for row in updated] == [32768, 65535]
    for key, side, color in [("10@32768", 660, "#7F0080"), ("11@65535", 880, "#0000FF")]:
        asset = scene["assets"][key]
        root = etree.parse(web_morph / WEB_BUNDLE / asset["url"]).getroot()
        assert asset["bounds"] == [0, 0, side, side]
        assert root.find("{*}path").get("fill") == color

    web_folder = folder / "site-source"
    web_root = web_folder / "htdocs"
    (web_root / "data" / "motion").mkdir(parents=True)
    (web_root / "data" / "icons" / "7").mkdir(parents=True)
    (web_root / "gallery").mkdir()
    deployed = web_root / "gallery" / "showcase.swf"
    deployed.write_bytes(animation.read_bytes())
    (web_root / "data" / "motion" / "asset.swf").write_bytes(animation.read_bytes())
    (web_root / "data" / "icons" / "7" / "étoile & #.swf").write_bytes(animation.read_bytes())
    (web_folder / "app.js").write_text(
        'app.get("/gallery/app.swf", (req, res) => {\n'
        f'  res.sendFile(path.join({json.dumps(str(deployed))}));\n'
        '});\napp.listen(config.webServerPort);\n', encoding="utf-8")
    (web_root / "params.xml").write_text("<config/>", encoding="utf-8")
    (web_folder / "config.json").write_text('{"webServerPort":36000,"secret":"must stay private"}', encoding="utf-8")
    network = {"backendPort": 36000, "sockets": {"localhost:9000": "ws://localhost:9000/"},
               "parameters": {"preview": "true"}, "lazyAssetPaths": ["/data/motion/"]}
    (web_folder / "flashstudio-network.json").write_text(json.dumps(network), encoding="utf-8")
    routes = {"/gallery/app.swf": {"/data/motion/asset.swf": "/data/icons/7/étoile & #.swf"}}
    (web_folder / "flashstudio-movie-routes.json").write_text(json.dumps(routes), encoding="utf-8")
    web_batch = folder / "html5-workspace"
    run("export-html5-workspace", web_folder, web_batch)
    assert not list(web_batch.rglob("*.wasm"))
    web_index = json.loads((web_batch / "__flashstudio" / "catalog.json").read_text("utf-8"))
    assert web_index["entry"] == web_index["movies"]["/gallery/app.swf"] == "/htdocs/gallery/showcase.html"
    assert web_index["movies"]["/gallery/showcase.swf"] == web_index["entry"]
    assert set(file.relative_to(web_batch).as_posix() for file in web_batch.rglob("*.html")) == {
        "htdocs/gallery/showcase.html", "htdocs/data/motion/asset.html", "htdocs/data/icons/7/étoile & #.html"}
    shared_shapes = set()
    for url, page in web_index["movies"].items():
        player = web_batch / unquote(page.lstrip("/"))
        markup = player.read_text("utf-8")
        assert 'preserveAspectRatio="xMidYMid meet"' in markup and 'background:white' in markup
        assert "__flashstudio/stage.js" in markup and "<button" not in markup and 'rel="stylesheet"' not in markup
        bundle = web_batch / web_index["packages"][url].lstrip("/")
        scene = json.loads((bundle / "scene.json").read_text("utf-8"))
        assert web_index["packages"][unquote(scene["workspace"]["source"])] == web_index["packages"][url]
        assert scene["workspace"]["sha256"] == sha256(animation.read_bytes()).hexdigest()
        shared_shapes.add((bundle / scene["assets"]["10"]["url"]).resolve())
    assert not any(web_batch.rglob("source.bin")) and not any(web_batch.rglob("sources"))
    assert not any(web_batch.rglob("*.swf")) and not any(web_batch.rglob("stage.css"))
    assert len(shared_shapes) == 1 and next(iter(shared_shapes)).is_file()
    assert (web_batch / "params.xml").is_file() and not (web_batch / "config.json").exists()
    assert json.loads((web_batch / "__flashstudio/movie-routes.json").read_text("utf-8")) == routes
    unpack_movie = run_path(str(web_batch / "serve.py"))["unpack_movie"]
    raw = swf(b"FWS", body, body)
    assert unpack_movie(raw) == raw
    assert unpack_movie(swf(b"CWS", body, zlib.compress(body))) == raw
    lzma_payload = lzma.compress(body, format=lzma.FORMAT_ALONE)
    properties, payload = lzma_payload[:5], lzma_payload[13:]
    assert unpack_movie(swf(b"ZWS", body, struct.pack("<I", len(payload)) + properties + payload)) == raw
    assert sorted(web_folder.rglob("*.swf")) == sorted([
        deployed, web_root / "data" / "motion" / "asset.swf", web_root / "data" / "icons" / "7" / "étoile & #.swf"
    ])
    previous_export = web_root / "test" / "htdocs-html5"
    (previous_export / "__flashstudio").mkdir(parents=True)
    (previous_export / "__flashstudio" / "catalog.json").write_text("{}", encoding="utf-8")
    (previous_export / "old.css").write_text("body {}", encoding="utf-8")
    direct_batch = folder / "html5-direct-htdocs"
    preferred = web_root / "data" / "motion" / "asset.swf"
    run("export-html5-workspace", web_root, direct_batch, preferred)
    direct_index = json.loads((direct_batch / "__flashstudio" / "catalog.json").read_text("utf-8"))
    assert direct_index["entry"] == "/data/motion/asset.html"
    assert direct_index["movies"]["/gallery/app.swf"] == "/gallery/showcase.html"
    assert direct_index["projectMovieRoutes"]
    assert direct_index["movies"]["/data/motion/asset.swf"] == "/data/motion/asset.html"
    assert unquote(direct_index["movies"]["/data/icons/7/étoile & #.swf"]) == "/data/icons/7/étoile & #.html"
    direct_network = json.loads((direct_batch / "__flashstudio" / "network.json").read_text("utf-8"))
    assert direct_network == network
    assert not (direct_batch / "flashstudio-network.json").exists()
    assert (direct_batch / "params.xml").is_file() and not (direct_batch / "test").exists()

    generic_site = folder / "generic-site"
    (generic_site / "ruffle").mkdir(parents=True)
    shutil.copyfile(animation, generic_site / "ruffle" / "fixture.swf")
    shutil.copyfile(animation, generic_site / "same animation.swf")
    (generic_site / "index.html").write_text('<script>const session = "0"; embed({ SESSION: session });</script>',
                                             encoding="utf-8")
    generic_export = folder / "html5-generic-site"
    run("export-html5-workspace", generic_site, generic_export, "--wasm")
    default_network = json.loads((generic_export / "__flashstudio" / "network.json").read_text("utf-8"))
    assert default_network == {"http": {}, "tcp": {}, "sockets": {}}
    assert 'data-backend="wasm"' in (generic_export / "ruffle" / "fixture.html").read_text("utf-8")
    assert (generic_export / "__flashstudio/engine.wasm").read_bytes().startswith(b"\0asm\x01\0\0\0")
    packed = (generic_export / "ruffle/fixture.wasm").read_bytes()
    assert packed.startswith(b"\0asm\x01\0\0\0")
    assert (generic_export / "same animation.wasm").read_bytes() == packed
    assert not list((generic_export / "__flashstudio/movies").rglob("*.js"))
    assert not list((generic_export / "__flashstudio/movies").rglob("scene.json"))
    generic_catalog = json.loads((generic_export / "__flashstudio/catalog.json").read_text("utf-8"))
    for route in ("/ruffle/fixture.swf", "/same animation.swf"):
        assert generic_catalog["sources"][generic_catalog["packages"][route]] == route.replace(" ", "%20")

    mixed_site = folder / "mixed-site"
    mixed_site.mkdir()
    shutil.copyfile(animation, mixed_site / "valid.swf")
    shutil.copyfile(path, mixed_site / "partial.swf")
    damaged = mixed_site / "document endommagé.swf"
    sprite_body = animation.read_bytes()[8:]
    encoded = zlib.compress(sprite_body)
    damaged_swf = swf(b"CWS", sprite_body, encoded[:-1] + bytes([encoded[-1] ^ 1]))
    damaged.write_bytes(damaged_swf)
    run("info", damaged, ok=False)
    truncated = mixed_site / "chronologie tronquée.swf"
    original_header = rectangle(880, 880) + struct.pack("<HH", 24 * 256, 3)
    # Two frames are intact. The next tag announces more bytes than the decoded body contains.
    prefix = original_header + shape() + tag(1) + tag(1)
    truncated_body = prefix + tag(87, b"\x01\x00\x00\x00\x00\x00\x80")[:-1]
    truncated.write_bytes(swf(b"CWS", truncated_body + b"\x00", zlib.compress(truncated_body)))
    broken = mixed_site / "flux illisible.swf"
    broken.write_bytes(swf(b"CWS", sprite_body, encoded[:4]))
    mixed_export = folder / "html5-mixed"
    result = run("export-html5-workspace", mixed_site, mixed_export, ok=False)
    assert "4 SWF exportés, 3 avec des points de portage, 1 échecs" in result
    log = (mixed_export / "export-html5.log").read_text("utf-8")
    assert "[Échec] Ouvrir le SWF · /flux illisible.swf" in log
    assert "[Points de portage] /document endommagé.swf" in log and "Somme de contrôle zlib (Adler-32) incorrecte" in log
    assert "2 images complètes récupérées sur 3 annoncées" in log
    assert "[Points de portage] /partial.swf" in log
    assert "export-html5.log" in (mixed_export / "LISEZ-MOI.txt").read_text("utf-8")
    assert (mixed_export / "valid.html").is_file() and (mixed_export / "partial.html").is_file()
    assert (mixed_export / "document endommagé.html").is_file()
    assert not (mixed_export / "flux illisible.html").exists()
    mixed_index = json.loads((mixed_export / "__flashstudio/catalog.json").read_text("utf-8"))
    assert mixed_index["recoveredSources"] == ["/chronologie tronquée.swf", "/document endommagé.swf"]
    recovered_package = mixed_export / mixed_index["packages"]["/chronologie tronquée.swf"].lstrip("/")
    recovered_scene = json.loads((recovered_package / "scene.json").read_text("utf-8"))
    assert recovered_scene["recoveredSource"] and len(recovered_scene["clips"]["0"]["frames"]) == 2
    original_package = mixed_export / mixed_index["packages"]["/valid.swf"].lstrip("/")
    original_scene = json.loads((original_package / "scene.json").read_text("utf-8"))
    assert "recoveredSource" not in original_scene
    assert json.loads((mixed_export / "__flashstudio/network.json").read_text("utf-8")) == default_network
    assert damaged.read_bytes() == damaged_swf
    single_failure = folder / "html5-damaged"
    explicit_network = {"http": {}, "tcp": {}, "sockets": {}, "backendPort": 8081}
    (mixed_site / "flashstudio-network.json").write_text(json.dumps(explicit_network), encoding="utf-8")
    run("export-html5", broken, single_failure, ok=False)
    single_log = (single_failure / "export-html5.log").read_text("utf-8")
    assert "Export interrompu." in single_log and "[Échec] Ouvrir le SWF" in single_log
    assert json.loads((single_failure / "__flashstudio/network.json").read_text("utf-8")) == explicit_network
    per_movie = {**explicit_network, "backendPort": 8082}
    (mixed_site / "valid.network.json").write_text(json.dumps(per_movie), encoding="utf-8")
    individual_export = folder / "html5-individual-network"
    run("export-html5", mixed_site / "valid.swf", individual_export, "--wasm")
    assert json.loads((individual_export / "__flashstudio/network.json").read_text("utf-8")) == per_movie
    empty_source = folder / "empty-site"
    empty_source.mkdir()
    empty_export = folder / "html5-empty-site"
    run("export-html5-workspace", empty_source, empty_export, ok=False)
    assert json.loads((empty_export / "__flashstudio/network.json").read_text("utf-8")) == default_network

    web_demo = folder / "html5-demo"
    assert "points de portage" in run("export-html5", path, web_demo, ok=False)
    scene = json.loads((web_demo / WEB_BUNDLE / "scene.json").read_text(encoding="utf-8"))
    assert (web_demo / WEB_BUNDLE / scene["audio"]["11"]).is_file()
    assert scene["audioTiming"]["11"] == [5512, 2, 0]
    actions = (web_demo / WEB_BUNDLE / "actions.js").read_text(encoding="utf-8")
    assert 's.push("Bonjour, SWF Nova !");' in actions and "console.log(s.pop());" in actions
    assert (web_demo / "__flashstudio" / "avm1.js").is_file()
    assert not any(web_demo.rglob("*.as")) and not any(web_demo.rglob("source.bin"))
    assert not list(web_demo.rglob("*.swf"))

    def legacy_action(opcode, operands):
        return bytes([opcode]) + struct.pack("<H", len(operands)) + operands

    def legacy_push(*values):
        data = b"".join(b"\0" + value.encode() + b"\0" if isinstance(value, str) else
                        b"\x07" + struct.pack("<i", value) for value in values)
        return legacy_action(0x96, data)

    false_branch = legacy_push(9) + b"\x3e"
    legacy_function = (legacy_push("n") + b"\x1c" + legacy_push(3) + b"\x67" +
                       legacy_action(0x9d, struct.pack("<h", len(false_branch))) +
                       false_branch + legacy_push(4) + b"\x3e\0")
    on_frame = legacy_push("this") + b"\x1c" + legacy_push("Count", 7) + b"\x4f"
    closure = legacy_action(0x9b, b"\0\0\0" + struct.pack("<H", len(on_frame))) + on_frame
    rhs = b"\x17" + legacy_push(1)
    or_else = legacy_push(0) + b"\x4c" + legacy_action(0x9d, struct.pack("<h", len(rhs))) + rhs + b"\x26"
    protected = legacy_push("caught") + b"\x2a"
    handler = legacy_action(0x96, b"\x04\x01") + b"\x26"
    cleanup = legacy_push("finally") + b"\x26"
    attempt = (legacy_action(0x8f, struct.pack("<BHHHB", 7, len(protected), len(handler), len(cleanup), 1)) +
               protected + handler + cleanup)
    with_body = legacy_push("sample") + b"\x1c\x26"
    scoped = (legacy_push("sample", 12, 1) + b"\x43" +
              legacy_action(0x94, struct.pack("<H", len(with_body))) + with_body)
    legacy_actions = (legacy_action(0x9b, b"choose\0\x01\0n\0" + struct.pack("<H", len(legacy_function))) +
                      legacy_function + legacy_push(2, 1, "choose") + b"\x3d\x26" +
                      legacy_push(5, 1, "choose") + b"\x3d\x26" + or_else +
                      legacy_push("this") + b"\x1c" + legacy_push("onEnterFrame") + closure + b"\x4f" +
                      attempt + scoped + legacy_push(3, 5) + b"\x0a\x26\0")
    legacy_movie = folder / "Conditions AVM1.swf"
    envelope = struct.pack("<BIHHIHH", 2, 0, 0, 0, 22050, 16384, 32768)
    legacy_sound = tag(14, struct.pack("<HBI", 11, 0x3e, 2) + b"\0\0\0\0")
    sound_start = tag(15, struct.pack("<HB", 11, 8) + envelope)
    legacy_body = (rectangle(880, 880) + struct.pack("<HH", 24 * 256, 1) +
                   tag(12, legacy_actions) + legacy_sound + sound_start + tag(1) + tag(0))
    legacy_movie.write_bytes(b"FWS\x06" + struct.pack("<I", len(legacy_body) + 8) + legacy_body)
    source = run("decompile", legacy_movie, "0")
    assert "function choose(n)" in source and "if (" in source and "return 9;" in source and "return 4;" in source
    assert "this.onEnterFrame = function()" in source and "this.Count = 7;" in source and "(0 || 1)" in source
    assert "Pile d’expressions incomplète" not in source
    assert "catch (register1)" in source and "finally {" in source and "with (" in source

    # The compiler dispatches switch cases with comparisons against a single register.
    def legacy_branches(*parts):
        code = bytearray()
        labels, branches = {}, []
        for part in parts:
            if isinstance(part, str):
                labels[part] = len(code)
            elif isinstance(part, tuple):
                opcode, target = part
                branches.append((len(code), target))
                code.extend(legacy_action(opcode, b"\0\0"))
            else:
                code.extend(part)
        for offset, target in branches:
            struct.pack_into("<h", code, offset + 3, labels[target] - (offset + 5))
        return bytes(code)

    # Rebuild expression trees rather than removing parentheses from strings.
    def legacy_source(name, actions):
        target = folder / (name + ".swf")
        stream = tag(12, actions)
        data = rectangle(880, 880) + struct.pack("<HH", 24 * 256, 1) + stream + tag(1) + tag(0)
        target.write_bytes(b"FWS\x07" + struct.pack("<I", len(data) + 8) + data)
        return run("decompile", target, "0")

    for op, frame in [(0x8a, b"\x02\0"), (0x8d, b"")]:
        prefix = legacy_push(3) if op == 0x8d else b""
        assignment = legacy_push("loaded") + legacy_push(17) + b"\x1d"
        for count in (1, 2, 3):
            guard = prefix + legacy_action(op, frame + bytes([count]))
            guarded = legacy_source("wait", guard + assignment + legacy_push("loaded") + b"\x1c\x26\0")
            assert "ifFrameLoaded (3) {\n    loaded = 17;\n}\ntrace(loaded);" in guarded, guarded
            assert "partielle" not in guarded, guarded
        # A complete guard must not absorb a following independent write.
        short = prefix + legacy_action(op, frame + b"\x01")
        isolated = legacy_source("wait-independent", short + b"\x07" + assignment + b"\0")
        assert "    stop();\n}\nloaded = 17;" in isolated, isolated

    # Keep the loop's only back edge distinct from a forward jump's destination.
    post_test = legacy_branches((0x99, "live"), legacy_push("n", 99), b"\x1d",
                                "live", legacy_push("n", 4), b"\x1d",
                                "count", legacy_push("n", "n"), b"\x1c\x51\x1d", legacy_push("n"),
                                b"\x1c", legacy_push(0), b"\x67", (0x9d, "count"), b"\0")
    structured = legacy_source("post-test", post_test)
    assert "n = 4;\ndo {\n    n--;\n} while (n > 0);" in structured and "99" not in structured, structured

    # Enumerate and Enumerate2 can unpack a single key without a sentinel loop.
    single = legacy_push("field", 7, 1) + b"\x43"
    extract = b"\x4d\x17\x1d\0"
    direct = legacy_source("single-direct", legacy_push("found") + single + b"\x55" + extract)
    named = legacy_source("single-named", legacy_push("data") + single + b"\x1d" +
                          legacy_push("found", "data") + b"\x46" + extract)
    assert 'for (found in {"field": 7}) {' in direct and "partielle" not in direct, direct
    assert "for (found in data) {" in named and "partielle" not in named, named
    multiple = legacy_push("found", "field", 7, "other", 8, 2) + b"\x43\x55" + extract
    assert "partielle" in legacy_source("multiple-keys", multiple)
    overwritten = legacy_push("data") + single + b"\x1d" + legacy_push("data", 42) + b"\x1d"
    assert "partielle" in legacy_source("new-value", overwritten + legacy_push("found", "data") + b"\x46" + extract)

    expressions = legacy_branches(
        legacy_push(1, 2, 3), b"\x0c\x47\x26",
        legacy_push(1, 2), b"\x47", legacy_push(3), b"\x0c\x26",
        legacy_push(24, 6, 2), b"\x0d\x0d\x26",
        legacy_push("prefix", 1, 2), b"\x47\x47\x26",
        legacy_push("x == y", "z"), b"\x66\x12\x26",
        legacy_push("value"), b"\x1c", legacy_push(0), b"\x48", (0x9d, "else"),
        legacy_push("one"), b"\x26", (0x99, "end"),
        "else", legacy_push("value"), b"\x1c", legacy_push(2), b"\x49", (0x9d, "end"),
        legacy_push("two"), b"\x26", "end", b"\0")
    readable = legacy_source("precedence", expressions)
    for expected in ["trace(1 + 2 * 3);", "trace((1 + 2) * 3);", "trace(24 / (6 / 2));",
                     'trace("prefix" + (1 + 2));', 'trace("x == y" !== "z");',
                     "if (!(value < 0)) {", "} else if (value != 2) {"]:
        assert expected in readable, readable

    paths = legacy_source("legacy-paths", (
        legacy_push("/:score", 10) + b"\x1d" +
        legacy_push("../../panel/:score") + b"\x1c\x26" +
        legacy_push("badge:alpha") + b"\x1c\x26" +
        legacy_push("../", 0) + b"\x22\x26" +
        legacy_push("/world/hero", 1, 23) + b"\x23" +
        legacy_push("", 2) + b"\x22\x26" +
        legacy_push("/not a name", 0) + b"\x22\x26" +
        legacy_push("obj") + b"\x1c" + legacy_push("/:score") + b"\x4e\x26" +
        legacy_push("/bad//path:score") + b"\x1c\x26\0"))
    for expected in ["_root.score = 10;", "trace(_parent._parent.panel.score);", "trace(this.badge.alpha);",
                     "trace(_parent._x);", "_root.world.hero._y = 23;", "trace(this._xscale);",
                     'trace(eval("/not a name")._x);', 'trace(obj["/:score"]);', 'trace(_root["/bad//path:score"]);']:
        assert expected in paths, paths

    literal = '", + complex(1, 2) && {a: 1, b: 2} || "' * 4
    fields = [f"field{n}" for n in range(11)]
    pairs = [part for n, key in enumerate(fields) for part in (key, n)]
    visual = legacy_source("long-lines", (
        legacy_push(*pairs, len(fields)) + b"\x43\x26" +
        legacy_push("last", literal, "first", 3, "display") + b"\x3d\x17" +
        legacy_push(literal) + b"\x26" +
        legacy_push("fragment") + (legacy_push("fragment") + b"\x47") * 15 + b"\x26\0"))
    assert 'trace({\n    "field0": 0,\n    "field1": 1,' in visual and '\n    "field10": 10\n});' in visual, visual
    escaped = json.dumps(literal)
    assert 'display(\n    "first",\n    ' + escaped + ',\n    "last"\n);' in visual, visual
    assert "trace(" + escaped + ");" in visual and '"fragment" +\n    "fragment"' in visual, visual

    nested_choice = legacy_branches(
        legacy_push("flag"), b"\x1c\x12", (0x9d, "second"),
        legacy_push("a"), b"\x1c", (0x99, "test"),
        "second", legacy_push("b"), b"\x1c",
        "test", b"\x12", (0x9d, "no"), legacy_push(10), (0x99, "end"),
        "no", legacy_push(20), "end", b"\x26\0")
    nested_source = legacy_source("nested", nested_choice)
    assert "trace((flag ? a : b) ? 10 : 20);" in nested_source, nested_source

    factory = legacy_push(0, "factory") + b"\x3d" + legacy_push("x")
    updates = legacy_source("updates", (
        legacy_push("counter", "counter") + b"\x1c\x50\x1d" +
        legacy_push("this") + b"\x1c" + legacy_push("alpha", "this") + b"\x1c" +
        legacy_push("alpha") + b"\x4e" + legacy_push(3) + b"\x0b\x4f" +
        legacy_push("x", "x") + b"\x1c" + legacy_push(1) + b"\x47" + legacy_push(2) + b"\x47\x1d" +
        factory + factory + b"\x4e\x50\x4f\0"))
    for expected in ["counter++;", "this.alpha -= 3;", "x = x + 1 + 2;",
                     "factory().x = Number(factory().x) + 1;"]:
        assert expected in updates, updates

    # A constructor may use arbitrary register numbers. An unrecognized
    # initializer must not drop instructions to make a class-shaped result.
    def packaged_source(extra=b"", symbol="Widget", writable=False, retain=False):
        def reg(n):
            return legacy_action(0x96, bytes([4, n]))

        def stored(n):
            return legacy_action(0x87, bytes([n]))

        def closure(body, args=()):
            header = b"\0" + struct.pack("<H", len(args)) + b"".join(v.encode() + b"\0" for v in args)
            return legacy_action(0x9b, header + struct.pack("<H", len(body))) + body

        setter = closure(b"")
        if writable:
            write = (legacy_push("points") + b"\x1c\x26" + legacy_push(0, "this") + b"\x1c" +
                     legacy_push("__get__score") + b"\x52\x3e")
            setter = (reg(5) + legacy_push("__set__score") + closure(write, ("points",)) + b"\x4f" +
                      reg(5) + legacy_push("__set__score") + b"\x4e")

        scope = legacy_push("_global") + b"\x1c"
        key = legacy_push("Widget")
        lookup = scope + key + b"\x4e"
        prototype = lookup + legacy_push("prototype") + b"\x4e"
        init = legacy_branches(
            lookup, (0x9d, "end"),
            scope, key, closure(legacy_push("ready") + b"\x26"), stored(8), b"\x4f",
            lookup, legacy_push("prototype", 0, "MovieClip"), b"\x40", stored(5), b"\x4f",
            reg(5), legacy_push("show"), closure(legacy_push("__get__score" if retain else "register5.show") + b"\x26"), b"\x4f",
            reg(8), legacy_push("count", 7), b"\x4f",
            reg(5), legacy_push("__get__score"), closure(legacy_push(12) + b"\x3e"), b"\x4f",
            setter, reg(5), legacy_push("__get__score"), b"\x4e", legacy_push("score", 3),
            reg(5), legacy_push("addProperty"), b"\x52\x17",
            extra, legacy_push(1), legacy_action(0x96, b"\x02"), prototype,
            legacy_push(3, "ASSetPropFlags"), b"\x3d\x17", "end", b"\0")
        sprite = tag(39, struct.pack("<HH", 1, 1) + tag(1) + tag(0))
        export = tag(56, struct.pack("<HH", 1, 1) + b"__Packages." + symbol.encode() + b"\0")
        data = (rectangle(880, 880) + struct.pack("<HH", 24 * 256, 1) + sprite + export +
                tag(59, b"\x01\0" + init) + tag(1) + tag(0))
        path = folder / "package.swf"
        path.write_bytes(b"FWS\x07" + struct.pack("<I", len(data) + 8) + data)
        return run("decompile", path, "4")

    widget = packaged_source()
    for expected in ["class Widget extends MovieClip {", "static var count = 7;", "function Widget()",
                     "function show()", 'trace("register5.show");', "function get score()"]:
        assert expected in widget, widget
    assert "ASSetPropFlags" not in widget and "var register8" not in widget
    assert "function get score() {\n        return 12;" in widget and "__get__score" not in widget, widget
    mutable = packaged_source(writable=True)
    assert "function set score(points) {\n        trace(points);\n    }" in mutable, mutable
    assert "__get__score" not in mutable and "__set__score" not in mutable, mutable
    retained = packaged_source(retain=True)
    assert "function __get__score()" in retained and 'trace("__get__score");' in retained, retained
    assert 'trace("side effect");' in packaged_source(legacy_push("side effect") + b"\x26")
    assert "var register8" in packaged_source(symbol="Different")

    saved_selector = legacy_action(0x87, b"\x03")
    selector = legacy_action(0x96, b"\x04\x03")
    choose_color = legacy_branches(
        legacy_action(0x96, b"\x04\x02"), saved_selector, legacy_push(1), b"\x66", (0x9d, "one"),
        selector, legacy_push("palette"), b"\x1c", legacy_push("second"), b"\x4e\x66",
        (0x9d, "two"), (0x99, "fallback"),
        "one", legacy_push("one"), b"\x26", (0x99, "join"),
        "two", legacy_push("two"), b"\x26", (0x99, "join"),
        "fallback", legacy_push("fallback"), b"\x26",
        "join", legacy_action(0x96, b"\x04\x01") + legacy_push("choice") + selector + b"\x4f",
    )
    method = legacy_action(0x8e, b"selectColor\0\x01\0\x03\x01\0\x02color\0" +
                           struct.pack("<H", len(choose_color))) + choose_color
    expression_joins = legacy_branches(
        legacy_push("first"), b"\x1c\x4c", (0x9d, "trace"), b"\x17",
        legacy_push("second"), b"\x1c\x4c\x12", (0x9d, "trace"), b"\x17",
        legacy_push("third"), b"\x1c", "trace", b"\x26",
        legacy_push("skipCall"), b"\x1c", (0x9d, "discard"), legacy_push(0, "sideEffect"), b"\x3d",
        "discard", b"\x17",
    )
    bounded_loop = legacy_branches(
        legacy_push("count", 0), b"\x3c",
        "head", legacy_push("count"), b"\x1c", legacy_push(4), b"\x48\x12", (0x9d, "end"),
        legacy_push("count"), b"\x1c", legacy_push(2), b"\x66\x12", (0x9d, "advance"), (0x99, "end"),
        "advance", legacy_push("count", "count"), b"\x1c\x50\x1d", (0x99, "head"),
        "end", b"\0",
    )
    # A branch back to the test must be able to skip the update.
    skipped_step = legacy_branches(
        legacy_push("index", 0), b"\x3c",
        "test", legacy_push("index"), b"\x1c", legacy_push(3), b"\x48\x12", (0x9d, "done"),
        legacy_push("skip"), b"\x1c", (0x9d, "test"),
        legacy_push("index", "index"), b"\x1c\x50\x1d", (0x99, "test"), "done", b"\0")
    skipped = legacy_source("skip-step", skipped_step)
    assert "while (index < 3)" in skipped and "continue;" in skipped and "index++;" in skipped, skipped

    # StoreRegister + Pop can also carry a loop counter.
    reg = legacy_action(0x96, b"\x04\x03")
    store = legacy_action(0x87, b"\x03") + b"\x17"
    countdown = legacy_branches(
        legacy_push(5), store, "test", reg, legacy_push(0), b"\x67\x12", (0x9d, "done"),
        reg, b"\x26", reg, b"\x51", store, (0x99, "test"), "done", b"\0")
    counted = legacy_source("counted", countdown)
    assert "for (var register3 = 5; register3 > 0; register3--) {" in counted, counted
    assert "    trace(register3);" in counted and counted.count("register3--") == 1, counted

    def local_loop(body, parameter="items"):
        signature = b"walk\0\x01\0\x04\0\0\x01" + parameter.encode() + b"\0"
        function = legacy_action(0x8e, signature + struct.pack("<H", len(body))) + body
        return legacy_source("local-loop", function + b"\0")

    private_loop = local_loop(countdown)
    assert "for (var index = 5; index > 0; index--)" in private_loop and "trace(index);" in private_loop
    shadowed = local_loop(countdown, "index")
    assert "function walk(index)" in shadowed and "var index2 = 5" in shadowed, shadowed
    mixed = local_loop(countdown[:-1] + legacy_push("other") + store + b"\0")
    assert "var register3 = 5" in mixed, mixed
    keys = legacy_branches(
        legacy_action(0x96, b"\x04\x01"), b"\x55", "head", legacy_action(0x87, b"\x03"),
        legacy_action(0x96, b"\x02"), b"\x49", (0x9d, "end"), reg, b"\x26", (0x99, "head"),
        "end", legacy_push("register3"), b"\x26\0")
    enumerated = local_loop(keys)
    assert "for (var key in items)" in enumerated and "trace(key);" in enumerated, enumerated
    assert 'trace("register3");' in enumerated

    iterate = legacy_branches(
        "head", legacy_push(0, "nextItem"), b"\x3d", legacy_action(0x87, b"\x04"),
        legacy_action(0x96, b"\x03"), b"\x49", (0x9d, "end"),
        legacy_action(0x96, b"\x04\x04"), b"\x26", (0x99, "head"), "end", b"\0",
    )
    method += legacy_action(0x9b, b"iterate\0\0\0" + struct.pack("<H", len(iterate))) + iterate
    discarded_calls = legacy_branches(
        legacy_push("skipTail"), b"\x1c", (0x9d, "discard"),
        legacy_push(0, "firstCall"), b"\x3d", legacy_push("in between"), b"\x26",
        legacy_push(0, "secondCall"), b"\x3d", "discard", b"\x17\0",
    )
    fixture = folder / "Structures AVM1.swf"
    load = legacy_push("clip chargé") + b"\x26\0"
    clip_events = struct.pack("<HIII", 0, 1, 1, len(load)) + load + struct.pack("<I", 0)
    legacy_structure = (rectangle(880, 880) + struct.pack("<HH", 24 * 256, 1) +
                        tag(12, method + expression_joins + bounded_loop[:-1] + discarded_calls) +
                        tag(39, struct.pack("<HH", 1, 1) + tag(1) + tag(0)) +
                        tag(26, struct.pack("<BHH", 130, 1, 1) + clip_events) + tag(1) + tag(0))
    fixture.write_bytes(b"FWS\x07" + struct.pack("<I", len(legacy_structure) + 8) + legacy_structure)
    structure_source = run("decompile", fixture, "0")
    for expected in ["function selectColor(color)", "var register3 = color;", "switch (register3)",
                     "case 1:", "case palette.second:", "default:", "this.choice = register3;",
                     "for (var count = 0; count < 4; count++) {",
                     "while (true) {\n        var register4 = nextItem();", "break;",
                     "trace(first || second && third);", "    sideEffect();",
                     '    firstCall();\n    trace("in between");\n    secondCall();']:
        assert expected in structure_source, structure_source
    assert "reconstruction partielle" not in structure_source and "Saut →" not in structure_source
    assert "trace(\"clip chargé\");" in run("decompile", fixture, "4")
    assert "Événement du clip · load" in run("disasm", fixture, "4")
    if node := shutil.which("node"):
        subprocess.run([node, "--input-type=module", "-e", """
            import assert from "node:assert/strict";
            import {readFileSync} from "node:fs";
            import {runInNewContext} from "node:vm";
            const trace = [], nextItems = [4, 5];
            const globals = {first:false, second:true, third:true, skipCall:false, skipTail:false, palette:{second:2},
                trace: value => trace.push(value), sideEffect: () => trace.push("side"),
                firstCall: () => trace.push("firstCall"), secondCall: () => trace.push("secondCall"),
                nextItem: () => nextItems.shift()};
            runInNewContext(readFileSync(0, "utf8"), globals);
            assert.equal(globals.count, 2);
            const clip = {};
            for (const color of [1, 2, 3]) {
                globals.selectColor.call(clip, color);
                assert.equal(clip.choice, color);
            }
            globals.iterate();
            assert.deepEqual(trace, [true, "side", "firstCall", "in between", "secondCall", "one", "two", "fallback", 4, 5]);
        """], input=structure_source, encoding="utf-8", check=True, timeout=15)

    web_legacy = folder / "html5-avm1-branches"
    web_legacy_wasm = folder / "html5-avm1-wasm"
    for target, backend in ((web_legacy, "--js"), (web_legacy_wasm, "--wasm")):
        summary = run("export-html5", legacy_movie, target, backend)
        count = sum(item.is_file() for item in target.rglob("*"))
        assert f"{count} fichiers" in summary, summary
        assert (target / "__flashstudio/avm1-browser.js").is_file()
    assert (web_legacy_wasm / "Conditions AVM1.wasm").read_bytes().startswith(b"\0asm\x01\0\0\0")
    assert not list((web_legacy_wasm / WEB_BUNDLE).glob("*.js"))
    assert 'data-backend="wasm"' in next(web_legacy_wasm.glob("*.html")).read_text("utf-8")
    scene = json.loads((web_legacy / WEB_BUNDLE / "scene.json").read_text("utf-8"))
    assert scene["clips"]["0"]["frames"][0][4] == [[11, 0, 0, 1, 0, 0, [[0, 0, 0], [22050, 16384, 32768]]]]
    if node := shutil.which("node"):
        wasm_test = Path(__file__).with_name("web-wasm.mjs")
        subprocess.run([node, wasm_test, web_legacy_wasm], check=True, timeout=15)
        subprocess.run([node, Path(__file__).with_name("web-services.mjs"), web_legacy_wasm], check=True, timeout=15)
        subprocess.run([node, Path(__file__).with_name("web-network-services.mjs"), web_legacy_wasm], check=True, timeout=15)
        subprocess.run([node, Path(__file__).with_name("web-shared-object.mjs"), web_legacy_wasm], check=True, timeout=15)
        script_result = subprocess.run([node, "--input-type=module", "-e", """
            import assert from "node:assert/strict";
            import {pathToFileURL} from "node:url";
            const load = name => import(pathToFileURL(name).href);
            const {createLegacyRuntime} = await load("__flashstudio/avm1.js");
            const {actions} = await load("__flashstudio/movies/00001/actions.js");
            const runtime = createLegacyRuntime({ writeVariable() {}, owner() {} });
            const clip = { started: true, view: {}, variables: Object.create(null), bundle: { scene: {swfVersion: 6} }, namedLayer() {} };
            clip.legacyContext = () => runtime.context(clip);
            const trace = [];
            console.log = value => trace.push(value);
            actions[0](clip);
            assert.deepEqual(trace, [9, 4, 1, "caught", "finally", 12, 8]);
            runtime.tick();
            const api = clip.legacyContext();
            assert.equal(api.variable("COUNT"), 7);
            assert.equal(api.variable("CHOOSE")(5), 4);
            const proto = api.member(api.variable("MovieClip"), "prototype");
            api.setMember(proto, "Increase", function() { this.Count = this.COUNT + 1; });
            api.callMethod(runtime.wrap(clip), "increase", [0], false);
            assert.equal(api.variable("count"), 8);
            api.setMember(runtime.wrap(clip), "ONENTErFRAME", null);
            runtime.tick();
            assert.equal(api.variable("count"), 8);
            api.setMember(runtime.wrap(clip), "onEnterFrame", () => assert.fail("Detached callback"));
            runtime.detach(clip);
            runtime.tick();
            const newer = {...clip, view:{}, variables:Object.create(null), bundle:{scene:{swfVersion:7}}};
            const caseSensitive = runtime.context(newer);
            caseSensitive.assign("Example", 1);
            assert.equal(caseSensitive.variable("example"), undefined);

            const bridge = runtime.movieBridge(newer);
            const external = caseSensitive.variable("flash").external.ExternalInterface;
            const other = runtime.movieBridge({...newer, view: {}, variables: Object.create(null)});
            assert.equal(external.addCallback("scale", {factor: 3}, function (a) { return this.factor * a; }), true);
            assert.equal(bridge.call("scale", 7), 21);
            assert.equal(other.call("scale", 7), null);
            bridge.addCallback("sum", (a, b) => a + b);
            assert.equal(external.call("sum", 9, 4), 13);
            bridge.addCallback("sum", null);
            assert.equal(external.call("sum", 9, 4), null);
            assert.equal(external.call("constructor"), null);

            const {flashEventObjects, flashEventNames} = await load("__flashstudio/events.js");
            const eventFactory = flashEventObjects({associate() {}, current() {}, wrap: (_, value) => value});
            for (const kind of flashEventNames) {
                const original = eventFactory.sample(kind);
                const clone = original.clone();
                assert.notEqual(clone, original, kind);
                assert.equal(clone.type, original.type, kind);
                assert.equal(clone.eventPhase, 2, kind);
                assert.equal(clone.isDefaultPrevented(), false, kind);
            }
            assert.throws(() => eventFactory.construct("SoftKeyboardEvent", ["probe", true, true]), TypeError);
            const soft = eventFactory.construct("SoftKeyboardEvent", ["probe", true, true, bridge, "contentTriggered"]);
            assert.equal(soft.clone().relatedObject, bridge);
            assert.equal(soft.clone().triggerType, "contentTriggered");
            const auth = eventFactory.construct("DRMAuthenticateEvent", ["prompt", false, false, "title", "user", "pass"]);
            assert.equal(auth.clone().usernamePrompt, "user");
            assert.equal(auth.clone().passwordPrompt, "pass");
            const playback = eventFactory.construct("VideoEvent", ["renderState", false, false, "unavailable"]);
            assert.equal(playback.codecInfo, null);
            assert.throws(() => { playback.codecInfo = "modified"; }, TypeError);
            assert.equal("codecInfo" in playback.clone(), false);

            const {ByteArray, mediaAdapters, syncTimelineAudio, SoundTransform} = await load("__flashstudio/media.js");
            {
                // Capture uploads on a context without hardware texture decompression.
                const {createContext} = await load("__flashstudio/stage3d.js");
                let pixels, deleted = 0, ready = 0;
                const gl = {
                    RGBA: 6408, UNSIGNED_BYTE: 5121, TEXTURE_2D: 3553,
                    getExtension: () => null, getParameter: () => 2048, createTexture: () => ({}),
                    bindTexture() {}, texParameteri() {}, pixelStorei() {},
                    texImage2D(...args) { pixels = args.at(-1); },
                    deleteTexture() { ++deleted; },
                };
                const video = Object.assign(new EventTarget(), {videoWidth:160, videoHeight:90, readyState:2});
                const feed = {video};
                const gpu = createContext({getContext: () => gl}, () => {}, view => view,
                    "baseline", {ready() { ++ready; }, stream: source => source === feed ? feed : null});
                const texture = gpu.createTexture(4,4,"compressedAlpha");
                const atf = new ByteArray(Uint8Array.from([
                    0, 65,84,70, 0,0,29, 5,2,2,1, 0,0,16,
                    128,0,0,0,0,0,0,0, 224,7,0,0,0,0,0,0, 0,0,0,0,0,0
                ]));
                assert.throws(() => texture.uploadCompressedTextureFromByteArray(atf,0),RangeError);
                texture.uploadCompressedTextureFromByteArray(atf,1);
                assert.deepEqual([...pixels.slice(0,4)], [0,255,0,128]);
                assert.equal(gpu.totalGPUMemory,64);
                texture.uploadCompressedTextureFromByteArray(atf,1,true);
                texture.dispose();
                await new Promise(resolve => setTimeout(resolve,5));
                assert.equal(ready,0);
                assert.equal(gpu.totalGPUMemory,0);
                const raw = gpu.createTexture(1,1,"bgra");
                const bytes = new ByteArray(Uint8Array.of(7,6,5,4,255));
                raw.uploadFromByteArray(bytes,1);
                assert.deepEqual([...pixels],[4,5,6,255]);
                assert.deepEqual([...bytes.bytes()],[7,6,5,4,255]);
                assert.throws(() => raw.uploadFromByteArray(bytes,2),RangeError);
                const movie = gpu.createVideoTexture();
                movie.attachNetStream(feed);
                movie.attachNetStream(null);
                await Promise.resolve();
                assert.equal(ready,0);
                assert.equal(movie.videoWidth,0);
                movie.attachNetStream(feed);
                await Promise.resolve();
                assert.equal(ready,1);
                assert.equal(movie.videoHeight,90);
                let detached = 0;
                globalThis.document = {createElement: () => new EventTarget()};
                const cameraGpu = createContext({getContext: () => gl}, () => {}, view => view,
                    "baseline", {camera: () => ({attach(element) { element.videoWidth = 640; }, detach() { ++detached; }})});
                const liveTexture = cameraGpu.createVideoTexture();
                liveTexture.attachCamera({});
                assert.equal(liveTexture.videoWidth,640);
                cameraGpu.dispose();
                assert.equal(detached,1);
                delete globalThis.document;
                gpu.dispose();
                assert.equal(deleted,4);
                assert.throws(() => raw.uploadFromByteArray(bytes,0));
            }
            {
                const {shaderRuntime} = await load("__flashstudio/shaders.js");
                const kernels = shaderRuntime({
                    tag: value => value, bytesType: ByteArray, bitmapOf: () => null, dispatcher: () => ({}),
                    complete: () => assert.fail("Cancelled shader completed"), errors: {ArgumentError: RangeError}
                });
                // A PBJ kernel that squares the four lanes of its input parameter.
                const code = Buffer.from("a501000000a4040054657374a1010200000c5f4f7574436f6f726400" +
                    "a1010401000f746f6e6500a1020402000f647374001d0200f301001b00030200f301001b00", "hex");
                assert.throws(() => new kernels.Shader(new ByteArray(code.subarray(0, -1))), RangeError);
                const shader = new kernels.Shader(new ByteArray(code));
                shader.data.tone.value = [1, 0, 0.5, 1];
                const pixels = Array(16).fill(0);
                const job = kernels.job(shader, pixels, 2, 2);
                job.start();
                job.cancel();
                await new Promise(resolve => setTimeout(resolve, 15));
                assert.deepEqual(pixels, Array(16).fill(0));
                kernels.job(shader, pixels, 2, 2).start(true);
                assert.deepEqual(pixels.slice(-4), [1, 0, 0.25, 1]);
            }
            const audioClock = {readyState: 4, currentTime: 2, playbackRate: 1, duration: 10};
            const timeline = {audio: audioClock};
            syncTimelineAudio(timeline, 2.15, false, 200);
            assert.equal(audioClock.currentTime, 2);
            assert(audioClock.playbackRate > 1 && audioClock.playbackRate <= 1.06);
            audioClock.seeking = true;
            syncTimelineAudio(timeline, 1, true, 250);
            assert.equal(audioClock.currentTime, 2);
            audioClock.seeking = false;
            syncTimelineAudio(timeline, 1.05, false, 300);
            assert.equal(audioClock.currentTime, 1.05);
            assert.equal(audioClock.playbackRate, 1);
            audioClock.readyState = 2;
            syncTimelineAudio(timeline, 3, false, 500);
            assert.equal(audioClock.currentTime, 1.05);
            audioClock.readyState = 4;
            syncTimelineAudio(timeline, 3, false, 520);
            assert.equal(audioClock.currentTime, 3);
            globalThis.location = new URL("https://preview.example/");
            const events = [], players = [];
            globalThis.Audio = class extends EventTarget {
                constructor() { super(); players.push(this); this.playCount = 0; }
                play() { ++this.playCount; return Promise.resolve(); }
                pause() {}
                load() {}
                removeAttribute() { this.src = ""; }
                fire(type) { this.dispatchEvent(new Event(type)); }
            };
            const media = mediaAdapters({
                dispatcher: () => ({}), emit: (_view, type) => events.push(type),
                resolve: path => new URL(path, location),
            });
            const radio = media.sound("https://radio.example/live");
            const channel = radio.play();
            const live = players[0];
            assert.equal(players.length, 1);
            assert.equal(live.playCount, 1);
            live.duration = Infinity;
            live.fire("loadedmetadata");
            live.fire("canplay");
            live.fire("waiting");
            live.fire("canplay");
            assert.deepEqual(events, []);
            assert.equal(radio.isBuffering, false);
            channel.stop();
            assert.equal(live.src, "");

            media.sound("/finite.mp3");
            const finite = players[1];
            finite.duration = 10;
            let end = 2;
            finite.buffered = { length: 1, start: () => 0, end: () => end };
            finite.fire("canplay");
            assert.deepEqual(events, []);
            end = 10;
            finite.fire("progress");
            finite.fire("canplaythrough");
            assert.deepEqual(events, ["complete"]);

            const fetched = [], sources = [], automation = [], gains = [];
            globalThis.fetch = async url => {
                fetched.push(url);
                return new Response(new Uint8Array([0]), {headers: {"Content-Length": "1"}});
            };
            const connectable = () => ({ connect: node => node, disconnect() {} });
            globalThis.AudioContext = class {
                currentTime = 4;
                createChannelSplitter() { return connectable(); }
                createChannelMerger() { return connectable(); }
                createGain() {
                    const gain = {value: 1,
                        setValueAtTime(value, time) { automation.push(["set", value, time]); },
                        linearRampToValueAtTime(value, time) { automation.push(["ramp", value, time]); }};
                    gains.push(gain);
                    return {...connectable(), gain};
                }
                createBufferSource() {
                    return {...connectable(), start(...args) { sources.push([this.loop, ...args]); }, stop() {}};
                }
                async decodeAudioData() { return {duration: 2, sampleRate: 48000, length: 96000, numberOfChannels: 1}; }
            };
            const ambience = media.sound("/sounds/ambience.mp3");
            const loopChannel = ambience.play(0, 3);
            await new Promise(resolve => setImmediate(resolve));
            assert.deepEqual(fetched, ["https://preview.example/sounds/ambience.mp3"]);
            assert.deepEqual(sources, [[true, 4, 0, 8]]);
            const swap = new SoundTransform(0.5);
            swap.leftToLeft = swap.rightToRight = 0;
            swap.leftToRight = swap.rightToLeft = 1;
            loopChannel.soundTransform = swap;
            assert.deepEqual(gains.slice(-4).map(gain => gain.value),[0,1,1,0]);
            swap.pan = 0;
            assert.equal(loopChannel.soundTransform.leftToRight,1);
            loopChannel.soundTransform = swap;
            assert.deepEqual(gains.slice(-4).map(gain => gain.value),[1,0,0,1]);
            loopChannel.stop();
            const fade = media.embeddedSound("https://preview.example/sounds/ambience.mp3");
            const faded = fade.play(0, 0, undefined, 0, [[0, 0, 0], [22050, 16384, 32768]]);
            await new Promise(resolve => setImmediate(resolve));
            assert.deepEqual(automation.at(-1), ["ramp", 0.75, 4.5]);
            assert.equal(fetched.length, 1);
            faded.stop();
        """], cwd=web_legacy, capture_output=True, timeout=15)
        assert script_result.returncode == 0, script_result.stderr.decode("utf-8", "replace")

    adpcm_movie = folder / "ADPCM.swf"
    adpcm_stereo = struct.pack("<HBI", 1, 0x1f, 3) + bits(
        (2, 2), (100, 16), (0, 6), (-100, 16), (0, 6), (7, 4), (15, 4), (0, 4), (8, 4))
    adpcm_blocks = struct.pack("<HBI", 2, 0x1a, 4097) + bits(
        (2, 2), (0, 16), (0, 6), (0, 4095 * 4), (4321, 16), (0, 6))
    adpcm_body = (rectangle(880, 880) + struct.pack("<HH", 24 * 256, 1) +
                  tag(14, adpcm_stereo) + tag(14, adpcm_blocks) + tag(1) + tag(0))
    adpcm_movie.write_bytes(swf(b"FWS", adpcm_body, adpcm_body))
    web_audio = folder / "html5-adpcm"
    run("export-html5", adpcm_movie, web_audio)
    scene = json.loads((web_audio / WEB_BUNDLE / "scene.json").read_text("utf-8"))
    assert scene["audioTiming"] == {"1": [44100, 3, 0], "2": [22050, 4097, 0]}
    with wave.open(str(web_audio / WEB_BUNDLE / scene["audio"]["1"]), "rb") as audio:
        assert (audio.getnchannels(), audio.getsampwidth(), audio.getnframes()) == (2, 2, 3)
        assert audio.readframes(3) == struct.pack("<hhhhhh", 100, -100, 111, -111, 113, -113)
    with wave.open(str(web_audio / WEB_BUNDLE / scene["audio"]["2"]), "rb") as audio:
        assert audio.readframes(4097) == b"\0" * (4096 * 2) + struct.pack("<h", 4321)

    bitmap = struct.pack("<HBHH", 9, 5, 2, 1) + zlib.compress(bytes([255, 240, 100, 60] * 2))
    family = b"Tahoma"
    device_font = struct.pack("<HBBB", 15, 0, 0, len(family)) + family + b"\0\0"
    field = struct.pack("<H", 16) + rectangle(880, 880) + b"\x89\x28" + struct.pack("<HH", 15, 180)
    field += struct.pack("<BHHhh", 0, 0, 0, 20, -10) + b"\0Origine\0"
    visual_body = (rectangle(880, 880) + struct.pack("<HH", 24 * 256, 1) +
                   tag(36, bitmap) + tag(75, device_font) + tag(37, field) +
                   shape(texture=9, repeat=True) + shape_with_shared_fill_edge(18, 9) +
                   shape_with_shared_fill_edge(19, 9, 3) +
                   shape(20, texture=9, smooth=False) + shape(21, texture=9) +
                   shape(22, texture=9, repeat=True, smooth=False) +
                   tag(36, struct.pack("<HBHH", 23, 5, 2, 1) + zlib.compress(bytes([255, 0, 80, 160] * 2))) +
                   bitmap_pair(24) + bitmap_pair(25, gap=20) + bitmap_pair(26, smooth=True) + tag(1) + tag(0))
    visual_movie = folder / "Motif et police.swf"
    visual_movie.write_bytes(swf(b"FWS", visual_body, visual_body))
    web_visual = folder / "html5-motif"
    run("export-html5", visual_movie, web_visual)
    visual_scene = json.loads((web_visual / WEB_BUNDLE / "scene.json").read_text("utf-8"))
    assert visual_scene["fonts"]["15"] == {"fontName": "Tahoma", "fontStyle": "regular", "fontType": "device"}
    assert visual_scene["assets"]["16"]["indent"] == 20 and visual_scene["assets"]["16"]["leading"] == -10
    tiled_svg = (web_visual / WEB_BUNDLE / visual_scene["assets"]["10"]["url"]).read_text("utf-8")
    assert 'patternUnits="userSpaceOnUse"' in tiled_svg and tiled_svg.count("<use ") == 1
    for symbol in ("10", "20", "21", "22"):
        svg = (web_visual / WEB_BUNDLE / visual_scene["assets"][symbol]["url"]).read_text("utf-8")
        assert ('image-rendering="pixelated"' in svg) == (symbol in ("20", "22"))
    for symbol in ("24", "25", "26"):
        svg = (web_visual / WEB_BUNDLE / visual_scene["assets"][symbol]["url"]).read_text("utf-8")
        if symbol != "24":
            assert svg.count("<clipPath ") == 2  # Never cover a gap or change a smoothed boundary.
            continue
        assert "<clipPath " not in svg and svg.count("<image ") == 1
        data = base64.b64decode(etree.fromstring(svg)[0].attrib["{http://www.w3.org/1999/xlink}href"].split(",")[1])
        assert struct.unpack_from(">II", data, 16) == (4, 1)
        assert zlib.decompress(data[data.index(b"IDAT") + 4:]) == (
            b"\0" + bytes([240, 100, 60, 255] * 2 + [0, 80, 160, 255] * 2))
    for symbol in ("18", "19"):
        joined_svg = (web_visual / WEB_BUNDLE / visual_scene["assets"][symbol]["url"]).read_text("utf-8")
        outline = etree.fromstring(joined_svg).find("{http://www.w3.org/2000/svg}path")
        assert joined_svg.count("<pattern ") == 1 and joined_svg.count("<path ") == 1
        assert outline.attrib["d"] == "M0 0L441 0L880 0L880 880L441 880L0 880L0 0Z"

    web_effects = folder / "html5-effects"
    effects_movie = folder / "Web effects.swf"
    color_matrix = [1, 0, 0, 0, 64, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0]
    filters = b"\x03\x01" + struct.pack("<IIB", 2 * 65536, 3 * 65536, 16)
    filters += b"\x06" + struct.pack("<20f", *color_matrix)
    filters += b"\x05\x02\x01" + struct.pack("<4f", 3, 0, 1, 2) + b"\x00\x00\x00\x00\x03"
    placement = struct.pack("<BBHHB", 6, 3, 1, 10, 0) + filters + b"\x03"
    samples = b"\x00\x00\x01\x00\x02\x00\x03\x00"
    effects_body = (rectangle(12800, 7200) + struct.pack("<HH", 24 * 256, 1) + shape() +
                    tag(70, placement) + tag(45, b"\x0e\x3e\x04\x00") + tag(19, samples) + tag(1) + tag(0))
    effects_movie.write_bytes(swf(b"FWS", effects_body, effects_body))
    run("export-html5", effects_movie, web_effects)
    clip = json.loads((web_effects / WEB_BUNDLE / "scene.json").read_text(encoding="utf-8"))["clips"]["0"]
    layer = clip["frames"][0][0][0]
    assert layer[9][0] == [1, 2, 3, 2] and abs(layer[9][1][5] - 64 / 255) < 1e-6
    assert layer[9][2] == [5, 2, 1, 3, 0, 3, [2, 1]]
    assert layer[10] == "multiply"
    first, last, wav, offset = clip["streams"][0]
    assert (first, last, offset) == (1, 1, 0)
    with wave.open(str(web_effects / WEB_BUNDLE / wav), "rb") as audio:
        assert audio.getframerate() == 44100 and audio.readframes(4) == samples

    fractional = folder / "Sprite cadence fractionnaire.swf"
    fractional.write_bytes(animated_sprite(6138))
    anim_png = folder / "sprite.apng"
    anim_gif = folder / "sprite.gif"
    anim_svg = folder / "sprite animé.svg"
    for filename in (anim_png, anim_gif, anim_svg):
        run("sprite-animation", fractional, "1", filename)
    run("sprite-animation", fractional, "0", anim_png, ok=False)

    png = anim_png.read_bytes()
    assert png[:8] == b"\x89PNG\r\n\x1a\n"
    png_chunks = []
    offset = 8
    while offset < len(png):
        length, key = struct.unpack_from(">I4s", png, offset)
        payload = png[offset + 8:offset + 8 + length]
        assert zlib.crc32(key + payload) == struct.unpack_from(">I", png, offset + 8 + length)[0]
        png_chunks.append((key, payload))
        offset += length + 12
    assert png_chunks[1] == (b"acTL", struct.pack(">II", 12, 0))
    controls = [struct.unpack(">IIIIIHHBB", payload) for key, payload in png_chunks if key == b"fcTL"]
    assert len(controls) == 12
    assert all(control[1:] == (220, 44, 0, 0, 128, 3069, 0, 0) for control in controls)
    images = [zlib.decompress(payload if key == b"IDAT" else payload[4:])
              for key, payload in png_chunks if key in (b"IDAT", b"fdAT")]
    assert len(images) == 12 and (images[0][4], images[-1][4]) == (255, 0)
    assert (images[0][176 * 4 + 4], images[-1][176 * 4 + 4]) == (0, 255)

    gif = anim_gif.read_bytes()
    assert gif[:10] == b"GIF89a" + struct.pack("<HH", 220, 44) and b"NETSCAPE2.0" in gif
    offset = 13 + (3 * (2 << (gif[10] & 7)) if gif[10] & 128 else 0)
    delays = []
    frames = 0
    while gif[offset] != 0x3B:
        if gif[offset] == 0x21:
            if gif[offset + 1] == 0xF9:
                delays.append(struct.unpack_from("<H", gif, offset + 4)[0])
                assert gif[offset + 3] & 1  # Transparent color is enabled.
            offset += 2
        else:
            assert gif[offset] == 0x2C
            flags = gif[offset + 9]
            offset += 11 + (3 * (2 << (flags & 7)) if flags & 128 else 0)
            frames += 1
        while gif[offset]:
            offset += gif[offset] + 1
        offset += 1
    assert frames == len(delays) == 12 and sum(delays) == 50
    root = etree.parse(anim_svg).getroot()
    svg_ns = "{http://www.w3.org/2000/svg}"
    motion = list(root.iter(svg_ns + "animate"))
    assert len(motion) == 12 and abs(float(motion[0].get("dur")[:-1]) - (12 * 256 / 6138)) < 1e-10
    assert any("3520" in value for group in root.iter(svg_ns + "g") for value in group.attrib.values())
    oversized_apng = folder / "sprite-400.apng"
    oversized_svg = folder / "forme-400.svg"
    run("sprite-animation", animation, "1", oversized_apng, "4")
    assert struct.unpack_from(">II", oversized_apng.read_bytes(), 16) == (880, 176)
    run("image", path, "2", oversized_svg, "4")
    scaled_shape = etree.parse(oversized_svg).getroot()
    assert scaled_shape.get("width") == "176" and scaled_shape.get("height") == "176"
    assert "DefineSprite" in run("inspect", path, "4")
    assert 'trace("Bonjour, SWF Nova !");' in run("decompile", path, "3")
    assert "0000  Push" in run("disasm", path, "3")
    assert "return 42;" in run("decompile", path, "8")
    assert "pushbyte  42" in run("disasm", path, "8")
    assert "function demo():*" in run("abc-list", path, "8")
    assert "1 strictement identiques" in run("abc-audit", path, "8")
    assert '3\tActionScript\tDoAction\t3\t8\ttrace("Bonjour' in run("search", path, "BONJOUR", "--source")
    assert not run("search", path, "BONJOUR", "--source", "--case")
    # Resolve symbols from caret coordinates, not from a global string match.
    def caret(code, snippet, token):
        offset = code.index(snippet) + snippet.index(token)
        return str(code.count("\n", 0, offset) + 1), str(offset - code.rfind("\n", 0, offset))

    root = Path(__file__).resolve().parents[1]
    orbit = root / "examples/web/OrbitHop.swf"
    orbit_code = run("abc-class", orbit, "7", "0")
    output = folder / "renamed.swf"
    field = caret(orbit_code, "var haze:Shape", "haze")
    uses = run("references", orbit, "OrbitHop", *field).splitlines()
    assert len(uses) == 4 and all("this.haze" in use for use in uses)
    for old, new, marker in [
        ("haze", "mist", "var haze:Shape"), ("OrbitHop", "SkyHop", "class OrbitHop"),
        ("caption", "renderLabel", "function caption("), ("arg1", "container", "caption(arg1:"),
        ("local9", "captionField", "var local9:TextField")
    ]:
        pos = caret(orbit_code, marker, old)
        run("rename-symbol", orbit, "OrbitHop", *pos, new, output)
        updated = run("abc-class", output, "7", "0")
        assert marker.replace(old, new) in updated and marker not in updated
        if old == "haze":
            assert updated.count("mist") == 5 and "haze" not in updated
        output.unlink()
    for name in ("dust", "this", "9name", "a.b"):
        run("rename-symbol", orbit, "OrbitHop", *field, name, output, ok=False)
    assert subprocess.run([exe, "--read-only", "rename-symbol", orbit, "OrbitHop", *field, "mist", output],
                          capture_output=True).returncode != 0 and not output.exists()
    assert len(run("search", root / "benchmarks/avm2/SWFNova-Lab.swf", ".", "--source").splitlines()) > 1000

    assert "DoAction" in run("search", path, "trace", "--references")
    assert not run("search", path, "Bonjour", "--references")
    assert not run("search", path, "trac", "--references")
    run("search", path, "tr.*", "--references", ok=False)
    assert "8\tInstructions\t" in run("search", path, r"pushbyte\s+42", "--pcode", "--regex")
    assert "10\tTextes et métadonnées\tMetadata\t" in run("search", path, "mETADATA", "--text")
    assert "8\tConstantes ABC\tConstante #1\t1\t1\tdemo" in run("search", path, "DEMO", "--constants")
    assert "2\tTags et ressources\tDefineShape #10\t" in run("search", path, "DefineShape", "--tags")
    run("search", path, "[", "--regex", ok=False)

    def push_avm1(payload):
        return b"\x96" + struct.pack("<H", len(payload)) + payload

    array_values = b"".join(b"\x07" + struct.pack("<i", number) for number in (2, 1, 2))
    actions = push_avm1(array_values) + b"\x42\x26" + push_avm1(b"\x00depart\x00") + b"\x9f\x01\x00\x01\x00"
    buttons = folder / "Boutons AVM1.swf"
    button_header = rectangle(12800, 7200) + struct.pack("<HH", 24 * 256, 1)
    original = struct.pack("<HBHHB", 10, 1, 11, 1, 0) + b"\x00" + actions
    modern = struct.pack("<HBHB", 12, 0, 3, 0) + b"\x00\x00\x04\x00" + actions
    button_body = button_header + tag(7, original) + tag(34, modern) + tag(1) + tag(0)
    buttons.write_bytes(swf(b"FWS", button_body, button_body))
    for index in ("0", "1"):
        button_source = run("decompile", buttons, index)
        assert 'trace([1, 2]);' in button_source and 'gotoAndPlay("depart");' in button_source
        assert "GotoFrame2" in run("disasm", buttons, index)
    assert "press" in run("decompile", buttons, "1")
    assert "DefineButton2" in run("search", buttons, "depart", "--source")

    tag_movie = folder / "Champs et visibilité.swf"
    fields = (rectangle(12800, 7200) + struct.pack("<HH", 24 * 256, 2) + shape() +
              tag(86, b"\x01\x00Intro\x00\x01\x01Fin\x00") +
              tag(70, struct.pack("<BBHHBB", 6, 32, 1, 10, 0, 0)) + tag(1) +
              tag(94, struct.pack("<BBHB", 1, 32, 1, 1)) + tag(1) + tag(0))
    tag_movie.write_bytes(swf(b"FWS", fields, fields))
    assert "Image 2 · Fin" in run("inspect", tag_movie, "1")
    assert "Profondeur : 1" in run("inspect", tag_movie, "2")
    web_tags = folder / "html5-labels"
    run("export-html5", tag_movie, web_tags)
    web_timeline = json.loads((web_tags / WEB_BUNDLE / "scene.json").read_text(encoding="utf-8"))["clips"]["0"]
    assert web_timeline["labels"]["Fin"] == 2
    assert [frame[0][0][6] for frame in web_timeline["frames"]] == [False, True]
    run("frame", tag_movie, "1", first_frame)
    run("frame", tag_movie, "2", last_frame)
    assert "<path" not in first_frame.read_text(encoding="utf-8")
    assert "<path" in last_frame.read_text(encoding="utf-8")

    class_abc = struct.pack("<HH", 16, 46) + bytes([2, 7, 0, 0, 11])  # int pool includes the value 7
    for item in (b"demo", b"Probe", b"Base", b"value", b"int", b"read", b"library", b"XML", b"flag", b"counter"):
        class_abc += bytes([len(item)]) + item
    class_abc += bytes([4, 0x16, 1, 0x16, 0, 0x16, 7, 0, 9])  # Namespaces and multinames
    for namespace, name in ((1, 2), (3, 3), (2, 4), (2, 5), (2, 6), (2, 8), (2, 9), (2, 10)):
        class_abc += bytes([7, namespace, name])
    class_abc += bytes([3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0])  # Three method signatures
    class_abc += bytes([0, 1, 1, 2, 1, 0, 0, 2])  # Metadata and the instance header
    class_abc += bytes([3, 0, 1, 4, 0, 5, 2, 0, 2, 1])  # Instance traits and static initializer
    static_traits = len(class_abc)
    class_abc += bytes([0, 0, 3])  # Static traits, scripts and bodies
    for method_id, code in ((0, b"\x47"), (1, b"\x47"), (2, b"\x24\x2a\x48")):
        class_abc += bytes([method_id, 1, 1, 0, 0, len(code)]) + code + b"\x00\x00"
    class_header = rectangle(12800, 7200) + struct.pack("<HH", 24 * 256, 1)
    if asc:
        empty_as3 = folder / "Empty AS3.swf"
        empty_body = class_header + tag(69, b"\x08\x00\x00\x00") + tag(1) + tag(0)
        empty_as3.write_bytes(swf(b"CWS", empty_body, zlib.compress(empty_body)))
        # Two classes in separate ABCs, a shared constant pool string, two typed
        # receivers of the same spelling and a parameter shadowing a field.
        left, pair = folder / "left.swf", folder / "pair.swf"
        for name, members, original, target in [
            ("Left", """public var amount:int;
                public function sum(amount:int):int { return this.amount + amount; }
                public function literal():String { return "amount"; }""", empty_as3, left),
            ("Right", """public var amount:int;
                public function total(a:Left, b:Right):int { return a.amount + b.amount; }""", left, pair)
        ]:
            src = folder / f"{name}.as"
            src.write_text("package demo { public class " + name + " { " + members + " } }", encoding="utf-8")
            run("class-new", original, "demo." + name, src, target, asc / "asc.jar")
        def pair_sources(file):
            tags = [row.split("\t")[0] for row in run("list", file).splitlines() if "\tDoABC2\t" in row]
            return sorted((run("abc-class", file, tag, "0") for tag in tags), key=lambda code: "class Right" in code)
        first, second = pair_sources(pair)
        selected = caret(first, "var amount:", "amount")
        hits = run("references", pair, "demo.Left", *selected).splitlines()
        assert len(hits) == 2, hits
        run("rename-symbol", pair, "demo.Left", *selected, "balance", output)
        first, second = pair_sources(output)
        assert "this.balance" in first and '"amount"' in first, first
        assert "arg1.balance" in second and "arg2.amount" in second and "var amount:" in second, second
        output.unlink()

        first, second = pair_sources(pair)
        run("rename-symbol", pair, "demo.Left", *caret(first, "class Left", "Left"), "Ledger", output)
        first, second = pair_sources(output)
        assert "class Ledger" in first and "arg1:Ledger" in second and "arg2:Right" in second
        output.unlink()
        # The same property has a getter and a setter. Both traits and all
        # operations must follow the edit even when the pool index grows.
        many = folder / "Many.as"
        many.write_text("""package demo {
    public class Many {
        private var store:int;
        public static var seed:Object = new Object();
        public function get counter():int { return store; }
        public function set counter(next:int):void { store = next; }
        public function init():Object { return seed; }
        public function tick():void {
""" + "            this.counter = this.counter + 1;\n" * 155 + "        }\n    }\n}", encoding="utf-8")
        many_movie = folder / "many.swf"
        run("class-new", empty_as3, "demo.Many", many, many_movie, asc / "asc.jar")
        code, = pair_sources(many_movie)
        pos = caret(code, "get counter(", "counter")
        assert len(run("references", many_movie, "demo.Many", *pos).splitlines()) == 310
        run("rename-symbol", many_movie, "demo.Many", *pos, "ticks", output)
        changed, = pair_sources(output)
        assert "counter" not in changed and "get ticks(" in changed and "set ticks(" in changed
        assert changed.count("ticks") == 312
        output.unlink()
        run("rename-symbol", many_movie, "demo.Many", *caret(code, "var seed:", "seed"), "sourceData", output)
        changed, = pair_sources(output)
        assert "seed" not in changed and "sourceData" in changed, changed[:750]
        output.unlink()

        # Reconstruct a filtered enumeration and another filter inside a
        # short-circuit expression, then compile the resulting AS3 again.
        catalog = folder / "Catalog.as"
        catalog.write_text("""package demo {
    public class Catalog {
        public function select(rows:XML):String {
            var result:String = "";
            for each (var row:XML in rows..*.(name() == "part" || name() == "tool" && @visible == "yes")) {
                if (row.tag && row.tag.(@hidden == "yes").length() > 0) continue;
                result += row.@key.toString();
            }
            return result;
        }
    }
}""", encoding="utf-8")
        xml_movie = folder / "catalog.swf"
        run("class-new", empty_as3, "demo.Catalog", catalog, xml_movie, asc / "asc.jar")
        xml_source, = pair_sources(xml_movie)
        for part in ("for each (", "..*.(", "@visible", ".tag.(", "@hidden", "row.@key"):
            assert part in xml_source, xml_source
        assert "__flashstudio" not in xml_source and "non reconstruit" not in xml_source
        catalog.write_text(xml_source, encoding="utf-8")
        run("class-new", empty_as3, "demo.Catalog", catalog, folder / "rebuilt.swf", asc / "asc.jar")

        # Conversion of a nested property chain must not depend on the class name.
        fallback_text = b"Corps AVM2 non reconstruit."
        literal = "x" * len(fallback_text)
        methods = []
        for class_name in ("Instrument", "Example"):
            source = folder / f"{class_name}.as"
            source.write_text(f"""package {{
    public class {class_name} {{
        public var sensor:Object;
        public function inspectLevel():* {{ return sensor.channel.amplitude; }}
        public function message():String {{ return "{literal}"; }}
    }}
}}""", encoding="utf-8")
            named_movie = folder / f"{class_name}.swf"
            run("class-new", empty_as3, class_name, source, named_movie, asc / "asc.jar")
            named_body = zlib.decompress(named_movie.read_bytes()[8:])
            assert named_body.count(literal.encode()) == 1
            named_body = named_body.replace(literal.encode(), fallback_text)
            named_movie.write_bytes(swf(b"CWS", named_body, zlib.compress(named_body)))
            compiled = folder / f"{class_name}.js"
            run("export-html5-classes", named_movie, compiled)
            method = compiled.read_text("utf-8").split('["inspectLevel"]:', 1)[1]
            assert "error: null" in method and '["amplitude"]' in method
            assert '["message"]: { hidden: false, error: null' in method
            assert fallback_text.decode() in method
            methods.append(method)
        assert methods[0] == methods[1]
        if (asc / "playerglobal.swc").exists():
            base_source = folder / "WebBase.as"
            base_source.write_text("""package demo {
    import flash.display.MovieClip;
    public class WebBase extends MovieClip {
        private var tally:int;
        public function WebBase(seed:int) { tally = seed; }
        protected function get total():int { return tally; }
        protected function measure():int { return tally + 1; }
    }
}""", encoding="utf-8")
            web_base = folder / "web-base.swf"
            run("class-new", empty_as3, "demo.WebBase", base_source, web_base, asc / "asc.jar")
            helper_source = folder / "WebHelper.as"
            helper_source.write_text("""package demo {
    import flash.utils.Dictionary;

    public class WebHelper {
        private static var factor:int = 2;
        private var value:int;
        public function WebHelper(value:int) { this.value = value; }
        public function result():int { return value * factor; }
        private function accumulate(step:int):void { value += step; }
        public function repeat(count:int):int {
            var i:int = 0;
            while (i < count) {
                i++;
                accumulate(i);
            }
            return value;
        }
        public static function energy(x:Number, y:Number):Number {
            var sum:Number = x * x + y * y;
            return sum / 4;
        }
        public static function cap(x:Number, y:Number):Number {
            if (x > y) return y;
            return x;
        }
        public static function smaller(x:Number, y:Number):Number { return Math.min(x, y); }
        public static function integrate(limit:int, seed:Number):Number {
            var sum:Number = 0;
            var index:int = 0;
            while (index < limit) {
                sum += Math.sqrt(((index + seed) & 255) + 1) / 8;
                index++;
            }
            return sum;
        }
        public static function shiftLoop(limit:int, n:int):int {
            var i:int = 0;
            while (i < limit) {
                n = (n + 1) ^ (n >> 5);
                i++;
            }
            return n;
        }
        public static function asObject(value:*):* { return Object(value); }
        public static function createObject():* { return new Object(); }
        public static function advance(cursor:Object):String {
            return String(cursor.text).charAt(cursor.position++);
        }
        public static function dictionary(weak:Boolean):int {
            var table:Dictionary = new Dictionary(weak);
            var one:Object = {};
            var two:Object = {};
            table[one] = 2;
            table[two] = 4;
            var numberKey:* = 1;
            var stringKey:* = "1";
            table[numberKey] = 7;
            table[stringKey] = 11;
            if (!(one in table)) return -1;
            var total:int = 0;
            for each (var entry:int in table) {
                total += entry;
            }
            delete table[two];
            return total + int(table[one]) + (two in table ? 100 : 0);
        }
        public static function walk(limit:int):int {
            var steps:int = 0;
            var index:int = 0;
            var total:int = 0;
            do {
                if (index++ == 1) continue;
                total += index;
            } while (++steps < limit);
            return total;
        }
    }
}""", encoding="utf-8")
            web_helper = folder / "web-helper.swf"
            run("class-new", web_base, "demo.WebHelper", helper_source, web_helper, asc / "asc.jar")
            web_native = folder / "html5-as3-wasm"
            run("export-html5", web_helper, web_native, "--wasm")
            assert (web_native / "web-helper.wasm").read_bytes().startswith(b"\0asm\x01\0\0\0")
            assert not (web_native / WEB_BUNDLE / "program.wasm").exists()
            if node:
                subprocess.run([node, wasm_test, web_native, "as3"], check=True, timeout=15)
            scene_source = folder / "WebScene.as"
            scene_source.write_text("""package demo {
    import flash.display.BitmapData;
    import flash.display.SimpleButton;
    import flash.display.Sprite;
    import flash.display.StageQuality;
    import flash.display.Loader;
    import flash.events.Event;
    import flash.events.MouseEvent;
    import flash.events.ProgressEvent;
    import flash.events.TextEvent;
    import flash.events.TimerEvent;
    import flash.media.Sound;
    import flash.media.SoundChannel;
    import flash.net.LocalConnection;
    import flash.net.Socket;
    import flash.net.URLLoader;
    import flash.net.URLRequest;
    import flash.text.TextField;
    import flash.utils.Timer;
    public class WebScene extends WebBase {
        public var rich:TextField;
        private var tally:int;
        private var receiver:LocalConnection;
        private var sender:LocalConnection;
        private var loader:URLLoader;
        private var library:Loader;
        private var mapLibrary:Loader;
        private var socket:Socket;
        private var sound:Sound;
        public function WebScene() {
            super(5);
            tally = 1;
            addFrameScript(0, firstFrame);
        }
        override protected function measure():int { return super.measure() + tally; }
        private function firstFrame():void {
            stop();
            buttonMode = true;
            useHandCursor = false;
            var graphic:Sprite = new Sprite();
            graphic.graphics.beginFill(0x339966, 0.8);
            graphic.graphics.drawRect(2, 3, 9, 7);
            graphic.graphics.endFill();
            var sample:BitmapData = new BitmapData(16, 16, true, 0);
            sample.drawWithQuality(graphic, null, null, null, null, false, StageQuality.LOW);
            rich.x = NaN;
            addChildAt(new SimpleButton(graphic, graphic, graphic, graphic), getChildIndex(rich));
            addEventListener(MouseEvent.CLICK, clicked);
        }
        private function clicked(e:MouseEvent):void {
            var owner:* = this;
            owner.tally = int(owner.tally + 1);
            if (owner == this && tally == 2) trace("Private alias OK");
            tally = 1;
            var helper:WebHelper = new WebHelper(measure());
            if (total == 5 && helper.result() == 14 && e.currentTarget == this) { trace("Converted AS3"); }
            var instance:WebBase = new WebBase(7);
            addChild(instance);
            if ((instance.getChildByName("caption") as TextField).text.indexOf("Initial") >= 0) trace("Symbol OK");
            var timer:Timer = new Timer(10, 1);
            timer.addEventListener(TimerEvent.TIMER_COMPLETE, timed);
            timer.start();
            rich.htmlText = "<p><b>Runtime</b> &amp; <font color='#ff0000'>couleur</font> <a href='event:probe'>test</a></p>";
            rich.addEventListener(TextEvent.LINK, linkReady);
            receiver = new LocalConnection();
            receiver.client = this;
            receiver.connect("conversion-probe");
            sender = new LocalConnection();
            sender.send("conversion-probe", "received", "LocalConnection OK");
            loader = new URLLoader();
            loader.addEventListener(Event.COMPLETE, httpReady);
            loader.load(new URLRequest("response.txt"));
            library = new Loader();
            library.contentLoaderInfo.addEventListener(Event.INIT, libraryReady);
            library.load(new URLRequest("../data/linked.swf"));
            var mapRequest:URLLoader = new URLLoader();
            mapRequest.dataFormat = "binary";
            mapRequest.addEventListener(Event.COMPLETE, mapBytes);
            mapRequest.load(new URLRequest("../data/" + ["linked"].join("") + ".swf?t=1"));
            socket = new Socket();
            socket.addEventListener(Event.CONNECT, socketReady);
            socket.addEventListener(ProgressEvent.SOCKET_DATA, socketData);
            socket.connect("fixture", 9000);
            sound = new Sound(new URLRequest("tone.wav"));
            var channel:SoundChannel = sound.play();
            channel.addEventListener(Event.SOUND_COMPLETE, soundReady);
        }
        public function received(value:String):void { trace(value); receiver.close(); }
        private function ordered():Array {
            var numbers:Array = [3, 1, 2];
            numbers.sort(function(left:int, right:int):int { return left - right; });
            return numbers;
        }
        private function httpReady(e:Event):void {
            var request:URLLoader = URLLoader(e.currentTarget);
            var parsed:XML = new XML(request.data);
            if (parsed.result.@code.length() == 1) trace(String(parsed.result.@code));
        }
        private function libraryReady(e:Event):void {
            var maker:Class = Class(library.contentLoaderInfo.applicationDomain.getDefinition("demo.WebHelper"));
            var helper:Object = new maker(8);
            if (helper.result() == 16 && library.contentLoaderInfo.bytes[0] == 70) trace("Loader OK");
        }
        private function mapBytes(e:Event):void {
            mapLibrary = new Loader();
            mapLibrary.contentLoaderInfo.addEventListener(Event.INIT, mapReady);
            mapLibrary.loadBytes(URLLoader(e.currentTarget).data);
        }
        private function mapReady(e:Event):void {
            if (mapLibrary.contentLoaderInfo.applicationDomain.hasDefinition("demo.WebHelper")) trace("Bytes OK");
        }
        private function socketReady(e:Event):void { socket.writeUTFBytes("echo"); socket.flush(); }
        private function socketData(e:ProgressEvent):void {
            if (socket.bytesAvailable >= 4 && socket.readUTFBytes(4) == "echo") trace("Socket OK");
        }
        private function soundReady(e:Event):void { trace("Sound OK"); }
        private function timed(e:TimerEvent):void {
            var alert:TextEvent = null as TextEvent;
            if ((e is TimerEvent) && (e as TextEvent) == null && alert == null) {
                addEventListener("onFatalAlert", fatalAlert);
                alert = new TextEvent("onFatalAlert");
                alert.text = "modified text";
                dispatchEvent(alert);
                trace("Converted timer");
            }
        }
        private function fatalAlert(e:Event):void {
            var alert:TextEvent = TextEvent(e);
            if ((alert is Event) && alert.text == "modified text" && !(new Event("link") is TextEvent)) trace("TextEvent OK");
        }
        private function linkReady(e:Event):void {
            if ((e is TextEvent) && (e as TextEvent).text == "probe") trace("TextEvent link OK");
        }
        private function linked():String { return "../data/linked.swf"; }
        private function outside():String { return "../../outside.swf"; }
    }
}""", encoding="utf-8")
            web_class = folder / "web-class.swf"
            run("class-new", web_helper, "demo.WebScene", scene_source, web_class, asc / "asc.jar")
            web_body = zlib.decompress(web_class.read_bytes()[8:])
            rich = (struct.pack("<H", 24) + rectangle(5400, 1600) + b"\xa8\x02\x00" +
                    b"<p><b>Initial</b> &amp; HTML</p>\x00")
            placed = struct.pack("<BHHB", 38, 1, 24, 0) + b"rich\x00"
            caption = tag(26, struct.pack("<BHHB", 38, 1, 24, 0) + b"caption\x00")
            symbol = tag(39, struct.pack("<HH", 78, 1) + caption + tag(1) + tag(0))
            web_body = (web_body[:-4] + tag(37, rich) + symbol + tag(26, placed) +
                        tag(76, b"\x02\x00\x00\x00demo.WebScene\x00\x4e\x00demo.WebBase\x00") + web_body[-4:])
            web_workspace = folder / "web-workspace"
            (web_workspace / "pages").mkdir(parents=True)
            (web_workspace / "data").mkdir()
            (web_workspace / "data" / "linked.swf").write_bytes(web_helper.read_bytes())
            (folder / "outside.swf").write_bytes(animated_sprite())
            web_movie = web_workspace / "pages" / "web-scene.swf"
            web_movie.write_bytes(swf(b"FWS", web_body, web_body))
            web_as3 = folder / "html5-as3"
            result = subprocess.run([exe, "--owner", "export-html5", web_movie, web_as3, web_workspace], capture_output=True, timeout=15)
            assert result.returncode == 3, result.stderr
            javascript = (web_as3 / WEB_BUNDLE / "classes.js").read_text(encoding="utf-8")
            assert 'clip.superInit(5);' in javascript and 'console.log("Converted AS3");' in javascript, javascript
            assert '["ordered"]: { hidden: true, error: null' in javascript
            assert 'clip.indexMethod($numbers, "sort")' in javascript and 'function ($' in javascript
            scene = json.loads((web_as3 / WEB_BUNDLE / "scene.json").read_text(encoding="utf-8"))
            assert scene["clips"]["0"]["type"] == "demo.WebScene"
            assert scene["clips"]["78"]["type"] == "demo.WebBase"
            assert 'clip.nativeSymbol("flash.events.MouseEvent")["CLICK"]' in javascript and 'clip.create("demo.WebHelper"' in javascript
            assert 'clip.native("Sprite")' in javascript and 'clip.native("Timer", 10, 1)' in javascript
            assert 'clip.native("SimpleButton"' in javascript
            assert 'clip.view["useHandCursor"] = false' in javascript
            assert '["drawWithQuality"](' in javascript and 'clip.nativeSymbol("flash.display.StageQuality")["LOW"]' in javascript
            assert '["loadBytes"](' in javascript and 'clip.cast(' in javascript
            assert 'clip.asType(null, "TextEvent")' in javascript and 'clip.event("TextEvent", "onFatalAlert")' in javascript
            assert 'clip.nativeSymbol("flash.events.TextEvent")($arg1)' in javascript
            assert 'clip.nativeSymbol("flash.events.TextEvent")["LINK"]' in javascript
            assert all(f'clip.native("{api}"' in javascript for api in ["LocalConnection", "Loader", "Socket", "Sound", "URLLoader", "URLRequest"])
            assert scene["assets"]["24"]["html"] and scene["assets"]["24"]["text"].startswith("<p><b>Initial")
            dependency = scene["dependencies"]
            assert list(dependency) == ["../data/linked.swf"]
            assert (web_as3 / WEB_BUNDLE / dependency["../data/linked.swf"] / "scene.json").is_file()
            assert (web_as3 / "pages/web-scene.html").is_file() and (web_as3 / "data/linked.html").is_file()
            assert not any(web_as3.rglob("source.bin")) and not any(web_as3.rglob("*.as"))
            assert "Dépendance SWF non résolue : ../../outside.swf" in (web_as3 / "LISEZ-MOI.txt").read_text("utf-8")
        source = folder / "Panel.as"
        panel_source = """package demo {
    public class Panel {
        public function Panel(label:String = "") {}
        public function value():String { return "first"; }
        public function shared():String { return "first"; }
        public function make():* {
            var result:* = new Panel("copy");
            return result;
        }
    }
}"""
        source.write_text(panel_source, encoding="utf-8")
        created = folder / "New AS3 class.swf"
        run("class-new", empty_as3, "demo.Panel", source, created, asc / "asc.jar")
        assert created.read_bytes()[:3] == b"CWS"
        assert "0\tdemo.Panel" in run("abc-classes", created, "1")
        created_source = run("abc-class", created, "1", "0")
        assert 'return "first";' in created_source
        assert 'var local1:Panel = new Panel("copy");' in created_source, created_source
        rejected = folder / "Rejected AS3 class.swf"
        run("class-new", created, "demo.Panel", source, rejected, asc / "asc.jar", ok=False)
        assert not rejected.exists()

        source.write_text(panel_source.replace('"first"', '"second"'), encoding="utf-8")
        edited = folder / "Updated AS3 class.swf"
        run("class-edit", created, "1", "demo.Panel", source, edited, asc / "asc.jar")
        assert 'return "second";' in run("abc-class", edited, "1", "0")
        assert 'return "first";' in run("abc-class", created, "1", "0")
        def value_method(film):
            return next(line.split("\t", 1)[0] for line in run("abc-list", film, "1").splitlines()
                        if "\tdemo.Panel\tfunction value():String\t" in line)

        original_value_method = value_method(created)
        assert original_value_method == value_method(edited)

        # The editor starts from the decompiled class. A literal edit must keep
        # all original method IDs and leave other users of the same string alone.
        literal_edit = folder / "Literal edit.swf"
        changed_source = created_source.replace('return "first";', 'return "https://radio.example/é";', 1)
        source.write_bytes(changed_source.replace("\n", "\r\n").encode("utf-8-sig"))
        run("class-edit", created, "1", "demo.Panel", source, literal_edit, folder / "missing" / "asc.jar")
        assert run("abc-class", literal_edit, "1", "0") == changed_source
        for row in run("abc-list", created, "1").splitlines():
            parts = row.split("\t")
            if parts[0].isdigit() and parts[0] != original_value_method:
                assert run("abc-pcode", literal_edit, "1", parts[0]) == run("abc-pcode", created, "1", parts[0])

        source.write_text("package demo { public class Panel { @@@ } }", encoding="utf-8")
        run("class-edit", created, "1", "demo.Panel", source, rejected, asc / "asc.jar", ok=False)
        assert not rejected.exists()

        decoder = folder / "Decoder.as"
        decoder.write_text("""package messages {
    public class Decoder {
        public static function reveal(first:int, second:int):String {
            return String.fromCharCode(first, second);
        }
    }
}""", encoding="utf-8")
        with_decoder = folder / "Décodeur de chaînes.swf"
        run("class-new", empty_as3, "messages.Decoder", decoder, with_decoder, asc / "asc.jar")
        caller = folder / "StringCaller.as"
        caller.write_text("""package demo {
    import messages.Decoder;
    public class StringCaller {
        public function text():String { return Decoder.reveal(79, 75); }
        public function dynamicText(code:int):String { return Decoder.reveal(code, 75); }
        public function nested():Function {
            return function():String { return Decoder.reveal(72, 73); };
        }
    }
}""", encoding="utf-8")
        with_calls = folder / "Appels au décodeur.swf"
        run("class-new", with_decoder, "demo.StringCaller", caller, with_calls, asc / "asc.jar")
        original = with_calls.read_bytes()
        cleaned_calls = folder / "Chaînes résolues.swf"
        assert "Decoder.reveal" in run("abc-class", with_calls, "1", "0")
        assert "2 appels remplacés" in run("deobfuscate", with_calls, cleaned_calls, "1", "0", "--strings")
        assert with_calls.read_bytes() == original
        resolved = run("abc-class", cleaned_calls, "1", "0")
        assert 'return "OK";' in resolved and 'return "HI";' in resolved and "return Decoder.reveal(" in resolved
        assert "0 en échec" in run("abc-audit", cleaned_calls, "1")

        source.write_text("""package demo {
    public class Probe {
        public function make():Function {
            var captured:int = 42;
            return function():int { return captured; };
        }
    }
}""", encoding="utf-8")
        closures = folder / "Fonction imbriquée.swf"
        run("class-new", empty_as3, "demo.Probe", source, closures, asc / "asc.jar")
        nested = run("abc-class", closures, "1", "0")
        assert "function():int" in nested and "return captured;" in nested and "Corps AVM2 non reconstruit" not in nested
        recompile(nested, "asc-fermeture")

    abc_header = b"\x00\x00\x00\x00Probe\x00"
    class_suffix = tag(76, struct.pack("<HH", 1, 0) + b"demo.Probe\x00") + tag(1) + tag(0)
    class_body = class_header + tag(82, abc_header + class_abc) + class_suffix
    class_movie = folder / "Classes.swf"
    class_movie.write_bytes(swf(b"FWS", class_body, class_body))
    assert "Classe du document : demo.Probe" in run("info", class_movie)
    assert "0\tdemo.Probe\t4" in run("abc-classes", class_movie, "0")
    class_source = run("abc-class", class_movie, "0", "0")
    for declaration in ("package demo", "import library.Base;", "public class Probe extends Base", "public var value:int;",
                        "public function Probe()", "public function get read():int", "return 42;"):
        assert declaration in class_source
    assert "Initialiseur statique" not in class_source
    assert "0\tActionScript\tdemo.Probe\t" in run("search", class_movie, "get read", "--source")
    assert "demo.Probe" in run("search", class_movie, "Base", "--references")
    assert not run("search", class_movie, "Probe", "--references")
    web_classes = folder / "classes-seules.js"
    run("export-html5-classes", class_movie, web_classes)
    assert '["demo.Probe"]:' in web_classes.read_text(encoding="utf-8")

    # Invalid u30 bytes can be literal padding. A conditional edge into
    # the same bytes must remain an explicit error in source and P-code.
    def raw_method(stem, code):
        abc = class_abc.replace(b"\x03\x24\x2a\x48\x00\x00", bytes([len(code)]) + code + b"\0\0")
        body = class_header + tag(82, abc_header + abc) + class_suffix
        path = folder / (stem + ".swf")
        path.write_bytes(swf(b"CWS", body, zlib.compress(body)))
        return path

    malformed = b"\x58\xff\xff\xff\xff\x0f"
    tail = malformed + b"\x24\x2a\x48"
    unreachable = raw_method("skipped-data", b"\x10\x06\0\0" + tail)
    recovered = run("abc-class", unreachable, "0", "0")
    assert "return 42;" in recovered and "non reconstruit" not in recovered, recovered
    recompile(recovered, "asc-skipped-data")
    reachable = raw_method("live-data", b"\xd0\x11\x06\0\0" + tail)
    assert "newclass à 0x0005" in run("abc-coverage", reachable, "0")
    assert "non reconstruit" in run("abc-class", reachable, "0", "0")
    overlapping = raw_method("overlap", b"\xd0\x11\x01\0\0\x24\x47\x48" + malformed)
    assert "non reconstruit" in run("abc-class", overlapping, "0", "0")

    # Class display uses the same fallback as individual methods. An
    # unconditional superclass call must occur before the dispatch loop.
    init_pcode = folder / "initializer.pcode"
    init_pcode.write_text(""".stack 1
.locals 1
.scope 0 1
getlocal0
pushscope
returnvoid
returnvoid
""", encoding="utf-8")
    initializers = folder / "Initializers.swf"
    run("abc-edit", class_movie, "0", "1", init_pcode, initializers)
    init_pcode.write_text(""".stack 1
.locals 1
.scope 0 1
getlocal0
pushscope
jump enter
exit: label
returnvoid
enter: getlocal0
constructsuper 0
jump exit
""", encoding="utf-8")
    constructor = folder / "Constructor.swf"
    run("abc-edit", initializers, "0", "0", init_pcode, constructor)
    constructor_source = run("abc-class", constructor, "0", "0")
    assert "non reconstruit" not in constructor_source, constructor_source
    assert constructor_source.count("super();") == 1, constructor_source
    assert constructor_source.index("super();") < constructor_source.index("switch ("), constructor_source
    recompile(constructor_source, "asc-graph-constructor")

    loop_pcode = folder / "boucle.pcode"
    loop_pcode.write_text(""".stack 2
.locals 3
.scope 0 0
pushfalse
pushtrue
swap
jump stores
pushbyte 99
pop
pushnull
pop
stores: setlocal1
setlocal2
getlocal1
dup
iftrue fake
pop
getlocal2
fake: iffalse dead
jump payload
exit: label
returnvalue
dead: label
pushbyte 7
returnvalue
payload: pushbyte 42
jump exit
""", encoding="utf-8")
    obfuscated_movie = folder / "Flux obfusqué.swf"
    run("abc-edit", class_movie, "0", "2", loop_pcode, obfuscated_movie)
    original = obfuscated_movie.read_bytes()
    clean_movie = folder / "Flux désobfusqué.swf"
    assert run("obfuscation-info", class_movie).strip() == "0"
    assert run("obfuscation-info", obfuscated_movie).strip() == "1"
    assert "1 méthodes nettoyées" in run("deobfuscate", obfuscated_movie, clean_movie, "0", "0")
    assert obfuscated_movie.read_bytes() == original
    assert run("obfuscation-info", clean_movie).strip() == "0"
    clean_source = run("abc-class", clean_movie, "0", "0")
    assert "return 42;" in clean_source and "return 7;" not in clean_source
    assert run("abc-class", obfuscated_movie, "0", "0") == clean_source
    assert "pushbyte 99" in run("abc-pcode", obfuscated_movie, "0", "2")
    assert "0 en échec" in run("abc-audit", clean_movie, "0")
    recompile(clean_source, "asc-desobfuscation")

    # Dispatch flags can be stored immediately before the receiver scope.
    dispatch_pcode = folder / "dispatch.pcode"
    dispatch_pcode.write_text(""".stack 2
.locals 3
.scope 0 1
pushfalse
pushtrue
setlocal1
setlocal2
getlocal0
pushscope
getlocal2
iftrue dead
pushbyte 42
returnvalue
dead: pushbyte 7
returnvalue
""", encoding="utf-8")
    direct_flags = folder / "Dispatch.swf"
    run("abc-edit", class_movie, "0", "2", dispatch_pcode, direct_flags)
    assert run("abc-class", direct_flags, "0", "0") == clean_source

    flags = dispatch_pcode.read_text(encoding="utf-8")
    save = "getlocal1\ngetlocal2\nkill 1\nkill 2\nsetlocal2\nsetlocal1\n"
    dispatch_pcode.write_text(flags.replace("pushscope\n", "pushscope\n" + save), encoding="utf-8")
    restored = folder / "Restore.swf"
    run("abc-edit", class_movie, "0", "2", dispatch_pcode, restored)
    assert run("abc-class", restored, "0", "0") == clean_source
    # A swap writes different values. It cannot be reduced to the original branches.
    swap = save.replace("setlocal2\nsetlocal1", "setlocal1\nsetlocal2")
    dispatch_pcode.write_text(flags.replace("pushscope\n", "pushscope\n" + swap), encoding="utf-8")
    changed = folder / "Swap.swf"
    run("abc-edit", class_movie, "0", "2", dispatch_pcode, changed)
    assert run("abc-class", changed, "0", "0") != clean_source

    closure = folder / "Fausse fermeture.swf"
    closure_clean = folder / "Fausse fermeture nettoyée.swf"
    closure_pcode = folder / "fermeture.pcode"
    closure_pcode.write_text(""".stack 2
.locals 1
.scope 0 1
getlocal0
pushscope
newfunction 2
pop
jump code
pushbyte 99
pop
code: pushbyte 42
returnvalue
""", encoding="utf-8")
    run("abc-edit", class_movie, "0", "2", closure_pcode, closure)
    assert run("obfuscation-info", closure).strip() == "1"
    assert "return 42;" in run("abc-class", closure, "0", "0")
    run("deobfuscate", closure, closure_clean)
    assert run("obfuscation-info", closure_clean).strip() == "0"
    closure_result = run("abc-pcode", closure_clean, "0", "2")
    assert "newfunction" not in closure_result and "pushbyte 99" not in closure_result
    assert "return 42;" in run("abc-class", closure_clean, "0", "0")

    undefined_local = folder / "Branchement sur un registre vierge.swf"
    closure_pcode.write_text(""".stack 1
.locals 2
.scope 0 1
getlocal0
pushscope
getlocal1
not
iftrue live
pushbyte 99
returnvalue
live: pushbyte 42
returnvalue
""", encoding="utf-8")
    run("abc-edit", class_movie, "0", "2", closure_pcode, undefined_local)
    local_source = run("abc-class", undefined_local, "0", "0")
    assert "return 42;" in local_source and "return 99;" not in local_source

    saved_stack_value = folder / "Valeur de pile après kill.swf"
    closure_pcode.write_text(""".stack 1
.locals 2
.scope 0 1
getlocal0
pushscope
pushbyte 29
setlocal1
getlocal1
kill 1
returnvalue
""", encoding="utf-8")
    run("abc-edit", class_movie, "0", "2", closure_pcode, saved_stack_value)
    saved_source = run("abc-class", saved_stack_value, "0", "0")
    assert "savedValue1:* = local1;" in saved_source and "return savedValue1;" in saved_source, saved_source

    dynamic_calls = class_abc.replace(b"\x07counter", b"\x07counter\x08toString", 1)
    dynamic_calls = dynamic_calls.replace(b"\x0b\x04demo", b"\x0c\x04demo", 1)
    old_namespaces = bytes([4, 0x16, 1, 0x16, 0, 0x16, 7, 0, 9])
    new_namespaces = bytes([4, 0x16, 1, 0x16, 0, 0x16, 7, 2, 1, 2, 10])
    dynamic_calls = dynamic_calls.replace(old_namespaces, new_namespaces, 1)
    last_qname = dynamic_calls.index(b"\x07\x02\x0a") + 3
    dynamic_calls = dynamic_calls[:last_qname] + bytes([0x1B, 1]) + dynamic_calls[last_qname:]
    dynamic_input = folder / "Appel dynamique.swf"
    dynamic_body = class_header + tag(82, abc_header + dynamic_calls) + class_suffix
    dynamic_input.write_bytes(swf(b"FWS", dynamic_body, dynamic_body))
    indirect_call = """.stack 2
.locals 2
.scope 0 1
getlocal0
pushscope
getlocal0
dup
setlocal1
pushstring 11
getproperty 9
getlocal1
call 0
pop
kill 1
pushbyte 42
returnvalue
"""
    for code, output, compact in (
        (indirect_call, "Appel compact.swf", True),
        (indirect_call.replace("kill 1\n", "kill 1\ngetlocal1\npop\n"), "Registre relu après l’appel.swf", False),
    ):
        closure_pcode.write_text(code, encoding="utf-8")
        destination = folder / output
        run("abc-edit", dynamic_input, "0", "2", closure_pcode, destination)
        direct_source = run("abc-class", destination, "0", "0")
        assert ("this.toString();" in direct_source) == compact
        assert (".call(local1)" in direct_source) != compact

    long_class = b"\x01\x04\x05" * 36
    long_literal = b"a text constant which should remain the same " * 2 + b"and is deliberately long"
    obfuscated_names = class_abc.replace(b"\x05Probe", bytes([len(long_class)]) + long_class, 1)
    obfuscated_names = obfuscated_names.replace(b"\x05value", b"\x06_e_-_-", 1)
    obfuscated_names = obfuscated_names.replace(
        b"\x07counter", b"\x07Class_1" + bytes([len(long_literal)]) + long_literal, 1)
    obfuscated_names = obfuscated_names.replace(b"\x0b\x04demo", b"\x0c\x04demo", 1)
    old_name = b"demo." + long_class + b"\0"
    symbols = tag(76, struct.pack("<HH", 1, 0) + old_name)
    placement = tag(70, struct.pack("<BBH", 0, 8, 1) + old_name)
    name_body = class_header + tag(82, abc_header + obfuscated_names) + symbols + placement + tag(1) + tag(0)
    name_movie, renamed = folder / "Noms obfusqués.swf", folder / "Noms nettoyés.swf"
    name_original = swf(b"CWS", name_body, zlib.compress(name_body))
    name_movie.write_bytes(name_original)
    assert run("obfuscation-info", name_movie).strip() == "2"
    preview = run("abc-class", name_movie, "0", "0")
    assert "class Class_2" in preview and "var symbol_1:int;" in preview, preview
    assert '// symbol_1 = "_e_-_-"' in preview, preview
    # The string constant and the field below deliberately share one pool entry.
    alias_abc = obfuscated_names.replace(b"\x02\x01\x01\x00\x00\x03\x24\x2a\x48",
                                         b"\x02\x02\x01\x00\x00\x08\x2c\x04\xd0\x66\x03\xa0\x73\x48")
    alias_body = class_header + tag(82, abc_header + alias_abc) + class_suffix
    alias_swf = folder / "Shared alias.swf"
    alias_swf.write_bytes(swf(b"CWS", alias_body, zlib.compress(alias_body)))
    shared_preview = run("abc-class", alias_swf, "0", "0")
    assert '"_e_-_-" + this.symbol_1' in shared_preview, shared_preview
    assert "_e_-_-" in run("abc-pcode", alias_swf, "0", "2")
    assert name_movie.read_bytes() == name_original
    assert "2 identifiants renommés" in run("deobfuscate", name_movie, renamed, "0", "0", "--names")
    assert run("obfuscation-info", renamed).strip() == "0"
    assert "Classe du document : demo.Class_2" in run("info", renamed)
    assert "demo.Class_2" in run("inspect", renamed, "2")
    renamed_source = run("abc-class", renamed, "0", "0")
    assert "class Class_2" in renamed_source and "var symbol_1:int;" in renamed_source
    assert long_literal in zlib.decompress(renamed.read_bytes()[8:])
    assert name_movie.read_bytes() == name_original

    scrambled_code = loop_pcode.read_text(encoding="utf-8").replace(
        "payload: pushbyte 42\njump exit",
        "payload: getlocal0\niffalse alternative\npushbyte 42\njump exit\n"
        "alternative: pushbyte 21\njump exit")
    loop_pcode.write_text(scrambled_code, encoding="utf-8")
    scrambled_movie = folder / "Branches déplacées.swf"
    reordered = folder / "Branches réordonnées.swf"
    run("abc-edit", class_movie, "0", "2", loop_pcode, scrambled_movie)
    run("deobfuscate", scrambled_movie, reordered)
    assert "0 en échec" in run("abc-audit", reordered, "0")
    reordered_pcode = run("abc-pcode", reordered, "0", "2")
    assert reordered_pcode.index("iffalse") < reordered_pcode.index("returnvalue")
    assert "pushbyte 42" in reordered_pcode and "pushbyte 21" in reordered_pcode

    static_abc = class_abc[:static_traits] + bytes([1, 7, 6, 1, 4, 0]) + class_abc[static_traits + 1:]
    static_body = class_header + tag(82, abc_header + static_abc) + class_suffix
    static_movie = folder / "Classe statique.swf"
    static_movie.write_bytes(swf(b"FWS", static_body, static_body))
    loop_pcode.write_text(""".stack 2
.locals 1
.scope 0 1
getlocal0
pushscope
getlocal0
pushbyte 42
initproperty 7
returnvoid
""", encoding="utf-8")
    initialized = folder / "Initialiseur statique.swf"
    run("abc-edit", static_movie, "0", "1", loop_pcode, initialized)
    initialized_source = run("abc-class", initialized, "0", "0")
    assert "public static const flag:int = 42;" in initialized_source, initialized_source
    recompile(initialized_source, "asc-initialiseur-statique")

    defaults_abc = class_abc[:static_traits] + bytes([
        2, 8, 0, 1, 4, 1, 3, 7, 0, 2, 4, 0
    ]) + class_abc[static_traits + 1:]
    defaults_body = class_header + tag(82, abc_header + defaults_abc) + class_suffix
    defaults_movie = folder / "Valeur statique déclarée.swf"
    defaults_movie.write_bytes(swf(b"FWS", defaults_body, defaults_body))
    static_pcode = """.stack 2
.locals 1
.scope 0 1
getlocal0
pushscope
findproperty 7
pushbyte 42
setproperty 7
findproperty 8
pushbyte 7
setproperty 8
returnvoid
"""
    loop_pcode.write_text(static_pcode, encoding="utf-8")
    repeated = folder / "Valeur statique répétée.swf"
    run("abc-edit", defaults_movie, "0", "1", loop_pcode, repeated)
    static_source = run("abc-class", repeated, "0", "0")
    assert static_source.index("public static var flag:int = 42;") < static_source.index(
        "public static var counter:int = 7;") < static_source.index("public function Probe()")
    assert "\n        flag = " not in static_source and "\n        counter = " not in static_source
    recompile(static_source, "asc-valeurs-statiques")

    loop_pcode.write_text(static_pcode.replace("pushbyte 7\n", "pushbyte 8\n"), encoding="utf-8")
    different = folder / "Valeur statique différente.swf"
    run("abc-edit", defaults_movie, "0", "1", loop_pcode, different)
    different_source = run("abc-class", different, "0", "0")
    assert "public static var counter:int = 7;" in different_source and "\n        counter = 8;" in different_source

    loop_pcode.write_text(""".stack 2
.locals 2
.scope 0 0
pushbyte 19
dup
setlocal1
pushbyte 23
add_i
returnvalue
""", encoding="utf-8")
    duplicate = folder / "Duplication et inférence.swf"
    run("abc-edit", class_movie, "0", "2", loop_pcode, duplicate)
    duplicate_source = run("abc-class", duplicate, "0", "0")
    assert "var local1:int = 19;" in duplicate_source and "return int(local1 + 23);" in duplicate_source
    recompile(duplicate_source, "asc-duplication")

    # A kill snapshots a live operand, but must keep the literal key of newobject.
    loop_pcode.write_text(""".stack 2
.locals 2
.scope 0 0
pushbyte 42
setlocal1
pushstring 4
getlocal1
kill 1
newobject 1
getproperty 3
convert_i
returnvalue
""", encoding="utf-8")
    keys = folder / "Object keys.swf"
    run("abc-edit", class_movie, "0", "2", loop_pcode, keys)
    key_source = run("abc-class", keys, "0", "0")
    assert '"value": savedValue' in key_source and " = local1;" in key_source, key_source
    recompile(key_source, "asc-object-key")

    # A computed name cannot be written in an AS3 literal. Preserve the
    # getter already on the stack, then the order of both properties.
    loop_pcode.write_text(""".stack 5
.locals 1
.scope 0 0
getlocal0
getproperty 3
getlocal0
getproperty 3
convert_s
pushbyte 7
pushstring 4
pushbyte 42
newobject 2
getproperty 3
add_i
returnvalue
""", encoding="utf-8")
    dynamic = folder / "Computed fields.swf"
    run("abc-edit", class_movie, "0", "2", loop_pcode, dynamic)
    computed = run("abc-class", dynamic, "0", "0")
    assert computed.count("this.value") == 2, computed
    assert computed.index(" = this.value;") < computed.index(" = 7;") < computed.index('["value"] = 42;'), computed
    assert ":Object = {};" in computed, computed
    recompile(computed, "asc-computed-fields")

    # An unsigned operand still needs signed conversion. An untyped property
    # read must not be inferred from the numeric operand on its left.
    loop_pcode.write_text(""".stack 2
.locals 1
.scope 0 0
pushbyte -1
convert_u
getlocal0
getproperty 3
add_i
returnvalue
""", encoding="utf-8")
    casts_movie = folder / "signed-operands.swf"
    run("abc-edit", class_movie, "0", "2", loop_pcode, casts_movie)
    casts_source = run("abc-class", casts_movie, "0", "0")
    assert "return int(int(uint(-1)) + int(this.value));" in casts_source, casts_source
    recompile(casts_source, "asc-signed-operands")

    loop_pcode.write_text(""".stack 3
.locals 2
.scope 0 0
pushbyte 1
pushbyte 2
pushbyte 3
multiply_i
add_i
convert_d
convert_i
setlocal1
pushbyte 12
pushbyte 7
getlocal1
subtract_i
subtract_i
pushbyte 2
subtract_i
returnvalue
""", encoding="utf-8")
    precedence_movie = folder / "Priorité des opérateurs.swf"
    run("abc-edit", class_movie, "0", "2", loop_pcode, precedence_movie)
    precedence_source = run("abc-class", precedence_movie, "0", "0")
    assert "var local1:int = int(1 + int(2 * 3));" in precedence_source, precedence_source
    assert "return int(int(12 - int(7 - local1)) - 2);" in precedence_source, precedence_source
    recompile(precedence_source, "asc-priorite-operateurs")

    loop_pcode.write_text(""".stack 1
.locals 1
.scope 0 0
getlocal0
getproperty 3
iffalse alternate
pushfalse
jump check
alternate: pushtrue
check: iffalse otherwise
pushbyte 10
jump result
otherwise: pushbyte 20
result: convert_i
returnvalue
""", encoding="utf-8")
    nested_movie = folder / "conditional-test.swf"
    run("abc-edit", class_movie, "0", "2", loop_pcode, nested_movie)
    nested_source = run("abc-class", nested_movie, "0", "0")
    assert "return int((this.value ? false : true) ? 10 : 20);" in nested_source, nested_source
    recompile(nested_source, "asc-condition-imbriquee")

    loop_pcode.write_text(""".stack 2
.locals 1
.scope 0 0
pushtrue
dup
iftrue and_test
pop
pushfalse
and_test: dup
iffalse end
pop
pushfalse
end: convert_i
returnvalue
""", encoding="utf-8")
    logical_movie = folder / "Priorité logique.swf"
    run("abc-edit", class_movie, "0", "2", loop_pcode, logical_movie)
    logical_source = run("abc-class", logical_movie, "0", "0")
    assert "return int((true || false) && false);" in logical_source, logical_source

    loop_pcode.write_text(""".stack 2
.locals 2
.scope 0 0
pushbyte 0
setlocal1
jump test
boucle: inclocal_i 1
test: getlocal1
pushbyte 3
iflt boucle
getlocal1
returnvalue
""", encoding="utf-8")
    loop_movie = folder / "Boucle.swf"
    run("abc-edit", class_movie, "0", "2", loop_pcode, loop_movie)
    reconstructed = run("abc-class", loop_movie, "0", "0")
    assert "var local1:* = 0;" in reconstructed
    assert "while (local1 < 3)\n" in reconstructed
    assert "return local1;" in reconstructed
    assert "3 corps reconstruits" in run("abc-coverage", loop_movie, "0")
    assert 'label="iflt"' in run("abc-graph", loop_movie, "0", "2")
    recompile(reconstructed, "asc-boucle")
    for op, direction in (("increment_i", "++"), ("decrement_i", "--")):
        counted = folder / (op + ".swf")
        code = loop_pcode.read_text(encoding="utf-8").replace("inclocal_i 1", f"label\ngetlocal1\n{op}\nconvert_i\nsetlocal1")
        counted_code = folder / (op + ".pcode")
        counted_code.write_text(code, encoding="utf-8")
        run("abc-edit", class_movie, "0", "2", counted_code, counted)
        count_source = run("abc-class", counted, "0", "0")
        assert f"for (var local1:int = 0; local1 < 3; local1{direction})" in count_source, count_source
        recompile(count_source, "asc-" + op)
    class_project = folder / "projet-classes"
    run("export-project", loop_movie, class_project)
    assert (class_project / "as3" / "demo" / "Probe.as").read_text(encoding="utf-8") == reconstructed

    loop_pcode.write_text(""".stack 2
.locals 2
.scope 0 0
pushbyte 0
setlocal1
jump test
boucle: getlocal1
pushbyte 2
ifne suite
jump sortie
suite: inclocal_i 1
test: getlocal1
pushbyte 3
iflt boucle
sortie: getlocal1
returnvalue
""", encoding="utf-8")
    break_movie = folder / "Sortie de boucle.swf"
    run("abc-edit", class_movie, "0", "2", loop_pcode, break_movie)
    break_source = run("abc-class", break_movie, "0", "0")
    assert "break;" in break_source and "return local1;" in break_source, break_source
    recompile(break_source, "asc-sortie-boucle")

    activation_movie = folder / "Activation.swf"
    activation_abc = class_abc[:-1] + bytes([1, 3, 0, 1, 4, 0])
    activation_body = class_header + tag(82, abc_header + activation_abc) + class_suffix
    activation_movie.write_bytes(swf(b"FWS", activation_body, activation_body))
    loop_pcode.write_text(""".stack 2
.locals 2
.scope 0 2
getlocal0
pushscope
newactivation
dup
setlocal1
pushscope
getscopeobject 1
pushbyte 42
setslot 1
getlocal1
getslot 1
returnvalue
""", encoding="utf-8")
    edited_activation = folder / "Activation éditée.swf"
    run("abc-edit", activation_movie, "0", "2", loop_pcode, edited_activation)
    activation_source = run("abc-class", edited_activation, "0", "0")
    assert "var value:int = 42;" in activation_source, activation_source
    assert "return value;" in activation_source, activation_source
    recompile(activation_source, "asc-activation")

    # A previous read must keep the original declaration and initialization order.
    delayed = folder / "delayed-slot.swf"
    earlier_read = loop_pcode.read_text(encoding="utf-8").replace(
        "getscopeobject 1\npushbyte 42", "getscopeobject 1\ngetslot 1\npop\ngetscopeobject 1\npushbyte 42")
    delayed_code = folder / "delayed.pcode"
    delayed_code.write_text(earlier_read, encoding="utf-8")
    run("abc-edit", activation_movie, "0", "2", delayed_code, delayed)
    delayed_source = run("abc-class", delayed, "0", "0")
    assert "var value:int;" in delayed_source and "value = 42;" in delayed_source, delayed_source

    no_default = folder / "Initialisation implicite d’une variable capturée.swf"
    activation_code = loop_pcode.read_text(encoding="utf-8").replace(
        "getscopeobject 1\npushbyte 42", "getscopeobject 1\npushbyte 0\nsetslot 1\ngetscopeobject 1\npushbyte 42")
    loop_pcode.write_text(activation_code, encoding="utf-8")
    run("abc-edit", activation_movie, "0", "2", loop_pcode, no_default)
    assert "value = 0;" not in run("abc-class", no_default, "0", "0")

    shared_exit = folder / "Retour partagé.swf"
    loop_pcode.write_text(""".stack 1
.locals 1
.scope 0 1
getlocal0
pushscope
getlocal0
iffalse done
getlocal0
iffalse other
jump done
other: getlocal0
iftrue done
pushbyte 42
returnvalue
done: returnvoid
""", encoding="utf-8")
    run("abc-edit", class_movie, "0", "1", loop_pcode, shared_exit)
    shared_exit_source = run("abc-source", shared_exit, "0", "1")
    assert shared_exit_source.count("if (") == 3 and "return 42;" in shared_exit_source, shared_exit_source
    assert "Reconstruction indisponible" not in shared_exit_source, shared_exit_source

    loop_pcode.write_text(""".stack 1
.locals 1
.scope 0 0
pushbyte 1
lookupswitch defaut premier second
premier: pushbyte 2
returnvalue
second: pushbyte 3
returnvalue
defaut: pushbyte 0
returnvalue
""", encoding="utf-8")
    switch_movie = folder / "Switch.swf"
    run("abc-edit", class_movie, "0", "2", loop_pcode, switch_movie)
    switch_source = run("abc-class", switch_movie, "0", "0")
    assert "switch (int(1))" in switch_source and "case 1:" in switch_source and "default:" in switch_source
    assert "Corps AVM2 non reconstruit" not in switch_source
    recompile(switch_source, "asc-switch")

    loop_pcode.write_text(""".stack 2
.locals 2
.scope 0 0
jump tests
premier: pushbyte 14
returnvalue
second: pushbyte 20
returnvalue
defaut: pushbyte 0
returnvalue
tests: pushstring 1
setlocal1
pushstring 1
getlocal1
ifstrictne autre
pushbyte 0
jump repartition
autre: pushstring 2
getlocal1
ifstrictne manque
pushbyte 1
jump repartition
manque: jump index_defaut
pushbyte 2
jump repartition
index_defaut: pushbyte 2
repartition: kill 1
lookupswitch defaut premier second defaut
""", encoding="utf-8")
    string_switch = folder / "Switch chaînes.swf"
    run("abc-edit", class_movie, "0", "2", loop_pcode, string_switch)
    switch_source = run("abc-class", string_switch, "0", "0")
    assert 'switch ("demo")' in switch_source and 'case "demo":' in switch_source and 'case "Probe":' in switch_source, switch_source
    recompile(switch_source, "asc-switch-chaines")

    loop_pcode.write_text(""".stack 2
.locals 1
.scope 0 0
dxns 1
findpropstrict 6
pushstring 2
constructprop 6 1
getdescendants 3
convert_i
returnvalue
""", encoding="utf-8")
    xml_movie = folder / "E4X.swf"
    run("abc-edit", class_movie, "0", "2", loop_pcode, xml_movie)
    xml_source = run("abc-class", xml_movie, "0", "0")
    assert 'default xml namespace = "demo";' in xml_source and '..value' in xml_source, xml_source
    recompile(xml_source, "asc-e4x")

    for label, opcode, coercion, statement in (
        ("nextname", "nextname", "coerce_a", "for (local3 in [42])"),
        ("nextvalue-uint", "nextvalue", "convert_u", "local3 = uint(item);"),
        ("nextvalue", "nextvalue", "coerce_a", "for each (local3 in [42])"),
    ):
        loop_pcode.write_text(f""".stack 2
.locals 4
.scope 0 0
pushbyte 0
setlocal1
pushbyte 42
newarray 1
setlocal2
jump test
corps: label
getlocal2
getlocal1
{opcode}
{coercion}
setlocal3
test: hasnext2 2 1
iftrue corps
kill 2
kill 1
pushbyte 42
returnvalue
""", encoding="utf-8")
        enumeration = folder / f"{label}.swf"
        run("abc-edit", class_movie, "0", "2", loop_pcode, enumeration)
        source = run("abc-class", enumeration, "0", "0")
        assert statement in source and "Corps AVM2 non reconstruit" not in source, source
        assert "local2" not in source and "local1" not in source, source
        recompile(source, f"asc-{label}")

    # A backwards exit forces the graph renderer, but the self-contained
    # enumeration should still be valid AS3 with no runtime helper calls.
    irregular = loop_pcode.read_text(encoding="utf-8").replace(
        "pushbyte 0", "jump begin\nexit: label\nreturnvalue\nbegin: pushbyte 0", 1)
    irregular = irregular.replace("pushbyte 42\nreturnvalue", "pushbyte 42\njump exit")
    irregular_pcode = folder / "irregular.pcode"
    irregular_pcode.write_text(irregular, encoding="utf-8")
    irregular_movie = folder / "irregular.swf"
    run("abc-edit", class_movie, "0", "2", irregular_pcode, irregular_movie)
    irregular_source = run("abc-class", irregular_movie, "0", "0")
    assert "for each (local3 in local2)" in irregular_source and "__flashstudio" not in irregular_source, irregular_source
    recompile(irregular_source, "asc-graph-enumeration")

    # An explicit loop back edge must not prevent reordering disjoint
    # unconditional fragments inside the loop.
    shuffled = """.stack 2
.locals 6
.scope 0 1
pushfalse
pushtrue
setlocal 4
setlocal 5
getlocal0
pushscope
pushbyte 0
setlocal1
pushbyte 42
newarray 1
setlocal2
jump test
repeat: label
getlocal 4
iftrue body
update: label
getlocal3
convert_i
setlocal3
jump test
body: getlocal2
getlocal1
nextvalue
coerce_a
setlocal3
jump update
test: hasnext2 2 1
iftrue repeat
kill 2
kill 1
getlocal3
convert_i
returnvalue
"""
    irregular_pcode.write_text(shuffled, encoding="utf-8")
    shuffled_movie = folder / "Loop fragments.swf"
    run("abc-edit", class_movie, "0", "2", irregular_pcode, shuffled_movie)
    shuffled_source = run("abc-class", shuffled_movie, "0", "0")
    assert "for each (" in shuffled_source and "int(local3)" in shuffled_source, shuffled_source
    recompile(shuffled_source, "asc-shuffled-enumeration")

    typed_enumeration = loop_pcode.read_text(encoding="utf-8").replace(
        "coerce_a\nsetlocal3", "coerce 4\ndup\nsetlocal3\nconvert_i\nsetlocal3")
    loop_pcode.write_text(typed_enumeration, encoding="utf-8")
    typed_movie = folder / "Énumération typée.swf"
    run("abc-edit", class_movie, "0", "2", loop_pcode, typed_movie)
    typed_source = run("abc-class", typed_movie, "0", "0")
    assert "for each (var item:* in [42])" in typed_source and "local3 = int(item);" in typed_source, typed_source
    recompile(typed_source, "asc-enumeration-typee")

    update_code = folder / "update.pcode"
    field_update = """.stack 2
.locals 3
.scope 0 0
getlocal0
dup
setlocal1
getproperty 3
increment_i
setlocal2
getlocal1
getlocal2
setproperty 3
kill 2
kill 1
pushbyte 42
returnvalue
"""
    update_code.write_text(field_update, encoding="utf-8")
    updated_movie = folder / "field-update.swf"
    run("abc-edit", class_movie, "0", "2", update_code, updated_movie)
    updated_source = run("abc-class", updated_movie, "0", "0")
    assert "this.value++;" in updated_source and "local1" not in updated_source, updated_source
    recompile(updated_source, "asc-field-update")

    # The receiver also escapes the update. Keep its explicit assignment.
    reused_code = field_update.replace("kill 1", "getlocal1\npop\nkill 1")
    update_code.write_text(reused_code, encoding="utf-8")
    reused_movie = folder / "reused-receiver.swf"
    run("abc-edit", class_movie, "0", "2", update_code, reused_movie)
    reused_source = run("abc-class", reused_movie, "0", "0")
    assert "this.value++;" not in reused_source and "local1" in reused_source, reused_source

    loop_pcode.write_text(""".stack 2
.locals 2
.scope 0 0
pushbyte 0
convert_u
setlocal1
getlocal1
convert_d
dup
increment
convert_u
setlocal1
convert_i
returnvalue
""", encoding="utf-8")
    post_increment = folder / "Indice postfixé.swf"
    run("abc-edit", class_movie, "0", "2", loop_pcode, post_increment)
    postfix_source = run("abc-class", post_increment, "0", "0")
    assert "var savedValue1:* = Number(local1);" in postfix_source, postfix_source
    assert "return int(savedValue1);" in postfix_source, postfix_source
    recompile(postfix_source, "asc-increment-postfixe")

    loop_pcode.write_text(""".stack 2
.locals 2
.scope 0 0
.anchor interieur fin 1
pushbyte 1
setlocal1
getlocal1
pushbyte 0
ifeq fin
pushbyte 7
returnvalue
jump interieur
fin: pushbyte 9
returnvalue
""", encoding="utf-8")
    dead_jump = folder / "Saut inatteignable.swf"
    run("abc-edit", class_movie, "0", "2", loop_pcode, dead_jump)
    dead_jump_source = run("abc-class", dead_jump, "0", "0")
    assert "return 7;" in dead_jump_source and "return 9;" in dead_jump_source, dead_jump_source
    recompile(dead_jump_source, "asc-saut-inatteignable")

    loop_pcode.write_text(""".stack 3
.locals 3
.scope 0 3
.exception debut fin gestion 0 0
getlocal0
pushscope
debut: pushbyte 4
setlocal1
fin: jump suite
gestion: getlocal0
pushscope
newcatch 0
dup
setlocal2
dup
pushscope
swap
setslot 1
getlocal2
getslot 1
convert_i
setlocal1
popscope
kill 2
suite: getlocal1
returnvalue
""", encoding="utf-8")
    catch_movie = folder / "Exceptions.swf"
    run("abc-edit", class_movie, "0", "2", loop_pcode, catch_movie)
    catch_source = run("abc-class", catch_movie, "0", "0")
    assert "try\n" in catch_source and "catch (error:*)" in catch_source and "int(error)" in catch_source
    assert "local2" not in catch_source, catch_source
    recompile(catch_source, "asc-exceptions")

    catch_code = loop_pcode.read_text(encoding="utf-8")
    region = catch_code[catch_code.index("debut:"):catch_code.index("suite:")].replace("gestion:", "rescue:")
    second_region = (region.replace("debut", "next_start").replace("fin", "next_end")
                     .replace("rescue", "next_rescue").replace("suite", "complete").replace("newcatch 0", "newcatch 1"))
    two_catches = catch_code[:catch_code.index("debut:")].replace(
        ".exception debut fin gestion 0 0", ".exception debut fin rescue 0 0\n.exception next_start next_end next_rescue 0 0")
    two_catches += region + "suite: nop\n" + second_region + "complete: getlocal1\nreturnvalue\n"
    loop_pcode.write_text(two_catches, encoding="utf-8")
    twice = folder / "Exceptions successives.swf"
    run("abc-edit", class_movie, "0", "2", loop_pcode, twice)
    both_blocks = run("abc-class", twice, "0", "0")
    assert both_blocks.count("catch (error:*)") == 2
    assert "local2" not in both_blocks, both_blocks
    recompile(both_blocks, "asc-exceptions-successives")

    reclaimed = catch_code.replace("suite: getlocal1", "suite: getlocal1\nsetlocal2\ngetlocal2")
    loop_pcode.write_text(reclaimed, encoding="utf-8")
    reused = folder / "reused-catch-register.swf"
    run("abc-edit", class_movie, "0", "2", loop_pcode, reused)
    reused_source = run("abc-class", reused, "0", "0")
    assert "var local2:" in reused_source and "return local2;" in reused_source, reused_source
    recompile(reused_source, "asc-catch-register-reuse")

    opaque_code = catch_code.replace(".locals 3", ".locals 5").replace(
        "getlocal0\npushscope\ndebut: pushbyte 4",
        "pushfalse\npushtrue\nswap\njump stores\npushbyte 99\npop\npushnull\npop\n"
        "stores: setlocal3\nsetlocal 4\ngetlocal0\npushscope\ndebut: getlocal3\n"
        "iftrue parasite\npushbyte 4\njump affecter\nparasite: pushbyte 7\naffecter: nop", 1)
    loop_pcode.write_text(opaque_code, encoding="utf-8")
    opaque_catch = folder / "Exceptions obfusquées.swf"
    cleaned_catch = folder / "Exceptions désobfusquées.swf"
    run("abc-edit", class_movie, "0", "2", loop_pcode, opaque_catch)
    assert run("obfuscation-info", opaque_catch).strip() == "1"
    run("deobfuscate", opaque_catch, cleaned_catch)
    clean_catch_source = run("abc-class", cleaned_catch, "0", "0")
    assert "try\n" in clean_catch_source and "catch (error:*)" in clean_catch_source
    assert run("abc-class", opaque_catch, "0", "0") == clean_catch_source
    assert "0 en échec" in run("abc-audit", cleaned_catch, "0")
    recompile(clean_catch_source, "asc-desobfuscation-exceptions")

    guarded_code = catch_code.replace(
        "pushscope\ndebut:", "pushscope\npushbyte 0\nsetlocal1\ngetlocal1\niffalse suite\ndebut:", 1)
    loop_pcode.write_text(guarded_code, encoding="utf-8")
    guarded_movie = folder / "Exceptions dans une condition.swf"
    run("abc-edit", class_movie, "0", "2", loop_pcode, guarded_movie)
    guarded_source = run("abc-class", guarded_movie, "0", "0")
    assert "if (local1)\n" in guarded_source and "catch (error:*)" in guarded_source, guarded_source
    recompile(guarded_source, "asc-exceptions-conditionnelles")

    loop_pcode.write_text(""".stack 1
.locals 1
.scope 0 0
jump relais
pushbyte 99
returnvalue
relais: jump resultat
resultat: pushbyte 42
returnvalue
""", encoding="utf-8")
    run("abc-edit", path, "8", "0", loop_pcode, loop_movie)
    simplified = run("abc-simplify", loop_movie, "8", "0")
    assert "Instructions inaccessibles retirées (3) · destinations redirigées (1)" in simplified
    assert "pushbyte 99" not in simplified
    loop_pcode.write_text(simplified, encoding="utf-8")
    cleaned = folder / "Nettoyé.swf"
    run("abc-edit", loop_movie, "8", "0", loop_pcode, cleaned)
    assert "return 42;" in run("abc-source", cleaned, "8", "0")

    loop_pcode.write_text(""".stack 1
.locals 1
.scope 0 0
pushtrue
iftrue vivant
pushbyte 99
returnvalue
vivant: pushbyte 42
returnvalue
""", encoding="utf-8")
    run("abc-edit", path, "8", "0", loop_pcode, loop_movie)
    simplified = run("abc-simplify", loop_movie, "8", "0")
    assert "Branchements à booléen constant simplifiés (1)" in simplified
    assert "pushbyte 99" not in simplified and "iftrue" not in simplified

    method = folder / "méthode.pcode"
    edited_abc = folder / "abc-modifié.swf"
    source = run("abc-pcode", path, "8", "0")
    for line_ending in ("\n", "\r\n", "\r"):
        method.write_bytes(source.replace("\n", line_ending).encode("utf-8"))
        run("abc-edit", path, "8", "0", method, edited_abc)
        assert edited_abc.read_bytes() == plain
    method.write_text(""".stack 1
.locals 1
.scope 0 0
debut:
    pushtrue
    iffalse resultat
    pushshort 300
    returnvalue
resultat:
    pushbyte 5
    returnvalue
""", encoding="utf-8")
    run("abc-edit", path, "8", "0", method, edited_abc)
    assert "return 300;" in run("abc-source", edited_abc, "8", "0")
    assert "if (true)" in run("abc-source", edited_abc, "8", "0")
    assert "iffalse L0009" in run("abc-pcode", edited_abc, "8", "0")
    invalid = folder / "refusé.swf"
    method.write_text(method.read_text(encoding="utf-8").replace("iffalse resultat", "iffalse absent"), encoding="utf-8")
    run("abc-edit", path, "8", "0", method, invalid, ok=False)
    assert not invalid.exists()
    method.write_text(""".stack 1
.locals 1
.scope 0 0
.exception debut fin gestion 0 0
debut: pushbyte 0
    lookupswitch defaut premier
premier: pushshort 301
    returnvalue
defaut: pushbyte -5
    returnvalue
fin:
gestion: pop
    returnvoid
""", encoding="utf-8")
    run("abc-edit", path, "8", "0", method, edited_abc)
    view = run("abc-pcode", edited_abc, "8", "0")
    assert "lookupswitch L" in view and ".exception L0000 L" in view
    method.write_text(view, encoding="utf-8")
    roundtrip = folder / "abc-aller-retour.swf"
    run("abc-edit", edited_abc, "8", "0", method, roundtrip)
    assert roundtrip.read_bytes() == edited_abc.read_bytes()
    method.write_text(""".stack 1
.locals 1
.scope 0 0
.anchor interieur numero 2
numero: pushshort -240
    returnvalue
    jump interieur
    jump fin
fin:
""", encoding="utf-8")
    run("abc-edit", path, "8", "0", method, edited_abc)
    patched = run("abc-pcode", edited_abc, "8", "0")
    assert ".anchor L0002 L0000 2" in patched
    assert "pushshort 4294967056  ; -240" in patched
    method.write_text(patched, encoding="utf-8")
    run("abc-edit", edited_abc, "8", "0", method, roundtrip)
    assert roundtrip.read_bytes() == edited_abc.read_bytes()
    method.write_text("nouveauNom", encoding="utf-8")
    run("abc-string", path, "8", "1", method, edited_abc)
    assert "function nouveauNom():*" in run("abc-list", edited_abc, "8")
    exported_abc = folder / "démo.abc"
    run("export", path, "8", exported_abc)
    run("abc-replace", path, "8", exported_abc, roundtrip)
    assert roundtrip.read_bytes() == plain
    packed = folder / "compressé.swf"
    run("compress", path, packed)
    assert packed.read_bytes().startswith(b"CWS")
    run("unpack", packed, unpacked)
    assert unpacked.read_bytes() == plain
    xml = folder / "document.xml"
    run("export-xml", path, xml)
    assert etree.parse(xml).getroot().attrib["version"] == "15"
    run("import-xml", xml, unpacked)
    assert unpacked.read_bytes() == plain
    unsafe = folder / "dtd.xml"
    unsafe.write_text('<!DOCTYPE swf [<!ENTITY x SYSTEM "file:///C:/invalid">]><swf version="15" frame-header=""/>')
    run("import-xml", unsafe, unpacked, ok=False)

    svg = folder / "trace.svg"
    run("export", path, "2", svg)
    root = etree.parse(svg).getroot()
    assert root.attrib["viewBox"] == "0 0 880 880"
    assert root[0].attrib["fill"] == "#FFBA72"
    assert root[0].attrib["d"] == "M0 0L880 0L880 880L0 880L0 0Z"
    frame = folder / "scène.svg"
    run("frame", path, "1", frame)
    stage = etree.parse(frame).getroot()
    assert stage.attrib["viewBox"] == "0 0 12800 7200"
    assert any(element.get("fill") == "#FFBA72" for element in stage.iter("{http://www.w3.org/2000/svg}path"))
    assert "data:image/png;base64," in frame.read_text(encoding="utf-8")
    shape_png = folder / "forme.png"
    run("image", path, "2", shape_png)
    encoded = shape_png.read_bytes()
    assert struct.unpack_from(">II", encoded, 16) == (44, 44)
    data = encoded.index(b"IDAT")
    size, = struct.unpack_from(">I", encoded, data - 4)
    pixels = zlib.decompress(encoded[data + 4 : data + 4 + size])
    middle = 22 * (1 + 44 * 4) + 1 + 22 * 4
    assert pixels[middle : middle + 4] == bytes([255, 186, 114, 255])
    run("image", path, "2", shape_png, "2")
    assert struct.unpack_from(">II", shape_png.read_bytes(), 16) == (88, 88)
    raster_frame = folder / "scene.png"
    run("frame", path, "1", raster_frame)
    assert struct.unpack_from(">II", raster_frame.read_bytes(), 16) == (640, 360)
    visual_batch = folder / "visuels-svg"
    run("export-visuals", path, visual_batch, ".svg")
    assert (visual_batch / "000002-DefineShape.svg").read_bytes() == svg.read_bytes()
    run("export-visuals", path, visual_batch, ".svg", ok=False)
    assert "clip-texture-17" in frame.read_text(encoding="utf-8")
    run("frame", path, "2", frame, ok=False)

    editable = folder / "textes.swf"
    edited = folder / "textes-modifiés.swf"
    new_text = folder / "texte.txt"
    new_text.write_text("Remplacé ✓", encoding="utf-8")
    edit_tag = tag(37, struct.pack("<H", 1) + rectangle(300, 200) + b"\x00\x00variable\x00")
    font = tag(48, b"\x02\x00\x04\x00\x01X\x01\x00\x04\x00\x06\x00\x00\x00A\x00")
    static = tag(11, struct.pack("<H", 3) + rectangle(300, 200) + b"\x00\x01\x01" +
                 struct.pack("<BHHBB", 0x88, 2, 240, 1, 0) + b"\x00")
    text_body = rectangle(400, 400) + struct.pack("<HH", 6144, 1) + edit_tag + font + static
    text_body += shape(character=4, gradient=True) + tag(1) + tag(0)
    editable.write_bytes(swf(b"FWS", text_body, text_body))
    run("replace-text", editable, "0", new_text, edited)
    output_text = folder / "extrait.txt"
    run("export", edited, "0", output_text)
    assert output_text.read_text(encoding="utf-8") == "Remplacé ✓"
    run("export", edited, "2", output_text)
    assert output_text.read_bytes() == b"A"
    sheet = folder / "Glyphes.svg"
    run("font-preview", editable, "1", sheet)
    assert "U+0041" in sheet.read_text(encoding="utf-8")

    glyph = [(1, 4), (0, 4), (2, 6), (1, 1)]
    for vertical, move in [(0, 480), (1, -720), (0, -480), (1, 720)]:
        glyph.extend([(1, 1), (1, 1), (9, 4), (0, 1), (vertical, 1), (move, 11)])
    glyph = bits(*glyph, (0, 6))
    embedded_font = tag(48, struct.pack("<HBBBcHHH", 2, 4, 0, 1, b"X", 1, 4, 4 + len(glyph)) + glyph + b"A\x00")
    font_field = tag(37, struct.pack("<H", 1) + rectangle(1900, 720) + b"\x81\x01" + struct.pack("<HH", 2, 320) + b"field\x00AA\x00")
    font_movie = folder / "Police incorporée.swf"
    font_body = rectangle(2400, 1200) + struct.pack("<HH", 6144, 1) + embedded_font + font_field
    font_body += tag(26, struct.pack("<BHHB", 6, 1, 1, 0)) + tag(1) + tag(0)
    font_movie.write_bytes(swf(b"FWS", font_body, font_body))
    font_web = folder / "html5-police"
    run("export-html5", font_movie, font_web)
    font_scene = json.loads((font_web / WEB_BUNDLE / "scene.json").read_bytes())
    assert font_scene["assets"]["1"]["fontId"] == 2 and font_scene["assets"]["1"]["embedFonts"]
    font_bytes = (font_web / WEB_BUNDLE / font_scene["fonts"]["2"]["url"]).read_bytes()
    assert font_bytes[:4] == b"\x00\x01\x00\x00"
    assert sum(item[0] for item in struct.iter_unpack(">I", font_bytes)) & 0xffffffff == 0xb1b0afba

    static_edit = folder / "Texte statique modifié.swf"
    new_text.write_text("AA\nA", encoding="utf-8")
    run("replace-text", edited, "2", new_text, static_edit)
    run("export", static_edit, "2", output_text)
    assert output_text.read_bytes() == b"AA\nA"
    new_text.write_text("B", encoding="utf-8")
    run("replace-text", static_edit, "2", new_text, edited, ok=False)
    gradient = folder / "dégradé.svg"
    run("export", edited, "3", gradient)
    assert 'fill="url(#gradient-4-1)"' in gradient.read_text(encoding="utf-8")

    png = folder / "pixels.png"
    run("export", path, "7", png)
    png_bytes = png.read_bytes()
    assert png_bytes.startswith(b"\x89PNG\r\n\x1a\n")
    assert png_bytes[16:24] == struct.pack(">II", 2, 1)
    offset = 8
    while offset < len(png_bytes):
        length = struct.unpack_from(">I", png_bytes, offset)[0]
        name = png_bytes[offset + 4:offset + 8]
        chunk = png_bytes[offset + 8:offset + 8 + length]
        crc = struct.unpack_from(">I", png_bytes, offset + 8 + length)[0]
        assert zlib.crc32(name + chunk) == crc
        if name == b"IDAT":
            assert zlib.decompress(chunk) == bytes([0, 240, 100, 60, 255, 0, 0, 255, 128])
        offset += length + 12
    for suffix, signature in [(".bmp", b"BM"), (".jpg", b"\xff\xd8"), (".tif", b"II*\x00")]:
        converted = png.with_suffix(suffix)
        run("image", path, "7", converted)
        assert converted.read_bytes().startswith(signature)

    # A uniform grey JPEG with a separate opacity ramp. In Flash Player the
    # red samples on black are 0, 8, 32, 64, 64, 64, 64, 64 for both tags.
    # Generate the JPEG with the CLI so the suite needs no imaging library.
    alpha_movie = folder / "alpha.swf"
    alpha_png = folder / "alpha.png"
    alpha_jpeg = folder / "grey.jpg"

    def bitmap_movie(bitmap_tag):
        body = rectangle(160, 160) + struct.pack("<HH", 25 * 256, 1) + bitmap_tag + tag(1) + tag(0)
        alpha_movie.write_bytes(swf(b"FWS", body, body))

    grey = struct.pack("<HBHH", 1, 5, 8, 8) + zlib.compress(bytes([255, 64, 64, 64]) * 64)
    bitmap_movie(tag(36, grey))
    run("image", alpha_movie, "0", alpha_jpeg)
    jpeg = alpha_jpeg.read_bytes()
    ramp = bytes([0, 8, 32, 64, 100, 128, 220, 255])
    for code, deblock in [(35, b""), (90, b"\x00\x00")]:
        payload = struct.pack("<HI", 1, len(jpeg) + len(deblock)) + deblock + jpeg
        bitmap_movie(tag(code, payload + zlib.compress(ramp * 8)))
        run("export", alpha_movie, "0", alpha_png)
        encoded = alpha_png.read_bytes()
        start = encoded.index(b"IDAT") + 4
        length, = struct.unpack_from(">I", encoded, start - 8)
        scanlines = zlib.decompress(encoded[start:start + length])
        assert len(scanlines) == 8 * 33
        for y in range(8):
            assert scanlines[33 * y] == 0
            for x, opacity in enumerate(ramp):
                offset = 33 * y + 1 + x * 4
                r, g, b, a = scanlines[offset:offset + 4]
                assert a == opacity and (a or r == g == b == 0)
                assert all(abs(round(c * a / 255) - min(64, a)) <= 1 for c in (r, g, b))

    image_edit, imported_bitmap = folder / "Image remplacée.swf", folder / "Image réextraite.png"
    run("replace-image", path, "7", png, image_edit)
    run("export", image_edit, "7", imported_bitmap)
    assert imported_bitmap.read_bytes() == png_bytes
    assert "DefineBitsLossless2\t" in run("list", image_edit)

    wav = folder / "son.wav"
    run("export", path, "9", wav)
    with wave.open(str(wav), "rb") as sound:
        assert (sound.getframerate(), sound.getsampwidth(), sound.getnchannels()) == (5512, 2, 1)
        assert sound.readframes(2) == b"\x83\x13\x00\x00"

    replacement_audio = folder / "Remplacement.wav"
    samples = struct.pack("<hhh", 32767, -200, 1)
    with wave.open(str(replacement_audio), "wb") as sound:
        sound.setparams((1, 2, 44100, 3, "NONE", "not compressed"))
        sound.writeframes(samples)
    audio_edit, imported_sound = folder / "Son remplacé.swf", folder / "Son réextrait.wav"
    run("replace-sound", path, "9", replacement_audio, audio_edit)
    run("export", audio_edit, "9", imported_sound)
    with wave.open(str(imported_sound), "rb") as sound:
        assert (sound.getframerate(), sound.getnchannels(), sound.getnframes()) == (44100, 1, 3)
        assert sound.readframes(3) == samples

    binary, embedded = folder / "SWF sans signature.bin", folder / "SWF encapsulé.swf"
    binary.write_bytes(cases["zlib"][3:])
    run("replace-binary", path, "5", binary, embedded)
    preview = run("binary-preview", embedded, "5")
    assert "DefineBinaryData #8" in preview and "CWS" in preview

    exported = folder / "ressources"
    report = run("export-all", path, exported)
    assert "0 tags en échec" in report
    assert (exported / "000002-DefineShape.svg").read_bytes() == svg.read_bytes()
    assert (exported / "000007-DefineBitsLossless2.png").read_bytes() == png_bytes
    assert "return 42;" in (exported / "000008-DoABC2.as").read_text(encoding="utf-8")
    project = Path(tempfile.mkdtemp(prefix="projet-", dir=folder))
    assert "0 tags en échec" in run("export-project", path, project)
    assert (project / "film.swf").read_bytes() == plain
    assert "function demo():*" in (project / "methodes-abc.csv").read_text(encoding="utf-8")
    for name in ("film.xml", "scene.svg", "tags.csv"):
        assert (project / name).is_file()
    assert any((project / "scripts" / "abc-000008").glob("*.pcode"))
    run("export-project", path, project, ok=False)

    replacement = folder / "nouveau.bin"
    destination = folder / "édité.swf"
    output = folder / "exporté.bin"
    for data in [bytes(range(128)), b"", "contenu très court".encode()]:
        replacement.write_bytes(data)
        run("replace-binary", path, "5", replacement, destination)
        run("export", destination, "5", output)
        assert output.read_bytes() == data
        assert "return 42;" in run("decompile", destination, "8")
        path = destination

    malformed = folder / "invalide.swf"
    for content in [plain[:-1], swf(b"CWS", body, compressed[:-1] + bytes([compressed[-1] ^ 1])),
                    swf(b"FWS", body[:-2], body[:-2])]:
        malformed.write_bytes(content)
        run("info", malformed, ok=False)
    run("export", folder / "Démo.swf", "1000", output, ok=False)
    print("OK — FWS, CWS, ZWS, XML, ABC, P-code, scènes, images, projet, HTML5, textes et entrées invalides")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("--fixtures", type=Path)
    parser.add_argument("--asc", type=Path, help="Dossier contenant asc.jar et builtin.abc pour vérifier la recompilation AS3")
    args = parser.parse_args()
    asc = args.asc.resolve() if args.asc else None
    if args.fixtures:
        check(args.executable.resolve(), args.fixtures.resolve(), asc)
    else:
        artifacts = Path(__file__).resolve().parent.parent / "artifacts"
        artifacts.mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(dir=artifacts) as temporary:
            check(args.executable.resolve(), Path(temporary), asc)
