// A group is local to one frame. Nested nodes remember previous groups so
// ungrouping restores their boundaries. Depths are unique within each frame.
export function groupIndex(trees = []) {
  const index = new Map();
  for (const tree of trees) {
    const leaves = tree.flat(Infinity);
    for (const d of leaves) index.set(d, leaves);
  }
  return index;
}

export function regroup(trees = [], selection, split = false) {
  const selected = new Set(selection);
  const kept = [], inside = [];
  for (const tree of trees) {
    const leaves = tree.flat(Infinity);
    if (!leaves.every(d => selected.has(d))) {
      if (leaves.some(d => selected.has(d))) return null;
      kept.push(tree);
      continue;
    }
    inside.push(tree);
    for (const d of leaves) selected.delete(d);
  }
  if (split) {
    if (!inside.length) return null;
    return kept.concat(inside.flat().filter(Array.isArray));
  }
  if (inside.length + selected.size < 2) return null;
  const joined = [...inside, ...selected];
  return remapGroups([joined], d=>d).length ? [...kept, joined] : null;
}

// Remap editor depths to serialized SWF depths. Drop missing members and
// collapse singleton groups, including after layer deletion or frame edits.
export function remapGroups(trees, map) {
  if (!Array.isArray(trees)) return [];
  const used = new Set();
  function visit(node, level) {
    if (level > 32) throw new RangeError();
    if (Array.isArray(node)) {
      const values = node.map(n=>visit(n,level+1)).filter(Boolean);
      return values.length>1 ? values : values[0];
    }
    if (!Number.isInteger(node) || node<1 || node>65535) return;
    const d = map(node);
    if (!d || used.has(d)) return;
    used.add(d);
    return d;
  }
  try { return trees.map(tree=>visit(tree,1)).filter(Array.isArray); }
  catch { return []; }
}

// Move a group along with its keys. If only some of its members travel,
// retain the surviving subgroups on each frame. Read from the original maps
// so that moving a consecutive run cannot overwrite the next frame's source.
export function retimeGroups(groups, moves) {
  const outgoing=new Map(), incoming=new Map();
  for (const {from,to,depth} of moves) {
    if (!groups.has(from) && !groups.has(to)) continue;
    if (!outgoing.has(from)) outgoing.set(from,new Map());
    if (!incoming.has(to)) incoming.set(to,new Set());
    outgoing.get(from).set(depth,to);
    incoming.get(to).add(depth);
  }
  const result=new Map();
  for (const n of new Set([...outgoing.keys(),...incoming.keys()])) {
    const keep=remapGroups(groups.get(n),d=>outgoing.get(n)?.has(d) || incoming.get(n)?.has(d) ? null : d);
    result.set(n,keep);
  }
  for (const [n,targets] of outgoing) {
    for (const to of new Set(targets.values())) {
      const moved=remapGroups(groups.get(n),d=>targets.get(d)===to ? d : null);
      for (const tree of moved) result.get(to).push(tree);
    }
  }
  return result;
}

// The SWF has one live placement per depth. Insert an independent track
// beside each original, keeping unselected layers in their original order.
export function distribute(rows, selection, firstDepth) {
  const wanted = new Set(selection), order = [], destinations = new Map();
  if (!wanted.size || firstDepth < 1 || firstDepth + wanted.size - 1 > 65535) return null;
  let next = firstDepth + wanted.size;
  for (const d of rows) {
    if (wanted.has(d)) {
      destinations.set(d,--next);
      order.push(next);
    }
    order.push(d);
  }
  return destinations.size===wanted.size ? {order,destinations} : null;
}

// Input poses are in front-to-back order. Local origins are already twips.
// Only translations change at registration, even for skewed or mirrored poses.
export function symbolParts(poses, box, registration, button) {
  const x = Math.round(box.x + box.width * (registration%3) / 2);
  const y = Math.round(box.y + box.height * Math.floor(registration/3) / 2);
  const instances = poses.slice().reverse().map((p,index)=>{
    const part = {frame:1,depth:index+1,character:p.character,matrix:p.matrix,
      x:p.x-x,y:p.y-y};
    if (p.sourceFrame) Object.assign(part,{sourceFrame:p.sourceFrame,sourceDepth:p.sourceDepth});
    if (p.effects) part.effects=p.effects;
    if (p.name && !button) part.name = p.name;
    if (p.ratio!=null && !button) part.ratio = p.ratio;
    if (p.target!=null && !button) part.target = p.target;
    return part;
  });
  return {x,y,instances};
}

// A symbol removed by Undo may already be referenced in a different
// timeline. Keep the transitive dependency closure of all live placements.
export function usedSymbols(definitions, enabled, timelines) {
  const used=new Set(enabled);
  for (const {scope,instances} of timelines) {
    used.add(scope);
    for (const i of instances) if (i.character) used.add(i.character);
  }
  for (const id of used) {
    const def=definitions.get(id);
    if (!def) continue;
    used.add(def.source);
    for (const i of def.instances) used.add(i.character);
    for (const snapshot of def.snapshots??[])
      for (const i of snapshot.instances) if (i.character) used.add(i.character);
  }
  return [...definitions.values()].filter(d=>used.has(d.id));
}
