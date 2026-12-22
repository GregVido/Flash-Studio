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
    # These synthetic traits have no callable name in describeType, including on Flash Player.
    # Discover their actual owners in the supplied SDK, then exercise the compiled initializers.
    interfaces = set()
    owner = None
    for line in checked([args.flash_tool, "as3-api", args.sdk]).decode().splitlines():
        fields = line.split("\t")
        if fields[0] == "T":
            owner = fields[1]
        elif owner and fields[0] == "M" and fields[2] == "Initialiseur statique":
            interfaces.add(owner)
    if not interfaces:
        raise ValueError("SDK does not contain interface initializers")
    # Playerglobal packages some listeners alongside classes inheriting their dispatcher.
    dependencies = {"com.adobe.tvsdk.mediacore.PSDKEventTargetInterface"}
    tokens = {name.rsplit(".", 1)[-1].encode() for name in interfaces | dependencies} | {b"allowDomainInRSL"}
    # Discover the build-dependent wrapper from the SDK, never from a hard-coded class hash.
    with TemporaryDirectory(prefix="runtime-", dir=ROOT / "artifacts") as temp:
        path = Path(temp)
        movie = path / "library.swf"
        blocks = []
        found = set()
        wrappers = 0
        for abc in sdk_blocks(args.sdk):
            if not any(token in abc for token in tokens):
                continue
            movie.write_bytes(wrap_swf(abc_tag(abc)))
            listing = checked([args.flash_tool, "abc-list", movie, "0"]).decode()
            # A single ABC may declare several related interfaces.
            owners = {line.split("\t")[1] for line in listing.splitlines() if "\t" in line}
            wrapper = "function allowDomainInRSL(" in listing
            if owners & (interfaces | dependencies) or wrapper:
                blocks.append(abc)
                found.update(owners & interfaces)
                wrappers += int(wrapper)
        if found != interfaces or wrappers != 1:
            raise ValueError(f"Missing SDK interfaces: {sorted(interfaces - found)}, RSL wrappers: {wrappers}")
        movie.write_bytes(wrap_swf(tag(69, bytes([8, 0, 0, 0])) + b"".join(map(abc_tag, blocks)) + tag(1)))
        for backend in ("js", "wasm"):
            output = path / backend
            subprocess.run([args.flash_tool, "--owner", "export-html5", movie, output, "--" + backend], check=True)
            subprocess.run(["node", ROOT / "tests/web-runtime-sdk.mjs", output, backend, *sorted(interfaces)],
                           check=True, timeout=20)


if __name__ == "__main__":
    main()
