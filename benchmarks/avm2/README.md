# Flash Studio AVM2 Lab

Un SWF AS3 de **1 120 × 700 px**, réglé à **60 i/s**, pour comparer un lecteur Flash et les sorties HTML5 de Flash Studio sur des scénarios identiques. La scène animée réagit à la cadence réelle et conserve un historique des dernières mesures.

## Utiliser le benchmark

Ouvrir [FlashStudio-Lab.swf](FlashStudio-Lab.swf) dans un lecteur autonome compatible avec Flash Player 32 pour obtenir une mesure de référence. L’aperçu de Flash Studio affiche une animation de 120 images inscrite dans la timeline. Le tableau de bord et les scénarios fonctionnels s’affichent quand le moteur exécute la classe de document AS3.

1. **Vue d’ensemble** lance les tests locaux. Chaque rubrique permet aussi de rejouer ses propres tests.
2. **Couverture** compare les résultats de `describeType` à l’inventaire embarqué du SDK. La recherche fonctionne sur les noms qualifiés et les mnémoniques. **Écarts** affiche les signatures absentes et les définitions ou métadonnées inaccessibles. **Bytecode** affiche les instructions rencontrées et leur nombre d’occurrences.
3. **Rapport** affiche un JSON sélectionnable. Il contient les résultats par identifiant de test, la durée de chaque scénario et les mesures brutes disponibles pour la comparaison.

| Rubrique | Scénarios |
| --- | --- |
| Langage et données | Numérique signé et non signé, contrôle de flux, classes, interfaces, fermetures, Vector, Dictionary, RegExp, Date, E4X, JSON, ByteArray, compression, AMF3, Timer et SharedObject |
| Rendu 2D et texte | Courbes, dégradés, lecture de pixels, BitmapData, filtres, masques, événements, texte riche, sélection, lecture de timeline |
| 3D et GPU | Transformations 2D et 3D, perspective et triangle Stage3D avec construction des shaders AGAL et vérification d’un pixel |
| Audio et médias | Synthèse PCM stéréo muette, spectre, réglage audio et énumération des périphériques proposés par le lecteur |
| Réseau | URLLoader en GET et POST, URLStream, image externe, Socket TCP, XMLSocket, NetConnection local et LocalConnection |

Un scénario réussi vérifie ses assertions. Un scénario contextuel identifie une condition d’exécution indisponible, par exemple un contexte GPU, un accès réseau local ou un canal audio. Le catalogue SDK recense les signatures et le bytecode indique les instructions présentes. Ces deux mesures sont indépendantes de la réussite des scénarios. Flash Player 32 sert de périmètre au catalogue. [Référence Stage3D du SDK AIR](https://airsdk.dev/reference/actionscript/3.0/flash/display/Stage3D.html)

Les microbenchmarks numériques font un échauffement puis répètent leur bloc de calcul dans chacune des cinq mesures. Le rapport conserve la durée et le nombre de répétitions par mesure, ainsi que la médiane ramenée à un bloc. L’interface récupère la main entre les mesures. Le test d’affichage mesure 90 intervalles d’image en animant 120 clips et reporte la médiane et le P95. Comparer les résultats sur le même appareil, avec la même taille de fenêtre et un onglet au premier plan.

## Tester le réseau

```powershell
python benchmarks/avm2/serve.py
```

Le serveur écoute sur `127.0.0.1`. Il sert le SWF et les fixtures HTTP sur `8765`, l’écho binaire sur `8766` et XMLSocket sur `8767`. Ouvrir dans le lecteur `http://127.0.0.1:8765/FlashStudio-Lab.swf`, puis lancer la rubrique **Réseau**.

Pour les deux tests TCP dans le navigateur, configurer `__flashstudio/network.json` dans le dossier exporté et lancer le `serve.py` de l’export pendant que le serveur du benchmark tourne.

```json
{
  "http": {},
  "sockets": {
    "127.0.0.1:8766": "/__flashstudio_socket/lab-tcp",
    "127.0.0.1:8767": "/__flashstudio_socket/lab-xml"
  },
  "tcp": {
    "lab-tcp": { "host": "127.0.0.1", "port": 8766 },
    "lab-xml": { "host": "127.0.0.1", "port": 8767 }
  }
}
```

## Reconstruire le SWF

Compiler le projet FlashTool de la solution puis utiliser `asc.jar` et `playerglobal.swc` du même SDK que Flash Studio.

```powershell
python benchmarks/avm2/build.py
```

Le script accepte `--flash-tool`, `--tools` et `--output`. Il assemble la timeline native, la classe de document et un catalogue binaire avec SymbolClass. Le catalogue provient de la commande `FlashTool as3-api`. `FlashTool abc-opcodes` compte les occurrences du bytecode produit et conserve dans le rapport les instructions de référence non émises.

Pour comparer les backends, exporter le même fichier dans deux dossiers avec `--js` et `--wasm`, puis consulter **Rapport** et chacun des journaux `export-html5.log`. Les fonctionnalités sensibles au contexte et les lacunes du convertisseur peuvent ainsi être reproduites avec un seul SWF.
