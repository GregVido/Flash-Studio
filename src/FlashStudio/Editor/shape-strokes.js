import { equalPoint } from "./shape-geometry.js";

const mix = ([x, y], [a, b], t) => [x + (a - x) * t, y + (b - y) * t];
const distance = ([x, y], [a, b]) => Math.hypot(a - x, b - y);
const unit = (x, y) => { const length = Math.hypot(x, y) || 1; return [x / length, y / length]; };
const ease = t => t * t * (3 - 2 * t);
const maxSamples = 12000;

// SWF stores a constant width per stroke. Edit a profile on its centerline,
// then write the two sides as ordinary SWF fill contours.
export function strokeRuns(model, indices) {
    const runs = [];
    let active;
    for (const index of indices) {
        const edge = model.edges[index], style = edge[5];
        if (!style) continue;
        if (!active || active.style !== style || active.layer !== edge[6] || !equalPoint(active.end, edge[0])) {
            active = { start: index, style, layer: edge[6], indices: [] };
            runs.push(active);
        }
        active.indices.push(index);
        active.end = edge[1];
    }
    return runs;
}

function flatten(points, from, to, control, depth = 0) {
    if (points.length > maxSamples) return;
    if (!control || depth >= 7 || distance(control, mix(from, to, .5)) <= 2) {
        if (!equalPoint(points.at(-1), to)) points.push(to);
        return;
    }
    const a = mix(from, control, .5), b = mix(control, to, .5), middle = mix(a, b, .5);
    flatten(points, from, middle, a, depth + 1);
    flatten(points, middle, to, b, depth + 1);
}

export function measureStroke(model, run) {
    const points = [model.edges[run.start][0]];
    for (const index of run.indices) {
        flatten(points, ...model.edges[index].slice(0, 3));
        if (points.length > maxSamples) return null;
    }
    if (points.length < 2) return null;
    const lengths = [0];
    for (let i = 1; i < points.length; i++) lengths.push(lengths.at(-1) + distance(points[i - 1], points[i]));
    const total = lengths.at(-1);
    const closed = !(model.strokes[run.style].flags & 4) && equalPoint(points[0], points.at(-1));
    return { points, lengths, total, closed };
}

export function strokePoint(path, at) {
    const length = Math.max(0, Math.min(1, at)) * path.total;
    let low = 1, high = path.lengths.length - 1;
    while (low < high) {
        const mid = (low + high) >>> 1;
        if (path.lengths[mid] < length) low = mid + 1;
        else high = mid;
    }
    const from = path.points[low - 1], to = path.points[low];
    const fraction = (length - path.lengths[low - 1]) / (path.lengths[low] - path.lengths[low - 1]);
    return { point: mix(from, to, fraction), normal: unit(from[1] - to[1], to[0] - from[0]) };
}

export function nearestStrokePoint(path, [x, y]) {
    let best = Infinity, at = 0;
    for (let i = 1; i < path.points.length; i++) {
        const [px, py] = path.points[i - 1], [qx, qy] = path.points[i];
        const dx = qx - px, dy = qy - py;
        const fraction = Math.max(0, Math.min(1, ((x - px) * dx + (y - py) * dy) / (dx * dx + dy * dy)));
        const squared = (px + dx * fraction - x) ** 2 + (py + dy * fraction - y) ** 2;
        if (squared < best) {
            best = squared;
            at = (path.lengths[i - 1] + fraction * (path.lengths[i] - path.lengths[i - 1])) / path.total;
        }
    }
    return { at, distance: Math.sqrt(best) };
}

export function widthAt(profile, at, width, closed) {
    const half = Math.max(1, width) / 2;
    const seam = closed ? (profile[0]?.at === 0 ? profile[0] : profile.at(-1)?.at === 1 ? profile.at(-1) : null) : null;
    let previous = { at: 0, left: seam?.left ?? half, right: seam?.right ?? half };
    for (const next of profile) {
        if (at < next.at) {
            const t = ease((at - previous.at) / (next.at - previous.at));
            return { left: previous.left + (next.left - previous.left) * t,
                right: previous.right + (next.right - previous.right) * t };
        }
        previous = next;
    }
    if (at <= previous.at) return previous;
    const t = ease((at - previous.at) / (1 - previous.at));
    return { left: previous.left + ((seam?.left ?? half) - previous.left) * t,
        right: previous.right + ((seam?.right ?? half) - previous.right) * t };
}

export function updateWidthPoint(profile, sample, previousAt) {
    return [...profile.filter(point => Math.abs(point.at - (previousAt ?? sample.at)) > 1e-5 &&
        Math.abs(point.at - sample.at) > 1e-5), sample].sort((a, b) => a.at - b.at);
}

