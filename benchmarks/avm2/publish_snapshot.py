"""Refresh both README charts from verified AVM2 Lab reports."""

import argparse
from collections import Counter
from datetime import date
from hashlib import sha256
import json
from pathlib import Path
import xml.etree.ElementTree as ET

from verify_reports import verify_report


ROOT = Path(__file__).resolve().parents[2]
DOCS = ROOT / "docs"
SVG = "http://www.w3.org/2000/svg"
ET.register_namespace("", SVG)
STATES = {"pass": "announced", "fail": "gaps", "skip": "unavailable"}
GROUPS = {
    "media": ("flash.media.", "flash.net.drm.", "com.adobe.tvsdk."),
    "display": ("flash.display.", "flash.events.", "flash.text.", "flash.ui.", "flash.accessibility."),
    "network": ("flash.net.", "flash.external.", "flash.system.", "flash.security."),
    "runtime": (),
    "gpu": ("flash.display3D.", "flash.filters.", "flash.geom."),
}


def read_json(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def summarize(report):
    api = report["api"]
    return dict(announced=api["visible"], gaps=api["missing"], unavailable=api["unavailable"],
                passed=sum(test["status"] == "pass" for test in report["tests"]),
                contextual=sum(test["status"] == "skip" for test in report["tests"]))


def group_for(name):
    return next((key for key, prefixes in GROUPS.items() if name.startswith(prefixes)), "runtime")


def native_only_members(web, native):
    """Compare qualified names as multisets, including names used in both scopes."""
    def missing(report):
        issues = Counter(row["member"] for row in report["api"]["issues"])
        if issues.total() + report["api"]["visible"] != report["api"]["members"]:
            raise ValueError("Incomplete SDK issue list")
        return issues

    return missing(web) - missing(native)


def inventory_groups(inventory, report):
    grouped = {group: dict.fromkeys(STATES.values(), 0) for group in GROUPS}
    issues = Counter()
    all_members = set()
    for type_row in inventory["types"]:
        name = type_row["name"]
        group = group_for(name)
        for member in type_row["members"]:
            key = name, member["name"], member["scope"], member["kind"]
            status = member["status"]
            if key in all_members or status not in STATES:
                raise ValueError(f"Duplicate or unchecked inventory member: {key}")
            all_members.add(key)
            grouped[group][STATES[status]] += 1
            if status != "pass":
                issues[(f'{name}.{member["name"]}', status)] += 1
    expected = Counter((item["member"], item["status"]) for item in report["api"]["issues"])
    if issues != expected or len(all_members) != report["api"]["members"] or len(inventory["types"]) != report["api"]["types"]:
        raise ValueError("The catalogue and WebAssembly report describe different SDK inspections")
    return grouped


def display_number(number, language):
    return f"{number:,}".replace(",", " ") if language == "fr" else f"{number:,}"


class Chart:
    """Keep the original localized SVG template, with its layout and mascot."""

    def __init__(self, path):
        self.path = path
        self.root = ET.parse(path).getroot()
        self.content = self.root.find(f"{{{SVG}}}g")

    def text(self, x, y, value):
        node = next(element for element in self.content.findall(f"{{{SVG}}}text")
                    if element.get("x") == str(x) and element.get("y") == str(y))
        node.text = value

    def describe(self, value):
        self.root.find(f"{{{SVG}}}desc").text = value

    def bars(self, y, start, width, values, maximum):
        segments = [node for node in self.content.findall(f"{{{SVG}}}rect") if node.get("y") == str(y)]
        if len(segments) != len(values):
            raise ValueError(f"Unexpected bar template at y={y} in {self.path}")
        position = 0
        for node, value in zip(segments, values, strict=True):
            left = round(start + width * position / maximum, 2)
            position += value
            right = round(start + width * position / maximum, 2)
            node.set("x", f"{left:g}")
            node.set("width", f"{right - left:.2f}".rstrip("0").rstrip("."))

    def save(self):
        self.path.write_text(ET.tostring(self.root, encoding="unicode") + "\n", encoding="utf-8")


def update_charts(snapshot, language):
    web = snapshot["results"]["WebAssembly"]
    flash = snapshot["results"]["Flash Player"]

    def format_number(number):
        return display_number(number, language)

    def stats(result):
        return [result[field] for field in STATES.values()]

    def readable(result):
        return " / ".join(map(format_number, stats(result)))

    def score(result):
        return f'{result["passed"]} / {snapshot["functionalScenarios"]}'

    coverage = Chart(DOCS / "media" / f"avm2-coverage-{language}.svg")
    for label_y, bar_y, result in [(196, 210, web), (297, 311, flash)]:
        coverage.bars(bar_y, 42, 1036, stats(result), snapshot["members"])
        coverage.text(1078, label_y, readable(result))
    opcodes = snapshot["opcodes"]
    coverage.text(588, 451, "Formats contrôlés" if language == "fr" else "Opcode format checks")
    coverage.text(852, 451, "Ciblées / émises" if language == "fr" else "Targeted / emitted")
    for x, value in [(60, score(web)), (324, score(flash)), (588, '{checked} / {known}'.format(**opcodes)),
                     (852, '{verified} / {present}'.format(**opcodes))]:
        coverage.text(x, 418, value)
    coverage.describe(f'WebAssembly / JavaScript · {readable(web)} · {score(web)}. Flash Player · {readable(flash)} · {score(flash)}.')

    roadmap = Chart(DOCS / "media" / f"avm2-roadmap-{language}.svg")
    title = "Écarts du catalogue AVM2" if language == "fr" else "AVM2 catalog differences"
    roadmap.root.find(f"{{{SVG}}}title").text = title
    roadmap.text(40, 60, title)
    totals = [values["gaps"] + values["unavailable"] for values in snapshot["webGroups"].values()]
    for index, (group, values) in enumerate(snapshot["webGroups"].items()):
        total = totals[index]
        reported = f'{format_number(values["announced"])} / {format_number(sum(values.values()))}'
        native_only = format_number(snapshot["announcedOnlyByFlashPlayer"][group])
        roadmap.text(57, 209 + index * 70,
                     f"{reported} sur le Web · {native_only} uniquement dans Flash Player" if language == "fr"
                     else f"{reported} on the web · {native_only} only in Flash Player")
        roadmap.bars(186 + index * 70, 529, 454, [values["gaps"], values["unavailable"]], max(totals))
        roadmap.text(1057, 198 + index * 70, format_number(total))
    total = format_number(sum(totals))
    note = (f"{total} entrées absentes de describeType · comparaison des métadonnées" if language == "fr"
            else f"{total} entries missing from describeType · metadata comparison")
    roadmap.text(42, 539, note)
    roadmap.describe(note)
    roadmap.save()
    coverage.save()


def publish_reference(inventory, web, native, snapshot):
    """Keep package links, SDK member lists and opcode evidence tied to the same run."""
    output = DOCS / "html5"
    index = output / "README.md"
    marker = "<!-- generated by benchmarks/avm2/publish_snapshot.py -->"
    introduction, found, _ = index.read_text(encoding="utf-8").partition(marker)
    if not found:
        raise ValueError(f"Missing SDK index marker in {index}")
    missing = Counter(row["member"].rsplit(".", 1)[0] for row in native["api"]["issues"])
    packages = {}
    seen = set()
    for entry in sorted(inventory["types"], key=lambda entry: entry["name"]):
        name = entry["name"]
        if name in seen:
            raise ValueError(f"Duplicate type {name}")
        seen.add(name)
        packages.setdefault(name.rpartition(".")[0] or "Built-ins", []).append(entry)
    if missing.keys() - seen:
        raise ValueError("Flash Player reported unexpected SDK types")

    def anchor(name):
        return "api-" + name.lower().replace(".", "-").replace("_", "-")

    date_line = f'{snapshot["sdk"]} SDK · {snapshot["measuredOn"]} · [Machine-readable results](../avm2-snapshot.json)'
    types = ["## Class and interface index", "", date_line, "",
             "Counts show members reported by `describeType` out of those declared in the SDK. "
             "A dash means the SDK lists no members for that type. Select a type for its static and instance members.", ""]
    members = ["# AVM2 members by type", "", date_line, "",
               "[Back to the type index](README.md#class-and-interface-index) · [Bytecode checks](opcodes.md)", "",
               "Members are grouped by scope and kind. **†** marks an entry missing from web reflection. "
               "The [SDK test](../../benchmarks/avm2/verify_runtime_sdk.py) separately checks interface "
               "initialization and the shared library wrapper.", ""]
    sections = sorted(packages, key=lambda p: (p != "Built-ins", not p.startswith("flash."), p))
    types += [" · ".join(f"[{pkg}](#{anchor(pkg)})" for pkg in sections), ""]
    for package in sections:
        entries = packages[package]
        types += [f'<a id="{anchor(package)}"></a>', "", f"### {package} · {len(entries)}", "",
                  "| Type | JS and WASM | Flash Player 32 |", "| --- | ---: | ---: |"]
        for entry in entries:
            name = entry["name"]
            count = len(entry["members"])
            visible = sum(m["status"] == "pass" for m in entry["members"])
            if missing[name] > count:
                raise ValueError(f"Too many missing entries for {name}")
            player_count = f"{count - missing[name]}/{count}" if count else "—"
            web_count = f"{visible}/{count}" if count else "—"
            types.append(f"| [`{name}`](members.md#{anchor(name)}) | {web_count} | {player_count} |")
            members += [f'<a id="{anchor(name)}"></a>', "", f"### `{name}`", ""]
            groups = {}
            for m in entry["members"]:
                label = "static initializer" if m["name"] == "Initialiseur statique" else m["name"]
                key = (m["scope"], m["kind"])
                groups.setdefault(key, []).append(f"`{label}`" + (" **†**" if m["status"] != "pass" else ""))
            for (scope, kind), labels in sorted(groups.items()):
                members.append(f"- **{scope.capitalize()} {kind}** · " + ", ".join(sorted(labels)))
            if not count:
                members.append("No members listed in the SDK inventory.")
            members += ["", f"[↑ {package}](README.md#{anchor(package)})", ""]
        types.append("")

    cases = {item["instruction"]: item["cases"] for item in web["opcodes"]["instructions"]}
    op = snapshot["opcodes"]
    opcodes = ["# AVM2 instruction checks", "", date_line, "",
               "[Class index](README.md#class-and-interface-index) · [P-code fixtures](../../benchmarks/avm2/Opcodes.pcode) · "
               "[Format tests](../../benchmarks/avm2/opcode_checks.py)", "",
               f'**{op["verified"]} of {op["present"]} emitted instructions** have passing behavioral scenarios. '
               "The occurrence count is static. A scenario checks the outcome of a method containing that opcode. "
               "Debug markers are checked for preservation of execution state.", "",
               f'**{op["checked"]} format checks** include {op["rejected"]} expected rejections. '
               "Round trip means an independent fixture reassembles byte for byte. "
               "A blank scenario column means the Lab has no execution evidence for that opcode.", "",
               "In a separate Flash Player 32 check, a method containing `deletepropertylate` was rejected "
               "with error 1011. The format test can still round-trip its encoding. The benchmark uses "
               "`deleteproperty` for executable deletion tests.", "",
               "| Instruction | Format test | Occurrences | Lab scenarios |", "| --- | --- | ---: | --- |"]
    for row in web["opcodes"]["formats"]:
        name = row["instruction"]
        codec = "Round trip" if row["codec"] == "roundtrip" else "Expected rejection"
        tested = ", ".join(f"`{case}`" for case in sorted(cases.get(name, {})))
        opcodes.append(f'| `{name}` | {codec} | {row["count"]} | {tested} |')
    index.write_text(introduction + marker + "\n\n" + "\n".join(types), encoding="utf-8")
    (output / "members.md").write_text("\n".join(members), encoding="utf-8")
    (output / "opcodes.md").write_text("\n".join(opcodes) + "\n", encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("javascript", type=Path)
    parser.add_argument("webassembly", type=Path)
    parser.add_argument("native", type=Path)
    parser.add_argument("inventory", type=Path)
    parser.add_argument("--measured-on", type=date.fromisoformat, required=True)
    parser.add_argument("--require-parity", action="append", choices=GROUPS, default=[],
                        help="Reject web omissions reported as present by Flash Player in this group")
    args = parser.parse_args()
    paths = [args.javascript, args.webassembly, args.native]
    verified = [verify_report(path, index == 2) for index, path in enumerate(paths)]
    errors = [error for _, _, issues in verified for error in issues]
    if errors:
        parser.exit(1, "\n".join(errors) + "\n")
    if verified[0][0] != verified[1][0] or verified[0][0] != verified[2][0] or verified[0][1] != verified[1][1]:
        parser.exit(1, "The reports describe different benchmarks or Web API inventories.\n")
    reports = list(map(read_json, paths))
    web = reports[1]
    native_only = native_only_members(web, reports[2])
    regressions = sorted(name for name in native_only if group_for(name) in args.require_parity)
    if regressions:
        parser.exit(1, "Members announced only by Flash Player:\n" + "\n".join(regressions) + "\n")
    counts = Counter(group_for(name) for name in native_only.elements())
    inventory = read_json(args.inventory)
    web_groups = inventory_groups(inventory, web)
    native_groups = {}
    missing = Counter((group_for(issue["member"].rsplit(".", 1)[0]), issue["status"])
                      for issue in reports[2]["api"]["issues"])
    for group, values in web_groups.items():
        gaps, unavailable = missing[group, "fail"], missing[group, "skip"]
        native_groups[group] = dict(announced=sum(values.values()) - gaps - unavailable,
                                    gaps=gaps, unavailable=unavailable)
    if sum(values["announced"] for values in native_groups.values()) != reports[2]["api"]["visible"]:
        parser.exit(1, "Inconsistent native group inventory.\n")
    snapshot = {
        "measuredOn": args.measured_on.isoformat(),
        "benchmarkSwfSha256": sha256((Path(__file__).with_name("FlashStudio-Lab.swf")).read_bytes()).hexdigest(),
        "sdk": "Flash Player 32",
        "types": web["api"]["types"],
        "members": web["api"]["members"],
        "functionalScenarios": len(web["tests"]),
        "results": dict(zip(("JavaScript", "WebAssembly", "Flash Player"), map(summarize, reports), strict=True)),
        "opcodes": {key: web["opcodes"][key] for key in ("known", "checked", "rejected", "present", "verified")},
        "webGroups": web_groups,
        "nativeGroups": native_groups,
        "announcedOnlyByFlashPlayer": {group: counts[group] for group in GROUPS},
    }
    publish_reference(inventory, web, reports[2], snapshot)
    for language in ("en", "fr"):
        update_charts(snapshot, language)
    (DOCS / "avm2-snapshot.json").write_text(json.dumps(snapshot, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
