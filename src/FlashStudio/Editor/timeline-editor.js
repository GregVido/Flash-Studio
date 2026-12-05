const $ = id => document.getElementById(id);
const host = window.chrome?.webview;
const post = (action, data = {}) => host?.postMessage({ action, ...data });
const stage = $('stage');
const canvas = $('canvas');
const ns = 'http://www.w3.org/2000/svg';
const messages = {
  fr: {
    undo: 'Annuler', redo: 'Rétablir', close: 'Fermer', save: 'Appliquer au SWF', stage: 'Scène',
    fit: 'Ajuster', previous: 'Image précédente', next: 'Image suivante', frame: 'Image',
    play: 'Lire', pause: 'Pause', instances: 'Instances', depth: 'Profondeur', find: 'Nom, type, profondeur…',
    properties: 'Propriétés', select: 'Sélectionnez une instance dans la scène ou la liste.',
    name: 'Nom d’instance', renameHint: 'Le nom peut être utilisé dans les scripts. Vérifiez leurs références après l’avoir modifié.',
    scaleX: 'Échelle X (%)', scaleY: 'Échelle Y (%)', rotation: 'Rotation (°)',
    text: 'Texte initial du symbole', textHint: 'Ce texte est partagé par toutes les instances du symbole.',
    shortcuts: 'Flèches · Déplacer   •   Espace + glisser · Panoramique', loading: 'Chargement de l’image…',
    discardTitle: 'Fermer la timeline ?', discardBody: 'Les modifications de la timeline seront perdues.',
    keep: 'Continuer l’édition', discard: 'Abandonner', unnamed: 'Sans nom', mask: 'Masque', hidden: 'Masquée',
    omitted: n => `${n} éléments ou effets non affichés`,
    frames: (n, fps) => `${n} images · ${fps} i/s`,
    dirty: (n, t) => [n && `${n} instance${n > 1 ? 's modifiées' : ' modifiée'}`,
      t && `${t} texte${t > 1 ? 's modifiés' : ' modifié'}`].filter(Boolean).join(' · '),
  },
  en: {
    undo: 'Undo', redo: 'Redo', close: 'Close', save: 'Apply to SWF', stage: 'Stage',
    fit: 'Fit', previous: 'Previous frame', next: 'Next frame', frame: 'Frame',
    play: 'Play', pause: 'Pause', instances: 'Instances', depth: 'Depth', find: 'Name, type, depth…',
    properties: 'Properties', select: 'Select an instance in the scene or the list.',
    name: 'Instance name', renameHint: 'Scripts may use this name. Check their references after changing it.',
    scaleX: 'Scale X (%)', scaleY: 'Scale Y (%)', rotation: 'Rotation (°)',
    text: 'Symbol’s initial text', textHint: 'All instances of this symbol share this text.',
    shortcuts: 'Arrows · Move   •   Space + drag · Pan', loading: 'Loading frame…',
    discardTitle: 'Close the timeline?', discardBody: 'Your timeline edits will be discarded.',
    keep: 'Keep editing', discard: 'Discard', unnamed: 'Unnamed', mask: 'Mask', hidden: 'Hidden',
    omitted: n => `${n} items or effects omitted`,
    frames: (n, fps) => `${n} frames · ${fps} fps`,
    dirty: (n, t) => [n && `${n} edited instance${n === 1 ? '' : 's'}`,
      t && `${t} edited text${t === 1 ? '' : 's'}`].filter(Boolean).join(' · '),
  },
};

let labels = messages.fr;
let frame = 1, total = 1, fps = 24, current = null, selected = null, ready = false;
let playing = false, timer, saving = false, gesture = null, holdSpace = false;
let artwork, selection, fitView, view;
const layers = new Map(), instances = new Map(), texts = new Map();
const undo = [], redo = [];
const cache = new Map();
let cacheSize = 0;