function vertexNormals(path, index, style, side) {
    const last = path.points.length - 1, point = path.points[index];
    const previous = path.points[index - 1] ?? (path.closed ? path.points[last - 1] : point);
    const next = path.points[index + 1] ?? (path.closed ? path.points[1] : point);
    const n0 = unit(side * (previous[1] - point[1]), side * (point[0] - previous[0]));
    const n1 = unit(side * (point[1] - next[1]), side * (next[0] - point[0]));
    if (!path.closed && (index === 0 || index === last)) return [index === 0 ? n1 : n0];
    const dot = n0[0] * n1[0] + n0[1] * n1[1];
    const cross = n0[0] * n1[1] - n0[1] * n1[0];
    const average = unit(n0[0] + n1[0], n0[1] + n1[1]);
    const miter = 1 / Math.max(.001, n0[0] * average[0] + n0[1] * average[1]);
    const outer = cross * side < 0;
    const join = (style.flags >> 12) & 3;
    if (outer && (join === 1 || (join === 2 && miter > style.miter / 256))) return [n0, n1];
    if (outer && join === 0 && dot < .98) {
        const angle = Math.atan2(n0[1], n0[0]), turn = Math.atan2(cross, dot);
        const steps = Math.ceil(Math.abs(turn) * 4);
        return Array.from({ length: steps + 1 }, (_, step) => {
            const theta = angle + turn * step / steps;
            return [Math.cos(theta), Math.sin(theta)];
        });
    }
    return [average.some(Boolean) ? average.map(value => value * Math.min(miter, outer && join === 2 ? 255 : 3)) : n1];
}

export function strokeOutline(path, style, profile) {
    const samples = path.lengths.map((length, index) => ({ at: length / path.total, index }));
    for (const { at } of profile) samples.push({ at, index: -1 });
    const stations = [...new Set([0, ...profile.map(point => point.at), 1])];
    for (let i = 1; i < stations.length; i++) {
        const start = stations[i - 1], end = stations[i];
        const a = widthAt(profile, start, style.width, path.closed), b = widthAt(profile, end, style.width, path.closed);
        const change = Math.max(Math.abs(a.left - b.left), Math.abs(a.right - b.right));
        const segments = Math.min(20, Math.ceil(Math.sqrt(change)));
        for (let j = 1; j < segments; j++) samples.push({ at: start + (end - start) * j / segments, index: -1 });
    }
    samples.sort((a, b) => a.at - b.at);
    const left = [], right = [];
    let previous = -1;
    for (const { at, index } of samples) {
        if (path.closed && at === 1) continue;
        if (Math.abs(previous - at) < 1e-7) continue;
        previous = at;
        const { point, normal } = index < 0 ? strokePoint(path, at) : { point: path.points[index] };
        const width = widthAt(profile, at, style.width, path.closed);
        const offset = ([x, y], extent) => [point[0] + x * extent, point[1] + y * extent];
        for (const n of index < 0 ? [normal] : vertexNormals(path, index, style, 1)) left.push(offset(n, width.left));
        for (const n of index < 0 ? [normal.map(value => -value)] : vertexNormals(path, index, style, -1)) right.push(offset(n, width.right));
    }
    if (path.closed) return [left, right.reverse()];

    const cap = (at, a, b, kind) => {
        if (kind === 1) return [];
        const { normal: [nx, ny] } = strokePoint(path, at);
        const dx = ny * (at ? 1 : -1), dy = -nx * (at ? 1 : -1);
        const [x, y] = mix(a, b, .5), radius = distance(a, b) / 2;
        if (kind === 2) return [a, b].map(([x, y]) => [x + dx * radius, y + dy * radius]);
        return Array.from({ length: 7 }, (_, index) => {
            const angle = Math.PI * (index + 1) / 8;
            return [x + (a[0] - x) * Math.cos(angle) + dx * radius * Math.sin(angle),
                y + (a[1] - y) * Math.cos(angle) + dy * radius * Math.sin(angle)];
        });
    };
    const end = cap(1, left.at(-1), right.at(-1), style.flags & 3);
    const start = cap(0, right[0], left[0], (style.flags >> 14) & 3);
    return [[...left, ...end, ...right.reverse(), ...start]];
}

export const outlinePath = contours => contours.map(points => points.length ?
    "M" + points.map(point => point.join(" ")).join("L") + "Z" : "").join("");

export function outlineEdges(contours, fill, layer) {
    const edges = [];
    for (const contour of contours) {
        const points = contour.map(point => point.map(Math.round));
        if (points.length < 3) continue;
        for (let i = 0; i < points.length; i++) {
            const next = points[(i + 1) % points.length];
            if (!equalPoint(points[i], next)) edges.push([points[i], next, null, 0, fill, 0, layer]);
        }
    }
    return edges;
}

export function bakeWidthProfiles(model) {
    if (!model.strokes.some(style => style?.profile?.length)) return model;
    const fills = [...model.fills], outlines = [], replaced = new Set();
    const runs = strokeRuns(model, model.edges.keys());
    for (const run of runs) {
        const style = model.strokes[run.style], profile = style.profile;
        if (!profile?.length) continue;
        const path = measureStroke(model, run);
        if (!path) return null;
        const edges = outlineEdges(strokeOutline(path, style, profile), fills.length, run.layer);
        if (!edges.length) continue;
        if (outlines.length + edges.length > 60000) return null;
        fills.push(style.paint);
        for (const index of run.indices) replaced.add(index);
        for (const edge of edges) outlines.push(edge);
    }
    const edges = model.edges.flatMap((edge, index) => {
        if (!replaced.has(index)) return [edge];
        if (edge[3] === edge[4]) return [];
        const copy = [...edge];
        copy[5] = 0;
        return [copy];
    });
    return { ...model, fills, edges: edges.concat(outlines).sort((a, b) => a[6] - b[6]) };
}
