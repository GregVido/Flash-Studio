# Flash Studio AVM2 Lab

Un SWF AS3 de **1 120 × 700 px**, réglé à **60 i/s**, pour comparer un lecteur Flash et les sorties HTML5 de Flash Studio sur des scénarios identiques. La scène animée réagit à la cadence réelle et conserve un historique des dernières mesures.

## Vidéo et streaming

Le même SWF vérifie dans Flash Player et les exports web les intervalles de temps, les métadonnées, les paramètres réseau, les placements, le cadrage vidéo, l’extraction audio PCM et les valeurs initiales du lecteur TVSDK. Les quatre cas contextuels du dernier relevé Flash Player concernent `GeolocationEvent`, l’événement `RENDER`, la publication RTMP et l’enregistrement RTMP avec ajout.

Les commandes suivantes utilisent le SDK installé localement et les dossiers de sortie du Lab.

```powershell
python benchmarks/avm2/verify_runtime_sdk.py
node tests/web-streaming.mjs chemin/vers/export-js
node tests/web-streaming.mjs chemin/vers/export-wasm
```

Le premier test découvre les initialiseurs dans le SDK et vérifie que chacun s’exécute une seule fois après deux résolutions de la même définition. Dans le SDK Flash Player 32, cela couvre 30 initialiseurs, dont 15 liés aux médias, ainsi que deux méthodes de bibliothèque partagée. Ces entrées restent distinctes du décompte de `describeType`.

Le test Node lit des listes HLS de contrôle, vérifie les changements de période et les insertions, puis teste les erreurs et délais d’un fournisseur de licences simulé. Le lecteur confie le décodage au navigateur. Les paramètres de tampon ou d’accélération matérielle restent soumis aux capacités de celui-ci. L’hôte peut fournir un adaptateur via `networkHost.licenses` dans `browser-platform.js`. Sans fournisseur, `DRMManager.isSupported` vaut `false`. Aucun essai de licence commerciale n’entre dans les résultats.

Pour vérifier la lecture dans le navigateur, servir [web-playback.mjs](../../tests/web-playback.mjs) avec l’export et un MP4 de deux secondes. Le serveur doit répondre aux requêtes HTTP par plage avec le statut 206. Sur une page de cette origine, lancer le test dans la console.

```js
const { testPlayback } = await import("./web-playback.mjs")
await testPlayback(new URL("./__flashstudio/", location.href), new URL("./test.mp4", location.href).href)
```

Le test attend une progression réelle, met la vidéo en pause, se déplace à 500 ms et libère le lecteur.

## Réseau et système

[NetworkServices.as](NetworkServices.as) compare huit scénarios dans Flash Player et les deux exports. Ils couvrent les descripteurs de groupes, les adresses multicast, les empreintes des requêtes, les contextes JPEG, la sélection multiple de fichiers, les capacités du lecteur, les propriétés du worker principal et les options de flux.

| Contrôle | Exécution |
| --- | --- |
| Réflexion sur 549 entrées | 547 membres web et 544 membres Flash Player. Aucun membre annoncé uniquement dans le lecteur natif. |
| Deux initialiseurs internes | `python benchmarks/avm2/verify_runtime_sdk.py` exécute les ABC du SDK dans les deux exports. |
| Communication entre threads | `python benchmarks/avm2/verify_network_worker.py` compile [ChannelProbe.as](fixtures/ChannelProbe.as) et teste deux canaux de messages et un `ByteArray` partagé dans Edge. L’option `--browser` accepte un exécutable Chromium. |
| Échanges entre pairs | `node tests/web-network-services.mjs <dossier-export>` teste les messages AMF, les droits de publication, le routage, la réplication et les compteurs d’un flux. Le test vérifie aussi la lecture de certificats et des autorisations simulées. |

Les groupes et les flux de données directs utilisent `BroadcastChannel` entre clients de même origine. Il faut une passerelle pour joindre des pairs RTMFP externes ou un groupe multicast IP. Le mode direct ne transporte pas la caméra ni le microphone. La publication audiovisuelle utilise le relais RTMP.

Les workers exécutent le module JS ou WASM déjà converti et reconnu par le chargeur. Ils prennent en charge la messagerie asynchrone. Les SWF arbitraires chargés en mémoire, la réception bloquante et les privilèges système ne sont pas disponibles. Le navigateur contrôle le TLS de la route WSS. L’accès aux certificats du serveur, les autorisations, les mises à jour et l’installation dépendent des adaptateurs de l’hôte dans `browser-platform.js`. Les demandes d’installation ou de mise à jour sans gestionnaire échouent explicitement.

## Données et services

