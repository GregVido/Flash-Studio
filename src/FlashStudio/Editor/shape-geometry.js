export const pointKey = ([x, y]) => x + "," + y;
export const equalPoint = (a, b) => a && b && a[0] === b[0] && a[1] === b[1];
const lerp = (a, b, t) => a.map((value, axis) => value + (b[axis] - value) * t);
const round = point => point.map(Math.round);

function quadratic(from, to, control, t) {
    return control ? lerp(lerp(from, control, t), lerp(control, to, t), t) : lerp(from, to, t);
}

export function bounds(edges) {
    let left = Infinity, top = Infinity, right = -Infinity, bottom = -Infinity;
    const include = ([x, y]) => {
        left = Math.min(left, x); top = Math.min(top, y);
        right = Math.max(right, x); bottom = Math.max(bottom, y);
    };
    for (const [from, to, control] of edges) {
        include(from);
        include(to);
        if (control) for (let axis = 0; axis < 2; axis++) {
            const slope = from[axis] - control[axis];
            const time = slope / (slope + to[axis] - control[axis]);
            if (time > 0 && time < 1) include(quadratic(from, to, control, time));
        }
    }
    return edges.length ? [left, top, right, bottom] : [0, 0, 1000, 700];
}

export function components(edges) {
    const parents = edges.map((_, i) => i);
    const root = i => {
        while (parents[i] !== i) {
            parents[i] = parents[parents[i]];
            i = parents[i];
        }
        return i;
    };
    const vertices = new Map();
    edges.forEach((edge, index) => {
        for (const endpoint of [edge[0], edge[1]]) {
            const token = edge[6] + ":" + pointKey(endpoint);
            if (vertices.has(token)) {
                const a = root(vertices.get(token)), b = root(index);
                parents[Math.max(a, b)] = Math.min(a, b);
            } else vertices.set(token, index);
        }
    });
    const byRoot = new Map();
    edges.forEach((edge, index) => {
        const id = root(index);
        if (!byRoot.has(id)) byRoot.set(id, { id, layer: edge[6], indices: [], fills: new Set() });
        const entry = byRoot.get(id);
        entry.indices.push(index);
        [edge[3], edge[4]].forEach(style => { if (style) entry.fills.add(style); });
    });
    const groups = [...byRoot.values()];
    for (const group of groups) group.bounds = bounds(group.indices.map(index => edges[index]));
    // Keep enclosed contours of the same paint together, including holes.
    if (groups.length <= 512) for (const inside of groups) {
        const [x0, y0, x1, y1] = inside.bounds;
        let container, area = Infinity;
        for (const outside of groups) {
            if (inside === outside || inside.layer !== outside.layer) continue;
            const [l, t, r, b] = outside.bounds;
            if (l > x0 || t > y0 || r < x1 || b < y1 || (l === x0 && t === y0 && r === x1 && b === y1) ||
                ![...inside.fills].some(fill => outside.fills.has(fill))) continue;
            const size = (r - l) * (b - t);
            if (size < area && encloses(outside, edges, edges[inside.id][0])) {
                container = outside;
                area = size;
            }
        }
        if (container) inside.container = container;
    }
    for (const inside of groups) {
        if (!inside.container) continue;
        let outside = inside.container;
        while (outside.container) outside = outside.container;
        outside.indices = outside.indices.concat(inside.indices);
    }
    return groups.filter(group => !group.container).map(group => {
        group.indices.sort((a, b) => a - b);
        return group;
    });
}

function encloses(group, edges, [x, y]) {
    let winding = 0;
    const cross = ([x0, y0], [x1, y1]) => {
        if ((y0 > y) !== (y1 > y) && x0 + (x1 - x0) * (y - y0) / (y1 - y0) > x)
            winding += y1 > y0 ? 1 : -1;
    };
    for (const index of group.indices) {
        const [from, to, control, a, b] = edges[index];
        if (a === b) continue;
        if (!control) cross(from, to);
        else {
            let previous = from;
            for (let s = 1; s <= 8; s++) {
                const t = s / 8, u = 1 - t;
                const next = [u * u * from[0] + 2 * u * t * control[0] + t * t * to[0],
                    u * u * from[1] + 2 * u * t * control[1] + t * t * to[1]];
                cross(previous, next);
                previous = next;
            }
        }
    }
    return winding !== 0;
}

