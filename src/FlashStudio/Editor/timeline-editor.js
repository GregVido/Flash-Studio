import { timelineStrip, keyAt, authoredAt, snapshotKey } from './timeline-strip.js';
import { angleBetween, rotate, interpolate, ease, pathSampler } from './timeline-motion.js';
import { selectCells, offsets, retimePlan } from './timeline-selection.js';
import { movePoint, splitNear, poseSampler, pathHandles } from './timeline-path.js';
import { curveEditor, geometry, validGuide } from './timeline-curves.js';
import { initPanels, physicalDepths } from './timeline-panels.js';
import { initDocks } from './timeline-docks.js';

const $ = id => document.getElementById(id);
const host = window.chrome?.webview;
const post = (action, data = {}) => host?.postMessage({ action, ...data });
const stage = $('stage');
const canvas = $('canvas');
const ns = 'http://www.w3.org/2000/svg';
const messages = {
  fr: {
    floatPanel: 'Détacher', dockPanel: 'Rattacher', resetDock: 'Réinitialiser la disposition',
    dragPanel: 'Glisser vers un bord pour ancrer · Double-clic pour détacher ou rattacher',
    swapPanel: 'Changer de côté', swapRows: 'Inverser les panneaux', timePanel: 'Timeline',
    pathTool: 'Modifier la trajectoire sur la scène (P)', pathHint: 'Double-clic sur le tracé pour ajouter un point · Suppr pour le retirer · Maj pour aligner',
    selectedCells: n => n+' cellules sélectionnées',
    resize: 'Glisser pour redimensionner · Double-clic pour réinitialiser', apply: 'Appliquer',
    folderTitle: 'Dossier de calques', folderName: 'Nom du dossier', ungroup: 'Dégrouper',
    folderInfo: 'Le dossier regroupe les lignes de cette plage sans changer leur ordre. Les dossiers et guides sont conservés sur ce PC.',
    through: 'Jusqu’au calque', badFolder: 'Choisis un nom de dossier.',
    maskTitle: 'Calque de masque', maskInfo: 'La forme sélectionnée révèle les calques de la plage. Le masque sera placé sous les calques masqués dans l’ordre des profondeurs SWF.',
    maskOff: 'Retirer le masque', needLayers: 'Ajoute une autre couche à masquer.', maskTarget: 'Masquer jusqu’au calque',
    guideTitle: 'Guide de mouvement', guideLabel: 'Guide', keepGuide: 'Conserver ce guide sur le calque',
    removeGuide: 'Retirer le guide', custom: 'Personnalisé', curveTitle: 'Progression', pathTitle: 'Trajectoire',
    knot: '＋ Point', removeKnot: 'Retirer le point intermédiaire sélectionné', straight: 'Ligne droite',
    pathHelp: 'Déplace les points et les poignées. Maintiens Maj pour aligner les tangentes. Les repères sont espacés à temps égal.',
    timeHelp: 'Temps en abscisse, progression en ordonnée. Déplace les poignées pour régler la vitesse.',
    guideNote: 'Le guide reste invisible à la lecture. Utilise Interpolation pour appliquer son tracé au mouvement.',
    hide: 'Masquer dans l’éditeur', hideOff: 'Afficher le calque', lock: 'Verrouiller', lockOff: 'Déverrouiller',
    raise: 'Monter le calque', lower: 'Descendre le calque', copyKeys: 'Copier les images (Ctrl+C) · Maj+clic pour étendre',
    pasteKeys: 'Coller les images (Ctrl+V)', copied: n => n + ' image(s) copiée(s)', tooLong: 'Pas assez d’images disponibles.',
    blocked: 'Calque masqué ou verrouillé.', maskBoundary: 'Déplacement impossible à travers un masque.',
    onion: 'Pelure d’oignon · avant en bleu, après en orange', ghosts: 'Pelure d’oignon', radius: 'Images de chaque côté',
    morph: 'Forme', morphHint: 'Interpoler vers une autre forme de la bibliothèque', target: 'Forme d’arrivée',
    morphTitle: 'Interpolation de forme', morphNote: 'Les contours et les styles doivent être compatibles. Le SWF conserve une forme interpolée native.',
    invalidMorph: 'Vérifiez que les deux formes ont des tracés et des styles compatibles.', checking: 'Vérification des formes…',
    interpolated: 'Interpolation de forme', pasteMask: 'Les masques ne peuvent pas être remplacés par collage.',
    states: ['Repos', 'Survol', 'Pressé', 'Zone active'], buttonInfo: 'Bouton · 4 états indépendants',
    newLayer: 'Calque', addLayerHint: 'Ajouter un calque vide. Placez une ressource pour le conserver dans le SWF.',
    removeLayer: 'Supprimer le calque', addKey: 'Image clé', keyHint: 'Insérer une image clé (F6)',
    tween: 'Interpolation', tweenHint: 'Créer une interpolation de mouvement', dragHint: 'Ctrl+clic · Maj+clic',
    layout: 'Calques ou clés modifiés', layerReady: 'Calque vide. Ajoutez une ressource pour le conserver dans le SWF.',
    conflict: 'Déplacement impossible. Vérifie les clés voisines et les calques verrouillés.',
    pathConflict: 'Le tracé ne correspond plus aux clés. Recrée l’interpolation pour le relier.',
    motionTitle: 'Interpolation de mouvement', endFrame: 'Image de fin', ease: 'Rythme', linear: 'Linéaire',
    easeIn: 'Accélération', easeOut: 'Décélération', smooth: 'Départ et arrêt doux', turn: 'Rotation relative (°)',
    scale: 'Taille relative (%)', motionNote: 'Définissez la position finale. Le SWF conserve le mouvement image par image.',
    createMotion: 'Créer l’interpolation', limit: 'Une autre clé ou une autre ressource interrompt cette plage.',
    noTarget: 'Ajoutez une deuxième forme à la bibliothèque pour créer une interpolation de forme.',
    overwrite: 'Remplacer les transformations des clés intermédiaires',
    layer: 'Calques', sound: 'Sons', labels: 'Étiquettes', actions: 'Actions', empty: 'Image vide',
    narrow: 'Rétrécir les images', widen: 'Élargir les images',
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
    addSymbol: 'Ajouter une ressource…', addSymbolHint: 'Ajouter une ressource de la bibliothèque (I)',
    addFrame: '+ Image vide', addFrameHint: 'Ajouter une image vide à la fin (F7)',
    editSymbol: 'Éditer la forme', editSymbolHint: 'Ouvrir l’éditeur de formes (E)',
    removeInstance: 'Retirer de l’image', removeHint: 'Retirer l’instance de cette image (Suppr)',
    placementHint: 'Cliquez dans la scène pour placer la ressource. Échap pour annuler.',
    noSymbols: 'Aucune ressource ne correspond à la recherche.',
    category: 'Catégorie', all: 'Toutes les catégories', frameSounds: 'Sons de l’image',
    hear: 'Écouter', loops: 'Lectures', soundAdded: n => `${n} son${n > 1 ? 's' : ''} ajouté${n > 1 ? 's' : ''}`,
    cancel: 'Annuler', shapeChanged: 'Forme modifiée', frameAdded: n => `${n} image${n === 1 ? '' : 's'} ajoutée${n === 1 ? '' : 's'}`,
    noDepth: 'Aucune profondeur disponible sur cette image.',
    frames: (n, fps) => `${n} images · ${fps} i/s`,
    dirty: (n, t) => [n && `${n} instance${n > 1 ? 's modifiées' : ' modifiée'}`,
      t && `${t} texte${t > 1 ? 's modifiés' : ' modifié'}`].filter(Boolean).join(' · '),
  },
  en: {
    floatPanel: 'Undock', dockPanel: 'Dock', resetDock: 'Reset layout',
    dragPanel: 'Drag to an edge to dock · Double-click to float or dock',
    swapPanel: 'Switch sides', swapRows: 'Swap panels', timePanel: 'Timeline',
    pathTool: 'Edit path on stage (P)', pathHint: 'Double-click the path to add a point · Delete to remove · Shift to align',
    selectedCells: n => n+' cells selected',
    resize: 'Drag to resize · Double-click to reset', apply: 'Apply',
    folderTitle: 'Layer folder', folderName: 'Folder name', ungroup: 'Ungroup',
    folderInfo: 'Group the rows in this range without changing their order. Folders and guides are stored on this PC.',
    through: 'Through layer', badFolder: 'Choose a folder name.',
    maskTitle: 'Mask layer', maskInfo: 'The selected shape reveals the layers in this range. Its SWF display depth will be below the masked layers.',
    maskOff: 'Remove mask', needLayers: 'Add another layer to mask.', maskTarget: 'Mask through layer',
    guideTitle: 'Motion guide', guideLabel: 'Guide', keepGuide: 'Keep this guide on the layer',
    removeGuide: 'Remove guide', custom: 'Custom', curveTitle: 'Progress', pathTitle: 'Motion path',
    knot: '＋ Point', removeKnot: 'Remove the selected intermediate point', straight: 'Straight line',
    pathHelp: 'Drag the points and handles. Hold Shift to align tangents. The dots show positions at equal time intervals.',
    timeHelp: 'Time runs horizontally and progress vertically. Drag the handles to adjust speed.',
    guideNote: 'Guides stay hidden during playback. Choose Tween to apply this path to the motion.',
    hide: 'Hide in editor', hideOff: 'Show layer', lock: 'Lock layer', lockOff: 'Unlock layer',
    raise: 'Move layer up', lower: 'Move layer down', copyKeys: 'Copy frames (Ctrl+C) · Shift+click to extend',
    pasteKeys: 'Paste frames (Ctrl+V)', copied: n => n + ' frame(s) copied', tooLong: 'Not enough frames available.',
    blocked: 'Layer is hidden or locked.', maskBoundary: 'Cannot move a layer across a mask.',
    onion: 'Onion skin · earlier frames in blue, later frames in orange', ghosts: 'Onion skin', radius: 'Frames on each side',
    morph: 'Shape', morphHint: 'Tween into another shape from the library', target: 'Target shape',
    morphTitle: 'Shape tween', morphNote: 'The paths and styles must be compatible. SWF stores a native morph shape.',
    invalidMorph: 'Check that the two shapes have compatible paths and styles.', checking: 'Checking shapes…',
    interpolated: 'Shape tween', pasteMask: 'Pasting over a mask is not supported.',
    states: ['Up', 'Over', 'Down', 'Hit'], buttonInfo: 'Button · 4 independent states',
    newLayer: 'Layer', addLayerHint: 'Add an empty layer. Place an asset to keep it in the SWF.',
    removeLayer: 'Delete layer', addKey: 'Keyframe', keyHint: 'Insert a keyframe (F6)',
    tween: 'Tween', tweenHint: 'Create a motion tween', dragHint: 'Ctrl+click · Shift+click',
    layout: 'Edited layers or keys', layerReady: 'Empty layer. Place an asset to keep it in the SWF.',
    conflict: 'Cannot move these keys. Check adjacent keys and locked layers.',
    pathConflict: 'The path no longer matches the keys. Recreate the tween to link it again.',
    motionTitle: 'Motion tween', endFrame: 'End frame', ease: 'Easing', linear: 'Linear',
    easeIn: 'Ease in', easeOut: 'Ease out', smooth: 'Ease in and out', turn: 'Relative rotation (°)',
    scale: 'Relative size (%)', motionNote: 'Set the final position. The SWF stores the motion frame by frame.',
    createMotion: 'Create tween', limit: 'Another key or asset interrupts this range.',
    noTarget: 'Add a second shape to the library to create a shape tween.',
    overwrite: 'Replace transforms on intermediate keys',
    layer: 'Layers', sound: 'Sounds', labels: 'Labels', actions: 'Actions', empty: 'Blank frame',
    narrow: 'Narrow frame cells', widen: 'Widen frame cells',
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
    addSymbol: 'Add resource…', addSymbolHint: 'Add a resource from the library (I)',
    addFrame: '+ Blank frame', addFrameHint: 'Append a blank frame (F7)',
    editSymbol: 'Edit shape', editSymbolHint: 'Open the shape editor (E)',
    removeInstance: 'Remove from frame', removeHint: 'Remove the instance from this frame (Delete)',
    placementHint: 'Click the stage to place the resource. Press Esc to cancel.',
    noSymbols: 'No resources match the search.',
    category: 'Category', all: 'All categories', frameSounds: 'Frame sounds',
    hear: 'Preview', loops: 'Play count', soundAdded: n => `${n} added sound${n !== 1 ? 's' : ''}`,
    cancel: 'Cancel', shapeChanged: 'Shape edited', frameAdded: n => `${n} added frame${n === 1 ? '' : 's'}`,
    noDepth: 'No display depth is available on this frame.',
    frames: (n, fps) => `${n} frames · ${fps} fps`,
    dirty: (n, t) => [n && `${n} edited instance${n === 1 ? '' : 's'}`,
      t && `${t} edited text${t === 1 ? '' : 's'}`].filter(Boolean).join(' · '),
  },
};

