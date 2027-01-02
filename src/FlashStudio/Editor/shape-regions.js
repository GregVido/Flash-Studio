import C from "./vendor/clipper.js";
import { fillContours, paintEdges } from "./shape-geometry.js";
import { measureStroke, strokeOutline } from "./shape-strokes.js";

const { ctUnion, ctDifference, ctIntersection } = C.ClipType;
const { pftEvenOdd, pftNonZero } = C.PolyFillType;
const point = ([x, y]) => ({ X: Math.round(x), Y: Math.round(y) });
const pair = ({ X, Y }) => [X, Y];
const same = (a, b) => a.X === b.X && a.Y === b.Y;
const segment = (a,b) => [a.X,a.Y,b.X,b.Y].join();

// Each source paint uses the SWF winding rule. Clipper returns oriented
// outer paths and holes, so subsequent operations can combine different
// paints with non-zero winding without cancelling overlapping silhouettes.
export function clipPaths(subject, other, operation, rule = pftNonZero) {
    if (!subject.length || (!other.length && operation === ctIntersection)) return [];
    const engine = new C.Clipper(), out = [];
    engine.StrictlySimple = engine.PreserveCollinear = true;
    if (!engine.AddPaths(subject, C.PolyType.ptSubject, true)) return [];
    if (other.length) engine.AddPaths(other, C.PolyType.ptClip, true);
    if (!engine.Execute(operation, out, rule, pftNonZero)) throw new Error("Clip failed");
    return out;
}

export const sharedArea = (a, b) => clipPaths(a, b, ctIntersection);
export const subtractArea = (a, b) => clipPaths(a, b, ctDifference);

// Work on the painted area, even for an asymmetric variable-width brush.
export function strokeArea(model, run) {
    const path = measureStroke(model, run);
    if (!path) throw new RangeError();
    const style = model.strokes[run.style];
    const contours = strokeOutline(path, style, style.profile ?? []);
    return clipPaths(contours.map(c => c.map(point)), [], ctUnion, pftEvenOdd);
}

// Sample at most half a twip away from the original quadratic before
// rounding. Remember complete runs in both directions so an uncut curve
// stays an editable SWF quadratic even when another edge was split.
export class Regions {
    curves = new Map();
    remaining = 240000;

    flatten(edges) {
        const path = [point(edges[0][0])];
        for (const [a, b, c] of edges) {
            const count = c ? Math.ceil(Math.sqrt(Math.hypot(
                a[0] + b[0] - 2*c[0], a[1] + b[1] - 2*c[1]) / 2)) : 1;
            this.remaining -= Math.max(1, count);
            if (this.remaining < 0) throw new RangeError();
            const first = path.length - 1;
            for (let k = 1; k < count; k++) {
                const t = k/count, u = 1-t;
                const p = point([u*u*a[0]+2*u*t*c[0]+t*t*b[0], u*u*a[1]+2*u*t*c[1]+t*t*b[1]]);
                if (!same(path.at(-1), p)) path.push(p);
            }
            if (!same(path.at(-1), point(b))) path.push(point(b));
            if (c && path.length > first+2) {
                const run = path.slice(first);
                this.curves.set(segment(run[0],run[1]), { run, control:c });
                this.curves.set(segment(run.at(-1),run.at(-2)), { run:run.slice().reverse(), control:c });
            }
        }
        return path;
    }

    fill(edges, flags) {
        const paths = [];
        for (const contour of fillContours(edges)) {
            const path = this.flatten(contour);
            if (path.length >= 3) paths.push(path);
        }
        return clipPaths(paths, [], ctUnion, flags & 4 ? pftNonZero : pftEvenOdd);
    }

    edges(paths, fill, layer, stroke = 0) {
        const edges = [];
        for (const path of paths) {
            const n = path.length;
            // A clipping result can begin midway through a curve.
            const curveAt = i => {
                const curve = this.curves.get(segment(path[i%n],path[(i+1)%n]));
                if (curve && curve.run.length <= n+1 &&
                    curve.run.every((p, k) => same(p, path[(i+k)%n]))) return curve;
            };
            const first = this.curves.size ? Math.max(0, path.findIndex((_, i) => curveAt(i))) : 0;
            for (let i = first; i < first+n;) {
                const curve = this.curves.size ? curveAt(i) : undefined;
                const end = i + (curve ? curve.run.length-1 : 1);
                edges.push([pair(path[i%n]), pair(path[end%n]), curve?.control ?? null, fill, 0, stroke, layer]);
                i = end;
            }
        }
        return edges;
    }
}

export function combineShapes(model, groups, operation) {
    if (groups.length < 2 || groups.some(g => !g.fills.size)) return;
    const divide = operation === "divide";
    if (divide && model.version < 2) return;
    const regions = new Regions();
    const [base, ...tools] = groups.slice().sort((a,b) => a.layer-b.layer || a.id-b.id);
    const silhouette = group => {
        const { fills } = paintEdges(model, group);
        const paths = [...fills.values()].flatMap(edges => regions.fill(edges, model.flags));
        if (!paths.length) throw new Error("Empty fill");
        return paths;
    };
    const stroke = model.edges[base.indices.find(i => model.edges[i][5])]?.[5] ?? 0;
    const created = [];
    if (operation === "merge") {
        const result = clipPaths(silhouette(base).concat(tools.flatMap(silhouette)), [], ctUnion);
        for (const edge of regions.edges(result, Math.min(...base.fills), base.layer, stroke)) created.push(edge);
    } else {
        const common = operation === "intersect";
        const cutters = common ? tools.map(silhouette).reduce(sharedArea) : tools.flatMap(silhouette);
        let overlap = false;
        for (const [fill, edges] of paintEdges(model, base).fills) {
            const source = regions.fill(edges, model.flags);
            const piece = sharedArea(source, cutters);
            if (piece.length) overlap = true;
            const result = common ? piece : subtractArea(source, cutters);
            for (const edge of regions.edges(result, fill, base.layer, stroke)) created.push(edge);
            if (divide) {
                for (const edge of regions.edges(piece, fill, base.layer+1, stroke)) created.push(edge);
            }
        }
        if (!overlap || (divide && created.every(e => e[6] !== base.layer))) return;
    }
    if (!created.length) return;
    const removed = new Set(groups.flatMap(g => g.indices));
    const edges = model.edges.filter((_,i) => !removed.has(i)).map(edge =>
        divide && edge[6] > base.layer ? [...edge.slice(0,6),edge[6]+1] : edge);
    const selection = new Set(divide ? created.filter(e => e[6] > base.layer) : created);
    return { edges:edges.concat(created).sort((a,b) => a[6]-b[6]), selection };
}
