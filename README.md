<h1 align="center">
  <img src="docs/media/studio-robot.gif" width="100%" alt="Flash Studio for Windows 11. The studio robot waves inside its transform handles.">
</h1>

<p align="center"><strong>Create, inspect and edit SWF movies on Windows. Bring them to the web with JavaScript or WebAssembly.</strong></p>
<p align="center">
  <a href="https://github.com/GregVido/Flash-Studio/releases/latest"><strong>↓ Download for Windows</strong></a>　·
  <a href="README.fr.md">Français</a>　·
  <a href="https://flash-studio.gregvido.com/#demos">Live demos</a>　·
  <a href="#lab">AVM2 Lab</a>　·
  <a href="#build">Build &amp; CLI</a>
</p>

---

<p align="center"><a href="#scripts">01　Scripts</a>　　 <a href="#editing">02　Editing</a>　　 <a href="#export">03　HTML5 export</a></p>

<a id="scripts"></a>

## 01　From SWF to source

Open [FlashStudio-Lab.swf](benchmarks/avm2/FlashStudio-Lab.swf) and select **Scripts → studio.lab → Lab**. Inside `animateRobot`, follow the sine wave that makes the robot float. Switch to **Instructions** to find the corresponding `callproperty`.

[![Flash Studio switches from animateRobot in ActionScript to the callproperty instruction for Math.sin.](docs/media/studio-code-loop.gif)](docs/media/studio-scripts.jpg)

**In the editor**　[ActionScript](docs/media/studio-scripts.jpg)　·　[P-code](docs/media/studio-pcode.jpg)　·　[Original robot code](benchmarks/avm2/Mascot.as)

<a id="editing"></a>

## 02　Frame by frame

Open [Studio-Robot.swf](benchmarks/avm2/Studio-Robot.swf) and scrub through the 60 frames of `docs.StudioRobot`. Select an eye, open **Shape #44** and drag a Bézier handle. Both eyes use the same shape, so one edit changes both.

[![A playhead follows the robot’s movement. The shape editor opens the left eye and a Bézier handle changes its outline.](docs/media/studio-edit-loop.gif)](docs/media/studio-timeline.jpg)

**In the editor**　[MovieClip](docs/media/studio-sprite.jpg)　·　[Timeline](docs/media/studio-timeline.jpg)　·　[Shape](docs/media/studio-shape.jpg)

<a id="export"></a>

## 03　Ready for the web

Return to the Lab SWF. Choose **Export → HTML5 → WebAssembly**. Pick a destination such as `Web` and confirm with **Select folder**. Run `py -3 serve.py` from the generated `FlashStudio-Lab-html5-wasm` directory and follow the local link.

[![WebAssembly export, selection of the Web folder, build progress and the running Lab.](docs/media/studio-html5-loop.gif)](docs/media/studio-backend.jpg)

**Try it**　[Export dialog](docs/media/studio-backend.jpg)　·　[Web result](docs/media/avm2-lab.jpg)　·　[Run the benchmark](benchmarks/avm2/README.md)

Choose **JavaScript** for a JS export. For a folder, filter and select the movies to keep their relative paths. All three GIFs are recordings of Flash Studio on Windows. The links below each demo open full-size captures.

<details>
<summary><strong>Resources, output formats and shortcuts</strong></summary>

| Workflow | Tools |
| --- | --- |
| Inspect resources | [Glyph grid](docs/media/font-preview.jpg), [binary hex and text](docs/media/binary-preview.jpg), image and audio previews, symbol links |
| Create and edit | SWF stage and FPS, shapes, resource replacement, timelines and linked scripts |
| Extract assets | SVG, PNG, GIF, APNG, animated SVG, raw tags and project export |
| Find and navigate | `Ctrl+O` open, `Ctrl+Shift+O` open a folder, `Ctrl+Shift+F` search a SWF, `F1` all shortcuts |