function segment(edge) {
    return edge[2] ? `Q${edge[2].join(" ")} ${edge[1].join(" ")}` : `L${edge[1].join(" ")}`;
}

export function* fillContours(edges) {
    const starts = new Map();
    const used = new Set();
    edges.forEach((edge, index) => {
        const key = pointKey(edge[0]);
        if (!starts.has(key)) starts.set(key, []);
        starts.get(key).push(index);
    });
    for (let index = 0; index < edges.length; index++) {
        if (used.has(index)) continue;
        const from = edges[index][0], contour = [];
        for (let next = index; next !== undefined;) {
            const edge = edges[next];
            used.add(next);
            contour.push(edge);
            if (equalPoint(from, edge[1])) break;
            const pool = starts.get(pointKey(edge[1]));
            while (pool?.length && used.has(pool[0])) pool.shift();
            next = pool?.[0];
        }
        yield contour;
    }
}

export function fillPath(edges) {
    let path = "";
    for (const contour of fillContours(edges)) {
        path += "M" + contour[0][0].join(" ");
        for (const edge of contour) path += segment(edge);
        path += "Z";
    }
    return path;
}

export function strokePath(edges, noClose) {
    let path = "", start, end;
    for (const edge of edges) {
        if (!equalPoint(end, edge[0])) {
            if (!noClose && equalPoint(start, end)) path += "Z";
            start = edge[0];
            path += "M" + start.join(" ");
        }
        path += segment(edge);
        end = edge[1];
    }
    return !noClose && equalPoint(start, end) ? path + "Z" : path;
}

export function paintEdges(model, group) {
    const fills = new Map(), strokes = new Map();
    const add = (map, key, edge) => {
        if (!map.has(key)) map.set(key, []);
        map.get(key).push(edge);
    };
    for (const index of group.indices) {
        const edge = model.edges[index];
        if (edge[3] !== edge[4]) {
            if (edge[3]) add(fills, edge[3], edge);
            if (edge[4]) add(fills, edge[4], [edge[1], edge[0], edge[2]]);
        }
        if (edge[5]) add(strokes, edge[5], edge);
    }
    return { fills, strokes };
}

export const solid = (color = [38, 200, 174, 255]) => ({
    type: 0, color, matrix: [1, 0, 0, 1, 0, 0], flags: 0, focal: 0, bitmap: 0, stops: []
});

export function gradientMatrix([x0, y0, x1, y1], radial, angle) {
    const dx = Math.max(2, x1 - x0), dy = Math.max(2, y1 - y0);
    const x = Math.round((x0 + x1) / 2), y = Math.round((y0 + y1) / 2);
    if (radial) return [dx / 32768, 0, 0, dy / 32768, x, y];
    const rad = angle * Math.PI / 180, a = Math.cos(rad), b = Math.sin(rad);
    const length = (Math.abs(a) * dx + Math.abs(b) * dy) / 32768;
    return [a * length, b * length, -b * length, a * length, x, y];
}

export function replaceStyle(model, group, slot, old, value) {
    const indexes = slot === "fills" ? [3, 4] : [5];
    const included = new Set(group.indices);
    const reused = old && !model.edges.some((edge, index) =>
        !included.has(index) && indexes.some(field => edge[field] === old));
    const assigned = value ? (reused ? old : model[slot].length) : 0;
    if (value) model[slot][assigned] = value;
    for (const index of group.indices) {
        const edge = model.edges[index];
        if (!old) {
            if (indexes.every(field => !edge[field])) edge[indexes[0]] = assigned;
        } else for (const field of indexes) {
            if (edge[field] === old) edge[field] = assigned;
        }
    }
    return assigned;
}

