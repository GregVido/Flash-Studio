# Flash Studio · AVM1 Lab

[AvmLab.swf](AvmLab.swf) runs the same SWF 8 action records on a local Flash Player and in the JS and WebAssembly exports. The Python assembler uses the standard library. The test pages run on loopback. The comparison needs the Flash Studio CLI, Node, playwright-core and Edge.

```powershell
python benchmarks/avm1/build.py
python benchmarks/avm1/verify.py --cli $cli --electron $electron --plugin $plugin --strict
python benchmarks/avm1/versions.py --cli $cli --electron $electron --plugin $plugin
python benchmarks/avm1/snapshot.py
python benchmarks/avm1/charts.py
```

Omit both player options to reuse the recorded Flash Player reference. Use an Electron installation with an existing compatible Pepper plugin for a new capture. The harness writes logs, a new reference and a per-member diff under `artifacts/avm1-lab`. Review the reference before replacing the tracked file. Add `--strict` to fail on a functional difference. Missing rows, different results between JS and WASM, and export omissions always fail.

The version suite builds SWF 8, 9, 10 and 16 fixtures in a temporary test area. It checks version-dependent APIs and reads properties after assigning them to a real button, a clip and an XML document. The suite compares all three hosts and writes raw measurements to `artifacts/avm1-lab/versions/report.json`. Matching `undefined` readings remain inconclusive.

## Latest three-engine capture

The [machine-readable report](results.json) lists individual differences and the SWF versions that supplied additional evidence. Run `snapshot.py` after a live capture, then `charts.py` to refresh both README charts. The snapshot script checks the lab digest, reference, raw logs, version fixtures and web results.

| Measurement | JavaScript | WebAssembly |
| --- | ---: | ---: |
| Functional scenarios matching Flash Player | 224 / 224 | 224 / 224 |
| SWF 8, 9, 10 and 16 comparisons | 168 / 168 | 168 / 168 |
| Initial matching member types | 813 | 813 |
| Additional readings with initialized objects or later versions | 28 | 28 |
| Different member types | 18 | 18 |
| Inconclusive after additional checks | 2 | 2 |

The SWF 8 dashboard reports the initial catalogue. The separate version suite checks runtime state, including local playback, connection shutdown, initialized filters and an image loaded over loopback. A matching undefined result can pass a comparison while providing no evidence of API availability. The combined 841 readings cover types or observed values. They do not certify every possible call.

The tests use only the local playback mode of NetConnection. They do not require a media server. The browser bridge exposes registered callbacks, including XML calls. It does not evaluate arbitrary JavaScript from a movie. Policy XML is subject to browser access controls. The Flash Player comparison covers the policy broadcaster and empty calls, not external policy decisions.

## Interactive dashboard

Open the SWF or its HTML5 export. Click the tabs or press **1–4** to switch between checks, API readings, instructions and differences. Use the arrow keys to change pages. Each row compares the observed result with the recording from Flash Player. The timed loop compares its checksum only. Elapsed milliseconds depend on the machine and the host.

## What the numbers mean

- **Instructions**. The build scans the generated SWF, including nested function bodies, exception handlers and with blocks. It checks all 102 entries in [opcodes.json](opcodes.json), including End. GetURL, GetURL2 and FSCommand2 use an inert command with no external URL. The browser check asserts all three payloads via the local `flashstudio:fscommand` event. It never executes a host command. Execution probes check groups of instructions, including operand order and branch destinations.
- **Catalogue**. [discover.py](discover.py) enumerates names on a clean Flash Player using ASSetPropFlags in a separate SWF. Run it with the same Electron and plugin options to recreate the inventory. [api.json](api.json) records 861 names across accessible scopes and prototypes. The Lab reads their types on actual receivers where available. Undefined properties are inconclusive. A matching type alone cannot establish that a method works. Player internals can appear here and dynamic fields can be absent.
- **Behaviour**. [probes.py](probes.py) sends observed results to the shared [benchmark host](../performance/launch.cjs). Run the resulting SWF only in a trusted local environment. The harness never asks for a real account, capture device or remote service.
