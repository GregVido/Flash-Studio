"""Run with python -m unittest discover -s benchmarks/performance."""
import json
import unittest
from xml.etree import ElementTree

from publish import HERE, ROOT, summarize, chart, compare, comparison_chart, reflection_medians


class PerformanceReport(unittest.TestCase):
    def setUp(self):
        self.data = json.loads((HERE / "results.json").read_text(encoding="utf8"))

    def test_published_charts_and_series(self):
        summary = summarize(self.data)
        docs = ROOT / "docs"
        self.assertEqual(summary, json.loads((docs / "performance.json").read_text(encoding="utf8")))
        for language in ("fr", "en"):
            svg = chart(summary, language)
            ElementTree.fromstring(svg)
            self.assertEqual(svg, (docs / "media" / f"performance-{language}.svg").read_text(encoding="utf8"))

    def test_comparison(self):
        baseline = json.loads((HERE / "before.json").read_text(encoding="utf8"))
        before, after = compare(baseline, self.data)
        timings = json.loads((HERE / "reflection.json").read_text(encoding="utf8"))
        reflection = reflection_medians(timings, after)
        for language in ("fr", "en"):
            svg = comparison_chart(before, after, language, reflection)
            root = ElementTree.fromstring(svg)
            self.assertEqual(root.find("{*}rect").get("height"), root.get("height"))
            self.assertEqual(svg, (ROOT / "docs" / "media" / f"changes-{language}.svg").read_text(encoding="utf8"))
        timings["after"]["js"][0].pop()
        with self.assertRaisesRegex(ValueError, "reflection samples"):
            reflection_medians(timings, after)
        baseline["cpu"] += " changed"
        with self.assertRaisesRegex(ValueError, "Different cpu"):
            compare(baseline, self.data)
        baseline["cpu"] = self.data["cpu"]
        for run in baseline["runs"]:
            run["signature"] += "!"
        with self.assertRaisesRegex(ValueError, "signatures changed"):
            compare(baseline, self.data)

    def test_reject_incomplete_or_duplicate_rounds(self):
        last = self.data["runs"].pop()
        with self.assertRaisesRegex(ValueError, "Incomplete"):
            summarize(self.data)
        self.data["runs"].extend([last, last])
        with self.assertRaisesRegex(ValueError, "duplicate"):
            summarize(self.data)

    def test_reject_different_output(self):
        self.data["runs"][1]["signature"] = "different"
        with self.assertRaisesRegex(ValueError, "signature"):
            summarize(self.data)

    def test_reject_changed_movie(self):
        self.data["movies"]["PerlinField"] = "different"
        with self.assertRaisesRegex(ValueError, "SWF has changed"):
            summarize(self.data)

    def test_submillisecond_memory_phase_requires_a_valid_trace(self):
        before = summarize(self.data)
        runs = [r for r in self.data["runs"] if "privateBytes" in r and r["engine"] == "js"]
        for run in runs:
            run["ms"] = [0]
        after = summarize(self.data)
        for language in ("fr", "en"):
            svg = ElementTree.fromstring(comparison_chart(before, after, language))
            self.assertIn("<1 ms", list(svg.itertext()))
        runs[0]["privateBytes"]["samples"] = 0
        with self.assertRaisesRegex(ValueError, "Invalid memory sample"):
            summarize(self.data)

    def test_frame_and_private_memory_calculations(self):
        runs = self.data["runs"]
        flow = next(r for r in runs if r["movie"] == "VectorFlow" and r["engine"] == "js")
        flow["ms"] = [90] * 6 + [10] * 114
        heap = next(r for r in runs if r["movie"] == "HeapArena" and r["engine"] == "wasm")
        heap["privateBytes"].update(baseline=50 << 20, peak=100 << 20, held=95 << 20, after=48 << 20)
        values = summarize(self.data)["values"]
        self.assertEqual(values["p95"]["js"][0], 10)
        self.assertAlmostEqual(values["rate"]["js"][0], 120000 / 1680, places=4)
        self.assertEqual(values["heapPeak"]["wasm"][0], 50)
        self.assertEqual(values["heapAfter"]["wasm"][0], -2)
