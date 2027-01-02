import {
    around, bendEdge, bounds, closestEdge, components, equalPoint, fillPath, gradientMatrix, paintEdges,
    penEdges, pencilEdges, pointKey, primitive, replaceStyle, solid, splitEdge, strokePath, transformAffine
} from "./shape-geometry.js";
import { icon, locale, tools } from "./shape-ui.js";
import { combineShapes } from "./shape-regions.js";
import { acceptsEraser, eraseShapes } from "./shape-eraser.js";
import { cutShapes } from "./shape-knife.js";
import { drawShape } from "./shape-drawing.js";
import { lassoTest, shiftNodes, roundCorners, removeAnchor } from "./shape-paths.js";
import {
    bakeWidthProfiles, measureStroke, nearestStrokePoint, outlinePath, strokeOutline, strokePoint,
    strokeRuns, updateWidthPoint, widthAt
} from "./shape-strokes.js";

const $ = id => document.getElementById(id);
const canvas = $("canvas"), drawing = $("drawing"), definitions = $("definitions");
const selection = $("selection"), transient = $("transient");
const bridge = window.chrome?.webview;
const shortcuts = Object.fromEntries(tools.flatMap(([, set]) => Object.entries(set).map(([name, key]) => [key.toLowerCase(), name])));
const drawnTools = new Set(["pen", "pencil", "brush", "line", "rectangle", "rounded", "ellipse", "polygon", "star"]);
const options = { fill: solid(), stroke: solid([25, 75, 81, 255]), thickness: 20, brushSize: 120, sides: 5, radius: 160, grid: 200 };
const eraser = { diameter:240, mode:"all", selectionOnly:false };
let knifeSelection = false;
let mergeDrawing = false;
let language = locale.fr;
let model, textures, groups = [], selected, selectedIds = new Set(), currentFill, currentStroke, clipboard;
let view, tool = "select", gesture, anchors = [], space = false, saving = false;
let showGrid = false, snap = false, inspectorTab = "geometry";
let revision = 0, nextRevision = 0, reportedDirty = false;
let runs = new Map(), widthRun, widthPoint, widthHover;
let pickedNodes=new Set(), pivot, cornerRadius=100;
const undo = [], redo = [];
const namespace = "http://www.w3.org/2000/svg";
const rgba = ([r, g, b, a]) => `rgba(${r},${g},${b},${a / 255})`;
const inPixels = twips => Number((twips / 20).toFixed(2));
const toTwips = pixels => Math.round(pixels * 20);
const hex = color => "#" + color.slice(0, 3).map(component => component.toString(16).padStart(2, "0")).join("");
const rgb = input => input.match(/[\da-f]{2}/gi).map(part => parseInt(part, 16));
const findGroup = () => groups.find(group => group.id === selected);
const selectedGroups = () => groups.filter(group => selectedIds.has(group.id));
const selectionBounds = () => selectedGroups().reduce(([left, top, right, bottom], { bounds: [x0, y0, x1, y1] }) =>
    [Math.min(left, x0), Math.min(top, y0), Math.max(right, x1), Math.max(bottom, y1)],
    [Infinity, Infinity, -Infinity, -Infinity]);
const center = ([x0, y0, x1, y1]) => [(x0 + x1) / 2, (y0 + y1) / 2];
const scaleUnit = () => view[2] / Math.max(canvas.clientWidth, 1);

function svg(tag, attrs = {}) {
    const element = document.createElementNS(namespace, tag);
    for (const [key, value] of Object.entries(attrs)) element.setAttribute(key, value);
    return element;
}

function html(tag, content, classname) {
    const element = document.createElement(tag);
    if (content) element.textContent = content;
    if (classname) element.className = classname;
    return element;
}

function notice(message, error = false) {
    $("status").textContent = message;
    $("status").dataset.error = error;
}

function hint() {
    notice(language[tool + "Hint"] ?? language.drawHint);
}

function updateActions() {
    $("undo").disabled = !undo.length || saving;
    $("redo").disabled = !redo.length || saving;
    $("save").disabled = !revision || saving;
    $("close").disabled = saving;
    $("fit-selection").disabled = !selectedIds.size || saving;
    document.querySelector("main").inert = saving;
    $("options").inert = saving;
    const dirty = Boolean(revision);
    if (dirty !== reportedDirty) {
        reportedDirty = dirty;
        bridge?.postMessage({ action: "dirty", value: dirty });
    }
}

function snapshot(value) {
    return { model: value, selected, selectedIds: new Set(selectedIds), revision, pivot, pickedNodes:new Set(pickedNodes) };
}

function commit(change) {
    const previous = snapshot(structuredClone(model));
    change();
    if (selected !== previous.selected || selectedIds.size !== previous.selectedIds.size) {
        pickedNodes.clear();
        pivot = undefined;
    }
    const limit = (1 << 29) - 1;
    if (model.edges.length > 60000 || model.fills.length > 65536 || model.strokes.length > 65536 ||
        model.edges.some(edge => edge[6] > 65535 ||
            edge.slice(0, 3).some(point => point?.some(value => !Number.isInteger(value) || Math.abs(value) > limit)))) {
        ({ model, selected, selectedIds, revision, pivot, pickedNodes } = previous);
        currentFill = currentStroke = undefined;
        render();
        notice(language.invalid, true);
        return;
    }
    undo.push(previous);
    if (undo.length > Math.max(3, Math.min(32, Math.floor(240000 / Math.max(1, model.edges.length))))) undo.shift();
    redo.length = 0;
    revision = ++nextRevision;
    render();
}

function changeHistory(source, target) {
    if (!source.length || saving) return;
    target.push(snapshot(model));
    ({ model, selected, selectedIds, revision, pivot, pickedNodes } = source.pop());
    currentFill = currentStroke = undefined;
    render();
}

function drawPaint(paint, id) {
    if (!paint.type) return rgba(paint.color);
    if (paint.type >= 0x40) {
        const texture = textures[paint.bitmap];
        if (!texture) return "#855f43";
        const pattern = svg("pattern", {
            id, patternUnits: "userSpaceOnUse", width: texture.width, height: texture.height,
            patternTransform: `matrix(${paint.matrix.join(" ")})`
        });
        pattern.append(svg("image", { href: texture.src, width: texture.width, height: texture.height }));
        definitions.append(pattern);
        return `url(#${id})`;
    }
    const linear = paint.type === 0x10;
    const gradient = svg(linear ? "linearGradient" : "radialGradient", {
        id, gradientUnits: "userSpaceOnUse",
        gradientTransform: `matrix(${paint.matrix.join(" ")})`,
        spreadMethod: ["pad", "reflect", "repeat", "pad"][paint.flags >> 6],
        "color-interpolation": paint.flags & 16 ? "linearRGB" : "sRGB"
    });
    if (linear) {
        gradient.setAttribute("x1", -16384); gradient.setAttribute("x2", 16384);
        gradient.setAttribute("y1", 0); gradient.setAttribute("y2", 0);
    } else {
        gradient.setAttribute("cx", 0); gradient.setAttribute("cy", 0); gradient.setAttribute("r", 16384);
        gradient.setAttribute("fx", Math.max(-16380, Math.min(16380, paint.focal * 64)));
    }
    for (const stop of paint.stops)
        gradient.append(svg("stop", { offset: stop.ratio / 255, "stop-color": hex(stop.color), "stop-opacity": stop.color[3] / 255 }));
    definitions.append(gradient);
    return `url(#${id})`;
}

function draw() {
    definitions.replaceChildren();
    runs = new Map();
    const layers = [];
    for (const group of groups) {
        const { fills } = paintEdges(model, group);
        for (const [index, edges] of fills)
            layers.push({ group, index, edges, stroke: false });
        for (const run of strokeRuns(model, group.indices)) {
            run.group = group.id;
            runs.set(run.start, run);
            layers.push({ group, index: run.style, edges: run.indices.map(index => model.edges[index]), stroke: true, run });
        }
    }
    layers.sort((a, b) => a.group.layer - b.group.layer || Number(a.stroke) - Number(b.stroke) || a.index - b.index);
    const palettes = new Map();
    const output = document.createDocumentFragment();
    for (const { group, index, edges, stroke, run } of layers) {
        const key = (stroke ? "stroke-" : "fill-") + index;
        const style = stroke ? model.strokes[index] : model.fills[index];
        const paint = stroke ? style.paint : style;
        const attrs = { "data-group": group.id, [stroke ? "data-stroke" : "data-fill"]: index };
        if (!stroke && (paint.type === 0x41 || paint.type === 0x43) && textures[paint.bitmap]) {
            const texture = textures[paint.bitmap];
            const clipID = `clip-${group.id}-${index}`;
            const d = fillPath(edges);
            const rule = model.flags & 4 ? "nonzero" : "evenodd";
            const clip = svg("clipPath", { id: clipID });
            clip.append(svg("path", { d, "clip-rule": rule }));
            definitions.append(clip);
            const contents = svg("g", attrs);
            contents.append(svg("path", { d, fill: "transparent", "fill-rule": rule }));
            const image = svg("g", { "clip-path": `url(#${clipID})`, "pointer-events": "none" });
            image.append(svg("image", { href: texture.src, width: texture.width, height: texture.height, transform: `matrix(${paint.matrix.join(" ")})` }));
            contents.append(image);
            output.append(contents);
            continue;
        }
        if (!palettes.has(key)) palettes.set(key, drawPaint(paint, key));
        const brush = palettes.get(key);
        if (stroke) {
            attrs["data-run"] = run.start;
            const path = style.profile?.length && pathFor(run);
            if (path) {
                output.append(svg("path", { ...attrs, d: outlinePath(strokeOutline(path, style, style.profile)),
                    fill: brush, "fill-rule": "nonzero" }));
                continue;
            }
            const caps = ["round", "butt", "square", "round"];
            const joins = ["round", "bevel", "miter", "round"];
            output.append(svg("path", { ...attrs, d: strokePath(edges, style.flags & 4), fill: "none", stroke: brush,
                "stroke-width": Math.max(style.width, 1), "stroke-linecap": caps[(style.flags >> 14) & 3],
                "stroke-linejoin": joins[(style.flags >> 12) & 3], "stroke-miterlimit": Math.max(style.miter / 256, 1) }));
        } else {
            output.append(svg("path", { ...attrs, d: fillPath(edges), fill: brush, "fill-rule": model.flags & 4 ? "nonzero" : "evenodd" }));
        }
    }
    drawing.replaceChildren(output);
}

