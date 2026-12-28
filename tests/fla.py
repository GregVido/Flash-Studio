"""Round-trip fixtures for editable Adobe Animate archives (no external SWF needed)."""
from pathlib import Path
import struct
import subprocess
import sys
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


def media():
    pixels = bytes((255, 247, 0, 3, 128, 5, 15, 20)) * 32
    bitmap = tag(36, struct.pack("<HBHH", 5, 5, 8, 8) + zlib.compress(pixels))
    sound = tag(14, struct.pack("<HBI", 6, 0x3a, 2205) + bytes(4410))
    field = tag(37, struct.pack("<H", 7) + rectangle(3200, 600) +
                b"\x84\x00\x02\x03\x05\xff\0Hello <&>\0")
    return movie(bitmap + sound + field + shape(10, texture=5, repeat=True) + place(1, 10, 100, 140) +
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


def check(cli, root):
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

    files = project(cli, root, "Media", media())
    doc = files["DOMDocument.xml"]
    assert doc.find(".//DOMBitmapItem").get("frameRight") == "160"
    assert doc.find(".//DOMSoundItem").get("sampleCount") == "2205"
    assert doc.find(".//DOMFrame").get("soundLoop") == "2"
    assert doc.find(".//DOMInputText").get("name") == "message"
    assert doc.find(".//characters").text == "Hello <&>"
    assert files["LIBRARY/Shape_10.xml"].find(".//BitmapFill").get("bitmapPath") == "Bitmap_5.png"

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
    assert "class Prism extends Sprite" in (root / "Linked/Prism.as").read_text(encoding="utf-8")
    assert (root / "Linked/PrismTone.as").exists()


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as folder:
        check(sys.argv[1], Path(folder))
