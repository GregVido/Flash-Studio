<p align="center">
  <img src="src/FlashStudio/Assets/FlashStudio.png" width="112" alt="Flash Studio logo">
</p>

<h1 align="center">Flash Studio</h1>

<p align="center"><strong>Inspect, edit and convert SWF projects on Windows.</strong></p>

<p align="center">
  <a href="README.fr.md">Lire en français</a> ·
  <a href="#get-started">Get started</a> ·
  <a href="#actionscript-and-p-code">ActionScript</a> ·
  <a href="#resources-and-animation">Resources</a> ·
  <a href="#convert-to-html5">HTML5</a>
</p>

Flash Studio puts the code, graphics, audio and timeline of a SWF in one WinUI 3 workspace. Open a single movie to inspect a tag, or open a directory to follow references through a project. Save edits back to SWF, extract its contents for reuse, or convert supported parts into a browser project.

![Flash Studio’s WinUI 3 workspace with the Orbit Lab sprite and its frame controls](docs/media/workspace.jpg)

*Orbit Lab is a synthetic SWF created for the demonstrations on this page.*

## Get started

1. Download the `FlashStudio-Windows-x64` artifact from a successful **Build Windows** run on GitHub Actions, or [build the solution locally](#build-on-windows).
2. Extract the archive and run `FlashStudio.exe` from the `FlashStudio` folder. Keep the files beside the executable. The code and shape editors use the Microsoft Edge WebView2 Runtime.
3. Press **Ctrl+O** to open a SWF, or **Ctrl+Shift+O** to index a folder. Use **Resources** for previews, **Scripts** for code and **Tags** for the SWF structure.

Flash Studio opens uncompressed SWFs (FWS), zlib-compressed SWFs (CWS) and LZMA-compressed SWFs (ZWS).

| I want to… | Start here |
| --- | --- |
| Find where a class, message or constant is used | [Workspace and search](#workspace-and-search) |
| Read or change an ActionScript method | [ActionScript and P-code](#actionscript-and-p-code) |
| Preview glyphs, inspect bytes or retouch a vector | [Resources and animation](#resources-and-animation) |
| Extract files, render a frame or export a sprite | [Export formats](#export-formats) |
| Open a movie or a folder of SWFs in a browser | [Convert to HTML5](#convert-to-html5) |
| Script repeatable operations | [Command line](#command-line) |

## Workspace and search

- **Work with several movies.** The title bar holds the open SWF tabs. The **File** menu lists recent files, and the app restores the tabs left open at the end of the previous session.
- **Open an entire directory.** The workspace indexes subfolders and displays relative paths. In decompiled code, **Ctrl+click** a quoted SWF path to open the matching local file in a new tab.
- **Search the active SWF.** **Ctrl+Shift+F** searches ActionScript, instructions, text, ABC constants and tag names. Select a scope, enable case matching or a regular expression, then open a result to jump to its location.
- **Inspect the file structure.** The **Tags** view filters by category or name. Select a tag to inspect its type, offset, size and decoded details, then switch to **Hex** or export the raw payload when you need the exact bytes.
- **Keep changes in a draft.** Edits to scripts and resources mark the SWF tab with an asterisk. **Save** updates the current file and **Save as** writes to a different path. Closing a modified tab or quitting prompts you to decide what to save.

## ActionScript and P-code

![Selecting the steer method in Orbit Lab, opening its AVM2 instructions and completing an opcode in the P-code editor](docs/media/code-workflow.gif)

### Read and navigate

The **Scripts** tree groups classes by nested ActionScript package. Open classes in their own tabs and pin the ones you return to. The editor highlights syntax and types. **Ctrl+click** a resolved type to navigate to its class. Click inside a method or select it in **Members** to focus that method before opening **Instructions**.

| View | Use it to |
| --- | --- |
| **ActionScript** | Read reconstructed AVM1/AVM2 code, class members and initializers. |
| **Instructions** | Inspect bytecode and branch targets. In an AVM2 method, edit P-code directly in the syntax-highlighted editor. |
| **Hex** | Inspect the selected tag’s original bytes. |
| **Modify ABC** | Edit a string constant, replace an ABC block, clean up a method or deobfuscate the SWF. |

### Edit and recompile AS3

1. Choose **Edit code** on an existing class, or **New class** in **Scripts** and enter a qualified name such as `orbit.tools.Compass`.
2. Edit in place. **Ctrl+Space** suggests local names, SWF classes and Flash API types. Choosing a class can also insert its import.
3. Select **Apply** or press **Ctrl+S** in the editor. The compiler reports errors in the draft. After a successful compile, save the modified SWF.

AS3 source editing targets ABC 46.16 and detects the [compiler tools](#enable-actionscript-compilation) when you first compile. For a method that cannot be reconstructed as source, use **Instructions** to inspect the available bytecode.

Open a public class and choose **Link a resource…** to associate it with a symbol in the same SWF. In the library, **AS3 linkage…** also lets you choose a compatible class, create a class linked to the resource, or remove the current linkage.

### Make obfuscated code easier to read

Flash Studio can propose deobfuscation when it recognizes obfuscation at open time. Run it on a class or ABC block from the script toolbar, or choose **Modify ABC → Deobfuscate SWF…** for the whole movie. The optional simplification step can shorten obfuscated names and replace calls to recognized string decoders with literals. Flash Studio evaluates supported calculations offline.

## Resources and animation

![Selecting the probe shell, changing its solid fill to a linear gradient and showing the curve nodes](docs/media/shape-workflow.gif)

### Edit a vector shape

1. In **Resources → Shapes**, select a DefineShape resource and choose **Edit shape**.
2. Move or resize elements, adjust vertices and curve handles, and change solid fills or gradients. Draw rectangles, ellipses, lines and polygons.
3. Choose **Apply to SWF** to update the resource, then save the document.

### Inspect and replace other resources

| Resource | What you can do |
| --- | --- |
| **Images** | Zoom into bitmap previews and replace the image with a compatible file. |
| **Text** | Edit text fields and supported single-style static text with embedded glyphs. |
| **Fonts** | Browse embedded glyph outlines, filter by character or code point, and inspect font metadata. |
| **Audio** | Listen to individual sounds and replace supported sound tags. |
| **Binary data** | Read hexadecimal and text side by side, jump to an offset, inspect recognized embedded SWFs and replace the payload. |
| **Frames and sprites** | Review the scene, play or pause a sprite and scrub its timeline at the SWF’s frame rate. |

<details>
<summary><strong>See the font and binary inspectors</strong></summary>

![The Astra Grid glyph grid and its metrics in the light theme](docs/media/font-preview.jpg)

![The Orbit Lab configuration payload displayed as hexadecimal and ASCII](docs/media/binary-preview.jpg)

</details>

### Play and export a sprite

![The Orbit Lab sprite in motion inside the timeline player](docs/media/sprite-preview.gif)

The player shows the current frame and lets you step through frames or loop the sprite. The same sprite can be exported as a standalone animation.

<details>
<summary><strong>See the exported GIF</strong></summary>

![The Orbit Lab probe moving in a GIF exported by Flash Studio](docs/media/sprite-export.gif)

*This GIF is a direct export of Orbit Lab’s 48-frame sprite at 24 FPS.*

</details>

## Export formats

| Goal | Output |
| --- | --- |
| Keep a vector shape or frame | **SVG** |
| Render a visual for another tool | **PNG, BMP, JPEG or TIFF** |
| Keep sprite motion | **GIF, APNG or animated SVG** |
| Work with many visuals at once | **Export visuals in batch** |
| Inspect or migrate the project | **Export project** with extracted ActionScript, P-code, raw tags and media |
| Preserve one resource or examine its encoding | **Selected resource** or **Raw tag data** |
| Analyse one method | **ActionScript**, **disassembly**, **P-code** or a **Graphviz DOT** control-flow graph |
| Preserve or rebuild the SWF structure | **XML** round-trip, compressed or uncompressed SWF through FlashTool |

When exporting a raster visual or a sprite animation, set its scale in the export dialog. **400%** gives four times the width and height.

## Convert to HTML5

Flash Studio converts supported Flash timelines, assets and ActionScript into JavaScript, SVG and browser resources. The exported page shows the stage at the original aspect ratio against a white background.

| Single SWF | Whole folder |
| --- | --- |
| Choose **Export → Export as HTML5…** in the active document. References to linked SWFs that can be resolved in the workspace are converted too. | Choose **Export folder as HTML5…** in the workspace. Select the SWFs to include. **Select all** and **Deselect all** apply to the search results while a filter is active. |

Use **HTML5 runtime** to select JavaScript or WebAssembly for either export. With WebAssembly, each movie has its own module next to its page, such as `chat/app.wasm` and `data/external.wasm`. The module contains the scene, compressed scripts, and eligible numeric methods compiled to Wasm. The shared runtime uses JavaScript for dynamic scripts and browser APIs. Bitmap filters use a shared Wasm module. Serve `.wasm` files as `application/wasm`.

![Filtering data.old in the folder export dialog, deselecting its match and keeping the other three SWFs selected](docs/media/html5-workflow.gif)

*In this example, filtering by `data.old/` lets you exclude an archive folder while preserving the other selections.*

Every converted SWF gets an HTML page at its original relative path. The runtime and assets are grouped under `__flashstudio/`.

```text
Source                            HTML5 export
chat/main.swf          ->         chat/main.html
data/external.swf      ->         data/external.html
data/skin/7/skin.swf   ->         data/skin/7/skin.html
```

Run the local server from the exported folder and open the page listed in `LISEZ-MOI.txt`. The guide follows the app’s language.

```powershell
py -3 serve.py
```

<details>
<summary><strong>Linked movies, backend services and conversion coverage</strong></summary>

- The shared runtime resolves references to converted SWFs and loads their content into the display list. Publish at the site root when the original project uses absolute paths.
- The AS3 converter handles supported classes, inheritance, `super` calls, private members and class initializers. Browser adapters cover supported timeline operations, events, timers, vector drawing, `htmlText`, audio and selected Flash networking APIs.
- Connected projects still need their backend. To keep public settings across exports, put `flashstudio-network.json` in the source root. The exporter copies it to `__flashstudio/network.json`. Configure HTTP routes under `http`, WebSocket routes under `sockets`, and the local HTTP backend port under `backendPort`. For a raw TCP service, use a route such as `/__flashstudio_socket/game` with `tcp.game.host` and `tcp.game.port`. The bridge listens on loopback.
- If game logic reads the original SWF bytes, `serve.py` can retrieve the public originals from the configured backend in memory. Keep custom movie routes across exports in `flashstudio-movie-routes.json` at the project root. Each key is the path of the referring SWF and its value maps the requested SWF path to the converted variant.
- Conversion coverage depends on the movie. Check `LISEZ-MOI.txt` and the browser console for methods, effects or services that require manual porting.
- Exports with failures, warnings or porting notes include `export-html5.log`. It identifies the source, the failed step and the diagnostic. If the output folder is unavailable, Flash Studio reports the temporary log path.
- The exporter can recover complete frames from a CWS whose stream can be decoded despite a checksum or length error. The log records how much was recovered. Network settings are written during output setup, even when every movie fails to convert.

</details>

## Appearance and shortcuts

Open **Settings** to switch between light and dark themes. Choose **English** or **Français** and restart Flash Studio to apply the language, or pass `--language en` or `--language fr` for one launch.

| Shortcut | Action |
| --- | --- |
| `Ctrl+O` / `Ctrl+Shift+O` | Open a SWF / open a folder |
| `Ctrl+Shift+E` | Show or hide the workspace |
| `Ctrl+Tab` / `Ctrl+Shift+Tab` | Switch SWF tabs |
| `Ctrl+1` / `Ctrl+2` / `Ctrl+3` | Resources / Scripts / Tags |
| `Ctrl+F` / `Ctrl+Shift+F` | Search the active view / search the SWF |
| `Ctrl+S` / `Ctrl+Shift+S` | Save / Save as |
| `Ctrl+W` | Close the active SWF tab |
| `F1` | About and full shortcut list |

## Build on Windows

Use Visual Studio 2022 17.14 or Visual Studio 2026 with **Desktop development with C++** and Windows SDK 10.0.26100. The solution is `FlashStudio.slnx`. It contains **FlashCore** (the C++20 SWF engine), **FlashStudio** (the WinUI 3 interface) and **FlashTool** (the CLI). The solution defines x64 and ARM64 platforms.

From a Visual Studio Developer PowerShell, build and launch Release x64.

```powershell
msbuild FlashStudio.slnx -restore -m -p:Configuration=Release -p:Platform=x64
$app = ".\artifacts\bin\x64\Release\FlashStudio"
& "$app\FlashStudio.exe"
```

Include `[build]` in the last commit message you push to run **Build Windows** on GitHub Actions. The build uploads both executables and their output files as `FlashStudio-Windows-x64`. [Workflow](.github/workflows/build-windows.yml)

### Enable ActionScript compilation

Install Java. On the first AS3 compilation, Flash Studio uses the tools in `tools/as3/` beside the executable or downloads the missing files to `%LOCALAPPDATA%/Flash Studio/tools/as3/`. It verifies the SHA-256 hashes of downloaded files. Later compilations can run offline.

To prepare a portable install, run the setup script from the repository.

```powershell
.\scripts\install-as3-tools.ps1 -ApplicationDirectory $app
```

[Setup script](scripts/install-as3-tools.ps1)

## Command line

```powershell
$flash = ".\artifacts\bin\x64\Release\FlashTool\FlashTool.exe"
$asc = "$app\tools\as3\asc.jar"
& $flash info movie.swf
& $flash search movie.swf 'getServer\w+' --source --regex
& $flash abc-audit movie.swf 8
& $flash abc-graph movie.swf 8 12
& $flash class-new movie.swf orbit.tools.Compass Compass.as movie-with-compass.swf $asc
& $flash class-edit movie.swf 8 orbit.flight.FlightComputer FlightComputer.as edited.swf $asc
& $flash sprite-animation movie.swf 127 sprite.gif 4
& $flash export-project movie.swf extracted
& $flash export-html5 movie.swf html5-project
& $flash export-html5-workspace site site-html5
& $flash export-html5 movie.swf html5-project-wasm --wasm
& $flash export-html5-workspace site site-html5-wasm --wasm
```

Tag indices start at zero. Sprite scales are multipliers in the CLI. `4` corresponds to **400%**. Single-movie HTML5 export can return code `3` when it writes the project with porting notes. See `FlashTool --help` for the full command list, including XML import/export, class creation, resource replacement and ABC edits.

<details>
<summary><strong>Run the checks</strong></summary>

```powershell
python tests\smoke.py $flash --fixtures artifacts\smoke
python tests\smoke.py $flash --asc "$app\tools\as3" --fixtures artifacts\smoke-as3
node tests\editor-completion.mjs
node tests\shape-geometry.mjs
```

The checks exercise FWS, CWS and ZWS parsing, malformed inputs, AS3 recompilation, resource formats and HTML5 export. The editor checks cover code completion, navigation and shape geometry.

</details>

[Bundled dependencies](third_party/README.md) · [CodeMirror notices](src/FlashStudio/Editor/vendor/NOTICE.txt)
