<h1 align="center">
  <img src="docs/media/studio-robot.gif" width="100%" alt="Flash Studio pour Windows 11. Le robot du studio salue dans son cadre de transformation.">
</h1>

<p align="center"><strong>Crée, décompile et modifie des animations SWF sous Windows. Porte-les sur le Web avec JavaScript ou WebAssembly.</strong></p>
<p align="center">
  <a href="https://github.com/GregVido/Flash-Studio/releases/latest"><strong>↓ Télécharger pour Windows</strong></a>　·
  <a href="README.md">English</a>　·
  <a href="https://flash-studio.gregvido.com/#demos">Démos en ligne</a>　·
  <a href="#lab">AVM2 Lab</a>　·
  <a href="#build">Compilation et CLI</a>
</p>

---

<p align="center"><a href="#scripts">01　Scripts</a>　　 <a href="#editing">02　Édition</a>　　 <a href="#export">03　Export HTML5</a></p>

<a id="scripts"></a>

## 01　Du SWF au code source

Ouvre [FlashStudio-Lab.swf](benchmarks/avm2/FlashStudio-Lab.swf) et choisis **Scripts → studio.lab → Lab**. Dans `animateRobot`, repère le sinus qui fait flotter le robot. Passe à **Instructions** pour retrouver l’appel `callproperty` correspondant.

[![Dans la classe Lab, la démo suit Math.sin depuis le code ActionScript jusqu’à son instruction callproperty en P-code.](docs/media/studio-code-loop-fr.gif)](docs/media/studio-scripts.jpg)

**Dans l’éditeur**　[ActionScript](docs/media/studio-scripts.jpg)　·　[P-code](docs/media/studio-pcode.jpg)　·　[Code original du robot](benchmarks/avm2/Mascot.as)

<a id="editing"></a>

## 02　Image par image

Ouvre [Studio-Robot.swf](benchmarks/avm2/Studio-Robot.swf) et parcours les 60 images du clip `docs.StudioRobot`. Sélectionne un œil, ouvre la **forme nº 44** et déplace une poignée de Bézier. Les deux yeux partagent cette forme et changent ensemble.

[![La tête de lecture suit le robot. L’éditeur de formes ouvre un œil du robot et une poignée de Bézier modifie son contour.](docs/media/studio-edit-loop-fr.gif)](docs/media/studio-timeline.jpg)

**Dans l’éditeur**　[Clip](docs/media/studio-sprite.jpg)　·　[Timeline](docs/media/studio-timeline.jpg)　·　[Forme](docs/media/studio-shape.jpg)

<a id="export"></a>

## 03　Direction le navigateur

Reviens au SWF du Lab. Choisis **Exporter → HTML5 → WebAssembly**. Sélectionne un dossier de destination, par exemple `Web`, puis confirme avec **Sélectionner un dossier**. Lance `py -3 serve.py` depuis le répertoire généré `FlashStudio-Lab-html5-wasm` et suis le lien local.

[![Export WebAssembly, sélection du dossier Web, progression de la compilation et ouverture du Lab.](docs/media/studio-html5-loop-fr.gif)](docs/media/studio-backend.jpg)

**À essayer**　[Fenêtre d’export](docs/media/studio-backend.jpg)　·　[Résultat web](docs/media/avm2-lab.jpg)　·　[Lancer le banc d’essai](benchmarks/avm2/README.md)

Pour un export JS, choisis **JavaScript**. Si tu ouvres un dossier, filtre les SWF à convertir en conservant leur arborescence. Les trois GIF sont enregistrés dans Flash Studio sous Windows. Clique sur les liens sous chaque démo pour examiner les captures en taille réelle.

<details>
<summary><strong>Ressources, formats et raccourcis</strong></summary>

| Usage | Outils |
| --- | --- |
| Inspecter | [Grille de glyphes](docs/media/font-preview.jpg), [aperçu hexadécimal et texte](docs/media/binary-preview.jpg), images, sons et liaisons |
| Créer et éditer | Scène et cadence du SWF, formes, remplacement de ressources, timelines et scripts liés |
| Extraire | SVG, PNG, GIF, APNG, SVG animé, tags bruts et export du projet |
| Naviguer | `Ctrl+O` ouvrir, `Ctrl+Maj+O` ouvrir un dossier, `Ctrl+Maj+F` rechercher dans le SWF, `F1` tous les raccourcis |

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

<a id="lab"></a>

## AVM2 Lab

Les exports **JavaScript et WebAssembly** réussissent chacun **278 scénarios sur 278**. Flash Player en réussit 274. Quatre autres dépendent de l’environnement.

**Vidéo et streaming** compte désormais **1 392 entrées visibles sur 1 407** dans les exports, dont les 1 389 annoncées par Flash Player. Un [test du SDK](benchmarks/avm2/verify_runtime_sdk.py) exécute les 15 initialiseurs d’interface restants dans les deux exports.

[![Comparatif AVM2 entre WebAssembly, JavaScript et Flash Player, avec la disponibilité des membres du SDK, les résultats des tests et les instructions vérifiées.](docs/media/avm2-coverage-fr.svg)](docs/avm2-snapshot.json)

[![Écarts de métadonnées et membres AVM2 inaccessibles, par famille d’API.](docs/media/avm2-roadmap-fr.svg)](docs/avm2-snapshot.json)

<details>
<summary><strong>Lire les mesures et les limites du navigateur</strong></summary>

- **Catalogue.** `describeType` annonce 4 795 des 4 827 membres du SDK dans les deux exports. Le test du SDK exécute directement les 30 initialiseurs d’interface et les deux méthodes de bibliothèque partagée qui échappent à ce décompte. [Relevé complet](docs/avm2-snapshot.json).
- **Comportement.** Le [banc d’essai](benchmarks/avm2/README.md) vérifie l’extraction PCM, le cadrage vidéo, les métadonnées des pistes et les états du lecteur. Le catalogue mesure la visibilité. Chaque scénario vérifie un comportement précis.
- **Lecture.** Les codecs et les flux HLS lisibles dépendent du navigateur. La caméra et le micro nécessitent une autorisation. Les contenus protégés exigent un fournisseur de licences compatible configuré par l’hôte.
- **Bytecode.** Les tests de comportement ciblent les 146 instructions émises par le Lab. Les 192 contrôles de format comprennent 177 allers-retours à l’octet près et 15 rejets attendus.
- **Réseau.** Les pairs web partagent une même origine. Le RTMFP externe et le multicast IP nécessitent une passerelle. Les certificats TLS, installations et mises à jour restent sous le contrôle du navigateur ou de l’hôte.

</details>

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
& $flash export-html5 film.swf site --wasm
& $flash --help
```

Le dernier commit d’un push sur `main` déclenche une publication s’il contient `🚀`. Pour choisir la version, utilise le titre `🚀 Release Flash Studio X.Y.Z` en remplaçant les trois nombres. Sinon, le workflow incrémente le numéro de correctif. La compilation des sources AS3 utilise Java et les outils configurés.

[Workflow Build Windows](.github/workflows/build-windows.yml) · [Installation des outils AS3](scripts/install-as3-tools.ps1) · [Dépendances et notices](third_party/README.md)

</details>
