import assert from "node:assert/strict";
import { lassoTest, shiftNodes, roundCorners, removeAnchor } from "../src/FlashStudio/Editor/shape-paths.js";
import { combineShapes } from "../src/FlashStudio/Editor/shape-regions.js";
import { eraseShapes } from "../src/FlashStudio/Editor/shape-eraser.js";
import { cutShapes } from "../src/FlashStudio/Editor/shape-knife.js";
import { drawShape } from "../src/FlashStudio/Editor/shape-drawing.js";
import {
    around, bendEdge, bounds, closestEdge, components, fillPath, penEdges, pencilEdges, primitive,
    solid, splitEdge, transform, transformAffine
} from "../src/FlashStudio/Editor/shape-geometry.js";
import {
    bakeWidthProfiles, measureStroke, nearestStrokePoint, strokeOutline, strokePoint, strokeRuns, updateWidthPoint, widthAt
} from "../src/FlashStudio/Editor/shape-strokes.js";

const paint = { ...solid(), type: 16 };
const makeBox = (x, y, width, height) => primitive("rectangle", [x, y], [x + width, y + height])
    .map(edge => [...edge, 1, 0, 0, 0]);

const area = edges => Math.abs(edges.reduce((sum, [[x,y],[a,b]]) => sum + x*b - y*a, 0) / 2);
{
    const empty = {version:4,flags:0,fills:[null],strokes:[null],edges:[]};
    const teal = solid(), orange = solid([255,146,61,255]);
    const outline = { width:20, paint:orange, flags:0, miter:1024 };
    const draw = (model, path, paint, line=null, merge=true) =>
        ({ ...model, ...drawShape(model,components(model.edges),path,paint,line,merge) });
    const box = (x,y) => primitive("rectangle",[x,y],[x+400,y+300]);
    const back = draw(empty,box(0,0),teal);
    const snapshot = structuredClone(back);
    const independent = draw(back,box(200,100),teal,null,false);
    assert.equal(components(independent.edges).length,2);
    assert.equal(area(independent.edges),240000);
    const united = draw(back,box(200,100),structuredClone(teal));
    assert.equal(area(united.edges),200000);
    assert.equal(components(united.edges).length,1);
    assert.equal(united.fills.length,2);
    const adjoining = draw(back,box(400,0),teal);
    assert.equal(components(adjoining.edges).length,1);
    assert.equal(area(adjoining.edges),240000);
    const traced = draw(draw(empty,box(0,0),teal,outline),box(200,100),teal,structuredClone(outline));
    assert.ok(traced.edges.every(e=>e[5]===1));
    assert.equal(traced.edges.length,8);
    const punched = draw(back,box(200,100),orange);
    assert.equal(area(punched.edges.filter(e=>e[3]===1)),80000);
    assert.equal(area([...punched.selection]),120000);
    const transparent = draw(back,box(200,100),solid([...teal.color.slice(0,3),100]));
    assert.equal(transparent.fills.length,3);
    const gradient = draw(empty,box(0,0),paint);
    const shifted = draw(gradient,box(200,100),{...paint,matrix:[1,0,0,1,80,40]});
    assert.equal(shifted.fills.length,3);
    const path = primitive("line",[220,-50],[220,400]);
    const divided = draw(back,path,null,outline);
    assert.equal(components(divided.edges).length,3);
    assert.equal(area(divided.edges.filter(e=>!e[5])),120000);
    assert.ok([...divided.selection].every(e=>e[5]));
    const brush = {...outline,profile:[{at:.5,left:20,right:20}]};
    const ink = draw(empty,path,null,brush);
    const joined = draw(ink,primitive("line",[0,170],[410,170]),null,brush);
    assert.equal(components(joined.edges).length,1);
    assert.equal(joined.strokes.length,1);
    assert.deepEqual(back,snapshot);
    console.log("OK — separate objects, adjacent and overlapping paint, borders, opacity, gradients, lines and brush union");
}
{
    const shape = { version:4, flags:0, fills:[null,paint], strokes:[null], edges:makeBox(0,0,500,500) };
    const groups = components(shape.edges);
    const original = structuredClone(shape);
    const freehand = [[-50,250],[80,140],[165,360],[300,50],[550,280]];
    const result = cutShapes(shape,groups,freehand);
    assert.equal(area(result.edges),250000);
    assert.equal(components(result.edges).length,2);
    assert.ok([...result.selection].every(e=>e[6]===1));
    const closed = [[90,90],[410,90],[410,410],[90,410],[90,90]];
    const loop = cutShapes(shape,groups,closed);
    assert.equal(area([...loop.selection]),320*320);
    assert.equal(area(loop.edges),250000);
    assert.equal(components(loop.edges).length,2);
    const hole = {...shape,edges:loop.edges.filter(e=>!e[6])};
    const through = cutShapes(hole,components(hole.edges),[[250,-10],[250,510]]);
    assert.equal(area(through.edges),250000-320*320);
    assert.equal(components(through.edges).length,2);
    assert.equal(cutShapes(shape,groups,[[200,200],[600,200]]),undefined);
    assert.equal(cutShapes(shape,groups,[[0,0],[500,0]]),undefined);
    assert.equal(cutShapes({...shape,version:1},groups,freehand),undefined);
    assert.deepEqual(shape,original);
    const line = {...shape,edges:[[[0,200],[500,200],null,0,0,1,0]],
        strokes:[null,{paint:solid(),width:80,flags:0,miter:1024}]};
    const parts = cutShapes(line,components(line.edges),[[250,0],[250,400]]);
    assert.equal(components(parts.edges).length,2);
    assert.equal(area([...parts.selection]),area(parts.edges)/2);
    assert.equal(parts.fills.at(-1).outlinedStroke,true);
    console.log("OK — knife paths, closed loops, shared seams, holes, open strokes and rejected partial cuts");
}
{
    const erase = (model, points, mode = "all", selectionOnly = false, diameter = 40) =>
        eraseShapes(model, components(model.edges), new Set([0]), points, {diameter, mode, selectionOnly});
    const square = makeBox(0,0,500,500);
    const shape = { edges:square, version:4, flags:0, fills:[null,paint], strokes:[null] };
    const original = structuredClone(shape);
    const tap = erase(shape,[[150,150]]);
    assert.ok(area(tap.edges) > 248700 && area(tap.edges) < 248850);
    assert.equal(components(tap.edges).length,1);
    assert.equal(erase(shape, [[5000,40]]),undefined);
    assert.equal(erase({...shape,...tap}, [[150,150]],"all",false,10),undefined);
    const stroke = [[250,-100],[250,600]];
    const split = erase(shape,stroke);
    assert.equal(components(split.edges).length,2);
    assert.equal(area(split.edges),230000);
    assert.deepEqual(erase(shape,[[250,250]],"all",false,900).edges,[]);
    assert.equal(area(erase(shape,[...stroke,...stroke.slice().reverse()]).edges),230000);
    const rear = square.map(e=>[...e.slice(0,6),1]);
    const protectedShape = erase({...shape,edges:[...square,...rear]},stroke,"all",true);
    assert.deepEqual(protectedShape.edges.slice(-4),rear);
    assert.equal(area([...protectedShape.selection]),230000);
    assert.deepEqual(shape,original);
    const outline = { width:80, flags:0, miter:1024, paint:solid() };
    const lined = { ...shape, edges:square.map(e=>[...e.slice(0,5),1,0]), strokes:[null,outline] };
    const fills = erase(lined,stroke,"fills");
    assert.equal(fills.edges.filter(e=>e[5]).length,4);
    assert.equal(area(fills.edges.filter(e=>e[3])),230000);
    const ink = erase(lined,stroke,"strokes");
    assert.deepEqual(ink.edges.filter(e=>e[3]===1),square);
    assert.equal(ink.fills.length,3);
    assert.deepEqual(ink.fills[2].color,outline.paint.color);
    assert.equal(erase({...lined,...ink},[[90,0]],"fills",false,20).edges.filter(e=>e[3]===2).length,
        ink.edges.filter(e=>e[3]===2).length);
    assert.ok(erase({...lined,...ink},[[90,0]],"strokes"));
    // Erase a hole away from the centre of a wide variable-width stroke.
    const brush = { ...shape, edges:[[[0,0],[1000,0],null,0,0,1,0]],
        strokes:[null,{...outline,profile:[{at:.5,left:150,right:50}]}] };
    const notch = erase(brush,[[500,90]],"strokes");
    assert.ok(notch.edges.every(e=>!e[5]));
    assert.equal(components(notch.edges).length,1);
    assert.equal(erase(brush,[[500,-90]],"strokes"),undefined);
    console.log("OK — eraser taps, sweeping, backtracking, protected layers, fills, strokes and asymmetric brushes");
}
{
    const base = makeBox(0,0,100,100);
    const top = makeBox(40,20,90,120).map(([a,b]) => [b,a,null,0,2,0,1]);
    const model = { edges:[...base,...top], version:4, flags:0, fills:[null,paint,solid()] };
    const original = structuredClone(model);
    const apply = op => combineShapes(model, components(model.edges).reverse(), op);
    assert.equal(area(apply("merge").edges), 16000);
    assert.equal(area(apply("intersect").edges), 4800);
    assert.equal(area(apply("punch").edges), 5200);
    const split = apply("divide");
    assert.equal(area([...split.selection]),4800);
    assert.equal(components(split.edges).length,2);
    assert.ok(split.edges.every(e => e[3]===1));
    assert.deepEqual(model,original);
    model.version=1;
    assert.equal(apply("divide"),undefined);
    model.version=4;
    const oval = primitive("ellipse",[0,0],[1500,1500]).map(e=>[...e,1,0,0,0]);
    const hole = makeBox(600,600,300,300).map(e=>[...e.slice(0,6),1]);
    model.edges=[...oval,...hole];
    for (const flags of [0,4]) {
        model.flags=flags;
        const punched=apply("punch").edges;
        assert.equal(punched.filter(e=>e[2]).length,8);
        assert.equal(components(punched).length,1);
        assert.ok(area(punched)<area(oval));
    }
    model.edges=[...makeBox(0,0,500,500),...hole];
    assert.equal(apply("intersect"),undefined);
    assert.equal(apply("punch"),undefined);
    console.log("OK — filled unions, subtraction, intersections, separate cutouts, holes and uncut quadratics");
}

