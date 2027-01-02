import { organizeRows } from './timeline-panels.js';
import { inSpan } from './timeline-batch.js';
import { clipStrip } from './timeline-clip-strip.js';

// The SWF display list persists until another placement or removal at the same
// depth. Keys are [frame, character, mask|hidden, name or cue, transform?, mask end?, ratio?].
export function keyAt(keys, frame) {
  let lo = 0, hi = keys.length;
  while (lo < hi) {
    const mid = (lo + hi) >>> 1;
    if (keys[mid][0] <= frame) lo = mid + 1;
    else hi = mid;
  }
  return keys[lo - 1];
}

export function authoredAt(keys, frame, original) {
  if (frame > original && (!keys.length || keys.at(-1)[0] < frame)) return undefined;
  return keyAt(keys, frame);
}

// Make a self-contained snapshot. If an instance replaces another, inherit
// neither the destination's name nor its transform when copying it again.
export function snapshotKey(depth, source, edit, button = false) {
  if (edit?.character) source = undefined;
  if (edit?.remove || (!edit?.character && !source?.[1])) return null;
  const matrix = source?.[4];
  const pose = { character: edit?.character ?? source[1], keyframe: true,
    matrix: (edit?.matrix ?? matrix)?.slice(0, 4) ?? [1, 0, 0, 1],
    x: edit?.x ?? matrix?.[4] ?? 0, y: edit?.y ?? matrix?.[5] ?? 0 };
  if (edit?.sourceFrame) Object.assign(pose, { sourceFrame: edit.sourceFrame, sourceDepth: edit.sourceDepth });
  else if (source) Object.assign(pose, { sourceFrame: source.sourceFrame ?? source[0], sourceDepth: depth });
  if (edit?.effects || source?.[7]) pose.effects = edit?.effects ?? source[7];
  if (!button) {
    const name = edit?.name ?? source?.[3];
    if (name) pose.name = name;
    if (edit?.target) pose.target = edit.target;
    if (edit?.ratio != null || source?.[6]) pose.ratio = edit?.ratio ?? source[6];
    if (edit?.motion) Object.assign(pose, { motion: true, endpoint: edit.endpoint });
  }
  return pose;
}

// Pending edits apply to a single frame. Keep the original runs immutable so
// undo, removing an instance and appending blank frames stay reversible.
export function previewRows(source, edits, sounds, layout = new Map(), added = new Map()) {
  const events = source.filter(row => row.kind !== 'layer');
  const layers = new Map(source.filter(row => row.kind === 'layer').map(row => [row.depth, row]));
  const changed = new Set();
  for (const [depth] of added) layers.set(depth, { kind: 'layer', depth, keys: [] });
  const moved = new Set();
  for (const { depth, from, to } of layout.values()) {
    if (!from) layers.delete(depth);
    else { moved.add(depth); changed.add(from); changed.add(to); }
  }
  for (const depth of moved) {
    const row = layers.get(depth);
    if (!row) continue;
    const keys = row.keys.map(k => {
      const move = layout.get(k[0] + ':' + depth);
      // Effects are read from the unmodified movie when the edit is applied.
      return move ? Object.assign([move.to, ...k.slice(1)], { sourceFrame: k[0] }) : k;
    });
    layers.set(depth, { ...row, keys });
  }
  for (const edit of edits.values()) {
    changed.add(edit.frame);
    if (layout.has('0:' + edit.depth)) continue;
    if (!layers.has(edit.depth)) layers.set(edit.depth, { kind: 'layer', depth: edit.depth, keys: [] });
  }
  const cues = new Map();
  for (const sound of sounds.values()) {
    changed.add(sound.frame);
    const list = cues.get(sound.frame) ?? [];
    list.push('#' + sound.character);
    cues.set(sound.frame, list);
  }
  if (cues.size && !events.some(row => row.kind === 'sound')) events.push({ kind: 'sound', depth: 0, keys: [] });
  return { rows: [...events, ...[...layers.values()].sort((a, b) => b.depth - a.depth)], changed, cues };
}

export function orderedRows(rows, order) {
  if (!order?.length) return rows;
  const rank = new Map(order.map((depth, index) => [depth, index]));
  // Keep cues at the top and put newly created layers above the saved order.
  return rows.sort((a, b) => (rank.get(a.depth) ?? -1) - (rank.get(b.depth) ?? -1));
}

