import { editEffects } from './timeline-effects-panel.js';
import { effectsAt, emptyEffects, effectSampler } from './timeline-effects.js';
import { paint as paintEffect, previewEffects } from './timeline-fx-preview.js';
import { timelineStrip, keyAt, authoredAt, snapshotKey } from './timeline-strip.js';
import { angleBetween, timingAt } from './timeline-motion.js';
import { motionSampler, validProfile, matchesProfile } from './timeline-profiles.js';
import { presetLibrary } from './timeline-preset-panel.js';
import { makePreset } from './timeline-presets.js';
import { staggerMotion } from './timeline-stagger.js';
import { clipPlan, clipData, readClip, copyBlocks, pastePlan, takeBlocks } from './timeline-clips.js';
import { selectCells, offsets, retimePlan } from './timeline-selection.js';
import { movePoint, splitNear, poseSampler, pathHandles } from './timeline-path.js';
import { curveEditor, geometry, validGuide } from './timeline-curves.js';
import { initPanels, physicalDepths } from './timeline-panels.js';
import { initDocks } from './timeline-docks.js';
import { symbolDialog } from './timeline-symbol.js';
import { editSpan, inSpan, collectFrames, adjustPose, swapPose, duplicateDefinition } from './timeline-batch.js';
import { groupIndex, regroup, remapGroups, retimeGroups, distribute, usedSymbols } from './timeline-objects.js';
import { readRulers, paintRulers } from './timeline-rulers.js';
import { bounds, project, center, anchors, alignmentIndex, grips, transformGesture, applyTransform } from './timeline-transform.js';

