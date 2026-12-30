// The SWF display list persists until another placement or removal at the same
// depth. Keys are [frame, character, mask|hidden, name or cue, transform?, mask end?].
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
      return move ? [move.to, ...k.slice(1)] : k;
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

export function timelineStrip(host, symbols, edits, sounds, jump, layout, added, moveKey) {
  const gutter = 146, ruler = 29, height = 24;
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
  let original, total, labels, frame, selected, source, activeTick, states;
  let rows = [], changed, cues, cell = 23, view = '', drag;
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
    const range = [left, right, first, last, cell, selected].join(':');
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
      tick.setAttribute('aria-current', 'false');
      tick.title = tick.ariaLabel = states ? states[n - 1] : labels.frame + ' ' + n;
      tick.toggleAttribute('data-changed', changed.has(n) || n > original);
    }
    for (let i = first; i < last; i++) {
      const { depth, kind, keys } = rows[i];
      const row = make(body, 'div', 'track');
      row.style.top = (ruler + i * height) + 'px';
      row.style.setProperty('--tone', ['#ffb767', '#79cebf', '#9cbbff', '#e2a3dd', '#b9cc82'][depth % 5]);
      const layer = kind === 'layer';
      let name = labels[kind];
      if (layer) {
        row.dataset.layer = depth;
        row.classList.toggle('selected', depth === selected);
        const firstKey = keys.find(k => k[1]);
        const pending = edits.get(frame + ':' + depth);
        const id = pending?.character ?? firstKey?.[1];
        name = depth + '   ' + (id ? symbolName(id, pending?.name ?? firstKey?.[3]) : labels.layer);
      }
      const label = make(row, 'button', 'track-name', name);
      label.title = name;
      label.disabled = !layer;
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
        if (layer && !states && (start || edit)) {
          cellNode.classList.add('movable');
          cellNode.dataset.key = n;
        }
        if (edit?.motion) cellNode.classList.add('motion', edit.endpoint ? 'endpoint' : 'between');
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
    const x = event.clientX - host.getBoundingClientRect().left - gutter + host.scrollLeft;
    const n = Math.min(total, Math.max(1, Math.floor(x / cell) + 1));
    if (drag.last === n) return;
    drag.last = n;
    if (drag.from) {
      cursor.classList.toggle('moving', n !== drag.from);
      cursor.style.left = (gutter + (n - 1) * cell) + 'px';
    } else jump(n, drag.depth);
  }
  host.addEventListener('pointerdown', event => {
    if (event.button !== 0 || !total || !event.target.closest('.ticks, .cells')) return;
    const row = event.target.closest('[data-layer]');
    drag = { depth: row ? Number(row.dataset.layer) : undefined, from: Number(event.target.dataset.key) };
    host.setPointerCapture(event.pointerId);
    seek(event);
  });
  host.addEventListener('pointermove', event => { if (drag && host.hasPointerCapture(event.pointerId)) seek(event); });
  host.addEventListener('pointerup', event => {
    if (!drag?.from || !host.hasPointerCapture(event.pointerId)) return;
    seek(event);
    const { from, last, depth } = drag;
    if (last === from) jump(from, depth);
    else moveKey(depth, from, last);
  });
  host.addEventListener('lostpointercapture', () => {
    drag = null;
    cursor.classList.remove('moving');
    highlight();
  });
  host.addEventListener('click', event => {
    const label = event.target.closest('button.track-name');
    if (label) jump(frame, Number(label.parentElement.dataset.layer));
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
      ({ rows, changed, cues } = previewRows(source, edits, sounds, layout, added));
      view = '';
      resize();
      show(n, depth);
    },
    track: depth => rows.find(row => row.kind === 'layer' && row.depth === depth),
    show
  };
}
