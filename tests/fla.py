"""Round-trip fixtures for editable Adobe Animate archives (no external SWF needed)."""
from pathlib import Path
import struct
import subprocess
import argparse
import json
import re
import time
import tempfile
import xml.etree.ElementTree as ET
import zipfile
import zlib

from smoke import bits, rectangle, shape, tag


def matrix(x, y, rotate=False):
    terms = [(0, 1), (0, 1)]
    if rotate:
        terms = [(1, 1), (2, 5), (0, 2), (0, 2), (1, 1), (18, 5), (65536, 18), (-65536, 18)]
    return bits(*terms, (15, 5), (x, 15), (y, 15))


def place(depth, character, x, y, name=b"", rotate=False):
    return tag(26, struct.pack("<BHH", 38 if name else 6, depth, character) +
               matrix(x, y, rotate) + (name + b"\0" if name else b""))


def movie(content, frames=1):
    body = rectangle(6400, 4800) + struct.pack("<HH", 24 * 256, frames)
    body += tag(69, b"\x08\0\0\0") + tag(9, b"\x12\x34\x56") + content + tag(0)
    return b"FWS\x0a" + struct.pack("<I", len(body) + 8) + body


def motion():
    clip = tag(39, struct.pack("<HH", 11, 2) + place(1, 10, -100, 50) + tag(1) +
               tag(26, b"\x05\x01\x00" + matrix(100, 50)) + tag(1) + tag(0))
    button = tag(34, struct.pack("<HBH", 12, 0, 0) +
                 struct.pack("<BHH", 15, 10, 1) + matrix(0, 0) + b"\0\0")
    return movie(shape() + clip + button + place(7, 11, 800, 600, b"moving") +
                 place(9, 12, 4400, 1600, b"push") + tag(43, b"start\0") + tag(1) + tag(1) +
                 tag(26, b"\x05\x07\0" + matrix(3000, 2000, True)) + tag(28, b"\x09\0") + tag(1) +
                 tag(28, b"\x07\0") + tag(1), 4)


def layered_shape():
    # Two overlapping paths each use index 1 in their own NewStyles palette.
    def square(rgb, offset, side, more):
        records = [(1, 4), (0, 4), (5, 6), (11, 5), (offset, 11), (offset, 11), (1, 1)]
        for vertical, delta in [(0, side), (1, side), (0, -side), (1, -side)]:
            records.extend([(3, 2), (9, 4), (0, 1), (vertical, 1), (delta, 11)])
        return b"\x01\x00" + rgb + b"\x00" + bits(*records, (16 if more else 0, 6))

    data = b"\x0a\0" + rectangle(880, 880)
    data += square(b"\x33\x44\x55", 0, 880, True)
    data += square(b"\x99\x88\x77", 220, 440, False)
    return movie(tag(2, data) + place(1, 10, 400, 400) + tag(1))


def hairlines():
    # A placeholder texture precedes the only used fill. One twip is a hairline.
    styles = b"\x02\x41\xff\xff\0\0\x01\x02\x03\x01\x01\0\xcc\x55\x77"
    edges = [(2, 4), (1, 4), (10, 6), (2, 2), (1, 1)]
    for vertical, delta in [(0, 880), (1, 880), (0, -880), (1, -880)]:
        edges.extend([(1, 1), (1, 1), (9, 4), (0, 1), (vertical, 1), (delta, 11)])
    edges.append((0, 6))
    data = rectangle(880, 880) + styles + bits(*edges)
    return movie(b"".join(tag(2, struct.pack("<H", i) + data) + place(i, i, 20 * i, 20 * i)
                          for i in range(1, 41)) + tag(1))


