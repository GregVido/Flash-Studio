<h1 align="center">
  <img src="docs/media/studio-robot.gif" width="100%" alt="Flash Studio. Le robot du benchmark salue à côté du logo et du parcours SWF, ActionScript, P-code et HTML5.">
</h1>

<p align="center"><strong>Inspecte, édite et convertis des projets SWF dans une application Windows native.</strong></p>

<p align="center">
  <a href="README.md">English</a> ·
  <a href="#obtenir-flash-studio">Obtenir Flash Studio</a> ·
  <a href="#anime-le-robot">Timeline</a> ·
  <a href="#lis-son-code">ActionScript</a> ·
  <a href="#banc-avm2">Banc AVM2</a>
</p>

## Anime le robot

![Interface WinUI 3 actuelle. Le sprite du robot s’ouvre dans la timeline, un œil est sélectionné et ses nœuds de Bézier sont affichés dans l’éditeur de formes.](docs/media/studio-edit-loop.gif)

**Ressources → Sprite → Modifier la timeline.** Parcours les images, nomme et déplace les instances, ou édite les formes liées à chaque image.

[Lecteur de sprite](docs/media/studio-sprite.jpg) · [Éditeur de timeline](docs/media/studio-timeline.jpg) · [Éditeur de formes](docs/media/studio-shape.jpg)

## Lis son code

![La même méthode animateRobot dans les vues ActionScript et P-code de Flash Studio.](docs/media/studio-code-loop.gif)

**Scripts → ActionScript → Instructions.** Navigue dans l’AVM1 et l’AVM2, édite l’AS3 ou le P-code avec l’autocomplétion et lie les classes aux ressources.

[Capture ActionScript](docs/media/studio-scripts.jpg) · [Capture P-code](docs/media/studio-pcode.jpg) · [Source du robot](benchmarks/avm2/Mascot.as)

## Fais-le tourner dans le navigateur

![Menu d’export HTML5 de Flash Studio, choix de WebAssembly, puis laboratoire AVM2 dans le navigateur.](docs/media/studio-html5-loop.gif)

**Exporter → HTML5 → JavaScript ou WebAssembly.** Convertis un SWF ou un dossier en conservant l’arborescence. Lance `py -3 serve.py` depuis le dossier exporté.

<details>
<summary><strong>Ressources, formats et raccourcis</strong></summary>

| Usage | Outils |
| --- | --- |
| Inspecter | Grille de glyphes, aperçu hexadécimal et texte, images, sons et liaisons |
| Créer et éditer | Scène et cadence du SWF, formes, remplacement de ressources, timelines et scripts liés |
| Extraire | SVG, PNG, GIF, APNG, SVG animé, tags bruts et export du projet |
| Naviguer | `Ctrl+O` ouvrir, `Ctrl+Maj+O` ouvrir un dossier, `Ctrl+Maj+F` rechercher dans le SWF, `F1` tous les raccourcis |

La langue et le thème se règlent dans **Paramètres**. Pour un projet HTML5 connecté, garde `flashstudio-network.json` dans le dossier source. Le guide exporté et `export-html5.log` détaillent la configuration et les points de portage.

</details>

## Banc AVM2

[![Comparatif AVM2 entre WebAssembly, JavaScript et Flash Player, avec la disponibilité des membres du SDK, les résultats des tests et les instructions vérifiées.](docs/media/avm2-coverage-fr.svg)](docs/avm2-snapshot.json)

[![Écarts de métadonnées et membres AVM2 inaccessibles, par famille d’API.](docs/media/avm2-roadmap-fr.svg)](docs/avm2-snapshot.json)

JavaScript et WebAssembly exposent **3 953 des 4 827 membres** du SDK via `describeType`. Les deux exports annoncent tous les membres visibles dans Flash Player pour **Réseau et système** (547/549 sur le Web) et **Données et services** (739/744). Le [test du SDK](benchmarks/avm2/verify_runtime_sdk.py) exécute séparément cinq initialiseurs d’interface et deux méthodes de bibliothèque partagée.

Les graphiques mesurent la visibilité des API. Les [tests réseau](benchmarks/avm2/README.md) vérifient les messages AMF, la réplication entre pairs et un aller-retour avec un véritable worker. Les pairs web partagent une même origine. Le RTMFP externe et le multicast IP nécessitent une passerelle. Le navigateur ou l’hôte garde le contrôle des certificats TLS, des installations et des mises à jour.

Les deux exports web réussissent **265/265 scénarios**. Flash Player en réussit 261 et en laisse quatre dépendants du contexte. Les tests ciblent les **146 instructions émises** dans le SWF. Les **192/192 contrôles de format du bytecode** couvrent séparément 177 allers-retours à l’octet près et 15 rejets attendus d’entrées internes ou non documentées.

[Ouvrir le SWF du benchmark](benchmarks/avm2/FlashStudio-Lab.swf) · [Lancer le banc](benchmarks/avm2/README.md) · [Capture du tableau de bord](docs/media/avm2-lab.jpg) · [Données de la mesure](docs/avm2-snapshot.json)

## Obtenir Flash Studio

Télécharge l’archive **x64** ou **ARM64** depuis [GitHub Releases](https://github.com/GregVido/Flash-Studio/releases/latest). Décompresse-la et lance `FlashStudio.exe` avec les fichiers qui l’accompagnent. Les éditeurs utilisent le runtime Edge WebView2.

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

Ajoute `🚀` au dernier message de commit avant le push pour compiler les deux versions Windows et publier une release GitHub. La compilation des sources AS3 utilise Java et les outils de compilation configurés.

[Workflow Build Windows](.github/workflows/build-windows.yml) · [Installation des outils AS3](scripts/install-as3-tools.ps1) · [Dépendances et notices](third_party/README.md)

</details>