const key = (depth, index = frame) => `${index}:${depth}`;
const item = () => current?.frame === frame ? current.instances.find(i => i.depth === selected) : null;
const editOf = i => instances.get(key(i.depth));
const position = i => [editOf(i)?.x ?? i.x, editOf(i)?.y ?? i.y];
const matrixOf = i => editOf(i)?.matrix ?? i.matrix;
const nameOf = i => editOf(i)?.name ?? i.name;
const textOf = i => texts.get(i.character)?.text ?? i.text;
const dirty = () => instances.size > 0 || texts.size > 0;
const px = twips => twips / 20;
const twips = pixels => Math.max(-(2 ** 30), Math.min(2 ** 30 - 1, Math.round(pixels * 20)));

function localize(locale) {
  document.documentElement.lang = locale;
  labels = messages[locale] ?? messages.en;
  for (const element of document.querySelectorAll('[data-label]')) {
    element.textContent = labels[element.dataset.label];
  }
  for (const element of document.querySelectorAll('[data-title]')) {
    element.title = labels[element.dataset.title];
    element.setAttribute('aria-label', element.title);
  }
  $('search').placeholder = labels.find;
}

function state(message = '', error = false) {
  $('status').classList.toggle('error', error);
  $('status').textContent = message || (dirty() ? labels.dirty(instances.size, texts.size) : '');
  $('save').disabled = saving || !dirty();
  $('undo').disabled = saving || !undo.length;
  $('redo').disabled = saving || !redo.length;
  $('play').disabled = saving || total < 2;
  $('previous').disabled = saving || frame <= 1;
  $('next').disabled = saving || frame >= total;
  $('frame').disabled = saving;
  $('seek').disabled = saving;
  $('fields').inert = saving;
}

function changed() {
  post('dirty', { value: dirty() });
  state();
}

function apply(change, value) {
  const { target, id } = change;
  if (value) target.set(id, value);
  else target.delete(id);
}

function record(target, id, before, after) {
  if (JSON.stringify(before) === JSON.stringify(after)) return;
  const change = { target, id, before, after, frame, selected };
  apply(change, after);
  undo.push(change);
  if (undo.length > 200) undo.shift();
  redo.length = 0;
  changed();
}

function history(from, to, restore) {
  if (saving || !from.length) return;
  setPlaying(false);
  const change = from.pop();
  apply(change, change[restore]);
  to.push(change);
  selected = change.selected;
  if (frame !== change.frame) request(change.frame);
  else if (current) present(current, false);
  changed();
}

function normalized(i, fields) {
  const edit = { ...fields, frame, depth: i.depth };
  if (edit.x === i.x && edit.y === i.y) {
    delete edit.x;
    delete edit.y;
  }
  if (edit.name === i.name) delete edit.name;
  if (edit.matrix?.every((value, index) => value === i.matrix[index])) delete edit.matrix;
  return 'x' in edit || 'name' in edit || 'matrix' in edit ? edit : undefined;
}

function updateSelected(fields) {
  const i = item();
  if (!i || saving) return;
  const prior = editOf(i);
  record(instances, key(i.depth), prior, normalized(i, { ...prior, ...fields }));
  refreshLayer(i);
  if ('name' in fields) showList();
  showFields();
  showSelection();
}

function remember(data) {
  const size = data.svg.length * 2;
  if (size > 8 * 1024 * 1024) return;
  if (cache.has(data.frame)) cacheSize -= cache.get(data.frame).svg.length * 2;
  cache.delete(data.frame);
  cache.set(data.frame, data);
  cacheSize += size;
  while (cache.size > 16 || cacheSize > 16 * 1024 * 1024) {
    const oldest = cache.keys().next().value;
    cacheSize -= cache.get(oldest).svg.length * 2;
    cache.delete(oldest);
  }
}

function request(number) {
  if (!ready || saving || !Number.isFinite(number)) return;
  if (gesture) endGesture(false);
  frame = Math.max(1, Math.min(total, Math.round(number)));
  $('frame').value = frame;
  $('seek').value = frame;
  $('total').value = `/ ${total}`;
  state();
  if (current?.frame === frame) {
    if (playing) schedule();
    return;
  }
  if (cache.has(frame)) {
    const data = cache.get(frame);
    remember(data);
    present(data, !view);
  } else {
    $('stage-status').textContent = labels.loading;
    showFields();
    post('frame', { frame });
  }
}