let labels = messages.fr;
let frame = 1, total = 1, fps = 24, current = null, selected = null, ready = false;
let originalTotal = 1, drawingChanged = false, placement = null;
let playing = false, timer, saving = false, gesture = null, holdSpace = false;
let artwork, selection, fitView, view;
const layers = new Map(), instances = new Map(), texts = new Map();
const frameEdits = new Map(), symbols = new Map(), symbolImages = new Map();
const sounds = new Map();
const layout = new Map(), newLayers = new Map(), original = new Map();
let buttonMode = false, revision = 0, previewFrames = 1;
const structural = () => buttonMode ? [] : [...layout.values()];
const order = new Map(), hidden = new Set(), locked = new Set();
const folders = new Map(), guides = new Map(), folded = new Set(), hiddenGuides = new Set(), masks = new Map();
const curves = curveEditor();
let initialDesign = '', designDirty = false;
const nativeMasks = new Set();
const isMask = d => masks.has(d) ? !!masks.get(d).end : nativeMasks.has(d);
const blocked = depth => hidden.has(depth) || locked.has(depth);
const controls = { cells:new Map(), selectionVersion:0, order, hidden, locked, blocked, toggle: toggleLayer, reorder: moveLayer,
  folders, guides, folded, hiddenGuides, isMask, folderAction, guideAction, editGuide,
  allFlagged: (folder, flags) => members(folder).every(d => flags.has(d)) };
let clipboard, onion = false;
const pendingGhosts = new Set(), requestedGhosts = new Set();
let ghostCenter;
let anchor;
function setCells(cells = new Map(), origin) {
  controls.cells = cells;
  controls.selectionVersion++;
  anchor = origin;
}
const timeline = timelineStrip($('frame-strip'), symbols, instances, sounds, (number, depth, extend, toggle) => {
  if (!ready || saving) return;
  cancelPlacement();
  setPlaying(false);
  if (depth) {
    const point = {depth,frame:number};
    const start = extend ? anchor ?? {depth:selected ?? depth,frame} : point;
    const next = selectCells(controls.cells,start,point,timeline.visibleDepths(),extend,toggle);
    if (!next) return state(labels.limit,true);
    setCells(next,start);
  } else setCells();
  if (depth !== undefined && depth !== selected) select(depth, true, false, true);
  request(number);
}, layout, newLayers, moveKey, controls);
let nextCue = 0, pendingSound, activeSound;
const waitingSymbols = new Set();
const undo = [], redo = [];
const cache = new Map();
let cacheSize = 0;

const key = (depth, index = frame) => `${index}:${depth}`;
const editOf = i => instances.get(key(i.depth));
// Rebuild the placement index only on edit, never on a playback tick.
const perFrame = new Map();
const placed = () => Array.from(perFrame.get(frame)?.values() ?? [], edit => {
    const meta = symbols.get(edit.character);
    return { ...meta, depth: edit.depth, matrix: [1, 0, 0, 1], x: 0, y: 0, name: '',
      symbol: meta?.name, visible: true, character: edit.character };
  });
const displayed = () => current?.frame === frame ? [...current.instances.filter(i => !editOf(i)?.remove && !editOf(i)?.character), ...placed()] : [];
const item = () => displayed().find(i => i.depth === selected);
const position = i => [editOf(i)?.x ?? i.x, editOf(i)?.y ?? i.y];
const matrixOf = i => editOf(i)?.matrix ?? i.matrix;
const nameOf = i => editOf(i)?.name ?? i.name;
const textOf = i => texts.get(i.character)?.text ?? i.text;
const added = () => frameEdits.get('added') ?? 0;
const dirty = () => instances.size > 0 || texts.size > 0 || sounds.size > 0 || added() > 0 || drawingChanged ||
  layout.size > 0 || order.size > 0 || masks.size > 0 || designDirty;
const px = twips => twips / 20;
const twips = pixels => Math.max(-(2 ** 30), Math.min(2 ** 30 - 1, Math.round(pixels * 20)));

function localize(locale) {
  document.documentElement.lang = locale;
  labels = messages[locale] ?? messages.en;
  initDocks(labels);
  for (const element of document.querySelectorAll('[data-label]')) {
    element.textContent = labels[element.dataset.label];
  }
  for (const element of document.querySelectorAll('[data-title]')) {
    element.title = labels[element.dataset.title];
    element.setAttribute('aria-label', element.title);
  }
  $('search').placeholder = labels.find;
  $('symbol-search').placeholder = labels.find;
}

function state(message = '', error = false) {
  $('status').classList.toggle('error', error);
  $('status').textContent = message || (placement ? labels.placementHint : [
    controls.cells.size > 1 && labels.selectedCells(controls.cells.size),
    labels.dirty(instances.size, texts.size), added() && labels.frameAdded(added()), sounds.size && labels.soundAdded(sounds.size),
    drawingChanged && labels.shapeChanged, (layout.size || order.size || masks.size || designDirty) && labels.layout
  ].filter(Boolean).join(' · '));
  $('save').disabled = saving || !dirty();
  $('undo').disabled = saving || !undo.length;
  $('redo').disabled = saving || !redo.length;
  $('play').disabled = saving || total < 2;
  $('previous').disabled = saving || frame <= 1;
  $('next').disabled = saving || frame >= total;
  $('frame').disabled = saving;
  $('seek').disabled = saving;
  $('fields').inert = saving;
  $('add-symbol').disabled = saving || current?.frame !== frame;
  $('add-frame').disabled = saving || !ready || total >= 65535;
  toolState();
}

function toolState() {
  const active = !saving && ready && current?.frame === frame;
  const editable = active && !blocked(selected);
  const depths = timeline.depths(), index = depths.indexOf(selected);
  $('fields').inert = !editable;
  $('raise').disabled = !editable || index < 1;
  $('lower').disabled = !editable || index < 0 || index === depths.length - 1;
  $('copy-keys').disabled = !active || index < 0 || (!item() && !controls.cells.size);
  $('paste-keys').disabled = !editable || index < 0 || !clipboard;
  $('new-layer').disabled = !active;
  $('folder').disabled = !active || index < 0;
  const activeItem = item(), edit = activeItem && editOf(activeItem);
  $('edit-path').hidden = buttonMode;
  $('edit-path').disabled = buttonMode || !editable || (!activeItem && !guides.has(selected));
  $('mask').disabled = buttonMode || !editable || index < 0 || (!isMask(selected) &&
    !activeItem?.editable && !activeItem?.type?.startsWith('DefineMorphShape'));
  $('mask').setAttribute('aria-pressed', !!isMask(selected));
  $('guide').disabled = buttonMode || !editable || index < 0 || (!activeItem && !guides.has(selected));
  $('guide').setAttribute('aria-pressed', guides.has(selected));
  $('drop-layer').disabled = !editable || index < 0;
  $('add-key').disabled = buttonMode || !editable || (!item() && !previousPose()) || !!instances.get(key(selected)) ||
    keyAt(timeline.track(selected)?.keys ?? [], frame)?.[0] === frame;
  const canTween = !buttonMode && editable && frame < 65535 && !!activeItem;
  $('tween').disabled = !canTween || !!edit?.target;
  $('morph').disabled = !canTween || !activeItem.editable || isMask(selected) || (!!edit?.target && !edit.tween?.morph);
}