def metadata():
    xmp = (b'<x:xmpmeta xmlns:x="adobe:ns:meta/"><rdf:RDF '
           b'xmlns:rdf="http://www.w3.org/1999/02/22-rdf-syntax-ns#">'
           b'<rdf:Description rdf:about="" xmlns:dc="http://purl.org/dc/elements/1.1/">'
           b'<dc:title><rdf:Alt><rdf:li xml:lang="x-default">Example metadata</rdf:li>'
           b'</rdf:Alt></dc:title></rdf:Description></rdf:RDF></x:xmpmeta>\0')
    clip = tag(39, struct.pack("<HH", 12, 1) + place(1, 10, 0, 0) + tag(1) + tag(0))
    # One sealed property plus dynamic fields and a string-table reference.
    amf = b"\x0a\x1b\x01\x0fcaption\x06\x09A<&B\x0bother\x06\x02"
    amf += b"\x07neg\x04\xff\xff\xff\xff\x0bratio\x05" + struct.pack(">d", 1.25) + b"\x01"
    placement = struct.pack("<BBHH", 38, 0, 1, 12) + matrix(650, 400) + b"example\0"
    data = movie(tag(77, xmp) + shape() + clip + tag(94, placement + amf) + tag(1))
    return data.replace(tag(69, b"\x08\0\0\0"), tag(69, b"\x18\0\0\0"))


# Three synthetic 32 x 32 red Sorenson frames, one key and two predicted frames.
PACKETS = tuple(bytes.fromhex(value) for value in (
    "0000840010101126a2a2a2a2b5e13515151515af09a8a8a8a8ad784d454545456bc0",
    "000084081010313c", "000084141010313c"))


def screen_packets():
    # A full red block followed by two frames reusing the previous block.
    header = struct.pack(">HH", 0x3020, 0x3020)
    block = zlib.compress(bytes((0, 0, 253)) * 32 * 32)
    return (header + struct.pack(">H", len(block)) + block, header + b"\0\0", header + b"\0\0")


def video(codec=2, packets=PACKETS):
    content = tag(60, struct.pack("<HHHHBB", 12, len(packets), 32, 32, 1, codec)) + place(1, 12, 400, 500)
    for n, packet in enumerate(packets):
        if n:
            content += tag(26, struct.pack("<BHH", 17, 1, n))
        content += tag(61, struct.pack("<HH", 12, n) + packet) + tag(1)
    return movie(content, len(packets))


def media():
    pixels = bytes((255, 247, 0, 3, 128, 5, 15, 20)) * 32
    bitmap = tag(36, struct.pack("<HBHH", 5, 5, 8, 8) + zlib.compress(pixels))
    sound = tag(14, struct.pack("<HBI", 6, 0x3a, 2205) + bytes(4410))
    field = tag(37, struct.pack("<H", 7) + rectangle(3200, 600) +
                b"\x84\x00\x02\x03\x05\xff\0Hello <&>\0")
    return movie(bitmap + sound + field + shape(10, texture=5, repeat=True) + place(1, 10, 100, 140) +
                 shape(11, texture=5, repeat=True, smooth=False) + place(3, 11, 1040, 140) +
                 place(2, 7, 1200, 1600, b"message") + tag(15, struct.pack("<HBH", 6, 4, 2)) + tag(1))


def project(cli, root, filename, data):
    path = root / (filename + ".swf")
    path.write_bytes(data)
    folder = root / filename
    args = ["export-fla", path, folder]
    denied = subprocess.run([cli, "--read-only", *args], capture_output=True)
    assert denied.returncode and not folder.exists()
    subprocess.run([cli, "--owner", *args], check=True)
    previous = (folder / (filename + ".fla")).read_bytes()
    assert subprocess.run([cli, "--owner", *args], capture_output=True).returncode
    assert (folder / (filename + ".fla")).read_bytes() == previous
    with zipfile.ZipFile(folder / (filename + ".fla")) as archive:
        assert archive.testzip() is None
        if filename == "Media":
            assert len(archive.read("bin/M 6 1.dat")) == 4410
            data = archive.read("bin/M 5 1.dat")
            assert zlib.decompress(data[28:30] + data[32:-2])[:4] == bytes((255, 247, 0, 3))
        assert archive.read("mimetype") == b"application/vnd.adobe.xfl"
        return {name: ET.fromstring(archive.read(name).replace(b' xmlns="http://ns.adobe.com/xfl/2008/"', b""))
                for name in archive.namelist() if name.endswith(".xml")}