function present(data, resetView) {
  current = data;
  const parsed = new DOMParser().parseFromString(data.svg, 'image/svg+xml').documentElement;
  if (parsed.localName !== 'svg') {
    stage.replaceChildren();
    $('stage-status').textContent = labels.omitted(1);
    showList();
    showFields();
    return;
  }
  const [x, y, width, height] = parsed.getAttribute('viewBox').split(/\s+/).map(Number);
  const margin = Math.max(32, Math.max(width, height) * 0.08);
  fitView = { x: x - margin, y: y - margin, width: width + margin * 2, height: height + margin * 2 };
  if (resetView) view = { ...fitView };
  artwork = document.createElementNS(ns, 'g');
  artwork.replaceChildren(...Array.from(parsed.children, node => document.importNode(node, true)));
  selection = document.createElementNS(ns, 'rect');
  selection.setAttribute('fill', 'none');
  selection.setAttribute('vector-effect', 'non-scaling-stroke');
  selection.setAttribute('stroke', '#63cbea');
  selection.setAttribute('stroke-width', '1.5');
  selection.setAttribute('stroke-dasharray', '4 2');
  selection.setAttribute('pointer-events', 'none');
  selection.style.display = 'none';
  stage.replaceChildren(artwork, selection);
  layers.clear();
  for (const node of artwork.querySelectorAll('[data-depth], [data-mask-depth]')) {
    layers.set(Number(node.dataset.depth ?? node.dataset.maskDepth), node);
  }
  for (const i of data.instances) {
    refreshLayer(i);
    if (texts.has(i.character)) refreshText(i);
  }
  $('stage-status').textContent = data.omitted ? labels.omitted(data.omitted) : '';
  drawView();
  showList();
  showFields();
  showSelection();
  if (playing) schedule();
}

function refreshLayer(i, point = position(i)) {
  const node = layers.get(i.depth)?.firstElementChild;
  if (node) node.setAttribute('transform', `matrix(${[...matrixOf(i), ...point].join(' ')})`);
}

function refreshText(i) {
  const field = layers.get(i.depth)?.querySelector('text[data-line-step]');
  if (!field) return;
  const value = textOf(i).slice(0, 16384);
  const x = field.getAttribute('x');
  const lineHeight = Number(field.dataset.lineStep);
  const firstLine = Number(field.getAttribute('y'));
  const lines = value.split(/\r\n|\n|\r/).slice(0, 150);
  field.replaceChildren(...lines.map((line, index) => {
    const span = document.createElementNS(ns, 'tspan');
    span.setAttribute('x', x);
    span.setAttribute('y', firstLine + index * lineHeight);
    span.textContent = line;
    return span;
  }));
}

function showSelection(point) {
  if (!selection || !view) return;
  const i = item();
  selection.style.display = i ? '' : 'none';
  if (!i) return;
  const [x, y] = point ?? position(i);
  const node = layers.get(i.depth);
  const box = node?.getBBox();
  const visible = box && (box.width > 0 || box.height > 0);
  const minimum = 5 * view.width / Math.max(1, canvas.clientWidth);
  selection.setAttribute('x', visible ? box.x : x - minimum);
  selection.setAttribute('y', visible ? box.y : y - minimum);
  selection.setAttribute('width', visible ? Math.max(box.width, minimum) : minimum * 2);
  selection.setAttribute('height', visible ? Math.max(box.height, minimum) : minimum * 2);
}

