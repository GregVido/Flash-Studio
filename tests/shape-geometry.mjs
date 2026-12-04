import assert from "node:assert/strict";
import {
    around, bounds, closestEdge, components, fillPath, penEdges, pencilEdges, primitive,
    solid, splitEdge, transform, transformAffine
} from "../src/FlashStudio/Editor/shape-geometry.js";

const paint = { ...solid(), type: 16 };
const makeBox = (x, y, width, height) => primitive("rectangle", [x, y], [x + width, y + height])
    .map(edge => [...edge, 1, 0, 0, 0]);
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
