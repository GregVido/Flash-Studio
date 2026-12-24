"""Validate raw sessions, then render the repository charts and data summary."""
import argparse
from hashlib import sha256
from html import escape
import json
from math import ceil
from pathlib import Path
from statistics import median

from build import HERE, MOVIES, ROOT

ENGINES = {"flash": ("Flash Player", "#ff9f50"), "wasm": ("WebAssembly", "#44f5d2"),
           "js": ("JavaScript", "#8faaff")}
# Key, EN, FR, workload, unit. Extra metrics are available in the website and table.
CARDS = [
    ("orbit", "Gravity calculations", "Calculs de gravité", "OrbitMath", "ms"),
    ("perlin", "Perlin noise", "Bruit de Perlin", "PerlinField", "ms"),
    ("rate", "Script frame rate", "Cadence du script", "VectorFlow", "fps"),
    ("p95", "Frame interval · P95", "Intervalle entre images · P95", "VectorFlow", "ms"),
    ("heapPeak", "Peak private memory", "Pic de mémoire privée", "HeapArena", "MiB"),
    ("heapAfter", "1 s after clear()", "1 s après clear()", "HeapArena", "MiB"),
]


def summarize(data):
    n = data["rounds"]
    if n < 3 or set(data["movies"]) != set(MOVIES):
        raise ValueError("Publish at least three complete rounds of all workloads")
    for movie in MOVIES:
        digest = sha256((HERE / (movie + ".swf")).read_bytes()).hexdigest()
        if data["movies"][movie] != digest:
            raise ValueError("SWF has changed since measurement: " + movie)
    remaining = {(movie, engine, r) for movie in MOVIES for engine in ENGINES for r in range(1, n + 1)}
    values, checks, hosts = {}, {}, {}
    for run in sorted(data["runs"], key=lambda item: item["round"]):
        name, engine = run["movie"], run["engine"]
        key = name, engine, run["round"]
        if key not in remaining:
            raise ValueError(f"Unknown or duplicate run: {key}")
        remaining.remove(key)
        if hosts.setdefault(engine, run["host"]) != run["host"]:
            raise ValueError(f"Host changed for {engine}")
        if not run["signature"] or checks.setdefault(name, run["signature"]) != run["signature"]:
            raise ValueError(f"Workload signature mismatch: {key}")
        samples = run["ms"]
        count = {"OrbitMath": 7, "PerlinField": 7, "VectorFlow": 120}.get(name, 1)
        memory_run = name in ("HeapArena", "AtlasMemory")
        if (len(samples) != count or any(type(x) is not int or x < 0 for x in samples)
                or (not memory_run and sum(samples) == 0)):
            raise ValueError(f"Invalid timer samples: {key}")
        if name == "VectorFlow":
            result = {"rate": count * 1000 / sum(samples), "p95": sorted(samples)[ceil(.95 * count) - 1]}
        elif memory_run:
            b = run["privateBytes"]
            if b["samples"] < 5 or b["peak"] < b["held"] or min(b.values()) <= 0:
                raise ValueError(f"Invalid memory sample: {key}")
            prefix = "heap" if name == "HeapArena" else "atlas"
            result = {prefix + "Time": samples[0], prefix + "Baseline": b["baseline"] / 2**20}
            for phase in ("peak", "held", "after"):
                result[prefix + phase.title()] = (b[phase] - b["baseline"]) / 2**20
        else:
            result = {"orbit" if name == "OrbitMath" else "perlin": median(samples)}
        for metric, value in result.items():
            values.setdefault(metric, {}).setdefault(engine, []).append(round(value, 4))
    if remaining or hosts["wasm"] != hosts["js"]:
        raise ValueError(f"Incomplete or inconsistent comparison: {sorted(remaining)}")
    return {k: v for k, v in data.items() if k not in ("runs", "movies")} | {
        "hosts": hosts, "sessions": len(data["runs"]), "values": values}


