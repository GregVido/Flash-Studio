# Flash Player, WebAssembly and JavaScript performance

[45 baseline sessions](before.json) · [45 new sessions](results.json) · [Per-launch values](../../docs/performance.json) · [AVM2 compatibility](../avm2/README.md)

![Five SWFs in three runtimes. The WebAssembly export leads the gravity and Perlin workloads. All three are near 60 script frames per second.](../../docs/media/performance-en.svg)

## What changed between the two exports?

![Paired medians for JavaScript and WebAssembly across five workloads and the SDK inventory](../../docs/media/changes-en.svg)

The [baseline](before.json) and [new run](results.json) use the same SWFs, machine and host versions. The five result signatures matched in all 90 launches.

- **Gravity.** The compiler can reuse bound private methods inside loops. It resolves them on first use and leaves virtual lookups and accessors dynamic. The JavaScript median fell from 173 to 27 ms. WASM already batches this loop and stayed at 13 ms.
- **Perlin noise.** JavaScript reuses gradients across neighboring pixels in the same lattice cell. WASM packs four pixels at a time and handles the remaining pixels separately. Medians went from 86 to 19 ms in JS and from 11 to 10 ms in WASM.
- **Animation and memory.** Both exports stayed near 60 script events per second. The buffer workload peaked at 128.0 MiB in JS and 131.2 MiB in WASM above idle, compared with 129.2 and 128.9 MiB previously. Bitmap time went from 41 to 44 ms in JS and 42 to 43 ms in WASM. Three launches per configuration give limited evidence for small changes.

These measurements include the shared browser runtime, dispatch and browser API costs. The WASM export still executes parts of the program in JavaScript. Results depend on the workload. The [API inventory](../../docs/html5/members.md) measures availability separately.

## SDK inventory and behavior checks

[Raw inventory timings](reflection.json) · [Inspection script](inspect.cjs) · [Functional results](../../docs/avm2-snapshot.json)

Reading all 4,827 entries across 595 types went from 67.2 to **54.4 ms** in JS and from 67.5 to **52.8 ms** in WASM. The runtime skips allocations for unused E4X operations and walks only XML nodes affected by filtering. All four exports returned matching status and XML signatures.

The inventory measurement covers definition lookup, `describeType`, E4X traversal and member checks. It excludes the cost of invoking each API. The harness serves the local exports with additional module exports in memory so it can call the runtime directly. Each of three browser contexts per configuration runs two warm-ups and five timed scans. The chart uses the median of the three page medians. A separate untimed scan serializes the metadata and checks that mutating one XML result leaves the next result unchanged. The harness also compares opaque, translucent, clipped, reversed and fractional bitmap fills with a reference canvas.

- The Lab passed 279 scenarios in each web export. Flash Player passed 275 and skipped four context-dependent tests. Both web exports still reported 4,795 members. The 30 internal initializers and two RSL entries are tested [separately](../avm2/verify_runtime_sdk.py).
- Across nine AS2 and AS3 movies, 72 before/after screenshots matched exactly at four virtual times per export. We ran OrbitHop, Prism, MenuActions, Studio-Robot, flyguy, marvin_spectrum, wasted_sky, moteur and alien_hominid. The test compares text, SVG structure, navigation requests and errors as well. It uses software rendering with fixed input and timing. It does not measure live GPU performance.
- Across 144 Perlin configurations, all 10,413,408 pixels per path matched before and after. The tests cover all channel masks, stitched noise, offsets, zero octaves and scalar tails.

## Five standalone ActionScript programs

Each SWF runs automatically, shows the result on its 960 × 540 stage and uses the same [reporting code](Runner.as). The files in this table are the inputs used for both exports. Run one at a time. The memory tests deliberately allocate large buffers.

| Download | AS3 source | Measured work | Result check |
| --- | --- | --- | --- |
| [OrbitMath.swf](OrbitMath.swf) | [Source](OrbitMath.as) | 4,194,304 function calls per batch with a softened inverse-distance force | Rounded sum for every batch |
| [PerlinField.swf](PerlinField.swf) | [Source](PerlinField.as) | 1,024 × 576 pixels, 5 octaves, 3 channels, fixed seed sequence | Hash of a 16 × 16 grid per field |
| [VectorFlow.swf](VectorFlow.swf) | [Source](VectorFlow.as) | Move 3,072 vector sprites with sinusoidal motion at a target of 60 Hz | Final position checksum |
| [HeapArena.swf](HeapArena.swf) | [Source](HeapArena.as) | Allocate 16 × 8 MiB `ByteArray` buffers, write a word on each 4 KiB page and read it back | Sum of 32,768 reads |
| [AtlasMemory.swf](AtlasMemory.swf) | [Source](AtlasMemory.as) | Allocate 32 × 1,024 × 1,024 RGBA bitmaps, fill two regions per image and read pixels | Sum of corner and center colors |

The signatures agreed across all launches. These checks cover sampled outputs. They cannot establish pixel-perfect rendering or identical internal storage.

## Measurements

