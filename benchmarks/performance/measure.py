"""Run one workload at a time in fresh Windows hosts. See README for the protocol."""
import argparse
from datetime import datetime, timezone
from hashlib import sha256
import json
import os
from pathlib import Path
import platform
import shutil
import statistics
import subprocess
import tempfile
import time
import winreg

import psutil

from build import HERE, MOVIES, OUT

ENGINES = ("flash", "wasm", "js")


def observe(process, exe):
    # Work in private bytes. RSS double-counts pages shared by browser child processes.
    samples = []
    root = psutil.Process(process.pid)
    while process.poll() is None:
        now = time.time_ns() // 1000000
        amount = 0
        try:
            children = root.children(recursive=True) + [root]
        except psutil.NoSuchProcess:
            break
        for child in children:
            try:
                if child.name().lower() == exe:
                    amount += child.memory_info().private
            except psutil.NoSuchProcess:
                pass
        if amount:
            samples.append((now, amount))
        time.sleep(0.015)
    return samples


def measure(args, name, engine):
    native = engine == "flash"
    root = HERE if native else args.exports / engine / name
    exe = args.electron if native else shutil.which("node")
    with tempfile.TemporaryDirectory(dir=args.exports, ignore_cleanup_errors=True) as profile:
        command = [exe, HERE / "launch.cjs", engine, name, root.resolve(), profile]
        env = dict(os.environ, FLASHSTUDIO_TEST_PPAPI=str(args.plugin.resolve()))
        with tempfile.TemporaryFile() as logs:
            with subprocess.Popen(command, stdout=logs, stderr=logs, env=env,
                                  creationflags=subprocess.CREATE_NO_WINDOW) as proc:
                samples = observe(proc, args.electron.name.lower() if native else "msedge.exe")
            logs.seek(0)
            output = logs.read().decode("utf8", "replace")
    markers = {}
    for line in output.splitlines():
        if line.startswith("BENCH "):
            _, stamp, data = line.split(" ", 2)
            fields = data.split("|")
            markers[fields[0]] = int(stamp)
            if fields[0] == "host":
                host = fields[1]
            if fields[0] == "done":
                times = list(map(int, fields[1].split(",")))
                signature = fields[2]
    if proc.returncode or not all(k in markers for k in ("host", "ready", "start", "done")):
        raise RuntimeError(f"{name}/{engine}: missing report. {output[-1800:]}")
    expected = {"VectorFlow": 120, "AtlasMemory": 1, "HeapArena": 1}.get(name, 7)
    # A single allocation phase may end within the same getTimer() tick.
    # Only accept that reading when the full memory trace can be verified.
    memory_run = name in ("HeapArena", "AtlasMemory")
    if len(times) != expected or not signature or min(times) < 0 or (not memory_run and sum(times) == 0):
        raise ValueError(f"{name}/{engine}: invalid result {times} {signature}")
    result = dict(movie=name, engine=engine, host=host, ms=times, signature=signature)
    if memory_run:
        if "held" not in markers or "released" not in markers:
            raise ValueError(f"{name}/{engine}: incomplete memory phases")
        start, held_at, released, done = (markers[key] for key in ("start", "held", "released", "done"))
        if not start <= held_at < released < done:
            raise ValueError(f"{name}/{engine}: invalid memory phase order")

        def window(a, b):
            values = [value for t, value in samples if a <= t < b]
            if len(values) < 5:
                raise ValueError(f"Incomplete memory sample in {engine}: {len(values)}")
            return values
        baseline = window(start - 400, start)
        peak = window(start, released)
        held = window(held_at + 300, released - 50)
        after = window(released + 850, done - 30)
        result["privateBytes"] = dict(baseline=statistics.median(baseline), peak=max(peak),
                                      held=statistics.median(held), after=statistics.median(after),
                                      samples=len(peak))
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--electron", required=True, type=Path)
    parser.add_argument("--plugin", required=True, type=Path)
    parser.add_argument("--exports", type=Path, default=OUT)
    parser.add_argument("--rounds", type=int, default=3)
    parser.add_argument("--output", type=Path, default=OUT / "samples.json")
    parser.add_argument("--movies", choices=MOVIES, nargs="+", default=MOVIES)
    args = parser.parse_args()
    args.output.parent.mkdir(exist_ok=True, parents=True)
    if args.output.exists() or args.rounds < 1:
        parser.error("Choose a fresh output file and at least one round")
    with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r"HARDWARE\DESCRIPTION\System\CentralProcessor\0") as key:
        cpu = winreg.QueryValueEx(key, "ProcessorNameString")[0].strip()
    version = subprocess.check_output(["powershell.exe","-NoProfile","-Command",
        "(Get-Item -LiteralPath $env:FLASHSTUDIO_TEST_PPAPI).VersionInfo.FileVersion"],
        env=dict(os.environ, FLASHSTUDIO_TEST_PPAPI=str(args.plugin.resolve())), text=True).strip()
    data = dict(date=datetime.now(timezone.utc).date().isoformat(), system=platform.platform(), cpu=cpu,
                ramGiB=round(psutil.virtual_memory().total / 2**30), player=version, rounds=args.rounds,
                movies={name:sha256((HERE/(name+".swf")).read_bytes()).hexdigest() for name in args.movies}, runs=[])
    for movie, digest in data["movies"].items():
        for engine in ("js", "wasm"):
            stamp = args.exports / engine / movie / "input.sha256"
            if not stamp.exists() or stamp.read_text(encoding="ascii").strip() != digest:
                parser.error(f"Missing or stale {engine} export of {movie}. Run build.py first.")
    for index in range(args.rounds):
        for name in args.movies:
            for position in range(3):
                engine = ENGINES[(position + index) % 3]
                run = measure(args, name, engine)
                run["round"] = index + 1
                data["runs"].append(run)
                print(index+1, name, engine, sum(run["ms"]), run["signature"][:28], run.get("privateBytes",""), flush=True)
                args.output.write_text(json.dumps(data, indent=2) + "\n", encoding="utf8")


if __name__ == "__main__":
    main()