function showList() {
  if (current?.frame !== frame) return;
  const list = $('instances');
  const offset = list.scrollTop;
  const query = $('search').value.trim().toLocaleLowerCase();
  const visible = current.instances.filter(i => !query ||
    `${nameOf(i)} ${i.symbol ?? ''} ${i.type ?? ''} #${i.character} ${i.depth}`.toLocaleLowerCase().includes(query));
  const fragment = document.createDocumentFragment();
  for (const i of visible) {
    const button = document.createElement('button');
    button.className = 'instance';
    button.dataset.depth = i.depth;
    button.setAttribute('aria-pressed', i.depth === selected);
    const depth = document.createElement('span');
    depth.className = 'depth';
    depth.textContent = i.depth;
    const identity = document.createElement('span');
    const name = document.createElement('strong');
    name.textContent = nameOf(i) || i.symbol || labels.unnamed;
    const type = document.createElement('small');
    type.textContent = [`${i.type ?? ''} #${i.character}`, i.mask && labels.mask, !i.visible && labels.hidden]
      .filter(Boolean).join(' · ');
    button.title = `${name.textContent} · ${type.textContent}`;
    identity.append(name, type);
    button.append(depth, identity);
    fragment.append(button);
  }
  list.replaceChildren(fragment);
  list.scrollTop = offset;
  $('count').value = query ? `${visible.length} / ${current.instances.length}` : current.instances.length;
}

function showFields() {
  const i = item();
  $('empty').hidden = Boolean(i);
  $('fields').hidden = !i;
  if (!i) return;
  $('identity').value = `${i.type ?? ''} #${i.character} · ${labels.depth} ${i.depth}`;
  $('name').value = nameOf(i);
  const [x, y] = position(i);
  $('x').value = px(x);
  $('y').value = px(y);
  const [a, b, c, d] = matrixOf(i);
  const sign = a * d - b * c < 0 ? -1 : 1;
  $('scaleX').value = Number((Math.hypot(a, b) * 100).toFixed(3));
  $('scaleY').value = Number((Math.hypot(c, d) * 100 * sign).toFixed(3));
  $('rotation').value = Number((Math.atan2(b, a) * 180 / Math.PI).toFixed(3));
  $('text-box').hidden = typeof i.text !== 'string';
  $('text').value = textOf(i) ?? '';
}

function select(depth, reveal = false) {
  selected = depth;
  const list = $('instances');
  for (const button of list.children) {
    const active = Number(button.dataset.depth) === depth;
    button.setAttribute('aria-pressed', active);
    if (active && reveal) button.scrollIntoView({ block: 'nearest' });
  }
  showFields();
  showSelection();
}

function drawView() {
  if (!view) return;
  stage.setAttribute('viewBox', `${view.x} ${view.y} ${view.width} ${view.height}`);
  const scale = stage.getScreenCTM()?.a;
  $('zoom').value = scale ? `${Math.round(scale * 2000)} %` : '';
}

function point(clientX, clientY) {
  const matrix = stage.getScreenCTM();
  return matrix ? new DOMPoint(clientX, clientY).matrixTransform(matrix.inverse()) : null;
}

function zoom(factor, origin) {
  if (!view || !fitView) return;
  const width = Math.max(fitView.width / 32, Math.min(fitView.width * 16, view.width / factor));
  const ratio = width / view.width;
  const p = origin ?? { x: view.x + view.width / 2, y: view.y + view.height / 2 };
  view = { x: p.x + (view.x - p.x) * ratio, y: p.y + (view.y - p.y) * ratio, width, height: view.height * ratio };
  drawView();
  showSelection();
}

function schedule() {
  clearTimeout(timer);
  if (playing) timer = setTimeout(() => request(frame % total + 1), 1000 / fps);
}

function setPlaying(value) {
  playing = value;
  $('play').textContent = playing ? labels.pause : labels.play;
  clearTimeout(timer);
  if (playing && current?.frame === frame) schedule();
}

function endGesture(commit) {
  if (!gesture) return;
  const drag = gesture;
  gesture = null;
  if (canvas.hasPointerCapture(drag.pointer)) canvas.releasePointerCapture(drag.pointer);
  if (!drag.item) return;
  if (commit && drag.next) updateSelected({ x: drag.next[0], y: drag.next[1] });
  else {
    refreshLayer(drag.item);
    showFields();
    showSelection();
  }
}

