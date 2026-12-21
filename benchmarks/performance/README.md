# Flash Player, WebAssembly and JavaScript performance

[Interactive charts](https://flash-studio.gregvido.com/?lang=en#performance) · [45 measured sessions](results.json) · [Per-launch values](../../docs/performance.json) · [AVM2 compatibility](../avm2/README.md)

![Five SWFs in three runtimes. The WebAssembly export leads the gravity and Perlin workloads. All three are near 60 script frames per second.](../../docs/media/performance-en.svg)

## What changed between the two exports?

Compared with the [previous run](https://github.com/GregVido/Flash-Studio/blob/1faa5b2/docs/performance.json) on the same five SWFs, WebAssembly cut the gravity batch from **297 ms to 14 ms** and the Perlin field from **70 ms to 12 ms**. Flash Player took **30 ms** and **36 ms** in this run.

- The compiler batches pure numeric loops in WASM. It keeps the original timeout checks and falls back to JavaScript for dynamic values or unsafe conversions.
- The Perlin kernel reuses lattice gradients across spans of pixels and evaluates two samples at a time with double-precision SIMD.
- Both browser exports drop large private byte buffers on clear and read bitmap tiles on demand. The bitmap test's median peak above baseline fell from about 259 MiB to 129.5 MiB in WASM and 129.3 MiB in JavaScript.

These are end-to-end results for Flash Studio's two export modes. The WebAssembly export still uses the shared browser runtime and JavaScript for parts of the program. These results include dispatch and browser API costs. They cannot predict which export will win for a particular game.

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

**21 December 2026** · Windows 11 build 26220 · Intel Core Ultra 7 265KF · 32 GiB RAM · [Flash Studio d83c551](https://github.com/GregVido/Flash-Studio/tree/d83c551)

Flash Player 32.0.0.465 ran in a hidden Electron 11.5.0 window with the Pepper plugin, direct mode and background throttling disabled. Both web exports ran in headless Microsoft Edge 160.0.4443.27. The hosts, compositors and memory allocators differ. Small differences near the 60 Hz target are within normal scheduling variation.

| Median across three launches | Flash Player | WebAssembly | JavaScript |
| --- | ---: | ---: | ---: |
| Gravity batch | 30 ms | 14 ms | 183 ms |
| Perlin field | 36 ms | 12 ms | 91 ms |
| Script cadence | 60.0 Hz | 59.9 Hz | 60.0 Hz |
| Frame interval, 95th percentile | 18 ms | 23 ms | 21 ms |
| Buffer allocation, writes and reads | 36 ms | 23 ms | 23 ms |
| Bitmap allocation, fills and reads | 69 ms | 44 ms | 46 ms |
| Buffer test, process baseline | 226.9 MiB | 322.1 MiB | 318.9 MiB |
| Buffer test, peak vs baseline | 133.0 MiB | 131.9 MiB | 131.5 MiB |
| Buffer test, held vs baseline | 133.0 MiB | 129.9 MiB | 129.6 MiB |
| Buffer test, about 1 s after clear, vs baseline | 4.6 MiB | -2.0 MiB | -2.8 MiB |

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

The [collector](measure.py) saves each completed launch. The [publisher](publish.py) checks the SWF digests, host consistency, round completeness, timing counts and matching workload signatures before writing both SVGs and the website dataset. To regenerate the committed figures from [results.json](results.json), run `python benchmarks/performance/publish.py` with no arguments. This last step works without Windows or Flash Player.