export function timelineStrip(host, symbols, edits, sounds, jump, layout, added, moveKey, controls) {
  const gutter = 204, ruler = 29, height = 24;
  const make = (parent, tag, className, text) => {
    const element = document.createElement(tag);
    element.className = className;
    if (text !== undefined) element.textContent = text;
    parent.append(element);
    return element;
  };
  const sheet = make(host, 'div', 'sheet');
  const header = make(sheet, 'div', 'ruler');
  const corner = make(header, 'div', 'track-name');
  const minus = make(corner, 'button', '', '−'), plus = make(corner, 'button', '', '+');
  const title = make(corner, 'strong', '');
  const ticks = make(header, 'div', 'ticks');
  const body = make(sheet, 'div', 'tracks');
  const cursor = make(sheet, 'div', 'playhead');
  function control(parent, depth, kind, active, icon) {
    const b = make(parent, 'button', kind);
    b.title = b.ariaLabel = labels[active ? kind + 'Off' : kind];
    b.setAttribute('aria-pressed', active);
    b.innerHTML = '<svg aria-hidden="true" viewBox="0 0 20 20"><path d="' + icon + '"/></svg>';
    b.onclick = () => controls.toggle(depth, kind);
  }
  let original, total, labels, frame, selected, source, activeTick, states;
  let rows = [], all = [], changed, cues, cell = 23, view = '', drag;
  const layerIndex = new Map();
  const paintClips=clipStrip(host,gutter,controls,()=>{view='';render();},y=>{
    const index=Math.floor((y+host.scrollTop-ruler)/height);
    const row=rows[index];
    if (y<ruler || y>=host.clientHeight) return {};
    return {depth:row?.kind==='sequence'?row.owner:row?.kind==='layer'?row.depth:undefined,
      top:ruler+index*height};
  });
  const symbolName = (id, name) => {
    const symbol = symbols.get(id);
    return ((name || symbol?.name || symbol?.type?.replace(/^Define/, '') || '') + ' #' + id).trim();
  };
  function render() {
    if (!total) return;
    const left = Math.floor(host.scrollLeft / cell) + 1;
    const right = Math.min(total, left + Math.ceil((host.clientWidth - gutter) / cell) + 1);
    const first = Math.floor(host.scrollTop / height);
    const last = Math.min(rows.length, first + Math.ceil(host.clientHeight / height) + 1);
    const range = [left, right, first, last, cell, selected, controls.selectionVersion].join(':');
    if (range === view) return;
    view = range;
    ticks.replaceChildren();
    body.replaceChildren();
    ticks.style.left = (gutter + (left - 1) * cell) + 'px';
    for (let n = left; n <= right; n++) {
      const major = n % 5 === 0 || n === 1;
      const tick = make(ticks, 'button', '', states ? states[n - 1] : major || (cell >= 23 && n < 1000) ? n : '');
      tick.classList.toggle('major', major);
      if (major && String(n).length * 7 > cell) tick.classList.add('wide');
      tick.dataset.frame = n;
      if (controls.span && n>=controls.span.first && n<=controls.span.last)
        tick.dataset.editRange='';
      tick.setAttribute('aria-current', 'false');
      tick.title = tick.ariaLabel = states ? states[n - 1] : labels.frame + ' ' + n;
      tick.toggleAttribute('data-changed', changed.has(n) || n > original);
    }
    for (let i = first; i < last; i++) {
      const { depth, kind, keys } = rows[i];
      const row = make(body, 'div', 'track');
      row.style.top = (ruler + i * height) + 'px';
      if (kind==='sequence') {
        paintClips(row,rows[i],left,right,cell,labels);
        continue;
      }
      row.style.setProperty('--tone', ['#ffb767', '#79cebf', '#9cbbff', '#e2a3dd', '#b9cc82'][depth % 5]);
      const layer = kind === 'layer';
      let name = labels[kind];
      if (kind === 'folder' || kind === 'guide') {
        row.classList.add(kind + '-row');
        const {folder, owner} = rows[i];
        const isFolder = kind === 'folder';
        const caption = isFolder ? (controls.folded.has(folder) ? '▸  ' : '▾  ') + folder : '⌁   ' + labels.guideLabel + ' · ' + owner;
        const title = make(row, 'button', 'track-name', caption);
        title.title = isFolder ? folder : labels.guideTitle;
        title.onclick = () => isFolder ? controls.folderAction(folder, 'fold') : controls.editGuide(owner);
        const buttons = make(row, 'div', 'track-controls');
        const action = (icon, description, code, active) => {
          const button = make(buttons, 'button', code, icon);
          button.title = button.ariaLabel = description;
          button.setAttribute('aria-pressed', !!active);
          button.onclick = () => isFolder ? controls.folderAction(folder, code) : controls.guideAction(owner, code);
        };
        if (isFolder) {
          action('✎', labels.folderTitle, 'edit');
          action('◉', labels.hide, 'hide', controls.allFlagged(folder, controls.hidden));
          action('▣', labels.lock, 'lock', controls.allFlagged(folder, controls.locked));
        } else {
          action('◉', labels.hide, 'hide', controls.hiddenGuides.has(owner));
          action('✎', labels.guideTitle, 'edit');
        }
        continue;
      }
      if (layer) {
        row.dataset.layer = depth;
        row.toggleAttribute('data-folder', controls.folders.has(depth));
        row.toggleAttribute('data-mask', controls.isMask(depth));
        row.classList.toggle('selected', depth === selected);
        const firstKey = keys.find(k => k[1]);
        const pending = edits.get(frame + ':' + depth);
        const id = pending?.character ?? firstKey?.[1];
        name = depth + '   ' + (controls.layerNames?.get(depth) || (id ? symbolName(id, pending?.name ?? firstKey?.[3]) : labels.layer));
      }
      const label = make(row, 'button', 'track-name', name);
      label.title = name;
      label.disabled = !layer;
      if (layer) {
        const hidden = controls.hidden.has(depth), locked = controls.locked.has(depth);
        row.toggleAttribute('data-muted', hidden);
        row.toggleAttribute('data-locked', locked);
        const buttons = make(row, 'div', 'track-controls');
        control(buttons, depth, 'hide', hidden, hidden ? 'M2 2l16 16M2 10Q4 6 6 6M10 5Q15 5 18 10L16 13M4 13Q7 17 13 15' :
          'M1 10Q10 -1 19 10Q10 21 1 10ZM13 10a3 3 0 1 0-6 0 3 3 0 0 0 6 0');
        control(buttons, depth, 'lock', locked, 'M4 9H16V17H4ZM6 9V6a4 4 0 0 1 8 0' + (locked ? 'V9M10 12V14' : ''));
      }
      const cells = make(row, 'div', 'cells');
      cells.style.left = ticks.style.left;
      for (let n = left; n <= right; n++) {
        const key = authoredAt(keys, n, original);
        const start = key?.[0] === n;
        const edit = layer && edits.get(n + ':' + depth);
        const cue = kind === 'sound' && cues.get(n);
        const occupied = layer ? !edit?.remove && (edit?.character || ((!states || start) && key?.[1])) : start || cue;
        const cellNode = make(cells, 'span', occupied ? 'filled' : '');
        if ((start && (!states || occupied)) || edit || cue) cellNode.classList.add('key');
        if (layer && !states && (start || edit) && !controls.blocked(depth)) {
          cellNode.classList.add('movable');
          cellNode.dataset.key = n;
        }
        if (edit?.motion && !edit.hold) cellNode.classList.add('motion', edit.endpoint ? 'endpoint' : 'between');
        if (layer && occupied && (edit?.effects || (!edit?.character && key?.[7]))) cellNode.classList.add('has-effects');
        if (edit?.target || (occupied && symbols.get(occupied)?.type?.startsWith('DefineMorphShape'))) cellNode.classList.add('morph');
        if (layer && controls.cells.has(n + ':' + depth)) cellNode.classList.add('range');
        if (layer && controls.span && !controls.blocked(depth) && inSpan(controls.span,depth,n) &&
            (controls.span.cells || controls.spanDepths?.has(depth))) cellNode.dataset.editRange='';
        if (layer && occupied && (key?.[2] & 1)) cellNode.classList.add('mask');
        if (layer && occupied && (key?.[2] & 2)) cellNode.classList.add('hidden');
        const detail = layer ? (occupied ? symbolName(occupied, edit?.name ?? key?.[3]) : labels.empty)
          : [start && key[3], ...(cue || [])].filter(Boolean).join(', ');
        cellNode.title = (states ? states[n - 1] : labels.frame + ' ' + n) + (detail ? ' · ' + detail : '');
      }
    }
    activeTick = null;
    highlight();
  }
  function highlight() {
    const tick = ticks.children[frame - Number(ticks.firstElementChild?.dataset.frame)];
    if (activeTick !== tick) {
      activeTick?.setAttribute('aria-current', 'false');
      tick?.setAttribute('aria-current', 'true');
      activeTick = tick;
    }
    cursor.style.left = (gutter + (frame - 1) * cell) + 'px';
  }
  function show(n, depth, reveal = false) {
    if (!total) return;
    const moved = frame !== n;
    frame = n;
    selected = depth;
    if (moved || reveal) {
      const x = (n - 1) * cell;
      const available = Math.max(cell, host.clientWidth - gutter);
      if (x < host.scrollLeft || x + cell > host.scrollLeft + available)
        host.scrollLeft = Math.max(0, x - Math.floor(available / cell / 3) * cell);
    }
    if (reveal && depth != null) {
      const y = rows.findIndex(row => row.kind === 'layer' && row.depth === depth) * height;
      if (y >= 0 && y < host.scrollTop) host.scrollTop = y;
      else if (y + height > host.scrollTop + host.clientHeight - ruler) host.scrollTop = y + height + ruler - host.clientHeight;
    }
    render();
    highlight();
  }
  function resize() {
    if (states) cell = Math.max(84, Math.floor((host.clientWidth - gutter) / 4));
    sheet.style.setProperty('--cell', cell + 'px');
    sheet.style.width = (gutter + total * cell) + 'px';
    sheet.style.height = (ruler + rows.length * height) + 'px';
    minus.disabled = cell <= 13;
    plus.disabled = cell >= 43;
  }
  function zoom(step) {
    cell = Math.min(43, Math.max(13, cell + step * 5));
    resize();
    show(frame, selected, true);
  }
  minus.onclick = () => zoom(-1);
  plus.onclick = () => zoom(1);
  host.addEventListener('scroll', render);
  new ResizeObserver(() => { if (frame) { resize(); show(frame, selected, true); } }).observe(host);
  function seek(event) {
    const bounds = host.getBoundingClientRect();
    const x = event.clientX - bounds.left - gutter + host.scrollLeft;
    const n = Math.min(total, Math.max(1, Math.floor(x / cell) + 1));
    let depth = drag.depth;
    if (drag.extend && depth) {
      const y = event.clientY - bounds.top + host.scrollTop - ruler;
      depth = rows[Math.floor(y/height)]?.depth || drag.lastDepth || depth;
    }
    if (drag.last === n && drag.lastDepth === depth) return;
    drag.lastDepth = depth;
    drag.last = n;
    if (drag.from) {
      cursor.classList.toggle('moving', n !== drag.from);
      cursor.style.left = (gutter + (n - 1) * cell) + 'px';
      if (drag.multi) {
        const offset = n - drag.from;
        const first = Number(ticks.firstElementChild?.dataset.frame);
        for (const row of body.querySelectorAll('[data-layer]')) {
          let i = first;
          for (const node of row.querySelector('.cells').children)
            node.classList.toggle('destination', !!offset && controls.cells.has((i++ - offset)+':'+row.dataset.layer));
        }
      }
    } else jump(n, depth, drag.extend, drag.toggle);
  }
  host.addEventListener('pointerdown', event => {
    if (event.button !== 0 || !total) return;
    const row = event.target.closest('[data-layer]');
    if (row && event.target.closest('button.track-name')) {
      drag = { lane: Number(row.dataset.layer) };
      host.setPointerCapture(event.pointerId);
      return;
    }
    if (!event.target.closest('.ticks, .cells')) return;
    drag = { depth: row ? Number(row.dataset.layer) : undefined, extend: event.shiftKey,
      toggle:event.ctrlKey, from: event.shiftKey ? 0 : Number(event.target.dataset.key) };
    drag.multi = drag.from && controls.cells.size>1 && controls.cells.has(drag.from+':'+drag.depth);
    host.setPointerCapture(event.pointerId);
    seek(event);
  });
  host.addEventListener('pointermove', event => {
    if (!drag || !host.hasPointerCapture(event.pointerId)) return;
    if (!drag.lane) {
      if (drag.from || drag.extend) {
        const bounds=host.getBoundingClientRect();
        if (event.clientX<bounds.left+gutter) host.scrollLeft-=cell;
        if (event.clientX>bounds.right-6) host.scrollLeft+=cell;
        if (drag.extend && event.clientY<bounds.top+ruler) host.scrollTop-=height;
        if (drag.extend && event.clientY>bounds.bottom-6) host.scrollTop+=height;
      }
      return seek(event);
    }
    const y = event.clientY - host.getBoundingClientRect().top;
    if (y < ruler || y > host.clientHeight - 8) host.scrollTop += y < ruler ? -height : height;
    const row = rows[Math.floor((y + host.scrollTop - ruler) / height)];
    drag.mark?.classList.remove('drop-before', 'drop-after');
    drag.to = row?.depth;
    if (!drag.to || drag.to === drag.lane) return;
    drag.mark = body.querySelector('[data-layer="' + drag.to + '"]');
    drag.mark?.classList.add(rows.indexOf(row) > rows.findIndex(r => r.depth === drag.lane) ? 'drop-after' : 'drop-before');
  });
  host.addEventListener('pointerup', event => {
    if (drag?.lane) {
      if (drag.to && drag.to !== drag.lane) controls.reorder(drag.lane, drag.to);
      else jump(frame, drag.lane);
      return;
    }
    if (!drag?.from || !host.hasPointerCapture(event.pointerId)) return;
    seek(event);
    const { from, last, depth } = drag;
    if (last === from) jump(from, depth, false, drag.toggle);
    else moveKey(depth, from, last);
  });
  host.addEventListener('lostpointercapture', () => {
    for (const node of body.querySelectorAll('.destination')) node.classList.remove('destination');
    drag?.mark?.classList.remove('drop-before', 'drop-after');
    drag = null;
    cursor.classList.remove('moving');
    highlight();
  });
  host.addEventListener('click', event => {
    const label = event.target.closest('[data-layer] button.track-name');
    if (label && !event.detail) jump(frame, Number(label.parentElement.dataset.layer));
    const tick = event.target.closest('[data-frame]');
    if (tick && !event.detail) jump(Number(tick.dataset.frame));
  });
  return {
    load(data, dictionary) {
      source = data.tracks ?? [];
      labels = dictionary;
      states = data.button && labels.states;
      plus.hidden = minus.hidden = !!states;
      original = data.count;
      title.textContent = labels.layer;
      minus.title = minus.ariaLabel = labels.narrow;
      plus.title = plus.ariaLabel = labels.widen;
    },
    update(count, n, depth) {
      total = count;
      ({ rows: all, changed, cues } = previewRows(source, edits, sounds, layout, added));
      orderedRows(all, controls.order.get('rows'));
      layerIndex.clear();
      for (const row of all) if (row.kind === 'layer') layerIndex.set(row.depth,row);
      rows = organizeRows(all, controls.folders, controls.folded, controls.guides);
      if (controls.motionClips?.size) {
        const byLayer=new Map();
        for (const clip of controls.motionClips.values()) {
          const d=clip.item.depth;
          if (!byLayer.has(d)) byLayer.set(d,[]);
          byLayer.get(d).push(clip);
        }
        rows=rows.flatMap(row=>row.kind==='layer' && byLayer.has(row.depth)?
          [row,{kind:'sequence',owner:row.depth,clips:byLayer.get(row.depth)}]:[row]);
      }
      view = '';
      resize();
      show(n, depth);
    },
    track: depth => layerIndex.get(depth),
    depths: () => [...layerIndex.keys()],
    visibleDepths: () => rows.filter(row => row.kind === 'layer').map(row => row.depth),
    tracks: () => [...layerIndex.values()],
    show
  };
}