def typed_slots():
    """A document class with integer literals in Boolean and int contexts, and a nullable callback."""
    names = (b"TypedSlots", b"Sprite", b"Boolean", b"Function", b"int", b"enabled",
             b"callback", b"selectMode", b"flash.display")
    abc = bytearray(struct.pack("<HH", 16, 46) + bytes([1, 1, 1, 1 + len(names)]))
    for name in names:
        abc += bytes([len(name)]) + name
    abc += bytes([3, 0x16, 0, 0x16, 9, 1, 9])
    for index in range(1, 9):
        abc += bytes([7, 2 if index == 2 else 1, index])
    abc += bytes([4]) + bytes(12) + bytes([2, 0, 3, 5, 0, 0])  # three initializers and selectMode
    abc += bytes([0, 1, 1, 2, 1, 0, 0, 3])
    abc += bytes([6, 0, 1, 3, 0, 7, 0, 2, 4, 0, 8, 1, 0, 3])
    abc += bytes([1, 0, 1, 2, 1, 1, 4, 1, 0, 4])
    for index, code in enumerate((
        "d0 30 d0 49 00 d0 24 00 68 06 d0 24 01 24 00 4f 08 02 "
        "d0 66 07 12 04 00 00 d0 4f 07 00 47",
        "d0 30 47",
        "d0 30 65 00 60 02 30 60 02 58 00 1d 68 01 47",
        "d0 30 d0 d1 61 06 47"
    )):
        body = bytes.fromhex(code)
        abc += bytes([index, 3, 3, 0, 2, len(body)]) + body + bytes(2)
    return movie(tag(82, bytes(5) + abc) + tag(76, b"\x01\0\0\0TypedSlots\0") + tag(1))


