<h1 align="center">
  <img src="docs/media/nova.svg" width="100%" alt="SWF Nova for Windows 11. The robot waves.">
</h1>

**Run your SWFs in a browser.** SWF Nova converts timelines and ActionScript 2 and 3 into interactive HTML5 projects. Create, decompile and edit the original movies on Windows.
<p align="center">
  <a href="https://github.com/GregVido/SWF-Nova/releases/latest"><strong>↓ Download for Windows</strong></a>　·
  <a href="README.fr.md">Français</a>　·
  <a href="https://swf-nova.gregvido.com/#demos">Live demos</a>　·
  <a href="docs/html5/README.md">HTML5 reference</a>　·
  <a href="#performance">Performance</a>　·
  <a href="#avm1">AVM1 Lab</a>　·
  <a href="#lab">AVM2 Lab</a>　·
  <a href="#access">Ownership &amp; updates</a>　·
  <a href="#build">Build &amp; CLI</a>
</p>

---

<p align="center"><a href="#export">01　HTML5 export</a>　　 <a href="#scripts">02　Scripts</a>　　 <a href="#editing">03　Editing</a></p>

<details>
<summary><b>Take the guided tour</b> · New in 1.3.0</summary>

Choose **Guided tour** on the home screen or in **Settings**. The studio robot shows you around the asset library, stage, scripts, search and export tools using two built-in movies. Use **←** and **→** to move between steps, or **Esc** to return to your work.

![The robot points to the Stage button in the SWF Nova guided tour](docs/media/studio-guide.png)

[▶ Watch the guided tour · MP4](website/public/tour-en.mp4)

</details>

<a id="export"></a>

## 01　From a folder of SWFs to an interactive site

Open a movie or select a whole folder. **Export → HTML5** creates a page for each movie and keeps the original layout. For example, `levels/forest.swf` becomes `levels/forest.html`. Visitors play directly in the browser without installing Flash Player.

[![WebAssembly export, selection of the Web folder, build progress and the running Lab.](docs/media/studio-html5-loop.gif)](docs/media/studio-backend.jpg)

[▶ Watch the video · MP4](website/public/studio-html5-loop.mp4)

| WebAssembly | JavaScript |
| --- | --- |
| One `.wasm` file per movie packages its data and code. Compatible numerical methods and bitmap filters run in WebAssembly. | Converted scripts remain in JS files you can inspect in browser developer tools. |

Both targets use JavaScript to interact with browser APIs. They share rendering, sound, input and networking. **Right-click commands written in AS3** work in both. Try [the interactive counter](examples/web/MenuActions.swf) or [read its source](examples/web/MenuActions.as).

