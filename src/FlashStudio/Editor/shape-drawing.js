import C from "./vendor/clipper.js";
import { bounds, paintEdges } from "./shape-geometry.js";
import { Regions, clipPaths, sharedArea, strokeArea } from "./shape-regions.js";
import { subtractPaint } from "./shape-eraser.js";
import { cutShapes } from "./shape-knife.js";

const equal = (a,b) => JSON.stringify(a) === JSON.stringify(b);
function samePaint(a,b) {
    if (!a || !b || a.type !== b.type || !!a.outlinedStroke !== !!b.outlinedStroke) return false;
    if (!a.type) return equal(a.color,b.color);
    if (!equal(a.matrix,b.matrix)) return false;
    if (a.type >= 0x40) return a.bitmap === b.bitmap;
    return a.flags === b.flags && a.focal === b.focal && equal(a.stops,b.stops);
}

function sameLine(a,b) {
    if (!a || !b) return !a && !b;
    return a.width === b.width && a.flags === b.flags && a.miter === b.miter &&
        equal(a.profile,b.profile) && samePaint(a.paint,b.paint);
}

function nextLayer(model) {
    return model.version === 1 || !model.edges.length ? 0 : model.edges.at(-1)[6]+1;
}

function append(model, edges, paint, line) {
    const fills = model.fills.slice(), strokes = model.strokes.slice();
    const fill = paint ? fills.push(paint)-1 : 0;
    const stroke = line ? strokes.push(line)-1 : 0;
    const layer = nextLayer(model);
    const added = edges.map(e=>[...e,fill,0,stroke,layer]);
    return { edges:model.edges.concat(added), fills, strokes, selection:new Set(added) };
}

function drawLine(model,groups,regions,edges,line) {
    // A pencil or pen line divides a face at its centreline. The line
    // remains editable; lifting it leaves two adjoining fills, not a gap.
    const path = regions.flatten(edges).map(({X,Y})=>[X,Y]);
    const split = cutShapes(model,groups,path);
    return append({...model,...split},edges,null,line);
}

export function drawShape(model,groups,edges,paint,line,merge) {
    if (!merge) return append(model,edges,paint,line);
    const regions = new Regions();
    let incoming;
    if (!paint) {
        if (!line.profile) return drawLine(model,groups,regions,edges,line);
        // Brush marks are paint in merge mode, just like closed fills.
        const brush = { edges, strokes:[null,line] };
        incoming = strokeArea(brush,{style:1,start:0,indices:[...edges.keys()]});
        paint = line.paint;
        line = null;
        edges = regions.edges(incoming,1,0).map(e=>e.slice(0,3));
    } else incoming = regions.fill(edges,model.flags);
    if (!incoming.length) return;
    const box = bounds(edges), [left,top,right,bottom] = box;
    const merged = new Set(), removed = new Set();
    let result = incoming, layer, fill, stroke;
    for (const group of groups) {
        const [x,y,r,b] = group.bounds;
        if (x>right || r<left || y>bottom || b<top || group.fills.size!==1) continue;
        const [id] = group.fills;
        if (!samePaint(paint,model.fills[id])) continue;
        // Never swallow a separate stroke, a shared colour boundary or an
        // independently styled outline just because the interior matches.
        if (!group.indices.every(i=>{
            const e = model.edges[i];
            return e[3]!==e[4] && sameLine(line,e[5]?model.strokes[e[5]]:null);
        })) continue;
        const parts = paintEdges(model,group).fills.get(id);
        const area = regions.fill(parts,model.flags);
        const union = clipPaths(result,area,C.ClipType.ctUnion);
        // Adjacent rectangles with a shared edge also form a single face.
        if (!union.length || (union.length >= result.length+area.length && !sharedArea(area,incoming).length)) continue;
        result = union;
        merged.add(group);
        for (const i of group.indices) removed.add(model.edges[i]);
        layer ??= group.layer;
        fill ??= id;
        stroke ??= model.edges[group.id][5];
    }

    // Only the fresh paint can cover other colours. Subtracting the whole
    // union would erase objects drawn above an older matching region.
    const below = subtractPaint(model,groups.filter(g=>!merged.has(g)),incoming,box) ?? model;
    if (!merged.size) return append({...model,...below},edges,paint,line);
    const added = regions.edges(result,fill,layer,stroke);
    const rest = below.edges.filter(e=>!removed.has(e));
    return { edges:rest.concat(added).sort((a,b)=>a[6]-b[6]), fills:below.fills, selection:new Set(added) };
}
