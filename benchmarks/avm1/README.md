# Flash Studio · AVM1 Lab

[AvmLab.swf](AvmLab.swf) runs the same SWF 8 action records on a local Flash Player and in the JS and WebAssembly exports. The Python assembler uses the standard library. The test pages run on loopback. The comparison needs the Flash Studio CLI, Node, playwright-core and Edge.

```powershell
python benchmarks/avm1/build.py
python benchmarks/avm1/verify.py --cli $cli --electron $electron --plugin $plugin --strict
python benchmarks/avm1/versions.py --cli $cli --electron $electron --plugin $plugin
python benchmarks/avm1/snapshot.py
python benchmarks/avm1/charts.py
```

Omit both player options to reuse the recorded Flash Player reference. Use an Electron installation with an existing compatible Pepper plugin for a new capture. The harness writes logs, a new reference and a per-member diff under `artifacts/avm1-lab`. Review the reference before replacing the tracked file. Add `--strict` to fail on a functional or member type difference. Missing rows, different results between JS and WASM, and export omissions always fail.

The version suite builds SWF 8, 9, 10 and 16 fixtures in a temporary test area. It checks version-dependent APIs and reads properties after assigning them to a real button, a clip and an XML document. The suite compares all three hosts and writes raw measurements to `artifacts/avm1-lab/versions/report.json`. An `undefined` reading alone remains inconclusive. The suite also compares property ownership, enumerability, assignment and deletion with a missing name as a negative control.

## Latest three-engine capture

The [machine-readable report](results.json) lists individual differences and the SWF versions that supplied additional evidence. Run `snapshot.py` after a live capture, then `charts.py` to refresh both README charts. The snapshot script checks the lab digest, reference, raw logs, version fixtures and web results.

| Measurement | JavaScript | WebAssembly |
| --- | ---: | ---: |
| Functional scenarios matching Flash Player | 248 / 248 | 248 / 248 |
| SWF 8, 9, 10 and 16 comparisons | 296 / 296 | 296 / 296 |
| Initial matching member types | 831 | 831 |
| Additional readings with initialized objects or later versions | 28 | 28 |
| Properties confirmed by descriptor checks | 2 | 2 |
| Different member types | 0 | 0 |
| Inconclusive after additional checks | 0 | 0 |

SWF 8 initially yields 30 inconclusive readings. Later versions or initialized objects resolve 28. The other two properties exist before assignment. The desktop player allows writing and deleting `_global.showRedrawRegions`. The accessor `MovieClip.prototype.forceSmoothing` stays unreadable after a write and cannot be deleted. Its setter controls a loaded bitmap. The report counts each name once.

These are **type and presence checks**. They include 14 host-dependent entries. The functional scenarios separately check observable behavior such as the original value returned by AS2 `Error.toString()`, including numbers and booleans. The desktop AS2 profile uses the read-only capability word measured in Pepper Flash Player 32.

## Host services

[results.json](results.json) lists two service classes and twelve operations under `hostServices`. The version suite compares their default responses in isolated player profiles. [extensions.cjs](extensions.cjs) then runs the same SWF 8 fixture with test handlers in the browser to check argument order, receivers, mutations, return values and rejection of inherited entries.

A page can install synchronous handlers before starting a trusted movie. Use an own data property named after the class and method, without `.prototype`. The receiver is the AS2 object. For example, to expose the size of an application-managed cache in bytes, the page can supply the following handler.

```js
window.flashStudioAvm1Services = {
    "AssetCache.getDiskUsage"() {
        return appCache.sizeInBytes;
    }
};
```

Only register operations the movie should be able to request. Validate every argument in the page. A loaded child movie does not inherit these grants. The default profile leaves the cache, pointer, file system and current fill untouched. It returns `undefined` for unhandled operations except the numeric `MovieClip.meth` slot, which returned zero on the tested clips. Mesh rendering, trailer effects and PowerPoint conversion require separate providers. The semantics of the private `meth` slot outside these tests remain unknown.

The tests use local NetConnection playback. The browser bridge supports XML calls and registered callbacks. The legacy `_evalJS` entry accepts bounded data expressions, string conversions and registered top-level calls. It does not evaluate arbitrary JavaScript. Policy XML remains subject to browser access controls. The Flash Player comparison covers the policy broadcaster and empty calls.

## Interactive dashboard

Open the SWF or its HTML5 export. Click the tabs or press **1–4** to switch between checks, API readings, instructions and differences. Use the arrow keys to change pages. Each row compares the observed result with the recording from Flash Player. The timed loop compares its checksum only. Elapsed milliseconds depend on the machine and the host.

## What the numbers mean

- **Instructions**. The build scans the generated SWF, including nested function bodies, exception handlers and with blocks. It checks all 102 entries in [opcodes.json](opcodes.json), including End. GetURL, GetURL2 and FSCommand2 use an inert command with no external URL. The browser check asserts all three payloads via the local `flashstudio:fscommand` event. It never executes a host command. Execution probes check groups of instructions, including operand order and branch destinations.
- **Catalogue**. [discover.py](discover.py) enumerates names on a clean Flash Player using ASSetPropFlags in a separate SWF. Run it with the same Electron and plugin options to recreate the inventory. [api.json](api.json) records 861 names across accessible scopes and prototypes. The Lab reads their types on actual receivers where available. Undefined values require additional evidence. A matching type alone cannot establish that a method works. Player internals can appear here and dynamic fields can be absent.
- **Behaviour**. [probes.py](probes.py) sends observed results to the shared [benchmark host](../performance/launch.cjs). Run the resulting SWF only in a trusted local environment. The harness never asks for a real account, capture device or remote service.