**Try an export**　[Play Orbit Hop](https://swf-nova.gregvido.com/?demo=OrbitHop&lang=en)　·　[Explore Prism](https://swf-nova.gregvido.com/?demo=Prism&lang=en)　·　[Run your own SWF](examples/web/README.md)

**ActionScript 2** · Both exports match Flash Player on all [258 AVM1 Lab scenarios](#avm1).

**ActionScript 3** · Both exports pass all [279 AVM2 Lab scenarios](#lab). The [HTML5 guide](docs/html5/README.md) compares [595 SDK types](docs/html5/README.md#class-and-interface-index) against Flash Player and lists [4,827 members](docs/html5/members.md) and [192 bytecode formats](docs/html5/opcodes.md).

Run `py -3 serve.py` in the output directory to test locally. Deploy the assets and `__flashstudio/` together. Connected applications still need their server.

<a id="scripts"></a>

## 02　From SWF to source

Open [SWFNova-Lab.swf](benchmarks/avm2/SWFNova-Lab.swf) and select **Scripts → studio.lab → Lab**. Inside `animateRobot`, follow the sine wave that makes the robot float. Switch to **Instructions** to find the corresponding `callproperty`.

[![SWF Nova switches from animateRobot in ActionScript to the callproperty instruction for Math.sin.](docs/media/studio-code-loop.gif)](docs/media/studio-scripts.jpg)

[▶ Watch the video · MP4](website/public/studio-code-loop.mp4)

**In the editor**　[ActionScript](docs/media/studio-scripts.jpg)　·　[P-code](docs/media/studio-pcode.jpg)　·　[Original robot code](benchmarks/avm2/Mascot.as)

**Search across tabs** · Use `Ctrl+Shift+F` for text or identifier searches in AS2 and AS3. Choose the active SWF or all open movies. Results load in batches without a fixed limit. Double-click a match to open its line.

**Follow an AS3 symbol** · Right-click a name in the script preview or press `Shift+F12`. SWF Nova uses declarations, types and scope to distinguish local variables, parameters and class members with the same spelling. Choose **Rename** (`F2`) to preview and update the symbol throughout the active SWF. The file stays unsaved until you save it. Review dynamic lookups and string literals separately. AS2 and P-code use identifier search.

<a id="editing"></a>

## 03　Frame by frame

Open [Studio-Robot.swf](benchmarks/avm2/Studio-Robot.swf) and scrub through the 60 frames of `docs.StudioRobot`. Select an eye, open **Shape #44** and drag a Bézier handle. Both eyes use the same shape, so one edit changes both.

[![A playhead follows the robot’s movement. The shape editor opens the left eye and a Bézier handle changes its outline.](docs/media/studio-edit-loop.gif)](docs/media/studio-timeline.jpg)

[▶ Watch the video · MP4](website/public/studio-edit-loop.mp4)

**In the editor**　[MovieClip](docs/media/studio-sprite.jpg)　·　[Timeline](docs/media/studio-timeline.jpg)　·　[Shape](docs/media/studio-shape.jpg)

In **Edit stage** or **Edit timeline**, drag across the ruler to scrub. Open a `ShowFrame` tag to jump directly to its frame.

Double-click a **MovieClip** or select it and press **E** to edit it in place. The surrounding artwork fades into the background. Click a breadcrumb to return to any level, or press **Esc** to go up one level after leaving the active tool. Each timeline keeps its own undo history. **Apply to SWF** applies all levels together. Editing a clip's contents updates every instance. To move just one instance, transform it in its parent timeline.

| On the stage | Controls |
| --- | --- |
| Selection | Drag a marquee or **Shift+click** on the stage or in the instance list. **Ctrl+A** selects the available objects on the frame. |
| Groups | **Ctrl+G** groups the selection on the current frame. Click a member to move or transform the group. **Ctrl+Shift+G** removes one level of grouping. SWF Nova stores groups locally and leaves ActionScript paths intact. |
| Convert to symbol | Press **F8**, enter a name and choose one of nine registration points. A **MovieClip** keeps child instance names. A **button** starts with four editable states. Reuse the symbol through **Add resource**. |
| Edit multiple frames | Turn on **Multi-frame** and set the range, or select cells first with **Ctrl** and **Shift**. Drag on stage or open **Transform…** to offset, scale and rotate each pose. Empty cells and hidden or locked layers are skipped. **Ctrl+Z** undoes the entire edit. |
| Duplicate a symbol | Select an instance and press **Ctrl+D**. Name the copy and choose whether to use it immediately or keep it in the library. You can also start from **Add resource → Duplicate symbol**. Nested resources stay shared and class linkages stay on the original. |
| Swap an instance | Press **Ctrl+Alt+R** and choose a symbol for the current frame or multi-frame range. The swap keeps position, rotation, scale, skew, instance name and effects. If the artwork shifts, check the new symbol’s registration point. |
| Style an instance | Select an instance and open **Properties → Effects and blending**. Adjust opacity, tint, brightness or individual RGBA channels. Stack and reorder eight filter types and choose from 14 blend modes. Filters and blending require SWF 8 or later. |
| Animate effects | Enable **Animate to frame**, set the final appearance and drag the preview slider. Colors and filter settings follow the easing curve. **Switch (%)** sets when the blend mode changes. To use an existing motion path, enable **Tween effects between poses** in the motion editor. |
| Reopen a tween | The SWF stores the sampled frames. SWF Nova keeps motion and effect curves in local settings for that file. Open the first key on the same PC to refine a matching span. Native shape tweens become a morph symbol. Some blend previews, especially **Subtract**, are approximate. |
| Distribute to layers | **Ctrl+Shift+D** moves each selected object to a separate named layer. Adjacent frames retain their objects. **Ctrl+Z** undoes the entire operation. |
| Free transform | Press **Q** for handles. Drag a corner to resize or the top circle to rotate. **Shift** preserves proportions or snaps rotation to 15° steps. Move the center pivot and hold **Alt** to resize around it. **Ctrl** on a side handle skews the selection. |
| Alignment | **S** toggles snapping to edges and centers. Use the six controls in **Properties** to align objects within the selection. |
| Fixed guides | Open the arrow beside **Guides** to place a line at a pixel coordinate. Drag the line to adjust it or double-click to remove it. These guides are stored in the timeline's local settings. |

Open **Objects** or right-click an instance for the same commands. **F8** converts the current frame and places the symbol at the depth of the frontmost selected object. Check any scripts that access the children by path after conversion.

**Ctrl+B** toggles the sidebar. **Ctrl+Enter** opens the stage or the selected editable asset. Drag the dividers to resize the library, preview timeline, layer strip or properties panel. Double-click a divider to restore its default size.

Use **Panel layout** to move the library, tags, members or preview timeline to a separate window on another monitor. Close that window to dock it again. In the timeline editor, drag a six-dot grip to float a panel inside the workspace. Drop it on a highlighted edge to dock it. The reset button at the top restores the original layout.

| Key | In the shape editor |
| --- | --- |
| **C** · Lasso | Enclose shape anchors to select their shapes. Hold **Shift** to add or **Alt** to subtract. |
| **V** · Shapes | **Shift-click** multiple filled shapes. **Merge** uses the bottom style, **Subtract** punches the upper shapes out of the bottom one, and **Intersect** keeps their common area. **Divide** selects the detached piece so you can move it immediately (DefineShape 2 and later). |
| **E** · Vector eraser | Set the diameter and erase everything, fills or strokes. **Selection only** protects other objects. Start with **Shift** for straight cuts, press **Escape** to cancel, or **Alt-click** to delete a whole object. Partially erased strokes become filled outlines in the SWF. |
| **X** · Knife | Slice across a shape or draw a closed loop to detach a piece without leaving a gap. Start with **Shift** for a straight cut. **Selection only** protects other objects. Press **V** to move the cut piece. Requires DefineShape 2 or later. |
| **M** · Merge drawing | With a drawing tool active, turn on **Merge drawing** to join matching styles and cut away covered colours. The brush lays down fills. A line crossing a surface splits it and stays editable. Turn the mode off to draw independent objects again, the default. |
| **A** · Nodes | **Shift-click** several anchors and move them together with the mouse or arrow keys. Set a radius and choose **Round corners** at straight joins with matching styles. **Straighten** flattens curves. **Delete** removes a single compatible anchor. |
| **Q** · Transform | Drag the round pivot before rotating. Hold **Shift** to rotate in 15° increments or **Ctrl** while dragging a side handle to skew. |

| Action | In the timeline |
| --- | --- |
| Add a layer | Choose **＋ Layer**, then place an asset. SWF stores occupied layers at separate display depths. Deleting a layer keeps its assets in the library. |
| Arrange layers | Drag a layer name or use the up and down arrows. The eye hides a layer and the padlock protects it from edits for this editing session. Reordering preserves mask groups. |
| Group layers | Choose **Layer folder**, name the folder and select the last layer. Collapse, hide or lock the whole group from its header. |
| Mask a range | Select a shape layer, choose **Mask layer**, then select the last layer to reveal through its outline. SWF Nova writes a native SWF mask. |
| Draw a path | Choose **Motion guide** to draw a Bézier path. Add intermediate points, drag handles or hold **Shift** to align tangents. Use **Tween** to apply the path. |
| Edit motion curves | Open **Tween → Motion curves**. Start with **All properties**, then give position, rotation, scale, skew or shape progression a different rhythm. Expand X and Y to vary their timing separately. A dashed teal line shows the resulting path when the axes differ. |
| Save a motion preset | In **Tween → Presets**, name the motion and choose **Save preset**. The library stays on this PC. Select another instance, open **Presets**, then choose **Load motion**. The path starts at the new instance’s position. Preview it, adjust the duration or leave out the end effects, then choose **Create tween**. |
| Share motion presets | Choose **Export…** for the selected preset or **Export all…** for the library. **Import…** accepts one or more SWF Nova `.motion.json` files. Identical copies are skipped. A different motion with the same name receives a numbered suffix. An invalid file cancels the entire import. |
| Stagger several instances | **Ctrl+click** instances on the stage or in the list, then choose **Stagger motion** or **Tween**. Pick a preset, start order, length and delay in frames. With a delay of **3** starting on frame **2**, three instances start on **2, 5, 8**. A delay of **0** starts them together. Check the bars before applying. **Ctrl+Z** undoes the entire sequence. |
| Reverse or repeat | Open **Motion sequence** in the instance properties or **Chain, reverse or repeat…** in a tween. **Loop** restarts each pass. **Ping-pong** shares each turning frame, so two cycles of a 5-frame motion take 17 frames. **Reverse sequence** plays the original poses, easing and effects backwards. The cycle count is finite and the frames are saved in the SWF. |
| Chain presets | In **Motion sequence**, use **+** beside each preset to append it. Select a step to change its duration or effects, replace it, duplicate it or move it with **↑ ↓**. The next step inherits the final pose. Two 5-frame steps share one key and take 9 frames. **Reverse sequence** starts at the last pose. The same sequence can be staggered across several instances. |
| Repeat one step | With multiple steps, select a row and set **Step playback**, **Cycles** and **Reverse step** independently. For a round trip, set the middle step to **Ping-pong** and **2** cycles. **Sequence playback** runs the whole result. Each range in the list shows the first pass. |
| Pause between movements | Set **Pause after (frames)** on a step. At 24 fps, 12 frames hold its last pose for half a second after its local cycles. A pause on the last step also delays the next loop. Zero keeps a continuous join. |
| Save a complete sequence | Choose **Save sequence…** and name it. **My sequences** lets you load, rename, replace or delete it. Each sequence keeps its own copy of the motions, effects, timing, pauses, order and stagger. Load it on another instance or selection, then preview and apply. Permission to overwrite keys is never saved. |
| Share sequences | **Export sequence…** writes the current draft to a self-contained `.sequence.json` file. In **My sequences**, export a saved entry or the entire library. **Import sequence…** accepts multiple files. Select **Load sequence** to review one before applying it. Identical imports are skipped, name conflicts get a suffix and an invalid file cancels the entire import. Individual movements still use `.motion.json`. |
| Edit the motion track | Drag an orange block to reorder steps or a green pause to another join. Drag the handle to resize, Shift-drag to slide the sequence, or double-click for precise settings. Shortening holds the final pose. Editing individual keys detaches their sequence. Undo restores it. |
| Copy motion between layers | Click a motion or its pause. Ctrl-click to toggle steps or Shift-click for a range. Press **Ctrl+C**, select a frame on another layer and press **Ctrl+V**. An existing symbol keeps its starting pose. An empty layer gets a new instance of the source symbol. Curves, pauses and playback remain editable. |
| Drag between layers | Drag one or more orange blocks to the destination layer. The highlight previews the drop range. Hold **Ctrl** to copy or press **Escape** to cancel. Pauses travel with their motions. Moving the entire sequence restores the source symbol’s starting pose. **Ctrl+Z** undoes both changes together. |
| Preview the sequence | Choose **Preview**, then press **▶** or drag the playhead. The highlighted path follows the current step at the SWF frame rate. With a staggered selection, the preview shows the first instance in start order. Choose **Presets** to return to the list. |
| Follow a path | Enable **Orient to path**. The instance’s positive X axis follows the direction of travel, including separate X and Y curves. Use **Offset (°)** for artwork facing another way. Edit the path with **P** to recalculate the angles. The SWF stores the resulting poses. |
| Shape a curve | Drag the handles or enter **Time %** and **Value %**. **+ Point** splits a segment without changing its shape. Double-click to place a point anywhere on the graph. Use **Copy** and **Paste** between properties, or **Inherit** to follow the parent again. |
| Animate color and filters | Choose **End effects…** to set the final appearance. Expand a color channel to separate its multiplier and offset, or a filter to vary its radius, intensity or angle. Use the slider to compare the preview with the overlaid curves. You can also open **Motion curves** from an effects-only tween. |
| Edit a path on stage | Select an instance and press **P**. Drag points or handles and hold **Shift** to align tangents. Double-click the path to add a point. **Delete** removes the selected intermediate point. Linked tweens follow the path. For a new guide, use **Tween** to create the motion. |
| Move keys | **F6** inserts a key. **Ctrl+click** toggles individual cells and **Shift+click** selects a range across layers. Drag a selected key to move the group, or use **Ctrl+← / →** to shift it by one frame. **Ctrl+Z** undoes the entire move. |
| Copy frames | Press **Ctrl+C**, choose the top-left destination cell and press **Ctrl+V**. Gaps between selected cells stay untouched. This also works between button states. |
| Compare poses | Turn on **Onion skin** and choose one to three frames on either side. Earlier poses appear in blue and later poses in orange while paused. |
| Tween a shape | Select a vector shape, choose **Shape**, then pick a second library shape with compatible contours and styles. Preview the midpoint, set the final frame and easing, then apply to store a native SWF morph. |
| Animate an instance | Choose **Tween** and set the end frame, position, rotation, size and easing. SWF stores the motion frame by frame. **Ctrl+Z** undoes the entire tween. |
| Edit a button | Select **Up**, **Over**, **Down** or **Hit** to adjust the instances in that state. After **Apply to SWF**, switch the preview back to **Interactive** to try it with your mouse. |

Folder names and saved guides stay on this PC, keyed by file path and symbol. The SWF carries the mask and the resulting animation. Guide lines never appear during playback.

<details>
<summary><strong>Resources, output formats and shortcuts</strong></summary>

| Workflow | Tools |
| --- | --- |
| Inspect resources | [Glyph grid](docs/media/font-preview.jpg), [binary hex and text](docs/media/binary-preview.jpg), image and audio previews, symbol links |
| Create and edit | SWF stage and FPS, shapes, resource replacement, timelines and linked scripts |
| Extract assets | SVG, PNG, GIF, APNG, animated SVG, raw tags and project export |
| Continue in Adobe Animate | [Editable FLA, library symbols and ActionScript sources](#animate) |
| Find and navigate | `Ctrl+O` open, `Ctrl+Shift+O` open a folder, `Ctrl+Shift+F` search open SWFs, `F1` all shortcuts |

Set language and theme in **Settings**. For connected HTML5 projects, keep `flashstudio-network.json` in the source folder. The export’s readme and `export-html5.log` describe setup and porting notes.

Select a WASM movie in **HTML5 builds** to see its **browser adaptations**. For example, `Socket` and `XMLSocket` use WebSocket. Configure the route in `__flashstudio/network.json`. The log distinguishes these warnings from incomplete conversions. Adaptations alone keep the CLI exit code at zero.

</details>

<a id="animate"></a>

## Export an editable Adobe Animate project

Open a SWF you own and choose **Export → Export for Adobe Animate (.fla)…**. Select a parent folder. Open the `.fla` in the new `-fla` folder, keep the generated `.as` files alongside it in their package folders and choose **File → Publish** in Animate. Review `export-fla.log` if present.

| SWF data | What you can edit |
| --- | --- |
| Display list | Scenes, depth layers, masks, labels, keyframes, instance names and transforms |
| Artwork | Vector paths, gradients, bitmap fills, clips, four button states, common filters and blends |
| Text and audio | Input and dynamic text fields, static glyph outlines, linked fonts with their character sets, sound cues and PCM or MP3 streams |
| Embedded video | Library videos, instance transforms and timeline spans. Compressed frames stay in the FLA without re-encoding |
| Metadata | Document XMP and persistent instance properties for AMF3 strings, integers and doubles |
| ActionScript | AS3 document class, symbol linkage and reconstructed source files. AS1/2 frame actions stay on the timeline and other legacy scripts are saved separately |

For obfuscated AS3, SWF Nova works on a private copy. It simplifies recognized control flow and string expressions, then uses consistent names across the sources and library. Review the reconstructed code and Animate’s compiler warnings before relying on the result. The generated profile permits implicit conversions.

A compiled SWF loses authoring information. Layer names are generated, morphs use the sampled ratios and static text becomes vector artwork. Animate uses installed fonts when publishing dynamic text and font symbols. Check filters that mix color channels. Publishing AS1/2 requires a compatible legacy authoring tool.

**Round-trip limits.** Animate 2023 retained the XMP packet in the FLA but omitted it from the republished SWF in our test. The video tests verify Sorenson H.263 and Screen Video payloads. Animate can reset smoothing. VP6 and VP6 with alpha still need round-trip verification. Check `metadata/` and `video/` next to the FLA for raw data that could not be represented in the project.

Run `python tests/fla.py <FlashTool.exe> --animate "<path to Animate.exe>"` on Windows to republish the fixtures, check video packets and instance properties, and compare rendered frames including all 60 frames of the robot clip. Omit `--animate` for the archive tests alone.

## Play the WebAssembly exports

| [Play Orbit Hop](https://swf-nova.gregvido.com/?demo=OrbitHop&lang=en) | [Explore Prism](https://swf-nova.gregvido.com/?demo=Prism&lang=en) |
| --- | --- |
| [![The robot and three crystals above floating platforms.](docs/media/OrbitHop-en.png)](https://swf-nova.gregvido.com/?demo=OrbitHop&lang=en) | [![Prism’s glowing curves against a midnight blue background.](docs/media/Prism.png)](https://swf-nova.gregvido.com/?demo=Prism&lang=en) |
| Collect nine crystals across three levels. Hold **Space** to glide, use **← →** to move and **R** to restart. Each crystal plays a chime. | Move the pointer to shape the curves. Click or tap the stage to change the palette and play a chord. |
| [SWF](examples/web/OrbitHop.swf) · [ActionScript](examples/web/OrbitHop.as) | [SWF](examples/web/Prism.swf) · [ActionScript](examples/web/Prism.as) |

In either demo, press **M** or use the sound button to mute and unmute effects.

Both demos start as ActionScript 3 movies. [Reproduce the conversion with FlashTool](examples/web/README.md).

<a id="performance"></a>

## Flash Player vs. WebAssembly vs. JavaScript

**Five SWFs, 45 launches per version.** On the same PC, the JavaScript gravity batch went from **173 to 27 ms**. Perlin noise went from **86 to 19 ms** in JavaScript and from **11 to 10 ms** in WebAssembly.

[![The gravity batch took 29 ms in Flash Player, 13 ms in WebAssembly and 27 ms in JavaScript. All three delivered about 60 script events per second with 3,072 sprites.](docs/media/performance-en.svg)](benchmarks/performance/README.md)

<details>
<summary>Compare the two versions of the JS and WASM exports</summary>

![Before and after comparison of compute time, frame intervals, allocation time and peak private memory](docs/media/changes-en.svg)

JS and WASM produced identical pixels on these [four AS3 scenes](benchmarks/rendering). The chart shows mean absolute error per RGB channel against Flash Player 32 before and after the fixes. Lower is closer to Flash Player.

![Flash Player 32 · RGB MAE](docs/media/rendering.svg)

Inspecting all 4,827 API entries went from 67.2 to **54.4 ms** in JS and from 67.5 to **52.8 ms** in WASM.

Peak private memory stayed close to the previous measurements in the 128 MiB buffer test. Bitmap operations went from 41 to 44 ms in JS and from 42 to 43 ms in WASM. The frame rate measures ActionScript events.

</details>

[Method and SWF downloads](benchmarks/performance/README.md) · [Before](benchmarks/performance/before.json) · [After](benchmarks/performance/results.json)

<a id="avm1"></a>

## AVM1 Lab

**Try the same ActionScript 2 movie in both exports.** The Lab draws its own interface, animates the robot and handles mouse and keyboard events.

Press **1** for tests, **2** for the API catalogue, **3** for bytecode or **4** for differences. Use **← →** to turn pages.

[▶ Run WebAssembly](https://swf-nova.gregvido.com/?demo=LegacyWasm&lang=en)　·　[▶ Run JavaScript](https://swf-nova.gregvido.com/?demo=LegacyJS&lang=en)　·　[Download AvmLab.swf](https://swf-nova.gregvido.com/AvmLab.swf)

[![258 scenarios, 532 version checks, 102 emitted actions. All 861 entries match by type or property presence, including 13 with optional browser features. 14 browser checks passed.](docs/media/avm1-coverage-en.svg)](benchmarks/avm1/results.json)

<details>
<summary><strong>See the dashboard and read the results</strong></summary>

[![AVM1 Lab compares each observed result with the Flash Player reference.](website/public/avm1-lab.png)](https://swf-nova.gregvido.com/?demo=LegacyWasm&lang=en)

- **Behavior.** Both exports match Flash Player on **258 of 258 scenarios**, including drawing, text, menus, callbacks and local media connections. The SWF contains all **102** action codes in the [inventory](benchmarks/avm1/opcodes.json).
- **Catalogue.** The initial run matches 831 member types. Across SWF 8, 9, 10 and 16, **532 checks** confirm 28 additional readings and the presence of two properties that initially return `undefined`.
- **Browser.** `MovieClip.meth` now recognizes GET and POST regardless of case. [Optional web mode](benchmarks/avm1/README.md#host-services) adds functionality to **13 entries**, including image caching and PowerPoint slide creation. **14 browser checks** exercise these features and local requests in JS and WASM.

[Reproduce the benchmark](benchmarks/avm1/README.md) · [Inspect the scenarios](benchmarks/avm1/probes.py)

</details>

<a id="lab"></a>

## AVM2 Lab

The **JavaScript and WebAssembly** exports each pass **279 of 279 scenarios**. Flash Player passes 275. Four depend on the test environment.

**Video & streaming** now reports **1,392 of 1,407** SDK entries on the web. All 1,389 members reported by Flash Player are present. A [separate SDK test](benchmarks/avm2/verify_runtime_sdk.py) runs the remaining 15 interface initializers in both exports.

[![AVM2 coverage chart comparing WebAssembly, JavaScript and Flash Player. It shows SDK member availability, functional test results and verified opcodes.](docs/media/avm2-coverage-en.svg)](docs/avm2-snapshot.json)

[![AVM2 metadata discrepancies and unavailable members by API family.](docs/media/avm2-roadmap-en.svg)](docs/avm2-snapshot.json)

<details>
<summary><strong>Read the measurements and browser limits</strong></summary>

- **Catalog.** Both exports report 4,795 of 4,827 SDK members through `describeType`. The SDK test directly executes the 30 interface initializers and two shared library methods outside this count. [Full snapshot](docs/avm2-snapshot.json).
- **Behavior.** The [benchmark](benchmarks/avm2/README.md) checks PCM extraction, video placement, track metadata and player state. The catalog measures visibility. Each scenario exercises a specific behavior.
- **Playback.** Browser support determines which codecs and HLS streams play. Camera and microphone access require permission. Protected media requires a host with a compatible license provider.
- **Bytecode.** Behavioral tests target all 165 instructions emitted by the Lab. The 192 format checks cover 177 byte-exact round trips and 15 expected rejections.
- **Networking.** Web peers share an origin. External RTMFP and IP multicast require a bridge. TLS trust, installation and updates stay under browser or host control.

</details>

<a id="access"></a>

## 🔐 Opening SWFs

SWF Nova asks whether you own the file you open. For a folder, one answer covers the SWFs found during indexing. Check the tab title to see which files are **read-only**.

| Desktop app | Yes, enable editing | No or close the dialog |
| --- | :---: | :---: |
| Preview, inspect scripts, search, extract assets and export project files | ✓ | ✓ |
| Edit the movie, deobfuscate or save a copy | ✓ | — |
| Export an editable Adobe Animate project (.fla) | ✓ | — |
| Export HTML5 with JavaScript or WebAssembly | ✓ | — |

**Remember my choice** is off by default. It saves either choice locally for the same file and content, or for the indexed folder and its file inventory. Clear saved choices in Settings. The CLI remains independent. New movies you create start editable. **FlashTool** also prompts in an interactive terminal starting with version 1.3.0. Automated commands default to read-only. Use `--read-only` to enforce it or put `--owner` before the command to confirm ownership of the file or all SWFs in the folder. Refused operations return exit code 3. Extract assets to new files in read-only mode.

**Working with someone else’s files?** Check the permissions for the movie, scripts and assets before using or sharing them. This prompt records your choice for the open document. It cannot verify ownership or grant permission.

SWF Nova is distributed under [GNU GPL version 3 only](LICENSE). See [third-party notices](third_party/README.md) for bundled components. Opening a SWF in SWF Nova does not change the license on that file.

## 🪟 Updating on Windows

**Upgrading from 1.6.0 or earlier?** Download the latest installer or ZIP directly from [GitHub Releases](https://github.com/GregVido/SWF-Nova/releases/latest). These builds check the previous repository or package names.

Go to **Settings → Check for updates**. Choose the **Windows installer** or **portable ZIP** for your build. SWF Nova saves the package in your Downloads folder and checks its size and SHA-256 against the [GitHub release](https://github.com/GregVido/SWF-Nova/releases/latest). Save your work, then start the installer or unpack the ZIP in a new folder.

**Check at startup** is optional and off by default. It checks GitHub for a stable release and shows a notice when a newer version is available. You choose when to download and install.

<a id="build"></a>

## Get SWF Nova

Choose **x64** for Intel and AMD PCs or **ARM64** for Windows on Arm. Get the installer from [GitHub Releases](https://github.com/GregVido/SWF-Nova/releases/latest) or extract the portable ZIP and run `SWFNova/SWFNova.exe`. The editors use the Edge WebView2 Runtime.

<details>
<summary><strong>Build on Windows and use the CLI</strong></summary>

Use Visual Studio with **Desktop development with C++** and Windows SDK 10.0.26100. Run this from a Developer PowerShell.

```powershell
msbuild SWFNova.slnx -restore -m -p:Configuration=Release -p:Platform=x64
.\artifacts\bin\x64\Release\SWFNova\SWFNova.exe
$flash = ".\artifacts\bin\x64\Release\FlashTool\FlashTool.exe"
& $flash info movie.swf
& $flash --owner export-fla movie.swf movie-fla
& $flash --owner export-html5 movie.swf site --wasm
& $flash references examples/web/OrbitHop.swf OrbitHop 14 21
& $flash --owner rename-symbol examples/web/OrbitHop.swf OrbitHop 14 21 mist demo.swf
& $flash --help
```

A push to `main` publishes a release when the last commit includes `🚀`. Set the subject to `🚀 Release SWF Nova X.Y.Z` with the desired version numbers, or let the workflow increment the patch version. AS3 source compilation requires Java and the configured compiler tools.

[Build Windows workflow](.github/workflows/build-windows.yml) · [AS3 tools setup](scripts/install-as3-tools.ps1) · [Third-party notices](third_party/README.md)

</details>