export function transform(model, group, sx, sy, tx, ty) {
    transformAffine(model, group, [sx, 0, 0, sy, tx, ty]);
}

export function transformAffine(model, group, [a, b, c, d, tx, ty]) {
    const { fills, strokes } = paintEdges(model, group);
    const apply = ([x, y]) => [Math.round(a * x + c * y + tx), Math.round(b * x + d * y + ty)];
    const update = paint => {
        const m = paint.matrix, [x, y] = apply([m[4], m[5]]);
        return { ...paint, matrix: [a * m[0] + c * m[1], b * m[0] + d * m[1],
            a * m[2] + c * m[3], b * m[2] + d * m[3], x, y] };
    };
    // Paint follows the moved geometry without changing other elements that share its style.
    for (const index of fills.keys()) {
        const paint = model.fills[index];
        if (paint.type) replaceStyle(model, group, "fills", index, update(paint));
    }
    for (const index of strokes.keys()) {
        const stroke = model.strokes[index];
        if (stroke.paint.type) replaceStyle(model, group, "strokes", index, { ...stroke, paint: update(stroke.paint) });
    }
    for (const index of group.indices) {
        const edge = model.edges[index];
        for (const field of [0, 1, 2]) if (edge[field]) edge[field] = apply(edge[field]);
    }
}

export function around([x, y], [a, b, c, d]) {
    return [a, b, c, d, x - a * x - c * y, y - b * x - d * y];
}

export function splitEdge(edge, t) {
    const [from, to, control, ...styles] = edge;
    const middle = round(quadratic(from, to, control, t));
    if (equalPoint(from, middle) || equalPoint(middle, to)) return null;
    return [[from, middle, control ? round(lerp(from, control, t)) : null, ...styles],
        [middle, to, control ? round(lerp(control, to, t)) : null, ...styles]];
}

export function bendEdge(edge, at, delta) {
    const [from, to, control, ...styles] = edge;
    const t = Math.max(.15, Math.min(.85, at));
    const weight = 2 * t * (1 - t);
    const handle = (control ?? lerp(from, to, .5)).map((value, axis) => value + delta[axis] / weight);
    return [from, to, round(handle), ...styles];
}

export function closestEdge(edges, indices, point, limit) {
    let result, best = limit ** 2;
    for (const index of indices) {
        const [from, to, control] = edges[index];
        const samples = control ? 12 : 1;
        let previous = from;
        for (let i = 1; i <= samples; i++) {
            const current = quadratic(from, to, control, i / samples);
            const dx = current[0] - previous[0], dy = current[1] - previous[1];
            const fraction = Math.max(0, Math.min(1, ((point[0] - previous[0]) * dx +
                (point[1] - previous[1]) * dy) / (dx * dx + dy * dy || 1)));
            const near = lerp(previous, current, fraction);
            const distance = (near[0] - point[0]) ** 2 + (near[1] - point[1]) ** 2;
            if (distance < best) {
                best = distance;
                result = { index, t: (i - 1 + fraction) / samples };
            }
            previous = current;
        }
    }
    return result;
}

export function penEdges(anchors, closed, tolerance) {
    const edges = [];
    // Approximate a cubic in SWF quadratic segments, splitting where the handles diverge.
    const approximate = (from, first, second, to, depth) => {
        const control = from.map((value, axis) => (3 * (first[axis] + second[axis]) - value - to[axis]) / 4);
        const error = Math.hypot(...first.map((value, axis) => 3 * (value - second[axis]) + to[axis] - from[axis]));
        if (depth >= 6 || error <= 20 * tolerance) {
            edges.push([round(from), round(to), round(control)]);
            return;
        }
        const a = lerp(from, first, .5), b = lerp(first, second, .5), c = lerp(second, to, .5);
        const left = lerp(a, b, .5), right = lerp(b, c, .5), middle = lerp(left, right, .5);
        approximate(from, a, left, middle, depth + 1);
        approximate(middle, right, c, to, depth + 1);
    };
    for (let i = 0; i < anchors.length - (closed ? 0 : 1); i++) {
        const { point: from, handle } = anchors[i], { point: to, handle: next } = anchors[(i + 1) % anchors.length];
        if (!handle && !next) edges.push([from, to, null]);
        else approximate(from, handle ?? from, next ? to.map((value, axis) => 2 * value - next[axis]) : to, to, 0);
    }
    return edges;
}