{
    const inside = lassoTest([[0,0],[80,0],[80,80],[40,40],[0,80]]);
    assert.ok(inside([20,30]) && inside([65,60]));
    assert.ok(!inside([40,65]) && !inside([90,40]));
    assert.ok(!lassoTest([[0,0],[50,0]])([1,0]));
    const shape = makeBox(0,0,100,100), indices=[0,1,2,3], both=new Set(["0,0","100,0"]);
    const rounded = roundCorners(shape,indices,both,10);
    assert.equal(rounded.edges.length,6);
    assert.ok(fillPath(rounded.edges).endsWith("Z"));
    assert.deepEqual(rounded.edges.filter(e=>e[2]).map(e=>e[2]),[[100,0],[0,0]]);
    assert.ok(rounded.edges.every(e=>e[3]===1 && !e[4]));
    assert.equal(shape.length,4);
    const changed = shiftNodes(shape,indices,both,[10,20]);
    assert.deepEqual(changed[0].slice(0,2),[[10,20],[110,20]]);
    assert.deepEqual(changed[3][1],changed[0][0]);
    assert.deepEqual(changed[1][0],changed[0][1]);
    assert.deepEqual(changed[2],shape[2]);
    const single=new Set(["0,0"]);
    const triangle=removeAnchor(shape,indices,single);
    assert.equal(triangle.length,3);
    assert.ok(fillPath(triangle).endsWith("Z"));
    assert.equal(removeAnchor(triangle,[0,1,2],new Set(["100,0"])),null);
    const hole=[...shape,...makeBox(20,20,60,60)];
    const all=roundCorners(hole,components(hole)[0].indices,new Set(),500);
    assert.equal(all.edges.length,16);
    assert.equal(components(all.edges).length,1);
    assert.equal(fillPath(all.edges).match(/Z/g).length,2);
    shape[0][3]=2;
    assert.equal(roundCorners(shape,indices,single,4),null);
    assert.equal(removeAnchor(shape,indices,single),null);
    console.log("OK — lasso, shared anchors, rounded joins, style boundaries, holes and anchor removal");
}
const model = { fills: [solid(), paint], strokes: [null], edges: [
    ...makeBox(0, 0, 100, 100), ...makeBox(25, 25, 25, 25), ...makeBox(200, 200, 100, 100)
] };
assert.deepEqual(components(model.edges).map(group => group.indices.length), [8, 4]);
transform(model, components(model.edges)[0], 1, 1, 30, 50);
assert.equal(model.edges[0][3], 2);
assert.deepEqual(model.fills[2].matrix.slice(4), [30, 50]);
assert.deepEqual(model.fills[1].matrix.slice(4), [0, 0]);
assert.deepEqual(bounds(model.edges.slice(0, 8)), [30, 50, 130, 150]);
assert.deepEqual(bounds(model.edges.slice(8)), [200, 200, 300, 300]);
const ellipse = primitive("ellipse", [0, 0], [40, 30]);
assert.equal(ellipse.length, 8);
assert.deepEqual(ellipse[0][0], ellipse.at(-1)[1]);
assert.equal((fillPath(ellipse).match(/Q/g) ?? []).length, 8);
assert.ok(fillPath(ellipse).endsWith("Z"));

