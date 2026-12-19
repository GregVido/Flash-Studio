"""Compile the two standalone SWFs with Flash Studio's AS3 toolchain."""
import argparse
from pathlib import Path
import shutil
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


def compile_movie(name, tools, output):
    with tempfile.TemporaryDirectory(dir=output) as temp:
        work = Path(temp)
        shutil.copyfile(HERE / (name + ".as"), work / (name + ".as"))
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
    body += tag(82, bytes(5) + abc)
    body += tag(76, struct.pack("<HH", 1, 0) + name.encode("ascii") + b"\0")
    body += tag(1) + tag(0)
    data = b"CWS" + bytes([43]) + struct.pack("<I", len(body) + 8) + zlib.compress(body, 9)
    (output / (name + ".swf")).write_bytes(data)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tools", type=Path, default=ROOT / "artifacts/bin/x64/Release/FlashStudio/tools/as3")
    parser.add_argument("--out", type=Path, default=HERE)
    opts = parser.parse_args()
    opts.out.mkdir(exist_ok=True, parents=True)
    for movie in ("OrbitHop", "Prism"):
        compile_movie(movie, opts.tools.resolve(), opts.out)