function drawSelection() {
    const group = findGroup();
    selection.removeAttribute("transform");
    selection.replaceChildren();
    if (tool === "erase" && !eraser.selectionOnly) return;
    if (view && tool === "variableWidth") {
        drawWidthControls();
        return;
    }
    if (!group || !view) return;
    const [x0, y0, x1, y1] = selectionBounds();
    const size = scaleUnit();
    const neutral = { class: "guide", "stroke-width": 1, "vector-effect": "non-scaling-stroke", fill: "none" };
    const box = ([left, top, right, bottom], pad) => svg("rect", { ...neutral, x: left - pad, y: top - pad,
        width: right - left + 2 * pad, height: bottom - top + 2 * pad, "stroke-dasharray": "4 3" });
    const handle = (point, data, round = false) => svg(round ? "circle" : "rect", {
        ...neutral, ...data, class: "handle guide-handle",
        ...(round ? { cx: point[0], cy: point[1], r: 4 * size } : {
            x: point[0] - 4 * size, y: point[1] - 4 * size, width: 8 * size, height: 8 * size
        }),
    });
    if (tool !== "transform" && selectedIds.size > 1)
        for (const item of selectedGroups()) selection.append(box(item.bounds, 2 * size));
    else selection.append(box([x0, y0, x1, y1], tool === "transform" ? 0 : 3 * size));
    if (tool === "transform") {
        const [cx, cy] = center([x0, y0, x1, y1]), rotate = cy === y0 ? y0 - 20 * size : y0 - 24 * size;
        const handles = [[0, 0, x0, y0, 1, 1], [1, 0, cx, y0, 0, 1], [2, 0, x1, y0, -1, 1],
            [0, 1, x0, cy, 1, 0], [2, 1, x1, cy, 1, 0],
            [0, 2, x0, y1, -1, 1], [1, 2, cx, y1, 0, 1], [2, 2, x1, y1, 1, 1]];
        if (x1 > x0 && y1 > y0) for (const [x, y, px, py, ux, uy] of handles)
            selection.append(handle([px, py], { "data-resize": [ux, uy], "data-edge": [x - 1, y - 1] }));
        selection.append(svg("path", { ...neutral, d: `M${cx} ${y0} L${cx} ${rotate}` }),
            handle([cx, rotate], { "data-rotate": "" }, true));
        const [px,py]=pivot??[cx,cy];
        selection.append(handle([px,py],{"data-pivot":""},true),
            svg("path",{...neutral,d:`M${px-9*size} ${py}h${18*size}M${px} ${py-9*size}v${18*size}`}));
        return;
    }
    if (tool === "gradient" && currentFill && model.fills[currentFill].type) {
        const paint = model.fills[currentFill];
        const [a, b, , , x, y] = paint.matrix;
        const length = fillAxisLength(paint);
        const end = [x + a * length, y + b * length];
        selection.append(svg("path", { ...neutral, d: `M${x} ${y} L${end.join(" ")}` }),
            handle([x, y], { "data-gradient": "center" }), handle(end, { "data-gradient": "axis" }, true));
        return;
    }
    if (tool !== "nodes") return;
    const shown = p => p[0] >= view[0] - 10 * size && p[0] <= view[0] + view[2] + 10 * size &&
        p[1] >= view[1] - 10 * size && p[1] <= view[1] + view[3] + 10 * size;
    const points = new Map(), controls = [];
    for (const index of group.indices) {
        const [from, to, control] = model.edges[index];
        for (const node of [from, to])
            if (shown(node))
                points.set(pointKey(node), node);
        if (control && shown(control) && controls.length < 1000) {
            selection.append(svg("path", { ...neutral, "stroke-dasharray": "2 3",
                d: `M${from.join(" ")} L${control.join(" ")} L${to.join(" ")}` }));
            controls.push(handle(control, { "data-curve": index }, true));
        }
    }
    selection.append(...controls);
    for (const [key, point] of [...points].slice(0, 1300)) {
        const node=handle(point, { "data-node": key });
        node.toggleAttribute("data-picked",pickedNodes.has(key));
        selection.append(node);
    }
}

function setView(value) {
    view = value;
    canvas.setAttribute("viewBox", view.join(" "));
    $("zoom-level").textContent = Math.round(2000 / scaleUnit()) + " %";
    drawGrid();
    drawSelection();
}

function drawGrid() {
    if (!view) return;
    const grid = $("grid"), pattern = $("grid-pattern");
    const step = options.grid * Math.max(1, Math.ceil(scaleUnit() * 7 / options.grid));
    pattern.setAttribute("width", step);
    pattern.setAttribute("height", step);
    $("grid-line").setAttribute("d", `M0 ${step} V0 H${step}`);
    ["x", "y", "width", "height"].forEach((key, index) => grid.setAttribute(key, view[index]));
    grid.setAttribute("display", showGrid ? "inline" : "none");
}

function fit(toSelection = false) {
    if (!model || canvas.clientWidth < 2 || canvas.clientHeight < 2) return;
    const [left, top, right, bottom] = toSelection && selectedIds.size ? selectionBounds() : model.edges.length ? bounds(model.edges) :
        [model.bounds[0], model.bounds[2], model.bounds[1], model.bounds[3]];
    const ratio = Math.max(canvas.clientWidth, 1) / Math.max(canvas.clientHeight, 1);
    const width = Math.max(120, (right - left) * 1.27, (bottom - top) * ratio * 1.27);
    const height = width / ratio;
    setView([(left + right - width) / 2, (top + bottom - height) / 2, width, height]);
}

function location(event, snapped = false) {
    const inverse = canvas.getScreenCTM()?.inverse();
    const point = inverse && new DOMPoint(event.clientX, event.clientY).matrixTransform(inverse);
    const step = snapped && snap ? options.grid : 1;
    return point ? [Math.round(point.x / step) * step, Math.round(point.y / step) * step] : [0, 0];
}

function zoom(factor, target) {
    if (!view || view[2] * factor < 20 || view[2] * factor > 1e8) return;
    const [x, y] = target ?? [view[0] + view[2] / 2, view[1] + view[3] / 2];
    setView([x + (view[0] - x) * factor, y + (view[1] - y) * factor, view[2] * factor, view[3] * factor]);
}

function input(label, type, value, change, options = {}) {
    const wrapper = html("label", label);
    const field = html("input");
    field.type = type;
    field.value = value;
    Object.assign(field, options);
    field.addEventListener("change", () => {
        if (type === "number" && (!field.value || !field.checkValidity())) {
            field.value = value;
            return;
        }
        change(type === "number" ? Number(field.value) : type === "checkbox" ? field.checked : field.value);
    });
    wrapper.append(field);
    return wrapper;
}

function choice(label, entries, value, change) {
    const wrapper = html("label", label);
    const list = html("select");
    for (const [id, title] of entries) {
        const option = html("option", title);
        option.value = id;
        list.append(option);
    }
    list.value = value;
    list.addEventListener("change", () => change(Number(list.value)));
    wrapper.append(list);
    return wrapper;
}

function styleList(model, group, fields) {
    const styles = new Set();
    for (const i of group.indices) for (const field of fields) if (model.edges[i][field]) styles.add(model.edges[i][field]);
    return [...styles];
}

function actionButton(key, action, enabled = true) {
    const button = html("button");
    button.type = "button";
    button.title = language[key];
    button.setAttribute("aria-label", button.title);
    button.append(icon(key));
    button.disabled = !enabled;
    button.onclick = action;
    return button;
}

function transformSelection(matrix) {
    if (!selectedIds.size) return;
    const items = selectedGroups();
    commit(() => {
        items.forEach(item => transformAffine(model, item, matrix));
        if (pivot) {
            const [a,b,c,d,tx,ty]=matrix,[x,y]=pivot;
            pivot=[Math.round(a*x+c*y+tx),Math.round(b*x+d*y+ty)];
        }
        pickedNodes.clear();
    });
}

function translateSelection(dx, dy) {
    transformSelection([1, 0, 0, 1, dx, dy]);
}

function alignSelection(axis, direction) {
    const items = selectedGroups(), overall = selectionBounds();
    if (items.length < 2) return;
    const edge = (rect, mode) => mode < 0 ? rect[axis] : mode > 0 ? rect[axis + 2] : (rect[axis] + rect[axis + 2]) / 2;
    const position = edge(overall, direction);
    commit(() => items.forEach(item => {
        const distance = position - edge(item.bounds, direction);
        transformAffine(model, item, [1, 0, 0, 1, axis ? 0 : distance, axis ? distance : 0]);
    }));
}

function distributeSelection(axis) {
    const items = selectedGroups().sort((a, b) => a.bounds[axis] - b.bounds[axis]);
    if (items.length < 3) return;
    const size = item => item.bounds[axis + 2] - item.bounds[axis];
    const start = items[0].bounds[axis], end = items.at(-1).bounds[axis + 2];
    const gap = (end - start - items.reduce((total, item) => total + size(item), 0)) / (items.length - 1);
    let position = start + size(items[0]) + gap;
    commit(() => {
        for (const item of items.slice(1, -1)) {
            const distance = position - item.bounds[axis];
            transformAffine(model, item, [1, 0, 0, 1, axis ? 0 : distance, axis ? distance : 0]);
            position += size(item) + gap;
        }
    });
}

function arrangeSelection(front) {
    if (!selectedIds.size || model.version < 2) return;
    const indices = new Set(selectedGroups().flatMap(item => item.indices));
    const partition = [[], []];
    model.edges.forEach((edge, index) => {
        const moved = indices.has(index);
        partition[moved === front ? 1 : 0].push({ edge, index, moved });
    });
    if (partition.some(part => !part.length)) return;
    commit(() => {
        const ids = new Map(), pending = partition.flat();
        let layer = -1, oldLayer = -1, moved;
        model.edges = pending.map(({ edge, index, moved: next }, i) => {
            if (oldLayer !== edge[6] || moved !== next) layer++;
            oldLayer = edge[6];
            moved = next;
            if (selectedIds.has(index)) ids.set(index, i);
            return [...edge.slice(0, 6), layer];
        });
        selected = ids.get(selected);
        selectedIds = new Set(ids.values());
    });
}

function copySelection() {
    const items = selectedGroups();
    if (!items.length) return;
    const parts = items.map(item => item.indices.map(index => model.edges[index]));
    const styles = new Map(), outlines = new Map();
    for (const [,,, a, b, stroke] of parts.flat()) {
        for (const id of [a, b]) if (id) styles.set(id, model.fills[id]);
        if (stroke) outlines.set(stroke, model.strokes[stroke]);
    }
    clipboard = structuredClone({ parts, styles, outlines });
    properties();
    notice(language.copied);
}

