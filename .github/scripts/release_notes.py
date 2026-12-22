"""Derive the installer version and release notes from reachable semantic tags."""

import argparse
from collections import defaultdict
import json
import os
from pathlib import Path
import re
import subprocess


VERSION = re.compile(r"[vV]?(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)")
SECTIONS = (
    ("📚 Documentation", r"📝|📚|\b(?:docs?|readme|documentation)\b"),
    ("🧪 Tests & Benchmarks", r"🧪|✅|\b(?:tests?|benchmark|lab|coverage)\b"),
    ("⚡ Performance Improvements", r"⚡|\b(?:optim\w+|performance|speed|latency|memory)\b"),
    ("🛠️ Stability & Bug Fixes", r"🐛|🚑|\b(?:fix\w*|crash\w*|regression)\b"),
    ("🔊 Audio, Video & Networking", r"\b(?:rtmp|amf\d?|video|media|audio|sound|stream\w*|network\w*|websocket\w*)\b"),
    ("🎨 Rendering & Animation", r"\b(?:render\w*|graphics|display|bitmap\w*|sprites?|stage3d|textures?|filters?|text|font\w*|animation\w*|geometry)\b"),
    ("🖥️ User Interface & Editing", r"\b(?:ui|editor|edit\w*|winui|interface|window|theme|toolbars?|tabs?|workspace|menu\w*)\b"),
    ("🧩 ActionScript Compatibility", r"\b(?:avm\s?[12]|as[23]|actionscript|bytecode|decompil\w*|abc|flash (?:player )?api|scripts?)\b"),
    ("🚀 HTML5 & WebAssembly", r"\b(?:html5|webassembly|wasm|javascript|js|web)\b"),
    ("📦 Build & Distribution", r"👷|📦|\b(?:build|installer|workflow|ci|release\w*)\b"),
    ("✨ Other Improvements", r".*"),
)


def git(*args):
    return subprocess.check_output(["git", *args], encoding="utf-8").strip()


def versions(tags):
    return {tuple(map(int, match.groups())): tag for tag in tags if (match := VERSION.fullmatch(tag))}


def plan(tags, on_head, override):
    reachable = versions(tags)
    current = versions(on_head)
    if override:
        match = VERSION.fullmatch(override)
        if not match:
            raise ValueError("Expected MAJOR.MINOR.PATCH")
        number = tuple(map(int, match.groups()))
    elif current:
        number = max(current)
    elif reachable:
        major, minor, patch = max(reachable)
        number = (major, minor, patch + 1)
    else:
        number = (1, 0, 0)
    if reachable and (number < max(reachable) or (number == max(reachable) and number not in current)):
        raise ValueError("Choose a version newer than the existing releases")
    previous = max((key for key in reachable if key < number), default=None)
    version = ".".join(map(str, number))
    return version, current.get(number, version), reachable.get(previous)


def notes(repository, version, tag, previous):
    # Include every non-merge commit since the previous numbered release, including
    # changes previously packaged only as build-N snapshots.
    rev = f"{previous}..HEAD" if previous else "HEAD"
    log = git("log", "--reverse", "--no-merges", "--format=%H%x09%s", rev)
    groups = defaultdict(dict)
    for line in log.splitlines():
        sha, _, subject = line.partition("\t")
        title = next(title for title, pattern in SECTIONS if re.search(pattern, subject, re.I))
        # Markdown is data, never a shell fragment or a workflow expression.
        text = re.sub(r"^[^\w]+", "", subject).strip() or "Update"
        text = re.sub(r"([\\\[\]<>*_])", r"\\\1", text)
        text = text[0].upper() + text[1:]
        text = text.replace("; ", ". ")
        groups[title].setdefault(text, []).append(f"[{sha[:7]}]({repository}/commit/{sha})")
    count = len(log.splitlines())
    lines = ["# What's New", "", f"Flash Studio V{version} for Windows 11 · {count} "
             f"{'change' if count == 1 else 'changes'}" + (f" since {previous}." if previous else "."), ""]
    highlights = Path("docs/releases") / f"{version}.md"
    if highlights.is_file():
        lines.extend([highlights.read_text(encoding="utf-8").strip(), ""])
    snapshot = Path("docs/avm2-snapshot.json")
    if snapshot.exists() and (not previous or git("diff", "--name-only", rev, "--", snapshot.as_posix())):
        audit = json.loads(snapshot.read_text(encoding="utf-8"))
        op = audit.get("opcodes", {})
        lines.extend(["## 📊 AVM2 Lab", ""])
        for player, results in audit["results"].items():
            skipped = results["contextual"]
            detail = f", {skipped} contextual" if skipped else ""
            lines.append(f"- **{player}** · {results['passed']}/{audit['functionalScenarios']} scenarios passed{detail}.")
        if "checked" in op:
            lines.append(f"- **{op['checked']}/{op['known']}** bytecode formats checked, including "
                         f"{op['rejected']} expected rejections. Behavioral tests cover {op['verified']} "
                         f"of the {op['present']} instructions emitted by the benchmark.")
        lines.append("")
    if highlights.is_file():
        lines.extend(["<details>", f"<summary>📜 Browse all {count} changes by topic</summary>", ""])
    for title, _ in SECTIONS:
        if title in groups:
            lines.extend([f"## {title}", ""])
            for subject, links in groups[title].items():
                lines.append(f"- {subject.rstrip('.')}. ({', '.join(links)})")
            lines.append("")
    if highlights.is_file():
        lines.extend(["</details>", ""])
    lines.extend(["---", "", "## 💾 Downloads", "",
                  "- **x64** for Intel and AMD PCs · **ARM64** for Windows on Arm.",
                  "- Choose **Setup.exe** to install Flash Studio or the **ZIP** for a portable copy.", ""])
    if previous:
        lines.append(f"**[Full changelog · {previous} → {tag}]({repository}/compare/{previous}...{tag})**")
    return "\n".join(lines) + "\n"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--version", default="")
    parser.add_argument("--output", type=Path, default=Path("release-notes.md"))
    args = parser.parse_args()
    requested = args.version.strip()
    if not requested and os.environ.get("GITHUB_EVENT_NAME") == "push":
        prefix = "🚀 Release Flash Studio "
        subject = git("log", "-1", "--format=%s")
        if subject.startswith(prefix):
            requested = subject[len(prefix):]
    version, tag, previous = plan(git("tag", "--merged", "HEAD").splitlines(),
                                  git("tag", "--points-at", "HEAD").splitlines(), requested)
    if tag in git("tag", "--list", tag).splitlines() and git("rev-list", "-1", tag) != git("rev-parse", "HEAD"):
        raise ValueError(f"{tag} already belongs to a different commit")
    repo = os.environ.get("GITHUB_REPOSITORY", "GregVido/Flash-Studio")
    args.output.write_text(notes("https://github.com/" + repo, version, tag, previous), encoding="utf-8")
    print(f"Flash Studio V{version} ({tag})")
    if os.environ.get("GITHUB_OUTPUT"):
        with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as output:
            print(f"version={version}\ntag={tag}", file=output)
