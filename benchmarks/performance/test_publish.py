"""Run with python -m unittest discover -s benchmarks/performance."""
import json
import unittest
from xml.etree import ElementTree

from publish import HERE, ROOT, summarize, chart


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