function pasteSelection() {
    if (!clipboard) return;
    const { parts, styles, outlines } = clipboard;
    const count = parts.reduce((total, part) => total + part.length, 0);
    if (model.edges.length + count > 60000) { notice(language.limitReached, true); return; }
    const offset = snap ? options.grid : 200;
    commit(() => {
        const layers = new Map();
        let layer = model.edges.at(-1)?.[6] ?? -1;
        const start = model.edges.length;
        const appendStyles = (entries, dest) => new Map([...entries].sort(([a], [b]) => a - b)
            .map(([id, value]) => [id, dest.push(structuredClone(value)) - 1]));
        const fills = appendStyles(styles, model.fills), strokes = appendStyles(outlines, model.strokes);
        selectedIds.clear();
        for (const source of parts) {
            if (!layers.has(source[0][6])) layers.set(source[0][6], ++layer);
            const id = model.edges.length;
            selected = id;
            selectedIds.add(id);
            for (const [from, to, control, a, b, stroke] of source)
                model.edges.push([from, to, control, fills.get(a) ?? 0, fills.get(b) ?? 0, strokes.get(stroke) ?? 0,
                    model.version === 1 ? 0 : layers.get(source[0][6])]);
        }
        transformAffine(model, { indices: Array.from({ length: count }, (_, index) => start + index) }, [1, 0, 0, 1, offset, offset]);
    });
}

function duplicateSelection() {
    if (!selectedIds.size) return;
    const previous = clipboard;
    copySelection();
    pasteSelection();
    clipboard = previous;
    properties();
}

function arrangement() {
    const panel = html("div", "", "property-group");
    const commands = html("div", "", "button-grid");
    const any = Boolean(selectedIds.size), multiple = selectedIds.size > 1, distribute = selectedIds.size > 2;
    const mirror = (sx, sy) => transformSelection(around(center(selectionBounds()), [sx, 0, 0, sy]));
    commands.append(
        actionButton("copy", copySelection, any), actionButton("paste", pasteSelection, Boolean(clipboard)),
        actionButton("duplicate", duplicateSelection, any),
        actionButton("flipX", () => mirror(-1, 1), any), actionButton("flipY", () => mirror(1, -1), any),
        actionButton("front", () => arrangeSelection(true), any && model.version >= 2 && selectedIds.size < groups.length),
        actionButton("back", () => arrangeSelection(false), any && model.version >= 2 && selectedIds.size < groups.length),
    );
    panel.append(html("h2", language.arrange), commands);
    if (multiple) {
        const alignment = html("div", "", "button-grid");
        for (const [heading, axis, direction] of [
            ["alignLeft", 0, -1], ["alignCenter", 0, 0], ["alignRight", 0, 1],
            ["alignTop", 1, -1], ["alignMiddle", 1, 0], ["alignBottom", 1, 1],
        ]) alignment.append(actionButton(heading, () => alignSelection(axis, direction)));
        alignment.append(actionButton("distributeX", () => distributeSelection(0), distribute),
            actionButton("distributeY", () => distributeSelection(1), distribute));
        panel.append(html("h2", language.align), alignment);
    }
    return panel;
}

function properties() {
    const panel = $("properties");
    const group = findGroup();
    const editableStyle = Boolean(group && selectedIds.size === 1);
    if (!editableStyle) inspectorTab = "geometry";
    document.querySelectorAll("[data-panel]").forEach(button => {
        setToggle(button, button.dataset.panel === inspectorTab);
        button.disabled = button.dataset.panel === "appearance" && !editableStyle;
    });
    if (!group) {
        panel.replaceChildren(html("div", language.noSelection, "muted"));
        if (clipboard) panel.append(arrangement());
        return;
    }
    const position = html("div", "", "property-group");
    const coordinates = html("div", "", "fields");
    const [left, top, right, bottom] = selectionBounds();
    const x = inPixels(left), y = inPixels(top), w = inPixels(right - left), h = inPixels(bottom - top);
    coordinates.append(
        input("X (px)", "number", x, value => translateSelection(toTwips(value - x), 0), { step: .05 }),
        input("Y (px)", "number", y, value => translateSelection(0, toTwips(value - y)), { step: .05 }),
        input(language.width, "number", w, value => {
            if (w) transformSelection(around([left, top], [value / w, 0, 0, 1]));
        }, { min: .05, step: .05, disabled: w === 0 }),
        input(language.height, "number", h, value => {
            if (h) transformSelection(around([left, top], [1, 0, 0, value / h]));
        }, { min: .05, step: .05, disabled: h === 0 }),
        input(language.angle, "number", 0, value => rotateSelection(value * Math.PI / 180), { step: 1, min: -360, max: 360 }),
        input(language.skew, "number", 0, value =>
            transformSelection(around(center(selectionBounds()), [1, 0, Math.tan(value * Math.PI / 180), 1])),
            { step: 1, min: -80, max: 80 }),
    );
    position.append(html("h2", language.position), coordinates);
    if (selectedIds.size > 1) {
        panel.replaceChildren(position, arrangement());
        return;
    }

    const fills = styleList(model, group, [3, 4]);
    const strokes = styleList(model, group, [5]);
    if (!fills.includes(currentFill)) currentFill = fills[0] ?? 0;
    if (!strokes.includes(currentStroke)) currentStroke = strokes[0] ?? 0;
    if (inspectorTab === "geometry") {
        panel.replaceChildren(position, arrangement());
        return;
    }
    const fill = model.fills[currentFill], stroke = model.strokes[currentStroke];
    const fillPanel = html("div", "", "property-group"), strokePanel = html("div", "", "property-group");
    const setFill = value => commit(() => { currentFill = replaceStyle(model, group, "fills", currentFill, value); });
    const setStroke = value => commit(() => { currentStroke = replaceStyle(model, group, "strokes", currentStroke, value); });
    const type = !currentFill ? -1 : fill.type >= 0x40 ? 64 : fill.type;
    const defaultColor = () => fill.stops[0]?.color ?? (type === 0 ? fill.color : solid().color);
    fillPanel.append(html("h2", language.fill));
    if (fills.length > 1)
        fillPanel.append(choice(language.fill, fills.map(index => [index, "#" + index]), currentFill, value => { currentFill = value; properties(); }));
    const choices = [[-1, language.none], [0, language.solid], [16, language.linear], [18, language.radial]];
    if (model.version === 4 || type === 19) choices.push([19, language.focal]);
    if (type === 64) choices.push([64, language.bitmap]);
    fillPanel.append(choice(language.styleType, choices, type, value => {
        if (value < 0) setFill(null);
        else if (!value) setFill(solid(defaultColor()));
        else if (value < 64) setFill({ ...solid(), type: value, matrix: gradientMatrix(group.bounds, value !== 16, 0),
            stops: fill.stops.length > 1 ? fill.stops : [{ ratio: 0, color: defaultColor() }, { ratio: 255, color: [114, 90, 220, 255] }] });
    }));
    if (!type) {
        const colors = html("div", "", "fields");
        colors.append(input(language.color, "color", hex(fill.color), value => setFill(solid([...rgb(value), fill.color[3]]))));
        if (model.version >= 3)
            colors.append(input(language.opacity, "number", Math.round(fill.color[3] / 2.55),
                value => setFill(solid([...fill.color.slice(0, 3), Math.round(value * 2.55)])), { min: 0, max: 100 }));
        fillPanel.append(colors);
    } else if (type >= 16 && type <= 19) {
        if (type === 16)
            fillPanel.append(input(language.angle, "number", Math.round(Math.atan2(fill.matrix[1], fill.matrix[0]) * 180 / Math.PI),
                value => setFill({ ...fill, matrix: gradientMatrix(group.bounds, false, value) }), { step: 1 }));
        if (type === 19)
            fillPanel.append(input(language.focalPoint, "number", Math.round(fill.focal * 100 / 256),
                value => setFill({ ...fill, focal: Math.round(value * 256 / 100) }), { min: -99, max: 99, step: 1 }));
        const behavior = html("div", "", "fields");
        behavior.append(choice(language.spread, [[0, language.pad], [1, language.reflect], [2, language.repeat]], fill.flags >> 6,
            value => setFill({ ...fill, flags: (fill.flags & 63) | (value << 6) })),
        choice(language.interpolation, [[0, language.srgb], [16, language.linearRgb]], fill.flags & 16,
            value => setFill({ ...fill, flags: (fill.flags & ~16) | value })));
        const swatch = html("div", "", "gradient-preview");
        swatch.style.background = `linear-gradient(90deg, ${fill.stops.map(stop => rgba(stop.color) + " " + stop.ratio * 100 / 255 + "%").join(",")})`;
        fillPanel.append(behavior, swatch);
        const stops = html("div", "", "stops");
        const setStops = result => setFill({ ...fill, stops: result.sort((a, b) => a.ratio - b.ratio) });
        fill.stops.forEach((stop, i) => {
            const row = html("div", "", "stop");
            const update = item => setStops(fill.stops.map((value, index) => index === i ? { ...value, ...item } : value));
            row.append(input(language.stop, "number", Math.round(stop.ratio / 2.55), value => update({ ratio: Math.round(value * 2.55) }), { min: 0, max: 100 }),
                input(language.color, "color", hex(stop.color), value => update({ color: [...rgb(value), stop.color[3]] })),
                input("α (%)", "number", Math.round(stop.color[3] / 2.55),
                    value => update({ color: [...stop.color.slice(0, 3), Math.round(value * 2.55)] }),
                    { min: 0, max: 100, disabled: model.version < 3 }));
            const remove = html("button", "×");
            remove.title = language.remove;
            remove.setAttribute("aria-label", language.remove);
            remove.disabled = fill.stops.length <= 2;
            remove.onclick = () => setStops(fill.stops.filter((_, j) => j !== i));
            row.append(remove);
            stops.append(row);
        });
        const add = html("button", language.addStop);
        add.disabled = fill.stops.length >= (model.version === 4 ? 15 : 8);
        add.onclick = () => {
            let index = 0;
            for (let i = 1; i + 1 < fill.stops.length; i++)
                if (fill.stops[i + 1].ratio - fill.stops[i].ratio > fill.stops[index + 1].ratio - fill.stops[index].ratio) index = i;
            const a = fill.stops[index], b = fill.stops[index + 1] ?? a;
            setStops([...fill.stops, { ratio: Math.round((a.ratio + b.ratio) / 2), color: a.color.map((value, i) => Math.round((value + b.color[i]) / 2)) }]);
        };
        fillPanel.append(stops, add);
    }

    strokePanel.append(html("h2", language.stroke));
    const outline = currentStroke || stroke.width ? stroke : { flags: 0, miter: 1024, width: 20, paint: solid([19, 29, 42, 255]) };
    strokePanel.append(choice(language.styleType, [[0, language.none], [1, language.solid]], currentStroke ? 1 : 0,
        value => setStroke(value ? outline : null)));
    if (strokes.length > 1)
        strokePanel.append(choice(language.stroke, strokes.map(index => [index, "#" + index]), currentStroke, value => { currentStroke = value; properties(); }));
    if (currentStroke) {
        const colors = html("div", "", "fields");
        colors.append(input(language.color, "color", hex(outline.paint.stops[0]?.color ?? outline.paint.color), value =>
            setStroke({ ...outline, flags: outline.flags & ~0x0800,
                paint: solid([...rgb(value), outline.paint.stops[0]?.color[3] ?? (outline.paint.type ? 255 : outline.paint.color[3])]) })),
            input(language.thickness, "number", inPixels(outline.width), value => setStroke({ ...outline, width: toTwips(value) }),
                { min: 0, max: 3276.75, step: .05 }));
        if (model.version >= 3 && !outline.paint.type)
            colors.append(input(language.opacity, "number", Math.round(outline.paint.color[3] / 2.55),
                value => setStroke({ ...outline, paint: solid([...outline.paint.color.slice(0, 3), Math.round(value * 2.55)]) }),
                { min: 0, max: 100 }));
        if (model.version === 4) {
            colors.append(
                choice(language.cap, [[0, language.round], [1, language.butt], [2, language.square]], outline.flags >> 14,
                    value => setStroke({ ...outline, flags: (outline.flags & 0x3ffc) | (value << 14) | value })),
                choice(language.join, [[0, language.round], [1, language.bevel], [2, language.miter]], (outline.flags >> 12) & 3,
                    value => setStroke({ ...outline, flags: (outline.flags & 0xcfff) | (value << 12) })));
            if (((outline.flags >> 12) & 3) === 2)
                colors.append(input(language.limit, "number", outline.miter / 256,
                    value => setStroke({ ...outline, miter: Math.round(value * 256) }), { min: 1, max: 255, step: .1 }));
        }
        strokePanel.append(colors);
    }
    panel.replaceChildren(fillPanel, strokePanel);
}

