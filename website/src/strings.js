export const languages = {
  fr: {
    examples: 'Démos', playground: 'À vous de jouer', restart: 'Recommencer', mute:'Couper le son', unmute:'Activer le son',
    left: 'Gauche', right: 'Droite', jump: 'Saut', controls: '← →  Déplacement   /   Espace  Saut   /   R  Rejouer',
    failed: 'Impossible de charger la démo.',
    OrbitHop: {type:'JEU DE PLATEFORME',text:'Récupérez neuf cristaux sur trois parcours. Maintenez le saut pour planer jusqu’à la plateforme suivante.',play:'Jouer'},
    Prism: {type:'DESSIN INTERACTIF',text:'Déplacez le pointeur pour sculpter les courbes. Touchez la scène pour changer de palette en musique.',play:'Explorer Prism'},
    title: 'Flash Studio — Éditeur SWF pour Windows',
    description: 'Créez, inspectez et modifiez des animations Flash. Exportez vos SWF en HTML5 avec JavaScript ou WebAssembly.',
    language: 'Langue', features: 'Fonctionnalités', docs: 'Documentation',
    readme: '/blob/main/README.fr.md', openMenu: 'Ouvrir le menu', closeMenu: 'Fermer le menu',
    intro: 'Créez et décompilez vos animations Flash. Donnez-leur une seconde vie sur le Web avec JavaScript et WebAssembly.',
    download: 'Télécharger', explore: 'Explorer', compatibility: 'Windows 11 · x64 et ARM64 · Gratuit',
    robot: 'Mascotte de Flash Studio',
    studio: 'Dans le studio', still: 'Voir la capture', demo: 'Voir la démo',
    scripts: {
      name: 'Scripts', title: 'Du SWF au code source.',
      text: 'Pourquoi le robot flotte-t-il ? Dans la classe Lab, suivez le calcul de sa hauteur, de Math.sin() à l’appel en P-code.'
    },
    editing: {
      name: 'Édition', title: 'Image par image.',
      text: 'Les deux yeux du robot partagent la même forme. Modifiez la courbe de l’un, puis relancez le clip pour voir les deux changer.'
    },
    export: {
      name: 'Export HTML5', title: 'Direction le navigateur.',
      text: 'Choisissez JavaScript ou WebAssembly et le dossier de destination. Suivez la compilation, puis ouvrez le Lab dans votre navigateur.'
    },
    benchmark: 'Banc d’essai', getLab: 'Télécharger le SWF', labImage: 'Banc d’essai ActionScript 3',
    tests: 'Scénarios réussis', contextual: 'contextuels', formats: 'Formats contrôlés',
    rejected: 'rejets attendus', instructions: 'Instructions ciblées / émises', members: 'Membres du SDK annoncés',
    runtime: 'Données et services', network: 'Réseau et système',
    media: 'Vidéo et streaming',
    inspection: 'Les quatre dernières barres comptent les membres annoncés par describeType. Les exports exécutent aussi 30 initialiseurs et 2 méthodes internes dans un test séparé. La lecture protégée nécessite un fournisseur de licences compatible.',
    tryLab: 'Essayer la démo', closeLab: 'Fermer la démo', demoNote: 'Lancez les tests locaux du SWF converti en WebAssembly. La suite réseau nécessite le serveur de test du Lab.',
    openLab: 'Ouvrir en plein écran', demoTitle: 'Démo interactive du Lab',
    protocol: 'Lire le protocole', bug: 'Signaler un bug', top: 'Haut de page'
  },
  en: {
    examples: 'Demos', playground: 'Playground', restart: 'Restart', mute:'Mute', unmute:'Unmute',
    left: 'Left', right: 'Right', jump: 'Jump', controls: '← →  Move   /   Space  Jump   /   R  Restart',
    failed: 'Unable to load the demo.',
    OrbitHop: {type:'PLATFORM GAME',text:'Collect nine crystals across three stages. Hold jump to glide to the next moving platform.',play:'Play'},
    Prism: {type:'INTERACTIVE ART',text:'Move the pointer to sculpt the curves. Click or tap to change the palette and play a chord.',play:'Explore Prism'},
    title: 'Flash Studio — SWF editor for Windows',
    description: 'Create, inspect and edit Flash animations. Export SWF files to HTML5 with JavaScript or WebAssembly.',
    language: 'Language', features: 'Features', docs: 'Documentation',
    readme: '/blob/main/README.md', openMenu: 'Open menu', closeMenu: 'Close menu',
    intro: 'Create and decompile Flash animations. Bring them back to life on the web with JavaScript and WebAssembly.',
    download: 'Download', explore: 'Explore', compatibility: 'Windows 11 · x64 and ARM64 · Free',
    robot: 'Flash Studio mascot',
    studio: 'Inside the studio', still: 'View screenshot', demo: 'Watch demo',
    scripts: {
      name: 'Scripts', title: 'From SWF to source.',
      text: 'What makes the robot float? Follow the height calculation in Lab from Math.sin() to the call in P-code.'
    },
    editing: {
      name: 'Editing', title: 'Frame by frame.',
      text: 'The robot’s eyes share a single shape. Bend the curve of one eye, then replay the clip to see both eyes change.'
    },
    export: {
      name: 'HTML5 export', title: 'Ready for the web.',
      text: 'Choose JavaScript or WebAssembly and pick an output folder. Follow the build, then open the Lab in your browser.'
    },
    benchmark: 'Benchmark', getLab: 'Download SWF', labImage: 'ActionScript 3 benchmark',
    tests: 'Scenarios passed', contextual: 'contextual', formats: 'Formats checked',
    rejected: 'expected rejections', instructions: 'Targeted / emitted opcodes', members: 'Reported SDK members',
    runtime: 'Data & runtime services', network: 'Network & system',
    media: 'Video & streaming',
    inspection: 'The last four bars count members reported by describeType. A separate SDK test runs 30 initializers and 2 internal methods in both exports. Protected playback requires a compatible license provider.',
    tryLab: 'Try the demo', closeLab: 'Close demo', demoNote: 'Run the SWF compiled to WebAssembly. Select “Lancer les tests locaux” in the French demo. Network tests require the local Lab server.',
    openLab: 'Open full screen', demoTitle: 'Interactive Lab demo',
    protocol: 'Read the methodology', bug: 'Report a bug', top: 'Back to top'
  }
}

const storageKey = 'flashstudio.language'

export function initialLanguage() {
  try {
    const saved = localStorage.getItem(storageKey)
    if (saved === 'fr' || saved === 'en') return saved
  } catch { /* Local files may have no storage access. */ }
  for (const locale of navigator.languages || [navigator.language]) {
    const code = locale.split('-')[0].toLowerCase()
    if (code === 'fr' || code === 'en') return code
  }
  return 'en'
}

export function saveLanguage(code) {
  try { localStorage.setItem(storageKey, code) } catch { /* Keep the choice for this visit. */ }
}