export function simplifyPath(points, tolerance) {
    if (points.length < 2) return [];
    const keep = new Set([0, points.length - 1]), stack = [[0, points.length - 1]];
    while (stack.length) {
        const [start, end] = stack.pop(), [x, y] = points[start], [endX, endY] = points[end];
        const dx = endX - x, dy = endY - y;
        const scale = dx * dx + dy * dy || 1;
        let best = tolerance ** 2, next = -1;
        for (let i = start + 1; i < end; i++) {
            const [px, py] = points[i];
            const t = Math.max(0, Math.min(1, ((px - x) * dx + (py - y) * dy) / scale));
            const distance = (px - x - dx * t) ** 2 + (py - y - dy * t) ** 2;
            if (distance > best) { best = distance; next = i; }
        }
        if (next >= 0) { keep.add(next); stack.push([start, next], [next, end]); }
    }
    return points.filter((_, i) => keep.has(i));
}

export function pencilEdges(points, tolerance) {
    const outline = simplifyPath(points, tolerance);
    let from = outline[0];
    return outline.slice(1).map((point, i) => {
        const next = outline[i + 2];
        const to = next ? round(lerp(point, next, .5)) : point;
        const edge = [from, to, next ? point : null];
        from = to;
        return edge;
    });
}

export function primitive(tool, from, to, options = {}) {
    if (tool === "line") return [[from, to, null]];
    if (tool === "ellipse") {
        const x = (from[0] + to[0]) / 2, y = (from[1] + to[1]) / 2;
        const a = Math.abs(to[0] - from[0]) / 2, b = Math.abs(to[1] - from[1]) / 2;
        const point = (theta, scale) => [Math.round(x + a * Math.cos(theta) * scale), Math.round(y + b * Math.sin(theta) * scale)];
        return Array.from({ length: 8 }, (_, i) => {
            const start = i * Math.PI / 4, end = (i + 1) * Math.PI / 4;
            return [point(start, 1), point(end, 1), point((start + end) / 2, 1 / Math.cos(Math.PI / 8))];
        });
    }
    if (tool === "rounded") {
        const [x0, x1] = [from[0], to[0]].sort((a, b) => a - b);
        const [y0, y1] = [from[1], to[1]].sort((a, b) => a - b);
        const r = Math.round(Math.min(options.radius ?? 160, (x1 - x0) / 2, (y1 - y0) / 2));
        const start = [x0 + r, y0], a = [x1 - r, y0], b = [x1, y0 + r], c = [x1, y1 - r];
        const d = [x1 - r, y1], e = [x0 + r, y1], f = [x0, y1 - r], g = [x0, y0 + r];
        return [[start, a, null], [a, b, [x1, y0]], [b, c, null], [c, d, [x1, y1]],
            [d, e, null], [e, f, [x0, y1]], [f, g, null], [g, start, [x0, y0]]];
    }
    let points;
    if (tool === "polygon" || tool === "star") {
        const center = lerp(from, to, .5);
        const radii = from.map((value, axis) => Math.abs(to[axis] - value) / 2);
        const sides = Math.max(3, Math.min(32, options.sides ?? 5));
        const count = tool === "star" ? sides * 2 : sides;
        points = Array.from({ length: count }, (_, i) => {
            const angle = 2 * Math.PI * i / count - Math.PI / 2;
            const fraction = tool === "star" && i % 2 ? .46 : 1;
            return round([center[0] + Math.cos(angle) * radii[0] * fraction, center[1] + Math.sin(angle) * radii[1] * fraction]);
        });
    } else points = [from, [to[0], from[1]], to, [from[0], to[1]]];
    return points.map((start, i) => [start, points[(i + 1) % points.length], null]);
}