function renderList() {
    const list = $("elements"), position = list.scrollTop, output = document.createDocumentFragment();
    groups.forEach((group, index) => {
        const button = html("button", language.item + " " + (index + 1));
        button.dataset.group = group.id;
        button.setAttribute("aria-current", selectedIds.has(group.id));
        button.append(html("span", `${group.indices.length} · ${inPixels(group.bounds[2] - group.bounds[0])} px`, "element-summary"));
        button.onclick = event => select(group.id, undefined, undefined, event.shiftKey);
        output.append(button);
    });
    if (!groups.length) output.append(html("div", language.empty, "muted"));
    list.replaceChildren(output);
    list.scrollTop = position;
    $("element-count").textContent = selectedIds.size ? `${selectedIds.size} / ${groups.length}` : groups.length;
}

function renderSelection() {
    properties();
    drawSelection();
    renderList();
    updateActions();
    if (["nodes", "transform", "select", "lasso"].includes(tool)) renderToolOptions();
}

function select(id, fill, stroke, extend = false) {
    if (selected!==id || extend || selectedIds.size>1) pivot=undefined;
    pickedNodes.clear();
    if (!extend) selectedIds.clear();
    if (id !== undefined) {
        if (extend && selectedIds.has(id)) selectedIds.delete(id);
        else selectedIds.add(id);
    }
    selected = selectedIds.has(id) ? id : [...selectedIds].at(-1);
    currentFill = fill;
    currentStroke = stroke;
    renderSelection();
}

function render() {
    groups = components(model.edges);
    const valid = new Set(groups.map(group => group.id));
    selectedIds = new Set([...selectedIds].filter(id => valid.has(id)));
    if (!selectedIds.has(selected)) selected = [...selectedIds].at(-1);
    draw();
    renderSelection();
    if (tool === "variableWidth") renderToolOptions();
    const [x0, y0, x1, y1] = bounds(model.edges);
    $("dimensions").textContent = `${inPixels(x1 - x0)} × ${inPixels(y1 - y0)} px · ${model.edges.length}`;
}

function setToggle(button, value) { button.setAttribute("aria-pressed", value); }

function editRegions(operation, emptyMessage = language.noOverlap) {
    if (!model || gesture || saving) return;
    let result;
    try { result = operation(); }
    catch (error) {
        console.error(error);
        notice(error instanceof RangeError ? language.limitReached : language.invalid, true);
        return;
    }
    if (!result) return emptyMessage ? notice(emptyMessage, true) : hint();
    hint();
    commit(() => {
        model.edges = result.edges;
        if (result.fills) model.fills = result.fills;
        if (result.strokes) model.strokes = result.strokes;
        selectedIds = new Set();
        model.edges.forEach((edge,i) => { if (result.selection.has(edge)) selectedIds.add(i); });
        selected = currentFill = currentStroke = pivot = undefined;
        pickedNodes.clear();
    });
}

function toggleDrawing() {
    mergeDrawing = !mergeDrawing;
    renderToolOptions();
    notice(mergeDrawing ? language.mergeDrawingHint : language.objectDrawingHint);
}

function renderToolOptions() {
    const bar = $("tool-options");
    $("tool-label").textContent = language[tool];
    bar.replaceChildren();
    const option=(id,click,enabled)=>{
        const button=html("button",language[id]);
        button.dataset.command=id;
        button.disabled=!enabled;
        button.onclick=click;
        bar.append(button);
    };
    if (["select", "lasso", "transform"].includes(tool)) {
        const items = selectedGroups();
        const filled = items.length > 1 && items.every(g => g.fills.size);
        for (const name of ["merge", "punch", "intersect", "divide"]) {
            const enabled = filled && (name !== "divide" || model.version >= 2);
            const button = actionButton(name, () => editRegions(() => combineShapes(model, selectedGroups(), name)), enabled);
            button.dataset.command = name;
            button.append(language[name]);
            button.title = filled ? language[name + "Hint"] : language.needFills;
            bar.append(button);
        }
    }
    if (tool==="nodes") {
        const group=findGroup();
        if (group) bar.append(html("span",pickedNodes.size?pickedNodes.size+" "+language.anchorCount:language.allCorners,"anchor-count"));
        bar.append(input(language.radius,"number",inPixels(cornerRadius),value=>{cornerRadius=toTwips(value);},
            {min:.05,max:9999,step:.05}));
        option("soften",roundSelection,group);
        option("straighten",straightenSelection,group);
        option("removeAnchor",deleteNode,group && pickedNodes.size===1);
    }
    if (tool==="transform") option("resetPivot",()=>{pivot=undefined;drawSelection();renderToolOptions();},pivot);
    if (drawnTools.has(tool)) {
        const button = actionButton("merge",toggleDrawing);
        button.dataset.command = "merge-drawing";
        button.append(language.mergeDrawing);
        button.title = language.mergeDrawingHint;
        button.setAttribute("aria-label",language.mergeDrawing);
        button.setAttribute("aria-keyshortcuts","M");
        setToggle(button,mergeDrawing);
        bar.append(button);
    }
    if (drawnTools.has(tool) || tool === "bucket" || tool === "eyedropper") {
        const open = tool === "line" || tool === "pencil" || tool === "brush";
        if (!open) {
            const color = options.fill ? options.fill.stops[0]?.color ?? options.fill.color : solid().color;
            bar.append(input(language.fill, "color", hex(color), value => { options.fill = solid([...rgb(value), 255]); renderToolOptions(); }),
                input(language.fillEnabled, "checkbox", "", value => {
                    options.fill = value ? solid(color) : null;
                    renderToolOptions();
                }, { checked: Boolean(options.fill) }));
        }
        if (tool !== "bucket") {
            bar.append(input(language.stroke, "color", hex(options.stroke.stops[0]?.color ?? options.stroke.color),
                value => { options.stroke = solid([...rgb(value), 255]); }),
            input(language.thickness, "number", inPixels(tool === "brush" ? options.brushSize : options.thickness),
                value => { options[tool === "brush" ? "brushSize" : "thickness"] = toTwips(value); },
                { min: open ? .05 : 0, max: 3276.75, step: .05 }));
        }
        if (tool === "rounded")
            bar.append(input(language.radius, "number", inPixels(options.radius), value => { options.radius = toTwips(value); },
                { min: 0, max: 9999, step: .5 }));
        if (tool === "polygon" || tool === "star")
            bar.append(input(language[tool === "star" ? "branches" : "sides"], "number", options.sides, value => { options.sides = value; },
                { min: 3, max: 32, step: 1 }));
    }
    if (tool === "knife") {
        bar.append(input(language.selectionOnly,"checkbox","",value=>{knifeSelection=value;hint();},
            {checked:knifeSelection}));
    }
    if (tool === "erase") {
        const modes = ["all", "fills", "strokes"];
        bar.append(input(language.diameter, "number", inPixels(eraser.diameter),
            value => { eraser.diameter = toTwips(value); }, { min:1, max:512, step:.5 }),
        choice(language.eraseMode, modes.map((name,i) => [i,language[name]]), modes.indexOf(eraser.mode),
            i => { eraser.mode = modes[i]; }),
        input(language.selectionOnly, "checkbox", "", value => {
            eraser.selectionOnly = value;
            drawSelection();
            hint();
        }, { checked:eraser.selectionOnly }));
    }
    if (tool === "variableWidth") widthOptions(bar);
    if (showGrid || snap)
        bar.append(input(language.gridSize, "number", inPixels(options.grid), value => { options.grid = toTwips(value); drawGrid(); },
            { min: 1, max: 9999, step: 1 }));
}

function switchTool(value) {
    cancelGesture();
    if (value !== "nodes") pickedNodes.clear();
    tool = value;
    anchors = [];
    widthHover = undefined;
    canvas.dataset.tool = value;
    document.querySelectorAll("[data-tool]").forEach(button => setToggle(button, button.dataset.tool === value));
    if (tool === "gradient" || tool === "bucket") inspectorTab = "appearance";
    if (tool === "transform" || tool === "nodes") inspectorTab = "geometry";
    if (model) {
        if (tool === "nodes" || tool === "gradient") select(selected, currentFill, currentStroke);
        else renderSelection();
    } else drawSelection();
    renderToolOptions();
    hint();
}

function styleForShape(paint, area) {
    if (paint.type > 0 && paint.type < 0x40) {
        const angle = Math.atan2(paint.matrix[1], paint.matrix[0]) * 180 / Math.PI;
        return { ...paint, matrix: gradientMatrix(area, paint.type !== 16, angle) };
    }
    return paint;
}

function addShape(edges, open, brush = false) {
    const valid = edges.filter(edge => !equalPoint(edge[0], edge[1]) || (edge[2] && !equalPoint(edge[0], edge[2])));
    if (!valid.length || (!open && !options.fill && !options.thickness)) return;
    if (valid.length + (mergeDrawing ? 0 : model.edges.length) > 60000) return notice(language.limitReached,true);
    const area = bounds(valid);
    const fill = !open && options.fill ? styleForShape(options.fill,area) : null;
    const line = open || options.thickness ? {
        width: Math.max(1, brush ? options.brushSize : options.thickness),
        flags: model.version === 4 && options.stroke.type ? 0x0800 : 0,
        miter: 1024, paint: styleForShape(options.stroke,area),
        ...(brush ? { profile: [{ at:.5, left:options.brushSize/2, right:options.brushSize/2 }] } : {})
    } : null;
    editRegions(()=>drawShape(model,groups,valid,fill,line,mergeDrawing),language.invalid);
}