function changed(changes = []) {
  if (changes.some(c => c.target === guides || c.target === folders))
    designDirty = JSON.stringify(designData()) !== initialDesign;
  post('dirty', { value: dirty() });
  timeline.update(total, frame, selected);
  state();
}

function apply(change, value) {
  const { target, id } = change;
  if (value) target.set(id, value);
  else target.delete(id);
  if (target === instances) {
    const { frame, depth } = value ?? change.before ?? change.after;
    if (value?.character) {
      if (!perFrame.has(frame)) perFrame.set(frame, new Map());
      perFrame.get(frame).set(depth, value);
    } else {
      const row = perFrame.get(frame);
      if (row?.delete(depth) && !row.size) perFrame.delete(frame);
    }
  }
}

function record(target, id, before, after) {
  batch([{ target, id, before, after }]);
}

function change(target, id, after) { return { target, id, before: target.get(id), after }; }
function batch(changes) {
  changes = changes.filter(c => JSON.stringify(c.before) !== JSON.stringify(c.after));
  if (!changes.length) return;
  for (const c of changes) apply(c, c.after);
  undo.push({ changes, frame, selected });
  let retained = 0;
  for (let i = undo.length - 1; i >= 0; --i) {
    retained += undo[i].changes.length;
    if (undo.length - i > 200 || (retained > 100000 && i < undo.length - 1)) {
      undo.splice(0, i + 1);
      break;
    }
  }
  redo.length = 0;
  changed(changes);
}

function history(from, to, restore) {
  if (saving || !from.length) return;
  setPlaying(false);
  const entry = from.pop();
  setCells();
  for (const c of entry.changes) apply(c, c[restore]);
  to.push(entry);
  updateFrameCount();
  selected = entry.selected;
  if (!buttonMode && entry.changes.some(c => c.target === layout)) reload(entry.frame);
  else if (frame !== entry.frame) request(entry.frame);
  else if (current) present(current, false);
  changed(entry.changes);
}

function normalized(i, fields) {
  const edit = { ...fields, frame, depth: i.depth };
  if (!edit.keyframe && !edit.motion && edit.x === i.x && edit.y === i.y) {
    delete edit.x;
    delete edit.y;
  }
  if (edit.name === i.name) delete edit.name;
  if (edit.matrix?.every((value, index) => value === i.matrix[index])) delete edit.matrix;
  return 'x' in edit || 'name' in edit || 'matrix' in edit || edit.character ? edit : undefined;
}

function updateSelected(fields) {
  const i = item();
  if (!i || saving || blocked(i.depth)) return;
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
  if (controls.cells.size && !controls.cells.has(key(selected)) && anchor?.frame !== frame) setCells();
  $('frame').value = frame;
  $('seek').value = frame;
  $('total').value = `/ ${total}`;
  state();
  timeline.show(frame, selected);
  if (current?.frame === frame) {
    if (playing) schedule();
    return;
  }
  const source = Math.min(previewFrames, frame);
  if (cache.has(source)) {
    const data = cache.get(source);
    present(frame === source ? data : blankFrame(data), buttonMode || !view);
  } else {
    $('stage-status').textContent = labels.loading;
    showFields();
    post('frame', { frame: source, revision, layout: structural() });
  }
}

function blankFrame(data) {
  return { ...data, frame, instances: [], sounds: [], omitted: 0, blank: true };
}

function updateFrameCount() {
  total = originalTotal + added();
  $('frame').max = $('seek').max = total;
  $('metadata').textContent = buttonMode ? labels.buttonInfo : labels.frames(total, fps);
  $('total').value = `/ ${total}`;
  timeline.update(total, frame, selected);
}

function appendFrame() {
  if (buttonMode || !ready || saving || total >= 65535) return;
  setPlaying(false);
  const before = added();
  record(frameEdits, 'added', before, before + 1);
  updateFrameCount();
  selected = null;
  request(total);
}

function present(data, resetView) {
  current = data;
  timeline.show(frame, selected);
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
  artwork = document.createElementNS(ns, 'g');
  artwork.replaceChildren(...Array.from(parsed.children)
    .filter(node => !data.blank || node.localName === 'rect').map(node => document.importNode(node, true)));
  selection = document.createElementNS(ns, 'rect');
  selection.setAttribute('fill', 'none');
  selection.setAttribute('vector-effect', 'non-scaling-stroke');
  selection.setAttribute('stroke', '#ff883b');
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
    if (editOf(i)?.remove || editOf(i)?.character || hidden.has(i.depth)) {
      const node = layers.get(i.depth);
      if (i.mask && node?.parentNode.id) {
        const clip = `url(#${node.parentNode.id})`;
        for (const clipped of artwork.querySelectorAll('[clip-path]'))
          if (clipped.getAttribute('clip-path') === clip) clipped.removeAttribute('clip-path');
      }
      node?.remove();
      layers.delete(i.depth);
      continue;
    }
    refreshLayer(i);
    if (texts.has(i.character)) refreshText(i);
  }
  const extras = placed();
  for (const i of extras) if (!hidden.has(i.depth)) drawPlaced(i);
  sortArtwork(artwork);
  compositeMasks(artwork, frame);
  showOnion();
  if (extras.length) {
    const box = artwork.getBBox();
    if (box.width > 0 && box.height > 0) {
      const left = Math.min(x, box.x), top = Math.min(y, box.y);
      const right = Math.max(x + width, box.x + box.width), bottom = Math.max(y + height, box.y + box.height);
      const padding = Math.max(32, Math.max(right - left, bottom - top) * .08);
      fitView = { x: left - padding, y: top - padding, width: right - left + 2 * padding, height: bottom - top + 2 * padding };
    }
  }
  if (buttonMode && view && resetView) {
    // Keep a common registration point when comparing button states.
    const right = Math.max(view.x + view.width, fitView.x + fitView.width);
    const bottom = Math.max(view.y + view.height, fitView.y + fitView.height);
    fitView.x = Math.min(view.x, fitView.x);
    fitView.y = Math.min(view.y, fitView.y);
    fitView.width = right - fitView.x;
    fitView.height = bottom - fitView.y;
  }
  if (resetView || !view) view = { ...fitView };
  $('stage-status').textContent = data.omitted ? labels.omitted(data.omitted) : '';
  drawView();
  drawGuides();
  showList();
  showFields();
  renderSounds();
  showSelection();
  state();
  if (playing) schedule();
}

function drawPlaced(i) {
  const wrapper = svg('g', { 'data-depth': i.depth });
  const content = svg('g');
  const edit = editOf(i);
  const image = symbolImages.get(imageKey(edit));
  if (image) {
    const [x, y, width, height] = image.box;
    content.append(svg('image', { x, y, width, height, href: image.url }));
  } else {
    content.append(svg('rect', { x: -40, y: -40, width: 80, height: 80, fill: '#ff883b66' }));
    if (!i.video) requestSymbol(edit);
  }
  wrapper.append(content);
  const next = [...artwork.children].find(node => Number(node.dataset.depth) > i.depth);
  artwork.insertBefore(wrapper, next ?? null);
  layers.set(i.depth, wrapper);
  refreshLayer(i);
}

function svg(tag, attributes = {}) {
  const node = document.createElementNS(ns, tag);
  for (const [name, value] of Object.entries(attributes)) node.setAttribute(name, value);
  return node;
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
  const i = blocked(selected) ? null : item();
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
  const all = displayed();
  const visible = all.filter(i => !query ||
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
    type.textContent = [`${i.type ?? ''} #${i.character}`, (masks.has(i.depth) ? isMask(i.depth) : i.mask) && labels.mask, !i.visible && labels.hidden]
      .filter(Boolean).join(' · ');
    button.title = `${name.textContent} · ${type.textContent}`;
    identity.append(name, type);
    button.append(depth, identity);
    fragment.append(button);
  }
  list.replaceChildren(fragment);
  list.scrollTop = offset;
  $('count').value = query ? `${visible.length} / ${all.length}` : all.length;
}