def check(cli, root):
    project(cli, root, "TypedSlots", typed_slots())
    slots = (root / "TypedSlots/TypedSlots.as").read_text(encoding="utf-8")
    assert "this.enabled = false;" in slots and "this.selectMode(true, 0);" in slots
    assert "if (this.callback !== null)" in slots and slots.count("this.callback();") == 1
    files = project(cli, root, "Motion", motion())
    doc = files["DOMDocument.xml"]
    assert doc.get("width") == "320" and doc.get("height") == "240"
    assert doc.get("frameRate") == "24" and doc.get("backgroundColor") == "#123456"
    layers = doc.findall(".//DOMLayer")
    assert [l.get("name") for l in layers] == ["Labels", "Depth_9", "Depth_7"]
    assert layers[0].find(".//DOMFrame").get("name") == "start"
    frames = layers[-1].findall(".//DOMFrame")
    assert [f.get("duration") for f in frames] == ["2", "1", "1"]
    assert frames[1].find(".//DOMSymbolInstance").get("name") == "moving"
    assert tuple(frames[1].find(".//Matrix").attrib.values()) == ("0", "1", "-1", "0", "150", "100")
    assert len(frames[2].find("elements")) == 0
    assert [m.get("tx") for m in files["LIBRARY/Clip_11.xml"].iter("Matrix")] == ["-5", "5"]
    assert len(files["LIBRARY/Button_12.xml"].findall(".//DOMFrame")) == 4
    assert files["LIBRARY/Shape_10.xml"].find(".//Edge").get("edges") == "!0 0|880 0|880 880|0 880|0 0"
    mask = tag(26, struct.pack("<BHH", 70, 2, 10) + matrix(0, 0) + struct.pack("<H", 3))
    files = project(cli, root, "Mask", movie(shape() + shape(15, True) + mask + place(3, 15, 300, 0) + tag(1)))
    layers = files["DOMDocument.xml"].findall(".//DOMLayer")
    assert layers[0].get("layerType") == "mask" and layers[1].get("parentLayerIndex") == "0"
    assert len(files["LIBRARY/Shape_15.xml"].findall(".//GradientEntry")) == 2

    files = project(cli, root, "Hairlines", hairlines())
    art = files["LIBRARY/Shape_1.xml"]
    assert art.find(".//SolidStroke").get("solidStyle") == "hairline"
    assert art.find(".//BitmapFill") is None
    assert art.find(".//Edge").get("fillStyle0") == "1"
    assert art.find(".//FillStyle").get("index") == "1"

    files = project(cli, root, "Layered", layered_shape())
    layers = files["LIBRARY/Shape_10.xml"].findall(".//DOMLayer")
    assert [l.find(".//SolidColor").get("color") for l in layers] == ["#998877", "#334455"]
    assert all(len(l.findall(".//DOMShape")) == 1 for l in layers)

    files = project(cli, root, "Metadata", metadata())
    assert files["META-INF/metadata.xml"].find(".//{*}li").text == "Example metadata"
    assert files["PublishSettings.xml"].findtext(".//IncludeXMP") == "1"
    doc = files["DOMDocument.xml"]
    properties = {e.get("n"): e.get("v") for e in doc.findall(".//DOMSymbolInstance/persistentData/PD")}
    assert properties["caption"] == properties["other"] == "A<&B"
    assert properties["neg"] == "-1" and properties["ratio"] == "1.25"
    assert doc.find("./persistentData/PD").get("n") == "PUB_PRST_DATA_EMBED_SWF_"
    assert properties["PUB_PRST_DATA_EMBED_SWF_ratio"] == "1"

    # Invalid AMF references and XML declarations must stay out of native project XML.
    rejected = root / "BadMetadata.swf"
    rejected.write_bytes(metadata().replace(b"other\x06\x02", b"other\x06\x7e")
                         .replace(b"<x:xmpmeta ", b"<!DOCTYPE  ", 1))
    out = root / "BadMetadata"
    assert subprocess.run([cli, "--owner", "export-fla", rejected, out], capture_output=True).returncode == 3
    assert next((out / "metadata").glob("*.xmp")).read_bytes().startswith(b"<!DOCTYPE")
    assert b"other\x06\x7e" in next((out / "metadata").glob("*.amf")).read_bytes()
    with zipfile.ZipFile(out / "BadMetadata.fla") as archive:
        assert "META-INF/metadata.xml" not in archive.namelist()
        assert b"<persistentData" not in archive.read("DOMDocument.xml")

    doc = project(cli, root, "Video", video())["DOMDocument.xml"]
    stream = doc.find("./media/DOMVideoItem")
    assert stream.get("fps") == "24" and float(stream.get("length")) == 3 / 24
    assert stream.get("videoType") == "h263 media"
    key, = doc.findall(".//DOMFrame")
    assert key.get("duration") == "3"
    instance = key.find("./elements/DOMVideoInstance")
    assert instance.get("libraryItemName") == stream.get("name")
    assert instance.get("frameRight") == instance.get("frameBottom") == "640"
    assert instance.find("./matrix/Matrix").get("tx") == "20"
    with zipfile.ZipFile(root / "Video/Video.fla") as archive:
        cache = archive.read("bin/" + stream.get("videoDataHRef"))
        offset = 0
        for n, packet in enumerate(PACKETS):
            assert struct.unpack_from("<IIIIB", cache, 76 + 17 * n) == (offset, len(packet), 1, 4 + (n == 0), n < 2)
            offset += len(packet)
        assert cache[127:131 + offset] == struct.pack("<I", offset) + b"".join(PACKETS)

    screen = project(cli, root, "Screen", video(3, screen_packets()))["DOMDocument.xml"]
    assert screen.find("./media/DOMVideoItem").get("videoType") == "screen share media"

    bad_video = root / "BadVideo.swf"
    bad_video.write_bytes(video().replace(struct.pack("<HH", 12, 2) + PACKETS[2],
                                          struct.pack("<HH", 12, 1) + PACKETS[2]))
    out = root / "BadVideo"
    assert subprocess.run([cli, "--owner", "export-fla", bad_video, out], capture_output=True).returncode == 3
    assert PACKETS[2] in (out / "video/stream-12.tags").read_bytes()
    with zipfile.ZipFile(out / "BadVideo.fla") as archive:
        assert b"<DOMVideo" not in archive.read("DOMDocument.xml")

    font = tag(48, struct.pack("<HBBB5sHHH", 2, 4, 0, 5, b"Arial", 1, 4, 6) + b"\0\0&\0")
    font_link = tag(76, struct.pack("<HH", 1, 2) + b"EmbeddedFace\0")
    doc = project(cli, root, "LinkedFont", movie(font + font_link + tag(1)))["DOMDocument.xml"]
    face = doc.find("./fonts/DOMFontItem")
    assert face.get("font") == "Arial" and face.get("embeddedCharacters") == "&"
    assert face.get("linkageClassName") == "EmbeddedFace" and face.get("linkageBaseClass") == "flash.text.Font"

    def field(index, text=b"&", layout=1):
        return tag(37, struct.pack("<H", index) + rectangle(3200, 600) +
                   struct.pack("<BBHH", 0x89, layout, 2, 220) + b"\0" + text + b"\0")

    csm = tag(74, struct.pack("<HBffB", 8, 0x48, 0.0, 0.0, 0))
    data = font + field(7) + field(8) + csm + place(1, 7, 0, 0, b"plain") + place(2, 8, 0, 800, b"smooth")
    doc = project(cli, root, "Typography", movie(data + tag(1)))["DOMDocument.xml"]
    assert doc.find(".//DOMDynamicText[@name='plain']").get("fontRenderingMode") == "standard"
    assert doc.find(".//DOMDynamicText[@name='smooth']").get("fontRenderingMode") == "advanced"

    content = (b'<p align="center"><font size="13" color="#138fc2" kerning="0">A &amp; B '
               b'<b>&lt;test&gt;</b></font></p><p></p><p>C<br>D&nbsp;&#233;</p>')
    html = font + field(9, content, 3) + place(1, 9, 0, 0, b"caption")
    doc = project(cli, root, "RichText", movie(html + tag(1)))["DOMDocument.xml"]
    runs = doc.findall(".//DOMTextRun")
    assert "".join(r.findtext("characters") for r in runs) == "A & B <test>\r\rC\rD\u00a0é"
    style = runs[0].find(".//DOMTextAttrs")
    assert style.get("size") == "13" and style.get("fillColor") == "#138FC2"
    assert style.get("alignment") == "center" and style.get("autoKern") == "false"
    assert runs[1].find(".//DOMTextAttrs").get("bold") == "true"
    assert runs[-1].find(".//DOMTextAttrs").get("size") == "11"

    files = project(cli, root, "Media", media())
    doc = files["DOMDocument.xml"]
    assert doc.find(".//DOMBitmapItem").get("frameRight") == "160"
    assert doc.find(".//DOMSoundItem").get("sampleCount") == "2205"
    assert doc.find(".//DOMFrame").get("soundLoop") == "2"
    assert doc.find(".//DOMInputText").get("name") == "message"
    assert doc.find(".//DOMInputText").get("fontRenderingMode") == "device"
    assert doc.find(".//characters").text == "Hello <&>"
    images = {item.get("name"): item for item in doc.iter("DOMBitmapItem")}
    smooth, sharp = [files[f"LIBRARY/Shape_{i}.xml"].find(".//BitmapFill").get("bitmapPath") for i in [10, 11]]
    assert images[smooth].get("allowSmoothing") == "true"
    assert images[sharp].get("allowSmoothing") == "false"
    assert images[sharp].get("bitmapDataHRef") == images[smooth].get("bitmapDataHRef")

    clip = tag(39, struct.pack("<HH", 12, 1) + place(1, 10, 0, 0) + tag(1) + tag(0))
    effects = b"\x03" + struct.pack("<BIIB", 1, 2 << 16, 5 << 16, 8)
    effects += struct.pack("<B20f", 6, 0, 0, 0, 0, 35, 0, 0.5, 0, 0, 42,
                           0, 0, 0.25, 0, 128, 0, 0, 0, 1, 0)
    effects += struct.pack("<B4BIIHB", 2, 0, 255, 128, 128, 4 << 16, 6 << 16, 512, 33)
    placement = tag(70, struct.pack("<BBHH", 6, 3, 1, 12) + matrix(650, 400) + effects + b"\x03")
    doc = project(cli, root, "Effects", movie(shape() + clip + placement + tag(1)))["DOMDocument.xml"]
    tint = doc.find(".//DOMSymbolInstance/color/Color")
    assert tint.get("redOffset") == "35" and tint.get("greenMultiplier") == "0.5"
    assert tint.get("blueMultiplier") == "0.25" and tint.get("blueOffset") == "128"
    assert doc.find(".//BlurFilter").get("blurY") == "5"
    assert doc.find(".//GlowFilter").get("color") == "#00FF80"
    assert doc.find(".//DOMSymbolInstance").get("blendMode") == "multiply"

    scenes = tag(86, b"\x02\0First\0\x02Second\0\x01\x03after\0")
    data = movie(scenes + shape() + place(1, 10, 200, 400) + tag(1) * 3 +
                 tag(26, b"\x05\x01\0" + matrix(440, 240)) + tag(1), 4)
    doc = project(cli, root, "Scenes", data)["DOMDocument.xml"]
    first, second = doc.findall(".//DOMTimeline")
    assert [first.get("name"), second.get("name")] == ["First", "Second"]
    assert [m.get("tx") for m in second.iter("Matrix")] == ["10", "22"]
    assert second.find(".//DOMFrame[@name='after']").get("index") == "1"

    head = tag(45, b"\x0a\x3a\x97\x03")
    files = project(cli, root, "Stream", movie(head + tag(1) + tag(19, bytes(160)) + tag(1) +
                                                tag(19, bytes(160)) + tag(1), 3))
    doc = files["DOMDocument.xml"]
    assert doc.find(".//DOMSoundItem").get("sampleCount") == "160"
    stream = doc.find(".//DOMFrame[@soundSync='stream']")
    assert stream.get("index") == "1" and stream.get("duration") == "2"

    # A legacy action must stay attached to the correct keyframe, including a literal CDATA terminator.
    script = tag(12, b"\x96\x05\0\x00]]>\0\x26\0")
    legacy = root / "Legacy.swf"
    legacy.write_bytes(movie(tag(1) + script + tag(1), 2).replace(tag(69, b"\x08\0\0\0"), tag(69, bytes(4))))
    out = root / "Legacy"
    assert subprocess.run([cli, "--owner", "export-fla", legacy, out], capture_output=True).returncode == 3
    with zipfile.ZipFile(out / "Legacy.fla") as archive:
        doc = ET.fromstring(archive.read("DOMDocument.xml"))
        assert "]]>" in doc.find(".//{*}DOMFrame[@index='1']/{*}Actionscript/{*}script").text
        assert ET.fromstring(archive.read("PublishSettings.xml")).findtext(".//ActionScriptVersion") == "2"

    example = Path(__file__).resolve().parents[1] / "examples/web/Prism.swf"
    files = project(cli, root, "Linked", example.read_bytes())
    assert files["PublishSettings.xml"].findtext(".//DocumentClass") == "Prism"
    assert files["DOMDocument.xml"].find(".//DOMSoundItem").get("linkageClassName") == "PrismTone"
    assert files["PublishSettings.xml"].findtext(".//AS3AutoDeclare") == "0"
    assert "class Prism extends Sprite" in (root / "Linked/Prism.as").read_text(encoding="utf-8")
    assert (root / "Linked/PrismTone.as").exists()

    # Change both ABC strings and SymbolClass links, including the document class.
    swf = example.read_bytes()
    body = zlib.decompress(swf[8:]) if swf.startswith(b"CWS") else swf[8:]
    damaged = b"FWS" + swf[3:8] + body.replace(b"PrismTone", b"_e_-_-_-_").replace(b"Prism", b"_e_--")
    files = project(cli, root, "Recovered", damaged)
    assert (root / "Recovered.swf").read_bytes() == damaged
    main = files["PublishSettings.xml"].findtext(".//DocumentClass")
    sound = files["DOMDocument.xml"].find(".//DOMSoundItem").get("linkageClassName")
    assert main and sound and main != sound
    assert (root / "Recovered" / (sound + ".as")).exists()
    assert sound in (root / "Recovered" / (main + ".as")).read_text(encoding="utf-8")


