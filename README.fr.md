<p align="center">
  <img src="src/FlashStudio/Assets/FlashStudio.png" width="112" alt="Logo de Flash Studio">
</p>

<h1 align="center">Flash Studio</h1>

<p align="center"><strong>Explorez, modifiez et convertissez vos projets SWF sous Windows.</strong></p>

<p align="center">
  <a href="README.md">Read in English</a> ·
  <a href="#prise-en-main">Prise en main</a> ·
  <a href="#actionscript-et-p-code">ActionScript</a> ·
  <a href="#ressources-et-animation">Ressources</a> ·
  <a href="#conversion-html5">HTML5</a>
</p>

Flash Studio réunit le code, les formes, les sons et la timeline d’un SWF dans un atelier WinUI 3. Ouvrez un film pour examiner un tag ou un dossier entier pour suivre les références entre fichiers. Enregistrez vos modifications dans le SWF, extrayez ses contenus ou convertissez les éléments pris en charge pour le navigateur.

![L’espace de travail WinUI 3 avec le sprite d’Orbit Lab et les commandes de lecture](docs/media/workspace.jpg)

*Orbit Lab est un SWF synthétique créé pour les démonstrations de cette page.*

## Prise en main

1. Téléchargez l’artefact `FlashStudio-Windows-x64` d’une exécution réussie du workflow **Build Windows** sur GitHub Actions ou [compilez la solution localement](#compiler-sous-windows).
2. Décompressez l’archive et lancez `FlashStudio.exe` depuis le dossier `FlashStudio`. Conservez les fichiers qui accompagnent l’exécutable. Les éditeurs de code et de formes utilisent le runtime Microsoft Edge WebView2.
3. Appuyez sur **Ctrl+O** pour ouvrir un SWF ou sur **Ctrl+Maj+O** pour indexer un dossier. Passez par **Ressources** pour les aperçus, **Scripts** pour le code et **Tags** pour examiner la structure du fichier.

Flash Studio ouvre les SWF décompressés (FWS), compressés avec zlib (CWS) et compressés avec LZMA (ZWS).

| Je veux… | Je commence ici |
| --- | --- |
| Retrouver une classe, un message ou une constante | [Espace de travail et recherche](#espace-de-travail-et-recherche) |
| Lire ou modifier une méthode ActionScript | [ActionScript et P-code](#actionscript-et-p-code) |
| Voir les glyphes, lire des données binaires ou retoucher une forme | [Ressources et animation](#ressources-et-animation) |
| Extraire des fichiers, une image ou un sprite | [Formats d’export](#formats-dexport) |
| Ouvrir un SWF ou un dossier de films dans le navigateur | [Conversion HTML5](#conversion-html5) |
| Automatiser des opérations répétitives | [Ligne de commande](#ligne-de-commande) |

## Espace de travail et recherche

- **Travaillez sur plusieurs films.** Les onglets SWF occupent la barre de titre. Le menu **Fichier** liste les documents récents, et l’application restaure les onglets laissés ouverts à la fin de la session précédente.
- **Ouvrez un dossier entier.** L’espace de travail parcourt les sous-dossiers et affiche les chemins relatifs. Dans le code décompilé, un **Ctrl+clic** sur un chemin SWF entre guillemets ouvre le fichier local correspondant dans un onglet.
- **Recherchez dans le SWF actif.** **Ctrl+Maj+F** couvre l’ActionScript, les instructions, les textes, les constantes ABC et les noms de tags. Choisissez un périmètre, activez la casse ou les expressions régulières selon la recherche, puis ouvrez un résultat pour rejoindre son emplacement.
- **Inspectez la structure du fichier.** La vue **Tags** filtre par catégorie ou par nom. Sélectionnez un tag pour examiner son type, son adresse, sa taille et ses détails décodés. La vue **Hex** et l’export du contenu brut donnent accès aux octets du tag.
- **Gardez la main sur l’enregistrement.** Un astérisque signale les modifications sur l’onglet du SWF. **Enregistrer** écrit dans le fichier courant et **Enregistrer sous** permet de choisir un autre chemin. À la fermeture d’un document modifié ou de l’application, une boîte de dialogue vous laisse décider quoi enregistrer.

## ActionScript et P-code

![Sélection de la méthode steer dans Orbit Lab, ouverture de ses instructions AVM2 et complétion d’une instruction P-code](docs/media/code-workflow.gif)

### Lire et naviguer

L’arborescence **Scripts** regroupe les classes par packages imbriqués. Ouvrez les classes dans leurs propres onglets et épinglez celles sur lesquelles vous revenez. L’éditeur colore la syntaxe et les types. Un **Ctrl+clic** sur un type résolu ouvre sa classe. Cliquez dans une méthode ou sélectionnez-la dans **Membres** pour la cibler avant d’ouvrir **Instructions**.

| Vue | Ce qu’elle permet |
| --- | --- |
| **ActionScript** | Lire le code reconstruit pour AVM1 et AVM2 ainsi que les membres et les initialiseurs. |
| **Instructions** | Examiner le bytecode et les branchements. Pour une méthode AVM2, éditer le P-code directement dans l’éditeur coloré. |
| **Hex** | Voir les octets d’origine du tag sélectionné. |
| **Modifier ABC** | Changer une constante chaîne, remplacer un bloc ABC, nettoyer une méthode ou désobfusquer le SWF. |

### Modifier et recompiler l’AS3

1. Choisissez **Éditer le code** dans une classe existante ou **Nouvelle classe** dans **Scripts**, puis saisissez un nom qualifié comme `orbit.outils.Boussole`.
2. Éditez sur place. **Ctrl+Espace** propose les noms locaux, les classes du SWF et les types de l’API Flash. Choisir une classe peut aussi ajouter son import.
3. Cliquez sur **Appliquer** ou utilisez **Ctrl+S** dans l’éditeur. Les erreurs du compilateur restent visibles dans le brouillon. Une fois la compilation réussie, enregistrez le SWF modifié.

L’édition du source AS3 prend en charge ABC 46.16 et détecte les [outils de compilation](#activer-la-compilation-actionscript) à la première compilation. Pour une méthode dont le source ne peut pas être reconstruit, ouvrez **Instructions** pour lire le bytecode disponible.

Ouvrez une classe publique et choisissez **Lier une ressource…** pour l’associer à un symbole du même SWF. Dans la bibliothèque, **Liaison AS3…** permet aussi de choisir une classe compatible, de créer une classe liée à la ressource ou de retirer la liaison existante.

### Clarifier un script obfusqué

Flash Studio peut proposer une désobfuscation à l’ouverture lorsqu’il reconnaît de l’obfuscation. Lancez-la sur une classe ou un bloc ABC depuis la barre des scripts, ou choisissez **Modifier ABC → Désobfusquer le SWF…** pour traiter le film entier. La simplification facultative peut raccourcir les noms obfusqués et remplacer les appels aux décodeurs de chaînes reconnus par des valeurs littérales. Flash Studio évalue les calculs pris en charge hors ligne.

## Ressources et animation

![Sélection de la coque de la sonde, passage d’un aplat à un dégradé linéaire et affichage des sommets](docs/media/shape-workflow.gif)

### Modifier une forme vectorielle

1. Dans **Ressources → Formes**, sélectionnez une ressource DefineShape puis cliquez sur **Éditer la forme**.
2. Déplacez ou redimensionnez les éléments, ajustez les sommets et les poignées de courbe, puis modifiez les aplats ou les dégradés. Dessinez des rectangles, des ellipses, des lignes et des polygones.
3. Choisissez **Appliquer au SWF** pour mettre à jour la ressource, puis enregistrez le document.

### Inspecter et remplacer les autres ressources

| Ressource | Ce que vous pouvez faire |
| --- | --- |
| **Images** | Zoomer dans les aperçus bitmap et remplacer une image par un fichier compatible. |
| **Textes** | Modifier les champs de texte et les textes statiques pris en charge à un seul style avec glyphes incorporés. |
| **Polices** | Parcourir les tracés des glyphes, filtrer par caractère ou point de code et consulter les métadonnées de la police. |
| **Sons** | Écouter des sons indépendants et remplacer les tags audio pris en charge. |
| **Données binaires** | Lire côte à côte l’hexadécimal et le texte, aller à une adresse, inspecter un SWF incorporé reconnu et remplacer les données. |
| **Images de la timeline et sprites** | Examiner la scène, lire ou mettre en pause un sprite et parcourir ses images à la cadence du SWF. |

<details>
<summary><strong>Voir les inspecteurs de polices et de données binaires</strong></summary>

![Les glyphes et les métriques d’Astra Grid en thème clair](docs/media/font-preview.jpg)

![La configuration d’Orbit Lab affichée en hexadécimal et en ASCII](docs/media/binary-preview.jpg)

</details>

### Lire et exporter un sprite

![Le sprite d’Orbit Lab en mouvement dans le lecteur de la timeline](docs/media/sprite-preview.gif)

Le lecteur indique l’image courante et permet d’avancer image par image ou de lire le sprite en boucle. Vous pouvez également exporter ce sprite en animation autonome.

<details>
<summary><strong>Voir le GIF exporté</strong></summary>

![La sonde d’Orbit Lab en mouvement dans un GIF exporté par Flash Studio](docs/media/sprite-export.gif)

*Ce GIF est un export direct du sprite d’Orbit Lab, qui contient 48 images à 24 i/s.*

</details>

## Formats d’export

| Objectif | Sortie |
| --- | --- |
| Conserver une forme ou une image de la timeline en vectoriel | **SVG** |
| Réutiliser un visuel dans un autre logiciel | **PNG, BMP, JPEG ou TIFF** |
| Conserver le mouvement d’un sprite | **GIF, APNG ou SVG animé** |
| Traiter plusieurs visuels à la fois | **Exporter les visuels par lot** |
| Étudier ou migrer le projet | **Exporter le projet** avec l’ActionScript, le P-code, les tags bruts et les médias extraits |
| Conserver une ressource ou étudier son encodage | **Ressource sélectionnée** ou **Contenu brut du tag** |
| Analyser une méthode | **ActionScript**, **désassemblage**, **P-code** ou graphe de contrôle **Graphviz DOT** |
| Conserver ou reconstruire la structure du SWF | Aller-retour **XML**, SWF compressé ou décompressé avec FlashTool |

Lors de l’export d’un visuel matriciel ou d’un sprite animé, réglez l’échelle dans la boîte de dialogue. À **400 %**, la largeur et la hauteur sont multipliées par quatre.

## Conversion HTML5

Flash Studio convertit les timelines, ressources et scripts Flash pris en charge vers JavaScript, SVG et des ressources pour le navigateur. La page exportée présente la scène dans ses proportions d’origine sur fond blanc.

| Un SWF | Un dossier entier |
| --- | --- |
| Choisissez **Exporter → Exporter en HTML5…** dans le document actif. Les références vers les SWF liés que l’espace de travail peut résoudre sont également converties. | Choisissez **Exporter le dossier en HTML5…** depuis l’espace de travail. Sélectionnez les SWF à inclure. **Tout cocher** et **Tout décocher** s’appliquent aux résultats lorsqu’un filtre est actif. |

Le réglage **Moteur HTML5** propose JavaScript ou WebAssembly pour les deux types d’export. Avec WebAssembly, chaque film a son propre module à côté de sa page, par exemple `chat/app.wasm` et `data/external.wasm`. Le module contient la scène, les scripts compressés et les méthodes numériques compilées en Wasm. Le moteur commun utilise JavaScript pour les scripts dynamiques et les API du navigateur. Les filtres bitmap utilisent un module Wasm partagé. Servez les fichiers `.wasm` avec le type `application/wasm`.

![Filtrage de data.old dans la boîte d’export, décochage du résultat et vérification des trois autres SWF sélectionnés](docs/media/html5-workflow.gif)

*Dans cet exemple, le filtre `data.old/` permet d’exclure un dossier d’archives tout en conservant les autres sélections.*

Chaque SWF converti donne une page HTML au même chemin relatif. Le lecteur et les ressources sont regroupés dans `__flashstudio/`.

```text
Source                            Export HTML5
chat/main.swf          ->         chat/main.html
data/external.swf      ->         data/external.html
data/skin/7/skin.swf   ->         data/skin/7/skin.html
```

Lancez le serveur local depuis le dossier exporté, puis ouvrez l’adresse indiquée dans `LISEZ-MOI.txt`. Le guide est rédigé dans la langue de l’application.

```powershell
py -3 serve.py
```

<details>
<summary><strong>Films liés, services serveur et compatibilité de conversion</strong></summary>

- Le lecteur partagé résout les références vers les SWF convertis et charge leur contenu dans la liste d’affichage. Publiez à la racine du site si le projet d’origine utilise des chemins absolus.
- Le convertisseur AS3 prend en charge les classes, l’héritage, `super`, les membres privés et les initialiseurs pris en charge. Les adaptateurs web couvrent des opérations de timeline, les événements, les minuteries, le dessin vectoriel, `htmlText`, l’audio et certaines API réseau Flash.
- Les projets connectés ont toujours besoin de leur serveur. Pour conserver les réglages publics entre les exports, placez `flashstudio-network.json` à la racine des sources. L’exporteur le copie dans `__flashstudio/network.json`. Configurez les routes HTTP sous `http`, les routes WebSocket sous `sockets` et le port du serveur HTTP local sous `backendPort`. Pour un service TCP brut, utilisez une route comme `/__flashstudio_socket/game` avec `tcp.game.host` et `tcp.game.port`. Le pont écoute sur la boucle locale.
- Si le jeu lit les octets SWF d’origine, `serve.py` peut récupérer les originaux publics en mémoire auprès du serveur configuré. Conservez les chemins personnalisés entre les exports dans `flashstudio-movie-routes.json` à la racine du projet. Chaque clé désigne le SWF qui demande la ressource. Sa valeur associe le chemin demandé à une variante convertie.
- La couverture dépend du film. Consultez `LISEZ-MOI.txt` et la console du navigateur pour identifier les méthodes, les effets ou les services à porter manuellement.
- Les exports avec des échecs, des avertissements ou des points de portage génèrent `export-html5.log`. Le journal indique le fichier source, l’étape en échec et le diagnostic. Si le dossier de sortie est inaccessible, Flash Studio indique le chemin du journal temporaire.
- L’exporteur peut récupérer les images complètes d’un CWS quand le flux est lisible malgré une somme de contrôle ou une longueur incorrecte. Le journal indique la partie récupérée. Le fichier réseau est écrit dès la préparation du dossier, même si aucun film ne peut être converti.

</details>

## Apparence et raccourcis

Ouvrez **Paramètres** pour passer du thème sombre au thème clair. Choisissez **Français** ou **English**, puis redémarrez Flash Studio pour appliquer la langue. Utilisez `--language fr` ou `--language en` pour un seul lancement.

| Raccourci | Action |
| --- | --- |
| `Ctrl+O` / `Ctrl+Maj+O` | Ouvrir un SWF / ouvrir un dossier |
| `Ctrl+Maj+E` | Afficher ou masquer l’espace de travail |
| `Ctrl+Tab` / `Ctrl+Maj+Tab` | Changer d’onglet SWF |
| `Ctrl+1` / `Ctrl+2` / `Ctrl+3` | Ressources / Scripts / Tags |
| `Ctrl+F` / `Ctrl+Maj+F` | Rechercher dans la vue active / dans le SWF |
| `Ctrl+S` / `Ctrl+Maj+S` | Enregistrer / enregistrer sous |
| `Ctrl+W` | Fermer l’onglet SWF actif |
| `F1` | À propos et liste des raccourcis |

## Compiler sous Windows

Utilisez Visual Studio 2022 17.14 ou Visual Studio 2026 avec **Développement Desktop en C++** et le SDK Windows 10.0.26100. La solution `FlashStudio.slnx` contient **FlashCore** (moteur SWF C++20), **FlashStudio** (interface WinUI 3) et **FlashTool** (outil en ligne de commande). Elle définit les plateformes x64 et ARM64.

Dans une Developer PowerShell for Visual Studio, compilez et lancez la version Release x64.

```powershell
msbuild FlashStudio.slnx -restore -m -p:Configuration=Release -p:Platform=x64
$app = ".\artifacts\bin\x64\Release\FlashStudio"
& "$app\FlashStudio.exe"
```

Ajoutez `[build]` au message du dernier commit du push pour lancer **Build Windows** sur GitHub Actions. Les exécutables et leurs fichiers de sortie sont regroupés sous `FlashStudio-Windows-x64`. [Workflow](.github/workflows/build-windows.yml)

### Activer la compilation ActionScript

Installez Java. La première compilation AS3 réutilise les outils présents dans `tools/as3/` à côté de l’exécutable ou télécharge les fichiers manquants dans `%LOCALAPPDATA%/Flash Studio/tools/as3/`. Flash Studio vérifie les sommes SHA-256 des fichiers téléchargés. Les compilations suivantes peuvent s’effectuer hors ligne.

Pour préparer une installation portable, exécutez le script depuis le dépôt.

```powershell
.\scripts\install-as3-tools.ps1 -ApplicationDirectory $app
```

[Script d’installation](scripts/install-as3-tools.ps1)

## Ligne de commande

```powershell
$flash = ".\artifacts\bin\x64\Release\FlashTool\FlashTool.exe"
$asc = "$app\tools\as3\asc.jar"
& $flash info film.swf
& $flash search film.swf 'getServer\w+' --source --regex
& $flash abc-audit film.swf 8
& $flash abc-graph film.swf 8 12
& $flash class-new film.swf orbit.outils.Boussole Boussole.as film-avec-boussole.swf $asc
& $flash class-edit film.swf 8 orbit.flight.FlightComputer FlightComputer.as film-modifie.swf $asc
& $flash sprite-animation film.swf 127 sprite.gif 4
& $flash export-project film.swf projet-extrait
& $flash export-html5 film.swf projet-html5
& $flash export-html5-workspace site site-html5
& $flash export-html5 film.swf projet-html5-wasm --wasm
& $flash export-html5-workspace site site-html5-wasm --wasm
```

Les indices de tags commencent à zéro. Dans la CLI, l’échelle est un multiplicateur. `4` correspond à **400 %**. L’export HTML5 d’un film peut renvoyer le code `3` lorsque le projet a été produit avec des points de portage. `FlashTool --help` détaille aussi l’import et l’export XML, la création de classes, le remplacement de ressources et les modifications ABC.

<details>
<summary><strong>Lancer les vérifications</strong></summary>

```powershell
python tests\smoke.py $flash --fixtures artifacts\smoke
python tests\smoke.py $flash --asc "$app\tools\as3" --fixtures artifacts\smoke-as3
node tests\editor-completion.mjs
node tests\shape-geometry.mjs
```

Les vérifications couvrent la lecture de FWS, CWS et ZWS, les entrées invalides, la recompilation AS3, les formats de ressources et l’export HTML5. Les tests des éditeurs couvrent la complétion, la navigation et la géométrie des formes.

</details>

[Dépendances intégrées](third_party/README.md) · [Notices de CodeMirror](src/FlashStudio/Editor/vendor/NOTICE.txt)
