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
    web_groups = inventory_groups(read_json(args.inventory), web)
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
    for language in ("en", "fr"):
        update_charts(snapshot, language)
    (DOCS / "avm2-snapshot.json").write_text(json.dumps(snapshot, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
