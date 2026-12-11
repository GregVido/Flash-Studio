# Flash Studio AVM2 Lab

Un SWF AS3 de **1 120 × 700 px**, réglé à **60 i/s**, pour comparer un lecteur Flash et les sorties HTML5 de Flash Studio sur des scénarios identiques. La scène animée réagit à la cadence réelle et conserve un historique des dernières mesures.

## Utiliser le benchmark

Ouvrir [FlashStudio-Lab.swf](FlashStudio-Lab.swf) dans un lecteur autonome compatible avec Flash Player 32 pour obtenir une mesure de référence. L’aperçu de Flash Studio affiche une animation de 120 images inscrite dans la timeline. Le tableau de bord et les scénarios fonctionnels s’affichent quand le moteur exécute la classe de document AS3.

1. **Vue d’ensemble** propose les tests locaux ou la suite complète, qui lance aussi les tests réseau et l’inspection du SDK. Chaque rubrique peut être rejouée séparément.
2. **Couverture → Tout le SDK** affiche les **4 827 membres publics** des 595 types, même avant l’inspection. La recherche accepte les noms qualifiés et les mnémoniques. Saisir un numéro de page et valider avec **Entrée** permet de parcourir directement les résultats. **Annoncés** filtre les membres signalés par `describeType`. **Écarts** réunit les membres absents des métadonnées et ceux dont le type ou les métadonnées sont inaccessibles. **Bytecode** affiche les occurrences dans l’ABC et signale les instructions ciblées par un scénario P-code. **Exporter le catalogue JSON** enregistre l’intégralité de l’inventaire, avec le nom, la portée, la nature et le statut de chaque membre.
3. **Rapport** affiche un JSON sélectionnable. Il contient les résultats par identifiant de test, les instructions validées, les écarts du SDK, la durée de chaque scénario et les mesures brutes. Pour automatiser la capture dans une page qui héberge le SWF, définir `window.flashStudioLabReport = json => { /* recueillir le rapport */ }` avant d’ouvrir l’onglet **Rapport**.