[RuntimeServices.as](RuntimeServices.as) ajoute onze scénarios à comparer dans les trois lecteurs. Ils vérifient les opérations atomiques, la conservation des données après une tentative de partage, les alias et les références AMF3, les mutations XML, les minuteurs, les actions clavier et souris, le clonage de capture, les options d’impression et les erreurs DRM. Le test de partage vérifie les octets et la position, y compris si le lecteur signale le [refus documenté 3806](https://airsdk.dev/reference/actionscript/3.0/runtimeErrors.html).

Les cinq entrées de ce groupe absentes de la réflexion des trois lecteurs restent dans le dénominateur de 744. La commande suivante extrait temporairement les ABC correspondants du SDK installé, les convertit dans les deux formats et teste les trois initialiseurs ainsi que les deux déclarations de domaine des bibliothèques partagées (RSL).

```powershell
python benchmarks/avm2/verify_runtime_sdk.py
```

[web-services.mjs](../../tests/web-services.mjs) s’exécute aussi dans la suite de régression. Il vérifie la synchronisation entre deux threads, la sérialisation des références circulaires, les transferts différés du presse-papiers, les mesures et la gestion des abonnements aux capteurs. Les tests de position et de capture utilisent des données simulées.

Le navigateur limite la lecture du presse-papiers aux gestes autorisés. Les capteurs dépendent du matériel et des permissions. L’impression utilise des pages bitmap. Le partage de mémoire dépend de `SharedArrayBuffer` et les attentes bloquantes exigent un worker. Les commandes de gestion de logiciels nécessitent un adaptateur fourni par l’hôte. L’échantillonnage observe les allocations du moteur et estime leur taille. Ces mesures ne couvrent pas toute la mémoire du navigateur.

## Utiliser le benchmark

Ouvrir [FlashStudio-Lab.swf](FlashStudio-Lab.swf) dans un lecteur autonome compatible avec Flash Player 32 pour obtenir une mesure de référence. L’aperçu de Flash Studio affiche une animation de 120 images inscrite dans la timeline. Le tableau de bord et les scénarios fonctionnels s’affichent quand le moteur exécute la classe de document AS3.

1. **Vue d’ensemble** propose les tests locaux ou la suite complète, qui lance aussi les tests réseau et l’inspection du SDK. Chaque rubrique peut être rejouée séparément.
2. **Couverture → Tout le SDK** affiche les **4 827 entrées** des 595 types, même avant l’inspection. La recherche accepte les noms qualifiés et les mnémoniques. Saisir un numéro de page et valider avec **Entrée** permet de parcourir directement les résultats. **Annoncés** filtre les membres signalés par `describeType`. **Écarts** réunit les membres absents des métadonnées et ceux dont le type ou les métadonnées sont inaccessibles. **Bytecode** affiche les occurrences dans l’ABC et signale les instructions ciblées par un scénario P-code. **Exporter le catalogue JSON** enregistre l’intégralité de l’inventaire, avec le nom, la portée, la nature et le statut de chaque membre.
3. **Rapport** affiche un JSON sélectionnable. Il contient les résultats par identifiant de test, les instructions validées, les écarts du SDK, la durée de chaque scénario et les mesures brutes. Pour automatiser la capture dans une page qui héberge le SWF, définir `window.flashStudioLabReport = json => { /* recueillir le rapport */ }` avant d’ouvrir l’onglet **Rapport**.

La mascotte flotte et cligne des yeux dans la barre latérale. Un clic lui fait faire signe. La **Galerie Perlin** de la rubrique **Rendu 2D et texte** affiche les textures produites par `BitmapData.perlinNoise`. Les sept tests comparent les empreintes des 13 120 pixels de chaque texture à celles capturées dans Flash Player 32. Le rapport indique aussi le temps de génération du bitmap. [Référence BitmapData du SDK AIR](https://airsdk.dev/reference/actionscript/3.0/flash/display/BitmapData.html)

| Rubrique | Scénarios |
| --- | --- |
| Langage et données | Entiers et classes numériques, branches, fusion de pile et ordre d’évaluation, tables de sauts, registres locaux, mémoire du domaine, classes et prototypes, tri et édition des tableaux, erreurs, fermetures, Vector, Dictionary, RegExp, Date, E4X, XML classique et espaces de noms, JSON, ByteArray, compression, AMF0 et AMF3, Timer, SharedObject, internationalisation et constantes du SDK |
| Rendu 2D et texte | Courbes, dégradés, coins indépendants, lecture et écriture de pixels, bruit de Perlin, filtres, masques, événements souris et clavier, propagation et clonage, texte riche, CSS, images, timeline, lignes de texte, tabulations et justification |
| 3D et GPU | Composition des matrices, transformations par lot, copies transposées, déterminant, décomposition, interpolation de quaternion, perspective et triangle Stage3D avec construction des shaders AGAL et vérification d’un pixel |
| Audio et médias | Synthèse PCM stéréo muette, spectre, réglage audio et énumération des périphériques proposés par le lecteur |
| Réseau | URLLoader en GET et POST, URLStream, image externe, Socket TCP, XMLSocket, LocalConnection, appels AMF0 et AMF3 sur HTTP et RTMP, SharedObject distant, lecture FLV, `appendBytes`, lecture RTMP, publication, enregistrement et ajout au FLV |

Le SWF contient **279 scénarios**. Un scénario contextuel signale une condition indisponible dans le lecteur ou son environnement. Deux mesures décrivent le bytecode.

- **192/192 formats contrôlés à la construction.** [opcode_checks.py](opcode_checks.py) fournit une référence indépendante. FlashTool désassemble puis réassemble 177 instructions dans un ABC isolé et compare chaque octet. Il doit aussi refuser 15 entrées internes ou sans opérandes documentés dans les deux sens et détecter les opérandes tronqués. Cet ABC de test ne s’exécute jamais dans le lecteur.
- **165 instructions ciblées sur 165 émises.** Les tests exécutent les méthodes de [Opcodes.pcode](Opcodes.pcode) et contrôlent les résultats. Les sections `.compiled` conservent les instructions du compilateur. Les références `@opcode` réutilisent l’indice d’une instruction de la méthode d’origine. Les références `@class` et `@method` retrouvent les indices des classes et des méthodes dans l’ABC produit par ASC. Le générateur ajoute deux constantes aux tables ABC pour exercer `pushuint` et `pushnamespace`. Les tests couvrent aussi les registres, les portées `with`, les deux formes de `default xml namespace` et la conservation de la pile au passage des marqueurs de débogage. Le rapport valide chaque instruction ciblée quand tous ses scénarios réussissent. Ce décompte ne mesure pas la fréquence d’exécution des instructions.

Les tests de clonage vérifient la classe de la copie, ses indicateurs de propagation, les références aux tampons et la réinitialisation des propriétés transitoires. Le parcours du catalogue distingue les classes absentes du lecteur et celles qui exigent des arguments supplémentaires. Les tests de rendu lisent les pixels après un défilement, un redimensionnement à neuf zones et des calculs Pixel Bender synchrones ou asynchrones.

Les deux exports partagent le moteur de rendu web. Les noyaux Pixel Bender testés utilisent le processeur. Le navigateur assure le lissage des caractères et les polices système peuvent produire des glyphes différents. Les tests des événements DRM ne demandent aucune licence et les tests vidéo ne supposent aucune surface matérielle StageVideo.

Pour activer Stage3D dans Flash Player intégré, utilise le mode `wmode=direct`. Le test **Textures et cibles** vérifie la lecture d’un pixel BGRA, une seconde passe sur une texture et un bloc DXT1. Le test **Filtre Pixel Bender** contrôle les quatre extensions et le décalage d’un échantillon. Le moteur WebGL traduit un sous-ensemble d’AGAL 1. Il lit les blocs DXT1 et DXT5 bruts des conteneurs ATF, avec décodage logiciel si S3TC est indisponible. Les variantes JPEG XR et LZMA, les cibles multiples et l’anticrénelage hors écran restent à couvrir. La mémoire GPU affichée est une estimation des ressources allouées.

Les mesures réseau distinguent les données en mémoire de celles du cache disque et les compteurs RTMP des flux locaux. Le débit utilise une fenêtre glissante d’une seconde. Les tailles des tampons par piste sont estimées par tranches de 100 ms. Le relais fiable ne fournit aucune mesure de pertes ou de temps aller-retour RTMFP. Les champs correspondants restent à zéro.

La timeline principale contient trois scènes et deux étiquettes du même nom. Les tests comparent les tableaux `Scene` et `FrameLabel`, les sauts relatifs à la scène, l’ordre des scripts d’image et le comportement d’un clip créé par ActionScript. Le sprite de démonstration conserve ses propres étiquettes et ses 120 images. [API MovieClip](https://airsdk.dev/reference/actionscript/3.0/flash/display/MovieClip.html) · [API FrameLabel](https://airsdk.dev/reference/actionscript/3.0/flash/display/FrameLabel.html)

Les nouveaux tests de la liste d’affichage vérifient la géométrie sous le pointeur, y compris les objets masqués, transparents et détachés. Ils vérifient aussi l’erreur 2006 et l’ordre des événements de retrait, la permutation des enfants de `Stage` et l’arrêt simultané de timelines imbriquées. Le test d’accessibilité des objets s’exécute dans un seul domaine. [API DisplayObjectContainer](https://airsdk.dev/reference/actionscript/3.0/flash/display/DisplayObjectContainer.html) · [API Stage](https://airsdk.dev/reference/actionscript/3.0/flash/display/Stage.html)

Les scénarios de scène vérifient les accesseurs hérités, les mutations interdites, la couleur de fond et le rectangle de plein écran. Le navigateur traite l’entrée en plein écran après un geste de l’utilisateur et garde le contrôle de sa sortie. Les dimensions de l’écran, le zoom et la zone du clavier virtuel dépendent de l’hôte. [API Stage](https://airsdk.dev/reference/actionscript/3.0/flash/display/Stage.html) · [API Fullscreen](https://developer.mozilla.org/en-US/docs/Web/API/Fullscreen_API)

Les scénarios de curseur vérifient les modes intégrés, l’enregistrement de trames BitmapData et les erreurs pour une taille ou un nom invalide. Un essai dans Edge vérifie la succession des images et le point chaud du curseur pendant un clic. Le navigateur choisit la cadence de mise à jour et l’aspect des curseurs système. [API Mouse](https://airsdk.dev/reference/actionscript/3.0/flash/ui/Mouse.html) · [API MouseCursorData](https://airsdk.dev/reference/actionscript/3.0/flash/ui/MouseCursorData.html)

Le banc vérifie aussi la découverte des capacités tactiles et le comportement initial d’un sprite détaché. Un essai avec le même SWF dans Flash Player et Edge compare le décalage de prise, les limites dans un parent mis à l’échelle et la cible du dépôt. Edge vérifie en plus le déplacement et le tap avec un écran tactile simulé. Le mode `touchPoint` utilise les événements de pointeur du navigateur. Les gestes natifs et `mapTouchToMouse`, propre à AIR, restent à porter. [API Sprite](https://airsdk.dev/reference/actionscript/3.0/flash/display/Sprite.html) · [API Multitouch](https://airsdk.dev/reference/actionscript/3.0/flash/ui/Multitouch.html)

Le banc vérifie l’inventaire des manettes, l’erreur d’indice, le clonage de `GameInputEvent` et la diffusion des événements. Dans Edge, les deux exports ont aussi été testés avec une manette simulée pour la connexion, les axes, les boutons, le retrait et le cache ordonné en `ByteArray`. Les identifiants et la fréquence de lecture dépendent de l’API Gamepad de l’hôte. Flash Player a validé le contrat sans manette physique connectée. [API GameInput](https://airsdk.dev/reference/actionscript/3.0/flash/ui/GameInput.html) · [API GameInputDevice](https://airsdk.dev/reference/actionscript/3.0/flash/ui/GameInputDevice.html)

Les scénarios d’accessibilité vérifient les objets de configuration, les valeurs par défaut de l’implémentation et les erreurs 2143 et 2144. Dans les deux exports, Edge expose les noms, descriptions, raccourcis et rôles dans son arbre d’accessibilité. Le test vérifie aussi le masquage d’un sous-arbre et la mise à jour des propriétés. Les notifications MSAA et la détection d’un lecteur d’écran dépendent du lecteur natif. Un placement `PlaceObject4` du SWF permet de comparer la lecture des métadonnées AMF3 et l’erreur 2004 sur une affectation `null`. [API AccessibilityProperties](https://airsdk.dev/reference/actionscript/3.0/flash/accessibility/AccessibilityProperties.html) · [API DisplayObject](https://airsdk.dev/reference/actionscript/3.0/flash/display/DisplayObject.html)

Le banc lit deux textes statiques depuis les balises `DefineText2`. Il compare les plages de sélection, la recherche, la matrice des glyphes, les coins et la détection du caractère avec Flash Player. Le rendu Web reconstruit les sauts de ligne à partir des positions des lignes du SWF. Le lecteur de référence a renvoyé une chaîne vide pour `getText` avec `includeLineEndings=true` sur ce fichier de test. [API StaticText](https://airsdk.dev/reference/actionscript/3.0/flash/text/StaticText.html) · [API TextSnapshot](https://airsdk.dev/reference/actionscript/3.0/flash/text/TextSnapshot.html)

Les scénarios de géométrie vérifient les opérations sur les lignes et colonnes d’une matrice, les points d’un rectangle et le rendu de matrices 2D assignées aux objets de la scène et de la timeline. Ils comparent aussi les limites en pixels et la composition des couleurs de deux objets imbriqués. [API Matrix](https://airsdk.dev/reference/actionscript/3.0/flash/geom/Matrix.html) · [API Transform](https://airsdk.dev/reference/actionscript/3.0/flash/geom/Transform.html)

Les scénarios de géométrie 3D comparent les axes de `Matrix3D.pointAt`, la rotation interpolée par `Utils3D.pointTowards` et les matrices relatives entre objets, parents et scène. Le test de liaison vérifie les pixels après mutation de la matrice et l’erreur levée lorsque deux objets tentent de la partager. [API Matrix3D](https://airsdk.dev/reference/actionscript/3.0/flash/geom/Matrix3D.html) · [API Utils3D](https://airsdk.dev/reference/actionscript/3.0/flash/geom/Utils3D.html) · [API Transform](https://airsdk.dev/reference/actionscript/3.0/flash/geom/Transform.html)

Les scénarios `SharedObject` vérifient les mutations, les portées locales et la taille des sauvegardes AMF0 et AMF3. Relancer la rubrique **Langage et données** après rechargement pour vérifier que `shared-persist` signale **Graphe relu**, avec ses références circulaires, sa date et ses octets intacts. Le script `node tests/web-shared-object.mjs <export>` teste aussi le codec. Passer en second argument le fichier natif `StudioLabPersistGraph.sol` pour en vérifier la lecture. [API SharedObject](https://airsdk.dev/reference/actionscript/3.0/flash/net/SharedObject.html)

Les scénarios `TextField` vérifient les indices de lignes et de paragraphes, la recomposition après redimensionnement, l’aller-retour entre un caractère et ses coordonnées locales, la sélection et les métriques du texte riche. Le navigateur mesure les glyphes avec les polices résolues par l’export. [API TextField](https://airsdk.dev/reference/actionscript/3.0/flash/text/TextField.html) · [API TextLineMetrics](https://airsdk.dev/reference/actionscript/3.0/flash/text/TextLineMetrics.html)

Les nouveaux tests d’édition couvrent les attributs mixtes, les remplacements avec héritage du format, le XML de texte riche et les limites de défilement. Les scénarios de focus comparent les options de tabulation, les événements remontés aux parents et les restrictions de `Stage`. Le rendu HTML dépend des métriques du navigateur. Les séries irrégulières de tabulations et le clavier virtuel sur appareil tactile restent à vérifier. [API TextFormat](https://airsdk.dev/reference/actionscript/3.0/flash/text/TextFormat.html) · [API InteractiveObject](https://airsdk.dev/reference/actionscript/3.0/flash/display/InteractiveObject.html)

Les scénarios `BitmapData` comparent les canaux et les suites d’octets, les rectangles de couleur, les seuils alpha et les pixels calculés par un noyau de convolution asymétrique. Ils vérifient aussi la fusion, le défilement, la collision de bitmaps et le remplissage de régions. [API BitmapData](https://airsdk.dev/reference/actionscript/3.0/flash/display/BitmapData.html) · [API ConvolutionFilter](https://airsdk.dev/reference/actionscript/3.0/flash/filters/ConvolutionFilter.html)

Les nouveaux tests `BitmapData` comparent les pixels et les graines renvoyées par `pixelDissolve`, y compris quand le rectangle est coupé. Ils vérifient aussi la qualité JPEG, la position d’écriture du `ByteArray` et le décodage d’un PNG rapide avec une transparence. Le mode PNG rapide du Web écrit des blocs sans compression. Le test accepte un écart de deux niveaux dans le rouge après la prémultiplication native. [API BitmapData](https://airsdk.dev/reference/actionscript/3.0/flash/display/BitmapData.html) · [API PNGEncoderOptions](https://airsdk.dev/reference/actionscript/3.0/flash/display/PNGEncoderOptions.html)

Les tests de polices interrogent les glyphes réellement présents dans les polices TrueType et CFF associées à des classes `Font`. La police CFF originale du benchmark fournit des avances de 600 unités à comparer dans Flash Text Engine. Le Web estime la disponibilité d’une police système en comparant ses métriques aux polices de repli du navigateur. [Font](https://airsdk.dev/reference/actionscript/3.0/flash/text/Font.html) · [FontDescription](https://airsdk.dev/reference/actionscript/3.0/flash/text/engine/FontDescription.html)

Les tests de justification vérifient le choix régional, le clonage, les espaces idéographiques de fin de ligne et les césures devant la ponctuation japonaise. Les variantes de compression propres à chaque style de justification restent à comparer. [EastAsianJustifier](https://airsdk.dev/reference/actionscript/3.0/flash/text/engine/EastAsianJustifier.html)

Le test de projection 3D compare les coordonnées d’un point dans la scène et son retour dans le plan local de sprites imbriqués. Le scénario vérifie aussi la rotation Z et le détachement des sprites. Il utilise la perspective par défaut de la scène. [DisplayObject](https://airsdk.dev/reference/actionscript/3.0/flash/display/DisplayObject.html)

Les scénarios de filtres dégradés vérifient les copies des propriétés, les couleurs des deux bords d’un biseau, les marges de `BitmapData.applyFilter` et le rendu des filtres d’une balise `PlaceObject3`. Le profil d’alpha d’une lueur floue est comparé aux valeurs mesurées dans Flash Player 32 avec une tolérance de 6 à 8 niveaux. [API GradientGlowFilter](https://airsdk.dev/reference/actionscript/3.0/flash/filters/GradientGlowFilter.html) · [API GradientBevelFilter](https://airsdk.dev/reference/actionscript/3.0/flash/filters/GradientBevelFilter.html)

Les scénarios `Graphics` lisent les pixels rendus pour vérifier les règles pair-impair et non-zéro, les courbes quadratiques et cubiques, les contours unis, les dégradés linéaires et radiaux et les motifs bitmap. Ils vérifient aussi qu’un dessin copié conserve son dégradé et reste indépendant de sa source. [API Graphics](https://airsdk.dev/reference/actionscript/3.0/flash/display/Graphics.html) · [API GraphicsPath](https://airsdk.dev/reference/actionscript/3.0/flash/display/GraphicsPath.html)

Les scénarios de maillage comparent les pixels de triangles indexés, leurs contours, les faces masquées, la diagonale entre deux faces texturées et la projection UVT. Ils vérifient les vecteurs invalides et l’utilisation de `GraphicsTrianglePath` avec `drawGraphicsData`. Le test de filtrage compare exactement les couleurs en dehors de la transition et applique une tolérance dans la zone interpolée. [API GraphicsTrianglePath](https://airsdk.dev/reference/actionscript/3.0/flash/display/GraphicsTrianglePath.html) · [API TriangleCulling](https://airsdk.dev/reference/actionscript/3.0/flash/display/TriangleCulling.html)

Les scénarios de `Graphics.readGraphicsData` redessinent un résultat extrait de tracés ActionScript et d’une timeline SWF. Flash Player 32 renvoie les données dans le repère local de l’objet interrogé et compose les transformations de ses descendants. Les tests comparent les coordonnées, l’ordre des styles, la visibilité, les matrices de remplissage et les pixels redessinés. Le moteur Web reprend les formes de timeline conservées au format vectoriel dans l’export. [API Graphics](https://airsdk.dev/reference/actionscript/3.0/flash/display/Graphics.html#readGraphicsData())

Les nouveaux scénarios d’événements vérifient les types, les données clonées, les coordonnées scène et locales, l’annulation et les cibles après redistribution. Le banc exerce aussi le signal RENDER, les erreurs asynchrones et les dimensions nominales de LoaderInfo pour un SWF et une image. Les signatures d’événements sont générées depuis le SDK avec [build-web-events.py](../../scripts/build-web-events.py). Les constructeurs de transport de données restent utilisables dans un export même quand le navigateur ne dispose pas d’une source native correspondante. [API EventDispatcher](https://airsdk.dev/reference/actionscript/3.0/flash/events/EventDispatcher.html) · [API LoaderInfo](https://airsdk.dev/reference/actionscript/3.0/flash/display/LoaderInfo.html)

Les scénarios de menus contextuels comparent les options par défaut, le clonage des entrées et les événements d’ouverture et de sélection. Dans le navigateur, le clic droit ouvre les entrées du film, la navigation fonctionne au clavier et les opérations sur le presse-papiers dépendent des autorisations du navigateur. Les commandes propres au lecteur, dont la sauvegarde du SWF d’origine, restent hors du menu HTML5. [API ContextMenu](https://airsdk.dev/reference/actionscript/3.0/flash/ui/ContextMenu.html) · [API ContextMenuEvent](https://airsdk.dev/reference/actionscript/3.0/flash/events/ContextMenuEvent.html)

Les scénarios du moteur de texte vérifient le verrouillage des formats, la composition de groupes, les indices des caractères, le placement des tabulations, la largeur justifiée et les pixels produits par `BitmapData.draw()`. Les nouveaux tests comparent les régions miroir de groupes et d’éléments sur plusieurs lignes, ainsi que l’origine de la ligne, les limites des mots et les effets d’une police de référence. Le navigateur fournit les métriques des polices. La mise en forme des écritures complexes, la justification est-asiatique et le suivi complet des événements de survol des régions restent à compléter. Les tests de `Matrix3D` vérifient des matrices affines avec les angles d’Euler, les représentations axe-angle et les quaternions. [API TextBlock](https://airsdk.dev/reference/actionscript/3.0/flash/text/engine/TextBlock.html) · [API TextLine](https://airsdk.dev/reference/actionscript/3.0/flash/text/engine/TextLine.html)

L’inspection des **4 827 entrées du catalogue Flash Player 32** vérifie leur présence dans les métadonnées du lecteur. Un membre est **inaccessible** lorsque sa définition ou les métadonnées de sa portée statique ou d’instance sont indisponibles. Sur le Web, la lecture des métadonnées audio et Stage3D fonctionne avant toute création de canal ou de contexte WebGL. Flash Player omet certaines méthodes E4X utilisables de ses métadonnées. Le test de navigation E4X exerce directement ces méthodes. [Référence de describeType](https://airsdk.dev/reference/actionscript/3.0/flash/utils/package.html#describeType())

Les scénarios d’internationalisation vérifient la casse turque, la collation, les chiffres arabes, les devises et une date UTC. Les conventions par défaut dépendent des données linguistiques de l’OS dans Flash Player et de celles de `Intl` dans le navigateur. Les assertions de format fixent les séparateurs et autres options qui affectent les résultats. [Référence de NumberFormatter](https://airsdk.dev/reference/actionscript/3.0/flash/globalization/NumberFormatter.html)

Les microbenchmarks numériques font un échauffement puis répètent leur bloc de calcul dans chacune des cinq mesures. Le rapport conserve la durée et le nombre de répétitions par mesure, ainsi que la médiane ramenée à un bloc. L’interface récupère la main entre les mesures. Le test d’affichage mesure 90 intervalles d’image en animant 120 clips et reporte la médiane et le P95. Comparer les résultats sur le même appareil, avec la même taille de fenêtre et un onglet au premier plan.

## Tester le réseau

Le test **Vidéo HTTP · Stage3D** relie un `NetStream` à une `VideoTexture`. Il vérifie les dimensions de la trame MP4 au premier événement de rendu. Le lecteur logiciel peut refuser les textures vidéo même lorsque la classe existe. Le test signale alors ce contexte séparément des textures classiques.

```powershell
python benchmarks/avm2/serve.py --rtmp --published artifacts/lab-published.flv
```

Le serveur écoute sur `127.0.0.1`. Il sert le SWF et les fixtures HTTP sur `8765`, l’écho binaire sur `8766` et XMLSocket sur `8767`. Ouvrir dans le lecteur `http://127.0.0.1:8765/FlashStudio-Lab.swf`, puis lancer la rubrique **Réseau**.

Le scénario NetStream lit une [vidéo de test MP4](probe.mp4) de deux secondes. Il vérifie la résolution et la durée annoncées, la recherche à 0,75 s, la stabilité de la position pendant la pause et la fin de lecture après reprise. L’export Web utilise les formats décodés par le navigateur. [Référence de NetStream](https://airsdk.dev/reference/actionscript/3.0/flash/net/NetStream.html)

Les scénarios de transport utilisent [un FLV Sorenson Spark et MP3](probe-legacy.flv) de 64 × 48. `appendBytes` reçoit un en-tête coupé sur deux blocs. Le scénario RTMP lit le même échantillon via une connexion RTMP ouverte par FFmpeg. Les deux vérifient les dimensions, les codecs et la lecture effective à l’aide du compteur d’images ou de la cadence affichée. Deux scénarios HTTP vérifient ce même couple de codecs et [Screen Video avec Nellymoser](probe-screen.flv).

Les appels AMF testent un en-tête obligatoire, un aller-retour de valeurs et une faute distante sur une passerelle HTTP locale. Le scénario de publication requiert une caméra et un microphone. Pour un test automatisé, les périphériques simulés d’Edge suffisent. Le fichier transmis au serveur RTMP peut être vérifié avec `ffprobe`.

Flash Studio reprend automatiquement les routes de [flashstudio-network.json](flashstudio-network.json) à l’export. Pour lancer la page exportée, le pont WebSocket et les services de test ensemble, utiliser la commande suivante et ouvrir l’adresse HTML affichée. `--port` change le port de la page HTML.

```powershell
python benchmarks/avm2/serve.py --export "chemin/vers/export" --rtmp --published artifacts/lab-published-web.flv --recorded artifacts/lab-recorded-web.flv
```

Le navigateur accède aux deux services TCP par le pont WebSocket. Quand le serveur de test ou le pont est indisponible, le scénario signale un résultat contextuel avec son diagnostic. [API WebSocket du navigateur](https://developer.mozilla.org/en-US/docs/Web/API/WebSocket/WebSocket)

`--rtmp` ouvre une session de lecture sur le port 19350 et `--published` reçoit une publication sur le port 19351 dans un nouveau fichier. Les deux options requièrent FFmpeg dans le `PATH`. Relancer le serveur avant de comparer un autre lecteur. Dans un projet, `rtmp` et `rtmpPublish` associent l’URL passée à `NetConnection.connect()` à une route de lecture ou de publication. Le relais `serve.py` reçoit la capture du navigateur et publie le flux AVC/AAC vers la destination configurée. Il convertit aussi les codecs FLV historiques reconnus par FFmpeg en AVC/AAC. [Protocoles FFmpeg](https://ffmpeg.org/ffmpeg-protocols.html#rtmp) · [Media Source Extensions](https://www.w3.org/TR/mse-byte-stream-format-isobmff/)

La publication de test demande le profil H.264 Main de niveau 3.1, une image clé toutes les 12 images, une taille de 160 × 120 et 12 images par seconde. Contrôle le flux enregistré avec `ffprobe -v error -show_entries stream=codec_name,profile,level,width,height,r_frame_rate -of compact artifacts/lab-published-web.flv`. Pour comparer les lecteurs, utilise des fichiers de sortie distincts.

`rtmpSessions` associe l’URL complète passée à `NetConnection.connect()` à un alias unique. Le pont ouvre une session RTMP ou RTMPS bidirectionnelle. Elle prend en charge les appels AMF0 et AMF3, les réponses, les erreurs, les callbacks côté client et la publication `live`, `record` ou `append`, y compris les messages de `NetStream.send()`. Le serveur RTMP doit autoriser les modes d’enregistrement demandés. Les passerelles HTTP AMF et les routes `rtmp` de lecture gardent leur fonctionnement. [Encodage AMF sur RTMP](https://zenomt.github.io/rtmp-errata-addenda/rtmp-errata-addenda.html) · [API NetStream](https://airsdk.dev/reference/actionscript/3.0/flash/net/NetStream.html)

Le service de test RTMP sur le port 19352 vérifie les appels et réponses AMF indépendamment du navigateur. Avec `--recorded`, il enregistre les modes `record` puis `append` dans le même FLV. Son journal JSON vérifie les deux modes, les pistes audio et vidéo, les messages AMF et la continuité des horodatages. Utiliser un nouveau nom de fichier à chaque exécution.

Le même service teste `SharedObject.getRemote()` en AMF0 et AMF3. Une seconde connexion demande au serveur de modifier et de supprimer un attribut, puis de modifier l’objet pendant le désabonnement. Le benchmark vérifie la réception de `SyncEvent`, l’acquittement d’une écriture, le rappel de `send()` et la reprise de l’état du serveur sur la seconde connexion. Les exports utilisent la route `rtmpSessions` de la connexion. La conservation côté serveur dépend de la configuration du serveur RTMP. [Spécification RTMP, §7.1.3](https://veovera.org/docs/legacy/rtmp-v1-0-spec.pdf#page=24) · [API SharedObject](https://airsdk.dev/reference/actionscript/3.0/flash/net/SharedObject.html)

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

Le script vérifie les résultats des deux exports, la cohérence des témoins numériques et la réussite des cas P-code. Il accepte les scénarios contextuels signalés par Flash Player, comme une machine qui ne peut pas ouvrir de contexte Stage3D. Le paramètre `--native` est facultatif. Ajoute `--published capture-js.flv --published capture-wasm.flv` pour faire vérifier par `ffprobe` la résolution, la cadence, le profil vidéo et la présence de la piste AAC des deux publications. Comparer les temps d’exécution séparément avec les mesures brutes des rapports.

Pour actualiser les quatre graphiques des README et la [référence HTML5](../../docs/html5/README.md), exporter aussi l’inventaire WebAssembly depuis **Couverture**. Le script contrôle sa cohérence avec les rapports et enregistre l’empreinte du SWF dans `docs/avm2-snapshot.json`. Le paramètre facultatif `--require-parity` bloque la publication si Flash Player annonce un membre du groupe choisi qui manque sur le Web. Le contrôle compare les noms qualifiés en conservant les doublons. Les entrées absentes des trois lecteurs restent visibles dans les graphiques.

```powershell
python benchmarks/avm2/publish_snapshot.py javascript.json webassembly.json flash-player.json inventory-wasm.json --measured-on AAAA-MM-JJ --require-parity display --require-parity gpu --require-parity runtime --require-parity network
```