function showFields() {
  const i = item();
  $('empty').hidden = Boolean(i);
  $('fields').hidden = !i;
  if (!i) return;
  $('edit-symbol').hidden = !i.editable;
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

function select(depth, reveal = false, revealTrack = true, preserve = false) {
  if (!preserve) setCells();
  if (selected !== depth) picked = -1;
  selected = depth;
  drawGuides();
  toolState();
  timeline.show(frame, depth, revealTrack);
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
  if (pathMode) drawGuides();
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
  drawGuides();
  const caption = playing ? labels.pause : labels.play;
  $('play').title = caption;
  $('play').setAttribute('aria-label', caption);
  $('play-icon').toggleAttribute('hidden', playing);
  $('pause-icon').toggleAttribute('hidden', !playing);
  clearTimeout(timer);
  if (onion) showOnion();
  if (playing && current?.frame === frame) schedule();
}

function endGesture(commit) {
  if (!gesture) return;
  const drag = gesture;
  gesture = null;
  if (canvas.hasPointerCapture(drag.pointer)) canvas.releasePointerCapture(drag.pointer);
  if (drag.pathEdit) {
    if (commit && drag.next) applyPath(drag.pathEdit, drag.next);
    else {
      if (drag.item) { refreshLayer(drag.item); showSelection(); }
      drawGuides();
    }
    return;
  }
  if (!drag.item) return;
  if (commit && drag.next) updateSelected({ x: drag.next[0], y: drag.next[1] });
  else {
    refreshLayer(drag.item);
    showFields();
    showSelection();
  }
}

const imageKey = ({ character, target, ratio, sourceFrame, sourceDepth }) => target
  ? character + '/' + target + '/' + ratio
  : sourceFrame ? character + '@' + sourceFrame + ':' + sourceDepth : character;
function requestSymbol({ character, target, ratio, sourceFrame, sourceDepth }) {
  const id = imageKey({ character, target, ratio, sourceFrame, sourceDepth });
  if (waitingSymbols.has(id)) return;
  waitingSymbols.add(id);
  post('symbol', target ? { character, target, ratio } : sourceFrame ? { character, sourceFrame, sourceDepth } : { character });
}

function renderLibrary() {
  const query = $('symbol-search').value.trim().toLocaleLowerCase();
  const category = $('symbol-category').value;
  const rows = document.createDocumentFragment();
  for (const symbol of symbols.values()) {
    const label = `${symbol.name ? symbol.name + ' · ' : ''}${symbol.type} #${symbol.character} · ${symbol.category ?? ''}`;
    if ((category && symbol.category !== category) || (query && !label.toLocaleLowerCase().includes(query))) continue;
    const row = document.createElement('button');
    row.textContent = label;
    row.title = label;
    row.dataset.character = symbol.character;
    rows.append(row);
  }
  if (!rows.childElementCount) rows.append(labels.noSymbols);
  $('symbols').replaceChildren(rows);
}

function openLibrary() {
  if (saving || current?.frame !== frame) return;
  setPlaying(false);
  $('symbol-search').value = '';
  renderLibrary();
  $('library').showModal();
  $('symbol-search').focus();
}

function choosePlacement(character) {
  $('library').close();
  if (symbols.get(character)?.sound) {
    record(sounds, ++nextCue, undefined, { frame, character, loops: 1 });
    renderSounds();
    return;
  }
  placement = character;
  canvas.setAttribute('data-placement', '');
  if (!symbols.get(character)?.video && !symbolImages.has(character)) requestSymbol({ character });
  canvas.focus();
  state();
}

function renderSounds() {
  const native = current?.frame === frame ? (current.sounds ?? []) : [];
  const cues = [...native.map(cue => [null, cue]), ...[...sounds].filter(([, cue]) => cue.frame === frame)];
  $('sound-track').hidden = !cues.length;
  $('sounds').replaceChildren(...cues.map(([id, cue]) => {
    const row = document.createElement('div');
    row.className = 'sound-row';
    const caption = document.createElement('span');
    caption.textContent = symbols.get(cue.character)?.name || `#${cue.character}`;
    caption.title = caption.textContent;
    const loops = document.createElement('input');
    loops.type = 'number';
    loops.min = 1;
    loops.max = 65535;
    loops.value = cue.loops;
    loops.disabled = id === null;
    loops.title = labels.loops;
    loops.setAttribute('aria-label', labels.loops);
    loops.onchange = () => {
      const count = loops.valueAsNumber;
      if (Number.isInteger(count) && count >= 1 && count <= 65535)
        record(sounds, id, sounds.get(id), { ...cue, loops: count });
      else loops.value = sounds.get(id)?.loops ?? 1;
    };
    const play = document.createElement('button');
    play.textContent = labels.hear;
    play.onclick = () => {
      pendingSound = cue.character;
      post('symbol', { character: cue.character });
    };
    const remove = document.createElement('button');
    remove.textContent = '×';
    remove.disabled = id === null;
    remove.setAttribute('aria-label', labels.removeHint);
    remove.onclick = () => { record(sounds, id, sounds.get(id), undefined); renderSounds(); };
    row.append(caption, loops, play, remove);
    return row;
  }));
}

function cancelPlacement() {
  placement = null;
  canvas.removeAttribute('data-placement');
  state();
}

function designData(depths) {
  const values = map => [...map].filter(([d]) => !depths || depths.has(d))
    .map(([d,value]) => [depths?.get(d) ?? d, value]).sort(([a],[b]) => a-b);
  return {folders: values(folders), guides: values(guides)};
}
function restoreDesign(data) {
  folders.clear();
  guides.clear();
  for (const [map, list] of [[folders,data?.folders],[guides,data?.guides]]) {
    if (!Array.isArray(list)) continue;
    for (const row of list) {
      if (!Array.isArray(row) || !original.has(row[0])) continue;
      const value = row[1];
      if (map === guides ? !buttonMode && validGuide(value) : typeof value === 'string' && value.length <= 64 && value.trim())
        map.set(row[0],value);
    }
  }
  initialDesign = JSON.stringify(designData());
  designDirty = false;
}
function refreshWorkspace() {
  timeline.update(total, frame, selected);
  if (current?.frame === frame) present(current, false);
}
const members = folder => timeline.depths().filter(d => folders.get(d) === folder);
function folderAction(folder, action) {
  if (!ready || saving) return;
  setPlaying(false);
  if (action === 'edit') return organize('folder', members(folder)[0], folder);
  if (action === 'fold') {
    if (!folded.delete(folder)) folded.add(folder);
  } else {
    const flags = action === 'hide' ? hidden : locked;
    const set = !controls.allFlagged(folder, flags);
    for (const d of members(folder)) set ? flags.add(d) : flags.delete(d);
  }
  refreshWorkspace();
}
function guideAction(depth, action) {
  if (action === 'edit') return editGuide(depth);
  if (!hiddenGuides.delete(depth)) hiddenGuides.add(depth);
  refreshWorkspace();
}
let pathMode = false, picked = -1;

// A path may be an unbound guide, a draft, or a guide from a previous
// session whose positions still match the saved SWF keys.
function pathContext() {
  if (buttonMode || !selected || playing || blocked(selected) || placement) return;
  const layer = guides.get(selected);
  const edit = instances.get(key(selected));
  const first = edit?.tween ? frame : edit?.spanStart;
  const tween = first && instances.get(key(selected,first))?.tween;
  if (tween && frame >= first && frame <= tween.last && tween.last <= total)
    return {guide:tween.guide, first, last:tween.last, linked:tween.linked && !!layer, tween};
  if (!layer && item()) {
    // Let users try the tool without creating a guide or an undo entry.
    const [x,y] = position(item());
    const length = Math.min(2000,Math.max(120,Math.round(view.width*.3)));
    const path = [0,1,2,3].map(i=>[x+length*i/3,y]);
    return {guide:{path,easing:'linear'},linked:true};
  }
  if (!layer || hiddenGuides.has(selected)) return;
  const span = layer.span;
  if (span && span[1]<=total && frame>=span[0] && frame<=span[1])
    return {guide:layer,first:span[0],last:span[1],linked:true};
  return {guide:layer,linked:true};
}

function applyPath(context, path) {
  const {guide,first,last,linked,tween} = context;
  const updated = {...guide,path}, changes = [];
  if (!validGuide(updated) || saving || blocked(selected)) return;
  if (first) {
    const before = poseSampler(guide), after = poseSampler(updated);
    const keys = timeline.track(selected).keys;
    for (let n=first; n<=last; n++) {
      const t = (n-first)/(last-first);
      const id = key(selected,n), prev = instances.get(id);
      const base = authoredAt(keys,n,originalTotal);
      const [oldX,oldY] = before(t);
      // Never replace a manually moved key or apply stale metadata after
      // the same path was opened on a different revision of a movie.
      if (prev?.remove || (!prev?.character && !base?.[1]) ||
          (prev?.x ?? base?.[4]?.[4]) !== oldX || (prev?.y ?? base?.[4]?.[5]) !== oldY) {
        present(current,false);
        return state(labels.pathConflict,true);
      }
      const [x,y] = after(t);
      const next = {...prev, depth:selected, frame:n, x,y};
      if (n === first && tween) next.tween = {...tween,guide:updated};
      changes.push(change(instances,id,next));
    }
    updated.span = [first,last];
  }
  if (linked) changes.push(change(guides,selected,updated));
  batch(changes);
  refreshWorkspace();
}

function drawGuides() {
  stage.querySelector('[data-guides]')?.remove();
  $('path-help').hidden = true;
  if (playing || buttonMode || !artwork) return;
  const context = pathMode && (gesture?.pathEdit || pathContext());
  if (!guides.size && !context) return;
  const overlay = svg('g', {'data-guides':'', 'pointer-events':'none', fill:'none'});
  for (const [d, guide] of guides) {
    if (hiddenGuides.has(d) || hidden.has(d) || (context && selected===d)) continue;
    overlay.append(svg('path', {d:geometry(guide.path), stroke:'#4bd3bc',
      'vector-effect':'non-scaling-stroke', 'stroke-width':1.7, 'stroke-dasharray':'5 4', opacity:selected===d?1:.7}));
  }
  if (context) {
    $('path-help').hidden = false;
    const guide = gesture?.pathEdit && gesture.next ? {...context.guide,path:gesture.next} : context.guide;
    pathHandles(overlay,guide,stage.getScreenCTM()?.a || 1,picked);
  }
  stage.append(overlay);
}

function setPathTool(on) {
  pathMode = on;
  picked = -1;
  $('edit-path').setAttribute('aria-pressed',on);
  drawGuides();
}
$('edit-path').onclick = () => {
  setPlaying(false);
  cancelPlacement();
  hiddenGuides.delete(selected);
  setPathTool(!pathMode);
  if (pathMode) fitWorkspace();
  canvas.focus({preventScroll:true});
};
canvas.addEventListener('dblclick', event => {
  const context = pathMode && pathContext();
  if (!context || !event.target.hasAttribute('data-trace') || context.guide.path.length >= 97) return;
  const at = point(event.clientX,event.clientY);
  if (!at) return;
  const {path,index} = splitNear(context.guide.path,at.x,at.y);
  picked = index;
  applyPath(context,path);
});
let organizing;
$('folder').onclick = () => organize('folder', selected);
$('mask').onclick = () => organize('mask', selected);
$('cancel-organize').onclick = () => $('organize').close();
function organize(kind, depth, editing) {
  if (!depth || saving) return;
  setPlaying(false);
  const rows = timeline.depths(), mask = kind === 'mask';
  const name = editing ?? folders.get(depth);
  const range = $('layer-end');
  if (mask && rows.length < 2 && !isMask(depth)) return state(labels.needLayers,true);
  organizing = {mask, depth, editing};
  $('organize-title').textContent = (mask ? labels.maskTitle : labels.folderTitle) + ' · ' + depth;
  $('organize-note').textContent = mask ? labels.maskInfo : labels.folderInfo;
  $('folder-row').hidden = $('folder-name').disabled = mask;
  $('folder-name').value = name ?? '';
  $('range-label').textContent = mask ? labels.maskTarget : labels.through;
  const choices = rows.filter(d=>!mask || d!==depth);
  range.replaceChildren(...choices.map(d=>{
    const key = timeline.track(d).keys.find(k=>k[1]);
    return new Option(d+' · '+(key?.[3] || symbols.get(key?.[1])?.name || symbols.get(key?.[1])?.type || labels.layer),d);
  }));
  const index = rows.indexOf(depth);
  const clipEnd = masks.get(depth)?.end ?? baseKey(depth,frame)?.[5];
  const boundary = rows.find(d => d > depth && d <= clipEnd);
  range.value = mask ? (masks.get(depth)?.end || boundary || rows[index-1] || rows[index+1]) : editing ? members(name).at(-1) : depth;
  $('detach').hidden = mask ? !isMask(depth) : !name;
  $('detach').textContent = mask ? labels.maskOff : labels.ungroup;
  $('organize-form').querySelector('.primary').disabled = !choices.length;
  $('organize').showModal();
}
$('detach').onclick = () => {
  const {mask, depth, editing} = organizing;
  $('organize').close();
  if (mask) record(masks, depth, masks.get(depth), {end:0});
  else batch((editing ? members(editing) : [depth]).map(d=>change(folders,d)));
  refreshWorkspace();
};
$('organize-form').onsubmit = event => {
  event.preventDefault();
  const {mask, depth, editing} = organizing;
  const end = Number($('layer-end').value), rows = timeline.depths();
  const a = rows.indexOf(depth), b = rows.indexOf(end);
  if (a < 0 || b < 0) return;
  const range = rows.slice(Math.min(a,b), Math.max(a,b)+1);
  const changes = [];
  if (mask) {
    // ClipDepth always covers larger physical depths. If the chosen art is
    // below the mask in the editor, move just the mask behind that range.
    if (range.some(blocked) || range.some(d=>d!==depth && isMask(d)) ||
        (a < b && !canReorder(rows, depth, end))) {
      $('organize-note').textContent = range.some(blocked) ? labels.blocked : labels.maskBoundary;
      return;
    }
    const last = a < b ? rows[a+1] : end;
    if (a < b) {
      rows.splice(b,0,...rows.splice(a,1));
      changes.push(change(order,'rows',rows));
    }
    changes.push(change(masks,depth,{end:last}));
  } else {
    const name = $('folder-name').value.trim();
    if (!name) { $('organize-note').textContent = labels.badFolder; return; }
    folded.delete(name);
    const previous = editing ? members(editing) : [];
    const next = new Set(range);
    for (const d of new Set([...previous, ...range]))
      changes.push(change(folders,d,next.has(d) ? name : undefined));
  }
  $('organize').close();
  batch(changes);
  refreshWorkspace();
};

function canReorder(rows, depth, target) {
  const a = rows.indexOf(depth), b = rows.indexOf(target);
  for (const [d,mask] of masks) {
    if (!mask.end) continue;
    const bottom = rows.indexOf(d), top = rows.indexOf(mask.end);
    const zone = n => n<top ? 0 : n===top ? 1 : n<bottom ? 2 : n===bottom ? 3 : 4;
    if (zone(a)!==zone(b)) return false;
  }
  for (const [d,keys] of original) {
    if (layout.has(key(d,0))) continue;
    for (const k of keys) {
      if (!(k[5]>d)) continue;
      const group = value => value<d ? 0 : value===d ? 1 : value<=k[5] ? 2 : 3;
      if (group(depth)!==group(target)) return false;
    }
  }
  return true;
}

function compositeMasks(root, n) {
  if (buttonMode || (!masks.size && root===artwork && !current?.instances.some(i=>i.mask))) return;
  const rows = timeline.depths(), physical = physicalDepths(rows);
  const nodes = new Map(Array.from(root.children).filter(el=>el.hasAttribute('data-depth')).map(el=>[+el.dataset.depth,el]));
  const clips = [];
  for (const [d,node] of nodes) {
    const end = masks.has(d) ? physical.get(masks.get(d).end) : baseKey(d,n)?.[5];
    if (!(end>physical.get(d))) continue;
    const id = 'clip-'+n+'-'+d;
    const defs = svg('defs'), mask = svg('mask',{id,'mask-type':'alpha'});
    mask.append(node);
    defs.append(mask);
    root.prepend(defs);
    clips.push({start:physical.get(d),end,id});
  }
  for (const [d,node] of nodes) {
    if (node.parentNode!==root) continue;
    let child = node;
    for (const {start,end,id} of clips) {
      if (physical.get(d)<=start || physical.get(d)>end) continue;
      const group = svg('g',{mask:'url(#'+id+')'});
      child.replaceWith(group);
      group.append(child);
      child = group;
    }
  }
}

function toggleLayer(depth, kind) {
  if (!ready || saving) return;
  setPlaying(false);
  cancelPlacement();
  const flags = kind === 'lock' ? locked : hidden;
  if (!flags.delete(depth)) flags.add(depth);
  timeline.update(total, frame, selected);
  if (current?.frame === frame) present(current, false);
  else toolState();
}

function moveLayer(depth, target) {
  if (!ready || saving || !target || target === depth) return;
  const rows = timeline.depths();
  const from = rows.indexOf(depth), to = rows.indexOf(target);
  if (from < 0 || to < 0) return;
  const crossed = rows.slice(Math.min(from, to), Math.max(from, to) + 1);
  if (crossed.some(blocked)) return state(labels.blocked, true);
  if (!canReorder(rows, depth, target)) return state(labels.maskBoundary, true);
  setPlaying(false);
  rows.splice(to, 0, ...rows.splice(from, 1));
  const natural = rows.every((d, i) => !i || d < rows[i - 1]);
  record(order, 'rows', order.get('rows'), natural ? undefined : rows);
  select(depth);
  if (current?.frame === frame) present(current, false);
}
$('raise').onclick = () => moveLayer(selected, timeline.depths()[timeline.depths().indexOf(selected) - 1]);
$('lower').onclick = () => moveLayer(selected, timeline.depths()[timeline.depths().indexOf(selected) + 1]);

// The depth wrapper may sit inside one or more clip paths. Keep those
// wrappers with their contents when changing the stacking order.
function sortArtwork(root) {
  const rank = new Map(timeline.depths().map((d, i) => [d, i]));
  const groups = [];
  for (const group of root.children) {
    if (group.localName !== 'g') continue;
    const node = group.hasAttribute('data-depth') ? group : group.querySelector('[data-depth]');
    if (!node) continue;
    const depth = Number(node.dataset.depth);
    if (locked.has(depth)) group.style.pointerEvents = 'none';
    if (order.size) groups.push([rank.get(depth), group]);
  }
  groups.sort((a, b) => b[0] - a[0]);
  for (const [, group] of groups) root.append(group);
}

function baseKey(depth, n) {
  const source = authoredAt(timeline.track(depth)?.keys ?? [], n, originalTotal);
  return buttonMode && source?.[0] !== n ? undefined : source;
}

function copyPose(depth, n) {
  return snapshotKey(depth, baseKey(depth, n), instances.get(key(depth, n)), buttonMode);
}

$('copy-keys').onclick = () => {
  setPlaying(false);
  const cells = controls.cells.size ? [...controls.cells.values()] : [{depth:selected,frame}];
  const rows = timeline.depths();
  if (cells.some(c => !timeline.track(c.depth))) return state(labels.conflict,true);
  clipboard = offsets(cells, rows).map(({depth,frame,row,offset}) => ({
    row, offset, pose:copyPose(depth, frame)
  }));
  state(labels.copied(clipboard.length));
};
$('paste-keys').onclick = () => {
  if (!clipboard || blocked(selected) || saving) return;
  setPlaying(false);
  const rows = timeline.depths(), top = rows.indexOf(selected);
  const changes = [], cells = new Map();
  let last = frame;
  for (const {row,offset,pose} of clipboard) {
    const n = frame + offset, depth = rows[top+row];
    if (depth == null || n > (buttonMode ? 4 : 65535)) return state(labels.tooLong, true);
    if (blocked(depth)) return state(labels.blocked,true);
    const source = baseKey(depth, n);
    if (isMask(depth) || (source?.[2] & 1)) return state(labels.pasteMask, true);
    const cell = {frame:n,depth};
    const value = pose ? { ...cell, ...pose, replace: !!source?.[1] } :
      source?.[1] ? { ...cell, remove: true } : undefined;
    cells.set(key(depth,n),cell);
    changes.push(change(instances, key(depth,n), value));
    last = Math.max(last,n);
  }
  if (last > total) changes.push(change(frameEdits, 'added', last - originalTotal));
  setCells(cells,{depth:selected,frame});
  batch(changes);
  updateFrameCount();
  present(current, false);
};
$('onion').onclick = () => {
  onion = !onion;
  $('onion').setAttribute('aria-pressed', onion);
  showOnion();
};
$('radius').onchange = showOnion;
function showOnion() {
  stage.querySelector('[data-ghosts]')?.remove();
  if (!onion || playing || buttonMode || !artwork || current?.frame !== frame) return;
  if (ghostCenter !== frame) { requestedGhosts.clear(); ghostCenter = frame; }
  const group = svg('g', { 'data-ghosts': '', 'pointer-events': 'none' });
  const radius = Number($('radius').value);
  for (let delta = radius; delta >= 1; delta--) {
    for (const n of [frame - delta, frame + delta]) {
      if (n < 1 || n > total) continue;
      const data = n <= previewFrames ? cache.get(n) : null;
      if (!data && n <= previewFrames && !pendingGhosts.has(n) && !requestedGhosts.has(n) && pendingGhosts.size < 6) {
        requestedGhosts.add(n);
        pendingGhosts.add(n);
        post('ghost', { frame: n, revision });
      }
      const ghost = svg('g', { opacity: .36 / delta, 'data-onion-frame': n });
      ghost.style.filter = n < frame ? 'brightness(0) saturate(100%) invert(65%) sepia(89%) saturate(1874%) hue-rotate(181deg)' :
        'brightness(0) saturate(100%) invert(64%) sepia(93%) saturate(1553%) hue-rotate(330deg)';
      if (data) {
        // IDs in adjacent SVGs may coincide with live gradients, masks and glyphs.
        const prefix = 'onion-' + n + '-';
        const xml = data.svg.replace(/(\bid="|url\(#|href="#)/g, '$1' + prefix);
        const parsed = new DOMParser().parseFromString(xml, 'image/svg+xml').documentElement;
        for (const node of parsed.children) if (node.localName !== 'rect') ghost.append(document.importNode(node, true));
        for (const node of ghost.querySelectorAll('[data-depth],[data-mask-depth]')) {
          const depth = Number(node.dataset.depth ?? node.dataset.maskDepth);
          const edit = instances.get(key(depth, n));
          if (hidden.has(depth) || edit?.remove || edit?.character) node.remove();
          else if (edit) {
            const m = copyPose(depth, n);
            if (m) node.firstElementChild?.setAttribute('transform', 'matrix(' + [...m.matrix, m.x, m.y].join(' ') + ')');
          }
        }
      }
      for (const edit of perFrame.get(n)?.values() ?? []) {
        if (hidden.has(edit.depth)) continue;
        const image = symbolImages.get(imageKey(edit));
        if (!image) { requestSymbol(edit); continue; }
        const [x, y, width, height] = image.box;
        ghost.append(svg('image', { x, y, width, height, href: image.url, 'data-depth':edit.depth,
          transform: 'matrix(' + [...(edit.matrix ?? [1, 0, 0, 1]), edit.x ?? 0, edit.y ?? 0].join(' ') + ')' }));
      }
      compositeMasks(ghost, n);
      group.append(ghost);
    }
  }
  artwork.insertBefore(group, artwork.querySelector(':scope > g'));
}


function reload(n) {
  pendingGhosts.clear();
  requestedGhosts.clear();
  revision++;
  previewFrames = originalTotal;
  for (const move of layout.values()) previewFrames = Math.max(previewFrames, move.to);
  current = null;
  cache.clear();
  cacheSize = 0;
  request(n);
}

function nextDepth() {
  let highest = 0;
  // Include hidden mask ranges and other frames so an added track is independent.
  for (const [depth, keys] of original) {
    highest = Math.max(highest, depth);
    for (const k of keys) highest = Math.max(highest, k[5] ?? 0);
  }
  for (const depth of newLayers.keys()) highest = Math.max(highest, depth);
  for (const edit of instances.values()) highest = Math.max(highest, edit.depth);
  return highest + 1;
}

$('new-layer').onclick = () => {
  setPlaying(false);
  const depth = nextDepth();
  if (depth > 65535) return state(labels.noDepth, true);
  hidden.delete(depth);
  locked.delete(depth);
  record(newLayers, depth, undefined, true);
  select(depth);
  state(labels.layerReady);
};

$('drop-layer').onclick = () => {
  setPlaying(false);
  const depth = selected;
  if (!timeline.track(depth)) return;
  const changes = [];
  if (newLayers.has(depth)) changes.push(change(newLayers, depth));
  for (const map of [folders, guides, masks]) if (map.has(depth)) changes.push(change(map, depth));
  for (const [d, mask] of masks) if (mask.end === depth) changes.push(change(masks, d, {end:0}));
  for (const [id, edit] of instances) if (edit.depth === depth) changes.push(change(instances, id));
  for (const [id, move] of layout) if (move.depth === depth) changes.push(change(layout, id));
  if (original.has(depth)) {
    changes.push(change(layout, key(depth, 0), { depth, from: 0, to: 0 }));
    if (buttonMode) {
      // A button has independent bit flags, not a stream of placement commands.
      for (const [n, character] of original.get(depth)) if (character) {
        const id = key(depth, n);
        const duplicate = changes.findIndex(c => c.target === instances && c.id === id);
        if (duplicate >= 0) changes.splice(duplicate, 1);
        changes.push(change(instances, id, { frame: n, depth, remove: true }));
      }
    }
  }
  batch(changes);
  select(null);
  if (!buttonMode && original.has(depth)) reload(frame);
  else present(current, false);
};

function previousPose() {
  if (frame < 2 || !selected) return;
  const pose = copyPose(selected, frame - 1);
  if (pose) return { ...pose, frame, depth: selected, motion: false };
}

function addKey() {
  if ($('add-key').disabled) return;
  setPlaying(false);
  const i = item();
  if (!i) {
    record(instances, key(selected), undefined, previousPose());
    present(current, false);
    return;
  }
  const [x, y] = position(i);
  record(instances, key(selected), undefined, { frame, depth: selected, x, y, keyframe: true });
}
$('add-key').onclick = addKey;

function moveKey(depth, from, to) {
  if (!ready || saving || buttonMode || blocked(depth)) return;
  setPlaying(false);
  cancelPlacement();
  const id = key(depth,from), delta = to-from;
  const cells = controls.cells.has(id) ? controls.cells : new Map([[id,{depth,frame:from}]]);
  const plan = retimePlan(timeline.tracks(),instances,cells,delta,total,blocked);
  if (!plan?.length) return state(labels.conflict,true);

  // Stage all removals and insertions before touching the document. An
  // overlapping drag should update a destination exactly once, even on undo.
  const changes = [], targets = new Map(), next = new Map();
  const movedSpans = new Map();
  const spans = new Map();
  for (const move of plan) {
    const guide = guides.get(move.depth);
    if (guide?.span) movedSpans.set(move.depth,guide);
    if (move.edit?.spanStart != null) {
      const start = key(move.depth,move.edit.spanStart);
      spans.set(start,(spans.get(start) ?? 0)+1);
    }
  }
  // Keep the path bound only when the whole tween moved together.
  for (const [d,guide] of movedSpans) {
    const [first,last] = guide.span;
    let count = 0;
    for (let n=first; n<=last; n++) if (cells.has(key(d,n))) count++;
    if (!count) continue;
    const span = count === last-first+1 ? [first+delta,last+delta] : undefined;
    changes.push(change(guides,d,{...guide,span}));
  }
  let reloadMovie = false;
  for (const move of plan) {
    if (move.origin) {
      reloadMovie = true;
      changes.push(change(layout, key(move.depth, move.origin), move.origin === move.to ? undefined :
        { depth:move.depth, from:move.origin, to:move.to }));
    }
    if (move.edit) targets.set(key(move.depth,move.from), undefined);
    next.set(key(move.depth,move.to), {depth:move.depth, frame:move.to});
  }
  for (const {depth:d,from:a,to:b,edit,origin} of plan) {
    if (!edit) continue;
    const updated = {...edit,frame:b};
    const span = edit.spanStart != null ? key(d,edit.spanStart) : null;
    const tween = instances.get(span)?.tween;
    if (tween && spans.get(span) === tween.last-edit.spanStart+1) updated.spanStart += delta;
    else {
      delete updated.spanStart;
      delete updated.tween;
    }
    if (updated.tween) {
      updated.tween = {...edit.tween,last:edit.tween.last+delta};
      if (edit.tween.end != null) updated.tween.end += delta;
    }
    if (!origin && !edit.character && !baseKey(d,b)?.[1]) {
      const base = baseKey(d,a);
      if (!base?.[1] || edit.remove) return state(labels.conflict,true);
      updated.character = base[1];
      updated.matrix ??= base[4]?.slice(0, 4);
      updated.x ??= base[4]?.[4] ?? 0;
      updated.y ??= base[4]?.[5] ?? 0;
      if (base[3]) updated.name ??= base[3];
    }
    targets.set(key(d,b),updated);
  }
  for (const [id,value] of targets) changes.push(change(instances,id,value));
  setCells(next,{depth,frame:to});
  batch(changes);
  select(depth,false,true,true);
  if (reloadMovie) reload(to);
  else if (frame === to) present(current, false);
  else request(to);
}
let motion;
$('tween').onclick = () => openMotion(false);
$('morph').onclick = () => openMotion(true);
function editGuide(depth) {
  if (!depth || saving || buttonMode || blocked(depth)) return;
  select(depth);
  openMotion(false,true);
}
$('guide').onclick = () => editGuide(selected);
$('delete-guide').onclick = () => {
  $('motion').close();
  record(guides, selected, guides.get(selected), undefined);
  refreshWorkspace();
};
function openMotion(morph, guideOnly = false) {
  const saved = instances.get(key(selected))?.tween;
  const draft = !guideOnly && saved?.morph === morph ? saved : null;
  const guide = (draft?.linked ? guides.get(selected) : null) ?? draft?.guide ?? guides.get(selected);
  const instance = item() ?? (guideOnly && guide ? {depth:selected,x:guide.path[0][0],y:guide.path[0][1],matrix:[1,0,0,1]} : null);
  if (!instance || buttonMode || saving || blocked(selected)) return;
  setPlaying(false);
  const [x, y] = position(instance);
  const start = { x, y, matrix: matrixOf(instance) };
  const keys = timeline.track(selected).keys;
  const next = keys.find(k => k[0] > frame && k[1]);
  let end = next?.[0] ?? 65535;
  for (const e of instances.values()) if (e.depth === selected && e.frame > frame && !e.remove) end = Math.min(end, e.frame);
  const pending = instances.get(key(selected, end));
  const destination = keyAt(keys, end);
  const nextId = pending?.character ?? destination?.[1];
  const same = (morph ? symbols.get(nextId)?.editable && nextId !== instance.character : nextId === instance.character) &&
    (pending || destination?.[0] === end);
  const values = destination?.[4] ?? [];
  const matrix = same ? pending?.matrix ?? values.slice(0, 4) : null;
  const target = matrix?.length === 4 ? matrix : start.matrix;
  const turn = angleBetween(start.matrix, target);
  motion = { start, target, turn, instance, end: same ? end : null, morph, guideOnly };
  if (draft) Object.assign(motion, {target:draft.target, turn:draft.turn, end:draft.end});
  $('motion').querySelector('strong').textContent = guideOnly ? labels.guideTitle : morph ? labels.morphTitle : labels.motionTitle;
  $('motion').querySelector('.primary').textContent = guideOnly ? labels.apply : labels.createMotion;
  $('motion').querySelector('[data-label="motionNote"]').textContent = morph ? labels.morphNote : labels.motionNote;
  $('target-row').hidden = !morph;
  $('morph-preview').hidden = $('morph-status').hidden = true;
  $('motion').querySelector('.primary').disabled = false;
  if (morph) {
    const choices = [...symbols.values()].filter(s => s.editable && s.character !== instance.character);
    if (!choices.length) return state(labels.noTarget, true);
    $('target').replaceChildren(...choices.map(s => new Option('#' + s.character + ' · ' + (s.name || s.type), s.character)));
    if (draft || same) $('target').value = draft?.targetId ?? nextId;
  }
  $('motion-info').textContent = labels.depth + ' ' + selected + ' · ' + labels.frame + ' ' + frame + ' · ' + fps + ' fps';
  $('end-frame').min = frame + 1;
  $('end-frame').max = 65535;
  $('end-frame').value = same ? end : Math.min(65535, frame + 12, end - 1 > frame ? end - 1 : 65535);
  $('end-x').value = same ? px(pending?.x ?? values[4] ?? x) : px(x) + (morph ? 0 : 100);
  $('end-y').value = same ? px(pending?.y ?? values[5] ?? y) : px(y);
  $('turn').value = draft?.rotation ?? turn;
  $('end-scale').value = draft ? draft.scale * 100 : 100;
  // Keep the existing span intact when refining a draft. Never opt in to
  // overwriting unrelated keys just because they fall inside that span.
  if (draft) $('end-frame').value = draft.last;
  $('overwrite').checked = false;
  $('end-frame').disabled = guideOnly || !!draft;
  motion.draft = draft;
  if (guideOnly) $('motion-info').textContent = labels.guideNote;
  curves.load(start,guide,guideOnly);
  if (draft) $('keep-guide').checked = draft.linked && guides.has(selected);
  $('motion').showModal();
  if (morph) validateMorph();
}
function validateMorph(failed = false) {
  if (!motion?.morph || !$('motion').open) return;
  const character = motion.instance.character, target = Number($('target').value);
  const image = symbolImages.get(imageKey({ character, target, ratio: 32768 }));
  $('motion').querySelector('.primary').disabled = !image;
  $('morph-status').hidden = !!image;
  $('morph-preview').hidden = !image;
  if (image) $('morph-preview').querySelector('img').src = image.url;
  else {
    $('morph-status').textContent = failed ? labels.invalidMorph : labels.checking;
    if (!failed) requestSymbol({ character, target, ratio: 32768 });
  }
}
$('target').onchange = () => validateMorph();
$('motion').onclose = () => {
  $('morph-preview').querySelector('img').removeAttribute('src');
  motion = null;
};
$('cancel-motion').onclick = () => $('motion').close();
$('motion-form').onsubmit = event => {
  event.preventDefault();
  const { start, instance, end, target, turn, morph } = motion;
  if ($('motion').querySelector('.primary').disabled) return;
  const guide = curves.value();
  if (!validGuide(guide)) return;
  if (motion.guideOnly) {
    hiddenGuides.delete(selected);
    record(guides, selected, guides.get(selected), guide);
    $('motion').close();
    refreshWorkspace();
    fitWorkspace();
    return;
  }
  const sample = pathSampler(guide.path);
  const targetId = morph ? Number($('target').value) : null;
  const last = $('end-frame').valueAsNumber;
  const rotation = $('turn').valueAsNumber;
  const scale = $('end-scale').valueAsNumber / 100;
  const matrix = last === end ? rotate(target, rotation - turn, scale) : rotate(start.matrix, rotation, scale);
  const finish = { x: twips($('end-x').valueAsNumber), y: twips($('end-y').valueAsNumber), matrix };
  const depth = instance.depth;
  const keys = timeline.track(depth).keys;
  const changes = [];
  if ($('keep-guide').checked) changes.push(change(guides,depth,{...guide,span:[frame,last]}));
  if (last > total) changes.push(change(frameEdits, 'added', last - originalTotal));
  for (let n = frame; n <= last; n++) {
    const id = key(depth, n), prior = instances.get(id);
    const authored = authoredAt(keys, n, originalTotal);
    const occupied = prior?.character || authored?.[1];
    const refining = motion.draft && prior?.spanStart === frame;
    if (prior?.remove || (occupied && occupied !== instance.character && !(morph && n === last && occupied === targetId)) ||
        (morph && (authored?.[2] & 1)) ||
        (n > frame && n < last && !refining && (prior || authored?.[0] === n) && !$('overwrite').checked)) {
      $('motion').close();
      return state(labels.limit, true);
    }
    const pose = interpolate(start, finish, rotation, (n - frame) / (last - frame), guide.easing, sample);
    const edit = { ...prior, frame: n, depth, ...pose, motion: true, endpoint: n === frame || n === last };
    if (n === frame) edit.tween = {last, rotation, scale, end, target, turn, morph, targetId, guide, linked:$('keep-guide').checked};
    else if (n !== last) delete edit.tween;
    edit.spanStart = frame;
    if (morph) {
      edit.target = targetId;
      edit.ratio = Math.round(ease((n - frame) / (last - frame), guide.easing) * 65535);
      edit.replace = !!authored?.[1];
      if (edit.replace && !prior?.character) {
        edit.sourceFrame = authored.sourceFrame ?? authored[0];
        edit.sourceDepth = depth;
      }
    }
    if (morph || !authored?.[1]) {
      edit.character = instance.character;
      if (nameOf(instance)) edit.name = nameOf(instance);
    }
    changes.push(change(instances, id, edit));
  }
  $('motion').close();
  batch(changes);
  updateFrameCount();
  present(current, false);
};


function placeAt(point) {
  if (current?.frame !== frame || !placement) return;
  if (blocked(selected)) return state(labels.blocked, true);
  const depth = timeline.track(selected) && !current.instances.some(i => i.depth === selected) &&
    !instances.has(key(selected)) ? selected : nextDepth();
  const character = placement;
  cancelPlacement();
  if (depth > 65535) { state(labels.noDepth, true); return; }
  selected = depth;
  record(instances, key(depth), undefined, { frame, depth, character, x: twips(px(point.x)), y: twips(px(point.y)) });
  present(current, !current.instances.length && placed().length === 1);
}

function removeInstance() {
  const i = item();
  if (!i || saving || blocked(i.depth)) return;
  setPlaying(false);
  const prior = editOf(i);
  record(instances, key(i.depth), prior, prior?.character && !prior.replace ? undefined : { frame, depth: i.depth, remove: true });
  selected = null;
  present(current, false);
}

function editSymbol() {
  const i = item();
  if (!i?.editable || saving || blocked(i.depth)) return;
  setPlaying(false);
  post('edit-symbol', { character: i.character });
}

function cacheSymbol(data) {
  const id = imageKey(data);
  waitingSymbols.delete(id);
  const parsed = new DOMParser().parseFromString(data.svg, 'image/svg+xml').documentElement;
  const box = parsed.getAttribute('viewBox')?.trim().split(/\s+/).map(Number);
  if (parsed.localName !== 'svg' || box?.length !== 4 || box.some(n => !Number.isFinite(n))) return;
  if (symbolImages.has(id)) URL.revokeObjectURL(symbolImages.get(id).url);
  symbolImages.set(id, { box, url: URL.createObjectURL(new Blob([data.svg], { type: 'image/svg+xml' })) });
  if (symbolImages.size > 48) {
    const inUse = new Set([id]);
    // Ghosts can be painted again on each async response. Evicting their
    // resources in the middle of a paint would continually request them.
    const radius = onion && !playing ? Number($('radius').value) : 0;
    for (let n = frame - radius; n <= frame + radius; ++n)
      for (const edit of perFrame.get(n)?.values() ?? []) if (!hidden.has(edit.depth)) inUse.add(imageKey(edit));
    for (const [key, image] of symbolImages) {
      if (symbolImages.size <= 48) break;
      if (inUse.has(key)) continue;
      URL.revokeObjectURL(image.url);
      symbolImages.delete(key);
    }
  }
  if (data.target && data.ratio === 32768) validateMorph();
  if (current?.frame === frame && placed().some(i => imageKey(editOf(i)) === id))
    present(current, !current.instances.length && placed().length === 1);
  else if (onion) showOnion();
}

canvas.addEventListener('pointerdown', event => {
  if (!view || saving || (event.button !== 0 && event.button !== 1)) return;
  const p = point(event.clientX, event.clientY);
  if (!p) return;
  // Commit an inspector field before starting a gesture.
  canvas.focus({ preventScroll: true });
  if (playing) setPlaying(false);
  if (event.button === 1 || holdSpace) {
    gesture = { pointer: event.pointerId, pan: true, clientX: event.clientX, clientY: event.clientY,
      scale: stage.getScreenCTM().a, view: { ...view } };
  } else if (pathMode && pathContext() && event.target.hasAttribute('data-knot')) {
    picked = Number(event.target.dataset.knot);
    gesture = {pointer:event.pointerId, point:p, pathEdit:pathContext(), item:item(), index:picked};
    drawGuides();
  } else if (current?.frame === frame) {
    if (placement) {
      placeAt(p);
      event.preventDefault();
      return;
    }
    const node = event.target.closest('[data-depth]');
    if (node) select(Number(node.dataset.depth), true);
    const i = item();
    if (!i || blocked(i.depth) || (!node && layers.get(i.depth)?.dataset.depth !== undefined)) return;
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
  if (gesture.pathEdit) {
    const {guide,first,last} = gesture.pathEdit;
    const path = movePoint(guide.path,gesture.index,p.x-gesture.point.x,p.y-gesture.point.y,event.shiftKey);
    gesture.next = path;
    if (first && gesture.item) {
      const xy = poseSampler({...guide,path})((frame-first)/(last-first));
      refreshLayer(gesture.item,xy);
      showSelection(xy);
    }
    drawGuides();
    return;
  }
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
$('add-symbol').onclick = openLibrary;
$('cancel-library').onclick = () => $('library').close();
$('symbols').onclick = event => {
  const row = event.target.closest('[data-character]');
  if (row) choosePlacement(Number(row.dataset.character));
};
$('symbol-search').oninput = renderLibrary;
$('symbol-category').onchange = renderLibrary;
$('remove-instance').onclick = removeInstance;
$('edit-symbol').onclick = editSymbol;
$('add-frame').onclick = appendFrame;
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
function fitWorkspace() {
  if (!fitView) return;
  view = { ...fitView };
  const overlay = stage.querySelector('[data-guides]');
  if (overlay?.childElementCount) {
    const box = overlay.getBBox(), margin = Math.max(box.width, box.height) * .05;
    const right = Math.max(view.x + view.width, box.x + box.width + margin);
    const bottom = Math.max(view.y + view.height, box.y + box.height + margin);
    view.x = Math.min(view.x, box.x - margin);
    view.y = Math.min(view.y, box.y - margin);
    view.width = right - view.x;
    view.height = bottom - view.y;
  }
  drawView();
  showSelection();
}
$('fit').onclick = fitWorkspace;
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
  const depths = physicalDepths(timeline.depths());
  const ranges = [...masks].map(([d,m]) => ({depth:depths.get(d), end:depths.get(m.end) ?? 0}));
  post('save', { frame, layout: structural(), order: order.size ? timeline.depths() : [], added: added(),
    masks: ranges, design: designData(depths),
    instances: Array.from(instances.values(), ({tween, spanStart, ...edit}) => edit),
    texts: [...texts.values()], sounds: [...sounds.values()] });
}

$('close').onclick = close;
$('keep').onclick = () => $('discard').close();
$('discard-edits').onclick = () => post('close');
$('save').onclick = save;

document.addEventListener('keydown', event => {
  if ($('motion').open || $('organize').open) return;
  if (event.ctrlKey && event.key.toLowerCase() === 's') {
    event.preventDefault();
    save();
  }
  if (event.key === 'Escape' && placement) { event.preventDefault(); cancelPlacement(); }
  if (event.target.matches('input, textarea, select') || saving || $('discard').open || $('library').open) return;
  if (gesture?.pathEdit) {
    if (event.key === 'Escape') endGesture(false);
    event.preventDefault();
    return;
  }
  if (!event.ctrlKey && !event.altKey && !buttonMode && event.key.toLowerCase()==='p') {
    if (!event.repeat) $('edit-path').click();
    return;
  }
  if (pathMode && event.key === 'Escape') { setPathTool(false); return; }
  if (pathMode && event.key === 'Delete') {
    event.preventDefault();
    const context = pathContext();
    if (context && picked>0 && picked%3===0 && picked<context.guide.path.length-1) {
      const path = context.guide.path.slice();
      path.splice(picked-1,3);
      picked = -1;
      applyPath(context,path);
    }
    return;
  }
  if (event.ctrlKey && ['c', 'v'].includes(event.key.toLowerCase())) {
    event.preventDefault();
    $(event.key.toLowerCase() === 'c' ? 'copy-keys' : 'paste-keys').click();
    return;
  }
  if (!event.ctrlKey && !event.altKey) {
    const shortcuts = { i: openLibrary, e: editSymbol, f6: addKey, f7: appendFrame, delete: removeInstance };
    const shortcut = shortcuts[event.key.toLowerCase()];
    if (shortcut) { event.preventDefault(); shortcut(); return; }
  }
  if (event.target.matches('button') && !event.ctrlKey) return;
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
    if (event.ctrlKey && direction[0] && !buttonMode && controls.cells.size) {
      const {depth,frame:from} = controls.cells.values().next().value;
      moveKey(depth,from,from+direction[0]);
      return;
    }
    const [x, y] = position(i);
    const step = event.shiftKey ? 10 : 1;
    const path = pathMode && pathContext();
    if (path && path.guide.path[picked]) {
      applyPath(path,movePoint(path.guide.path,picked,twips(direction[0]*step),twips(direction[1]*step),false));
      return;
    }
    updateSelected({ x: twips(px(x) + direction[0] * step), y: twips(px(y) + direction[1] * step) });
  }
});
document.addEventListener('keyup', event => { if (event.key === ' ') holdSpace = false; });
window.addEventListener('blur', () => { holdSpace = false; });

host?.addEventListener('message', ({ data }) => {
  switch (data.action) {
    case 'open':
      localize(data.locale);
      buttonMode = !!data.button;
      original.clear();
      nativeMasks.clear();
      for (const row of data.tracks ?? []) if (row.kind === 'layer') {
        original.set(row.depth, row.keys);
        if (row.keys.some(k => k[5] > row.depth)) nativeMasks.add(row.depth);
      }
      restoreDesign(data.design);
      $('mask').hidden = $('guide').hidden = buttonMode;
      for (const id of ['add-frame', 'add-key', 'tween', 'morph', 'onion-tools', 'track-tip', 'play']) $(id).hidden = buttonMode;
      $('name').parentElement.hidden = document.querySelector('[data-label="renameHint"]').hidden = buttonMode;
      timeline.load(data, labels);
      $('title').textContent = data.title;
      previewFrames = originalTotal = data.count;
      for (const entry of data.symbols ?? []) symbols.set(entry.character, entry);
      $('symbol-category').replaceChildren(new Option(labels.all, ''), ...[...new Set(
        [...symbols.values()].map(entry => entry.category).filter(Boolean)
      )].sort((a, b) => a.localeCompare(b)).map(category => new Option(category, category)));
      fps = data.fps;
      ready = true;
      updateFrameCount();
      request(data.frame);
      break;
    case 'frame':
      if ((data.revision ?? 0) !== revision) return;
      remember(data);
      if (Math.min(previewFrames, frame) === data.frame)
        present(frame === data.frame ? data : blankFrame(data), buttonMode || !view);
      break;
    case 'ghost':
    case 'ghost-error':
      if (data.revision !== revision) return;
      pendingGhosts.delete(data.frame);
      if (data.svg) remember(data);
      showOnion();
      break;
    case 'symbol':
      cacheSymbol(data);
      break;
    case 'symbol-error':
      waitingSymbols.delete(imageKey(data));
      if (data.target && motion?.morph && Number($('target').value) === data.target) return validateMorph(true);
      state(data.message, true);
      break;
    case 'sound':
      if (pendingSound === data.character) {
        pendingSound = undefined;
        activeSound?.pause();
        activeSound = new Audio(`data:${data.mime};base64,${data.data}`);
        activeSound.play().catch(error => state(error.message, true));
      }
      break;
    case 'drawing-updated':
      drawingChanged = true;
      for (const [id, image] of symbolImages) {
        if (typeof id !== 'string') continue;
        URL.revokeObjectURL(image.url);
        symbolImages.delete(id);
      }
      pendingGhosts.clear();
      requestedGhosts.clear();
      waitingSymbols.clear();
      cache.clear();
      cacheSize = 0;
      current = null;
      if (symbolImages.has(data.character)) URL.revokeObjectURL(symbolImages.get(data.character).url);
      symbolImages.delete(data.character);
      waitingSymbols.delete(data.character);
      changed();
      request(frame);
      break;
    case 'frame-error':
      if ((data.revision ?? 0) !== revision) return;
      if (Math.min(previewFrames, frame) === data.frame) {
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
initPanels(() => { if (view) { drawView(); showSelection(); } });
post('ready');