La mascotte flotte et cligne des yeux dans la barre latérale. Un clic lui fait faire signe. La **Galerie Perlin** de la rubrique **Rendu 2D et texte** affiche les textures produites par `BitmapData.perlinNoise`. Les sept tests comparent les empreintes des 13 120 pixels de chaque texture à celles capturées dans Flash Player 32. Le rapport indique aussi le temps de génération du bitmap. [Référence BitmapData du SDK AIR](https://airsdk.dev/reference/actionscript/3.0/flash/display/BitmapData.html)

| Rubrique | Scénarios |
| --- | --- |
| Langage et données | Entiers et classes numériques, branches, fusion de pile et ordre d’évaluation, tables de sauts, registres locaux, mémoire du domaine, classes et prototypes, tri et édition des tableaux, erreurs, fermetures, Vector, Dictionary, RegExp, Date, E4X, XML classique et espaces de noms, JSON, ByteArray, compression, AMF0 et AMF3, Timer, SharedObject, internationalisation et constantes du SDK |
| Rendu 2D et texte | Courbes, dégradés, coins indépendants, lecture et écriture de pixels, bruit de Perlin, filtres, masques, phases des événements, texte riche, CSS, sélection, image chargée depuis un ByteArray et lecture de timeline |
| 3D et GPU | Composition des matrices, transformations par lot, perspective et triangle Stage3D avec construction des shaders AGAL et vérification d’un pixel |
| Audio et médias | Synthèse PCM stéréo muette, spectre, réglage audio et énumération des périphériques proposés par le lecteur |
| Réseau | URLLoader en GET et POST, URLStream, image externe, Socket TCP, XMLSocket, NetConnection local et LocalConnection |

Un scénario réussi vérifie ses assertions. Un scénario contextuel identifie une condition d’exécution indisponible, par exemple un contexte GPU, un accès réseau local ou un canal audio. Le SWF contient **93 scénarios**, **126 instructions émises** et **63 instructions ciblées par des cas en P-code**. Le rapport valide une instruction ciblée quand tous ses scénarios réussissent.

L’inspection des **4 827 membres publics du SDK Flash Player 32** vérifie leur présence dans les métadonnées du lecteur. Un membre est **inaccessible** lorsque sa définition ou les métadonnées de sa portée statique ou d’instance sont indisponibles. Sur le Web, la lecture des métadonnées audio et Stage3D fonctionne avant toute création de canal ou de contexte WebGL. Flash Player omet certaines méthodes E4X utilisables de ses métadonnées. Le test de navigation E4X exerce directement ces méthodes. [Référence de describeType](https://airsdk.dev/reference/actionscript/3.0/flash/utils/package.html#describeType())

Les scénarios d’internationalisation vérifient la casse turque, la collation, les chiffres arabes, les devises et une date UTC. Les conventions par défaut dépendent des données linguistiques de l’OS dans Flash Player et de celles de `Intl` dans le navigateur. Les assertions de format fixent les séparateurs et autres options qui affectent les résultats. [Référence de NumberFormatter](https://airsdk.dev/reference/actionscript/3.0/flash/globalization/NumberFormatter.html)

Les microbenchmarks numériques font un échauffement puis répètent leur bloc de calcul dans chacune des cinq mesures. Le rapport conserve la durée et le nombre de répétitions par mesure, ainsi que la médiane ramenée à un bloc. L’interface récupère la main entre les mesures. Le test d’affichage mesure 90 intervalles d’image en animant 120 clips et reporte la médiane et le P95. Comparer les résultats sur le même appareil, avec la même taille de fenêtre et un onglet au premier plan.

## Tester le réseau

```powershell
python benchmarks/avm2/serve.py
```

Le serveur écoute sur `127.0.0.1`. Il sert le SWF et les fixtures HTTP sur `8765`, l’écho binaire sur `8766` et XMLSocket sur `8767`. Ouvrir dans le lecteur `http://127.0.0.1:8765/FlashStudio-Lab.swf`, puis lancer la rubrique **Réseau**.

Flash Studio reprend automatiquement les routes de [flashstudio-network.json](flashstudio-network.json) à l’export. Pour lancer la page exportée, le pont WebSocket et les services de test ensemble, utiliser la commande suivante et ouvrir l’adresse HTML affichée. `--port` change le port de la page HTML.

```powershell
python benchmarks/avm2/serve.py --export "chemin/vers/export"
```

Le navigateur accède aux deux services TCP par le pont WebSocket. Quand le serveur de test ou le pont est indisponible, le scénario signale un résultat contextuel avec son diagnostic. [API WebSocket du navigateur](https://developer.mozilla.org/en-US/docs/Web/API/WebSocket/WebSocket)

Une copie du SWF hors de ce dossier peut emporter les mêmes routes dans `FlashStudio-Lab.network.json`, placé à côté du film. Pour un export individuel, le fichier `<nom-du-film>.network.json` passe en priorité.

## Reconstruire le SWF

Compiler le projet FlashTool de la solution puis utiliser `asc.jar` et `playerglobal.swc` du même SDK que Flash Studio.

```powershell
python benchmarks/avm2/build.py
```

Le script accepte `--flash-tool`, `--tools` et `--output`. Il assemble la timeline native, la classe de document et un catalogue binaire avec SymbolClass. `FlashTool abc-edit` assemble les corps de méthodes de [Opcodes.pcode](Opcodes.pcode) qui forcent des instructions rarement émises par le compilateur AS3. `FlashTool abc-class` vérifie que ces méthodes se reconstruisent dans la vue **Scripts**. `FlashTool as3-api` produit le catalogue SDK et `FlashTool abc-opcodes` compte les occurrences dans le bytecode final.

## Comparer JavaScript, WebAssembly et Flash Player

Exporter le même SWF avec `--js` et `--wasm`. Lancer la suite complète dans les trois lecteurs avec les serveurs de test actifs. Après la fin de l’inspection SDK dans **Couverture**, enregistrer les rapports JSON.

```powershell
python benchmarks/avm2/verify_reports.py javascript.json webassembly.json --native flash-player.json
```

Le script vérifie les résultats des deux exports, la cohérence des témoins numériques et la réussite des cas P-code. Il accepte les scénarios contextuels signalés par Flash Player, comme une machine qui ne peut pas ouvrir de contexte Stage3D. Le paramètre `--native` est facultatif. Comparer les temps d’exécution séparément avec les mesures brutes des rapports.
