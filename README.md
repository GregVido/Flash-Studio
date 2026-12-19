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

![Flash Studio’s HTML5 export menu and WebAssembly selector, followed by the AVM2 Lab running in the browser.](docs/media/studio-html5-loop.gif)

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

[![AVM2 coverage chart comparing WebAssembly, JavaScript and Flash Player. It shows SDK member availability, functional test results and verified opcodes.](docs/media/avm2-coverage-en.svg)](docs/avm2-snapshot.json)

[![AVM2 metadata discrepancies and unavailable members by API family.](docs/media/avm2-roadmap-en.svg)](docs/avm2-snapshot.json)

JavaScript and WebAssembly report **3,953 of 4,827** SDK members through `describeType`. Both expose every member that Flash Player reports in **Network & system** (547/549 on the web) and **Data & runtime services** (739/744). The [SDK test](benchmarks/avm2/verify_runtime_sdk.py) runs five interface initializers and two shared library methods separately.

The charts measure API visibility. [Network tests](benchmarks/avm2/README.md) cover AMF messages, peer replication and a real worker round trip. Browser peers share an origin. External RTMFP and IP multicast require a bridge. TLS trust, installation and updates remain under browser or host control.

**265/265 scenarios passed** in each web export. Flash Player passed 261 with four contextual skips. Tests target **all 146 opcodes** emitted by the SWF. The separate **192/192 bytecode format checks** cover 177 byte-exact round trips and 15 expected rejections of internal or undocumented entries.

[Open the benchmark SWF](benchmarks/avm2/FlashStudio-Lab.swf) · [Run the lab](benchmarks/avm2/README.md) · [Dashboard capture](docs/media/avm2-lab.jpg) · [Measurement data](docs/avm2-snapshot.json)

## Get Flash Studio

Download the **x64** or **ARM64** archive from [GitHub Releases](https://github.com/GregVido/Flash-Studio/releases/latest). Extract it and run `FlashStudio.exe` with its neighboring files. The editors use the Edge WebView2 Runtime.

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

Put `🚀` in the last commit message before pushing to build both Windows packages and publish a GitHub release. AS3 source compilation uses Java and the configured compiler tools.

[Build Windows workflow](.github/workflows/build-windows.yml) · [AS3 tools setup](scripts/install-as3-tools.ps1) · [Third-party notices](third_party/README.md)

</details>
