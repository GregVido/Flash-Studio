import assert from 'node:assert/strict';
import { keyAt, previewRows } from '../src/FlashStudio/Editor/timeline-strip.js';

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
console.log('Timeline keys, held and removed frames, depth ordering and sound cues passed.');
