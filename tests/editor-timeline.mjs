import assert from 'node:assert/strict';
import { keyAt, authoredAt, previewRows, orderedRows, snapshotKey } from '../src/FlashStudio/Editor/timeline-strip.js';
import { keyDestination, angleBetween, rotate, interpolate, ease, pathSampler, splitSegment } from '../src/FlashStudio/Editor/timeline-motion.js';
import { organizeRows, physicalDepths } from '../src/FlashStudio/Editor/timeline-panels.js';
import { validGuide } from '../src/FlashStudio/Editor/timeline-curves.js';

const keys = [[2, 42, 0, 'orbit'], [8, 0, 0], [30, 7, 1, 'mask'], [65535, 7, 2]];
assert.equal(keyAt([], 1), undefined);
assert.equal(keyAt(keys, 1), undefined);
assert.equal(keyAt(keys, 2), keys[0]);
assert.equal(keyAt(keys, 7), keys[0]);
assert.equal(keyAt(keys, 8), keys[1]);
assert.equal(keyAt(keys, 65534), keys[2]);
assert.equal(keyAt(keys, 65535), keys[3]);

const source = [
  { kind: 'labels', depth: 0, keys: [[2, 0, 0, 'start']] },
  { kind: 'layer', depth: 5, keys },
  { kind: 'layer', depth: 1, keys: [[1, 21, 0]] }
];
const edits = new Map([
  ['3:5', { frame: 3, depth: 5, remove: true }],
  ['4:12', { frame: 4, depth: 12, character: 25 }]
]);
const sounds = new Map([[0, { frame: 3, character: 30 }], [1, { frame: 3, character: 31 }]]);
const view = previewRows(source, edits, sounds);
assert.deepEqual(view.rows.map(row => row.depth), [0, 0, 12, 5, 1]);
assert.deepEqual(view.changed, new Set([3, 4]));
assert.deepEqual(view.cues.get(3), ['#30', '#31']);
assert.equal(keyAt(view.rows[3].keys, 4), keys[0]);
assert.equal(previewRows(view.rows, edits, sounds).rows.filter(row => row.kind === 'sound').length, 1);
assert.deepEqual(previewRows(source, new Map(), new Map()).rows, source);
assert.equal(source.length, 3);
const layout = new Map([
  ['0:1', { depth: 1, from: 0, to: 0 }],
  ['2:5', { depth: 5, from: 2, to: 5 }]
]);
const edited = previewRows(source, new Map(), new Map(), layout, new Map([[6, true]]));
assert.deepEqual(edited.rows.map(row => row.depth), [0, 6, 5]);
assert.equal(edited.rows[2].keys[0][0], 5);
assert.equal(edited.rows[2].keys[0].sourceFrame, 2);
const original = [3, 42, 0, 'orbit', [1, 0, .5, 1, 7, 9], 0, 16384];
const snapshot = snapshotKey(5, original, { y: 0 });
assert.deepEqual(snapshot, { character: 42, keyframe: true, matrix: [1, 0, .5, 1], x: 7, y: 0,
  name: 'orbit', sourceFrame: 3, sourceDepth: 5, ratio: 16384 });
assert.deepEqual(snapshotKey(9, keys[2], snapshot), snapshot);
assert.equal(snapshotKey(9, keys[2], { character: 13 }).name, undefined);
assert.equal(snapshotKey(5, original, {}, true).name, undefined);
assert.equal(snapshotKey(5, original, { remove: true }), null);
assert.equal(snapshotKey(5, keys[1]), null);
assert.equal(snapshotKey(5, original, { character: 42, target: 7, ratio: 0 }).ratio, 0);
assert.deepEqual(orderedRows(view.rows.slice(), [1, 5]).map(row => row.depth), [0, 0, 12, 1, 5]);
assert.deepEqual(orderedRows(view.rows.slice(), [1, 12, 5]).map(row => row.depth), [0, 0, 1, 12, 5]);
assert.equal(Math.round(ease(0.5, 'smooth') * 65535), 32768);
assert.equal(ease(0.25, 'in'), 0.0625);
assert.equal(ease(0.25, 'out'), 0.4375);
assert.equal(keys[0][0], 2);
assert.equal(keyDestination(keys, 2, 7), true);
assert.equal(keyDestination(keys, 2, 8), false);
assert.equal(keyDestination(keys, 30, 6), false);
assert.equal(authoredAt([[2, 10]], 6, 5), undefined);
assert.equal(authoredAt([[2, 10], [8, 24]], 6, 5)[1], 10);
assert.equal(authoredAt([[2, 10], [8, 24]], 8, 5)[1], 24);
const start = { x: 0, y: -100, matrix: [1, 0, 0, 1] };
const end = { x: 200, y: 100, matrix: [-1, 0, 0, -1] };
const halfway = interpolate(start, end, 180, 0.5, 'linear');
assert.equal(halfway.x, 100);
assert.equal(halfway.y, 0);
assert.ok(Math.abs(halfway.matrix[1] - 1) < 1e-8);
assert.ok(Math.abs(halfway.matrix[2] + 1) < 1e-8);
assert.equal(interpolate(start, end, 180, 0.5, 'in').x, 50);
assert.equal(interpolate(start, end, 180, 0.5, 'out').x, 150);
assert.equal(interpolate(start, end, 180, 1, 'smooth'), end);
const skewed = [1, .2, .5, -2];
assert.ok(Math.abs(angleBetween(rotate(skewed, 175), rotate(skewed, -175)) - 10) < 1e-8);
assert.deepEqual(rotate(skewed, 0, 2), [2, .4, 1, -4]);
const arc = [[0,0], [0,-100], [100,-100], [100,0]];
const along = pathSampler(arc);
const subdivided = pathSampler(splitSegment(arc, 0));
for (let n = 0; n <= 100; ++n) {
  const [x,y] = along(n/100), [u,v] = subdivided(n/100);
  assert.ok(Math.hypot(x-u,y-v) < .03);
}
assert.deepEqual(along(0), arc[0]);
assert.deepEqual(along(1), arc[3]);
assert.deepEqual(pathSampler(Array(4).fill([17, 25]))(.4), [17, 25]);
const curve = [.5,0,.5,1];
const pose = interpolate(start, end, 180, .5, curve, along);
assert.deepEqual([pose.x,pose.y], [50,-75]);
assert.ok(ease(.25, curve) < .25 && ease(.75, curve) > .75);
assert.equal(ease(0, curve), 0);
assert.equal(ease(1, curve), 1);
assert.ok(validGuide({path:arc, easing:curve}));
assert.ok(!validGuide({path:arc.slice(1), easing:curve}));
assert.ok(!validGuide({path:arc, easing:[0,1,1,NaN]}));
const folders = new Map([[5,'Art'],[1,'Art']]);
const tracks = folded => organizeRows(source, folders, folded, new Map([[1,{}]])).map(row=>row.kind);
assert.deepEqual(tracks(new Set()), ['labels','folder','layer','guide','layer']);
assert.deepEqual(tracks(new Set(['Art'])), ['labels','folder']);
assert.deepEqual([...physicalDepths([1,5,3])], [[1,5],[5,3],[3,1]]);
console.log('Folder projection, depth remapping, guide subdivision and custom easing passed.');
console.log('Retiming, layer changes, tween rotations and easing passed.');
console.log('Timeline keys, held and removed frames, depth ordering and sound cues passed.');