canvas.addEventListener('pointerdown', event => {
  if (!view || saving || (event.button !== 0 && event.button !== 1)) return;
  const p = point(event.clientX, event.clientY);
  if (!p) return;
  // Commit an inspector field before starting a gesture.
  canvas.focus({ preventScroll: true });
  setPlaying(false);
  if (event.button === 1 || holdSpace) {
    gesture = { pointer: event.pointerId, pan: true, clientX: event.clientX, clientY: event.clientY,
      scale: stage.getScreenCTM().a, view: { ...view } };
  } else if (current?.frame === frame) {
    const node = event.target.closest('[data-depth]');
    if (node) select(Number(node.dataset.depth), true);
    const i = item();
    if (!i || (!node && layers.get(i.depth)?.dataset.depth !== undefined)) return;
    gesture = { pointer: event.pointerId, item: i, point: p, origin: position(i) };
  }
  if (gesture) {
    canvas.setPointerCapture(event.pointerId);
    event.preventDefault();
  }
});
canvas.addEventListener('pointermove', event => {
  if (gesture?.pointer !== event.pointerId) return;
  if (gesture.pan) {
    const { view: initial, scale, clientX, clientY } = gesture;
    view.x = initial.x - (event.clientX - clientX) / scale;
    view.y = initial.y - (event.clientY - clientY) / scale;
    drawView();
    return;
  }
  const p = point(event.clientX, event.clientY);
  if (!p) return;
  const { item: i, point: start, origin } = gesture;
  gesture.next = [twips(px(origin[0] + p.x - start.x)), twips(px(origin[1] + p.y - start.y))];
  refreshLayer(i, gesture.next);
  $('x').value = px(gesture.next[0]);
  $('y').value = px(gesture.next[1]);
  showSelection(gesture.next);
});
canvas.addEventListener('pointerup', event => { if (gesture?.pointer === event.pointerId) endGesture(true); });
canvas.addEventListener('lostpointercapture', event => { if (gesture?.pointer === event.pointerId) endGesture(false); });
canvas.addEventListener('wheel', event => {
  if (!view || gesture) return;
  event.preventDefault();
  zoom(event.deltaY < 0 ? 1.18 : 1 / 1.18, point(event.clientX, event.clientY));
}, { passive: false });
new ResizeObserver(drawView).observe(canvas);

$('instances').addEventListener('click', event => {
  const row = event.target.closest('[data-depth]');
  if (row && current?.frame === frame && !saving) {
    setPlaying(false);
    select(Number(row.dataset.depth));
  }
});
$('fields').addEventListener('focusin', () => setPlaying(false));
$('search').addEventListener('input', showList);
$('name').addEventListener('change', event => updateSelected({ name: event.target.value }));
for (const axis of ['x', 'y']) {
  $(axis).addEventListener('change', event => {
    const i = item();
    if (!i) return;
    if (!Number.isFinite(event.target.valueAsNumber)) { showFields(); return; }
    const [x, y] = position(i);
    updateSelected({ x, y, [axis]: twips(event.target.valueAsNumber) });
  });
}
for (const field of ['scaleX', 'scaleY', 'rotation']) {
  $(field).addEventListener('change', event => {
    const i = item(), value = event.target.valueAsNumber;
    if (!i || !Number.isFinite(value)) { showFields(); return; }
    let [a, b, c, d] = matrixOf(i);
    const angle = Math.atan2(b, a);
    const scale = Math.max(-1000000, Math.min(1000000, value)) / 100;
    if (field === 'rotation') {
      const delta = value % 360 * Math.PI / 180 - angle;
      const cos = Math.cos(delta), sin = Math.sin(delta);
      [a, b, c, d] = [cos * a - sin * b, sin * a + cos * b, cos * c - sin * d, sin * c + cos * d];
    } else if (field === 'scaleX') {
      const length = Math.hypot(a, b);
      [a, b] = length ? [a * scale / length, b * scale / length] : [scale, 0];
    } else {
      const sign = a * d - b * c < 0 ? -1 : 1;
      const length = Math.hypot(c, d) * sign;
      [c, d] = length ? [c * scale / length, d * scale / length] : [-Math.sin(angle) * scale, Math.cos(angle) * scale];
    }
    const matrix = [a, b, c, d].map(component => Math.round(component * 65536) / 65536);
    if (matrix.some(component => component < -16384 || component >= 16384)) { showFields(); return; }
    updateSelected({ matrix });
  });
}
$('text').addEventListener('change', event => {
  const i = item();
  if (!i || saving) return;
  const text = event.target.value;
  record(texts, i.character, texts.get(i.character), text === i.text ? undefined : { character: i.character, text });
  for (const other of current.instances) if (other.character === i.character) refreshText(other);
  showSelection();
});
$('previous').onclick = () => { setPlaying(false); request(frame - 1); };
$('next').onclick = () => { setPlaying(false); request(frame + 1); };
$('play').onclick = () => setPlaying(!playing);
$('seek').oninput = event => { setPlaying(false); request(event.target.valueAsNumber); };
$('frame').onchange = event => {
  setPlaying(false);
  request(Number.isFinite(event.target.valueAsNumber) ? event.target.valueAsNumber : frame);
};
$('zoom-in').onclick = () => zoom(1.25);
$('zoom-out').onclick = () => zoom(0.8);
$('fit').onclick = () => { if (fitView) { view = { ...fitView }; drawView(); showSelection(); } };
$('undo').onclick = () => history(undo, redo, 'before');
$('redo').onclick = () => history(redo, undo, 'after');

