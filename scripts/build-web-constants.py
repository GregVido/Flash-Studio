"""Generate the Flash constants exposed by the HTML5 engine from playerglobal.swc."""

import argparse
import json
import re
import subprocess
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


def existing_types():
    stage = (ROOT / "src/FlashCore/WebExport.cpp").read_text("utf-8")
    tables = re.findall(r"const platform(?:Static)?Groups = \{([^}]+)\};", stage)
    if len(tables) != 2:
        raise ValueError("The runtime class lists could not be located")
    return {
        f"flash.{group}.{name}"
        for table in tables
        for group, names in re.findall(r'(\w+): "([^"]+)"', table)
        for name in names.split()
    }


def generate(cli, sdk):
    declarations = subprocess.check_output([cli, "as3-api", sdk, "--constants"], encoding="utf-8")
    known = existing_types()
    enabled = False
    classes = {}
    for row in declarations.splitlines():
        kind, name, value = row.split("\t", 2)
        if kind == "T":
            enabled = value == "enum" or name in known
            if enabled:
                constants = classes.setdefault(name, {})
        elif enabled and re.fullmatch(r"[A-Za-z_$][\w$]*", name):
            try:
                item = json.loads(value)
            except json.JSONDecodeError:
                continue
            if type(item) in (str, int, float, bool) and value not in ("NaN", "Infinity", "-Infinity"):
                constants[name] = item
    lines = ["// Generated from playerglobal.swc by scripts/build-web-constants.py."]
    for name, constants in sorted(classes.items()):
        if not constants:
            continue
        data = json.dumps(constants, ensure_ascii=True, separators=(",", ":"), sort_keys=True)
        if ')JSON"' in data:
            raise ValueError(f"Unexpected raw string delimiter in {name}")
        lines.append(f'FLASH_CONSTANTS({name}, R"JSON({data})JSON")')
    (ROOT / "src/FlashCore/WebConstants.inc").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"{len(lines) - 1} types, {sum(map(len, classes.values()))} literal constants")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("flash_tool", type=Path)
    parser.add_argument("playerglobal", type=Path)
    args = parser.parse_args()
    generate(args.flash_tool.resolve(strict=True), args.playerglobal.resolve(strict=True))