def chart(report, lang):
    fr = lang == "fr"
    title = "Cinq SWF, trois moteurs" if fr else "Five SWFs, three runtimes"
    runs = report["rounds"]
    cpu = report["cpu"].replace("(R)", "").replace("(TM)", "")
    host = f'{cpu}    /    {report["ramGiB"]} {"Gio" if fr else "GiB"}    /    {report["date"]}'
    intro = (f"Médiane de {runs} lancements par moteur et par test" if fr else
             f"Median of {runs} launches per runtime and workload")
    svg = ['<svg xmlns="http://www.w3.org/2000/svg" width="1120" height="1016" viewBox="0 0 1120 1016"',
           ' role="img" aria-labelledby="title description">',
           f'<title id="title">{title}</title><desc id="description">{intro}</desc>',
           '<rect width="1120" height="1016" fill="#080c16" rx="26"/>',
           '<g font-family="Segoe UI,Arial,sans-serif">']

    def label(x, y, value, size=17, fill="#afbed5", bold=400, right=False):
        anchor = "end" if right else "start"
        svg.append(f'<text x="{x}" y="{y}" text-anchor="{anchor}" font-size="{size}" '
                   f'font-weight="{bold}" fill="{fill}">{escape(value)}</text>')

    label(35, 44, "FLASH STUDIO    /    PERFORMANCE", 16, "#44f5d2", 700)
    label(1085, 44, host, 16, right=True)
    label(34, 96, title, 39, "#f5f8ff", 700)
    label(36, 132, intro, 20)
    for i, (metric, en, french, movie, unit) in enumerate(CARDS):
        x, y = 28 + i % 2 * 540, 163 + i // 2 * 263
        svg.append(f'<rect x="{x}" y="{y}" width="524" height="247" rx="19" '
                   'fill="#101a2b" stroke="#283752"/>')
        label(x+23, y+39, french if fr else en, 24, "#f4f7ff", 650)
        unit = ({"fps": "i/s", "MiB": "Mio"}.get(unit, unit) if fr else unit)
        hint = ("plus élevé" if fr else "higher") if metric == "rate" else ("plus bas" if fr else "lower")
        label(x+23, y+68, movie + ".swf", 16)
        direction = ("↑ " if metric == "rate" else "↓ ") + hint
        if metric == "heapAfter":
            direction = "Δ au repos" if fr else "Δ vs idle"
        label(x+501, y+68, direction, 16, right=True)
        items = {key: median(report["values"][metric][key]) for key in ENGINES}
        low, high = min(0, *items.values()), max(0, *items.values())
        scale = 216 / (high - low or 1)
        zero = x + 169 - low * scale
        for index, (key, (name, color)) in enumerate(ENGINES.items()):
            mid = y + 110 + index * 49
            value = items[key]
            amount = f"{value:.1f}" if metric == "rate" or metric.startswith("heap") else f"{value:g}"
            if fr:
                amount = amount.replace(".", ",")
            label(x+23, mid+6, name, 19, "#dce6f6", 500)
            svg.append(f'<rect x="{x+169}" y="{mid-7}" width="216" height="14" rx="5" fill="#22314a"/>')
            width = abs(value * scale)
            svg.append(f'<rect x="{zero+min(0,value*scale):.2f}" y="{mid-7}" width="{width:.2f}" '
                       f'height="14" rx="{min(5,width/2):.2f}" fill="{color}"/>')
            if low < 0:
                svg.append(f'<path d="M{zero:.2f} {mid-10}v20" stroke="#edf4ff" stroke-width="1.5"/>')
            label(x+501, mid+6, amount + " " + unit, 19, color, 650, True)
    label(35, 984, ("Mémoire privée par rapport au repos · 128 Mio de données · sans nettoyage forcé"
                    if fr else "Process private memory relative to baseline · 128 MiB of ByteArray buffers · no forced GC"), 18)
    return "\n".join(svg + ["</g></svg>", ""])


def compare(previous, current):
    """Only compare runs of the same builds of the movies on the same hosts."""
    before, after = summarize(previous), summarize(current)
    for field in ("system", "cpu", "ramGiB", "player", "rounds", "hosts"):
        if before[field] != after[field]:
            raise ValueError(f"Different {field} across runs")
    signatures = {run["movie"]: run["signature"] for run in previous["runs"]}
    if any(signatures[run["movie"]] != run["signature"] for run in current["runs"]):
        raise ValueError("Workload signatures changed across runs")
    return before, after


def reflection_medians(data, report):
    """Resolve the median of three independent page medians per export."""
    if any(report["hosts"][key] != "Edge " + data["browser"] for key in ("js", "wasm")):
        raise ValueError("Different browsers in reflection and application measurements")
    if min(data["types"], data["members"]) <= 0 or not all(
            len(data["signature"][key]) == 64 for key in ("metadata", "status")):
        raise ValueError("Missing reflection data")
    result = []
    for version in ("before", "after"):
        values = {}
        for engine in ("js", "wasm"):
            runs = data[version][engine]
            if len(runs) != 3 or any(len(row) != 5 or not all(0 < ms < 60000 for ms in row) for row in runs):
                raise ValueError("Invalid reflection samples")
            values[engine] = median(median(row) for row in runs)
        result.append(values)
    return result


