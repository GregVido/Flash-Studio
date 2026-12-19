"""Extract reusable ActionScript event layouts from the Flash Player SDK."""

import argparse
import json
import re
import subprocess
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
PACKAGE = "flash.events."
PARAMETER = re.compile(r'([A-Za-z_$][\w$]*):([^\s,]+)(?: = ("(?:[^"\\]|\\.)*"|[^,]+))?(?:, |$)')
PROPERTY = re.compile(r"\bfunction (get|set) (\w+)\(([^)]*)\):([^\s]+)")
VARIABLE = re.compile(r"\b(var|const) (\w+):([^\s=]+)")


def parse_parameters(signature):
    remaining = signature[signature.index("(") + 1:signature.rindex(")")]
    parameters = []
    while remaining:
        match = PARAMETER.match(remaining)
        if not match:
            raise ValueError(f"Unrecognized event parameter in {signature}: {remaining}")
        name, kind, default = match.groups()
        parameter = [name, kind]
        if default is not None:
            default = default.strip()
            special = {"nan": "NaN", "inf": "Infinity", "-inf": "-Infinity"}.get(default, default)
            if special not in ("NaN", "undefined", "Infinity", "-Infinity"):
                parameter.append(json.loads(default))
            else:
                parameter.append({"special": special})
        parameters.append(parameter)
        remaining = remaining[match.end():]
    return parameters


def extract(signatures):
    layouts = {}
    for row in signatures.splitlines():
        kind, member, declaration = row.split("\t", 2)
        if kind == "T":
            short = member.removeprefix(PACKAGE)
            layout = {"parent": declaration.removeprefix(PACKAGE), "params": [], "fields": {}, "update": False}
            layouts[short] = layout
        elif member == short:
            layout["params"] = parse_parameters(declaration)
        elif match := PROPERTY.search(declaration):
            operation, name, args, returns = match.groups()
            if operation == "set":
                layout["fields"][name] = [args.split(":", 1)[1], True]
            elif name not in layout["fields"]:
                layout["fields"][name] = [returns, False]
        elif match := VARIABLE.search(declaration):
            storage, name, value_type = match.groups()
            layout["fields"][name] = [value_type, True] if storage == "var" else [value_type, False, "constant"]
        elif member == "updateAfterEvent":
            layout["update"] = True
        elif member == "clone":
            layout["clone"] = True
    return layouts


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("flash_tool", type=Path)
    parser.add_argument("playerglobal", type=Path)
    args = parser.parse_args()
    signatures = subprocess.check_output(
        [args.flash_tool.resolve(strict=True), "as3-api", args.playerglobal.resolve(strict=True), "--event-signatures"],
        encoding="utf-8",
    )
    declarations = ["// Generated from playerglobal.swc by scripts/build-web-events.py."]
    layouts = extract(signatures)
    for name, layout in sorted(layouts.items()):
        record = json.dumps(layout, ensure_ascii=True, separators=(",", ":"), sort_keys=True)
        if ')JSON"' in record:
            raise ValueError(f"Unexpected raw string delimiter in {name}")
        declarations.append(f'FLASH_EVENT({name}, R"JSON({record})JSON")')
    (ROOT / "src/FlashCore/WebEvents.inc").write_text("\n".join(declarations) + "\n", encoding="utf-8")
    print(f"{len(layouts)} event layouts")


if __name__ == "__main__":
    main()
