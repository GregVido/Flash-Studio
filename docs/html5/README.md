# Flash Studio · HTML5 export

[English home](../../README.md)　·　[Accueil en français](../../README.fr.md)　·　[Type index](#class-and-interface-index)　·　[Member lists](members.md)　·　[AVM2 instructions](opcodes.md)

**Start with a SWF. Ship a web page that runs its timeline and ActionScript.** Flash Studio converts the movie ahead of time. Visitors open the result in a browser without installing Flash Player. You can try [Orbit Hop](https://flash-studio.gregvido.com/?demo=OrbitHop&lang=en) or [Prism](https://flash-studio.gregvido.com/?demo=Prism&lang=en), then open the [original movies and scripts](../../examples/web/) to see how they work.

[![A folder export from Flash Studio through to the running WebAssembly application](../media/studio-html5-loop.gif)](../media/studio-backend.jpg)

## From a directory of movies to a website

1. Open a file or folder in Flash Studio. Choose **Export → HTML5**. Filter the list to select the movies you need, including movies loaded at runtime.
2. Select **WebAssembly** or **JavaScript**, pick an empty destination and follow the compilation queue. Review warnings for each movie. A finished export can still contain unsupported operations.
3. Run `py -3 serve.py` from the generated directory. Open the URL printed by the server, then interact with the page to enable audio.
4. Deploy the directory as a unit. Keep `__flashstudio/` and the relative paths intact. Serve WebAssembly with the MIME type `application/wasm`.

| Source file | JavaScript | WebAssembly |
| --- | --- | --- |
| `game.swf` | `game.html` | `game.html` + `game.wasm` |
| `levels/forest.swf` | `levels/forest.html` | `levels/forest.html` + `levels/forest.wasm` |

Both targets share the stage, input, text, networking and media implementations. JavaScript keeps generated scripts in the export directory. WebAssembly packages each movie in a module, accelerates compatible numeric methods and bitmap filters, and uses JavaScript for dynamic code and browser APIs. The faster choice depends on the movie. Compare the same interaction and viewport on the devices you ship to.

### What gets converted

| Area | Examples to exercise | Where to look |
| --- | --- | --- |
| Display and animation | Timeline playback, nested clips, vector drawing, filters, pixel operations | [Display](#api-flash-display) · [Filters](#api-flash-filters) · [3D](#api-flash-display3d) |
| Text and input | Text fields, selection, mouse, keyboard and context menus | [Text](#api-flash-text) · [UI](#api-flash-ui) · [Events](#api-flash-events) |
| Sound and video | PCM, camera input, video placement, streaming and track metadata | [Media](#api-flash-media) · [TVSDK](#api-com-adobe-tvsdk-mediacore) |
| Data and services | ByteArray, AMF, XML, shared objects, HTTP, sockets and RTMP | [Utilities](#api-flash-utils) · [Network](#api-flash-net) · [System](#api-flash-system) |

The exporter also handles AVM1 movies. The SDK and instruction tables below cover ActionScript 3 and AVM2.

## A right-click action written in AS3

Attach a menu to a sprite. The export dispatches `MENU_SELECT` before laying out its items, so a handler can change captions or availability. Selecting an enabled command dispatches `MENU_ITEM_SELECT` to that item.

```actionscript
import flash.display.Sprite;
import flash.events.ContextMenuEvent;
import flash.ui.ContextMenu;
import flash.ui.ContextMenuItem;

var card:Sprite = new Sprite();
card.graphics.beginFill(0x116958);
card.graphics.drawRect(0, 0, 160, 80);
card.graphics.endFill();
addChild(card);

var menu:ContextMenu = new ContextMenu();
var move:ContextMenuItem = new ContextMenuItem("Move right");
menu.customItems.push(move);
card.contextMenu = menu;
move.addEventListener(ContextMenuEvent.MENU_ITEM_SELECT, moveCard);

function moveCard(event:ContextMenuEvent):void {
    card.x += 20;
}
```

[MenuActions.swf](../../examples/web/MenuActions.swf) is a runnable example with a counter. The [automated browser test](../../tests/web-menu.cjs) opens its menu, checks the child under the pointer and the parent that owns the command, and verifies the visible result after a click and after keyboard activation. It also checks cancellation and the built-in zoom and quality commands. [Run both exports locally](../../examples/web/README.md#test-an-actionscript-context-menu).

## How to read the results

[![AVM2 Lab results for JavaScript, WebAssembly and Flash Player](../media/avm2-coverage-en.svg)](../avm2-snapshot.json)

- **Catalog** counts discoverable SDK declarations. Flash Player can execute behavior that it omits from reflection. The [separate SDK test](../../benchmarks/avm2/verify_runtime_sdk.py) runs interface initializers and exercises the two shared library domain methods.
- **Scenarios** check specific behavior in the same [Lab SWF](../../benchmarks/avm2/FlashStudio-Lab.swf). They cover a selection of behaviors across the SDK. A passing scenario cannot certify every parameter combination or every movie.
- **Bytecode** has independent [format and behavioral results](opcodes.md). The [report verifier](../../benchmarks/avm2/verify_reports.py) checks matching test IDs, reference checksums and instruction coverage. The [snapshot generator](../../benchmarks/avm2/publish_snapshot.py) produces the index and charts from those reports.
- **Browser limits** include media codecs, audio autoplay, camera and microphone permission, and protected playback. A live service still needs its backend. Review the export log, `__flashstudio/network.json` and the generated setup instructions for connections, bridges and requests for original movie bytes.

<!-- generated by benchmarks/avm2/publish_snapshot.py -->

## Class and interface index

Flash Player 32 SDK · 2026-12-22 · [Machine-readable results](../avm2-snapshot.json)

Counts show members reported by `describeType` out of those declared in the SDK. A dash means the SDK lists no members for that type. Select a type for its static and instance members.

[Built-ins](#api-built-ins) · [flash.accessibility](#api-flash-accessibility) · [flash.automation](#api-flash-automation) · [flash.concurrent](#api-flash-concurrent) · [flash.desktop](#api-flash-desktop) · [flash.display](#api-flash-display) · [flash.display3D](#api-flash-display3d) · [flash.display3D.textures](#api-flash-display3d-textures) · [flash.errors](#api-flash-errors) · [flash.events](#api-flash-events) · [flash.external](#api-flash-external) · [flash.filters](#api-flash-filters) · [flash.geom](#api-flash-geom) · [flash.globalization](#api-flash-globalization) · [flash.media](#api-flash-media) · [flash.net](#api-flash-net) · [flash.net.drm](#api-flash-net-drm) · [flash.printing](#api-flash-printing) · [flash.profiler](#api-flash-profiler) · [flash.sampler](#api-flash-sampler) · [flash.security](#api-flash-security) · [flash.sensors](#api-flash-sensors) · [flash.system](#api-flash-system) · [flash.text](#api-flash-text) · [flash.text.engine](#api-flash-text-engine) · [flash.text.ime](#api-flash-text-ime) · [flash.trace](#api-flash-trace) · [flash.ui](#api-flash-ui) · [flash.utils](#api-flash-utils) · [flash.xml](#api-flash-xml) · [__AS3__.vec](#api---as3---vec) · [adobe.utils](#api-adobe-utils) · [com.adobe.tvsdk.mediacore](#api-com-adobe-tvsdk-mediacore) · [com.adobe.tvsdk.mediacore.events](#api-com-adobe-tvsdk-mediacore-events) · [com.adobe.tvsdk.mediacore.info](#api-com-adobe-tvsdk-mediacore-info) · [com.adobe.tvsdk.mediacore.metadata](#api-com-adobe-tvsdk-mediacore-metadata) · [com.adobe.tvsdk.mediacore.notifications](#api-com-adobe-tvsdk-mediacore-notifications) · [com.adobe.tvsdk.mediacore.qos](#api-com-adobe-tvsdk-mediacore-qos) · [com.adobe.tvsdk.mediacore.qos.metrics](#api-com-adobe-tvsdk-mediacore-qos-metrics) · [com.adobe.tvsdk.mediacore.system](#api-com-adobe-tvsdk-mediacore-system) · [com.adobe.tvsdk.mediacore.systems.decoders](#api-com-adobe-tvsdk-mediacore-systems-decoders) · [com.adobe.tvsdk.mediacore.timeline](#api-com-adobe-tvsdk-mediacore-timeline) · [com.adobe.tvsdk.mediacore.timeline.advertising](#api-com-adobe-tvsdk-mediacore-timeline-advertising) · [com.adobe.tvsdk.mediacore.timeline.advertising.policy](#api-com-adobe-tvsdk-mediacore-timeline-advertising-policy) · [com.adobe.tvsdk.mediacore.timeline.generators](#api-com-adobe-tvsdk-mediacore-timeline-generators) · [com.adobe.tvsdk.mediacore.timeline.operations](#api-com-adobe-tvsdk-mediacore-timeline-operations) · [com.adobe.tvsdk.mediacore.timeline.resolvers](#api-com-adobe-tvsdk-mediacore-timeline-resolvers) · [com.adobe.tvsdk.mediacore.utils](#api-com-adobe-tvsdk-mediacore-utils) · [com.adobe.tvsdk.mediacore.view](#api-com-adobe-tvsdk-mediacore-view)

<a id="api-built-ins"></a>

### Built-ins · 30

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`ArgumentError`](members.md#api-argumenterror) | 1/1 | 1/1 |
| [`Array`](members.md#api-array) | 27/27 | 7/27 |
| [`Boolean`](members.md#api-boolean) | 3/3 | 1/3 |
| [`Class`](members.md#api-class) | 2/2 | 2/2 |
| [`Date`](members.md#api-date) | 62/62 | 21/62 |
| [`DefinitionError`](members.md#api-definitionerror) | 1/1 | 1/1 |
| [`Error`](members.md#api-error) | 7/7 | 7/7 |
| [`EvalError`](members.md#api-evalerror) | 1/1 | 1/1 |
| [`Function`](members.md#api-function) | 6/6 | 3/6 |
| [`JSON`](members.md#api-json) | 2/2 | 2/2 |
| [`Math`](members.md#api-math) | 26/26 | 26/26 |
| [`Namespace`](members.md#api-namespace) | 5/5 | 3/5 |
| [`Number`](members.md#api-number) | 37/37 | 32/37 |
| [`Object`](members.md#api-object) | 5/5 | 1/5 |
| [`QName`](members.md#api-qname) | 5/5 | 3/5 |
| [`RangeError`](members.md#api-rangeerror) | 1/1 | 1/1 |
| [`ReferenceError`](members.md#api-referenceerror) | 1/1 | 1/1 |
| [`RegExp`](members.md#api-regexp) | 10/10 | 8/10 |
| [`SecurityError`](members.md#api-securityerror) | 1/1 | 1/1 |
| [`String`](members.md#api-string) | 22/22 | 2/22 |
| [`SyntaxError`](members.md#api-syntaxerror) | 1/1 | 1/1 |
| [`TypeError`](members.md#api-typeerror) | 1/1 | 1/1 |
| [`URIError`](members.md#api-urierror) | 1/1 | 1/1 |
| [`UninitializedError`](members.md#api-uninitializederror) | 1/1 | 1/1 |
| [`VerifyError`](members.md#api-verifyerror) | 1/1 | 1/1 |
| [`XML`](members.md#api-xml) | 51/51 | 6/51 |
| [`XMLList`](members.md#api-xmllist) | 41/41 | 1/41 |
| [`_a9cc1a79c1cc31d376b106554ba746f831f8bf11ed1209adbff562fc5a3f663c_flash_display_Sprite`](members.md#api--a9cc1a79c1cc31d376b106554ba746f831f8bf11ed1209adbff562fc5a3f663c-flash-display-sprite) | 0/2 | 0/2 |
| [`int`](members.md#api-int) | 8/8 | 3/8 |
| [`uint`](members.md#api-uint) | 8/8 | 3/8 |

<a id="api-flash-accessibility"></a>

### flash.accessibility · 5

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.accessibility.Accessibility`](members.md#api-flash-accessibility-accessibility) | 3/3 | 3/3 |
| [`flash.accessibility.AccessibilityImplementation`](members.md#api-flash-accessibility-accessibilityimplementation) | 16/16 | 14/16 |
| [`flash.accessibility.AccessibilityProperties`](members.md#api-flash-accessibility-accessibilityproperties) | 6/6 | 6/6 |
| [`flash.accessibility.ISearchableText`](members.md#api-flash-accessibility-isearchabletext) | 1/2 | 1/2 |
| [`flash.accessibility.ISimpleTextSelection`](members.md#api-flash-accessibility-isimpletextselection) | 2/3 | 2/3 |

<a id="api-flash-automation"></a>

### flash.automation · 7

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.automation.ActionGenerator`](members.md#api-flash-automation-actiongenerator) | 2/2 | 2/2 |
| [`flash.automation.AutomationAction`](members.md#api-flash-automation-automationaction) | 1/1 | 1/1 |
| [`flash.automation.Configuration`](members.md#api-flash-automation-configuration) | 2/2 | 2/2 |
| [`flash.automation.KeyboardAutomationAction`](members.md#api-flash-automation-keyboardautomationaction) | 3/3 | 3/3 |
| [`flash.automation.MouseAutomationAction`](members.md#api-flash-automation-mouseautomationaction) | 11/11 | 11/11 |
| [`flash.automation.StageCapture`](members.md#api-flash-automation-stagecapture) | 13/13 | 13/13 |
| [`flash.automation.StageCaptureEvent`](members.md#api-flash-automation-stagecaptureevent) | 6/6 | 6/6 |

<a id="api-flash-concurrent"></a>

### flash.concurrent · 2

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.concurrent.Condition`](members.md#api-flash-concurrent-condition) | 5/5 | 5/5 |
| [`flash.concurrent.Mutex`](members.md#api-flash-concurrent-mutex) | 4/4 | 4/4 |

<a id="api-flash-desktop"></a>

### flash.desktop · 3

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.desktop.Clipboard`](members.md#api-flash-desktop-clipboard) | 8/8 | 8/8 |
| [`flash.desktop.ClipboardFormats`](members.md#api-flash-desktop-clipboardformats) | 7/7 | 7/7 |
| [`flash.desktop.ClipboardTransferMode`](members.md#api-flash-desktop-clipboardtransfermode) | 4/4 | 4/4 |

<a id="api-flash-display"></a>

### flash.display · 67

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.display.AVLoader`](members.md#api-flash-display-avloader) | 1/1 | 1/1 |
| [`flash.display.AVM1Movie`](members.md#api-flash-display-avm1movie) | 2/2 | 2/2 |
| [`flash.display.ActionScriptVersion`](members.md#api-flash-display-actionscriptversion) | 2/2 | 2/2 |
| [`flash.display.Bitmap`](members.md#api-flash-display-bitmap) | 3/3 | 3/3 |
| [`flash.display.BitmapData`](members.md#api-flash-display-bitmapdata) | 38/38 | 38/38 |
| [`flash.display.BitmapDataChannel`](members.md#api-flash-display-bitmapdatachannel) | 4/4 | 4/4 |
| [`flash.display.BitmapEncodingColorSpace`](members.md#api-flash-display-bitmapencodingcolorspace) | 4/4 | 4/4 |
| [`flash.display.BlendMode`](members.md#api-flash-display-blendmode) | 15/15 | 15/15 |
| [`flash.display.CapsStyle`](members.md#api-flash-display-capsstyle) | 3/3 | 3/3 |
| [`flash.display.ColorCorrection`](members.md#api-flash-display-colorcorrection) | 3/3 | 3/3 |
| [`flash.display.ColorCorrectionSupport`](members.md#api-flash-display-colorcorrectionsupport) | 3/3 | 3/3 |
| [`flash.display.DisplayObject`](members.md#api-flash-display-displayobject) | 40/40 | 40/40 |
| [`flash.display.DisplayObjectContainer`](members.md#api-flash-display-displayobjectcontainer) | 19/19 | 19/19 |
| [`flash.display.FocusDirection`](members.md#api-flash-display-focusdirection) | 3/3 | 0/3 |
| [`flash.display.FrameLabel`](members.md#api-flash-display-framelabel) | 2/2 | 2/2 |
| [`flash.display.GradientType`](members.md#api-flash-display-gradienttype) | 2/2 | 2/2 |
| [`flash.display.Graphics`](members.md#api-flash-display-graphics) | 24/24 | 24/24 |
| [`flash.display.GraphicsBitmapFill`](members.md#api-flash-display-graphicsbitmapfill) | 4/4 | 4/4 |
| [`flash.display.GraphicsEndFill`](members.md#api-flash-display-graphicsendfill) | — | — |
| [`flash.display.GraphicsGradientFill`](members.md#api-flash-display-graphicsgradientfill) | 8/8 | 8/8 |
| [`flash.display.GraphicsPath`](members.md#api-flash-display-graphicspath) | 9/9 | 9/9 |
| [`flash.display.GraphicsPathCommand`](members.md#api-flash-display-graphicspathcommand) | 7/7 | 7/7 |
| [`flash.display.GraphicsPathWinding`](members.md#api-flash-display-graphicspathwinding) | 2/2 | 2/2 |
| [`flash.display.GraphicsShaderFill`](members.md#api-flash-display-graphicsshaderfill) | 2/2 | 2/2 |
| [`flash.display.GraphicsSolidFill`](members.md#api-flash-display-graphicssolidfill) | 2/2 | 2/2 |
| [`flash.display.GraphicsStroke`](members.md#api-flash-display-graphicsstroke) | 7/7 | 7/7 |
| [`flash.display.GraphicsTrianglePath`](members.md#api-flash-display-graphicstrianglepath) | 4/4 | 4/4 |
| [`flash.display.IBitmapDrawable`](members.md#api-flash-display-ibitmapdrawable) | 0/1 | 0/1 |
| [`flash.display.IDrawCommand`](members.md#api-flash-display-idrawcommand) | 0/1 | 0/1 |
| [`flash.display.IGraphicsData`](members.md#api-flash-display-igraphicsdata) | 0/1 | 0/1 |
| [`flash.display.IGraphicsFill`](members.md#api-flash-display-igraphicsfill) | 0/1 | 0/1 |
| [`flash.display.IGraphicsPath`](members.md#api-flash-display-igraphicspath) | 0/1 | 0/1 |
| [`flash.display.IGraphicsStroke`](members.md#api-flash-display-igraphicsstroke) | 0/1 | 0/1 |
| [`flash.display.InteractiveObject`](members.md#api-flash-display-interactiveobject) | 10/10 | 10/10 |
| [`flash.display.InterpolationMethod`](members.md#api-flash-display-interpolationmethod) | 2/2 | 2/2 |
| [`flash.display.JPEGEncoderOptions`](members.md#api-flash-display-jpegencoderoptions) | 1/1 | 1/1 |
| [`flash.display.JPEGXREncoderOptions`](members.md#api-flash-display-jpegxrencoderoptions) | 3/3 | 3/3 |
| [`flash.display.JointStyle`](members.md#api-flash-display-jointstyle) | 3/3 | 3/3 |
| [`flash.display.LineScaleMode`](members.md#api-flash-display-linescalemode) | 4/4 | 4/4 |
| [`flash.display.Loader`](members.md#api-flash-display-loader) | 13/13 | 13/13 |
| [`flash.display.LoaderInfo`](members.md#api-flash-display-loaderinfo) | 25/25 | 25/25 |
| [`flash.display.MorphShape`](members.md#api-flash-display-morphshape) | — | — |
| [`flash.display.MovieClip`](members.md#api-flash-display-movieclip) | 20/20 | 20/20 |
| [`flash.display.NativeMenu`](members.md#api-flash-display-nativemenu) | — | — |
| [`flash.display.NativeMenuItem`](members.md#api-flash-display-nativemenuitem) | 1/1 | 1/1 |
| [`flash.display.PNGEncoderOptions`](members.md#api-flash-display-pngencoderoptions) | 1/1 | 1/1 |
| [`flash.display.PixelSnapping`](members.md#api-flash-display-pixelsnapping) | 3/3 | 3/3 |
| [`flash.display.SWFVersion`](members.md#api-flash-display-swfversion) | 12/12 | 12/12 |
| [`flash.display.Scene`](members.md#api-flash-display-scene) | 3/3 | 3/3 |
| [`flash.display.Shader`](members.md#api-flash-display-shader) | 3/3 | 3/3 |
| [`flash.display.ShaderData`](members.md#api-flash-display-shaderdata) | — | — |
| [`flash.display.ShaderInput`](members.md#api-flash-display-shaderinput) | 5/5 | 5/5 |
| [`flash.display.ShaderJob`](members.md#api-flash-display-shaderjob) | 7/7 | 7/7 |
| [`flash.display.ShaderParameter`](members.md#api-flash-display-shaderparameter) | 3/3 | 3/3 |
| [`flash.display.ShaderParameterType`](members.md#api-flash-display-shaderparametertype) | 15/15 | 15/15 |
| [`flash.display.ShaderPrecision`](members.md#api-flash-display-shaderprecision) | 2/2 | 2/2 |
| [`flash.display.Shape`](members.md#api-flash-display-shape) | 1/1 | 1/1 |
| [`flash.display.SimpleButton`](members.md#api-flash-display-simplebutton) | 8/8 | 8/8 |
| [`flash.display.SpreadMethod`](members.md#api-flash-display-spreadmethod) | 3/3 | 3/3 |
| [`flash.display.Sprite`](members.md#api-flash-display-sprite) | 10/10 | 10/10 |
| [`flash.display.Stage`](members.md#api-flash-display-stage) | 72/72 | 72/72 |
| [`flash.display.Stage3D`](members.md#api-flash-display-stage3d) | 6/6 | 6/6 |
| [`flash.display.StageAlign`](members.md#api-flash-display-stagealign) | 8/8 | 8/8 |
| [`flash.display.StageDisplayState`](members.md#api-flash-display-stagedisplaystate) | 3/3 | 3/3 |
| [`flash.display.StageQuality`](members.md#api-flash-display-stagequality) | 8/8 | 8/8 |
| [`flash.display.StageScaleMode`](members.md#api-flash-display-stagescalemode) | 4/4 | 4/4 |
| [`flash.display.TriangleCulling`](members.md#api-flash-display-triangleculling) | 3/3 | 3/3 |

<a id="api-flash-display3d"></a>

### flash.display3D · 18

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.display3D.Context3D`](members.md#api-flash-display3d-context3d) | 38/38 | 38/38 |
| [`flash.display3D.Context3DBlendFactor`](members.md#api-flash-display3d-context3dblendfactor) | 10/10 | 10/10 |
| [`flash.display3D.Context3DBufferUsage`](members.md#api-flash-display3d-context3dbufferusage) | 2/2 | 2/2 |
| [`flash.display3D.Context3DClearMask`](members.md#api-flash-display3d-context3dclearmask) | 4/4 | 4/4 |
| [`flash.display3D.Context3DCompareMode`](members.md#api-flash-display3d-context3dcomparemode) | 8/8 | 8/8 |
| [`flash.display3D.Context3DMipFilter`](members.md#api-flash-display3d-context3dmipfilter) | 3/3 | 3/3 |
| [`flash.display3D.Context3DProfile`](members.md#api-flash-display3d-context3dprofile) | 6/6 | 6/6 |
| [`flash.display3D.Context3DProgramType`](members.md#api-flash-display3d-context3dprogramtype) | 2/2 | 2/2 |
| [`flash.display3D.Context3DRenderMode`](members.md#api-flash-display3d-context3drendermode) | 2/2 | 2/2 |
| [`flash.display3D.Context3DStencilAction`](members.md#api-flash-display3d-context3dstencilaction) | 8/8 | 8/8 |
| [`flash.display3D.Context3DTextureFilter`](members.md#api-flash-display3d-context3dtexturefilter) | 6/6 | 6/6 |
| [`flash.display3D.Context3DTextureFormat`](members.md#api-flash-display3d-context3dtextureformat) | 6/6 | 6/6 |
| [`flash.display3D.Context3DTriangleFace`](members.md#api-flash-display3d-context3dtriangleface) | 4/4 | 4/4 |
| [`flash.display3D.Context3DVertexBufferFormat`](members.md#api-flash-display3d-context3dvertexbufferformat) | 5/5 | 5/5 |
| [`flash.display3D.Context3DWrapMode`](members.md#api-flash-display3d-context3dwrapmode) | 4/4 | 4/4 |
| [`flash.display3D.IndexBuffer3D`](members.md#api-flash-display3d-indexbuffer3d) | 3/3 | 3/3 |
| [`flash.display3D.Program3D`](members.md#api-flash-display3d-program3d) | 2/2 | 2/2 |
| [`flash.display3D.VertexBuffer3D`](members.md#api-flash-display3d-vertexbuffer3d) | 3/3 | 3/3 |

<a id="api-flash-display3d-textures"></a>

### flash.display3D.textures · 5

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.display3D.textures.CubeTexture`](members.md#api-flash-display3d-textures-cubetexture) | 3/3 | 3/3 |
| [`flash.display3D.textures.RectangleTexture`](members.md#api-flash-display3d-textures-rectangletexture) | 2/2 | 2/2 |
| [`flash.display3D.textures.Texture`](members.md#api-flash-display3d-textures-texture) | 3/3 | 3/3 |
| [`flash.display3D.textures.TextureBase`](members.md#api-flash-display3d-textures-texturebase) | 1/1 | 1/1 |
| [`flash.display3D.textures.VideoTexture`](members.md#api-flash-display3d-textures-videotexture) | 4/4 | 4/4 |

<a id="api-flash-errors"></a>

### flash.errors · 8

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.errors.DRMManagerError`](members.md#api-flash-errors-drmmanagererror) | 2/2 | 2/2 |
| [`flash.errors.EOFError`](members.md#api-flash-errors-eoferror) | — | — |
| [`flash.errors.IOError`](members.md#api-flash-errors-ioerror) | — | — |
| [`flash.errors.IllegalOperationError`](members.md#api-flash-errors-illegaloperationerror) | — | — |
| [`flash.errors.InvalidSWFError`](members.md#api-flash-errors-invalidswferror) | — | — |
| [`flash.errors.MemoryError`](members.md#api-flash-errors-memoryerror) | — | — |
| [`flash.errors.ScriptTimeoutError`](members.md#api-flash-errors-scripttimeouterror) | — | — |
| [`flash.errors.StackOverflowError`](members.md#api-flash-errors-stackoverflowerror) | — | — |

<a id="api-flash-events"></a>

### flash.events · 67

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.events.AVDictionaryDataEvent`](members.md#api-flash-events-avdictionarydataevent) | 3/3 | 3/3 |
| [`flash.events.AVHTTPStatusEvent`](members.md#api-flash-events-avhttpstatusevent) | 6/6 | 6/6 |
| [`flash.events.AVLoadInfoEvent`](members.md#api-flash-events-avloadinfoevent) | 2/2 | 2/2 |
| [`flash.events.AVManifestLoadEvent`](members.md#api-flash-events-avmanifestloadevent) | 5/5 | 5/5 |
| [`flash.events.AVPauseAtPeriodEndEvent`](members.md#api-flash-events-avpauseatperiodendevent) | 2/2 | 2/2 |
| [`flash.events.AVPlayStateEvent`](members.md#api-flash-events-avplaystateevent) | 2/2 | 2/2 |
| [`flash.events.AVStatusEvent`](members.md#api-flash-events-avstatusevent) | 20/20 | 20/20 |
| [`flash.events.AVStreamSwitchEvent`](members.md#api-flash-events-avstreamswitchevent) | 8/8 | 8/8 |
| [`flash.events.AccelerometerEvent`](members.md#api-flash-events-accelerometerevent) | 7/7 | 7/7 |
| [`flash.events.ActivityEvent`](members.md#api-flash-events-activityevent) | 4/4 | 4/4 |
| [`flash.events.AsyncErrorEvent`](members.md#api-flash-events-asyncerrorevent) | 4/4 | 4/4 |
| [`flash.events.AudioOutputChangeEvent`](members.md#api-flash-events-audiooutputchangeevent) | 2/2 | 2/2 |
| [`flash.events.ContextMenuEvent`](members.md#api-flash-events-contextmenuevent) | 7/7 | 7/7 |
| [`flash.events.DRMAuthenticateEvent`](members.md#api-flash-events-drmauthenticateevent) | 11/11 | 0/11 |
| [`flash.events.DRMAuthenticationCompleteEvent`](members.md#api-flash-events-drmauthenticationcompleteevent) | 5/5 | 5/5 |
| [`flash.events.DRMAuthenticationErrorEvent`](members.md#api-flash-events-drmauthenticationerrorevent) | 5/5 | 5/5 |
| [`flash.events.DRMDeviceGroupErrorEvent`](members.md#api-flash-events-drmdevicegrouperrorevent) | 8/8 | 8/8 |
| [`flash.events.DRMDeviceGroupEvent`](members.md#api-flash-events-drmdevicegroupevent) | 5/5 | 5/5 |
| [`flash.events.DRMErrorEvent`](members.md#api-flash-events-drmerrorevent) | 8/8 | 8/8 |
| [`flash.events.DRMLicenseRequestEvent`](members.md#api-flash-events-drmlicenserequestevent) | 3/3 | 3/3 |
| [`flash.events.DRMMetadataEvent`](members.md#api-flash-events-drmmetadataevent) | 3/3 | 3/3 |
| [`flash.events.DRMReturnVoucherCompleteEvent`](members.md#api-flash-events-drmreturnvouchercompleteevent) | 6/6 | 6/6 |
| [`flash.events.DRMReturnVoucherErrorEvent`](members.md#api-flash-events-drmreturnvouchererrorevent) | 6/6 | 6/6 |
| [`flash.events.DRMStatusEvent`](members.md#api-flash-events-drmstatusevent) | 6/6 | 6/6 |
| [`flash.events.DataEvent`](members.md#api-flash-events-dataevent) | 5/5 | 5/5 |
| [`flash.events.ErrorEvent`](members.md#api-flash-events-errorevent) | 4/4 | 4/4 |
| [`flash.events.Event`](members.md#api-flash-events-event) | 56/56 | 55/56 |
| [`flash.events.EventDispatcher`](members.md#api-flash-events-eventdispatcher) | 6/6 | 6/6 |
| [`flash.events.EventPhase`](members.md#api-flash-events-eventphase) | 3/3 | 3/3 |
| [`flash.events.FocusEvent`](members.md#api-flash-events-focusevent) | 10/10 | 10/10 |
| [`flash.events.FullScreenEvent`](members.md#api-flash-events-fullscreenevent) | 6/6 | 6/6 |
| [`flash.events.GameInputEvent`](members.md#api-flash-events-gameinputevent) | 4/4 | 4/4 |
| [`flash.events.GeolocationEvent`](members.md#api-flash-events-geolocationevent) | 11/11 | 0/11 |
| [`flash.events.GestureEvent`](members.md#api-flash-events-gestureevent) | 12/12 | 12/12 |
| [`flash.events.GesturePhase`](members.md#api-flash-events-gesturephase) | 4/4 | 4/4 |
| [`flash.events.HTTPStatusEvent`](members.md#api-flash-events-httpstatusevent) | 8/8 | 5/8 |
| [`flash.events.IEventDispatcher`](members.md#api-flash-events-ieventdispatcher) | 5/6 | 5/6 |
| [`flash.events.IMEEvent`](members.md#api-flash-events-imeevent) | 5/5 | 5/5 |
| [`flash.events.IOErrorEvent`](members.md#api-flash-events-ioerrorevent) | 6/6 | 6/6 |
| [`flash.events.KeyboardEvent`](members.md#api-flash-events-keyboardevent) | 11/11 | 11/11 |
| [`flash.events.MouseEvent`](members.md#api-flash-events-mouseevent) | 34/34 | 34/34 |
| [`flash.events.NetDataEvent`](members.md#api-flash-events-netdataevent) | 5/5 | 5/5 |
| [`flash.events.NetFilterEvent`](members.md#api-flash-events-netfilterevent) | 4/4 | 4/4 |
| [`flash.events.NetMonitorEvent`](members.md#api-flash-events-netmonitorevent) | 4/4 | 4/4 |
| [`flash.events.NetStatusEvent`](members.md#api-flash-events-netstatusevent) | 4/4 | 4/4 |
| [`flash.events.OutputProgressEvent`](members.md#api-flash-events-outputprogressevent) | 5/5 | 5/5 |
| [`flash.events.PressAndTapGestureEvent`](members.md#api-flash-events-pressandtapgestureevent) | 7/7 | 7/7 |
| [`flash.events.ProgressEvent`](members.md#api-flash-events-progressevent) | 6/6 | 6/6 |
| [`flash.events.SampleDataEvent`](members.md#api-flash-events-sampledataevent) | 5/5 | 5/5 |
| [`flash.events.SecurityErrorEvent`](members.md#api-flash-events-securityerrorevent) | 3/3 | 3/3 |
| [`flash.events.ShaderEvent`](members.md#api-flash-events-shaderevent) | 6/6 | 6/6 |
| [`flash.events.SoftKeyboardEvent`](members.md#api-flash-events-softkeyboardevent) | 7/7 | 7/7 |
| [`flash.events.SoftKeyboardTrigger`](members.md#api-flash-events-softkeyboardtrigger) | 2/2 | 2/2 |
| [`flash.events.StageVideoAvailabilityEvent`](members.md#api-flash-events-stagevideoavailabilityevent) | 4/4 | 4/4 |
| [`flash.events.StageVideoEvent`](members.md#api-flash-events-stagevideoevent) | 7/7 | 7/7 |
| [`flash.events.StatusEvent`](members.md#api-flash-events-statusevent) | 5/5 | 5/5 |
| [`flash.events.SyncEvent`](members.md#api-flash-events-syncevent) | 4/4 | 4/4 |
| [`flash.events.TextEvent`](members.md#api-flash-events-textevent) | 5/5 | 5/5 |
| [`flash.events.ThrottleEvent`](members.md#api-flash-events-throttleevent) | 5/5 | 5/5 |
| [`flash.events.ThrottleType`](members.md#api-flash-events-throttletype) | 3/3 | 3/3 |
| [`flash.events.TimerEvent`](members.md#api-flash-events-timerevent) | 5/5 | 5/5 |
| [`flash.events.TouchEvent`](members.md#api-flash-events-touchevent) | 32/32 | 32/32 |
| [`flash.events.TransformGestureEvent`](members.md#api-flash-events-transformgestureevent) | 13/13 | 12/13 |
| [`flash.events.UncaughtErrorEvent`](members.md#api-flash-events-uncaughterrorevent) | 4/4 | 4/4 |
| [`flash.events.UncaughtErrorEvents`](members.md#api-flash-events-uncaughterrorevents) | — | — |
| [`flash.events.VideoEvent`](members.md#api-flash-events-videoevent) | 6/6 | 6/6 |
| [`flash.events.VideoTextureEvent`](members.md#api-flash-events-videotextureevent) | 4/4 | 4/4 |

<a id="api-flash-external"></a>

### flash.external · 1

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.external.ExternalInterface`](members.md#api-flash-external-externalinterface) | 5/5 | 5/5 |

<a id="api-flash-filters"></a>

### flash.filters · 14

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.filters.BevelFilter`](members.md#api-flash-filters-bevelfilter) | 13/13 | 13/13 |
| [`flash.filters.BitmapFilter`](members.md#api-flash-filters-bitmapfilter) | 1/1 | 1/1 |
| [`flash.filters.BitmapFilterQuality`](members.md#api-flash-filters-bitmapfilterquality) | 3/3 | 3/3 |
| [`flash.filters.BitmapFilterType`](members.md#api-flash-filters-bitmapfiltertype) | 3/3 | 3/3 |
| [`flash.filters.BlurFilter`](members.md#api-flash-filters-blurfilter) | 4/4 | 4/4 |
| [`flash.filters.ColorMatrixFilter`](members.md#api-flash-filters-colormatrixfilter) | 2/2 | 2/2 |
| [`flash.filters.ConvolutionFilter`](members.md#api-flash-filters-convolutionfilter) | 10/10 | 10/10 |
| [`flash.filters.DisplacementMapFilter`](members.md#api-flash-filters-displacementmapfilter) | 10/10 | 10/10 |
| [`flash.filters.DisplacementMapFilterMode`](members.md#api-flash-filters-displacementmapfiltermode) | 4/4 | 4/4 |
| [`flash.filters.DropShadowFilter`](members.md#api-flash-filters-dropshadowfilter) | 12/12 | 12/12 |
| [`flash.filters.GlowFilter`](members.md#api-flash-filters-glowfilter) | 9/9 | 9/9 |
| [`flash.filters.GradientBevelFilter`](members.md#api-flash-filters-gradientbevelfilter) | 12/12 | 12/12 |
| [`flash.filters.GradientGlowFilter`](members.md#api-flash-filters-gradientglowfilter) | 12/12 | 12/12 |
| [`flash.filters.ShaderFilter`](members.md#api-flash-filters-shaderfilter) | 5/5 | 5/5 |

<a id="api-flash-geom"></a>

### flash.geom · 10

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.geom.ColorTransform`](members.md#api-flash-geom-colortransform) | 11/11 | 11/11 |
| [`flash.geom.Matrix`](members.md#api-flash-geom-matrix) | 24/24 | 24/24 |
| [`flash.geom.Matrix3D`](members.md#api-flash-geom-matrix3d) | 31/31 | 31/31 |
| [`flash.geom.Orientation3D`](members.md#api-flash-geom-orientation3d) | 3/3 | 3/3 |
| [`flash.geom.PerspectiveProjection`](members.md#api-flash-geom-perspectiveprojection) | 4/4 | 4/4 |
| [`flash.geom.Point`](members.md#api-flash-geom-point) | 15/15 | 15/15 |
| [`flash.geom.Rectangle`](members.md#api-flash-geom-rectangle) | 28/28 | 28/28 |
| [`flash.geom.Transform`](members.md#api-flash-geom-transform) | 8/8 | 8/8 |
| [`flash.geom.Utils3D`](members.md#api-flash-geom-utils3d) | 3/3 | 3/3 |
| [`flash.geom.Vector3D`](members.md#api-flash-geom-vector3d) | 27/27 | 27/27 |

<a id="api-flash-globalization"></a>

### flash.globalization · 14

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.globalization.Collator`](members.md#api-flash-globalization-collator) | 12/12 | 12/12 |
| [`flash.globalization.CollatorMode`](members.md#api-flash-globalization-collatormode) | 2/2 | 2/2 |
| [`flash.globalization.CurrencyFormatter`](members.md#api-flash-globalization-currencyformatter) | 21/21 | 21/21 |
| [`flash.globalization.CurrencyParseResult`](members.md#api-flash-globalization-currencyparseresult) | 2/2 | 2/2 |
| [`flash.globalization.DateTimeFormatter`](members.md#api-flash-globalization-datetimeformatter) | 14/14 | 14/14 |
| [`flash.globalization.DateTimeNameContext`](members.md#api-flash-globalization-datetimenamecontext) | 2/2 | 2/2 |
| [`flash.globalization.DateTimeNameStyle`](members.md#api-flash-globalization-datetimenamestyle) | 3/3 | 3/3 |
| [`flash.globalization.DateTimeStyle`](members.md#api-flash-globalization-datetimestyle) | 5/5 | 5/5 |
| [`flash.globalization.LastOperationStatus`](members.md#api-flash-globalization-lastoperationstatus) | 17/17 | 17/17 |
| [`flash.globalization.LocaleID`](members.md#api-flash-globalization-localeid) | 10/10 | 10/10 |
| [`flash.globalization.NationalDigitsType`](members.md#api-flash-globalization-nationaldigitstype) | 32/32 | 32/32 |
| [`flash.globalization.NumberFormatter`](members.md#api-flash-globalization-numberformatter) | 19/19 | 19/19 |
| [`flash.globalization.NumberParseResult`](members.md#api-flash-globalization-numberparseresult) | 3/3 | 3/3 |
| [`flash.globalization.StringTools`](members.md#api-flash-globalization-stringtools) | 6/6 | 6/6 |

<a id="api-flash-media"></a>

### flash.media · 41

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.media.AVABRParameters`](members.md#api-flash-media-avabrparameters) | 7/7 | 7/7 |
| [`flash.media.AVABRProfileInfo`](members.md#api-flash-media-avabrprofileinfo) | 3/3 | 3/3 |
| [`flash.media.AVCaptionStyle`](members.md#api-flash-media-avcaptionstyle) | 50/50 | 50/50 |
| [`flash.media.AVCuePoint`](members.md#api-flash-media-avcuepoint) | 2/2 | 2/2 |
| [`flash.media.AVInsertionResult`](members.md#api-flash-media-avinsertionresult) | 2/2 | 2/2 |
| [`flash.media.AVNetworkingParams`](members.md#api-flash-media-avnetworkingparams) | 5/5 | 5/5 |
| [`flash.media.AVPeriodInfo`](members.md#api-flash-media-avperiodinfo) | 10/10 | 10/10 |
| [`flash.media.AVPlayState`](members.md#api-flash-media-avplaystate) | 10/10 | 10/10 |
| [`flash.media.AVResult`](members.md#api-flash-media-avresult) | 102/102 | 102/102 |
| [`flash.media.AVSegmentedSource`](members.md#api-flash-media-avsegmentedsource) | 50/50 | 50/50 |
| [`flash.media.AVSource`](members.md#api-flash-media-avsource) | 1/1 | 1/1 |
| [`flash.media.AVStream`](members.md#api-flash-media-avstream) | 32/32 | 32/32 |
| [`flash.media.AVTagData`](members.md#api-flash-media-avtagdata) | 2/2 | 2/2 |
| [`flash.media.AVTimeline`](members.md#api-flash-media-avtimeline) | 8/8 | 8/8 |
| [`flash.media.AVTrackInfo`](members.md#api-flash-media-avtrackinfo) | 11/11 | 11/11 |
| [`flash.media.AVURLLoader`](members.md#api-flash-media-avurlloader) | 5/5 | 5/5 |
| [`flash.media.AVURLStream`](members.md#api-flash-media-avurlstream) | 2/2 | 2/2 |
| [`flash.media.AudioDecoder`](members.md#api-flash-media-audiodecoder) | 6/6 | 6/6 |
| [`flash.media.AudioDeviceManager`](members.md#api-flash-media-audiodevicemanager) | 4/4 | 4/4 |
| [`flash.media.AudioOutputChangeReason`](members.md#api-flash-media-audiooutputchangereason) | 2/2 | 2/2 |
| [`flash.media.Camera`](members.md#api-flash-media-camera) | 27/27 | 26/27 |
| [`flash.media.H264Level`](members.md#api-flash-media-h264level) | 16/16 | 16/16 |
| [`flash.media.H264Profile`](members.md#api-flash-media-h264profile) | 2/2 | 2/2 |
| [`flash.media.H264VideoStreamSettings`](members.md#api-flash-media-h264videostreamsettings) | 4/4 | 4/4 |
| [`flash.media.ID3Info`](members.md#api-flash-media-id3info) | 7/7 | 7/7 |
| [`flash.media.Microphone`](members.md#api-flash-media-microphone) | 23/23 | 23/23 |
| [`flash.media.MicrophoneEnhancedMode`](members.md#api-flash-media-microphoneenhancedmode) | 5/5 | 5/5 |
| [`flash.media.MicrophoneEnhancedOptions`](members.md#api-flash-media-microphoneenhancedoptions) | 5/5 | 5/5 |
| [`flash.media.Sound`](members.md#api-flash-media-sound) | 13/13 | 13/13 |
| [`flash.media.SoundChannel`](members.md#api-flash-media-soundchannel) | 5/5 | 5/5 |
| [`flash.media.SoundCodec`](members.md#api-flash-media-soundcodec) | 4/4 | 4/4 |
| [`flash.media.SoundLoaderContext`](members.md#api-flash-media-soundloadercontext) | 2/2 | 2/2 |
| [`flash.media.SoundMixer`](members.md#api-flash-media-soundmixer) | 7/7 | 5/7 |
| [`flash.media.SoundTransform`](members.md#api-flash-media-soundtransform) | 6/6 | 6/6 |
| [`flash.media.StageVideo`](members.md#api-flash-media-stagevideo) | 10/10 | 10/10 |
| [`flash.media.StageVideoAvailability`](members.md#api-flash-media-stagevideoavailability) | 2/2 | 2/2 |
| [`flash.media.StageVideoAvailabilityReason`](members.md#api-flash-media-stagevideoavailabilityreason) | 5/5 | 5/5 |
| [`flash.media.Video`](members.md#api-flash-media-video) | 7/7 | 7/7 |
| [`flash.media.VideoCodec`](members.md#api-flash-media-videocodec) | 3/3 | 3/3 |
| [`flash.media.VideoStatus`](members.md#api-flash-media-videostatus) | 3/3 | 3/3 |
| [`flash.media.VideoStreamSettings`](members.md#api-flash-media-videostreamsettings) | 10/10 | 10/10 |

<a id="api-flash-net"></a>

### flash.net · 35

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.net.FileFilter`](members.md#api-flash-net-filefilter) | 3/3 | 3/3 |
| [`flash.net.FileReference`](members.md#api-flash-net-filereference) | 13/13 | 13/13 |
| [`flash.net.FileReferenceList`](members.md#api-flash-net-filereferencelist) | 2/2 | 2/2 |
| [`flash.net.GroupSpecifier`](members.md#api-flash-net-groupspecifier) | 22/22 | 22/22 |
| [`flash.net.IDynamicPropertyOutput`](members.md#api-flash-net-idynamicpropertyoutput) | 1/2 | 1/2 |
| [`flash.net.IDynamicPropertyWriter`](members.md#api-flash-net-idynamicpropertywriter) | 1/2 | 1/2 |
| [`flash.net.LocalConnection`](members.md#api-flash-net-localconnection) | 9/9 | 9/9 |
| [`flash.net.NetConnection`](members.md#api-flash-net-netconnection) | 19/19 | 19/19 |
| [`flash.net.NetGroup`](members.md#api-flash-net-netgroup) | 21/21 | 21/21 |
| [`flash.net.NetGroupInfo`](members.md#api-flash-net-netgroupinfo) | 9/9 | 9/9 |
| [`flash.net.NetGroupReceiveMode`](members.md#api-flash-net-netgroupreceivemode) | 2/2 | 2/2 |
| [`flash.net.NetGroupReplicationStrategy`](members.md#api-flash-net-netgroupreplicationstrategy) | 2/2 | 2/2 |
| [`flash.net.NetGroupSendMode`](members.md#api-flash-net-netgroupsendmode) | 2/2 | 2/2 |
| [`flash.net.NetGroupSendResult`](members.md#api-flash-net-netgroupsendresult) | 3/3 | 3/3 |
| [`flash.net.NetMonitor`](members.md#api-flash-net-netmonitor) | 1/1 | 1/1 |
| [`flash.net.NetStream`](members.md#api-flash-net-netstream) | 62/62 | 62/62 |
| [`flash.net.NetStreamAppendBytesAction`](members.md#api-flash-net-netstreamappendbytesaction) | 3/3 | 3/3 |
| [`flash.net.NetStreamInfo`](members.md#api-flash-net-netstreaminfo) | 26/26 | 26/26 |
| [`flash.net.NetStreamMulticastInfo`](members.md#api-flash-net-netstreammulticastinfo) | 20/20 | 20/20 |
| [`flash.net.NetStreamPlayOptions`](members.md#api-flash-net-netstreamplayoptions) | 6/6 | 6/6 |
| [`flash.net.NetStreamPlayTransitions`](members.md#api-flash-net-netstreamplaytransitions) | 7/7 | 7/7 |
| [`flash.net.ObjectEncoding`](members.md#api-flash-net-objectencoding) | 4/4 | 4/4 |
| [`flash.net.Responder`](members.md#api-flash-net-responder) | — | — |
| [`flash.net.SecureSocket`](members.md#api-flash-net-securesocket) | 5/5 | 5/5 |
| [`flash.net.SharedObject`](members.md#api-flash-net-sharedobject) | 18/18 | 17/18 |
| [`flash.net.SharedObjectFlushStatus`](members.md#api-flash-net-sharedobjectflushstatus) | 2/2 | 2/2 |
| [`flash.net.Socket`](members.md#api-flash-net-socket) | 35/35 | 35/35 |
| [`flash.net.URLLoader`](members.md#api-flash-net-urlloader) | 7/7 | 7/7 |
| [`flash.net.URLLoaderDataFormat`](members.md#api-flash-net-urlloaderdataformat) | 3/3 | 3/3 |
| [`flash.net.URLRequest`](members.md#api-flash-net-urlrequest) | 7/7 | 7/7 |
| [`flash.net.URLRequestHeader`](members.md#api-flash-net-urlrequestheader) | 2/2 | 2/2 |
| [`flash.net.URLRequestMethod`](members.md#api-flash-net-urlrequestmethod) | 6/6 | 6/6 |
| [`flash.net.URLStream`](members.md#api-flash-net-urlstream) | 24/24 | 24/24 |
| [`flash.net.URLVariables`](members.md#api-flash-net-urlvariables) | 2/2 | 2/2 |
| [`flash.net.XMLSocket`](members.md#api-flash-net-xmlsocket) | 5/5 | 5/5 |

<a id="api-flash-net-drm"></a>

### flash.net.drm · 9

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.net.drm.AddToDeviceGroupSetting`](members.md#api-flash-net-drm-addtodevicegroupsetting) | 3/3 | 3/3 |
| [`flash.net.drm.AuthenticationMethod`](members.md#api-flash-net-drm-authenticationmethod) | 2/2 | 2/2 |
| [`flash.net.drm.DRMContentData`](members.md#api-flash-net-drm-drmcontentdata) | 5/5 | 5/5 |
| [`flash.net.drm.DRMDeviceGroup`](members.md#api-flash-net-drm-drmdevicegroup) | 4/4 | 4/4 |
| [`flash.net.drm.DRMManager`](members.md#api-flash-net-drm-drmmanager) | 12/12 | 12/12 |
| [`flash.net.drm.DRMPlaybackTimeWindow`](members.md#api-flash-net-drm-drmplaybacktimewindow) | 3/3 | 3/3 |
| [`flash.net.drm.DRMVoucher`](members.md#api-flash-net-drm-drmvoucher) | 10/10 | 10/10 |
| [`flash.net.drm.LoadVoucherSetting`](members.md#api-flash-net-drm-loadvouchersetting) | 3/3 | 3/3 |
| [`flash.net.drm.VoucherAccessInfo`](members.md#api-flash-net-drm-voucheraccessinfo) | 5/5 | 5/5 |

<a id="api-flash-printing"></a>

### flash.printing · 3

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.printing.PrintJob`](members.md#api-flash-printing-printjob) | 9/9 | 9/9 |
| [`flash.printing.PrintJobOptions`](members.md#api-flash-printing-printjoboptions) | 1/1 | 1/1 |
| [`flash.printing.PrintJobOrientation`](members.md#api-flash-printing-printjoborientation) | 2/2 | 2/2 |

<a id="api-flash-profiler"></a>

### flash.profiler · 1

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.profiler.Telemetry`](members.md#api-flash-profiler-telemetry) | 6/6 | 6/6 |

<a id="api-flash-sampler"></a>

### flash.sampler · 4

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.sampler.DeleteObjectSample`](members.md#api-flash-sampler-deleteobjectsample) | 2/2 | 2/2 |
| [`flash.sampler.NewObjectSample`](members.md#api-flash-sampler-newobjectsample) | 4/4 | 4/4 |
| [`flash.sampler.Sample`](members.md#api-flash-sampler-sample) | 2/2 | 2/2 |
| [`flash.sampler.StackFrame`](members.md#api-flash-sampler-stackframe) | 5/5 | 5/5 |

<a id="api-flash-security"></a>

### flash.security · 3

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.security.CertificateStatus`](members.md#api-flash-security-certificatestatus) | 9/9 | 9/9 |
| [`flash.security.X500DistinguishedName`](members.md#api-flash-security-x500distinguishedname) | 7/7 | 7/7 |
| [`flash.security.X509Certificate`](members.md#api-flash-security-x509certificate) | 13/13 | 13/13 |

<a id="api-flash-sensors"></a>

### flash.sensors · 2

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.sensors.Accelerometer`](members.md#api-flash-sensors-accelerometer) | 3/3 | 3/3 |
| [`flash.sensors.Geolocation`](members.md#api-flash-sensors-geolocation) | 3/3 | 0/3 |

<a id="api-flash-system"></a>

### flash.system · 23

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.system.ApplicationDomain`](members.md#api-flash-system-applicationdomain) | 7/7 | 7/7 |
| [`flash.system.ApplicationInstaller`](members.md#api-flash-system-applicationinstaller) | 4/4 | 4/4 |
| [`flash.system.ApplicationInstallerMode`](members.md#api-flash-system-applicationinstallermode) | 3/3 | 3/3 |
| [`flash.system.AuthorizedFeatures`](members.md#api-flash-system-authorizedfeatures) | 7/7 | 7/7 |
| [`flash.system.AuthorizedFeaturesLoader`](members.md#api-flash-system-authorizedfeaturesloader) | 3/3 | 3/3 |
| [`flash.system.Capabilities`](members.md#api-flash-system-capabilities) | 36/36 | 36/36 |
| [`flash.system.IME`](members.md#api-flash-system-ime) | 7/7 | 7/7 |
| [`flash.system.IMEConversionMode`](members.md#api-flash-system-imeconversionmode) | 8/8 | 8/8 |
| [`flash.system.ImageDecodingPolicy`](members.md#api-flash-system-imagedecodingpolicy) | 2/2 | 2/2 |
| [`flash.system.JPEGLoaderContext`](members.md#api-flash-system-jpegloadercontext) | 1/1 | 1/1 |
| [`flash.system.LoaderContext`](members.md#api-flash-system-loadercontext) | 8/8 | 7/8 |
| [`flash.system.MessageChannel`](members.md#api-flash-system-messagechannel) | 8/8 | 8/8 |
| [`flash.system.MessageChannelState`](members.md#api-flash-system-messagechannelstate) | 3/3 | 3/3 |
| [`flash.system.Security`](members.md#api-flash-system-security) | 13/13 | 12/13 |
| [`flash.system.SecurityDomain`](members.md#api-flash-system-securitydomain) | 2/2 | 2/2 |
| [`flash.system.SecurityPanel`](members.md#api-flash-system-securitypanel) | 7/7 | 7/7 |
| [`flash.system.System`](members.md#api-flash-system-system) | 15/15 | 15/15 |
| [`flash.system.SystemUpdater`](members.md#api-flash-system-systemupdater) | 2/2 | 2/2 |
| [`flash.system.SystemUpdaterType`](members.md#api-flash-system-systemupdatertype) | 2/2 | 2/2 |
| [`flash.system.TouchscreenType`](members.md#api-flash-system-touchscreentype) | 3/3 | 3/3 |
| [`flash.system.Worker`](members.md#api-flash-system-worker) | 11/11 | 11/11 |
| [`flash.system.WorkerDomain`](members.md#api-flash-system-workerdomain) | 4/4 | 4/4 |
| [`flash.system.WorkerState`](members.md#api-flash-system-workerstate) | 3/3 | 3/3 |

<a id="api-flash-text"></a>

### flash.text · 22

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.text.AntiAliasType`](members.md#api-flash-text-antialiastype) | 2/2 | 2/2 |
| [`flash.text.CSMSettings`](members.md#api-flash-text-csmsettings) | 3/3 | 3/3 |
| [`flash.text.Font`](members.md#api-flash-text-font) | 6/6 | 6/6 |
| [`flash.text.FontStyle`](members.md#api-flash-text-fontstyle) | 4/4 | 4/4 |
| [`flash.text.FontType`](members.md#api-flash-text-fonttype) | 3/3 | 3/3 |
| [`flash.text.GridFitType`](members.md#api-flash-text-gridfittype) | 3/3 | 3/3 |
| [`flash.text.StaticText`](members.md#api-flash-text-statictext) | 1/1 | 1/1 |
| [`flash.text.StyleSheet`](members.md#api-flash-text-stylesheet) | 6/6 | 6/6 |
| [`flash.text.TextColorType`](members.md#api-flash-text-textcolortype) | 2/2 | 2/2 |
| [`flash.text.TextDisplayMode`](members.md#api-flash-text-textdisplaymode) | 3/3 | 3/3 |
| [`flash.text.TextExtent`](members.md#api-flash-text-textextent) | 6/6 | 6/6 |
| [`flash.text.TextField`](members.md#api-flash-text-textfield) | 62/62 | 62/62 |
| [`flash.text.TextFieldAutoSize`](members.md#api-flash-text-textfieldautosize) | 4/4 | 4/4 |
| [`flash.text.TextFieldType`](members.md#api-flash-text-textfieldtype) | 2/2 | 2/2 |
| [`flash.text.TextFormat`](members.md#api-flash-text-textformat) | 19/19 | 19/19 |
| [`flash.text.TextFormatAlign`](members.md#api-flash-text-textformatalign) | 6/6 | 6/6 |
| [`flash.text.TextFormatDisplay`](members.md#api-flash-text-textformatdisplay) | 2/2 | 2/2 |
| [`flash.text.TextInteractionMode`](members.md#api-flash-text-textinteractionmode) | 2/2 | 2/2 |
| [`flash.text.TextLineMetrics`](members.md#api-flash-text-textlinemetrics) | 6/6 | 6/6 |
| [`flash.text.TextRenderer`](members.md#api-flash-text-textrenderer) | 4/4 | 4/4 |
| [`flash.text.TextRun`](members.md#api-flash-text-textrun) | 3/3 | 3/3 |
| [`flash.text.TextSnapshot`](members.md#api-flash-text-textsnapshot) | 9/9 | 9/9 |

<a id="api-flash-text-engine"></a>

### flash.text.engine · 32

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.text.engine.BreakOpportunity`](members.md#api-flash-text-engine-breakopportunity) | 4/4 | 4/4 |
| [`flash.text.engine.CFFHinting`](members.md#api-flash-text-engine-cffhinting) | 2/2 | 2/2 |
| [`flash.text.engine.ContentElement`](members.md#api-flash-text-engine-contentelement) | 10/10 | 10/10 |
| [`flash.text.engine.DigitCase`](members.md#api-flash-text-engine-digitcase) | 3/3 | 3/3 |
| [`flash.text.engine.DigitWidth`](members.md#api-flash-text-engine-digitwidth) | 3/3 | 3/3 |
| [`flash.text.engine.EastAsianJustifier`](members.md#api-flash-text-engine-eastasianjustifier) | 3/3 | 3/3 |
| [`flash.text.engine.ElementFormat`](members.md#api-flash-text-engine-elementformat) | 20/20 | 20/20 |
| [`flash.text.engine.FontDescription`](members.md#api-flash-text-engine-fontdescription) | 10/10 | 10/10 |
| [`flash.text.engine.FontLookup`](members.md#api-flash-text-engine-fontlookup) | 2/2 | 2/2 |
| [`flash.text.engine.FontMetrics`](members.md#api-flash-text-engine-fontmetrics) | 10/10 | 10/10 |
| [`flash.text.engine.FontPosture`](members.md#api-flash-text-engine-fontposture) | 2/2 | 2/2 |
| [`flash.text.engine.FontWeight`](members.md#api-flash-text-engine-fontweight) | 2/2 | 2/2 |
| [`flash.text.engine.GraphicElement`](members.md#api-flash-text-engine-graphicelement) | 3/3 | 3/3 |
| [`flash.text.engine.GroupElement`](members.md#api-flash-text-engine-groupelement) | 10/10 | 10/10 |
| [`flash.text.engine.JustificationStyle`](members.md#api-flash-text-engine-justificationstyle) | 3/3 | 3/3 |
| [`flash.text.engine.Kerning`](members.md#api-flash-text-engine-kerning) | 3/3 | 3/3 |
| [`flash.text.engine.LigatureLevel`](members.md#api-flash-text-engine-ligaturelevel) | 5/5 | 5/5 |
| [`flash.text.engine.LineJustification`](members.md#api-flash-text-engine-linejustification) | 4/4 | 4/4 |
| [`flash.text.engine.RenderingMode`](members.md#api-flash-text-engine-renderingmode) | 2/2 | 2/2 |
| [`flash.text.engine.SpaceJustifier`](members.md#api-flash-text-engine-spacejustifier) | 5/5 | 5/5 |
| [`flash.text.engine.TabAlignment`](members.md#api-flash-text-engine-tabalignment) | 4/4 | 4/4 |
| [`flash.text.engine.TabStop`](members.md#api-flash-text-engine-tabstop) | 3/3 | 3/3 |
| [`flash.text.engine.TextBaseline`](members.md#api-flash-text-engine-textbaseline) | 7/7 | 7/7 |
| [`flash.text.engine.TextBlock`](members.md#api-flash-text-engine-textblock) | 24/24 | 24/24 |
| [`flash.text.engine.TextElement`](members.md#api-flash-text-engine-textelement) | 2/2 | 2/2 |
| [`flash.text.engine.TextJustifier`](members.md#api-flash-text-engine-textjustifier) | 4/4 | 4/4 |
| [`flash.text.engine.TextLine`](members.md#api-flash-text-engine-textline) | 40/40 | 40/40 |
| [`flash.text.engine.TextLineCreationResult`](members.md#api-flash-text-engine-textlinecreationresult) | 4/4 | 4/4 |
| [`flash.text.engine.TextLineMirrorRegion`](members.md#api-flash-text-engine-textlinemirrorregion) | 6/6 | 6/6 |
| [`flash.text.engine.TextLineValidity`](members.md#api-flash-text-engine-textlinevalidity) | 4/4 | 4/4 |
| [`flash.text.engine.TextRotation`](members.md#api-flash-text-engine-textrotation) | 5/5 | 5/5 |
| [`flash.text.engine.TypographicCase`](members.md#api-flash-text-engine-typographiccase) | 7/7 | 7/7 |

<a id="api-flash-text-ime"></a>

### flash.text.ime · 2

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.text.ime.CompositionAttributeRange`](members.md#api-flash-text-ime-compositionattributerange) | 4/4 | 4/4 |
| [`flash.text.ime.IIMEClient`](members.md#api-flash-text-ime-iimeclient) | 10/11 | 10/11 |

<a id="api-flash-trace"></a>

### flash.trace · 1

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.trace.Trace`](members.md#api-flash-trace-trace) | 11/11 | 11/11 |

<a id="api-flash-ui"></a>

### flash.ui · 15

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.ui.ContextMenu`](members.md#api-flash-ui-contextmenu) | 8/8 | 8/8 |
| [`flash.ui.ContextMenuBuiltInItems`](members.md#api-flash-ui-contextmenubuiltinitems) | 9/9 | 9/9 |
| [`flash.ui.ContextMenuClipboardItems`](members.md#api-flash-ui-contextmenuclipboarditems) | 6/6 | 6/6 |
| [`flash.ui.ContextMenuItem`](members.md#api-flash-ui-contextmenuitem) | 4/4 | 4/4 |
| [`flash.ui.GameInput`](members.md#api-flash-ui-gameinput) | 3/3 | 3/3 |
| [`flash.ui.GameInputControl`](members.md#api-flash-ui-gameinputcontrol) | 5/5 | 5/5 |
| [`flash.ui.GameInputDevice`](members.md#api-flash-ui-gameinputdevice) | 10/10 | 10/10 |
| [`flash.ui.KeyLocation`](members.md#api-flash-ui-keylocation) | 5/5 | 4/5 |
| [`flash.ui.Keyboard`](members.md#api-flash-ui-keyboard) | 283/283 | 250/283 |
| [`flash.ui.KeyboardType`](members.md#api-flash-ui-keyboardtype) | 3/3 | 3/3 |
| [`flash.ui.Mouse`](members.md#api-flash-ui-mouse) | 7/7 | 7/7 |
| [`flash.ui.MouseCursor`](members.md#api-flash-ui-mousecursor) | 5/5 | 5/5 |
| [`flash.ui.MouseCursorData`](members.md#api-flash-ui-mousecursordata) | 3/3 | 3/3 |
| [`flash.ui.Multitouch`](members.md#api-flash-ui-multitouch) | 6/6 | 5/6 |
| [`flash.ui.MultitouchInputMode`](members.md#api-flash-ui-multitouchinputmode) | 3/3 | 3/3 |

<a id="api-flash-utils"></a>

### flash.utils · 9

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.utils.ByteArray`](members.md#api-flash-utils-bytearray) | 41/41 | 41/41 |
| [`flash.utils.CompressionAlgorithm`](members.md#api-flash-utils-compressionalgorithm) | 3/3 | 3/3 |
| [`flash.utils.Dictionary`](members.md#api-flash-utils-dictionary) | — | — |
| [`flash.utils.Endian`](members.md#api-flash-utils-endian) | 2/2 | 2/2 |
| [`flash.utils.IDataInput`](members.md#api-flash-utils-idatainput) | 17/18 | 17/18 |
| [`flash.utils.IDataOutput`](members.md#api-flash-utils-idataoutput) | 14/15 | 14/15 |
| [`flash.utils.IExternalizable`](members.md#api-flash-utils-iexternalizable) | 2/3 | 2/3 |
| [`flash.utils.Proxy`](members.md#api-flash-utils-proxy) | — | — |
| [`flash.utils.Timer`](members.md#api-flash-utils-timer) | 7/7 | 7/7 |

<a id="api-flash-xml"></a>

### flash.xml · 3

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`flash.xml.XMLDocument`](members.md#api-flash-xml-xmldocument) | 8/8 | 8/8 |
| [`flash.xml.XMLNode`](members.md#api-flash-xml-xmlnode) | 21/21 | 21/21 |
| [`flash.xml.XMLNodeType`](members.md#api-flash-xml-xmlnodetype) | 7/7 | 7/7 |

<a id="api---as3---vec"></a>

### __AS3__.vec · 1

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`__AS3__.vec.Vector`](members.md#api---as3---vec-vector) | — | — |

<a id="api-adobe-utils"></a>

### adobe.utils · 3

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`adobe.utils.CustomActions`](members.md#api-adobe-utils-customactions) | 4/4 | 4/4 |
| [`adobe.utils.ProductManager`](members.md#api-adobe-utils-productmanager) | 7/7 | 7/7 |
| [`adobe.utils.XMLUI`](members.md#api-adobe-utils-xmlui) | 4/4 | 4/4 |

<a id="api-com-adobe-tvsdk-mediacore"></a>

### com.adobe.tvsdk.mediacore · 48

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`com.adobe.tvsdk.mediacore.ABRControlParameters`](members.md#api-com-adobe-tvsdk-mediacore-abrcontrolparameters) | 16/16 | 16/16 |
| [`com.adobe.tvsdk.mediacore.AdPolicySelectorType`](members.md#api-com-adobe-tvsdk-mediacore-adpolicyselectortype) | 1/1 | 1/1 |
| [`com.adobe.tvsdk.mediacore.BillingMetricsConfiguration`](members.md#api-com-adobe-tvsdk-mediacore-billingmetricsconfiguration) | 9/9 | 9/9 |
| [`com.adobe.tvsdk.mediacore.BufferControlParameters`](members.md#api-com-adobe-tvsdk-mediacore-buffercontrolparameters) | 4/4 | 4/4 |
| [`com.adobe.tvsdk.mediacore.ContentFactory`](members.md#api-com-adobe-tvsdk-mediacore-contentfactory) | 4/5 | 4/5 |
| [`com.adobe.tvsdk.mediacore.CustomAdHandler`](members.md#api-com-adobe-tvsdk-mediacore-customadhandler) | 7/8 | 7/8 |
| [`com.adobe.tvsdk.mediacore.CustomAdHandlerClient`](members.md#api-com-adobe-tvsdk-mediacore-customadhandlerclient) | 7/7 | 7/7 |
| [`com.adobe.tvsdk.mediacore.CustomRangeMetadata`](members.md#api-com-adobe-tvsdk-mediacore-customrangemetadata) | 3/3 | 3/3 |
| [`com.adobe.tvsdk.mediacore.CustomRangeType`](members.md#api-com-adobe-tvsdk-mediacore-customrangetype) | 3/3 | 3/3 |
| [`com.adobe.tvsdk.mediacore.DRMAcquireLicenseListener`](members.md#api-com-adobe-tvsdk-mediacore-drmacquirelicenselistener) | 1/2 | 1/2 |
| [`com.adobe.tvsdk.mediacore.DRMAcquireLicenseSettings`](members.md#api-com-adobe-tvsdk-mediacore-drmacquirelicensesettings) | 3/3 | 3/3 |
| [`com.adobe.tvsdk.mediacore.DRMAuthenticateListener`](members.md#api-com-adobe-tvsdk-mediacore-drmauthenticatelistener) | 1/2 | 1/2 |
| [`com.adobe.tvsdk.mediacore.DRMAuthenticationMethod`](members.md#api-com-adobe-tvsdk-mediacore-drmauthenticationmethod) | 3/3 | 3/3 |
| [`com.adobe.tvsdk.mediacore.DRMErrorListener`](members.md#api-com-adobe-tvsdk-mediacore-drmerrorlistener) | 1/2 | 1/2 |
| [`com.adobe.tvsdk.mediacore.DRMLicense`](members.md#api-com-adobe-tvsdk-mediacore-drmlicense) | 10/10 | 10/10 |
| [`com.adobe.tvsdk.mediacore.DRMLicenseDomain`](members.md#api-com-adobe-tvsdk-mediacore-drmlicensedomain) | 4/4 | 4/4 |
| [`com.adobe.tvsdk.mediacore.DRMManager`](members.md#api-com-adobe-tvsdk-mediacore-drmmanager) | 15/15 | 15/15 |
| [`com.adobe.tvsdk.mediacore.DRMMetadata`](members.md#api-com-adobe-tvsdk-mediacore-drmmetadata) | 3/3 | 3/3 |
| [`com.adobe.tvsdk.mediacore.DRMOperationCompleteListener`](members.md#api-com-adobe-tvsdk-mediacore-drmoperationcompletelistener) | 1/2 | 1/2 |
| [`com.adobe.tvsdk.mediacore.DRMPlaybackTimeWindow`](members.md#api-com-adobe-tvsdk-mediacore-drmplaybacktimewindow) | 3/3 | 3/3 |
| [`com.adobe.tvsdk.mediacore.DRMPolicy`](members.md#api-com-adobe-tvsdk-mediacore-drmpolicy) | 4/4 | 4/4 |
| [`com.adobe.tvsdk.mediacore.DRMReturnLicenseListener`](members.md#api-com-adobe-tvsdk-mediacore-drmreturnlicenselistener) | 1/2 | 1/2 |
| [`com.adobe.tvsdk.mediacore.DRMWorkflowInitializationType`](members.md#api-com-adobe-tvsdk-mediacore-drmworkflowinitializationtype) | 3/3 | 3/3 |
| [`com.adobe.tvsdk.mediacore.ItemLoaderListener`](members.md#api-com-adobe-tvsdk-mediacore-itemloaderlistener) | 3/4 | 3/4 |
| [`com.adobe.tvsdk.mediacore.MediaPlayer`](members.md#api-com-adobe-tvsdk-mediacore-mediaplayer) | 41/41 | 41/41 |
| [`com.adobe.tvsdk.mediacore.MediaPlayerContext`](members.md#api-com-adobe-tvsdk-mediacore-mediaplayercontext) | 2/2 | 2/2 |
| [`com.adobe.tvsdk.mediacore.MediaPlayerItem`](members.md#api-com-adobe-tvsdk-mediacore-mediaplayeritem) | 23/23 | 23/23 |
| [`com.adobe.tvsdk.mediacore.MediaPlayerItemConfig`](members.md#api-com-adobe-tvsdk-mediacore-mediaplayeritemconfig) | 11/11 | 11/11 |
| [`com.adobe.tvsdk.mediacore.MediaPlayerItemLoader`](members.md#api-com-adobe-tvsdk-mediacore-mediaplayeritemloader) | 12/12 | 12/12 |
| [`com.adobe.tvsdk.mediacore.MediaPlayerStatus`](members.md#api-com-adobe-tvsdk-mediacore-mediaplayerstatus) | 12/12 | 12/12 |
| [`com.adobe.tvsdk.mediacore.MediaPlayerView`](members.md#api-com-adobe-tvsdk-mediacore-mediaplayerview) | 14/14 | 14/14 |
| [`com.adobe.tvsdk.mediacore.MediaResource`](members.md#api-com-adobe-tvsdk-mediacore-mediaresource) | 5/5 | 5/5 |
| [`com.adobe.tvsdk.mediacore.MediaResourceIntent`](members.md#api-com-adobe-tvsdk-mediacore-mediaresourceintent) | 4/4 | 4/4 |
| [`com.adobe.tvsdk.mediacore.MediaResourceType`](members.md#api-com-adobe-tvsdk-mediacore-mediaresourcetype) | 6/6 | 6/6 |
| [`com.adobe.tvsdk.mediacore.OpportunityGeneratorType`](members.md#api-com-adobe-tvsdk-mediacore-opportunitygeneratortype) | 1/1 | 1/1 |
| [`com.adobe.tvsdk.mediacore.PSDK`](members.md#api-com-adobe-tvsdk-mediacore-psdk) | 32/32 | 32/32 |
| [`com.adobe.tvsdk.mediacore.PSDKErrorCode`](members.md#api-com-adobe-tvsdk-mediacore-psdkerrorcode) | 27/27 | 27/27 |
| [`com.adobe.tvsdk.mediacore.PSDKEvent`](members.md#api-com-adobe-tvsdk-mediacore-psdkevent) | 3/3 | 3/3 |
| [`com.adobe.tvsdk.mediacore.PSDKEventDispatcher`](members.md#api-com-adobe-tvsdk-mediacore-psdkeventdispatcher) | 5/5 | 5/5 |
| [`com.adobe.tvsdk.mediacore.PSDKEventTargetInterface`](members.md#api-com-adobe-tvsdk-mediacore-psdkeventtargetinterface) | 1/1 | 1/1 |
| [`com.adobe.tvsdk.mediacore.PSDKEventType`](members.md#api-com-adobe-tvsdk-mediacore-psdkeventtype) | 38/38 | 38/38 |
| [`com.adobe.tvsdk.mediacore.ReplaceTimeRange`](members.md#api-com-adobe-tvsdk-mediacore-replacetimerange) | 1/1 | 1/1 |
| [`com.adobe.tvsdk.mediacore.ResolverType`](members.md#api-com-adobe-tvsdk-mediacore-resolvertype) | 3/3 | 3/3 |
| [`com.adobe.tvsdk.mediacore.ShimContentFactory`](members.md#api-com-adobe-tvsdk-mediacore-shimcontentfactory) | 4/4 | 4/4 |
| [`com.adobe.tvsdk.mediacore.ShimCustomAdHandler`](members.md#api-com-adobe-tvsdk-mediacore-shimcustomadhandler) | 7/7 | 7/7 |
| [`com.adobe.tvsdk.mediacore.TextFormat`](members.md#api-com-adobe-tvsdk-mediacore-textformat) | 55/55 | 55/55 |
| [`com.adobe.tvsdk.mediacore.TimelineItem`](members.md#api-com-adobe-tvsdk-mediacore-timelineitem) | 7/7 | 7/7 |
| [`com.adobe.tvsdk.mediacore.Version`](members.md#api-com-adobe-tvsdk-mediacore-version) | 7/7 | 7/7 |

<a id="api-com-adobe-tvsdk-mediacore-events"></a>

### com.adobe.tvsdk.mediacore.events · 19

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`com.adobe.tvsdk.mediacore.events.AdBreakPlaybackEvent`](members.md#api-com-adobe-tvsdk-mediacore-events-adbreakplaybackevent) | 4/4 | 4/4 |
| [`com.adobe.tvsdk.mediacore.events.AdClickEvent`](members.md#api-com-adobe-tvsdk-mediacore-events-adclickevent) | 4/4 | 4/4 |
| [`com.adobe.tvsdk.mediacore.events.AdPlaybackEvent`](members.md#api-com-adobe-tvsdk-mediacore-events-adplaybackevent) | 8/8 | 8/8 |
| [`com.adobe.tvsdk.mediacore.events.BufferEvent`](members.md#api-com-adobe-tvsdk-mediacore-events-bufferevent) | 2/2 | 2/2 |
| [`com.adobe.tvsdk.mediacore.events.DRMMetadataInfoEvent`](members.md#api-com-adobe-tvsdk-mediacore-events-drmmetadatainfoevent) | 2/2 | 2/2 |
| [`com.adobe.tvsdk.mediacore.events.LoadInformationEvent`](members.md#api-com-adobe-tvsdk-mediacore-events-loadinformationevent) | 2/2 | 2/2 |
| [`com.adobe.tvsdk.mediacore.events.MediaPlayerItemEvent`](members.md#api-com-adobe-tvsdk-mediacore-events-mediaplayeritemevent) | 6/6 | 6/6 |
| [`com.adobe.tvsdk.mediacore.events.MediaPlayerStatusChangeEvent`](members.md#api-com-adobe-tvsdk-mediacore-events-mediaplayerstatuschangeevent) | 4/4 | 4/4 |
| [`com.adobe.tvsdk.mediacore.events.NotificationEvent`](members.md#api-com-adobe-tvsdk-mediacore-events-notificationevent) | 2/2 | 2/2 |
| [`com.adobe.tvsdk.mediacore.events.PauseAtPeriodEnd`](members.md#api-com-adobe-tvsdk-mediacore-events-pauseatperiodend) | 1/1 | 1/1 |
| [`com.adobe.tvsdk.mediacore.events.PlaybackRateEvent`](members.md#api-com-adobe-tvsdk-mediacore-events-playbackrateevent) | 3/3 | 3/3 |
| [`com.adobe.tvsdk.mediacore.events.ProfileEvent`](members.md#api-com-adobe-tvsdk-mediacore-events-profileevent) | 11/11 | 11/11 |
| [`com.adobe.tvsdk.mediacore.events.ReservationEvent`](members.md#api-com-adobe-tvsdk-mediacore-events-reservationevent) | 2/2 | 2/2 |
| [`com.adobe.tvsdk.mediacore.events.SeekEvent`](members.md#api-com-adobe-tvsdk-mediacore-events-seekevent) | 6/6 | 6/6 |
| [`com.adobe.tvsdk.mediacore.events.SizeAvailableEvent`](members.md#api-com-adobe-tvsdk-mediacore-events-sizeavailableevent) | 3/3 | 3/3 |
| [`com.adobe.tvsdk.mediacore.events.TimeChangeEvent`](members.md#api-com-adobe-tvsdk-mediacore-events-timechangeevent) | 2/2 | 2/2 |
| [`com.adobe.tvsdk.mediacore.events.TimedEvent`](members.md#api-com-adobe-tvsdk-mediacore-events-timedevent) | 7/7 | 7/7 |
| [`com.adobe.tvsdk.mediacore.events.TimedMetadataEvent`](members.md#api-com-adobe-tvsdk-mediacore-events-timedmetadataevent) | 3/3 | 3/3 |
| [`com.adobe.tvsdk.mediacore.events.TimelineEvent`](members.md#api-com-adobe-tvsdk-mediacore-events-timelineevent) | 2/2 | 2/2 |

<a id="api-com-adobe-tvsdk-mediacore-info"></a>

### com.adobe.tvsdk.mediacore.info · 5

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`com.adobe.tvsdk.mediacore.info.AudioTrack`](members.md#api-com-adobe-tvsdk-mediacore-info-audiotrack) | 3/3 | 3/3 |
| [`com.adobe.tvsdk.mediacore.info.ClosedCaptionsTrack`](members.md#api-com-adobe-tvsdk-mediacore-info-closedcaptionstrack) | 7/7 | 7/7 |
| [`com.adobe.tvsdk.mediacore.info.DRMMetadataInfo`](members.md#api-com-adobe-tvsdk-mediacore-info-drmmetadatainfo) | 3/3 | 3/3 |
| [`com.adobe.tvsdk.mediacore.info.Profile`](members.md#api-com-adobe-tvsdk-mediacore-info-profile) | 9/9 | 9/9 |
| [`com.adobe.tvsdk.mediacore.info.Track`](members.md#api-com-adobe-tvsdk-mediacore-info-track) | 4/4 | 4/4 |

<a id="api-com-adobe-tvsdk-mediacore-metadata"></a>

### com.adobe.tvsdk.mediacore.metadata · 7

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`com.adobe.tvsdk.mediacore.metadata.AdSignalingMode`](members.md#api-com-adobe-tvsdk-mediacore-metadata-adsignalingmode) | 4/4 | 4/4 |
| [`com.adobe.tvsdk.mediacore.metadata.AdvertisingMetadata`](members.md#api-com-adobe-tvsdk-mediacore-metadata-advertisingmetadata) | 19/19 | 19/19 |
| [`com.adobe.tvsdk.mediacore.metadata.AuditudeSettings`](members.md#api-com-adobe-tvsdk-mediacore-metadata-auditudesettings) | 17/17 | 17/17 |
| [`com.adobe.tvsdk.mediacore.metadata.Metadata`](members.md#api-com-adobe-tvsdk-mediacore-metadata-metadata) | 12/12 | 12/12 |
| [`com.adobe.tvsdk.mediacore.metadata.MetadataKeys`](members.md#api-com-adobe-tvsdk-mediacore-metadata-metadatakeys) | 16/16 | 16/16 |
| [`com.adobe.tvsdk.mediacore.metadata.TimedMetadata`](members.md#api-com-adobe-tvsdk-mediacore-metadata-timedmetadata) | 8/8 | 8/8 |
| [`com.adobe.tvsdk.mediacore.metadata.TimedMetadataType`](members.md#api-com-adobe-tvsdk-mediacore-metadata-timedmetadatatype) | 2/2 | 2/2 |

<a id="api-com-adobe-tvsdk-mediacore-notifications"></a>

### com.adobe.tvsdk.mediacore.notifications · 2

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`com.adobe.tvsdk.mediacore.notifications.Notification`](members.md#api-com-adobe-tvsdk-mediacore-notifications-notification) | 5/5 | 5/5 |
| [`com.adobe.tvsdk.mediacore.notifications.NotificationType`](members.md#api-com-adobe-tvsdk-mediacore-notifications-notificationtype) | 3/3 | 3/3 |

<a id="api-com-adobe-tvsdk-mediacore-qos"></a>

### com.adobe.tvsdk.mediacore.qos · 6

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`com.adobe.tvsdk.mediacore.qos.ApplicationInformation`](members.md#api-com-adobe-tvsdk-mediacore-qos-applicationinformation) | 2/2 | 2/2 |
| [`com.adobe.tvsdk.mediacore.qos.DeviceInformation`](members.md#api-com-adobe-tvsdk-mediacore-qos-deviceinformation) | 7/7 | 7/7 |
| [`com.adobe.tvsdk.mediacore.qos.LoadInformation`](members.md#api-com-adobe-tvsdk-mediacore-qos-loadinformation) | 9/9 | 9/9 |
| [`com.adobe.tvsdk.mediacore.qos.LoadInformationType`](members.md#api-com-adobe-tvsdk-mediacore-qos-loadinformationtype) | 3/3 | 3/3 |
| [`com.adobe.tvsdk.mediacore.qos.PlaybackInformation`](members.md#api-com-adobe-tvsdk-mediacore-qos-playbackinformation) | 15/15 | 15/15 |
| [`com.adobe.tvsdk.mediacore.qos.QOSProvider`](members.md#api-com-adobe-tvsdk-mediacore-qos-qosprovider) | 6/6 | 6/6 |

<a id="api-com-adobe-tvsdk-mediacore-qos-metrics"></a>

### com.adobe.tvsdk.mediacore.qos.metrics · 1

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`com.adobe.tvsdk.mediacore.qos.metrics.PlaybackMetrics`](members.md#api-com-adobe-tvsdk-mediacore-qos-metrics-playbackmetrics) | 16/16 | 16/16 |

<a id="api-com-adobe-tvsdk-mediacore-system"></a>

### com.adobe.tvsdk.mediacore.system · 1

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`com.adobe.tvsdk.mediacore.system.NetworkConfiguration`](members.md#api-com-adobe-tvsdk-mediacore-system-networkconfiguration) | 13/13 | 13/13 |

<a id="api-com-adobe-tvsdk-mediacore-systems-decoders"></a>

### com.adobe.tvsdk.mediacore.systems.decoders · 2

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`com.adobe.tvsdk.mediacore.systems.decoders.TagDecoder`](members.md#api-com-adobe-tvsdk-mediacore-systems-decoders-tagdecoder) | 1/1 | 1/1 |
| [`com.adobe.tvsdk.mediacore.systems.decoders.TagDecoderType`](members.md#api-com-adobe-tvsdk-mediacore-systems-decoders-tagdecodertype) | 3/3 | 3/3 |

<a id="api-com-adobe-tvsdk-mediacore-timeline"></a>

### com.adobe.tvsdk.mediacore.timeline · 10

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`com.adobe.tvsdk.mediacore.timeline.ContentTracker`](members.md#api-com-adobe-tvsdk-mediacore-timeline-contenttracker) | 7/8 | 7/8 |
| [`com.adobe.tvsdk.mediacore.timeline.Opportunity`](members.md#api-com-adobe-tvsdk-mediacore-timeline-opportunity) | 4/4 | 4/4 |
| [`com.adobe.tvsdk.mediacore.timeline.Placement`](members.md#api-com-adobe-tvsdk-mediacore-timeline-placement) | 9/9 | 9/9 |
| [`com.adobe.tvsdk.mediacore.timeline.PlacementMode`](members.md#api-com-adobe-tvsdk-mediacore-timeline-placementmode) | 6/6 | 6/6 |
| [`com.adobe.tvsdk.mediacore.timeline.PlacementType`](members.md#api-com-adobe-tvsdk-mediacore-timeline-placementtype) | 5/5 | 5/5 |
| [`com.adobe.tvsdk.mediacore.timeline.Reservation`](members.md#api-com-adobe-tvsdk-mediacore-timeline-reservation) | 2/2 | 2/2 |
| [`com.adobe.tvsdk.mediacore.timeline.ShimContentTracker`](members.md#api-com-adobe-tvsdk-mediacore-timeline-shimcontenttracker) | 7/7 | 7/7 |
| [`com.adobe.tvsdk.mediacore.timeline.ShimTimelineMarker`](members.md#api-com-adobe-tvsdk-mediacore-timeline-shimtimelinemarker) | 2/2 | 2/2 |
| [`com.adobe.tvsdk.mediacore.timeline.Timeline`](members.md#api-com-adobe-tvsdk-mediacore-timeline-timeline) | 5/5 | 5/5 |
| [`com.adobe.tvsdk.mediacore.timeline.TimelineMarker`](members.md#api-com-adobe-tvsdk-mediacore-timeline-timelinemarker) | 2/3 | 2/3 |

<a id="api-com-adobe-tvsdk-mediacore-timeline-advertising"></a>

### com.adobe.tvsdk.mediacore.timeline.advertising · 9

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`com.adobe.tvsdk.mediacore.timeline.advertising.Ad`](members.md#api-com-adobe-tvsdk-mediacore-timeline-advertising-ad) | 11/11 | 11/11 |
| [`com.adobe.tvsdk.mediacore.timeline.advertising.AdAsset`](members.md#api-com-adobe-tvsdk-mediacore-timeline-advertising-adasset) | 7/7 | 7/7 |
| [`com.adobe.tvsdk.mediacore.timeline.advertising.AdBannerAsset`](members.md#api-com-adobe-tvsdk-mediacore-timeline-advertising-adbannerasset) | 5/5 | 5/5 |
| [`com.adobe.tvsdk.mediacore.timeline.advertising.AdBreak`](members.md#api-com-adobe-tvsdk-mediacore-timeline-advertising-adbreak) | 4/4 | 4/4 |
| [`com.adobe.tvsdk.mediacore.timeline.advertising.AdBreakTimelineItem`](members.md#api-com-adobe-tvsdk-mediacore-timeline-advertising-adbreaktimelineitem) | 3/3 | 3/3 |
| [`com.adobe.tvsdk.mediacore.timeline.advertising.AdClick`](members.md#api-com-adobe-tvsdk-mediacore-timeline-advertising-adclick) | 4/4 | 4/4 |
| [`com.adobe.tvsdk.mediacore.timeline.advertising.AdInsertionType`](members.md#api-com-adobe-tvsdk-mediacore-timeline-advertising-adinsertiontype) | 2/2 | 2/2 |
| [`com.adobe.tvsdk.mediacore.timeline.advertising.AdTimelineItem`](members.md#api-com-adobe-tvsdk-mediacore-timeline-advertising-adtimelineitem) | 2/2 | 2/2 |
| [`com.adobe.tvsdk.mediacore.timeline.advertising.AdType`](members.md#api-com-adobe-tvsdk-mediacore-timeline-advertising-adtype) | 2/2 | 2/2 |

<a id="api-com-adobe-tvsdk-mediacore-timeline-advertising-policy"></a>

### com.adobe.tvsdk.mediacore.timeline.advertising.policy · 7

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`com.adobe.tvsdk.mediacore.timeline.advertising.policy.AdBreakPolicy`](members.md#api-com-adobe-tvsdk-mediacore-timeline-advertising-policy-adbreakpolicy) | 4/4 | 4/4 |
| [`com.adobe.tvsdk.mediacore.timeline.advertising.policy.AdBreakWatchedPolicy`](members.md#api-com-adobe-tvsdk-mediacore-timeline-advertising-policy-adbreakwatchedpolicy) | 3/3 | 3/3 |
| [`com.adobe.tvsdk.mediacore.timeline.advertising.policy.AdPolicy`](members.md#api-com-adobe-tvsdk-mediacore-timeline-advertising-policy-adpolicy) | 5/5 | 5/5 |
| [`com.adobe.tvsdk.mediacore.timeline.advertising.policy.AdPolicyInfo`](members.md#api-com-adobe-tvsdk-mediacore-timeline-advertising-policy-adpolicyinfo) | 6/6 | 6/6 |
| [`com.adobe.tvsdk.mediacore.timeline.advertising.policy.AdPolicyMode`](members.md#api-com-adobe-tvsdk-mediacore-timeline-advertising-policy-adpolicymode) | 3/3 | 3/3 |
| [`com.adobe.tvsdk.mediacore.timeline.advertising.policy.AdPolicySelector`](members.md#api-com-adobe-tvsdk-mediacore-timeline-advertising-policy-adpolicyselector) | 4/5 | 4/5 |
| [`com.adobe.tvsdk.mediacore.timeline.advertising.policy.ShimAdPolicySelector`](members.md#api-com-adobe-tvsdk-mediacore-timeline-advertising-policy-shimadpolicyselector) | 4/4 | 4/4 |

<a id="api-com-adobe-tvsdk-mediacore-timeline-generators"></a>

### com.adobe.tvsdk.mediacore.timeline.generators · 3

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`com.adobe.tvsdk.mediacore.timeline.generators.OpportunityGenerator`](members.md#api-com-adobe-tvsdk-mediacore-timeline-generators-opportunitygenerator) | 3/4 | 3/4 |
| [`com.adobe.tvsdk.mediacore.timeline.generators.OpportunityGeneratorClient`](members.md#api-com-adobe-tvsdk-mediacore-timeline-generators-opportunitygeneratorclient) | 3/3 | 3/3 |
| [`com.adobe.tvsdk.mediacore.timeline.generators.ShimOpportunityGenerator`](members.md#api-com-adobe-tvsdk-mediacore-timeline-generators-shimopportunitygenerator) | 3/3 | 3/3 |

<a id="api-com-adobe-tvsdk-mediacore-timeline-operations"></a>

### com.adobe.tvsdk.mediacore.timeline.operations · 3

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`com.adobe.tvsdk.mediacore.timeline.operations.AdBreakPlacement`](members.md#api-com-adobe-tvsdk-mediacore-timeline-operations-adbreakplacement) | 6/6 | 6/6 |
| [`com.adobe.tvsdk.mediacore.timeline.operations.DeleteRangeTimelineOperation`](members.md#api-com-adobe-tvsdk-mediacore-timeline-operations-deleterangetimelineoperation) | 2/2 | 2/2 |
| [`com.adobe.tvsdk.mediacore.timeline.operations.TimelineOperation`](members.md#api-com-adobe-tvsdk-mediacore-timeline-operations-timelineoperation) | 1/2 | 1/2 |

<a id="api-com-adobe-tvsdk-mediacore-timeline-resolvers"></a>

### com.adobe.tvsdk.mediacore.timeline.resolvers · 3

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`com.adobe.tvsdk.mediacore.timeline.resolvers.ContentResolver`](members.md#api-com-adobe-tvsdk-mediacore-timeline-resolvers-contentresolver) | 4/5 | 4/5 |
| [`com.adobe.tvsdk.mediacore.timeline.resolvers.ContentResolverClient`](members.md#api-com-adobe-tvsdk-mediacore-timeline-resolvers-contentresolverclient) | 3/3 | 3/3 |
| [`com.adobe.tvsdk.mediacore.timeline.resolvers.ShimContentResolver`](members.md#api-com-adobe-tvsdk-mediacore-timeline-resolvers-shimcontentresolver) | 4/4 | 4/4 |

<a id="api-com-adobe-tvsdk-mediacore-utils"></a>

### com.adobe.tvsdk.mediacore.utils · 6

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`com.adobe.tvsdk.mediacore.utils.AuthorizedFeaturesHelper`](members.md#api-com-adobe-tvsdk-mediacore-utils-authorizedfeatureshelper) | 8/8 | 8/8 |
| [`com.adobe.tvsdk.mediacore.utils.DATTokenDataLoader`](members.md#api-com-adobe-tvsdk-mediacore-utils-dattokendataloader) | — | — |
| [`com.adobe.tvsdk.mediacore.utils.PSDKError`](members.md#api-com-adobe-tvsdk-mediacore-utils-psdkerror) | 1/1 | 1/1 |
| [`com.adobe.tvsdk.mediacore.utils.SWFTokenDataLoader`](members.md#api-com-adobe-tvsdk-mediacore-utils-swftokendataloader) | — | — |
| [`com.adobe.tvsdk.mediacore.utils.TimeRange`](members.md#api-com-adobe-tvsdk-mediacore-utils-timerange) | 8/8 | 8/8 |
| [`com.adobe.tvsdk.mediacore.utils.TokenDataLoader`](members.md#api-com-adobe-tvsdk-mediacore-utils-tokendataloader) | 3/3 | 3/3 |

<a id="api-com-adobe-tvsdk-mediacore-view"></a>

### com.adobe.tvsdk.mediacore.view · 3

| Type | JS and WASM | Flash Player 32 |
| --- | ---: | ---: |
| [`com.adobe.tvsdk.mediacore.view.AdContainerView`](members.md#api-com-adobe-tvsdk-mediacore-view-adcontainerview) | 3/3 | 3/3 |
| [`com.adobe.tvsdk.mediacore.view.MaintainAspectRatioScalePolicy`](members.md#api-com-adobe-tvsdk-mediacore-view-maintainaspectratioscalepolicy) | 2/2 | 2/2 |
| [`com.adobe.tvsdk.mediacore.view.MediaPlayerViewScalePolicy`](members.md#api-com-adobe-tvsdk-mediacore-view-mediaplayerviewscalepolicy) | 1/2 | 1/2 |