def comparison_chart(before, after, lang, reflection=None):
    """Paired bars share one scale per workload, including both web engines."""
    fr = lang == "fr"
    title = "Exports web · avant et après" if fr else "Web exports · before and after"
    subtitle = ("Médianes par test · plus court = mieux" if fr else
                "Median per workload · shorter is better")
    rows = [
        ("orbit", "Gravity", "Gravité", "OrbitMath", "ms"),
        ("perlin", "Perlin noise", "Bruit de Perlin", "PerlinField", "ms"),
        ("p95", "Frame interval · P95", "Intervalle · P95", "VectorFlow", "ms"),
        ("heapTime", "Buffer operations", "Opérations mémoire", "HeapArena", "ms"),
        ("atlasTime", "Bitmap operations", "Opérations bitmap", "AtlasMemory", "ms"),
        ("heapPeak", "Peak vs. idle", "Pic au-dessus du repos", "HeapArena", "Mio" if fr else "MiB"),
    ]
    if reflection:
        rows.insert(2, ("reflection", "API inventory", "Catalogue des API", "FlashStudio-Lab", "ms"))
    height = 186 + 91 * len(rows)
    svg = [f'<svg xmlns="http://www.w3.org/2000/svg" width="1120" height="{height}" viewBox="0 0 1120 {height}"',
           ' role="img" aria-labelledby="title description">',
           f'<title id="title">{title}</title><desc id="description">{subtitle}</desc>',
           f'<rect width="1120" height="{height}" rx="26" fill="#080c16"/>',
           '<g font-family="Segoe UI,Arial,sans-serif">']

    def label(x, y, value, size=17, color="#afbed5", bold=400):
        svg.append(f'<text x="{x}" y="{y}" font-size="{size}" fill="{color}" '
                   f'font-weight="{bold}">{escape(value)}</text>')

    label(35, 54, title, 33, "#f5f8ff", 700)
    label(35, 88, subtitle, 18)
    label(35, 141, "SWF", 18, "#afbed5", 650)
    for i, engine in enumerate(("js", "wasm")):
        name, color = ENGINES[engine]
        label(316 + i*394, 141, name, 23, color, 650)
    for row, (metric, en, french, movie, unit) in enumerate(rows):
        y = 158 + row * 91
        svg.append(f'<rect x="22" y="{y}" width="1076" height="82" rx="14" fill="#101a2b"/>')
        label(36, y+35, french if fr else en, 19, "#e0eafe", 600)
        label(36, y+60, movie + ".swf", 15)
        if metric == "reflection":
            series = [[values[key] for values in reflection] for key in ("js", "wasm")]
        else:
            series = [[median(report["values"][metric][key]) for report in (before, after)] for key in ("js", "wasm")]
        scale = 200 / (max(map(max, series)) or 1)
        for col, pair in enumerate(series):
            x = 316 + col*394
            for line, value in enumerate(pair):
                mid = y+30+line*26
                color = ENGINES[("js","wasm")[col]][1] if line else "#8a9db8"
                legend = (("Avant", "Après") if fr else ("Before", "After"))[line]
                label(x, mid+5, legend, 15, color)
                width = max(0, value * scale)
                svg.append(f'<rect x="{x+62}" y="{mid-6}" width="{width:.2f}" height="12" rx="4" fill="{color}"/>')
                amount = f"{value:.1f}" if metric == "heapPeak" else f"{value:g}"
                if unit == "ms" and value == 0:
                    amount = "<1"
                label(x+277, mid+6, (amount.replace(".", ",") if fr else amount)+" "+unit, 17, color, 650)
    return "\n".join(svg + ["</g></svg>", ""])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", type=Path, default=HERE / "results.json")
    parser.add_argument("--out", type=Path, default=ROOT / "docs")
    parser.add_argument("--baseline", type=Path, help="Also write before-and-after charts for a matching dataset")
    args = parser.parse_args()
    data = json.loads(args.input.read_text(encoding="utf8"))
    reflection = None
    baseline = args.baseline
    if baseline is None and args.input == HERE / "results.json":
        baseline = HERE / "before.json"
        reflection = json.loads((HERE / "reflection.json").read_text(encoding="utf8"))
    if baseline:
        old, report = compare(json.loads(baseline.read_text(encoding="utf8")), data)
        if reflection:
            reflection = reflection_medians(reflection, report)
    else:
        report = summarize(data)
    (args.out / "media").mkdir(parents=True, exist_ok=True)
    (args.out / "performance.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf8")
    for lang in ("en", "fr"):
        if baseline:
            (args.out / "media" / f"changes-{lang}.svg").write_text(comparison_chart(old, report, lang, reflection), encoding="utf8")
        (args.out / "media" / f"performance-{lang}.svg").write_text(chart(report, lang), encoding="utf8")
    print(f'Validated {report["sessions"]} sessions and {len(MOVIES)} matching signatures.')


if __name__ == "__main__":
    main()