function previewLines(edges, close = false) {
    transient.replaceChildren(svg("path", { class: "preview", d: close ? fillPath(edges) : strokePath(edges, true),
        fill: close ? "#ff9a4238" : "none", "stroke-width": 1.5, "vector-effect": "non-scaling-stroke" }));
}

function previewPen(points, closed = false) {
    previewLines(penEdges(points, closed, scaleUnit() * .2), closed);
    const [start] = points;
    if (start) transient.append(svg("circle", { class: "guide-handle", cx: start.point[0], cy: start.point[1],
        r: scaleUnit() * 4, "vector-effect": "non-scaling-stroke" }));
    const last = points.at(-1);
    if (last?.handle) {
        const mirrored = last.point.map((value, axis) => value * 2 - last.handle[axis]);
        transient.append(svg("path", { class: "guide", fill: "none", d: `M${mirrored.join(" ")} L${last.handle.join(" ")}`,
            "vector-effect": "non-scaling-stroke" }),
        svg("circle", { class: "guide-handle", cx: last.handle[0], cy: last.handle[1],
            r: scaleUnit() * 3, "vector-effect": "non-scaling-stroke" }));
    }
}

function finishPen(closed) {
    if (anchors.length >= 2) addShape(penEdges(anchors, closed, scaleUnit() * .2), !closed);
    anchors = [];
    transient.replaceChildren();
}

function roundSelection() {
    const group=findGroup();
    if (!group) return;
    const result=roundCorners(model.edges,group.indices,pickedNodes,cornerRadius);
    if (!result) return notice(language.cornersOnly,true);
    commit(()=>{
        model.edges=result.edges;
        selected=result.remap.get(group.id);
        selectedIds=new Set([selected]);
        pickedNodes.clear();
    });
}

function straightenSelection() {
    const indices=findGroup()?.indices.filter(i=>{
        const [a,b,c]=model.edges[i];
        return c && (!pickedNodes.size || pickedNodes.has(pointKey(a)) || pickedNodes.has(pointKey(b)));
    });
    if (indices?.length) commit(()=>indices.forEach(i=>{model.edges[i][2]=null;}));
}

function deleteNode() {
    const group=findGroup();
    if (!group) return;
    const edges=removeAnchor(model.edges,group.indices,pickedNodes);
    if (!edges) return notice(language.keepAnchor,true);
    commit(()=>{model.edges=edges;pickedNodes.clear();});
}

function moveNodes(group,delta) {
    const result=shiftNodes(model.edges,group.indices,pickedNodes,delta);
    commit(()=>{
        group.indices.forEach((index,i)=>{model.edges[index]=result[i];});
        pickedNodes=new Set([...pickedNodes].map(key=>key.split(",").map((v,i)=>Number(v)+delta[i]).join(",")));
    });
}

function draftNode(group, drag, to) {
    if (drag.node) return shiftNodes(model.edges,group.indices,pickedNodes,to.map((v,i)=>v-drag.from[i]));
    return group.indices.map(index => {
        const original = model.edges[index];
        return index === drag.curve ? [original[0], original[1], to] : original;
    });
}

// Update only the selected contour. Reuse its paint servers, bitmap clips
// and stroke runs. Pointer cancellation restores the paths without an edit.
function previewNode(drag, at) {
    const { group } = drag;
    if (!drag.preview) {
        drag.preview = { edges: [], strokes: model.strokes };
        drag.paths = drawing.querySelectorAll(`[data-group="${group.id}"]`);
        drag.originals = new Map();
    }
    const edges = draftNode(group, drag, at);
    group.indices.forEach((index, i) => { drag.preview.edges[index] = edges[i]; });
    const { fills } = paintEdges(drag.preview, group);
    const update = (node, path) => {
        if (!drag.originals.has(node)) drag.originals.set(node, node.getAttribute("d"));
        node.setAttribute("d", path);
    };
    for (const node of drag.paths) {
        const fill = Number(node.dataset.fill);
        if (fill) {
            const path = fillPath(fills.get(fill));
            if (node.localName === "path") update(node, path);
            else {
                update(node.firstElementChild, path);
                update($(`clip-${group.id}-${fill}`).firstElementChild, path);
            }
        } else {
            const run = runs.get(Number(node.dataset.run)), style = model.strokes[run.style];
            const path = style.profile?.length && measureStroke(drag.preview, run);
            update(node, path ? outlinePath(strokeOutline(path, style, style.profile)) :
                strokePath(run.indices.map(index => drag.preview.edges[index]), style.flags & 4));
        }
    }
    previewLines(edges);
}

function insertNode(group, point) {
    if (!group || model.edges.length >= 60000) return;
    const edge = closestEdge(model.edges, group.indices, point, 11 * scaleUnit());
    if (!edge) return;
    const result = splitEdge(model.edges[edge.index], edge.t);
    if (result) commit(() => model.edges.splice(edge.index, 1, ...result));
}

function rotateSelection(angle) {
    const cos = Math.cos(angle), sin = Math.sin(angle);
    transformSelection(around(pivot??center(selectionBounds()), [cos, sin, -sin, cos]));
}

function transformGesture(drag, at, constrained) {
    if (drag.mode === "move") return [1, 0, 0, 1, at[0] - drag.from[0], at[1] - drag.from[1]];
    if (drag.mode === "rotate") {
        const [x, y] = pivot??center(drag.bounds);
        let angle = Math.atan2(at[1] - y, at[0] - x) - Math.atan2(drag.from[1] - y, drag.from[0] - x);
        if (constrained) angle = Math.round(angle / (Math.PI / 12)) * Math.PI / 12;
        const cos = Math.cos(angle), sin = Math.sin(angle);
        return around([x, y], [cos, sin, -sin, cos]);
    }
    const [left, top, right, bottom] = drag.bounds, [hx, hy] = drag.edge;
    const dx = at[0] - drag.from[0], dy = at[1] - drag.from[1];
    if (drag.skew) {
        const [cx,cy]=center(drag.bounds);
        const origin=[hx?(hx<0?right:left):cx,hy?(hy<0?bottom:top):cy];
        return around(origin,[1,hx*dy/(right-left||1),hy*dx/(bottom-top||1),1]);
    }
    let x = hx ? Math.max(.001, 1 + hx * dx / (right - left || 1)) : 1;
    let y = hy ? Math.max(.001, 1 + hy * dy / (bottom - top || 1)) : 1;
    if (constrained) x = y = !hx ? y : !hy || Math.abs(x - 1) > Math.abs(y - 1) ? x : y;
    const [cx, cy] = center(drag.bounds);
    return around([hx < 0 ? right : hx > 0 ? left : cx, hy < 0 ? bottom : hy > 0 ? top : cy], [x, 0, 0, y]);
}

function previewTransform(matrix) {
    const value = `matrix(${matrix.join(" ")})`;
    for (const element of drawing.children)
        if (selectedIds.has(Number(element.dataset.group))) element.setAttribute("transform", value);
    selection.setAttribute("transform", value);
}

function pathFor(run) {
    if (!Object.hasOwn(run, "path")) run.path = measureStroke(model, run);
    return run.path;
}

function setWidthProfile(run, profile) {
    const style = model.strokes[run.style];
    const remaining = new Set(run.indices);
    commit(() => {
        const shared = model.edges.some((edge, index) => edge[5] === run.style && !remaining.has(index));
        const index = shared ? model.strokes.length : run.style;
        model.strokes[index] = { ...style, profile };
        for (const edge of run.indices) model.edges[edge][5] = index;
        currentStroke = index;
    });
}

function widthOptions(bar) {
    const run = runs.get(widthRun);
    if (!run) return;
    const style = model.strokes[run.style];
    const profile = style.profile ?? [];
    bar.append(choice(language.widthProfile, [[0, language.widthPreset], [1, language.widthUniform],
        [2, language.widthTaper], [3, language.widthBulge]], 0, value => {
        const half = Math.max(1, style.width) / 2;
        const samples = value === 2 ? [[0, 0], [.35, 1], [1, 0]] : value === 3 ? [[.5, 2]] : [];
        if (value) {
            widthPoint = undefined;
            setWidthProfile(run, samples.map(([at, ratio]) => ({ at, left: half * ratio, right: half * ratio })));
        }
    }));
    const point = profile.find(point => point.at === widthPoint);
    if (!point) return;
    for (const side of ["left", "right"])
        bar.append(input(language[side === "left" ? "widthLeft" : "widthRight"], "number", inPixels(point[side]),
            value => setWidthProfile(run, updateWidthPoint(profile, { ...point, [side]: toTwips(value) })),
            { min: 0, max: 1638.35, step: .05 }));
    const remove = html("button", language.removeWidthPoint);
    remove.onclick = removeWidthPoint;
    bar.append(remove);
}

function removeWidthPoint() {
    const run = runs.get(widthRun);
    if (!run || widthPoint === undefined) return;
    const profile = model.strokes[run.style].profile ?? [];
    const at = widthPoint;
    widthPoint = undefined;
    setWidthProfile(run, profile.filter(point => point.at !== at));
}

function drawWidthControls() {
    const drag = gesture?.mode === "width" ? gesture : null;
    const run = drag?.run ?? runs.get(widthRun);
    const hover = widthHover && runs.get(widthHover.run);
    const makeHandles = (path, sample, interactive) => {
        const { point, normal } = strokePoint(path, sample.at);
        const size = scaleUnit();
        const edge = (width, side) => point.map((value, dimension) =>
            value + normal[dimension] * Math.max(width, 10 * size) * side);
        const left = edge(sample.left, 1), right = edge(sample.right, -1);
        const guide = { class: "guide", "vector-effect": "non-scaling-stroke" };
        const marker = ([x, y], side, r) => svg("circle", {
            ...guide, class: interactive ? "handle guide-handle width-handle" : "guide-handle",
            cx: x, cy: y, r: r * size,
            ...(interactive ? { "data-width-point": sample.at, "data-width-side": side, "data-active": sample.at === widthPoint } : {})
        });
        selection.append(svg("path", { ...guide, d: `M${left.join(" ")}L${right.join(" ")}` }),
            marker(left, "left", 3.5), marker(right, "right", 3.5), marker(point, "center", 4));
    };
    if (run) {
        const path = pathFor(run);
        const style = model.strokes[run.style];
        if (path) for (const sample of drag?.profile ?? style.profile ?? [])
            makeHandles(path, sample, !drag);
    }
    if (!drag && hover && pathFor(hover)) {
        const style = model.strokes[hover.style], path = pathFor(hover);
        if (hover !== run || !(style.profile ?? []).some(point => Math.abs(point.at - widthHover.at) * path.total <= 9 * scaleUnit()))
            makeHandles(path, { ...widthAt(style.profile ?? [], widthHover.at, style.width, path.closed), at: widthHover.at }, false);
    }
}