const rounded = primitive("rounded", [100, 100], [0, 0], { radius: 25 });
assert.deepEqual(bounds(rounded), [0, 0, 100, 100]);
assert.equal(rounded.filter(edge => edge[2]).length, 4);
assert.equal(primitive("star", [0, 0], [100, 100], { sides: 6 }).length, 12);

const stroke = [[0, 0], [100, 0], [50, 100], 1, 0, 2, 3];
assert.deepEqual(bounds([stroke]), [0, 0, 100, 50]);
assert.deepEqual(closestEdge([stroke], [0], [50, 50], 2), { index: 0, t: .5 });
const split = splitEdge(stroke, .5);
assert.deepEqual(split.map(edge => edge.slice(3)), [[1, 0, 2, 3], [1, 0, 2, 3]]);
assert.deepEqual(split[0][1], split[1][0]);
assert.deepEqual(bounds(split), bounds([stroke]));
const straight = [[0, 0], [100, 0], null, 2, 1, 3, 0];
assert.deepEqual(bendEdge(straight, .5, [0, 25]), [[0, 0], [100, 0], [50, 50], 2, 1, 3, 0]);

const path = penEdges([{ point: [0, 0], handle: [100, 0] }, { point: [100, 100], handle: [100, 190] }], false, .2);
assert.ok(path.length > 1 && path.every(edge => edge[2]));
assert.deepEqual(path[0][0], [0, 0]);
assert.deepEqual(path.at(-1)[1], [100, 100]);
assert.ok(path.slice(1).every((edge, index) => edge[0].join() === path[index][1].join()));
assert.deepEqual(pencilEdges([[0, 0], [10, 0], [20, 1], [30, 0]], 2), [[[0, 0], [30, 0], null]]);

