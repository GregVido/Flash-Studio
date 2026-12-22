# From AS3 to a playable browser demo

[Orbit Hop](https://flash-studio.gregvido.com/?demo=OrbitHop&lang=en) runs its platform physics, level progression and input handling inside the movie. [Prism](https://flash-studio.gregvido.com/?demo=Prism&lang=en) draws a changing polar curve with the Flash drawing API. Both have a 960 × 540 stage at 60 fps.

Hold **Space** to slow your descent in Orbit Hop. Moving platforms carry the robot, and its landing compresses according to the impact speed. Try collecting a crystal or passing through the portal to hear the sound cues. In Prism, click to change palettes and play a chord. Press **M** to toggle sound in either movie.

The build script synthesizes the cues as mono PCM at 44.1 kHz and links them to ActionScript `Sound` classes in the SWF. Flash Studio exports them as WAV files. Keep the generated assets alongside the WebAssembly module.

## Export the included SWFs

In Flash Studio, open a movie, choose **Export → HTML5 → WebAssembly** and select a destination folder. You can also use FlashTool from the repository root with a fresh destination for each movie.

```powershell
$tool = ".\artifacts\bin\x64\Release\FlashTool\FlashTool.exe"
& $tool --owner export-html5 examples/web/OrbitHop.swf artifacts/OrbitHop-web --wasm
& $tool --owner export-html5 examples/web/Prism.swf artifacts/Prism-web --wasm
Set-Location artifacts/OrbitHop-web
py -3 serve.py
```

Open the local address printed by the server and choose `OrbitHop.html`. Use `?lang=fr` to play in French. To run Prism, stop the server and start it from the Prism export directory.

## Test an ActionScript context menu

Open [MenuActions.swf](MenuActions.swf) and right-click the green card. **Increment** changes a text field and the next menu caption. The parent owns the menu, while the painted child receives the mouse event. The red card cancels the menu. Right-click the background for quality and zoom controls. All custom commands live in [MenuActions.as](MenuActions.as).

The [browser test](../../tests/web-menu.cjs) uses Edge and Node with `playwright-core` installed. It exercises mouse and keyboard selection, event targets, cancellation, hidden and disabled items, submenu placement and zoom in both exports.

```powershell
& $tool --owner export-html5 examples/web/MenuActions.swf artifacts/menu-js --js
& $tool --owner export-html5 examples/web/MenuActions.swf artifacts/menu-wasm --wasm
node tests/web-menu.cjs artifacts/menu-js artifacts/menu-wasm
```

## Rebuild the movies

The included SWFs are ready to open. To change the examples, edit their AS3 files and run the following command after installing Java and [the AS3 tools](../../scripts/install-as3-tools.ps1).

```powershell
py -3 examples/web/build.py
```

Use `--tools PATH` if `asc.jar` and `playerglobal.swc` are outside the x64 Release tools folder. Use `--out PATH` for a separate output directory. The web gallery supplies optional touch buttons that send the same keyboard events as desktop play.
