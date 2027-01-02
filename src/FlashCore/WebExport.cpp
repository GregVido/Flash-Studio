#include "Binary.hpp"
#include "WebExport.hpp"
#include "ClassEditing.hpp"
#include "WebConstants.hpp"
#include "WebClassRuntime.hpp"
#include "WebText.hpp"
#include "WebTextEngine.hpp"
#include "WebEvents.hpp"
#include "WebShaders.hpp"
#include "WebGlobalization.hpp"
#include "WebBuiltins.hpp"
#include "WebServices.hpp"
#include "WebGroups.hpp"
#include "WebLicenses.hpp"
#include "WebTVPlayback.hpp"
#include "WebTVQoS.hpp"
#include "WebAVPlayback.hpp"
#include "WebDevices.hpp"
#include "WebContextMenu.hpp"
#include "WebTVAds.hpp"
#include "WebTVTimeline.hpp"
#include "WebTVMedia.hpp"
#include "WebStreaming.hpp"
#include "WebPlatform.hpp"
#include "WebWorkers.hpp"
#include "WebMedia.hpp"
#include "WebFlv.hpp"
#include "WebRtmp.hpp"
#include "WebCompression.hpp"
#include "WebStage3D.hpp"
#include "WebAvm1.hpp"
#include "WebAvm1Browser.hpp"
#include "WebServer.hpp"
#include "WebWasmRuntime.hpp"

#include <Windows.h>
#include <bcrypt.h>
#include <array>
#include <atomic>
#include <fstream>
#include <format>
#include <future>
#include <mutex>
#include <regex>
#include <thread>
#include <utility>

#pragma comment(lib, "bcrypt.lib")

namespace flash::web
{
std::string json_string(std::string_view value)
{
    std::string text = "\"";
    for (const unsigned char c : value)
    {
        if (c == '"' || c == '\\')
        {
            text.push_back('\\');
            text.push_back(static_cast<char>(c));
        }
        else if (c < 32)
            text += std::format("\\u{:04x}", c);
        else
            text.push_back(static_cast<char>(c));
    }
    return text + '"';
}

void omission(ExportReport& report, std::string message)
{
    ++report.failed;
    if (report.errors.size() < 250)
        report.errors.push_back(std::move(message));
}

namespace
{
std::string html_text(std::string_view value)
{
    std::string escaped;
    for (const auto c : value)
        switch (c)
        {
        case '&': escaped += "&amp;"; break;
        case '<': escaped += "&lt;"; break;
        case '>': escaped += "&gt;"; break;
        case '"': escaped += "&quot;"; break;
        default: escaped.push_back(c); break;
        }
    return escaped;
}

constexpr std::string_view page = R"HTML(<!doctype html>
<html lang="{}"{}>
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>{}</title>
</head>
<body style="margin:0;background:white">
  <svg id="stage" tabindex="-1" width="100%" height="100%" preserveAspectRatio="xMidYMid meet"
       style="position:fixed;inset:0;outline:none" data-bundle="{}"><defs id="symbols"></defs><g id="art"></g></svg>
  <script type="module" src="{}"></script>
</body>
</html>
)HTML";

constexpr std::string_view stage_script = R"JS(
import { ConvertedClasses, convertedClassName, convertedDescription, convertedMethodReceiver, boundMethodOn, scriptDictionary, typedVector,
    as3Array, as3Class, as3Object, as3Function, registerClass, integerTypes, instrumentation } from "./as3.js";
import { runtimeServices, moviePermissions, serviceHost } from "./services.js";
import { networkHost, networkPlatform, installSystem } from "./browser-platform.js";
import { mediaValues } from "./streaming.js";
import { openPopupMenu } from "./context-menu.js";
import { segmentedSource, avStream } from "./avplay.js";
import { cameraControls, microphoneControls } from "./devices.js";
import { tvMedia } from "./tvmedia.js";
import { tvTimeline } from "./tvtimeline.js";
import { tvAds } from "./tvads.js";
import { licenseServices } from "./licenses.js";
import { tvPlayback } from "./tvplay.js";
import { tvQoS } from "./tvqos.js";
import { disposeXML } from "./text.js";
import { ObjectEncoding, dynamicProperties, DynamicPropertyOutput, recordResponseUrl } from "./media.js";
import { as3Date, as3RegExp, as3Errors, initializeError } from "./builtins.js";
import { createTextField, paintTextField, loadFonts, StyleSheet, TextFormat, TextRun, TextRenderer, TextLineMetrics, isEmbeddedTextFont, QName, Namespace, scriptXml, isXml, xmlProperty, xmlScope,
    xmlMethods, installXmlSettings, XMLNode, XMLDocument, resolveTextFont, deviceFontCompatible, isCffFont, embeddedFontHasGlyphs, embeddedGlyphIndex } from "./text.js";
import { textEngine } from "./text-engine.js";
import { mediaAdapters, soundChannelView, syncTimelineAudio, ByteArray, createDomainMemory, minDomainMemoryLength,
    URLRequest, URLRequestHeader, URLVariables, SoundTransform, VideoStreamSettings, H264VideoStreamSettings, IOError, EOFError, httpStatusFields,
    encodeSharedObject, decodeSharedObject, registerClassAlias, getClassByAlias, IExternalizable } from "./media.js";
import { createLegacyRuntime } from "./avm1.js";
import { createContext, stage3DViews } from "./stage3d.js";
import { globalizationClasses, globalizationName } from "./globalization.js";
import { platformConstants } from "./platform.js";
import { flashEventNames, eventParent, formatEvent, flashEventObjects } from "./events.js";
import { shaderRuntime } from "./shaders.js";

const style = document.createElement("style");
style.textContent = `
#stage [role=button] { cursor: pointer; outline-offset: 2px; }
#stage[data-flash-native-cursor], #stage[data-flash-native-cursor] * { cursor: var(--flash-cursor) !important; }
#stage[data-flash-hide-cursor], #stage[data-flash-hide-cursor] * { cursor: none !important; }
#stage[data-flash-touch-points] { touch-action: none; }
#stage [data-flash-mouse="on"] { pointer-events: visiblePainted; }
#stage [data-flash-mouse="on"][data-flash-pointer-listener] { pointer-events: bounding-box; }
#stage [data-flash-mouse="self"] { pointer-events: bounding-box; }
#stage [data-flash-mouse="off"] { pointer-events: none; }
#stage [data-flash-disabled], #stage [data-flash-custom-hit] { pointer-events: none !important; }
#stage [data-flash-custom-hit] > :not([data-flash-hit]) { pointer-events: none; }
#stage [data-flash-custom-hit]:not([data-flash-mouse="off"]) > [data-flash-hit] use { pointer-events: all; }
#stage[data-flash-no-children] [data-flash-stage-content] * { pointer-events: none !important; }
#stage foreignObject[data-flash-passive-text] { pointer-events: none; }
#stage [data-flash-pointer-listener]:not([data-flash-mouse="off"]) > foreignObject[data-flash-passive-text],
#stage [data-flash-mouse="on"] > foreignObject[data-flash-passive-text] a[href] { pointer-events: auto; }
#stage:not([data-flash-no-focus-ring]) [data-flash-mouse]:focus-visible:not([data-flash-focus-rect="false"]),
#stage [data-flash-focus-rect="true"]:focus-visible { outline: 1px solid Highlight; }
#stage [data-flash-focus-rect="false"]:focus { outline: none; }
#stage [data-flash-static] { pointer-events: none; }
#stage [data-flash-blend-hoisted] { mix-blend-mode: normal !important; }
#stage [data-flash-composite] { opacity: 0 !important; }
#stage [data-flash-composite], #stage [data-flash-composite] * { pointer-events: none !important; }
#stage [data-flash-hit] :is(image, use, path, rect, ellipse, circle) { pointer-events: visiblePainted; }
#stage[data-flash-quality="low"] { shape-rendering: crispEdges; }
#stage [data-flash-composed-color] { filter: var(--flash-color-filter) !important; }
#stage :is([data-flash-no-children], [data-flash-decoration]) * { pointer-events: none !important; }
`;
document.head.append(style);

const documentUrl = new URL(location.href);
const projectUrl = new URL("../", import.meta.url);
const wasmRuntime = document.documentElement.dataset.backend === "wasm" ? import("./wasm.js") : null;
const wasmImages = wasmRuntime?.then(runtime => runtime.imageKernels(), () => null);
let imageKernels;
const localAssetPrefix = documentUrl.origin + "/";
const stage = document.querySelector("#stage");
const bundleUrl = new URL(stage.dataset.bundle, documentUrl);
const symbols = document.querySelector("#symbols");
const art = document.querySelector("#art");
const NS = "http://www.w3.org/2000/svg";
const element = (name, attributes = {}) => {
    const created = document.createElementNS(NS, name);
    for (const [key, value] of Object.entries(attributes)) created.setAttribute(key, value);
    return created;
};

let data, root, mainBundle, catalog, running = false, previous, accumulated = 0, masks = 0;
const wasmRoutes = new Map();
let sockets = Object.create(null), httpRoutes = Object.create(null);
const rtmpRoutes = new Map(), rtmpPublishRoutes = new Map(), rtmpSessionRoutes = new Map();
let movieRoutes = Object.create(null);
let lazyAssetPaths = [];
let originalMovies = false, requireOriginalMovies = false;
const movieRequests = new Map();
const pendingMovies = new Map();
const cachedMovieSizes = new WeakMap();
const movieByteBudget = 24 * 1024 * 1024;
let cachedMovieBytes = 0;
const movieBytes = new WeakMap();
let bundleSequence = 0;
const rasterImages = new Map();
const rasterDecodes = new WeakMap();
const linkedPixels = new WeakMap();
const linkedBytes = new WeakMap();
const defined = new Map();
const assetsById = new Map();
const clonedAssetUses = Symbol("clonedAssetUses");
let assetSequence = 0, rasterBytes = 0, lastRasterUrl;
const decodedRasterBudget = 96 * 1024 * 1024;
const assetUsers = new FinalizationRegistry(entry => {
    if (--entry.users !== 0) return;
    if (defined.get(entry.key) === entry) defined.delete(entry.key);
    assetsById.delete(entry.node.id);
    entry.node.remove();
});
const filters = new Map(), canvasFilters = new Map();
let filterSequence = 0;
const filterPlans = new Map();
const sounds = new Map();
const activeStreams = new Set();
const pendingBitmapDraws = new Set();
const unnamedLayers = new Map();
const bitmapTints = new WeakMap();
const authoredTints = new WeakMap();
const solidAssetColors = new WeakMap();
const solidColorTint = color => [0, 0, 0, 256, (color >> 16) & 255, (color >> 8) & 255, color & 255, 0];
const bitmapSurfaces = new WeakMap();
const bitmapDataViews = new WeakMap();
const bitmapViews = new WeakMap();
const bitmapPatterns = new WeakMap();
const scriptGradients = new WeakMap();
const rasterAssetBounds = new WeakMap();
const playbackEpoch = performance.now();
const background = element("rect");
const stageClip = element("clipPath", { id: "stage-bounds" });
const stageBounds = element("rect");
stageClip.append(stageBounds);
symbols.append(stageClip);
art.setAttribute("clip-path", "url(#stage-bounds)");
art.before(background);

// The SVG is measured in twips. Flash still draws a visible one-pixel
// hairline for positive subpixel widths. Keep the original attributes for
// readGraphicsData, hit testing and BitmapData.draw.
function displayStroke(node, pixels, square) {
    if (pixels > 0 && pixels < 1) {
        node.style.strokeWidth = "1";
        node.style.vectorEffect = "non-scaling-stroke";
    }
    if (square && pixels <= 1) node.setAttribute("shape-rendering", "crispEdges");
}

function rectangularStroke(d) {
    if (d.length > 150 || !/^M-?\d+ -?\d+(?:L-?\d+ -?\d+){4}Z$/.test(d)) return false;
    const [x0,y0,x1,y1,x2,y2,x3,y3,x4,y4] = d.match(/-?\d+/g).map(Number);
    return x0 === x4 && y0 === y4 && ((x0 === x1 && y1 === y2 && x2 === x3 && y3 === y0) ||
        (y0 === y1 && x1 === x2 && y2 === y3 && x3 === x0));
}

function asset(id, bundle) {
    const definition = bundle.scene.assets[id];
    if (!definition) return element("g");
    let resource = bundle.assetKeys.get(id);
    if (!resource) {
        const href = new URL(definition.url, bundle.page).href;
        resource = { href, key: href + "\0" + definition.bounds.join(",") };
        bundle.assetKeys.set(id, resource);
    }
    const { href, key } = resource;
    let entry = defined.get(key);
    if (!entry) {
        const [x, y, width, height] = definition.bounds;
        const color = definition.solidColor;
        const paths = definition.paths ?? (definition.solidPath && [[definition.solidPath, color, 255]]);
        const rule = definition.nonzero ? "nonzero" : "evenodd";
        const node = paths ? element("g") : element("image", { href, x, y, width, height });
        if (paths) for (const [d, rgb, alpha, width, cap, join, miter] of paths) {
            const paint = "#" + rgb.toString(16).padStart(6, "0");
            const path = width === undefined ? element("path", {d, fill:paint, "fill-opacity":alpha / 255, "fill-rule":rule}) :
                element("path", {d, fill:"none", stroke:paint, "stroke-opacity":alpha / 255, "stroke-width":width || 1,
                    "stroke-linecap":cap, "stroke-linejoin":join, "stroke-miterlimit":miter,
                    ...(width ? {} : {"vector-effect":"non-scaling-stroke"})});
            if (width <= 20) displayStroke(path, width / 20, rectangularStroke(d));
            if (width === undefined && alpha === 255) solidAssetColors.set(path, rgb);
            node.append(path);
        }
        rasterAssetBounds.set(node, { x, y, width, height });
        if (!paths && color !== undefined) solidAssetColors.set(node, color);
        node.id = "asset-" + assetSequence++;
        entry = { key, node, users: 0 };
        defined.set(key, entry);
        assetsById.set(node.id, entry);
        symbols.append(node);
    }
    const use = element("use", { href: "#" + entry.node.id });
    ++entry.users;
    assetUsers.register(use, entry);
    return use;
}

function timelineAsset(row, scene) {
    const variant = row[11] && row[1] + "@" + row[11];
    return variant && scene.assets[variant] ? variant : row[1];
}

function cloneDisplay(node) {
    const copy = node.cloneNode(true);
    const registered = [];
    const register = use => {
        const id = use.getAttribute("href");
        const entry = id?.startsWith("#") && assetsById.get(id.slice(1));
        if (entry) { ++entry.users; assetUsers.register(use, entry); registered.push(use); }
    };
    if (copy.localName === "use") register(copy);
    for (const use of copy.querySelectorAll("use")) register(use);
    copy[clonedAssetUses] = registered;
    return copy;
}

function rasterImage(url) {
    const cached = rasterImages.get(url);
    if (cached) {
        if (lastRasterUrl !== url) {
            rasterImages.delete(url);
            rasterImages.set(url, cached);
            lastRasterUrl = url;
        }
        return cached.image;
    }
    const image = new Image(), entry = { image, bytes: 0 };
    const trim = () => {
        while (rasterBytes > decodedRasterBudget || rasterImages.size > 2048) {
            const first = rasterImages.keys().next().value;
            rasterBytes -= rasterImages.get(first).bytes;
            rasterImages.delete(first);
        }
    };
    image.addEventListener("load", () => {
        if (rasterImages.get(url) !== entry) return;
        entry.bytes = image.naturalWidth * image.naturalHeight * 4;
        rasterBytes += entry.bytes;
        trim();
    }, { once: true });
    image.addEventListener("error", () => {
        if (rasterImages.get(url) === entry) rasterImages.delete(url);
    }, { once: true });
    rasterImages.set(url, entry);
    lastRasterUrl = url;
    image.src = url;
    trim();
    return image;
}

)JS" R"JS(function svgFilter(transform, effects, units = 20) {
    const key = JSON.stringify([transform, effects, units]);
    // Stage nodes keep a persistent URL. Canvas draws consume their filter
    // synchronously and must not pin every frame of an animated effect in defs.
    if (units === 1) {
        const cached = canvasFilters.get(key);
        if (cached) {
            canvasFilters.delete(key);
            canvasFilters.set(key, cached);
            return cached.url;
        }
    } else if (filters.has(key)) return filters.get(key);
    const id = "effect-" + filterSequence++;
    const filter = element("filter", { id, "color-interpolation-filters": "sRGB" });
    filterRegion(filter, effects.length > 0);
    appendFilterEffects(filter, transform, effects, units);
    symbols.append(filter);
    const url = "url(#" + id + ")";
    if (units === 1) {
        canvasFilters.set(key, {filter, url});
        if (canvasFilters.size > 32) {
            const oldest = canvasFilters.keys().next().value;
            canvasFilters.get(oldest).filter.remove();
            canvasFilters.delete(oldest);
        }
    } else {
        filters.set(key, url);
        filterPlans.set(id, {transform, effects});
    }
    return url;
}

function filterRegion(filter, expanded) {
    const offset = expanded ? "-100%" : "0%", extent = expanded ? "300%" : "100%";
    if (filter.getAttribute("width") === extent) return;
    for (const axis of ["x", "y"]) filter.setAttribute(axis, offset);
    for (const side of ["width", "height"]) filter.setAttribute(side, extent);
}

function appendColorTransfer(filter, input, transform, result) {
    const transfer = element("feComponentTransfer", { in: input, result });
    for (const [index, channel] of [..."RGBA"].entries())
        transfer.append(element("feFunc" + channel, { type: "linear",
            slope: transform[index] / 256, intercept: transform[index + 4] / 255 }));
    filter.append(transfer);
    return result;
}

function appendFilterEffects(filter, transform, effects, units = 20) {
    let input = "SourceGraphic";
    for (const [index, effect] of effects.entries()) {
        const result = "effect" + index;
        const [kind, x, y, a, b, color, alpha, flags, passes] = effect;
        if ((kind === 4 || kind === 7) && !(effect[6] > 0)) {
            filter.append(element("feOffset", {in: input, dx: 0, dy: 0, result}));
        } else if (kind === 3) {
            bevelPrimitives(filter, input, result, effect, units);
        } else if (kind === 4 || kind === 7) {
            gradientFilterPrimitives(filter, input, result, effect, units);
        } else if (kind === 6) {
            filter.append(element("feColorMatrix", { in: input, type: "matrix", values: effect.slice(1).join(" "), result }));
        } else if (kind === 5) {
            const [, columns, rows, divisor, bias, options, kernel] = effect;
            filter.append(element("feConvolveMatrix", { in: input, order: columns + " " + rows, divisor, bias,
                kernelMatrix: kernel.join(" "), edgeMode: options & 2 ? "duplicate" : "none",
                preserveAlpha: options & 1 ? "true" : "false", result }));
        } else {
            // Match the variance of the Flash box-blur passes in the SVG coordinate system.
            const deviation = units * Math.sqrt(Math.max(1, kind === 1 ? a : passes) / 12);
            const stdDeviation = [x * deviation, y * deviation].join(" ");
            if (kind === 1) {
                filter.append(element("feGaussianBlur", { in: input, stdDeviation, edgeMode: "none", result }));
            } else if (alpha <= 1 && !(flags & (128 | 64)) && (flags & 32)) {
                filter.append(element("feDropShadow", { in: input, stdDeviation, dx: a * units, dy: b * units,
                    "flood-color": color, "flood-opacity": Math.min(alpha, 1), result }));
            } else {
                const inner = Boolean(flags & 128);
                let mask = input;
                if (inner) {
                    filter.append(element("feComponentTransfer", { in: input, result: result + "-inverse" }));
                    filter.lastChild.append(element("feFuncA", { type: "linear", slope: -1, intercept: 1 }));
                    mask = result + "-inverse";
                }
                const blurred = result + "-blur";
                filter.append(element("feGaussianBlur", { in: mask, stdDeviation, edgeMode: "none", result: blurred }));
                let coverage = blurred;
                if (alpha > 1) {
                    coverage = result + "-strong";
                    const strength = element("feComponentTransfer", { in: blurred, result: coverage });
                    strength.append(element("feFuncA", { type: "linear", slope: alpha }));
                    filter.append(strength);
                }
                filter.append(element("feOffset", { in: coverage, dx: a * units, dy: b * units, result: result + "-offset" }));
                filter.append(element("feFlood", { "flood-color": color, "flood-opacity": Math.min(alpha, 1), result: result + "-fill" }));
                filter.append(element("feComposite", { in: result + "-fill", in2: result + "-offset", operator: "in",
                    result: result + "-tint" }));
                if (inner || (flags & 64)) {
                    filter.append(element("feComposite", { in: result + "-tint", in2: input,
                        operator: inner ? "in" : "out", result: result + "-clip" }));
                }
                const shadow = inner || (flags & 64) ? result + "-clip" : result + "-tint";
                const merge = element("feMerge", { result });
                const showSource = !(flags & 64) && Boolean(flags & 32);
                if (showSource && inner) merge.append(element("feMergeNode", { in: input }));
                merge.append(element("feMergeNode", { in: shadow }));
                if (showSource && !inner) merge.append(element("feMergeNode", { in: input }));
                filter.append(merge);
            }
        }
        input = result;
    }
    // Flash applies the display object's color transform to the filtered
    // surface. A knockout, shadow or glow must receive the same tint and
    // alpha as the original pixels.
    if (!transform) return input;
    const colored = appendColorTransfer(filter, input, transform, "colored");
    return transform[7] > 0 ? preserveCoverage(filter, colored, input) : colored;
}

function preserveCoverage(filter, input, source = "SourceAlpha") {
    const coverage = element("feComponentTransfer", { in: source, result: "coverage" });
    coverage.append(element("feFuncA", { type: "linear", slope: 255 }));
    filter.append(coverage, element("feComposite", { in: input, in2: "coverage", operator: "in", result: "covered" }));
    return "covered";
}

)JS" R"JS(const gradientFilterTables = new Map();
function gradientFilterTable(stops, transparentEdge) {
    const key = JSON.stringify([stops, transparentEdge]);
    const cached = gradientFilterTables.get(key);
    if (cached) return cached;
    const ordered = stops.slice().sort((left, right) => left[0] - right[0]);
    const channels = [[], [], [], []];
    for (let position = 0, upper = 0; position < 256; ++position) {
        while (upper < ordered.length - 1 && ordered[upper][0] <= position) ++upper;
        const from = ordered[Math.max(0, upper - 1)], to = ordered[upper];
        const span = to[0] - from[0];
        const ratio = span ? Math.max(0, Math.min(1, (position - from[0]) / span)) : 1;
        for (let channel = 0; channel < channels.length; ++channel) {
            const value = from[channel + 1] + (to[channel + 1] - from[channel + 1]) * ratio;
            // Round the decimal representation upward so SVG's byte conversion keeps exact stops.
            channels[channel].push(Math.ceil(value * 100000 / 255) / 100000);
        }
    }
    if (transparentEdge) channels[3][0] = 0;
    const tables = channels.map(channel => channel.join(" "));
    if (gradientFilterTables.size >= 64) gradientFilterTables.delete(gradientFilterTables.keys().next().value);
    gradientFilterTables.set(key, tables);
    return tables;
}

function gradientFilterPrimitives(filter, input, result, effect, units) {
    const [kind, x, y, dx, dy, stops, strength, flags, passes] = effect;
    const bevel = kind === 7;
    const inner = Boolean(flags & 128), onTop = Boolean(flags & 16), knockout = Boolean(flags & 64);
    const channels = gradientFilterTable(stops, !bevel);
    const inverted = result + "-inverse", blur = result + "-blur", offset = result + "-offset";
    const coverage = result + "-coverage", mask = result + "-alpha", rgb = result + "-rgb", tint = result + "-tint";
    const deviation = units * Math.sqrt(Math.max(1, passes) / 12);
    if (inner && !bevel) {
        const inverse = element("feComponentTransfer", { in: input, result: inverted });
        inverse.append(element("feFuncA", { type: "linear", slope: -1, intercept: 1 }));
        filter.append(inverse);
    }
    filter.append(element("feGaussianBlur", { in: inner && !bevel ? inverted : input,
        stdDeviation: [(x > 1 ? x : 0) * deviation, (y > 1 ? y : 0) * deviation].join(" "),
        edgeMode: "none", result: blur }),
        element("feOffset", { in: blur, dx: units * dx, dy: units * dy, result: offset }));
    if (bevel) {
        const opposite = result + "-opposite";
        const gain = strength * (128 / 255);
        filter.append(element("feOffset", { in: blur, dx: -units * dx, dy: -units * dy, result: opposite }),
            element("feComposite", { in: offset, in2: opposite, operator: "arithmetic",
                k2: -gain, k3: gain, k4: 128 / 255, result: coverage }));
    } else {
        const gain = element("feComponentTransfer", { in: offset, result: coverage });
        gain.append(element("feFuncA", { type: "linear", slope: strength }));
        filter.append(gain);
    }
    const alpha = element("feComponentTransfer", { in: coverage, result: mask });
    alpha.append(element("feFuncA", { type: "table", tableValues: channels[3] }));
    const ramp = element("feComponentTransfer", { in: rgb, result: tint });
    for (const [index, channel] of [..."RGB"].entries())
        ramp.append(element("feFunc" + channel, { type: "table", tableValues: channels[index] }));
    filter.append(alpha, element("feColorMatrix", { in: coverage, type: "matrix",
        values: "0 0 0 1 0  0 0 0 1 0  0 0 0 1 0  0 0 0 0 1", result: rgb }), ramp,
        element("feComposite", { in: tint, in2: mask, operator: "in", result: result + "-paint" }));
    let glow = result + "-paint";
    if (inner || (!onTop && (bevel || knockout))) {
        const clipped = result + "-clipped";
        filter.append(element("feComposite", { in: glow, in2: input, operator: inner ? "in" : "out", result: clipped }));
        glow = clipped;
    }
    const merge = element("feMerge", { result });
    const showSource = !knockout && Boolean(flags & 32);
    if (showSource && (inner || onTop)) merge.append(element("feMergeNode", { in: input }));
    merge.append(element("feMergeNode", { in: glow }));
    if (showSource && !inner && !onTop) merge.append(element("feMergeNode", { in: input }));
    filter.append(merge);
}

function bevelPrimitives(filter, input, result, effect, units) {
    const [, x, y, dx, dy, highlight, shadow, highAlpha, lowAlpha, quality, type, knockout] = effect;
    const blur = result + "-blur", toward = result + "-toward", away = result + "-away";
    const deviation = units * Math.sqrt(quality / 12);
    filter.append(element("feGaussianBlur", { in: input, stdDeviation: [x * deviation, y * deviation].join(" "), result: blur }),
        element("feOffset", { in: blur, dx: dx * units, dy: dy * units, result: toward }),
        element("feOffset", { in: blur, dx: -dx * units, dy: -dy * units, result: away }));
    const merge = element("feMerge", { result });
    if (!knockout) merge.append(element("feMergeNode", { in: input }));
    for (const [name, from, subtract, color, alpha] of [
        [result + "-highlight", toward, away, highlight, highAlpha], [result + "-shadow", away, toward, shadow, lowAlpha],
    ]) {
        filter.append(element("feComposite", { in: from, in2: subtract, operator: "arithmetic", k2: alpha, k3: -alpha, result: name + "-edge" }),
            element("feFlood", { "flood-color": color, result: name + "-color" }),
            element("feComposite", { in: name + "-color", in2: name + "-edge", operator: "in", result: name }));
        if (type !== "full") filter.append(element("feComposite", { in: name, in2: input,
            operator: type === "outer" ? "out" : "in", result: name }));
        merge.append(element("feMergeNode", { in: name }));
    }
    filter.append(merge);
}

const legacySoundMixes = new WeakMap(), displayMixes = new WeakMap(), timelineSounds = new Map();
function inheritedSound(node) {
    const result = new SoundTransform();
    for (let cursor = node; cursor; cursor = cursor.parentElement) {
        const mix = displayMixes.get(cursor);
        if (!mix) continue;
        result.volume *= mix.volume;
        const {leftToLeft:a, leftToRight:b, rightToLeft:c, rightToRight:d} = result;
        result.leftToLeft = a*mix.leftToLeft + b*mix.rightToLeft;
        result.leftToRight = a*mix.leftToRight + b*mix.rightToRight;
        result.rightToLeft = c*mix.leftToLeft + d*mix.rightToLeft;
        result.rightToRight = c*mix.leftToRight + d*mix.rightToRight;
    }
    return result;
}
function streamVolume(node) {
    return Math.max(0, Math.min(1, browserMedia.masterVolume * inheritedSound(node).volume));
}
function displaySound(node) {
    return {get() {
        const mix = displayMixes.get(node);
        return tagNative(SoundTransform.copy(mix), "SoundTransform");
    }, set(value) {
        if (value == null) throw new as3Errors.TypeError("Transformation sonore manquante.", 2007);
        displayMixes.set(node, SoundTransform.copy(value, true));
        for (const [channel, owner] of timelineSounds)
            if (node.contains(owner)) channel.soundTransform = inheritedSound(owner);
        for (const clip of activeStreams)
            if (node.contains(clip.node)) clip.stream.audio.volume = streamVolume(clip.node);
    }};
}
function clipSoundMix(clip) {
    let mix = legacySoundMixes.get(clip);
    if (!mix) legacySoundMixes.set(clip, mix = {volume: 100, pan: 0, channels: new Set()});
    return mix;
}

function legacySoundTransform(mix) {
    const transform = new SoundTransform(Math.max(0, Math.min(100, mix.volume)) / 100, mix.pan / 100);
    if (mix.matrix) {
        const {ll,lr,rl,rr} = mix.matrix;
        Object.assign(transform,{leftToLeft:ll/100, leftToRight:lr/100, rightToLeft:rl/100, rightToRight:rr/100});
    }
    return transform;
}

function playSound([id, from, to, loops, unique, stop, envelope], clip) {
    const bundle = clip.bundle;
    const url = bundle.scene.audio[id];
    if (!url) return;
    const key = bundle.id + ":" + id;
    let active = sounds.get(key);
    if (stop) {
        if (active) for (const channel of active) channel.stop();
        sounds.delete(key);
        return;
    }
    if (unique && active?.size) return;
    if (!active) { active = new Set(); sounds.set(key, active); }
    const mix = bundle.actions.length ? clipSoundMix(clip) : null;
    const sound = browserMedia.embeddedSound(new URL(url, bundle.page).href, bundle.scene.audioTiming?.[id]);
    const channel = sound.play(from / 44.1, Math.max(0, loops - 1), mix ? legacySoundTransform(mix) : inheritedSound(clip.node), to / 44.1, envelope);
    if (!mix) timelineSounds.set(channel, clip.node);
    active.add(channel);
    mix?.channels.add(channel);
    const clear = () => {
        active.delete(channel);
        timelineSounds.delete(channel);
        mix?.channels.delete(channel);
        if (!active.size && sounds.get(key) === active) sounds.delete(key);
    };
    const stopChannel = channel.stop;
    channel.stop = () => { stopChannel(); clear(); };
    sound.addEventListener("ioError", clear);
}

const legacyButtonKeys = new WeakMap();
function makeButton(definition, node, parent, ancestry) {
    let state = 0, pointer = null, lastHit, hitCopy, inside = false, enabled = true, useHandCursor = true;
    const drawing = element("g"), hitArea = element("g", { opacity: 0 });
    drawing.style.pointerEvents = "none";
    drawing.setAttribute("data-flash-decoration", "");
    hitArea.setAttribute("data-flash-hit", "");
    node.append(drawing, hitArea);
    const view = {};
    const states = [];
    const getState = index => {
        if (index in states) return states[index];
        const rows = definition.states[index];
        if (!rows.length) return states[index] = null;
        if (rows.length === 1) return states[index] = parent.makeLayer(rows[0], ancestry).view;
        const group = scriptSprite("Sprite");
        const target = displayNodes.get(group);
        for (const row of rows) target.append(parent.makeLayer(row, ancestry).node);
        return states[index] = group;
    };
    const originalHit = getState(3) ?? getState(0);
    const select = value => {
        state = value;
        const image = displayNodes.get(getState(state) ?? getState(0));
        if (drawing.firstChild !== (image ?? null)) drawing.replaceChildren(...(image ? [image] : []));
        const hit = displayNodes.get(getState(3) ?? originalHit);
        if (hit !== lastHit) {
            hitCopy = hit ? cloneDisplay(hit) : null;
            hitArea.replaceChildren(...(hitCopy ? [hitCopy] : []));
            lastHit = hit;
        }
    };
    for (const [index, key] of ["upState", "overState", "downState", "hitTestState"].entries())
        Object.defineProperty(view, key, { get: () => getState(index), set: value => { states[index] = value; select(state); } });
    const appearance = () => {
        hitArea.style.pointerEvents = enabled ? "" : "none";
        hitArea.toggleAttribute("data-flash-decoration", !enabled);
        node.style.cursor = enabled && useHandCursor ? "pointer" : "default";
    };
    Object.defineProperties(view, {
        enabled: { get: () => enabled, set: value => { enabled = Boolean(value); appearance(); } },
        useHandCursor: { get: () => useHandCursor, set: value => { useHandCursor = Boolean(value); appearance(); } },
    });
    select(0);
    const fire = index => parent.run(definition.handlers[index]);
    if (definition.keys && Object.keys(definition.keys).length) {
        node.setAttribute("data-avm1-keys", "");
        legacyButtonKeys.set(node, key => { if (enabled) parent.run(definition.keys[key]); });
    }
    node.setAttribute("role", "button");
    node.setAttribute("tabindex", "0");
    node.addEventListener("pointerenter", event => {
        inside = true;
        if (event.buttons & 1 && pointer === null && enabled && displayViews.get(node)?.trackAsMenu) {
            pointer = event.pointerId;
            window.addEventListener("pointerup", release);
            window.addEventListener("pointercancel", release);
        }
        if (pointer === null) { select(1); fire(2); }
        else { select(2); fire(6); }
    });
    node.addEventListener("pointerleave", () => {
        inside = false;
        select(0);
        fire(pointer === null ? 3 : 5);
    });
    const release = event => {
        if (pointer !== event.pointerId) return;
        pointer = null;
        window.removeEventListener("pointerup", release);
        window.removeEventListener("pointercancel", release);
        select(inside ? 1 : 0);
        if (!enabled || event.type === "pointercancel") return;
        fire(inside ? 0 : 4);
        if (inside) node.dispatchEvent(new MouseEvent("click", event));
    };
    node.addEventListener("pointerdown", event => {
        if (event.button !== 0 || !enabled) return;
        inside = true;
        pointer = event.pointerId;
        select(2);
        fire(1);
        window.addEventListener("pointerup", release);
        window.addEventListener("pointercancel", release);
    });
    node.addEventListener("pointerup", release);
    node.addEventListener("click", event => {
        // Flash activates this button on release even when the browser retargets its native click.
        if (event.isTrusted && event.detail > 0) { event.preventDefault(); event.stopImmediatePropagation(); }
    }, true);
    node.addEventListener("keydown", event => {
        if (!event.repeat && enabled && (event.key === "Enter" || event.key === " ")) {
            event.preventDefault();
            fire(0);
            node.dispatchEvent(new MouseEvent("click", { bubbles: true, cancelable: true }));
        }
    });
    return view;
}

)JS" R"JS(
const coordinates = new Set(["x", "y", "alpha", "scaleX", "scaleY", "rotation"]);
const visualProperties = new Set([...coordinates, "visible", "text", "name", "blendMode"]);
const blendModes = { add: "plus-lighter", layer: "isolate", hardlight: "hard-light" };
function displayBlend(node, mode) {
    if (mode !== "shader") blendKernels.delete(node);
    const composite = mode === "alpha" || mode === "erase";
    const previous = node.getAttribute("data-flash-composite");
    if (composite && previous !== mode) node.setAttribute("data-flash-composite", mode);
    else if (!composite && previous) node.removeAttribute("data-flash-composite");
    const isolation = mode === "isolate" ? "isolate" : "";
    if (node.style.isolation !== isolation) node.style.isolation = isolation;
    const blend = !composite && mode && mode !== "normal" && mode !== "isolate" ? mode : "";
    if (node.style.mixBlendMode !== blend) node.style.mixBlendMode = blend;
    if (node.parentElement && (composite || previous)) updateBlendMask(node.parentElement);
}
const displayViews = new WeakMap();
const displayTypes = new WeakMap();
const displayNodes = new WeakMap();
const displayParents = new WeakMap();
const displayOwners = new WeakMap();
const displayLists = new WeakMap();
const scriptedNodes = new Set();
const scriptedReferences = new WeakMap();
function trackScriptedNode(node) {
    if (scriptedReferences.has(node)) return;
    const reference = new WeakRef(node);
    scriptedReferences.set(node, reference);
    scriptedNodes.add(reference);
}

function untrackScriptedNode(node) {
    const reference = scriptedReferences.get(node);
    if (reference) scriptedNodes.delete(reference);
    scriptedReferences.delete(node);
}
// Flash broadcasts ENTER_FRAME to display objects even when they are off stage.
const frameListeners = new Set();
const frameReferences = new WeakMap();
const renderListeners = new Set();
const renderReferences = new WeakMap();
let renderRequested = false;
const authoredClips = new WeakMap();
const scriptMasks = new WeakMap();
const activeScriptMasks = new Set();
const blendMasks = new WeakMap();
const maskElements = new FinalizationRegistry(mask => mask.remove());
const maskSources = new WeakMap();
const reportedErrors = new Set();
const eventKinds = new WeakMap();
const eventDispatchers = new WeakSet();
const eventObjects = new WeakMap();
const objectEvents = new WeakMap();
const activeEvents = new WeakMap();
const generatedEventKinds = new Map(Object.entries({
    link: "TextEvent", textInput: "TextEvent", timer: "TimerEvent", timerComplete: "TimerEvent",
    progress: "ProgressEvent", socketData: "ProgressEvent", data: "DataEvent", uploadCompleteData: "DataEvent", status: "StatusEvent",
    httpStatus: "HTTPStatusEvent", httpResponseStatus: "HTTPStatusEvent",
    ioError: "IOErrorEvent", securityError: "SecurityErrorEvent", asyncError: "AsyncErrorEvent", netStatus: "NetStatusEvent",
    sampleData: "SampleDataEvent", sync: "SyncEvent",
}));
const metadataPayloads = new WeakMap();
const flashEvents = flashEventObjects({
    argumentError: as3Errors.ArgumentError,
    wrap(type, value) {
        if (type === "flash.media.AVPlayState") return nativeObject("AVPlayState", value);
        if (type === "flash.net.drm.DRMContentData") {
            if (!(value instanceof ByteArray)) throw new as3Errors.ArgumentError("Métadonnées manquantes.", 2004);
            if (!value.length) throw new as3Errors.ArgumentError("Métadonnées vides.", 3314);
            // Preserve the opaque payload without requesting a license or consuming the caller's buffer.
            const content = nativeObject("DRMContentData",value);
            metadataPayloads.set(content, value.bytes());
            return content;
        }
        return value;
    },
    associate(view, kind, event) {
        event ??= scriptEvent(view.type, view.bubbles, view.cancelable, undefined, kind);
        eventKinds.set(view, kind);
        eventObjects.set(event, view);
        objectEvents.set(view, event);
    },
    current: view => activeEvents.get(view) ?? objectEvents.get(view),
    viewOf: node => displayViews.get(node) ?? displayObjectFor(node),
    toStage(target, x, y) {
        const node = displayNodes.get(target);
        return node && node !== stage ? transformPoint({x, y}, node, stage) : {x, y};
    },
    update: updateAfterEvent,
});
const domEvent = type => ({
    mouseDown: "mousedown", mouseUp: "mouseup", mouseMove: "mousemove", doubleClick: "dblclick",
    mouseOver: "mouseover", mouseOut: "mouseout", rollOver: "pointerenter", rollOut: "pointerleave", mouseWheel: "wheel",
    keyDown: "keydown", keyUp: "keyup", focusIn: "focusin", focusOut: "focusout",
}[type] ?? type);

function displayObjectFor(node) {
    for (let current = node; current; current = current.parentElement) {
        const view = displayViews.get(current);
        if (view) return view;
    }
    return null;
}

let pointerX = 0, pointerY = 0;
let pointerEditor;
const trackPointer = event => { pointerX = event.clientX; pointerY = event.clientY; };
for (const type of ["pointermove", "pointerdown", "pointerup"])
    stage.addEventListener(type, trackPointer, { capture: true, passive: true });

const clickTargets = new WeakSet();
let pressedClip, releasedClip;
const clickOwner = event => event.composedPath().find(node => clickTargets.has(node));
stage.addEventListener("pointerdown", event => {
    if (event.isPrimary && event.button === 0) pressedClip = clickOwner(event);
}, true);
stage.addEventListener("pointercancel", event => { if (event.isPrimary) pressedClip = null; }, true);
stage.addEventListener("pointerup", event => {
    if (!event.isPrimary || event.button !== 0) return;
    const target = pressedClip;
    pressedClip = null;
    if (!target || target !== clickOwner(event)) return;
    const release = { target };
    releasedClip = release;
    // A MovieClip can swap its drawing during a press and lose the DOM click.
    setTimeout(() => {
        if (releasedClip !== release) return;
        releasedClip = null;
        if (target.isConnected) target.dispatchEvent(new MouseEvent("click", event));
    }, 0);
}, true);
stage.addEventListener("click", event => {
    if (releasedClip?.target === clickOwner(event)) releasedClip = null;
}, true);

const identityDisplayMatrix = new DOMMatrixReadOnly();
const localDisplayMatrices = new WeakMap(), worldDisplayMatrices = new WeakMap(), inverseDisplayMatrices = new WeakMap();
let screenToStage;
const invalidateViewport = () => { screenToStage = undefined; };
window.addEventListener("resize", invalidateViewport);
window.addEventListener("scroll", invalidateViewport, true);
window.visualViewport?.addEventListener("resize", invalidateViewport);
window.visualViewport?.addEventListener("scroll", invalidateViewport);

function inverseDisplayMatrix(matrix) {
    if (!matrix || matrix === identityDisplayMatrix) return matrix;
    let inverse = inverseDisplayMatrices.get(matrix);
    if (!inverse) {
        inverse = matrix.inverse();
        inverseDisplayMatrices.set(matrix, inverse);
    }
    return inverse;
}

function worldDisplayMatrix(node, includeScroll = true) {
    if (!node || node === stage) return identityDisplayMatrix;
    if (!(node instanceof SVGGraphicsElement) || node.localName === "svg") return null;
    const ancestor = worldDisplayMatrix(node.parentElement, includeScroll);
    if (!ancestor) return null;
    const local = includeScroll ? scrolledMatrix(node) : localDisplayMatrix(node);
    if (local === identityDisplayMatrix) return ancestor;
    if (ancestor === identityDisplayMatrix) return local;
    const existing = worldDisplayMatrices.get(node);
    if (existing?.local === local && existing.ancestor === ancestor) return existing.matrix;
    const matrix = ancestor.multiply(local);
    worldDisplayMatrices.set(node, { local, ancestor, matrix });
    return matrix;
}

function relativeDisplayMatrix(from, to) {
    if (from === to) return identityDisplayMatrix;
    const source = from.isConnected && worldDisplayMatrix(from);
    const destination = to.isConnected && worldDisplayMatrix(to);
    if (source && destination)
        return destination === identityDisplayMatrix ? source : inverseDisplayMatrix(destination).multiply(source);
    const screen = from.getScreenCTM(), screenToDestination = to.getScreenCTM()?.inverse();
    return screen && screenToDestination ? screenToDestination.multiply(screen) : null;
}

function positionIn(node, clientX = pointerX, clientY = pointerY) {
    const world = worldDisplayMatrix(node);
    if (world) {
        screenToStage ??= stage.getScreenCTM()?.inverse();
        if (!screenToStage) return new Point();
        const x = screenToStage.a * clientX + screenToStage.c * clientY + screenToStage.e;
        const y = screenToStage.b * clientX + screenToStage.d * clientY + screenToStage.f;
        const local = inverseDisplayMatrix(world);
        return new Point((local.a * x + local.c * y + local.e) / 20, (local.b * x + local.d * y + local.f) / 20);
    }
    const screen = node.getScreenCTM()?.inverse();
    return screen ? new Point((screen.a * clientX + screen.c * clientY + screen.e) / 20,
        (screen.b * clientX + screen.d * clientY + screen.f) / 20) : new Point();
}

function transformPoint(point, from, to) {
    const matrix = relativeDisplayMatrix(from, to);
    if (!matrix || !Number.isFinite(matrix.a)) return new Point(point.x, point.y);
    return new Point(matrix.a * point.x + matrix.c * point.y + matrix.e / 20,
        matrix.b * point.x + matrix.d * point.y + matrix.f / 20);
}

function updateAfterEvent() {
    invalidateViewport();
}

function initializePointer(node) {
    node.dataset.flashMouse = "on";
    node.toggleAttribute("data-flash-no-children", false);
}

function pointerAccess(node, interactive, metadataSource) {
    let enabled = true, children = true;
    const update = () => {
        if (interactive || !enabled) node.dataset.flashMouse = !enabled ? "off" : children ? "on" : "self";
        else delete node.dataset.flashMouse;
        node.toggleAttribute("data-flash-no-children", !children);
    };
    const access = {
        get mouseEnabled() { return enabled; },
        set mouseEnabled(value) { if (enabled !== Boolean(value)) { enabled = Boolean(value); update(); } },
        get mouseChildren() { return children; },
        set mouseChildren(value) { if (children !== Boolean(value)) { children = Boolean(value); update(); } },
    };
    if (interactive) {
        installContextMenuProperty(access, node);
        installInputProperties(access, node);
    }
    installDisplayAccessibility(access, node, interactive, metadataSource);
    return access;
}

function installInputProperties(access, node) {
    let doubleClickEnabled = false, focusRect = null, tabEnabled, tabIndex = -1, tabChildren = true;
    let needsSoftKeyboard = false, softKeyboardArea = null;
    const automaticTab = () => {
        const view = displayViews.get(node), kind = displayTypes.get(view);
        return kind === "SimpleButton" || (kind === "TextField" && view.type === "input") || Boolean(view?.buttonMode);
    };
    const notify = name => node.dispatchEvent(scriptEvent(name, true));
    Object.defineProperties(access, {
        doubleClickEnabled: {get: () => doubleClickEnabled, set: value => { doubleClickEnabled = Boolean(value); }},
        focusRect: {get: () => focusRect, set(value) {
            focusRect = value == null ? null : value === true;
            if (focusRect == null) node.removeAttribute("data-flash-focus-rect");
            else node.setAttribute("data-flash-focus-rect", String(focusRect));
        }},
        tabEnabled: {get: () => tabEnabled ?? automaticTab(), set(value) {
            const previous = tabEnabled ?? automaticTab();
            tabEnabled = Boolean(value);
            if (previous !== tabEnabled) notify("tabEnabledChange");
        }},
        tabIndex: {get: () => tabIndex, set(value) {
            const next = value | 0;
            if (next < -1) throw new as3Errors.RangeError("Indice de tabulation invalide.", 2027);
            if (next === tabIndex) return;
            tabIndex = next;
            notify("tabIndexChange");
        }},
        tabChildren: {get: () => tabChildren, set(value) {
            const next = Boolean(value);
            if (next === tabChildren) return;
            tabChildren = next;
            notify("tabChildrenChange");
        }},
        needsSoftKeyboard: {get: () => needsSoftKeyboard, set: value => { needsSoftKeyboard = Boolean(value); }},
        softKeyboardInputAreaOfInterest: {get: () => softKeyboardArea, set: value => { softKeyboardArea = value ?? null; }},
        requestSoftKeyboard: {value() {
            const keyboard = navigator.virtualKeyboard, view = displayViews.get(node);
            const editable = displayTypes.get(view) === "TextField" && view.type === "input";
            if ((!editable && !needsSoftKeyboard) || !keyboard?.show || !node.isConnected ||
                !matchMedia("(any-pointer: coarse)").matches) return false;
            focusDisplayObject(view);
            const element = document.activeElement;
            if (!node.contains(element) || !element.matches("input,textarea,[contenteditable=true],[contenteditable=plaintext-only]"))
                return false;
            try { keyboard.show(); return true; } catch { return false; }
        }},
    });
}

function interactiveTarget(node) {
    for (let cursor = node; cursor; cursor = cursor.parentElement) {
        const view = displayViews.get(cursor);
        if (classHooks.isType(view, "InteractiveObject")) return view;
        if (cursor === stage) break;
    }
    return null;
}

stage.addEventListener("dblclick", event => {
    if (event instanceof MouseEvent && !interactiveTarget(event.target)?.doubleClickEnabled)
        event.stopImmediatePropagation();
}, true);

const pointerEvents = new Set(["click", "dblclick", "mousedown", "mouseup", "mousemove", "mouseover", "mouseout",
    "pointerenter", "pointerleave", "wheel"]);

function scriptProblem(error) {
    const message = error instanceof Error ? error.message : String(error);
    if (!reportedErrors.has(message)) {
        reportedErrors.add(message);
        console.error(error);
    }
}

let reportingUncaught = false;
function scriptListenerError(error, node, callback) {
    if (!reportingUncaught) {
        const receiver = convertedMethodReceiver(callback) ?? displayViews.get(node);
        const info = receiver && "loaderInfo" in Object(receiver) ? receiver.loaderInfo ?? loaderInfo : loaderInfo;
        const handlers = [info.uncaughtErrorEvents, info.loader?.uncaughtErrorEvents];
        if (info !== loaderInfo) handlers.push(loaderInfo.uncaughtErrorEvents);
        reportingUncaught = true;
        try {
            for (const events of handlers) {
                if (!events?.hasEventListener("uncaughtError")) continue;
                const event = flashEvents.construct("UncaughtErrorEvent", ["uncaughtError", true, true, error]);
                if (!events.dispatchEvent(event)) return;
            }
        } finally { reportingUncaught = false; }
    }
    scriptProblem(error);
}

function scriptEvent(type, bubbles = false, cancelable = false, detail, kind = generatedEventKinds.get(type) ?? "Event") {
    const event = new CustomEvent(domEvent(type), { bubbles, cancelable, detail });
    eventKinds.set(event, kind);
    return event;
}

function eventKind(event) {
    return eventKinds.get(event) ??
        (event instanceof MouseEvent ? "MouseEvent" : event instanceof KeyboardEvent ? "KeyboardEvent" :
            event instanceof FocusEvent ? "FocusEvent" : event instanceof Event ? "Event" : null);
}

function isEvent(value, type) {
    for (let kind = eventKind(value); kind; kind = kind === "Event" ? null : eventParent(kind))
        if (kind === type) return true;
    return false;
}

function inheritedEvent() {
    let view, event, flashType;
    const active = () => activeEvents.get(view) ?? event;
    return {
        bindView(instance) { view = instance; },
        initialize(type, bubbles, cancelable) {
            flashType = type;
            event = scriptEvent(type, bubbles, cancelable, undefined, "Event");
            eventKinds.set(view, "Event");
            eventObjects.set(event, view);
            objectEvents.set(view, event);
        },
        get type() { return flashType; },
        get bubbles() { return event?.bubbles ?? false; },
        get cancelable() { return event?.cancelable ?? false; },
        get target() { return displayViews.get(active()?.target) ?? displayObjectFor(active()?.target); },
        get currentTarget() { return displayViews.get(active()?.currentTarget) ?? null; },
        get eventPhase() { return active()?.eventPhase || 2; },
        formatToString: formatEvent,
        toString() { return formatEvent.call(view, "Event", "type", "bubbles", "cancelable", "eventPhase"); },
        clone() { return flashEvents.construct("Event", [flashType, event?.bubbles, event?.cancelable]); },
        preventDefault() { active()?.preventDefault(); },
        isDefaultPrevented() { return active()?.defaultPrevented ?? false; },
        stopPropagation() { active()?.stopPropagation(); },
        stopImmediatePropagation() { active()?.stopImmediatePropagation(); },
    };
}

)JS" R"JS(const bitmapCacheRequests = new WeakSet();
const bitmapCached = node => bitmapCacheRequests.has(node) || node.hasAttribute("data-flash-effects");
const setBitmapCache = (node, value) => value ? bitmapCacheRequests.add(node) : bitmapCacheRequests.delete(node);

function changeMask(target, view) {
    const prior = scriptMasks.get(target);
    const node = displayNodes.get(view);
    if (prior?.node === node) return;
    if (prior) {
        prior.definition.remove();
        target.removeAttribute(prior.attribute);
        activeScriptMasks.delete(prior.handle);
        prior.observer.disconnect();
        const count = maskSources.get(prior.node) - 1;
        if (count) maskSources.set(prior.node, count);
        else { maskSources.delete(prior.node); prior.node.style.removeProperty("visibility"); }
        scriptMasks.delete(target);
    }
    if (!node || node === target || node.contains(target)) return;
    const id = "script-mask-" + (++masks);
    const definition = element("mask", { id, "mask-type": "alpha", maskUnits: "userSpaceOnUse",
        x: "-1000000", y: "-1000000", width: "2000000", height: "2000000" });
    symbols.append(definition);
    const entry = { view, node, definition, attribute: "mask", target: new WeakRef(target), dirty: true, matrix: null };
    entry.handle = { ref: new WeakRef(entry), definition, source: new WeakRef(node) };
    entry.changed = records => records.some(record => record.target !== node || record.attributeName !== "transform");
    entry.observer = new MutationObserver(records => { if (entry.changed(records)) entry.dirty = true; });
    entry.observer.observe(node, { attributes: true, childList: true, subtree: true, characterData: true });
    scriptMasks.set(target, entry);
    activeScriptMasks.add(entry.handle);
    maskSources.set(node, 1 + (maskSources.get(node) ?? 0));
    node.style.visibility = "hidden";
    target.setAttribute("mask", "url(#" + id + ")");
}

const scriptDrawings = new WeakMap();

function vectorClipShape(node) {
    const drawing = scriptDrawings.get(node), shape = drawing?.firstElementChild;
    if (!shape || drawing.childElementCount !== 1 || node.childElementCount !== 2 ||
        node.lastElementChild.childElementCount || node.hasAttribute("mask") || node.hasAttribute("clip-path") ||
        !["path", "rect", "circle", "ellipse"].includes(shape.localName) ||
        shape.getAttribute("fill") === "none") return null;
    return shape;
}

function updateScriptMasks() {
    for (const handle of activeScriptMasks) {
        const entry = handle.ref.deref();
        const target = entry?.target.deref();
        if (!target) {
            entry?.observer.disconnect();
            handle.definition.remove();
            activeScriptMasks.delete(handle);
            const source = handle.source.deref();
            if (!source) continue;
            const count = maskSources.get(source) - 1;
            if (count) maskSources.set(source, count);
            else { maskSources.delete(source); source.style.removeProperty("visibility"); }
            continue;
        }
        if (!target.isConnected) continue;
        const alpha = bitmapCached(target) && bitmapCached(entry.node);
        const dirty = entry.dirty || alpha !== entry.alpha || entry.changed(entry.observer.takeRecords());
        const sameParent = target.parentNode === entry.node.parentNode;
        const destination = sameParent ? localDisplayMatrix(target) : worldDisplayMatrix(target);
        const source = sameParent || !entry.node.isConnected ? localDisplayMatrix(entry.node) : worldDisplayMatrix(entry.node);
        if (!destination || !source || (!dirty && destination === entry.destination && source === entry.source)) continue;
        const inverse = inverseDisplayMatrix(destination);
        const relative = inverse === identityDisplayMatrix ? source : inverse.multiply(source);
        const values = [relative.a, relative.b, relative.c, relative.d, relative.e, relative.f];
        if (!values.every(Number.isFinite)) continue;
        if (dirty) {
            const shape = alpha ? null : vectorClipShape(entry.node);
            const attribute = shape ? "clip-path" : "mask";
            if (attribute !== entry.attribute) {
                const id = entry.definition.id;
                const definition = shape ? element("clipPath", { id, clipPathUnits: "userSpaceOnUse" }) :
                    element("mask", { id, "mask-type": "alpha", maskUnits: "userSpaceOnUse",
                        x: "-1000000", y: "-1000000", width: "2000000", height: "2000000" });
                entry.definition.replaceWith(definition);
                entry.definition = handle.definition = definition;
                target.removeAttribute(entry.attribute);
                entry.attribute = attribute;
                target.setAttribute(attribute, "url(#" + id + ")");
            }
            entry.graphic = shape ? shape.cloneNode(false) : cloneMaskGraphic(entry.node, alpha);
            if (shape) {
                const rule = shape.getAttribute("fill-rule");
                if (rule) entry.graphic.setAttribute("clip-rule", rule);
            } else {
                // A Flash mask can be hidden on the display list and still clip its target.
                entry.graphic.removeAttribute("display");
                entry.graphic.style.removeProperty("visibility");
            }
            entry.definition.replaceChildren(entry.graphic);
        }
        if (dirty || !entry.matrix || values.some((value, index) => value !== entry.matrix[index])) {
            entry.graphic.setAttribute("transform", "matrix(" + values.join(" ") + ")");
            entry.matrix = values;
        }
        entry.destination = destination;
        entry.source = source;
        entry.alpha = alpha;
        entry.dirty = false;
    }
}

function cloneMaskGraphic(node, alpha = true) {
    const copy = cloneDisplay(node);
    const originals = node.querySelectorAll("foreignObject");
    const surfaces = copy.querySelectorAll("foreignObject");
    for (let index = 0; index < originals.length; ++index) {
        const bitmap = bitmapSurfaces.get(originals[index])?.();
        if (!bitmap?.width || !bitmap.height) continue;
        const image = element("image", { href: bitmap.imageUrl() });
        for (const attr of ["x", "y", "width", "height", "transform"]) if (originals[index].hasAttribute(attr))
            image.setAttribute(attr, originals[index].getAttribute(attr));
        surfaces[index].replaceWith(image);
    }
    copy.removeAttribute("data-flash-composite");
    if (!alpha) {
        // Flash's vector masks use fill outlines. Only two bitmap-cached objects use alpha coverage.
        const vector = part => {
            part.removeAttribute("opacity");
            part.removeAttribute("filter");
            part.removeAttribute("data-flash-composed-color");
            part.style.removeProperty("filter");
            part.style.removeProperty("mix-blend-mode");
            part.removeAttribute("fill-opacity");
            part.setAttribute("stroke", "none");
            if (part.hasAttribute("fill") && part.getAttribute("fill") !== "none") part.setAttribute("fill", "#fff");
            if (part.localName === "use") {
                const asset = assetsById.get(part.getAttribute("href")?.slice(1))?.node;
                if (asset?.localName === "g") {
                    const outline = element("g");
                    if (part.hasAttribute("transform")) outline.setAttribute("transform", part.getAttribute("transform"));
                    for (const shape of asset.children) {
                        const geometry = shape.cloneNode(false);
                        vector(geometry);
                        outline.append(geometry);
                    }
                    part.replaceWith(outline);
                }
            } else if (part.localName !== "defs") {
                for (const child of [...part.children]) if (child instanceof SVGElement) vector(child);
            }
        };
        vector(copy);
    }
    return copy;
}

)JS" R"JS(function updateBlendMask(container) {
    const sources = [];
    for (let node = container.lastElementChild; node?.hasAttribute("data-flash-composite"); node = node.previousElementSibling)
        sources.unshift({ node, mode: node.getAttribute("data-flash-composite") });
    const previous = blendMasks.get(container);
    if (previous?.sources.length === sources.length &&
        sources.every(({ node, mode }, index) => previous.sources[index].node === node && previous.sources[index].mode === mode)) return;
    if (previous) {
        for (const observer of previous.observers) observer.disconnect();
        maskElements.unregister(previous.definitions);
        previous.definitions.remove();
        container.removeAttribute("mask");
        blendMasks.delete(container);
    }
    if (!sources.length || container.hasAttribute("mask")) return;
    // An alpha or erase layer contributes coverage, independently of its RGB channels.
    const extent = { x: -1000000, y: -1000000, width: 2000000, height: 2000000 };
    const definitions = element("g"), observers = [];
    const create = mode => {
        const mask = element("mask", { id: "blend-mask-" + (++masks),
            "mask-type": mode === "erase" ? "luminance" : "alpha", maskUnits: "userSpaceOnUse", ...extent });
        definitions.append(mask);
        return mask;
    };
    const coverage = element("rect", { ...extent, fill: "white" });
    let combined = coverage, single;
    for (const { node, mode } of sources) {
        const mask = single = create(mode);
        const draw = () => {
            const graphic = cloneMaskGraphic(node);
            if (mode === "erase") {
                const erase = element("g", { style: "filter:brightness(0)" });
                erase.append(graphic);
                mask.replaceChildren(element("rect", { ...extent, fill: "white" }), erase);
            } else mask.replaceChildren(graphic);
        };
        draw();
        const observer = new MutationObserver(draw);
        observer.observe(node, { attributes: true, childList: true, subtree: true });
        observers.push(observer);
        if (sources.length > 1) {
            const layer = element("g", { mask: "url(#" + mask.id + ")" });
            layer.append(combined);
            combined = layer;
        }
    }
    if (combined !== coverage) {
        single = create("alpha");
        single.append(combined);
    }
    blendMasks.set(container, { sources, definitions, observers });
    maskElements.register(container, definitions, definitions);
    symbols.append(definitions);
    container.setAttribute("mask", "url(#" + single.id + ")");
}

function property(layer, name) {
    if (Object.hasOwn(layer.overrides, name)) return layer.overrides[name];
    const [a, b, c, d, x, y] = layer.overrides.matrix ?? layer.row[2];
    switch (name) {
    case "x": return x / 20;
    case "y": return y / 20;
    case "scaleX": return Math.hypot(a, b);
    case "scaleY": return Math.hypot(c, d);
    case "rotation": return Math.atan2(b, a) * 180 / Math.PI;
    case "alpha": return layer.row[3];
    case "visible": return layer.row[6];
    case "blendMode": return layer.row[10] === "plus-lighter" ? "add" : layer.row[10] === "isolate" ? "layer" :
        layer.row[10] === "hard-light" ? "hardlight" : layer.row[10] || "normal";
    case "text": return layer.field?.text ?? "";
    }
}

let nextFocus;
const eventListenersByNode = new WeakMap();
// Reuse the serialized keys for common event names. Keep the original key
// semantics for coerced values and bound storage for custom event names.
const listenerKeys = [new Map(), new Map()];
function listenerKey(type, capture) {
    if (typeof type !== "string" || type.length > 64) return JSON.stringify([type, Boolean(capture)]);
    const cache = listenerKeys[capture ? 1 : 0];
    const known = cache.get(type);
    if (known !== undefined) return known;
    const key = JSON.stringify([type, Boolean(capture)]);
    if (cache.size < 128) cache.set(type, key);
    return key;
}
const isObserved = (listeners, type) => Boolean(listeners?.get(listenerKey(type, false))?.size ||
    listeners?.get(listenerKey(type, true))?.size);
function adaptEvent(event, type, node) {
    const kind = eventKind(event);
    const extra = event.detail;
    const fields = typeof extra === "string" ? {text: extra, data: extra} : {...extra};
    if (event instanceof KeyboardEvent) Object.assign(fields, {
        charCode: event.charCode || (event.key?.length === 1 ? event.key.charCodeAt(0) : 0),
        keyCode: event.keyCode, keyLocation: event.location, ctrlKey: event.ctrlKey,
        altKey: event.altKey, shiftKey: event.shiftKey,
    });
    if (event instanceof FocusEvent) fields.relatedObject = event.relatedTarget === stage ? null : displayObjectFor(event.relatedTarget);
    if (event instanceof MouseEvent && kind === "MouseEvent") {
        const target = displayObjectFor(event.target) ?? displayViews.get(node);
        const eventNode = displayNodes.get(target) ?? (node.getScreenCTM ? node : stage);
        const point = positionIn(eventNode, event.clientX, event.clientY);
        Object.assign(fields, {localX: point.x, localY: point.y,
            relatedObject: displayObjectFor(event.relatedTarget), buttonDown: Boolean(event.buttons & 1),
            delta: event instanceof WheelEvent ? Math.sign(-event.deltaY) * 3 : 0,
            movementX: event.movementX, movementY: event.movementY,
            ctrlKey: event.ctrlKey, altKey: event.altKey, shiftKey: event.shiftKey});
    }
    return flashEvents.fromDOM(kind, type, fields, event);
}
function eventView(node) {
    let listeners;
    const dispatcher = {
        addEventListener(type, callback, capture = false, priority = 0) {
            const eventType = domEvent(type);
            const key = listenerKey(eventType, capture);
            if (typeof callback !== "function") throw new TypeError("ActionScript: écouteur manquant");
            if (!listeners) eventListenersByNode.set(node, listeners = new Map());
            let byCallback = listeners.get(key);
            if (!byCallback) { byCallback = new Map(); listeners.set(key, byCallback); }
            if (byCallback.has(callback)) return;
            if (byCallback.size && pendingRemovals.size)
                suspendReplacedListener(node, dispatcher, byCallback, type, callback, capture);
            const transient = node === stage && (eventType === "mousemove" || eventType === "mouseup") ?
                displayNodes.get(convertedMethodReceiver(callback)) : null;
            const attached = transient?.isConnected ? transient : null;
            const handle = event => {
                if (attached && !attached.isConnected) {
                    node.removeEventListener(eventType, handle, Boolean(capture));
                    byCallback.delete(callback);
                    return;
                }
                if (eventType === "enterFrame" && event.target !== node) return;
                try {
                    if (event === frameEvent) {
                        const target = displayViews.get(node);
                        const view = { ...frameEventMethods, type, bubbles: false, cancelable: false, eventPhase: 2, currentTarget: target, target };
                        eventKinds.set(view, "Event");
                        callback(view);
                        return;
                    }
                    const view = eventObjects.get(event) ?? adaptEvent(event, type, node);
                    const previous = activeEvents.get(view), focus = nextFocus;
                    activeEvents.set(view, event);
                    flashEvents.recordTarget(view, displayViews.get(event.target) ?? displayObjectFor(event.target));
                    try {
                        if (eventType === "focusout") {
                        // The DOM briefly reports body as active during a native focus transfer.
                            nextFocus = { view: !event.relatedTarget || event.relatedTarget === stage ?
                                displayObjectFor(pointerEditor?.node) ?? view.relatedObject : view.relatedObject };
                        }
                        callback(view);
                    } finally {
                        if (previous) activeEvents.set(view, previous); else activeEvents.delete(view);
                        if (eventType === "focusout") nextFocus = focus;
                    }
                } catch (error) { scriptListenerError(error, node, callback); }
            };
            const precedesListener = byCallback.size && (priority | 0) > (byCallback.lowestPriority ?? 0);
            handle.priority = priority | 0;
            handle.type = type;
            byCallback.set(callback, handle);
            if (precedesListener) {
                for (const listener of byCallback.values()) node.removeEventListener(eventType, listener, Boolean(capture));
                const ordered = [...byCallback.values()].sort((a, b) => b.priority - a.priority);
                for (const listener of ordered) node.addEventListener(eventType, listener, Boolean(capture));
                byCallback.lowestPriority = ordered.at(-1).priority;
            } else {
                node.addEventListener(eventType, handle, Boolean(capture));
                byCallback.lowestPriority = handle.priority;
            }
            if (eventType === "click" && node instanceof SVGElement) clickTargets.add(node);
            if (pointerEvents.has(eventType) && node instanceof SVGElement && !node.hasAttribute("role"))
                node.setAttribute("data-flash-pointer-listener", "");
            if (node instanceof SVGElement && (eventType === "enterFrame" || eventType === "render")) {
                const references = eventType === "render" ? renderReferences : frameReferences;
                const targets = eventType === "render" ? renderListeners : frameListeners;
                if (!references.has(node)) {
                    const reference = new WeakRef(node);
                    references.set(node, reference);
                    targets.add(reference);
                    if (eventType === "enterFrame") trackNewFrameListener(node);
                }
            }
        },
        removeEventListener(type, callback, capture = false) {
            const eventType = domEvent(type);
            const byCallback = listeners?.get(listenerKey(eventType, capture));
            const handle = byCallback?.get(callback);
            if (handle) {
                node.removeEventListener(eventType, handle, Boolean(capture));
                byCallback.delete(callback);
                if (eventType === "click" && !isObserved(listeners, eventType))
                    clickTargets.delete(node);
                if (pointerEvents.has(eventType) && node instanceof SVGElement &&
                    ![...pointerEvents].some(type => isObserved(listeners, type)))
                    node.removeAttribute("data-flash-pointer-listener");
                if ((eventType === "enterFrame" || eventType === "render") && !isObserved(listeners, eventType)) {
                    const references = eventType === "render" ? renderReferences : frameReferences;
                    const targets = eventType === "render" ? renderListeners : frameListeners;
                    targets.delete(references.get(node));
                    references.delete(node);
                }
            } else {
                // An explicit unsubscribe while parked must survive reattachment.
                const saved = suspendedBindings.get(displayNodes.get(convertedMethodReceiver(callback)));
                const index = saved?.findIndex(item => item.callback === callback && item.target.deref() === dispatcher &&
                    domEvent(item.type) === eventType && Boolean(item.capture) === Boolean(capture));
                if (index >= 0) saved.splice(index, 1);
            }
        },
        dispatchEvent(event) {
            const original = objectEvents.get(event);
            if (original) {
                if (original.target !== null || original.eventPhase !== Event.NONE) event = event.clone();
                flashEvents.recordTarget(event, displayViews.get(node));
                event = objectEvents.get(event);
            } else if (!(event instanceof Event) && eventKinds.has(event))
                event = scriptEvent(event.type, event.bubbles, event.cancelable, event, eventKinds.get(event));
            return node.dispatchEvent(event);
        },
        hasEventListener(type) {
            return isObserved(listeners, domEvent(type));
        },
        willTrigger(type) {
            const name = domEvent(type);
            for (let target = node; target; target = target.parentNode)
                if (isObserved(eventListenersByNode.get(target), name)) return true;
            return false;
        },
    };
    return dispatcher;
}

)JS" R"JS(// A nested setter can synchronously create, discard and replace a display
// object before its first frame. Its bound methods on the old ancestors would
// otherwise retain it indefinitely and keep driving the same model twice.
// Only track the current turn. Off-stage clips normally receive ENTER_FRAME.
const newFrameListeners = new Map(), pendingRemovals = new Map();
const suspendedBindings = new WeakMap();
function trackNewFrameListener(node) {
    if (!newFrameListeners.size) queueMicrotask(() => {
        newFrameListeners.clear();
        pendingRemovals.clear();
    });
    newFrameListeners.set(node, null);
}
function rememberRemoval(container, node, index) {
    if (!newFrameListeners.has(node)) return;
    let slots = pendingRemovals.get(container);
    if (!slots) pendingRemovals.set(container, slots = new Map());
    slots.set(index, node);
}
function resumePlacement(container, node, index) {
    const saved = suspendedBindings.get(node);
    if (saved) {
        suspendedBindings.delete(node);
        const reference = frameReferences.get(node);
        if (reference) frameListeners.add(reference);
        for (const {target, type, callback, capture, priority} of saved)
            target.deref()?.addEventListener(type, callback, capture, priority);
    }
    const slots = pendingRemovals.get(container);
    const prior = slots?.get(index);
    if (!prior) return;
    slots.delete(index);
    if (prior !== node && newFrameListeners.has(node)) newFrameListeners.set(node, prior);
}
function suspendReplacedListener(node, dispatcher, listeners, type, callback, capture) {
    const receiver = displayNodes.get(convertedMethodReceiver(callback));
    const prior = newFrameListeners.get(receiver);
    if (!prior || prior.parentNode || displayOwners.has(prior) || !node.contains?.(receiver)) return;
    const previous = boundMethodOn(callback, displayViews.get(prior));
    const handle = listeners.get(previous);
    if (!handle) return;
    let saved = suspendedBindings.get(prior);
    if (!saved) {
        suspendedBindings.set(prior, saved = []);
        frameListeners.delete(frameReferences.get(prior));
    }
    saved.push({target: new WeakRef(dispatcher), type: handle.type, callback: previous, capture, priority: handle.priority});
    dispatcher.removeEventListener(type, previous, capture);
}

function reconcileChildren(container, nodes) {
    container = resizeGrids.get(container)?.source ?? container;
    if (container.childNodes.length === nodes.length) {
        let child = container.firstChild;
        for (let index = 0; index < nodes.length && child === nodes[index]; ++index) child = child.nextSibling;
        if (!child && !blendMasks.has(container) && !container.lastElementChild?.hasAttribute("data-flash-composite")) return;
    }
    const retained = new Set(nodes);
    for (let child = container.firstChild; child;) {
        const next = child.nextSibling;
        if (!retained.has(child)) child.remove();
        child = next;
    }
    let next = container.firstChild;
    for (const node of nodes) {
        if (node === next) next = next.nextSibling;
        else if (node.parentNode === container && container.moveBefore) container.moveBefore(node, next);
        else container.insertBefore(node, next);
    }
    if (blendMasks.has(container) || container.lastElementChild?.hasAttribute("data-flash-composite")) updateBlendMask(container);
}

function displayChildren(container, owner, repaint) {
    const order = [];
    let suppressed, removing, timeline, names, removalBatch = 0;
    const render = repaint ?? (() => reconcileChildren(container, order.map(view => displayNodes.get(view))));
    const updateBlend = () => {
        if (blendMasks.has(container) || container.lastElementChild?.hasAttribute("data-flash-composite"))
            updateBlendMask(container);
    };
    const checkedIndex = (index, end) => {
        index = Number(index);
        if (!Number.isInteger(index) || index < 0 || index >= end)
            throw new as3Errors.RangeError("Index d’enfant hors limites.", 2006);
        return index;
    };
    const list = {
        order,
        invalidateNames() { names = undefined; },
        addChild(view) { return list.addChildAt(view, order.length); },
        addChildAt(view, index) {
            const node = displayNodes.get(view);
            if (!node || node.contains(container)) throw new TypeError("Objet d’affichage incompatible.");
            view = displayViews.get(node) ?? view;
            index = checkedIndex(index, order.length + 1);
            const previous = displayOwners.get(node);
            if (previous === list) order.splice(order.indexOf(view), 1);
            else if (previous) previous.removeChild(view);
            order.splice(index, 0, view);
            list.invalidateNames();
            suppressed?.delete(view);
            displayParents.set(node, owner);
            displayOwners.set(node, list);
            if (repaint) render();
            else {
                const next = displayNodes.get(order[index + 1]) ?? null;
                if (node.parentNode === container && container.moveBefore) container.moveBefore(node, next);
                else container.insertBefore(node, next);
                updateBlend();
            }
            if (previous !== list) {
                resumePlacement(container, node, index);
                const clip = authoredClips.get(node);
                if (clip) {
                    trackScriptedNode(node);
                    clip.initializeTree();
                }
                node.dispatchEvent(scriptEvent("added", true));
                if (container.isConnected) {
                    node.dispatchEvent(scriptEvent("addedToStage"));
                }
            }
            return view;
        },
        removeChild(view) {
            const node = displayNodes.get(view);
            view = displayViews.get(node) ?? view;
            if (removing?.has(node)) return view;
            list.getChildIndex(view);
            (removing ??= new Set()).add(node);
            try {
                node.dispatchEvent(scriptEvent("removed", true));
                if (container.isConnected && displayOwners.get(node) === list) node.dispatchEvent(scriptEvent("removedFromStage"));
            } finally { removing.delete(node); }
            const index = order.indexOf(view);
            if (index >= 0) order.splice(index, 1);
            list.invalidateNames();
            if (timeline?.has(view)) (suppressed ??= new Set()).add(view);
            if (displayOwners.get(node) === list) {
                rememberRemoval(container, node, index);
                node.remove();
                untrackScriptedNode(node);
                displayParents.delete(node);
                displayOwners.delete(node);
            }
            if (!removalBatch) {
                if (repaint) render();
                else updateBlend();
            }
            return view;
        },
        removeChildAt(index) { return list.removeChild(list.getChildAt(index)); },
        removeChildren(beginIndex = 0, endIndex = 0x7fffffff) {
            const begin = beginIndex | 0, end = endIndex | 0;
            if (begin < 0 || end < begin || (end !== 0x7fffffff && end >= order.length) ||
                (order.length ? begin >= order.length : begin !== 0))
                throw new as3Errors.RangeError("Plage d’enfants hors limites.", 2006);
            const snapshot = order.slice(begin, end + 1);
            removalBatch++;
            try {
                for (const view of snapshot)
                    if (displayOwners.get(displayNodes.get(view)) === list) list.removeChild(view);
            } finally {
                if (--removalBatch === 0 && snapshot.length) {
                    if (repaint) render();
                    else updateBlend();
                }
            }
        },
        getObjectsUnderPoint(point) { return objectsUnderPoint(order, point); },
        areInaccessibleObjectsUnderPoint(point) {
            if (point == null) throw new as3Errors.TypeError("Point manquant.", 2007);
            // Only converted display objects sharing the host origin enter the display list.
            return false;
        },
        stopAllMovieClips() { stopDisplayTimelines(owner()); },
        getChildAt(index) { return order[checkedIndex(index, order.length)]; },
        getChildIndex(view) {
            const index = order.indexOf(displayViews.get(displayNodes.get(view)) ?? view);
            if (index < 0) throw new RangeError("L’objet n’est pas un enfant de ce conteneur.");
            return index;
        },
        setChildIndex(view, index) {
            index = checkedIndex(index, order.length);
            order.splice(list.getChildIndex(view), 1);
            order.splice(index, 0, view);
            list.invalidateNames();
            render();
        },
        swapChildrenAt(first, second) {
            checkedIndex(first, order.length);
            checkedIndex(second, order.length);
            [order[first], order[second]] = [order[second], order[first]];
            list.invalidateNames();
            render();
        },
        swapChildren(first, second) { list.swapChildrenAt(list.getChildIndex(first), list.getChildIndex(second)); },
        contains(view) {
            const node = displayNodes.get(view);
            return Boolean(node && (node === displayNodes.get(owner()) || container.contains(node) || order.includes(view)));
        },
        getChildByName(name) {
            if (!names) {
                names = new Map();
                for (const view of order) if (!names.has(view.name)) names.set(view.name, view);
            }
            return names.get(name) ?? null;
        },
        synchronize(current) {
            list.invalidateNames();
            const present = new Set(current);
            // The first placement is already in depth order. Inserting each
            // child after its predecessor would search the growing list again.
            if (!order.length && !suppressed?.size) {
                for (const view of current) {
                    const node = displayNodes.get(view);
                    order.push(view);
                    displayParents.set(node, owner);
                    displayOwners.set(node, list);
                }
                timeline = present;
                return;
            }
            for (let index = order.length - 1; index >= 0; --index) {
                const view = order[index];
                if (!timeline?.has(view) || present.has(view)) continue;
                const node = displayNodes.get(view);
                if (displayOwners.get(node) === list) {
                    displayOwners.delete(node);
                    displayParents.delete(node);
                }
                order.splice(index, 1);
            }
            if (suppressed) for (const view of suppressed) if (!present.has(view)) suppressed.delete(view);
            const positions = new Set(order);
            const following = new Array(current.length);
            let next;
            for (let index = current.length - 1; index >= 0; --index) {
                following[index] = next;
                if (positions.has(current[index])) next = current[index];
            }
            let previous;
            for (let index = 0; index < current.length; ++index) {
                const view = current[index];
                if (suppressed?.has(view)) continue;
                if (!positions.has(view)) {
                    const node = displayNodes.get(view);
                    const next = following[index];
                    order.splice(next ? order.indexOf(next) : previous ? order.indexOf(previous) + 1 : 0, 0, view);
                    displayParents.set(node, owner);
                    displayOwners.set(node, list);
                }
                previous = view;
            }
            timeline = present;
        },
    };
    return list;
}

)JS" R"JS(const graphicsContexts = new WeakMap();
const graphicsPaintTypes = new Set(["GraphicsSolidFill", "GraphicsGradientFill", "GraphicsBitmapFill", "GraphicsShaderFill", "GraphicsEndFill"]);
const blendKernels = new WeakMap(), shaderFilters = new WeakMap();
function trackShaderFilters(node, effects) {
    const kernels = effects.filter(effect => displayTypes.get(effect) === "ShaderFilter" && effect.shader);
    if (kernels.length) shaderFilters.set(node, kernels);
    else shaderFilters.delete(node);
}

function shaderFilter(shader = null) {
    const filter = {shader, clone() { return null; }};
    for (const name of ["topExtension", "leftExtension", "bottomExtension", "rightExtension"]) {
        let amount = 0;
        Object.defineProperty(filter, name, {enumerable: true, get: () => amount, set(value) {
            if ((value | 0) < 0) throw new RangeError("Extension de filtre négative.");
            amount = value | 0;
        }});
    }
    return filter;
}
function applyShaderLayer(canvas, filters) {
    const layer = new BitmapData(canvas.width, canvas.height, true, 0, canvas);
    try {
        for (const filter of filters) layer.applyFilter(layer, layer.rect, new Point(), filter);
        const context = canvas.getContext("2d");
        context.save();
        context.resetTransform();
        context.globalCompositeOperation = "copy";
        context.drawImage(layer.canvas, 0, 0);
        context.restore();
    } finally { layer.dispose(); }
}
const texturedMeshes = new WeakMap();
const texturedMeshRedraws = new WeakMap();

function graphicsChoice(value, choices, property) {
    value = String(value);
    if (!choices.includes(value)) throw new as3Errors.ArgumentError("Valeur de " + property + " invalide : " + value, 2008);
    return value;
}

class GraphicsPath {
    #winding;
    constructor(commands = null, data = null, winding = "evenOdd") {
        this.commands = commands;
        this.data = data;
        this.winding = winding;
    }
    get winding() { return this.#winding; }
    set winding(value) { this.#winding = graphicsChoice(value, ["evenOdd", "nonZero"], "winding"); }
    #append(command, coordinates) {
        (this.commands ??= typedVector("int", 0, false)).push(command);
        (this.data ??= typedVector("Number", 0, false)).push(...coordinates);
    }
    moveTo(x, y) { this.#append(1, [x, y]); }
    lineTo(x, y) { this.#append(2, [x, y]); }
    curveTo(cx, cy, x, y) { this.#append(3, [cx, cy, x, y]); }
    wideMoveTo(x, y) { this.#append(4, [0, 0, x, y]); }
    wideLineTo(x, y) { this.#append(5, [0, 0, x, y]); }
    cubicCurveTo(cx1, cy1, cx2, cy2, x, y) { this.#append(6, [cx1, cy1, cx2, cy2, x, y]); }
}

function graphicsGradientFill(type = "linear", colors = null, alphas = null, ratios = null, matrix = null,
    spreadMethod = "pad", interpolationMethod = "rgb", focalPointRatio = 0) {
    let gradient, spread, interpolation;
    const fill = {colors, alphas, ratios, matrix, focalPointRatio: Number(focalPointRatio),
        get type() { return gradient; },
        set type(value) { gradient = graphicsChoice(value, ["linear", "radial"], "type"); },
        get spreadMethod() { return spread; },
        set spreadMethod(value) { spread = graphicsChoice(value, ["pad", "reflect", "repeat"], "spreadMethod"); },
        get interpolationMethod() { return interpolation; },
        set interpolationMethod(value) { interpolation = graphicsChoice(value, ["rgb", "linearRGB"], "interpolationMethod"); },
    };
    Object.assign(fill, {type, spreadMethod, interpolationMethod});
    return fill;
}

function graphicsStroke(thickness = NaN, pixelHinting = false, scaleMode = "normal", caps = "none", joints = "round",
    miterLimit = 3, fill = null) {
    let scale, cap, join;
    const stroke = {thickness: Number(thickness), pixelHinting: Boolean(pixelHinting), miterLimit: Number(miterLimit), fill,
        get scaleMode() { return scale; },
        set scaleMode(value) { scale = graphicsChoice(value, ["normal", "none", "vertical", "horizontal"], "scaleMode"); },
        get caps() { return cap; },
        set caps(value) { cap = graphicsChoice(value, ["none", "round", "square"], "caps"); },
        get joints() { return join; },
        set joints(value) { join = graphicsChoice(value, ["bevel", "miter", "round"], "joints"); },
    };
    Object.assign(stroke, {scaleMode, caps, joints});
    return stroke;
}

const graphicsPaintId = paint => paint?.match(/^url\(#(.+)\)$/)?.[1];

// Duplicate the paint definitions together with their paths so the result owns all of its SVG references.
function copyGraphicsContents(source, destination) {
    const ids = new Map(), nodes = new Map();
    for (const original of source.children) {
        const copy = original.cloneNode(true);
        nodes.set(original, copy);
        const gradient = scriptGradients.get(original), pattern = bitmapPatterns.get(original);
        if (gradient || pattern) {
            const id = "script-paint-copy-" + (++masks);
            ids.set(original.id, id);
            copy.id = id;
            if (gradient) scriptGradients.set(copy, gradient);
            if (pattern) bitmapPatterns.set(copy, pattern);
        }
        const color = solidAssetColors.get(original);
        if (color !== undefined) solidAssetColors.set(copy, color);
        const source = original.firstElementChild;
        const mesh = source && texturedMeshes.get(source);
        if (mesh) {
            const target = copy.firstElementChild;
            const surface = source.firstElementChild, duplicate = target.firstElementChild;
            duplicate.getContext("2d").drawImage(surface, 0, 0);
            watchTexturedMesh(target, mesh);
        }
    }
    const remap = paint => {
        const id = ids.get(graphicsPaintId(paint));
        return id ? "url(#" + id + ")" : paint;
    };
    const fragment = document.createDocumentFragment();
    for (const copy of nodes.values()) {
        for (const property of ["fill", "stroke"]) {
            const original = copy.getAttribute(property), updated = remap(original);
            if (updated !== original) copy.setAttribute(property, updated);
        }
        fragment.append(copy);
    }
    destination.replaceChildren(fragment);
    return {nodes, remap};
}

)JS" R"JS(function triangleCulling(value) {
    return graphicsChoice(value, ["none", "positive", "negative"], "culling");
}

function graphicsTriangles(vertices, indices, uvtData, culling) {
    if (vertices == null) throw new as3Errors.TypeError("Sommets du maillage manquants.", 2007);
    culling = triangleCulling(culling);
    const count = Math.floor(vertices.length / 2);
    const stride = uvtData?.length === count * 3 ? 3 : 2;
    if (uvtData && uvtData.length !== count * stride)
        throw new as3Errors.ArgumentError("Taille du vecteur UVT invalide.", 2004);
    const points = Array.from({length: count}, (_, i) => {
        const x = vertices[i * 2] * 20, y = vertices[i * 2 + 1] * 20;
        const t = stride === 3 ? uvtData[i * stride + 2] : 1;
        return {x, y, u: uvtData ? uvtData[i * stride] * t : 0, v: uvtData ? uvtData[i * stride + 1] * t : 0, t};
    });
    const triangles = [];
    for (let i = 0, length = indices?.length ?? count; i + 2 < length; i += 3) {
        const a = points[indices ? indices[i] : i], b = points[indices ? indices[i + 1] : i + 1], c = points[indices ? indices[i + 2] : i + 2];
        if (!a || !b || !c) continue;
        const area = triangleArea(a, b, c);
        if (!area || !Number.isFinite(area) || (area > 0 ? culling === "positive" : culling === "negative")) continue;
        triangles.push(area > 0 ? [a, b, c] : [a, c, b]);
    }
    return triangles;
}

function triangleArea(a, b, c) {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

function meshExtent(triangles) {
    let left = Infinity, top = Infinity, right = -Infinity, bottom = -Infinity;
    for (const triangle of triangles) for (const {x, y} of triangle) {
        left = Math.min(left, x); top = Math.min(top, y);
        right = Math.max(right, x); bottom = Math.max(bottom, y);
    }
    return new Rectangle(left, top, right - left, bottom - top);
}

function showTexturedMesh(parent, mesh) {
    const {left, top, right, bottom} = mesh.bounds;
    const surface = element("foreignObject", {x: left, y: top, width: right - left, height: bottom - top,
        "pointer-events": "none"});
    const canvas = document.createElement("canvas");
    const scale = Math.min(1 / 20, 2048 / (right - left), 2048 / (bottom - top));
    canvas.width = Math.ceil((right - left) * scale);
    canvas.height = Math.ceil((bottom - top) * scale);
    if (!canvas.width || !canvas.height) return;
    canvas.style.cssText = "display:block;width:100%;height:100%";
    canvas.style.imageRendering = mesh.smooth ? "auto" : "pixelated";
    surface.append(canvas);
    parent.append(surface);
    watchTexturedMesh(surface, mesh)();
}

function watchTexturedMesh(surface, mesh) {
    const canvas = surface.firstElementChild;
    const context = canvas.getContext("2d");
    const {x, y, width, height} = mesh.bounds;
    const sx = canvas.width / width, sy = canvas.height / height;
    const redraw = () => {
        context.resetTransform();
        context.clearRect(0, 0, canvas.width, canvas.height);
        context.setTransform(sx, 0, 0, sy, -x * sx, -y * sy);
        paintTexturedMesh(context, mesh);
    };
    const observer = () => pendingBitmapDraws.add(redraw);
    mesh.bitmap.listeners.add(new WeakRef(observer));
    texturedMeshRedraws.set(surface, observer);
    texturedMeshes.set(surface, mesh);
    rasterAssetBounds.set(surface, mesh.bounds);
    return redraw;
}

)JS" R"JS(function graphics(container) {
    let fill = "none", fillAlpha = 1, stroke = "none", strokeAlpha = 1, strokeWidth = 0;
    let caps = "round", joints = "round", miter = 3, scaleStroke = true;
    let x = 0, y = 0, path = null, commands = "";
    const color = value => "#" + (Number(value) & 0xffffff).toString(16).padStart(6, "0");
    const attributes = () => ({ fill, "fill-opacity": fillAlpha, stroke, "stroke-opacity": strokeAlpha,
        "stroke-width": strokeWidth * (scaleStroke ? 20 : 1) || 1, "stroke-linecap": caps,
        "stroke-linejoin": joints, "stroke-miterlimit": miter,
        ...(stroke !== "none" && (!strokeWidth || !scaleStroke) ? {"vector-effect":"non-scaling-stroke"} : {}) });
    const add = (kind, values = {}) => {
        const node = element(kind, { ...attributes(), ...values });
        if (stroke !== "none" && strokeWidth <= 1)
            displayStroke(node, strokeWidth, kind === "rect" && !values.rx && !values.ry);
        if (fill.startsWith("#") && Number(fillAlpha) === 1 && stroke === "none")
            solidAssetColors.set(node, Number.parseInt(fill.slice(1), 16));
        container.append(node);
        return node;
    };
    const point = (px, py) => [Number(px) * 20, Number(py) * 20].join(" ");
    const draw = command => {
        if (!path) {
            commands = "M " + point(x, y);
            path = add("path");
        }
        commands += " " + command;
        path.setAttribute("d", commands);
    };
    function gradientPaint(kind, colors, alphas, ratios, matrix = null, spread = "pad", interpolation = "rgb", focal = 0) {
        if (!colors?.length || colors.length !== alphas?.length || colors.length !== ratios?.length)
            throw new as3Errors.ArgumentError("Points de dégradé invalides.");
        const id = "script-gradient-" + (++masks);
        const radial = kind === "radial", radius = 819.2;
        const axis = radial ? { cx: 0, cy: 0, r: radius, fx: Math.max(-1, Math.min(1, focal)) * radius, fy: 0 } :
            { x1: -radius, y1: 0, x2: radius, y2: 0 };
        const m = matrix?.clone() ?? new Matrix();
        const gradient = element(radial ? "radialGradient" : "linearGradient", {
            id, ...axis, gradientUnits: "userSpaceOnUse", spreadMethod: spread,
            "color-interpolation": interpolation === "linearRGB" ? "linearRGB" : "sRGB",
            gradientTransform: `matrix(${m.a * 20} ${m.b * 20} ${m.c * 20} ${m.d * 20} ${m.tx * 20} ${m.ty * 20})`,
        });
        const stops = colors.map((value, i) => [Math.max(0, Math.min(255, ratios[i])) / 255,
            color(value), Math.max(0, Math.min(1, alphas[i]))]).sort((a, b) => a[0] - b[0]);
        for (const [offset, value, opacity] of stops)
            gradient.append(element("stop", { offset, "stop-color": value, "stop-opacity": opacity }));
        container.append(gradient);
        scriptGradients.set(gradient, { radial, axis, m, stops, spread, interpolation });
        return "url(#" + id + ")";
    }
    function bitmapPaint(bitmap, matrix = null, repeat = true, smooth = false) {
        if (!bitmap?.width || !bitmap.height || !bitmap.canvas) throw new as3Errors.TypeError("BitmapData du remplissage invalide.");
        const id = "bitmap-pattern-" + (++masks), w = bitmap.width * 20, h = bitmap.height * 20;
        const pattern = element("pattern", { id, patternUnits: "userSpaceOnUse", width: repeat ? w : 2000000, height: repeat ? h : 2000000 });
        matrix = matrix?.clone() ?? null;
        if (matrix) pattern.setAttribute("patternTransform", `matrix(${matrix.a} ${matrix.b} ${matrix.c} ${matrix.d} ${matrix.tx * 20} ${matrix.ty * 20})`);
        const image = element("image", { href: bitmap.imageUrl(), width: w, height: h });
        if (!smooth) image.style.imageRendering = "pixelated";
        pattern.append(image);
        container.append(pattern);
        bitmapPatterns.set(pattern, { bitmap, matrix, repeat, smooth });
        return "url(#" + id + ")";
    }
    function shaderPaint(shader, matrix) {
        const source = shaders.inputs(shader)[0], bitmap = bitmapDataViews.get(source?.input);
        const width = bitmap?.width ?? (source?.width || 1), height = bitmap?.height ?? (source?.height || 1);
        const surface = new BitmapData(width, height, true, 0);
        shaders.draw(shader, surface);
        return bitmapPaint(surface, matrix);
    }
    function applyPaint(paint, line) {
        const type = displayTypes.get(paint);
        let brush, alpha = 1;
        if (type === "GraphicsSolidFill") { brush = color(paint.color); alpha = paint.alpha; }
        else if (type === "GraphicsGradientFill")
            brush = gradientPaint(paint.type, paint.colors, paint.alphas, paint.ratios, paint.matrix,
                paint.spreadMethod, paint.interpolationMethod, paint.focalPointRatio);
        else if (type === "GraphicsBitmapFill") brush = bitmapPaint(paint.bitmapData, paint.matrix, paint.repeat, paint.smooth);
        else if (type === "GraphicsShaderFill") brush = shaderPaint(paint.shader, paint.matrix);
        else if (type === "GraphicsEndFill" || paint == null) brush = "none";
        else throw new as3Errors.ArgumentError("Pinceau GraphicsData invalide.");
        path = null;
        if (line) { stroke = brush; strokeAlpha = alpha; }
        else { fill = brush; fillAlpha = alpha; }
    }
    const view = {
        clear() { container.replaceChildren(); path = null; x = y = 0; fill = stroke = "none"; },
        lineStyle(width, value = 0, alpha = 1, pixelHinting = false, scaleMode = "normal",
            cap = "round", joint = "round", miterLimit = 3) {
            path = null; strokeWidth = width ?? 0;
            stroke = width == null ? "none" : color(value); strokeAlpha = alpha;
            caps = cap === "none" ? "butt" : cap ?? "round";
            joints = joint ?? "round";
            miter = Math.max(1, Number(miterLimit) || 3);
            scaleStroke = scaleMode !== "none";
        },
        beginFill(value, alpha = 1) { path = null; fill = color(value); fillAlpha = alpha; },
        beginGradientFill(...args) {
            fill = gradientPaint(...args); path = null; fillAlpha = 1;
        },
        beginBitmapFill(...args) {
            fill = bitmapPaint(...args); path = null; fillAlpha = 1;
        },
        beginShaderFill(shader, matrix = null) {
            fill = shaderPaint(shader, matrix); path = null; fillAlpha = 1;
        },
        lineShaderStyle(shader, matrix = null) {
            if (stroke === "none") return;
            stroke = shaderPaint(shader, matrix); path = null; strokeAlpha = 1;
        },
        lineGradientStyle(...args) {
            if (stroke === "none") return;
            stroke = gradientPaint(...args); path = null; strokeAlpha = 1;
        },
        lineBitmapStyle(...args) {
            if (stroke === "none") return;
            stroke = bitmapPaint(...args); path = null; strokeAlpha = 1;
        },
        endFill() { path = null; fill = "none"; },
        moveTo(nextX, nextY) { if (path) draw("M " + point(nextX, nextY)); x = nextX; y = nextY; },
        lineTo(nextX, nextY) { draw("L " + point(nextX, nextY)); x = nextX; y = nextY; },
        curveTo(cx, cy, nextX, nextY) { draw("Q " + point(cx, cy) + " " + point(nextX, nextY)); x = nextX; y = nextY; },
        cubicCurveTo(cx1, cy1, cx2, cy2, nextX, nextY) {
            draw("C " + point(cx1, cy1) + " " + point(cx2, cy2) + " " + point(nextX, nextY)); x = nextX; y = nextY;
        },
        drawPath(operations, coordinates, winding = "evenOdd") {
            const rule = graphicsChoice(winding, ["evenOdd", "nonZero"], "winding");
            if (!operations || !coordinates) throw new as3Errors.TypeError("Vecteurs de tracé manquants.", 2007);
            const segments = [], lengths = [0, 2, 2, 4, 4, 4, 6];
            let offset = 0, nextX = x, nextY = y;
            for (const opcode of operations) {
                const count = lengths[opcode];
                if (!count) continue;
                const end = offset + count;
                if (end > coordinates.length) throw new as3Errors.ArgumentError("Coordonnées de tracé tronquées.");
                nextX = coordinates[end - 2]; nextY = coordinates[end - 1];
                if (opcode === 1 || opcode === 4) segments.push("M " + point(nextX, nextY));
                else {
                    if (!segments.length) segments.push("M " + point(x, y));
                    let segment = opcode === 6 ? "C" : opcode === 3 ? "Q" : "L";
                    for (let at = opcode === 5 ? offset + 2 : offset; at < end; at += 2)
                        segment += " " + point(coordinates[at], coordinates[at + 1]);
                    segments.push(segment);
                }
                offset = end;
            }
            if (!segments.length) return;
            path = null;
            x = nextX; y = nextY;
            add("path", {d: segments.join(" "), "fill-rule": rule === "evenOdd" ? "evenodd" : "nonzero"});
        },
        drawTriangles(vertices, indices = null, uvtData = null, culling = "none") {
            const triangles = graphicsTriangles(vertices, indices, uvtData, culling);
            if (!triangles.length || (fill === "none" && stroke === "none")) return;
            const d = triangles.map(triangle => "M " + triangle.map(({x, y}) => x + " " + y).join(" L ") + " Z").join(" ");
            const definition = graphicsPaintDefinition(container, fill);
            const pattern = definition && bitmapPatterns.get(definition);
            path = null;
            if (uvtData && pattern) {
                const group = element("g");
                container.append(group);
                showTexturedMesh(group, {...pattern, triangles, bounds: meshExtent(triangles)});
                group.append(element("path", {...attributes(), d, fill: "transparent"}));
            } else add("path", {d});
        },
        drawGraphicsData(items) {
            if (items == null) throw new as3Errors.TypeError("Vector.<IGraphicsData> attendu.", 2007);
            for (const item of items) {
                const type = displayTypes.get(item);
                if (type === "GraphicsPath") {
                    if (item.commands?.length) view.drawPath(item.commands, item.data, item.winding);
                } else if (type === "GraphicsTrianglePath") view.drawTriangles(item.vertices, item.indices, item.uvtData, item.culling);
                else if (graphicsPaintTypes.has(type)) applyPaint(item, false);
                else if (type === "GraphicsStroke") {
                    const width = Number(item.thickness);
                    if (item.fill && Number.isFinite(width)) {
                        view.lineStyle(Math.min(255, Math.max(0, width)), 0, 1, item.pixelHinting, item.scaleMode,
                            item.caps, item.joints, item.miterLimit);
                        applyPaint(item.fill, true);
                    } else view.lineStyle();
                } else if (item != null) throw new as3Errors.ArgumentError("Type GraphicsData à porter : " + type);
            }
        },
        copyFrom(source) {
            if (source === view) return;
            const read = graphicsContexts.get(source);
            if (!read) throw new as3Errors.TypeError("Objet Graphics source invalide.");
            const state = read();
            const {nodes, remap} = copyGraphicsContents(state.container, container);
            ({fillAlpha, strokeAlpha, strokeWidth, caps, joints, miter, scaleStroke, x, y, commands} = state);
            fill = remap(state.fill); stroke = remap(state.stroke);
            path = nodes.get(state.path) ?? null;
        },
        readGraphicsData(recurse = true) { return readVectorGraphics(container, recurse); },
        drawRect(left, top, width, height) { add("rect", { x: left * 20, y: top * 20, width: width * 20, height: height * 20 }); },
        drawRoundRect(left, top, width, height, ellipseWidth, ellipseHeight = ellipseWidth) {
            if (![left, top, width, height, ellipseWidth, ellipseHeight].every(value => Number.isFinite(Number(value)))) return;
            const x = Number(left), y = Number(top), w = Number(width), h = Number(height);
            add("rect", { x: (x + Math.min(0, w)) * 20, y: (y + Math.min(0, h)) * 20,
                width: Math.abs(w) * 20, height: Math.abs(h) * 20,
                rx: Math.min(Math.abs(w), Math.abs(ellipseWidth)) * 10, ry: Math.min(Math.abs(h), Math.abs(ellipseHeight)) * 10 });
        },
        drawRoundRectComplex(left, top, width, height, topLeft, topRight, bottomLeft, bottomRight) {
            const limit = Math.min(width, height) / 2;
            if (!(limit > 0) || ![left, top, width, height, topLeft, topRight, bottomLeft, bottomRight].every(Number.isFinite)) return;
            const [a, b, c, d] = [topLeft, topRight, bottomLeft, bottomRight].map(value => Math.min(limit, Math.max(0, value)));
            const right = left + width, bottom = top + height;
            add("path", { d: "M " + point(left + a, top) + " H " + (right - b) * 20 +
                " Q " + point(right, top) + " " + point(right, top + b) + " V " + (bottom - d) * 20 +
                " Q " + point(right, bottom) + " " + point(right - d, bottom) + " H " + (left + c) * 20 +
                " Q " + point(left, bottom) + " " + point(left, bottom - c) + " V " + (top + a) * 20 +
                " Q " + point(left, top) + " " + point(left + a, top) + " Z" });
        },
        drawCircle(cx, cy, radius) { add("circle", { cx: cx * 20, cy: cy * 20, r: radius * 20 }); },
        drawEllipse(left, top, width, height) {
            add("ellipse", { cx: left * 20 + width * 10, cy: top * 20 + height * 10, rx: width * 10, ry: height * 10 });
        },
    };
    tagNative(view, "Graphics");
    graphicsContexts.set(view, () => ({container, fill, fillAlpha, stroke, strokeAlpha, strokeWidth,
        caps, joints, miter, scaleStroke, x, y, path, commands}));
    return view;
}

)JS" R"JS(function readCubicCurve(path, start, first, second, end, depth = 0) {
    // The returned Flash path uses quadratic segments. Subdivide until the third-degree term is subpixel.
    const dx = start.x - 3 * first.x + 3 * second.x - end.x;
    const dy = start.y - 3 * first.y + 3 * second.y - end.y;
    if (depth >= 10 || Math.hypot(dx, dy) < 0.3) {
        path.curveTo((3 * (first.x + second.x) - start.x - end.x) / 4,
            (3 * (first.y + second.y) - start.y - end.y) / 4, end.x, end.y);
        return;
    }
    const mid = (a, b) => ({x: (a.x + b.x) / 2, y: (a.y + b.y) / 2});
    const a = mid(start, first), b = mid(first, second), c = mid(second, end);
    const d = mid(a, b), e = mid(b, c), center = mid(d, e);
    readCubicCurve(path, start, a, d, center, depth + 1);
    readCubicCurve(path, center, e, c, end, depth + 1);
}

function readPathGeometry(node, matrix) {
    const path = nativeObject("GraphicsPath", null, null, node.getAttribute("fill-rule") === "nonzero" ? "nonZero" : "evenOdd");
    const at = (x, y) => ({x: (matrix.a * x + matrix.c * y + matrix.e) / 20, y: (matrix.b * x + matrix.d * y + matrix.f) / 20});
    const move = (x, y) => { const p = at(x, y); path.moveTo(p.x, p.y); };
    const line = (x, y) => { const p = at(x, y); path.lineTo(p.x, p.y); };
    const quad = (x, y, endX, endY) => {
        const c = at(x, y), end = at(endX, endY);
        path.curveTo(c.x, c.y, end.x, end.y);
    };
    const arc = (cx, cy, rx, ry, from, count) => {
        const step = Math.PI / 4;
        for (let i = 0; i < count; ++i) {
            const middle = from + (i + 0.5) * step, end = from + (i + 1) * step;
            const factor = 1 / Math.cos(step / 2);
            quad(cx + rx * Math.cos(middle) * factor, cy + ry * Math.sin(middle) * factor,
                cx + rx * Math.cos(end), cy + ry * Math.sin(end));
        }
    };
    const attr = name => Number(node.getAttribute(name) ?? 0);
    if (node.localName === "circle" || node.localName === "ellipse") {
        const cx = attr("cx"), cy = attr("cy"), rx = attr("r") || attr("rx"), ry = attr("r") || attr("ry");
        if (!(rx > 0 && ry > 0)) return null;
        move(cx + rx, cy);
        arc(cx, cy, rx, ry, 0, 8);
    } else if (node.localName === "rect") {
        const left = attr("x"), top = attr("y"), width = attr("width"), height = attr("height");
        if (!(width > 0 && height > 0)) return null;
        const right = left + width, bottom = top + height;
        const rx = Math.min(width / 2, attr("rx")), ry = Math.min(height / 2, attr("ry"));
        if (rx && ry) {
            move(left + rx, top); line(right - rx, top); arc(right - rx, top + ry, rx, ry, -Math.PI / 2, 2);
            line(right, bottom - ry); arc(right - rx, bottom - ry, rx, ry, 0, 2);
            line(left + rx, bottom); arc(left + rx, bottom - ry, rx, ry, Math.PI / 2, 2);
            line(left, top + ry); arc(left + rx, top + ry, rx, ry, Math.PI, 2);
        } else {
            move(left, top); line(right, top); line(right, bottom); line(left, bottom); line(left, top);
        }
    } else {
        // All internal SVG producers write absolute commands. Refuse an unrecognised sequence instead of dropping geometry.
        const input = node.getAttribute("d") ?? "";
        const tokens = input.match(/[A-Za-z]|[+-]?(?:\d*\.\d+|\d+\.?)(?:e[+-]?\d+)?/gi) ?? [];
        const arity = {M:2, L:2, H:1, V:1, Q:4, C:6};
        let x = 0, y = 0, firstX = 0, firstY = 0, command;
        for (let i = 0; i < tokens.length;) {
            if (/^[A-Za-z]$/.test(tokens[i])) command = tokens[i++];
            if (command === "Z" || command === "z") {
                if (x !== firstX || y !== firstY) line(firstX, firstY);
                x = firstX; y = firstY; command = null;
                continue;
            }
            const count = arity[command];
            if (!count || i + count > tokens.length) return null;
            const coords = tokens.slice(i, i + count).map(Number);
            if (coords.some(value => !Number.isFinite(value))) return null;
            i += count;
            const nextX = command === "V" ? x : coords[count === 1 ? 0 : count - 2];
            const nextY = command === "H" ? y : coords[count - 1];
            if (command === "M") { move(nextX, nextY); firstX = nextX; firstY = nextY; command = "L"; }
            else if (command === "Q") quad(coords[0], coords[1], nextX, nextY);
            else if (command === "C") readCubicCurve(path, at(x, y), at(coords[0], coords[1]), at(coords[2], coords[3]), at(nextX, nextY));
            else line(nextX, nextY);
            x = nextX; y = nextY;
        }
    }
    return path.commands?.length > 1 ? path : null;
}

)JS" R"JS(function readGraphicsPaint(node, property, transform) {
    const paint = node.getAttribute(property);
    if (!paint || paint === "none") return null;
    if (paint[0] === "#")
        return nativeObject("GraphicsSolidFill", Number.parseInt(paint.slice(1), 16),
            Number(node.getAttribute(property + "-opacity") ?? 1));
    const definition = graphicsPaintDefinition(node.parentElement, paint);
    const gradient = scriptGradients.get(definition);
    const pattern = bitmapPatterns.get(definition);
    if (!gradient && !pattern) return null;
    const matrix = (gradient?.m ?? pattern?.matrix)?.clone() ?? new Matrix();
    matrix.concat(new Matrix(transform.a, transform.b, transform.c, transform.d, transform.e / 20, transform.f / 20));
    if (pattern) return nativeObject("GraphicsBitmapFill", pattern.bitmap, matrix, true, false);
    const {radial, axis, stops, spread, interpolation} = gradient;
    return nativeObject("GraphicsGradientFill", radial ? "radial" : "linear",
        stops.map(([, color]) => Number.parseInt(color.slice(1), 16)), stops.map(([, , alpha]) => alpha),
        stops.map(([ratio]) => Math.round(ratio * 255)), matrix, spread, interpolation, radial ? axis.fx / axis.r : 0);
}

function readVectorGraphics(drawing, recurse) {
    const result = [];
    const visit = (node, parent) => {
        if (texturedMeshes.has(node.firstElementChild) || node.hasAttribute("data-flash-hit") ||
            node.getAttribute("display") === "none" || node.getAttribute("visibility") === "hidden") return;
        const local = localDisplayMatrix(node);
        const matrix = local === identityDisplayMatrix ? parent : parent.multiply(local);
        if (node.localName === "g") {
            for (const child of node.children) visit(child, matrix);
            return;
        }
        if (node.localName === "use") {
            const href = node.getAttribute("href");
            const asset = href?.startsWith("#") && assetsById.get(href.slice(1));
            if (asset) visit(asset.node, matrix.translate(Number(node.getAttribute("x") ?? 0), Number(node.getAttribute("y") ?? 0)));
            return;
        }
        if (!["path", "circle", "ellipse", "rect"].includes(node.localName)) return;
        const fill = readGraphicsPaint(node, "fill", matrix), stroke = readGraphicsPaint(node, "stroke", matrix);
        if (!fill && !stroke) return;
        const path = readPathGeometry(node, matrix);
        if (!path) return;
        if (fill) result.push(fill, path, nativeObject("GraphicsEndFill"));
        if (stroke) {
            const width = Number(node.getAttribute("stroke-width") ?? 1);
            const scale = (Math.hypot(matrix.a, matrix.b) + Math.hypot(matrix.c, matrix.d)) / 2;
            const thickness = node.hasAttribute("vector-effect") ? (width === 1 ? 0 : width) : width * scale / 20;
            const contour = fill ? nativeObject("GraphicsPath", typedVector("int", path.commands, false),
                typedVector("Number", path.data, false), "nonZero") : path;
            contour.winding = "nonZero";
            result.push(nativeObject("GraphicsStroke", thickness, false, "normal", "none", "round", 3, stroke),
                contour, nativeObject("GraphicsStroke"), nativeObject("GraphicsEndFill"));
        }
    };
    const owner = drawing.parentElement;
    if (owner?.getAttribute("display") !== "none") {
        // Flash Player keeps the queried clip's origin and composes only the transforms of its descendants.
        if (owner && recurse) for (const child of owner.children) visit(child, identityDisplayMatrix);
        else visit(drawing, identityDisplayMatrix);
    }
    return typedVector("flash.display.IGraphicsData", result, false);
}

)JS" R"JS(function glowFilter(color = 0xff0000, alpha = 1, blurX = 6, blurY = 6, strength = 2, quality = 1, inner = false, knockout = false) {
    return { color, alpha, blurX, blurY, strength, quality, inner, knockout };
}

function dropShadowFilter(distance = 4, angle = 45, color = 0, alpha = 1, blurX = 4, blurY = 4,
    strength = 1, quality = 1, inner = false, knockout = false, hideObject = false) {
    return { distance, angle, color, alpha, blurX, blurY, strength, quality, inner, knockout, hideObject };
}

function bevelFilter(distance = 4, angle = 45, highlightColor = 0xffffff, highlightAlpha = 1, shadowColor = 0,
    shadowAlpha = 1, blurX = 4, blurY = 4, strength = 1, quality = 1, type = "inner", knockout = false) {
    return { distance, angle, highlightColor, highlightAlpha, shadowColor, shadowAlpha, blurX, blurY, strength, quality, type, knockout };
}

function gradientBitmapFilter(name, distance = 4, angle = 45, colors = null, alphas = null, ratios = null,
    blurX = 4, blurY = 4, strength = 1, quality = 1, type = "inner", knockout = false) {
    const limit = (value, max) => Math.max(0, Math.min(max, Number(value) || 0));
    const scalars = {distance: Number, angle: value => (Number(value) || 0) % 360, blurX: value => limit(value, 255),
        blurY: value => limit(value, 255), strength: value => limit(value, 255),
        quality: value => limit(value | 0, 15), type: value => {
            if (value == null) throw new as3Errors.TypeError("Type de filtre manquant.", 2007);
            return graphicsChoice(value, ["inner", "outer", "full"], "type");
        }, knockout: Boolean};
    const channels = {colors: value => value & 0xffffff, alphas: value => Math.round(limit(value, 1) * 255) / 255,
        ratios: value => limit(value, 255) | 0};
    const filter = {clone() { return nativeObject(name, this.distance, this.angle, this.colors, this.alphas, this.ratios,
        this.blurX, this.blurY, this.strength, this.quality, this.type, this.knockout); }};
    for (const [property, coerce] of Object.entries(scalars)) {
        let value;
        Object.defineProperty(filter, property, {enumerable: true, get: () => value, set: next => { value = coerce(next); }});
    }
    for (const [property, coerce] of Object.entries(channels)) {
        let values = [];
        Object.defineProperty(filter, property, {enumerable: true, get: () => values.slice(), set: next => {
            if (!Array.isArray(next)) throw new as3Errors.TypeError("Composantes du dégradé invalides.", 2007);
            values = next.slice(0, 15).map(coerce);
        }});
    }
    return Object.assign(filter, {distance, angle, colors: colors ?? [], alphas: alphas ?? [], ratios: ratios ?? [],
        blurX, blurY, strength, quality, type, knockout});
}

function copyBitmapFilters(values) {
    return Array.isArray(values) ? values.map(filter => filter?.clone?.() ?? filter) : [];
}

function gradientFilterBounds(rect, effect) {
    const [kind, x, y, dx, dy, , , flags, passes] = effect;
    if (flags & 128) return rect.clone();
    const padX = Math.floor(x * passes / 2) + 1, padY = Math.floor(y * passes / 2) + 1;
    const left = Math.floor(Math.min(rect.left, rect.left + (kind === 7 ? -Math.abs(dx) : dx) - padX));
    const top = Math.floor(Math.min(rect.top, rect.top + (kind === 7 ? -Math.abs(dy) : dy) - padY));
    const right = Math.ceil(Math.max(rect.right, rect.right + (kind === 7 ? Math.abs(dx) : dx) + padX));
    const bottom = Math.ceil(Math.max(rect.bottom, rect.bottom + (kind === 7 ? Math.abs(dy) : dy) + padY));
    return new Rectangle(left, top, right - left, bottom - top);
}

function applyBitmapGradient(destination, source, rect, target, effect) {
    const bounds = gradientFilterBounds(rect, effect);
    const originX = Math.trunc(target.x) - Math.trunc(rect.x), originY = Math.trunc(target.y) - Math.trunc(rect.y);
    const x = Math.max(0, Math.floor(originX + bounds.left)), y = Math.max(0, Math.floor(originY + bounds.top));
    const width = Math.min(destination.width, Math.ceil(originX + bounds.right)) - x;
    const height = Math.min(destination.height, Math.ceil(originY + bounds.bottom)) - y;
    if (!(width > 0 && height > 0)) return;
    const surface = takeScratchLayer("gradient", width, height);
    const context = surface.getContext("2d");
    try {
        context.clearRect(0, 0, width, height);
        context.filter = svgFilter(null, [effect], 1);
        // Read the original bitmap around sourceRect, clipping only the output.
        context.drawImage(source.canvas, originX - x, originY - y);
        destination.context.clearRect(x, y, width, height);
        destination.context.drawImage(surface, x, y);
    } finally {
        context.filter = "none";
        releaseScratchLayer("gradient", surface);
    }
    destination.update();
}

function displacementFilter(mapBitmap = null, mapPoint = null, componentX = 0, componentY = 0, scaleX = 0, scaleY = 0,
    mode = "wrap", color = 0, alpha = 0) {
    return { mapBitmap, mapPoint, componentX, componentY, scaleX, scaleY, mode, color, alpha };
}

function convolutionFilter(matrixX = 0, matrixY = 0, matrix = null, divisor = 1, bias = 0,
    preserveAlpha = true, clamp = true, color = 0, alpha = 0) {
    let columns, rows, kernel = [];
    const dimension = value => Math.max(0, Math.min(255, value | 0));
    const view = {
        get matrixX() { return columns; }, set matrixX(value) { columns = dimension(value); },
        get matrixY() { return rows; }, set matrixY(value) { rows = dimension(value); },
        get matrix() { return kernel.slice(); },
        set matrix(values) {
            if (!Array.isArray(values)) throw new TypeError("Matrice de convolution invalide.");
            kernel = Array.from(values, value => Number(value) || 0);
        },
        divisor: Number(divisor), bias: Number(bias), preserveAlpha: Boolean(preserveAlpha),
        clamp: Boolean(clamp), color: color >>> 0 & 0xffffff, alpha: Math.max(0, Math.min(1, Number(alpha) || 0)),
        clone() { return nativeObject("ConvolutionFilter", columns, rows, kernel, this.divisor, this.bias,
            this.preserveAlpha, this.clamp, this.color, this.alpha); },
    };
    view.matrixX = matrixX;
    view.matrixY = matrixY;
    if (matrix != null) view.matrix = matrix;
    return view;
}

function filterEffect(effect) {
    const type = displayTypes.get(effect);
    if (type === "ShaderFilter") return null;
    if (type === "ColorMatrixFilter")
        return [6, ...effect.matrix.map((value, i) => i % 5 === 4 ? value / 255 : value)];
    if (type === "ConvolutionFilter") {
        const {matrixX, matrixY, divisor, bias, matrix} = effect;
        if (!(matrixX && matrixY) || !matrix.length) return null;
        const kernel = Array.from({length: matrixX * matrixY}, (_, index) => matrix[index] ?? 0);
        const options = (effect.clamp ? 2 : 0) | (effect.preserveAlpha ? 1 : 0);
        return [5, matrixX, matrixY, Number(divisor) || 1, (Number(bias) || 0) / 255, options, kernel.reverse()];
    }
    const x = Math.max(0, Number(effect?.blurX) || 0), y = Math.max(0, Number(effect?.blurY) || 0);
    const quality = Math.max(1, Math.min(15, effect?.quality | 0));
    if (type === "BlurFilter") return [1, x, y, quality];
    const gradient = type === "GradientGlowFilter" || type === "GradientBevelFilter";
    if (!gradient && type !== "GlowFilter" && type !== "DropShadowFilter" && type !== "BevelFilter") return null;
    const radius = (Number(effect.angle) || 0) * Math.PI / 180;
    const distance = Number(effect.distance) || 0;
    const dx = distance * Math.cos(radius), dy = distance * Math.sin(radius);
    if (gradient) {
        const {colors, alphas, ratios, strength} = effect;
        const count = Math.min(colors.length, alphas.length, ratios.length);
        if (!count || !strength || !Number.isFinite(distance)) return null;
        const stops = colors.slice(0, count).map((color, i) => [ratios[i], color >>> 16, color >>> 8 & 255,
            color & 255, Math.round(alphas[i] * 255)]);
        const flags = 32 | (effect.type === "inner" ? 128 : effect.type === "full" ? 16 : 0) | (effect.knockout ? 64 : 0);
        return [type === "GradientGlowFilter" ? 4 : 7, x, y, dx, dy, stops, strength, flags, quality];
    }
    const hex = color => "#" + (color & 0xffffff).toString(16).padStart(6, "0");
    if (type === "BevelFilter") return [3, x, y, dx, dy, hex(effect.highlightColor), hex(effect.shadowColor),
        Math.max(0, Number(effect.highlightAlpha * effect.strength) || 0), Math.max(0, Number(effect.shadowAlpha * effect.strength) || 0),
        quality, effect.type, effect.knockout];
    const flags = (effect.hideObject ? 0 : 32) | (effect.inner ? 128 : 0) | (effect.knockout ? 64 : 0);
    return [2, x, y, dx, dy, hex(effect.color),
        Math.max(0, Number(effect.alpha * effect.strength) || 0), flags, quality];
}

)JS" R"JS(let colorFilterSequence = 0;
const directionalFilters = new Set();
const identityFilterAxes = { a: 1, b: 0, c: 0, d: 1 };
)JS" R"JS(function filterAxes(node, cache) {
    if (!node || node === stage) return identityFilterAxes;
    const known = cache.get(node);
    if (known) return known;
    const parent = filterAxes(node.parentElement, cache);
    const {a, b, c, d} = localDisplayMatrix(node);
    const axes = {
        a: parent.a * a + parent.c * b, b: parent.b * a + parent.d * b,
        c: parent.a * c + parent.c * d, d: parent.b * c + parent.d * d,
    };
    cache.set(node, axes);
    return axes;
}

function refreshDirectionalFilters() {
    if (!directionalFilters.size) return;
    const cache = new WeakMap();
    for (const reference of directionalFilters) {
        const refresh = reference.deref();
        if (refresh) refresh(cache);
        else directionalFilters.delete(reference);
    }
}
function removeColorFilter(filter) {
    filterPlans.delete(filter.id);
    filter.remove();
}

const colorFilters = new FinalizationRegistry(removeColorFilter);

)JS" R"JS(const rgbScopes = new WeakMap(), rgbScopeRefs = new Set();
const composedNodes = new Set(), composedFilters = [];
let colorScopesDirty = false, watchingColors = false;
const colorTreeObserver = new MutationObserver(() => { colorScopesDirty = true; });
const effectAttribute = "data-flash-effects";

function filterPlan(url) {
    const id = url && /#(effect-(?:live-)?\d+)/.exec(url)?.[1];
    return id ? filterPlans.get(id) : null;
}

function updateFilterMarker(node) {
    const plan = filterPlan(node.style.filter) ?? filterPlan(node.getAttribute("filter"));
    const active = Boolean(plan?.effects.length);
    if (node.hasAttribute(effectAttribute) === active) return;
    node.toggleAttribute(effectAttribute, active);
    colorScopesDirty = true;
}

function watchColorTree() {
    const needed = rgbScopeRefs.size > 0;
    if (needed === watchingColors) return;
    watchingColors = needed;
    if (needed) colorTreeObserver.observe(art, {childList: true, subtree: true, attributes: true, attributeFilter: [effectAttribute]});
    else colorTreeObserver.disconnect();
}

function trackRgbScope(node, transform, url, region = null) {
    const previous = rgbScopes.get(node);
    if (transform && url && transform[3] === 256 && transform[7] === 0) {
        if (url === previous?.url && region === previous.region &&
            previous.transform.every((value, index) => value === transform[index])) return;
        const reference = previous?.reference ?? new WeakRef(node);
        rgbScopeRefs.add(reference);
        rgbScopes.set(node, {transform, url, region, reference});
    } else {
        if (!previous) return;
        rgbScopeRefs.delete(previous.reference);
        rgbScopes.delete(node);
    }
    watchColorTree();
    colorScopesDirty = true;
}

function composeRgb(outer, inner) {
    if (!outer || !inner) return outer ?? inner;
    const a = outer.transform, b = inner.transform;
    const transform = [a[0] * b[0] / 256, a[1] * b[1] / 256, a[2] * b[2] / 256, 256,
        a[0] * b[4] / 256 + a[4], a[1] * b[5] / 256 + a[5], a[2] * b[6] / 256 + a[6], 0];
    return {transform};
}

function effectColors(effects, color) {
    if (!color || !effects.length) return effects;
    const values = color.transform;
    const tint = paint => {
        const rgb = Number.parseInt(paint.slice(1), 16);
        const channels = [rgb >> 16, rgb >> 8 & 255, rgb & 255];
        return "#" + channels.map((value, i) => Math.round(Math.max(0,
            Math.min(255, values[i] * value / 256 + values[i + 4]))).toString(16).padStart(2, "0")).join("");
    };
    return effects.map(effect => {
        if (effect[0] !== 2 && effect[0] !== 3) return effect;
        const copy = effect.slice();
        copy[5] = tint(copy[5]);
        if (copy[0] === 3) copy[6] = tint(copy[6]);
        return copy;
    });
}

function refreshColorScopes() {
    if (!colorScopesDirty && !colorTreeObserver.takeRecords().length) return;
    colorScopesDirty = false;
    colorTreeObserver.takeRecords();
    const scopes = new Map(), split = new Set(), roots = new Set();
    const effectOutsets = node => Boolean(node.querySelector("[" + effectAttribute + "]"));
    const priorUrl = node => node.style.filter || node.getAttribute("filter") || "";
    const canSplit = (node, scope) => {
        if (node.hasAttribute("data-flash-composite") || (node.style.mixBlendMode && node.style.mixBlendMode !== "normal"))
            return false;
        const url = priorUrl(node);
        if (!url) return true;
        const plan = filterPlan(url);
        return plan ? (!plan.transform || Boolean(scope)) && plan.effects.every(effect => effect[0] <= 3) : Boolean(scope);
    };
    for (const reference of rgbScopeRefs) {
        const node = reference.deref();
        if (!node) rgbScopeRefs.delete(reference);
        else if (node.isConnected) {
            const scope = rgbScopes.get(node);
            if (scope.region) filterRegion(scope.region, effectOutsets(node));
            if (canSplit(node, scope)) scopes.set(node, scope);
        }
    }
    watchColorTree();
    // Both component-transfer filters clamp their output. Compose the RGB coefficients
    // before clamping whenever a descendant can produce out-of-range components.
    for (const [node, {transform}] of scopes) {
        if (![0, 1, 2].some(channel => {
            const first = transform[channel + 4], last = first + transform[channel] * 255 / 256;
            return Math.min(first, last) < -1e-6 || Math.max(first, last) > 255 + 1e-6;
        })) continue;
        const path = [];
        for (let parent = node.parentElement; parent && parent !== stage; parent = parent.parentElement) {
            const scope = scopes.get(parent);
            if (!canSplit(parent, scope)) break;
            path.push(parent);
            if (scope) {
                for (const branch of path) split.add(branch);
                roots.add(parent);
            }
        }
    }
    const active = new Set(), urls = new Map();
    const colorUrl = (color, effects, expanded, after = null) => {
        let transform = color?.transform;
        if (transform?.every((value, index) => Math.abs(value - (index < 4 ? 256 : 0)) < 1e-6)) transform = null;
        if (!transform && !effects.length) return "";
        const key = JSON.stringify([transform, effects, expanded, after]);
        if (urls.has(key)) return urls.get(key);
        const index = urls.size;
        let record = composedFilters[index];
        if (!record) {
            const id = "color-" + (++colorFilterSequence);
            const filter = element("filter", {id, "color-interpolation-filters": "sRGB"});
            symbols.append(filter);
            composedFilters.push(record = {filter, url:"url(#" + id + ")"});
        }
        if (record.key !== key) {
            filterRegion(record.filter, expanded || effects.length > 0);
            if (record.channels && transform && !effects.length && !after) {
                for (const [i, channel] of record.channels.entries()) {
                    if (transform[i] !== record.transform[i]) channel.setAttribute("slope", transform[i] / 256);
                    if (transform[i + 4] !== record.transform[i + 4]) channel.setAttribute("intercept", transform[i + 4] / 255);
                }
            } else {
                record.filter.replaceChildren();
                const result = appendFilterEffects(record.filter, transform, effects);
                if (after) appendColorTransfer(record.filter, result, after, "after-effects");
                record.channels = transform && !effects.length && !after ? [...record.filter.firstElementChild.children] : null;
            }
            record.key = key;
            record.transform = transform;
        }
        urls.set(key, record.url);
        return record.url;
    };
    const apply = (node, filter) => {
        active.add(node);
        const value = filter || "none";
        if (node.style.getPropertyValue("--flash-color-filter") !== value)
            node.style.setProperty("--flash-color-filter", value);
        if (!composedNodes.has(node)) node.setAttribute("data-flash-composed-color", "");
    };
    // A nested SVG filter can invalidate only the moving child's geometric
    // bounds, leaving the previous shadow on screen. Keep the shadow and
    // the outer RGB transfer in one filter, in Flash drawing order.
    const mergeChildEffect = (node, transform) => {
        let part = node;
        while (part.localName === "g" && !part.hasAttribute("mask") && !part.hasAttribute("clip-path") &&
            !part.hasAttribute("data-flash-composite") && !part.style.mixBlendMode) {
            // Display containers often have an empty graphics group alongside
            // the timeline. Only skip it while it has no drawable children.
            let child = null;
            for (const candidate of part.children) {
                if (candidate.localName === "g" && !candidate.childElementCount && !priorUrl(candidate)) continue;
                if (child) return false;
                child = candidate;
            }
            if (!child || active.has(child) || child.hasAttribute("mask") || child.hasAttribute("clip-path") ||
                child.hasAttribute("data-flash-composite") || child.style.mixBlendMode) return false;
            const url = priorUrl(child), plan = filterPlan(url);
            if (plan?.effects.length) {
                apply(node, "");
                apply(child, colorUrl(plan.transform ? {transform: plan.transform} : null, plan.effects, true, transform));
                return true;
            }
            if (url || Number(child.getAttribute("opacity") ?? 1) !== 1) return false;
            part = child;
        }
        return false;
    };
    const visit = (node, outer) => {
        const own = scopes.get(node);
        const combined = composeRgb(outer, own);
        const previous = priorUrl(node);
        const plan = filterPlan(previous);
        if (split.has(node)) {
            if (own || plan?.effects.length)
                apply(node, colorUrl(null, effectColors(plan?.effects ?? [], combined), false));
            for (const child of node.children)
                if (child instanceof SVGGraphicsElement && !child.hasAttribute("data-flash-hit"))
                    visit(child, combined);
        } else if (outer) {
            const merge = canSplit(node, own);
            const effects = merge ? plan?.effects ?? [] : [];
            const expanded = effectOutsets(node);
            if (expanded && merge && !effects.length && mergeChildEffect(node, combined.transform)) return;
            const tint = colorUrl(combined, effects, expanded || (!merge && Boolean(previous)));
            apply(node, [merge ? "" : previous, tint].filter(value => value && value !== "none").join(" "));
        }
    };
    for (const node of roots) if (!split.has(node.parentElement)) visit(node, null);
    for (const [node, {transform}] of scopes) {
        if (active.has(node) || filterPlan(priorUrl(node))?.effects.length || !effectOutsets(node)) continue;
        mergeChildEffect(node, transform);
    }
    for (const node of composedNodes) if (!active.has(node)) {
        node.style.removeProperty("--flash-color-filter");
        node.removeAttribute("data-flash-composed-color");
    }
    composedNodes.clear();
    for (const node of active) composedNodes.add(node);
    while (composedFilters.length > urls.size) composedFilters.pop().filter.remove();
}

)JS" R"JS(
const scriptColors = new WeakMap();

function localDisplayColor(node) {
    const color = scriptColors.get(node);
    if (color) return new ColorTransform(...colorChannels.map(channel => color[channel + "Multiplier"]),
        ...colorChannels.map(channel => color[channel + "Offset"]));
    const opacity = Number(node.getAttribute("opacity") ?? 1);
    const authored = authoredTints.get(node);
    return authored ? new ColorTransform(authored[0] / 256, authored[1] / 256, authored[2] / 256, opacity * authored[3] / 256,
        authored[4], authored[5], authored[6], authored[7]) : new ColorTransform(1, 1, 1, opacity);
}

function setDisplayMatrix(node, matrix) {
    const {a, b, c, d, tx, ty} = matrix;
    node.setAttribute("transform", `matrix(${a} ${b} ${c} ${d} ${tx * 20} ${ty * 20})`);
}

function scriptMatrix(matrix) {
    return new Matrix(matrix.a, matrix.b, matrix.c, matrix.d, matrix.e / 20, matrix.f / 20);
}

function displayFilterUpdater(node, effects) {
    let reusable, live, applied, directionReference, direction, filterTint, filterEffects;
    const put = url => {
        if (applied === url) return;
        applied = url;
        node.style.filter = url ?? "";
        updateFilterMarker(node);
        if (rgbScopeRefs.size) colorScopesDirty = true;
    };
    const clear = () => {
        if (!reusable) return;
        colorFilters.unregister(reusable.filter);
        removeColorFilter(reusable.filter);
        reusable = null;
    };
    const clearLive = () => {
        if (!live) return;
        colorFilters.unregister(live.filter);
        removeColorFilter(live.filter);
        live = null;
    };
    const withEffects = (transform, rendered) => {
        // Scripted effects change over time, including effects with no tint.
        // Rebuild this node's own primitives instead of retaining a new global
        // definition for every animation step.
        if (!live) {
            const id = "effect-live-" + (++colorFilterSequence);
            const filter = element("filter", {id, "color-interpolation-filters": "sRGB"});
            filterRegion(filter, true);
            symbols.append(filter);
            colorFilters.register(node, filter, filter);
            live = {filter, url: "url(#" + id + ")", transform: []};
        }
        const layout = JSON.stringify([transform ? transform[7] > 0 : null, rendered]);
        if (live.layout !== layout) {
            live.filter.replaceChildren();
            appendFilterEffects(live.filter, transform, rendered);
            live.channels = transform ? [...live.filter.querySelector('[result="colored"]').children] : null;
            live.layout = layout;
        } else if (transform) {
            live.channels.forEach((channel, index) => {
                if (transform[index] !== live.transform[index]) channel.setAttribute("slope", transform[index] / 256);
                if (transform[index + 4] !== live.transform[index + 4]) channel.setAttribute("intercept", transform[index + 4] / 255);
            });
        }
        live.transform = transform;
        filterPlans.set(live.filter.id, {transform, effects: rendered});
        if (rgbScopeRefs.size) colorScopesDirty = true;
        return live.url;
    };
    const refresh = (cache, force = false) => {
        if (!node.isConnected && !force) return;
        const {a, b, c, d} = filterAxes(node, cache);
        const next = Math.abs(b) <= 1e-6 && Math.abs(c) <= 1e-6 ? (a < 0 ? 1 : 0) | (d < 0 ? 2 : 0) : 0;
        if (!force && direction === next) return;
        direction = next;
        // AS3 measures shadow displacement in stage axes. SVG mirrors it with the clip.
        const corrected = direction ? filterEffects.map(effect => {
            if (effect[0] !== 2 || !(effect[3] || effect[4])) return effect;
            const result = effect.slice();
            if (direction & 1) result[3] = -result[3];
            if (direction & 2) result[4] = -result[4];
            return result;
        }) : filterEffects;
        const url = withEffects(filterTint, corrected);
        put(url);
        trackRgbScope(node, filterTint, url);
    };
    const update = () => {
        const color = scriptColors.get(node);
        const rendered = effects().map(filterEffect).filter(Boolean);
        let transform = color ? [color.redMultiplier * 256, color.greenMultiplier * 256, color.blueMultiplier * 256,
            color.alphaMultiplier * 256, color.redOffset, color.greenOffset, color.blueOffset, color.alphaOffset] : null;
        if (transform?.every((value, index) => value === (index < 4 ? 256 : 0))) transform = null;
        if (transform) bitmapTints.set(node, transform);
        else bitmapTints.delete(node);
        if (rendered.some(effect => effect[0] === 2 && (effect[3] || effect[4]))) {
            clear();
            filterTint = transform;
            filterEffects = rendered;
            if (!directionReference) {
                directionReference = new WeakRef(refresh);
                directionalFilters.add(directionReference);
            }
            refresh(new WeakMap(), true);
            return;
        }
        if (directionReference) {
            directionalFilters.delete(directionReference);
            directionReference = filterTint = filterEffects = null;
        }
        if (!rendered.length) clearLive();
        if (transform && !rendered.length) {
            if (!reusable) {
                const id = "color-" + (++colorFilterSequence);
                const filter = element("filter", {id, "color-interpolation-filters": "sRGB"});
                filterRegion(filter, Boolean(node.querySelector("[" + effectAttribute + "]")));
                const transfer = element("feComponentTransfer", { result: "colored" });
                const channels = [..."RGBA"].map(name => element("feFunc" + name, { type: "linear" }));
                transfer.append(...channels);
                filter.append(transfer);
                symbols.append(filter);
                colorFilters.register(node, filter, filter);
                reusable = { filter, transfer, channels, url: "url(#" + id + ")", values: [] };
            }
            reusable.channels.forEach((channel, index) => {
                if (transform[index] !== reusable.values[index]) channel.setAttribute("slope", transform[index] / 256);
                if (transform[index + 4] !== reusable.values[index + 4]) channel.setAttribute("intercept", transform[index + 4] / 255);
            });
            if ((transform[7] > 0) !== (reusable.values[7] > 0)) {
                if (transform[7] > 0) preserveCoverage(reusable.filter, "colored");
                else reusable.filter.replaceChildren(reusable.transfer);
            }
            reusable.values = transform;
            put(reusable.url);
            trackRgbScope(node, transform, reusable.url, reusable.filter);
        } else {
            clear();
            const url = rendered.length ? withEffects(transform, rendered) : "";
            put(url);
            const authored = node.getAttribute("filter");
            trackRgbScope(node, url ? transform : authoredTints.get(node), url || authored);
        }
    };
    return update;
}

function displayTransform(node, effects = () => [], writeMatrix = value => setDisplayMatrix(node, value), colorChanged) {
    // Translation, scale and rotation do not require any SVG filter state.
    let filters;
    const update = () => (filters ??= displayFilterUpdater(node, effects))();
    const view = {
        get matrix() { return this.matrix3D ? null : scriptMatrix(localDisplayMatrix(node)); },
        set matrix(value) {
            if (value == null) throw new as3Errors.TypeError("Matrix manquante.", 2007);
            if ([value.a, value.b, value.c, value.d, value.tx * 20, value.ty * 20].every(Number.isFinite)) writeMatrix(value);
        },
        get concatenatedMatrix() { return scriptMatrix(worldDisplayMatrix(node, false) ?? localDisplayMatrix(node)); },
        getRelativeMatrix3D(relativeTo) {
            if (relativeTo == null) throw new as3Errors.TypeError("DisplayObject manquant.", 2007);
            return relativeDisplayMatrix3D(node, displayNodes.get(relativeTo));
        },
        get pixelBounds() {
            const box = stageBoundsOf(node);
            if (!box || (!box.width && !box.height)) return new Rectangle();
            const left = Math.floor(box.left / 20), top = Math.floor(box.top / 20);
            return new Rectangle(left, top, Math.ceil(box.right / 20) - left, Math.ceil(box.bottom / 20) - top);
        },
        get colorTransform() { return localDisplayColor(node); },
        set colorTransform(value) {
            if (value == null) throw new as3Errors.TypeError("ColorTransform manquante.", 2007);
            scriptColors.set(node, new ColorTransform(...colorChannels.map(channel => value[channel + "Multiplier"]),
                ...colorChannels.map(channel => value[channel + "Offset"])));
            node.removeAttribute("opacity");
            colorChanged?.();
            update();
        },
        get concatenatedColorTransform() {
            let result = localDisplayColor(node);
            if (!node.isConnected) return result;
            for (let parent = node.parentElement; parent && parent !== stage; parent = parent.parentElement) {
                const color = localDisplayColor(parent);
                color.concat(result);
                result = color;
            }
            return result;
        },
    };
    Object.defineProperty(view, "update", {value: update});
    return tagNative(view, "Transform");
}

)JS" R"JS(const viewports = new WeakMap(), resizeGrids = new WeakMap(), hitOverrides = new WeakMap();
const pendingViewports = new Set(), activeHitAreas = new Set();
let nextArea = 0;
function gridSlices(node, state) {
    const matrix = localDisplayMatrix(node), {grid, source} = state;
    if (matrix.b || matrix.c || !matrix.a || !matrix.d) return null;
    const bounds = childDisplayBounds(source, localDisplayBounds);
    if (!bounds || !bounds.width || !bounds.height) return null;
    const axis = (start, end, first, last, scale) => {
        first *= 20;
        last *= 20;
        if (first < start || last > end || last <= first) return null;
        const factor = Math.min(1 / Math.abs(scale), (end - start) / ((first - start) + (end - last)));
        return {input: [start, first, last, end], output: [start, start + (first - start) * factor,
            end - (end - last) * factor, end]};
    };
    const x = axis(bounds.left, bounds.right, grid.left, grid.right, matrix.a);
    const y = axis(bounds.top, bounds.bottom, grid.top, grid.bottom, matrix.d);
    if (!x || !y) return null;
    const slices = [];
    for (let i = 0; i < 3; i++) for (let j = 0; j < 3; j++) {
        const w = x.input[i+1] - x.input[i], h = y.input[j+1] - y.input[j];
        const width = x.output[i+1] - x.output[i], height = y.output[j+1] - y.output[j];
        if (w > 0 && h > 0 && width > 0 && height > 0)
            slices.push({x: x.output[i], y: y.output[j], width, height, left: x.input[i], top: y.input[j], w, h});
    }
    return slices;
}
function setResizeGrid(node, grid) {
    if (grid && !(grid.width > 0 && grid.height > 0)) throw new as3Errors.ArgumentError("Grille invalide.", 2004);
    const old = resizeGrids.get(node);
    if (old) {
        old.observer.disconnect();
        old.surface.remove();
        old.holder.replaceWith(...old.source.childNodes);
        resizeGrids.delete(node);
    }
    if (!grid) return;
    const source = element("g", {id: "grid-source-" + (++nextArea)}), holder = element("g");
    const surface = element("g", {"pointer-events": "none", "aria-hidden": "true"});
    source.append(...node.childNodes);
    holder.append(source);
    node.append(holder, surface);
    const state = {grid: grid.clone(), source, holder, surface};
    resizeGrids.set(node, state);
    const update = () => {
        state.observer.disconnect();
        for (const child of [...node.children])
            if (child !== holder && child !== surface) source.append(child);
        const slices = gridSlices(node, state);
        // The use elements already mirror updates inside the source. Rebuild only on layout changes.
        const previous = state.slices;
        if (previous?.length !== slices?.length || slices?.some((slice, i) =>
            Object.keys(slice).some(key => slice[key] !== previous[i][key]))) {
            holder.setAttribute("opacity", slices ? "0" : "1");
            surface.replaceChildren();
            for (const {x, y, width, height, left, top, w, h} of slices ?? []) {
                const slice = element("svg", {x, y, width, height, overflow: "hidden", preserveAspectRatio: "none",
                    viewBox: [left, top, w, h].join(" ")});
                slice.append(element("use", {href: "#" + source.id}));
                surface.append(slice);
            }
            state.slices = slices;
        }
        state.observer.observe(node, {attributes: true, attributeFilter: ["transform"], childList: true});
        state.observer.observe(source, {attributes: true, childList: true, characterData: true, subtree: true});
    };
    state.observer = new MutationObserver(update);
    update();
}

function paintResizeGrid(node, context, state, resources) {
    const slices = gridSlices(node, state);
    if (!slices) return paintDisplayContents(state.source, context, resources);
    for (const {x, y, width, height, left, top, w, h} of slices) {
        context.save();
        try {
            context.beginPath();
            context.rect(x, y, width, height);
            context.clip();
            context.translate(x, y);
            context.scale(width / w, height / h);
            context.translate(-left, -top);
            paintDisplayContents(state.source, context, resources);
        } finally { context.restore(); }
    }
}

)JS" R"JS(
function scrolledMatrix(node) {
    const matrix = localDisplayMatrix(node), state = viewports.get(node);
    if (!state?.active) return matrix;
    if (state.matrix !== matrix) {
        state.matrix = matrix;
        state.translated = matrix.translate(-state.active.x, -state.active.y);
    }
    return state.translated;
}
function updateViewport(node) {
    const state = viewports.get(node);
    if (!state) return;
    const rect = state.active = state.pending;
    state.matrix = null;
    if (!rect) {
        state.observer.disconnect();
        viewports.delete(node);
        node.style.translate = node.style.clipPath = "";
        return;
    }
    const matrix = localDisplayMatrix(node);
    node.style.translate = -(matrix.a * rect.x + matrix.c * rect.y) + "px " +
        -(matrix.b * rect.x + matrix.d * rect.y) + "px";
    node.style.clipPath = "path('M" + rect.x + " " + rect.y + "h" + rect.width + "v" + rect.height + "h-" + rect.width + "Z')";
}
function setViewport(node, value) {
    let state = viewports.get(node);
    if (!state) {
        if (value == null) return;
        const observer = new MutationObserver(() => updateViewport(node));
        observer.observe(node, {attributeFilter: ["transform"]});
        state = {observer};
        viewports.set(node, state);
    }
    const x = Math.round(value?.x), y = Math.round(value?.y);
    state.pending = value == null ? null : new Rectangle(x * 20, y * 20,
        Math.max(0, Math.round(value.right) - x) * 20, Math.max(0, Math.round(value.bottom) - y) * 20);
    pendingViewports.add(node);
}
function updateHitArea(node) {
    const area = hitOverrides.get(node);
    if (!area) return;
    const matrix = relativeDisplayMatrix(area.source, node);
    if (!matrix) return;
    const transform = "matrix(" + [matrix.a, matrix.b, matrix.c, matrix.d, matrix.e, matrix.f].join(" ") + ")";
    if (area.element.getAttribute("transform") !== transform) area.element.setAttribute("transform", transform);
}
function changeHitArea(node, view) {
    const old = hitOverrides.get(node), source = displayNodes.get(view);
    if (old?.view === view) return;
    if (source && source.contains(node))
        throw new as3Errors.ArgumentError("Zone de clic circulaire.", 2004);
    if (old) {
        activeHitAreas.delete(old.reference);
        old.element.remove();
        hitOverrides.delete(node);
        node.removeAttribute("data-flash-custom-hit");
    }
    if (!source) return;
    if (!source.id) source.id = "hit-source-" + (++nextArea);
    const region = element("g", {"data-flash-hit": "", opacity: 0});
    const proxy = element("use", {href: "#" + source.id, "pointer-events": "all"});
    region.append(proxy);
    node.append(region);
    node.setAttribute("data-flash-custom-hit", "");
    const reference = new WeakRef(node);
    hitOverrides.set(node, {view, source, element: region, reference});
    activeHitAreas.add(reference);
    updateHitArea(node);
}
function installDisplayControls(view, node, kind) {
    let enabled = true, menu = false, backdrop;
    Object.defineProperties(view, {
        blendShader: {set(shader) {
            if (!shader?.data) throw new as3Errors.TypeError("Données de shader manquantes.", 2007);
            const inputs = shaders.inputs(shader);
            if (inputs.length < 2 || inputs[0]?.channels !== 4 || inputs[1]?.channels !== 4)
                throw new as3Errors.ArgumentError("Deux textures RGBA sont nécessaires.", 2004);
            displayViews.get(node).blendMode = "shader";
            blendKernels.set(node, shader);
        }},
        scrollRect: {get() {
            const rect = viewports.get(node)?.pending;
            return rect ? new Rectangle(rect.x / 20, rect.y / 20, rect.width / 20, rect.height / 20) : null;
        }, set(value) { setViewport(node, value); }},
        scale9Grid: {get: () => resizeGrids.get(node)?.grid.clone() ?? null, set: value => setResizeGrid(node, value)},
        opaqueBackground: {get: () => backdrop?.color ?? null, set(value) {
            backdrop?.observer.disconnect();
            backdrop?.rect.remove();
            backdrop = null;
            if (value == null) return;
            const color = Number(value) & 0xffffff;
            const rect = element("rect", {fill: "#" + color.toString(16).padStart(6, "0"), "pointer-events": "none"});
            const update = () => {
                observer.disconnect();
                rect.remove();
                const parent = resizeGrids.get(node)?.source ?? node;
                const bounds = localDisplayBounds(parent);
                for (const key of ["x", "y", "width", "height"]) rect.setAttribute(key, bounds[key]);
                parent.prepend(rect);
                observer.observe(node, {attributes: true, subtree: true, childList: true, characterData: true});
            };
            const observer = new MutationObserver(update);
            backdrop = {observer, color, rect};
            update();
        }},
    });
    if (kind === "Sprite" || kind === "MovieClip" || kind === "SimpleButton")
        Object.defineProperty(view, "soundTransform", displaySound(node));
    if (kind === "Sprite" || kind === "MovieClip")
        Object.defineProperty(view, "hitArea", {get: () => hitOverrides.get(node)?.view ?? null, set: value => changeHitArea(node, value)});
    if (kind === "MovieClip" || kind === "SimpleButton")
        Object.defineProperty(view, "trackAsMenu", {get: () => menu, set: value => { menu = Boolean(value); }});
    if (kind === "MovieClip") Object.defineProperty(view, "enabled", {
        get: () => enabled, set(value) { enabled = Boolean(value); node.toggleAttribute("data-flash-disabled", !enabled); },
    });
}

function spriteCursor(node) {
    let buttonMode = false, useHandCursor = true;
    const update = () => { node.style.cursor = buttonMode ? (useHandCursor ? "pointer" : "default") : ""; };
    return {
        buttonMode: { get: () => buttonMode, set: value => { buttonMode = Boolean(value); update(); } },
        useHandCursor: { get: () => useHandCursor, set: value => { useHandCursor = Boolean(value); update(); } },
    };
}

)JS" R"JS(class AccessibilityProperties {
    name = "";
    description = "";
    shortcut = "";
    silent = false;
    forceSimple = false;
    noAutoLabeling = false;
}

class AccessibilityImplementation {
    errno = 0;
    stub = false;
    accDoDefaultAction() {}
    accLocation() { return null; }
    accSelect() {}
    getChildIDArray() { return null; }
    get_accDefaultAction() { return null; }
    get_accFocus() { return 0; }
    get_accName() { return null; }
    get_accRole() { throw new as3Errors.Error("get_accRole doit être redéfini.", 2143); }
    get_accSelection() { return null; }
    get_selectionActiveIndex() { return accessibleClients.get(this)?.selectionActiveIndex ?? -1; }
    get_selectionAnchorIndex() { return accessibleClients.get(this)?.selectionAnchorIndex ?? -1; }
    get_accState() { throw new as3Errors.Error("get_accState doit être redéfini.", 2144); }
    get_accValue() { return null; }
    isLabeledBy() { return false; }
}

const accessibilityRoles = new Map([
    [0x08, "alert"], [0x0C, "menuitem"], [0x0F, "document"], [0x12, "dialog"], [0x14, "group"],
    [0x15, "separator"], [0x16, "toolbar"], [0x17, "status"], [0x18, "table"], [0x19, "columnheader"],
    [0x1A, "rowheader"], [0x1C, "row"], [0x1D, "cell"], [0x1E, "link"], [0x21, "list"], [0x22, "listitem"],
    [0x23, "tree"], [0x24, "treeitem"], [0x25, "tab"], [0x28, "img"], [0x2A, "textbox"], [0x2B, "button"],
    [0x2C, "checkbox"], [0x2D, "radio"], [0x2E, "combobox"], [0x30, "progressbar"], [0x33, "slider"], [0x34, "spinbutton"], [0x3B, "tablist"],
]);
const accessibleClients = new WeakMap();
const accessibilityEntries = new WeakMap(), accessibilityReferences = new Set(), accessibilityAttributes = new WeakMap();
const accessibilityCollapsedBy = new WeakMap();
const accessibilityCleanup = new FinalizationRegistry(reference => accessibilityReferences.delete(reference));

function syncAccessibilityAttributes(node, requested = {}) {
    if (accessibilityCollapsedBy.has(node)) requested = {...requested, "aria-hidden": "true"};
    let replaced = accessibilityAttributes.get(node);
    if (!replaced) { replaced = new Map(); accessibilityAttributes.set(node, replaced); }
    for (const [attribute, previous] of replaced) {
        if (requested[attribute] != null && requested[attribute] !== "") continue;
        if (previous == null) node.removeAttribute(attribute);
        else node.setAttribute(attribute, previous);
        replaced.delete(attribute);
    }
    for (const [attribute, value] of Object.entries(requested)) {
        if (value == null || value === "") continue;
        if (!replaced.has(attribute)) replaced.set(attribute, node.getAttribute(attribute));
        if (node.getAttribute(attribute) !== String(value)) node.setAttribute(attribute, value);
    }
}

function syncAccessibleChildren(node, entry, collapsed) {
    if (collapsed && !entry.observer) {
        entry.observer = new MutationObserver(() => refreshAccessibleNode(node, entry));
        entry.observer.observe(node, {childList: true});
    } else if (!collapsed && entry.observer) {
        entry.observer.disconnect();
        entry.observer = null;
    }
    if (!collapsed && !entry.hiddenChildren) return;
    const children = collapsed ? new Set(node.children) : new Set();
    for (const child of entry.hiddenChildren ?? []) {
        if (children.has(child) || accessibilityCollapsedBy.get(child) !== node) continue;
        accessibilityCollapsedBy.delete(child);
        const childEntry = accessibilityEntries.get(child);
        if (childEntry) refreshAccessibleNode(child, childEntry);
        else syncAccessibilityAttributes(child);
    }
    for (const child of children) {
        if (accessibilityCollapsedBy.get(child) === node) continue;
        accessibilityCollapsedBy.set(child, node);
        const childEntry = accessibilityEntries.get(child);
        if (childEntry) refreshAccessibleNode(child, childEntry);
        else syncAccessibilityAttributes(child);
    }
    entry.hiddenChildren = collapsed ? children : null;
}

function readAccessibility(implementation, method) {
    if (!implementation || implementation.stub) return null;
    try {
        implementation.errno = 0;
        const value = implementation[method](0);
        return implementation.errno === 0 ? value : null;
    } catch (error) {
        if (![2143, 2144].includes(error.errorID)) scriptProblem(error);
        return null;
    }
}

function refreshAccessibleNode(node, entry) {
    const {properties, implementation} = entry;
    const name = readAccessibility(implementation, "get_accName") ?? properties?.name;
    const description = properties?.description;
    const role = accessibilityRoles.get(readAccessibility(implementation, "get_accRole"));
    const state = readAccessibility(implementation, "get_accState");
    const value = readAccessibility(implementation, "get_accValue");
    const leaf = properties?.forceSimple || implementation?.stub;
    const attributes = {
        "aria-label": name,
        "aria-description": description,
        "aria-keyshortcuts": properties?.shortcut?.replace(/\bCtrl(?=\+)/gi, "Control"),
        "aria-hidden": properties?.silent || (state & 0x8000) ? "true" : null,
        "aria-disabled": state & 1 ? "true" : null,
        "aria-expanded": state & 0x600 ? Boolean(state & 0x200) : null,
    };
    if (role === "checkbox" || role === "radio")
        attributes["aria-checked"] = role === "checkbox" && (state & 0x20) ? "mixed" : Boolean(state & 0x10);
    if (["slider", "spinbutton", "progressbar"].includes(role) && value !== null)
        attributes["aria-valuetext"] = value;
    const editor = node.querySelector(":scope > foreignObject :is(input,textarea,[contenteditable=plaintext-only])");
    if (entry.editor && entry.editor !== editor) syncAccessibilityAttributes(entry.editor);
    entry.editor = editor;
    if (editor) {
        syncAccessibilityAttributes(editor, {...attributes, role: role ?? (editor.localName === "div" ? "textbox" : null)});
        syncAccessibilityAttributes(node, {"aria-hidden": attributes["aria-hidden"]});
    } else {
        const named = Boolean(name || description || attributes["aria-keyshortcuts"]);
        const initialRole = accessibilityAttributes.get(node)?.has("role")
            ? accessibilityAttributes.get(node).get("role") : node.getAttribute("role");
        syncAccessibilityAttributes(node, {...attributes, role: role ?? initialRole ?? (leaf ? "img" : named ? "group" : null)});
    }
    syncAccessibleChildren(node, entry, Boolean(leaf && !editor));
    if (node === root?.node) {
        // Flash treats auto-labeling as a movie setting. Suppress the visual button labels only.
        const suppressed = new Set();
        if (properties?.noAutoLabeling) {
            for (const button of node.querySelectorAll('[role="button"]')) {
                if (button.hasAttribute("aria-label") || button.hasAttribute("aria-labelledby")) continue;
                for (const child of button.children) {
                    if (accessibilityEntries.has(child) || child.hasAttribute("tabindex") ||
                        child.querySelector("input,textarea,[tabindex],[contenteditable=true],[contenteditable=plaintext-only]")) continue;
                    if (!child.hasAttribute("aria-hidden") || entry.suppressed?.has(child)) {
                        child.setAttribute("aria-hidden", "true");
                        suppressed.add(child);
                    }
                }
            }
        }
        for (const child of entry.suppressed ?? []) if (!suppressed.has(child) && !accessibilityEntries.has(child))
            child.removeAttribute("aria-hidden");
        entry.suppressed = suppressed;
    }
}

function displayMetadata(readSource = () => undefined) {
    let value = null, source, overridden = false;
    return {
        get() {
            if (overridden) return value;
            const encoded = readSource();
            if (encoded !== source) {
                source = encoded;
                value = null;
                if (encoded) {
                    try {
                        const bytes = Uint8Array.from(atob(encoded), byte => byte.charCodeAt(0));
                        value = new ByteArray(bytes).readObject();
                    } catch (error) { scriptProblem(error); }
                }
            }
            return value;
        },
        set(metadata) {
            if (metadata == null || (typeof metadata !== "object" && typeof metadata !== "function"))
                throw new as3Errors.ArgumentError("Objet de métadonnées invalide.", 2004);
            value = metadata;
            overridden = true;
        },
    };
}

function installDisplayAccessibility(view, node, interactive, metadataSource) {
    const get = key => accessibilityEntries.get(node)?.[key] ?? null;
    const put = (key, value) => {
        let entry = accessibilityEntries.get(node);
        if (!entry) {
            if (value == null) return;
            const reference = new WeakRef(node);
            entry = {reference, properties: null, implementation: null};
            accessibilityReferences.add(reference);
            accessibilityCleanup.register(node, reference);
            accessibilityEntries.set(node, entry);
        }
        if (key === "implementation") {
            if (entry.implementation) accessibleClients.delete(entry.implementation);
            if (value) accessibleClients.set(value, displayViews.get(node));
        }
        entry[key] = value ?? null;
        refreshAccessibleNode(node, entry);
        if (!entry.properties && !entry.implementation) {
            accessibilityReferences.delete(entry.reference);
            accessibilityEntries.delete(node);
        }
    };
    Object.defineProperties(view, {
        metaData: displayMetadata(metadataSource),
        accessibilityProperties: {get: () => get("properties"), set: value => put("properties", value)},
    });
    if (interactive) Object.defineProperty(view, "accessibilityImplementation",
        {get: () => get("implementation"), set: value => put("implementation", value)});
}

function refreshAccessibleView(node) {
    const entry = accessibilityEntries.get(node);
    if (entry) refreshAccessibleNode(node, entry);
}

const scriptAccessibility = {
    // Browsers manage the platform accessibility tree and do not expose screen reader presence.
    get active() { return false; },
    sendEvent(source, childID, eventType, nonHTML = false) {
        const node = displayNodes.get(source);
        if (!node) throw new as3Errors.TypeError("Objet d’accessibilité manquant.", 2007);
        refreshAccessibleView(node);
        if (eventType === 0x8005 && childID === 0) node.focus?.({preventScroll: true});
        if (!nonHTML && (eventType === 0x800c || eventType === 0x800e)) {
            const label = node.getAttribute("aria-label") ?? node.getAttribute("aria-valuetext");
            if (label) node.ariaNotify?.(label);
        }
    },
    updateProperties() {
        for (const reference of accessibilityReferences) {
            const node = reference.deref();
            if (!node) { accessibilityReferences.delete(reference); continue; }
            refreshAccessibleView(node);
        }
    },
};

)JS" R"JS(const spriteDrops = new WeakMap(), touchContacts = new Map();
let activeSpriteDrag, touchMode = "none", mapTouchToMouse = true;

const scriptMultitouch = {
    get mapTouchToMouse() { return mapTouchToMouse; },
    set mapTouchToMouse(value) { mapTouchToMouse = Boolean(value); },
    get inputMode() { return touchMode; },
    set inputMode(value) {
        value = String(value);
        if (!["none", "gesture", "touchPoint"].includes(value))
            throw new as3Errors.ArgumentError("Mode de saisie tactile invalide.", 2008);
        touchMode = value;
        stage.toggleAttribute("data-flash-touch-points", touchMode === "touchPoint");
        if (touchMode !== "touchPoint") {
            touchContacts.clear();
            if (activeSpriteDrag?.id != null) finishSpriteDrag();
        }
    },
    get maxTouchPoints() { return navigator.maxTouchPoints || 0; },
    get supportsTouchEvents() { return navigator.maxTouchPoints > 0; },
    // Pointer Events provide individual contacts without a native gesture recognizer.
    get supportsGestureEvents() { return false; },
    get supportedGestures() { return null; },
};

function finishSpriteDrag() {
    const drag = activeSpriteDrag;
    activeSpriteDrag = null;
    const view = displayViews.get(drag.node), parent = displayNodes.get(view?.parent);
    if (!drag.node.isConnected || !parent) return;
    const point = transformPoint(new Point(view.x, view.y), parent, stage);
    spriteDrops.set(drag.node, topDisplayAt(point, drag.node));
}

function advanceSpriteDrag(clientX, clientY) {
    const drag = activeSpriteDrag;
    const view = displayViews.get(drag.node), parent = displayNodes.get(view?.parent);
    if (!drag.node.isConnected || !parent) { activeSpriteDrag = null; return; }
    const cursor = positionIn(parent, clientX, clientY);
    const x = cursor.x + drag.dx, y = cursor.y + drag.dy, bounds = drag.bounds;
    view.x = bounds ? Math.max(bounds.left, Math.min(bounds.right, x)) : x;
    view.y = bounds ? Math.max(bounds.top, Math.min(bounds.bottom, y)) : y;
    drag.point = positionIn(stage, clientX, clientY);
}

function spriteDragging(node) {
    const start = (id, center, bounds) => {
        const view = displayViews.get(node), parent = displayNodes.get(view?.parent);
        const contact = id == null ? {clientX: pointerX, clientY: pointerY} : touchContacts.get(id);
        if (!parent || !contact || !node.isConnected) return;
        const cursor = positionIn(parent, contact.clientX, contact.clientY);
        if (activeSpriteDrag) finishSpriteDrag();
        activeSpriteDrag = {node, id, dx: center ? 0 : view.x - cursor.x, dy: center ? 0 : view.y - cursor.y,
            bounds: bounds == null ? null : new Rectangle(bounds.x, bounds.y, bounds.width, bounds.height)};
    };
    const stop = id => {
        if (activeSpriteDrag?.node === node && activeSpriteDrag.id === id) finishSpriteDrag();
    };
    return {
        dropTarget: {get: () => activeSpriteDrag?.node === node && activeSpriteDrag.point
            ? topDisplayAt(activeSpriteDrag.point, node) : spriteDrops.get(node) ?? null},
        startDrag: {value: (center = false, bounds = null) => start(null, center, bounds)},
        stopDrag: {value: () => stop(null)},
        startTouchDrag: {value: (id, center = false, bounds = null) => start(id | 0, center, bounds)},
        stopTouchDrag: {value: id => stop(id | 0)},
    };
}

function touchTarget(event) {
    for (let node = document.elementFromPoint(event.clientX, event.clientY); node && node !== stage && stage.contains(node);
        node = node.parentElement) {
        if (displayViews.has(node) && node.dataset.flashMouse && node.dataset.flashMouse !== "off") return node;
    }
    return stage;
}

function dispatchTouch(node, type, event, relatedObject = null, bubbles = true) {
    if (!node.isConnected) return;
    const point = positionIn(node, event.clientX, event.clientY), matrix = node.getScreenCTM();
    const scaleX = Math.hypot(matrix?.a ?? 0, matrix?.b ?? 0) * 20 || 1;
    const scaleY = Math.hypot(matrix?.c ?? 0, matrix?.d ?? 0) * 20 || 1;
    node.dispatchEvent(scriptEvent(type, bubbles, false, {
        localX: point.x, localY: point.y, touchPointID: event.pointerId, isPrimaryTouchPoint: event.isPrimary,
        pressure: event.pressure, sizeX: event.width / scaleX, sizeY: event.height / scaleY, relatedObject,
        ctrlKey: event.ctrlKey, altKey: event.altKey, shiftKey: event.shiftKey,
    }, "TouchEvent"));
}

function receiveTouch(event) {
    if (touchMode !== "touchPoint" || event.pointerType !== "touch") return;
    const id = event.pointerId, type = event.type;
    if (type === "pointerdown") {
        if (!stage.contains(event.target)) return;
        const target = touchTarget(event);
        touchContacts.set(id, {start: target, target, clientX: event.clientX, clientY: event.clientY,
            startX: event.clientX, startY: event.clientY, moved: false});
        dispatchTouch(target, "touchBegin", event);
        return;
    }
    const contact = touchContacts.get(id);
    if (!contact) return;
    contact.clientX = event.clientX;
    contact.clientY = event.clientY;
    if (type === "pointermove") {
        contact.moved ||= Math.hypot(event.clientX - contact.startX, event.clientY - contact.startY) > 5;
        if (activeSpriteDrag?.id === id) advanceSpriteDrag(event.clientX, event.clientY);
        const target = touchTarget(event);
        if (target !== contact.target) {
            const previous = displayViews.get(contact.target) ?? null, next = displayViews.get(target) ?? null;
            dispatchTouch(contact.target, "touchOut", event, next);
            dispatchTouch(contact.target, "touchRollOut", event, next, false);
            dispatchTouch(target, "touchOver", event, previous);
            dispatchTouch(target, "touchRollOver", event, previous, false);
            contact.target = target;
        }
        dispatchTouch(target, "touchMove", event);
        return;
    }
    const target = touchTarget(event);
    dispatchTouch(contact.start.isConnected ? contact.start : target, "touchEnd", event);
    if (type === "pointerup" && target === contact.start && !contact.moved)
        dispatchTouch(target, "touchTap", event);
    if (activeSpriteDrag?.id === id) finishSpriteDrag();
    touchContacts.delete(id);
}

document.addEventListener("pointermove", event => {
    if (activeSpriteDrag?.id === null && event.isPrimary)
        advanceSpriteDrag(event.clientX, event.clientY);
}, {capture: true, passive: true});
for (const type of ["pointerdown", "pointermove", "pointerup", "pointercancel"])
    document.addEventListener(type, receiveTouch, {capture: true, passive: true});
for (const type of ["mousedown", "mouseup", "mousemove", "click", "dblclick"])
    stage.addEventListener(type, event => {
        if (!mapTouchToMouse && (event.pointerType === "touch" || event.sourceCapabilities?.firesTouchEvents)) {
            event.preventDefault();
            event.stopImmediatePropagation();
        }
    }, true);

)JS" R"JS(function frameLabel(name, frame) {
    const view = scriptDispatcher();
    Object.defineProperties(view, {
        name: {get: () => name, enumerable: true},
        frame: {get: () => frame, enumerable: true},
    });
    return tagNative(view, "FrameLabel");
}

function timelineScene(name, labels, numFrames) {
    return tagNative({get name() { return name; }, get labels() { return labels.slice(); },
        get numFrames() { return numFrames; }}, "Scene");
}

const timelineLayouts = new WeakMap();
function timelineLayout(data) {
    const cached = timelineLayouts.get(data);
    if (cached) return cached;
    const total = data.frames.length;
    const metadata = data.scenes?.length ? data.scenes : [[0, ""]];
    const ranges = metadata[0][0] === 0 ? metadata : [[0, ""], ...metadata];
    const scenes = ranges.map(([offset, name], index) => ({name, offset, end: ranges[index + 1]?.[0] ?? total, labels: []}));
    const labels = (data.frameLabels ?? Object.entries(data.labels ?? {}).map(([name, frame]) => [frame, name]))
        .slice().sort((a, b) => a[0] - b[0]);
    let scene = 0;
    for (const [frame, name] of labels) {
        while (scene + 1 < scenes.length && frame > scenes[scene].end) scene++;
        scenes[scene].labels.push([frame - scenes[scene].offset, name]);
    }
    const layout = {scenes, labels, total};
    timelineLayouts.set(data, layout);
    return layout;
}

function registerFrameScripts(timeline, bindings) {
    for (let i = 0; i + 1 < bindings.length; i += 2) {
        const frame = Number(bindings[i]) + 1, callback = bindings[i + 1];
        if (!Number.isInteger(frame) || frame < 1 || frame > timeline.data.frames.length) continue;
        if (callback == null) timeline.frameScripts?.delete(frame);
        else if (typeof callback === "function") (timeline.frameScripts ??= new Map()).set(frame, callback);
        else throw new as3Errors.TypeError("Script d’image ActionScript invalide.");
    }
}

const timelineMembers = new Set(["currentFrame", "totalFrames", "framesLoaded", "isPlaying", "scenes", "currentScene",
    "currentLabels", "currentLabel", "currentFrameLabel", "play", "stop", "gotoAndPlay", "gotoAndStop", "nextFrame",
    "prevFrame", "nextScene", "prevScene", "addFrameScript"]);

function movieTimelineView(timeline) {
    let sceneViews;
    const layout = () => timelineLayout(timeline.data);
    const atScene = () => layout().scenes.findLastIndex(scene => scene.offset < Math.max(timeline.frame, 1));
    const current = () => layout().scenes[atScene()];
    const views = () => sceneViews ??= layout().scenes.map(scene => timelineScene(scene.name,
        scene.labels.map(([frame, name]) => frameLabel(name, frame)), scene.end - scene.offset));
    function goto(frame, name, play) {
        const scene = name == null ? current() : layout().scenes.find(scene => scene.name === String(name));
        if (!scene) throw new as3Errors.ArgumentError("Scène ActionScript introuvable : " + name, 2108);
        let target;
        // Flash resolves signed decimal strings as frame numbers before looking up labels.
        // Do not let Number() accept empty strings, hex, exponents or fractional labels.
        if (typeof frame === "string" && !/^\s*[+-]?\d+\s*$/.test(frame))
            target = scene.labels.find(label => label[1] === frame)?.[0];
        else target = Math.trunc(Number(frame));
        if (!Number.isFinite(target)) throw new as3Errors.ArgumentError("Image ActionScript introuvable : " + frame, 2109);
        timeline.jump(scene.offset + target, play);
    }
    function moveScene(delta) {
        const scene = layout().scenes[atScene() + delta];
        if (scene) timeline.jump(scene.offset + 1, false);
    }
    return {
        get currentFrame() { return timeline.frame - current().offset; },
        get totalFrames() { return timeline.data.frames.length; },
        get framesLoaded() { return timeline.data.frames.length; },
        get isPlaying() { return timeline.playing && timeline.data.frames.length > 1; },
        get scenes() { return views().slice(); },
        get currentScene() { return views()[atScene()]; },
        get currentLabels() { return views()[atScene()].labels; },
        get currentLabel() { return layout().labels.findLast(([frame]) => frame <= timeline.frame)?.[1] ?? null; },
        get currentFrameLabel() { return layout().labels.find(([frame]) => frame === timeline.frame)?.[1] ?? null; },
        play: () => timeline.play(),
        stop: () => timeline.stop(),
        gotoAndPlay: (frame, scene = null) => goto(frame, scene, true),
        gotoAndStop: (frame, scene = null) => goto(frame, scene, false),
        nextFrame: () => timeline.jump(timeline.frame + 1, false),
        prevFrame: () => timeline.jump(timeline.frame - 1, false),
        nextScene: () => moveScene(1),
        prevScene: () => moveScene(-1),
        addFrameScript: (...bindings) => registerFrameScripts(timeline, bindings),
    };
}

const emptyMovieTimeline = {frames: [null]};
function dynamicMovieTimeline(node) {
    const timeline = {data: emptyMovieTimeline, frame: 0, playing: false, frameScripts: null,
        play() {}, stop() {}, jump() {}};
    node.addEventListener("addedToStage", () => {
        timeline.frame = 1;
        try { timeline.frameScripts?.get(1)?.(); }
        catch (error) { scriptProblem(error); }
    }, {once: true});
    return movieTimelineView(timeline);
}

)JS" R"JS(function scriptSprite(kind, offsetX = () => 0, effectChanged) {
    const node = element("g"), drawing = element("g"), children = element("g");
    let visibleView;
    node.append(drawing, children);
    scriptDrawings.set(node, drawing);
    const childList = displayChildren(children, () => visibleView);
    displayLists.set(node, childList);
    const interactive = ["Sprite", "MovieClip", "SimpleButton", "TextField", "TextLine", "Loader"].includes(kind);
    if (interactive) initializePointer(node);
    const access = pointerAccess(node, interactive);
    const view = Object.assign(Object.create(null), eventView(node), childList, {
        graphics: graphics(drawing), name: "",
        getBounds: target => displayBounds(node, target), getRect: target => displayBounds(node, target),
        hitTestPoint: (x, y, shapeFlag) => displayHitPoint(node, x, y, shapeFlag),
        hitTestObject: target => displayHitObject(node, target),
        localToGlobal: point => transformPoint(point, node, stage),
        globalToLocal: point => transformPoint(point, stage, node),
        local3DToGlobal: point => projectDisplayPoint(node, point),
        globalToLocal3D: point => unprojectDisplayPoint(node, point),
    });
    let name = "";
    Object.defineProperty(view, "name", {
        get: () => name,
        set(value) {
            if (name === value) return;
            name = value;
            displayOwners.get(node)?.invalidateNames();
        },
    });
    const transform = { x: 0, y: 0, scaleX: 1, scaleY: 1, rotation: 0, alpha: 1, visible: true };
    let effects = [], blend = "normal", skew = 0, assignedMatrix;
    const appearance = displayTransform(node, () => effects, value => {
        const {a, b, c, d, tx, ty} = value;
        transform.x = tx; transform.y = ty;
        const angle = (a || b) ? Math.atan2(b, a) : Math.atan2(-c, d);
        transform.rotation = angle * 180 / Math.PI;
        transform.scaleX = Math.hypot(a, b);
        transform.scaleY = Math.hypot(c, d);
        skew = Math.atan2(-c, d) - angle;
        assignedMatrix = new Matrix(a, b, c, d, tx, ty);
        appearance.matrix3D = null;
    });
    view.transform = appearance;
    const refreshTransform = installSpriteDepth(view, appearance, node, transform, () => {
        const { x, y, scaleX, scaleY, rotation } = transform;
        if (assignedMatrix) {
            assignedMatrix.tx = x;
            assignedMatrix.ty = y;
            setDisplayMatrix(node, assignedMatrix);
            return;
        }
        if (skew) {
            const angle = rotation * Math.PI / 180;
            setDisplayMatrix(node, new Matrix(Math.cos(angle) * scaleX, Math.sin(angle) * scaleX,
                -Math.sin(angle + skew) * scaleY, Math.cos(angle + skew) * scaleY, x, y));
            return;
        }
        // Keep writes synchronous for hit testing, masks and localToGlobal.
        const position = "translate(" + x * 20 + " " + y * 20 + ")";
        node.setAttribute("transform", rotation === 0 && scaleX === 1 && scaleY === 1 ? position :
            position + " rotate(" + rotation + ") scale(" + scaleX + " " + scaleY + ")");
    });
    for (const key of Object.keys(transform))
        Object.defineProperty(view, key, {
            get: () => key === "x" ? transform.x + offsetX() * transform.scaleX :
                key === "alpha" ? scriptColors.get(node)?.alphaMultiplier ?? transform.alpha : transform[key],
            set: value => {
                const next = key === "visible" ? Boolean(value) :
                    key === "x" ? Number(value) - offsetX() * transform.scaleX : Number(value);
                const color = key === "alpha" && scriptColors.get(node);
                if ((color ? color.alphaMultiplier : transform[key]) === next || (typeof next === "number" && !Number.isFinite(next * 20))) return;
                transform[key] = next;
                if (color) { color.alphaMultiplier = next; appearance.update(); }
                else if (key === "alpha") node.setAttribute("opacity", next);
                else if (key === "visible") node.setAttribute("display", next ? "inline" : "none");
                else {
                    if (key !== "x" && key !== "y") assignedMatrix = null;
                    refreshTransform(key);
                }
            },
        });
    Object.defineProperties(view, Object.getOwnPropertyDescriptors(access));
    Object.defineProperties(view, {
        rotationZ: { get: () => view.rotation, set: value => { view.rotation = value; } },
        numChildren: { get: () => childList.order.length },
        width: { configurable: true, get: () => displayDimension(node, "width"),
            set: value => resizeDisplay(node, view, "width", value) },
        height: { configurable: true, get: () => displayDimension(node, "height"),
            set: value => resizeDisplay(node, view, "height", value) },
        parent: { get: () => displayParents.get(node)?.() ?? null },
        stage: { get: () => node.isConnected ? stageView : null },
        root: { get: () => node.isConnected ? root?.view ?? null : null },
        loaderInfo: { configurable: true, get: () => displayParents.get(node)?.()?.loaderInfo ?? null },
        mask: { get: () => scriptMasks.get(node)?.view ?? null, set: value => changeMask(node, value) },
        cacheAsBitmap: { get: () => bitmapCached(node), set: value => setBitmapCache(node, value) },
        mouseX: { get: () => positionIn(node).x },
        mouseY: { get: () => positionIn(node).y },
        filters: {
            get: () => copyBitmapFilters(effects),
            set: value => {
                effects = copyBitmapFilters(value);
                trackShaderFilters(node, effects);
                appearance.update();
                effectChanged?.();
            },
        },
        blendMode: { get: () => blend, set: value => {
            blend = String(value);
            displayBlend(node, blendModes[blend] ?? blend);
        } },
    });
    if (kind === "Sprite" || kind === "MovieClip")
        Object.defineProperties(view, {...spriteCursor(node), ...spriteDragging(node)});
    installDisplayControls(view, node, kind);
    if (["Sprite", "MovieClip", "Loader", "TextLine"].includes(kind))
        Object.defineProperty(view, "textSnapshot", {get: () => new TextSnapshot(node)});
    if (kind === "MovieClip") Object.defineProperties(view, Object.getOwnPropertyDescriptors(dynamicMovieTimeline(node)));
    view.bindView = instance => {
        visibleView = instance;
        displayNodes.set(instance, node);
        displayViews.set(node, instance);
        displayTypes.set(instance, kind);
    };
    view.bindView(view);
    return view;
}

function scriptTimer(initialDelay, initialRepeats = 0) {
    const node = new EventTarget();
    let timeout = null, currentCount = 0, running = false;
    let delay, repeatCount;
    const stop = () => { clearTimeout(timeout); timeout = null; running = false; };
    const schedule = () => {
        timeout = setTimeout(() => {
            timeout = null;
            ++currentCount;
            node.dispatchEvent(scriptEvent("timer"));
            if (running && repeatCount && currentCount >= repeatCount) {
                stop();
                node.dispatchEvent(scriptEvent("timerComplete"));
            } else if (running && timeout === null) schedule();
        }, delay);
    };
    const timer = Object.assign(eventView(node), {
        start() {
            if (running || repeatCount && currentCount >= repeatCount) return;
            running = true;
            schedule();
        },
        stop,
        bindView(instance) { displayViews.set(node, instance); },
        reset() { stop(); currentCount = 0; },
    });
    Object.defineProperties(timer, {
        delay: {
            get: () => delay,
            set: value => {
                if (!Number.isFinite(value) || value < 0) throw new RangeError("Intervalle Timer invalide.");
                delay = value;
                if (running) { stop(); timer.start(); }
            },
        },
        repeatCount: {
            get: () => repeatCount,
            set: value => { repeatCount = Math.max(0, value | 0); if (repeatCount && currentCount >= repeatCount) stop(); },
        },
        currentCount: { get: () => currentCount },
        running: { get: () => running },
    });
    timer.delay = initialDelay;
    timer.repeatCount = initialRepeats;
    displayViews.set(node, timer);
    displayTypes.set(timer, "Timer");
    return timer;
}

)JS" R"JS(function rgba(value, opaque = false) {
    return "rgba(" + (value >>> 16 & 255) + "," + (value >>> 8 & 255) + "," + (value & 255) +
        "," + (opaque ? 1 : (value >>> 24) / 255) + ")";
}


const littleEndianPixels = new Uint8Array(new Uint32Array([1]).buffer)[0] === 1;

// The SVG 1.1 turbulence lattice uses the Park–Miller generator and unit gradients.
let perlinSeed, perlinLattice;

// Bound a working ImageData to 256 KiB. Keep absolute coordinates for
// procedural textures, and commit all bands before notifying Bitmap views.
function pixelBandRows(width, height) {
    return Math.min(height, Math.max(1, Math.floor(65536 / width)));
}
function noiseLattice(seed) {
    seed |= 0;
    if (seed === perlinSeed) return perlinLattice;
    const table = new ArrayBuffer(512 + 4 * 256 * 16);
    const permutation = new Uint8Array(table, 0, 512);
    const gradients = new Float64Array(table, 512);
    let state = seed <= 0 ? 1 - seed % 2147483646 : Math.min(seed, 2147483646);
    const random = () => state = state * 16807 % 2147483647;
    for (let index = 0; index < gradients.length; index += 2) {
        const x = (random() & 511) - 256, y = (random() & 511) - 256;
        const length = Math.sqrt(x * x + y * y);
        gradients[index] = x / length;
        gradients[index + 1] = y / length;
    }
    for (let index = 0; index < 256; ++index) permutation[index] = index;
    for (let index = 255; index > 0; --index) {
        const other = random() & 255, value = permutation[index];
        permutation[index] = permutation[other];
        permutation[other] = value;
    }
    permutation.copyWithin(256, 0, 256);
    perlinSeed = seed;
    return perlinLattice = { table, permutation, gradients };
}

function noiseFrequency(base, size, stitch) {
    const frequency = 1 / Number(base);
    if (!Number.isFinite(frequency) || frequency === 0) return 0;
    if (!stitch) return frequency;
    const low = Math.floor(size * frequency) / size, high = Math.ceil(size * frequency) / size;
    return frequency / low < high / frequency ? low : high;
}

function noiseAxes(width, height, baseX, baseY, passes, stitch, offsets, permutation) {
    // Two lattice indices, the fractional coordinate, and its cubic interpolation weight.
    const grid = new ArrayBuffer((width + height) * passes * 24);
    const indices = new Int32Array(grid), values = new Float64Array(grid);
    const freqX = noiseFrequency(baseX, width, stitch), freqY = noiseFrequency(baseY, height, stitch);
    let entry = 0;
    for (let octave = 0, ratio = 1; octave < passes; ++octave, ratio *= 2) {
        const offset = offsets?.[octave];
        for (let axis = 0; axis < 2; ++axis) {
            const size = axis === 0 ? width : height, frequency = axis === 0 ? freqX : freqY;
            const shift = Number(axis === 0 ? offset?.x : offset?.y) || 0;
            const period = stitch ? Math.trunc(size * frequency + 0.5) * ratio : 0;
            const wrap = 4096 + period;
            for (let index = 0; index < size; ++index, ++entry) {
                const coordinate = (index + shift) * frequency * ratio + 4096;
                // Large negative offsets (or later octaves) can cross the 4096
                // bias. The sample must stay inside its cell, with 0 <= t < 1.
                const cell = Math.floor(coordinate), fraction = coordinate - cell;
                const first = (cell - (period && cell >= wrap ? period : 0)) & 255;
                const second = (cell + 1 - (period && cell + 1 >= wrap ? period : 0)) & 255;
                indices[entry * 6] = axis === 0 ? permutation[first] : first;
                indices[entry * 6 + 1] = axis === 0 ? permutation[second] : second;
                values[entry * 3 + 1] = fraction;
                values[entry * 3 + 2] = fraction * fraction * (3 - 2 * fraction);
            }
        }
    }
    return grid;
}

function fillPerlin(data, width, height, grid, lattice, passes, channels, grayscale, fractal, publish) {
    // All pixels in one horizontal lattice cell use the same four gradients.
    // Accumulate in octave order, with the original double-precision dot products.
    const indices = new Int32Array(grid), values = new Float64Array(grid);
    const { permutation, gradients } = lattice;
    const stride = width + height;
    const sums = new Float64Array(width);
    const ends = new Uint32Array(width * passes);
    for (let octave = 0; octave < passes; ++octave) {
        const base = octave * stride;
        for (let x = 0; x < width;) {
            const start = x, p = (base + x) * 6;
            do { ++x; } while (x < width && indices[(base + x) * 6] === indices[p] &&
                indices[(base + x) * 6 + 1] === indices[p + 1]);
            ends[octave * width + start] = x;
        }
    }
    const band = data.length / (4 * width);
    for (let firstRow = 0; firstRow < height; firstRow += band) {
        const rows = Math.min(band, height - firstRow), length = rows * width * 4;
        let component = 0;
        for (let channel = 0; channel < 4; ++channel) {
            if (!(channels & (1 << channel)) || (grayscale && channel !== 0 && channel !== 3)) continue;
            const base = component++ * 512;
            for (let y = 0; y < rows; ++y) {
                sums.fill(0);
                for (let octave = 0, weight = 1; octave < passes; ++octave, weight *= 0.5) {
                    const row = octave * stride + width + firstRow + y;
                    const top = indices[row * 6], bottom = indices[row * 6 + 1];
                    const dy = values[row * 3 + 1], fy = values[row * 3 + 2];
                    for (let x = 0; x < width;) {
                        const end = ends[octave * width + x];
                        const cell = (octave * stride + x) * 6;
                        const left = indices[cell], right = indices[cell + 1];
                        const tl = base + 2 * permutation[left + top], tr = base + 2 * permutation[right + top];
                        const bl = base + 2 * permutation[left + bottom], br = base + 2 * permutation[right + bottom];
                        const ax = gradients[tl], ay = gradients[tl + 1] * dy;
                        const bx = gradients[tr], by = gradients[tr + 1] * dy;
                        const cx = gradients[bl], cy = gradients[bl + 1] * (dy - 1);
                        const ex = gradients[br], ey = gradients[br + 1] * (dy - 1);
                        for (let pos = cell / 2; x < end; ++x, pos += 3) {
                            const dx = values[pos + 1], fx = values[pos + 2];
                            const a = ax * dx + ay, b = bx * (dx - 1) + by;
                            const c = cx * dx + cy, d = ex * (dx - 1) + ey;
                            const upper = a + fx * (b - a), lower = c + fx * (d - c);
                            const noise = upper + fy * (lower - upper);
                            sums[x] += weight * (fractal ? noise : Math.abs(noise));
                        }
                    }
                }
                for (let x = 0, p = y * width * 4 + channel; x < width; ++x, p += 4) {
                    const scaled = sums[x] * 255;
                    data[p] = Math.trunc(fractal ? ((scaled + 255) + 0.5) * 0.5 : scaled + 0.5);
                }
            }
        }
        if (grayscale)
            for (let p = 0; p < length; p += 4) data[p + 1] = data[p + 2] = data[p];
        if (!(channels & 8))
            for (let p = 3; p < length; p += 4) data[p] = 255;
        publish(firstRow, rows);
    }
}

)JS" R"JS(function argbPixel(data, offset) {
    return ((data[offset + 3] << 24) | (data[offset] << 16) | (data[offset + 1] << 8) | data[offset + 2]) >>> 0;
}

function storeArgb(data, offset, color, transparent) {
    data[offset] = color >>> 16 & 255;
    data[offset + 1] = color >>> 8 & 255;
    data[offset + 2] = color & 255;
    data[offset + 3] = transparent ? color >>> 24 : 255;
}

function premultipliedArgb(red, green, blue, alpha) {
    const scale = alpha / 255;
    return (alpha << 24) | (Math.round(red * scale) << 16) | (Math.round(green * scale) << 8) | Math.round(blue * scale);
}

function bitmapTransfer(source, destination, rect, target) {
    const sx = Math.trunc(rect.x), sy = Math.trunc(rect.y), dx = Math.trunc(target.x), dy = Math.trunc(target.y);
    const left = Math.max(0, -sx, -dx), top = Math.max(0, -sy, -dy);
    const width = Math.min(Math.trunc(rect.width), source.width - sx, destination.width - dx) - left;
    const height = Math.min(Math.trunc(rect.height), source.height - sy, destination.height - dy) - top;
    return width > 0 && height > 0 ? {sx: sx + left, sy: sy + top, dx: dx + left, dy: dy + top, width, height} : null;
}

const pixelComparisons = new Map([
    ["<", (a, b) => a < b], ["<=", (a, b) => a <= b], [">", (a, b) => a > b],
    [">=", (a, b) => a >= b], ["==", (a, b) => a === b], ["!=", (a, b) => a !== b],
]);

// Feedback masks for the right-shifting LFSR used by Flash's rectangular dissolve.
const dissolveFeedback = [0, 1, 3, 6, 12, 20, 48, 96, 184, 272, 576, 1280, 3232, 6912,
    13568, 24576, 46080, 73728, 132096, 466944, 589824, 1310720, 3145728, 4325376,
    14155776, 18874368, 59244544];

function bitmapImage(value) {
    const pixels = bitmapDataViews.get(value);
    if (!pixels) throw new TypeError("BitmapData attendu.");
    if (!(pixels.width && pixels.height)) throw new as3Errors.ArgumentError("BitmapData libéré.");
    return pixels;
}

function convolvePixels(source, area, filter, destination) {
    const {sx, sy, width, height} = area;
    const columns = filter.matrixX, rows = filter.matrixY, kernel = filter.matrix;
    if (!(columns && rows && kernel.length)) return source.context.getImageData(sx, sy, width, height);
    const centerX = columns >> 1, centerY = rows >> 1;
    const x0 = Math.max(0, sx - centerX), y0 = Math.max(0, sy - centerY);
    const x1 = Math.min(source.width, sx + width + columns - centerX - 1);
    const y1 = Math.min(source.height, sy + height + rows - centerY - 1);
    const stride = x1 - x0;
    const input = source.context.getImageData(x0, y0, stride, y1 - y0).data;
    const output = destination.context.createImageData(width, height);
    const {data} = output;
    const edge = [filter.color >>> 16 & 255, filter.color >>> 8 & 255, filter.color & 255, filter.alpha * 255];
    const divisor = Number(filter.divisor) || 1, bias = Number(filter.bias) || 0;
    const taps = [];
    for (let my = 0; my < rows; my++)
        for (let mx = 0; mx < columns; mx++) {
            const weight = kernel[my * columns + mx] || 0;
            if (weight) taps.push([mx - centerX, my - centerY, weight]);
        }
    let pixel = 0;
    for (let y = sy; y < sy + height; y++) {
        for (let x = sx; x < sx + width; x++, pixel += 4) {
            let r = 0, g = 0, b = 0, a = 0;
            for (const [dx, dy, weight] of taps) {
                let px = x + dx, py = y + dy;
                let sample = input, offset = 0;
                if (px < 0 || py < 0 || px >= source.width || py >= source.height) {
                    if (filter.clamp) {
                        px = Math.max(0, Math.min(source.width - 1, px));
                        py = Math.max(0, Math.min(source.height - 1, py));
                    } else sample = edge;
                }
                if (sample === input) offset = ((py - y0) * stride + px - x0) * 4;
                r += sample[offset] * weight; g += sample[offset + 1] * weight;
                b += sample[offset + 2] * weight; a += sample[offset + 3] * weight;
            }
            data[pixel] = r / divisor + bias;
            data[pixel + 1] = g / divisor + bias;
            data[pixel + 2] = b / divisor + bias;
            data[pixel + 3] = !destination.transparent ? 255 : filter.preserveAlpha ?
                input[((y - y0) * stride + x - x0) * 4 + 3] : a / divisor + bias;
        }
    }
    return output;
}

)JS" R"JS(let pngCrcTable;
function pngChunk(bytes, view, offset, type, length) {
    view.setUint32(offset, length);
    view.setUint32(offset + 4, type);
    pngCrcTable ??= Uint32Array.from({length: 256}, (_, value) => {
        for (let bit = 0; bit < 8; bit++) value = (value >>> 1) ^ ((value & 1) ? 0xedb88320 : 0);
        return value;
    });
    const end = offset + 8 + length;
    let crc = 0xffffffff;
    for (let i = offset + 4; i < end; i++) crc = (crc >>> 8) ^ pngCrcTable[(crc ^ bytes[i]) & 255];
    view.setUint32(end, crc ^ 0xffffffff);
    return end + 4;
}

function encodeFastPng(context, x, y, width, height) {
    const rgba = context.getImageData(x, y, width, height).data;
    const stride = width * 4 + 1, rawLength = stride * height, blockSize = 65535;
    const streamLength = 6 + rawLength + 5 * Math.ceil(rawLength / blockSize);
    const bytes = new Uint8Array(8 + 25 + 12 + streamLength + 12), view = new DataView(bytes.buffer);
    bytes.set([137, 80, 78, 71, 13, 10, 26, 10]);
    view.setUint32(16, width); view.setUint32(20, height);
    bytes.set([8, 6, 0, 0, 0], 24);
    const dataChunk = pngChunk(bytes, view, 8, 0x49484452, 13);
    let offset = dataChunk + 8, row = 0, pixel = 0, a = 1, b = 0;
    bytes.set([0x78, 0x01], offset);
    offset += 2;
    for (let remaining = rawLength; remaining > 0;) {
        const length = Math.min(remaining, blockSize);
        remaining -= length;
        bytes[offset++] = remaining === 0 ? 1 : 0;
        view.setUint16(offset, length, true);
        view.setUint16(offset + 2, ~length & 0xffff, true);
        offset += 4;
        for (let i = 0; i < length; i++) {
            const value = row ? rgba[pixel++] : 0;
            bytes[offset++] = value;
            if (++row === stride) row = 0;
            a += value; if (a >= 65521) a -= 65521;
            b += a; if (b >= 65521) b -= 65521;
        }
    }
    view.setUint32(offset, b << 16 | a);
    const end = pngChunk(bytes, view, dataChunk, 0x49444154, streamLength);
    pngChunk(bytes, view, end, 0x49454e44, 0);
    return bytes;
}

class BitmapData {
    #canvas;
    #context;
    #fills;
    constructor(width, height, transparent = true, color = 0xffffffff, image) {
        bitmapDataViews.set(this, this);
        this.listeners = new Set();
        this.locked = false;
        this.revision = 0;
        this.initialize(width, height, transparent, color, image);
    }
    initialize(width, height, transparent = true, color = 0xffffffff, image) {
        width = Math.trunc(Number(width));
        height = Math.trunc(Number(height));
        transparent = Boolean(transparent);
        if (!Number.isInteger(width) || !Number.isInteger(height) || width < 1 || height < 1 ||
            width > 8192 || height > 8192 || width * height > 0x1000000)
            throw new RangeError("Dimensions BitmapData invalides.");
        if (transparent !== this.transparent) this.#canvas = this.#context = null;
        this.pixelWidth = width;
        this.pixelHeight = height;
        this.transparent = transparent;
        // An unexposed bitmap can stay a short list of solid regions. Once
        // a consumer obtains its surface, keep that same live canvas.
        this.#fills = !image && !this.#canvas ? [] : null;
        if (!this.#fills) this.#allocateSurface();
        if (image) {
            this.context.drawImage(image, 0, 0);
            this.update();
            this.linkedUrl = image.src;
        } else {
            this.fillRect(this.rect, color);
            this.pristine = this.transparent && color >>> 24 === 0;
        }
    }
    #allocateSurface() {
        const canvas = this.#canvas ??= document.createElement("canvas");
        canvas.width = this.width;
        canvas.height = this.height;
        const context = this.#context = canvas.getContext("2d", {alpha:this.transparent, willReadFrequently:true});
        const fills = this.#fills;
        this.#fills = null;
        if (fills) for (const {x, y, width, height, color} of fills)
            this.#paintRect(context, x, y, width, height, color);
    }
    get canvas() {
        if (!this.#canvas) this.#allocateSurface();
        return this.#canvas;
    }
    get context() {
        if (!this.#context) this.#allocateSurface();
        return this.#context;
    }
    get width() { return this.pixelWidth; }
    get height() { return this.pixelHeight; }
    get rect() { return new Rectangle(0, 0, this.width, this.height); }
    imageUrl() { return this.linkedUrl || (this.maskImage ??= this.canvas.toDataURL()); }
    encode(rect, compressor, output = null) {
        if (rect == null || compressor == null) throw new as3Errors.TypeError("Rectangle ou encodeur manquant.", 2007);
        const format = displayTypes.get(compressor);
        const mime = format === "JPEGEncoderOptions" ? "image/jpeg" : format === "PNGEncoderOptions" ? "image/png" : null;
        if (!mime) throw new TypeError("Encodeur BitmapData non pris en charge.");
        const quality = Number(compressor.quality);
        if (mime === "image/jpeg" && quality > 100) throw new as3Errors.RangeError("Qualité JPEG hors limites.", 2006);
        const left = Math.max(0, Math.floor(rect.x)), top = Math.max(0, Math.floor(rect.y));
        const width = Math.min(this.width, Math.ceil(rect.x + rect.width)) - left;
        const height = Math.min(this.height, Math.ceil(rect.y + rect.height)) - top;
        if (!(width > 0 && height > 0)) return null;
        if (mime === "image/png" && compressor.fastCompression) {
            const bytes = encodeFastPng(this.context, left, top, width, height);
            (output ??= new ByteArray()).writeBytes(new ByteArray(bytes, true));
            return output;
        }
        let canvas = this.canvas;
        if (left || top || width !== this.width || height !== this.height) {
            canvas = document.createElement("canvas");
            canvas.width = width;
            canvas.height = height;
            canvas.getContext("2d").drawImage(this.canvas, left, top, width, height, 0, 0, width, height);
        }
        let uri;
        try { uri = canvas.toDataURL(mime, quality / 100); }
        finally { if (canvas !== this.#canvas) canvas.width = 0; }
        const bytes = Uint8Array.from(atob(uri.slice(uri.indexOf(",") + 1)), char => char.charCodeAt(0));
        (output ??= new ByteArray()).writeBytes(new ByteArray(bytes, true));
        return output;
    }
    lock() { this.locked = true; }
    unlock() { this.locked = false; this.update(); }
    update() {
        ++this.revision;
        this.pristine = false;
        this.sample = null;
        this.sampleWords = null;
        this.pixelTile = this.pixelTiles = null;
        this.tileMisses = 0;
        this.maskImage = null;
        this.linkedUrl = "";
        if (!this.locked) for (const observer of this.listeners) {
            const redraw = observer.deref();
            if (redraw) redraw();
            else this.listeners.delete(observer);
        }
    }
    readPixel(x, y, includeAlpha) {
        x = Math.trunc(x); y = Math.trunc(y);
        const { pixelWidth: width, pixelHeight: height } = this;
        if (!(x >= 0 && y >= 0 && x < width && y < height)) return 0;
        if (this.#fills) {
            for (let i = this.#fills.length - 1; i >= 0; --i) {
                const fill = this.#fills[i];
                if (x < fill.x || y < fill.y || x >= fill.x + fill.width || y >= fill.y + fill.height) continue;
                const alpha = this.transparent ? fill.color >>> 24 : 255;
                if (!alpha) return 0;
                if (alpha === 255) return includeAlpha ? (fill.color | 0xff000000) >>> 0 : fill.color & 0xffffff;
                // Let the browser handle premultiplication and rounding.
                break;
            }
        }
        // Keep nearby collision / picking queries in a small working set.
        // Only promote a large bitmap when reads cover a substantial area.
        let data = this.sample, index = y * width + x;
        if (!data && width * height > 16384) {
            let tile = this.pixelTile;
            const left = x & ~31, top = y & ~31;
            if (!tile || tile.left !== left || tile.top !== top) {
                const key = top * width + left;
                tile = this.pixelTiles?.get(key);
                if (!tile && ++this.tileMisses <= Math.max(12, Math.ceil(width * height / 8192))) {
                    const w = Math.min(32, width - left), h = Math.min(32, height - top);
                    tile = {left, top, w, data: this.context.getImageData(left, top, w, h).data};
                    if (this.pixelTile) {
                        const tiles = this.pixelTiles ??= new Map([[this.pixelTile.top * width + this.pixelTile.left, this.pixelTile]]);
                        if (tiles.size === 16) tiles.delete(tiles.keys().next().value);
                        tiles.set(key, tile);
                    }
                }
                this.pixelTile = tile;
            }
            if (tile) {
                data = tile.data;
                index = (y - top) * tile.w + x - left;
            }
        }
        if (!data) {
            this.pixelTile = this.pixelTiles = null;
            data = this.sample = this.context.getImageData(0, 0, width, height).data;
        }
        if (littleEndianPixels && data === this.sample) {
            const words = this.sampleWords ??= new Uint32Array(data.buffer, data.byteOffset, data.length / 4);
            const rgba = words[index];
            const rgb = ((rgba & 255) << 16) | (rgba & 0xff00) | ((rgba >>> 16) & 255);
            return includeAlpha ? ((rgba & 0xff000000) | rgb) >>> 0 : rgb;
        }
        const pixel = index * 4;
        const rgb = (data[pixel] << 16) | (data[pixel + 1] << 8) | data[pixel + 2];
        return includeAlpha ? ((data[pixel + 3] << 24) | rgb) >>> 0 : rgb;
    }
    getPixel(x, y) { return this.readPixel(x, y, false); }
    getPixel32(x, y) { return this.readPixel(x, y, true); }
    pixelRegion(rect) {
        const left = Math.max(0, Math.trunc(rect.x)), top = Math.max(0, Math.trunc(rect.y));
        const width = Math.min(this.width, Math.trunc(rect.x + rect.width)) - left;
        const height = Math.min(this.height, Math.trunc(rect.y + rect.height)) - top;
        return {left, top, width: Math.max(0, width), height: Math.max(0, height)};
    }
    getPixels(rect) {
        return new ByteArray(this.#pixelBytes(rect, false), true);
    }
    copyPixelsToByteArray(rect, destination) {
        if (!(destination instanceof ByteArray)) throw new TypeError("ByteArray attendu pour les pixels.");
        const bytes = this.#pixelBytes(rect, destination.endian === "littleEndian");
        if (bytes.length) destination.writeBytes(new ByteArray(bytes, true));
    }
    #pixelBytes(rect, little) {
        const {left, top, width, height} = this.pixelRegion(rect);
        if (!(width && height)) return new Uint8Array();
        const {data} = this.context.getImageData(left, top, width, height);
        // getImageData owns a fresh copy. Reorder it in place instead of
        // allocating a second frame, independently of native byte order.
        const argb = new Uint8Array(data.buffer, data.byteOffset, data.byteLength);
        if (little) {
            for (let offset = 0; offset < argb.length; offset += 4) {
                const red = argb[offset];
                argb[offset] = argb[offset + 2];
                argb[offset + 2] = red;
            }
        } else {
            for (let offset = 0; offset < argb.length; offset += 4) {
                const alpha = argb[offset + 3];
                argb[offset + 3] = argb[offset + 2];
                argb[offset + 2] = argb[offset + 1];
                argb[offset + 1] = argb[offset];
                argb[offset] = alpha;
            }
        }
        return argb;
    }
    getVector(rect) {
        const {left, top, width, height} = this.pixelRegion(rect);
        if (!(width && height)) return typedVector("uint", 0, false);
        const {data} = this.context.getImageData(left, top, width, height);
        return typedVector("uint", width * height, false, pixel => argbPixel(data, pixel * 4));
    }
    writeRegion(area, read) {
        if (!(area.width && area.height)) return;
        const image = this.context.getImageData(area.left, area.top, area.width, area.height);
        const {data} = image;
        try {
            for (let i = 0, pos = 0; i < data.length; i += 4, ++pos) {
                storeArgb(data, i, read(pos), this.transparent);
            }
        } finally {
            this.context.putImageData(image, area.left, area.top);
            this.update();
        }
    }
    setVector(rect, pixels) {
        const area = this.pixelRegion(rect);
        if (!pixels || pixels.length < area.width * area.height)
            throw new RangeError("Vector de pixels BitmapData trop court.");
        this.writeRegion(area, index => pixels[index]);
    }
    setPixels(rect, input) {
        if (typeof input?.readUnsignedInt !== "function") throw new TypeError("ByteArray attendu pour les pixels.");
        this.writeRegion(this.pixelRegion(rect), input.readUnsignedInt);
    }

)JS" R"JS(    #mapPixels(source, rect, target, map) {
        source = bitmapImage(source);
        const area = bitmapTransfer(source, this, rect, target);
        if (!area) return;
        const {sx, sy, dx, dy, width, height} = area;
        const input = source.context.getImageData(sx, sy, width, height).data;
        const output = this.context.getImageData(dx, dy, width, height);
        for (let offset = 0; offset < input.length; offset += 4) {
            const color = map(argbPixel(input, offset), argbPixel(output.data, offset));
            if (color !== undefined) storeArgb(output.data, offset, color, this.transparent);
        }
        this.context.putImageData(output, dx, dy);
        this.update();
    }
    threshold(source, rect, target, operation, threshold, color = 0, mask = 0xffffffff, copySource = false) {
        const compare = pixelComparisons.get(operation);
        if (!compare) throw new as3Errors.ArgumentError("Opérateur BitmapData.threshold invalide.");
        const limit = (threshold & mask) >>> 0;
        let matches = 0;
        this.#mapPixels(source, rect, target, pixel => {
            if (!compare((pixel & mask) >>> 0, limit)) return copySource ? pixel : undefined;
            matches++;
            return color;
        });
        return matches;
    }
    pixelDissolve(source, rect, target, seed = 0, count = 0, color = 0) {
        if (source == null || rect == null || target == null)
            throw new as3Errors.TypeError("Bitmap, rectangle ou position manquants.", 2007);
        seed |= 0;
        count |= 0;
        if (count < 0) throw new as3Errors.RangeError("Nombre de pixels négatif.", 2027);
        source = bitmapImage(source);
        const area = bitmapTransfer(source, this, rect, target);
        if (!area || area.width < 2 || area.height < 2) return seed;
        const {sx, sy, width, height} = area;
        count ||= Math.floor(width * height / 30);
        if (!count) return seed;

        const fill = source === this, dx = fill ? sx : area.dx, dy = fill ? sy : area.dy;
        const input = fill ? null : source.context.getImageData(sx, sy, width, height).data;
        const output = this.context.getImageData(dx, dy, width, height);
        const paint = offset => storeArgb(output.data, offset, fill ? color : argbPixel(input, offset), this.transparent);
        const xBits = 32 - Math.clz32(width - 1), yBits = 32 - Math.clz32(height - 1);
        const mask = dissolveFeedback[xBits + yBits], xMask = (1 << xBits) - 1;
        const period = width * height - 1;
        // Every complete cycle paints the same nonzero positions and returns to the same phase.
        if (count > period) count = period + count % period;
        let state = (seed >>> 0) || mask;
        paint(0);
        while (count > 0) {
            const x = state & xMask, y = state >>> xBits;
            state = (state >>> 1) ^ ((state & 1) ? mask : 0);
            if (x >= width || y >= height) continue;
            paint(4 * (y * width + x));
            --count;
        }
        this.context.putImageData(output, dx, dy);
        this.update();
        return state | 0;
    }
    paletteMap(source, rect, target, red = null, green = null, blue = null, alpha = null) {
        this.#mapPixels(source, rect, target, pixel => {
            const r = pixel >>> 16 & 255, g = pixel >>> 8 & 255, b = pixel & 255, a = pixel >>> 24;
            return ((red == null ? r << 16 : red[r] | 0) + (green == null ? g << 8 : green[g] | 0) +
                (blue == null ? b : blue[b] | 0) + (alpha == null ? a << 24 : alpha[a] | 0)) >>> 0;
        });
    }
    merge(source, rect, target, red = 0, green = 0, blue = 0, alpha = 0) {
        const multiplier = value => Math.min(256, value >>> 0);
        const r = multiplier(red), g = multiplier(green), b = multiplier(blue), a = multiplier(alpha);
        const mix = (first, last, shift, amount) =>
            (((first >>> shift & 255) * amount + (last >>> shift & 255) * (256 - amount)) >>> 8) << shift;
        this.#mapPixels(source, rect, target, (first, last) =>
            mix(first, last, 16, r) | mix(first, last, 8, g) | mix(first, last, 0, b) | mix(first, last, 24, a));
    }
    scroll(x, y) {
        x |= 0; y |= 0;
        if (!(x || y)) return;
        const area = bitmapTransfer(this, this, this.rect, {x, y});
        if (!area) return;
        const {sx, sy, dx, dy, width, height} = area;
        const band = pixelBandRows(width, height), context = this.context;
        for (let offset = 0; offset < height; offset += band) {
            const rows = Math.min(band, height - offset);
            const row = dy > sy ? height - offset - rows : offset;
            context.putImageData(context.getImageData(sx, sy + row, width, rows), dx, dy + row);
        }
        this.update();
    }
    compare(value) {
        const other = bitmapImage(value);
        if (other.width !== this.width) return -3;
        if (other.height !== this.height) return -4;
        if (other === this) return 0;
        const left = this.context.getImageData(0, 0, this.width, this.height).data;
        const right = other.context.getImageData(0, 0, this.width, this.height).data;
        let difference;
        for (let index = 0; index < left.length; index += 4) {
            const r = left[index] - right[index], g = left[index + 1] - right[index + 1];
            const b = left[index + 2] - right[index + 2], a = left[index + 3] - right[index + 3];
            if (!(r || g || b || a)) continue;
            difference ??= this.context.createImageData(this.width, this.height);
            const pixels = difference.data;
            pixels[index] = r || g || b ? r & 255 : 255;
            pixels[index + 1] = r || g || b ? g & 255 : 255;
            pixels[index + 2] = r || g || b ? b & 255 : 255;
            pixels[index + 3] = r || g || b ? 255 : a & 255;
        }
        if (!difference) return 0;
        const result = nativeObject("BitmapData", this.width, this.height, true, 0);
        result.context.putImageData(difference, 0, 0);
        result.update();
        return result;
    }
    histogram(rect = null) {
        const {left, top, width, height} = this.pixelRegion(rect ?? this.rect);
        const counts = Array.from({length: 4}, () => new Uint32Array(256));
        const band = pixelBandRows(width, height);
        for (let y = 0; width && y < height; y += band) {
            const {data} = this.context.getImageData(left, top + y, width, Math.min(band, height - y));
            for (let index = 0; index < data.length; index += 4) {
                counts[0][data[index]]++;
                counts[1][data[index + 1]]++;
                counts[2][data[index + 2]]++;
                counts[3][data[index + 3]]++;
            }
        }
        return typedVector("Vector.<Number>", counts.map(items => typedVector("Number", items, false)), false);
    }
    getColorBoundsRect(mask, color, findColor = true) {
        const {width, height} = this;
        const band = pixelBandRows(width, height);
        let data = this.sample;
        // The native lookup compares masked premultiplied pixels to the premultiplied search color.
        const wanted = this.transparent ?
            premultipliedArgb(color >>> 16 & 255, color >>> 8 & 255, color & 255, color >>> 24) : color & 0xffffff;
        if (!this.transparent) mask &= 0xffffff;
        const find = Boolean(findColor);
        let left = width, top = height, right = -1, bottom = -1, offset = 0;
        for (let y = 0; y < height; y++) {
            if (!this.sample && y % band === 0) {
                data = this.context.getImageData(0, y, width, Math.min(band, height - y)).data;
                offset = 0;
            }
            for (let x = 0; x < width; x++, offset += 4) {
                const alpha = data[offset + 3];
                const pixel = alpha === 255 ? argbPixel(data, offset) :
                    premultipliedArgb(data[offset], data[offset + 1], data[offset + 2], alpha);
                if (((pixel & mask) === wanted) !== find) continue;
                left = Math.min(left, x); top = Math.min(top, y);
                right = Math.max(right, x); bottom = y;
            }
        }
        return right < left ? new Rectangle() : new Rectangle(left, top, right - left + 1, bottom - top + 1);
    }
    hitTest(firstPoint, firstAlphaThreshold, second, secondPoint = null, secondAlphaThreshold = 1) {
        const bitmap = bitmapDataViews.get(second) ?? bitmapDataViews.get(bitmapViews.get(second)?.());
        const x = Math.trunc(firstPoint.x), y = Math.trunc(firstPoint.y);
        if (second instanceof Point) {
            const atX = Math.trunc(second.x) - x, atY = Math.trunc(second.y) - y;
            return atX >= 0 && atY >= 0 && atX < this.width && atY < this.height &&
                (this.getPixel32(atX, atY) >>> 24) >= (firstAlphaThreshold >>> 0);
        }
        if (!bitmap && !(second instanceof Rectangle)) throw new as3Errors.ArgumentError("Cible BitmapData.hitTest invalide.");
        const bx = Math.trunc(secondPoint?.x ?? second.x ?? 0), by = Math.trunc(secondPoint?.y ?? second.y ?? 0);
        const left = Math.max(x, bx), top = Math.max(y, by);
        const right = Math.min(x + this.width, bx + (bitmap?.width ?? Math.trunc(second.width)));
        const bottom = Math.min(y + this.height, by + (bitmap?.height ?? Math.trunc(second.height)));
        if (left >= right || top >= bottom) return false;
        const alpha = firstAlphaThreshold >>> 0, otherAlpha = secondAlphaThreshold >>> 0;
        if (!this.transparent && (!bitmap || !bitmap.transparent)) return true;
        const width = right - left, band = pixelBandRows(width, bottom - top);
        for (let row = top; row < bottom; row += band) {
            const rows = Math.min(band, bottom - row);
            const first = this.transparent ? this.context.getImageData(left - x, row - y, width, rows).data : null;
            const other = bitmap?.transparent ? (bitmap === this && x === bx && y === by ? first :
                bitmap.context.getImageData(left - bx, row - by, width, rows).data) : null;
            for (let offset = 3; offset < width * rows * 4; offset += 4)
                if ((!first || first[offset] >= alpha) && (!other || other[offset] >= otherAlpha)) return true;
        }
        return false;
    }
    floodFill(x, y, color) {
        x |= 0; y |= 0;
        const {width, height} = this;
        if (x < 0 || y < 0 || x >= width || y >= height) return;
        const image = this.context.getImageData(0, 0, width, height);
        const words = new Uint32Array(image.data.buffer, image.data.byteOffset, width * height);
        const seed = y * width + x, target = words[seed];
        const fill = new Uint8Array(4);
        storeArgb(fill, 0, color, this.transparent);
        const replacement = new Uint32Array(fill.buffer)[0];
        if (target === replacement) return;
        const runs = [seed];
        while (runs.length) {
            let at = runs.pop();
            if (words[at] !== target) continue;
            const row = at - at % width;
            const end = row + width;
            while (at > row && words[at - 1] === target) at--;
            let up = false, down = false;
            for (; at < end && words[at] === target; at++) {
                words[at] = replacement;
                const hasUp = row > 0 && words[at - width] === target;
                const hasDown = end < words.length && words[at + width] === target;
                if (hasUp && !up) runs.push(at - width);
                if (hasDown && !down) runs.push(at + width);
                up = hasUp; down = hasDown;
            }
        }
        this.context.putImageData(image, 0, 0);
        this.update();
    }

)JS" R"JS(    setPixel(x, y, rgb) {
        x = Math.trunc(x); y = Math.trunc(y);
        if (x < 0 || y < 0 || x >= this.width || y >= this.height) return;
        const alpha = !this.transparent ? 255 : this.sample ?
            this.sample[(y * this.width + x) * 4 + 3] : this.context.getImageData(x, y, 1, 1).data[3];
        this.setPixel32(x, y, (alpha << 24) | (rgb & 0xffffff));
    }
    setPixel32(x, y, color) {
        x = Math.trunc(x); y = Math.trunc(y);
        if (x < 0 || y < 0 || x >= this.width || y >= this.height) return;
        this.pixel ??= this.context.createImageData(1, 1);
        const bytes = this.pixel.data;
        bytes[0] = color >>> 16 & 255;
        bytes[1] = color >>> 8 & 255;
        bytes[2] = color & 255;
        bytes[3] = this.transparent ? color >>> 24 : 255;
        this.context.putImageData(this.pixel, x, y);
        this.update();
    }
    clone() {
        const copy = new BitmapData(this.width, this.height, this.transparent, 0);
        if (this.#fills) copy.#fills = this.#fills.slice();
        else copy.context.drawImage(this.canvas, 0, 0);
        copy.update();
        return copy;
    }
    dispose() {
        this.#fills = null;
        this.pixelWidth = this.pixelHeight = 0;
        if (this.#canvas) this.#canvas.width = this.#canvas.height = 0;
        this.update();
        this.listeners.clear();
    }
    fillRect(rect, color) {
        const {x, y, width, height} = rect;
        // Bound both the retained commands and the worst-case point lookup.
        // Fractional edges and non-numeric coercions need the live context.
        if (this.#fills && typeof color === "number" && Number.isInteger(x) && Number.isInteger(y) &&
            Number.isInteger(width) && Number.isInteger(height) && x >= 0 && y >= 0 &&
            width > 0 && height > 0 && x + width <= this.width && y + height <= this.height) {
            if (width === this.width && height === this.height) this.#fills.length = 0;
            if (this.#fills.length < 32) {
                this.#fills.push({x, y, width, height, color});
                this.update();
                return;
            }
        }
        this.#paintRect(this.context, x, y, width, height, color);
        this.update();
    }
    #paintRect(context, x, y, width, height, color) {
        // An opaque, pixel-aligned source-over fill replaces the entire covered area.
        // Leave the two operations intact for partial edge coverage and alpha.
        if (typeof color !== "number" || (this.transparent && color >>> 24 !== 255) ||
            !Number.isInteger(x) || !Number.isInteger(y) || !Number.isInteger(width) || !Number.isInteger(height))
            context.clearRect(x, y, width, height);
        context.fillStyle = rgba(color, !this.transparent);
        context.fillRect(x, y, width, height);
    }
    noise(seed, low = 0, high = 255, channels = 7, grayscale = false) {
        const width = this.width, height = this.height, band = pixelBandRows(width, height);
        const image = this.context.createImageData(width, band);
        let random = (seed >>> 0) || 1;
        const next = () => {
            random ^= random << 13;
            random ^= random >>> 17;
            random ^= random << 5;
            return low + (random >>> 0) % Math.max(1, high - low + 1);
        };
        for (let top = 0; top < height; top += band) {
            const rows = Math.min(band, height - top), length = rows * width * 4;
            for (let index = 0; index < length; index += 4) {
                const shade = grayscale ? next() : 0;
                for (let channel = 0; channel < 3; ++channel)
                    image.data[index + channel] = grayscale ? shade : channels & (1 << channel) ? next() : 0;
                image.data[index + 3] = this.transparent && (channels & 8) ? next() : 255;
            }
            this.context.putImageData(image, 0, top, 0, 0, width, rows);
        }
        this.update();
    }
    perlinNoise(baseX, baseY, octaves, seed, stitch = false, fractal = false, channels = 7, grayscale = false, offsets = []) {
        const width = this.width, height = this.height;
        const band = pixelBandRows(width, height);
        const image = this.context.createImageData(width, band);
        const passes = Math.min(16, octaves >>> 0);
        const lattice = noiseLattice(seed);
        const grid = noiseAxes(width, height, baseX, baseY, passes, stitch, offsets, lattice.permutation);
        const activeChannels = (grayscale ? 7 : channels & 7) | (this.transparent ? channels & 8 : 0);
        const publish = (top, rows) => {
            if ((activeChannels & 8) && (activeChannels & 7))
                for (let index = 0; index < width * rows * 4; index += 4) {
                    // Flash writes premultiplied components. ImageData accepts straight alpha.
                    const alpha = image.data[index + 3];
                    if (alpha === 255) continue;
                    const scale = alpha ? 255 / alpha : 0;
                    image.data[index] *= scale;
                    image.data[index + 1] *= scale;
                    image.data[index + 2] *= scale;
                }
            this.context.putImageData(image, 0, top, 0, 0, width, rows);
        };
        if (!imageKernels?.perlin?.(image.data, width, height, grid, lattice.table, passes, activeChannels, grayscale, fractal, publish))
            fillPerlin(image.data, width, height, grid, lattice, passes, activeChannels, grayscale, fractal, publish);
        this.update();
    }
    colorTransform(rect, transform) {
        if (rect.width <= 0 || rect.height <= 0) return;
        if (transform.redMultiplier === 1 && transform.greenMultiplier === 1 && transform.blueMultiplier === 1 &&
            !transform.redOffset && !transform.greenOffset && !transform.blueOffset && !transform.alphaOffset &&
            transform.alphaMultiplier >= 0 && transform.alphaMultiplier <= 1) {
            if (!this.transparent || transform.alphaMultiplier === 1) return;
            const context = this.context;
            context.save();
            const area = new Path2D();
            area.rect(rect.x, rect.y, rect.width, rect.height);
            context.clip(area);
            context.globalCompositeOperation = "destination-in";
            context.globalAlpha = transform.alphaMultiplier;
            context.fillStyle = "white";
            context.fillRect(rect.x, rect.y, rect.width, rect.height);
            context.restore();
            this.update();
            return;
        }
        const image = this.context.getImageData(rect.x, rect.y, rect.width, rect.height);
        const channels = ["red", "green", "blue", "alpha"];
        const multipliers = channels.map(channel => transform[channel + "Multiplier"]);
        const offsets = channels.map(channel => transform[channel + "Offset"]);
        for (let index = 0; index < image.data.length; ++index) {
            const channel = index & 3;
            image.data[index] = image.data[index] * multipliers[channel] + offsets[channel];
        }
        this.context.putImageData(image, rect.x, rect.y);
        this.update();
    }
)JS" R"JS(    generateFilterRect(rect, filter) {
        const bounds = rect.clone();
        if (displayTypes.get(filter) === "ShaderFilter") {
            bounds.left -= filter.leftExtension;
            bounds.top -= filter.topExtension;
            bounds.right += filter.rightExtension;
            bounds.bottom += filter.bottomExtension;
            return bounds;
        }
        const effect = filterEffect(filter);
        if (effect?.[0] === 4 || effect?.[0] === 7) return gradientFilterBounds(rect, effect);
        if (!effect || effect[0] >= 5 || (effect[0] === 2 && (effect[7] & 128)) || (effect[0] === 3 && effect[10] === "inner"))
            return bounds;
        const x = Math.ceil(effect[1] / 2), y = Math.ceil(effect[2] / 2);
        const dx = effect[0] === 2 ? effect[3] : 0, dy = effect[0] === 2 ? effect[4] : 0;
        bounds.left = Math.floor(Math.min(rect.left, rect.left + dx - x));
        bounds.top = Math.floor(Math.min(rect.top, rect.top + dy - y));
        bounds.right = Math.ceil(Math.max(rect.right, rect.right + dx + x));
        bounds.bottom = Math.ceil(Math.max(rect.bottom, rect.bottom + dy + y));
        return bounds;
    }
    applyFilter(source, rect, target, filter) {
        if (!source?.width || !source.height || rect.width < 1 || rect.height < 1) return;
        if (displayTypes.get(filter) === "ShaderFilter") {
            source = bitmapImage(source);
            const bounds = this.generateFilterRect(rect, filter);
            const cropped = rect.x || rect.y || rect.width !== source.width || rect.height !== source.height;
            const input = cropped ? new BitmapData(rect.width, rect.height, true, 0) : source;
            let output;
            try {
                if (cropped) input.context.drawImage(source.canvas, -rect.x, -rect.y);
                output = new BitmapData(bounds.width, bounds.height, true, 0);
                shaders.draw(filter.shader, output, [input]);
                this.context.putImageData(output.context.getImageData(0, 0, output.width, output.height),
                    target.x - filter.leftExtension, target.y - filter.topExtension);
                this.update();
            } finally {
                output?.dispose();
                if (cropped) input.dispose();
            }
            return;
        }
        if (displayTypes.get(filter) === "ConvolutionFilter") {
            source = bitmapImage(source);
            const area = bitmapTransfer(source, this, rect, target);
            if (area) {
                this.context.putImageData(convolvePixels(source, area, filter, this), area.dx, area.dy);
                this.update();
            }
            return;
        }
        if (displayTypes.get(filter) === "ColorMatrixFilter") {
            const image = source.context.getImageData(rect.x, rect.y, rect.width, rect.height);
            const values = filter.matrix, bytes = image.data;
            for (let i = 0; i < bytes.length; i += 4) {
                const r = bytes[i], g = bytes[i + 1], b = bytes[i + 2], a = bytes[i + 3];
                for (let channel = 0; channel < 4; ++channel) {
                    const row = channel * 5;
                    bytes[i + channel] = values[row] * r + values[row + 1] * g + values[row + 2] * b + values[row + 3] * a + values[row + 4];
                }
                if (!this.transparent) bytes[i + 3] = 255;
            }
            this.context.putImageData(image, target.x, target.y);
            this.update();
            return;
        }
        if (displayTypes.get(filter) === "DisplacementMapFilter" && filter.mapBitmap?.width && filter.mapBitmap.height) {
            this.context.putImageData(displacePixels(this.context, source, rect, filter), target.x, target.y);
            this.update();
            return;
        }
        const effect = filterEffect(filter);
        if (effect?.[0] === 4 || effect?.[0] === 7) {
            applyBitmapGradient(this, source, rect, target, effect);
            return;
        }
        const pixels = document.createElement("canvas");
        pixels.width = Math.ceil(rect.width);
        pixels.height = Math.ceil(rect.height);
        const context = pixels.getContext("2d");
        try {
            if (effect) context.filter = svgFilter(null, [effect], 1);
            context.drawImage(source.canvas, rect.x, rect.y, rect.width, rect.height, 0, 0, rect.width, rect.height);
            this.context.clearRect(target.x, target.y, rect.width, rect.height);
            this.context.drawImage(pixels, target.x, target.y);
        } finally { pixels.width = 0; }
        this.update();
    }
    copyPixels(source, rect, target, alpha = null, alphaPoint = null, mergeAlpha = false) {
        if (!source?.canvas || rect.width <= 0 || rect.height <= 0) return;
        if (!alpha && mergeAlpha && rect.x === 0 && rect.y === 0 && rect.width === source.width && rect.height === source.height) {
            this.context.drawImage(source.canvas, target.x, target.y);
            this.update();
            return;
        }
        let pixels = source.canvas, temporary;
        let x = rect.x, y = rect.y;
        if (alpha?.canvas) {
            temporary = pixels = document.createElement("canvas");
            pixels.width = Math.ceil(rect.width);
            pixels.height = Math.ceil(rect.height);
            const context = pixels.getContext("2d");
            context.drawImage(source.canvas, x, y, rect.width, rect.height, 0, 0, rect.width, rect.height);
            context.globalCompositeOperation = "destination-in";
            context.drawImage(alpha.canvas, -(alphaPoint?.x ?? 0), -(alphaPoint?.y ?? 0));
            x = y = 0;
        }
        if (!mergeAlpha) this.context.clearRect(target.x, target.y, rect.width, rect.height);
        this.context.drawImage(pixels, x, y, rect.width, rect.height, target.x, target.y, rect.width, rect.height);
        if (temporary) temporary.width = 0;
        this.update();
    }
    copyChannel(source, rect, target, sourceChannel, targetChannel) {
        const channels = [1, 2, 4, 8];
        const readChannel = channels.indexOf(sourceChannel), writeChannel = channels.indexOf(targetChannel);
        if (readChannel < 0 || writeChannel < 0) return;
        const bounds = bitmapTransfer(source, this, rect, target);
        if (!bounds) return;
        const {sx, sy, dx, dy, width, height} = bounds;
        const input = source.context, output = this.context;
        const sameArea = input === output && sx === dx && sy === dy;
        // For overlapping regions the source must be read before it is overwritten.
        const backwards = input === output && dy > sy && dy < sy + height;
        const band = pixelBandRows(width, height);
        for (let offset = 0; offset < height; offset += band) {
            const rows = Math.min(band, height - offset);
            const y = backwards ? height - offset - rows : offset;
            const to = output.getImageData(dx, dy + y, width, rows);
            const from = sameArea ? to.data : input.getImageData(sx, sy + y, width, rows).data;
            for (let index = 0; index < from.length; index += 4) to.data[index + writeChannel] = from[index + readChannel];
            output.putImageData(to, dx, dy + y);
        }
        this.update();
    }
    draw(source, matrix = null, color = null, blend = null, clip = null, smoothing = false) {
        this.drawWithQuality(source, matrix, color, blend, clip, smoothing, stageView.quality);
    }
    drawWithQuality(source, matrix = null, color = null, blend = null, clip = null, smoothing = false, quality = null) {
        const bitmap = bitmapDataViews.get(source) ?? bitmapDataViews.get(bitmapViews.get(source)?.());
        const pixels = bitmap?.canvas;
        const node = displayNodes.get(source);
        if (!pixels && !node) throw new TypeError("Surface BitmapData ou DisplayObject attendue.");
        const tint = color && [color.redMultiplier * 256, color.greenMultiplier * 256, color.blueMultiplier * 256,
            color.alphaMultiplier * 256, color.redOffset, color.greenOffset, color.blueOffset, color.alphaOffset];
        const lowQuality = !pixels && (quality ?? stageView.quality) === "low";
        const trackPending = this.pristine && (!blend || blend === "normal");
        const resources = !pixels && (lowQuality || trackPending) ? { lowQuality, trackPending } : null;
        this.paintSource(pixels, node, matrix, tint, blend, clip, smoothing, resources);
        this.update();
        if (resources?.waiting?.size) {
            const snapshot = cloneBitmapDisplay(node), target = new WeakRef(this), revision = this.revision;
            const transform = matrix && { ...matrix }, bounds = clip && { ...clip };
            Promise.allSettled([...resources.waiting].map(image => image.decode())).then(() => {
                const bitmap = target.deref();
                if (!bitmap || bitmap.revision !== revision) return;
                bitmap.context.clearRect(0, 0, bitmap.width, bitmap.height);
                bitmap.paintSource(null, snapshot, transform, tint, blend, bounds, smoothing, { lowQuality });
                bitmap.update();
            }).catch(scriptProblem);
        }
    }
    paintSource(pixels, node, matrix, tint, blend, clip, smoothing, resources) {
        if (!tint || (tint[0] === 256 && tint[1] === 256 && tint[2] === 256 && tint[3] === 256 &&
            !tint[4] && !tint[5] && !tint[6] && !tint[7])) {
            this.paint(pixels, node, matrix, blend, clip, smoothing, resources);
            return;
        }
        // ColorTransform belongs to the source. Empty pixels must not recolor the destination.
        const gpuTint = solidTint(tint), kind = gpuTint ? "solid" : "tint";
        const width = this.width, height = this.height;
        const surface = takeScratchLayer(kind, width, height);
        const context = surface.getContext("2d", { willReadFrequently: !gpuTint });
        try {
            context.resetTransform();
            context.globalAlpha = 1;
            context.clearRect(0, 0, width, height);
            this.paint(pixels, node, matrix, null, null, smoothing, resources, context);
            tintPixels(context, width, height, tint, gpuTint);
            this.paint(surface, null, null, blend, clip, false);
        } finally {
            releaseScratchLayer(kind, surface);
        }
    }
    paint(pixels, node, matrix, blend, clip, smoothing, resources, context = this.context) {
        if (pixels && !clip && (!blend || blend === "normal") &&
            (!matrix || (!matrix.b && !matrix.c && matrix.a > 0 && matrix.d > 0))) {
            const previous = context.imageSmoothingEnabled;
            context.imageSmoothingEnabled = Boolean(smoothing);
            if (matrix) context.drawImage(pixels, matrix.tx, matrix.ty, pixels.width * matrix.a, pixels.height * matrix.d);
            else context.drawImage(pixels, 0, 0);
            context.imageSmoothingEnabled = previous;
            return;
        }
        context.save();
        try {
            if (clip) {
                context.beginPath();
                context.rect(clip.x, clip.y, clip.width, clip.height);
                context.clip();
            }
            if (matrix) context.transform(matrix.a, matrix.b, matrix.c, matrix.d, matrix.tx, matrix.ty);
            if (blend && blend !== "normal") context.globalCompositeOperation =
                ({ add: "lighter", alpha: "destination-in", erase: "destination-out", layer: "source-over" })[blend] ?? blend;
            context.imageSmoothingEnabled = Boolean(smoothing);
            if (pixels) context.drawImage(pixels, 0, 0);
            else {
                context.scale(1 / 20, 1 / 20);
                paintDisplay(node, context, true, resources);
            }
        } finally { context.restore(); }
    }
}

)JS" R"JS(const displacementBuffers = new WeakMap();

function displacePixels(context, source, rect, effect) {
    const width = Math.trunc(rect.width), height = Math.trunc(rect.height);
    const { mapBitmap, mapPoint, mode, color, alpha } = effect;
    const sourceData = source.sample ??= source.context.getImageData(0, 0, source.width, source.height).data;
    const mapData = mapBitmap.sample ??= mapBitmap.context.getImageData(0, 0, mapBitmap.width, mapBitmap.height).data;
    const [sourceWidth, sourceHeight, mapWidth, mapHeight] = [source.width, source.height, mapBitmap.width, mapBitmap.height];
    const left = Math.trunc(rect.x), top = Math.trunc(rect.y);
    const mapLeft = Math.trunc(mapPoint?.x ?? 0), mapTop = Math.trunc(mapPoint?.y ?? 0);
    const lanes = { 1: 0, 2: 1, 4: 2, 8: 3 }, cx = lanes[effect.componentX], cy = lanes[effect.componentY];
    const dx = (Number(effect.scaleX) || 0) / 256, dy = (Number(effect.scaleY) || 0) / 256;
    const edgeColor = [color >>> 16 & 255, color >>> 8 & 255, color & 255, Math.round(255 * alpha)];
    let image = displacementBuffers.get(context);
    if (image?.width !== width || image.height !== height) {
        image = context.createImageData(width, height);
        displacementBuffers.set(context, image);
    }
    const output = image.data;
    if (imageKernels?.displace(sourceData, mapData, output, sourceWidth, sourceHeight, mapWidth, mapHeight,
        left, top, width, height, mapLeft, mapTop, effect.componentX, effect.componentY, dx, dy, mode, edgeColor)) return image;
    for (let row = 0, offset = 0; row < height; ++row) {
        const y = top + row, my = y - mapTop;
        for (let col = 0; col < width; ++col, offset += 4) {
            const x = left + col, mx = x - mapLeft;
            let sx = x, sy = y;
            if (mx >= 0 && mx < mapWidth && my >= 0 && my < mapHeight) {
                const mapIndex = (my * mapWidth + mx) * 4;
                if (cx !== undefined) sx += Math.round((mapData[mapIndex + cx] - 128) * dx);
                if (cy !== undefined) sy += Math.round((mapData[mapIndex + cy] - 128) * dy);
            }
            if (sx < 0 || sx >= sourceWidth || sy < 0 || sy >= sourceHeight) {
                if (mode === "color") { output.set(edgeColor, offset); continue; }
                if (mode === "ignore") { sx = x; sy = y; }
                else if (mode === "clamp") {
                    sx = Math.min(sourceWidth - 1, Math.max(0, sx)); sy = Math.min(sourceHeight - 1, Math.max(0, sy));
                } else {
                    sx = (sx % sourceWidth + sourceWidth) % sourceWidth; sy = (sy % sourceHeight + sourceHeight) % sourceHeight;
                }
            }
            const index = (sy * sourceWidth + sx) * 4;
            for (let component = 0; component < 4; ++component) output[offset + component] = sourceData[index + component];
        }
    }
    return image;
}

// Only scratch surfaces enter this pool. A shared limit prevents nested
// effects from each retaining their own high-water mark. Never recycle a
// surface across context modes or while a parent layer still owns it.
const scratchLayers = [];
let scratchPixels = 0;
function takeScratchLayer(kind, width, height) {
    let index = -1;
    for (let i = scratchLayers.length - 1; i >= 0; --i) {
        const item = scratchLayers[i];
        if (item.kind !== kind) continue;
        if (index < 0) index = i;
        if (item.canvas.width === width && item.canvas.height === height) { index = i; break; }
    }
    let canvas;
    if (index < 0) canvas = document.createElement("canvas");
    else {
        canvas = scratchLayers[index].canvas;
        scratchLayers.splice(index, 1);
        scratchPixels -= canvas.width * canvas.height;
    }
    // Shrink the contracting dimension first when swapping aspect ratios.
    if (height < canvas.height) canvas.height = height;
    if (width !== canvas.width) canvas.width = width;
    if (height !== canvas.height) canvas.height = height;
    return canvas;
}
function releaseScratchLayer(kind, canvas) {
    const pixels = canvas.width * canvas.height;
    if (pixels > 262144) { canvas.width = 0; return; }
    while (scratchLayers.length >= 8 || scratchPixels + pixels > 524288) {
        const oldest = scratchLayers.shift().canvas;
        scratchPixels -= oldest.width * oldest.height;
        oldest.width = 0;
    }
    scratchLayers.push({kind, canvas});
    scratchPixels += pixels;
}
function dropScratchLayers() {
    for (const {canvas} of scratchLayers) canvas.width = 0;
    scratchLayers.length = scratchPixels = 0;
}


function solidTint(tint) {
    return tint[0] === 0 && tint[1] === 0 && tint[2] === 0 && tint[3] === 256 && tint[7] === 0;
}

function tintPixels(context, width, height, tint, solid, crisp = false) {
    if (solid) {
        context.save();
        context.resetTransform();
        context.globalAlpha = 1;
        context.fillStyle = "rgb(" + tint[4] + " " + tint[5] + " " + tint[6] + ")";
        context.globalCompositeOperation = "source-in";
        context.fillRect(0, 0, width, height);
        context.restore();
        return;
    }
    const image = context.getImageData(0, 0, width, height), data = image.data;
    if (imageKernels?.tint(data, tint, crisp)) {
        context.putImageData(image, 0, 0);
        return;
    }
    for (let offset = 0; offset < data.length; offset += 4) {
        if (crisp) data[offset + 3] = data[offset + 3] >= 128 ? 255 : 0;
        if (!data[offset + 3]) continue;
        for (let channel = 0; channel < 4; ++channel)
            data[offset + channel] = data[offset + channel] * tint[channel] / 256 + tint[channel + 4];
    }
    context.putImageData(image, 0, 0);
}

function rasterFilterPadding(effects) {
    let padding = 0;
    for (const [kind, x, y, dx, dy, , , , passes, bevelPasses] of effects) {
        if (kind === 5) padding += Math.max(x, y);
        else if (kind !== 6) {
            const count = kind === 1 ? dx : kind === 3 ? bevelPasses : passes;
            const offset = kind === 1 ? 0 : Math.max(Math.abs(dx), Math.abs(dy));
            padding += offset + Math.max(x, y) * Math.sqrt(Math.max(1, count) / 12) * 3;
        }
    }
    return Math.ceil(padding) + 1;
}

function paintLayerSurface(node, context, tint, resources, crisp = false, effects = null) {
    const box = localDisplayBounds(node), matrix = context.getTransform();
    const measured = box.width > 0 && box.height > 0;
    const bounds = measured && transformedBounds(box, matrix);
    const kernels = shaderFilters.get(node);
    let pad = effects ? rasterFilterPadding(effects) : 0;
    if (kernels) for (const filter of kernels)
        pad += Math.max(filter.leftExtension, filter.topExtension, filter.rightExtension, filter.bottomExtension);
    const left = bounds ? Math.max(-pad, Math.floor(bounds.left) - pad) : 0;
    const top = bounds ? Math.max(-pad, Math.floor(bounds.top) - pad) : 0;
    const width = bounds ? Math.min(context.canvas.width + pad, Math.ceil(bounds.right) + pad) - left : context.canvas.width;
    const height = bounds ? Math.min(context.canvas.height + pad, Math.ceil(bounds.bottom) + pad) - top : context.canvas.height;
    if (!(width > 0 && height > 0)) return;
    const solid = tint && !crisp && solidTint(tint);
    const kind = effects ? (tint && !solid ? "effect-tint" : "effect") : solid ? "solid" : "tint";
    const surface = takeScratchLayer(kind, width, height);
    const paint = surface.getContext("2d", { willReadFrequently: Boolean(tint && !solid) });
    try {
        paint.resetTransform();
        paint.globalAlpha = 1;
        paint.clearRect(0, 0, width, height);
        paint.imageSmoothingEnabled = context.imageSmoothingEnabled;
        paint.setTransform(matrix.a, matrix.b, matrix.c, matrix.d, matrix.e - left, matrix.f - top);
        paintDisplayContents(node, paint, resources);
        context.resetTransform();
        if (kernels) applyShaderLayer(surface, kernels);
        if (effects) context.filter = svgFilter(tint, effects, 1);
        else if (tint) tintPixels(paint, width, height, tint, solid, crisp);
        context.drawImage(surface, left, top);
    } finally {
        releaseScratchLayer(kind, surface);
    }
}

function cloneBitmapDisplay(node) {
    const copy = cloneDisplay(node);
    const transfer = (source, destination) => {
        const tint = bitmapTints.get(source) ?? authoredTints.get(source);
        if (tint) bitmapTints.set(destination, tint);
        const solid = solidAssetColors.get(source);
        if (solid !== undefined) solidAssetColors.set(destination, solid);
        const bitmap = bitmapSurfaces.get(source);
        if (bitmap) bitmapSurfaces.set(destination, bitmap);
        const video = cameraVideos.get(source);
        if (video) cameraVideos.set(destination, video);
        const gradient = scriptGradients.get(source), pattern = bitmapPatterns.get(source);
        if (gradient) scriptGradients.set(destination, gradient);
        if (pattern) bitmapPatterns.set(destination, pattern);
        const mesh = texturedMeshes.get(source);
        if (mesh) {
            texturedMeshes.set(destination, mesh);
            rasterAssetBounds.set(destination, mesh.bounds);
        }
        for (let i = 0; i < source.children.length; ++i) transfer(source.children[i], destination.children[i]);
    };
    transfer(node, copy);
    return copy;
}

function paintDisplay(node, context, root = false, resources) {
    if (node.hasAttribute("data-flash-hit")) return;
    if (!root && (node.getAttribute("display") === "none" || node.getAttribute("visibility") === "hidden")) return;
    context.save();
    try {
        if (!root) {
            const matrix = localDisplayMatrix(node);
            if (matrix !== identityDisplayMatrix)
                context.transform(matrix.a, matrix.b, matrix.c, matrix.d, matrix.e, matrix.f);
            const opacity = node.getAttribute("opacity");
            if (opacity !== null) context.globalAlpha *= Number(opacity);
        }
        const viewport = viewports.get(node)?.active;
        if (viewport) {
            context.beginPath();
            context.rect(0, 0, viewport.width, viewport.height);
            context.clip();
            context.translate(-viewport.x, -viewport.y);
        }
        const tint = bitmapTints.get(node) ?? authoredTints.get(node);
        const plan = node.hasAttribute(effectAttribute) ?
            filterPlan(node.style.filter) ?? filterPlan(node.getAttribute("filter")) : null;
        const solid = resources?.lowQuality ? solidAssetColors.get(node) : undefined;
        // Rasterizing through a premultiplied surface can change an edge's RGB even after alpha is quantized.
        const shader = blendKernels.get(node);
        if (shader) {
            const {width, height} = context.canvas;
            const background = new BitmapData(width, height, true, 0, context.canvas);
            const foreground = new BitmapData(width, height, true, 0);
            foreground.context.setTransform(context.getTransform());
            paintDisplayContents(node, foreground.context, resources);
            shaders.draw(shader, foreground, [background, foreground]);
            context.resetTransform();
            context.globalCompositeOperation = "copy";
            context.drawImage(foreground.canvas, 0, 0);
        }
        else if (plan?.effects.length || shaderFilters.has(node)) paintLayerSurface(node, context, plan?.transform ?? tint ?? null, resources, false, plan?.effects);
        else if (solid !== undefined) paintLayerSurface(node, context, solidColorTint(solid), resources, true);
        else if (tint) paintLayerSurface(node, context, tint, resources);
        else paintDisplayContents(node, context, resources);
    } finally { context.restore(); }
}

const vectorPaths = new WeakMap(), rasterAddresses = new WeakMap();

)JS" R"JS(function rasterWithinCanvas(context, x, y, width, height) {
    if (context.globalCompositeOperation !== "source-over" || context.filter !== "none") return true;
    const { a, b, c, d, e, f } = context.getTransform();
    const left = a * x + c * y + e + Math.min(0, a * width) + Math.min(0, c * height);
    const top = b * x + d * y + f + Math.min(0, b * width) + Math.min(0, d * height);
    // Include a pixel at the edges for fractional transforms and raster sampling.
    return left < context.canvas.width + 1 && top < context.canvas.height + 1 &&
        left + Math.abs(a * width) + Math.abs(c * height) > -1 &&
        top + Math.abs(b * width) + Math.abs(d * height) > -1;
}

function graphicsPaintDefinition(container, paint) {
    const id = graphicsPaintId(paint);
    return id && (document.getElementById(id) ?? container?.querySelector("#" + CSS.escape(id)));
}

function bitmapPaintBrush(context, pattern) {
    const brush = context.createPattern(pattern.bitmap.canvas, pattern.repeat ? "repeat" : "no-repeat");
    const {a, b, c, d, tx = 0, ty = 0} = pattern.matrix ?? identityDisplayMatrix;
    brush?.setTransform(new DOMMatrix([a * 20, b * 20, c * 20, d * 20, tx * 20, ty * 20]));
    context.imageSmoothingEnabled = pattern.smooth;
    return brush ?? "transparent";
}

)JS" R"JS(// CanvasGradient only supports padded sRGB stops. Flash samples a 256-entry
// ramp, including byte quantization before and after linear-light interpolation.
function gradientRamp({stops, interpolation}) {
    const linear = interpolation === "linearRGB";
    const encode = i => {
        const c = i / 255;
        return Math.floor(255 * (c <= 0.0031308 ? 12.92 * c : 1.055 * c ** (1 / 2.4) - 0.055) + 1e-8);
    };
    const decode = i => {
        const c = i / 255;
        return Math.floor(255 * (c <= 0.04045 ? c / 12.92 : ((c + 0.055) / 1.055) ** 2.4) + 1e-8);
    };
    const points = stops.map(([ratio, hex, alpha]) => {
        const rgb = Number.parseInt(hex.slice(1), 16);
        const channels = [rgb >> 16, rgb >> 8 & 255, rgb & 255];
        return {offset: Math.round(ratio * 255), color: [...(linear ? channels.map(decode) : channels), alpha * 255]};
    });
    const data = new Uint8ClampedArray(1024);
    for (let i = 0, index = 0; i < 256; ++i) {
        while (index + 1 < points.length && points[index + 1].offset <= i) ++index;
        const a = points[index], b = points[index + 1] ?? a;
        const t = i <= a.offset || a === b ? 0 : (i - a.offset) / (b.offset - a.offset);
        for (let channel = 0; channel < 4; ++channel) {
            const v = a.color[channel] + t * (b.color[channel] - a.color[channel]);
            data[4 * i + channel] = linear && channel !== 3 ? encode(Math.round(v)) : v;
        }
    }
    return new Uint32Array(data.buffer);
}

function sampleGradientTile(pixels, pitch, width, height, matrix, gradient) {
    const {radial, axis, spread} = gradient;
    const table = gradient.ramp ??= gradientRamp(gradient);
    const f = radial ? Math.min(0.99999, Math.max(-0.99999, axis.fx / axis.r)) : 0;
    const k = 1 - f * f, radius = radial ? axis.r : axis.x2 - axis.x1;
    const a = matrix.a / radius, b = matrix.b / radius;
    const c = matrix.c / radius, d = matrix.d / radius;
    // A quarter-pixel sample matches the high-quality Flash raster grid.
    const x0 = (matrix.e - (radial ? f * axis.r : axis.x1)) / radius + (a + c) * 0.25;
    const y0 = matrix.f / radius + (b + d) * 0.25;
    for (let y = 0; y < height; ++y) {
        let u = x0 + c * y, v = y0 + d * y;
        for (let x = 0, index = y * pitch; x < width; ++x, ++index, u += a, v += b) {
            // The focal point is the center at t=0. Solve for the expanding
            // circle that passes through this pixel in gradient coordinates.
            let t = radial ? (f * u + Math.sqrt(u * u + k * v * v)) / k : u;
            if (spread === "repeat") t -= Math.floor(t);
            else if (spread === "reflect") t = 1 - Math.abs(t - 2 * Math.floor(t / 2) - 1);
            pixels[index] = table[Math.min(255, Math.max(0, Math.floor(t * 256)))];
        }
    }
}

let gradientTile;
function paintSpreadGradient(node, context, shape, gradient, stroke) {
    if (gradient.spread === "pad" && gradient.interpolation !== "linearRGB") return false;
    const {m} = gradient;
    const world = context.getTransform();
    const inverse = world.inverse();
    const toGradient = world.multiply(new DOMMatrix([m.a * 20, m.b * 20, m.c * 20, m.d * 20,
        m.tx * 20, m.ty * 20])).inverse();
    if (!Number.isFinite(toGradient.a)) return false;
    const box = transformedBounds(localDisplayBounds(node), world);
    const padding = stroke ? 1 + Math.ceil(context.lineWidth * Math.hypot(world.a, world.b, world.c, world.d) *
        (context.lineJoin === "miter" ? context.miterLimit : 1)) : 1;
    const left = Math.max(0, Math.floor(box.left) - padding), top = Math.max(0, Math.floor(box.top) - padding);
    const right = Math.min(context.canvas.width, Math.ceil(box.right) + padding);
    const bottom = Math.min(context.canvas.height, Math.ceil(box.bottom) + padding);
    if (left >= right || top >= bottom) return true;
    // Keep temporary storage bounded even for very large targets or tiny
    // gradient periods. Canvas handles the original path, clip and blending.
    const size = 256;
    if (!gradientTile) {
        const canvas = document.createElement("canvas");
        canvas.width = canvas.height = size;
        const paint = canvas.getContext("2d"), image = paint.createImageData(size, size);
        gradientTile = {canvas, paint, image, pixels: new Uint32Array(image.data.buffer)};
    }
    const {canvas, paint, image, pixels} = gradientTile;
    const rule = node.getAttribute("fill-rule") === "evenodd" ? "evenodd" : "nonzero";
    for (let y = top; y < bottom; y += size) for (let x = left; x < right; x += size) {
        const width = Math.min(size, right - x), height = Math.min(size, bottom - y);
        sampleGradientTile(pixels, size, width, height, toGradient.translate(x, y), gradient);
        paint.putImageData(image, 0, 0, 0, 0, width, height);
        context.save();
        try {
            context.resetTransform();
            const tile = new Path2D();
            tile.rect(x, y, width, height);
            context.clip(tile);
            context.setTransform(world);
            const brush = context.createPattern(canvas, "no-repeat");
            brush.setTransform(inverse.translate(x, y));
            context.imageSmoothingEnabled = false;
            if (stroke) { context.strokeStyle = brush; context.stroke(shape); }
            else { context.fillStyle = brush; context.fill(shape, rule); }
        } finally { context.restore(); }
    }
    return true;
}

function colorGradient(brush, stops) {
    for (const [offset, color, opacity] of stops)
        brush.addColorStop(offset, color + Math.round(opacity * 255).toString(16).padStart(2, "0"));
    return brush;
}

function paintGradientStroke(node, context, shape, gradient) {
    if (paintSpreadGradient(node, context, shape, gradient, true)) return;
    const {radial, axis, m, stops} = gradient;
    const determinant = m.a * m.d - m.b * m.c;
    if (Math.abs(determinant) <= Number.EPSILON) {
        const last = stops.at(-1);
        context.strokeStyle = last[1] + Math.round(last[2] * 255).toString(16).padStart(2, "0");
        context.stroke(shape);
        return;
    }
    if (!radial) {
        // A gradient's direction transforms with the inverse transpose, unlike its endpoints.
        const x = (m.a * axis.x1 + m.tx) * 20, y = (m.b * axis.x1 + m.ty) * 20;
        const dx = m.d / determinant, dy = -m.c / determinant;
        const length = (axis.x2 - axis.x1) * 20 / (dx * dx + dy * dy);
        context.strokeStyle = colorGradient(context.createLinearGradient(x, y, x + dx * length, y + dy * length), stops);
        context.stroke(shape);
        return;
    }
    // Keep the stroke in its original coordinates and apply the radial paint through its alpha mask.
    const matrix = context.getTransform();
    const bounds = transformedBounds(localDisplayBounds(node), matrix);
    const padding = Math.ceil(context.lineWidth * Math.hypot(matrix.a, matrix.b, matrix.c, matrix.d) * context.miterLimit / 2) + 1;
    const left = Math.max(0, Math.floor(bounds.left) - padding), top = Math.max(0, Math.floor(bounds.top) - padding);
    const width = Math.min(context.canvas.width, Math.ceil(bounds.right) + padding) - left;
    const height = Math.min(context.canvas.height, Math.ceil(bounds.bottom) + padding) - top;
    if (!(width > 0 && height > 0)) return;
    const surface = takeScratchLayer("stroke", width, height);
    const layer = surface.getContext("2d");
    layer.save();
    try {
        layer.clearRect(0, 0, width, height);
        layer.setTransform(matrix.a, matrix.b, matrix.c, matrix.d, matrix.e - left, matrix.f - top);
        layer.lineWidth = context.lineWidth;
        layer.lineCap = context.lineCap;
        layer.lineJoin = context.lineJoin;
        layer.miterLimit = context.miterLimit;
        layer.strokeStyle = "#fff";
        layer.stroke(shape);
        layer.globalCompositeOperation = "source-in";
        layer.transform(m.a * 20, m.b * 20, m.c * 20, m.d * 20, m.tx * 20, m.ty * 20);
        const paintRegion = new Path2D(), deviceRegion = new Path2D();
        deviceRegion.rect(0, 0, width, height);
        paintRegion.addPath(deviceRegion, layer.getTransform().inverse());
        layer.fillStyle = colorGradient(layer.createRadialGradient(axis.fx, axis.fy, 0, axis.cx, axis.cy, axis.r), stops);
        layer.fill(paintRegion);
        context.save();
        context.resetTransform();
        context.drawImage(surface, left, top);
        context.restore();
    } finally {
        layer.restore();
        releaseScratchLayer("stroke", surface);
    }
}

)JS" R"JS(
function meshTexel(texel, size, repeat) {
    if (texel >= 0 && texel < size) return texel;
    if (!repeat) return Math.max(0, Math.min(size - 1, texel));
    const remainder = texel % size;
    return remainder < 0 ? remainder + size : remainder;
}

function blendMeshPixel(output, offset, red, green, blue, alpha) {
    if (!alpha) return;
    const previous = output[offset + 3] * (1 - alpha / 255);
    const total = alpha + previous;
    output[offset] = previous ? (red * alpha + output[offset] * previous) / total : red;
    output[offset + 1] = previous ? (green * alpha + output[offset + 1] * previous) / total : green;
    output[offset + 2] = previous ? (blue * alpha + output[offset + 2] * previous) / total : blue;
    output[offset + 3] = total;
}

function sampleMeshTexture(output, offset, source, width, height, u, v, repeat, smooth) {
    if (!smooth) {
        const x = meshTexel(Math.floor(u), width, repeat), y = meshTexel(Math.floor(v), height, repeat);
        const at = (y * width + x) * 4;
        blendMeshPixel(output, offset, source[at], source[at + 1], source[at + 2], source[at + 3]);
        return;
    }
    const x = Math.floor(u - 0.5), y = Math.floor(v - 0.5);
    const dx = u - 0.5 - x, dy = v - 0.5 - y;
    const x0 = meshTexel(x, width, repeat), x1 = meshTexel(x + 1, width, repeat);
    const y0 = meshTexel(y, height, repeat) * width, y1 = meshTexel(y + 1, height, repeat) * width;
    const a = (x0 + y0) * 4, b = (x1 + y0) * 4, c = (x0 + y1) * 4, d = (x1 + y1) * 4;
    // Interpolate premultiplied samples so the RGB of transparent texels cannot bleed into a face.
    const wa = (1 - dx) * (1 - dy) * source[a + 3], wb = dx * (1 - dy) * source[b + 3];
    const wc = (1 - dx) * dy * source[c + 3], wd = dx * dy * source[d + 3];
    const alpha = wa + wb + wc + wd;
    if (!alpha) return;
    blendMeshPixel(output, offset,
        (source[a] * wa + source[b] * wb + source[c] * wc + source[d] * wd) / alpha,
        (source[a + 1] * wa + source[b + 1] * wb + source[c + 1] * wc + source[d + 1] * wd) / alpha,
        (source[a + 2] * wa + source[b + 2] * wb + source[c + 2] * wc + source[d + 2] * wd) / alpha, alpha);
}

function meshEdge(a, b) {
    const dx = b.x - a.x, dy = b.y - a.y;
    return {dx, dy, x: a.x, y: a.y, inclusive: dy < 0 || dy === 0 && dx > 0};
}

function paintTexturedMesh(context, {bitmap, repeat, smooth, triangles, bounds}) {
    const {width: tw, height: th} = bitmap;
    if (!tw || !th) return;
    const matrix = context.getTransform(), box = transformedBounds(bounds, matrix);
    const left = Math.max(0, Math.floor(box.left)), top = Math.max(0, Math.floor(box.top));
    const width = Math.min(context.canvas.width, Math.ceil(box.right)) - left;
    const height = Math.min(context.canvas.height, Math.ceil(box.bottom)) - top;
    if (!(width > 0 && height > 0)) return;
    const surface = takeScratchLayer("mesh", width, height);
    const raster = surface.getContext("2d");
    const image = raster.createImageData(width, height), output = image.data;
    const source = bitmap.sample ??= bitmap.context.getImageData(0, 0, tw, th).data;
    const project = ({x, y, u, v, t}) => ({x: x * matrix.a + y * matrix.c + matrix.e - left,
        y: x * matrix.b + y * matrix.d + matrix.f - top, u, v, t});
    for (const triangle of triangles) {
        let [a, b, c] = triangle.map(project);
        const area = triangleArea(a, b, c);
        if (!area || !Number.isFinite(area)) continue;
        if (area < 0) [b, c] = [c, b];
        const firstX = Math.max(0, Math.ceil(Math.min(a.x, b.x, c.x) - 0.5));
        const lastX = Math.min(width - 1, Math.floor(Math.max(a.x, b.x, c.x) - 0.5));
        const firstY = Math.max(0, Math.ceil(Math.min(a.y, b.y, c.y) - 0.5));
        const lastY = Math.min(height - 1, Math.floor(Math.max(a.y, b.y, c.y) - 0.5));
        const ab = meshEdge(a, b), bc = meshEdge(b, c), ca = meshEdge(c, a);
        for (let y = firstY; y <= lastY; ++y) {
            let wa = bc.dx * (y + 0.5 - bc.y) - bc.dy * (firstX + 0.5 - bc.x);
            let wb = ca.dx * (y + 0.5 - ca.y) - ca.dy * (firstX + 0.5 - ca.x);
            let wc = ab.dx * (y + 0.5 - ab.y) - ab.dy * (firstX + 0.5 - ab.x);
            for (let x = firstX, i = (y * width + x) * 4; x <= lastX; ++x, i += 4, wa -= bc.dy, wb -= ca.dy, wc -= ab.dy) {
                if (wa < 0 || wb < 0 || wc < 0 || wa === 0 && !bc.inclusive || wb === 0 && !ca.inclusive || wc === 0 && !ab.inclusive) continue;
                const t = wa * a.t + wb * b.t + wc * c.t;
                if (!t || !Number.isFinite(t)) continue;
                const u = (wa * a.u + wb * b.u + wc * c.u) * tw / t;
                const v = (wa * a.v + wb * b.v + wc * c.v) * th / t;
                sampleMeshTexture(output, i, source, tw, th, u, v, repeat, smooth);
            }
        }
    }
    raster.putImageData(image, 0, 0);
    context.save();
    context.resetTransform();
    context.drawImage(surface, left, top);
    context.restore();
    releaseScratchLayer("mesh", surface);
}

)JS" R"JS(function paintDisplayContents(node, context, resources) {
        const grid = resizeGrids.get(node);
        if (grid) return paintResizeGrid(node, context, grid, resources);
        const value = name => Number(node.getAttribute(name) ?? 0);
        switch (node.localName) {
        case "text": {
            const style = node.style;
            if (!style.fontSize || !style.fontFamily) break;
            context.font = [style.fontStyle || "normal", style.fontWeight || "normal",
                style.fontSize, style.fontFamily].join(" ");
            context.fontKerning = style.fontKerning || "auto";
            context.textAlign = "left";
            context.textBaseline = "alphabetic";
            context.fillStyle = node.getAttribute("fill") || "black";
            const y = value("y");
            if (!node.children.length) context.fillText(node.textContent, value("x"), y);
            for (const span of node.children) {
                if (span.localName !== "tspan") continue;
                const x = Number(span.getAttribute("x") ?? value("x"));
                const angle = Number(span.getAttribute("rotate") ?? 0);
                if (angle) {
                    context.save();
                    context.translate(x, y);
                    context.rotate(angle * Math.PI / 180);
                    context.fillText(span.textContent, 0, 0);
                    context.restore();
                } else context.fillText(span.textContent, x, y);
            }
            break;
        }
        case "use": {
            const href = node.getAttribute("href");
            const id = href?.startsWith("#") && href.slice(1);
            const item = id && (assetsById.get(id)?.node ?? document.getElementById(id));
            if (item) paintDisplay(item, context, false, resources);
            break;
        }
        case "image": {
            const href = node.getAttribute("href");
            if (!href) break;
            const bounds = rasterAssetBounds.get(node);
            const x = bounds?.x ?? value("x"), y = bounds?.y ?? value("y");
            const width = bounds?.width ?? value("width"), height = bounds?.height ?? value("height");
            if (!rasterWithinCanvas(context, x, y, width, height)) break;
            let address = rasterAddresses.get(node);
            if (address?.href !== href) {
                address = { href, url: href.startsWith(localAssetPrefix) ? href : new URL(href, documentUrl).href };
                rasterAddresses.set(node, address);
            }
            const image = rasterImage(address.url);
            if (image.complete && image.naturalWidth) context.drawImage(image, x, y, width, height);
            else if (!image.complete && resources?.trackPending) (resources.waiting ??= new Set()).add(image);
            break;
        }
        case "foreignObject": {
            if (node.hasAttribute("data-flash-text")) { paintTextField(node, context); break; }
            const mesh = texturedMeshes.get(node);
            if (mesh) { paintTexturedMesh(context, mesh); break; }
            const video = cameraVideos.get(node);
            const surface = video?.readyState >= 2 ? video : bitmapSurfaces.get(node)?.()?.canvas;
            if (surface && (video ? video.videoWidth && video.videoHeight : surface.width && surface.height)) {
                const x = value("x"), y = value("y"), width = value("width"), height = value("height");
                if (!rasterWithinCanvas(context, x, y, width, height)) break;
                const smoothing = context.imageSmoothingEnabled;
                if (video) context.imageSmoothingEnabled = node.style.imageRendering !== "pixelated";
                context.drawImage(surface, x, y, width, height);
                if (video) context.imageSmoothingEnabled = smoothing;
            }
            break;
        }
        case "path":
        case "rect":
        case "circle":
        case "ellipse": {
            let shape;
            if (node.localName === "path") {
                const commands = node.getAttribute("d") ?? "";
                let entry = vectorPaths.get(node);
                if (entry?.commands !== commands) {
                    entry = { commands, shape: new Path2D(commands) };
                    vectorPaths.set(node, entry);
                }
                shape = entry.shape;
            } else {
                shape = new Path2D();
                if (node.localName === "rect") {
                    if (node.hasAttribute("rx"))
                        shape.roundRect(value("x"), value("y"), value("width"), value("height"), {x:value("rx"), y:value("ry")});
                    else shape.rect(value("x"), value("y"), value("width"), value("height"));
                }
                else if (node.localName === "circle") shape.arc(value("cx"), value("cy"), value("r"), 0, 2 * Math.PI);
                else shape.ellipse(value("cx"), value("cy"), value("rx"), value("ry"), 0, 0, 2 * Math.PI);
            }
            const fill = node.getAttribute("fill") ?? "black", stroke = node.getAttribute("stroke");
            const alpha = context.globalAlpha;
            if (fill !== "none") {
                const definition = graphicsPaintDefinition(node.parentElement, fill);
                const pattern = definition && bitmapPatterns.get(definition);
                const gradient = definition && scriptGradients.get(definition);
                context.globalAlpha = alpha * Math.min(1, Number(node.getAttribute("fill-opacity") ?? 1));
                if (!gradient || !paintSpreadGradient(node, context, shape, gradient, false)) {
                    let brush = fill;
                    let fillPath = shape, gradientMatrix;
                    if (pattern) {
                        brush = bitmapPaintBrush(context, pattern);
                    } else if (gradient) {
                        const { radial, axis, m, stops } = gradient;
                        if (Math.abs(m.a * m.d - m.b * m.c) > Number.EPSILON) {
                            gradientMatrix = new DOMMatrix([m.a * 20, m.b * 20, m.c * 20, m.d * 20, m.tx * 20, m.ty * 20]);
                            fillPath = new Path2D();
                            // Keep the fill in gradient coordinates and compensate the path.
                            // Canvas applies its current transform when it paints the gradient.
                            fillPath.addPath(shape, gradientMatrix.inverse());
                            brush = radial ? context.createRadialGradient(axis.fx, axis.fy, 0, axis.cx, axis.cy, axis.r) :
                                context.createLinearGradient(axis.x1, axis.y1, axis.x2, axis.y2);
                            colorGradient(brush, stops);
                        } else brush = stops.at(-1)[1];
                    }
                    if (gradientMatrix) { context.save(); context.transform(gradientMatrix.a, gradientMatrix.b, gradientMatrix.c,
                        gradientMatrix.d, gradientMatrix.e, gradientMatrix.f); }
                    context.fillStyle = brush ?? "transparent";
                    context.fill(fillPath, node.getAttribute("fill-rule") === "evenodd" ? "evenodd" : "nonzero");
                    if (gradientMatrix) context.restore();
                }
            }
            if (stroke && stroke !== "none") {
                context.globalAlpha = alpha * Math.min(1, Number(node.getAttribute("stroke-opacity") ?? 1));
                const matrix = context.getTransform();
                const scale = node.hasAttribute("vector-effect") ? Math.hypot(matrix.a, matrix.b) || 1 : 1;
                context.lineWidth = Number(node.getAttribute("stroke-width") ?? 1) / scale;
                context.lineCap = node.getAttribute("stroke-linecap") ?? "butt";
                context.lineJoin = node.getAttribute("stroke-linejoin") ?? "miter";
                context.miterLimit = Number(node.getAttribute("stroke-miterlimit") ?? 4);
                const definition = graphicsPaintDefinition(node.parentElement, stroke);
                const gradient = definition && scriptGradients.get(definition);
                const pattern = definition && bitmapPatterns.get(definition);
                if (gradient) paintGradientStroke(node, context, shape, gradient);
                else {
                    context.strokeStyle = pattern ? bitmapPaintBrush(context, pattern) : definition ? "transparent" : stroke;
                    context.stroke(shape);
                }
            }
            break;
        }
        default:
            for (const child of node.children)
                if (child instanceof SVGElement) paintDisplay(child, context, false, resources);
        }
}

function scriptBitmap(data, pixelSnapping = "auto", smoothing = false) {
    const view = scriptSprite("Bitmap", undefined, () => redraw());
    const node = displayNodes.get(view);
    const surface = element("foreignObject", { transform: "scale(20)" });
    const canvas = document.createElement("canvas");
    canvas.width = canvas.height = 0;
    const context = canvas.getContext("2d");
    canvas.style.cssText = "display:block;width:100%;height:100%";
    canvas.style.imageRendering = smoothing ? "auto" : "pixelated";
    surface.append(canvas);
    node.firstChild.append(surface);
    let bitmap = null;
    const bitmapData = () => bitmap;
    bitmapSurfaces.set(surface, bitmapData);
    bitmapViews.set(view, bitmapData);
    let copiedRevision = -1;
    const drawPixels = () => {
        if (!canvas.width || !canvas.height) return;
        const displacement = view.filters.find(filter => displayTypes.get(filter) === "DisplacementMapFilter" && filter.mapBitmap?.width && filter.mapBitmap.height);
        const shaders = shaderFilters.get(node);
        // Pure SVG filters change the presentation but not the source pixels.
        // Avoid another full texture upload when the unfiltered copy is current.
        if (displacement) {
            copiedRevision = -1;
            context.putImageData(displacePixels(context, bitmap, bitmap.rect, displacement), 0, 0);
        } else if (shaders || copiedRevision !== bitmap.revision) {
            displacementBuffers.delete(context);
            context.globalCompositeOperation = "copy";
            context.drawImage(bitmap.canvas, 0, 0);
            copiedRevision = shaders ? -1 : bitmap.revision;
        }
        if (shaders) applyShaderLayer(canvas, shaders);
        if (node.closest("[data-flash-composite]")) surface.setAttribute("data-flash-pixels", bitmap.revision);
    };
    const redraw = () => {
        const width = bitmap?.width ?? 0, height = bitmap?.height ?? 0;
        if (canvas.width !== width || canvas.height !== height) {
            copiedRevision = -1;
            displacementBuffers.delete(context);
            if (height < canvas.height) canvas.height = height;
            if (canvas.width !== width) canvas.width = width;
            if (canvas.height !== height) canvas.height = height;
            surface.setAttribute("width", width);
            surface.setAttribute("height", height);
        }
        if (width && height) pendingBitmapDraws.add(drawPixels);
        else pendingBitmapDraws.delete(drawPixels);
    };
    const observer = new WeakRef(redraw);
    view.pixelSnapping = pixelSnapping;
    Object.defineProperties(view, {
        smoothing: { get: () => smoothing, set: value => {
            smoothing = Boolean(value);
            canvas.style.imageRendering = smoothing ? "auto" : "pixelated";
        } },
        bitmapData: {
            get: () => bitmap,
            set: value => {
                bitmap?.listeners?.delete(observer);
                copiedRevision = -1;
                bitmap = value ?? null;
                bitmap?.listeners?.add(observer);
                redraw();
            },
        },
        width: { get: () => (bitmap?.width ?? 0) * Math.abs(view.scaleX), set: value => {
            if (bitmap?.width) view.scaleX = Number(value) / bitmap.width * (Math.sign(view.scaleX) || 1);
        } },
        height: { get: () => (bitmap?.height ?? 0) * Math.abs(view.scaleY), set: value => {
            if (bitmap?.height) view.scaleY = Number(value) / bitmap.height * (Math.sign(view.scaleY) || 1);
        } },
    });
    view.smoothing = smoothing;
    view.bitmapData = data;
    return view;
}

class Point {
    constructor(x = 0, y = 0) { this.x = x; this.y = y; }
    clone() { return new Point(this.x, this.y); }
    get length() { return Math.hypot(this.x, this.y); }
    normalize(length) {
        const previous = this.length;
        if (previous) { this.x *= length / previous; this.y *= length / previous; }
    }
    offset(dx, dy) { this.x += dx; this.y += dy; }
    equals(p) { return this.x === p?.x && this.y === p?.y; }
    add(p) { return new Point(this.x + p.x, this.y + p.y); }
    subtract(p) { return new Point(this.x - p.x, this.y - p.y); }
    setTo(x, y) { this.x = x; this.y = y; }
    copyFrom(p) { this.setTo(p.x, p.y); }
    toString() { return "(x=" + this.x + ", y=" + this.y + ")"; }
}

const colorChannels = ["red", "green", "blue", "alpha"];

class ColorTransform {
    constructor(redMultiplier = 1, greenMultiplier = 1, blueMultiplier = 1, alphaMultiplier = 1,
        redOffset = 0, greenOffset = 0, blueOffset = 0, alphaOffset = 0) {
        Object.assign(this, { redMultiplier, greenMultiplier, blueMultiplier, alphaMultiplier,
            redOffset, greenOffset, blueOffset, alphaOffset });
    }
    get color() { return (this.redOffset & 255) << 16 | (this.greenOffset & 255) << 8 | this.blueOffset & 255; }
    set color(value) {
        this.redMultiplier = this.greenMultiplier = this.blueMultiplier = 0;
        this.redOffset = value >>> 16 & 255;
        this.greenOffset = value >>> 8 & 255;
        this.blueOffset = value & 255;
    }
    concat(other) {
        for (const channel of colorChannels) {
            const multiplier = channel + "Multiplier", offset = channel + "Offset";
            this[offset] += this[multiplier] * other[offset];
            this[multiplier] *= other[multiplier];
        }
    }
    toString() {
        const properties = ["Multiplier", "Offset"].flatMap(suffix => colorChannels.map(channel => channel + suffix));
        return "(" + properties.map(property => property + "=" + this[property]).join(", ") + ")";
    }
}

const affineRows = [["a", "c", "tx"], ["b", "d", "ty"], [null, null, null]];
const affineColumns = [["a", "b", null], ["c", "d", null], ["tx", "ty", null]];

class Matrix {
    constructor(a = 1, b = 0, c = 0, d = 1, tx = 0, ty = 0) {
        Object.assign(this, { a, b, c, d, tx, ty });
    }
    clone() { return new Matrix(this.a, this.b, this.c, this.d, this.tx, this.ty); }
    setTo(a, b, c, d, tx, ty) { Object.assign(this, {a, b, c, d, tx, ty}); }
    copyFrom(other) { this.setTo(other.a, other.b, other.c, other.d, other.tx, other.ty); }
    #copyTo(index, vector, axes) {
        const fields = axes[index >>> 0];
        if (!fields) return;
        if (vector == null) throw new as3Errors.TypeError("Vector3D manquant.", 2007);
        const [x, y, z] = fields;
        vector.x = x ? this[x] : 0;
        vector.y = y ? this[y] : 0;
        vector.z = z ? this[z] : (index >>> 0) === 2 ? 1 : 0;
    }
    #copyFrom(index, vector, axes) {
        const fields = axes[index >>> 0];
        if (!fields) return;
        if (vector == null) throw new as3Errors.TypeError("Vector3D manquant.", 2007);
        fields.forEach((field, component) => { if (field) this[field] = vector["xyz"[component]]; });
    }
    copyRowFrom(row, vector) { this.#copyFrom(row, vector, affineRows); }
    // Flash Player's 2D column writer uses the same component mapping as the row writer.
    copyColumnFrom(column, vector) { this.#copyFrom(column, vector, affineRows); }
    copyRowTo(row, vector) { this.#copyTo(row, vector, affineRows); }
    copyColumnTo(column, vector) { this.#copyTo(column, vector, affineColumns); }
    identity() { this.setTo(1, 0, 0, 1, 0, 0); }
    concat(after) {
        const {a, b, c, d, tx, ty} = this;
        const {a: aa, b: ab, c: ac, d: ad, tx: ax, ty: ay} = after;
        this.setTo(aa * a + ac * b, ab * a + ad * b, aa * c + ac * d, ab * c + ad * d,
            aa * tx + ac * ty + ax, ab * tx + ad * ty + ay);
    }
    translate(x, y) { this.tx += x; this.ty += y; }
    scale(x, y) { this.setTo(this.a * x, this.b * y, this.c * x, this.d * y, this.tx * x, this.ty * y); }
    rotate(radians) {
        const cos = Math.cos(radians), sin = Math.sin(radians);
        this.concat(new Matrix(cos, sin, -sin, cos));
    }
    invert() {
        const determinant = this.a * this.d - this.b * this.c;
        const {a, b, c, d, tx, ty} = this;
        if (!determinant) Object.assign(this, {a: 1, b: 0, c: 0, d: 1, tx: -tx, ty: -ty});
        else Object.assign(this, {a: d / determinant, b: -b / determinant, c: -c / determinant, d: a / determinant,
            tx: (c * ty - d * tx) / determinant, ty: (b * tx - a * ty) / determinant});
    }
    createBox(sx, sy, rotation = 0, tx = 0, ty = 0) {
        const cos = Math.cos(rotation), sin = Math.sin(rotation);
        this.setTo(sx * cos, sy * sin, -sx * sin, sy * cos, tx, ty);
    }
    createGradientBox(width, height, rotation = 0, tx = 0, ty = 0) {
        this.createBox(width / 1638.4, height / 1638.4, rotation, tx + width / 2, ty + height / 2);
    }
    deltaTransformPoint(point) { return new Point(this.a * point.x + this.c * point.y, this.b * point.x + this.d * point.y); }
    transformPoint(point) { return new Point(this.a * point.x + this.c * point.y + this.tx, this.b * point.x + this.d * point.y + this.ty); }
    toString() { return `(a=${this.a}, b=${this.b}, c=${this.c}, d=${this.d}, tx=${this.tx}, ty=${this.ty})`; }
}

class Vector3D {
    constructor(x = 0, y = 0, z = 0, w = 0) { Object.assign(this, { x, y, z, w }); }
    static get X_AXIS() { return new Vector3D(1, 0, 0); }
    static get Y_AXIS() { return new Vector3D(0, 1, 0); }
    static get Z_AXIS() { return new Vector3D(0, 0, 1); }
    get length() { return Math.hypot(this.x, this.y, this.z); }
    get lengthSquared() { return this.dotProduct(this); }
    clone() { return new Vector3D(this.x, this.y, this.z, this.w); }
    static distance(a, b) { return Math.hypot(a.x - b.x, a.y - b.y, a.z - b.z); }
    static angleBetween(a, b) { return Math.acos(Math.max(-1, Math.min(1, a.dotProduct(b) / (a.length * b.length)))); }
    setTo(x, y, z) { this.x = x; this.y = y; this.z = z; }
    copyFrom(other) { this.setTo(other.x, other.y, other.z); }
    add(other) { return new Vector3D(this.x + other.x, this.y + other.y, this.z + other.z); }
    subtract(other) { return new Vector3D(this.x - other.x, this.y - other.y, this.z - other.z); }
    incrementBy(other) { this.setTo(this.x + other.x, this.y + other.y, this.z + other.z); }
    decrementBy(other) { this.setTo(this.x - other.x, this.y - other.y, this.z - other.z); }
    negate() { this.scaleBy(-1); }
    project() { this.scaleBy(1 / this.w); }
    equals(other, allFour = false) { return this.x === other.x && this.y === other.y && this.z === other.z && (!allFour || this.w === other.w); }
    nearEquals(other, tolerance, allFour = false) {
        return Math.abs(this.x - other.x) < tolerance && Math.abs(this.y - other.y) < tolerance &&
            Math.abs(this.z - other.z) < tolerance && (!allFour || Math.abs(this.w - other.w) < tolerance);
    }
    scaleBy(factor) { this.x *= factor; this.y *= factor; this.z *= factor; }
    normalize() { const length = this.length; if (length) this.scaleBy(1 / length); return length; }
    dotProduct(other) { return this.x * other.x + this.y * other.y + this.z * other.z; }
    crossProduct(other) {
        return new Vector3D(this.y * other.z - this.z * other.y, this.z * other.x - this.x * other.z,
            this.x * other.y - this.y * other.x, 1);
    }
    toString() { return `Vector3D(${this.x}, ${this.y}, ${this.z})`; }
}

)JS" R"JS(function rawMatrixIndex(index, inverted) {
    return inverted ? ((index & 3) << 2) + (index >> 2) : index;
}

function matrixAxis(index, row) {
    if (!Number.isInteger(index) || index < 0 || index > 3) throw new RangeError("Axe de matrice hors limites.");
    return component => row ? component * 4 + index : index * 4 + component;
}

function rotation3D(degrees, axis, pivot) {
    const rotation = new DOMMatrix();
    if (pivot) rotation.translateSelf(pivot.x, pivot.y, pivot.z);
    rotation.rotateAxisAngleSelf(axis.x, axis.y, axis.z, degrees);
    if (pivot) rotation.translateSelf(-pivot.x, -pivot.y, -pivot.z);
    return rotation;
}

function rotationQuaternion(x, y, z) {
    const trace = x.x + y.y + z.z;
    if (trace > 0) {
        const w = Math.sqrt(trace + 1) / 2, k = 1 / (4 * w);
        return new Vector3D((y.z - z.y) * k, (z.x - x.z) * k, (x.y - y.x) * k, w);
    }
    if (x.x > y.y && x.x > z.z) {
        const a = Math.sqrt(Math.max(0, 1 + x.x - y.y - z.z)) / 2, k = 1 / (4 * a);
        return new Vector3D(a, (x.y + y.x) * k, (x.z + z.x) * k, (y.z - z.y) * k);
    }
    if (y.y > z.z) {
        const b = Math.sqrt(Math.max(0, 1 + y.y - x.x - z.z)) / 2, k = 1 / (4 * b);
        return new Vector3D((x.y + y.x) * k, b, (y.z + z.y) * k, (z.x - x.z) * k);
    }
    const c = Math.sqrt(Math.max(0, 1 + z.z - x.x - y.y)) / 2, k = 1 / (4 * c);
    return new Vector3D((x.z + z.x) * k, (y.z + z.y) * k, c, (x.y - y.x) * k);
}

function quaternionMatrix({x, y, z, w}) {
    const norm = Math.hypot(x, y, z, w);
    if (!norm) return new DOMMatrix();
    x /= norm; y /= norm; z /= norm; w /= norm;
    const xx = x * x, xy = x * y, xz = x * z, yy = y * y, yz = y * z, zz = z * z;
    const wx = w * x, wy = w * y, wz = w * z;
    return new DOMMatrix([
        1 - 2 * (yy + zz), 2 * (xy + wz), 2 * (xz - wy), 0,
        2 * (xy - wz), 1 - 2 * (xx + zz), 2 * (yz + wx), 0,
        2 * (xz + wy), 2 * (yz - wx), 1 - 2 * (xx + yy), 0,
        0, 0, 0, 1,
    ]);
}

function slerp(first, second, factor) {
    let dot = first.dotProduct(second) + first.w * second.w;
    const sign = dot < 0 ? -1 : 1;
    dot = Math.min(1, Math.abs(dot));
    const angle = Math.acos(dot);
    const a = angle > 0.0001 ? Math.sin((1 - factor) * angle) / Math.sin(angle) : 1 - factor;
    const b = sign * (angle > 0.0001 ? Math.sin(factor * angle) / Math.sin(angle) : factor);
    return new Vector3D(a * first.x + b * second.x, a * first.y + b * second.y,
        a * first.z + b * second.z, a * first.w + b * second.w);
}

function orientationBasis(forward, up) {
    if (!forward.normalize()) return null;
    const right = up.crossProduct(forward);
    if (!(right.normalize() > 1e-12)) return null;
    const vertical = forward.crossProduct(right);
    return new DOMMatrix([
        right.x, right.y, right.z, 0,
        vertical.x, vertical.y, vertical.z, 0,
        forward.x, forward.y, forward.z, 0,
        0, 0, 0, 1,
    ]);
}

function aimedMatrix(origin, position, at, up, scale = null) {
    if (position == null) throw new as3Errors.TypeError("Position 3D manquante.", 2007);
    const world = orientationBasis(position.subtract(origin), new Vector3D(0, -1, 0));
    const local = orientationBasis(at?.clone() ?? Vector3D.Y_AXIS, up ?? Vector3D.Z_AXIS);
    if (!world || !local) return null;
    if (scale) world.scaleSelf(scale.x, scale.y, scale.z);
    world.multiplySelf(local.invertSelf());
    world.m41 = origin.x; world.m42 = origin.y; world.m43 = origin.z;
    return world;
}

function normalizedMatrixRotation({m11, m12, m13, m21, m22, m23, m31, m32, m33}) {
    const rotation = rotationQuaternion(new Vector3D(m11, m12, m13), new Vector3D(m21, m22, m23),
        new Vector3D(m31, m32, m33));
    const {x, y, z, w} = rotation;
    const length = Math.hypot(x, y, z, w);
    return length > 0 ? new Vector3D(x / length, y / length, z / length, w / length) : new Vector3D(0, 0, 0, 1);
}

const matrix3DObservers = new WeakMap();
const localDepthMatrices = new WeakMap();
const displayPerspectives = new WeakMap();

function worldDisplayMatrix3D(node) {
    const result = new DOMMatrix();
    for (let cursor = node; cursor && cursor !== stage; cursor = cursor.parentElement) {
        const depth = localDepthMatrices.get(cursor);
        if (depth) result.preMultiplySelf(depth);
        else {
            const matrix = localDisplayMatrix(cursor);
            if (matrix !== identityDisplayMatrix)
                result.preMultiplySelf(new DOMMatrix([matrix.a, matrix.b, matrix.c, matrix.d, matrix.e / 20, matrix.f / 20]));
        }
    }
    return result;
}

function inheritedDisplayPerspective(node) {
    for (let cursor = node; cursor; cursor = cursor.parentElement) {
        const perspective = displayPerspectives.get(cursor);
        if (perspective) return perspective;
        if (cursor === stage) break;
    }
    return null;
}

function displayProjection(node) {
    return inheritedDisplayPerspective(node) ?? {
        projectionCenter: new Point(stageView.stageWidth / 2, stageView.stageHeight / 2),
        focalLength: stageView.stageWidth / (2 * Math.tan(55 * Math.PI / 360)),
    };
}

function projectDisplayPoint(node, point) {
    if (point == null) throw new as3Errors.TypeError("Point 3D manquant.", 2007);
    if (!node.isConnected) return inheritedDisplayPerspective(node) ? null : new Point();
    const matrix = worldDisplayMatrix3D(node);
    const {projectionCenter: center, focalLength: focal} = displayProjection(node);
    const world = matrix.transformPoint({x: point.x, y: point.y, z: point.z, w: 1});
    const factor = world.w + world.z / focal;
    const x = center.x + (world.x - center.x * world.w) / factor;
    const y = center.y + (world.y - center.y * world.w) / factor;
    return new Point(Math.round(x * 4) / 4, Math.round(y * 4) / 4);
}

function unprojectDisplayPoint(node, point) {
    if (point == null) throw new as3Errors.TypeError("Point manquant.", 2007);
    const m = worldDisplayMatrix3D(node);
    if (!node.isConnected && !m.is2D) return new Vector3D(0, 0, 0, 1);
    const global = node.isConnected ? point : new Point();
    const {projectionCenter: center, focalLength: focal} = displayProjection(node);
    const x = global.x, y = global.y;
    // Intersect the viewing ray with the local XY plane without constructing a ray per call.
    const u = (x - center.x) / focal, v = (y - center.y) / focal;
    const a = m.m11 - x * m.m14 - u * m.m13, b = m.m21 - x * m.m24 - u * m.m23;
    const c = m.m12 - y * m.m14 - v * m.m13, d = m.m22 - y * m.m24 - v * m.m23;
    const tx = x * m.m44 + u * m.m43 - m.m41, ty = y * m.m44 + v * m.m43 - m.m42;
    const determinant = a * d - b * c;
    if (!determinant) return new Vector3D(0, 0, 0, 1);
    return new Vector3D(Math.round((tx * d - b * ty) / determinant * 20) / 20,
        Math.round((a * ty - tx * c) / determinant * 20) / 20, 0, 1);
}

function relativeDisplayMatrix3D(node, target) {
    if (!target || !localDepthMatrices.has(node)) return null;
    const matrix = new Matrix3D();
    if (!node.isConnected || !target.isConnected || target === node) return matrix;
    const inverse = worldDisplayMatrix3D(target).invertSelf();
    if (!Number.isFinite(inverse.m11)) return null;
    matrix.value = inverse.multiplySelf(worldDisplayMatrix3D(node));
    if (target === stage) {
        const {a, b, c, d, e, f} = stage.getScreenCTM();
        const viewport = new DOMMatrix([20 * a, 20 * b, 20 * c, 20 * d, e, f]);
        // The Stage target applies the viewport transform twice before the native XY conversion.
        viewport.multiplySelf(viewport);
        matrix.value.preMultiplySelf(viewport).preMultiplySelf(new DOMMatrix([0.2, 0, 0, 0.2, 0, 0]));
    }
    return matrix;
}

class Matrix3D {
    #value;
    constructor(data = null) { this.value = data == null ? new DOMMatrix() : new DOMMatrix(Array.from(data)); }
    get value() { return this.#value; }
    set value(value) { this.#value = value; this.#changed(); }
    #changed() { matrix3DObservers.get(this)?.deref()?.(); }
    clone() { const clone = new Matrix3D(); clone.copyFrom(this); return clone; }
    get rawData() { return typedVector("Number", this.value.toFloat64Array(), false); }
    set rawData(data) { this.value = new DOMMatrix(Array.from(data)); }
    get determinant() {
        const [a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p] = this.value.toFloat64Array();
        return (a * f - b * e) * (k * p - l * o) - (a * g - c * e) * (j * p - l * n) +
            (a * h - d * e) * (j * o - k * n) + (b * g - c * f) * (i * p - l * m) -
            (b * h - d * f) * (i * o - k * m) + (c * h - d * g) * (i * n - j * m);
    }
    get position() { return new Vector3D(this.value.m41, this.value.m42, this.value.m43); }
    set position(point) {
        this.value.m41 = point.x; this.value.m42 = point.y; this.value.m43 = point.z;
        this.#changed();
    }
    identity() { this.value = new DOMMatrix(); }
    append(other) { this.value.preMultiplySelf(other.value); this.#changed(); }
    prepend(other) { this.value.multiplySelf(other.value); this.#changed(); }
    appendTranslation(x, y, z) { this.value.preMultiplySelf(new DOMMatrix().translateSelf(x, y, z)); this.#changed(); }
    prependTranslation(x, y, z) { this.value.translateSelf(x, y, z); this.#changed(); }
    appendScale(x, y, z) { this.value.preMultiplySelf(new DOMMatrix().scaleSelf(x, y, z)); this.#changed(); }
    prependScale(x, y, z) { this.value.scaleSelf(x, y, z); this.#changed(); }
    appendRotation(degrees, axis, pivot = null) {
        this.value.preMultiplySelf(rotation3D(degrees, axis, pivot));
        this.#changed();
    }
    prependRotation(degrees, axis, pivot = null) {
        this.value.multiplySelf(rotation3D(degrees, axis, pivot));
        this.#changed();
    }
    copyFrom(source) { this.value = DOMMatrix.fromMatrix(source.value); }
    copyToMatrix3D(target) { target.copyFrom(this); }
    copyRawDataFrom(source, index = 0, transpose = false) {
        index >>>= 0;
        const raw = this.value.toFloat64Array();
        const length = Math.min(16, source.length - index);
        for (let entry = 0; entry < length; ++entry) raw[rawMatrixIndex(entry, transpose)] = source[index + entry];
        this.value = new DOMMatrix(raw);
    }
    copyRawDataTo(target, index = 0, transpose = false) {
        index >>>= 0;
        if (index + 16 > 0xffffffff) throw new RangeError("Indice de matrice hors limites.");
        const raw = this.value.toFloat64Array();
        if (index + 16 > target.length) target.length = index + 16;
        for (let entry = 0; entry < 16; ++entry) target[index + entry] = raw[rawMatrixIndex(entry, transpose)];
    }
    #copyAxisFrom(index, point, row) {
        const at = matrixAxis(index, row), values = this.value.toFloat64Array();
        [values[at(0)], values[at(1)], values[at(2)], values[at(3)]] = [point.x, point.y, point.z, point.w];
        this.value = new DOMMatrix(values);
    }
    #copyAxisTo(index, point, row) {
        const at = matrixAxis(index, row), values = this.value.toFloat64Array();
        Object.assign(point, {x: values[at(0)], y: values[at(1)], z: values[at(2)], w: values[at(3)]});
    }
    copyColumnFrom(index, point) { this.#copyAxisFrom(index, point, false); }
    copyColumnTo(index, point) { this.#copyAxisTo(index, point, false); }
    copyRowFrom(index, point) { this.#copyAxisFrom(index, point, true); }
    copyRowTo(index, point) { this.#copyAxisTo(index, point, true); }
    decompose(style = "eulerAngles") {
        const m = this.value;
        const x = new Vector3D(m.m11, m.m12, m.m13), y = new Vector3D(m.m21, m.m22, m.m23);
        const z = new Vector3D(m.m31, m.m32, m.m33);
        const scale = new Vector3D(x.normalize(), y.normalize(), z.normalize());
        if (x.crossProduct(y).dotProduct(z) < 0) { scale.z = -scale.z; z.negate(); }
        let rotation;
        switch (style) {
        case "eulerAngles": {
            const pitch = Math.asin(Math.max(-1, Math.min(1, -x.z)));
            rotation = Math.abs(x.z) < 1 - 1e-8 ?
                new Vector3D(Math.atan2(y.z, z.z), pitch, Math.atan2(x.y, x.x)) :
                new Vector3D(Math.atan2(-z.y, y.y), pitch, 0);
            break;
        }
        case "axisAngle": {
            const quaternion = rotationQuaternion(x, y, z);
            const length = quaternion.normalize();
            quaternion.w = 2 * Math.atan2(length, quaternion.w);
            rotation = quaternion;
            break;
        }
        case "quaternion": rotation = rotationQuaternion(x, y, z); break;
        default: throw new as3Errors.ArgumentError("Orientation 3D invalide.");
        }
        return typedVector("flash.geom.Vector3D", [this.position, rotation, scale], false);
    }
    recompose(parts, style = "eulerAngles") {
        if (!parts || parts.length < 3) return false;
        const [position, direction, scale] = parts;
        if (!position || !direction || !scale) return false;
        const {x, y, z, w} = direction, degrees = 180 / Math.PI;
        let rotation;
        switch (style) {
        case "eulerAngles": rotation = new DOMMatrix().rotateSelf(x * degrees, y * degrees, z * degrees); break;
        case "axisAngle": rotation = rotation3D(w * degrees, direction, null); break;
        case "quaternion": rotation = quaternionMatrix(direction); break;
        default: throw new as3Errors.ArgumentError("Orientation 3D invalide.");
        }
        this.value = new DOMMatrix().translateSelf(position.x, position.y, position.z)
            .multiplySelf(rotation).scaleSelf(scale.x, scale.y, scale.z);
        return scale.x !== 0 && scale.y !== 0 && scale.z !== 0;
    }
    static interpolate(first, second, fraction) {
        const result = first.clone();
        result.interpolateTo(second, fraction);
        return result;
    }
    pointAt(position, at = null, up = null) {
        const [, , scale] = this.decompose("quaternion");
        const oriented = aimedMatrix(this.position, position, at, up, scale);
        if (oriented) this.value = oriented;
    }
    interpolateTo(target, fraction) {
        const amount = Math.max(0, Math.min(1, fraction));
        const from = this.position, to = target.position;
        const rotation = slerp(normalizedMatrixRotation(this.value), normalizedMatrixRotation(target.value), amount);
        const result = quaternionMatrix(rotation);
        result.m41 = from.x + (to.x - from.x) * amount;
        result.m42 = from.y + (to.y - from.y) * amount;
        result.m43 = from.z + (to.z - from.z) * amount;
        this.value = result;
    }
    invert() {
        const inverse = this.value.inverse();
        if (!Number.isFinite(inverse.m11)) return false;
        this.value = inverse;
        return true;
    }
    transformVector(point) {
        const result = this.value.transformPoint(new DOMPoint(point.x, point.y, point.z));
        return new Vector3D(result.x, result.y, result.z, result.w);
    }
    deltaTransformVector(point) {
        const result = this.value.transformPoint(new DOMPoint(point.x, point.y, point.z, 0));
        return new Vector3D(result.x, result.y, result.z, result.w);
    }
    transformVectors(input, output) {
        const {m11, m12, m13, m21, m22, m23, m31, m32, m33, m41, m42, m43} = this.value;
        const count = input.length - input.length % 3;
        if (output.length < count) output.length = count;
        for (let i = 0; i < count; i += 3) {
            const x = input[i], y = input[i + 1], z = input[i + 2];
            output[i] = m11 * x + m21 * y + m31 * z + m41;
            output[i + 1] = m12 * x + m22 * y + m32 * z + m42;
            output[i + 2] = m13 * x + m23 * y + m33 * z + m43;
        }
    }
    transpose() {
        const values = this.value.toFloat64Array();
        for (let row = 0; row < 4; ++row)
            for (let col = row + 1; col < 4; ++col)
                [values[row * 4 + col], values[col * 4 + row]] = [values[col * 4 + row], values[row * 4 + col]];
        this.value = new DOMMatrix(values);
    }
}

class PerspectiveProjection {
    projectionCenter = new Point(stageView.stageWidth / 2, stageView.stageHeight / 2);
    #fieldOfView = 55;
    get fieldOfView() { return this.#fieldOfView; }
    set fieldOfView(value) {
        if (!(value > 0 && value < 180)) throw new RangeError("Champ de vision invalide.");
        this.#fieldOfView = value;
    }
    get focalLength() { return stageView.stageWidth / (2 * Math.tan(this.#fieldOfView * Math.PI / 360)); }
    set focalLength(value) { this.fieldOfView = 360 * Math.atan(stageView.stageWidth / (2 * value)) / Math.PI; }
    toMatrix3D() {
        const matrix = new Matrix3D();
        matrix.value.m34 = 1 / this.focalLength;
        return matrix;
    }
}

function installSpriteDepth(view, appearance, node, transform, repaint2D) {
    const depth = {z: 0, rotationX: 0, rotationY: 0, scaleZ: 1};
    let active = false, perspective = null, explicit = null;
    let observe;
    const matrix = () => {
        if (explicit) return explicit;
        const value = new Matrix3D();
        value.value.translateSelf(transform.x, transform.y, depth.z);
        value.value.rotateSelf(depth.rotationX, depth.rotationY, transform.rotation);
        value.value.scaleSelf(transform.scaleX, transform.scaleY, depth.scaleZ);
        return value;
    };
    const refresh = () => {
        if (!active) return repaint2D();
        const m = matrix().value;
        localDepthMatrices.set(node, m);
        const center = perspective?.projectionCenter;
        const focal = perspective?.focalLength ?? stageView.stageWidth * 0.96;
        const cx = center?.x ?? stageView.stageWidth / 2, cy = center?.y ?? stageView.stageHeight / 2;
        const w = 1 + m.m43 / Math.max(1, focal);
        const x = cx + (m.m41 - cx) / w, y = cy + (m.m42 - cy) / w;
        if (!Number.isFinite(x) || !Number.isFinite(y)) return;
        const sx = m.m13 / Math.max(1, focal), sy = m.m23 / Math.max(1, focal);
        node.setAttribute("transform", `matrix(${(m.a - (x - cx) * sx) / w} ${(m.b - (y - cy) * sx) / w} ${(m.c - (x - cx) * sy) / w} ${(m.d - (y - cy) * sy) / w} ${x * 20} ${y * 20})`);
    };
    const changed = () => {
        const {m41, m42, m43} = explicit.value;
        transform.x = m41;
        transform.y = m42;
        depth.z = m43;
        refresh();
    };
    const attach = value => {
        const existing = value && matrix3DObservers.get(value)?.deref();
        if (existing && existing !== changed)
            throw new as3Errors.ArgumentError("Cette matrice 3D est déjà affectée à un objet d’affichage.", 2189);
        if (explicit && matrix3DObservers.get(explicit) === observe) matrix3DObservers.delete(explicit);
        explicit = value;
        if (explicit) matrix3DObservers.set(explicit, observe ??= new WeakRef(changed));
    };
    for (const key of Object.keys(depth))
        Object.defineProperty(view, key, {
            get: () => key === "z" && explicit ? explicit.position.z : depth[key],
            set: value => {
                if (!Number.isFinite(Number(value))) return;
                depth[key] = Number(value);
                if (explicit && key === "z") {
                    explicit.value.m43 = depth.z;
                    refresh();
                    return;
                }
                attach(null); active = true;
                refresh();
            },
        });
    Object.defineProperties(appearance, {
        perspectiveProjection: { get: () => perspective, set: value => {
            perspective = value ?? null;
            if (perspective) displayPerspectives.set(node, perspective);
            else displayPerspectives.delete(node);
            refresh();
        } },
        matrix3D: { get: () => {
            if (!active) return null;
            if (!explicit) attach(matrix());
            return explicit;
        }, set: value => {
            attach(value ?? null);
            active = explicit !== null;
            if (active) changed();
            else {
                localDepthMatrices.delete(node);
                Object.assign(depth, {z: 0, rotationX: 0, rotationY: 0, scaleZ: 1});
                refresh();
            }
        } },
    });
    return key => {
        if (explicit && (key === "x" || key === "y")) {
            explicit.value.m41 = transform.x;
            explicit.value.m42 = transform.y;
        }
        refresh();
    };
}

class Rectangle {
    constructor(x = 0, y = 0, width = 0, height = 0) { Object.assign(this, { x, y, width, height }); }
    get left() { return this.x; } set left(value) { this.width = this.right - value; this.x = value; }
    get right() { return this.x + this.width; } set right(value) { this.width = value - this.x; }
    get top() { return this.y; } set top(value) { this.height = this.bottom - value; this.y = value; }
    get bottom() { return this.y + this.height; } set bottom(value) { this.height = value - this.y; }
    get topLeft() { return new Point(this.left, this.top); }
    set topLeft(value) { this.left = value.x; this.top = value.y; }
    get bottomRight() { return new Point(this.right, this.bottom); }
    set bottomRight(value) { this.right = value.x; this.bottom = value.y; }
    get size() { return new Point(this.width, this.height); }
    set size(value) { this.width = value.x; this.height = value.y; }
    clone() { return new Rectangle(this.x, this.y, this.width, this.height); }
    setTo(x, y, width, height) { Object.assign(this, {x, y, width, height}); }
    copyFrom(rectangle) { this.setTo(rectangle.x, rectangle.y, rectangle.width, rectangle.height); }
    toString() { return `(x=${this.x}, y=${this.y}, w=${this.width}, h=${this.height})`; }
    setEmpty() { this.setTo(0, 0, 0, 0); }
    isEmpty() { return this.width <= 0 || this.height <= 0; }
    equals(rectangle) { return this.x === rectangle.x && this.y === rectangle.y && this.width === rectangle.width && this.height === rectangle.height; }
    contains(x, y) { return x >= this.left && x < this.right && y >= this.top && y < this.bottom; }
    containsPoint(point) { return this.contains(point.x, point.y); }
    containsRect(rectangle) {
        return rectangle.left >= this.left && rectangle.right <= this.right && rectangle.top >= this.top && rectangle.bottom <= this.bottom;
    }
    intersects(rectangle) {
        return Math.min(this.right, rectangle.right) > Math.max(this.left, rectangle.left) &&
            Math.min(this.bottom, rectangle.bottom) > Math.max(this.top, rectangle.top);
    }
    intersection(rectangle) {
        const left = Math.max(this.left, rectangle.left), top = Math.max(this.top, rectangle.top);
        const width = Math.min(this.right, rectangle.right) - left;
        const height = Math.min(this.bottom, rectangle.bottom) - top;
        return width > 0 && height > 0 ? new Rectangle(left, top, width, height) : new Rectangle();
    }
    offset(x, y) { this.x += x; this.y += y; }
    offsetPoint(point) { this.offset(point.x, point.y); }
    inflate(x, y) { this.setTo(this.x - x, this.y - y, this.width + 2 * x, this.height + 2 * y); }
    inflatePoint(point) { this.inflate(point.x, point.y); }
    union(rectangle) {
        if (this.isEmpty()) return rectangle.clone();
        if (rectangle.isEmpty()) return this.clone();
        const x = Math.min(this.left, rectangle.left), y = Math.min(this.top, rectangle.top);
        return new Rectangle(x, y, Math.max(this.right, rectangle.right) - x, Math.max(this.bottom, rectangle.bottom) - y);
    }
}

)JS" R"JS(function displayBounds(node, target) {
    const bounds = localDisplayBounds(node);
    const { x, y, width, height } = bounds;
    const targetNode = displayNodes.get(target);
    if (!targetNode || targetNode === node) return new Rectangle(x / 20, y / 20, width / 20, height / 20);
    const matrix = relativeDisplayMatrix(node, targetNode);
    if (!matrix || !Number.isFinite(matrix.a + matrix.b + matrix.c + matrix.d + matrix.e + matrix.f))
        return new Rectangle(x / 20, y / 20, width / 20, height / 20);
    const box = transformedBounds(bounds, matrix);
    return new Rectangle(box.x / 20, box.y / 20, box.width / 20, box.height / 20);
}

// The viewport frame stays fixed. Only its contents move, once, inside paintDisplay.
function displayFrameMatrix(node) {
    const matrix = worldDisplayMatrix(node), viewport = viewports.get(node)?.active;
    return matrix && viewport ? matrix.translate(viewport.x, viewport.y) : matrix;
}

function stageBoundsOf(node) {
    const matrix = displayFrameMatrix(node);
    if (!matrix) return null;
    return transformedBounds(localDisplayBounds(node), matrix);
}

let pointProbe;
function displayHitPoint(node, x, y, shapeFlag = false, matrix = displayFrameMatrix(node)) {
    x = Number(x); y = Number(y);
    if (!Number.isFinite(x) || !Number.isFinite(y)) return false;
    if (!matrix) return false;
    const bounds = transformedBounds(localDisplayBounds(node), matrix);
    if (!bounds.contains(x * 20, y * 20)) return false;
    if (!shapeFlag) return true;
    if (!pointProbe) {
        const canvas = document.createElement("canvas");
        canvas.width = canvas.height = 1;
        pointProbe = canvas.getContext("2d", {willReadFrequently:true});
    }
    pointProbe.resetTransform();
    pointProbe.clearRect(0, 0, 1, 1);
    pointProbe.setTransform(matrix.a / 20, matrix.b / 20, matrix.c / 20, matrix.d / 20,
        matrix.e / 20 - x + 0.5, matrix.f / 20 - y + 0.5);
    paintDisplay(node, pointProbe, true);
    return pointProbe.getImageData(0, 0, 1, 1).data[3] !== 0;
}

function displayChildrenOf(view, node) {
    const list = displayLists.get(node);
    const loaded = displayTypes.get(view) === "Loader" ? view.content : null;
    if (loaded && !list?.order.includes(loaded)) return [loaded, ...(list?.order ?? [])];
    return list?.order ?? [];
}

)JS" R"JS(const staticTexts = new WeakMap(), staticStrings = new WeakMap(), activeTextSnapshots = new WeakMap();

function staticTextStrings(layout) {
    let strings = staticStrings.get(layout);
    if (!strings) {
        strings = layout.runs.map(run => String.fromCharCode(...run[7].filter((_, index) => !(index & 1))));
        staticStrings.set(layout, strings);
    }
    return strings;
}

function staticTextValue(layout) {
    const strings = staticTextStrings(layout);
    let text = "", previousY;
    for (let i = 0; i < strings.length; i++) {
        const y = layout.runs[i][1];
        if (i && y !== previousY) text += "\n";
        text += strings[i];
        previousY = y;
    }
    return text;
}

function snapshotCorners(matrix, x, y, advance, ascent, descent) {
    if (ascent == null || descent == null) return null;
    const corners = [[x, y + descent], [x + advance, y + descent], [x + advance, y - ascent], [x, y - ascent]];
    return corners.map(([left, top]) => new Point(
        (matrix.a * left + matrix.c * top + matrix.e) / 20,
        (matrix.b * left + matrix.d * top + matrix.f) / 20));
}

function distanceFromGlyph(x, y, corners) {
    let inside = true, orientation = 0, nearest = Infinity;
    for (let i = 0; i < 4; i++) {
        const a = corners[i], b = corners[(i + 1) % 4];
        const dx = b.x - a.x, dy = b.y - a.y, px = x - a.x, py = y - a.y;
        const cross = Math.sign(dx * py - dy * px);
        if (cross && orientation && cross !== orientation) inside = false;
        if (cross) orientation = cross;
        const length = dx * dx + dy * dy;
        const factor = length ? Math.max(0, Math.min(1, (px * dx + py * dy) / length)) : 0;
        nearest = Math.min(nearest, Math.hypot(px - factor * dx, py - factor * dy));
    }
    return inside && orientation ? 0 : nearest;
}

class TextSnapshot {
    #fields = [];
    #text = "";
    #lineStarts = new Set();
    #selected;
    #color = 0xffff00;

    constructor(container) {
        tagNative(this, "TextSnapshot");
        if (container) {
            const previous = activeTextSnapshots.get(container);
            if (previous) previous.#clear();
            activeTextSnapshots.set(container, this);
        }
        for (const child of displayLists.get(container)?.order ?? []) {
            const node = displayNodes.get(child), layout = staticTexts.get(node);
            if (!layout) continue;
            const first = this.#text.length, strings = staticTextStrings(layout);
            let lastY;
            for (let i = 0; i < strings.length; i++) {
                if (this.#text && layout.runs[i][1] !== lastY) this.#lineStarts.add(this.#text.length);
                this.#text += strings[i];
                lastY = layout.runs[i][1];
            }
            this.#fields.push({node, layout, first, end: this.#text.length});
        }
    }
    get charCount() { return this.#text.length; }
    #range(begin, end = this.charCount) {
        begin = Math.max(0, begin | 0);
        return [begin, Math.min(this.charCount, Math.max(begin + 1, end | 0))];
    }
    #content(first, end, lines, selectedOnly = false) {
        let text = "";
        for (let i = first; i < end; i++) {
            if (selectedOnly && !this.#selected?.[i]) continue;
            if (lines && text && this.#lineStarts.has(i)) text += "\n";
            text += this.#text.charAt(i);
        }
        return text;
    }
    getText(begin, end, lines = false) {
        const range = this.#range(begin, end);
        return lines ? this.#content(...range, true) : this.#text.slice(...range);
    }
    findText(begin, query, caseSensitive) {
        if (query == null || String(query).length === 0) return -1;
        // Keep UTF-16 indices stable for locale-independent case matching.
        const fold = value => String(value).replace(/[\s\S]/g, character => {
            const lower = character.toLowerCase();
            return lower.length === 1 ? lower : character;
        });
        const haystack = caseSensitive ? this.#text : fold(this.#text);
        return haystack.indexOf(caseSensitive ? String(query) : fold(query), Math.max(0, begin | 0));
    }
    getSelected(begin, end) {
        if (!this.#selected) return false;
        const [first, last] = this.#range(begin, end);
        for (let i = first; i < last; i++) if (this.#selected[i]) return true;
        return false;
    }
    getSelectedText(lines = false) {
        return this.#selected ? this.#content(0, this.charCount, lines, true) : "";
    }
    *#glyphs(first, end) {
        for (const field of this.#fields) {
            if (field.first >= end) break;
            if (field.end <= first) continue;
            const matrix = localDisplayMatrix(field.node).multiply(new DOMMatrix(field.layout.matrix));
            let index = field.first;
            for (const [left, y, height, color, font, ascent, descent, glyphs] of field.layout.runs) {
                let x = left;
                for (let offset = 0; offset < glyphs.length && index < end; offset += 2, index++) {
                    const advance = glyphs[offset + 1];
                    if (index >= first) yield {field, index, matrix, x, y, height, color, font,
                        runIndex: offset / 2, advance, ascent, descent};
                    x += advance;
                }
            }
        }
    }
    getTextRunInfo(begin, end) {
        const result = [];
        for (const g of this.#glyphs(Math.max(0, begin | 0), Math.min(this.charCount, (end | 0) + 1))) {
            const {matrix: m, x, y, advance, ascent, descent} = g;
            const item = {indexInRun: g.runIndex, selected: Boolean(this.#selected?.[g.index]),
                font: g.font, color: g.color, height: g.height / 20,
                matrix_a: m.a, matrix_b: m.b, matrix_c: m.c, matrix_d: m.d,
                matrix_tx: (m.a * x + m.c * y + m.e) / 20, matrix_ty: (m.b * x + m.d * y + m.f) / 20};
            const corners = snapshotCorners(m, x, y, advance, ascent, descent);
            corners?.forEach((corner, i) => { item["corner" + i + "x"] = corner.x; item["corner" + i + "y"] = corner.y; });
            result.push(item);
        }
        return result;
    }
    hitTestTextNearPos(x, y, maximum = 0) {
        x = Number(x); y = Number(y); maximum = Math.max(0, Number(maximum));
        if (!Number.isFinite(x) || !Number.isFinite(y)) return -1;
        let hit = -1, closest = Infinity;
        for (const g of this.#glyphs(0, this.charCount)) {
            const corners = snapshotCorners(g.matrix, g.x, g.y, g.advance, g.ascent, g.descent);
            if (!corners) continue;
            const distance = distanceFromGlyph(x, y, corners);
            if (distance === 0) return g.index;
            if (distance <= maximum && distance < closest) {
                hit = g.index;
                closest = distance;
            }
        }
        return hit;
    }
    #clear() {
        this.#selected = undefined;
        for (const field of this.#fields) { field.overlay?.remove(); field.overlay = null; }
    }
    #paint() {
        for (const field of this.#fields) field.overlay?.replaceChildren();
        if (!this.#selected) return;
        for (const g of this.#glyphs(0, this.charCount)) {
            if (!this.#selected[g.index] || g.ascent == null || g.descent == null) continue;
            const {field, x, y, advance, ascent, descent} = g;
            if (!field.overlay) {
                field.overlay = element("g", { transform: "matrix(" + field.layout.matrix.join(" ") + ")",
                    "data-flash-decoration": "", "aria-hidden": "true", "pointer-events": "none" });
                field.node.prepend(field.overlay);
            }
            field.overlay.append(element("rect", { x: Math.min(x, x + advance), y: y - ascent, width: Math.abs(advance),
                height: ascent + descent, fill: "#" + this.#color.toString(16).padStart(6, "0") }));
        }
    }
    setSelectColor(color = 0xffff00) { this.#color = Number(color) & 0xffffff; this.#paint(); }
    setSelected(begin, end, select) {
        const [first, last] = this.#range(begin, end);
        if (first >= last || (!select && !this.#selected)) return;
        this.#selected ??= new Uint8Array(this.charCount);
        this.#selected.fill(select ? 1 : 0, first, last);
        this.#paint();
    }
}

function stopDisplayTimelines(rootView) {
    const pending = [rootView];
    while (pending.length) {
        const view = pending.pop(), node = displayNodes.get(view);
        if (!node) continue;
        if (displayTypes.get(view) === "MovieClip") view.stop();
        for (const child of displayChildrenOf(view, node)) pending.push(child);
    }
}

function pointWithinDisplayMasks(node, x, y) {
    for (let cursor = node; cursor && cursor !== stage; cursor = cursor.parentElement) {
        const viewport = viewports.get(cursor)?.active;
        if (viewport) {
            const local = transformPoint({x, y}, stage, cursor);
            if (!viewport.contains(local.x * 20, local.y * 20)) return false;
        }
        const mask = scriptMasks.get(cursor);
        if (mask && !displayHitPoint(mask.node, x, y, true)) return false;
        if (displayViews.has(cursor) || cursor.localName !== "g") continue;
        const reference = /^url\(#(mask-[0-9]+)\)$/.exec(cursor.getAttribute("mask") ?? "");
        const source = reference && document.getElementById(reference[1])?.firstElementChild;
        if (source) {
            const local = localDisplayMatrix(source), parent = worldDisplayMatrix(cursor);
            if (!parent || !displayHitPoint(source, x, y, true, parent.multiply(local))) return false;
        }
    }
    return true;
}

function visitDisplayAt(children, x, y, found, exclude = null, frontFirst = false) {
    for (let index = 0; index < children.length; index++) {
        const view = children[frontFirst ? children.length - 1 - index : index], node = displayNodes.get(view);
        if (!node || node === exclude || node.getAttribute("display") === "none" || node.getAttribute("visibility") === "hidden" ||
            maskSources.has(node) || node.parentElement?.localName === "mask" || !pointWithinDisplayMasks(node, x, y)) continue;
        const kind = displayTypes.get(view);
        const container = kind === "Sprite" || kind === "MovieClip" || kind === "Loader";
        const drawing = container ? scriptDrawings.get(node) : node;
        if (frontFirst && container && visitDisplayAt(displayChildrenOf(view, node), x, y, found, exclude, true)) return true;
        if (drawing?.childElementCount && displayHitPoint(drawing, x, y, true) && found(view)) return true;
        if (!frontFirst && container) visitDisplayAt(displayChildrenOf(view, node), x, y, found);
    }
    return false;
}

function objectsUnderPoint(children, point) {
    if (point == null) throw new as3Errors.TypeError("Point manquant.", 2007);
    const x = Number(point.x), y = Number(point.y), result = [];
    if (Number.isFinite(x) && Number.isFinite(y)) visitDisplayAt(children, x, y, view => { result.push(view); });
    return result;
}

function topDisplayAt(point, exclude) {
    let hit = null;
    visitDisplayAt(stageChildren.order, point.x, point.y, view => { hit = view; return true; }, exclude, true);
    return hit;
}

function displayHitObject(node, target) {
    const other = displayNodes.get(target);
    if (!other) return false;
    const bounds = stageBoundsOf(node), candidate = stageBoundsOf(other);
    return Boolean(bounds && candidate && bounds.intersects(candidate));
}

function localDisplayMatrix(node) {
    const attribute = node.getAttribute("transform");
    if (!attribute) return identityDisplayMatrix;
    const existing = localDisplayMatrices.get(node);
    if (existing?.attribute === attribute) return existing.matrix;
    const list = node.transform?.baseVal;
    let matrix = identityDisplayMatrix;
    for (let i = 0; i < (list?.numberOfItems ?? 0); ++i) matrix = matrix.multiply(list.getItem(i).matrix);
    localDisplayMatrices.set(node, { attribute, matrix });
    return matrix;
}

function transformedBounds({x, y, width, height}, {a, b, c, d, e, f}) {
    return new Rectangle(a * x + c * y + e + Math.min(0, a * width) + Math.min(0, c * height),
        b * x + d * y + f + Math.min(0, b * width) + Math.min(0, d * height),
        Math.abs(a * width) + Math.abs(c * height), Math.abs(b * width) + Math.abs(d * height));
}

function childDisplayBounds(node, measure) {
    let result;
    for (const child of node.children) {
        if (!(child instanceof SVGGraphicsElement) || child.getAttribute("display") === "none" ||
            child.hasAttribute("data-flash-hit")) continue;
        const bounds = measure(child);
        if (!bounds || (!bounds.width && !bounds.height)) continue;
        const box = transformedBounds(bounds, localDisplayMatrix(child));
        if (!result) result = box;
        else result = new Rectangle(Math.min(result.left, box.left), Math.min(result.top, box.top),
            Math.max(result.right, box.right) - Math.min(result.left, box.left),
            Math.max(result.bottom, box.bottom) - Math.min(result.top, box.top));
    }
    return result;
}

function detachedDisplayBounds(node) {
    const value = key => Number(node.getAttribute(key) ?? 0);
    switch (node.localName) {
    case "use": {
        const href = node.getAttribute("href");
        const source = href?.startsWith("#") && document.getElementById(href.slice(1));
        return source ? detachedDisplayBounds(source) : null;
    }
    case "rect": case "image": case "foreignObject":
        return new Rectangle(value("x"), value("y"), value("width"), value("height"));
    case "circle": case "ellipse": {
        const x = value("r") || value("rx"), y = value("r") || value("ry");
        return new Rectangle(value("cx") - x, value("cy") - y, x * 2, y * 2);
    }
    case "path": {
        const coordinates = node.getAttribute("d")?.match(/-?(?:\d+\.?\d*|\.\d+)(?:e[+-]?\d+)?/gi)?.map(Number) ?? [];
        if (!coordinates.length) return null;
        let left = coordinates[0], right = left, top = coordinates[1], bottom = top;
        for (let i = 2; i + 1 < coordinates.length; i += 2) {
            left = Math.min(left, coordinates[i]); right = Math.max(right, coordinates[i]);
            top = Math.min(top, coordinates[i + 1]); bottom = Math.max(bottom, coordinates[i + 1]);
        }
        return new Rectangle(left, top, right - left, bottom - top);
    }
    default: return childDisplayBounds(node, detachedDisplayBounds);
    }
}

function localDisplayBounds(node) {
    const viewport = viewports.get(node)?.active;
    if (viewport) return new Rectangle(0, 0, viewport.width, viewport.height);
    const grid = resizeGrids.get(node);
    if (grid) return localDisplayBounds(grid.source);
    const raster = rasterAssetBounds.get(node);
    if (raster) return raster;
    if (node.localName === "use") {
        const href = node.getAttribute("href");
        const asset = href?.startsWith("#") && assetsById.get(href.slice(1));
        if (asset && !node.hasAttribute("x") && !node.hasAttribute("y")) return rasterAssetBounds.get(asset.node);
    }
    // Button hit geometry participates in pointer testing only, even in an enclosing popup's bounds.
    if (node.querySelector("[data-flash-hit]")) return childDisplayBounds(node, localDisplayBounds) ?? new Rectangle();
    const bounds = node.getBBox();
    if (bounds.width || bounds.height) return bounds;
    return detachedDisplayBounds(node) ?? bounds;
}

function displayDimension(node, dimension) {
    const { width, height } = localDisplayBounds(node);
    const matrix = localDisplayMatrix(node);
    return (dimension === "width" ? Math.abs(matrix.a) * width + Math.abs(matrix.c) * height :
        Math.abs(matrix.b) * width + Math.abs(matrix.d) * height) / 20;
}

function resizeDisplay(node, view, dimension, value) {
    const previous = displayDimension(node, dimension);
    const scale = dimension === "width" ? "scaleX" : "scaleY";
    if (previous && Number.isFinite(Number(value))) view[scale] *= Number(value) / previous;
}

function scriptDispatcher(target = null) {
    const events = new EventTarget();
    const view = Object.assign(eventView(events), {
        toString() { return "[object " + (displayTypes.get(this) ?? "EventDispatcher") + "]"; },
        bindView(instance) {
            eventDispatchers.add(instance);
            displayViews.set(events, target ?? instance);
        },
    });
    view.bindView(view);
    return view;
}

)JS" R"JS(const gameDevices = new Map(), gameInputListeners = new Set(), gamepadsEnabled = new Set();
const maxGameInputBuffer = 32000;
const gameInputCleanup = new FinalizationRegistry(reference => gameInputListeners.delete(reference));
const gameInputSupported = () => typeof navigator.getGamepads === "function" &&
    (document.permissionsPolicy?.allowsFeature("gamepad") ?? document.featurePolicy?.allowsFeature("gamepad") ?? true);
function browserGamepads() {
    if (!gameInputSupported()) return [];
    try { return navigator.getGamepads(); }
    catch { return []; }
}

class GameInputControl {
    #device; #id; #minimum; #read;
    constructor(device, id, minimum, read) {
        this.#device = device; this.#id = id; this.#minimum = minimum; this.#read = read;
        Object.assign(this, scriptDispatcher());
        this.bindView(this);
        tagNative(this, "GameInputControl");
    }
    get device() { return this.#device; }
    get id() { return this.#id; }
    get minValue() { return this.#minimum; }
    get maxValue() { return 1; }
    get value() {
        if (!this.#device.enabled) throw new IOError("La manette est désactivée.");
        return this.#read();
    }
}

function connectedGameDevice(pad) {
    const controls = [], selectedIds = new Map(), values = [], readings = [], previous = [];
    let connected = true, enabled = false, interval = 0, sampledAt = 0, timer = null, cache = null;
    const index = pad.index, id = "gamepad:" + index, name = pad.id;
    const requireEnabled = () => {
        if (!enabled) throw new IOError("La manette est désactivée.");
    };
    const clearTimer = () => { if (timer !== null) clearTimeout(timer); timer = null; };
    const share = (value, min) => Math.max(min, Math.min(1, Number(value) || 0));
    const device = tagNative({
        get id() { return id; },
        get name() { return name; },
        get enabled() { return enabled; },
        set enabled(value) {
            value = Boolean(value);
            if (value === enabled) return;
            if (value && !connected) throw new IOError("La manette est déconnectée.");
            enabled = value;
            if (enabled) {
                gamepadsEnabled.add(entry);
                sampledAt = 0;
                updateGamepadFrame();
                schedule();
            } else {
                gamepadsEnabled.delete(entry);
                cache = null;
                clearTimer();
            }
        },
        get numControls() { return controls.length; },
        get sampleInterval() { return interval; },
        set sampleInterval(value) {
            requireEnabled();
            value |= 0;
            if (value < 0) throw new as3Errors.RangeError("Intervalle d’échantillonnage négatif.");
            interval = value;
            clearTimer();
            schedule();
        },
        getControlAt(position) {
            position |= 0;
            if (position < 0 || position >= controls.length) throw new as3Errors.RangeError("Indice de commande hors limites.", 1506);
            return controls[position];
        },
        startCachingSamples(count, names) {
            requireEnabled();
            count |= 0;
            if (count < 1) throw new as3Errors.RangeError("Nombre d’échantillons invalide.");
            if (!names?.length) throw new as3Errors.ArgumentError("Liste de commandes vide.", 2004);
            const indices = Array.from(names, control => {
                if (!selectedIds.has(control)) throw new as3Errors.ArgumentError("Commande de manette inconnue.", 2004);
                return selectedIds.get(control);
            });
            if (count * indices.length * Float64Array.BYTES_PER_ELEMENT > maxGameInputBuffer)
                throw new as3Errors.Error("Le cache d’échantillons dépasse la taille maximale.");
            cache = {indices, length: count, values: new Float64Array(count * indices.length), first: 0, count: 0, record: true};
        },
        stopCachingSamples() {
            requireEnabled();
            if (cache) cache.record = false;
        },
        getCachedSamples(data, append = false) {
            requireEnabled();
            if (data == null) throw new as3Errors.ArgumentError("ByteArray manquant.", 2007);
            if (append) data.position = data.length;
            else data.clear();
            if (!cache) return 0;
            const {indices, length, first, count, values} = cache;
            for (let i = 0; i < count; i++) {
                const at = ((first + i) % length) * indices.length;
                for (let j = 0; j < indices.length; j++) data.writeDouble(values[at + j]);
            }
            cache.first = cache.count = 0;
            return count;
        },
    }, "GameInputDevice");
    const addControl = (key, minimum, read) => {
        const slot = controls.length;
        selectedIds.set(key, slot);
        readings.push({minimum, read, lastEvent: 0});
        values.push(0);
        previous.push(0);
        controls.push(new GameInputControl(device, key, minimum, () => values[slot]));
    };
    for (let slot = 0; slot < pad.axes.length; slot++)
        addControl("AXIS_" + slot, -1, sample => sample.axes[slot]);
    for (let slot = 0; slot < pad.buttons.length; slot++)
        addControl("BUTTON_" + slot, 0, sample => sample.buttons[slot]?.value);
    const read = sample => {
        if (!sample) return;
        const target = cache?.record ? cache : null;
        for (let slot = 0; slot < readings.length; slot++) {
            const {minimum, read} = readings[slot];
            previous[slot] = values[slot];
            values[slot] = share(read(sample), minimum);
        }
        if (!target) return;
        const writeAt = ((target.first + target.count) % target.length) * target.indices.length;
        for (let i = 0; i < target.indices.length; i++) {
            const value = values[target.indices[i]];
            target.values[writeAt + i] = previous[target.indices[i]] === value ? NaN : value;
        }
        if (target.count === target.length) target.first = (target.first + 1) % target.length;
        else ++target.count;
    };
    const schedule = () => {
        if (!enabled || interval === 0 || timer !== null) return;
        timer = setTimeout(() => {
            timer = null;
            read(browserGamepads()[index]);
            schedule();
        }, interval);
    };
    const entry = {
        index, device,
        frame(sample, now) {
            // A timer samples sub-frame motion. Change events are delivered only once per display frame.
            if (interval === 0 || sampledAt === 0) { read(sample); sampledAt = now || 1; }
            for (let i = 0; i < controls.length && enabled; i++) {
                if (values[i] === readings[i].lastEvent) continue;
                readings[i].lastEvent = values[i];
                controls[i].dispatchEvent(flashEvents.construct("Event", ["change"]));
            }
        },
        disconnect() { device.enabled = false; connected = false; },
    };
    return entry;
}

function emitGameInput(type, device) {
    for (const reference of gameInputListeners) {
        const view = reference.deref();
        if (!view) gameInputListeners.delete(reference);
        else if (view.hasEventListener(type))
            view.dispatchEvent(flashEvents.construct("GameInputEvent", [type, false, false, device]));
    }
}

function synchronizeGamepads(snapshot = browserGamepads()) {
    const removed = [], added = [];
    for (const [index, entry] of gameDevices) {
        const pad = snapshot[index];
        if (pad?.connected && pad.id === entry.device.name) continue;
        gameDevices.delete(index);
        entry.disconnect();
        removed.push(entry.device);
    }
    for (const pad of snapshot) {
        if (!pad?.connected || gameDevices.has(pad.index)) continue;
        const entry = connectedGameDevice(pad);
        gameDevices.set(pad.index, entry);
        added.push(entry.device);
    }
    for (const device of removed) emitGameInput("deviceRemoved", device);
    for (const device of added) emitGameInput("deviceAdded", device);
}

let gamepadFrame = 0;
function updateGamepadFrame() {
    if (gamepadFrame || !gamepadsEnabled.size) return;
    gamepadFrame = requestAnimationFrame(now => {
        // Keep the frame marked as pending during callbacks so re-enabling a device does not queue a second frame.
        const snapshot = browserGamepads();
        synchronizeGamepads(snapshot);
        for (const entry of [...gamepadsEnabled]) if (entry.device.enabled) entry.frame(snapshot[entry.index], now);
        gamepadFrame = 0;
        updateGamepadFrame();
    });
}

const gameInputSymbols = {
    get isSupported() { return gameInputSupported(); },
    get numDevices() { synchronizeGamepads(); return gameDevices.size; },
    getDeviceAt(index) {
        synchronizeGamepads();
        index |= 0;
        if (index < 0 || index >= gameDevices.size) throw new as3Errors.RangeError("Indice de manette hors limites.", 1506);
        return Array.from(gameDevices.values())[index].device;
    },
};
function scriptGameInput() {
    const view = scriptDispatcher();
    synchronizeGamepads();
    const reference = new WeakRef(view);
    gameInputListeners.add(reference);
    gameInputCleanup.register(view, reference);
    return view;
}
window.addEventListener("gamepadconnected", () => synchronizeGamepads());
window.addEventListener("gamepaddisconnected", () => synchronizeGamepads());

)JS" R"JS(const cameraVideos = new WeakMap(), cameraFeeds = new WeakMap();
const activeCameraFeeds = new Set(), microphones = new WeakMap();
window.addEventListener("pagehide", () => {
    for (const feed of activeCameraFeeds) feed.stop();
});

function scriptCamera(name=null) {
    const index=name==null ? 0 : Number(name)|0;
    const view = Object.assign(scriptDispatcher(), {
        index, name: mediaNames.get("videoinput")?.[index]??"Camera", width: 160, height: 120, fps: 15, bandwidth: 16384, quality: 0,
        setMode(width, height, fps) {
            this.width = Math.max(1, Number(width) || 160);
            this.height = Math.max(1, Number(height) || 120);
            this.fps = Math.max(1, Number(fps) || 15);
            const track = stream?.getVideoTracks()[0];
            if (track) track.applyConstraints(constraints()).catch(() => {});
        },
        setQuality(bandwidth, quality) {
            this.bandwidth = Math.max(0, Number(bandwidth) || 0);
            this.quality = Math.max(0, Math.min(100, Number(quality) || 0));
        },
    });
    const videos = new Set();
    let stream = null, pending = null, muted = true;
    Object.defineProperty(view, "muted", { get: () => muted });
    const motion=cameraControls(view,videos,active=>view.dispatchEvent(classHooks.event("ActivityEvent","activity",false,false,active)));
    const constraints = () => ({width: {ideal: view.width}, height: {ideal: view.height}, frameRate: {ideal: view.fps},
        ...(mediaDeviceIds.get("videoinput")?.[index]?{deviceId:{exact:mediaDeviceIds.get("videoinput")[index]}}:{})});
    const status = (allowed) => {
        muted = !allowed;
        const code = allowed ? "Camera.Unmuted" : "Camera.Muted";
        view.dispatchEvent(classHooks.event("StatusEvent", "status", false, false, code, "status"));
    };
    const feed = {
        attach(video) {
            videos.add(video);
            activeCameraFeeds.add(feed);
            if (stream) { video.srcObject = stream; return; }
            if (pending) return;
            pending = navigator.mediaDevices.getUserMedia({video: constraints(), audio: false}).then(value => {
                if (!videos.size) {
                    for (const track of value.getTracks()) track.stop();
                    return;
                }
                stream = value;
                for (const attached of videos) attached.srcObject = stream;
                motion.start();
                status(true);
            }, () => { if (videos.size) status(false); }).finally(() => { pending = null; });
        },
        detach(video) {
            videos.delete(video);
            video.srcObject = null;
            if (!videos.size) feed.stop();
        },
        stop() {
            motion.stop();
            activeCameraFeeds.delete(feed);
            for (const video of videos) video.srcObject = null;
            videos.clear();
            for (const track of stream?.getTracks() ?? []) track.stop();
            stream = null;
            muted = true;
        },
    };
    cameraFeeds.set(view, feed);
    return view;
}

)JS" R"JS(function stageVideoLayer() {
    const view=scriptDispatcher(), video=scriptVideo(), node=displayNodes.get(video);
    let rect=new Rectangle(),pan=new Point(),zoom=new Point(1,1),depth=0;
    const frame=element("svg",{"pointer-events":"none",overflow:"hidden"});
    frame.append(node);
    const update=()=>{
        for (const key of ["x","y","width","height"]) frame.setAttribute(key,rect[key]*20);
        const width=rect.width*20,height=rect.height*20;
        const x=(width-width*zoom.x)*(1+pan.x)/2,y=(height-height*zoom.y)*(1+pan.y)/2;
        node.setAttribute("transform","translate("+x+" "+y+") scale("+width*zoom.x/6400+" "+height*zoom.y/4800+")");
    };
    function attach(method,source) {
        video[method](source);
        if (!source) frame.remove();
        else {stageContent.before(frame); update();}
    }
    Object.assign(view,{
        attachNetStream(value) { attach("attachNetStream",value); },
        attachCamera(value) { attach("attachCamera",value); },
        attachAVStream(value) { attach("attachAVStream",value); },
    });
    Object.defineProperties(view,{
        viewPort:{get:()=>rect.clone(),set:r=>{rect=r.clone();update();}},
        pan:{get:()=>pan.clone(),set:p=>{pan=new Point(Math.min(1,Math.max(-1,p.x)),Math.min(1,Math.max(-1,p.y)));update();}},
        zoom:{get:()=>zoom.clone(),set:p=>{zoom=new Point(Math.min(8,Math.max(1,p.x)),Math.min(8,Math.max(1,p.y)));update();}},
        videoWidth:{get:()=>video.videoWidth},videoHeight:{get:()=>video.videoHeight},
        depth:{get:()=>depth,set:v=>{depth=v|0;frame.style.zIndex=String(depth);}},
        colorSpaces:{get:()=>["BT.601","BT.709"]}
    });
    return view;
}
let stageVideoSurfaces;

function microphoneInput(value) {
    return {sampleRate:{ideal:value.rate===44?44100:value.rate*1000},
        echoCancellation:value.useEchoSuppression,noiseSuppression:!!value.noiseSuppressionLevel,
        autoGainControl:!!value.enhancedOptions?.autoGain,
        ...(value.index >= 0 && mediaDeviceIds.get("audioinput")?.[value.index] ?
            {deviceId: {exact: mediaDeviceIds.get("audioinput")[value.index]}} : {})};
}

let outputIndex=-1, deviceManager;
function audioDeviceManager() {
    return deviceManager ??= Object.defineProperties(scriptDispatcher(),{
        deviceNames:{get:()=>[...(mediaNames.get("audiooutput")??[])]},
        selectedDeviceIndex:{get:()=>outputIndex,set:index=>{
            const id=mediaDeviceIds.get("audiooutput")?.[index];
            if (id==null) throw new RangeError("Unknown output device");
            const audio=browserMedia.openAudio();
            if (!audio?.setSinkId) throw new Error("Audio output selection unavailable");
            audio.setSinkId(id).then(()=>{
                outputIndex=index|0;
                deviceManager.dispatchEvent(classHooks.event("Event","change"));
            },error=>deviceManager.dispatchEvent(classHooks.event("ErrorEvent","error",false,false,error.message)));
        }}
    });
}

function scriptMicrophone(index = -1, enhanced=false) {
    const mic = scriptDispatcher();
    let rate = 8;
    Object.defineProperties(mic, {
        index: {get: () => index},
        name: {get: () => mediaNames.get("audioinput")?.[Math.max(0, index)] ?? "Microphone"},
        rate: {get: () => rate, set: value => {
            rate = [5, 8, 11, 16, 22, 44].find(item => item >= value) ?? 44;
        }},
    });
    microphoneControls(mic,enhanced,()=>microphoneInput(mic),browserMedia.openAudio,()=>new SoundTransform(),
        (event,on)=>mic.dispatchEvent(event==="activity"?classHooks.event("ActivityEvent",event,false,false,on):
            classHooks.event("StatusEvent",event,false,false,on?"Microphone.Unmuted":"Microphone.Muted","status")));
    microphones.set(mic, index);
    return mic;
}

function scriptVideo(width = 320, height = 240) {
    let deblocking = 0;
    const view = scriptSprite("Video");
    const node = displayNodes.get(view);
    const surface = element("foreignObject", {width: Math.max(0, width) * 20, height: Math.max(0, height) * 20});
    node.append(surface);
    const cameraVideo = document.createElement("video");
    cameraVideo.autoplay = cameraVideo.muted = cameraVideo.playsInline = true;
    cameraVideo.style.cssText = "width:100%;height:100%;object-fit:fill;display:block";
    surface.style.imageRendering = "pixelated";
    let camera = null, stream = null, mounted = true, cleared = false, receiving = true, cancelClear = null;
    const currentVideo = () => stream?.video ?? (camera ? cameraVideo : null);
    const updateVisibility = () => {
        surface.style.visibility = cleared || !receiving ? "hidden" : "";
        const source = currentVideo();
        if (source && !cleared && receiving) cameraVideos.set(surface, source);
        else cameraVideos.delete(surface);
    };
    const output = (child, visible) => {
        if (surface.firstChild !== child) surface.replaceChildren(child);
        receiving = visible;
        updateVisibility();
    };
    const detach = () => {
        cancelClear?.();
        cancelClear = null;
        cleared = false;
        surface.replaceChildren();
        cameraVideos.delete(surface);
        if (camera) camera.detach(cameraVideo);
        else stream?.detach(output);
    };
    const attach = () => {
        if (!mounted) return;
        if (camera) {
            output(cameraVideo, true);
            camera.attach(cameraVideo);
        } else stream?.attach(output);
    };
    view.attachCamera = value => {
        const next = cameraFeeds.get(value);
        if (value != null && !next) throw new TypeError("Caméra ActionScript invalide.");
        if (!stream && (next ?? null) === camera) return;
        detach();
        stream = null;
        camera = next ?? null;
        attach();
    };
    view.attachAVStream = value => switchStream(value,value?.feed);
    view.attachNetStream = value => switchStream(value,browserMedia.streamFeed(value));
    const switchStream = (value,next) => {
        if (value != null && !next) throw new TypeError("Flux vidéo ActionScript invalide.");
        if (!camera && (next ?? null) === stream) return;
        detach();
        camera = null;
        stream = next ?? null;
        attach();
    };
    view.clear = () => {
        const source = currentVideo();
        cancelClear?.();
        cleared = true;
        updateVisibility();
        const reveal = () => { cancelClear = null; cleared = false; updateVisibility(); };
        if (stream) cancelClear = stream.listenForFrame(reveal);
        else if (source?.requestVideoFrameCallback) {
            const id = source.requestVideoFrameCallback(reveal);
            cancelClear = () => source.cancelVideoFrameCallback(id);
        }
    };
    Object.defineProperties(view, {
        deblocking: { get: () => deblocking, set: value => { deblocking = Math.max(0, Math.min(7, value | 0)); } },
        videoWidth: { get: () => currentVideo()?.videoWidth ?? 0 },
        videoHeight: { get: () => currentVideo()?.videoHeight ?? 0 },
        smoothing: { get: () => surface.style.imageRendering !== "pixelated",
            set: value => { surface.style.imageRendering = value ? "auto" : "pixelated"; } },
    });
    node.addEventListener("removedFromStage", () => { mounted = false; detach(); });
    node.addEventListener("addedToStage", () => { mounted = true; attach(); });
    return view;
}

function scriptButton(up, over, down, hit) {
    const view = scriptSprite("SimpleButton");
    const node = displayNodes.get(view);
    const drawing = element("g"), hitArea = element("g", { opacity: 0 });
    const states = { upState: up, overState: over, downState: down, hitTestState: hit };
    let current = "upState", enabled = true, useHandCursor = true, pressed = false, hitSource, hitCopy;
    hitArea.setAttribute("data-flash-hit", "");
    node.append(drawing, hitArea);
    const apply = () => {
        const visible = displayNodes.get(states[current] ?? states.upState);
        const target = displayNodes.get(states.hitTestState);
        drawing.replaceChildren(...(visible ? [visible] : []));
        if (target !== hitSource) {
            hitSource = target;
            hitCopy = target ? cloneDisplay(target) : null;
            hitArea.replaceChildren(...(hitCopy ? [hitCopy] : []));
        }
        drawing.style.pointerEvents = target ? "none" : "";
        node.style.pointerEvents = enabled ? "" : "none";
        hitArea.toggleAttribute("data-flash-decoration", !enabled);
        node.style.cursor = enabled && useHandCursor ? "pointer" : "";
    };
    for (const key of Object.keys(states))
        Object.defineProperty(view, key, {
            get: () => states[key] ?? null,
            set: value => { states[key] = value; apply(); },
        });
    Object.defineProperties(view, {
        enabled: { get: () => enabled, set: value => { enabled = Boolean(value); apply(); } },
        useHandCursor: { get: () => useHandCursor, set: value => { useHandCursor = Boolean(value); apply(); } },
    });
    node.setAttribute("role", "button");
    node.setAttribute("tabindex", "0");
    node.addEventListener("pointerenter", event => {
        if (view.trackAsMenu && (event.buttons & 1)) pressed = true;
        current = pressed ? "downState" : "overState"; apply();
    });
    node.addEventListener("pointerdown", event => { if (event.button===0) { pressed = true; current = "downState"; apply(); } });
    node.addEventListener("pointerup", () => { pressed = false; current = "overState"; apply(); });
    node.addEventListener("pointerleave", () => { pressed = false; current = "upState"; apply(); });
    node.addEventListener("keydown", event => {
        if (enabled && !event.repeat && (event.key === " " || event.key === "Enter")) {
            event.preventDefault();
            node.dispatchEvent(new MouseEvent("click", { bubbles: true }));
        }
    });
    apply();
    return view;
}

)JS" R"JS(function httpAddress(value, base = mainBundle?.source ?? documentUrl) {
    const original = new URL(String(value), base);
    const path = String(value).split(/[?#]/)[0];
    const route = httpRoutes[original.pathname] ?? httpRoutes[path];
    const url = route ? new URL(route, documentUrl) : original;
    if (url !== original) for (const [key, item] of original.searchParams) url.searchParams.append(key, item);
    if (url.protocol !== "http:" && url.protocol !== "https:") throw new TypeError("Adresse HTTP invalide.");
    return url;
}

const browserMedia = mediaAdapters({
    tag: tagNative,
    dispatcher: scriptDispatcher,
    tagInfo: value => tagNative(value, "NetStreamInfo"),
    emit: (view, type, detail) => {
        const observed = view.hasEventListener(type);
        view.dispatchEvent(scriptEvent(type, false, false, detail));
        if (!observed && detail?.text && (type === "ioError" || type === "securityError"))
            scriptProblem(new Error(detail.text));
    },
    resolve: httpAddress,
    rtmpEndpoint: (uri, stream, publishing = false) => {
        const key = uri.replace(/\/$/, "");
        const alias = (publishing ? rtmpPublishRoutes : rtmpRoutes).get(key) ??
            (stream === undefined ? rtmpPublishRoutes.get(key) : undefined);
        if (!alias || !/^rtmps?:\/\//i.test(uri)) return null;
        if (stream === undefined) return alias;
        if (!stream || stream.length > 512 || !stream.split("/").every(part =>
            /^[A-Za-z0-9_][A-Za-z0-9_.:-]*$/.test(part))) return null;
        const prefix = publishing ? "__flashstudio_publish/" : "__flashstudio_rtmp/";
        return new URL(prefix + alias + "/" + stream.split("/").map(encodeURIComponent).join("/"), projectUrl);
    },
    rtmpSessionEndpoint: uri => {
        const alias = rtmpSessionRoutes.get(uri);
        return alias ? new URL("__flashstudio_rtmp_session/" + alias, projectUrl) : null;
    },
    webmEndpoint: new URL("__flashstudio_webm", projectUrl),
    legacyEndpoint: new URL("__flashstudio_flv", projectUrl),
    cameraSettings: value => cameraFeeds.has(value) && {
        width: {ideal: value.width}, height: {ideal: value.height}, frameRate: {ideal: value.fps},
    },
    microphoneSettings: value => microphones.has(value) && microphoneInput(value),
    capture: (video, audio) => {
        if (!navigator.mediaDevices?.getUserMedia) throw new Error("Capture audio/vidéo indisponible.");
        return navigator.mediaDevices.getUserMedia({video, audio});
    },
    socketEndpoint: (host, port) => {
        const name = String(host ?? "").trim();
        const key = name.toLowerCase() + ":" + Number(port);
        const value = Object.hasOwn(sockets, key) ? sockets[key] : /^(ws|wss):\/\//i.test(name) ? name : null;
        if (!value) return null;
        const url = new URL(value, location.href);
        if (url.protocol === "http:") url.protocol = "ws:";
        if (url.protocol === "https:") url.protocol = "wss:";
        if (url.protocol !== "ws:" && url.protocol !== "wss:") throw new TypeError("Adresse WebSocket invalide.");
        return url;
    },
    problem: scriptProblem,
});

const applicationMemories = new WeakMap();
function memoryOf(domain) {
    let memory = applicationMemories.get(domain);
    if (!memory) applicationMemories.set(domain, memory = createDomainMemory());
    return memory;
}

function applicationDomain(parent = null) {
    const libraries = [];
    const domain = {
        parentDomain: parent,
        get domainMemory() { return memoryOf(domain).active; },
        set domainMemory(value) { memoryOf(domain).active = value; },
        install(library) { if (!libraries.includes(library)) libraries.push(library); },
        getQualifiedDefinitionNames() {
            const names = new Set(libraries.flatMap(library => library.definitionNames()));
            return typedVector("String", Array.from(names, name => name.replace(/\.([^.]+)$/, "::$1")), false);
        },
        hasDefinition(name) {
            const key = String(name).replace("::", ".");
            return libraries.some(library => library.has(key)) || Boolean(parent ? parent.hasDefinition(key) : platformHasDefinition(key));
        },
        getDefinition(name) {
            const key = String(name).replace("::", ".");
            const library = libraries.find(item => item.has(key));
            if (library) return loadedDefinition(library, key);
            if (parent) return parent.getDefinition(key);
            if (platformHasDefinition(key)) return platformDefinition(key);
            throw new ReferenceError("Définition ActionScript introuvable : " + name);
        },
    };
    displayTypes.set(domain, "ApplicationDomain");
    return domain;
}

)JS" R"JS(function movieRoute(url, bundle) {
    if (catalog && url.origin === documentUrl.origin) {
        const projectPath = value => decodeURIComponent(value.startsWith(projectUrl.pathname) ?
            "/" + value.slice(projectUrl.pathname.length) : value);
        const path = projectPath(url.pathname);
        const source = projectPath(bundle.source.pathname);
        const route = Object.hasOwn(movieRoutes, source) ? movieRoutes[source] : null;
        const requested = route && Object.hasOwn(route, path) ? route[path] : path;
        return catalog[requested] ?? catalog[requested.toLowerCase()];
    }
}

function moviePage(raw, url, bundle, route = movieRoute(url, bundle)) {
    if (route) return new URL(route.bundle.slice(1), projectUrl);
    const path = raw.split(/[?#]/)[0];
    const local = Object.entries(bundle.scene.dependencies).find(([source]) => source.split(/[?#]/)[0] === path);
    return local ? new URL(local[1], bundle.page) : null;
}

function movieAddress(value, bundle) {
    const url = httpAddress(value, bundle.source);
    const route = movieRoute(url, bundle);
    if (route) {
        const page = new URL(route.html.slice(1), projectUrl);
        page.search = url.search;
        page.hash = url.hash;
        return page;
    }
    return url;
}

async function fetchMovieBytes(origin, signal) {
    try {
        const reply = await fetch(new URL("__flashstudio_source" + origin.pathname, projectUrl), { signal });
        if (reply.ok) return new Uint8Array(await reply.arrayBuffer());
        if (!requireOriginalMovies && [404, 410, 502, 503, 504].includes(reply.status)) return null;
        throw new Error("SWF d’origine indisponible (" + reply.status + ") : " + origin.pathname);
    } catch (error) {
        if (!requireOriginalMovies && !signal?.aborted && error instanceof TypeError) return null;
        throw error;
    }
}

async function readMovieSource(scene, page, signal, early) {
    if (!originalMovies || !scene.workspace?.source || scene.recoveredSource) return null;
    const origin = new URL(scene.workspace.source, page);
    if (origin.origin !== projectUrl.origin) return null;
    let bytes;
    if (early?.origin.href === origin.href) {
        const result = await early.result;
        if (result.error) throw result.error;
        bytes = result.bytes;
    } else bytes = await fetchMovieBytes(origin, signal);
    if (!bytes) return null;
    if (bytes.length !== scene.byteSize || bytes[0] !== 70 || bytes[1] !== 87 || bytes[2] !== 83 || bytes[3] !== scene.swfVersion)
        throw new Error("Le SWF d’origine diffère du film converti : " + origin.pathname);
    if (scene.workspace.sha256 && globalThis.crypto?.subtle) {
        const hash = new Uint8Array(await crypto.subtle.digest("SHA-256", bytes));
        const digest = Array.from(hash, byte => byte.toString(16).padStart(2, "0")).join("");
        if (digest !== scene.workspace.sha256)
            throw new Error("Le SWF d’origine a changé depuis l’export : " + origin.pathname);
    }
    return bytes;
}

function movieReference(page, url, scene, original) {
    const bytes = new ByteArray(original ?? Uint8Array.of(70, 87, 83, scene.swfVersion), Boolean(original));
    movieBytes.set(bytes, { page, url, original, entry:scene.clips[0]?.type });
    return bytes;
}

function movieExtension(url, extension) {
    const file = new URL(url);
    file.pathname = file.pathname.replace(/\.html$/i, extension);
    file.search = file.hash = "";
    return file;
}

async function loadMovieFiles(page, route = wasmRoutes.get(page.href)) {
    if (wasmRuntime) {
        if (!route) throw new Error("Film WebAssembly absent du catalogue : " + page.pathname);
        const loaded = await (await wasmRuntime).loadWasmMovie(movieExtension(route.html, ".wasm"));
        if (loaded.scene.mediaDevices) prepareMediaDevices();
        if (loaded.scene.workspace) loaded.scene.workspace.source = route.source;
        return loaded;
    }
    const [response, {definitions}, {actions}] = await Promise.all([
        fetch(new URL("scene.json", page)),
        import(new URL("classes.js", page).href),
        import(new URL("actions.js", page).href),
    ]);
    if (!response.ok) throw new Error("Scène HTML5 indisponible : " + page.pathname + " · HTTP " + response.status);
    const scene = await response.json();
    if (scene.mediaDevices) prepareMediaDevices();
    return {scene, definitions, actions,
        size: Number(response.headers.get("content-length")) || 0, status: response.status};
}

function bitmapRenderer(type) {
    const usesBitmap = entry => entry?.call && /"BitmapData"|\["draw"\]|\["drawWithQuality"\]/.test(entry.call.toString());
    return type && (usesBitmap(type.construct) || usesBitmap(type.initialize) ||
        Object.values(type.methods).some(usesBitmap) || Object.values(type.statics).some(usesBitmap));
}

function timelineAssetUrls(scene, page, roots, visited = new Set(), frameLimit = Infinity) {
    const urls = new Set();
    const visit = id => {
        if (visited.has(id)) return;
        visited.add(id);
        const asset = scene.assets[id];
        if (asset?.url && !asset.paths && !asset.solidPath) urls.add(new URL(asset.url, page).href);
        const frames = scene.clips[id]?.frames ?? [];
        for (let i = 0; i < Math.min(frameLimit, frames.length); ++i)
            for (const row of frames[i][0]) visit(timelineAsset(row, scene));
        for (const state of scene.buttons[id]?.states ?? []) for (const row of state) visit(timelineAsset(row, scene));
    };
    for (const id of roots) visit(id);
    return urls;
}

function decodeRaster(image) {
    let ready = rasterDecodes.get(image);
    if (!ready) {
        ready = image.decode();
        rasterDecodes.set(image, ready);
    }
    return ready;
}

function preloadVisuals(scene, definitions, page, lazy = false) {
    const urls = lazy ? new Set() : timelineAssetUrls(scene, page, [0], new Set(), 1);
    const realms = new Map();
    const renders = name => {
        if (!realms.has(name)) {
            realms.set(name, false);
            const type = definitions[name];
            if (type) realms.set(name, bitmapRenderer(type) || renders(type.base));
        }
        return realms.get(name);
    };
    const roots = Object.entries(scene.clips).filter(([, clip]) => clip.type && renders(clip.type)).map(([id]) => Number(id));
    timelineAssetUrls(scene, page, roots).forEach(url => urls.add(url));
    return Promise.all(Array.from(urls, url => decodeRaster(rasterImage(url)).catch(() => {})));
}

async function preloadLinkedPixels(scene, page) {
    const loaded = new Map();
    const linked = new Set(Object.values(scene.legacySymbols ?? {}));
    await Promise.all(Object.entries(scene.assets).filter(([id, asset]) => (asset.type || linked.has(Number(id))) && asset.url).map(async ([id, asset]) => {
        const image = rasterImage(new URL(asset.url, page).href);
        try { await decodeRaster(image); loaded.set(Number(id), image); }
        catch { /* The usual blank BitmapData is available if the asset is missing. */ }
    }));
    if (loaded.size) linkedPixels.set(scene, loaded);
}

async function preloadLinkedBytes(scene, page) {
    const records = Object.entries(scene.binary ?? {});
    if (!records.length) return;
    const loaded = new Map();
    await Promise.all(records.map(async ([id, asset]) => {
        try {
            const reply = await fetch(new URL(asset.url, page));
            if (reply.ok) loaded.set(Number(id), new Uint8Array(await reply.arrayBuffer()));
        } catch { /* Report the missing data if the linked class is constructed. */ }
    }));
    linkedBytes.set(scene, loaded);
}

)JS" R"JS(function trimMovieRequests() {
    while (cachedMovieBytes > movieByteBudget || movieRequests.size > 32) {
        const [url, request] = movieRequests.entries().next().value;
        cachedMovieBytes -= cachedMovieSizes.get(request) ?? 0;
        movieRequests.delete(url);
    }
}

function loadMovieAssets(page, address, original, sourcePath) {
    if (page.origin !== documentUrl.origin) throw new Error("Le projet lié doit être sur la même origine.");
    let pending = movieRequests.get(page.href);
    if (pending) {
        movieRequests.delete(page.href);
        movieRequests.set(page.href, pending);
    } else pending = pendingMovies.get(page.href);
    if (!pending) {
        let early;
        if (!original && originalMovies && sourcePath) {
            const origin = new URL(sourcePath.slice(1), projectUrl);
            const result = fetchMovieBytes(origin).then(bytes => ({ bytes }), error => ({ error }));
            early = { origin, result };
        }
        pending = loadMovieFiles(page).then(async files => {
            const {scene, definitions, actions} = files;
            const lazy = lazyAssetPaths.some(prefix => address.pathname.startsWith(prefix));
            const source = original ?? readMovieSource(scene, page, undefined, early);
            const pixels = Promise.all([preloadLinkedPixels(scene, page), preloadLinkedBytes(scene, page), loadFonts(scene, page)]);
            let visuals;
            if (actions.length || Object.values(scene.clips).some(clip => clip.legacyInitialize))
                visuals = Promise.all([pixels, ...Object.values(scene.assets).filter(asset => asset.url && !asset.paths && !asset.solidPath).map(asset =>
                    decodeRaster(rasterImage(new URL(asset.url, page).href)).catch(() => {}))]);
            else visuals = Promise.all([pixels, preloadVisuals(scene, definitions, page, lazy)]);
            const [bytes] = await Promise.all([source, visuals]);
            return { ...files, bytes, domains: new WeakMap(), lazy };
        });
        pendingMovies.set(page.href, pending);
        pending.then(assets => {
            pendingMovies.delete(page.href);
            let size = assets.size + (assets.bytes?.byteLength ?? 0);
            for (const bytes of linkedBytes.get(assets.scene)?.values() ?? []) size += bytes.byteLength;
            if (size > movieByteBudget) return;
            movieRequests.set(page.href, pending);
            cachedMovieSizes.set(pending, size);
            cachedMovieBytes += size;
            trimMovieRequests();
        }, () => { pendingMovies.delete(page.href); });
    }
    return pending;
}

async function loadMovie(page, address, domain, original, sourcePath) {
    const assets = await loadMovieAssets(page, address, original, sourcePath);
    let bundle = assets.domains.get(domain);
    if (!bundle) {
        bundle = makeBundle(assets.scene, assets.actions, assets.definitions, page, address, assets.wasm);
        bundle.domain = domain;
        if (assets.lazy) bundle.primedClips = new Set();
        assets.domains.set(domain, bundle);
        domain.install(bundle.classes);
    }
    return { bundle, bytes: original ?? assets.bytes };
}

async function linkedMovieReference(page, url, signal) {
    if (wasmRuntime) {
        const {scene, bytes, status} = await loadMovieAssets(page, url);
        return { scene, status, bytes: movieReference(page, url, scene, bytes) };
    }
    const response = await fetch(new URL("scene.json", page), {signal});
    if (!response.ok) throw new Error("HTTP " + response.status + " · " + url);
    const scene = await response.json();
    return { scene, status: response.status,
        bytes: movieReference(page, url, scene, await readMovieSource(scene, page, signal)) };
}

const loaderMetadata = new WeakMap(), libraryInfo = new WeakMap(), definitionInfo = new WeakMap();
function loadedDefinition(library, key) {
    const definition = library.definition(key), info = libraryInfo.get(library)?.deref();
    if (info && typeof definition === "function") definitionInfo.set(definition, info);
    return definition;
}
function uncaughtErrorEvents() { return tagNative(scriptDispatcher(), "UncaughtErrorEvents"); }
function scriptLoaderInfo(loader, address, parameters = {}) {
    const info = tagNative(Object.assign(scriptDispatcher(), { bytes: null, bytesLoaded: 0, bytesTotal: 0,
        loaderURL: address, url: address, parameters, applicationDomain: null, content: null }), "LoaderInfo");
    const state = {media: null, sharedEvents: null, uncaughtErrors: null};
    loaderMetadata.set(info, state);
    const loaded = key => {
        const value = state.media?.[key];
        if (value === undefined) throw new Error("Information de chargement indisponible : " + key);
        return value;
    };
    const sameOrigin = () => info.url && new URL(info.url, address).origin === new URL(address).origin;
    const bridge = key => ({get: () => state[key] ?? null, set(value) {
        if (!loader || !sameOrigin()) throw new as3Errors.SecurityError("Passerelle de chargement inaccessible.", 3206);
        state[key] = value;
    }});
    return Object.defineProperties(info, {
        loader: {get: () => loader},
        childSandboxBridge: bridge("child"), parentSandboxBridge: bridge("parent"),
        isURLInaccessible: {get: () => Boolean(info.url && !sameOrigin())},
        width: {get: () => loaded("width")}, height: {get: () => loaded("height")},
        contentType: {get: () => state.media?.type ?? null},
        frameRate: {get: () => loaded("frameRate")}, swfVersion: {get: () => loaded("swfVersion")},
        actionScriptVersion: {get: () => loaded("actionScriptVersion")},
        sameDomain: {get: () => Boolean(sameOrigin())},
        childAllowsParent: {get: () => Boolean(sameOrigin() || state.childAccess?.allows(address))},
        parentAllowsChild: {get: () => Boolean(sameOrigin() || state.parentAccess?.allows(info.url))},
        uncaughtErrorEvents: {get: () => state.uncaughtErrors ??= uncaughtErrorEvents()},
        sharedEvents: {get: () => state.sharedEvents ??= scriptDispatcher()},
    });
}

function swfLoaderMetadata(scene) {
    return {type: "application/x-shockwave-flash", width: scene.viewBox[2] / 20, height: scene.viewBox[3] / 20,
        frameRate: scene.fps, swfVersion: scene.swfVersion, actionScriptVersion: scene.actionScriptVersion};
}

function imageMime(bytes, contentType) {
    if (bytes[0] === 255 && bytes[1] === 216) return "image/jpeg";
    if (bytes[0] === 137 && bytes[1] === 80 && bytes[2] === 78 && bytes[3] === 71) return "image/png";
    if (bytes[0] === 71 && bytes[1] === 73 && bytes[2] === 70) return "image/gif";
    return contentType || null;
}

function scriptLoader(owner = mainBundle) {
    const view = scriptSprite("Loader"), node = displayNodes.get(view);
    const screen = element("g");
    const info = scriptLoaderInfo(view, owner?.source.href ?? location.href);
    const state = loaderMetadata.get(info);
    state.parentAccess = owner?.permissions;
    info.url = "";
    node.append(screen);
    let pending, clip;
    let uncaughtErrors;
    Object.defineProperties(view, {
        contentLoaderInfo: {value: info, enumerable: true},
        content: {get: () => info.content},
        uncaughtErrorEvents: {get: () => uncaughtErrors ??= uncaughtErrorEvents()},
    });
    const event = (type, fields) => info.dispatchEvent(scriptEvent(type, false, false, fields));
    const reset = () => {
        pending?.abort();
        pending = null;
        if (clip) {
            clip.detach();
            untrackScriptedNode(clip.node);
            clip = null;
        }
        screen.replaceChildren();
        state.child = state.parent = state.media = state.childAccess = null;
        Object.assign(info, { bytes: null, bytesLoaded: 0, bytesTotal: 0, content: null, applicationDomain: null });
    };
    const loadImage = (url, signal, policy) => new Promise((resolve, reject) => {
        const image = new Image();
        image.decoding = policy === "onLoad" ? "sync" : "async";
        image.onload = () => resolve(image);
        image.onerror = () => reject(new Error("Image introuvable : " + url));
        signal.addEventListener("abort", () => { image.onload = image.onerror = null; image.src = ""; reject(new DOMException("Chargement annulé.", "AbortError")); }, { once: true });
        image.src = url;
    });
    view.close = () => { pending?.abort(); pending = null; };
    view.unload = () => { reset(); event("unload"); };
    view.unloadAndStop = view.unload;
    const start = () => {
        if (!clip || !node.isConnected) return;
        clip.start();
        clip.syncStream();
    };
    node.addEventListener("addedToStage", start);
    node.addEventListener("removedFromStage", () => clip?.detach());
    const load = async (request, context, binary) => {
        reset();
        const current = new AbortController();
        pending = current;
        try {
            const raw = String(request?.url ?? request ?? "");
            const registered = binary && movieBytes.get(binary);
            const [url, options] = registered ? [registered.url, {}] :
                browserMedia.requestOptions(request, value => httpAddress(value, owner.source));
            info.url = url.href;
            const route = !binary && movieRoute(url, owner);
            const page = registered?.page ?? (!binary && moviePage(raw, url, owner, route ?? null));
            event("open");
            if (page) {
                if (context?.allowCodeImport === false)
                    throw new as3Errors.SecurityError("Import de code désactivé dans ce contexte.");
                const domain = context?.applicationDomain ?? applicationDomain(mainDomain);
                const { bundle, bytes } = await loadMovie(page, url, domain, registered?.original, route?.source);
                if (pending !== current) return;
                info.applicationDomain = domain;
                if (bundle.scene.actionScriptVersion === 2 && nativeSymbols.Security.disableAVM1Loading)
                    throw new as3Errors.SecurityError("Chargement AVM1 désactivé.");
                info.parameters = Object.assign(Object.create(null), Object.fromEntries(url.searchParams), context?.parameters);
                state.childAccess = bundle.permissions;
                libraryInfo.set(bundle.classes, new WeakRef(info));
                state.media = swfLoaderMetadata(bundle.scene);
                info.bytes = movieReference(page, url, bundle.scene, bytes);
                info.bytesLoaded = info.bytesTotal = bundle.scene.byteSize;
                const display = element("g");
                const layer = { row: [0, 0, [1, 0, 0, 1, 0, 0], 1, "", 0, true],
                    node: display, overrides: Object.create(null) };
                clip = new Clip(0, display, [], null, layer, true, bundle);
                clip.info = info;
                authoredClips.set(display, clip);
                trackScriptedNode(display);
                displayParents.set(display, () => view);
                info.content = clip.view;
                if (bundle.scene.actionScriptVersion === 2) {
                    Object.assign(clip.view, legacy.movieBridge(clip));
                    displayTypes.set(clip.view, "AVM1Movie");
                }
                clip.seek(1, false);
                screen.append(display);
                clip.initializeTree();
                start();
            } else {
                const bytes = binary?.bytes();
                const isSwf = bytes ? [67, 70, 90].includes(bytes[0]) && bytes[1] === 87 && bytes[2] === 83 :
                    /\.swf$/i.test(url.pathname);
                if (isSwf)
                    throw new Error("Projet SWF lié introuvable : " + raw);
                let blob, store;
                if (bytes) blob = new Blob([bytes]);
                else {
                    const cache = owner === mainBundle && legacyBrowser?.cache;
                    const entry = cache && await cache.fetch(url,options,current.signal);
                    const response = entry ? entry.response : await fetch(url, { ...options, signal: current.signal });
                    store = entry?.store;
                    if (pending !== current) return;
                    info.url = response.url || url.href;
                    recordResponseUrl(request, response);
                    event("httpStatus", httpStatusFields(response));
                    if (!response.ok) throw new Error("HTTP " + response.status + " · " + url);
                    blob = await response.blob();
                }
                const objectUrl = URL.createObjectURL(blob);
                try {
                    const [image, imageBytes] = await Promise.all([loadImage(objectUrl, current.signal, context?.imageDecodingPolicy), bytes ?? blob.arrayBuffer()]);
                    if (pending !== current) return;
                    const pixels = new BitmapData(image.naturalWidth, image.naturalHeight, true, 0, image);
                    // The decoded image is now in the canvas. Its blob URL is temporary.
                    pixels.linkedUrl = "";
                    const content = scriptBitmap(pixels), contentNode = displayNodes.get(content);
                    displayParents.set(contentNode, () => view);
                    Object.defineProperty(content, "loaderInfo", {value: info});
                    screen.append(contentNode);
                    info.content = content;
                    const stored = imageBytes instanceof Uint8Array ? imageBytes : new Uint8Array(imageBytes);
                    info.bytes = new ByteArray(stored, true);
                    info.bytesLoaded = info.bytesTotal = blob.size;
                    state.media = {type: imageMime(stored, blob.type), width: image.naturalWidth, height: image.naturalHeight};
                    if (store) await store(blob);
                } finally { URL.revokeObjectURL(objectUrl); }
            }
            if (pending === current && context?.requestedContentParent) context.requestedContentParent.addChild(view);
            if (pending === current) {
                event("progress", { bytesLoaded: info.bytesLoaded, bytesTotal: info.bytesTotal });
                event("init");
                event("complete");
            }
        } catch (error) {
            if (pending === current && error.name !== "AbortError") event("ioError", { text: error.message });
        } finally { if (pending === current) pending = null; }
    };
    view.load = (request, context) => load(request, context);
    view.loadBytes = (bytes, context) => load("", context, bytes);
    return view;
}

function loadInlineImage(parent, src, width, height, owner = mainBundle) {
    let url;
    try { url = new URL(src, owner.source); } catch { return null; }
    if (!["http:", "https:"].includes(url.protocol)) return null;
    const loader = nativeObject("Loader"), box = element("svg");
    const size = (w, h) => {
        box.setAttribute("width", width || w);
        box.setAttribute("height", height || h);
        box.setAttribute("viewBox", "0 0 " + w * 20 + " " + h * 20);
    };
    size(width || 1, height || 1);
    box.append(displayNodes.get(loader));
    parent.append(box);
    const info = loader.contentLoaderInfo;
    info.addEventListener("complete", () => size(info.width, info.height));
    loader.load(new URLRequest(url.href));
    return loader;
}

function nativeObject(name, ...args) {
    name = vendorAliases.get(name) ?? name;
    const view = makeNativeObject(name, ...args);
    if (typeof view === "object" && view !== null) {
        displayTypes.set(view, name);
        instrumentation.allocation?.(view, classHooks.nativeClass(name), name,
            name === "ByteArray" ? view.length : name === "BitmapData" ? view.width * view.height * 4 : 0);
        if (name.endsWith("Filter") && typeof view.clone !== "function")
            Object.defineProperty(view, "clone", { value: () => Object.assign(nativeObject(name), view) });
    }
    return view;
}

function makeNativeObject(name, ...args) {
    if (Object.hasOwn(services.types, name)) return new services.types[name](...args);
    if (Object.hasOwn(globalizationClasses, name)) return new globalizationClasses[name](...args);
    if (Object.hasOwn(flashText.classes, name)) return new flashText.classes[name](...args);
    switch (name) {
    case "Sprite": case "MovieClip": case "Shape": return scriptSprite(name);
    case "AVM1Movie": throw new as3Errors.ArgumentError("Film AVM1 non constructible.", 2012);
    case "FrameLabel": return frameLabel(args[0] == null ? null : String(args[0]), args[1] | 0);
    case "Scene": return timelineScene(args[0] ?? "", args[1] ?? [], args[2] | 0);
    case "GraphicsPath": return new GraphicsPath(...args);
    case "GraphicsTrianglePath": {
        const [vertices = null, indices = null, uvtData = null, culling = "none"] = args;
        let faces = triangleCulling(culling);
        return {vertices, indices, uvtData,
            get culling() { return faces; },
            set culling(value) { faces = triangleCulling(value); },
        };
    }
    case "GraphicsSolidFill": return { color: (args[0] ?? 0) >>> 0, alpha: Number(args[1] ?? 1) };
    case "GraphicsEndFill": return {};
    case "Shader": return new shaders.Shader(...args);
    case "ShaderInput": return new shaders.ShaderInput();
    case "ShaderParameter": return new shaders.ShaderParameter();
    case "ShaderData": return shaders.parse(args[0]);
    case "ShaderJob": return shaders.job(...args);
    case "GraphicsShaderFill": return {shader: args[0] ?? null, matrix: args[1] ?? null};
    case "GraphicsGradientFill": return graphicsGradientFill(...args);
    case "GraphicsStroke": return graphicsStroke(...args);
    case "GraphicsBitmapFill": {
        const [bitmapData = null, matrix = null, repeat = true, smooth = false] = args;
        return {bitmapData, matrix, repeat: Boolean(repeat), smooth: Boolean(smooth)};
    }
    case "SimpleButton": return scriptButton(...args);
    case "MouseCursorData": return new MouseCursorData();
    case "AccessibilityProperties": return new AccessibilityProperties();
    case "AccessibilityImplementation": return new AccessibilityImplementation();
    case "GameInput": return scriptGameInput();
    case "GameInputDevice": case "GameInputControl": throw new as3Errors.ArgumentError("Objet de manette non constructible.", 2012);
    case "ContextMenu": return scriptContextMenu();
    case "ContextMenuBuiltInItems": return contextMenuFlags(name, menuBuiltInFlags, true);
    case "ContextMenuClipboardItems": return contextMenuFlags(name, menuClipboardFlags, "selectAll");
    case "ContextMenuItem": return scriptContextMenuItem(...args);
    case "AVSource":
    case "AVSegmentedSource":
    case "AVStream": {
        const options={address:value=>String(httpAddress(value)),
            emit:(target,type,event,...details)=>target.dispatchEvent(classHooks.event(type,event,false,false,...details)),
            stateValue:state=>nativeObject("AVPlayState",state)};
        const view=scriptDispatcher();
        if (name==="AVStream") return avStream(view,args[0],options);
        if (name==="AVSource") {
            const streams=new Set();
            return Object.assign(view,{streams,periods:[],dispose(){for(const stream of streams) stream.dispose();}});
        }
        return segmentedSource(view,options);
    }
    case "AVURLLoader":
    case "AVURLStream": {
        const loader=name==="AVURLStream"?browserMedia.urlStream(httpAddress):browserMedia.urlLoader(null,httpAddress);
        Object.defineProperty(loader,"cookieHeader",{set:value=>{loader.includeCredentials=!!value;}});
        if (name==="AVURLLoader") {
            const stream=loader.stream=nativeObject("AVURLStream");
            loader.close=()=>stream.close();
            loader.load=request=>{
                loader.data=null;
                loader.bytesLoaded=loader.bytesTotal=0;
                stream.includeCredentials=loader.includeCredentials;
                return stream.load(request);
            };
            for(const type of ["open","progress","httpStatus","ioError","complete"]) stream.addEventListener(type,event=>{
                if (type==="progress") { loader.bytesLoaded=event.bytesLoaded;loader.bytesTotal=event.bytesTotal; }
                if (type==="complete") {
                    const bytes=new ByteArray();
                    stream.readBytes(bytes);
                    if (loader.dataFormat==="binary") loader.data=bytes;
                    else {
                        const text=bytes.readUTFBytes(bytes.length);
                        loader.data=loader.dataFormat==="variables"?nativeObject("URLVariables",text):text;
                    }
                }
                loader.dispatchEvent(event.clone());
            });
        }
        if(args[0]) loader.load(args[0]);
        return loader;
    }
    case "AVPlayState": {
        const state = args[0] | 0;
        return {get state() { return state; }};
    }
    case "Video": return scriptVideo(...args);
    case "Camera": return scriptCamera(...args);
    case "StageVideo": return stageVideoLayer();
    case "AudioDeviceManager": return audioDeviceManager();
    case "Microphone": return scriptMicrophone(...args);
    case "TextField": {
        const field = createTextField({}, (type, detail) => node.dispatchEvent(scriptEvent(type, true, false, detail)),
            undefined, (...bounds) => new Rectangle(...bounds), loadInlineImage);
        const view = scriptSprite("TextField", field.offsetX);
        const node = displayNodes.get(view);
        node.append(field.node);
        for (const [key, property] of Object.entries(Object.getOwnPropertyDescriptors(field))) {
            if (key === "node" || key === "offsetX") continue;
            if (key === "type" || key === "displayAsPassword") {
                const set = property.set;
                property.set = value => { set(value); refreshAccessibleView(node); };
            }
            Object.defineProperty(view, key, property);
        }
        return view;
    }
    case "TextFormat": return new TextFormat(...args);
    case "TextExtent": {
        const [width, height, textFieldWidth, textFieldHeight, ascent, descent] = args.map(Number);
        return {width, height, textFieldWidth, textFieldHeight, ascent, descent};
    }
    case "CSMSettings": return {fontSize: Number(args[0]), insideCutoff: Number(args[1]), outsideCutoff: Number(args[2])};
    case "CompositionAttributeRange": return {relativeStart: args[0] | 0, relativeEnd: args[1] | 0,
        selected: Boolean(args[2]), converted: Boolean(args[3])};
    case "JPEGXREncoderOptions": {
        const [quantization = 20, colorSpace = "auto", trimFlexBits = 0] = args;
        return {quantization: quantization >>> 0, colorSpace, trimFlexBits: trimFlexBits >>> 0};
    }
    case "TextRun": return new TextRun(...args);
    case "TextLineMetrics": return new TextLineMetrics(...args);
    case "TextSnapshot": case "StaticText": throw new as3Errors.ArgumentError("Texte statique non constructible.", 2012);
    case "StyleSheet": return new StyleSheet();
    case "BitmapData": return new BitmapData(...args);
    case "Bitmap": return scriptBitmap(...args);
    case "GlowFilter": return glowFilter(...args);
    case "BlurFilter": {
        const [blurX = 4, blurY = 4, quality = 1] = args;
        return { blurX, blurY, quality };
    }
    case "DropShadowFilter": return dropShadowFilter(...args);
    case "BevelFilter": return bevelFilter(...args);
    case "GradientGlowFilter": case "GradientBevelFilter": return gradientBitmapFilter(name, ...args);
    case "ConvolutionFilter": return convolutionFilter(...args);
    case "ShaderFilter": return shaderFilter(...args);
    case "ColorMatrixFilter": {
        const identity = [1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0];
        let matrix;
        const view = {
            get matrix() { return matrix.slice(); },
            set matrix(values) {
                if (values != null && !Array.isArray(values)) throw new TypeError("Matrice de couleurs invalide.");
                matrix = identity.map((value, index) => Number(values?.[index] ?? value) || 0);
            },
            clone() { return nativeObject(name, matrix); },
        };
        view.matrix = args[0];
        return view;
    }
    case "DisplacementMapFilter": return displacementFilter(...args);
    case "ColorTransform": return new ColorTransform(...args);
    case "Matrix": return new Matrix(...args);
    case "Matrix3D": return new Matrix3D(...args);
    case "Vector3D": return new Vector3D(...args);
    case "PerspectiveProjection": return new PerspectiveProjection();
    case "Font": {
        const face = args[0];
        return {
            get fontName() { return face?.fontName ?? null; },
            get fontStyle() { return face?.fontStyle ?? null; },
            get fontType() { return face?.fontType ?? null; },
            hasGlyphs(value) { return embeddedFontHasGlyphs(face, value); }
        };
    }
    case "ByteArray": return new ByteArray();
    case "Dictionary": return scriptDictionary(Boolean(args[0]));
    case "FileReference": return browserMedia.fileReference();
    case "FileFilter": return { description: args[0], extension: args[1], macType: args[2] ?? null };
    case "JPEGEncoderOptions": {
        let quality = args.length ? args[0] >>> 0 : 80;
        return {get quality() { return quality; }, set quality(value) { quality = value >>> 0; }};
    }
    case "PNGEncoderOptions": {
        let fast = Boolean(args[0]);
        return {get fastCompression() { return fast; }, set fastCompression(value) { fast = Boolean(value); }};
    }
    case "URLRequest": return new URLRequest(...args);
    case "URLRequestHeader": return new URLRequestHeader(...args);
    case "URLVariables": return new URLVariables(...args);
    case "URLLoader": return browserMedia.urlLoader(...args);
    case "URLStream": return browserMedia.urlStream(httpAddress);
    case "NetConnection": return browserMedia.netConnection();
    case "Responder": return browserMedia.responder(...args);
    case "NetStream": return browserMedia.netStream(...args);
    case "NetStreamInfo": return browserMedia.netStreamInfo();
    case "NetStreamPlayOptions": return Object.assign(scriptDispatcher(),
        {len: -1, offset: -1, oldStreamName: null, start: -2, streamName: null, transition: null});
    case "Socket": case "XMLSocket": {
        const view = browserMedia.socket(name === "XMLSocket");
        if (args[0]) view.connect(...args);
        return view;
    }
    case "LocalConnection": return browserMedia.localConnection();
    case "Sound": return browserMedia.sound(...args);
    case "SoundTransform": return new SoundTransform(...args);
    case "VideoStreamSettings": return new VideoStreamSettings();
    case "H264VideoStreamSettings": return new H264VideoStreamSettings();
    case "NetMonitor": return {listStreams: browserMedia.listStreams};
    case "SoundLoaderContext": return { bufferTime: args[0] ?? 1000, checkPolicyFile: Boolean(args[1]) };
    case "AVLoader": case "Loader": return scriptLoader();
    case "ApplicationDomain": return applicationDomain(args[0] ?? mainDomain);
    case "LoaderContext": return { checkPolicyFile: Boolean(args[0]), applicationDomain: args[1], securityDomain: args[2] };
    case "XML": case "XMLList": return scriptXml(args[0], name);
    case "XMLNode": return new XMLNode(...args);
    case "XMLDocument": return new XMLDocument(...args);
    case "QName": return new QName(...args);
    case "Namespace": return new Namespace(...args);
    case "IOError": return new IOError(...args);
    case "EOFError": return new EOFError(...args);
    case "Timer": return scriptTimer(...args);
    case "Point": return new Point(...args);
    case "Rectangle": return new Rectangle(...args);
    case "EventDispatcher": return scriptDispatcher(args[0]);
    default: throw new Error("Construction Flash à porter : " + name);
    }
}

)JS" R"JS(const localObjects = new Map(), remoteObjects = new Map(), scopedSharedObjectTypes = new WeakMap();
let defaultSharedObjectEncoding = 3;

function sharedEncoding(value) {
    value = Number(value) >>> 0;
    if (value !== 0 && value !== 3) throw new as3Errors.ArgumentError("Encodage SharedObject invalide.");
    return value;
}

function sharedObjectPayload(name, data, encoding) {
    const bytes = encodeSharedObject(name, data, encoding);
    const segments = [];
    for (let at = 0; at < bytes.length; at += 0x4000)
        segments.push(String.fromCharCode(...bytes.subarray(at, at + 0x4000)));
    return "sol:" + btoa(segments.join(""));
}

function readLocalSharedObject(key, name) {
    if (key == null) return null;
    try {
        const value = localStorage.getItem(key);
        if (value == null) return null;
        if (value.startsWith("sol:")) {
            const decoded = decodeSharedObject(Uint8Array.from(atob(value.slice(4)), byte => byte.charCodeAt(0)));
            if (decoded.name === name) return {...decoded, payload: value};
        } else {
            // Earlier HTML5 exports stored the same local keys as JSON.
            const data = Object.fromEntries(Object.entries(JSON.parse(value)));
            return {data, encoding: defaultSharedObjectEncoding};
        }
    } catch { /* An unreadable or inaccessible slot starts with an empty object. */ }
    return null;
}

function makeLocalSharedObject(key, name) {
    const loaded = readLocalSharedObject(key, name);
    const data = loaded?.data ?? {};
    let encoding = loaded?.encoding ?? defaultSharedObjectEncoding;
    let saved = loaded?.payload ?? (loaded ? sharedObjectPayload(name, data, encoding) : null);
    let dirty = false;
    function save(force) {
        if (!Object.keys(data).length && saved == null && !dirty) return "flushed";
        const body = sharedObjectPayload(name, data, encoding);
        if (!force && !dirty && body === saved) return "flushed";
        try { localStorage.setItem(key, body); }
        catch { return "pending"; }
        saved = body;
        dirty = false;
        return "flushed";
    }
    const view = Object.assign(scriptDispatcher(), {
        clear() {
            for (const property of Object.keys(data)) delete data[property];
            try { localStorage.removeItem(key); } catch { return; }
            saved = null;
            dirty = false;
        },
        flush(minDiskSpace = 0) {
            if ((minDiskSpace | 0) < 0) throw new as3Errors.RangeError("Espace disque SharedObject invalide.");
            return save(true);
        },
        setDirty(property) {
            if (property == null) throw new as3Errors.TypeError("Nom de propriété SharedObject manquant.");
            dirty = true;
        },
        setProperty(property, value = null) {
            if (property == null) throw new as3Errors.TypeError("Nom de propriété SharedObject manquant.");
            if (Object.hasOwn(data, property) && data[property] === value) return;
            Object.defineProperty(data, property, {value, writable: true, enumerable: true, configurable: true});
            dirty = true;
        },
    });
    Object.defineProperties(view, {
        data: {get: () => data},
        objectEncoding: {get: () => encoding, set: value => { encoding = sharedEncoding(value); }},
        size: {get: () => Object.keys(data).length ? encodeSharedObject(name, data, encoding).length : 0},
    });
    displayTypes.set(view, "SharedObject");
    return {view, save};
}

function checkedSharedName(source, name, secure) {
    if (secure && source.protocol !== "https:")
        throw new as3Errors.Error("Un SharedObject sécurisé requiert un film HTTPS.", 2134);
    if (name == null || !String(name) || /[\s~%&\\;:"',<>?#]/.test(name) || String(name).split("/").some(part => part === ".."))
        throw new Error("Nom de SharedObject invalide.");
    return String(name);
}

function sharedObjectScope(source, path) {
    const moviePath = source.pathname || "/";
    const scope = path == null || path === "" ? moviePath : String(path);
    if (scope !== moviePath && !moviePath.startsWith(scope.endsWith("/") ? scope : scope + "/"))
        throw new Error("Chemin de SharedObject hors du dossier du film.");
    return scope;
}

let preventBackup = false;
function remoteStorageInfo(source) {
    // Report sizes only, scoped to this movie's remote persistence keys.
    // Never return object names, RTMP addresses or the saved values.
    const prefix = "flashstudio:shared-remote:";
    let count = 0, bytes = 0;
    try {
        for (let i=0; i<localStorage.length; i++) {
            const key = localStorage.key(i);
            if (!key?.startsWith(prefix)) continue;
            try {
                const [origin,endpoint,,secure,persistent,path] = JSON.parse(key.slice(prefix.length));
                if (!persistent || origin !== source.origin || (secure && source.protocol !== "https:") ||
                    !path || sharedObjectScope(source,path) !== path) continue;
                if (endpoint?.startsWith("/") && endpoint !== source.pathname) continue;
                const value = localStorage.getItem(key);
                if (!value) continue;
                bytes += value.startsWith("sol:") ? atob(value.slice(4)).length : new TextEncoder().encode(value).length;
                count++;
            } catch { /* Invalid or unrelated persistence key. */ }
        }
        return {available:true,count,bytes};
    } catch { return {available:false}; }
}

function sharedStorage(source, url, erase) {
    const target = new URL(url || "/", source);
    if (target.origin !== source.origin) throw new as3Errors.SecurityError("Origine SharedObject interdite.");
    const keys = new Set(localObjects.keys()), prefix = "flashstudio:shared:";
    for (let i = 0; i < localStorage.length; i++) keys.add(localStorage.key(i));
    let size = 0;
    for (const key of keys) {
        if (!key?.startsWith(prefix)) continue;
        let identity;
        try { identity = JSON.parse(key.slice(prefix.length)); } catch { continue; }
        if (!Array.isArray(identity)) continue;
        const [path,, secure, origin = location.origin] = identity;
        if (origin !== target.origin || (secure && target.protocol !== "https:") || typeof path !== "string") continue;
        if (target.pathname !== path && !path.startsWith(target.pathname.replace(/\/?$/, "/"))) continue;
        const data = localStorage.getItem(key);
        if (data) size += data.startsWith("sol:") ? atob(data.slice(4)).length : new TextEncoder().encode(data).length;
        if (erase) {
            if (localObjects.has(key)) localObjects.get(key).view.clear();
            else localStorage.removeItem(key);
        }
    }
    return size;
}
function getLocalSharedObject(source, name, path = null, secure = false) {
    name = checkedSharedName(source, name, secure);
    const identity = [sharedObjectScope(source, path), name];
    if (secure || source.origin !== location.origin) identity.push(Boolean(secure), source.origin);
    const key = "flashstudio:shared:" + JSON.stringify(identity);
    if (!localObjects.has(key)) localObjects.set(key, makeLocalSharedObject(key, name));
    return localObjects.get(key).view;
}

function getRemoteSharedObject(source, name, path = null, persistence = false, secure = false) {
    name = checkedSharedName(source, name, secure);
    const endpoint = path == null || path === "" ? null : new URL(String(path)).href;
    if (endpoint && !/^rtmps?:\/\//i.test(endpoint)) throw new as3Errors.ArgumentError("Adresse SharedObject RTMP invalide.");
    const localScope = typeof persistence === "string" ? sharedObjectScope(source, persistence) : null;
    const persistent = Boolean(persistence) || localScope !== null;
    const identity = JSON.stringify([source.origin, endpoint ?? source.pathname, name, Boolean(secure), persistent, localScope]);
    if (!remoteObjects.has(identity)) {
        const key = "flashstudio:shared-remote:" + identity;
        const local = localScope === null ? null : makeLocalSharedObject(key, name);
        if (local) localObjects.set(key, local);
        remoteObjects.set(identity, tagNative(browserMedia.remoteSharedObject(name, endpoint, persistent, local), "SharedObject"));
    }
    return remoteObjects.get(identity);
}

function sharedObjectTypeFor(bundle) {
    const type = platformDefinition("flash.net.SharedObject");
    if (bundle === mainBundle) return type;
    if (!scopedSharedObjectTypes.has(bundle)) {
        const getLocal = (...args) => getLocalSharedObject(bundle.source, ...args);
        const getRemote = (...args) => getRemoteSharedObject(bundle.source, ...args);
        const scoped = new Proxy(type, {get: (target, key, receiver) => {
            if (key === "getLocal") return getLocal;
            if (key === "getRemote") return getRemote;
            if (key === "deleteAll" || key === "getDiskUsage") return url => sharedStorage(bundle.source, url, key === "deleteAll");
            return Reflect.get(target, key, receiver);
        }});
        platformNames.set(scoped, "flash.net.SharedObject");
        scopedSharedObjectTypes.set(bundle, scoped);
    }
    return scopedSharedObjectTypes.get(bundle);
}

function saveLocalObjects() {
    for (const object of localObjects.values()) {
        try { object.save(false); }
        catch (error) { console.warn("SharedObject: échec de la sérialisation.", error); }
    }
}
window.addEventListener("pagehide", saveLocalObjects);
document.addEventListener("visibilitychange", () => {
    if (document.visibilityState === "hidden") saveLocalObjects();
});

)JS" R"JS(let numLock = false, capsLock = false;
function trackLockKeys(event) {
    numLock = event.getModifierState("NumLock");
    capsLock = event.getModifierState("CapsLock");
}
for (const type of ["keydown", "keyup", "pointerdown"]) stage.addEventListener(type, trackLockKeys, true);

function describeType(value) {
    const type = convertedDescription(value) ?? describePlatform(value);
    const xmlCode = text => String(text ?? "").replace(/[&<"']/g, char =>
        ({ "&": "&amp;", "<": "&lt;", '"': "&quot;", "'": "&apos;" })[char]);
    const qualified = name => name.replace(/\.([^.]+)$/, "::$1");
    const name = qualified(type?.name ?? nativeSymbols.getQualifiedClassName(value) ?? "Object");
    const flags = ' name="' + xmlCode(name) + '" isDynamic="' + !type?.sealed +
        '" isStatic="' + Boolean(type?.staticAccess) + '" isFinal="' + Boolean(type?.final) + '"';
    const metadata = entries => (entries ?? []).map(([name, args]) =>
        '<metadata name="' + xmlCode(name) + '">' + args.map(([key, value]) =>
            '<arg key="' + xmlCode(key) + '" value="' + xmlCode(value) + '"/>').join("") + '</metadata>').join("");
    const members = description => {
        if (!description) return "";
        const bases = description.bases.map(base => '<extendsClass type="' + xmlCode(qualified(base)) + '"/>');
        const interfaces = description.interfaces.map(name => '<implementsInterface type="' + xmlCode(qualified(name)) + '"/>');
        const traits = description.traits.map(trait => {
            const declaration = trait.owner ? ' declaredBy="' + xmlCode(qualified(trait.owner)) + '"' : "";
            const fields = ' name="' + xmlCode(trait.name) + '" type="' + xmlCode(qualified(trait.type ?? "*")) + '"' + declaration +
                (trait.access ? ' access="' + trait.access + '"' : "");
            return "<" + trait.kind + fields + ">" + metadata(trait.metadata) + "</" + trait.kind + ">";
        });
        return bases.concat(interfaces, traits).join("");
    };
    const factory = type?.factory ? '<factory type="' + xmlCode(name) + '">' + members(type.factory) + "</factory>" : "";
    return scriptXml("<type" + flags + ">" + members(type) + factory + "</type>");
}

)JS" R"JS(class MouseCursorData {
    #data = null;
    #frameRate = 0;
    #hotSpot = new Point();
    get data() { return this.#data; }
    set data(value) { this.#data = value ?? null; }
    get frameRate() { return this.#frameRate; }
    set frameRate(value) { this.#frameRate = Number.isFinite(Number(value)) ? Math.max(0, Number(value)) : 0; }
    get hotSpot() { return this.#hotSpot.clone(); }
    set hotSpot(value) {
        if (value == null) throw new as3Errors.TypeError("Point chaud manquant.", 2007);
        this.#hotSpot = new Point(value.x, value.y);
    }
}

const systemCursors = new Map([["auto", null], ["arrow", "default"], ["button", "pointer"], ["hand", "grab"], ["ibeam", "text"]]);
const registeredCursors = new Map(), cursorImages = new WeakMap();
let activeCursor = "auto", cursorTimer = 0;
function refreshCursor() {
    if (cursorTimer) { clearTimeout(cursorTimer); cursorTimer = 0; }
    const active = registeredCursors.get(activeCursor);
    const builtin = systemCursors.get(activeCursor);
    const set = value => {
        stage.toggleAttribute("data-flash-native-cursor", value != null);
        if (value == null) stage.style.removeProperty("--flash-cursor");
        else stage.style.setProperty("--flash-cursor", value);
    };
    if (!active || systemCursors.has(activeCursor)) { set(builtin); return; }
    const {frames, x, y, fps} = active;
    const renderFrame = index => set("url(" + frames[index] + ") " + x + " " + y + ", default");
    renderFrame(0);
    if (!fps || frames.length < 2 || stage.hasAttribute("data-flash-hide-cursor") || document.hidden) return;
    const start = performance.now(), step = 1000 / Math.min(120, fps);
    const tick = () => {
        const index = Math.floor((performance.now() - start) / step);
        renderFrame(index % frames.length);
        cursorTimer = setTimeout(tick, Math.max(1, start + (index + 1) * step - performance.now()));
    };
    cursorTimer = setTimeout(tick, step);
}

const scriptMouse = {
    show() { stage.removeAttribute("data-flash-hide-cursor"); refreshCursor(); },
    hide() { stage.setAttribute("data-flash-hide-cursor", ""); refreshCursor(); },
    get supportsCursor() { return matchMedia("(any-pointer: fine)").matches; },
    get supportsNativeCursor() { return CSS.supports("cursor", 'url("data:image/png;base64,") 0 0, default'); },
    get cursor() { return activeCursor; },
    set cursor(value) {
        const cursor = String(value);
        if (!systemCursors.has(cursor) && !registeredCursors.has(cursor))
            throw new as3Errors.ArgumentError("Curseur inconnu.", 2008);
        if (activeCursor === cursor) return;
        activeCursor = cursor;
        refreshCursor();
    },
    registerCursor(name, definition) {
        if (definition == null) throw new as3Errors.TypeError("Données de curseur manquantes.", 2007);
        const cursor = String(name);
        const bitmaps = Array.from(definition.data ?? [], value => bitmapDataViews.get(value));
        if (!bitmaps.length) return;
        const hotspot = definition.hotSpot;
        const x = Math.trunc(hotspot.x), y = Math.trunc(hotspot.y);
        if (bitmaps.some(bitmap => !bitmap || bitmap.width < 1 || bitmap.height < 1 || bitmap.width > 32 || bitmap.height > 32))
            throw new as3Errors.ArgumentError("Dimensions de trame de curseur invalides.", 2004);
        if (!Number.isFinite(x) || !Number.isFinite(y) || x < 0 || y < 0 ||
            bitmaps.some(bitmap => x >= bitmap.width || y >= bitmap.height))
            throw new as3Errors.ArgumentError("Point chaud de curseur invalide.", 2008);
        const frames = bitmaps.map(bitmap => {
            const existing = cursorImages.get(bitmap);
            if (existing?.revision === bitmap.revision) return existing.url;
            const url = bitmap.canvas.toDataURL("image/png");
            cursorImages.set(bitmap, {revision: bitmap.revision, url});
            return url;
        });
        registeredCursors.set(cursor, {frames, x, y, fps: definition.frameRate});
        if (cursor === activeCursor) refreshCursor();
    },
    unregisterCursor(name) {
        const cursor = String(name);
        if (registeredCursors.delete(cursor) && cursor === activeCursor) { activeCursor = "auto"; refreshCursor(); }
    },
};
document.addEventListener("visibilitychange", () => { if (!systemCursors.has(activeCursor)) refreshCursor(); });

)JS" R"JS(const services = runtimeServices({
    ...serviceHost, stage, hooks: instrumentation, dispatcher: scriptDispatcher, tag: tagNative,
    event: (name, ...args) => flashEvents.construct(name, args),
    notify: (name, detail) => stage.dispatchEvent(new CustomEvent("flashstudio:" + name, {detail})),
    screenPoint: (x, y) => new DOMPoint(x * 20, y * 20).matrixTransform(stage.getScreenCTM()),
    snapshot(source, area, mode) {
        const width = Math.ceil(area?.width ?? stageView.stageWidth);
        const height = Math.ceil(area?.height ?? stageView.stageHeight);
        const target = nativeObject("BitmapData", width, height, true, 0);
        const matrix = new Matrix(1, 0, 0, 1, -(area?.x ?? 0), -(area?.y ?? 0));
        target.drawWithQuality(source ?? stageView, matrix, null, null, null, true,
            mode === "raster" ? "best" : stageView.quality);
        return target;
    },
    clone(data) {
        if (data instanceof BitmapData) return data.clone();
        const bytes = new ByteArray();
        bytes.objectEncoding = 3;
        bytes.writeObject(data);
        bytes.position = 0;
        return bytes.readObject();
    },
});
let systemPaused = false;
const notifyHost = (name, detail) => stage.dispatchEvent(new CustomEvent("flashstudio:" + name, {detail}));
const browserTypes = networkPlatform({
    services, media: browserMedia, dispatcher: scriptDispatcher, tag: tagNative, notify: notifyHost,
    emit: (target, type, fields) => target.dispatchEvent(scriptEvent(type, false, false, fields)),
    route(bytes) {
        const ref = movieBytes.get(bytes);
        if (!ref?.entry) return null;
        const html = wasmRoutes.get(ref.page.href)?.html ?? (ref.page.href === documentUrl.href ? documentUrl : null);
        if (wasmRuntime && !html) return null;
        const src = wasmRuntime ? movieExtension(html, ".wasm") : new URL("classes.js", ref.page);
        return {entry:ref.entry, src:src.href, wasm:Boolean(wasmRuntime)};
    },
});
const licenses=licenseServices({host:networkHost,bytes:data=>new ByteArray(data),dispatcher:scriptDispatcher,
    event:(...args)=>classHooks.event(...args),native:nativeObject,argumentError:as3Errors.ArgumentError});
for (const [group, types] of [...Object.entries(browserTypes), ...Object.entries(mediaValues), ...Object.entries(licenses.flash)]) {
    Object.assign(services.types, types);
    Object.assign(services.groups[group] ??= {}, types);
}
// Keep vendor definitions qualified. TextFormat and DRMManager exist in two namespaces.
const vendorTypes = new Map();
const tvPlayer = tvPlayback(nativeObject, name=>platformConstants[name], () => nativeObject("com.adobe.tvsdk.mediacore.DRMManager"));
for (const registry of [tvMedia, tvTimeline, tvAds, tvQoS, tvPlayer, licenses.tv]) for (const [group, types] of Object.entries(registry)) {
    for (const [name, type] of Object.entries(types)) {
        const qualified = group + "." + name;
        vendorTypes.set(qualified, type);
        services.types[qualified] = type;
    }
}
stage.addEventListener("flashstudio:command", event => {
    const {name, args = []} = event.detail ?? {};
    if (typeof name === "string" && Array.isArray(args)) services.command(name, ...args);
});
const nativeSymbols = {
    ...services.sampler, registerClassAlias, getClassByAlias,
    JSON,
    EventPhase: { CAPTURING_PHASE: 1, AT_TARGET: 2, BUBBLING_PHASE: 3 },
    Utils3D: { pointTowards(percent, matrix, position, at = null, up = null) {
        if (matrix == null) throw new as3Errors.TypeError("Matrix3D manquante.", 2007);
        const result = matrix.clone();
        const aim = aimedMatrix(matrix.position, position, at, up);
        if (aim) {
            const target = new Matrix3D();
            target.value = aim;
            result.interpolateTo(target, percent);
        }
        return result;
    }, projectVector(matrix, point) {
        const value = matrix.transformVector(point);
        if (value.w) value.scaleBy(1 / value.w);
        return value;
    }, projectVectors(matrix, vertices, projected, uvts) {
        const data = matrix.value.toFloat64Array();
        const count = Math.floor(vertices.length / 3);
        for (let vertex = 0; vertex < count; ++vertex) {
            const input = vertex * 3, at = vertex * 2;
            const x = vertices[input], y = vertices[input + 1], z = vertices[input + 2];
            const depth = 1 / (x * data[3] + y * data[7] + z * data[11] + data[15]);
            projected[at] = (x * data[0] + y * data[4] + z * data[8] + data[12]) * depth;
            projected[at + 1] = (x * data[1] + y * data[5] + z * data[9] + data[13]) * depth;
            uvts[input + 2] = depth;
        }
    } },
    Context3DRenderMode: { AUTO: "auto", SOFTWARE: "software" },
    Context3DClearMask: { COLOR: 1, DEPTH: 2, STENCIL: 4, ALL: 7 },
    Context3DProfile: { BASELINE: "baseline", BASELINE_CONSTRAINED: "baselineConstrained" },
    Context3DTriangleFace: { NONE: "none", FRONT: "front", BACK: "back", FRONT_AND_BACK: "frontAndBack" },
    Context3DVertexBufferFormat: { FLOAT_1: "float1", FLOAT_2: "float2", FLOAT_3: "float3", FLOAT_4: "float4" },
    ObjectEncoding,
    GradientType: { LINEAR: "linear", RADIAL: "radial" },
    BitmapDataChannel: { RED: 1, GREEN: 2, BLUE: 4, ALPHA: 8 },
    BitmapFilterType: { INNER: "inner", OUTER: "outer", FULL: "full" },
    CapsStyle: { NONE: "none", ROUND: "round", SQUARE: "square" },
    JointStyle: { BEVEL: "bevel", MITER: "miter", ROUND: "round" },
    LineScaleMode: { HORIZONTAL: "horizontal", VERTICAL: "vertical", NORMAL: "normal", NONE: "none" },
    TextFormatAlign: { LEFT: "left", RIGHT: "right", CENTER: "center", JUSTIFY: "justify", START: "start", END: "end" },
    DisplacementMapFilterMode: { WRAP: "wrap", CLAMP: "clamp", IGNORE: "ignore", COLOR: "color" },
    URLRequestMethod: { GET: "GET", POST: "POST", PUT: "PUT", DELETE: "DELETE", HEAD: "HEAD", OPTIONS: "OPTIONS" },
    URLLoaderDataFormat: { TEXT: "text", BINARY: "binary", VARIABLES: "variables" },
    Endian: { BIG_ENDIAN: "bigEndian", LITTLE_ENDIAN: "littleEndian" },
    StageScaleMode: { NO_SCALE: "noScale", EXACT_FIT: "exactFit", SHOW_ALL: "showAll", NO_BORDER: "noBorder" },
    StageAlign: { TOP: "T", BOTTOM: "B", LEFT: "L", RIGHT: "R", TOP_LEFT: "TL", TOP_RIGHT: "TR", BOTTOM_LEFT: "BL", BOTTOM_RIGHT: "BR" },
    StageQuality: { LOW: "low", MEDIUM: "medium", HIGH: "high", BEST: "best", HIGH_8X8: "8x8", HIGH_8X8_LINEAR: "8x8linear",
        HIGH_16X16: "16x16", HIGH_16X16_LINEAR: "16x16linear" },
    BlendMode: { NORMAL: "normal", LAYER: "layer", MULTIPLY: "multiply", SCREEN: "screen", LIGHTEN: "lighten", DARKEN: "darken",
        DIFFERENCE: "difference", ADD: "add", SUBTRACT: "subtract", INVERT: "invert", ALPHA: "alpha", ERASE: "erase", OVERLAY: "overlay", HARDLIGHT: "hardlight" },
    Mouse: scriptMouse,
    Multitouch: scriptMultitouch,
    Accessibility: scriptAccessibility,
    TextRenderer,
    Keyboard: {
        CharCodeStrings: ["Up", "Down", "Left", "Right", ...Array.from({length: 35}, (_, i) => "F" + (i + 1)),
            "Insert", "Delete", "Home", "Begin", "End", "PgUp", "PgDn", "PrntScrn", "ScrlLck", "Pause",
            "SysReq", "Break", "Reset", "Stop", "Menu", "User", "Sys", "Print", "ClrLn", "ClrDsp", "InsLn",
            "DelLn", "InsChr", "DelChr", "Prev", "Next", "Select", "Exec", "Undo", "Redo", "Find", "Help", "ModeSw", "PlayPause"],
        get numLock() { return numLock; },
        get capsLock() { return capsLock; },
        get hasVirtualKeyboard() { return Boolean(navigator.virtualKeyboard || navigator.maxTouchPoints); },
        get physicalKeyboardType() { return matchMedia("(any-pointer: fine)").matches ? "alphanumeric" : "none"; },
        isAccessible: () => document.hasFocus(),
    },
    TextFieldType: { INPUT: "input", DYNAMIC: "dynamic" },
    TextFieldAutoSize: { NONE: "none", LEFT: "left", RIGHT: "right", CENTER: "center" },
    Security: {
        loadPolicyFile() {},
        allowDomain(...domains) { mainBundle.permissions.declarations.allowDomain(...domains); },
        allowInsecureDomain(...domains) { mainBundle.permissions.declarations.allowInsecureDomain(...domains); },
    },
    Capabilities: {
        version: navigator.appVersion,
        get language() { return navigator.language || "en"; },
        get os() { return navigator.userAgentData?.platform || navigator.platform; },
        get manufacturer() { return navigator.vendor; },
        get screenResolutionX() { return Math.round(screen.width * devicePixelRatio); },
        get screenResolutionY() { return Math.round(screen.height * devicePixelRatio); },
        get screenColor() { return screen.colorDepth >= 16 ? "color" : screen.colorDepth > 1 ? "gray" : "bw"; },
        get pixelAspectRatio() { return 1; },
        get touchscreenType() { return navigator.maxTouchPoints ? "finger" : "none"; },
        get hasAudio() { return typeof Audio === "function" || typeof AudioContext === "function"; },
        get hasMP3() { return typeof Audio === "function" && Boolean(new Audio().canPlayType("audio/mpeg")); },
        get isDebugger() { return false; },
        get hasTLS() { return typeof WebSocket === "function"; },
    },
    System: { get totalMemory() { return performance.memory?.usedJSHeapSize ?? -1; } },
    ExternalInterface: {
        available: true,
        call(name, ...args) {
            const names = String(name).split(".");
            let receiver = globalThis.flashStudioCallbacks;
            for (const key of names.slice(0, -1)) {
                if (!receiver || !Object.hasOwn(receiver, key)) return null;
                receiver = receiver[key];
            }
            const key = names.at(-1);
            const method = receiver && Object.hasOwn(receiver, key) ? receiver[key] : null;
            try { return typeof method === "function" ? Reflect.apply(method, receiver, args) : null; }
            catch (error) { if (nativeSymbols.ExternalInterface.marshallExceptions) throw error; return null; }
        },
    },

    SoundMixer: {
        bufferTime: 5, audioPlaybackMode: "media", useSpeakerphoneForVoice: false,
        areSoundsInaccessible: () => browserMedia.restrictedAudio,
        get soundTransform() { return browserMedia.masterTransform; },
        set soundTransform(value) {
            browserMedia.masterTransform = value;
            for (const clip of activeStreams) clip.stream.audio.volume = streamVolume(clip.node);
        },
        stopAll: () => { browserMedia.stopAll(); root?.stopSounds(); },
        computeSpectrum: browserMedia.computeSpectrum,
    },
    getTimer: () => Math.trunc(performance.now() - playbackEpoch),
    setTimeout: (callback, delay, ...args) => window.setTimeout(
        () => { try { callback(...args); } catch (error) { scriptProblem(error); } }, delay),
    setInterval: (callback, delay, ...args) => window.setInterval(
        () => { try { callback(...args); } catch (error) { scriptProblem(error); } }, delay),
    clearTimeout: id => window.clearTimeout(id >>> 0),
    clearInterval: id => window.clearInterval(id >>> 0),
    describeType,
    navigateToURL: browserMedia.navigate,
    getDefinitionByName: name => mainDomain.getDefinition(name),
    getQualifiedClassName(value) {
        if (value === null) return "null";
        if (value === undefined) return "void";
        const platform = platformNames.get(value);
        if (platform) return platform.replace(/\.([^.]+)$/, "::$1");
        const type = convertedClassName(value);
        if (type) return type.replace(/\.([^.]+)$/, "::$1");
        const globalization = globalizationName(value);
        if (globalization) return "flash.globalization::" + globalization;
        if (browserMedia.isSoundChannel(value)) return "flash.media::SoundChannel";
        if (typeof value === "number") return Number.isInteger(value) && value >= -2147483648 && value <= 2147483647 ? "int" : "Number";
        const event = eventKinds.get(value);
        if (event) return "flash.events::" + event;
        if (Array.isArray(value)) return "Array";
        if (value instanceof Date) return "Date";
        if (value instanceof RegExp) return "RegExp";
        if (value instanceof Error) return value.constructor.name;
        const native = displayTypes.get(value);
        if (native) {
            return (platformQualifiedNames.get(native) ?? native).replace(/\.([^.]+)$/, "::$1");
        }
        return ({ string: "String", boolean: "Boolean", function: "Function" })[typeof value] ?? "Object";
    },
    ApplicationDomain: { MIN_DOMAIN_MEMORY_LENGTH: minDomainMemoryLength, get currentDomain() { return mainDomain; } },
};

installSystem(nativeSymbols, {stage, disposeXML, notify:notifyHost,
    pause: () => { systemPaused = true; }, resume: () => { systemPaused = false; previous = performance.now(); }});
)JS" R"JS(const nativeClasses = new Map();
const platformNames = new WeakMap(), platformDefinitions = new Map(), platformDescriptions = new WeakMap();
const shaders = shaderRuntime({
    tag: tagNative, bytesType: ByteArray, bitmapOf: value => bitmapDataViews.get(value),
    dispatcher: scriptDispatcher, errors: as3Errors,
    complete(view, target) {
        const event = flashEvents.construct("ShaderEvent", ["complete", false, false,
            bitmapDataViews.has(target) ? target : null, target instanceof ByteArray ? target : null,
            Array.isArray(target) ? target : null]);
        view.dispatchEvent(event);
    },
});
const flashText = textEngine({
    tag: tagNative, svg: element, rectangle: (...args) => new Rectangle(...args),
    vector: (type, items) => typedVector(type, items, false),
    fontFamily: resolveTextFont, glyphIndex: embeddedGlyphIndex, constants: platformConstants,
    argumentError: (message, code) => new as3Errors.ArgumentError(message, code),
    typeError: (message, code) => new as3Errors.TypeError(message, code),
    lineView() {
        const view = scriptSprite("TextLine"), node = element("g");
        const container = displayNodes.get(view);
        container.insertBefore(node, container.lastChild);
        return {view, node};
    },
});
for (const name of ["mouseDown", "mouseUp", "mouseMove", "click", "doubleClick", "mouseWheel"]) {
    document.addEventListener(domEvent(name), event => {
        if (!(event instanceof MouseEvent) || event.defaultPrevented || !stage.contains(event.target)) return;
        for (let node = event.target; node && node !== stage; node = node.parentElement) {
            const view = displayViews.get(node);
            if (displayTypes.get(view) !== "TextLine") continue;
            const point = positionIn(stage, event.clientX, event.clientY);
            const mirrors = flashText.mirrorsAt(view, point.x, point.y);
            if (mirrors.length) {
                const original = adaptEvent(event, name, node);
                for (const mirror of mirrors) mirror.dispatchEvent(original.clone());
            }
            break;
        }
    });
}
Object.defineProperty(nativeSymbols.Keyboard, "CharCodeStrings", {writable: false, configurable: false});
const platformGroups = {
    accessibility: "AccessibilityProperties AccessibilityImplementation ISearchableText ISimpleTextSelection",
    display: "Sprite MovieClip Scene FrameLabel Shape SimpleButton Bitmap BitmapData AVLoader AVM1Movie Shader ShaderData ShaderJob ShaderParameter ShaderInput GraphicsShaderFill NativeMenuItem JPEGXREncoderOptions JPEGEncoderOptions PNGEncoderOptions Loader LoaderInfo Graphics GraphicsPath GraphicsTrianglePath GraphicsSolidFill GraphicsEndFill GraphicsBitmapFill GraphicsGradientFill GraphicsStroke IGraphicsData IGraphicsFill IGraphicsPath IGraphicsStroke Stage Stage3D DisplayObject InteractiveObject DisplayObjectContainer IBitmapDrawable IDrawCommand",
    display3D: "Context3D VertexBuffer3D IndexBuffer3D Program3D",
    "display3D.textures": "TextureBase Texture RectangleTexture CubeTexture VideoTexture",
    errors: "IOError EOFError",
    automation: "StageCaptureEvent",
    events: ["EventDispatcher", "IEventDispatcher", "UncaughtErrorEvents", ...flashEventNames.filter(name => name !== "StageCaptureEvent")].join(" "),
    filters: "BitmapFilter BlurFilter GlowFilter DropShadowFilter BevelFilter GradientGlowFilter GradientBevelFilter DisplacementMapFilter ColorMatrixFilter ConvolutionFilter ShaderFilter",
    geom: "Point Rectangle Matrix Matrix3D Vector3D PerspectiveProjection ColorTransform Transform",
    globalization: Object.keys(globalizationClasses).join(" "),
    media: "Sound SoundChannel SoundTransform SoundLoaderContext Camera Microphone AudioDeviceManager StageVideo Video AVPlayState AVSource AVSegmentedSource AVStream AVURLLoader AVURLStream VideoStreamSettings H264VideoStreamSettings",
    net: "URLRequest URLRequestHeader URLVariables URLLoader URLStream NetConnection NetStream NetStreamInfo NetStreamPlayOptions NetMonitor Responder LocalConnection Socket XMLSocket FileReference FileFilter SharedObject",
    system: "ApplicationDomain LoaderContext",
    security: "X509Certificate X500DistinguishedName",
    text: "TextField TextFormat TextExtent CSMSettings TextRun TextLineMetrics StaticText TextSnapshot StyleSheet Font",
    "text.ime": "CompositionAttributeRange IIMEClient",
    "text.engine": [...Object.keys(flashText.classes), "TextLine"].join(" "),
    ui: "ContextMenu ContextMenuBuiltInItems ContextMenuClipboardItems ContextMenuItem MouseCursorData GameInput GameInputDevice GameInputControl",
    utils: "ByteArray Dictionary Timer IDataInput IDataOutput IExternalizable",
    xml: "XMLNode XMLDocument",
};
// Views share implementations, but a base class or interface only declares its own API.
const platformContracts = new Map(Object.entries({
    IExternalizable: [IExternalizable, "readExternal writeExternal"],
    IDynamicPropertyOutput: [DynamicPropertyOutput.prototype, "writeDynamicProperty"],
    IDynamicPropertyWriter: [dynamicProperties, "writeDynamicProperties"],
    NativeMenuItem: ["ContextMenuItem", "enabled"],
    ISearchableText: ["TextField", "searchText"],
    ISimpleTextSelection: ["TextField", "selectionActiveIndex selectionAnchorIndex"],
    IIMEClient: ["TextField", "compositionEndIndex compositionStartIndex confirmComposition getTextBounds getTextInRange selectRange selectionActiveIndex selectionAnchorIndex updateComposition verticalTextLayout"],
    DisplayObject: ["Shape", "accessibilityProperties alpha blendMode blendShader cacheAsBitmap opaqueBackground scale9Grid scrollRect filters getBounds getRect globalToLocal globalToLocal3D height hitTestObject hitTestPoint loaderInfo local3DToGlobal localToGlobal mask metaData mouseX mouseY name parent root rotation rotationX rotationY rotationZ scaleX scaleY scaleZ stage transform visible width x y z"],
    InteractiveObject: ["Sprite", "accessibilityImplementation contextMenu doubleClickEnabled focusRect mouseEnabled needsSoftKeyboard requestSoftKeyboard softKeyboardInputAreaOfInterest tabEnabled tabIndex"],
    DisplayObjectContainer: ["Sprite", "addChild addChildAt areInaccessibleObjectsUnderPoint contains getChildAt getChildByName getChildIndex getObjectsUnderPoint mouseChildren numChildren removeChild removeChildAt removeChildren setChildIndex stopAllMovieClips swapChildren swapChildrenAt tabChildren textSnapshot"],
    // Marker interfaces have no traits and need no concrete allocation for describeType.
    IBitmapDrawable: [], IDrawCommand: [], IGraphicsData: [], IGraphicsFill: [], IGraphicsPath: [], IGraphicsStroke: [],
    BitmapFilter: ["BlurFilter", "clone"],
    IEventDispatcher: ["EventDispatcher", "addEventListener dispatchEvent hasEventListener removeEventListener willTrigger"],
    IDataInput: ["ByteArray", "bytesAvailable endian objectEncoding readBoolean readByte readBytes readDouble readFloat readInt readMultiByte readObject readShort readUTF readUTFBytes readUnsignedByte readUnsignedInt readUnsignedShort"],
    IDataOutput: ["ByteArray", "endian objectEncoding writeBoolean writeByte writeBytes writeDouble writeFloat writeInt writeMultiByte writeObject writeShort writeUTF writeUTFBytes writeUnsignedInt"],
    UncaughtErrorEvents: ["EventDispatcher", "addEventListener dispatchEvent hasEventListener removeEventListener willTrigger"],
}));
const platformStaticGroups = {
    accessibility: "Accessibility",
    display: "GradientType BitmapDataChannel StageScaleMode StageAlign StageQuality BlendMode CapsStyle JointStyle LineScaleMode",
    display3D: "Context3DRenderMode Context3DProfile Context3DClearMask Context3DTriangleFace Context3DVertexBufferFormat",
    external: "ExternalInterface",
    events: "EventPhase",
    filters: "BitmapFilterType DisplacementMapFilterMode",
    geom: "Utils3D",
    media: "SoundMixer",
    net: "ObjectEncoding URLRequestMethod URLLoaderDataFormat navigateToURL",
    system: "Capabilities Security IME System",
    text: "TextFieldType TextFieldAutoSize TextFormatAlign TextRenderer",
    ui: "Mouse Keyboard Multitouch",
    utils: "Endian getTimer setTimeout clearTimeout setInterval clearInterval describeType getDefinitionByName getQualifiedClassName",
};
const platformKeys = groups => new Map(Object.entries(groups).flatMap(([group, list]) =>
    list.split(" ").map(short => ["flash." + group + "." + short, short])));
const platformTypes = platformKeys(platformGroups), platformStatics = platformKeys(platformStaticGroups);
for (const [group, types] of Object.entries(services.groups))
    for (const name of Object.keys(types)) platformTypes.set(group + "." + name, name);
for (const name of ["IDynamicPropertyOutput","IDynamicPropertyWriter"]) platformTypes.set("flash.net." + name, name);
const qualifiedStaticSymbols = new Map([...platformStatics].map(([qualified, short]) => [short, qualified]));
function installPlatformConstants(target, values) {
    for (const [member, value] of Object.entries(values)) {
        const existing = Object.getOwnPropertyDescriptor(target, member);
        if (!existing || (existing.configurable && Object.hasOwn(existing, "value") && existing.value !== value))
            Object.defineProperty(target, member, {value, enumerable: existing?.enumerable ?? true, writable: false});
    }
    return target;
}
for (const [qualified, values] of Object.entries(platformConstants)) {
    if (!qualified.includes(".") || platformTypes.has(qualified)) continue;
    const short = platformStatics.get(qualified);
    if (short) installPlatformConstants(nativeSymbols[short], values);
    else platformStatics.set(qualified, null);
}
const vendorAliases = new Map();
for (const key of vendorTypes.keys()) {
    const short = key.split(".").pop();
    platformTypes.set(key, key);
    if (![...platformTypes.values()].includes(short))
        vendorAliases.set(short, vendorAliases.has(short) ? null : key);
}
const platformQualifiedNames = new Map([...platformTypes].map(([qualified, short]) => [short, qualified]));
const flashNumber = Object.defineProperties(function (value) {
    return arguments.length ? Number(value) : 0;
}, { ...Object.getOwnPropertyDescriptors(Number),
    [Symbol.hasInstance]: {value: value => typeof value === "number" || value instanceof Number} });
for (const name of "E LN10 LN2 LOG10E LOG2E PI SQRT1_2 SQRT2 abs acos asin atan atan2 ceil cos exp floor log max min pow random round sin sqrt tan".split(" "))
    Object.defineProperty(flashNumber, name, Object.getOwnPropertyDescriptor(Math, name));
const languageTypes = new Map(Object.entries({Object:as3Object, Class:as3Class, Array:as3Array, Boolean, Number:flashNumber, String,
    Date:as3Date, RegExp:as3RegExp, Function:as3Function, Math, JSON, ...as3Errors, ...integerTypes}));
for (const [name, value] of languageTypes) {
    if (typeof value === "function") registerClass(value);
    if (platformConstants[name]) installPlatformConstants(value, platformConstants[name]);
    platformNames.set(value, name);
}
for (const name of ["XML", "XMLList", "QName", "Namespace"]) platformTypes.set(name, name);

function platformHasDefinition(key) {
    return platformTypes.has(key) || platformStatics.has(key) || languageTypes.has(key);
}

function platformDefinition(key) {
    const existing = platformDefinitions.get(key);
    if (existing !== undefined) return existing;
    let value;
    if (platformTypes.has(key)) value = classHooks.nativeClass(platformTypes.get(key));
    else if (languageTypes.has(key)) value = languageTypes.get(key);
    else {
        const symbol = nativeSymbols[platformStatics.get(key)] ?? installPlatformConstants({}, platformConstants[key]);
        value = typeof symbol === "function" ? symbol : registerClass(Object.defineProperties(function () {
            throw new TypeError("Classe ActionScript statique.");
        }, Object.getOwnPropertyDescriptors(symbol)));
    }
    platformNames.set(value, key);
    platformDefinitions.set(key, value);
    return value;
}

let gpuViews;
function tagNative(value, name) {
    displayTypes.set(value, name);
    return value;
}

function nativeTraits(initial, recursive = false, reportLength = false, functionPrototype = false) {
    const members = new Map();
    for (let item = initial; item && (item === initial ||
        item !== Object.prototype && (item !== Function.prototype || functionPrototype));
        item = recursive ? Object.getPrototypeOf(item) : null) {
        for (const [member, descriptor] of Object.entries(Object.getOwnPropertyDescriptors(item))) {
            if (members.has(member) || (member === "constructor" && !descriptor.get) ||
                (typeof item === "function" && ["name", "arguments", "caller"].includes(member)) || (!recursive &&
                (["name", "prototype", "arguments", "caller"].includes(member) || (!reportLength && member === "length")))) continue;
            const accessor = descriptor.get || descriptor.set;
            members.set(member, { name: member, kind: accessor ? "accessor" :
                typeof descriptor.value === "function" ? "method" : descriptor.writable ? "variable" : "constant",
                access: accessor ? descriptor.get && descriptor.set ? "readwrite" : descriptor.get ? "readonly" : "writeonly" : null });
        }
    }
    return [...members.values()];
}

function describePlatform(value) {
    const name = platformNames.get(value);
    if (!name) return null;
    if (platformDescriptions.has(value)) return platformDescriptions.get(value);
    const describe = (entries, staticAccess) => ({name, bases: [], interfaces: [], traits: entries, sealed: true, staticAccess});
    const numeric = name === "int" || name === "uint";
    const reportLength = Object.hasOwn(platformConstants[name] ?? {}, "length");
    const result = describe(nativeTraits(value, false, reportLength), true);
    const short = platformTypes.get(name);
    const contract = platformContracts.get(short);
    if (contract?.length === 0) {
        result.factory = describe([], false);
        platformDescriptions.set(value, result);
        return result;
    }
    let sample;
    if (name === "Function") sample = function (argument) {};
    else if (name === "RegExp" || Object.hasOwn(as3Errors, name)) sample = new value();
    else if (languageTypes.has(name)) sample = numeric ? Number.prototype : value.prototype;
    else if (contract) sample = typeof contract[0] === "string" ? nativeObject(contract[0]) : contract[0];
    else if (short === "Timer") sample = scriptTimer(0);
    else if (Object.hasOwn(services.types, short)) {
        const implementation = services.types[short];
        sample = vendorTypes.has(short) && implementation.inspectInstance ||
            ["Sample", "StackFrame", "NewObjectSample", "DeleteObjectSample", "PrintJobOptions", "LoaderContext", "JPEGLoaderContext"].includes(short)
            ? new implementation() : implementation.prototype;
    }
    else if (short?.endsWith("Event")) {
        // Inspect the same property descriptors without invoking constructors that require a payload.
        sample = flashEvents.sample(short);
    } else if (short) {
        if (short === "TextJustifier") sample = flashText.classes.TextJustifier.prototype;
        else if (short === "ContentElement") sample = flashText.contentSample();
        else if (short === "TextLine") sample = flashText.lineSample();
        else if (short === "TextLineMirrorRegion") sample = flashText.mirrorSample();
        else if (short === "Stage") sample = stageView;
        else if (short === "Stage3D") sample = stageView.stage3Ds[0];
        else if (short === "LoaderInfo") sample = loaderInfo;
        else if (short === "AVM1Movie") sample = legacy.movieBridge({});
        else if (short === "TextSnapshot") sample = new TextSnapshot(null);
        else if (short === "StaticText") sample = {get text() { return ""; }};
        else if (short === "GameInputControl") sample = GameInputControl.prototype;
        else if (short === "GameInputDevice") sample = connectedGameDevice({index: 0, id: "", axes: [], buttons: []}).device;
        else if (short === "Graphics") sample = graphics(element("g"));
        else if (short === "Transform") sample = scriptSprite("Sprite").transform;
        else if (short === "SoundChannel") sample = soundChannelView(scriptDispatcher(), () => 0, () => null, () => {}, () => {});
        else if (short === "NetStream") sample = nativeObject(short, nativeObject("NetConnection"));
        else if (short === "SharedObject") sample = browserMedia.remoteSharedObject("", null, false, null);
        else if (short === "Responder") sample = nativeObject(short, () => {});
        else if (name.startsWith("flash.display3D.")) sample = (gpuViews ??= stage3DViews())[short];
        else sample = short === "BitmapData" ? nativeObject(short, 1, 1) : nativeObject(short);
    }
    let members = sample ? nativeTraits(xmlMethods(sample) ?? sample, true, false, name === "Function") : undefined;
    if (contract) {
        const names = new Set(contract[1].split(" "));
        members = members.filter(trait => names.has(trait.name));
    }
    if (members) result.factory = describe(members, false);
    platformDescriptions.set(value, result);
    return result;
}

)JS" R"JS(const mediaNames = new Map(), mediaDeviceIds = new Map();
// Even asking for device names can start a separate video service.
// Share the initial scan across application domains. Keep discovery asynchronous
// because browsers can suspend enumeration while the page is hidden.
let mediaScan;
function prepareMediaDevices() {
    return mediaScan ??= enumerateMediaDevices();
}
async function enumerateMediaDevices() {
    try {
        const devices = await navigator.mediaDevices?.enumerateDevices?.();
        for (const {kind, label, deviceId} of devices ?? []) {
            const names = mediaNames.get(kind) ?? [];
            names.push(label || (kind === "audioinput" ? "Microphone " : kind === "audiooutput" ? "Speaker " : "Camera ") + (names.length + 1));
            mediaNames.set(kind, names);
            const ids = mediaDeviceIds.get(kind) ?? [];
            ids.push(deviceId);
            mediaDeviceIds.set(kind, ids);
        }
    } catch { /* Device names can be unavailable under the page's permissions policy. */ }
}
const registeredFonts = new Map();
const classHooks = {
    native: nativeObject,
    xmlProperty, xmlScope,
    bindNativeView(native, view) {
        if (eventDispatchers.has(native)) eventDispatchers.add(view);
        const type = displayTypes.get(native);
        if (type !== undefined) displayTypes.set(view, type);
        const bitmap = bitmapDataViews.get(native);
        if (bitmap) bitmapDataViews.set(view, bitmap);
        const bitmapView = bitmapViews.get(native);
        if (bitmapView) bitmapViews.set(view, bitmapView);
    },
    nativeClass(name) {
        name = vendorAliases.get(name) ?? name;
        if (!nativeClasses.has(name)) {
            // Also handle dynamically constructed class names and older bundles.
            if (name === "Camera" || name === "Microphone" || name === "AudioDeviceManager") prepareMediaDevices();
            const event = name.endsWith("Event") && !Object.hasOwn(services.types, name);
            let type = function (...args) {
                if (platformContracts.has(name)) throw new TypeError("Type ActionScript non constructible : " + name);
                return event ? classHooks.event(name, ...args) : nativeObject(name, ...args);
            };
            Object.defineProperty(type, Symbol.hasInstance, { value: value => classHooks.isType(value, name) });
            const service = name === "ByteArray" ? ByteArray : services.types[name];
            if (service) {
                const descriptors = Object.getOwnPropertyDescriptors(service);
                for (const key of ["name", "length", "prototype"]) delete descriptors[key];
                Object.defineProperties(type, descriptors);
            }
            if (name === "LoaderInfo") type.getLoaderInfoByDefinition = definition => definitionInfo.get(definition) ?? null;
            if (name === "ContextMenu") Object.defineProperty(type, "isSupported", {get: () => true});
            if (name === "GameInput") Object.defineProperties(type, Object.getOwnPropertyDescriptors(gameInputSymbols));
            if (name === "TextJustifier") type.getJustifierForLocale = flashText.classes.TextJustifier.getJustifierForLocale;
            if (Object.hasOwn(globalizationClasses, name)) {
                const implementation = globalizationClasses[name];
                for (const member of ["getAvailableLocaleIDNames", "determinePreferredLocales"])
                    if (typeof implementation[member] === "function") type[member] = implementation[member];
            }
            if (name === "Font") {
                type.registerFont = fontClass => {
                    if (registeredFonts.has(fontClass)) return;
                    const font = new fontClass();
                    if (!(font instanceof type)) throw new TypeError("Classe de police ActionScript invalide.");
                    registeredFonts.set(fontClass, font);
                };
                type.enumerateFonts = () => [...registeredFonts.values()];
            }
            if (name === "TextField") {
                type.isFontCompatible = (fontName, style) => {
                    if (!["regular", "bold", "italic", "boldItalic"].includes(style))
                        throw new as3Errors.ArgumentError("Style de police invalide.", 2008);
                    return isEmbeddedTextFont(fontName, style) ||
                        [...registeredFonts.values()].some(font => font.fontType === "embedded" && font.fontStyle === style &&
                            font.fontName.toLowerCase() === String(fontName).toLowerCase());
                };
            }
            if (name === "FontDescription") {
                const fontOptions = (weight, posture) => {
                    if (!["normal", "bold"].includes(weight) || !["normal", "italic"].includes(posture))
                        throw new as3Errors.ArgumentError("Style de police invalide.", 2008);
                    return [weight === "bold", posture === "italic"];
                };
                type.isDeviceFontCompatible = (font, weight, posture) =>
                    deviceFontCompatible(font, ...fontOptions(weight, posture));
                type.isFontCompatible = (font, weight, posture) => {
                    const [bold, italic] = fontOptions(weight, posture);
                    const style = bold ? (italic ? "boldItalic" : "bold") : (italic ? "italic" : "regular");
                    return isCffFont(font, style);
                };
            }
            if (name === "Context3D") Object.defineProperty(type, "supportsVideoTexture", {
                get: () => typeof HTMLVideoElement !== "undefined" && typeof WebGLRenderingContext !== "undefined",
            });
            if (name === "LocalConnection") Object.defineProperty(type, "isSupported", {get: () => true});
            if (name === "Camera") {
                Object.defineProperty(type, "isSupported", {get: () => Boolean(navigator.mediaDevices?.getUserMedia)});
                type.getCamera = name => navigator.mediaDevices?.getUserMedia ? nativeObject("Camera",name) : null;
                Object.defineProperty(type, "names", {get: () => mediaNames.get("videoinput") ?? []});
            }
            if (name === "AudioDeviceManager") Object.defineProperties(type,{
                audioDeviceManager:{get:()=>nativeObject(name)},isSupported:{get:()=>typeof globalThis.AudioContext?.prototype.setSinkId==="function"}
            });
            if (name === "Microphone") {
                type.getEnhancedMicrophone = (index=-1) => navigator.mediaDevices?.getUserMedia ?
                    nativeObject("Microphone", index|0, true) : null;
                type.getMicrophone = (index = -1) => navigator.mediaDevices?.getUserMedia ?
                    nativeObject("Microphone", index | 0) : null;
                Object.defineProperties(type, {
                    names: {get: () => mediaNames.get("audioinput") ?? []},
                    isSupported: {get: () => Boolean(navigator.mediaDevices?.getUserMedia)},
                });
            }
            if (name === "NetConnection")
                Object.defineProperty(type, "defaultObjectEncoding", {
                    get: () => browserMedia.defaultObjectEncoding,
                    set: value => { browserMedia.defaultObjectEncoding = value; },
                });
            if (name === "ApplicationDomain") Object.defineProperties(type, {
                MIN_DOMAIN_MEMORY_LENGTH:{get:()=>minDomainMemoryLength}, currentDomain:{get:()=>mainDomain}});
            if (name === "NetStream") type.resetDRMVouchers = () => {
                if (networkHost.clearVouchers) networkHost.clearVouchers();
                else notifyHost("reset-drm-vouchers");
            };
            if (name === "SharedObject") {
                type.getLocal = (...args) => getLocalSharedObject(mainBundle?.source ?? documentUrl, ...args);
                type.getRemote = (...args) => getRemoteSharedObject(mainBundle?.source ?? documentUrl, ...args);
                type.deleteAll = url => sharedStorage(mainBundle?.source ?? documentUrl, url, true);
                type.getDiskUsage = url => sharedStorage(mainBundle?.source ?? documentUrl, url, false);
                Object.defineProperty(type, "preventBackup", {get:()=>preventBackup, set:value=>{
                    preventBackup = Boolean(value);
                    notifyHost("prevent-backup", preventBackup);
                }});
                Object.defineProperty(type, "defaultObjectEncoding", {
                    get: () => defaultSharedObjectEncoding,
                    set: value => { defaultSharedObjectEncoding = sharedEncoding(value); },
                });
            }
            if (name === "Vector3D") {
                for (const key of ["X_AXIS", "Y_AXIS", "Z_AXIS"]) Object.defineProperty(type, key, {get: () => Vector3D[key]});
                Object.assign(type, {distance: Vector3D.distance, angleBetween: Vector3D.angleBetween});
            }
            if (name === "Matrix3D") type.interpolate = Matrix3D.interpolate;
            if (name === "Point") {
                type.distance = (a, b) => Math.hypot(a.x - b.x, a.y - b.y);
                type.interpolate = (a, b, factor) => new Point(b.x + (a.x - b.x) * factor, b.y + (a.y - b.y) * factor);
                type.polar = (length, angle) => new Point(length * Math.cos(angle), length * Math.sin(angle));
            }
            const constants = platformConstants[platformQualifiedNames.get(name) ?? name];
            if (constants) installPlatformConstants(type, constants);
            if (name === "XML") installXmlSettings(type);
            if (event) type = new Proxy(type, {
                get(target, key, receiver) {
                    if (typeof key === "string" && !Reflect.has(target, key) && /^[A-Z][A-Z0-9_]*$/.test(key))
                        return classHooks.eventName(key);
                    return Reflect.get(target, key, receiver);
                },
            });
            nativeClasses.set(name, registerClass(type));
        }
        return nativeClasses.get(name);
    },
    nativeSymbol(name) {
        if (name === "SharedObject") return platformDefinition("flash.net.SharedObject");
        // The platform registry is shared by all movies. Do not retain
        // per-bundle symbols (domain, policy or navigation functions) here.
        const existing = platformDefinitions.get(name);
        if (existing !== undefined) return existing;
        const qualified = platformHasDefinition(name) ? name : qualifiedStaticSymbols.get(name);
        return qualified ? platformDefinition(qualified) : nativeSymbols[name];
    },
    event: (kind, ...args) => flashEvents.construct(kind, args),
    eventName: name => name === "CONTEXT3D_CREATE" ? "context3DCreate" :
        name.toLowerCase().replace(/_([a-z])/g, (_, letter) => letter.toUpperCase()),
    isType: (value, type) => {
        type = platformTypes.get(type) ?? vendorAliases.get(type) ?? type;
        if (type === "IExternalizable") return value instanceof IExternalizable;
        if (type === "IDynamicPropertyOutput") return value instanceof DynamicPropertyOutput;
        if (type === "IDynamicPropertyWriter") return typeof value?.writeDynamicProperties === "function";
        if (Object.hasOwn(services.types, type)) return value instanceof services.types[type];
        if (Object.hasOwn(globalizationClasses, type)) return value instanceof globalizationClasses[type];
        if (Object.hasOwn(flashText.classes, type)) return value instanceof flashText.classes[type];
        if (Object.hasOwn(as3Errors, type)) return value instanceof as3Errors[type];
        if (type === "EOFError") return value instanceof EOFError;
        if (type === "IOError") return value instanceof IOError;
        if (type.endsWith("Event")) return isEvent(value, type);
        if (type === "DisplayObject") return displayNodes.has(value);
        const displayed = displayTypes.get(value);
        const path = displayed === "GraphicsPath" || displayed === "GraphicsTrianglePath";
        if (type === "IGraphicsData") return graphicsPaintTypes.has(displayed) || path || displayed === "GraphicsStroke";
        if (type === "IGraphicsFill") return graphicsPaintTypes.has(displayed);
        if (type === "IGraphicsPath") return path;
        if (type === "IGraphicsStroke") return displayed === "GraphicsStroke";
        if (type === "IBitmapDrawable") return displayNodes.has(value) || bitmapDataViews.has(value);
        if (type === "NativeMenuItem") return displayed === "ContextMenuItem";
        if (type === "EventDispatcher" || type === "IEventDispatcher")
            return displayNodes.has(value) || eventDispatchers.has(value) || displayed === "Timer" || displayed === "LoaderInfo";
        if (type === "IDataInput") return value instanceof ByteArray || displayed === "Socket" || displayed === "URLStream";
        if (type === "IDataOutput") return value instanceof ByteArray || displayed === "Socket";
        if (type === "XMLNode") return value instanceof XMLNode;
        if (type === "XMLDocument") return value instanceof XMLDocument;
        if (displayed === "AVLoader" && ["Loader", "DisplayObjectContainer", "InteractiveObject"].includes(type)) return true;
        if (type === "Sprite") return displayed === "MovieClip" || displayed === "Sprite";
        if (type === "DisplayObjectContainer")
            return displayed === "MovieClip" || displayed === "Sprite" || displayed === "Loader" ||
                displayed === "TextLine" || value === stageView;
        if (type === "InteractiveObject")
            return ["MovieClip", "Sprite", "Loader", "SimpleButton", "TextField", "TextLine"].includes(displayed) || value === stageView;
        if (type === "BitmapFilter") return ["GlowFilter", "BlurFilter", "DropShadowFilter", "BevelFilter", "GradientGlowFilter", "GradientBevelFilter",
            "DisplacementMapFilter", "ColorMatrixFilter", "ConvolutionFilter", "ShaderFilter"].includes(displayed);
        if (type === "TextureBase") return ["Texture", "RectangleTexture", "CubeTexture", "VideoTexture"].includes(displayed);
        if (type === "Point") return value instanceof Point;
        if (type === "Rectangle") return value instanceof Rectangle;
        if (type === "Matrix") return value instanceof Matrix;
        if (type === "Matrix3D") return value instanceof Matrix3D;
        if (type === "Vector3D") return value instanceof Vector3D;
        if (type === "Namespace") return value instanceof Namespace;
        if (type === "QName") return value instanceof QName;
        if (type === "TextFormat") return value instanceof TextFormat;
        if (type === "TextRun") return value instanceof TextRun;
        if (type === "TextLineMetrics") return value instanceof TextLineMetrics;
        if (type === "ColorTransform") return value instanceof ColorTransform;
        if (type === "BitmapData") return bitmapDataViews.has(value);
        if (type === "ByteArray") return value instanceof ByteArray;
        if (type === "URLRequest") return value instanceof URLRequest;
        if (type === "URLRequestHeader") return value instanceof URLRequestHeader;
        if (type === "URLVariables") return value instanceof URLVariables;
        if (type === "SoundTransform") return value instanceof SoundTransform;
        if (type === "VideoStreamSettings") return value instanceof VideoStreamSettings;
        if (type === "SoundChannel") return browserMedia.isSoundChannel(value);
        if (type === "XML" || type === "XMLList") return isXml(value, type);
        return displayTypes.get(value) === type;
    },
    host: (chain, defs, bundle) => {
        const symbolOwner = chain.find(name => bundle?.symbols.has(name));
        const symbol = bundle?.symbols.get(symbolOwner);
        const base = defs[chain.at(-1)]?.base;
        if (Object.hasOwn(as3Errors, base)) return new as3Errors[base]();
        if (base === "flash.display.BitmapData") {
            const pixels = nativeObject("BitmapData", 1, 1, true, 0);
            pixels.linkedImage = linkedPixels.get(bundle.scene)?.get(symbol);
            return pixels;
        }
        if (base === "flash.utils.ByteArray") {
            const bytes = linkedBytes.get(bundle?.scene)?.get(symbol);
            if (!bytes && bundle?.scene.binary?.[symbol])
                throw new Error("Données binaires liées indisponibles : " + bundle.scene.binary[symbol].url);
            return new ByteArray(bytes, true);
        }
        if (symbol !== undefined) {
            if (bundle.scene.clips[symbol]) return makeLinkedClip(symbol, bundle);
            if (bundle.scene.buttons[symbol]) return makeLinkedButton(symbol, bundle);
            const sound = bundle.scene.audio[symbol];
            if (sound) {
                const view = browserMedia.embeddedSound(new URL(sound, bundle.page).href, bundle.scene.audioTiming?.[symbol]);
                displayTypes.set(view, "Sound");
                return view;
            }
        }
        if (base === "flash.events.Event") return inheritedEvent();
        if (base === "flash.events.EventDispatcher") return scriptDispatcher();
        if (base === "flash.display.Sprite" || base === "flash.display.MovieClip") return scriptSprite(base.split(".").pop());
        if (base === "flash.display.SimpleButton") return scriptButton();
        const native = base?.split(".").pop();
        if (native === "Loader" || native === "AVLoader") return tagNative(scriptLoader(bundle), native);
        if (native === "Timer") return nativeObject("Timer", 0);
        if (native === "Font") return nativeObject(native, bundle?.scene.fontClasses?.[chain[0]]);
        if (native === "AccessibilityImplementation") return nativeObject(native);
        if (["Shape", "Bitmap", "TextField", "Socket", "XMLSocket", "URLLoader", "LocalConnection", "Sound", "ByteArray"].includes(native))
            return nativeObject(native);
        return null;
    },
    initializeBase: (base, host, args) => {
        if (host instanceof Error) initializeError(host, args[0], args[1]);
        if (base === "flash.events.Event") host?.initialize(...args);
        if (base === "flash.display.BitmapData" && host) {
            const image = host.linkedImage;
            if (image) host.initialize(image.naturalWidth, image.naturalHeight, true, 0, image);
            else host.initialize(...args);
            delete host.linkedImage;
        }
        if (base === "flash.display.Bitmap" && host) {
            host.bitmapData = args[0] ?? null;
            host.pixelSnapping = args[1] ?? "auto";
            host.smoothing = Boolean(args[2]);
        }
        if (base === "flash.utils.Timer" && host) {
            host.delay = Number(args[0]);
            host.repeatCount = args[1] ?? 0;
        }
        if (base === "flash.display.SimpleButton" && host)
            for (const [index, property] of ["upState", "overState", "downState", "hitTestState"].entries())
                if (index < args.length) host[property] = args[index];
        if (host && args[0] && (base === "flash.net.Socket" || base === "flash.net.XMLSocket")) host.connect(...args);
        if (host && args[0] && (base === "flash.media.Sound" || base === "flash.net.URLLoader")) host.load(...args);
    },
};
function makeBundle(scene, actions, definitions, page, address = page, wasm = undefined) {
    const bundle = { id: bundleSequence++, scene, actions, page, wasm, symbols: new Map(), initialized: new Set(), assetKeys: new Map(),
        source: new URL(scene.workspace?.source ?? address, page) };
    bundle.permissions = moviePermissions(bundle.source);
    let security;
    for (const [id, clip] of Object.entries(scene.clips))
        if (id !== "0" && clip.type && !bundle.symbols.has(clip.type)) bundle.symbols.set(clip.type, Number(id));
    for (const [id, button] of Object.entries(scene.buttons ?? {}))
        if (button.type && !bundle.symbols.has(button.type)) bundle.symbols.set(button.type, Number(id));
    for (const [id, asset] of Object.entries(scene.assets))
        if (asset.type && !bundle.symbols.has(asset.type)) bundle.symbols.set(asset.type, Number(id));
    for (const [id, asset] of Object.entries(scene.binary ?? {}))
        if (!bundle.symbols.has(asset.type)) bundle.symbols.set(asset.type, Number(id));
    for (const [name, id] of Object.entries(scene.soundClasses ?? {})) bundle.symbols.set(name, id);
    bundle.classes = new ConvertedClasses(definitions, {
        ...classHooks,
        wasm,
        host: (chain, defs) => classHooks.host(chain, defs, bundle),
        native: (name, ...args) => bundleNative(bundle, name, args),
        memory: () => memoryOf(bundle.domain ?? mainDomain).operations,
        nativeSymbol(name) {
            if (name === "SharedObject" || name === "flash.net.SharedObject") return sharedObjectTypeFor(bundle);
            if (name === "Security" || name === "flash.system.Security")
                return security ??= Object.assign(Object.create(classHooks.nativeSymbol("Security")), bundle.permissions.declarations);
            if (name === "navigateToURL")
                return (request, target) => browserMedia.navigate(request, target, value => movieAddress(value, bundle));
            if (name === "getDefinitionByName") return value => {
                const key = String(value).replace("::", ".");
                return bundle.classes.has(key) ? loadedDefinition(bundle.classes, key) : (bundle.domain ?? mainDomain).getDefinition(key);
            };
            if (name === "ApplicationDomain") return { MIN_DOMAIN_MEMORY_LENGTH: minDomainMemoryLength, currentDomain: bundle.domain ?? mainDomain };
            return classHooks.nativeSymbol(name);
        },
    });
    return bundle;
}
function bundleNative(bundle, name, args) {
    if (name === "Loader" || name === "AVLoader") return tagNative(scriptLoader(bundle), name);
    let value;
    if (name === "URLLoader")
        value = browserMedia.urlLoader(args[0], httpAddress,
            (request, url) => moviePage(String(request?.url ?? request), url, bundle),
            linkedMovieReference);
    else if (name === "Sound") value = browserMedia.sound(args[0]);
    else if (name === "NetConnection") value = browserMedia.netConnection(value => httpAddress(value, bundle.source));
    else if (name === "NetStream") value = browserMedia.netStream(args[0], args[1], value => httpAddress(value, bundle.source));
    else if (name === "FileReference") value = browserMedia.fileReference(value => movieAddress(value, bundle));
    else return nativeObject(name, ...args);
    displayTypes.set(value, name);
    return value;
}
const mainDomain = applicationDomain();

)JS" R"JS(const contextMenus = new WeakMap();
const menuBuiltInFlags = ["forwardAndBack", "loop", "play", "print", "quality", "rewind", "save", "zoom"];
const menuClipboardFlags = ["clear", "copy", "cut", "paste", "selectAll"];

function installContextMenuProperty(view, node) {
    Object.defineProperty(view, "contextMenu", {
        get: () => contextMenus.get(node) ?? null,
        set: value => { if (value == null) contextMenus.delete(node); else contextMenus.set(node, value); },
    });
}

function contextMenuFlags(name, keys, initial) {
    const flags = {clone() {
        const copy = nativeObject(name);
        for (const key of keys) copy[key] = flags[key];
        return copy;
    }};
    for (const key of keys) {
        let value = initial === true || initial === key;
        Object.defineProperty(flags, key, {
            enumerable: true,
            get: () => value,
            set: next => { value = Boolean(next); },
        });
    }
    return flags;
}

function scriptContextMenuItem(caption = null, separatorBefore = false, enabled = true, visible = true) {
    const view = scriptDispatcher();
    const fields = {caption, separatorBefore, enabled, visible};
    for (const [key, initial] of Object.entries(fields)) {
        const convert = key === "caption" ? value => value == null ? null : String(value) : Boolean;
        let value = convert(initial);
        Object.defineProperty(view, key, {get: () => value, set: next => { value = convert(next); }});
    }
    view.clone = () => nativeObject("ContextMenuItem", view.caption, view.separatorBefore, view.enabled, view.visible);
    return view;
}

function scriptContextMenu() {
    const view = Object.assign(scriptDispatcher(), {
        builtInItems: nativeObject("ContextMenuBuiltInItems"),
        clipboardItems: nativeObject("ContextMenuClipboardItems"),
        customItems: [],
        link: null,
        hideBuiltInItems() {
            for (const key of menuBuiltInFlags) if (view.builtInItems) view.builtInItems[key] = false;
        },
        clone() {
            const copy = nativeObject("ContextMenu");
            copy.builtInItems = view.builtInItems?.clone() ?? null;
            copy.clipboardItems = view.clipboardItems?.clone() ?? null;
            copy.clipboardMenu = view.clipboardMenu;
            copy.customItems = view.customItems?.map(item => item?.clone?.() ?? null) ?? null;
            copy.link = view.link;
            return copy;
        },
    });
    let clipboardMenu = false;
    Object.defineProperty(view, "clipboardMenu", {
        get: () => clipboardMenu, set: value => { clipboardMenu = Boolean(value); },
    });
    return view;
}

const defaultMenu={builtInItems:Object.fromEntries(menuBuiltInFlags.map(key=>[key,true]))};
let closeContextMenu, loopFromMenu = true;
function contextMenuActions(menu, target, owner, event) {
    const actions = [];
    const label = (english, french) => (navigator.language||document.documentElement.lang).startsWith("fr") ? french : english;
    const add = (caption, run, separator = false, enabled = true) => actions.push({caption, run, separator, enabled});
    const notify = item => item.dispatchEvent(flashEvents.construct("ContextMenuEvent",
        ["menuItemSelect", false, false, target, owner]));
    const normalize = caption => caption.toLowerCase().replace(/[^\p{L}\p{N}]+/gu, "");
    const captions = new Set("Save|Zoom In|Zoom Out|100%|Show All|Quality|Play|Loop|Rewind|Forward|Back|About|Print|Cut|Copy|Paste|Delete|Select All|Open|Open in new window|Copy link".split("|").map(normalize));
    for (const item of (menu.customItems ?? []).slice(0, 15)) {
        if (displayTypes.get(item) !== "ContextMenuItem") continue;
        const caption = item.caption?.replace(/[\p{Cc}]/gu, "").trim() ?? "", key = normalize(caption);
        if (!key || caption.length > 100 || captions.has(key) || /adobe|macromedia|flashplayer|settings/.test(key)) continue;
        captions.add(key);
        if (item.visible) add(caption, () => { if (item.enabled) notify(item); }, item.separatorBefore, item.enabled);
    }
    const input = event.target.closest?.('[contenteditable]:not([contenteditable="false"]),input,textarea');
    const field = displayTypes.get(target) === "TextField";
    const selectable = field && (target.selectable || target.type === "input");
    const clipboard = menu.clipboardItems;
    if (menu.link) {
        let url;
        try { url = mainBundle ? movieAddress(menu.link.url, mainBundle) : httpAddress(menu.link.url); }
        catch { /* Invalid links do not remove the custom commands. */ }
        if (url) {
            add(label("Open link", "Ouvrir le lien"), () => window.open(url.href, "_blank", "noopener"), true);
            if (navigator.clipboard?.writeText)
                add(label("Copy link", "Copier le lien"), () => navigator.clipboard.writeText(url.href));
        }
    } else if (selectable || menu.clipboardMenu) {
        const editable = Boolean(input && target.type === "input");
        const choices = [
            ["cut", label("Cut", "Couper"), editable], ["copy", label("Copy", "Copier"), selectable],
            ["paste", label("Paste", "Coller"), editable && Boolean(navigator.clipboard?.readText)],
            ["clear", label("Delete", "Supprimer"), editable], ["selectAll", label("Select all", "Tout sélectionner"), selectable],
        ];
        let first = true;
        for (const [key, caption, available] of choices) {
            if (!(field ? available : clipboard?.[key])) continue;
            const run = () => {
                if (field && key === "selectAll") { target.setSelection(0, target.length); return; }
                input?.focus({preventScroll: true});
                if (key === "paste") {
                    if (input && navigator.clipboard?.readText)
                        return navigator.clipboard.readText().then(text => {
                            if (document.activeElement === input) document.execCommand("insertText", false, text);
                        });
                    return;
                }
                document.execCommand(key === "clear" ? "delete" : key);
            };
            add(caption, run, first);
            first = false;
        }
    } else if (stageView.showDefaultContextMenu && menu.builtInItems && root) {
        const flags = menu.builtInItems;
        const [left, top, width, height] = data.viewBox;
        const box = stage.viewBox.baseVal;
        const zoom = width / box.width;
        const changeZoom = scale => {
            const point = new DOMPoint(event.clientX,event.clientY).matrixTransform(stage.getScreenCTM().inverse());
            const w = width/scale, h = height/scale;
            const x = Math.min(left+width-w, Math.max(left,point.x-(point.x-box.x)*w/box.width));
            const y = Math.min(top+height-h, Math.max(top,point.y-(point.y-box.y)*h/box.height));
            stage.setAttribute("viewBox",[x,y,w,h].join(" "));
            invalidateViewport();
        };
        if (flags.zoom) {
            add(label("Zoom In", "Zoom avant"), () => changeZoom(Math.min(16,zoom*2)), true, zoom < 16);
            add(label("Zoom Out", "Zoom arrière"), () => changeZoom(Math.max(1,zoom/2)), false, zoom > 1);
            add(label("Show All", "Tout afficher"), () => changeZoom(1), false, zoom !== 1);
        }
        if (flags.quality) {
            const modes = [["low",label("Low","Faible")],["medium",label("Medium","Moyenne")],["high",label("High","Supérieure")]];
            actions.push({caption:label("Quality","Qualité"),separator:true,submenu:modes.map(([mode,caption])=>({
                caption,radio:true,checked:stageView.quality===mode,run:()=>{stageView.quality=mode;}
            }))});
        }
        if (root.data.frames.length > 1) {
            if (flags.play) actions.push({caption:label("Play","Lire"),checked:root.playing,separator:true,
                run:()=>root.playing?root.stop():root.play()});
            if (flags.loop) actions.push({caption:label("Loop","En boucle"),checked:loopFromMenu,separator:!flags.play,
                run:()=>{loopFromMenu=!loopFromMenu;}});
            if (flags.rewind) add(label("Rewind", "Rembobiner"), () => root.jump(1, root.playing), true, root.frame>1);
            if (flags.forwardAndBack) {
                add(label("Forward", "Avancer"), () => root.jump(root.frame + 1, false), false, root.frame<root.data.frames.length);
                add(label("Back", "Reculer"), () => root.jump(root.frame - 1, false), false, root.frame>1);
            }
        }
        if (flags.print) add(label("Print…", "Imprimer…"), () => window.print(), true);
    }
    return actions;
}

)JS" R"JS(function menuAt(node) {
    let owner,target,menu;
    for (; node; node=node.parentElement) {
        const view=displayViews.get(node);
        if (view && classHooks.isType(view,"InteractiveObject")) {
            if (node.hasAttribute("data-flash-no-children")) target=owner=menu=null;
            if (view.mouseEnabled!==false) {
                target??=view;
                if (!menu && contextMenus.has(node)) {
                    owner=view;
                    menu=contextMenus.get(node);
                }
            }
        }
        if (node===stage) break;
    }
    return {target:target??owner??stageView,owner,menu};
}

// Route non-primary buttons independently. A secondary click must not trigger an AS3 mouseDown.
for (const [source, action] of [["mousedown","MouseDown"],["mouseup","MouseUp"],["auxclick","Click"]]) {
    stage.addEventListener(source,event=>{
        if (!(event instanceof MouseEvent) || (event.button!==2 && event.button!==1)) return;
        event.stopImmediatePropagation();
        const name=(event.button===2?"right":"middle")+action;
        if(!event.target.dispatchEvent(new MouseEvent(name,event)))event.preventDefault();
    },true);
}
stage.addEventListener("contextmenu", event => {
    closeContextMenu?.(false);
    event.preventDefault();
    const {target,owner,menu}=menuAt(event.target);
    if (!event.target.dispatchEvent(new MouseEvent("contextMenu",{
        bubbles:true,cancelable:true,clientX:event.clientX,clientY:event.clientY,button:event.button,
        buttons:event.buttons,ctrlKey:event.ctrlKey,shiftKey:event.shiftKey,altKey:event.altKey,metaKey:event.metaKey
    }))) return;
    if(menu) menu.dispatchEvent(flashEvents.construct("ContextMenuEvent", ["menuSelect", false, false, target, owner]));
    const actions=contextMenuActions(menu??defaultMenu,target,owner,event);
    if (!actions.length) return;
    const rect=event.target.getBoundingClientRect();
    const keyboard=!event.clientX && !event.clientY && event.button!==2;
    closeContextMenu=openPopupMenu(actions,keyboard?rect.left:event.clientX,keyboard?rect.bottom:event.clientY,
        "SWF Nova",()=>{closeContextMenu=null;},scriptProblem);
});

const loaderInfo = scriptLoaderInfo(null, location.href, Object.fromEntries(new URLSearchParams(location.search)));
const stageView = Object.assign(Object.create(null), eventView(stage));
stageView.loaderInfo = loaderInfo;
const stageContent = element("g");
stageContent.setAttribute("data-flash-stage-content", "");
art.before(stageContent);
stageContent.append(art);
const stageChildren = displayChildren(stageContent, () => stageView);
displayLists.set(stage, stageChildren);
for (const name of ["addChild", "addChildAt", "getChildAt", "getChildByName", "getChildIndex", "getObjectsUnderPoint",
    "areInaccessibleObjectsUnderPoint", "removeChild", "removeChildAt", "removeChildren", "setChildIndex",
    "stopAllMovieClips", "swapChildren", "swapChildrenAt"]) stageView[name] = stageChildren[name];
let showDefaultContextMenu = true;
Object.defineProperty(stageView, "showDefaultContextMenu", {
    get: () => showDefaultContextMenu, set: value => { showDefaultContextMenu = Boolean(value); },
});
Object.defineProperty(stageView, "contextMenu", {
    get: () => null,
    set: () => { throw new as3Errors.Error("Le menu contextuel doit être affecté à un objet de la scène.", 2071); },
});
Object.defineProperty(stageView, "tabChildren", {get: () => true, set() {}});

)JS" R"JS(function installStageDisplayControls(view, content) {
    const restricted = name => { throw new as3Errors.Error("La propriété " + name + " ne peut pas être modifiée sur Stage.", 2071); };
    Object.defineProperty(view, "metaData", displayMetadata());
    const inherited = {
        accessibilityImplementation: null, accessibilityProperties: null, alpha: 1, blendMode: "normal",
        cacheAsBitmap: false, focusRect: null, mask: null, mouseEnabled: true, name: null, opaqueBackground: null,
        rotation: 0, rotationX: 0, rotationY: 0, rotationZ: 0, scale9Grid: null,
        scaleX: 1, scaleY: 1, scaleZ: 1, scrollRect: null, tabEnabled: false, tabIndex: -1,
        visible: true, x: 0, y: 0, z: 0,
    };
    const transform = displayTransform(stage, undefined, () => restricted("transform"));
    const readers = Object.fromEntries(Object.entries(inherited).map(([name, value]) => [name, () => value]));
    Object.assign(readers, {
        filters: () => [],
        width: () => localDisplayBounds(content).width / 20,
        height: () => localDisplayBounds(content).height / 20,
        textSnapshot: () => restricted("textSnapshot"),
        transform: () => transform,
    });
    for (const [name, read] of Object.entries(readers))
        Object.defineProperty(view, name, {get: read, set: () => restricted(name)});

    const initialScale = devicePixelRatio;
    const isFullScreen = () => document.fullscreenElement === stage;
    const canFullScreen = () => Boolean(document.fullscreenEnabled && stage.requestFullscreen);
    let requestMode = "fullScreen", sourceRect = null, savedViewport = null, mouseChildren = true;
    function updateFullscreen() {
        const active = isFullScreen(), interactive = active && requestMode === "fullScreenInteractive";
        if (active && sourceRect) {
            savedViewport ??= stage.getAttribute("viewBox");
            stage.setAttribute("viewBox", [sourceRect.x, sourceRect.y, sourceRect.width, sourceRect.height]
                .map(value => value * 20).join(" "));
        } else if (savedViewport !== null) {
            stage.setAttribute("viewBox", savedViewport);
            savedViewport = null;
        }
        invalidateViewport();
        view.dispatchEvent(flashEvents.construct("FullScreenEvent", ["fullScreen", false, false, active, interactive]));
        if (interactive) view.dispatchEvent(flashEvents.construct("FullScreenEvent",
            ["fullScreenInteractiveAccepted", false, false, true, true]));
    }

    document.addEventListener("fullscreenchange", updateFullscreen);
    Object.defineProperties(view, {
        local3DToGlobal: {value: point => projectDisplayPoint(stage, point)},
        globalToLocal3D: {value: point => unprojectDisplayPoint(stage, point)},
        allowsFullScreen: {get: canFullScreen},
        allowsFullScreenInteractive: {get: canFullScreen},
        fullScreenWidth: {get: () => screen.width},
        fullScreenHeight: {get: () => screen.height},
        browserZoomFactor: {get: () => devicePixelRatio / initialScale * (window.visualViewport?.scale ?? 1)},
        contentsScaleFactor: {get: () => devicePixelRatio},
        displayState: {
            get: () => isFullScreen() ? requestMode : "normal",
            set(value) {
                if (!["normal", "fullScreen", "fullScreenInteractive"].includes(value))
                    throw new as3Errors.ArgumentError("État d’affichage de la scène invalide.", 2008);
                if (value === "normal") {
                    if (isFullScreen()) document.exitFullscreen().catch(scriptProblem);
                    return;
                }
                if (isFullScreen()) { requestMode = value; return; }
                if (!canFullScreen() || (navigator.userActivation && !navigator.userActivation.isActive))
                    throw new as3Errors.SecurityError("Le plein écran exige une action de l’utilisateur.", 2152);
                requestMode = value;
                stage.requestFullscreen().catch(scriptProblem);
            },
        },
        fullScreenSourceRect: {
            get: () => sourceRect?.clone() ?? null,
            set(value) {
                if (isFullScreen()) return;
                if (value != null && (!(value.width > 0) || !(value.height > 0) ||
                    ![value.x, value.y, value.width, value.height].every(Number.isFinite)))
                    throw new as3Errors.ArgumentError("Rectangle de plein écran invalide.", 2008);
                sourceRect = value == null ? null : new Rectangle(value.x, value.y, value.width, value.height);
            },
        },
        softKeyboardRect: {get() {
            const box = navigator.virtualKeyboard?.boundingRect;
            if (!box?.width || !box.height) return new Rectangle();
            const from = positionIn(stage, box.left, box.top), to = positionIn(stage, box.right, box.bottom);
            return new Rectangle(from.x, from.y, to.x - from.x, to.y - from.y);
        }},
        mouseLock: {
            get: () => document.pointerLockElement === stage,
            set(value) {
                if (!value) {
                    if (document.pointerLockElement === stage) document.exitPointerLock();
                    return;
                }
                if (!isFullScreen() || !stage.requestPointerLock)
                    throw new as3Errors.Error("Le verrouillage de la souris exige le plein écran.", 3707);
                Promise.resolve(stage.requestPointerLock()).catch(scriptProblem);
            },
        },
        mouseChildren: {
            get: () => mouseChildren,
            set(value) {
                mouseChildren = Boolean(value);
                stage.toggleAttribute("data-flash-no-children", !mouseChildren);
            },
        },
        isFocusInaccessible: {value: () => false},
        colorCorrectionSupport: {get: () => "unsupported"},
        colorCorrection: {get: () => "default", set(value) {
            if (!["default", "on", "off"].includes(value))
                throw new as3Errors.ArgumentError("Correction des couleurs invalide.", 2008);
        }},
        color: {
            get() {
                const fill = background.getAttribute("fill") ?? "#fff";
                const hex = fill.length === 4 ? fill.slice(1).replace(/./g, digit => digit + digit) : fill.slice(1);
                return (0xff000000 | parseInt(hex, 16)) >>> 0;
            },
            set(value) { background.setAttribute("fill", "#" + (value & 0xffffff).toString(16).padStart(6, "0")); },
        },
    });
}
installStageDisplayControls(stageView, stageContent);
let stage3DSurfaces;
function stage3DSurface() {
    const surface = scriptDispatcher();
    const layer = element("foreignObject", {"pointer-events": "none"});
    let context = null, x = 0, y = 0, visible = true, request = 0;
    const update = () => {
        layer.setAttribute("x", x * 20);
        layer.setAttribute("y", y * 20);
        layer.setAttribute("display", visible ? "inline" : "none");
    };
    Object.defineProperties(surface, {
        context3D: {get: () => context},
        x: {get: () => x, set: value => { x = Number(value) || 0; update(); }},
        y: {get: () => y, set: value => { y = Number(value) || 0; update(); }},
        visible: {get: () => visible, set: value => { visible = Boolean(value); update(); }},
    });
    surface.requestContext3D = async (mode = "auto", profile = "baseline") => {
        const serial = ++request;
        try {
            if (mode !== "auto" || !["baseline", "baselineConstrained"].includes(profile))
                throw new Error("Profil Stage3D non pris en charge.");
            await Promise.resolve();
            if (serial !== request) return;
            if (context) context.dispose();
            const canvas = document.createElement("canvas");
            canvas.style.cssText = "display:block;width:100%;height:100%";
            const created = createContext(canvas, () => {
                if (context === created) { context = null; layer.remove(); layer.replaceChildren(); }
            }, tagNative, profile, {
                dispatcher: scriptDispatcher, bitmap: value => bitmapDataViews.get(value),
                camera: value => cameraFeeds.get(value), stream: value => browserMedia.streamFeed(value),
                ready: (view, video) => view.dispatchEvent(video ?
                    flashEvents.construct("VideoTextureEvent", ["renderState", false, false, "accelerated", null]) :
                    flashEvents.construct("Event", ["textureReady"])),
            });
            if (!created) throw new Error("WebGL indisponible.");
            context = tagNative(created, "Context3D");
            const configure = created.configureBackBuffer;
            created.configureBackBuffer = (width, height, ...options) => {
                configure(width, height, ...options);
                layer.setAttribute("width", canvas.width * 20);
                layer.setAttribute("height", canvas.height * 20);
            };
            layer.replaceChildren(canvas);
            stageContent.before(layer);
            update();
            surface.dispatchEvent(scriptEvent("context3DCreate"));
        } catch (error) {
            if (serial === request) surface.dispatchEvent(scriptEvent("error", false, false, {text: error.message}, "ErrorEvent"));
        }
    };
    surface.requestContext3DMatchingProfiles = profiles =>
        surface.requestContext3D("auto", Array.from(profiles ?? []).find(profile => profile === "baseline" ||
            profile === "baselineConstrained") ?? "");
    displayTypes.set(surface, "Stage3D");
    return surface;
}
let stageQuality = "high", stageFrameRate, focusRequest, stageFocusRect = true;
function focusDisplayObject(view) {
    if (typeof view.focus === "function" && view.focus() !== false) return true;
    const node = displayNodes.get(view);
    if (!node?.isConnected || (displayTypes.get(view) === "TextField" && view.type === "input")) return false;
    if (!node.hasAttribute("tabindex")) node.tabIndex = -1;
    node.focus({preventScroll: true});
    return document.activeElement === node;
}

function moveKeyboardFocus(event) {
    const candidates = [];
    const visit = view => {
        const node = displayNodes.get(view);
        if (!node?.isConnected || node.getAttribute("display") === "none" || maskSources.has(node) ||
            node.parentElement?.localName === "mask") return;
        if (view.tabEnabled && view.enabled !== false && view.mouseEnabled !== false) candidates.push(view);
        if (view.tabChildren !== false) for (const child of displayChildrenOf(view, node)) visit(child);
    };
    for (const view of stageChildren.order) visit(view);
    const indexed = candidates.filter(view => view.tabIndex >= 0);
    let order;
    if (indexed.length) order = indexed.sort((left, right) => left.tabIndex - right.tabIndex);
    else {
        order = candidates.map(view => ({view, position: displayNodes.get(view).getBoundingClientRect()}))
            .sort((left, right) => left.position.top - right.position.top || left.position.left - right.position.left)
            .map(entry => entry.view);
    }
    if (!order.length) return;
    const previous = stageView.focus, index = order.indexOf(previous);
    const next = index < 0 ? order[event.shiftKey ? order.length - 1 : 0] :
        order[(index + (event.shiftKey ? -1 : 1) + order.length) % order.length];
    event.preventDefault();
    const change = flashEvents.construct("FocusEvent", ["keyFocusChange", true, true, next, event.shiftKey, 9]);
    if ((previous ?? stageView).dispatchEvent(change)) stageView.focus = next;
}

stage.addEventListener("keydown", event => {
    if (event.key === "Tab" && !event.defaultPrevented && !event.altKey && !event.ctrlKey && !event.metaKey)
        moveKeyboardFocus(event);
});
stageView.contains = view => {
    const node = displayNodes.get(view);
    return Boolean(node && stage.contains(node));
};
stageView.invalidate = () => { renderRequested = true; };
Object.defineProperties(stageView, {
    constructor: {get: () => null, set() {}},
    displayContextInfo: {get: () => null},
    wmodeGPU: {get: () => false},
    stageVideos: {get: () => stageVideoSurfaces ??= Object.freeze([nativeObject("StageVideo")])},
    numChildren: {get: () => stageChildren.order.length},
    stageFocusRect: {get: () => stageFocusRect, set(value) {
        stageFocusRect = Boolean(value);
        stage.toggleAttribute("data-flash-no-focus-ring", !stageFocusRect);
    }},
    stage3Ds: {get: () => stage3DSurfaces ??= Object.freeze([stage3DSurface()])},
    quality: { get: () => stageQuality, set: value => {
        const mode = String(value).toLowerCase();
        if (stageQuality !== mode) { stageQuality = mode; stage.dataset.flashQuality = mode; }
    } },
    focus: { get: () => {
        if (nextFocus) return nextFocus.view;
        const active = document.activeElement;
        return active === stage ? displayObjectFor(pointerEditor?.node) : displayObjectFor(active);
    },
        set: view => {
            const request = {};
            focusRequest = request;
            if (!view) stage.focus({ preventScroll: true });
            else if (!focusDisplayObject(view)) requestAnimationFrame(() => {
                if (focusRequest === request) focusDisplayObject(view);
            });
        } },
    mouseX: { get: () => positionIn(stage).x },
    mouseY: { get: () => positionIn(stage).y },
    stageWidth: { get: () => data.viewBox[2] / 20 },
    stageHeight: { get: () => data.viewBox[3] / 20 },
    frameRate: {
        get: () => stageFrameRate ?? data.fps,
        set: value => {
            const rate = Number(value);
            if (Number.isFinite(rate)) stageFrameRate = Math.max(0.01, Math.min(1000, rate));
        },
    },
});
displayViews.set(stage, stageView);
displayNodes.set(stageView, stage);
displayTypes.set(stageView, "Stage");

)JS" R"JS(const legacyOwners = new WeakMap(), legacyFields = new WeakMap();
const legacyLoads = new WeakMap();
let draggedLegacy;
stage.addEventListener("pointermove", () => {
    if (!draggedLegacy) return;
    const { clip, parent, dx, dy, bounds } = draggedLegacy;
    if (clip.detached) { draggedLegacy = null; return; }
    const point = positionIn(parent);
    if (!point) return;
    const x = point.x + dx, y = point.y + dy;
    clip.view.x = bounds ? Math.max(bounds[0], Math.min(bounds[2], x)) : x;
    clip.view.y = bounds ? Math.max(bounds[1], Math.min(bounds[3], y)) : y;
});
function bindLegacyField(clip, field, variable) {
    const {owner, name} = legacy.binding(clip, variable);
    if (!owner) return;
    let names = legacyFields.get(owner);
    if (!names) legacyFields.set(owner, names = new Map());
    let fields = names.get(name);
    if (!fields) names.set(name, fields = new Set());
    fields.add(new WeakRef(field));
    if (Object.hasOwn(owner.variables, name)) field.text = String(owner.variables[name] ?? "");
}
// AVM1 exposes these through Stage. Change the SVG viewport only after an
// explicit request, preserving the initial framing and the full-screen crop.
let legacyAlign = "", legacyScale = "showAll", legacyResizing = false;
function updateLegacyViewport() {
    if (!data || document.fullscreenElement === stage && stageView.fullScreenSourceRect) return;
    const [x,y,w,h] = data.viewBox;
    const align = (a,b) => legacyAlign.includes(a) ? 0 : legacyAlign.includes(b) ? 1 : .5;
    const ax = align("L","R"), ay = align("T","B");
    const anchor = f => ["Min","Mid","Max"][f*2];
    let box = data.viewBox, aspect = "x"+anchor(ax)+"Y"+anchor(ay)+(legacyScale==="noBorder" ? " slice" : " meet");
    if (legacyScale === "exactFit") aspect = "none";
    if (legacyScale === "noScale" && stage.clientWidth && stage.clientHeight) {
        const width = stage.clientWidth * 20, height = stage.clientHeight * 20;
        box = [x+(w-width)*ax, y+(h-height)*ay, width, height];
    }
    stage.setAttribute("viewBox",box.join(" "));
    stage.setAttribute("preserveAspectRatio",aspect);
    invalidateViewport();
}
const legacyStage = Object.create(stageView, {
    align:{get:()=>legacyAlign,set(value) {
        legacyAlign = String(value).toUpperCase().replace(/[^TLBR]/g,"");
        updateLegacyViewport();
    }},
    scaleMode:{get:()=>legacyScale,set(value) {
        const mode = ["showAll","noBorder","noScale","exactFit"].find(n => n.toLowerCase()===String(value).toLowerCase());
        if (!mode) return;
        legacyScale = mode;
        if (!legacyResizing && mode === "noScale") {
            legacyResizing = true;
            window.addEventListener("resize", () => { if (legacyScale === "noScale") updateLegacyViewport(); });
        }
        updateLegacyViewport();
    }},
    stageWidth:{get:()=> legacyScale === "noScale" ? stage.clientWidth : stageView.stageWidth},
    stageHeight:{get:()=> legacyScale === "noScale" ? stage.clientHeight : stageView.stageHeight}
});
// AS2 uses callbacks and broadcasts, while the browser services dispatch events.
// Wrap each instance, leaving the underlying AS3 classes and prototypes intact.
function legacyNetwork(clip, broadcast) {
    const source = clip.bundle.source;
    const status = view => {
        view.addEventListener("netStatus",event=>view.onStatus?.(event.info));
        view.addEventListener("asyncError",event=>view.onStatus?.({level:"error", description:event.text}));
        return view;
    };
    const version = clip.bundle.scene.swfVersion;
    function NetConnection() {
        return status(browserMedia.netConnection(value=>httpAddress(value,source),true));
    }
    function NetStream(connection) {
        const stream = status(browserMedia.netStream(connection,undefined,value=>httpAddress(value,source),version));
        const pause = stream.pause.bind(stream);
        // togglePause delegates to this.pause, so retain the original unwrapped methods.
        const toggle = stream.togglePause.bind({pause, resume:stream.resume.bind(stream)});
        stream.pause = state => state == null ? toggle() : state ? pause() : stream.resume();
        stream.attachVideo = camera => stream.attachCamera(camera);
        return stream;
    }
    function LocalConnection() {
        const local = nativeObject("LocalConnection"), domain = local.domain;
        local.domain = () => domain;
        if (version < 10) delete local.isPerUser;
        else local.isPerUser = false;
        local.addEventListener("status",event=>local.onStatus?.({code:event.code,level:event.level}));
        return local;
    }
    function XMLSocket(host,port) {
        const socket = nativeObject("XMLSocket");
        const connect = socket.connect.bind(socket);
        socket.connect = (host,port) => { connect(host ?? source.hostname,port); return true; };
        socket.getTimeout = () => socket.timeout;
        socket.setTimeout = value => { socket.timeout = Math.max(0,value|0); };
        socket.onData = text => socket.onXML?.(new XMLDocument(text));
        socket.addEventListener("data",event=>socket.onData?.(event.data));
        socket.addEventListener("connect",()=>socket.onConnect?.(true));
        socket.addEventListener("ioError",()=>socket.onConnect?.(false));
        socket.addEventListener("close",()=>socket.onClose?.());
        if (host != null) socket.connect(host,port);
        return socket;
    }
    const shared = new WeakMap();
    function sharedObject(view) {
        if (shared.has(view)) return shared.get(view);
        const api = Object.create(view);
        api.getSize = () => view.size;
        api.flush = (...args) => view.flush(...args) === "flushed" ? true : "pending";
        api.setFps = value => { view.fps = Number(value); };
        api.connect = (...args) => { if (!view.connect) return false; view.connect(...args); return true; };
        api.close = () => view.close?.();
        api.send = (...args) => view.send?.(...args);
        view.addEventListener("sync",event=>api.onSync?.(event.changeList));
        view.addEventListener("netStatus",event=>api.onStatus?.(event.info));
        if ("client" in view) view.client = api;
        shared.set(view,api);
        return api;
    }
    function SharedObject() {}
    SharedObject.getDiskUsage = url => sharedStorage(source,url,false);
    SharedObject.deleteAll = url => sharedStorage(source,url,true);
    SharedObject.getLocal = (...args) => sharedObject(getLocalSharedObject(source,...args));
    SharedObject.getRemote = (...args) => sharedObject(getRemoteSharedObject(source,...args));
    const file = type => function LegacyFile() {
        const view = broadcast(type === "FileReference" && legacyBrowser ?
            browserMedia.fileReference(undefined,null,true) : nativeObject(type));
        // The dispatcher owns its event methods. Inherit the AVM1 methods so
        // changes to the prototype also reach previously constructed files.
        if (type === "FileReference") Object.setPrototypeOf(view,LegacyFile.prototype);
        for (const name of ["select","cancel","complete","open","httpStatus","ioError","securityError","progress"]) {
            const method = {ioError:"onIOError",httpStatus:"onHTTPError"}[name] ?? "on"+name[0].toUpperCase()+name.slice(1);
            view.addEventListener(name,event=>{
                if (name === "progress") view.broadcastMessage(method,view,event.bytesLoaded,event.bytesTotal);
                else if (name === "httpStatus") { if (event.status >= 400) view.broadcastMessage(method,view,event.status); }
                else if (event.text) view.broadcastMessage(method,view,event.text);
                else view.broadcastMessage(method,view);
            });
        }
        if (type === "FileReference") {
            const upload = view.upload.bind(view), download = view.download.bind(view);
            view.upload = (url,...args) => { upload({url:httpAddress(url,source).href},...args); return true; };
            view.download = (url,...args) => { download({url:httpAddress(url,source).href},...args); return true; };
        }
        return view;
    };
    return {NetConnection, NetStream, XMLSocket, LocalConnection, SharedObject,
        net:{FileReference:file("FileReference"), FileReferenceList:file("FileReferenceList")}};
}
// AVM1 uses method calls for the same automation services exposed as AS3 properties.
function legacyAutomation() {
    const types = services.types;
    class Configuration {
        getTestAutomationConfiguration() { return types.Configuration.testAutomationConfiguration; }
        getDeviceConfiguration() { return types.Configuration.deviceConfiguration || null; }
        setDeviceConfiguration(value) { types.Configuration.deviceConfiguration = value; }
    }
    class StageCapture {
        #capture = new types.StageCapture();
        #listener;
        getClipRect() { return this.#capture.clipRect ?? undefined; }
        setClipRect(rect) {
            this.#capture.clipRect = rect == null ? null : new Rectangle(rect.x,rect.y,rect.width,rect.height);
        }
        getFileNameBase() { return this.#capture.fileNameBase || undefined; }
        setFileNameBase(value) { this.#capture.fileNameBase = value; }
        capture(type = "current", source = "stage") {
            this.#capture.captureSource = String(source).toLowerCase();
            this.#capture.capture(String(type).toLowerCase());
        }
        cancel() { this.#capture.cancel(); }
        listenForStageCapture(listener) {
            if (this.#listener) this.#capture.removeEventListener("capture",this.#listener);
            this.#listener = null;
            if (!listener) return;
            this.#listener = event => {
                if (typeof listener === "function") listener.call(this,event.url,event.checksum,event.pts);
                else listener.onStageCapture?.(event.url,event.checksum,event.pts);
            };
            this.#capture.addEventListener("capture",this.#listener);
        }
    }
    class ActionGenerator {
        #generator = new types.ActionGenerator();
        generateActions(items) { for (const action of items) this.generateAction(action); }
        generateAction(action) {
            const type = action.type;
            const converted = type === "keyDown" || type === "keyUp" ?
                new types.KeyboardAutomationAction(type, action.keyCode) :
                new types.MouseAutomationAction(type,action.stageX ?? action.x,action.stageY ?? action.y,action.delta);
            this.#generator.generateAction(converted);
        }
    }
    return {Configuration,StageCapture,ActionGenerator};
}
class LegacyProduct {
    #manager;
    constructor(name, shared) {
        if (/^[A-Za-z0-9]+$/.test(String(name)))
            this.#manager = new services.types.ProductManager(String(name),Boolean(shared));
    }
    installedVersion() { return this.#manager ? this.#manager.installedVersion ?? undefined : false; }
    isInstalled() { return !!this.#manager?.installed; }
    isRunning() { return !!this.#manager?.running; }
    validate(version) {
        if (version == null) return Boolean(this.#manager);
        const installed = this.installedVersion();
        if (!installed) return false;
        const got = String(installed).split(/[.,]/).map(Number);
        for (const [i,n] of String(version).split(/[.,]/).map(Number).entries()) {
            if (!Number.isFinite(n)) return false;
            if ((got[i] ?? 0) !== n) return (got[i] ?? 0) > n;
        }
        return true;
    }
    download(...args) { return this.#manager?.download(...args) ?? false; }
    launch(parameters) { return this.#manager?.launch(parameters) ?? false; }
}
function legacyFilters() {
    class BitmapFilter {
        static [Symbol.hasInstance](value) {
            return this.prototype.isPrototypeOf(value) || classHooks.isType(value,"BitmapFilter");
        }
        clone() {
            if (this.clone !== BitmapFilter.prototype.clone) return this.clone();
            // The base class has no effect to copy.
            if (Object.getPrototypeOf(this) !== BitmapFilter.prototype)
                return Object.assign(Object.create(Object.getPrototypeOf(this)),this);
        }
    }
    function DisplacementMapFilter(bitmap,point,...rest) {
        const filter = nativeObject("DisplacementMapFilter",bitmap,point ?? new Point(),...rest);
        if (!bitmap) filter.mapBitmap = undefined;
        return filter;
    }
    Object.defineProperty(DisplacementMapFilter,Symbol.hasInstance,{value:v=>classHooks.isType(v,"DisplacementMapFilter")});
    const result = {BitmapFilter,DisplacementMapFilter};
    for (const name of ("BlurFilter BevelFilter DropShadowFilter GlowFilter GradientGlowFilter GradientBevelFilter " +
        "ConvolutionFilter ColorMatrixFilter").split(" ")) result[name] = classHooks.nativeClass(name);
    return result;
}

)JS" R"JS(function legacyDevices(version) {
    // Native device methods close over their per-instance stream. Forward prototype
    // calls with an explicit receiver (e.g. Camera.prototype.setMode.call(cam,...)).
    function Camera() {}
    function Microphone() {}
    function forward(type, methods) {
        for (const name of methods.split(" ")) Object.defineProperty(type.prototype,name,{value:function(...args) {
            if (Object.hasOwn(this,name) && this[name] !== type.prototype[name]) return this[name](...args);
        }});
    }
    forward(Camera,"setCursor setKeyFrameInterval setLoopback setMode setMotionLevel setQuality");
    forward(Microphone,"setGain setRate setSilenceLevel setUseEchoSuppression");
    if (version >= 10) forward(Microphone,"setCodec setEncodeQuality setFramesPerPacket");
    // Opening a collection of scripts must not start any hardware capture.
    Camera.get = index => classHooks.nativeClass("Camera").getCamera(index == null ? null : String(index));
    Microphone.get = index => {
        const mic = classHooks.nativeClass("Microphone").getMicrophone(index);
        if (mic) {
            mic.setRate = n => { mic.rate = Number(n); };
            mic.setGain = n => { mic.gain = Number(n); };
            if (version >= 10) {
                mic.setCodec = value => {
                    if (value === "Speex" || value === "NellyMoser") mic.codec = value;
                };
                mic.setEncodeQuality = n => { mic.encodeQuality = Math.max(0,Math.min(10,n|0)); };
                mic.setFramesPerPacket = n => { mic.framesPerPacket = Math.max(1,Math.min(48,n|0)); };
            }
        }
        return mic;
    };
    Object.defineProperty(Camera,"names",{get:()=>classHooks.nativeClass("Camera").names});
    Object.defineProperty(Microphone,"names",{get:()=>classHooks.nativeClass("Microphone").names});
    function Video(...args) {
        const view = scriptVideo(...args);
        view.attachVideo = input => cameraFeeds.has(input) ? view.attachCamera(input) : view.attachNetStream(input);
        return view;
    }
    forward(Video,"attachVideo clear");
    return {Camera, Microphone, Video, SoundCodec:{NELLYMOSER:"NellyMoser",SPEEX:"Speex"}};
}

)JS" R"JS(function legacySecurity(clip,broadcast) {
    // Each movie has its own broadcaster. Policy files are data only. They
    // cannot grant access beyond the browser's same-origin and CORS checks.
    const security = Object.create(nativeSymbols.Security);
    const pending = new Map();
    function load(url) {
        if (typeof url !== "string" || !url) return;
        let address;
        try { address = httpAddress(url,clip.bundle.source); } catch { return; }
        if (address.username || address.password || pending.has(address.href)) return;
        const controller = new AbortController();
        const expiry = setTimeout(()=>controller.abort(),10000);
        const complete = document => {
            if (!clip.detached)
                PolicyFileResolver.prototype.broadcastMessage("onLoad",!!document,url,document);
        };
        pending.set(address.href,controller);
        fetch(address,{credentials:"omit",redirect:"error",signal:controller.signal})
            .then(async response => {
                if (!response.ok || !response.body || Number(response.headers.get("content-length")) > 262144) {
                    controller.abort();
                    return null;
                }
                const reader = response.body.getReader(), decoder = new TextDecoder();
                let text = "", size = 0;
                for (;;) {
                    const {value,done} = await reader.read();
                    if (done) break;
                    size += value.byteLength;
                    if (size > 262144) { controller.abort(); return null; }
                    text += decoder.decode(value,{stream:true});
                }
                text += decoder.decode();
                if (/<!ENTITY/i.test(text)) return null;
                const xml = new XMLDocument();
                xml.ignoreWhite = true;
                xml.parseXML(text);
                return xml.firstChild?.nodeName === "cross-domain-policy" && !xml.firstChild.nextSibling ? xml : null;
            })
            .catch(()=>null).then(complete).catch(scriptProblem).finally(()=>{
                clearTimeout(expiry);
                pending.delete(address.href);
            });
    }
    function PolicyFileResolver() {}
    broadcast(PolicyFileResolver.prototype);
    Object.defineProperty(PolicyFileResolver.prototype,"resolve",{value:load,writable:true,configurable:true});
    return Object.assign(security,{PolicyFileResolver,loadPolicyFile:load});
}

)JS" R"JS(const legacyMedia = new WeakMap(), headerLists = new WeakMap();
function legacyHeaders(clip) {
    let list = headerLists.get(clip.bundle);
    if (!list) headerLists.set(clip.bundle,list=[]);
    return list;
}
function legacyRequest(clip, request) {
    const headers = headerLists.get(clip.bundle);
    if (!headers?.length || httpAddress(request.url,clip.bundle.source).origin !== new URL(clip.bundle.source).origin)
        return request;
    return {...request, requestHeaders:headers.concat(request.requestHeaders ?? [])};
}
function bindLegacyMedia(clip, kind, source) {
    const camera = cameraFeeds.has(source), mic = microphones.has(source);
    const feed = browserMedia.streamFeed(source);
    if (source != null && !feed && !(kind === "video" ? camera : mic)) return;
    let bindings = legacyMedia.get(clip);
    if (!bindings && source == null) return;
    if (!bindings) legacyMedia.set(clip,bindings={});
    if (bindings[kind]?.source === source) return;
    bindings[kind]?.close();
    delete bindings[kind];
    if (source == null) return;
    if (kind === "video") {
        const video = scriptVideo(feed?.video.videoWidth || source.width || 320,
                                  feed?.video.videoHeight || source.height || 240);
        if (camera) video.attachCamera(source);
        else video.attachNetStream(source);
        clip.view.addChild(video);
        bindings.video = {source, close() {
            video.attachNetStream(null);
            if (video.parent === clip.view) clip.view.removeChild(video);
        }};
    } else {
        const mix = clipSoundMix(clip), original = source.soundTransform;
        mix.channels.add(source);
        source.soundTransform = legacySoundTransform(mix);
        if (mic) source.setLoopBack(true);
        bindings.audio = {source, close() {
            if (mic) source.setLoopBack(false);
            mix.channels.delete(source);
            source.soundTransform = original;
        }};
    }
}

)JS" R"JS(async function legacyData(clip, request, signal) {
    request = legacyRequest(clip,request);
    const [address, options] = browserMedia.requestOptions(request, value => httpAddress(value, clip.bundle.source));
    const response = await fetch(address, {...options, signal});
    if (!response.ok) throw Error("HTTP " + response.status);
    return response.text();
}

let legacyBrowser;
const legacy = createLegacyRuntime({
    browser: () => legacyBrowser,
    isMain: root => root.bundle === mainBundle,
    external: (name, ...args) => nativeSymbols.ExternalInterface.call(name, ...args),
    expose: (name,callback) => nativeSymbols.ExternalInterface.addCallback(String(name),callback),
    objectID: () => window.frameElement?.id || null,
    XMLDocument, XMLNode, array:as3Array.prototype, update:updateAfterEvent,
    bitmap: value => bitmapDataViews.has(value),
    headers:legacyHeaders,
    loadData:legacyData,
    attachAudio:(clip,source)=>bindLegacyMedia(clip,"audio",source),
    attachVideo:(clip,source)=>bindLegacyMedia(clip,"video",source),
    detachMedia(clip) {
        const bindings = legacyMedia.get(clip);
        if (!bindings) return;
        legacyMedia.delete(clip);
        bindings.audio?.close();
        bindings.video?.close();
    },
    sendData(clip, request, target) {
        browserMedia.navigate(request, target, value => httpAddress(value, clip.bundle.source));
    },
    stage: legacyStage,
    cursor(show) {
        const previous = stage.style.cursor !== "none";
        stage.style.cursor = show ? "" : "none";
        return Number(previous);
    },
    isField: view => displayTypes.get(view) === "TextField",
    focusPath(view) {
        const owner = legacyOwners.get(view);
        if (!owner || !view.name) return null;
        return owner.legacyContext().path(legacy.wrap(null,view));
    },
    createField(clip, name, depth, x, y, width, height) {
        depth = Number(depth);
        if (!Number.isSafeInteger(depth) || ![x,y,width,height].every(n => Number.isFinite(Number(n)))) return;
        const row = [depth, null, [1,0,0,1, Number(x)*20,Number(y)*20], 1, String(name), 0, true];
        const layer = clip.makeLayer(row, clip.ancestors, {
            text:"", bounds:[0,0,Math.max(0,Number(width)*20),Math.max(0,Number(height)*20)]
        });
        clip.layers.get(depth)?.child?.detach();
        layer.dynamic = true;
        clip.layers.set(depth, layer);
        clip.namedLayers = null;
        clip.refreshMasks();
        if (clip.bundle.scene.swfVersion >= 8) return legacy.wrap(null,layer.view);
    },
    removeField(owner, view) {
        for (const [depth,layer] of owner.layers) if (layer.view === view && layer.dynamic) {
            owner.layers.delete(depth);
            owner.namedLayers = null;
            owner.refreshMasks();
            return;
        }
    },
)JS" R"JS(    drawingSize(clip, dimension) {
        // SVG getBBox excludes the stroke. AVM1 _width and _height include it.
        const axis = dimension === "width" ? "x" : "y";
        const box = localDisplayBounds(clip.node);
        let start = box[axis], end = start + box[dimension];
        for (const shape of clip.drawing.children) {
            if (shape.getAttribute("stroke") === "none" || !shape.getBBox) continue;
            const pad = Number(shape.getAttribute("stroke-width"))/2;
            if (!(pad > 0)) continue;
            const bounds = shape.getBBox();
            start = Math.min(start,bounds[axis]-pad);
            end = Math.max(end,bounds[axis]+bounds[dimension]+pad);
        }
        const m = localDisplayMatrix(clip.node);
        return displayDimension(clip.node,dimension) + (end-start-box[dimension]) * Math.abs(axis === "x" ? m.a : m.d)/20;
    },
    loadedBitmap(clip) {
        const content = legacyLoads.get(clip)?.content;
        return displayTypes.get(content) === "Bitmap" ? content : undefined;
    },
    button: view => displayTypes.get(view) === "SimpleButton",
    attachBitmap(clip, bitmap, depth, snapping = "auto", smoothing = false) {
        depth = Number(depth);
        if (!Number.isSafeInteger(depth) || !bitmapDataViews.has(bitmap)) return;
        const view = scriptBitmap(bitmap,snapping,Boolean(smoothing));
        const node = displayNodes.get(view);
        const row = [depth,null,[1,0,0,1,0,0],1,"",0,true];
        clip.layers.get(depth)?.child?.detach();
        legacyOwners.set(view, clip);
        clip.layers.set(depth,{dynamic:true,view,node,row,child:null,overrides:Object.create(null)});
        clip.namedLayers = null;
        clip.refreshMasks();
    },
    loadClip(owner, target, url, emit) {
        if (legacyLoads.has(target)) this.unload(target);
        const loader = scriptLoader(owner.bundle), info = loader.contentLoaderInfo;
        const live = () => legacyLoads.get(target) === loader && !target.detached;
        const notify = (name,...args) => { if (live()) emit(name,...args); };
        info.addEventListener("open",()=>notify("onLoadStart"));
        info.addEventListener("progress",()=>notify("onLoadProgress",info.bytesLoaded,info.bytesTotal));
        info.addEventListener("complete",()=>{
            notify("onLoadComplete",0);
            queueMicrotask(()=>notify("onLoadInit"));
        });
        info.addEventListener("ioError",event=>notify("onLoadError","URLNotFound",event.status || 0));
        target.view.addChild(loader);
        legacyLoads.set(target,loader);
        loader.load({url:String(url)});
        return true;
    },
    progress(target) {
        const info = legacyLoads.get(target)?.contentLoaderInfo;
        return info ? {bytesLoaded:info.bytesLoaded,bytesTotal:info.bytesTotal} :
            {bytesLoaded:this.size(target),bytesTotal:this.size(target)};
    },
    unload(clip) {
        const loader = legacyLoads.get(clip);
        if (!loader) return false;
        loader.unload();
        if (clip.view.contains(loader)) clip.view.removeChild(loader);
        legacyLoads.delete(clip);
        return true;
    },
    isRectangle: value => value instanceof Rectangle,
    isColorTransform: value => value instanceof ColorTransform,
    isSnapshot: value => value instanceof TextSnapshot,
    platform(clip, broadcast, wrapped, unwrap) {
        const classes = names => Object.fromEntries(names.split(" ").map(name => [name, classHooks.nativeClass(name)]));
        const {net,...network} = legacyNetwork(clip, broadcast);
        const ime = nativeSymbols.IME, system = nativeSymbols.System, security = legacySecurity(clip,broadcast);
        const modes = ("ALPHANUMERIC_FULL ALPHANUMERIC_HALF CHINESE JAPANESE_HIRAGANA JAPANESE_KATAKANA_FULL " +
            "JAPANESE_KATAKANA_HALF KOREAN UNKNOWN").split(" ");
        const IME = Object.assign(Object.fromEntries(modes.map(name=>[name,name])), {
            getEnabled: () => ime.enabled,
            setEnabled(value) { ime.enabled = Boolean(value); return ime.enabled === Boolean(value); },
            getConversionMode: () => ime.conversionMode,
            setConversionMode(value) {
                if (!modes.includes(value) || !ime.isSupported) return false;
                ime.conversionMode = value;
                return true;
            },
            setCompositionString(value) { if (!ime.enabled) return false; ime.setCompositionString(value); return true; },
            doConversion() { if (!ime.enabled) return false; ime.doConversion(); return true; }
        });
        function ContextMenuItem(caption, callback, separator = false, enabled = true, visible = true) {
            const item = scriptContextMenuItem(caption, separator, enabled, visible);
            item.onSelect = callback;
            item.copy = () => new ContextMenuItem(item.caption,item.onSelect,item.separatorBefore,item.enabled,item.visible);
            item.addEventListener("menuItemSelect", event => item.onSelect?.(wrapped(event.contextMenuOwner),item));
            return item;
        }
        function ContextMenu(callback) {
            const menu = scriptContextMenu();
            menu.onSelect = callback;
            menu.addEventListener("menuSelect", event => menu.onSelect?.(wrapped(event.contextMenuOwner),menu));
            menu.copy = () => {
                const copy = new ContextMenu(menu.onSelect);
                copy.builtInItems = menu.builtInItems.clone();
                copy.customItems = menu.customItems.map(item => item.copy());
                return copy;
            };
            return menu;
        }
        function BitmapData(...args) { return nativeObject("BitmapData", ...args); }
        Object.defineProperty(BitmapData,Symbol.hasInstance,{value:value => bitmapDataViews.has(value)});
        Object.assign(BitmapData,{
            RED_CHANNEL:1, GREEN_CHANNEL:2, BLUE_CHANNEL:4, ALPHA_CHANNEL:8,
            loadBitmap(name) {
                const scene = clip.bundle.scene, symbols = scene.legacySymbols;
                const id = Object.hasOwn(symbols ?? {},name) ? symbols[name] : null;
                const image = linkedPixels.get(scene)?.get(id);
                if (!image) return undefined;
                const pixels = new BitmapData(1,1,true,0);
                pixels.initialize(image.naturalWidth,image.naturalHeight,true,0,image);
                return pixels;
            }
        });
        class LegacyStyleSheet extends StyleSheet {
            #pending;
            getStyleNames() { return this.styleNames; }
            _copy(value) { return value == null ? null : {...value}; }
            parseColor(value) { return this.transform({color:value}).color; }
            parseCSSFontFamily(value) { return this.transform({fontFamily:value}).font; }
            parseCSSInternal(text) {
                if (typeof text !== "string" || text.trim() && !/[^{}]+\{[^{}]*\}/.test(text)) return null;
                const sheet = new StyleSheet();
                sheet.parseCSS(text);
                return Object.fromEntries(sheet.styleNames.map(key=>[key,sheet.getStyle(key)]));
            }
            parseCSS(text) {
                const rules = this.parseCSSInternal(text);
                if (!rules) return false;
                for (const [name,value] of Object.entries(rules)) this.setStyle(name,value);
                return true;
            }
            parse(text) { return this.parseCSS(text); }
            doTransform(name) { return this.transform(this.getStyle(name)); }
            update() {
                for (const name of this.styleNames) this.setStyle(name,this.getStyle(name));
            }
            onData(text) { this.onLoad(text != null && this.parseCSS(text)); }
            onLoad(ok) { this.loaded = ok; }
            load(url) {
                if (!url) return false;
                this.#pending?.abort();
                const operation = this.#pending = new AbortController();
                const done = text => {
                    if (operation !== this.#pending || clip.detached) return;
                    this.#pending = null;
                    this.onData(text);
                };
                legacyData(clip,{url:String(url)},operation.signal).then(done,()=>done(undefined)).catch(scriptProblem);
                return true;
            }
        }
        function LegacyTextRenderer() {}
        Object.defineProperties(LegacyTextRenderer, {
            displayMode:{get:()=>TextRenderer.displayMode,set:v=>{ TextRenderer.displayMode = v; }},
            maxLevel:{get:()=>TextRenderer.maxLevel,set:v=>{ TextRenderer.maxLevel = v; }}
        });
        LegacyTextRenderer.setAdvancedAntialiasingTable = (...args) => TextRenderer.setAdvancedAntiAliasingTable(...args);
        const Accessibility = {
            isActive:()=>scriptAccessibility.active,
            updateProperties:()=>scriptAccessibility.updateProperties(),
            sendEvent:(target,...args)=>scriptAccessibility.sendEvent(unwrap(target),...args)
        };
        return {
            TextFormat, TextSnapshot, Accessibility, ContextMenu, ContextMenuItem,
            textRenderer:LegacyTextRenderer,
            TextField:Object.assign(function TextField() { return nativeObject("TextField"); }, {
                StyleSheet:LegacyStyleSheet, getFontList: () => [...new Set([...registeredFonts.values()].map(font => font.fontName))]
            }),
            System: {capabilities:Object.create(nativeSymbols.Capabilities, {
                    // Read-only AVM1 desktop player capability word (PPAPI 32).
                    // The AS3 Capabilities object exposes a string instead.
                    _internal:{value:0x25}, windowlessDisable:{value:false,enumerable:true}
                }),security, IME, Product:LegacyProduct,
                get privateBytes() { return system.privateMemory; },
                get useCodepage() { return system.useCodePage; },
                set useCodepage(value) { system.useCodePage = Boolean(value); },
                get exactSettings() { return security.exactSettings; },
                set exactSettings(value) { security.exactSettings = Boolean(value); },
                setClipboard: value=>system.setClipboard(value),
                showSettings: panel=>security.showSettings(panel)},
            ...network, ...legacyDevices(clip.bundle.scene.swfVersion), ...classes("PrintJob"),
            flash: {
                text:{TextRenderer:LegacyTextRenderer},
                geom:classes("Point Rectangle ColorTransform Matrix"),
                automation:legacyAutomation(), filters:legacyFilters(),
                display:{BitmapData},
                net
            }
        };
    },
)JS" R"JS(    owner: view => legacyOwners.get(view),
    size: clip => clip?.bundle.scene.byteSize ?? 1,
    problem: scriptProblem,
    writeVariable(clip, name, value) {
        const fields = legacyFields.get(clip)?.get(name);
        if (!fields) return;
        for (const reference of fields) {
            const field = reference.deref();
            if (field) field.text = String(value ?? "");
            else fields.delete(reference);
        }
    },
    hitTest(view, other, x, y, shape) {
        const node = displayNodes.get(view);
        if (!node?.isConnected) return false;
        const box = displayBounds(node, stageView);
        if (other) {
            const target = displayNodes.get(other);
            if (!target?.isConnected) return false;
            const rect = displayBounds(target, stageView);
            return box.x < rect.x + rect.width && rect.x < box.x + box.width &&
                box.y < rect.y + rect.height && rect.y < box.y + box.height;
        }
        x = Number(x); y = Number(y);
        if (!(x >= box.x && x <= box.x + box.width && y >= box.y && y <= box.y + box.height)) return false;
        if (!shape) return true;
        const at = new DOMPoint(x * 20, y * 20);
        const paths = node.querySelectorAll("path, rect, circle, ellipse, polygon, polyline, line");
        if (!paths.length || node.querySelector("use, image")) return true;
        for (const path of paths) {
            const transform = relativeDisplayMatrix(path, stage);
            if (transform) {
                const point = at.matrixTransform(inverseDisplayMatrix(transform));
                if (path.isPointInFill(point) || path.isPointInStroke(point)) return true;
            }
        }
        return false;
    },
    clone(clip, name, depth) { return clip?.parent?.duplicateLegacy(clip, name, depth); },
    attach(clip, symbol, name, depth, init) {
        return clip?.attachLegacy(symbol, name, depth, init);
    },
    drag(clip, lock, raw) {
        draggedLegacy = null;
        if (!clip?.parent) return;
        const parent = clip.parent.node;
        const point = positionIn(parent);
        const rect = raw.map(Number);
        const bounds = rect.length === 4 && rect.every(Number.isFinite) ?
            [Math.min(rect[0], rect[2]), Math.min(rect[1], rect[3]), Math.max(rect[0], rect[2]), Math.max(rect[1], rect[3])] : null;
        if (!point) return;
        draggedLegacy = {clip, parent, bounds,
            dx: lock ? 0 : clip.view.x - point.x, dy: lock ? 0 : clip.view.y - point.y};
        if (lock) {
            clip.view.x = bounds ? Math.max(bounds[0], Math.min(bounds[2], point.x)) : point.x;
            clip.view.y = bounds ? Math.max(bounds[1], Math.min(bounds[3], point.y)) : point.y;
        }
    },
    remove(clip) { clip?.parent?.removeLegacy(clip); },
    swapDepths(clip, target) { clip?.parent?.swapLegacyDepth(clip, target); },
    bounds(view, target) {
        const node = displayNodes.get(view);
        const box = node ? displayBounds(node, target) : new Rectangle();
        return { xMin: box.left, yMin: box.top, xMax: box.right, yMax: box.bottom };
    },
    color(view) {
        let transform = { ra: 100, ga: 100, ba: 100, aa: 100, rb: 0, gb: 0, bb: 0, ab: 0 };
        return {
            getTransform: () => ({ ...transform }),
            setTransform(value) {
                if (!view || !value) return;
                transform = { ...transform, ...value };
                const {ra, ga, ba, aa, rb, gb, bb, ab} = transform;
                view.transform.colorTransform = new ColorTransform(ra / 100, ga / 100, ba / 100, aa / 100, rb, gb, bb, ab);
            },
            setRGB(value) {
                this.setTransform({ ra: 0, ga: 0, ba: 0, rb: (value >>> 16) & 255, gb: (value >>> 8) & 255, bb: value & 255 });
            },
            getRGB: () => (transform.rb & 255) << 16 | (transform.gb & 255) << 8 | (transform.bb & 255),
        };
    },
    sound(clip, target) {
        let sound, channel, id, duration, position;
        const mix = target ? clipSoundMix(target) : {volume: 100, pan: 0, channels: new Set()};
        const stop = () => {
            if (!channel) return;
            channel.stop();
            sounds.get(clip.bundle.id + ":" + id)?.delete(channel);
            channel = null;
        };
        const settings = () => legacySoundTransform(mix);
        const adjust = () => {
            const value = settings();
            if (channel) channel.soundTransform = value;
            for (const active of mix.channels) active.soundTransform = value;
        };
        return {
            checkPolicyFile:false,
            ...(clip.bundle.scene.swfVersion >= 9 ? {areSoundsInaccessible:()=>browserMedia.restrictedAudio} : {}),
            getBytesLoaded: () => sound?.bytesLoaded,
            getBytesTotal: () => sound?.bytesTotal,
            get duration() { return duration ?? sound?.length; },
            get position() { return position ?? channel?.position ?? (sound ? 0 : undefined); },
            getDuration() { return this.duration; },
            getPosition() { return this.position; },
            setDuration(value) { duration = Number(value); },
            setPosition(value) { position = Number(value); },
            loadSound(url,streaming = false) {
                stop();
                sound?.close?.();
                duration = position = id = undefined;
                const current = sound = browserMedia.sound(null, value=>httpAddress(value,clip.bundle.source));
                const complete = ok => {
                    if (current === sound && !clip.detached) this.onLoad?.(ok);
                };
                current.addEventListener("complete",()=>complete(true),{once:true});
                current.addEventListener("ioError",()=>complete(false),{once:true});
                current.load({url:String(url)});
                if (streaming) this.start();
            },
            attachSound(name) {
                stop();
                sound?.close?.();
                duration = position = undefined;
                const symbols = clip.bundle.scene.legacySymbols;
                const key = String(name);
                id = symbols?.[key];
                if (id === undefined && symbols && clip.bundle.scene.swfVersion <= 6)
                    id = symbols[Object.keys(symbols).find(symbol => symbol.toLowerCase() === key.toLowerCase())];
                const path = clip.bundle.scene.audio[id];
                sound = path ? browserMedia.embeddedSound(new URL(path, clip.bundle.page).href, clip.bundle.scene.audioTiming?.[id]) : null;
            },
            start(offset = 0, loops = 1) {
                stop();
                channel = sound?.play(Number(offset) * 1000, Math.max(0, Number(loops) - 1), settings());
                if (!channel) return;
                const key = clip.bundle.id + ":" + id;
                if (!sounds.has(key)) sounds.set(key, new Set());
                const group = sounds.get(key), playing = channel;
                group.add(playing);
                playing.addEventListener("soundComplete", () => {
                    group.delete(playing);
                    if (channel === playing && !clip.detached) this.onSoundComplete?.();
                }, { once: true });
            },
            stop,
            setVolume(value) { mix.volume = Number(value); adjust(); },
            setPan(value) {
                mix.pan = Math.max(-100, Math.min(100, Number(value)));
                mix.matrix = null;
                adjust();
            },
            getTransform() {
                return mix.matrix ? {...mix.matrix} :
                    {ll:100-Math.max(0,mix.pan),lr:0,rl:0,rr:100+Math.min(0,mix.pan)};
            },
            setTransform(value) {
                const matrix = this.getTransform();
                for (const key of ["ll","lr","rl","rr"]) if (value?.[key] != null) matrix[key] = Number(value[key]);
                mix.matrix = matrix;
                mix.pan = matrix.rr-matrix.ll;
                adjust();
            },
            getVolume: () => mix.volume,
            getPan: () => mix.pan,
        };
    },
    command(command,...args) {
        // Only notify the embedding page. Never execute commands in the SWF.
        notifyHost("fscommand",{command:String(command),args:args.map(String)});
    },
    navigate(clip, url, target) {
        const match = /^\s*fscommand:(.*)$/i.exec(String(url));
        if (match) return this.command(match[1],target ?? "");
        if (url && !/^\s*javascript:/i.test(String(url)))
            browserMedia.navigate(url, target || "_self", value => movieAddress(value, clip.bundle));
    },
    request(clip, target, url, name, flags) {
        if (!url || /^\s*(?:javascript|fscommand|data):/i.test(String(url))) return;
        const method = flags >> 6;
        const data = new URLSearchParams();
        if (method) for (const [key, value] of Object.entries(clip.variables))
            if (value != null && typeof value !== "object" && typeof value !== "function") data.set(key, String(value));
        const request = legacyRequest(clip,{url: String(url), method: method === 2 ? "POST" : "GET",
            data: data.toString(), contentType: "application/x-www-form-urlencoded"});
        if (flags & 1) {
            if (!target) return;
            const [address, options] = browserMedia.requestOptions(request, value => httpAddress(value, clip.bundle.source));
            fetch(address, options).then(response => {
                if (!response.ok) throw new Error("HTTP " + response.status + " · " + address.pathname);
                return response.text();
            }).then(text => {
                if (target.detached) return;
                const context = target.legacyContext();
                for (const [key, value] of new URLSearchParams(text)) context.setMember(legacy.wrap(target), key, value);
                const view = legacy.wrap(target), callback = context.member(view, "onData");
                if (typeof callback === "function") callback.call(view);
            }).catch(scriptProblem);
        } else if (flags & 2) {
            if (!target) return;
            if (legacyLoads.has(target)) this.unload(target);
            const loader = scriptLoader(clip.bundle);
            target.view.addChild(loader);
            legacyLoads.set(target, loader);
            loader.load(request);
        } else if (method !== 2)
            browserMedia.navigate(request, name || "_self", value => httpAddress(value, clip.bundle.source));
        else {
            const [address] = browserMedia.requestOptions(request, value => httpAddress(value, clip.bundle.source));
            const form = document.createElement("form");
            form.method = "post";
            form.action = address.href;
            form.target = name || "_self";
            for (const [key, value] of data) {
                const field = document.createElement("input");
                field.type = "hidden"; field.name = key; field.value = value;
                form.append(field);
            }
            document.body.append(form);
            form.submit();
            form.remove();
        }
    }
});

)JS" R"JS(// Artwork often has no script references. Share just the property names,
// and create the bound methods, input state and transforms on first use.
const layerControlKeys = new Map();
const eventMembers = new Set(["addEventListener", "removeEventListener", "dispatchEvent", "hasEventListener", "willTrigger"]);
const pointMethods = {
    localToGlobal: (node, point) => transformPoint(point, node, stage),
    globalToLocal: (node, point) => transformPoint(point, stage, node),
    local3DToGlobal: (node, point) => projectDisplayPoint(node, point),
    globalToLocal3D: (node, point) => unprojectDisplayPoint(node, point),
    hitTestPoint: (node, x, y, shapeFlag) => displayHitPoint(node, x, y, shapeFlag),
    hitTestObject: (node, target) => displayHitObject(node, target),
};
function layerControls(node, layer, kind) {
    const access = pointerAccess(node, kind !== "DisplayObject", layer && (() => layer.row[13]));
    installDisplayControls(access, node, kind);
    return access;
}
function displayView(owner, clip, layer, node) {
    const state = Object.create(null);
    const kind = clip ? "MovieClip" : layer?.button ? "SimpleButton" : layer?.field ? "TextField" : "DisplayObject";
    let timeline, handlers, access, appearance, points;
    if (clip) Object.defineProperties(state, {...spriteCursor(node), ...spriteDragging(node)});
    if (kind !== "DisplayObject") initializePointer(node);
    let keys = layerControlKeys.get(kind);
    if (!keys) {
        access = layerControls(node, layer, kind);
        keys = new Set(Object.getOwnPropertyNames(access));
        layerControlKeys.set(kind, keys);
    }
    let effects = [];
    const transform = () => appearance ??= displayTransform(node, () => effects, matrix => {
        if (!layer) { setDisplayMatrix(node, matrix); return; }
        layer.overrides.matrix = [matrix.a, matrix.b, matrix.c, matrix.d, matrix.tx * 20, matrix.ty * 20];
        for (const key of ["x", "y", "scaleX", "scaleY", "rotation"]) delete layer.overrides[key];
        (owner ?? clip).update(layer, true);
    }, () => { if (layer) (owner ?? clip).update(layer); });
    const view = new Proxy(state, {
        get(_, name) {
            if (typeof name !== "string") return undefined;
            if (eventMembers.has(name)) return (handlers ??= eventView(node))[name];
            if (name === "stage") return stageView;
            if (name === "loaderInfo") return clip?.info ?? owner?.info ?? loaderInfo;
            if (name === "parent") return displayParents.get(node)?.() ?? null;
            if (name === "root") return root?.view ?? null;
            if (name === "name") return layer?.overrides.name ?? layer?.row[4] ?? state.name ?? "";
            if (name === "mask") return scriptMasks.get(node)?.view ?? null;
            if (name === "cacheAsBitmap") return bitmapCached(node);
            if (name === "transform") return transform();
            if (name === "alpha" && scriptColors.has(node)) return scriptColors.get(node).alphaMultiplier;
            if (name === "filters") return copyBitmapFilters(effects);
            if (name === "focus") return layer?.field?.focus ?? (() => {
                if (!node.hasAttribute("tabindex")) node.tabIndex = -1;
                node.focus({preventScroll: true});
                return document.activeElement === node;
            });
            if (name === "getBounds" || name === "getRect") return target => displayBounds(node, target);
            if (name === "mouseX") return positionIn(node).x;
            if (name === "mouseY") return positionIn(node).y;
            if (name === "rotationZ") return layer ? property(layer, "rotation") : state.rotation ?? 0;
            if (Object.hasOwn(pointMethods, name)) {
                points ??= Object.create(null);
                return points[name] ??= pointMethods[name].bind(null, node);
            }
            if (keys.has(name)) return (access ??= layerControls(node, layer, kind))[name];
            if (name === "text" && layer?.staticText) return staticTextValue(layer.staticText);
            if (clip) {
                if (name === "graphics") return clip.drawGraphics();
                if (name === "textSnapshot") return new TextSnapshot(node);
                if (timelineMembers.has(name)) return (timeline ??= movieTimelineView(clip))[name];
                if (name === "numChildren") return clip.childList.order.length;
                if (Object.hasOwn(clip.childList, name)) return clip.childList[name];
                const named = clip.namedLayer(name);
                if (named && state[name] == null) return named.view;
            }
            if (layer?.field && Object.hasOwn(layer.field, name) && name !== "node") return layer.field[name];
            if (layer?.button && Object.hasOwn(layer.button, name)) return layer.button[name];
            if (name === "width" || name === "height") return displayDimension(node, name);
            if (name === "x" && layer?.field) return property(layer, name) + layer.field.offsetX() * property(layer, "scaleX");
            if (layer && visualProperties.has(name)) return property(layer, name);
            return state[name];
        },
        set(_, name, value) {
            if (name === "mask") changeMask(node, value);
            else if (name === "cacheAsBitmap") setBitmapCache(node, value);
            else if (name === "name") {
                if (layer) layer.overrides.name = value;
                else state.name = value;
                displayOwners.get(node)?.invalidateNames();
                if (owner) owner.namedLayers = null;
            }
            else if (name === "filters") { effects = copyBitmapFilters(value); trackShaderFilters(node, effects); transform().update(); }
            else if (name === "alpha" && scriptColors.has(node)) {
                scriptColors.get(node).alphaMultiplier = Number(value);
                transform().update();
            }
            else if (keys.has(name)) (access ??= layerControls(node, layer, kind))[name] = value;
            else if (layer?.field && Object.hasOwn(layer.field, name) && name !== "node") {
                layer.field[name] = value;
                if (name === "type" || name === "displayAsPassword") refreshAccessibleView(node);
            }
            else if (layer?.button && Object.hasOwn(layer.button, name)) layer.button[name] = value;
            else if (layer && (name === "width" || name === "height")) resizeDisplay(node, view, name, value);
            else if (name === "rotationZ") {
                if (layer) (owner ?? clip).updateProperty(layer, "rotation", value);
                else state.rotation = value;
            }
            else if (name === "x" && layer?.field)
                (owner ?? clip).updateProperty(layer, name, Number(value) - layer.field.offsetX() * property(layer, "scaleX"));
            else if (layer && visualProperties.has(name)) (owner ?? clip).updateProperty(layer, name, value);
            else state[name] = value;
            return true;
        },
    });
    displayViews.set(node, view);
    displayNodes.set(view, node);
    displayTypes.set(view, clip ? "MovieClip" : layer.field ? "TextField" : layer.button ? "SimpleButton" :
        layer.staticText ? "StaticText" : "DisplayObject");
    return { view, state };
}

)JS" R"JS(for (const [type, message] of [["pointerdown","onMouseDown"],["pointerup","onMouseUp"],["pointermove","onMouseMove"]])
    stage.addEventListener(type, () => { if (running) legacy.mouse(message); });
const legacyClipActions = new Set(), legacyFrameActions = new Set();
const legacyClipEvent = {
    load: 1, enterFrame: 2, unload: 4, mouseMove: 8, mouseDown: 16, mouseUp: 32, keyDown: 64, keyUp: 128,
    initialize: 0x200, press: 0x400, release: 0x800, releaseOutside: 0x1000, rollOver: 0x2000, rollOut: 0x4000,
    dragOver: 0x8000, dragOut: 0x10000, keyPress: 0x20000, construct: 0x40000,
};

function registerLegacyClipActions(clip, handlers) {
    clip.legacyClipHandlers = handlers;
    if (handlers?.length) legacyClipActions.add(clip);
    else legacyClipActions.delete(clip);
    if (handlers?.some(([mask]) => mask & legacyClipEvent.enterFrame)) legacyFrameActions.add(clip);
    else legacyFrameActions.delete(clip);
}

function dispatchLegacyClipPointer(event, type) {
    if (!running || !legacyClipActions.size || !event.isPrimary) return;
    const onStage = type !== "pointerleave" && stage.contains(event.target);
    const e = legacyClipEvent;
    for (const clip of [...legacyClipActions]) {
        if (clip.detached || !clip.node.isConnected) continue;
        const inside = onStage && clip.node.contains(event.target);
        const wasInside = clip.legacyPointerInside;
        clip.legacyPointerInside = inside;
        let flags = 0;
        if (inside !== Boolean(wasInside))
            flags |= clip.legacyPressed ? (inside ? e.dragOver : e.dragOut) : (inside ? e.rollOver : e.rollOut);
        if (type === "pointermove" && onStage) flags |= e.mouseMove;
        if (type === "pointerdown" && event.button === 0 && onStage) {
            flags |= e.mouseDown;
            if (inside) { clip.legacyPressed = true; flags |= e.press; }
        }
        if (type === "pointerup" && event.button === 0) {
            if (onStage) flags |= e.mouseUp;
            if (clip.legacyPressed) flags |= inside ? e.release : e.releaseOutside;
            clip.legacyPressed = false;
        }
        if (type === "pointercancel") clip.legacyPressed = false;
        if (flags) clip.runLegacyClipEvent(flags);
    }
}

// SVG rasterizes separate display objects independently. At fractional scale
// two solid, touching edges can both receive partial coverage. Paint one
// narrow strip behind their common span without changing either object's bounds.
function tileBacking(layers) {
    const runs = new Map(), owners = new Set();
    let backing = null, count = 0;
    const plain = layer => {
        const {row, node} = layer;
        const [a, b, c, d] = row[2];
        return layer.maskKey === "" && row[3] === 1 && !row[4] && row[6] && row.length <= 8 &&
            a === 1 && !b && !c && d === 1 && !Object.keys(layer.overrides).length &&
            !node.style.filter && !node.style.mixBlendMode && !scriptColors.has(node);
    };
    for (const layer of layers) {
        if ((!layer.tile && !layer.tileWrapper) || !plain(layer)) continue;
        // A strip can be tiled by placing identical, single-frame symbols
        // inside a moving clip. Fold translations only, without flattening
        // alpha, filters, masks, script-controlled or animated children.
        let leaf = layer, x = layer.row[2][4], y = layer.row[2][5];
        while (leaf.tileWrapper && leaf.child.layers.size === 1 && leaf.node.childElementCount === 1) {
            const inner = leaf.child.layers.values().next().value;
            if (inner.node !== leaf.node.firstElementChild || !plain(inner)) break;
            x += inner.row[2][4];
            y += inner.row[2][5];
            leaf = inner;
        }
        const {tile, asset} = leaf;
        if (!tile) continue;
        const ox = tile.bounds[0] + x, oy = tile.bounds[1] + y;
        for (const [side, pos, start, end] of tile.tileEdges) {
            if (++count > 256) return null;
            const horizontal = side >= 2;
            const at = (horizontal ? oy : ox) + pos * 20;
            const from = (horizontal ? ox : oy) + start * 20;
            const to = from + (end - start) * 20;
            const key = side + ":" + at;
            for (const other of runs.get((side ^ 1) + ":" + at) ?? []) {
                if (other.layer === layer) continue;
                const lo = Math.max(from, other.from), hi = Math.min(to, other.to);
                if (hi - lo < 40 || (lo - from) % 20 || (lo - other.from) % 20) continue;
                const left = horizontal ? lo : at - 20, top = horizontal ? at - 20 : lo;
                const width = horizontal ? hi - lo : 40, height = horizontal ? 40 : hi - lo;
                const offset = (side & 1) ? -20 : 20;
                const viewBox = [left - x + (horizontal ? 0 : offset), top - y + (horizontal ? offset : 0), width, height];
                const strip = element("svg", {x:left, y:top, width, height, viewBox:viewBox.join(" "), overflow:"hidden"});
                strip.append(asset.cloneNode(false));
                backing ??= element("g", {"pointer-events":"none"});
                backing.append(strip);
                if (backing.childElementCount > 32) return null;
                owners.add(layer);
                owners.add(other.layer);
            }
            if (!runs.has(key)) runs.set(key, []);
            runs.get(key).push({layer, from, to});
        }
    }
    return backing && {node:backing, owners};
}

function setLayerAttribute(node, name, value) {
    const text = String(value);
    if (node.getAttribute(name) !== text) node.setAttribute(name, text);
}

class Clip {
    constructor(id, node, ancestors = [], parent, layer, bindType = true, bundle = parent?.bundle ?? mainBundle) {
        this.id = id;
        this.node = node;
        this.ancestors = [...ancestors, id];
        this.parent = parent;
        this.parentLayer = layer;
        this.bundle = bundle;
        this.info = parent?.info;
        this.data = bundle.scene.clips[id];
        this.layers = new Map();
        this.legacyVariables = null;
        this.frame = 0;
        this.playing = true;
        this.started = false;
        this.calls = 0;
        this.maskNodes = null;
        this.timelineChildren = [];
        this.animated = this.data.frames.length > 1;
        this.frameScripts = null;
        this.childList = displayChildren(node, () => this.view, () => this.refreshMasks());
        displayLists.set(node, this.childList);
        const { view } = displayView(parent, this, layer, node);
        this.view = view;
        if (this.data.type && bindType) {
            try {
                this.instance = bundle.classes.attach(this.data.type, view);
                this.view = this.instance.view;
                displayViews.set(node, this.view);
                displayNodes.set(this.view, node);
                displayTypes.set(this.view, "MovieClip");
            } catch (error) { scriptProblem(error); }
        }
    }

    play() { this.playing = true; this.syncStream(); }
    stop() { this.playing = false; this.syncStream(); }
    stopSounds() {
        for (const group of sounds.values()) for (const channel of group) channel.stop();
        sounds.clear();
    }
    gotoAndPlay(frame) { this.play(); this.seek(frame); }
    gotoAndStop(frame) { this.stop(); this.seek(frame); }
    jump(frame, play) {
        if (this.executingFrameScript) { this.pendingTimelineJump = {frame, play}; return; }
        if (this.timelineJumpDepth >= 32) return;
        this.timelineJumpDepth = (this.timelineJumpDepth ?? 0) + 1;
        try {
            if (play) this.gotoAndPlay(frame);
            else this.gotoAndStop(frame);
        } finally { this.timelineJumpDepth--; }
    }
    elapsed() { return Math.trunc(performance.now() - playbackEpoch); }
    get variables() { return this.legacyVariables ??= Object.create(null); }
    legacyContext() { return legacy.context(this); }
    runLegacyClipEvent(flags, key = 0) {
        for (const [mask, expectedKey, action] of this.legacyClipHandlers ?? []) {
            const matched = flags & mask;
            if ((matched & ~legacyClipEvent.keyPress) || (matched && key === expectedKey)) this.run(action);
        }
    }

)JS" R"JS(    duplicateLegacy(source, name, depth) {
        depth = Math.trunc(Number(depth));
        if (!Number.isSafeInteger(depth)) return undefined;
        const row = source.parentLayer.row.slice();
        row[0] = depth;
        row[4] = String(name);
        const original = source.parentLayer.overrides;
        this.layers.get(depth)?.child?.detach();
        const layer = this.makeLayer(row);
        layer.dynamic = true;
        Object.assign(layer.overrides, original);
        layer.overrides.name = String(name);
        this.layers.set(depth, layer);
        this.namedLayers = null;
        this.update(layer);
        this.refreshMasks();
        layer.child?.start();
        return legacy.wrap(layer.child, layer.view);
    }

    attachLegacy(symbol, name, depth, init) {
        depth = Number(depth);
        if (!Number.isSafeInteger(depth)) return undefined;
        const {scene} = this.bundle;
        if (symbol === null) scene.clips[-1] ??= {frames: [[[], [], null, null, []]], labels: {}, streams: []};
        const keys = scene.legacySymbols;
        const key = String(symbol);
        const fallback = scene.swfVersion <= 6 ? Object.keys(keys ?? {}).find(item => item.toLowerCase() === key.toLowerCase()) : key;
        const id = symbol === null ? -1 : keys?.[key] ?? keys?.[fallback];
        if (id === undefined || !scene.clips[id]) return undefined;
        this.layers.get(depth)?.child?.detach();
        const layer = this.makeLayer([depth, id, [1, 0, 0, 1, 0, 0], 1, String(name), 0, true]);
        layer.dynamic = true;
        this.layers.set(depth, layer);
        this.namedLayers = null;
        this.refreshMasks();
        const view = legacy.wrap(layer.child, layer.view);
        if (init) for (const [key, value] of Object.entries(init)) layer.child.legacyContext().setMember(view, key, value);
        layer.child.start();
        return view;
    }

    initializeLegacy() {
        if (this.parent || this.id !== 0) return;
        const initializers = this.bundle.scene.legacyInitializers;
        if (!initializers) return;
        const executed = this.bundle.legacyInitialized ??= new Set();
        for (const [frame, action] of initializers) {
            if (frame > this.frame) break;
            if (!executed.has(action)) {
                executed.add(action);
                this.run(action);
            }
        }
    }

    removeLegacy(clip) {
        const layer = clip.parentLayer;
        if (!layer?.dynamic || this.layers.get(layer.row[0]) !== layer) return;
        clip.detach();
        this.layers.delete(layer.row[0]);
        this.namedLayers = null;
        this.refreshMasks();
    }

    swapLegacyDepth(clip, other) {
        const layer = clip.parentLayer, from = layer?.row[0];
        if (!layer || this.layers.get(from) !== layer) return;
        const to = other instanceof Clip ? (other.parent === this ? other.parentLayer.row[0] : NaN) :
            Math.trunc(Number(other));
        if (to === from || !Number.isSafeInteger(to)) return;
        const swap = this.layers.get(to);
        const move = (item, depth) => {
            item.row = item.row.slice();
            item.row[0] = depth;
            item.dynamic = true;
            this.layers.set(depth, item);
        };
        this.layers.delete(from);
        if (swap) move(swap, from);
        move(layer, to);
        this.namedLayers = null;
        this.refreshMasks();
    }

    initializeTree() {
        if (this.treeInitialized) return;
        this.treeInitialized = true;
        for (const layer of this.layers.values()) layer.child?.initializeTree();
        try { this.instance?.initialize(); }
        catch (error) { scriptProblem(error); }
    }

    start(dispatchAdded = true) {
        if (this.started) {
            if (this.detached) {
                this.detached = false;
                if (this.bundle.actions.length) legacy.start(this);
                if (this.parentLayer?.row[12]) registerLegacyClipActions(this, this.parentLayer.row[12]);
                for (const layer of this.layers.values()) layer.child?.start();
                this.refreshMasks();
                this.syncStream(true);
            }
            return;
        }
        if (!this.frame) this.seek(1, false);
        this.started = true;
        this.initializeLegacy();
        if (this.bundle.actions.length) legacy.start(this);
        if (this.parentLayer?.row[12]) {
            registerLegacyClipActions(this, this.parentLayer.row[12]);
            this.runLegacyClipEvent(legacyClipEvent.initialize);
            this.runLegacyClipEvent(legacyClipEvent.construct);
        }
        const primed = this.bundle.primedClips;
        if (primed && this.animated && !primed.has(this.id))
            for (const url of timelineAssetUrls(this.bundle.scene, this.bundle.page, [this.id], primed, 4)) rasterImage(url);
        this.initializeTree();
        if (!this.bundle.initialized.has(this.id)) {
            this.bundle.initialized.add(this.id);
            this.run(this.data.legacyInitialize);
        }
        for (const layer of this.layers.values()) layer.child?.start();
        if (dispatchAdded) this.node.dispatchEvent(scriptEvent("addedToStage"));
        if (this.frame === 1) this.enterFrame();
        if (this.legacyClipHandlers) this.runLegacyClipEvent(legacyClipEvent.load);
        this.syncStream(true);
    }

    namedLayer(name) {
        const folded = this.bundle.scene.swfVersion <= 6;
        if (!this.namedLayers) {
            let named;
            for (const layer of this.layers.values()) {
                const label = layer.overrides.name ?? layer.row[4];
                const key = folded && label != null ? String(label).toLowerCase() : label;
                if (key && !named?.has(key)) (named ??= new Map()).set(key, layer);
            }
            this.namedLayers = named ?? unnamedLayers;
        }
        return this.namedLayers.get(folded && typeof name === "string" ? name.toLowerCase() : name);
    }

    control(name, method, frame) {
        const child = this.namedLayer(name)?.child;
        if (child) child[method](frame);
    }

    set(name, property, value) {
        const named = this.namedLayer(name);
        if (named) named.view[property] = value;
    }

    get(name, key) { return this.namedLayer(name)?.view[key]; }

    drawGraphics() {
        if (!this.drawing) {
            this.drawing = element("g");
            scriptDrawings.set(this.node, this.drawing);
            this.node.prepend(this.drawing);
            this.drawingMethods = graphics(this.drawing);
        }
        return this.drawingMethods;
    }

    updateProperty(layer, name, value) {
        if (coordinates.has(name)) {
            const number = Number(value);
            if (!Number.isFinite(number * 20)) return;
            value = number;
        }
        if (Object.is(layer.overrides[name], value)) return;
        layer.overrides[name] = value;
        if (name === "name") { this.namedLayers = null; return; }
        this.update(layer, name !== "alpha" && coordinates.has(name));
    }

    releaseStream() {
        const audio = this.stream?.audio;
        this.stream = null;
        activeStreams.delete(this);
        if (audio) {
            audio.pause();
            audio.removeAttribute("src");
            audio.load();
        }
    }

    syncStream(force = false) {
        if (!this.data.streams.length || !this.started) return;
        const track = this.data.streams.find(([first, last]) => this.frame >= first && this.frame <= last);
        if (!track) { this.releaseStream(); return; }
        if (this.stream?.track !== track) {
            this.releaseStream();
            const audio = new Audio(new URL(track[2], this.bundle.page));
            audio.volume = streamVolume(this.node);
            this.stream = { track, audio };
            activeStreams.add(this);
            audio.addEventListener("loadedmetadata", () => {
                if (this.stream?.audio === audio) this.syncStream(true);
            }, { once: true });
            force = true;
        }
        const stream = this.stream, audio = stream.audio;
        if (!running || !this.playing) {
            if (!audio.paused) audio.pause();
            stream.seekPending = true;
            return;
        }
        const [, , , offset] = track;
        const time = Math.max(0, (this.frame - track[0]) / this.bundle.scene.fps + offset);
        syncTimelineAudio(stream, time, force);
        if (audio.paused && !audio.ended && !stream.pendingPlay && !stream.waitingForGesture) {
            stream.pendingPlay = true;
            audio.play().catch(error => { stream.waitingForGesture = error.name === "NotAllowedError"; })
                .finally(() => { stream.pendingPlay = false; });
        }
    }

    run(action, ...parameters) {
        const actions = this.bundle.actions;
        if (action === null || !actions[action] || this.calls >= 32) return;
        try { ++this.calls; return actions[action](this, ...parameters); }
        catch (error) { scriptProblem(error); }
        finally { --this.calls; }
    }

    makeLayer(row, ancestry = this.ancestors, dynamicText = null) {
        const data = this.bundle.scene;
        const id = row[1];
        const node = element("g");
        const layer = { row, node, child: null, view: null, overrides: Object.create(null) };
        if (ancestry.length <= 24 && !ancestry.includes(id)) {
            if (data.clips[id]) {
                layer.child = new Clip(id, node, ancestry, this, layer);
                layer.view = layer.child.view;
                layer.child.seek(1, false);
                if (this.data.frames.length === 1 && layer.child.hasTileEdges &&
                    layer.child.layers.size === 1 && !layer.child.data.type) {
                    layer.tileWrapper = true;
                    this.hasTileEdges = true;
                }
            } else if (data.buttons[id]) {
                layer.button = makeButton(data.buttons[id], node, this, [...ancestry, id]);
            } else {
                const definition = dynamicText ?? data.assets[id];
                if (definition?.text === undefined) {
                    if (definition?.staticText) {
                        layer.staticText = definition.staticText;
                        staticTexts.set(node, layer.staticText);
                    }
                    layer.assetId = timelineAsset(row, data);
                    layer.asset = asset(layer.assetId, this.bundle);
                    if (definition?.tileEdges && this.data.frames.length === 1) {
                        layer.tile = definition;
                        this.hasTileEdges = true;
                    }
                    node.setAttribute("data-flash-static", "");
                    node.append(layer.asset);
                }
                else {
                    layer.field = createTextField(definition, (type, detail) => node.dispatchEvent(scriptEvent(type, true, false, detail)),
                        data.fonts?.[definition.fontId] ?? data.fontClasses?.[definition.fontClass], (...bounds) => new Rectangle(...bounds),
                        (...args) => loadInlineImage(...args, this.bundle));
                    node.append(layer.field.node);
                    if (this.bundle.actions.length && definition.variable)
                        bindLegacyField(this, layer.field, definition.variable);
                }
            }
        }
        if (!layer.view) layer.view = displayView(this, null, layer, node).view;
        if (this.bundle.actions.length) legacyOwners.set(layer.view, this);
        this.update(layer);
        return layer;
    }

    invalidateTileBacking(layer) {
        if (this.backing?.owners.has(layer)) {
            this.backing.node.remove();
            this.backing = null;
        }
        if (this.parentLayer?.tileWrapper) this.parent.invalidateTileBacking(this.parentLayer);
    }

    update(layer, geometryOnly = false) {
        if (this.backing || this.parentLayer?.tileWrapper) this.invalidateTileBacking(layer);
        const { row, node, overrides } = layer;
        let [a, b, c, d, x, y] = overrides.matrix ?? row[2];
        if (overrides.x !== undefined) x = Number(overrides.x) * 20;
        if (overrides.y !== undefined) y = Number(overrides.y) * 20;
        if (overrides.scaleX !== undefined) {
            const ratio = overrides.scaleX / (Math.hypot(a, b) || 1);
            a *= ratio; b *= ratio;
        }
        if (overrides.scaleY !== undefined) {
            const ratio = overrides.scaleY / (Math.hypot(c, d) || 1);
            c *= ratio; d *= ratio;
        }
        if (overrides.rotation !== undefined) {
            const rotation = overrides.rotation * Math.PI / 180 - Math.atan2(b, a);
            const cos = Math.cos(rotation), sin = Math.sin(rotation);
            [a, b, c, d] = [a*cos-b*sin, a*sin+b*cos, c*cos-d*sin, c*sin+d*cos];
        }
        if (Number.isFinite(a) && Number.isFinite(b) && Number.isFinite(c) && Number.isFinite(d) &&
            Number.isFinite(x) && Number.isFinite(y))
            setLayerAttribute(node, "transform", "matrix(" + a + " " + b + " " + c + " " + d + " " + x + " " + y + ")");
        if (geometryOnly) return;
        if (layer.asset && row[11] !== layer.ratio) {
            layer.ratio = row[11];
            const id = timelineAsset(row, this.bundle.scene);
            if (id !== layer.assetId) {
                const replacement = asset(id, this.bundle);
                layer.asset.replaceWith(replacement);
                layer.asset = replacement;
                layer.assetId = id;
            }
        }
        const color = row[8], effects = row[9];
        const needsColor = color && (color[0] !== 256 || color[1] !== 256 || color[2] !== 256 ||
            color[4] || color[5] || color[6] || color[7]);
        const explicitColor = scriptColors.has(node);
        const transform = !needsColor || explicitColor ? null : overrides.alpha === undefined ? color :
            [...color.slice(0, 3), Math.round(overrides.alpha * 256), ...color.slice(4, 7), 0];
        if (transform) authoredTints.set(node, transform);
        else authoredTints.delete(node);
        const filter = transform || effects?.length ? svgFilter(transform, effects ?? []) : null;
        if (filter !== node.getAttribute("filter")) {
            if (filter) node.setAttribute("filter", filter);
            else node.removeAttribute("filter");
            updateFilterMarker(node);
            if (!node.style.filter) trackRgbScope(node, transform, filter);
            if (rgbScopeRefs.size) colorScopesDirty = true;
        }
        layer.opacity = transform || explicitColor ? 1 : overrides.alpha ?? row[3];
        setLayerAttribute(node, "opacity", layer.opacity);
        this.updateLayerBlend(layer);
        setLayerAttribute(node, "display", (overrides.visible ?? row[6]) ? "inline" : "none");
    }

    updateLayerBlend(layer) {
        const { row, node, overrides } = layer;
        const authored = overrides.blendMode ?? row[10];
        let blend = blendModes[authored] ?? authored;
        // SVG opacity isolates a group. A single blended child must see the backdrop outside that group.
        const child = (!blend || blend === "normal") && layer.opacity < 1 && layer.child?.layers.size === 1 &&
            node.childElementCount === 1 ? node.firstElementChild : null;
        const hoisted = child?.style.mixBlendMode ? child : null;
        if (layer.hoistedBlend !== hoisted) {
            layer.hoistedBlend?.removeAttribute("data-flash-blend-hoisted");
            hoisted?.setAttribute("data-flash-blend-hoisted", "");
            layer.hoistedBlend = hoisted;
        }
        if (hoisted) blend = hoisted.style.mixBlendMode;
        if (blend || node.style.mixBlendMode || node.style.isolation) displayBlend(node, blend);
    }

)JS" R"JS(    refreshMasks() {
        if (this.parentLayer?.tileWrapper) this.parent.invalidateTileBacking(this.parentLayer);
        const items = new Map();
        let masksByLayer = null;
        const layers = [...this.layers].sort((a, b) => a[0] - b[0]);
        this.childList.synchronize(layers.map(([, layer]) => layer.view));
        const visibleLayers = new Set(this.childList.order);
        this.timelineChildren = [];
        let active = [];
        for (const [depth, layer] of layers) {
            if (!visibleLayers.has(layer.view)) continue;
            if (layer.child?.animated) this.timelineChildren.push(layer.child);
            if (active.length) active = active.filter(mask => mask.end >= depth);
            if (layer.row[5] > depth) {
                let mask = this.maskNodes?.get(layer.node);
                if (!mask) {
                    mask = element("mask", { id: "mask-" + (++masks), "mask-type": "alpha" });
                    symbols.append(mask);
                }
                layer.maskKey = undefined;
                if (layer.node.parentNode !== mask) mask.append(layer.node);
                (masksByLayer ??= new Map()).set(layer.node, mask);
                active.push({ id: mask.id, end: layer.row[5] });
                items.set(layer.view, null);
            } else {
                const key = active.length ? active.map(mask => mask.id).join(" ") : "";
                if (layer.maskKey !== key) {
                    layer.maskKey = key;
                    let node = layer.node;
                    for (const mask of active) {
                        const wrapper = element("g", { mask: "url(#" + mask.id + ")" });
                        wrapper.append(node);
                        node = wrapper;
                    }
                    layer.rendered = node;
                }
                items.set(layer.view, layer.rendered);
            }
        }
        if (this.maskNodes) for (const [node, mask] of this.maskNodes) if (!masksByLayer?.has(node)) mask.remove();
        this.maskNodes = masksByLayer;
        this.animated = this.data.frames.length > 1 || this.timelineChildren.length > 0;
        const ordered = this.childList.order.map(view => items.has(view) ? items.get(view) : displayNodes.get(view)).filter(Boolean);
        if (this.hasTileEdges) {
            this.backing = tileBacking(layers.map(([, layer]) => layer).filter(layer => visibleLayers.has(layer.view)));
            if (this.backing) ordered.unshift(this.backing.node);
        }
        if (this.drawing) ordered.unshift(this.drawing);
        reconcileChildren(this.node, ordered);
    }

    detach() {
        if (this.detached) return;
        this.detached = true;
        if (this.legacyClipHandlers) {
            this.runLegacyClipEvent(legacyClipEvent.unload);
            registerLegacyClipActions(this, null);
            this.legacyPointerInside = this.legacyPressed = false;
        }
        if (this.bundle.actions.length) legacy.detach(this);
        this.releaseStream();
        for (const layer of this.layers.values()) layer.child?.detach();
        if (this.maskNodes) {
            for (const mask of this.maskNodes.values()) mask.remove();
            this.maskNodes = null;
        }
    }

    seek(requested, dispatch = true) {
        const frame = typeof requested === "string" && Object.hasOwn(this.data.labels, requested)
            ? this.data.labels[requested] : Math.trunc(Number(requested));
        if (!Number.isFinite(frame) || this.calls >= 32) return;
        const target = Math.max(1, Math.min(frame, this.data.frames.length));
        if (target === this.frame) return;
        const rebuild = target !== this.frame + 1;
        let [updates, removals, color] = this.data.frames[target - 1];
        if (rebuild) {
            const snapshot = timelineSnapshot(this.data, target);
            const placements = snapshot.placements;
            color = snapshot.color;
            removals = [...this.layers].filter(([depth, layer]) => !layer.dynamic && !placements.has(depth)).map(([depth]) => depth);
            updates = placements.values();
        }
        if (this === root && color) background.setAttribute("fill", color);
        let changed = false;
        let addedClips;
        for (const depth of removals) {
            this.layers.get(depth)?.child?.detach();
            changed = this.layers.delete(depth) || changed;
        }
        if (changed) this.namedLayers = null;
        for (const row of updates) {
            const old = this.layers.get(row[0]);
            if (old?.row === row) continue;
            if (old?.row[1] === row[1] && old.row[7] === row[7]) {
                const previous = old.row;
                if (previous[5] !== row[5]) changed = true;
                if (previous[4] !== row[4]) {
                    this.namedLayers = null;
                    this.childList.invalidateNames();
                }
                old.row = row;
                if (old.child?.started && !old.child.detached && previous[12] !== row[12])
                    registerLegacyClipActions(old.child, row[12]);
                const geometryOnly = previous[3] === row[3] && previous[6] === row[6] &&
                    previous[8] === row[8] && previous[9] === row[9] &&
                    previous[10] === row[10] && previous[11] === row[11];
                this.update(old, geometryOnly);
            } else {
                old?.child?.detach();
                const layer = this.makeLayer(row);
                this.layers.set(row[0], layer);
                this.namedLayers = null;
                if (this.started && layer.child) (addedClips ??= []).push(layer.child);
                changed = true;
            }
        }
        this.frame = target;
        if (this.started) this.initializeLegacy();
        if (changed) this.refreshMasks();
        if (this.parent && this.parentLayer.opacity < 1) this.parent.updateLayerBlend(this.parentLayer);
        if (addedClips) {
            for (const clip of addedClips) clip.initializeTree();
            for (const clip of addedClips) if (clip.node.isConnected) clip.start();
        }
        if (dispatch) this.enterFrame();
        this.syncStream(rebuild);
    }

    enterFrame() {
        const [, , , action, events] = this.data.frames[this.frame - 1];
        for (const sound of events) playSound(sound, this);
        this.run(action);
        const callback = this.frameScripts?.get(this.frame);
        if (callback) {
            this.executingFrameScript = true;
            try { callback(); }
            catch (error) { scriptProblem(error); }
            finally { this.executingFrameScript = false; }
            const pending = this.pendingTimelineJump;
            this.pendingTimelineJump = undefined;
            if (pending) this.jump(pending.frame, pending.play);
        }
    }

    tick() {
        const children = this.timelineChildren;
        if (this.playing && this.data.frames.length > 1) {
            if (this === root && !loopFromMenu && this.frame === this.data.frames.length) this.stop();
            else this.seek(this.frame % this.data.frames.length + 1);
        }
        for (const child of children) if (child.node.isConnected) child.tick();
    }
}

)JS" R"JS(const timelineSnapshots = new WeakMap();
function timelineSnapshot(timeline, frame) {
    let cache = timelineSnapshots.get(timeline);
    const existing = cache?.get(frame);
    if (existing) return existing;
    const placements = new Map();
    let color = "#fff";
    for (let index = 0; index < frame; ++index) {
        const [rows, removed, fill] = timeline.frames[index];
        for (const depth of removed) placements.delete(depth);
        for (const row of rows) placements.set(row[0], row);
        if (fill) color = fill;
    }
    const snapshot = { placements, color };
    // Share immutable placement rows across instances of the same symbol.
    if (placements.size <= 256) {
        if (!cache) timelineSnapshots.set(timeline, cache = new Map());
        if (cache.size >= 4) cache.delete(cache.keys().next().value);
        cache.set(frame, snapshot);
    }
    return snapshot;
}

function makeLinkedClip(id, bundle) {
    const node = element("g");
    const layer = { row: [0, id, [1, 0, 0, 1, 0, 0], 1, "", 0, true], node, overrides: Object.create(null) };
    const clip = new Clip(id, node, [], null, layer, false, bundle);
    clip.seek(1, false);
    clip.view.bindView = view => {
        clip.view = view;
        displayViews.set(node, view);
        displayNodes.set(view, node);
        displayTypes.set(view, "MovieClip");
    };
    authoredClips.set(node, clip);
    node.addEventListener("addedToStage", () => clip.start(false));
    node.addEventListener("removedFromStage", () => clip.detach());
    return clip.view;
}

function makeLinkedButton(id, bundle) {
    const owner = bundle.buttonOwner ??= new Clip(0, element("g"), [], null, null, false, bundle);
    const layer = owner.makeLayer([0, id, [1, 0, 0, 1, 0, 0], 1, "", 0, true], []);
    layer.standalone = true;
    layer.view.bindView = view => {
        layer.view = view;
        displayViews.set(layer.node, view);
        displayNodes.set(view, layer.node);
        displayTypes.set(view, "SimpleButton");
    };
    return layer.view;
}

const frameEvent = scriptEvent("enterFrame");
const frameEventMethods = {
    formatToString: formatEvent,
    toString() { return formatEvent.call(this, "Event", "type", "bubbles", "cancelable", "eventPhase"); },
    clone() { return flashEvents.construct("Event", [this.type, this.bubbles, this.cancelable]); },
    preventDefault: () => frameEvent.preventDefault(),
    stopPropagation: () => frameEvent.stopPropagation(),
    stopImmediatePropagation: () => frameEvent.stopImmediatePropagation(),
    isDefaultPrevented: () => frameEvent.defaultPrevented,
};
const frameDispatch = [];

// The browser may deliver the release in a different tab. Do not leave an
// ActionScript movement key latched while the background clock is running.
const heldKeys = new Map();
stage.addEventListener("keydown", event => {
    if (!event.repeat && event.keyCode && !event.isComposing)
        heldKeys.set(event.code || event.keyCode, {code:event.code, key:event.key,
            keyCode:event.keyCode, location:event.location, bubbles:true});
}, true);
window.addEventListener("keyup", event => heldKeys.delete(event.code || event.keyCode), true);
function releaseStageKeys() {
    if (!heldKeys.size) return;
    const pending = [...heldKeys.values()];
    heldKeys.clear();
    for (const key of pending) stage.dispatchEvent(new KeyboardEvent("keyup", key));
}
window.addEventListener("blur", releaseStageKeys);

// Browsers stop requestAnimationFrame in a background tab, but Flash keeps
// dispatching ENTER_FRAME. Keep the simulation on the same monotonic clock
// when the browser groups timer callbacks. Never replay a hidden queue on paint.
// Batch background ticks. A request/response clock avoids a queue of
// stale messages if the main thread is suspended. Only create a worker
// while hidden; fall back to a normal timer under restrictive CSPs.
let hiddenClock = null, useTimer = false;
function stopHiddenClock() {
    hiddenClock?.terminate();
    hiddenClock = null;
}
function requestBackgroundFrame(delay) {
    if (!useTimer) {
        try {
            if (!hiddenClock) {
                const code = "onmessage = e => setTimeout(() => postMessage(0), e.data)";
                const url = URL.createObjectURL(new Blob([code], {type:"text/javascript"}));
                try { hiddenClock = new Worker(url); }
                finally { URL.revokeObjectURL(url); }
                const clock = hiddenClock;
                clock.onmessage = () => { if (clock === hiddenClock) backgroundFrame(); };
                clock.onerror = () => {
                    if (clock !== hiddenClock) return;
                    stopHiddenClock();
                    useTimer = true;
                    if (document.hidden) scheduleFrame();
                };
            }
            hiddenClock.postMessage(delay);
            return;
        } catch {
            stopHiddenClock();
            useTimer = true;
        }
    }
    hiddenTimer = setTimeout(backgroundFrame, delay);
}
let paintFrame = null, hiddenTimer = null;
function scheduleFrame() {
    if (document.hidden) {
        if (scratchLayers.length) dropScratchLayers();
        const delay = Math.min(1000, Math.max(200, 1000 / stageView.frameRate - accumulated));
        requestBackgroundFrame(delay);
    } else {
        paintFrame = requestAnimationFrame(animate);
    }
}
function backgroundFrame() {
    hiddenTimer = null;
    if (document.hidden) animate(performance.now());
}
function switchFrameDriver() {
    stopHiddenClock();
    if (paintFrame !== null) cancelAnimationFrame(paintFrame);
    if (hiddenTimer !== null) clearTimeout(hiddenTimer);
    paintFrame = hiddenTimer = null;
    const now = performance.now();
    // Complete the last partial timer interval before accepting new input.
    try {
        if (document.hidden) releaseStageKeys();
        else if (running && !systemPaused && previous !== undefined) advanceTimeline(now, true);
    } finally {
        previous = now;
        accumulated %= 1000 / stageView.frameRate;
        scheduleFrame();
    }
}

function advanceTimeline(time, hidden) {
    const movieStep = 1000 / data.fps;
    const interval = 1000 / stageView.frameRate;
    const elapsed = Math.max(0, time - (previous ?? time));
    const limit = hidden ? 1250 : 100;
    accumulated = Math.min(accumulated + Math.min(elapsed, limit), Math.max(limit, interval));
    // Hidden timers commonly arrive once per second. Bound the work in
    // either mode so a sleeping machine cannot trigger an unbounded loop.
    const workLimit = accumulated >= 2 * interval ? performance.now() + (hidden ? 32 : 8) : Infinity;
    while (accumulated >= interval) {
        for (const reference of frameListeners) frameDispatch.push(reference);
        for (const reference of frameDispatch) {
            const node = reference.deref();
            if (node) node.dispatchEvent(frameEvent);
            else frameListeners.delete(reference);
        }
        frameDispatch.length = 0;
        legacy.tick();
        if (legacyFrameActions.size)
            for (const clip of [...legacyFrameActions]) if (clip.node.isConnected) clip.runLegacyClipEvent(legacyClipEvent.enterFrame);
        if (root.node.isConnected) root.tick();
        for (const reference of scriptedNodes) {
            const node = reference.deref();
            if (!node) { scriptedNodes.delete(reference); continue; }
            const clip = authoredClips.get(node);
            if (!clip) { untrackScriptedNode(node); continue; }
            if (!node.isConnected) {
                if (clip.started && !clip.detached) clip.detach();
                continue;
            }
            if (!clip.started || clip.detached) clip.start();
            if (clip?.animated) {
                const movieInterval = 1000 / clip.bundle.scene.fps;
                clip.time = (clip.time ?? 0) + movieStep;
                while (clip.time + 0.01 >= movieInterval) {
                    clip.tick();
                    clip.time -= movieInterval;
                }
            }
        }
        accumulated -= interval;
        if (accumulated >= interval && performance.now() >= workLimit) break;
    }
}

function animate(time) {
    paintFrame = null;
    scheduleFrame();
    if (systemPaused) { previous = time; return; }
    if (document.hidden) {
        if (running) advanceTimeline(time, true);
        previous = time;
        return;
    }
    if (pendingViewports.size) {
        for (const node of pendingViewports) updateViewport(node);
        pendingViewports.clear();
    }
    for (const reference of activeHitAreas) {
        const node = reference.deref();
        if (!node) activeHitAreas.delete(reference);
        else if (node.isConnected) updateHitArea(node);
    }
    invalidateViewport();
    if (running) advanceTimeline(time, false);
    previous = time;
    if (renderRequested) {
        renderRequested = false;
        for (const reference of [...renderListeners]) {
            const node = reference.deref();
            if (node) node.dispatchEvent(scriptEvent("render"));
            else renderListeners.delete(reference);
        }
    }
    for (const draw of pendingBitmapDraws) draw();
    pendingBitmapDraws.clear();
    if (activeScriptMasks.size) updateScriptMasks();
    refreshDirectionalFilters();
    refreshColorScopes();
}

try {
    const configuration = Promise.all([
        fetch(new URL("network.json", import.meta.url)).catch(() => null),
        fetch(new URL("catalog.json", import.meta.url)).catch(() => null),
    ]);
    const {scene, actions, definitions, wasm} = await loadMovieFiles(bundleUrl, {html: documentUrl});
    data = scene;
    loaderMetadata.get(loaderInfo).media = swfLoaderMetadata(data);
    const bitmapSources = Promise.all([preloadVisuals(data, definitions, bundleUrl),
        preloadLinkedPixels(data, bundleUrl), preloadLinkedBytes(data, bundleUrl), loadFonts(data, bundleUrl)]);
    const [network, index] = await configuration;
    let hasMovieRoutes = false;
    if (index?.ok) {
        catalog = Object.create(null);
        const { movies, packages, sources = {}, projectMovieRoutes, recoveredSources = [] } = await index.json();
        const recovered = new Set(recoveredSources);
        hasMovieRoutes = projectMovieRoutes === true;
        for (const [path, html] of Object.entries(movies)) {
            const route = { html, bundle: packages[path], source: recovered.has(path) ? null : path };
            catalog[path.toLowerCase()] ??= route;
            catalog[path] = route;
            if (wasmRuntime && route.bundle)
                wasmRoutes.set(new URL(route.bundle.slice(1), projectUrl).href,
                    {html: new URL(html.slice(1), projectUrl), source: sources[route.bundle]});
        }
        if (wasmRuntime && data.workspace) data.workspace.source = wasmRoutes.get(bundleUrl.href)?.source;
    }
    const source = new URL(documentUrl);
    source.pathname = movieExtension(documentUrl, ".swf").pathname;
    imageKernels = await wasmImages;
    mainBundle = makeBundle(data, actions, definitions, bundleUrl, source, wasm);
    loaderInfo.applicationDomain = mainDomain;
    mainDomain.install(mainBundle.classes);
    loaderInfo.url = mainBundle.source.href;
    loaderInfo.loaderURL = loaderInfo.url;
    const config = network?.ok ? await network.json() : {};
    if (data.actionScriptVersion === 2 && config.avm1?.browserServices === true) {
        const {browserServices} = await import("./avm1-browser.js");
        legacyBrowser = await browserServices(source,browserMedia.legacyFileAction,()=>remoteStorageInfo(source));
    }
    if (hasMovieRoutes || config.projectMovieRoutes) {
        try {
            const routes = await fetch(new URL("movie-routes.json", import.meta.url));
            if (!routes.ok) throw new Error("movie-routes.json : HTTP " + routes.status);
            movieRoutes = await routes.json();
        } catch (error) { scriptProblem(error); }
    }
    if (network?.ok) {
        sockets = Object.assign(Object.create(null), Object.fromEntries(
            Object.entries(config.sockets ?? {}).map(([key, endpoint]) => [key.trim().toLowerCase(), endpoint])));
        httpRoutes = config.http ?? httpRoutes;
        for (const [map, routes] of [[rtmpRoutes, config.rtmp], [rtmpPublishRoutes, config.rtmpPublish],
            [rtmpSessionRoutes, config.rtmpSessions]])
            for (const [uri, alias] of Object.entries(routes ?? {}))
                if (/^rtmps?:\/\//i.test(uri) && /^[A-Za-z0-9_-]{1,64}$/.test(alias))
                    map.set(map === rtmpSessionRoutes ? uri : uri.replace(/\/$/, ""), alias);
        movieRoutes = Object.assign(Object.create(null), movieRoutes, config.movieRoutes);
        requireOriginalMovies = config.originalMovieBytes === true;
        originalMovies = requireOriginalMovies || (config.originalMovieBytes !== false &&
            Number.isInteger(config.backendPort) && config.backendPort > 0 && config.backendPort <= 65535 &&
            ["127.0.0.1", "localhost"].includes(location.hostname));
        lazyAssetPaths = Array.isArray(config.lazyAssetPaths) ?
            config.lazyAssetPaths.filter(path => typeof path === "string" && path.startsWith("/") && path.endsWith("/")) : [];
        loaderInfo.parameters = Object.assign(Object.create(null), config.parameters, loaderInfo.parameters);
    }
    const [original] = await Promise.all([readMovieSource(data, bundleUrl), bitmapSources]);
    loaderInfo.bytes = movieReference(bundleUrl, mainBundle.source, data, original);
    loaderInfo.bytesLoaded = loaderInfo.bytesTotal = data.byteSize;
    stage.setAttribute("viewBox", data.viewBox.join(" "));
    invalidateViewport();
    const [x, y, width, height] = data.viewBox;
    for (const [key, value] of Object.entries({ x, y, width, height })) {
        background.setAttribute(key, value);
        stageBounds.setAttribute(key, value);
    }
    background.setAttribute("fill", "#fff");
    root = new Clip(0, art);
    stageChildren.synchronize([root.view]);
    root.info = loaderInfo;
    loaderInfo.content = root.view;
    root.seek(1, false);
    stage.tabIndex = -1;
    stage.addEventListener("pointerdown", event => {
        if (!event.isPrimary || event.button !== 0) return;
        const editor = event.target.closest("input, textarea, select, button, a, [contenteditable=true], [contenteditable=plaintext-only]");
        pointerEditor = editor?.matches("input, textarea, [contenteditable]") ? { node: editor, id: event.pointerId } : null;
        if (pointerEditor) editor.focus({ preventScroll: true });
        else if (!editor) stage.focus({ preventScroll: true });
    }, true);
    for (const type of ["pointerup", "pointercancel"]) document.addEventListener(type, event => {
        if (event.pointerId !== pointerEditor?.id) return;
        const { node } = pointerEditor;
        pointerEditor = null;
        // Authored popup managers can remove and reinsert a window when it is raised.
        if (type === "pointerup" && node.isConnected && node !== document.activeElement)
            node.focus({ preventScroll: true });
    }, true);
    for (const type of ["pointerup", "keydown"]) stage.addEventListener(type, () => {
        browserMedia.resumeAudio();
        for (const clip of activeStreams) {
            clip.stream.waitingForGesture = false;
            clip.syncStream();
        }
    }, { capture: true, passive: true });
    stage.focus({ preventScroll: true });
    running = true;
    root.start();
    loaderInfo.dispatchEvent(scriptEvent("complete"));
    {
        for (const type of ["pointermove", "pointerdown", "pointerleave"])
            stage.addEventListener(type, event => dispatchLegacyClipPointer(event, type), {passive: true});
        for (const type of ["pointerup", "pointercancel"])
            document.addEventListener(type, event => dispatchLegacyClipPointer(event, type), {passive: true});
        document.addEventListener("keydown", event => {
            if (!running || (event.target !== document.body && !stage.contains(event.target))) return;
            if (!actions.length && !legacyClipActions.size) return;
            const code = event.keyCode;
            if (code) legacy.key(code, true, event);
            if ((event.target === document.body || event.target === stage) && [32, 37, 38, 39, 40].includes(code))
                event.preventDefault();
            const special = { ArrowLeft: 1, ArrowRight: 2, Home: 3, End: 4, Insert: 5, Delete: 6, Backspace: 8,
                Enter: 13, ArrowUp: 14, ArrowDown: 15, PageUp: 16, PageDown: 17, Tab: 18, Escape: 19 };
            const key = special[event.key] ?? (event.key.length === 1 ? event.key.charCodeAt(0) : 0);
            if (key && !event.repeat)
                for (const node of stage.querySelectorAll("[data-avm1-keys]"))
                    legacyButtonKeys.get(node)?.(key);
            if (legacyClipActions.size)
                for (const clip of [...legacyClipActions]) if (clip.node.isConnected)
                    clip.runLegacyClipEvent(legacyClipEvent.keyDown | (key && !event.repeat ? legacyClipEvent.keyPress : 0), key);
        }, true);
        window.addEventListener("keyup", event => {
            legacy.key(event.keyCode, false, event);
            if (running && legacyClipActions.size)
                for (const clip of [...legacyClipActions]) if (clip.node.isConnected) clip.runLegacyClipEvent(legacyClipEvent.keyUp);
        });
        window.addEventListener("blur", () => legacy.clearKeys());
    }
    document.addEventListener("visibilitychange", switchFrameDriver);
    if (document.hidden) previous = performance.now();
    scheduleFrame();
} catch (error) {
    console.error(error);
    if (location.protocol === "file:") console.error(document.documentElement.lang === "en" ?
        "Serve this export over HTTP. See LISEZ-MOI.txt." : "Ouvre cet export via HTTP. Consulte LISEZ-MOI.txt.");
}
)JS";

}
}

namespace flash
{
namespace
{
struct Packages
{
    std::filesystem::path root, destination;
    std::map<std::filesystem::path, std::filesystem::path> converted;
    unsigned sequence{};
    std::size_t expanded{};
    struct Visuals
    {
        struct Bucket { std::mutex mutex; std::set<std::wstring> written; };
        std::array<Bucket, 32> buckets;
    };
    Visuals* visuals{};
    WebBackend backend{};
    bool english{};
};

struct WorkspaceMovie
{
    std::filesystem::path path, page;
    std::string url;
    std::string package;
    std::shared_ptr<const Movie> edited;
};

struct WebRoute
{
    std::filesystem::path page, bundle;
    bool recovered = false;
    std::string source;
};

std::string method_value(const web::WebMethod& method)
{
    if (method.function.empty() && method.diagnostic.empty())
        return "null";
    return std::format("{{ hidden: {}, error: {}, call: {}{}{} }}", method.private_access,
        method.diagnostic.empty() ? "null" : web::json_string(method.diagnostic),
        method.function.empty() ? "null" : method.function,
        method.wasm ? std::format(", wasm: {}", *method.wasm) : std::string{},
        method.wasm_math ? std::format(", wasmMath: {}", method.wasm_math) : std::string{});
}

template<class Entries, class Format>
std::string class_entries(const Entries& entries, Format format)
{
    std::string output = "{";
    for (const auto& [key, member] : entries)
    {
        if (output.size() > 1)
            output += ',';
        output.append("\n    [").append(web::json_string(key)).append("]: ").append(format(member));
    }
    return output + (entries.empty() ? "}" : "\n}");
}

std::string class_modules(const web::WebProgram& program, bool packaged = false)
{
    const auto slot_value = [](const web::WebSlot& slot)
    {
        return std::format("{{ hidden: {}, {}type: {}, value: {} }}", slot.private_access, slot.constant ? "constant: true, " : "", web::json_string(slot.type),
            slot.value.empty() ? "null" : slot.value);
    };
    return (packaged ? "const definitions = " : "export const definitions = ") + class_entries(program.classes, [&](const web::WebClass& type)
    {
        std::string interfaces = "[";
        for (const auto& name : type.interfaces)
        {
            if (interfaces.size() > 1)
                interfaces += ", ";
            interfaces += web::json_string(name);
        }
        std::string reflection;
        if (!type.nonpublic.empty())
        {
            reflection += ",\n    nonpublic: [";
            for (const auto& member : type.nonpublic) reflection += web::json_string(member) + ',';
            reflection += ']';
        }
        if (!type.metadata.empty())
            reflection += ",\n    metadata: " + class_entries(type.metadata, [](const auto& entries)
            {
                std::string result = "[";
                for (const auto& entry : entries)
                {
                    result += '[' + web::json_string(entry.name) + ",[";
                    for (const auto& [key, value] : entry.arguments)
                        result += '[' + web::json_string(key) + ',' + web::json_string(value) + "],";
                    result += "]],";
                }
                return result + ']';
            });
        return std::format("{{\n    base: {},\n    sealed: {},\n    interfaces: {}],\n    construct: {},\n    initialize: {},\n"
            "    slots: {},\n    staticSlots: {},\n    methods: {},\n    statics: {}{}\n}}", web::json_string(type.base), type.sealed, interfaces,
            method_value(type.constructor), method_value(type.initialize),
            class_entries(type.slots, slot_value), class_entries(type.static_slots, slot_value),
            class_entries(type.methods, method_value), class_entries(type.statics, method_value), reflection);
    }) + ";\n";
}

std::string utf8_path(const std::filesystem::path& path)
{
    const auto text = path.generic_u8string();
    return {reinterpret_cast<const char*>(text.data()), text.size()};
}

std::array<UCHAR, 32> asset_digest(ByteView bytes)
{
    std::array<UCHAR, 32> digest{};
    if (!BCRYPT_SUCCESS(BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0,
        const_cast<PUCHAR>(bytes.data()), static_cast<ULONG>(bytes.size()),
        digest.data(), static_cast<ULONG>(digest.size()))))
        throw std::runtime_error("Impossible de calculer l’empreinte d’une ressource HTML5.");
    return digest;
}

std::string digest_text(const std::array<UCHAR, 32>& digest)
{
    constexpr std::string_view hex = "0123456789abcdef";
    std::string text;
    text.reserve(64);
    for (const auto value : digest)
    {
        text += hex[value >> 4];
        text += hex[value & 15];
    }
    return text;
}

std::string shared_visual(const Asset& asset, const std::filesystem::path& root,
    const std::filesystem::path& package, Packages::Visuals& visuals, ExportReport& report)
{
    const auto digest = asset_digest(asset.bytes);
    auto& bucket = visuals.buckets[digest[0] % visuals.buckets.size()];
    auto filename = std::filesystem::path(digest_text(digest)).wstring();
    filename += asset.extension;
    const auto path = root / "assets" / filename;
    {
        const std::scoped_lock lock(bucket.mutex);
        if (!bucket.written.contains(filename))
        {
            write_file(path, asset.bytes);
            bucket.written.insert(std::move(filename));
            ++report.files;
        }
    }
    return utf8_path(path.lexically_relative(package));
}

bool inside(const std::filesystem::path& root, const std::filesystem::path& path)
{
    const auto relative = path.lexically_relative(root);
    return !root.empty() && !relative.empty() && !relative.has_root_path() && *relative.begin() != "..";
}

std::filesystem::path normalized_path(const std::filesystem::path& path)
{
    std::error_code error;
    const auto canonical = std::filesystem::canonical(path, error);
    return error ? std::filesystem::absolute(path).lexically_normal() : canonical;
}

struct Html5ExportLog
{
    Html5ExportLog(const std::filesystem::path& input, const std::filesystem::path& output, WebLanguage language, WebBackend target)
        : source(input), destination(output), english(language == WebLanguage::english), backend(target) {}

    template<class Process>
    auto run(Process process)
    {
        try
        {
            step = english ? "Prepare output folder" : "Préparer le dossier de sortie";
            destination = normalized_path(destination);
            if (std::filesystem::exists(destination) &&
                (!std::filesystem::is_directory(destination) || !std::filesystem::is_empty(destination)))
                throw std::runtime_error(english ? "Choose an empty output folder." :
                    "Choisissez un dossier vide pour créer le projet exporté.");
            std::filesystem::create_directories(destination);
            ready = true;
            step = english ? "Write network configuration" : "Écrire la configuration réseau";
            std::filesystem::create_directories(destination / "__flashstudio");
            write_text(destination / "__flashstudio/network.json", "{\n  \"http\": {},\n  \"sockets\": {},\n  \"tcp\": {}\n}\n");
            return process();
        }
        catch (const std::exception& error)
        {
            details += std::format("{} {}\n  {}\n", english ? "[Failed]" : "[Échec]", step, error.what());
            const auto journal = write(english ? "Export interrupted." : "Export interrompu.");
            if (journal.empty())
                throw;
            throw std::runtime_error(std::format("{}\n{} {}", error.what(), english ? "Export log:" : "Journal d’export :",
                utf8_path(journal)));
        }
    }

    void note_errors(const ExportReport& report)
    {
        for (const auto& error : report.errors)
            details += "  - " + error + '\n';
        if (report.failed > report.errors.size())
            details += std::format("  - {} {}.\n", report.failed - report.errors.size(),
                english ? "further diagnostics" : "autres diagnostics");
    }

    std::filesystem::path write(std::string_view summary) const
    {
        if (details.empty())
            return {};
        const auto text = std::format("{}\n{} {}\n{} {}\n\n{}\n\n{}",
            english ? "SWF Nova HTML5 export log" : "Journal d’export HTML5 SWF Nova",
            english ? "Source:" : "Source :", utf8_path(source), english ? "Destination:" : "Destination :",
            utf8_path(destination), summary, details);
        if (ready)
        {
            try
            {
                const auto path = destination / "export-html5.log";
                write_text(path, text);
                return path;
            }
            catch (const std::exception&) {}
        }
        try
        {
            static std::atomic_uint sequence{};
            const auto path = std::filesystem::temp_directory_path() /
                std::format(L"SWFNova-export-html5-{}-{}-{}.log", GetCurrentProcessId(), GetTickCount64(), ++sequence);
            write_text(path, text);
            return path;
        }
        catch (const std::exception&) { return {}; }
    }

    std::filesystem::path source, destination;
    bool english;
    WebBackend backend;
    std::string_view step;
    std::string details;
    bool ready = false;
};

std::filesystem::path resolve_swf(const std::filesystem::path& root, const std::filesystem::path& source, std::string_view value)
{
    if (root.empty() || source.empty() || value.find(':') != std::string_view::npos)
        return {};
    auto address = std::string(value.substr(0, value.find_first_of("?#")));
    std::ranges::replace(address, '\\', '/');
    if (address.starts_with("//") || address.find('\0') != std::string::npos)
        return {};
    const auto path = std::filesystem::path(std::u8string(address.begin(), address.end()));
    const auto candidate = (path.has_root_directory() ? root / path.relative_path() : source.parent_path() / path).lexically_normal();
    if (!inside(root, candidate))
        return {};
    std::error_code error;
    const auto target = std::filesystem::canonical(candidate, error);
    if (!error)
        return inside(root, target) && std::filesystem::is_regular_file(target, error) ? target : std::filesystem::path{};

    // Attribute checks can still succeed when the filesystem denies opening a directory to resolve its full name.
    auto checked = root;
    for (const auto& component : candidate.lexically_relative(root))
    {
        checked /= component;
        const auto attributes = GetFileAttributesW(checked.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_REPARSE_POINT))
            return {};
    }
    return std::filesystem::is_regular_file(checked, error) ? checked : std::filesystem::path{};
}

std::filesystem::path film_page(std::filesystem::path path);

std::filesystem::path film_wasm(std::filesystem::path page)
{
    return page.replace_extension(".wasm");
}

// A host substitution is actionable even when all methods converted. Keep
// these notes separate from omissions and from the CLI failure exit code.
void report_adaptations(ExportReport& report, const web::WasmProgram& wasm, bool english)
{
    const auto note = [&](std::initializer_list<std::string_view> names, const char* en, const char* fr)
    {
        std::string used;
        for (const auto name : names)
            if (wasm.platform_types.contains(name))
            {
                if (!used.empty()) used += ", ";
                used += name;
            }
        if (!used.empty()) report.adaptations.push_back((english ? "[Browser adaptation] " : "[Adaptation web] ") +
            used + " → " + (english ? en : fr));
    };
    note({"Socket", "XMLSocket"},
        "WebSocket. Map the host and port in __flashstudio/network.json (sockets) to a WebSocket endpoint or TCP bridge.",
        "WebSocket. Associez l’hôte et le port dans __flashstudio/network.json (sockets) à un serveur WebSocket ou à une passerelle TCP.");
    note({"SecureSocket"}, "WebSocket Secure. Configure a wss:// route in __flashstudio/network.json.",
        "WebSocket sécurisé. Configurez une route wss:// dans __flashstudio/network.json.");
    note({"LocalConnection"}, "BroadcastChannel. Pages must share the same browser origin and storage partition.",
        "BroadcastChannel. Les pages doivent partager la même origine et la même partition de stockage.");
    note({"SharedObject"}, "Browser storage for local data. Saves are scoped to this site and browser profile.",
        "Stockage du navigateur pour les données locales. Les sauvegardes dépendent du site et du profil utilisé.");
    note({"NetConnection"}, "RTMP connections require a WebSocket bridge. Check __flashstudio/network.json if using RTMP.",
        "Les connexions RTMP nécessitent une passerelle WebSocket. Vérifiez __flashstudio/network.json si vous utilisez RTMP.");
    note({"URLLoader", "URLStream"}, "Browser HTTP requests. Cross-origin servers must allow CORS or use a configured proxy.",
        "Requêtes HTTP du navigateur. Les serveurs externes doivent autoriser CORS ou passer par un proxy configuré.");
    note({"Camera", "Microphone"}, "Browser media capture. Use HTTPS or localhost and allow device access.",
        "Capture multimédia du navigateur. Utilisez HTTPS ou localhost et autorisez le périphérique.");
    note({"FileReference", "FileReferenceList"}, "Browser file picker and downloads. Start them from a user gesture.",
        "Sélecteur de fichiers et téléchargements du navigateur. Déclenchez-les depuis une action de l’utilisateur.");
    note({"ExternalInterface"}, "JavaScript bridge. Provide the expected callbacks in the host page.",
        "Passerelle JavaScript. Fournissez les fonctions attendues dans la page hôte.");
}

std::string export_notes(const ExportReport& report)
{
    std::string notes;
    for (const auto& error : report.errors)
        notes += "• " + error + '\n';
    for (const auto& warning : report.adaptations)
        notes += "• " + warning + '\n';
    return notes;
}

ExportReport write_package(const Movie& movie, const std::filesystem::path& source, const std::filesystem::path& relative,
    Packages& packages, const std::filesystem::path& module, std::string_view workspace_url = {}, std::string_view workspace_digest = {},
    const std::function<void(WebExportStage, unsigned)>& progress = {})
{
    const auto destination = packages.destination / relative;
    std::filesystem::create_directories(destination);
    ExportReport report;
    if (!movie.recovery_notice().empty())
        web::omission(report, movie.recovery_notice());
    std::set<std::string> references;
    web::WasmProgram wasm;
    const auto phase = [&](WebExportStage stage, unsigned begin, unsigned span) -> std::function<void(unsigned)>
    {
        if (!progress) return {};
        return [&, stage, begin, span, last = begin](unsigned part) mutable
        {
            const auto percent = begin + part * span / 100;
            if (percent != last) progress(stage, last = percent);
        };
    };
    if (progress) progress(WebExportStage::scripts, 15);
    const auto scripts = web::movie_scripts(movie, report, workspace_url.empty() ? &references : nullptr,
        packages.backend == WebBackend::webassembly ? &wasm : nullptr, phase(WebExportStage::scripts, 15, 36));
    std::string links = "{";
    for (const auto& reference : references)
    {
        try
        {
            const auto path = resolve_swf(packages.root, source, reference);
            if (path.empty())
            {
                web::omission(report, std::format("Dépendance SWF non résolue : {}", reference));
                continue;
            }
            auto found = packages.converted.find(path);
            if (found == packages.converted.end())
            {
                if (packages.sequence >= 32)
                {
                    web::omission(report, std::format("Dépendance hors limite d’export : {}", reference));
                    continue;
                }
                const auto target = std::filesystem::path("__flashstudio/movies") / std::format("film-{}", ++packages.sequence);
                found = packages.converted.emplace(path, target).first;
                try
                {
                    const auto child = Movie::open_for_conversion(path);
                    if (child.header().expanded_size > 2 * max_file_size - packages.expanded)
                        throw std::runtime_error("Budget dépassé pour l’ensemble des SWF liés.");
                    packages.expanded += child.header().expanded_size;
                    const auto child_module = module.empty() ? std::filesystem::path{} :
                        packages.destination / film_wasm(film_page(path.lexically_relative(packages.root)));
                    const auto converted = write_package(child, path, target, packages, child_module);
                    report.files += converted.files;
                    for (const auto& warning : converted.adaptations)
                        report.adaptations.push_back(reference + " · " + warning);
                    if (converted.failed)
                        web::omission(report, std::format("Dépendance {} : {} points de portage.", reference, converted.failed));
                }
                catch (...)
                {
                    packages.converted.erase(found);
                    throw;
                }
            }
            if (links.size() > 1)
                links += ',';
            links += web::json_string(reference) + ':' +
                web::json_string(utf8_path(found->second.lexically_relative(relative)) + "/");
        }
        catch (const std::exception& error) { web::omission(report, std::format("Dépendance {} : {}", reference, error.what())); }
    }
    std::vector<std::string> actions;
    std::function<std::string(const Asset&)> share_visual;
    if (packages.visuals)
        share_visual = [&](const Asset& asset) { return shared_visual(asset, packages.destination, destination, *packages.visuals, report); };
    if (progress) progress(WebExportStage::timeline, 55);
    auto scene = web::export_timeline(movie, destination, report, actions, scripts.clips, share_visual,
        phase(WebExportStage::timeline, 55, 24), module.empty() ? nullptr : &wasm);
    scene.pop_back();
    if (!scripts.legacy_initializers.empty())
    {
        scene += ",\"legacyInitializers\":[";
        for (const auto& [frame, code] : scripts.legacy_initializers)
        {
            scene += std::format("[{},{}],", frame, actions.size());
            actions.push_back("clip => {\n" + code + '}');
        }
        scene.back() = ']';
    }
    scene += ",\"swfVersion\":" + std::to_string(movie.header().version);
    scene += std::string(",\"actionScriptVersion\":") + (supports_as3_class_creation(movie) ? "3" : "2");
    if (!movie.recovery_notice().empty())
        scene += ",\"recoveredSource\":true";
    scene += ",\"dependencies\":" + links + "}";
    std::string audio_classes = "{", font_classes = "{", fonts = "{";
    std::map<unsigned, std::string> font_assets;
    for (std::size_t index = 0; index < movie.tags().size(); ++index)
    {
        const auto& tag = movie.tags()[index];
        if (!tag.character_id || (tag.code != 48 && tag.code != 75 && tag.code != 91)) continue;
        const auto id = *tag.character_id;
        try
        {
            const auto face = web::web_font(movie, index);
            if (!face) continue;
            const bool has_glyphs = !face->file.bytes.empty();
            const auto font_type = has_glyphs ? (tag.code == 91 ? "embeddedCFF" : "embedded") : "device";
            auto metadata = std::format("{{\"fontName\":{},\"fontStyle\":{},\"fontType\":{}",
                web::json_string(face->name), web::json_string(face->style),
                web::json_string(font_type));
            if (has_glyphs)
            {
                std::string path;
                if (share_visual) path = share_visual(face->file);
                else
                {
                    path = std::format("assets/font-{}{}", id, utf8_path(face->file.extension));
                    write_file(destination / path, face->file.bytes);
                    ++report.files;
                }
                metadata += ",\"url\":" + web::json_string(path);
            }
            metadata += '}';
            font_assets.emplace(id, metadata);
            if (fonts.size() > 1) fonts += ',';
            fonts += web::json_string(std::to_string(id)) + ':' + metadata;
        }
        catch (const std::runtime_error& error)
        {
            web::omission(report, std::format("Police {} : {}", id, error.what()));
        }
    }
    for (const auto& [id, script] : scripts.clips)
    {
        const auto index = movie.character(id);
        if (!index || script.type.empty())
            continue;
        const auto kind = movie.tags()[*index].code;
        if (kind == 14)
        {
            if (audio_classes.size() > 1)
                audio_classes += ',';
            audio_classes += web::json_string(script.type) + ':' + std::to_string(id);
        }
        else if (kind == 48 || kind == 75 || kind == 91)
            try
            {
                if (const auto face = font_assets.find(id); face != font_assets.end())
                {
                    if (font_classes.size() > 1) font_classes += ',';
                    font_classes += web::json_string(script.type) + ':' + face->second;
                    continue;
                }
                Reader font(movie.data(*index));
                font.skip(2);
                const auto flags = font.u8();
                std::string name;
                if (kind == 91)
                    name = font.cstring();
                else
                {
                    font.skip(1);
                    const auto raw = font.take(font.u8());
                    const std::string_view label(reinterpret_cast<const char*>(raw.data()), raw.size());
                    name = label.substr(0, label.find('\0'));
                }
                if (!name.empty())
                {
                    const auto style = flags & 1 ? (flags & 2 ? "boldItalic" : "bold") : (flags & 2 ? "italic" : "regular");
                    if (font_classes.size() > 1)
                        font_classes += ',';
                    font_classes += web::json_string(script.type) + ":{\"fontName\":" + web::json_string(name) +
                        ",\"fontStyle\":" + web::json_string(style) + ",\"fontType\":" +
                        web::json_string(kind == 91 ? "embeddedCFF" : "embedded") + '}';
                }
            }
            catch (const std::runtime_error& error)
            {
                web::omission(report, std::format("Police {} : {}", id, error.what()));
            }
    }
    scene += ",\"soundClasses\":" + audio_classes + '}';
    scene += ",\"fontClasses\":" + font_classes + '}';
    scene += ",\"fonts\":" + fonts + '}';
    if (!workspace_url.empty())
    {
        scene += ",\"workspace\":{";
        if (module.empty())
            scene += "\"source\":" + web::json_string(workspace_url) + ",";
        scene += "\"sha256\":" + web::json_string(workspace_digest) + "}";
    }
    if (scripts.uses_media_devices)
        scene += ",\"mediaDevices\":true";
    if (!wasm.functions.empty())
        scene += ",\"wasmMethods\":" + std::to_string(wasm.functions.size());
    scene += "}";
    if (progress) progress(WebExportStage::packaging, 82);
    std::string script = module.empty() ? "export const actions = [\n" :
        "\"use strict\";\n(() => {\nconst actions = [\n";
    for (const auto& action : actions)
    {
        for (std::size_t start = 0; start < action.size();)
        {
            const auto end = action.find('\n', start);
            const auto outer = start == 0 || end == std::string::npos;
            script += std::string(outer ? "    " : "        ") +
                action.substr(start, end == std::string::npos ? end : end - start) +
                (end == std::string::npos ? ",\n" : "\n");
            start = end == std::string::npos ? action.size() : end + 1;
        }
    }
    script += "];\n";
    if (module.empty())
    {
        write_text(destination / "scene.json", scene);
        write_text(destination / "actions.js", script);
        write_text(destination / "classes.js", class_modules(scripts));
        report.files += 3;
    }
    else
    {
        script += class_modules(scripts, true);
        script += "document.currentScript.dispatchEvent(new CustomEvent(\"flashstudio-movie\", {detail: {actions, definitions}}));\n})();\n";
        std::filesystem::create_directories(module.parent_path());
        write_file(module, wasm.movie(scene, script));
        report_adaptations(report, wasm, packages.english);
        ++report.files;
    }
    return report;
}

std::string ascii_lower(std::string text)
{
    for (auto& c : text)
        if (c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
    return text;
}

std::string read_small_text(const std::filesystem::path& path)
{
    std::error_code error;
    const auto size = std::filesystem::file_size(path, error);
    if (error || size > 1024 * 1024)
        return {};
    std::ifstream stream(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(stream), {}};
}

std::string web_path(const std::filesystem::path& path)
{
    return "/" + utf8_path(path);
}

std::string url_path(std::string_view path)
{
    std::string escaped;
    for (const unsigned char c : path)
    {
        if (c <= 32 || c >= 127 || c == '#' || c == '?' || c == '%' || c == '"' || c == '<' || c == '>')
            escaped += std::format("%{:02X}", c);
        else
            escaped += static_cast<char>(c);
    }
    return escaped;
}

std::filesystem::path film_page(std::filesystem::path path)
{
    path = path.lexically_normal();
    if (path.empty() || path.has_root_path() || *path.begin() == ".." ||
        ascii_lower(utf8_path(*path.begin())) == "__flashstudio")
        throw std::runtime_error("Chemin de film HTML5 invalide : " + utf8_path(path));
    return path.replace_extension(".html");
}

void write_movie_page(const std::filesystem::path& root, const WebRoute& route, std::string_view title,
    WebLanguage language, WebBackend backend)
{
    const auto path = root / route.page;
    std::filesystem::create_directories(path.parent_path());
    const auto bundle = route.bundle.lexically_relative(route.page.parent_path().empty() ? "." : route.page.parent_path());
    const auto script = std::filesystem::path("__flashstudio/stage.js").lexically_relative(
        route.page.parent_path().empty() ? "." : route.page.parent_path());
    write_text(path, std::format(web::page, language == WebLanguage::english ? "en" : "fr",
        backend == WebBackend::webassembly ? " data-backend=\"wasm\"" : "", web::html_text(title),
        web::html_text(url_path(utf8_path(bundle)) + "/"), web::html_text(url_path(utf8_path(script)))));
}

void write_web_catalog(const std::filesystem::path& root, const std::filesystem::path& entry,
    const std::map<std::string, WebRoute>& routes, bool project_movie_routes)
{
    std::string pages, bundles, recovered_sources;
    std::map<std::string, std::string> sources;
    for (const auto& [path, target] : routes)
    {
        const auto key = "    " + web::json_string(path) + ": ";
        if (!pages.empty())
        {
            pages += ",\n";
            bundles += ",\n";
        }
        pages += key + web::json_string(url_path(web_path(target.page)));
        const auto bundle = url_path(web_path(target.bundle)) + "/";
        bundles += key + web::json_string(bundle);
        if (!target.source.empty())
            sources.try_emplace(bundle, target.source);
        if (target.recovered)
        {
            if (!recovered_sources.empty())
                recovered_sources += ", ";
            recovered_sources += web::json_string(path);
        }
    }
    const auto start = entry.empty() ? "" : url_path(web_path(entry));
    const auto project_routes = project_movie_routes ? "  \"projectMovieRoutes\": true,\n" : "";
    const auto recovered = recovered_sources.empty() ? std::string{} : "  \"recoveredSources\": [" + recovered_sources + "],\n";
    std::string source_paths;
    for (const auto& [bundle, source] : sources)
    {
        source_paths += source_paths.empty() ? "  \"sources\": {\n" : ",\n";
        source_paths += "    " + web::json_string(bundle) + ": " + web::json_string(source);
    }
    if (!source_paths.empty())
        source_paths += "\n  },\n";
    write_text(root / "__flashstudio/catalog.json", "{\n  \"entry\": " + web::json_string(start) + ",\n" + project_routes + "  \"movies\": {\n" +
        pages + "\n  },\n" + recovered + source_paths + "  \"packages\": {\n" + bundles + "\n  }\n}\n");
}

std::string export_setting(const std::filesystem::path& source, const std::filesystem::path& project, const char* name)
{
    auto text = source.empty() ? std::string{} : read_small_text(source / name);
    if (text.empty() && !project.empty() && project != source)
        text = read_small_text(project / name);
    return text;
}

void apply_web_network(Html5ExportLog& log, const std::filesystem::path& source, const std::filesystem::path& project = {},
    const std::filesystem::path& movie = {})
{
    log.step = log.english ? "Write network configuration" : "Écrire la configuration réseau";
    std::string network;
    if (!movie.empty())
    {
        auto adjacent = movie;
        network = read_small_text(adjacent.replace_extension(".network.json"));
    }
    if (network.empty())
        network = export_setting(source, project, "flashstudio-network.json");
    if (!network.empty())
        write_text(log.destination / "__flashstudio/network.json", network);
}

struct WebRuntimeFiles
{
    bool project_routes;
    std::size_t count;
};

WebRuntimeFiles write_web_runtime(const std::filesystem::path& root, const std::filesystem::path& source, WebBackend backend,
    const std::filesystem::path& project = {})
{
    const auto shared = root / "__flashstudio";
    std::filesystem::create_directories(shared);
    static constexpr std::pair<const char*, std::string_view> scripts[] = {
        {"stage.js", web::stage_script},
        {"platform.js", web::platform_constants},
        {"as3.js", web::class_runtime},
        {"builtins.js", web::builtins_runtime},
        {"services.js", web::services_runtime},
        {"groups.js", web::groups_runtime},
        {"licenses.js", web::licenses_runtime},
        {"tvplay.js", web::tvplay_runtime},
        {"tvqos.js", web::tvqos_runtime},
        {"avplay.js", web::avplay_runtime},
        {"devices.js", web::devices_runtime},
        {"context-menu.js", web::context_menu_runtime},
        {"tvads.js", web::tvads_runtime},
        {"tvtimeline.js", web::tvtimeline_runtime},
        {"tvmedia.js", web::tvmedia_runtime},
        {"streaming.js", web::streaming_runtime},
        {"workers.js", web::workers_runtime},
        {"browser-platform.js", web::platform_runtime},
        {"text.js", web::text_runtime},
        {"text-engine.js", web::text_engine_runtime},
        {"events.js", web::event_runtime},
        {"shaders.js", web::shader_runtime},
        {"globalization.js", web::globalization_runtime},
        {"media.js", web::media_runtime},
        {"flv.js", web::flv_runtime},
        {"rtmp.js", web::rtmp_runtime},
        {"compression.js", web::compression_runtime},
        {"lzma.js", web::lzma_runtime},
        {"stage3d.js", web::stage3d_runtime},
        {"avm1.js", web::avm1_runtime},
        {"avm1-browser.js", web::avm1_browser},
    };
    for (const auto& [name, content] : scripts)
        write_text(shared / name, content);
    if (backend == WebBackend::webassembly)
    {
        write_file(shared / "engine.wasm", web::wasm_kernels);
        write_text(shared / "wasm.js", web::wasm_runtime);
    }
    write_text(root / "serve.py", web::local_server);
    const auto movie_routes = export_setting(source, project, "flashstudio-movie-routes.json");
    if (!movie_routes.empty())
        write_text(shared / "movie-routes.json", movie_routes);
    // Scripts, local server, optional routes and the shared WASM engine pair.
    return {!movie_routes.empty(), std::size(scripts) + 1 + !movie_routes.empty() +
        (backend == WebBackend::webassembly ? 2 : 0)};
}

void write_web_guide(const std::filesystem::path& root, const std::filesystem::path& entry, WebLanguage language, WebBackend backend,
    std::string_view details, const std::filesystem::path& log)
{
    const auto link = entry.empty() ? std::string{} : "http://127.0.0.1:8000" + url_path(web_path(entry));
    const auto english = language == WebLanguage::english;
    const auto journal = log.empty() ? std::string{} : std::format("{} {}\n", english ? "Export log:" : "Journal d’export :",
        utf8_path(log.parent_path() == root ? log.filename() : log));
    const auto guide = english ?
        std::format("SWF Nova HTML5 export\n\n"
            "Run py -3 serve.py in this folder to start the local server.\n"
            "Main movie: {}\n\n"
            "Each converted movie has an HTML page at the original SWF's relative path.\n"
            "The converted runtime and movie assets are in __flashstudio/.\n"
            "If scripts read the original SWF bytes, serve.py can retrieve the public SWFs from the configured backend.\n"
            "Publish the whole export at the website root to preserve absolute resource URLs.\n"
            "Projects using HTTP or WebSocket services still need their backend.\n"
            "Local connection settings: __flashstudio/network.json\n"
            "To enable optional AVM1 browser services, add \"avm1\": {{\"browserServices\": true}} to this JSON object.\n"
            "Click the stage to enable sound if the browser blocks autoplay.\n{}\n{}", link, journal, details) :
        std::format("Export HTML5 SWF Nova\n\n"
            "Exécutez py -3 serve.py dans ce dossier pour démarrer le serveur local.\n"
            "Film principal : {}\n\n"
            "Chaque film converti a une page HTML au chemin relatif du SWF d’origine.\n"
            "Le lecteur et les ressources converties se trouvent dans __flashstudio/.\n"
            "Pour les scripts qui lisent les octets d’origine, serve.py peut récupérer les SWF publics depuis le serveur configuré.\n"
            "Publiez l’export entier à la racine du site pour conserver les URL absolues des ressources.\n"
            "Les projets utilisant des services HTTP ou WebSocket ont toujours besoin de leur serveur.\n"
            "Réglages de connexion locale : __flashstudio/network.json\n"
            "Pour activer les services web facultatifs d’AVM1, ajoutez \"avm1\": {{\"browserServices\": true}} à cet objet JSON.\n"
            "Cliquez sur la scène pour activer le son si le navigateur bloque la lecture automatique.\n{}\n{}", link, journal, details);
    const auto engine = backend == WebBackend::webassembly ? (english ?
        "\nEach HTML page loads the same-named .wasm file next to it. Keep both files when moving the export.\n"
        "\nWebAssembly accelerates bitmap filters and compatible numeric ActionScript methods. Browser APIs and dynamic scripts use JavaScript. Serve .wasm as application/wasm.\n" :
        "\nChaque page HTML charge le fichier .wasm du même nom placé à côté. Conservez les deux fichiers si vous déplacez l’export.\n"
        "\nWebAssembly accélère les filtres bitmap et les méthodes ActionScript numériques compatibles. Les API du navigateur et les scripts dynamiques utilisent JavaScript. Servez les fichiers .wasm en application/wasm.\n") :
        (english ? "\nRuntime: JavaScript.\n" : "\nMoteur : JavaScript.\n");
    write_text(root / "LISEZ-MOI.txt", guide + engine);
}

void find_flash_routes(const std::filesystem::path& project, std::map<std::string, std::filesystem::path>& movies)
{
    const auto app = read_small_text(project / "app.js");
    const std::regex route(R"rx((?:^|\n)[ \t]*app\.get\(\s*["'](/[^"':*\r\n]+\.swf)["'][\s\S]{0,400}?res\.sendFile\(\s*path\.join\(\s*["']((?:\\[\\/]|[^"'\\\r\n])+?\.swf)["']\s*\))rx", std::regex::icase);
    for (auto it = std::sregex_iterator(app.begin(), app.end(), route); it != std::sregex_iterator(); ++it)
    {
        auto path = (*it)[2].str();
        std::size_t pos{};
        while ((pos = path.find("\\\\", pos)) != std::string::npos)
            path.erase(pos++, 1);
        const auto source = std::filesystem::path(std::u8string(path.begin(), path.end()));
        std::error_code error;
        if (source.is_absolute() && std::filesystem::is_regular_file(source, error))
            movies.try_emplace((*it)[1].str(), normalized_path(source));
    }
}

bool public_asset(std::string_view extension)
{
    static const std::set<std::string_view> extensions{
        ".apng", ".avif", ".bmp", ".css", ".csv", ".flac", ".gif", ".ico", ".jpeg", ".jpg", ".json",
        ".m4a", ".mp3", ".mp4", ".ogg", ".otf", ".png", ".svg", ".ttf", ".txt", ".wav", ".webm", ".webp", ".woff",
        ".woff2", ".xml"
    };
    return extensions.contains(extension);
}

void scan_web_folder(const std::filesystem::path& folder, std::vector<std::filesystem::path>* public_files,
    std::map<std::string, std::filesystem::path>& movies, std::vector<std::filesystem::path>& incomplete_folders,
    const std::filesystem::path& skip = {})
{
    std::error_code error;
    auto walker = std::filesystem::recursive_directory_iterator(folder, std::filesystem::directory_options::skip_permission_denied, error);
    for (; walker != std::filesystem::recursive_directory_iterator(); walker.increment(error))
    {
        const auto& item = *walker;
        const auto path = item.path();
        const auto name = ascii_lower(utf8_path(path.filename()));
        if (item.is_directory(error))
        {
            std::error_code marker_error;
            if (path == skip || name == "__flashstudio" || name.starts_with('.') ||
                std::filesystem::is_regular_file(path / "__flashstudio" / "catalog.json", marker_error))
                walker.disable_recursion_pending();
            continue;
        }
        if (item.is_symlink(error) || !item.is_regular_file(error))
            continue;
        const auto extension = ascii_lower(utf8_path(path.extension()));
        const auto relative = path.lexically_relative(folder);
        if (extension == ".swf")
            movies.try_emplace(web_path(relative), path);
        else if (public_files && name != "flashstudio-network.json" && name != "flashstudio-movie-routes.json" &&
            public_asset(extension))
            public_files->push_back(relative);
    }
    if (error)
        incomplete_folders.push_back(folder.filename());
}

void reuse_workspace_movie(const std::filesystem::path& root, const WorkspaceMovie& original, const WorkspaceMovie& job, WebBackend backend)
{
    const auto from = root / "__flashstudio" / original.package, to = root / "__flashstudio" / job.package;
    std::filesystem::create_directories(to);
    for (const auto& entry : std::filesystem::directory_iterator(from))
    {
        const auto name = entry.path().filename();
        if (name == "scene.json")
            continue;
        std::filesystem::copy(entry.path(), to / name, std::filesystem::copy_options::recursive);
    }
    if (backend == WebBackend::webassembly)
    {
        const auto source = root / film_wasm(original.page), target = root / film_wasm(job.page);
        std::filesystem::create_directories(target.parent_path());
        std::error_code error;
        std::filesystem::create_hard_link(source, target, error);
        if (error)
            std::filesystem::copy_file(source, target);
        return;
    }
    const auto contents = read_file(from / "scene.json");
    std::string scene(reinterpret_cast<const char*>(contents.data()), contents.size());
    const auto route = "\"workspace\":{\"source\":" + web::json_string(url_path(original.url));
    const auto position = scene.rfind(route);
    if (position == std::string::npos)
        throw std::runtime_error("Chemin du film absent du paquet HTML5.");
    scene.replace(position, route.size(), "\"workspace\":{\"source\":" + web::json_string(url_path(job.url)));
    write_text(to / "scene.json", scene);
}
ExportReport export_html5_movie(const Movie* provided, std::string_view title, const std::filesystem::path& workspace,
    WebLanguage language, Html5ExportLog& log, const WebExportDetails& updates = {})
{
    const auto input = log.source.empty() ? std::filesystem::path{} : normalized_path(log.source);
    auto root = workspace.empty() ? input.parent_path() : normalized_path(workspace);
    if (!input.empty() && !inside(root, input))
        root = input.parent_path();
    apply_web_network(log, root, input.parent_path(), input);
    log.step = log.english ? "Open SWF" : "Ouvrir le SWF";
    std::optional<Movie> opened;
    if (!provided)
        opened.emplace(Movie::open_for_conversion(input));
    const auto& movie = provided ? *provided : *opened;
    log.step = log.english ? "Convert movie and dependencies" : "Convertir le film et ses dépendances";
    Packages packages{std::move(root), log.destination, {}, 0, 0, nullptr, log.backend, log.english};
    const std::filesystem::path main_bundle = "__flashstudio/movies/00001";
    packages.expanded = movie.header().expanded_size;
    if (!input.empty())
        packages.converted.emplace(input, main_bundle);
    const auto original = input.empty() ? std::filesystem::path("movie.swf") : input.lexically_relative(packages.root);
    const auto entry = film_page(original);
    const auto module = log.backend == WebBackend::webassembly ? packages.destination / film_wasm(entry) : std::filesystem::path{};
    const auto progress = [&](WebExportStage stage, unsigned percent) { if (updates) updates({0, stage, percent}); };
    auto report = write_package(movie, input, main_bundle, packages, module, {}, {}, progress);
    if (report.failed)
    {
        log.details += std::format("{} {}\n", log.english ? "[Porting notes]" : "[Points de portage]", utf8_path(entry));
        log.note_errors(report);
    }
    progress(WebExportStage::page, 95);
    log.step = log.english ? "Write HTML5 pages and runtime" : "Écrire les pages et le moteur HTML5";
    std::map<std::string, WebRoute> routes;
    for (const auto& [path, bundle] : packages.converted)
    {
        const auto relative = path.lexically_relative(packages.root);
        routes.emplace(web_path(relative), WebRoute{film_page(relative), bundle});
    }
    routes.insert_or_assign(web_path(original), WebRoute{entry, main_bundle, !movie.recovery_notice().empty()});
    for (const auto& [key, route] : routes)
        write_movie_page(packages.destination, route, route.page == entry ? std::string(title) : utf8_path(route.page.stem()), language, log.backend);
    const auto runtime = write_web_runtime(packages.destination, packages.root, log.backend);
    write_web_catalog(packages.destination, entry, routes, runtime.project_routes);
    const auto summary = std::format("{} {}.\n", report.failed, log.english ? "porting notes" : "points de portage signalés");
    auto details = summary;
    for (const auto& warning : report.adaptations)
    {
        details += "- " + warning + '\n';
        log.details += utf8_path(entry) + " · " + warning + '\n';
    }
    if (!log.english)
        for (const auto& error : report.errors)
            details += "- " + error + '\n';
    log.step = log.english ? "Write export reports" : "Écrire les rapports d’export";
    report.log_file = log.write(summary);
    write_web_guide(packages.destination, entry, language, log.backend, details, report.log_file);
    // One HTML file per route, plus the network settings, catalogue and guide.
    report.files += routes.size() + runtime.count + 3 + !report.log_file.empty();
    return report;
}
}

std::string html5_classes(const Movie& movie)
{
    ExportReport report;
    return class_modules(web::movie_scripts(movie, report, nullptr));
}

ExportReport export_html5(const Movie& movie, const std::filesystem::path& destination, std::string_view title,
    const std::filesystem::path& source, const std::filesystem::path& workspace, WebLanguage language, WebBackend backend,
    const WebExportDetails& details)
{
    Html5ExportLog log(source, destination, language, backend);
    if (details) details({0, WebExportStage::opening, 4});
    auto report = log.run([&] { return export_html5_movie(&movie, title, workspace, language, log, details); });
    if (details)
    {
        const auto notes = export_notes(report);
        const auto issues = report.failed + report.adaptations.size();
        details({0, issues ? WebExportStage::partial : WebExportStage::finished, 100, notes, issues});
    }
    return report;
}

ExportReport export_html5_file(const std::filesystem::path& source, const std::filesystem::path& destination,
    const std::filesystem::path& workspace, WebLanguage language, WebBackend backend)
{
    Html5ExportLog log(source, destination, language, backend);
    return log.run([&] { return export_html5_movie(nullptr, utf8_path(source.stem()), workspace, language, log); });
}

WebWorkspacePlan plan_html5_workspace(const std::filesystem::path& root, const WebMovieOverrides& open_movies)
{
    WebWorkspacePlan plan;
    const auto& selected_root = plan.root = normalized_path(root);
    if (!std::filesystem::is_directory(selected_root))
        throw std::runtime_error("Dossier source introuvable.");
    const auto selected_htdocs = ascii_lower(utf8_path(selected_root.filename())) == "htdocs";
    const auto parent = selected_root.parent_path();
    plan.project = selected_htdocs && std::filesystem::is_regular_file(parent / "app.js") ? parent : selected_root;
    const auto htdocs = selected_root / "htdocs";
    const auto nested_htdocs = !selected_htdocs && std::filesystem::is_directory(htdocs);
    const auto& public_root = plan.public_root = nested_htdocs ? htdocs : selected_root;
    std::map<std::string, std::filesystem::path> sources;
    scan_web_folder(public_root, selected_htdocs || nested_htdocs ? &plan.public_files : nullptr, sources, plan.incomplete_folders);
    if (nested_htdocs)
        scan_web_folder(selected_root, nullptr, sources, plan.incomplete_folders, public_root);
    find_flash_routes(plan.project, sources);
    std::map<std::filesystem::path, std::shared_ptr<const Movie>> overrides;
    for (const auto& [path, movie] : open_movies)
    {
        if (!movie || path.empty())
            continue;
        const auto name = normalized_path(path);
        if (!inside(selected_root, name) && std::ranges::none_of(sources, [&](const auto& source) { return source.second == name; }))
            continue;
        const auto& base = inside(public_root, name) ? public_root : selected_root;
        if (inside(base, name))
            sources.try_emplace(web_path(name.lexically_relative(base)), name);
        overrides.emplace(name, movie);
    }
    std::map<std::filesystem::path, std::size_t> by_file;
    for (const auto& [url, path] : sources)
    {
        const auto [found, added] = by_file.try_emplace(path, plan.movies.size());
        if (added)
        {
            const auto edit = overrides.find(path);
            plan.movies.push_back({path, {}, edit == overrides.end() ? nullptr : edit->second});
        }
        plan.movies[found->second].routes.push_back(url);
    }
    return plan;
}

namespace
{
WebWorkspaceReport export_html5_selection(const WebWorkspacePlan& plan, std::span<const std::size_t> selection,
    const std::filesystem::path& preferred, const std::function<void(std::size_t, std::size_t)>& progress,
    WebLanguage language, Html5ExportLog& log, const WebExportDetails& updates = {})
{
    const auto& output = log.destination;
    const auto english = log.english;
    apply_web_network(log, plan.root, plan.project);
    log.step = english ? "Prepare SWF selection" : "Préparer la sélection de SWF";
    if (selection.empty())
        throw std::runtime_error(english ? "No SWF files to export in this folder." : "Aucun SWF à exporter dans ce dossier.");

    std::vector<WorkspaceMovie> jobs;
    std::map<std::string, std::size_t> aliases;
    std::set<std::size_t> added;
    std::set<std::string> pages;
    for (const auto index : selection)
    {
        const auto& movie = plan.movies.at(index);
        if (!added.insert(index).second)
            continue;
        for (const auto& route : movie.routes)
            aliases.emplace(route, jobs.size());
        const auto& source_root = inside(plan.public_root, movie.path) ? plan.public_root : plan.root;
        const auto url = inside(source_root, movie.path) ? web_path(movie.path.lexically_relative(source_root)) : movie.routes.front();
        const auto original = inside(plan.root, movie.path) ? movie.path.lexically_relative(plan.root) :
            std::filesystem::path(std::u8string(url.begin(), url.end())).relative_path();
        const auto page = film_page(original);
        if (!pages.insert(ascii_lower(utf8_path(page))).second)
            throw std::runtime_error("Plusieurs SWF utilisent la même page HTML : " + utf8_path(page));
        aliases.emplace(web_path(original), jobs.size());
        jobs.push_back({movie.path, page, url,
            std::format("movies/{:05}", jobs.size() + 1), movie.edited});
    }

    std::string details;
    for (const auto& path : plan.incomplete_folders)
    {
        const auto warning = (english ? "Could not scan all of " : "Parcours incomplet de ") + utf8_path(path) + '\n';
        log.details += (english ? "[Warning] " : "[Avertissement] ") + warning;
        details += "- " + warning;
    }
    log.step = english ? "Copy assets and write the HTML5 runtime" : "Copier les ressources et écrire le moteur HTML5";
    const auto shared = output / "__flashstudio";
    std::filesystem::create_directories(shared);
    for (const auto& relative : plan.public_files)
    {
        const auto target = output / relative;
        std::error_code error;
        std::filesystem::create_directories(target.parent_path(), error);
        if (!error)
            std::filesystem::copy_file(plan.public_root / relative, target, std::filesystem::copy_options::skip_existing, error);
        if (error)
        {
            const auto warning = (english ? "Could not copy " : "Copie impossible pour ") + utf8_path(relative) + '\n';
            log.details += (english ? "[Warning] " : "[Avertissement] ") + warning + "  " + error.message() + '\n';
            details += "- " + warning;
        }
    }

    const auto runtime = write_web_runtime(output, plan.root, log.backend, plan.project);

    struct Result
    {
        ExportReport conversion;
        const ExportReport* reused{};
        std::string error;
        std::string_view step;
        bool recovered = false;
    };
    std::vector<Result> results(jobs.size());
    std::atomic_size_t next{};
    std::size_t done{};
    std::mutex progress_lock, packages_lock;
    Packages::Visuals visuals;
    std::map<std::array<UCHAR, 32>, std::shared_future<std::size_t>> converted;
    std::vector<std::pair<std::size_t, std::uintmax_t>> schedule;
    schedule.reserve(jobs.size());
    for (std::size_t index = 0; index < jobs.size(); ++index)
    {
        std::error_code error;
        const auto size = jobs[index].edited ? jobs[index].edited->uncompressed().size() :
            std::filesystem::file_size(jobs[index].path, error);
        schedule.emplace_back(index, error ? 0 : size);
    }
    std::ranges::stable_sort(schedule, std::ranges::greater{}, &decltype(schedule)::value_type::second);
    std::filesystem::create_directories(shared / "assets");
    log.step = english ? "Convert selected SWFs" : "Convertir les SWF sélectionnés";
    const auto convert = [&]
    {
        while (true)
        {
            const auto position = next.fetch_add(1, std::memory_order_relaxed);
            if (position >= schedule.size())
                break;
            const auto index = schedule[position].first;
            const auto& job = jobs[index];
            auto& result = results[index];
            const auto update = [&](WebExportStage stage, unsigned percent)
            {
                if (updates) updates({index, stage, percent});
            };
            result.step = english ? "Open SWF" : "Ouvrir le SWF";
            try
            {
                update(WebExportStage::opening, 4);
                const auto movie = job.edited ? job.edited : std::make_shared<const Movie>(Movie::open_for_conversion(job.path));
                result.recovered = !movie->recovery_notice().empty();
                result.step = english ? "Convert movie and dependencies" : "Convertir le film et ses dépendances";
                const auto signature = asset_digest(movie->uncompressed());
                std::promise<std::size_t> owner;
                std::shared_future<std::size_t> previous;
                if (!result.recovered)
                {
                    const std::scoped_lock lock(packages_lock);
                    const auto [found, first] = converted.try_emplace(signature);
                    if (first)
                        found->second = owner.get_future().share();
                    else
                        previous = found->second;
                }
                const auto write = [&]
                {
                    Packages packages{plan.project, shared, {}, 0, 0, &visuals, log.backend, english};
                    const auto module = log.backend == WebBackend::webassembly ? output / film_wasm(job.page) : std::filesystem::path{};
                    return write_package(*movie, job.path, job.package, packages, module, url_path(job.url), digest_text(signature), update);
                };
                if (previous.valid())
                {
                    update(WebExportStage::reuse, 12);
                    const auto original = previous.get();
                    if (original == jobs.size())
                        result.conversion = write();
                    else
                    {
                        result.step = english ? "Reuse exported assets" : "Réutiliser les ressources exportées";
                        reuse_workspace_movie(output, jobs[original], job, log.backend);
                        result.reused = &results[original].conversion;
                    }
                }
                else
                {
                    try { result.conversion = write(); }
                    catch (...) { owner.set_value(jobs.size()); throw; }
                    owner.set_value(index);
                }
                update(WebExportStage::page, 95);
                result.step = english ? "Write HTML5 page" : "Écrire la page HTML5";
                write_movie_page(output, {job.page, std::filesystem::path("__flashstudio") / job.package},
                    utf8_path(job.path.stem()), language, log.backend);
            }
            catch (const std::exception& error) { result.error = error.what(); }
            catch (...) { result.error = english ? "Unknown error." : "Erreur inconnue."; }
            if (updates)
            {
                const auto& report = result.reused ? *result.reused : result.conversion;
                const auto failed = !result.error.empty();
                const auto notes = failed ? result.error : export_notes(report);
                const auto issues = report.failed + report.adaptations.size();
                updates({index, failed ? WebExportStage::failed : issues ? WebExportStage::partial : WebExportStage::finished,
                    100, notes, issues});
            }
            if (progress)
            {
                const std::scoped_lock lock(progress_lock);
                ++done;
                if (done == jobs.size() || done % 20 == 0)
                    progress(done, jobs.size());
            }
        }
    };
    if (progress)
        progress(0, jobs.size());
    {
        std::vector<std::jthread> workers;
        MEMORYSTATUSEX memory{sizeof(MEMORYSTATUSEX)};
        const auto memory_limit = GlobalMemoryStatusEx(&memory) ?
            static_cast<std::size_t>((std::clamp)(memory.ullAvailPhys / (512ull * 1024 * 1024), 1ull, 8ull)) : 4;
        const auto count = (std::min)({jobs.size(), memory_limit, std::size_t{(std::max)(1u, std::thread::hardware_concurrency())}});
        for (std::size_t thread = 0; thread < count; ++thread)
            workers.emplace_back([&]
            {
                if (updates) SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
                convert();
            });
    }

    WebWorkspaceReport report;
    std::map<std::string, WebRoute> routes;
    const auto selected = preferred.empty() ? std::filesystem::path{} : normalized_path(preferred);
    std::size_t start = jobs.size();
    for (const auto& [url, index] : aliases)
    {
        const auto& job = jobs[index];
        const auto& result = results[index];
        if (!result.error.empty())
            continue;
        routes.emplace(url, WebRoute{job.page, std::filesystem::path("__flashstudio") / job.package, result.recovered,
            log.backend == WebBackend::webassembly ? url_path(job.url) : std::string{}});
    }
    for (std::size_t index = 0; index < jobs.size(); ++index)
    {
        const auto& result = results[index];
        const auto& job = jobs[index];
        const auto& conversion = result.reused ? *result.reused : result.conversion;
        if (!result.error.empty())
        {
            ++report.failed;
            details += "- " + job.url + (english ? " · export failed\n" : " · échec de l’export\n");
            if (!english)
                details += "  " + result.error + '\n';
            log.details += std::format("{} {} · {}\n  {} {}\n  {} {}\n  {}\n", english ? "[Failed]" : "[Échec]",
                result.step, job.url, english ? "Source:" : "Source :", utf8_path(job.path),
                english ? "Planned page:" : "Page prévue :", utf8_path(job.page), result.error);
        }
        else
        {
            if (start == jobs.size() || job.path == selected ||
                (jobs[start].path != selected && std::ranges::distance(job.page) < std::ranges::distance(jobs[start].page)))
                start = index;
            ++report.converted;
            if (!conversion.adaptations.empty())
            {
                if (!conversion.failed) ++report.adapted_only;
                for (const auto& warning : conversion.adaptations)
                {
                    const auto line = utf8_path(job.page) + " · " + warning + '\n';
                    details += "- " + line;
                    log.details += line;
                }
            }
            if (conversion.failed)
            {
                ++report.partial;
                details += std::format("- {} · {}{}\n", utf8_path(job.page), conversion.failed,
                    english ? " conversion issues" : " points de portage");
                log.details += std::format("{} {} → {}\n", english ? "[Porting notes]" : "[Points de portage]",
                    job.url, utf8_path(job.page));
                log.note_errors(conversion);
            }
        }
    }
    const auto entry = start == jobs.size() ? std::filesystem::path{} : jobs[start].page;
    log.step = english ? "Write export reports and catalog" : "Écrire les rapports d’export et le catalogue";
    write_web_catalog(output, entry, routes, runtime.project_routes);
    const auto summary = english ?
        std::format("{} SWFs exported, including {} with conversion issues. {} failed.\n\n", report.converted, report.partial, report.failed) :
        std::format("{} SWF exportés, dont {} avec des points de portage. {} échecs.\n\n", report.converted, report.partial, report.failed);
    report.log_file = log.write(summary);
    write_web_guide(output, entry, language, log.backend, summary + details, report.log_file);
    return report;
}
}

WebWorkspaceReport export_html5_workspace(const std::filesystem::path& root, const std::filesystem::path& destination,
    const std::filesystem::path& preferred, const WebMovieOverrides& open_movies,
    const std::function<void(std::size_t, std::size_t)>& progress, WebLanguage language, WebBackend backend)
{
    Html5ExportLog log(root, destination, language, backend);
    return log.run([&]
    {
        log.step = log.english ? "Scan source folder" : "Parcourir le dossier source";
        const auto plan = plan_html5_workspace(root, open_movies);
        std::vector<std::size_t> selection(plan.movies.size());
        for (std::size_t index = 0; index < selection.size(); ++index)
            selection[index] = index;
        return export_html5_selection(plan, selection, preferred, progress, language, log);
    });
}

WebWorkspaceReport export_html5_workspace(const WebWorkspacePlan& plan, const std::filesystem::path& destination,
    std::span<const std::size_t> selection, const std::filesystem::path& preferred,
    const std::function<void(std::size_t, std::size_t)>& progress, WebLanguage language, WebBackend backend,
    const WebExportDetails& details)
{
    Html5ExportLog log(plan.root, destination, language, backend);
    return log.run([&] { return export_html5_selection(plan, selection, preferred, progress, language, log, details); });
}
}