const first = components(model.edges)[0];
transformAffine(model, first, around([30, 50], [0, 1, -1, 0]));
assert.deepEqual(bounds(first.indices.map(index => model.edges[index])), [-70, 50, 30, 150]);
assert.deepEqual(model.fills[2].matrix, [0, 1, -1, 0, 30, 50]);
assert.deepEqual(model.fills[1].matrix, [1, 0, 0, 1, 0, 0]);
console.log("OK — courbes, trous et déplacement des remplissages sans modifier les styles partagés");

const profile = [{ at: .25, left: 10, right: 2 }, { at: .75, left: 18, right: 14 }];
const style = { width: 8, flags: 0x4001, miter: 1024, paint: solid([20, 40, 60, 160]), profile };
const strokes = { fills: [solid(), solid()], strokes: [null, style, { ...style, profile: undefined }], edges: [
    [[0, 0], [100, 0], null, 0, 1, 1, 0],
    [[200, 0], [220, 0], null, 0, 0, 2, 1]
] };
const [run] = strokeRuns(strokes, [0, 1]);
const measured = measureStroke(strokes, run);
assert.deepEqual(nearestStrokePoint(measured, [25, 30]), { at: .25, distance: 30 });
assert.deepEqual(strokePoint(measured, .75).point, [75, 0]);
assert.deepEqual(widthAt(profile, .5, 8, false), { left: 14, right: 8 });
assert.deepEqual(updateWidthPoint(profile, { at: .5, left: 4, right: 9 }, .25).map(point => point.at), [.5, .75]);
const outline = strokeOutline(measured, style, profile)[0];
assert.ok(outline.length > 8);
assert.deepEqual(outline.filter(([x]) => [0, 25, 75, 100].includes(x)), [[0, 4], [25, 10], [75, 18], [100, 4],
    [100, -4], [75, -14], [25, -2], [0, -4]]);
const baked = bakeWidthProfiles(strokes);
assert.deepEqual(baked.edges[0], [[0, 0], [100, 0], null, 0, 1, 0, 0]);
assert.deepEqual(baked.edges.at(-1), strokes.edges[1]);
assert.deepEqual(baked.fills.at(-1).color, style.paint.color);
assert.ok(baked.edges.slice(1, -1).every(edge => edge[4] === 2 && edge[5] === 0 && edge[6] === 0));
assert.equal(strokes.edges[0][5], 1);
const loop = { ...strokes, edges: makeBox(0, 0, 100, 100).map(([a, b, control]) => [a, b, control, 0, 0, 1, 0]) };
const ring = measureStroke(loop, strokeRuns(loop, loop.edges.keys())[0]);
const contours = strokeOutline(ring, style, profile);
const signedArea = points => points.reduce((area, [x, y], i) => {
    const [nx, ny] = points[(i + 1) % points.length];
    return area + x * ny - nx * y;
}, 0);
assert.ok(ring.closed && contours.length === 2 && signedArea(contours[0]) * signedArea(contours[1]) < 0);
console.log("OK — largeur variable, asymétrie, conservation des styles et contour fermé avec trou");
