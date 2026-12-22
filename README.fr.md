<h1 align="center">
  <img src="docs/media/studio-robot.gif" width="100%" alt="Flash Studio pour Windows 11. Le robot du studio salue dans son cadre de transformation.">
</h1>

**Fais tourner tes SWF dans le navigateur.** Flash Studio convertit les animations et leur logique ActionScript en projets HTML5 interactifs. Tu peux aussi créer, décompiler et modifier tes SWF sous Windows.
<p align="center">
  <a href="https://github.com/GregVido/Flash-Studio/releases/latest"><strong>↓ Télécharger pour Windows</strong></a>　·
  <a href="README.md">English</a>　·
  <a href="https://flash-studio.gregvido.com/#demos">Démos en ligne</a>　·
  <a href="docs/html5/README.md">Référence HTML5 (EN)</a>　·
  <a href="#performance">Performances</a>　·
  <a href="#lab">AVM2 Lab</a>　·
  <a href="#access">Droits et mises à jour</a>　·
  <a href="#build">Compilation et CLI</a>
</p>

---

<p align="center"><a href="#export">01　Export HTML5</a>　　 <a href="#scripts">02　Scripts</a>　　 <a href="#editing">03　Édition</a></p>

<details>
<summary><b>Découvrir la visite guidée</b> · Aperçu de la prochaine version</summary>

Choisis **Visite guidée** sur l’accueil ou dans **Paramètres**. Le robot te montre la bibliothèque, la scène, les scripts, la recherche et l’export avec deux SWF intégrés. Utilise **←** et **→** pour changer d’étape, ou **Échap** pour revenir à ton travail.

![Le robot montre le bouton Scène dans la visite guidée de Flash Studio](docs/media/studio-guide-fr.png)

</details>

<a id="export"></a>

## 01　Du dossier de SWF au site interactif

Ouvre un SWF ou sélectionne tout un dossier. **Exporter → HTML5** crée une page par film en conservant les chemins. Par exemple, `levels/forest.swf` devient `levels/forest.html`. Le visiteur ouvre le jeu sans installer Flash Player.

[![Export WebAssembly, sélection du dossier Web, progression de la compilation et ouverture du Lab.](docs/media/studio-html5-loop-fr.gif)](docs/media/studio-backend.jpg)

| WebAssembly | JavaScript |
| --- | --- |
| Un fichier `.wasm` par film regroupe les données et le code du film. Les calculs numériques compatibles et les filtres bitmap profitent de WASM. | Les scripts convertis restent dans des fichiers JS que tu peux examiner dans les outils du navigateur. |

Les deux modes utilisent JavaScript pour les interactions avec le navigateur. Ils partagent le rendu, le son, les entrées et le réseau. Les actions AS3 du **clic droit** fonctionnent aussi. Essaie [le compteur interactif](examples/web/MenuActions.swf) et son [code source](examples/web/MenuActions.as).

