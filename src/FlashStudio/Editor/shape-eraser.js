import C from "./vendor/clipper.js";
import { bounds, paintEdges } from "./shape-geometry.js";
import { measureStroke, strokeOutline, strokeRuns } from "./shape-strokes.js";
import { Regions, clipPaths, sharedArea, subtractArea } from "./shape-regions.js";

const point = ([x,y]) => ({ X:Math.round(x), Y:Math.round(y) });

function sweep(points, radius) {
    // Offset an open polyline, including both caps. This also handles a tap,
    // a closed gesture with a hole, and overlapping/backtracking segments.
    const brush = new C.ClipperOffset(2, .6), paths = [];
    brush.AddPath(points.map(point), C.JoinType.jtRound, C.EndType.etOpenRound);
    brush.Execute(paths, radius);
    return paths;
}

function ink(model, run) {
    const path = measureStroke(model, run);
    if (!path) throw new RangeError();
    const style = model.strokes[run.style];
    // Clip the actual footprint, not the centreline. A narrow brush can
    // remove just one side of a thick or asymmetrical stroke.
    const contours = strokeOutline(path, style, style.profile ?? []);
    return clipPaths(contours.map(c => c.map(point)), [], C.ClipType.ctUnion, C.PolyFillType.pftEvenOdd);
}

export function acceptsEraser(mode, stroke) {
    return mode === "all" || mode === (stroke ? "strokes" : "fills");
}

export function eraseShapes(model, groups, selected, points, { diameter, mode, selectionOnly }) {
    if (!points.length || !(diameter > 0) || (selectionOnly && !selected.size)) return;
    let left = Infinity, top = Infinity, right = -Infinity, bottom = -Infinity;
    for (const [x,y] of points) {
        left = Math.min(left,x); top = Math.min(top,y);
        right = Math.max(right,x); bottom = Math.max(bottom,y);
    }
    const radius = diameter/2;
    const touches = ([x,y,r,b], pad = 0) => x <= right+radius+pad && y <= bottom+radius+pad &&
        r >= left-radius-pad && b >= top-radius-pad;
    const cut = sweep(points, radius);
    if (!cut.length) return;
    const fills = model.fills.slice(), selection = new Set(), edges = [];
    // Rebuild only affected paint channels. In SWF the same edge may carry
    // two different fills and a line, any of which can survive the gesture.
    const changes = new Map(), insertions = new Map();
    for (const group of groups) {
        const keep = selected.has(group.id);
        if (keep) for (const i of group.indices) selection.add(model.edges[i]);
        if (selectionOnly && !keep) continue;
        const regions = new Regions(), removed = new Set(), lines = new Set();
        const added = [];
        const append = (paths, fill) => {
            for (const edge of regions.edges(paths, fill, group.layer)) {
                if (added.length >= 60000) throw new RangeError();
                added.push(edge);
                if (keep) selection.add(edge);
            }
        };
        if (touches(group.bounds)) {
            for (const [fill, parts] of paintEdges(model,group).fills) {
                if (!acceptsEraser(mode, fills[fill].outlinedStroke) || !touches(bounds(parts))) continue;
                const shape = regions.fill(parts, model.flags);
                if (!sharedArea(shape, cut).length) continue;
                removed.add(fill);
                append(subtractArea(shape, cut), fill);
            }
        }
        if (acceptsEraser(mode, true)) {
            for (const run of strokeRuns(model,group.indices)) {
                const style = model.strokes[run.style];
                let extent = Math.max(1,style.width)/2;
                for (const p of style.profile ?? []) extent = Math.max(extent,p.left,p.right);
                const pad = extent * Math.max(3, style.miter/256);
                if (!touches(group.bounds,pad) || !touches(bounds(run.indices.map(i=>model.edges[i])),pad)) continue;
                const shape = ink(model,run);
                if (!sharedArea(shape,cut).length) continue;
                for (const i of run.indices) lines.add(i);
                const rest = subtractArea(shape,cut);
                if (rest.length) append(rest, fills.push({ ...style.paint, outlinedStroke:true })-1);
            }
        }
        if (!removed.size && !lines.size) continue;
        for (const i of group.indices) {
            const edge = model.edges[i];
            if (!lines.has(i) && !removed.has(edge[3]) && !removed.has(edge[4])) continue;
            const next = edge.slice();
            if (lines.has(i)) next[5] = 0;
            if (removed.has(next[3])) next[3] = 0;
            if (removed.has(next[4])) next[4] = 0;
            const survives = next[5] || next[3] !== next[4];
            changes.set(i, survives ? next : null);
            selection.delete(edge);
            if (keep && survives) selection.add(next);
        }
        insertions.set(group.indices.at(-1), added);
    }
    if (!changes.size) return;
    for (let i=0; i<model.edges.length; i++) {
        const edge = changes.get(i);
        if (edge !== null) edges.push(edge ?? model.edges[i]);
        if (insertions.has(i)) for (const next of insertions.get(i)) edges.push(next);
    }
    return { edges, fills, selection };
}