function close() {
  document.activeElement?.blur();
  if (saving) return;
  setPlaying(false);
  if (dirty()) $('discard').showModal();
  else post('close');
}

function save() {
  document.activeElement?.blur();
  if (saving || !dirty()) return;
  setPlaying(false);
  saving = true;
  state();
  post('save', { frame, instances: [...instances.values()], texts: [...texts.values()] });
}

$('close').onclick = close;
$('keep').onclick = () => $('discard').close();
$('discard-edits').onclick = () => post('close');
$('save').onclick = save;

document.addEventListener('keydown', event => {
  if (event.ctrlKey && event.key.toLowerCase() === 's') {
    event.preventDefault();
    save();
  }
  if (event.target.matches('input, textarea, button') || saving || $('discard').open) return;
  if (event.key === ' ') {
    holdSpace = true;
    event.preventDefault();
  }
  if (event.ctrlKey && event.key.toLowerCase() === 'z') {
    event.preventDefault();
    if (event.shiftKey) history(redo, undo, 'after');
    else history(undo, redo, 'before');
  }
  if (event.ctrlKey && event.key.toLowerCase() === 'y') {
    event.preventDefault();
    history(redo, undo, 'after');
  }
  const directions = { ArrowLeft: [-1, 0], ArrowRight: [1, 0], ArrowUp: [0, -1], ArrowDown: [0, 1] };
  const direction = directions[event.key];
  const i = item();
  if (direction && i && !gesture) {
    event.preventDefault();
    setPlaying(false);
    const [x, y] = position(i);
    const step = event.shiftKey ? 10 : 1;
    updateSelected({ x: twips(px(x) + direction[0] * step), y: twips(px(y) + direction[1] * step) });
  }
});
document.addEventListener('keyup', event => { if (event.key === ' ') holdSpace = false; });
window.addEventListener('blur', () => { holdSpace = false; });

host?.addEventListener('message', ({ data }) => {
  switch (data.action) {
    case 'open':
      localize(data.locale);
      $('title').textContent = data.title;
      total = data.count;
      fps = data.fps;
      $('metadata').textContent = labels.frames(total, fps);
      $('frame').max = $('seek').max = total;
      ready = true;
      request(data.frame);
      break;
    case 'frame':
      remember(data);
      if (frame === data.frame) present(data, !view);
      break;
    case 'frame-error':
      if (frame === data.frame) {
        setPlaying(false);
        $('stage-status').textContent = data.message;
      }
      break;
    case 'theme':
      document.documentElement.dataset.theme = data.value;
      break;
    case 'state':
      saving = data.saving;
      state(data.message, data.error);
      break;
    case 'request-close':
      close();
      break;
  }
});
localize('fr');
post('ready');