def animate_roundtrip(cli, root, animate):
    """Only publish generated fixtures and the project's own examples, never arbitrary inputs."""
    repo = Path(__file__).resolve().parents[1]
    lab = repo / "benchmarks/avm2/SWFNova-Lab.swf"
    folder = root / lab.stem
    result = subprocess.run([cli, "--owner", "export-fla", lab, folder], capture_output=True)
    assert result.returncode in (0, 3) and (folder / (lab.stem + ".fla")).exists()
    record = (folder / "studio/lab/ExternalRecord.as").read_text(encoding="utf-8")
    assert "import flash.utils.IExternalizable;" in record
    assert len(list((folder / "avm2/intrinsics/memory").glob("*.as"))) == 10
    fixtures = ["TypedSlots", "LinkedFont", "Typography", "RichText", "Video", "Screen", "Metadata", "Recovered", "Hairlines",
                "Layered", "Motion", "Media", "Mask", "Scenes", "Effects", lab.stem]
    for path in [repo / "benchmarks/avm2/Studio-Robot.swf", *sorted((repo / "examples/web").glob("*.swf"))]:
        project(cli, root, path.stem, path.read_bytes())
        fixtures.append(path.stem)

    uri = root.resolve().as_uri()
    uri = re.sub(r"^file:///([a-zA-Z]):", r"file:///\1|", uri) + "/"
    script = root / "publish.jsfl"
    script.write_text("var base=" + json.dumps(uri) + ";var names=" + json.dumps(fixtures) + ";\n" + """
try {
    for (var i = 0; i < names.length; ++i) {
        var path = base + names[i] + "/" + names[i];
        var doc = fl.openDocument(path + ".fla");
        if (!doc) throw new Error("Open failed " + path);
        try {
            fl.compilerErrors.clear();
            doc.publish();
            fl.compilerErrors.save(path + "-compiler.txt");
            if (!FLfile.exists(path + ".swf")) throw new Error("Publish failed " + path);
        } finally { fl.closeDocument(doc, false); }
    }
    FLfile.write(base + "result.txt", "OK");
} catch (error) { FLfile.write(base + "result.txt", String(error)); }
""", encoding="utf-8")
    info = subprocess.STARTUPINFO()
    info.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    info.wShowWindow = subprocess.SW_HIDE
    subprocess.Popen([animate, str(script.resolve())], cwd=Path(animate).parent, startupinfo=info)
    deadline = time.monotonic() + 180
    result = root / "result.txt"
    while not result.exists() and time.monotonic() < deadline:
        time.sleep(0.3)
    assert result.exists(), "No response from Animate"
    assert result.read_text(encoding="utf-8-sig") == "OK", result.read_text(encoding="utf-8-sig")

    def listing(path):
        return subprocess.check_output([cli, "--owner", "list", path]).decode("utf-8")

    def render(path, frame, symbol=None):
        target = root / "frame.png"
        action = ["frame", path] if symbol is None else ["sprite-frame", path, symbol]
        subprocess.run([cli, "--owner", *action, str(frame), target], check=True)
        return target.read_bytes()

    for name in fixtures:
        original = root / (name + ".swf")
        published = root / name / (name + ".swf")
        tags = listing(published)
        diagnostics = (root / name / (name + "-compiler.txt")).read_text(encoding="utf-8-sig", errors="replace")
        # A compiler error can still produce a valid but almost empty SWF.
        assert "**Error**" not in diagnostics, diagnostics[:1000]
        if name == "TypedSlots":
            assert not re.search(r"\b(?:3553|3590)\b", diagnostics), diagnostics[:1000]
        if name in ("Motion", "Scenes"):
            for frame in range(1, 5):
                assert render(original, frame) == render(published, frame), (name, frame)
        elif name in ("Video", "Screen"):
            packets = PACKETS if name == "Video" else screen_packets()
            assert "DefineVideoStream" in tags and tags.count("VideoFrame") == len(packets)
            compiled = published.read_bytes()
            body = zlib.decompress(compiled[8:]) if compiled.startswith(b"CWS") else compiled[8:]
            for packet in packets:
                assert packet in body
                body = body.split(packet, 1)[1]
        elif name == "LinkedFont":
            assert "DefineFont" in tags and "SymbolClass" in tags
            compiled = published.read_bytes()
            body = zlib.decompress(compiled[8:]) if compiled.startswith(b"CWS") else compiled[8:]
            assert b"EmbeddedFace\0" in body
        elif name == "Typography":
            assert tags.count("DefineEditText") == 2 and tags.count("CSMTextSettings") == 1
        elif name == "RichText":
            compiled = published.read_bytes()
            body = zlib.decompress(compiled[8:]) if compiled.startswith(b"CWS") else compiled[8:]
            assert b"A &amp; B" in body and b"&lt;test&gt;" in body
            assert b"&lt;p align=" not in body and b"&lt;font " not in body
        elif name == "Metadata":
            assert "PlaceObject4" in tags
            compiled = published.read_bytes()
            body = zlib.decompress(compiled[8:]) if compiled.startswith(b"CWS") else compiled[8:]
            assert b"caption" in body and b"A<&B" in body and struct.pack(">d", 1.25) in body
        elif name == "Hairlines":
            assert "DefineShape" in tags
        elif name == "Media":
            for kind in ["DefineBitsLossless", "DefineSound", "StartSound", "DefineEditText"]:
                assert kind in tags, (name, kind)
            roundtrip = project(cli, root, "Resampled", published.read_bytes())["DOMDocument.xml"]
            assert {item.get("allowSmoothing") for item in roundtrip.iter("DOMBitmapItem")} == {"true", "false"}
        elif name == "Effects":
            assert "PlaceObject3" in tags
        elif name in ("Mask", "Layered"):
            assert render(original, 1) == render(published, 1)
        elif name == lab.stem:
            assert "DoABC" in tags and published.stat().st_size > 100_000
            assert tags.count("PlaceObject3") >= 2
            with zipfile.ZipFile(folder / (name + ".fla")) as archive:
                symbols = b"".join(archive.read(path) for path in archive.namelist()
                                   if path.startswith("LIBRARY/") and path.endswith(".xml"))
                assert b"<GradientGlowFilter" in symbols and b"<GradientBevelFilter" in symbols
            source = (folder / "studio/lab/LabData.as").read_text(encoding="utf-8")
            chunks = re.findall(r'"([0-9a-f]{2,4096})"', source)
            assert chunks
            binary = next((folder / "binary").glob("*.bin")).read_bytes()
            assert zlib.decompress(bytes.fromhex("".join(chunks))) == binary
            swf = published.read_bytes()
            body = zlib.decompress(swf[8:]) if swf.startswith(b"CWS") else swf[8:]
            assert all(chunk.encode("ascii") in body for chunk in chunks)
        elif name == "Studio-Robot":
            def clip(text):
                return next(row.split("\t")[0] for row in text.splitlines() if row.endswith("\tdocs.StudioRobot"))
            source, target = clip(listing(original)), clip(tags)
            for frame in range(1, 61):
                assert render(original, frame, source) == render(published, frame, target), (name, frame)
        else:
            assert "DoABC" in tags and "SymbolClass" in tags
            assert tags.count("DefineSound") == listing(original).count("DefineSound")
        print("Animate round trip OK", name)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("cli")
    parser.add_argument("--animate", help="Path to Animate.exe for optional Windows publication tests")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as folder:
        root = Path(folder)
        check(args.cli, root)
        if args.animate:
            animate_roundtrip(args.cli, root, args.animate)
