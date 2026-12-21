"""Validate raw sessions, then render the GitHub charts and the site's data file."""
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
        if (len(samples) != count or any(type(x) is not int or x < 0 for x in samples)
                or sum(samples) == 0):
            raise ValueError(f"Invalid timer samples: {key}")
        if name == "VectorFlow":
            result = {"rate": count * 1000 / sum(samples), "p95": sorted(samples)[ceil(.95 * count) - 1]}
        elif name in ("HeapArena", "AtlasMemory"):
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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", type=Path, default=HERE / "results.json")
    parser.add_argument("--out", type=Path, default=ROOT / "docs")
    args = parser.parse_args()
    report = summarize(json.loads(args.input.read_text(encoding="utf8")))
    (args.out / "media").mkdir(parents=True, exist_ok=True)
    (args.out / "performance.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf8")
    for lang in ("en", "fr"):
        (args.out / "media" / f"performance-{lang}.svg").write_text(chart(report, lang), encoding="utf8")
    print(f'Validated {report["sessions"]} sessions and {len(MOVIES)} matching signatures.')


if __name__ == "__main__":
    main()