function beginWidth(event, handle, hit, point) {
    const savedPoint = handle?.dataset.widthPoint;
    const run = savedPoint !== undefined ? runs.get(widthRun) : runs.get(Number(hit?.dataset.run));
    const path = run && pathFor(run);
    if (!path) {
        widthRun = widthPoint = widthHover = undefined;
        renderToolOptions();
        drawSelection();
        return;
    }
    const style = model.strokes[run.style], original = style.profile ?? [];
    const picked = savedPoint !== undefined ? Number(savedPoint) : nearestStrokePoint(path, point).at;
    const at = path.closed && picked === 1 ? 0 : picked;
    if (savedPoint === undefined && original.length >= 64) { notice(language.widthLimit, true); return; }
    widthRun = run.start;
    widthPoint = at;
    widthHover = undefined;
    select(run.group, undefined, run.style);
    renderToolOptions();
    const side = handle?.dataset.widthSide;
    const width = widthAt(original, at, style.width, path.closed);
    capture(event, { mode: "width", run, path, style, original, at, side, from: point, width,
        profile: updateWidthPoint(original, { left: width.left, right: width.right, at }) });
    drawSelection();
}

function updateWidthGesture(drag, at, asymmetric) {
    const { path, from, width, side } = drag;
    if (side === "center") {
        const found = nearestStrokePoint(path, at).at;
        return { at: path.closed && found === 1 ? 0 : found, left: width.left, right: width.right };
    }
    const { normal: [nx, ny] } = strokePoint(path, drag.at);
    const delta = (at[0] - from[0]) * nx + (at[1] - from[1]) * ny;
    const clamp = value => Math.max(0, Math.min(32767, value));
    const change = side === "right" ? -delta : side === "left" ? delta : Math.abs(delta);
    const left = asymmetric && (side === "right" || (!side && delta < 0)) ? width.left : clamp(width.left + change);
    const right = asymmetric && (side === "left" || (!side && delta >= 0)) ? width.right : clamp(width.right + change);
    return { at: drag.at, left, right };
}

function previewWidth(drag, point, asymmetric) {
    const sample = updateWidthGesture(drag, point, asymmetric);
    drag.profile = updateWidthPoint(drag.original, sample, drag.at);
    const id = drag.run.start;
    const brush = drag.style.paint.type ? `url(#stroke-${drag.run.style})` : rgba(drag.style.paint.color);
    transient.replaceChildren(svg("path", { d: outlinePath(strokeOutline(drag.path, drag.style, drag.profile)),
        fill: brush, "fill-rule": "nonzero" }));
    const element = drawing.querySelector(`[data-run="${id}"]`);
    if (element) element.style.visibility = "hidden";
    drawSelection();
}

function fillAxisLength(paint) {
    return paint.type >= 0x40 ? Math.max(1, (textures[paint.bitmap]?.width ?? 32) / 2) : 16384;
}

function gradientGesture(drag, at, constrained) {
    const [a, b, c, d, x, y] = drag.paint.matrix;
    if (drag.handle === "center") return [a, b, c, d, x + at[0] - drag.from[0], y + at[1] - drag.from[1]];
    const length = fillAxisLength(drag.paint);
    let angle = Math.atan2(at[1] - y, at[0] - x);
    const extent = Math.max(1, Math.hypot(at[0] - x, at[1] - y)) / length;
    if (constrained) angle = Math.round(angle / (Math.PI / 12)) * Math.PI / 12;
    const strength = extent / (Math.hypot(a, b) || extent);
    const radians = angle - Math.atan2(b, a), cos = Math.cos(radians) * strength, sin = Math.sin(radians) * strength;
    return [Math.cos(angle) * extent, Math.sin(angle) * extent, c * cos - d * sin, c * sin + d * cos, x, y];
}

function pickStyle(hit) {
    const fill = Number(hit?.dataset.fill), stroke = Number(hit?.dataset.stroke);
    if (fill) options.fill = structuredClone(model.fills[fill]);
    else if (stroke) {
        options.stroke = structuredClone(model.strokes[stroke].paint);
        options.thickness = model.strokes[stroke].width;
    } else return;
    renderToolOptions();
    notice(language.stylePicked);
}

function applyFill(group, id) {
    if (!id && !options.fill) return;
    if (!id) {
        const ends = new Set();
        for (const index of group.indices) for (const point of model.edges[index].slice(0, 2)) {
            const key = pointKey(point);
            if (!ends.delete(key)) ends.add(key);
        }
        if (ends.size) return;
    }
    select(group.id, id);
    commit(() => { currentFill = replaceStyle(model, group, "fills", id,
        options.fill && styleForShape(options.fill, group.bounds)); });
}

function constrainedPoint(from, to, modifier) {
    if (!modifier) return to;
    const [x, y] = from, dx = to[0] - x, dy = to[1] - y;
    if (tool === "line") {
        const angle = Math.round(Math.atan2(dy, dx) / (Math.PI / 4)) * Math.PI / 4;
        const distance = Math.hypot(dx, dy);
        return [Math.round(x + distance * Math.cos(angle)), Math.round(y + distance * Math.sin(angle))];
    }
    const size = Math.max(Math.abs(dx), Math.abs(dy));
    return [x + (dx < 0 ? -size : size), y + (dy < 0 ? -size : size)];
}

function capture(event, data) {
    gesture = { ...data, pointer: event.pointerId };
    canvas.setPointerCapture(event.pointerId);
}

function eraserCursor(at) {
    let ring = transient.querySelector(".eraser-ring");
    if (!ring) {
        ring = svg("g", {class:"eraser-ring", fill:"none"});
        for (const [stroke, width] of [["#151515",3],["white",1.3]]) {
            ring.append(svg("circle", {stroke, "stroke-width":width, "vector-effect":"non-scaling-stroke"}));
        }
        transient.replaceChildren(ring);
    }
    ring.setAttribute("transform", "translate(" + at.join(" ") + ")");
    for (const circle of ring.children) circle.setAttribute("r", eraser.diameter/2);
}

function beginErase(event, from) {
    if (eraser.selectionOnly && !selectedIds.size) return notice(language.pickToErase,true);
    // The mask is only a drag preview. Commit one vector difference on
    // release, or remove the mask without touching the model on Escape.
    const [x,y,width,height] = view;
    const mask = svg("mask", { id:"eraser-mask", maskUnits:"userSpaceOnUse", x,y,width,height });
    const path = svg("path", { stroke:"black", fill:"none", "stroke-width":eraser.diameter,
        "stroke-linecap":"round", "stroke-linejoin":"round" });
    mask.append(svg("rect",{x,y,width,height,fill:"white"}),
        svg("circle",{cx:from[0],cy:from[1],r:eraser.diameter/2,fill:"black"}),path);
    definitions.append(mask);
    const targets = eraser.mode === "all" && !eraser.selectionOnly ? [drawing] :
        [...drawing.children].filter(({dataset:d}) =>
            (!eraser.selectionOnly || selectedIds.has(+d.group)) &&
            acceptsEraser(eraser.mode, d.stroke || model.fills[d.fill]?.outlinedStroke));
    for (const node of targets) node.setAttribute("mask","url(#eraser-mask)");
    capture(event, { mode:"erase", from, points:[from], mask, path, targets, straight:event.shiftKey });
    eraserCursor(from);
}

function sampleToolPath(drag, at) {
    if (drag.straight) drag.points.length = 1;
    if (!equalPoint(at, drag.points.at(-1))) {
        if (drag.points.length >= 4096) drag.points = drag.points.filter((_, i) => i%2 === 0);
        drag.points.push(at);
    }
}

function knifePath(drag, at) {
    sampleToolPath(drag,at);
    const points=drag.points;
    if (points.length>3 && Math.hypot(at[0]-drag.from[0],at[1]-drag.from[1])<=7*scaleUnit())
        return [...points.slice(0,-1),drag.from];
    return points;
}

canvas.addEventListener("pointerleave", () => {
    if (tool === "erase" && !gesture) transient.replaceChildren();
});

canvas.addEventListener("pointerdown", event => {
    if (!model || !view || saving || gesture || event.button > 1) return;
    const from = location(event, true), raw = location(event);
    const hit = event.target.closest("[data-group]"), hitId = hit ? Number(hit.dataset.group) : undefined;
    const handle = event.target.closest(".handle");
    canvas.focus({ preventScroll: true });
    if (space || tool === "pan" || event.button === 1) {
        canvas.dataset.panning = "true";
        capture(event, { mode: "pan", x: event.clientX, y: event.clientY, startView: [...view] });
    } else if (tool==="knife") {
        if (model.version<2) return notice(language.knifeVersion,true);
        if (knifeSelection && !selectedIds.size) return notice(language.pickToErase,true);
        capture(event,{mode:"knife",from:raw,points:[raw],straight:event.shiftKey});
    } else if (tool==="lasso") {
        capture(event,{mode:"lasso",from:raw,points:[raw],subtract:event.altKey,
            existing:new Set(event.shiftKey || event.altKey?selectedIds:[])});
    } else if (tool === "variableWidth") beginWidth(event, handle, hit, raw);
    else if (tool === "bend") {
        const group = groups.find(group => group.id === hitId);
        const near = group && closestEdge(model.edges, group.indices, raw, 9 * scaleUnit());
        if (near) {
            select(hitId, Number(hit?.dataset.fill), Number(hit?.dataset.stroke));
            const edge = model.edges[near.index];
            const matching = group.indices.filter(index => {
                const candidate = model.edges[index];
                return (equalPoint(candidate[0], edge[0]) && equalPoint(candidate[1], edge[1]) ||
                    equalPoint(candidate[0], edge[1]) && equalPoint(candidate[1], edge[0])) &&
                    (candidate[2] === edge[2] || equalPoint(candidate[2], edge[2]));
            });
            capture(event, { mode: "bend", from, ...near, matching });
        }
    }
    else if (tool === "eyedropper") pickStyle(hit);
    else if (tool === "erase") {
        if (!event.altKey) beginErase(event,raw);
        else if (hit && (!eraser.selectionOnly || selectedIds.has(hitId))) removeSelection(new Set([hitId]));
    } else if (tool === "bucket") {
        if (hit) applyFill(groups.find(group => group.id === hitId), Number(hit.dataset.fill) || 0);
    } else if (tool === "split") {
        if (hit) select(hitId, Number(hit.dataset.fill), Number(hit.dataset.stroke));
        insertNode(findGroup(), raw);
    } else if (tool === "pen") {
        const close = anchors.length >= 2 && Math.hypot(raw[0] - anchors[0].point[0], raw[1] - anchors[0].point[1]) <= 9 * scaleUnit();
        if (close) { finishPen(true); return; }
        capture(event, { mode: "pen", from });
    } else if (tool === "pencil" || tool === "brush") capture(event, { mode: tool, from, points: [from] });
    else if (drawnTools.has(tool)) capture(event, { mode: "draw", from });
    else if (tool === "gradient") {
        if (handle?.dataset.gradient && findGroup()) {
            capture(event, { mode: "gradient", from, handle: handle.dataset.gradient, group: findGroup(),
                index: currentFill, paint: model.fills[currentFill] });
        } else {
            inspectorTab = "appearance";
            select(hitId, Number(hit?.dataset.fill) || undefined, Number(hit?.dataset.stroke) || undefined);
        }
    } else if (tool === "nodes") {
        if (handle && findGroup()) {
            const node=handle.dataset.node;
            if (node) {
                if (event.shiftKey && pickedNodes.delete(node)) {drawSelection();renderToolOptions();return;}
                if (!event.shiftKey && !pickedNodes.has(node)) pickedNodes.clear();
                pickedNodes.add(node);
                drawSelection();
                renderToolOptions();
            }
            capture(event, { mode: "node", from, group: findGroup(), node: handle.dataset.node,
                curve: handle.dataset.curve === undefined ? undefined : Number(handle.dataset.curve) });
        } else select(hitId, Number(hit?.dataset.fill) || undefined, Number(hit?.dataset.stroke) || undefined);
    } else if (handle?.hasAttribute("data-pivot")) {
        capture(event,{mode:"pivot",from,previous:pivot});
    } else if (handle && selectedIds.size) {
        const edge=handle.dataset.edge?.split(",").map(Number);
        capture(event, { mode: handle.hasAttribute("data-rotate") ? "rotate" : "resize", from,
            bounds: selectionBounds(), edge, skew:event.ctrlKey && edge?.includes(0) });
    } else if (hit) {
        if (event.shiftKey || !selectedIds.has(hitId))
            select(hitId, Number(hit.dataset.fill) || undefined, Number(hit.dataset.stroke) || undefined, event.shiftKey);
        else if (selectedIds.size === 1) select(hitId, Number(hit.dataset.fill) || undefined, Number(hit.dataset.stroke) || undefined);
        if (selectedIds.has(hitId)) capture(event, { mode: "move", from });
    } else {
        const existing = event.shiftKey ? new Set(selectedIds) : new Set();
        if (!event.shiftKey) select(undefined);
        capture(event, { mode: "marquee", from: raw, existing });
    }
});