**Essaie l’export**　[Jouer à Orbit Hop](https://flash-studio.gregvido.com/?demo=OrbitHop&lang=fr)　·　[Explorer Prism](https://flash-studio.gregvido.com/?demo=Prism&lang=fr)　·　[Tester ton propre SWF](examples/web/README.md)

**279 scénarios réussis sur 279** dans chaque mode. Le [guide HTML5 en anglais](docs/html5/README.md) compare les [595 types](docs/html5/README.md#class-and-interface-index) du SDK à Flash Player et détaille les [4 827 membres](docs/html5/members.md) et les [192 formats de bytecode](docs/html5/opcodes.md).

Pour tester en local, lance `py -3 serve.py` dans le dossier généré. Conserve les ressources et le dossier `__flashstudio/` au déploiement. Les projets connectés ont toujours besoin de leur serveur.

<a id="scripts"></a>

## 02　Du SWF au code source

Ouvre [FlashStudio-Lab.swf](benchmarks/avm2/FlashStudio-Lab.swf) et choisis **Scripts → studio.lab → Lab**. Dans `animateRobot`, repère le sinus qui fait flotter le robot. Passe à **Instructions** pour retrouver l’appel `callproperty` correspondant.

[![Dans la classe Lab, la démo suit Math.sin depuis le code ActionScript jusqu’à son instruction callproperty en P-code.](docs/media/studio-code-loop-fr.gif)](docs/media/studio-scripts.jpg)

**Dans l’éditeur**　[ActionScript](docs/media/studio-scripts.jpg)　·　[P-code](docs/media/studio-pcode.jpg)　·　[Code original du robot](benchmarks/avm2/Mascot.as)

**Recherche entre onglets** · Dans les versions de développement après la 1.2.0, utilise `Ctrl+Maj+F` et choisis **ActionScript** pour rechercher dans le code AS2 et AS3 du SWF actif ou de tous les SWF ouverts. Double-clique sur un résultat pour accéder à sa ligne. Dans l’aperçu d’un script, place le curseur sur un nom et appuie sur `Maj+F12` pour retrouver ses utilisations. La recherche ignore les commentaires et les chaînes entre guillemets. Des classes différentes peuvent employer le même nom.

<a id="editing"></a>

## 03　Image par image

Ouvre [Studio-Robot.swf](benchmarks/avm2/Studio-Robot.swf) et parcours les 60 images du clip `docs.StudioRobot`. Sélectionne un œil, ouvre la **forme nº 44** et déplace une poignée de Bézier. Les deux yeux partagent cette forme et changent ensemble.

[![La tête de lecture suit le robot. L’éditeur de formes ouvre un œil du robot et une poignée de Bézier modifie son contour.](docs/media/studio-edit-loop-fr.gif)](docs/media/studio-timeline.jpg)

**Dans l’éditeur**　[Clip](docs/media/studio-sprite.jpg)　·　[Timeline](docs/media/studio-timeline.jpg)　·　[Forme](docs/media/studio-shape.jpg)

<details>
<summary><strong>Ressources, formats et raccourcis</strong></summary>

| Usage | Outils |
| --- | --- |
| Inspecter | [Grille de glyphes](docs/media/font-preview.jpg), [aperçu hexadécimal et texte](docs/media/binary-preview.jpg), images, sons et liaisons |
| Créer et éditer | Scène et cadence du SWF, formes, remplacement de ressources, timelines et scripts liés |
| Extraire | SVG, PNG, GIF, APNG, SVG animé, tags bruts et export du projet |
| Naviguer | `Ctrl+O` ouvrir, `Ctrl+Maj+O` ouvrir un dossier, `Ctrl+Maj+F` rechercher dans les SWF ouverts, `F1` tous les raccourcis |

La langue et le thème se règlent dans **Paramètres**. Pour un projet HTML5 connecté, garde `flashstudio-network.json` dans le dossier source. Le guide exporté et `export-html5.log` détaillent la configuration et les points de portage.

</details>

## Joue avec les exports WebAssembly

| [Jouer à Orbit Hop](https://flash-studio.gregvido.com/?demo=OrbitHop&lang=fr) | [Explorer Prism](https://flash-studio.gregvido.com/?demo=Prism&lang=fr) |
| --- | --- |
| [![Le robot et trois cristaux au-dessus de plateformes flottantes.](docs/media/OrbitHop-fr.png)](https://flash-studio.gregvido.com/?demo=OrbitHop&lang=fr) | [![Courbes lumineuses de Prism sur fond bleu nuit.](docs/media/Prism.png)](https://flash-studio.gregvido.com/?demo=Prism&lang=fr) |
| Récupère neuf cristaux en trois niveaux. Maintiens **Espace** pour planer, utilise **← →** pour avancer et **R** pour recommencer. Chaque cristal déclenche un carillon. | Déplace le pointeur pour sculpter les courbes. Clique ou touche la scène pour changer de palette et jouer un accord. |
| [SWF](examples/web/OrbitHop.swf) · [ActionScript](examples/web/OrbitHop.as) | [SWF](examples/web/Prism.swf) · [ActionScript](examples/web/Prism.as) |

Dans les deux démos, utilise **M** ou le bouton de son pour couper et réactiver les effets.

Les deux démos partent d’un SWF compilé en ActionScript 3. [Reproduire la conversion avec FlashTool](examples/web/README.md).

<a id="performance"></a>

## Flash Player, WebAssembly et JavaScript à l’essai

**Cinq SWF, 45 lancements.** L’export WebAssembly réalise 4,2 millions de calculs de gravité en **14 ms** et génère un champ de bruit de Perlin en **12 ms**. Flash Player prend 30 et 36 ms sur le même PC. Avec 3 072 sprites, les trois moteurs maintiennent une cadence proche de 60 Hz.

[![Le calcul prend 30, 14 et 183 ms dans Flash Player, WebAssembly et JavaScript. Après la libération de 128 Mio de données, les écarts de mémoire privée par rapport au repos sont de 4,6, -2,0 et -2,8 Mio.](docs/media/performance-fr.svg)](https://flash-studio.gregvido.com/?lang=fr#performance)

Les deux exports reviennent près de leur niveau initial après la libération de 128 Mio de données. Edge consomme davantage au repos. Un écart négatif indique que le processus a aussi libéré de la mémoire utilisée avant le test. La cadence mesure les événements ActionScript.

[Explorer les mesures et les temps d’allocation](https://flash-studio.gregvido.com/?lang=fr#performance) · [Télécharger les SWF et reproduire les tests (EN)](benchmarks/performance/README.md) · [Données brutes](benchmarks/performance/results.json)

<a id="lab"></a>

## AVM2 Lab

Les exports **JavaScript et WebAssembly** réussissent chacun **279 scénarios sur 279**. Flash Player en réussit 275. Quatre autres dépendent de l’environnement.

**Vidéo et streaming** compte désormais **1 392 entrées visibles sur 1 407** dans les exports, dont les 1 389 annoncées par Flash Player. Un [test du SDK](benchmarks/avm2/verify_runtime_sdk.py) exécute les 15 initialiseurs d’interface restants dans les deux exports.

[![Comparatif AVM2 entre WebAssembly, JavaScript et Flash Player, avec la disponibilité des membres du SDK, les résultats des tests et les instructions vérifiées.](docs/media/avm2-coverage-fr.svg)](docs/avm2-snapshot.json)

[![Écarts de métadonnées et membres AVM2 inaccessibles, par famille d’API.](docs/media/avm2-roadmap-fr.svg)](docs/avm2-snapshot.json)

<details>
<summary><strong>Lire les mesures et les limites du navigateur</strong></summary>

- **Catalogue.** `describeType` annonce 4 795 des 4 827 membres du SDK dans les deux exports. Le test du SDK exécute directement les 30 initialiseurs d’interface et les deux méthodes de bibliothèque partagée qui échappent à ce décompte. [Relevé complet](docs/avm2-snapshot.json).
- **Comportement.** Le [banc d’essai](benchmarks/avm2/README.md) vérifie l’extraction PCM, le cadrage vidéo, les métadonnées des pistes et les états du lecteur. Le catalogue mesure la visibilité. Chaque scénario vérifie un comportement précis.
- **Lecture.** Les codecs et les flux HLS lisibles dépendent du navigateur. La caméra et le micro nécessitent une autorisation. Les contenus protégés exigent un fournisseur de licences compatible configuré par l’hôte.
- **Bytecode.** Les tests de comportement ciblent les 165 instructions émises par le Lab. Les 192 contrôles de format comprennent 177 allers-retours à l’octet près et 15 rejets attendus.
- **Réseau.** Les pairs web partagent une même origine. Le RTMFP externe et le multicast IP nécessitent une passerelle. Les certificats TLS, installations et mises à jour restent sous le contrôle du navigateur ou de l’hôte.

</details>

<a id="access"></a>

## 🔐 Ouverture des SWF

Flash Studio te demande si tu es propriétaire du fichier que tu ouvres. Pour un dossier, une seule réponse couvre les SWF recensés lors de l’indexation. La mention **Lecture seule** apparaît dans le titre des onglets concernés.

| Application Windows | Oui, autoriser l’édition | Non ou fermeture de la boîte de dialogue |
| --- | :---: | :---: |
| Prévisualiser, lire les scripts, rechercher, extraire des ressources et exporter les fichiers du projet | ✓ | ✓ |
| Modifier le SWF, le désobfusquer ou enregistrer une copie | ✓ | — |
| Exporter en HTML5 avec JavaScript ou WebAssembly | ✓ | — |

L’application repose la question lorsqu’elle restaure des fichiers à la session suivante. Les nouveaux SWF que tu crées sont modifiables dès le départ. **FlashTool** pose aussi la question dans un terminal interactif depuis la version de développement qui suit la 1.2.0. En mode automatisé, la lecture seule est le choix par défaut. Utilise `--read-only` pour l’imposer ou `--owner` avant la commande pour déclarer que tu es propriétaire du fichier ou de tous les SWF du dossier. Une opération refusée renvoie le code 3. En lecture seule, extrais les ressources vers de nouveaux fichiers.

**Tu utilises un fichier créé par quelqu’un d’autre ?** Vérifie les autorisations relatives au SWF, aux scripts et aux ressources avant de les utiliser ou de les diffuser. Flash Studio conserve ton choix pour le document ouvert. Cette déclaration ne prouve pas la propriété et n’accorde aucune autorisation.

Flash Studio est distribué sous [licence GNU GPL version 3 uniquement](LICENSE). Les composants intégrés ont leurs [propres licences](third_party/README.md). Ouvrir un SWF dans Flash Studio ne change pas sa licence.

## 🪟 Mises à jour sous Windows

Ouvre **Paramètres → Rechercher des mises à jour**. Choisis l’**installateur Windows** ou l’**archive ZIP portable** pour ton architecture. Flash Studio place le paquet dans Téléchargements et vérifie sa taille et son empreinte SHA-256 à partir des informations de la [version GitHub](https://github.com/GregVido/Flash-Studio/releases/latest). Enregistre ton travail, puis lance l’installation ou extrais le ZIP dans un nouveau dossier.

L’option **Vérifier au démarrage** est désactivée par défaut. Elle interroge GitHub et affiche une notification si une version stable plus récente existe. Tu choisis quand la télécharger et l’installer.

<a id="build"></a>

## Télécharger Flash Studio

Choisis **x64** pour un PC Intel ou AMD, **ARM64** pour Windows sur Arm. Dans [GitHub Releases](https://github.com/GregVido/Flash-Studio/releases/latest), télécharge l’installateur ou décompresse le ZIP portable et lance `FlashStudio/FlashStudio.exe`. Les éditeurs utilisent le runtime Edge WebView2.

<details>
<summary><strong>Compiler sous Windows et utiliser la ligne de commande</strong></summary>

Installe Visual Studio avec **Développement Desktop en C++** et le SDK Windows 10.0.26100. Lance ces commandes dans un PowerShell développeur.

```powershell
msbuild FlashStudio.slnx -restore -m -p:Configuration=Release -p:Platform=x64
.\artifacts\bin\x64\Release\FlashStudio\FlashStudio.exe
$flash = ".\artifacts\bin\x64\Release\FlashTool\FlashTool.exe"
& $flash info film.swf
& $flash --owner export-html5 film.swf site --wasm
& $flash --help
```

Le dernier commit d’un push sur `main` déclenche une publication s’il contient `🚀`. Pour choisir la version, utilise le titre `🚀 Release Flash Studio X.Y.Z` en remplaçant les trois nombres. Sinon, le workflow incrémente le numéro de correctif. La compilation des sources AS3 utilise Java et les outils configurés.

[Workflow Build Windows](.github/workflows/build-windows.yml) · [Installation des outils AS3](scripts/install-as3-tools.ps1) · [Dépendances et notices](third_party/README.md)

</details>
