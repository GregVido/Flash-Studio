import C from "./vendor/clipper.js";
import { equalPoint, paintEdges, simplifyPath } from "./shape-geometry.js";
import { strokeRuns } from "./shape-strokes.js";
import { Regions, clipPaths, sharedArea, subtractArea, strokeArea } from "./shape-regions.js";

// Close an open blade around the outside of the artwork. Never let a
// synthetic closing segment slice through a concavity or the wall of a hole.
function route([x,y], paths, box) {
    const [left,top,right,bottom] = box;
    const free = [true,true,true,true];
    for (const path of paths) {
        let a = path.at(-1);
        for (const b of path) {
            if ((a.Y > y) !== (b.Y > y)) {
                const hit = a.X + (b.X-a.X)*(y-a.Y)/(b.Y-a.Y);
                if (hit < x) free[0] = false;
                if (hit > x) free[2] = false;
            }
            if ((a.X > x) !== (b.X > x)) {
                const hit = a.Y + (b.Y-a.Y)*(x-a.X)/(b.X-a.X);
                if (hit < y) free[1] = false;
                if (hit > y) free[3] = false;
            }
            a = b;
        }
    }
    const corner = [left,top];
    if (free[0]) return [[left,y],corner];
    if (free[1]) return [[x,top],corner];
    if (free[2]) return [[right,y],[right,top],corner];
    if (free[3]) return [[x,bottom],[left,bottom],corner];
}

function blade(points, paths) {
    let polygon = points;
    if (!equalPoint(points[0],points.at(-1))) {
        let l=Infinity, t=Infinity, r=-Infinity, b=-Infinity;
        const include = (x,y) => {
            l=Math.min(l,x); t=Math.min(t,y); r=Math.max(r,x); b=Math.max(b,y);
        };
        for (const path of paths) for (const p of path) include(p.X,p.Y);
        for (const p of points) include(...p);
        const box = [l-2,t-2,r+2,b+2];
        const start = route(points[0],paths,box), finish = route(points.at(-1),paths,box);
        if (!start || !finish) return [];
        polygon = [...points,...finish,...start.reverse()];
    }
    return clipPaths([polygon.map(([X,Y])=>({X,Y}))], [], C.ClipType.ctUnion, C.PolyFillType.pftEvenOdd);
}

export function cutShapes(model, groups, raw, tolerance = 0) {
    if (model.version < 2) return;
    const points = tolerance > 0 ? simplifyPath(raw,tolerance) : raw;
    if (points.length < 2) return;
    const fills = model.fills.slice(), selection = new Set(), cuts = new Map(), split = new Set();
    const removed = new Set();
    let l=Infinity, r=-Infinity, t=Infinity, b=-Infinity;
    for (const [x,y] of points) {
        l=Math.min(l,x); r=Math.max(r,x); t=Math.min(t,y); b=Math.max(b,y);
    }
    for (const group of groups) {
        const [x,y,right,bottom] = group.bounds;
        if (l>right || r<x || t>bottom || b<y) continue;
        const regions = new Regions(), paints = [];
        for (const [fill, edges] of paintEdges(model,group).fills)
            paints.push({fill, paths:regions.fill(edges,model.flags)});
        for (const run of strokeRuns(model,group.indices))
            paints.push({run, paths:strokeArea(model,run)});
        const mask = blade(points, paints.flatMap(p=>p.paths));
        if (!mask.length) continue;
        const sides = [[],[]];
        for (const {fill,run,paths} of paints) {
            const pieces = [subtractArea(paths,mask),sharedArea(paths,mask)];
            if (run && pieces.some(p=>!p.length)) {
                // Keep untouched strokes editable, including their width profile.
                const side = pieces[1].length ? 1 : 0;
                for (const i of run.indices) sides[side].push([...model.edges[i].slice(0,3),0,0,run.style,group.layer]);
                continue;
            }
            const id = fill || fills.push({...model.strokes[run.style].paint,outlinedStroke:true})-1;
            for (const side of [0,1]) {
                for (const e of regions.edges(pieces[side],id,group.layer)) sides[side].push(e);
            }
        }
        if (!sides[0].length || !sides[1].length) continue;
        // A separate SWF style layer keeps coincident vertices on opposite
        // sides of the cut independent, including after saving and reopening.
        split.add(group.layer);
        for (const i of group.indices) removed.add(i);
        cuts.set(group.id,sides);
        for (const edge of sides[1]) selection.add(edge);
    }
    if (!cuts.size) return;
    const edges = [];
    let layer, offset=0;
    model.edges.forEach((edge,i)=>{
        if (layer!==edge[6]) {
            if (split.has(layer)) offset++;
            layer=edge[6];
        }
        if (!removed.has(i)) edges.push(offset ? [...edge.slice(0,6),layer+offset] : edge);
        const sides=cuts.get(i);
        if (sides) for (const side of [0,1]) for (const e of sides[side]) {
            e[6]=layer+offset+side;
            edges.push(e);
        }
    });
    return { edges:edges.sort((a,b)=>a[6]-b[6]), fills, selection };
}
