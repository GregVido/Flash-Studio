// Cells are identified by their SWF depth, even when the visible rows are
// reordered, filtered or interrupted by a guide.
export const cellId = (depth, frame) => frame + ':' + depth;

export function selectCells(previous, anchor, point, rows, extend, toggle) {
  const next = new Map(toggle ? previous : []);
  const a = rows.indexOf(anchor.depth), b = rows.indexOf(point.depth);
  const id = cellId(point.depth, point.frame);
  if (!extend || a < 0 || b < 0) {
    if (toggle && next.has(id)) next.delete(id);
    else next.set(id, point);
  } else {
    const first = Math.min(point.frame, anchor.frame), last = Math.max(point.frame, anchor.frame);
    if ((last-first+1) * (Math.abs(b-a)+1) > 100000) return null;
    for (let row = Math.min(a,b); row <= Math.max(a,b); ++row) {
      const depth = rows[row];
      for (let frame = first; frame <= last; ++frame)
        next.set(cellId(depth,frame), {depth,frame});
    }
  }
  return next.size <= 100000 ? next : null;
}

// A sparse copy preserves gaps without replacing cells in between.
export function offsets(cells, rows) {
  const index = new Map(rows.map((depth,i) => [depth,i]));
  let top = Infinity, first = Infinity;
  for (const cell of cells) {
    top = Math.min(top,index.get(cell.depth));
    first = Math.min(first,cell.frame);
  }
  return cells.map(({depth,frame}) => ({depth,frame, row:index.get(depth)-top, offset:frame-first}));
}

// Check the final order of each row as a whole. Adjacent selected keys may
// move into each other's old slots, but never across an unselected SWF delta.
export function retimePlan(rows, edits, cells, delta, limit, blocked) {
  const tracks = new Map();
  for (const {depth} of cells.values()) {
    if (blocked(depth)) return null;
    if (!tracks.has(depth)) tracks.set(depth, new Map());
  }
  for (const {depth,keys} of rows) {
    const track = tracks.get(depth);
    if (track) keys.forEach(k => track.set(k[0], {origin:k.sourceFrame ?? k[0]}));
  }
  for (const edit of edits.values()) {
    const track = tracks.get(edit.depth);
    if (!track) continue;
    const k = track.get(edit.frame) ?? {};
    k.edit = edit;
    track.set(edit.frame, k);
  }
  const plan = [];
  for (const [depth,track] of tracks) {
    let last = 0;
    for (const from of [...track.keys()].sort((a,b)=>a-b)) {
      const moving = cells.has(cellId(depth,from));
      const to = moving ? from + delta : from;
      if (to <= last || to > limit) return null;
      last = to;
      if (moving) plan.push({depth,from,to,...track.get(from)});
    }
  }
  return plan;
}