const rectangleBounds = (from, to) => [Math.min(from[0], to[0]), Math.min(from[1], to[1]), Math.max(from[0], to[0]), Math.max(from[1], to[1])];

canvas.addEventListener("pointermove", event => {
    if (!model || !view) return;
    const at = location(event, tool !== "erase" && tool !== "knife");
    $("cursor").textContent = `X ${inPixels(at[0])}  Y ${inPixels(at[1])}`;
    if (!gesture) {
        if (tool === "erase") eraserCursor(at);
        if (tool === "pen" && anchors.length) previewPen([...anchors, { point: at }]);
        if (tool === "variableWidth") {
            const node = event.target.closest("[data-run]");
            const run = runs.get(Number(node?.dataset.run));
            const path = run && pathFor(run);
            if (path) {
                const near = nearestStrokePoint(path, location(event));
                widthHover = { run: run.start, at: near.at };
                drawSelection();
            } else if (widthHover) {
                widthHover = undefined;
                drawSelection();
            }
        }
        return;
    }
    const drag = gesture;
    if (drag.pointer !== event.pointerId) return;
    switch (drag.mode) {
    case "knife": {
        const points=knifePath(drag,at);
        const closed=points.length>3 && equalPoint(points[0],points.at(-1));
        transient.replaceChildren(svg("path",{d:"M"+points.join("L"),class:"preview",fill:closed?"#ff9a4238":"none",
            "stroke-width":2,"stroke-dasharray":"5 3","vector-effect":"non-scaling-stroke"}),
            svg("circle",{cx:drag.from[0],cy:drag.from[1],r:scaleUnit()*5,class:"guide-handle"}));
        break;
    }
    case "erase":
        sampleToolPath(drag,at);
        eraserCursor(at);
        drag.path.setAttribute("d","M"+drag.points.join("L"));
        break;
    case "pivot":
        pivot=at;
        drawSelection();
        break;
    case "lasso": {
        const point=location(event),prev=drag.points.at(-1);
        if (Math.hypot(point[0]-prev[0],point[1]-prev[1])<scaleUnit()*2) break;
        if (drag.points.length>=2048) drag.points=drag.points.filter((_,i)=>!(i%2));
        drag.points.push(point);
        transient.replaceChildren(svg("polygon",{points:drag.points.join(" "),class:"preview",fill:"#ff9a4226",
            "fill-rule":"evenodd","stroke-dasharray":"4 3","vector-effect":"non-scaling-stroke"}));
        break;
    }
    case "width":
        previewWidth(drag, location(event), event.altKey);
        break;
    case "bend":
        previewLines([bendEdge(model.edges[drag.index], drag.t, at.map((v, axis) => v - drag.from[axis]))]);
        break;
    case "pan": {
        const [x, y, width, height] = drag.startView;
        const scale = width / canvas.clientWidth;
        setView([x - (event.clientX - drag.x) * scale, y - (event.clientY - drag.y) * scale, width, height]);
        break;
    }
    case "move": case "rotate": case "resize":
        previewTransform(transformGesture(drag, at, event.shiftKey));
        break;
    case "node":
        drag.to = at;
        if (!drag.raf) drag.raf = requestAnimationFrame(() => {
            drag.raf = 0;
            previewNode(drag, drag.to);
        });
        break;
    case "gradient": {
        const matrix = gradientGesture(drag, at, event.shiftKey), [a, b, , , x, y] = matrix, length = fillAxisLength(drag.paint);
        const definition = $("fill-" + drag.index);
        if (definition) definition.setAttribute(drag.paint.type >= 0x40 ? "patternTransform" : "gradientTransform", `matrix(${matrix.join(" ")})`);
        previewLines([[[x, y], [x + a * length, y + b * length], null]]);
        break;
    }
    case "pen":
        previewPen([...anchors, { point: drag.from, handle: equalPoint(at, drag.from) ? undefined : at }]);
        break;
    case "pencil": case "brush": {
        const previous = drag.points.at(-1);
        if (drag.points.length < 4096 && Math.hypot(at[0] - previous[0], at[1] - previous[1]) >= scaleUnit() * 2)
            drag.points.push(at);
        if (drag.mode === "brush") {
            const d = "M" + drag.points.map(point => point.join(" ")).join("L");
            transient.replaceChildren(svg("path", { d, fill: "none", stroke: rgba(options.stroke.stops[0]?.color ?? options.stroke.color),
                "stroke-width": options.brushSize, "stroke-linecap": "round", "stroke-linejoin": "round" }));
        } else previewLines(drag.points.slice(1).map((point, index) => [drag.points[index], point, null]));
        break;
    }
    case "marquee": {
        const [x, y, right, bottom] = rectangleBounds(drag.from, location(event));
        transient.replaceChildren(svg("rect", { class: "preview", x, y, width: right - x, height: bottom - y,
            fill: "#ff9a4228", "stroke-dasharray": "4 3", "vector-effect": "non-scaling-stroke" }));
        break;
    }
    case "draw":
        previewLines(primitive(tool, drag.from, constrainedPoint(drag.from, at, event.shiftKey), options), tool !== "line");
        break;
    }
});

function cancelGesture() {
    const previous = gesture;
    gesture = undefined;
    transient.replaceChildren();
    delete canvas.dataset.panning;
    if (!previous) return;
    if (previous.mode === "erase") {
        for (const node of previous.targets) node.removeAttribute("mask");
        previous.mask.remove();
    }
    if (previous.mode === "node") {
        cancelAnimationFrame(previous.raf);
        for (const [node, path] of previous.originals ?? []) node.setAttribute("d", path);
    }
    if (previous.mode==="pivot") {pivot=previous.previous;drawSelection();}
    if (["move", "rotate", "resize"].includes(previous.mode)) {
        drawing.querySelectorAll("[data-group][transform]").forEach(item => item.removeAttribute("transform"));
        selection.removeAttribute("transform");
    } else if (previous.mode === "width") {
        drawing.querySelector(`[data-run="${previous.run.start}"]`)?.style.removeProperty("visibility");
        drawSelection();
    } else if (previous.mode === "gradient") {
        const definition = $("fill-" + previous.index);
        definition?.setAttribute(previous.paint.type >= 0x40 ? "patternTransform" : "gradientTransform",
            `matrix(${previous.paint.matrix.join(" ")})`);
    }
}

