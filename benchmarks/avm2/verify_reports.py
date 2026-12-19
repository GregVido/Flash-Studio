"""Verify AVM2 Lab reports from JavaScript, WebAssembly and Flash Player."""

import argparse
import json
import subprocess
from fractions import Fraction
from pathlib import Path

from opcode_checks import formats


def verify_report(path, allow_contextual):
    report = json.loads(path.read_text(encoding="utf-8-sig"))
    if report["format"] != 2:
        raise ValueError(f"{path}: expected an AVM2 Lab report in format 2")
    tests = {test["id"]: test for test in report["tests"]}
    if not tests or len(tests) != len(report["tests"]):
        raise ValueError(f"{path}: empty or duplicate test IDs")

    errors = []
    for test in tests.values():
        if test["status"] == "pass":
            continue
        if allow_contextual and test["status"] == "skip" and test["contextual"]:
            continue
        errors.append(f"{path}: {test['id']} ({test['status']}) — {test['detail']}")

    opcodes = report["opcodes"]
    expected = {name: "rejected" if form == "!" else "roundtrip" for name, form in formats().values()}
    rows = opcodes["formats"]
    emitted = {row["instruction"]: row["count"] for row in rows if row["count"] > 0}
    if (len(rows) != len(expected) or opcodes["known"] != len(rows) or opcodes["checked"] != len(rows)
            or {row["instruction"]: row["codec"] for row in rows} != expected
            or opcodes["rejected"] != list(expected.values()).count("rejected")
            or any(row["count"] < 0 or (row["codec"] == "rejected" and row["count"]) for row in rows)
            or len(emitted) != opcodes["present"]):
        errors.append(f"{path}: inconsistent ABC codec results or emitted instruction counts")
    fixtures = {}
    for row in opcodes["instructions"]:
        name, cases = row["instruction"], row["cases"]
        if name not in emitted or name in fixtures or not cases:
            errors.append(f"{path}: missing or duplicate P-code fixtures for {name}")
        fixtures[name] = frozenset(cases)
        for case, status in cases.items():
            if status != "pass" or tests.get(case, {}).get("status") != "pass":
                errors.append(f"{path}: {name} has no passing result for {case}")
    if not 0 < len(fixtures) == opcodes["targeted"] == opcodes["verified"] == opcodes["present"] <= opcodes["known"]:
        errors.append(f"{path}: targeted or verified instruction count disagrees with the fixtures")
    api = report["api"]
    if api["notChecked"] != 0 or api["visible"] + api["missing"] + api["unavailable"] != api["members"]:
        errors.append(f"{path}: SDK inspection has not finished")

    checksums = {}
    for case, test in tests.items():
        metrics = test["metrics"]
        if metrics and "checksum" in metrics:
            checksums[case] = metrics["checksum"]
    # These probes emit stable results, including the exact Flash GroupSpecifier wire format.
    network_results = {case: item["detail"] for case, item in tests.items() if case.startswith("net-")}
    signature = (
        tests.keys(), checksums, fixtures, emitted, expected, api["types"], api["members"], network_results
    )
    print(f"{path}: {sum(test['status'] == 'pass' for test in tests.values())}/{len(tests)} tests passed, "
          f"{len(rows)} codec checks, {opcodes['verified']} instructions verified, "
          f"{api['visible']}/{api['members']} SDK members reported")
    api_signature = (
        api["visible"], api["missing"], api["unavailable"],
        sorted((issue["member"], issue["status"]) for issue in api["issues"])
    )
    return signature, api_signature, errors


def verify_publication(path):
    """Check the encoded streams produced by the lab's publisher, not just its start notification."""
    command = ["ffprobe", "-v", "error", "-protocol_whitelist", "file", "-show_entries",
               "stream=codec_name,profile,level,width,height,r_frame_rate", "-of", "json", str(path.resolve())]
    try:
        result = subprocess.run(command, capture_output=True, check=True, timeout=15)
        tracks = json.loads(result.stdout)["streams"]
        video = next(t for t in tracks if t["codec_name"] == "h264")
        if (video["profile"] != "Main" or video["level"] != 31 or
                (video["width"], video["height"]) != (160, 120) or Fraction(video["r_frame_rate"]) != 12):
            return f"{path}: unexpected H.264 stream {video}"
        if not any(t["codec_name"] == "aac" for t in tracks):
            return f"{path}: no AAC audio stream"
    except (OSError, ValueError, ZeroDivisionError, KeyError, subprocess.SubprocessError, StopIteration) as error:
        return f"{path}: cannot verify RTMP publication ({type(error).__name__})"
    print(f"{path}: H.264 Main 3.1, 160 x 120 at 12 fps, AAC audio")
    return None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("javascript", type=Path)
    parser.add_argument("webassembly", type=Path)
    parser.add_argument("--native", type=Path, help="Flash Player report; permits explicitly contextual skips")
    parser.add_argument("--published", type=Path, action="append", default=[],
                        help="Also inspect an RTMP publication file with ffprobe (repeat for each backend)")
    args = parser.parse_args()
    paths = [args.javascript, args.webassembly]
    if args.native:
        paths.append(args.native)
    reference = None
    web_api_reference = None
    errors = []
    for index, path in enumerate(paths):
        signature, api_signature, issues = verify_report(path, allow_contextual=index == 2)
        errors.extend(issues)
        if reference is None:
            reference = signature
            web_api_reference = api_signature
        elif signature != reference:
            errors.append(f"{path}: test IDs, checksums, network results or SWF coverage differ from {paths[0]}")
        if index == 1 and api_signature != web_api_reference:
            errors.append(f"{path}: the JavaScript and WebAssembly API inventories differ")
    for path in args.published:
        issue = verify_publication(path)
        if issue:
            errors.append(issue)
    if errors:
        parser.exit(1, "\n".join(errors) + "\n")


if __name__ == "__main__":
    main()
