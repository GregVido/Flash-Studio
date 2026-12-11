<h1 align="center">
  <img src="docs/media/studio-robot.gif" width="100%" alt="Flash Studio. The benchmark robot waves next to the logo and the SWF, ActionScript, P-code and HTML5 workflow.">
</h1>

<p align="center"><strong>Inspect, edit and convert SWF projects in a native Windows workspace.</strong></p>

<p align="center">
  <a href="README.fr.md">Français</a> ·
  <a href="#get-flash-studio">Get Flash Studio</a> ·
  <a href="#animate-the-robot">Timeline</a> ·
  <a href="#read-its-code">ActionScript</a> ·
  <a href="#avm2-lab">AVM2 Lab</a>
</p>

## Animate the robot

![Current WinUI 3 interface. Open the robot sprite, select an eye on the timeline, then inspect its Bézier nodes in the shape editor.](docs/media/studio-edit-loop.gif)

**Library → Sprite → Edit timeline.** Scrub frames, name and move instances, or edit the shapes linked to each frame.

[Sprite player](docs/media/studio-sprite.jpg) · [Timeline editor](docs/media/studio-timeline.jpg) · [Shape editor](docs/media/studio-shape.jpg)

## Read its code

![The same animateRobot method in the ActionScript and P-code views of Flash Studio.](docs/media/studio-code-loop.gif)

**Scripts → ActionScript → Instructions.** Navigate AVM1 and AVM2, edit AS3 or P-code in place, use completion and link classes to resources.

[ActionScript capture](docs/media/studio-scripts.jpg) · [P-code capture](docs/media/studio-pcode.jpg) · [Robot source](benchmarks/avm2/Mascot.as)

## Bring it to the browser

![Flash Studio’s HTML5 export menu and WebAssembly selector, followed by the AVM2 Lab running in the browser with 93 passing scenarios.](docs/media/studio-html5-loop.gif)

**Export → HTML5 → JavaScript or WebAssembly.** Convert one SWF or a folder and keep the original relative paths. Run `py -3 serve.py` from the export directory.

<details>
<summary><strong>Resources, output formats and shortcuts</strong></summary>

| Workflow | Tools |
| --- | --- |
| Inspect resources | Glyph grid, binary hex and text, image and audio previews, symbol links |
| Create and edit | SWF stage and FPS, shapes, resource replacement, timelines and linked scripts |
| Extract assets | SVG, PNG, GIF, APNG, animated SVG, raw tags and project export |
| Find and navigate | `Ctrl+O` open, `Ctrl+Shift+O` open a folder, `Ctrl+Shift+F` search a SWF, `F1` all shortcuts |

Set language and theme in **Settings**. For connected HTML5 projects, keep `flashstudio-network.json` in the source folder. The export’s readme and `export-html5.log` describe setup and porting notes.

</details>

## AVM2 Lab

[![AVM2 coverage chart. The Web runtime reports 2,576 members, with 442 discrepancies and 1,809 unavailable. Flash Player reports 4,523 members. The Web exports pass all 93 scenarios and verify 63 opcodes.](docs/media/avm2-coverage-en.svg)](docs/avm2-snapshot.json)

[![Remaining AVM2 work by family. Video and streaming account for 1,014 entries, display and text for 785, networking and integration for 208, runtime and data for 134, and GPU and filters for 110.](docs/media/avm2-roadmap-en.svg)](docs/avm2-snapshot.json)

The bars use the **4,827-member** SDK catalogue and `describeType` metadata. The 93 scenarios test runtime behavior separately. Flash Player passed 92, with Stage3D skipped because its GPU context was unavailable in the test environment.

[Open the benchmark SWF](benchmarks/avm2/FlashStudio-Lab.swf) · [Run the lab](benchmarks/avm2/README.md) · [Dashboard capture](docs/media/avm2-lab.jpg) · [Measurement data](docs/avm2-snapshot.json)

## Get Flash Studio

Download **FlashStudio-Windows-x64** from a successful GitHub Actions build. Extract it and run `FlashStudio.exe` with its neighboring files. The editors use the Edge WebView2 Runtime.

<details>
<summary><strong>Build on Windows and use the CLI</strong></summary>

Use Visual Studio with **Desktop development with C++** and Windows SDK 10.0.26100. Run this from a Developer PowerShell.

```powershell
msbuild FlashStudio.slnx -restore -m -p:Configuration=Release -p:Platform=x64
.\artifacts\bin\x64\Release\FlashStudio\FlashStudio.exe
$flash = ".\artifacts\bin\x64\Release\FlashTool\FlashTool.exe"
& $flash info movie.swf
& $flash export-html5 movie.swf site --wasm
& $flash --help
```

Include `[build]` in the last pushed commit message to trigger the workflow. AS3 source compilation uses Java and the configured compiler tools.

[Build Windows workflow](.github/workflows/build-windows.yml) · [AS3 tools setup](scripts/install-as3-tools.ps1) · [Third-party notices](third_party/README.md)

</details>