Set language and theme in **Settings**. For connected HTML5 projects, keep `flashstudio-network.json` in the source folder. The export’s readme and `export-html5.log` describe setup and porting notes.

</details>

## Play the WebAssembly exports

| [Play Orbit Hop](https://flash-studio.gregvido.com/?demo=OrbitHop&lang=en) | [Explore Prism](https://flash-studio.gregvido.com/?demo=Prism&lang=en) |
| --- | --- |
| [![The robot and three crystals above floating platforms.](docs/media/OrbitHop-en.png)](https://flash-studio.gregvido.com/?demo=OrbitHop&lang=en) | [![Prism’s glowing curves against a midnight blue background.](docs/media/Prism.png)](https://flash-studio.gregvido.com/?demo=Prism&lang=en) |
| Collect nine crystals across three levels. Hold **Space** to glide, use **← →** to move and **R** to restart. Each crystal plays a chime. | Move the pointer to shape the curves. Click or tap the stage to change the palette and play a chord. |
| [SWF](examples/web/OrbitHop.swf) · [ActionScript](examples/web/OrbitHop.as) | [SWF](examples/web/Prism.swf) · [ActionScript](examples/web/Prism.as) |

In either demo, press **M** or use the sound button to mute and unmute effects.

Both demos start as ActionScript 3 movies. [Reproduce the conversion with FlashTool](examples/web/README.md).

<a id="lab"></a>

## AVM2 Lab

The **JavaScript and WebAssembly** exports each pass **278 of 278 scenarios**. Flash Player passes 274. Four depend on the test environment.

**Video & streaming** now reports **1,392 of 1,407** SDK entries on the web. All 1,389 members reported by Flash Player are present. A [separate SDK test](benchmarks/avm2/verify_runtime_sdk.py) runs the remaining 15 interface initializers in both exports.

[![AVM2 coverage chart comparing WebAssembly, JavaScript and Flash Player. It shows SDK member availability, functional test results and verified opcodes.](docs/media/avm2-coverage-en.svg)](docs/avm2-snapshot.json)

[![AVM2 metadata discrepancies and unavailable members by API family.](docs/media/avm2-roadmap-en.svg)](docs/avm2-snapshot.json)

<details>
<summary><strong>Read the measurements and browser limits</strong></summary>

- **Catalog.** Both exports report 4,795 of 4,827 SDK members through `describeType`. The SDK test directly executes the 30 interface initializers and two shared library methods outside this count. [Full snapshot](docs/avm2-snapshot.json).
- **Behavior.** The [benchmark](benchmarks/avm2/README.md) checks PCM extraction, video placement, track metadata and player state. The catalog measures visibility. Each scenario exercises a specific behavior.
- **Playback.** Browser support determines which codecs and HLS streams play. Camera and microphone access require permission. Protected media requires a host with a compatible license provider.
- **Bytecode.** Behavioral tests target all 146 instructions emitted by the Lab. The 192 format checks cover 177 byte-exact round trips and 15 expected rejections.
- **Networking.** Web peers share an origin. External RTMFP and IP multicast require a bridge. TLS trust, installation and updates stay under browser or host control.

</details>

<a id="build"></a>

## Get Flash Studio

Choose **x64** for Intel and AMD PCs or **ARM64** for Windows on Arm. Get the installer from [GitHub Releases](https://github.com/GregVido/Flash-Studio/releases/latest) or extract the portable ZIP and run `FlashStudio/FlashStudio.exe`. The editors use the Edge WebView2 Runtime.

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

A push to `main` publishes a release when the last commit includes `🚀`. Set the subject to `🚀 Release Flash Studio X.Y.Z` with the desired version numbers, or let the workflow increment the patch version. AS3 source compilation requires Java and the configured compiler tools.

[Build Windows workflow](.github/workflows/build-windows.yml) · [AS3 tools setup](scripts/install-as3-tools.ps1) · [Third-party notices](third_party/README.md)

</details>