**22 December 2026** · Windows 11 build 26220 · Intel Core Ultra 7 265KF · 32 GiB RAM · [Baseline cc1c10d](https://github.com/GregVido/Flash-Studio/tree/cc1c10d)

Flash Player 32.0.0.465 ran in a hidden Electron 11.5.0 window with the Pepper plugin, direct mode and background throttling disabled. Both web exports ran in headless Microsoft Edge 160.0.4443.27. The hosts, compositors and memory allocators differ. Small differences near the 60 Hz target are within normal scheduling variation.

| Median across three launches | Flash Player | WebAssembly | JavaScript |
| --- | ---: | ---: | ---: |
| Gravity batch | 29 ms | 13 ms | 27 ms |
| Perlin field | 37 ms | 10 ms | 19 ms |
| Script cadence | 60.0 Hz | 59.4 Hz | 59.8 Hz |
| Frame interval, 95th percentile | 18 ms | 21 ms | 21 ms |
| Buffer allocation, writes and reads | 34 ms | 21 ms | 22 ms |
| Bitmap allocation, fills and reads | 67 ms | 43 ms | 44 ms |
| Buffer test, process baseline | 228.3 MiB | 318.5 MiB | 322.4 MiB |
| Buffer test, peak vs baseline | 139.4 MiB | 131.2 MiB | 128.0 MiB |
| Buffer test, held vs baseline | 139.4 MiB | 129.4 MiB | 126.3 MiB |
| Buffer test, about 1 s after clear, vs baseline | 11.1 MiB | -1.7 MiB | -5.5 MiB |
| Bitmap test, peak vs baseline | 8.1 MiB | 127.3 MiB | 130.0 MiB |

After clearing the buffers, both web exports came back close to baseline. A negative delta reflects a drop in private commit elsewhere in the process tree during the observation window. The idle footprint of Edge remains higher than the Flash Player host.

### Reading the numbers

- **Order.** Each movie runs in three rounds. The starting engine rotates each round. Each of the 45 launches gets a fresh process and profile. Loading, startup, conversion and export times are excluded.
- **Timing.** AS3 `getTimer()` measures elapsed milliseconds. OrbitMath and PerlinField discard one warm-up, then take the median of seven timed batches per launch. Each memory workload times a single allocation batch. Each published value is the median across the three launches.
- **Animation.** After 30 warm-up updates, VectorFlow records 120 consecutive `ENTER_FRAME` intervals. Rate is 120,000 divided by their sum in milliseconds. P95 is the 114th shortest interval. Scheduling and catch-up ticks can push the measured rate above 60. The test measures script events and says nothing about how many frames reached a monitor.
- **Memory.** A separate Python process samples Windows private committed bytes across the Electron or Edge process tree, excluding the test controller. It waits 15 ms between polls, plus process enumeration and scheduler delays. Shared mappings, GPU memory and brief peaks between polls can escape this counter.
- **Windows of observation.** Each run subtracts its own median over the 400 ms before allocation. Peak is the maximum sample from start to release. Held is the median from 300 ms after allocation until 50 ms before release. At one second the SWF calls `clear()` or `dispose()` on every object and drops references. The after sample is the median from 850 ms after release to 30 ms before completion at roughly 1,250 ms.
- **Interpretation.** Collection is never forced. Allocators may keep space for reuse. An elevated private commit after one second cannot by itself demonstrate a leak. For the bitmap workload, Flash Player's measured private increase was much smaller than the 128 MiB of logical pixels. The raw report includes these samples, but private commit alone cannot reveal where those pixels were stored. The memory charts therefore compare the page-touched `ByteArray` workload.

## Reproduce

The checked-in SWFs are enough to run the suite. On Windows, use a Release build of FlashTool, Python 3.11+ with `psutil`, Node.js with `playwright-core` resolvable from this directory, Microsoft Edge and a local, compatible Electron host and Flash PPAPI plugin. The legacy player is external to this repository. Use an isolated environment with trusted SWFs. The launcher binds to loopback only.

From the repository root in PowerShell, set `BENCH_ELECTRON` and `BENCH_PPAPI` to the absolute paths of the host executable and plugin. Choose a new output directory for each run. Each export records the input SWF hash. The collector refuses to measure stale exports.

To check the published dataset and both translations without launching a player, run `python -m unittest discover -s benchmarks/performance`. To collect new data, use the commands below.

```powershell
$trial = "artifacts/performance/run01"
python benchmarks/performance/build.py --out $trial
python benchmarks/performance/measure.py --electron $env:BENCH_ELECTRON --plugin $env:BENCH_PPAPI --exports $trial --rounds 3 --output "$trial/samples.json"
python benchmarks/performance/publish.py --input "$trial/samples.json" --out "$trial/report"
```

Add `--compile` to the first command to rebuild the SWFs from AS3 with Java, `asc.jar` and `playerglobal.swc`. Use `--tools` and `--cli` to override the build paths. A fresh export is required after changing a SWF. For a quick diagnostic, `measure.py --movies HeapArena --rounds 1` restricts the run when added to the same host and export arguments.

The [collector](measure.py) saves each completed launch. The [publisher](publish.py) checks the SWF digests, host consistency, round completeness, timing counts and matching workload signatures before writing the SVGs and the summary under `docs/`. Use `--baseline path/to/previous.json` with a custom input to compare matching campaigns. To regenerate all four charts from [before.json](before.json), [results.json](results.json) and [reflection.json](reflection.json), run `python benchmarks/performance/publish.py` with no arguments. This last step works without Windows or Flash Player.

### Reproduce the comparisons

Export the [Lab SWF](../avm2/FlashStudio-Lab.swf) with each build and backend. Run the SDK inventory in the baseline Lab and save its catalogue JSON. Pass the four project directories to the harness in the order shown. Use matching before and after directories for the Perlin check. For screenshots, put each exported example in `<version>/<js-or-wasm>/<name>/<name>.html` and supply the movie names without extensions. The test records attempted navigations and blocks outbound requests.

```powershell
node benchmarks/performance/inspect.cjs flash-studio-catalogue-avm2.json timings.json before/js/Lab before/wasm/Lab after/js/Lab after/wasm/Lab
node tests/compare-perlin.mjs before/wasm/PerlinField after/wasm/PerlinField
node tests/compare-web-exports.cjs before after artifacts/frames OrbitHop Prism MenuActions Studio-Robot
```