const $ = id => document.getElementById(id);
const host = window.chrome?.webview;
const post = (action, data = {}) => host?.postMessage({ action, ...data });
const stage = $('stage');
const canvas = $('canvas');
const ns = 'http://www.w3.org/2000/svg';
const messages = {
  fr: {
    motionLane:'Mouvements', holdLane:'Pause', editLane:'Clic pour sélectionner · Ctrl ou Maj pour étendre · Ctrl+C pour copier\nGlisser pour déplacer · Bord pour régler la durée · Maj pour décaler la séquence · Double-clic pour modifier',
    copyBlocks:'Copier les mouvements (Ctrl+C)', pasteBlocks:'Coller les mouvements (Ctrl+V)',
    moveHere:'Déplacer', copyHere:'Copier', dropHint:'Glisser sur un autre calque · Ctrl pour copier',
    blocksCopied:n=>n+' mouvement(s) copié(s) · Choisis une image sur un autre calque puis tape Ctrl+V.',
    effects:'Effets et fusion', clearFx:'Réinitialiser', filters:'Filtres', colorFx:'Effet de couleur',
    blend:'Mode de fusion', animateFx:'Animer jusqu’à une image', motionFx:'Interpoler les effets des deux poses',
    switchFx:'Bascule (%)', fxHint:'Réglez la pose finale. La bascule détermine quand changer de mode de fusion. Le curseur prévisualise les effets sur la pose actuelle.',
    approx:'Aperçu approché de la soustraction. Le SWF conserve le mode Soustraction.',
    legacyFx:'Les filtres et la fusion nécessitent un fichier SWF version 8 ou supérieure.',
    fxConflict:'La plage doit contenir le même symbole à chaque image sur ce calque.',
    multi:'Multi-image', multiHint:'Modifier plusieurs images · Plage ou cellules choisies avec Ctrl et Maj',
    rangeFrom:'De', rangeTo:'à', rangeAll:'Toutes', finishRange:'Terminer', adjustTitle:'Transformer…',
    adjustNote:'Les valeurs s’ajoutent au mouvement existant. Chaque occurrence tourne et change de taille autour de son origine.',
    applyBatch:'Appliquer', adjustCount:(n,f)=>`${n} occurrence${n>1?'s':''} sur ${f} image${f>1?'s':''}`,
    rangeEmpty:'Aucune occurrence modifiable sur ces images.', rangeTargets:n=>n+' calque'+(n>1?'s':''),
    rangeLimit:'Sélectionnez au maximum 100 000 cellules.',
    duplicateTitle:'Dupliquer le symbole', duplicate:'Dupliquer', copySuffix:'copie',
    useCopy:'Utiliser la copie pour la sélection', copyNote:'La copie est indépendante. Les ressources imbriquées restent partagées. Les liaisons de classe restent sur l’original.',
    swapTitle:'Remplacer le symbole', swap:'Remplacer…', swapNote:'Choisissez le nouveau symbole. Les positions, matrices, noms et effets sont conservés.',
    objects:'Objets', objectMenu:'Actions sur la sélection', groupObjects:'Grouper', grouped:'Groupe',
    ungroupKey:'Ctrl+Maj+G', distributeKey:'Ctrl+Maj+D', distribute:'Répartir sur des calques',
    makeSymbol:'Symbole…', convertTitle:'Convertir en symbole', symbolName:'Nom dans la bibliothèque',
    kindTitle:'Type', buttonType:'Bouton', registration:'Point d’origine', createSymbol:'Créer le symbole',
    clipNote:'Les noms des occurrences restent accessibles à l’intérieur du nouveau clip.',
    buttonNote:'Les quatre états reprennent la sélection. Les boutons ne conservent pas les noms des enfants.',
    convertNote:'Seule l’image active est convertie. Le symbole prend la place de l’objet au premier plan. Vérifiez les chemins utilisés dans vos scripts.',
    symbolConflict:'Choisissez un nom de symbole disponible.', noId:'Aucun identifiant de symbole disponible dans ce SWF.',
    buttonMorph:'Conservez un MovieClip pour préserver les formes interpolées.',
    parts:(n,f)=>n+' objet'+(n>1?'s':'')+' · Image '+f, splitLayers:'Calques créés',
    otherDrafts:n=>n+' autre'+(n>1?'s timelines modifiées':' timeline modifiée'),
    rulerTitle:'Repères fixes', vertical:'＋ Vertical', horizontal:'＋ Horizontal', rulerPosition:'Position (px)', center:'Centre',
    rulerHint:'Laisse la position vide pour centrer le repère. Glisse une ligne pour la déplacer, double-clique pour la retirer.',
    clearRulers:'Effacer les repères fixes', rulerLimit:'Maximum de 128 repères par timeline.',
    breadcrumb:'Chemin du symbole', clipTitle:'Modifier le clip', enterClip:'Modifier ce symbole sur place (double-clic ou E) · Toutes les occurrences seront mises à jour',
    singular:'Ce clip est aplati. Rétablis son échelle pour pouvoir le modifier sur la scène.',
    freeTitle:'Transformation', freeTool:'Transformation libre (Q) · Maj+clic pour sélectionner plusieurs objets',
    freeHint:'Maj pour contraindre · Alt pour transformer autour du pivot · Ctrl sur un côté pour incliner',
    groupCount:n=>n+' instances sélectionnées', removeGroup:'Retirer la sélection',
    groupHint:'Aligne les objets sur les bords ou le centre de la sélection. Glisse le cercle central pour déplacer le pivot.',
    leftEdge:'À gauche',rightEdge:'À droite',centerX:'Centrer horizontalement',topEdge:'En haut',bottomEdge:'En bas',centerY:'Centrer verticalement',
    snapTitle:'Repères', snapTool:'Repères d’alignement magnétiques (S) · Alt pour les suspendre',
    invalidTransform:'Transformation hors des limites du SWF.',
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
    orientPath:'Orienter selon la trajectoire', angleOffset:'Décalage (°)', presets:'Préréglages',
    orientHelp:'L’axe X positif suit le déplacement. Ajuste le décalage si ton dessin pointe dans une autre direction.',
    presetHint:'Enregistre ce mouvement sur ce PC ou choisis un préréglage. La trajectoire repart de la position de l’occurrence sélectionnée.',
    presetName:'Nom du préréglage', savePreset:'Enregistrer', usePreset:'Charger le mouvement', keepDuration:'Garder la durée actuelle',
    usePresetFx:'Reprendre les effets de fin', renamePreset:'Renommer', updatePreset:'Remplacer', removePreset:'Supprimer',
    presetEmpty:'Aucun mouvement enregistré. Donne un nom à ton interpolation pour la réutiliser.',
    presetSaved:'Préréglage enregistré', presetRemoved:'Préréglage supprimé', presetDuplicate:'Ce nom est déjà utilisé.',
    presetStale:'Ce préréglage a changé dans une autre fenêtre. Rouvre la bibliothèque.',
    presetError:'Impossible de lire ou d’enregistrer la bibliothèque locale.', presetBounds:'Ce mouvement dépasse les limites de la timeline ou de la scène.',
    presetInvalid:'Vérifie le nom, les valeurs et la durée du mouvement.', presetFrames:'images', presetCurves:n=>n===1?'1 courbe':n+' courbes',
    importMotions:'Importer…', exportMotion:'Exporter…', exportMotions:'Tout exporter…',
    presetImported:'Ajouts · {added}   Noms adaptés · {renamed}', presetExported:'Export terminé',
    presetImportFailed:'Fichier de préréglages invalide, incompatible ou trop volumineux. Bibliothèque inchangée.',
    presetWriteFailed:'Impossible d’enregistrer le fichier de préréglages.',
    staggerTitle:'Mouvement en série', staggerApply:n=>'Animer les '+n+' occurrences',
    sequenceTitle:'Séquence de mouvement', playMotion:'Enchaîner, inverser ou répéter…', currentMotion:'Interpolation en cours',
    sequenceHint:'Clique sur + pour ajouter une étape à la fin. Clique sur un préréglage pour remplacer l’étape sélectionnée.',
    sequenceSteps:'Étapes', stepLength:'Durée de l’étape', addStep:'Ajouter à la fin', upStep:'Monter', downStep:'Descendre',
    dropStep:'Supprimer l’étape', copyStep:'Dupliquer l’étape',
    stepPlayback:'Lecture de l’étape', stepReverse:'Inverser l’étape',
    stepPause:'Pause après (images)',
    sequenceLibrary:'Mes séquences', saveSequence:'Enregistrer la séquence…', sequenceName:'Nom de la séquence',
    sequenceNote:'Conserve les mouvements, les pauses et les réglages de lecture sur ce PC. Charger remplace la séquence en cours sans modifier la timeline.',
    saveCopy:'Enregistrer sous', replaceSequence:'Remplacer par la séquence en cours', loadSequence:'Charger la séquence',
    noSequences:'Aucune séquence enregistrée.', sequenceSaved:'Séquence enregistrée.', sequenceLoaded:'Séquence chargée',
    importSequence:'Importer une séquence…', exportSequence:'Exporter la séquence…',
    importStep:'Importer un mouvement…', exportStep:'Exporter l’étape…',
    invalidSequenceFile:'Fichier de séquences invalide, incompatible ou trop volumineux. Bibliothèque inchangée.',
    previewMotion:'Aperçu', previewFirst:'Aperçu de la première occurrence',
    playbackMode:'Lecture de la séquence', playOnce:'Une fois', playLoop:'Boucle', playPing:'Aller-retour',
    playCycles:'Cycles', reverseMotion:'Inverser la séquence', applySequence:'Appliquer la séquence',
    staggerHint:'Avec un décalage de 0, toutes les occurrences démarrent ensemble.',
    staggerEmpty:'Importe un préréglage ou enregistre un mouvement depuis l’interpolation d’une seule occurrence.',
    staggerGap:'Décalage (images)', staggerOrder:'Ordre de départ',
    layersDown:'Calques · haut vers bas', layersUp:'Calques · bas vers haut',
    fromLeft:'Scène · gauche vers droite', fromRight:'Scène · droite vers gauche',
    fromTop:'Scène · haut vers bas', fromBottom:'Scène · bas vers haut',
    staggerRange:(a,b)=>'Images '+a+' → '+b+' · '+(b-a+1)+' images au total',
    staggerOverwrite:'Remplacer les clés existantes des mêmes occurrences sur toute la plage',
    staggerLarge:'Trop de données pour cette timeline. Réduis la durée, le décalage ou la sélection.',
    skew:'Inclinaison relative', timingTitle:'Courbes de mouvement', linkScale:'Lier les échelles X et Y', compareCurves:'Superposer les courbes',
    finishFx:'Effets de fin…', timeAdd:'+ Point', timeX:'Temps %', timeY:'Valeur %', copyCurve:'Copier', pasteCurve:'Coller',
    timeHelp:'Double-clique pour ajouter un point. Glisse les poignées pour ajuster la progression. Les propriétés sans courbe suivent leur parent.',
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
    motionLane:'Motions', holdLane:'Pause', editLane:'Click to select · Ctrl or Shift to extend · Ctrl+C to copy\nDrag to move · Drag edge to resize · Shift to slide sequence · Double-click to edit',
    copyBlocks:'Copy motions (Ctrl+C)', pasteBlocks:'Paste motions (Ctrl+V)',
    moveHere:'Move', copyHere:'Copy', dropHint:'Drag to another layer · Ctrl to copy',
    blocksCopied:n=>n+' motion(s) copied · Select a frame on another layer and press Ctrl+V.',
    effects:'Effects and blending', clearFx:'Reset', filters:'Filters', colorFx:'Color effect',
    blend:'Blend mode', animateFx:'Animate to frame', motionFx:'Tween effects between poses',
    switchFx:'Switch (%)', fxHint:'Set the final appearance. Switch sets when the blend mode changes. Scrub to preview effects on the current pose.',
    approx:'Approximate subtract preview. The SWF retains the Subtract mode.',
    legacyFx:'Filters and blending require SWF version 8 or later.',
    fxConflict:'All frames in the range must contain the same symbol on this layer.',
    multi:'Multi-frame', multiHint:'Edit multiple frames · Set a range or select cells with Ctrl and Shift',
    rangeFrom:'From', rangeTo:'to', rangeAll:'All', finishRange:'Done', adjustTitle:'Transform…',
    adjustNote:'Values are relative to the existing motion. Each instance rotates and scales around its registration point.',
    applyBatch:'Apply', adjustCount:(n,f)=>`${n} instance${n===1?'':'s'} across ${f} frame${f===1?'':'s'}`,
    rangeEmpty:'No editable instances on these frames.', rangeTargets:n=>n+' layer'+(n===1?'':'s'),
    rangeLimit:'Select up to 100,000 cells.',
    duplicateTitle:'Duplicate symbol', duplicate:'Duplicate', copySuffix:'copy',
    useCopy:'Use the copy for this selection', copyNote:'The copy is independent. Nested resources stay shared. Class linkages stay on the original.',
    swapTitle:'Swap symbol', swap:'Swap…', swapNote:'Choose a new symbol. Position, transform, instance names and effects are preserved.',
    objects:'Objects', objectMenu:'Selection actions', groupObjects:'Group', grouped:'Group',
    ungroupKey:'Ctrl+Shift+G', distributeKey:'Ctrl+Shift+D', distribute:'Distribute to layers',
    makeSymbol:'Symbol…', convertTitle:'Convert to symbol', symbolName:'Library name',
    kindTitle:'Type', buttonType:'Button', registration:'Registration', createSymbol:'Create symbol',
    clipNote:'Instance names remain accessible inside the new clip.',
    buttonNote:'All four states start with this selection. Buttons do not preserve child instance names.',
    convertNote:'Only the current frame is converted. The symbol replaces the frontmost selected object. Check paths used in your scripts.',
    symbolConflict:'Choose an available symbol name.', noId:'No symbol ID is available in this SWF.',
    buttonMorph:'Use a MovieClip to preserve interpolated shapes.',
    parts:(n,f)=>n+' object'+(n>1?'s':'')+' · Frame '+f, splitLayers:'Layers created',
    otherDrafts:n=>n+' other edited timeline'+(n>1?'s':''),
    rulerTitle:'Fixed guides', vertical:'＋ Vertical', horizontal:'＋ Horizontal', rulerPosition:'Position (px)', center:'Center',
    rulerHint:'Leave the position blank to center the guide. Drag a line to move it or double-click to remove it.',
    clearRulers:'Clear fixed guides', rulerLimit:'Up to 128 fixed guides per timeline.',
    breadcrumb:'Symbol path', clipTitle:'Edit clip', enterClip:'Edit this symbol in place (double-click or E) · Updates all instances',
    singular:'This clip is flattened. Restore its scale to edit it in place.',
    freeTitle:'Transform', freeTool:'Free transform (Q) · Shift+click to select multiple objects',
    freeHint:'Shift to constrain · Alt to transform around the pivot · Ctrl on a side to skew',
    groupCount:n=>n+' instances selected', removeGroup:'Remove selection',
    groupHint:'Align objects to the edges or center of the selection. Drag the center circle to move the pivot.',
    leftEdge:'Align left',rightEdge:'Align right',centerX:'Center horizontally',topEdge:'Align top',bottomEdge:'Align bottom',centerY:'Center vertically',
    snapTitle:'Guides', snapTool:'Smart alignment guides (S) · Hold Alt to suspend snapping',
    invalidTransform:'Transform exceeds the SWF limits.',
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
    orientPath:'Orient to path', angleOffset:'Offset (°)', presets:'Presets',
    orientHelp:'The positive X axis follows the direction of travel. Adjust the offset if your artwork faces another way.',
    presetHint:'Save this motion on this PC or choose a preset. The path starts at the selected instance’s position.',
    presetName:'Preset name', savePreset:'Save preset', usePreset:'Load motion', keepDuration:'Keep current duration',
    usePresetFx:'Include end effects', renamePreset:'Rename', updatePreset:'Replace', removePreset:'Delete',
    presetEmpty:'No saved motions yet. Name your tween to reuse it on another instance.',
    presetSaved:'Preset saved', presetRemoved:'Preset deleted', presetDuplicate:'This name is already in use.',
    presetStale:'This preset changed in another window. Reopen the library.',
    presetError:'Unable to read or save the local library.', presetBounds:'This motion exceeds the timeline or stage limits.',
    presetInvalid:'Check the preset name, values and motion duration.', presetFrames:'frames', presetCurves:n=>n===1?'1 curve':n+' curves',
    importMotions:'Import…', exportMotion:'Export…', exportMotions:'Export all…',
    presetImported:'Added · {added}   Renamed · {renamed}', presetExported:'Export complete',
    presetImportFailed:'Invalid, unsupported or oversized preset file. Your library is unchanged.',
    presetWriteFailed:'Could not save the motion preset file.',
    staggerTitle:'Stagger motion', staggerApply:n=>'Animate '+n+' instances',
    sequenceTitle:'Motion sequence', playMotion:'Chain, reverse or repeat…', currentMotion:'Current tween',
    sequenceHint:'Click + to append a step. Click a preset to replace the selected step.',
    sequenceSteps:'Steps', stepLength:'Step length', addStep:'Append step', upStep:'Move up', downStep:'Move down',
    dropStep:'Delete step', copyStep:'Duplicate step',
    stepPlayback:'Step playback', stepReverse:'Reverse step',
    stepPause:'Pause after (frames)',
    sequenceLibrary:'My sequences', saveSequence:'Save sequence…', sequenceName:'Sequence name',
    sequenceNote:'Keep motions, pauses and playback settings on this PC. Loading replaces the current sequence without editing the timeline.',
    saveCopy:'Save as', replaceSequence:'Replace with current sequence', loadSequence:'Load sequence',
    noSequences:'No saved sequences yet.', sequenceSaved:'Sequence saved.', sequenceLoaded:'Sequence loaded',
    importSequence:'Import sequence…', exportSequence:'Export sequence…',
    importStep:'Import motion…', exportStep:'Export step…',
    invalidSequenceFile:'Invalid, incompatible or oversized sequence file. Library unchanged.',
    previewMotion:'Preview', previewFirst:'Preview the first instance',
    playbackMode:'Sequence playback', playOnce:'Once', playLoop:'Loop', playPing:'Ping-pong',
    playCycles:'Cycles', reverseMotion:'Reverse sequence', applySequence:'Apply sequence',
    staggerHint:'Set the delay to 0 to start all instances together.',
    staggerEmpty:'Import a preset or save one from the tween editor on a single instance.',
    staggerGap:'Delay (frames)', staggerOrder:'Start order',
    layersDown:'Layers · top to bottom', layersUp:'Layers · bottom to top',
    fromLeft:'Stage · left to right', fromRight:'Stage · right to left',
    fromTop:'Stage · top to bottom', fromBottom:'Stage · bottom to top',
    staggerRange:(a,b)=>'Frames '+a+' → '+b+' · '+(b-a+1)+' frames in total',
    staggerOverwrite:'Replace existing keys on the same instances across the full range',
    staggerLarge:'Too much data for this timeline. Reduce the length, delay or selection.',
    skew:'Relative skew', timingTitle:'Motion curves', linkScale:'Link X and Y scale', compareCurves:'Overlay curves',
    finishFx:'End effects…', timeAdd:'+ Point', timeX:'Time %', timeY:'Value %', copyCurve:'Copy', pasteCurve:'Paste',
    timeHelp:'Double-click to add a point. Drag handles to shape the progression. Properties without a curve follow their parent.',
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
const definitions=new Map(), enabled=new Map();
let freeIds=[];
const objectGroups=new Map(), layerNames=new Map();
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
const motionClips=new Map();
const controls = { cells:new Map(), selectionVersion:0, order, hidden, locked, blocked, toggle: toggleLayer, reorder: moveLayer,
  motionClips, retimeClip, openClip, dropMotion, stop:()=>setPlaying(false), fail:message=>state(message??labels.presetBounds,true),
  pickBlocks:selection=>{controls.blocks=selection;toolState();},
  folders, guides, folded, hiddenGuides, layerNames, isMask, folderAction, guideAction, editGuide,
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
    if (!next) return state(labels.rangeLimit,true);
    setCells(next,start);
    if (controls.span && next.size>1) setSpan(editSpan(1,total,next),false);
    else if (controls.span?.cells) setSpan(editSpan(controls.span.first,controls.span.last),false);
  } else setCells();
  if (depth !== undefined && (depth !== selected || group.size)) select(depth, true, false, true);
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
const perFrame = new Map(), originalTexts = new Map();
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
const textOf = i => texts.get(i.character)?.text ?? originalTexts.get(i.character) ?? i.text;
const added = () => frameEdits.get('added') ?? 0;
const dirty = () => drawingChanged || enabled.size > 0 || texts.size > 0 || scopeDirty() || [...drafts.values()].some(d=>d.dirty);
const scopeDirty = () => instances.size > 0 || sounds.size > 0 || added() > 0 ||
  layout.size > 0 || order.size > 0 || masks.size > 0 || designDirty;
const px = twips => twips / 20;
const twips = pixels => Math.max(-(2 ** 30), Math.min(2 ** 30 - 1, Math.round(pixels * 20)));

// A symbol owns a single draft, including its undo stacks. An occurrence owns
// the parent transform and faded surroundings. Never bake either into the SWF.
const drafts = new Map(), trail = [];
const savedProfiles = new Map();
const rulers = new Map();
let rulerId=0;
const scopeState = [instances, frameEdits, layout, newLayers, sounds, order, hidden, locked, rulers,
  folders, guides, folded, hiddenGuides, masks, objectGroups, layerNames, savedProfiles, motionClips];
let pendingNavigation, plane = stage, stageRect;
const scope = () => trail.at(-1);
const canEnter = i => i && ['MovieClip','DefineSprite','DefineButton','DefineButton2']
  .includes(symbols.get(i.character)?.type ?? i.type) && !trail.some(c=>c.id===i.character);
function paintCrumbs() {
  const crumbs=$('crumbs');
  crumbs.replaceChildren();
  trail.forEach((entry,index)=>{
    if (index) {
      const chevron=document.createElement('i');
      chevron.textContent='›';
      crumbs.append(chevron);
    }
    const last=index===trail.length-1;
    const label=document.createElement(last?'strong':'button');
    if (last) { label.id='title'; label.setAttribute('aria-current','page'); }
    else label.onclick=()=>navigate(index);
    label.title=label.textContent=entry.title;
    crumbs.append(label);
  });
  crumbs.scrollLeft=crumbs.scrollWidth;
}
function timelinePayload() {
  const depths = physicalDepths(timeline.depths());
  return { scope:scope().id, frame, layout:structural(), order:order.size ? timeline.depths() : [], added:added(),
    masks:[...masks].map(([d,m])=>({depth:depths.get(d),end:depths.get(m.end)??0})), design:designData(depths),
    instances:Array.from(instances.values(),({tween,spanStart,effectTween,...edit})=>edit), sounds:[...sounds.values()] };
}
function projectPayload(except) {
  const root=trail[0].id, clips=[];
  let payload;
  for (const [id,draft] of drafts) {
    if (id===scope().id) continue;
    if (id===root) payload=draft.payload;
    else if (draft.dirty && id!==except) clips.push(draft.payload);
  }
  if (scope().id===root) payload=timelinePayload();
  else if (scope().id!==except && scopeDirty()) clips.push(timelinePayload());
  return {...payload,clips,texts:[...texts.values()],definitions:liveSymbols()};
}
function snapshotContext(i) {
  const copy=artwork.cloneNode(true);
  copy.querySelector('[data-ghosts]')?.remove();
  copy.querySelector('[data-depth="'+i.depth+'"]')?.remove();
  // SVG masks, filters and gradient IDs are local to a frame.
  const xml=new XMLSerializer().serializeToString(copy)
    .replace(/(\bid="|url\(#|href="#)/g,'$1back-'+trail.length+'-');
  const backdrop=document.importNode(new DOMParser().parseFromString(xml,'image/svg+xml').documentElement,true);
  backdrop.setAttribute('data-backdrop','');
  backdrop.setAttribute('opacity','.36');
  backdrop.setAttribute('transform',scope().matrix.toString());
  return backdrop;
}
function navigate(index) {
  if (!ready || saving || gesture || (current?.frame!==frame && index==null)) return;
  document.activeElement?.blur();
  setPlaying(false); cancelPlacement();
  let next;
  if (index==null) {
    const i=item();
    if (!canEnter(i) || blocked(i.depth) || trail.length>=32) return;
    const matrix=scope().matrix.multiply(new DOMMatrix([...matrixOf(i),...position(i)]));
    if (Math.abs(matrix.a*matrix.d-matrix.b*matrix.c)<1e-10) return state(labels.singular,true);
    const title=nameOf(i)||i.symbol||('MovieClip #'+i.character);
    next=[...trail,{id:i.character,title,matrix,age:i.age??0,backdrop:snapshotContext(i),urls:[]}];
  } else {
    if (index<0 || index>=trail.length-1) return;
    next=trail.slice(0,index+1);
  }
  const focus=next.at(-1).id;
  pendingNavigation={next,enter:index==null};
  saving=true;
  state(labels.loading);
  post('navigate',{...projectPayload(focus),focus});
}

function loadScope(data, initial) {
  let targetFrame=data.frame, restored=false;
  if (initial) {
    trail.push({id:data.scope??0,title:data.title,matrix:new DOMMatrix()});
  } else {
    if (!pendingNavigation || data.scope!==pendingNavigation.next.at(-1).id) return;
    if (pendingNavigation.conversion) {
      const {definition,changes,depth}=pendingNavigation.conversion;
      pendingNavigation=null;
      saving=false;
      definitions.set(definition.id,definition);
      batch(changes,depth ? [depth] : undefined);
      if (depth) select(depth);
      waitingSymbols.clear();
      reload(frame);
      return;
    }
    const {next,enter}=pendingNavigation;
    // Redo of a symbol creation rebuilds the same scope in the host.
    // Keep the frame range until we actually enter or leave a timeline.
    if (data.scope!==scope().id) setSpan(null,false);
    pendingNavigation=null;
    drafts.set(scope().id,{dirty:scopeDirty(),payload:timelinePayload(),selected,initialDesign,designDirty,
      stores:scopeState.map(m=>[...m]),undo:undo.splice(0),redo:redo.splice(0),view:{...view},query:$('search').value});
    for (const old of trail.slice(next.length)) for (const url of old.urls) URL.revokeObjectURL(url);
    for (const [id,d] of drafts) {
      if (!d.dirty && !d.undo.length && !d.redo.length && !next.some(entry=>entry.id===id)) drafts.delete(id);
    }
    trail.splice(0,trail.length,...next);
    for (const store of scopeState) store.clear();
    perFrame.clear();
    const draft=drafts.get(scope().id);
    drafts.delete(scope().id);
    if (draft) {
      draft.stores.forEach((entries,j)=>{
        const store=scopeState[j];
        if (store instanceof Set) for (const value of entries) store.add(value);
        else for (const [id,value] of entries) apply({target:store,id},value);
      });
      undo.push(...draft.undo);
      redo.push(...draft.redo);
      initialDesign=draft.initialDesign; designDirty=draft.designDirty;
      restored=true;
    }
    selected=enter?null:draft?.selected;
    targetFrame=enter?1+scope().age%(data.count+added()):draft?.payload.frame??1;
    if (!enter && draft) view=draft.view;
    $('search').value=draft?.query??'';
    picked=-1; setPathTool(false); setCells(); clearGroup();
    clipboard=null; controls.clearBlocks(); activeSound?.pause(); pendingSound=undefined;
    cache.clear(); cacheSize=0; current=null;
    pendingGhosts.clear(); requestedGhosts.clear(); waitingSymbols.clear();
    const pinned=enter && new Set([...scope().backdrop.querySelectorAll('image')].map(img=>img.getAttribute('href')));
    for (const image of symbolImages.values()) {
      if (pinned && pinned.has(image.url)) scope().urls.push(image.url);
      else URL.revokeObjectURL(image.url);
    }
    symbolImages.clear();
    saving=false;
    stage.replaceChildren();
    artwork=selection=null;
    plane=stage;
  }
  buttonMode=!!data.button;
  original.clear();
  nativeMasks.clear();
  for (const row of data.tracks??[]) if (row.kind==='layer') {
    original.set(row.depth,row.keys);
    if (row.keys.some(k=>k[5]>row.depth)) nativeMasks.add(row.depth);
  }
  if (!restored) restoreDesign(data.design,data.count);
  $('mask').hidden=$('guide').hidden=buttonMode;
  for (const id of ['add-frame','add-key','tween','morph','onion-tools','track-tip','play']) $(id).hidden=buttonMode;
  $('name').parentElement.hidden=document.querySelector('[data-label="renameHint"]').hidden=buttonMode;
  timeline.load(data,labels);
  paintCrumbs();
  previewFrames=originalTotal=data.count;
  frame=targetFrame;
  ready=true;
  updateFrameCount();
  if (initial) request(frame);
  else { reload(frame); changed(); canvas.focus({preventScroll:true}); }
}
$('enter-clip').onclick=()=>navigate();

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
  const others=[...drafts.values()].filter(d=>d.dirty).length;
  $('status').classList.toggle('error', error);
  $('status').textContent = message || (placement ? labels.placementHint : [
    controls.cells.size > 1 && labels.selectedCells(controls.cells.size),
    others && labels.otherDrafts(others),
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
  $('group-fields').inert = !editable;
  $('transform').disabled = $('align').disabled = $('rule-menu').disabled = !active;
  $('crumbs').inert = saving;
  $('raise').disabled = !editable || index < 1;
  $('lower').disabled = !editable || index < 0 || index === depths.length - 1;
  $('copy-keys').disabled = !active || (!controls.blocks && (index < 0 || (!item() && !controls.cells.size)));
  $('copy-keys').title=$('copy-keys').ariaLabel=controls.blocks?labels.copyBlocks:labels.copyKeys;
  $('paste-keys').title=$('paste-keys').ariaLabel=clipboard?.draft?labels.pasteBlocks:labels.pasteKeys;
  $('paste-keys').disabled = !editable || index < 0 || !clipboard;
  $('new-layer').disabled = !active;
  $('folder').disabled = !active || index < 0;
  const activeItem = item(), edit = activeItem && editOf(activeItem);
  $('edit-frames').disabled = !active || total<2;
  $('frame-range').inert = saving;
  updateSpan();
  objectState(editable && activeItem);
  $('enter-clip').disabled = !editable || !canEnter(activeItem) || trail.length>=32 || group.size>1;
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
  $('group-motion').hidden=buttonMode;
  $('group-motion').disabled=$('tween').disabled;
  $('instance-sequence').hidden=buttonMode;
  $('instance-sequence').disabled=$('tween').disabled;
  $('tween').title=$('tween').ariaLabel=group.size>1?labels.staggerTitle:labels.tweenHint;
  $('morph').disabled = !canTween || group.size>1 || !activeItem.editable || isMask(selected) || (!!edit?.target && !edit.tween?.morph);
}

function changed(changes = []) {
  if (definitions.size && changes.some(c=>c.target===enabled || (c.target===instances &&
      (definitions.has(c.before?.character) || definitions.has(c.after?.character))))) syncLibrary();
  if (changes.some(c => [guides,folders,rulers,objectGroups,layerNames].includes(c.target)))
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
function batch(changes, afterSelection) {
  if (objectGroups.size && !changes.some(c=>c.target===objectGroups)) pruneGroups(changes);
  changes = changes.filter(c => JSON.stringify(c.before) !== JSON.stringify(c.after));
  if (!changes.length) return;
  // An ordinary key edit breaks the link only for the affected range. Undo
  // restores both the keys and their editable sequence, including in symbols.
  if (motionClips.size) {
    const updated=new Set(changes.filter(c=>c.target===motionClips).map(c=>c.id));
    for (const [id,{item,first,last}] of motionClips) {
      if (updated.has(id)) continue;
      if (changes.some(c=>{
        const value=c.after??c.before;
        return value?.depth===item.depth && (c.target===layout ||
          c.target===instances && value.frame>=first && value.frame<=last);
      })) changes.push(change(motionClips,id,undefined));
    }
  }
  for (const c of changes) apply(c, c.after);
  undo.push({ changes, frame, selected, group:[...group], afterSelection });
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
  const restored=restore==='after' ? entry.afterSelection : undefined;
  selected = restored ? restored.at(-1) : entry.selected;
  clearGroup();
  const selection=restored ?? entry.group;
  if (selection.length>1) group=new Set(selection);
  changed(entry.changes);
  // A symbol might have been undone before navigating into a different timeline.
  if (restore==='after' && entry.changes.some(c=>c.target===enabled)) {
    frame=entry.frame;
    const focus=scope().id;
    pendingNavigation={next:trail.slice(),enter:false};
    saving=true;
    state(labels.loading);
    post('navigate',{...projectPayload(focus),focus});
    return;
  }
  if (!buttonMode && entry.changes.some(c => c.target === layout)) reload(entry.frame,true);
  else if (frame !== entry.frame) request(entry.frame,true);
  else if (current) present(current, false);
}

function normalized(i, fields) {
  const edit = { ...fields, frame, depth: i.depth };
  if (!edit.keyframe && !edit.motion && edit.x === i.x && edit.y === i.y) {
    delete edit.x;
    delete edit.y;
  }
  if (edit.name === i.name) delete edit.name;
  if (edit.matrix?.every((value, index) => value === i.matrix[index])) delete edit.matrix;
  return 'x' in edit || 'name' in edit || 'matrix' in edit || edit.character || edit.effects ? edit : undefined;
}

function updateSelected(fields) {
  const i = item();
  if (!i || saving || blocked(i.depth)) return;
  if (controls.span && 'x' in fields) {
    const [x,y]=position(i);
    return adjustFrames(fields.x-x,fields.y-y);
  }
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

function request(number, restoreSelection=false) {
  if (!ready || saving || !Number.isFinite(number)) return;
  if (gesture) endGesture(false);
  if (number!==frame && !restoreSelection) clearGroup();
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
  if (controls.span && controls.span.last>total) setSpan(null,false);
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
  artwork.style.isolation='isolate';
  artwork.replaceChildren(...Array.from(parsed.children)
    .filter(node => !data.blank || node.localName === 'rect').map(node => document.importNode(node, true)));
  selection = svg('g',{'data-selection':''});
  selection.setAttribute('fill', 'none');
  selection.setAttribute('vector-effect', 'non-scaling-stroke');
  selection.setAttribute('stroke', '#ff883b');
  selection.setAttribute('stroke-width', '1.5');
  selection.setAttribute('stroke-linejoin', 'round');
  selection.setAttribute('pointer-events', 'none');
  selection.style.display = 'none';
  plane=stage;
  stageRect = trail.length===1 && !scope().id ? {x,y,width,height} : null;
  if (trail.length>1) {
    plane=svg('g',{transform:scope().matrix.toString(),'data-scope':scope().id});
    stage.replaceChildren(...trail.slice(1).map(c=>c.backdrop),plane);
  }
  plane.replaceChildren(artwork, selection);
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
    if (texts.has(i.character) || (originalTexts.has(i.character) && textOf(i)!==i.text)) refreshText(i);
  }
  const extras = placed();
  for (const i of extras) if (!hidden.has(i.depth)) drawPlaced(i);
  sortArtwork(artwork);
  paintAppearance();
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
  if (plane!==stage) fitView=project(fitView,scope().matrix);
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

function refreshLayer(i, point = position(i), matrix = matrixOf(i)) {
  const node = layers.get(i.depth)?.firstElementChild;
  if (node) node.setAttribute('transform', `matrix(${[...matrix, ...point].join(' ')})`);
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

let group=new Set(), freeMode=false, snapping=true, customPivot=null;
function clearGroup() {
  group.clear();
  customPivot=null;
}
function selectedItems() {
  if (group.size>1 && group.has(selected))
    return displayed().filter(i=>group.has(i.depth)&&!blocked(i.depth));
  const i=item();
  return i && !blocked(i.depth)?[i]:[];
}
function selectGroup(depths,reveal=false) {
  const index=groupIndex(objectGroups.get(frame));
  const expanded=new Set();
  for (const d of depths) {
    if (expanded.has(d)) continue;
    for (const member of index.get(d)??[d]) expanded.add(member);
  }
  const values=[...expanded].filter(d=>!blocked(d));
  if (values.length>1) setPathTool(false);
  select(values.at(-1)??null,reveal,true,false,values);
  state();
}
function chooseObject(depth,toggle) {
  const members=groupIndex(objectGroups.get(frame)).get(depth);
  if (!toggle && !members) return select(depth,true);
  if (blocked(depth)) return;
  const depths=new Set(toggle ? selectedItems().map(i=>i.depth) : []);
  const remove=depths.has(depth);
  for (const d of members??[depth]) {
    if (remove) depths.delete(d);
    else depths.add(d);
  }
  selectGroup([...depths],true);
}
function screenScale() {
  const m=plane.getScreenCTM();
  return {x:Math.hypot(m.a,m.b)||1, y:Math.hypot(m.c,m.d)||1};
}
function boxOf(i) {
  const box=layers.get(i.depth)?.getBBox();
  if (box && (box.width || box.height)) return box;
  const [x,y]=position(i);
  return {x,y,width:0,height:0};
}
function drawSelection(items,rects,box) {
  const scale=screenScale(), ux=1/scale.x, uy=1/scale.y;
  const mark=(tag,attrs)=>selection.append(svg(tag,{'vector-effect':'non-scaling-stroke',...attrs}));
  if (items.length>1) for (const rect of rects) mark('rect',{...rect,'stroke-width':1,opacity:.7});
  const outline={x:box.x,y:box.y,width:Math.max(box.width,ux*5),height:Math.max(box.height,uy*5)};
  mark('rect',{...outline,'stroke-dasharray':freeMode||items.length>1?'none':'4 2'});
  if ((!freeMode && items.length===1) || pathMode || playing || gesture?.handle==='move') return;
  const mid=center(box), pivot=gesture?.newPivot??customPivot??mid;
  const grip=(tag,handle,cursor,attrs)=>mark(tag,{'data-grip':handle,fill:'#fff',cursor,...attrs});
  mark('line',{x1:mid.x,y1:box.y,x2:mid.x,y2:box.y-24*uy});
  grip('ellipse','rotate','grab',{cx:mid.x,cy:box.y-24*uy,rx:5*ux,ry:5*uy});
  const xs=anchors(box,'x'),ys=anchors(box,'y');
  for (const [handle,[a,b]] of Object.entries(grips)) {
    if ((a===1 && box.width<24*ux) || (b===1 && box.height<24*uy)) continue;
    grip('rect',handle,handle+'-resize',{x:xs[a]-4*ux,y:ys[b]-4*uy,width:8*ux,height:8*uy});
  }
  grip('ellipse','pivot','crosshair',{cx:pivot.x,cy:pivot.y,rx:5*ux,ry:5*uy,fill:'#2b211c'});
  mark('ellipse',{cx:pivot.x,cy:pivot.y,rx:1.6*ux,ry:1.6*uy,fill:'white',stroke:'none'});
}

function showSelection() {
  if (!selection || !view || !plane.isConnected) return;
  selection.replaceChildren();
  const items=selectedItems();
  $('transform').setAttribute('aria-pressed',freeMode || items.length>1);
  selection.style.display=items.length?'':'none';
  $('transform-help').hidden=playing || pathMode || !items.length || (!freeMode && items.length<2);
  if (!items.length) return;
  const rects=items.map(boxOf);
  drawSelection(items,rects,bounds(rects));
}
function drawSnap(lines,box,scale) {
  for (const {axis,value,rect} of lines) {
    const vertical=axis==='x', along=vertical?'y':'x', area=rect?bounds([rect,box]):box;
    const low=area[along]-10/scale[along], high=area[along]+(vertical?area.height:area.width)+10/scale[along];
    const coords=vertical?{x1:value,x2:value,y1:low,y2:high}:{x1:low,x2:high,y1:value,y2:value};
    selection.append(svg('line',{...coords,'data-align-guide':axis,'vector-effect':'non-scaling-stroke',
      stroke:'#ef49c7','stroke-width':1.4}));
  }
}
function beginTransform(pointer,start,handle) {
  const items=selectedItems();
  if (!items.length) return;
  const poses=items.map(i=>({i,x:position(i)[0],y:position(i)[1],matrix:matrixOf(i),rect:boxOf(i)}));
  const box=bounds(poses.map(p=>p.rect));
  let index;
  if (snapping && handle!=='rotate') {
    const depths=new Set(items.map(i=>i.depth));
    const targets=displayed().filter(i=>!depths.has(i.depth)&&!hidden.has(i.depth)&&
      i.visible!==false&&!isMask(i.depth)&&layers.has(i.depth)).map(boxOf);
    if (stageRect) targets.push(stageRect);
    else targets.push({x:0,y:0,width:0,height:0});
    index=alignmentIndex(targets,[...rulers.values()]);
  }
  return {pointer,start,handle,poses,box,index,pivot:customPivot??center(box),scale:screenScale()};
}

function previewTransform(drag,p,event) {
  const {matrix,lines}=transformGesture(drag,p,event);
  if (drag.handle==='pivot') {
    drag.newPivot={x:drag.pivot.x+matrix[4],y:drag.pivot.y+matrix[5]};
    showSelection();
    drawSnap(lines,drag.box,drag.scale);
    return;
  }
  const poses=drag.poses.map(pose=>applyTransform(matrix,pose));
  if (poses.some(p=>!p)) { drag.invalid=true; return; }
  drag.invalid=false;
  drag.next=poses;
  drag.transform=matrix;
  if (customPivot) {
    const [a,b,c,d,x,y]=matrix;
    drag.newPivot={x:a*customPivot.x+c*customPivot.y+x,y:b*customPivot.x+d*customPivot.y+y};
  }
  for (const [j,pose] of poses.entries()) {
    const i=drag.poses[j].i;
    refreshLayer(i,[pose.x,pose.y],pose.matrix);
    if (i.depth===selected) {
      $('x').value=px(pose.x);
      $('y').value=px(pose.y);
    }
  }
  // Bounds for dragging and scaling come from the original snapshots. Do
  // not force the renderer to lay out all the SVG paths after every write.
  const rects=drag.poses.map(p=>project(p.rect,{a:matrix[0],b:matrix[1],c:matrix[2],d:matrix[3],e:matrix[4],f:matrix[5]}));
  const box=bounds(rects);
  selection.replaceChildren();
  drawSelection(drag.poses,rects,box);
  drawSnap(lines,box,drag.scale);
}
function commitPoses(items,poses,matrix) {
  if (poses.some(p=>!p)) return state(labels.invalidTransform,true);
  if (controls.span) {
    const deltas=new Map(items.map((i,j)=>{
      const [x,y]=position(i);
      return [i.depth,[poses[j].x-x,poses[j].y-y]];
    }));
    return transformFrames(({depth,pose})=>{
      if (matrix) return applyTransform(matrix,pose);
      const [dx,dy]=deltas.get(depth)??deltas.values().next().value;
      return adjustPose(pose,dx,dy,1,1,0);
    });
  }
  batch(items.map((i,j)=>change(instances,key(i.depth),normalized(i,{...editOf(i),...poses[j]}))));
  for (const i of items) refreshLayer(i);
  drawGuides();
  showFields();
  showSelection();
}
function alignGroup(axis,edge) {
  const items=selectedItems();
  if (items.length<2 || saving) return;
  setPlaying(false);
  const rects=items.map(boxOf), anchor=anchors(bounds(rects),axis)[edge];
  customPivot=null;
  commitPoses(items,items.map((i,index)=>{
    const [x,y]=position(i);
    const delta=anchor-anchors(rects[index],axis)[edge];
    return {x:twips(px(x+(axis==='x'?delta:0))),y:twips(px(y+(axis==='y'?delta:0)))};
  }));
}
function marquee(drag,p) {
  const rect={x:Math.min(drag.start.x,p.x),y:Math.min(drag.start.y,p.y),
    width:Math.abs(drag.start.x-p.x),height:Math.abs(drag.start.y-p.y)};
  drag.mark??=svg('rect',{fill:'#ff883b22',stroke:'#ff883b','pointer-events':'none','vector-effect':'non-scaling-stroke'});
  for (const [k,v] of Object.entries(rect)) drag.mark.setAttribute(k,v);
  if (!drag.mark.isConnected) plane.append(drag.mark);
  drag.region=rect;
}
function finishMarquee(drag) {
  const depths=drag.extend?selectedItems().map(i=>i.depth):[];
  const r=drag.region;
  if (r) for (const i of displayed()) {
    if (blocked(i.depth) || i.visible===false || !layers.has(i.depth) || isMask(i.depth)) continue;
    const b=boxOf(i);
    if (r.x<=b.x+b.width && r.x+r.width>=b.x && r.y<=b.y+b.height && r.y+r.height>=b.y) depths.push(i.depth);
  }
  selectGroup(depths);
}
$('align-tools').onclick=event=>{
  const id=event.target.dataset.align;
  if (id) alignGroup(id[0],Number(id[1]));
};
$('remove-group').onclick=()=>removeInstance();
function setFree(on) {
  freeMode=on;
  $('transform').setAttribute('aria-pressed',on);
  canvas.toggleAttribute('data-transform',on);
  if (!on) customPivot=null;
  showSelection();
}
$('transform').onclick=()=>{
  setPlaying(false);
  cancelPlacement();
  setPathTool(false);
  setFree(!freeMode && group.size<2);
  if (!freeMode && group.size>1) select(selected);
  canvas.focus({preventScroll:true});
};
function drawRulers() {
  paintRulers(plane,stage,!playing && snapping && !pathMode ? rulers : null,gesture,svg);
}
function setSnap(enabled) {
  snapping=enabled;
  $('align').setAttribute('aria-pressed',snapping);
  drawRulers();
  canvas.focus({preventScroll:true});
}
$('align').onclick=()=>setSnap(!snapping);
$('ruler-options').addEventListener('beforetoggle',e=>{
  if (e.newState!=='open') return;
  setPlaying(false);
  const menu=$('ruler-options'), r=$('rule-menu').getBoundingClientRect();
  menu.style.left=Math.max(0,Math.min(window.innerWidth-275,r.right-200))+'px';
  menu.style.top=Math.max(0,Math.min(window.innerHeight-275,r.bottom+6))+'px';
  $('ruler-position').value='';
  $('ruler-position').placeholder=labels.center;
  $('clear-rulers').disabled=!rulers.size;
});
function addRuler(axis) {
  $('ruler-options').hidePopover();
  if (rulers.size>=128) return state(labels.rulerLimit,true);
  const field=$('ruler-position');
  const box=canvas.getBoundingClientRect();
  const mid=point(box.left+box.width/2,box.top+box.height/2);
  const value=twips(Number.isFinite(field.valueAsNumber)?field.valueAsNumber:px(mid[axis]));
  record(rulers,++rulerId,undefined,{axis,value});
  setPathTool(false);
  setSnap(true);
}
$('vertical').onclick=()=>addRuler('x');
$('horizontal').onclick=()=>addRuler('y');
$('clear-rulers').onclick=()=>{
  $('ruler-options').hidePopover();
  batch([...rulers.keys()].map(id=>change(rulers,id)));
  drawRulers();
};

// Grouping only affects editor selection. SWF placement depths and the
// ActionScript parent chain must stay untouched until a structural command.
function pruneGroups(changes) {
  const dropped=new Set(), removed=new Map();
  for (const {target,id,before,after} of changes) {
    if ((target===newLayers && !after) || (target===layout && after?.from===0))
      dropped.add(target===newLayers?id:after.depth);
    if (target!==instances || after?.swap || (!after?.remove && !(before?.character && !after) &&
        !(after?.character && before?.character!==after.character))) continue;
    const {depth,frame:n}=after??before;
    if (!objectGroups.has(n)) continue;
    if (!removed.has(n)) removed.set(n,new Set());
    removed.get(n).add(depth);
  }
  for (const [n,trees] of objectGroups) {
    if (!dropped.size && !removed.has(n)) continue;
    const keep=remapGroups(trees,d=>!dropped.has(d) && !removed.get(n)?.has(d) ? d : null);
    changes.push(change(objectGroups,n,keep.length?keep:undefined));
  }
}

function objectState(active) {
  const items=active ? (group.size>1 ? selectedItems() : [active]) : [];
  const depths=items.map(i=>i.depth);
  const trees=objectGroups.get(frame);
  const available=items.length>0 && (group.size<2 || group.size===items.length);
  const multiple=available && items.length>1;
  const join=multiple && (!trees || regroup(trees,depths));
  const split=multiple && trees && regroup(trees,depths,true);
  $('object-menu').disabled=!available;
  $('group-objects').disabled=!join;
  $('ungroup-objects').disabled=!split;
  $('group-toggle').disabled=!join && !split;
  $('group-toggle').textContent=join ? labels.groupObjects : labels.ungroup;
  $('make-symbol').disabled=$('convert-symbol').disabled=!available || !freeIds.length;
  $('make-layers').disabled=$('distribute-objects').disabled=!available;
  $('duplicate-instance').disabled=$('duplicate-symbol').disabled=!available || multiple ||
    !freeIds.length || !canDuplicate(symbols.get(active?.character));
  $('swap-instance').disabled=$('swap-symbol').disabled=!available || multiple || isMask(active?.depth);
}

function regroupSelection(split) {
  const depths=selectedItems().map(i=>i.depth);
  const trees=regroup(objectGroups.get(frame),depths,split);
  if (!trees) return;
  batch([change(objectGroups,frame,trees.length ? trees : undefined)]);
  showList();
  showSelection();
}

function liveSymbols() {
  if (!definitions.size) return [];
  const timelines=[{scope:scope().id,instances:instances.values()}];
  for (const draft of drafts.values()) if (draft.dirty) timelines.push(draft.payload);
  return usedSymbols(definitions,enabled.keys(),timelines);
}

function syncLibrary() {
  for (const id of definitions.keys()) symbols.delete(id);
  const categories=new Map();
  for (const s of symbols.values()) if (s.category) categories.set(s.type,s.category);
  for (const def of liveSymbols()) {
    const type=def.button ? 'DefineButton2' : 'MovieClip';
    const category=categories.get(type) ??
      (def.button ? labels.buttonType : type);
    symbols.set(def.id,{character:def.id,type,name:def.name,category,...def.meta});
  }
  const filter=$('symbol-category');
  const current=filter.value;
  filter.replaceChildren(new Option(labels.all, ''), ...[...new Set(
    [...symbols.values()].map(entry => entry.category).filter(Boolean)
  )].sort((a, b) => a.localeCompare(b)).map(category => new Option(category, category)));
  if ([...filter.options].some(o=>o.value===current)) filter.value=current;
}

function removal(d) {
  return change(instances,key(d),baseKey(d,frame)?.[1] ? {frame,depth:d,remove:true} : undefined);
}

function selectionPlan() {
  const rows=timeline.depths();
  const byDepth=new Map(selectedItems().map(i=>[i.depth,i]));
  const depths=rows.filter(d=>byDepth.has(d));
  if (!depths.length || depths.length!==byDepth.size) return;
  if (depths.some(d=>isMask(d) || ((masks.size || nativeMasks.size) && !canReorder(rows,d,depths[0])))) return state(labels.maskBoundary,true);
  const poses=depths.map(d=>copyPose(d,frame));
  if (poses.some(p=>!p)) return state(labels.conflict,true);
  return {rows,depths,poses,byDepth};
}

function distributeSelection() {
  const plan=selectionPlan();
  if (!plan) return;
  const {rows,depths,poses,byDepth}=plan;
  const layout=distribute(rows,depths,nextDepth());
  if (!layout) return state(labels.noDepth,true);
  const changes=[change(order,'rows',layout.order)];
  const taken=new Set(layerNames.values()), suffixes=new Map();
  for (const [index,d] of depths.entries()) {
    const depth=layout.destinations.get(d);
    // New tracks start above the highest native mask. Do not silently
    // change the clipping range when interleaving them with existing tracks.
    if ((masks.size || nativeMasks.size) && !canReorder(layout.order,depth,d)) return state(labels.maskBoundary,true);
    const i=byDepth.get(d);
    const base=(nameOf(i) || i.symbol || i.type+' #'+i.character).slice(0,56);
    let name=base, suffix=suffixes.get(base)??2;
    while (taken.has(name)) name=base+' '+suffix++;
    suffixes.set(base,suffix);
    taken.add(name);
    changes.push(change(newLayers,depth,true),change(layerNames,depth,name),
      change(instances,key(depth),{...poses[index],frame,depth}),removal(d));
    if (folders.has(d)) changes.push(change(folders,depth,folders.get(d)));
  }
  const dest=[...layout.destinations.values()];
  batch(changes,dest);
  for (const d of dest) { hidden.delete(d); locked.delete(d); }
  selectGroup(dest);
  present(current,false);
  state(labels.splitLayers+' · '+dest.length);
}

function nextSymbolId() {
  for (const [first,last] of freeIds) {
    let candidate=first;
    while (candidate<=last && definitions.has(candidate)) ++candidate;
    if (candidate<=last) return candidate;
  }
}

function createDefinition(definition,changes,depth) {
  const focus=scope().id;
  const payload=projectPayload(focus);
  payload.definitions.push(definition);
  pendingNavigation={next:trail.slice(),enter:false,conversion:{definition,changes,depth}};
  saving=true;
  state(labels.loading);
  post('navigate',{...payload,focus});
}

function canDuplicate(symbol) {
  return symbol && !symbol.sound && !symbol.video && !trail.some(c=>c.id===symbol.character);
}

function swapped(chosen,targets) {
  const changes=[], held=new Map();
  for (const cell of targets) {
    const {depth,frame:n,pose}=cell;
    if (isMask(depth)) return state(labels.maskBoundary,true);
    if (pose.character===chosen.character && !pose.target) continue;
    const id=key(depth,n);
    const next=swapPose(cell,chosen.character,!!baseKey(depth,n)?.[1],instances.get(id),
      !buttonMode && chosen.type.startsWith('DefineMorphShape'));
    // Keep a held replacement playing across adjacent cells, including
    // selections made in reverse order. Authored placements start a new run.
    if (!buttonMode && pose.sourceFrame) {
      for (const neighbor of [held.get(key(depth,n-1)),held.get(key(depth,n+1))])
        if (neighbor && neighbor.sourceFrame===pose.sourceFrame && neighbor.sourceDepth===pose.sourceDepth)
          neighbor.motion=next.motion=true;
      held.set(id,next);
    }
    changes.push(change(instances,id,next));
  }
  return changes;
}

function duplicateSymbol(character,fromStage) {
  const source=symbols.get(character);
  if (!canDuplicate(source) || saving) return;
  const id=nextSymbolId();
  if (!id) return state(labels.noId,true);
  const names=new Set([...symbols.values()].map(s=>s.name?.trim().toLowerCase()));
  const title=source.name || source.type+' #'+source.character;
  const base=title.slice(0,105)+' '+labels.copySuffix;
  let name=base, counter=2;
  while (names.has(name.toLowerCase())) name=base+' '+counter++;
  const dialog=$('duplicate-dialog'), form=$('duplicate-form'), field=$('copy-name');
  $('copy-source').textContent=title;
  $('copy-warning').textContent='';
  $('copy-place').hidden=!fromStage || isMask(selected);
  $('use-copy').checked=!$('copy-place').hidden;
  field.value=name;
  form.onsubmit=event=>{
    event.preventDefault();
    name=field.value.trim();
    if (!name || names.has(name.toLowerCase()) || /[\x00-\x1f]/.test(name)) {
      $('copy-warning').textContent=labels.symbolConflict;
      field.focus();
      return;
    }
    const original=drafts.get(character);
    const definition=duplicateDefinition(id,name,source,definitions.get(character),
      original?.dirty ? original.payload : null);
    const changes=[change(enabled,id,true)];
    // A text override belongs to the individual text definition.
    const value=texts.get(character)?.text;
    if (value!=null) changes.push(change(texts,id,{character:id,text:value}));
    if (fromStage && typeof item()?.text==='string') definition.meta.text=item().text;
    const replace=$('use-copy').checked;
    if (replace) {
      const targets=frameTargets()?.filter(t=>t.pose.character===character);
      if (!targets?.length) { $('copy-warning').textContent=labels.rangeEmpty; return; }
      const edits=swapped({...source,character:id},targets);
      if (!edits) { $('copy-warning').textContent=labels.maskBoundary; return; }
      changes.push(...edits);
    }
    dialog.close();
    createDefinition(definition,changes,replace ? selected : undefined);
  };
  dialog.onclose=()=>{form.onsubmit=null;};
  dialog.showModal();
  field.select();
}
$('cancel-copy').onclick=()=>$('duplicate-dialog').close();

function convertSelection() {
  const plan=selectionPlan();
  if (!plan) return;
  const {depths,poses,byDepth}=plan;
  const depth=depths[0];
  const id=nextSymbolId();
  if (!id) return state(labels.noId,true);
  const names=[...symbols.values()].map(s=>s.name).filter(Boolean);
  symbolDialog({labels,poses,frame,names,stage,measure:()=>bounds([...byDepth.values()].map(boxOf)),
    submit(name,button,{x,y,instances:parts}) {
      const focus=scope().id;
      const definition={id,name,button,frame:1,source:focus,instances:parts};
      const changes=[change(enabled,id,true),...depths.slice(1).map(removal),
        change(instances,key(depth),{frame,depth,x,y,character:id,replace:!!baseKey(depth,frame)?.[1]})];
      createDefinition(definition,changes,depth);
    }});
}

const objectMenu=$('object-tools');
function placeObjectMenu(x,y) {
  objectMenu.style.left=Math.max(4,Math.min(innerWidth-348,x))+'px';
  objectMenu.style.top=Math.max(4,Math.min(innerHeight-270,y))+'px';
}
$('object-menu').onclick=()=>{
  const rect=$('object-menu').getBoundingClientRect();
  placeObjectMenu(rect.left,rect.bottom+5);
};
for (const area of [canvas,$('instances')]) area.addEventListener('contextmenu',event=>{
  if (saving || gesture || current?.frame!==frame) return;
  const node=event.target.closest('[data-depth]');
  if (!node || (area===canvas && !artwork.contains(node))) return;
  event.preventDefault();
  setPlaying(false);
  const depth=Number(node.dataset.depth);
  if (blocked(depth)) return;
  if (!group.has(depth)) chooseObject(depth,false);
  placeObjectMenu(event.clientX,event.clientY);
  objectMenu.showPopover();
});
for (const [id,command] of [
  ['group-objects',()=>regroupSelection(false)],['ungroup-objects',()=>regroupSelection(true)],
  ['convert-symbol',convertSelection],['distribute-objects',distributeSelection],
  ['duplicate-symbol',()=>duplicateSymbol(item().character,true)],['swap-symbol',()=>openLibrary(true)]
]) $(id).onclick=()=>{
  if (saving || gesture || current?.frame!==frame) return;
  if (objectMenu.matches(':popover-open')) objectMenu.hidePopover();
  setPlaying(false);
  cancelPlacement();
  setPathTool(false);
  command();
};
$('group-toggle').onclick=()=> $($('group-objects').disabled?'ungroup-objects':'group-objects').click();
$('make-symbol').onclick=()=>$('convert-symbol').click();
$('make-layers').onclick=()=>$('distribute-objects').click();
$('duplicate-instance').onclick=()=>$('duplicate-symbol').click();
$('swap-instance').onclick=()=>$('swap-symbol').click();

function showList() {
  if (current?.frame !== frame) return;
  const list = $('instances');
  const offset = list.scrollTop;
  const query = $('search').value.trim().toLocaleLowerCase();
  const all = displayed();
  const index=groupIndex(objectGroups.get(frame));
  const visible = all.filter(i => !query ||
    `${nameOf(i)} ${i.symbol ?? ''} ${i.type ?? ''} #${i.character} ${i.depth}`.toLocaleLowerCase().includes(query));
  const fragment = document.createDocumentFragment();
  for (const i of visible) {
    const button = document.createElement('button');
    button.className = 'instance';
    button.dataset.depth = i.depth;
    if (index.has(i.depth)) button.dataset.grouped='';
    button.setAttribute('aria-pressed', i.depth === selected || group.has(i.depth));
    const depth = document.createElement('span');
    depth.className = 'depth';
    depth.textContent = i.depth;
    const identity = document.createElement('span');
    const name = document.createElement('strong');
    name.textContent = nameOf(i) || i.symbol || labels.unnamed;
    const type = document.createElement('small');
    type.textContent = [index.has(i.depth) && labels.grouped, `${i.type ?? ''} #${i.character}`, (masks.has(i.depth) ? isMask(i.depth) : i.mask) && labels.mask, !i.visible && labels.hidden]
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
  const many=group.size>1 && selectedItems().length>1;
  $('group-fields').hidden=!many;
  if (many) {
    $('group-count').textContent=labels.groupCount(group.size);
    $('fields').hidden=$('empty').hidden=true;
    return;
  }
  const i = item();
  $('empty').hidden = Boolean(i);
  $('fields').hidden = !i;
  if (!i) return;
  $('edit-symbol').hidden = !i.editable;
  const fx=appearance(i.depth,frame);
  $('effect-count').textContent=fx ? Math.round(fx.color[3]*100/256)+' %' : '';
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

function select(depth, reveal = false, revealTrack = true, preserve = false, multi = []) {
  controls.clearBlocks();
  clearGroup();
  if (multi.length>1) group=new Set(multi);
  if (!preserve) {
    setCells();
    const span=controls.span;
    if (span?.cells && (multi.length>1 || !inSpan(span,depth,frame)))
      setSpan(editSpan(span.first,span.last),false);
  }
  if (selected !== depth) picked = -1;
  selected = depth;
  drawGuides();
  toolState();
  timeline.show(frame, depth, revealTrack);
  if (controls.span) showOnion();
  const list = $('instances');
  for (const button of list.children) {
    const active = Number(button.dataset.depth) === depth || group.has(+button.dataset.depth);
    button.setAttribute('aria-pressed', active);
    if (active && reveal && +button.dataset.depth===depth) button.scrollIntoView({ block: 'nearest' });
  }
  showFields();
  showSelection();
}

function drawView() {
  if (!view) return;
  stage.setAttribute('viewBox', `${view.x} ${view.y} ${view.width} ${view.height}`);
  const scale = stage.getScreenCTM()?.a;
  if (pathMode) drawGuides();
  drawRulers();
  if (!gesture || gesture.pan) showSelection();
  $('zoom').value = scale ? `${Math.round(scale * 2000)} %` : '';
}

function point(clientX, clientY) {
  const matrix = plane.getScreenCTM();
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
  drawRulers();
  drawGuides();
  showSelection();
  const caption = playing ? labels.pause : labels.play;
  $('play').title = caption;
  $('play').setAttribute('aria-label', caption);
  $('play-icon').toggleAttribute('hidden', playing);
  $('pause-icon').toggleAttribute('hidden', !playing);
  clearTimeout(timer);
  if (onion || controls.span) showOnion();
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
  if (drag.ruler) {
    if (commit && drag.next) record(rulers,drag.ruler,drag.initial,drag.next);
    drawRulers();
    state();
  } else if (drag.marquee) {
    drag.mark?.remove();
    if (commit) finishMarquee(drag);
  } else if (drag.handle) {
    if (commit && !drag.invalid && drag.newPivot) customPivot=drag.newPivot;
    if (commit && !drag.invalid && drag.next) commitPoses(drag.poses.map(p=>p.i),drag.next,drag.transform);
    else {
      for (const {i} of drag.poses) refreshLayer(i);
      showFields();
      showSelection();
      if (drag.invalid) state(labels.invalidTransform,true);
    }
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

let libraryMode='place';
function renderLibrary() {
  const query = $('symbol-search').value.trim().toLocaleLowerCase();
  const category = $('symbol-category').value;
  const rows = document.createDocumentFragment();
  const currentId=libraryMode==='swap' ? item()?.character : null;
  for (const symbol of symbols.values()) {
    if ((buttonMode && symbol.sound) || trail.some(c=>c.id===symbol.character)) continue;
    if (libraryMode!=='place' && (!canDuplicate(symbol) || currentId===symbol.character)) continue;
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

function libraryView(mode) {
  libraryMode=mode;
  $('library-title').textContent=mode==='swap' ? labels.swapTitle : mode==='copy' ? labels.duplicateTitle : labels.addSymbol;
  $('library-copy').hidden=mode==='swap' || !freeIds.length;
  $('library-copy').textContent=mode==='copy' ? labels.addSymbol : labels.duplicateTitle;
  $('swap-info').hidden=mode==='place';
  $('swap-info').textContent=mode==='swap' ? labels.swapNote : labels.copyNote;
  $('symbol-search').value='';
  $('symbol-category').value='';
  renderLibrary();
}
$('library-copy').onclick=()=>libraryView(libraryMode==='copy' ? 'place' : 'copy');
function openLibrary(swap=false) {
  if (saving || current?.frame !== frame) return;
  setPlaying(false);
  libraryView(swap ? 'swap' : 'place');
  $('library').showModal();
  $('symbol-search').focus();
}

function choosePlacement(character) {
  $('library').close();
  if (libraryMode==='copy') return duplicateSymbol(character,false);
  if (libraryMode==='swap') {
    const targets=frameTargets();
    if (!targets) return;
    const changes=swapped(symbols.get(character),targets);
    if (!changes) return;
    batch(changes);
    present(current,false);
    return;
  }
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
  const groups=[...objectGroups].map(([n,trees])=>[n,remapGroups(trees,d=>depths?depths.get(d):d)])
    .filter(([,trees])=>trees.length).sort(([a],[b])=>a-b);
  const design={folders:values(folders),guides:values(guides),rulers:[...rulers.values()],layers:values(layerNames),groups};
  if (depths && !buttonMode) {
    const profiles=new Map(savedProfiles);
    for (const [id,edit] of instances) {
      if (edit.tween || edit.effectTween || edit.remove)
        profiles.delete(id);
      // A native morph is baked into a new character, not the two original shapes.
      const curve=edit.tween??edit.effectTween;
      if (curve && !curve.morph) profiles.set(id,{depth:edit.depth,frame:edit.frame,curve});
    }
    // Leave room for number formatting in the native JSON writer (1 MiB).
    let budget=900000-new TextEncoder().encode(JSON.stringify(design)).length;
    for (const clip of motionClips.values()) if (depths.has(clip.item.depth)) {
      const row=clipData(clip,depths.get(clip.item.depth));
      const size=new TextEncoder().encode(JSON.stringify(row)).length+1;
      if (size>budget) continue;
      budget-=size;
      (design.sequences??=[]).push(row);
    }
    const rows=[];
    for (const {depth,frame,curve} of profiles.values()) if (depths.has(depth)) {
      const row=[depths.get(depth),frame,curve];
      const size=JSON.stringify(row).length+1;
      if (size>budget) continue;
      budget-=size;
      rows.push(row);
    }
    if (rows.length) design.tweens=rows;
  }
  return design;
}
function restoreDesign(data,count) {
  motionClips.clear();
  let remaining=100000;
  if (!buttonMode && Array.isArray(data?.sequences)) for (const row of data.sequences) {
    if (!original.has(row?.depth) || !Number.isInteger(row.first) || !Number.isInteger(row.last) ||
        row.first>=row.last || row.last-row.first+1>remaining) continue;
    remaining-=row.last-row.first+1;
    const clip=readClip(row,count,(d,n)=>snapshotKey(d,keyAt(original.get(d),n)));
    if (clip) motionClips.set(key(row.depth,row.first),clip);
  }
  savedProfiles.clear();
  if (!buttonMode && Array.isArray(data?.tweens)) for (const row of data.tweens) {
    if (!Array.isArray(row)) continue;
    const [depth,n,curve]=row;
    if (original.has(depth) && Number.isInteger(n) && n>=1 && validProfile(curve) && curve.last>n)
      savedProfiles.set(key(depth,n),{depth,frame:n,curve});
  }
  objectGroups.clear();
  layerNames.clear();
  if (Array.isArray(data?.groups)) for (const row of data.groups) {
    if (!Array.isArray(row) || !Number.isInteger(row[0]) || row[0]<1 || row[0]>65535) continue;
    const trees=remapGroups(row[1],d=>original.has(d) ? d : null);
    if (trees.length) objectGroups.set(row[0],trees);
  }
  folders.clear();
  guides.clear();
  rulers.clear();
  for (const guide of readRulers(data?.rulers)) rulers.set(++rulerId,guide);
  for (const [map, list] of [[folders,data?.folders],[guides,data?.guides],[layerNames,data?.layers]]) {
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
    clearGroup();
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
  // A preset does not have to create a visible guide to remain editable.
  for (const saved of savedProfiles.values()) {
    const p=saved.curve;
    if (saved.depth===selected && p.guide && p.orient && saved.frame<=frame && frame<=p.last && p.last<=total &&
        !instances.get(key(selected,saved.frame))?.tween)
      return {guide:p.guide,first:saved.frame,last:p.last,linked:p.linked && layer?.span?.[0]===saved.frame,saved};
  }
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

function pathMotion(context,guide) {
  const p=context.tween??context.saved?.curve;
  if (!p?.orient) return;
  return motionSampler({x:guide.path[0][0],y:guide.path[0][1],matrix:p.basis},{...p,guide});
}
function applyPath(context, path) {
  const {guide,first,last,linked,tween} = context;
  const updated = {...guide,path}, changes = [];
  if (!validGuide(updated) || saving || blocked(selected)) return;
  if (first) {
    const before = poseSampler(guide), after = poseSampler(updated);
    const saved=savedProfiles.get(key(selected,first));
    const orient=pathMotion(context,updated);
    if (orient && !matchesProfile(tween??context.saved.curve,first,n=>copyPose(selected,n))) {
      present(current,false);
      return state(labels.pathConflict,true);
    }
    if (!tween && (context.saved || saved?.curve?.linked) && saved.curve.last===last && saved.curve.guide) {
      changes.push(change(savedProfiles,key(selected,first),{...saved,curve:{...saved.curve,guide:updated}}));
    }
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
      if (orient) next.matrix=orient(t).matrix;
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
    pathHandles(overlay,guide,screenScale().x,picked);
  }
  plane.append(overlay);
}

function setPathTool(on) {
  pathMode = on;
  picked = -1;
  $('edit-path').setAttribute('aria-pressed',on);
  drawRulers();
  drawGuides();
}
$('edit-path').onclick = () => {
  setPlaying(false);
  cancelPlacement();
  hiddenGuides.delete(selected);
  if (!pathMode) {
    setFree(false);
    if (group.size>1) select(selected);
  }
  setPathTool(!pathMode);
  if (pathMode) fitWorkspace();
  canvas.focus({preventScroll:true});
};
canvas.addEventListener('dblclick', event => {
  if (!pathMode) {
    const hit=document.elementFromPoint(event.clientX,event.clientY);
    const id=Number(hit?.dataset.ruler);
    if (rulers.has(id)) {
      record(rulers,id,rulers.get(id),undefined);
      drawRulers();
      return;
    }
    const node=hit?.closest('[data-depth]');
    if (node && group.size<2 && artwork?.contains(node) && canEnter(item()) && +node.dataset.depth===selected) navigate();
    return;
  }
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
  if (group.has(depth)) clearGroup();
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

// The playhead previews one pose. A range applies the same edit to the
// individual poses on the selected tracks, with a single history entry.
function setSpan(span,repaint=true) {
  controls.span=span;
  controls.selectionVersion++;
  $('edit-frames').setAttribute('aria-pressed',!!span);
  $('frame-range').hidden=!span;
  if (span) {
    for (const id of ['range-start','range-end']) $(id).max=total;
    $('range-start').value=span.first;
    $('range-end').value=span.last;
    $('edit-range-label').textContent=span.cells?labels.selectedCells(span.cells.size):labels.multi;
  }
  if (repaint) {
    updateSpan();
    timeline.show(frame,selected);
    showOnion();
    state();
  }
}

function updateSpan() {
  const span=controls.span;
  if (!span) return;
  const depths=group.size>1 ? group : selected ? [selected] : [];
  if (span.cells) {
    span.depths??=new Set(Array.from(span.cells.values(),c=>c.depth));
    controls.spanDepths=span.depths;
  } else {
    const next=new Set(depths);
    const previous=controls.spanDepths;
    if (previous?.size!==next.size || [...next].some(d=>!previous.has(d))) {
      controls.spanDepths=next;
      controls.selectionVersion++;
    }
  }
  $('range-summary').textContent=labels.rangeTargets(controls.spanDepths.size);
  $('range-adjust').disabled=!controls.spanDepths.size || saving || current?.frame!==frame;
}

$('edit-frames').onclick=()=>{
  setPlaying(false);
  if (!controls.span) { cancelPlacement(); setPathTool(false); }
  setSpan(controls.span ? null : editSpan(1,total,controls.cells));
};
$('range-end-edit').onclick=()=>setSpan(null);
$('range-all').onclick=()=>setSpan(editSpan(1,total));
for (const id of ['range-start','range-end']) $(id).onchange=()=>{
  const number=field=>Math.min(total,Math.max(1,Math.round($(field).valueAsNumber||frame)));
  setSpan(editSpan(number('range-start'),number('range-end')));
};

function frameTargets() {
  const depths=controls.span ? [...controls.spanDepths] : [selected];
  const targets=collectFrames(controls.span??editSpan(frame,frame),depths,copyPose,blocked);
  if (targets?.length) return targets;
  state(targets ? labels.rangeEmpty : labels.rangeLimit,true);
}

function transformFrames(transform,targets=frameTargets()) {
  const changes=[];
  if (targets) for (const cell of targets) {
    const {depth,frame:n,pose}=cell, id=key(depth,n);
    const next=transform(cell);
    if (!next) {
      present(current,false);
      state(labels.invalidTransform,true);
      return false;
    }
    if (next.x===pose.x && next.y===pose.y && next.matrix.every((v,i)=>v===pose.matrix[i])) continue;
    // Keep an authored instance alive. A matrix delta does not restart its
    // nested timeline, erase its filters or manufacture a new placement.
    changes.push(change(instances,id,{...instances.get(id),frame:n,depth,...next}));
  }
  if (!targets) {
    for (const i of selectedItems()) refreshLayer(i);
    showSelection();
    return false;
  }
  batch(changes);
  for (const i of displayed()) refreshLayer(i);
  drawGuides();
  showSelection();
  showFields();
  showOnion();
  state(labels.adjustCount(changes.length,new Set(changes.map(c=>c.after.frame)).size));
  return true;
}

function adjustFrames(dx,dy,sx=1,sy=1,angle=0,targets) {
  return transformFrames(({pose})=>adjustPose(pose,dx,dy,sx,sy,angle),targets);
}

$('range-adjust').onclick=()=>{
  setPlaying(false);
  const targets=frameTargets();
  if (!targets) return;
  const form=$('adjust-form'), dialog=$('range-dialog');
  form.reset();
  $('adjust-warning').textContent='';
  $('adjust-count').textContent=labels.adjustCount(targets.length,new Set(targets.map(t=>t.frame)).size);
  form.onsubmit=event=>{
    event.preventDefault();
    const [x,y,sx,sy,angle]=['x','y','sx','sy','angle'].map(k=>$('adjust-'+k).valueAsNumber);
    if (adjustFrames(x*20,y*20,sx/100,sy/100,angle,targets)) dialog.close();
    else $('adjust-warning').textContent=labels.invalidTransform;
  };
  dialog.onclose=()=>{form.onsubmit=null;};
  dialog.showModal();
  $('adjust-x').select();
};
$('cancel-adjust').onclick=()=>$('range-dialog').close();

function baseKey(depth, n) {
  const source = authoredAt(timeline.track(depth)?.keys ?? [], n, originalTotal);
  return buttonMode && source?.[0] !== n ? undefined : source;
}

let swfVersion=10;
const appearance=(depth,n)=>effectsAt(baseKey(depth,n),instances.get(key(depth,n)));
function paintAppearance(depth,fx) {
  previewEffects(artwork,layers,d=>d===depth ? fx : appearance(d,frame));
}

$('effects').onclick=()=>{
  const i=item();
  if (!i || saving || gesture || blocked(i.depth)) return;
  setPlaying(false);
  const first=frame, depth=i.depth, start=appearance(depth,first);
  const targets=controls.span ? frameTargets() : null;
  if (controls.span && !targets) return;
  // A standalone effects tween never rewrites an existing path, rotation,
  // instance name, action or depth. Only touch the appearance of each pose.
  const next=timeline.track(depth)?.keys.find(k=>k[0]>first && k[1]===i.character);
  const last=buttonMode || targets || isMask(depth) ? first : 65535;
  const suggestion=Math.min(last,first+12,next?.[0]??last,total>first?total:last);
  const draft=instances.get(key(depth,first))?.effectTween??savedProfile(depth,false);
  const previous=draft && draft.last<=total && draft.last<=last && draft.last>first ?
    {...draft,finish:{...emptyEffects,...appearance(depth,draft.last)}} : null;
  const context=targets ? labels.adjustCount(targets.length,new Set(targets.map(t=>t.frame)).size) :
    (nameOf(i) || i.symbol || '#'+i.character)+' · '+labels.frame+' '+first;
  editEffects({start,first,last,suggestion,previous,context,version:swfVersion,tune:curves.tune,
    preview:fx=>paintAppearance(depth,fx),
    close:()=>{if (artwork && current?.frame===frame) paintAppearance();},
    apply:(fx,curve,resetAll)=>{
      const changes=[];
      const write=(d,n,effects,pose)=>{
        const id=key(d,n), prior=instances.get(id);
        const edit={...prior,...pose,depth:d,frame:n,effects};
        if (curve && n===first) edit.effectTween=curve;
        if (curve && curve.last>total && n>=total) {
          edit.motion=true;
          edit.endpoint=n===first || n===curve.last;
        }
        changes.push(change(instances,id,edit));
      };
      if (curve) {
        const sample=effectSampler(start,fx,curve.at);
        let hold;
        for (let n=first;n<=curve.last;n++) {
          if (n<=total) hold=copyPose(depth,n);
          if (!hold || hold.character!==i.character) return labels.fxConflict;
          const t=(n-first)/(curve.last-first);
          const at=timingAt(curve,t);
          write(depth,n,sample(at(''),t,at),n>total ? hold : undefined);
        }
        if (curve.last>total) changes.push(change(frameEdits,'added',curve.last-originalTotal));
      } else if (targets) {
        // Only propagate changed groups of properties. For example, changing
        // blend across a range must not flatten an existing opacity tween.
        const initial={...emptyEffects,...start};
        for (const t of targets) {
          const current={...emptyEffects,...t.pose.effects};
          write(t.depth,t.frame,resetAll ? fx : {
            color:fx.color.map((v,j)=>v===initial.color[j]?current.color[j]:v),
            blend:fx.blend===initial.blend?current.blend:fx.blend,
            filters:fx.filters===initial.filters?current.filters:fx.filters
          });
        }
      } else write(depth,first,fx);
      batch(changes);
      if (curve?.last>total) updateFrameCount();
      present(current,false);
    }
  });
};

function copyPose(depth, n) {
  return snapshotKey(depth, baseKey(depth, n), instances.get(key(depth, n)), buttonMode);
}

$('copy-keys').onclick = () => {
  setPlaying(false);
  if (controls.blocks) {
    const {clip,indices}=controls.blocks;
    if (motionClips.get(key(clip.item.depth,clip.first))!==clip) return controls.clearBlocks();
    clipboard=copyBlocks(clip,indices);
    return state(labels.blocksCopied(indices.size));
  }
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
  if (clipboard.draft) {
    const {plan,error:conflict}=checkDrop(clipboard,selected,frame);
    if (conflict) return state(conflict,true);
    const error=applySequence(plan,clipboard.draft,false);
    if (error) state(error,true);
    return;
  }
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
  const span=controls.span;
  if ((!onion && (!span || !controls.spanDepths?.size)) || playing || buttonMode || !artwork || current?.frame !== frame) return;
  if (ghostCenter !== frame) { requestedGhosts.clear(); ghostCenter = frame; }
  const group = svg('g', { 'data-ghosts': '', 'pointer-events': 'none' });
  const radius = onion ? Number($('radius').value) : 2;
  for (let delta = radius; delta >= 1; delta--) {
    for (const n of [frame - delta, frame + delta]) {
      if (n < 1 || n > total || (span && !onion && (n<span.first || n>span.last))) continue;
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
          if (hidden.has(depth) || edit?.remove || edit?.character ||
              (!onion && (!controls.spanDepths.has(depth) || !inSpan(span,depth,n)))) node.remove();
          else if (edit) {
            const m = copyPose(depth, n);
            if (m) node.firstElementChild?.setAttribute('transform', 'matrix(' + [...m.matrix, m.x, m.y].join(' ') + ')');
          }
        }
      }
      for (const edit of perFrame.get(n)?.values() ?? []) {
        if (hidden.has(edit.depth) || (!onion && (!controls.spanDepths.has(edit.depth) || !inSpan(span,edit.depth,n)))) continue;
        const image = symbolImages.get(imageKey(edit));
        if (!image) { requestSymbol(edit); continue; }
        const [x, y, width, height] = image.box;
        const wrapper=svg('g',{'data-depth':edit.depth});
        wrapper.append(svg('image', { x, y, width, height, href: image.url,
          transform: 'matrix(' + [...(edit.matrix ?? [1, 0, 0, 1]), edit.x ?? 0, edit.y ?? 0].join(' ') + ')' }));
        ghost.append(wrapper);
      }
      const ghostLayers=Array.from(ghost.querySelectorAll('[data-depth]'),node=>[+node.dataset.depth,node]);
      previewEffects(ghost,ghostLayers,d=>appearance(d,n));
      compositeMasks(ghost, n);
      group.append(ghost);
    }
  }
  artwork.insertBefore(group, artwork.querySelector(':scope > g'));
}


function reload(n, restoreSelection=false) {
  pendingGhosts.clear();
  requestedGhosts.clear();
  revision++;
  previewFrames = originalTotal;
  for (const move of layout.values()) previewFrames = Math.max(previewFrames, move.to);
  current = null;
  cache.clear();
  cacheSize = 0;
  request(n,restoreSelection);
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
  for (const map of [folders, guides, masks, layerNames]) if (map.has(depth)) changes.push(change(map, depth));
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
    delete updated.effectTween;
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
  if (objectGroups.size)
    for (const [n,trees] of retimeGroups(objectGroups,plan))
      changes.push(change(objectGroups,n,trees.length ? trees : undefined));
  setCells(next,{depth,frame:to});
  batch(changes);
  select(depth,false,true,true);
  if (reloadMovie) reload(to);
  else if (frame === to) present(current, false);
  else request(to);
}
function retimeClip(old,next,overwrite=false) {
  const {depth}=old.item;
  const id=key(depth,old.first);
  if (saving || gesture || blocked(depth) || motionClips.get(id)!==old) return labels.blocked;
  const plan=clipPlan(next);
  if (!plan) return labels.presetBounds;
  for (let n=next.first;n<old.first;n++) {
    const pose=copyPose(depth,n);
    if (!pose || pose.character!==old.item.character || instances.has(key(depth,n)) || baseKey(depth,n)?.[0]===n)
      return labels.limit;
  }
  const result=staggerMotion(plan,{overwrite,retime:true,original:originalTotal,
    capacity:100000-instances.size,refining:n=>n<=old.last,
    read:(d,n)=>({source:baseKey(d,n),prior:instances.get(key(d,n))})});
  if (result.error) return [result.frame && labels.frame+' '+result.frame,labels[result.error]].filter(Boolean).join(' · ');
  const changes=result.edits.map(edit=>change(instances,key(depth,edit.frame),edit));
  const nextId=key(depth,next.first);
  if (nextId!==id) changes.push(change(motionClips,id,undefined));
  changes.push(change(motionClips,nextId,{...next,last:plan.last}));
  if (result.last>total) changes.push(change(frameEdits,'added',result.last-originalTotal));
  batch(changes);
  updateFrameCount();
  if (current?.frame===frame) present(current,false);
  select(depth);
}
function openClip(clip,index) {
  if (saving || gesture || blocked(clip.item.depth)) return;
  setPlaying(false);
  const {item,start,draft}=clip;
  presetLibrary({labels,items:[item],first:start,initial:structuredClone(draft),step:index,version:swfVersion,
    preview:{fps,source:d=>layers.get(d)?.firstElementChild,base:()=>item},
    accept:(_,overwrite,data)=>retimeClip(clip,{...clip,draft:structuredClone(data)},overwrite)});
}
let motion;
function openSequence(currentPreset) {
  const targets=selectedItems();
  if (buttonMode || saving || gesture || !targets.length || (group.size>1 && targets.length!==group.size)) return;
  setPlaying(false);
  const byDepth=new Map(targets.map(i=>[i.depth,i]));
  const items=timeline.depths().filter(d=>byDepth.has(d)).map(depth=>{
    const i=byDepth.get(depth),[x,y]=position(i),name=nameOf(i);
    return {depth,x,y,character:i.character,name,matrix:matrixOf(i),effects:appearance(depth,frame),
      label:name||layerNames.get(depth)||symbols.get(i.character)?.name||'#'+i.character};
  });
  const draft=currentPreset && motion.draft;
  const fromDraft=plan=>currentPreset && plan.spans[0].preset===currentPreset;
  const preview={fps,source:depth=>layers.get(depth)?.firstElementChild,
    base:plan=>fromDraft(plan)?{...items[0],...motion.start}:plan.rows[0].item};
  presetLibrary({labels,first:frame,items,currentPreset,preview,version:swfVersion,accept:(plan,overwrite,data)=>{
    if (items.some(i=>blocked(i.depth))) return labels.blocked;
    const active=fromDraft(plan);
    if (active) plan.rows[0].item=preview.base(plan);
    return applySequence(plan,data,overwrite,active && draft,currentPreset);
  }});
}
function checkDrop(payload,depth,start) {
  if (saving || gesture || buttonMode || blocked(depth) || !timeline.track(depth)) return {error:labels.blocked};
  if (isMask(depth)) return {error:labels.pasteMask};
  const plan=pastePlan(payload,depth,start,copyPose(depth,start));
  if (!plan) return {error:labels.presetBounds};
  for (const clip of motionClips.values()) {
    if (clip.item.depth===depth && clip.first<=plan.last && clip.last>=start) return {error:labels.limit,plan};
  }
  return {plan};
}
function dropMotion({clip,indices,payload,depth,start,copy},commit=false) {
  const source=clip.item.depth, id=key(source,clip.first);
  if (source===depth || blocked(source) || motionClips.get(id)!==clip) return {error:labels.blocked};
  const check=checkDrop(payload,depth,start);
  if (!commit || check.error) return check;
  const changes=[];
  if (!copy) {
    const taken=takeBlocks(clip,indices,{original:originalTotal,capacity:100000-instances.size,
      read:(d,n)=>({source:baseKey(d,n),prior:instances.get(key(d,n))})});
    if (taken.error) return {error:labels[taken.error]};
    for (const edit of taken.edits)
      changes.push(change(instances,key(source,edit.frame),edit.reset?undefined:edit));
    changes.push(change(motionClips,id,taken.remaining));
    for (const [k,p] of savedProfiles)
      if (p.depth===source && p.frame>=clip.first && p.frame<=clip.last) changes.push(change(savedProfiles,k));
  }
  const error=applySequence(check.plan,payload.draft,false,null,null,changes,depth);
  if (!error) {
    select(depth);
    request(start);
  }
  return {error};
}
function applySequence(plan,data,overwrite,draft,currentPreset,changes=[],destination) {
  let capacity=100000-instances.size;
  for (const c of changes) if (c.target===instances) capacity+=Number(!!c.before)-Number(!!c.after);
  if (capacity<0) return labels.staggerLarge;
  const result=staggerMotion(plan,{overwrite,original:originalTotal,
    refining:(n,prior)=>draft && n<=draft.last && (draft.restored || prior?.spanStart===frame),
    capacity,
    read:(depth,n)=>({source:baseKey(depth,n),prior:instances.get(key(depth,n))})});
  if (result.error) return [result.depth && labels.depth+' '+result.depth,
    result.frame && labels.frame+' '+result.frame,labels[result.error]].filter(Boolean).join(' · ');
  for (const edit of result.edits) changes.push(change(instances,key(edit.depth,edit.frame),edit));
  const snapshot=structuredClone(data);
  for (const {item,start} of plan.rows) changes.push(change(motionClips,key(item.depth,start),
    {item,start,first:start,last:plan.last,draft:snapshot}));
  if (currentPreset) $('motion').close();
  if (result.last>total) changes.push(change(frameEdits,'added',result.last-originalTotal));
  batch(changes,destination?[destination]:undefined);
  updateFrameCount();
  if (current?.frame===frame) present(current,false);
}
$('group-motion').onclick=$('instance-sequence').onclick=()=>openSequence();
$('motion-playback').onclick=()=>{
  if (!motion || motion.morph || motion.guideOnly || !$('motion-form').reportValidity()) return;
  curves.pause();
  openSequence(makePreset(labels.currentMotion,frame,motion.start,motionProfile(curves.value()),motionEffects().finishFx));
};
$('tween').onclick = () => group.size>1?openSequence():openMotion(false);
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
function savedProfile(depth,movement) {
  const p=savedProfiles.get(key(depth))?.curve;
  if (!p || !!p.guide!==movement || p.last>total || instances.get(key(depth))?.tween) return;
  if (!matchesProfile(p,frame,n=>copyPose(depth,n))) return;
  return {...p,restored:true};
}

const motionSkew=()=>[$('skew-x').valueAsNumber||0,$('skew-y').valueAsNumber||0];
function motionEffects() {
  const depth=motion.instance.depth, last=$('end-frame').valueAsNumber;
  const startFx=appearance(depth,frame);
  const defined=last===motion.end || (motion.draft?.restored && motion.draft.effects);
  const finishFx=motion.finishFx ?? appearance(depth,last) ?? (defined?emptyEffects:startFx);
  const fx=$('motion-fx').checked;
  const at=$('motion-at').valueAsNumber/100;
  motion.sampler=fx?effectSampler(startFx,finishFx,at):null;
  $('motion-at-row').hidden=!fx;
  $('motion-at').disabled=!fx;
  return {fx,startFx,finishFx,last};
}
function motionProfile(guide) {
  const {start,target,turn,morph}=motion;
  const orient=$('orient-path').checked;
  // An imported key is tied to its frame. A preset's relative destination
  // follows the end of the draft even when the user changes its duration.
  const end=motion.fromPreset ? $('end-frame').valueAsNumber : motion.end;
  return {guide,target,turn,end,morph,linked:$('keep-guide').checked,
    last:$('end-frame').valueAsNumber,rotation:$('turn').valueAsNumber||0,
    scale:$('end-scale').valueAsNumber/100||0,scaleY:$('end-scale-y').valueAsNumber/100||0,skew:motionSkew(),
    effects:$('motion-fx').checked,at:$('motion-at').valueAsNumber/100,
    orient,offset:orient?$('orient-offset').valueAsNumber||0:0,basis:orient?start.matrix:undefined};
}
function previewMotion(wrapper,node,t,at,x,y) {
  const pose=motion.preview(t,at);
  const size=+wrapper.parentNode.dataset.size;
  wrapper.parentNode.setAttribute('transform','translate('+[x,y]+') scale('+size+')');
  node.setAttribute('transform','matrix('+[...pose.matrix,0,0]+')');
  paintEffect(wrapper,motion.sampler?.(at(''),t,at)??appearance(selected,frame));
}
$('motion-end-fx').onclick=()=>{
  curves.pause();
  if (!$('end-frame').reportValidity()) return;
  const {finishFx,last}=motionEffects();
  curves.seek(1);
  editEffects({start:finishFx,first:last,last,suggestion:last,context:labels.finishFx+' · '+labels.frame+' '+last,
    version:swfVersion,preview:fx=>{
      if (!motion) return;
      motion.sampler=()=>fx;curves.seek(1);
    },apply:fx=>{motion.finishFx=fx;$('motion-fx').checked=true;},
    close:()=>{if (motion) curves.refresh(motionEffects());}
  });
};
$('motion-fx').onchange=$('end-frame').oninput=$('end-frame').onchange=$('motion-at').oninput=()=>curves.refresh(motionEffects());
for (const id of ['end-scale','end-scale-y','turn','link-scale','skew-x','skew-y']) $(id).oninput=()=>{
  if ($('link-scale').checked && (id.startsWith('end-scale') || id==='link-scale')) {
    const y=id==='end-scale-y';
    $(y?'end-scale':'end-scale-y').value=$(y?'end-scale-y':'end-scale').value;
  }
  curves.refresh({});
};

function loadMotionCurves(guide) {
  const {start,instance,morph,guideOnly}=motion;
  curves.load(start,guide,guideOnly,{first:frame,morph,...motionEffects(),
    source:guideOnly?null:layers.get(instance.depth)?.firstElementChild,preview:previewMotion,
    prepare:(path,sample)=>{motion.preview=motionSampler(start,motionProfile(path),sample);}});
}
function orientationControls(orient=false,offset=0) {
  $('orient-path').checked=orient;
  $('orient-offset').disabled=!orient;
  $('orient-offset').value=offset;
}
$('orient-path').onchange=()=>{
  $('orient-offset').disabled=!$('orient-path').checked;
  curves.refresh({});
};
$('orient-offset').oninput=()=>curves.refresh({});
$('motion-presets').onclick=()=>{
  if (!motion || motion.guideOnly || !$('motion-form').reportValidity()) return;
  curves.pause();
  presetLibrary({labels,start:motion.start,first:frame,until:$('end-frame').valueAsNumber,
    existing:!!motion.draft || motion.end!=null,locked:!!motion.draft,version:swfVersion,
    read:()=>({profile:motionProfile(curves.value()),finishFx:motionEffects().finishFx}),
    accept:p=>{
      // Load into the draft only. Editing or cancelling it cannot mutate the
      // stored preset or the existing keys before the user applies the tween.
      const linked=$('keep-guide').checked;
      Object.assign(motion,{fromPreset:true,end:p.end,target:p.target,turn:p.turn,finishFx:p.finish});
      $('end-frame').value=p.last;
      $('turn').value=p.rotation;
      $('end-scale').value=p.scale*100;
      $('end-scale-y').value=p.scaleY*100;
      $('link-scale').checked=p.scale===p.scaleY;
      $('skew-x').value=p.skew[0];$('skew-y').value=p.skew[1];
      $('skew-options').open=p.skew.some(Boolean);
      $('motion-fx').checked=!!p.finish;
      $('motion-at').value=Math.round(p.at*100);
      orientationControls(p.orient,p.offset);
      $('motion-warning').hidden=true;
      loadMotionCurves(p.guide);
      $('keep-guide').checked=linked;
    }});
};
function openMotion(morph, guideOnly = false) {
  const saved = instances.get(key(selected))?.tween ?? (!guideOnly && !morph ? savedProfile(selected,true) : null);
  const draft = !guideOnly && saved?.morph === morph ? saved : null;
  const layer=guides.get(selected);
  const sameSpan=!layer?.span || (layer.span[0]===frame && layer.span[1]===draft?.last);
  const guide = (draft?.linked && sameSpan ? layer : null) ?? draft?.guide ?? layer;
  const instance = item() ?? (guideOnly && guide ? {depth:selected,x:guide.path[0][0],y:guide.path[0][1],matrix:[1,0,0,1]} : null);
  if (!instance || buttonMode || saving || blocked(selected)) return;
  setPlaying(false);
  const [x, y] = position(instance);
  const start = { x, y, matrix: draft?.orient ? draft.basis : matrixOf(instance) };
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
  $('motion-playback').hidden = morph || guideOnly;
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
  $('end-scale-y').value = draft ? (draft.scaleY??draft.scale) * 100 : 100;
  $('link-scale').checked = $('end-scale-y').value===$('end-scale').value;
  $('motion-at').value = Math.round((draft?.at??1)*100);
  $('skew-x').value=draft?.skew?.[0]??0;
  $('skew-y').value=draft?.skew?.[1]??0;
  $('skew-options').open=motionSkew().some(Boolean);
  // Keep the existing span intact when refining a draft. Never opt in to
  // overwriting unrelated keys just because they fall inside that span.
  if (draft) $('end-frame').value = draft.last;
  $('overwrite').checked = false;
  $('motion-warning').hidden=true;
  $('motion-fx-row').hidden=guideOnly;
  $('motion-fx').checked=!guideOnly && !!(draft?.effects ?? (same && (appearance(selected,frame) || appearance(selected,end))));
  $('end-frame').disabled = guideOnly || !!draft;
  motion.draft = draft;
  if (guideOnly) $('motion-info').textContent = labels.guideNote;
  orientationControls(draft?.orient,draft?.offset);
  loadMotionCurves(guide);
  if (draft) $('keep-guide').checked = draft.linked && sameSpan && guides.has(selected);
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
$('motion-form').oninput=()=>{ $('motion-warning').hidden=true; };
$('motion-form').onsubmit = event => {
  event.preventDefault();
  const { start, instance, morph } = motion;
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
  const profile=motionProfile(guide);
  const sample=motionSampler(start,profile);
  const targetId = morph ? Number($('target').value) : null;
  const {last}=profile;
  const depth = instance.depth;
  const keys = timeline.track(depth).keys;
  const changes = [];
  const {startFx}=motionEffects();
  const sampler=motion.sampler;
  if ($('keep-guide').checked) changes.push(change(guides,depth,{...guide,span:[frame,last]}));
  if (last > total) changes.push(change(frameEdits, 'added', last - originalTotal));
  for (let n = frame; n <= last; n++) {
    const id = key(depth, n), prior = instances.get(id);
    const authored = authoredAt(keys, n, originalTotal);
    const occupied = prior?.character || authored?.[1];
    const refining = motion.draft && (motion.draft.restored || prior?.spanStart === frame);
    if (prior?.remove || (occupied && occupied !== instance.character && !(morph && n === last && occupied === targetId)) ||
        (morph && (authored?.[2] & 1)) ||
        (n > frame && n < last && !refining && (prior || authored?.[0] === n) && !$('overwrite').checked)) {
      // Keep the draft open so the span can be shortened or overwrite explicitly enabled.
      $('motion-warning').textContent=labels.frame+' '+n+' · '+labels.limit;
      $('motion-warning').hidden=false;
      return;
    }
    const t=(n-frame)/(last-frame), progress=timingAt(guide,t);
    const pose=sample(t,progress);
    const edit = { ...prior, frame: n, depth, ...pose, motion: true, endpoint: n === frame || n === last };
    delete edit.hold;
    if (sampler) {
      edit.effects=sampler(progress(''),t,progress);
    } else if (!authored?.[1] && !prior?.effects && startFx) edit.effects=startFx;
    if (n === frame) edit.tween = {...profile,targetId};
    else if (n !== last) delete edit.tween;
    edit.spanStart = frame;
    if (morph) {
      edit.target = targetId;
      edit.ratio = Math.round(progress('morph') * 65535);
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
  clearGroup();
  selected = depth;
  record(instances, key(depth), undefined, { frame, depth, character, x: twips(px(point.x)), y: twips(px(point.y)) });
  present(current, !current.instances.length && placed().length === 1);
}

function removeInstance() {
  const items=selectedItems();
  if (!items.length || saving) return;
  setPlaying(false);
  if (controls.span) {
    const targets=frameTargets();
    if (!targets) return;
    if (targets.some(t=>isMask(t.depth))) return state(labels.maskBoundary,true);
    batch(targets.map(({depth,frame:n})=>change(instances,key(depth,n),
      baseKey(depth,n)?.[1] ? {frame:n,depth,remove:true} : undefined)));
    present(current,false);
    return;
  }
  batch(items.map(i=>{
    const prior=editOf(i);
    return change(instances,key(i.depth),prior?.character && !prior.replace ? undefined : {frame,depth:i.depth,remove:true});
  }));
  clearGroup();
  selected=null;
  present(current,false);
}

function editSymbol() {
  const i = item();
  if (canEnter(i)) return navigate();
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
    const radius = playing ? 0 : onion ? Number($('radius').value) : controls.span ? 2 : 0;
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
  else if (onion || controls.span) showOnion();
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
  } else if (!placement && event.target.hasAttribute('data-ruler')) {
    const ruler=Number(event.target.dataset.ruler);
    gesture={pointer:event.pointerId,ruler,start:p,initial:rulers.get(ruler)};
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
    const handle=event.target.dataset.grip;
    if (handle) gesture=beginTransform(event.pointerId,p,handle);
    else if (node && artwork.contains(node)) {
      const depth=Number(node.dataset.depth);
      if (event.shiftKey || event.ctrlKey) {
        chooseObject(depth,true);
        event.preventDefault();
        return;
      }
      if (!group.has(depth)) chooseObject(depth,false);
      if (!blocked(depth)) gesture=beginTransform(event.pointerId,p,'move');
    } else if (item() && layers.get(selected)?.dataset.maskDepth!==undefined) {
      gesture=beginTransform(event.pointerId,p,'move');
    } else if (!pathMode) {
      gesture={pointer:event.pointerId,marquee:true,start:p,extend:event.shiftKey||event.ctrlKey};
    }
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
      const next={...guide,path}, t=(frame-first)/(last-first);
      const oriented=pathMotion(gesture.pathEdit,next)?.(t);
      const xy=oriented?[oriented.x,oriented.y]:poseSampler(next)(t);
      refreshLayer(gesture.item,xy,oriented?.matrix);
      showSelection(xy);
    }
    drawGuides();
    return;
  }
  if (gesture.ruler) {
    const {axis,value}=gesture.initial;
    gesture.next={axis,value:twips(px(value+p[axis]-gesture.start[axis]))};
    state(axis.toUpperCase()+' = '+px(gesture.next.value)+' px');
    drawRulers();
  } else if (gesture.marquee) marquee(gesture,p);
  else previewTransform(gesture,p,event);
});
canvas.addEventListener('pointerup', event => { if (gesture?.pointer === event.pointerId) endGesture(true); });
canvas.addEventListener('lostpointercapture', event => { if (gesture?.pointer === event.pointerId) endGesture(false); });
canvas.addEventListener('wheel', event => {
  if (!view || gesture) return;
  event.preventDefault();
  zoom(event.deltaY < 0 ? 1.18 : 1 / 1.18, point(event.clientX, event.clientY)?.matrixTransform(scope().matrix));
}, { passive: false });
new ResizeObserver(drawView).observe(canvas);

$('instances').addEventListener('click', event => {
  const row = event.target.closest('[data-depth]');
  if (row && current?.frame === frame && !saving) {
    setPlaying(false);
    chooseObject(Number(row.dataset.depth),event.shiftKey||event.ctrlKey);
  }
});
$('instances').ondblclick=event=>{
  const row=event.target.closest('[data-depth]');
  if (row && group.size<2 && +row.dataset.depth===selected && canEnter(item())) navigate();
};
$('add-symbol').onclick = ()=>openLibrary();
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
    if (controls.span) {
      const currentX=Math.hypot(a,b), currentY=Math.hypot(c,d)*(a*d-b*c<0?-1:1);
      if (field==='rotation') return adjustFrames(0,0,1,1,value-angle*180/Math.PI);
      const length=field==='scaleX'?currentX:currentY;
      if (!length) { showFields(); return state(labels.singular,true); }
      return adjustFrames(0,0,field==='scaleX'?scale/length:1,field==='scaleY'?scale/length:1);
    }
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
  if (!originalTexts.has(i.character)) originalTexts.set(i.character,i.text);
  record(texts,i.character,texts.get(i.character),text===originalTexts.get(i.character)?undefined:{character:i.character,text});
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
    const box = project(overlay.getBBox(),scope().matrix), margin = Math.max(box.width, box.height) * .05;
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
  if (saving || gesture || !dirty() || pendingNavigation) return;
  setPlaying(false);
  saving = true;
  state();
  post('save',projectPayload());
}

$('close').onclick = close;
$('keep').onclick = () => $('discard').close();
$('discard-edits').onclick = () => post('close');
$('save').onclick = save;

document.addEventListener('keydown', event => {
  if (document.querySelector('dialog[open]') || $('ruler-options').matches(':popover-open')) return;
  if (event.ctrlKey && event.key.toLowerCase() === 's') {
    event.preventDefault();
    save();
  }
  if (event.key === 'Escape' && placement) { event.preventDefault(); cancelPlacement(); return; }
  if (event.target.matches('input, textarea, select') || saving || $('discard').open || $('library').open) return;
  if (gesture) {
    if (event.key === 'Escape') endGesture(false);
    event.preventDefault();
    return;
  }
  const command = event.ctrlKey && event.altKey && event.key.toLowerCase()==='r' ? 'swap-symbol' :
    !event.altKey && (event.key==='F8' ? 'convert-symbol' :
    event.ctrlKey && !event.shiftKey && event.key.toLowerCase()==='d' ? 'duplicate-symbol' :
    event.ctrlKey && event.key.toLowerCase()==='g' ? (event.shiftKey ? 'ungroup-objects' : 'group-objects') :
    event.ctrlKey && event.shiftKey && event.key.toLowerCase()==='d' ? 'distribute-objects' : null);
  if (command) {
    event.preventDefault();
    if (!event.repeat) $(command).click();
    return;
  }
  if (objectMenu.matches(':popover-open')) return;
  if (!event.ctrlKey && !event.altKey && !buttonMode && event.key.toLowerCase()==='p') {
    if (!event.repeat) $('edit-path').click();
    return;
  }
  if (pathMode && event.key === 'Escape') { setPathTool(false); return; }
  if (event.key==='Escape') {
    if (controls.blocks) return controls.clearBlocks();
    if (group.size>1 || freeMode) { setFree(false); select(selected); }
    else if (trail.length>1) navigate(trail.length-2);
    else select(null);
    return;
  }
  if (event.ctrlKey && event.key.toLowerCase()==='a') {
    event.preventDefault();
    selectGroup(displayed().map(i=>i.depth));
    return;
  }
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
    const shortcuts = { i: openLibrary, e: editSymbol, q: ()=>$('transform').click(), s: ()=>$('align').click(),
      f6: addKey, f7: appendFrame, delete: removeInstance };
    const shortcut = shortcuts[event.key.toLowerCase()];
    if (shortcut) { event.preventDefault(); shortcut(); return; }
  }
  if (event.target.matches('button') && !event.ctrlKey && !event.target.closest('#instances')) return;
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
    if (group.size>1) {
      const items=selectedItems();
      const dx=twips(direction[0]*step),dy=twips(direction[1]*step);
      if (customPivot) customPivot={x:customPivot.x+dx,y:customPivot.y+dy};
      commitPoses(items,items.map(i=>({x:twips(px(position(i)[0]+dx)),y:twips(px(position(i)[1]+dy))})));
    } else updateSelected({ x: twips(px(x) + direction[0] * step), y: twips(px(y) + direction[1] * step) });
  }
});
document.addEventListener('keyup', event => { if (event.key === ' ') holdSpace = false; });
window.addEventListener('blur', () => { holdSpace = false; });

host?.addEventListener('message', ({ data }) => {
  switch (data.action) {
    case 'open':
      swfVersion=data.swfVersion??10;
      localize(data.locale);
      drafts.clear(); trail.length=0; symbols.clear();
      definitions.clear(); enabled.clear(); freeIds=data.freeIds??[];
      for (const entry of data.symbols ?? []) symbols.set(entry.character, entry);
      syncLibrary();
      fps = data.fps;
      loadScope(data,true);
      break;
    case 'scope':
      loadScope(data,false);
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
      if (!saving) pendingNavigation=null;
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
