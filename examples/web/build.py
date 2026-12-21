"""Compile the standalone SWFs with Flash Studio's AS3 toolchain."""
import argparse
import math
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import zlib
from importlib.util import module_from_spec, spec_from_file_location

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / "benchmarks/avm2"))
spec = spec_from_file_location("swf", ROOT / "benchmarks/avm2/build.py")
swf = module_from_spec(spec)
spec.loader.exec_module(swf)
rect, sdk_blocks, tag = swf.rect, swf.sdk_blocks, swf.tag


# Each note is (frequency, start time, duration, pitch sweep in Hz).
# SWF Sound symbols keep the desktop and browser versions on the same samples.
CUES = {
    "HopTone": [(310, 0, .13, 420)],
    "Touchdown": [(153, 0, .075, -87)],
    "GemTone": [(988, 0, .14, 0), (1480, .068, .18, 0)],
    "GateTone": [(freq, .077 * i, .25, 0) for i, freq in enumerate((523, 659, 784, 1047))],
    "FallTone": [(385, 0, .26, -275)],
    "PrismTone": [(freq, .05 * i, .42, 0) for i, freq in enumerate((440, 659, 880, 1109))],
}


def pcm(notes):
    rate = 44100
    count = round(rate * max(start + duration for _, start, duration, _ in notes))
    samples = [0.0] * count
    for hz, start, duration, sweep in notes:
        for i in range(round(start * rate), round((start + duration) * rate)):
            t = (i - round(start * rate)) / rate
            env = min(1.0, t / .006) * (1 - t / duration) ** 2
            phase = math.tau * t * (hz + .5 * sweep * t / duration)
            samples[i] += env * (math.sin(phase) + .16 * math.sin(phase * 2))
    return struct.pack(f"<{count}h", *(round(5400 * s) for s in samples))


def compile_movie(name, tools, output, source=None):
    with tempfile.TemporaryDirectory(dir=output) as temp:
        work = Path(temp)
        if source is None:
            source = (HERE / (name + ".as")).read_text(encoding="utf-8")
        cues = [cue for cue in CUES if f"new {cue}(" in source]
        for cue in cues:
            source += f"\npackage {{ import flash.media.Sound; public class {cue} extends Sound {{}} }}\n"
        (work / (name + ".as")).write_text(source, encoding="utf-8")
        args = ["java", "-jar", tools / "asc.jar", "-AS3", "-strict"]
        for i, block in enumerate(sdk_blocks(tools / "playerglobal.swc")):
            path = work / f"lib{i}.abc"
            path.write_bytes(block)
            args.extend(["-import", path.name])
        subprocess.run(args + [name + ".as"], cwd=work, check=True)
        if not (work / (name + ".abc")).is_file():
            raise RuntimeError(f"ASC did not produce bytecode for {name}")
        abc = (work / (name + ".abc")).read_bytes()
    # One authored frame. The root class owns all drawing and input.
    body = rect(960 * 20, 540 * 20) + struct.pack("<HH", 60 * 256, 1)
    body += tag(69, struct.pack("<I", 9)) + tag(9, bytes((8, 12, 22)))
    symbols = struct.pack("<HH", len(cues) + 1, 0) + name.encode("ascii") + b"\0"
    for index, cue in enumerate(cues, 1):
        data = pcm(CUES[cue])
        # DefineSound, little-endian 16-bit mono at 44.1 kHz.
        body += tag(14, struct.pack("<HBI", index, 0x3E, len(data) // 2) + data)
        symbols += struct.pack("<H", index) + cue.encode("ascii") + b"\0"
    body += tag(82, bytes(5) + abc)
    body += tag(76, symbols)
    body += tag(1) + tag(0)
    data = b"CWS" + bytes([43]) + struct.pack("<I", len(body) + 8) + zlib.compress(body, 9)
    (output / (name + ".swf")).write_bytes(data)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tools", type=Path, default=ROOT / "artifacts/bin/x64/Release/FlashStudio/tools/as3")
    parser.add_argument("--out", type=Path, default=HERE)
    opts = parser.parse_args()
    opts.out.mkdir(exist_ok=True, parents=True)
    for movie in ("OrbitHop", "Prism", "MenuActions"):
        compile_movie(movie, opts.tools.resolve(), opts.out)