canvas.addEventListener("pointerup", event => {
    if (!gesture || gesture.pointer !== event.pointerId) return;
    const drag = gesture, at = location(event, true);
    cancelGesture();
    if (drag.mode === "knife") {
        const points=knifePath(drag,location(event));
        editRegions(()=>cutShapes(model,knifeSelection ? selectedGroups() : groups,points,
            Math.max(.5,scaleUnit()*.6)),language.knifeMiss);
        return;
    }
    if (drag.mode === "erase") {
        const end = location(event);
        sampleToolPath(drag,end);
        editRegions(() => eraseShapes(model, groups, selectedIds, drag.points, eraser), null);
        eraserCursor(end);
        return;
    }
    if (drag.mode==="pivot") {
        pivot=at;
        drawSelection();
        renderToolOptions();
        return;
    }
    if (drag.mode==="lasso") {
        const inside=lassoTest([...drag.points,location(event)]);
        for (const group of groups) {
            if (!group.indices.some(i=>inside(model.edges[i][0]) || inside(model.edges[i][1]))) continue;
            if (drag.subtract) drag.existing.delete(group.id);
            else drag.existing.add(group.id);
        }
        selectedIds=drag.existing;
        selected=[...selectedIds].at(-1);
        currentFill=currentStroke=pivot=undefined;
        pickedNodes.clear();
        renderSelection();
        return;
    }
    if (drag.mode === "width") {
        const sample = updateWidthGesture(drag, location(event), event.altKey);
        widthPoint = sample.at;
        const profile = updateWidthPoint(drag.original, sample, drag.at);
        if (!drag.original.some(point => point.at === sample.at && point.left === sample.left && point.right === sample.right))
            setWidthProfile(drag.run, profile);
        else renderToolOptions();
        return;
    }
    if (drag.mode === "pen") {
        const length = Math.hypot(at[0] - drag.from[0], at[1] - drag.from[1]);
        if (!equalPoint(anchors.at(-1)?.point, drag.from) || length > 2 * scaleUnit())
            anchors.push({ point: drag.from, handle: length > 2 * scaleUnit() ? at : undefined });
        previewPen(anchors);
        return;
    }
    if (drag.mode === "marquee") {
        const [x, y, right, bottom] = rectangleBounds(drag.from, location(event));
        if (right - x < scaleUnit() * 3 || bottom - y < scaleUnit() * 3) return;
        for (const item of groups)
            if (item.bounds[0] >= x && item.bounds[1] >= y && item.bounds[2] <= right && item.bounds[3] <= bottom)
                drag.existing.add(item.id);
        selectedIds = drag.existing;
        selected = [...selectedIds].at(-1);
        currentFill = currentStroke = undefined;
        renderSelection();
        return;
    }
    if (drag.mode === "pencil" || drag.mode === "brush") {
        if (!equalPoint(at, drag.points.at(-1))) drag.points.push(at);
        addShape(pencilEdges(drag.points, Math.max(1, scaleUnit() * 1.2)), true, drag.mode === "brush");
        return;
    }
    if (drag.mode === "pan" || equalPoint(at, drag.from)) return;
    if (["move", "rotate", "resize"].includes(drag.mode))
        transformSelection(transformGesture(drag, at, event.shiftKey));
    else if (drag.mode === "bend") {
        const control = bendEdge(model.edges[drag.index], drag.t, at.map((v, axis) => v - drag.from[axis]))[2];
        commit(() => drag.matching.forEach(index => { model.edges[index][2] = control; }));
    }
    else if (drag.mode === "node") {
        if (drag.node) return moveNodes(drag.group,at.map((v,i)=>v-drag.from[i]));
        const updated = draftNode(drag.group, drag, at);
        commit(() => drag.group.indices.forEach((index, offset) => model.edges[index].splice(0, 3, ...updated[offset].slice(0, 3))));
    } else if (drag.mode === "gradient") {
        const matrix = gradientGesture(drag, at, event.shiftKey);
        commit(() => { currentFill = replaceStyle(model, drag.group, "fills", drag.index, { ...drag.paint, matrix }); });
    } else {
        const end = constrainedPoint(drag.from, at, event.shiftKey);
        if (tool === "line" || (end[0] !== drag.from[0] && end[1] !== drag.from[1]))
            addShape(primitive(tool, drag.from, end, options), tool === "line");
    }
});
canvas.addEventListener("pointercancel", cancelGesture);
canvas.addEventListener("lostpointercapture", event => { if (gesture?.pointer === event.pointerId) cancelGesture(); });
canvas.addEventListener("dblclick", event => {
    if (saving) return;
    if (tool === "nodes" && !event.target.closest(".handle")) insertNode(findGroup(), location(event));
    else if (tool === "pen") finishPen(false);
});
canvas.addEventListener("wheel", event => {
    if (!view || gesture) return;
    event.preventDefault();
    zoom(Math.exp(Math.max(-240, Math.min(240, event.deltaY)) * .0018), location(event));
}, { passive: false });

function removeSelection(ids = selectedIds) {
    if (!ids.size) return;
    const removed = new Set(groups.filter(group => ids.has(group.id)).flatMap(group => group.indices));
    if (!removed.size) return;
    commit(() => {
        model.edges = model.edges.filter((_, i) => !removed.has(i));
        selected = undefined;
        selectedIds.clear();
    });
}

function save() {
    if (!model || saving || !revision) return;
    const exported = bakeWidthProfiles(model);
    if (!exported || exported.edges.length > 60000 || exported.fills.length > 65536) {
        notice(language.limitReached, true);
        return;
    }
    saving = true;
    updateActions();
    bridge?.postMessage({ action: "save", ...exported });
}

function close() {
    if (saving || document.querySelector("dialog[open]")) return;
    if (!revision) {
        bridge?.postMessage({ action: "close" });
        return;
    }
    const dialog = html("dialog");
    dialog.append(html("p", language.discard));
    const keep = html("button", language.keep), discard = html("button", language.discardAction);
    keep.onclick = () => dialog.close();
    discard.onclick = () => bridge?.postMessage({ action: "close" });
    dialog.append(keep, discard);
    document.body.append(dialog);
    dialog.addEventListener("close", () => dialog.remove(), { once: true });
    dialog.showModal();
}

function localize() {
    const toolbar = $("tools");
    toolbar.replaceChildren(...tools.map(([name, set]) => {
        const section = html("section", "", "toolset");
        section.append(html("h2", language[name]));
        for (const [value, key] of Object.entries(set)) {
            const button = html("button");
            button.type = "button";
            button.dataset.tool = value;
            button.title = language[value] + " (" + key + ")";
            button.setAttribute("aria-label", button.title);
            button.setAttribute("aria-keyshortcuts", key);
            button.append(icon(value), html("kbd", key));
            button.onclick = () => switchTool(value);
            section.append(button);
        }
        return section;
    }));
    document.querySelectorAll("[data-label]").forEach(element => { element.textContent = language[element.dataset.label]; });
    document.querySelectorAll("[data-hint]").forEach(element => {
        element.title = language[element.dataset.hint];
        element.setAttribute("aria-label", element.title);
    });
    document.querySelectorAll("[data-role-label]").forEach(element => element.setAttribute("aria-label", language[element.dataset.roleLabel]));
}

document.querySelectorAll("[data-icon]").forEach(button => button.prepend(icon(button.dataset.icon)));
document.querySelectorAll("[data-panel]").forEach(button => {
    button.onclick = () => { if (model) { inspectorTab = button.dataset.panel; properties(); } };
});
$("fit").onclick = () => fit();
$("fit-selection").onclick = () => fit(true);
$("actual").onclick = () => { if (view) zoom(20 / scaleUnit()); };
$("zoom-in").onclick = () => zoom(.8);
$("zoom-out").onclick = () => zoom(1.25);
$("save").onclick = save;
$("close").onclick = close;
$("undo").onclick = () => changeHistory(undo, redo);
$("redo").onclick = () => changeHistory(redo, undo);
$("grid-toggle").onclick = () => { showGrid = !showGrid; setToggle($("grid-toggle"), showGrid); drawGrid(); renderToolOptions(); };
$("snap-toggle").onclick = () => { snap = !snap; setToggle($("snap-toggle"), snap); renderToolOptions(); };
$("outline-toggle").onclick = () => setToggle($("outline-toggle"), canvas.toggleAttribute("data-outline"));
$("inspect").onclick = () => {
    const panel = $("inspector");
    panel.hidden = !panel.hidden;
    document.querySelector("main").dataset.inspector = panel.hidden ? "off" : "on";
    setToggle($("inspect"), !panel.hidden);
};
window.addEventListener("keydown", event => {
    if (!model || saving || document.querySelector("dialog[open]")) return;
    const key = event.key.toLowerCase(), command = event.ctrlKey || event.metaKey;
    if (gesture && key !== "escape") return;
    if (command && key === "s") { event.preventDefault(); save(); return; }
    if (event.target.matches("input, select, textarea")) return;
    if (!command && key === "m" && drawnTools.has(tool)) {
        event.preventDefault();
        if (!event.repeat) toggleDrawing();
        return;
    }
    if (!command && tool === "erase" && (key === "[" || key === "]")) {
        event.preventDefault();
        eraser.diameter = Math.max(20, Math.min(10240, eraser.diameter + (key === "[" ? -20 : 20)));
        for (const circle of transient.querySelectorAll(".eraser-ring circle")) circle.setAttribute("r", eraser.diameter/2);
        renderToolOptions();
        return;
    }
    if (command) {
        const actions = {
            z: () => event.shiftKey ? changeHistory(redo, undo) : changeHistory(undo, redo), y: () => changeHistory(redo, undo),
            c: copySelection, v: pasteSelection, d: duplicateSelection, x: () => { copySelection(); removeSelection(); },
            a: () => {
                pivot=undefined;
                pickedNodes.clear();
                selectedIds = new Set(groups.map(group => group.id));
                selected = groups.at(-1)?.id;
                renderSelection();
            },
        };
        if (Object.hasOwn(actions, key)) { event.preventDefault(); actions[key](); }
        return;
    }
    if (key === " " && !event.target.matches("button")) { event.preventDefault(); space = true; }
    else if (key === "escape") {
        const active = Boolean(gesture || anchors.length);
        cancelGesture();
        anchors = [];
        if (!active && pickedNodes.size) {pickedNodes.clear();drawSelection();renderToolOptions();}
        else if (!active) select(undefined);
    } else if (key === "delete" || key === "backspace") {
        event.preventDefault();
        if (tool === "variableWidth") removeWidthPoint();
        else if (tool==="nodes" && pickedNodes.size) deleteNode();
        else removeSelection();
    }
    else if (key === "enter" && tool === "pen" && anchors.length) { event.preventDefault(); finishPen(false); }
    else if (["arrowleft", "arrowright", "arrowup", "arrowdown"].includes(key) && selectedIds.size) {
        event.preventDefault();
        const step = (snap ? options.grid : 20) * (event.shiftKey ? 10 : 1);
        const delta=[key === "arrowleft" ? -step : key === "arrowright" ? step : 0,
            key === "arrowup" ? -step : key === "arrowdown" ? step : 0];
        if (tool==="nodes" && pickedNodes.size && findGroup()) moveNodes(findGroup(),delta);
        else translateSelection(...delta);
    } else if (Object.hasOwn(shortcuts, key) && !event.altKey) switchTool(shortcuts[key]);
});
window.addEventListener("keyup", event => { if (event.key === " ") space = false; });
window.addEventListener("blur", () => { space = false; cancelGesture(); });

localize();
switchTool("select");
let previousCanvasWidth = 0;
new ResizeObserver(() => {
    const width = canvas.clientWidth, height = canvas.clientHeight;
    if (!model || width < 2 || height < 2) return;
    if (!view || !previousCanvasWidth) fit();
    else {
        const unit = view[2] / previousCanvasWidth;
        const [x, y] = [view[0] + view[2] / 2, view[1] + view[3] / 2];
        setView([x - unit * width / 2, y - unit * height / 2, unit * width, unit * height]);
    }
    previousCanvasWidth = width;
}).observe(canvas);
bridge?.addEventListener("message", ({ data }) => {
    if (data.action === "theme") {
        document.documentElement.dataset.theme = data.value;
    } else if (data.action === "open") {
        language = locale[data.locale] ?? locale.en;
        document.documentElement.lang = data.locale;
        $("title").textContent = data.title;
        $("format").textContent = "DefineShape " + data.version;
        localize();
        const { fills, strokes, edges, version, flags, bounds } = data;
        model = { fills, strokes, edges, version, flags, bounds };
        textures = data.textures;
        render();
        switchTool("select");
        requestAnimationFrame(() => { fit(); previousCanvasWidth = canvas.clientWidth; });
    } else if (data.action === "state") {
        saving = data.saving;
        updateActions();
        notice(data.message, data.error);
    } else if (data.action === "request-close") close();
});
bridge?.postMessage({ action: "ready" });
