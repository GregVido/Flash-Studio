"""Compile the five standalone AS3 workloads and convert the identical SWFs."""
import argparse
from hashlib import sha256
from importlib.util import module_from_spec, spec_from_file_location
from pathlib import Path
import subprocess

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
OUT = ROOT / "artifacts/performance"
RELEASE = ROOT / "artifacts/bin/x64/Release"
MOVIES = ("OrbitMath", "PerlinField", "VectorFlow", "HeapArena", "AtlasMemory")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tools", type=Path, default=RELEASE / "FlashStudio/tools/as3")
    parser.add_argument("--cli", type=Path, default=RELEASE / "FlashTool/FlashTool.exe")
    parser.add_argument("--out", type=Path, default=OUT)
    parser.add_argument("--compile", action="store_true", help="Recompile the checked-in SWFs with ASC")
    args = parser.parse_args()
    if args.compile:
        spec = spec_from_file_location("examples", ROOT / "examples/web/build.py")
        examples = module_from_spec(spec)
        spec.loader.exec_module(examples)
    for name in MOVIES:
        if args.compile:
            source = (HERE / (name + ".as")).read_text(encoding="utf8")
            source = source.replace('include "Runner.as"', (HERE / "Runner.as").read_text(encoding="utf8"))
            examples.compile_movie(name, args.tools.resolve(), HERE, source)
        swf = HERE / (name + ".swf")
        digest = sha256(swf.read_bytes()).hexdigest()
        for engine in ("js", "wasm"):
            dest = args.out / engine / name
            if dest.exists():
                raise FileExistsError(f"Use a fresh --out directory for the exports ({dest})")
            dest.parent.mkdir(parents=True, exist_ok=True)
            subprocess.run([args.cli, "--owner", "export-html5", swf, dest, "--" + engine], check=True)
            page = (dest / (name + ".html")).read_text(encoding="utf-8")
            if ('data-backend="wasm"' in page) != (engine == "wasm"):
                raise RuntimeError(f"Unexpected export backend for {dest}")
            (dest / "input.sha256").write_text(digest, encoding="ascii")


if __name__ == "__main__":
    main()
