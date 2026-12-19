"""Exercise SDK-only initialization and RSL code without shipping it with the player."""
import argparse
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

from build import ROOT, abc_tag, checked, sdk_blocks, tag, wrap_swf


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    release = ROOT / "artifacts/bin/x64/Release"
    parser.add_argument("--flash-tool", type=Path, default=release / "FlashTool/FlashTool.exe")
    parser.add_argument("--sdk", type=Path, default=release / "FlashStudio/tools/as3/playerglobal.swc")
    args = parser.parse_args()
    interfaces = {"flash.utils.IDataInput", "flash.utils.IDataOutput", "flash.utils.IExternalizable",
                  "flash.net.IDynamicPropertyWriter", "flash.net.IDynamicPropertyOutput"}
    # Discover the build-dependent wrapper from the SDK, never from a hard-coded class hash.
    with TemporaryDirectory(prefix="runtime-", dir=ROOT / "artifacts") as temp:
        path = Path(temp)
        movie = path / "library.swf"
        blocks = {}
        for abc in sdk_blocks(args.sdk):
            if not any(token in abc for token in (b"allowDomainInRSL", b"IDataInput", b"IDataOutput", b"IExternalizable", b"IDynamicProperty")):
                continue
            movie.write_bytes(wrap_swf(abc_tag(abc)))
            listing = checked([args.flash_tool, "abc-list", movie, "0"]).decode()
            owner = listing.splitlines()[0].split("\t")[1]
            if owner in interfaces or "function allowDomainInRSL(" in listing:
                blocks[owner] = abc
        if not interfaces.issubset(blocks) or len(blocks) != len(interfaces) + 1:
            raise ValueError(f"Unexpected SDK libraries: {sorted(blocks)}")
        movie.write_bytes(wrap_swf(tag(69, bytes([8, 0, 0, 0])) + b"".join(map(abc_tag, blocks.values())) + tag(1)))
        for backend in ("js", "wasm"):
            output = path / backend
            subprocess.run([args.flash_tool, "export-html5", movie, output, "--" + backend], check=True)
            subprocess.run(["node", ROOT / "tests/web-runtime-sdk.mjs", output, backend], check=True, timeout=15)


if __name__ == "__main__":
    main()
