<h1 align="center">
  <img src="docs/media/nova.svg" width="100%" alt="SWF Nova pour Windows 11. Le robot vous salue.">
</h1>

**Fais tourner tes SWF dans le navigateur.** SWF Nova convertit les animations et les scripts ActionScript 2 et 3 en projets HTML5 interactifs. Tu peux aussi créer, décompiler et modifier tes SWF sous Windows.
<p align="center">
  <a href="https://github.com/GregVido/SWF-Nova/releases/latest"><strong>↓ Télécharger pour Windows</strong></a>　·
  <a href="README.md">English</a>　·
  <a href="https://swf-nova.gregvido.com/#demos">Démos en ligne</a>　·
  <a href="docs/html5/README.md">Référence HTML5 (EN)</a>　·
  <a href="#performance">Performances</a>　·
  <a href="#avm1">AVM1 Lab</a>　·
  <a href="#lab">AVM2 Lab</a>　·
  <a href="#access">Droits et mises à jour</a>　·
  <a href="#build">Compilation et CLI</a>
</p>

---

<p align="center"><a href="#export">01　Export HTML5</a>　　 <a href="#scripts">02　Scripts</a>　　 <a href="#editing">03　Édition</a></p>

<details>
<summary><b>Découvrir la visite guidée</b> · Nouveauté de la version 1.3.0</summary>

Choisis **Visite guidée** sur l’accueil ou dans **Paramètres**. Le robot te montre la bibliothèque, la scène, les scripts, la recherche et l’export avec deux SWF intégrés. Utilise **←** et **→** pour changer d’étape, ou **Échap** pour revenir à ton travail.

![Le robot montre le bouton Scène dans la visite guidée de SWF Nova](docs/media/studio-guide-fr.png)

[▶ Voir la visite guidée · MP4](website/public/tour-fr.mp4)

</details>

<a id="export"></a>

## 01　Du dossier de SWF au site interactif

Ouvre un SWF ou sélectionne tout un dossier. **Exporter → HTML5** crée une page par film en conservant les chemins. Par exemple, `levels/forest.swf` devient `levels/forest.html`. Le visiteur ouvre le jeu sans installer Flash Player.

[![Export WebAssembly, sélection du dossier Web, progression de la compilation et ouverture du Lab.](docs/media/studio-html5-loop-fr.gif)](docs/media/studio-backend-fr.jpg)

[▶ Voir la vidéo · MP4](website/public/studio-html5-loop-fr.mp4)

| WebAssembly | JavaScript |
| --- | --- |
| Un fichier `.wasm` par film regroupe les données et le code du film. Les calculs numériques compatibles et les filtres bitmap profitent de WASM. | Les scripts convertis restent dans des fichiers JS que tu peux examiner dans les outils du navigateur. |

Les deux modes utilisent JavaScript pour les interactions avec le navigateur. Ils partagent le rendu, le son, les entrées et le réseau. Les actions AS3 du **clic droit** fonctionnent aussi. Essaie [le compteur interactif](examples/web/MenuActions.swf) et son [code source](examples/web/MenuActions.as).

**Essaie l’export**　[Jouer à Orbit Hop](https://swf-nova.gregvido.com/?demo=OrbitHop&lang=fr)　·　[Explorer Prism](https://swf-nova.gregvido.com/?demo=Prism&lang=fr)　·　[Tester ton propre SWF](examples/web/README.md)

**ActionScript 2** · Les deux exports reproduisent les résultats de Flash Player sur les [258 scénarios de l’AVM1 Lab](#avm1).

**ActionScript 3** · Les deux exports réussissent les [279 scénarios de l’AVM2 Lab](#lab). Le [guide HTML5 en anglais](docs/html5/README.md) compare les [595 types](docs/html5/README.md#class-and-interface-index) du SDK à Flash Player et détaille les [4 827 membres](docs/html5/members.md) et les [192 formats de bytecode](docs/html5/opcodes.md).

Pour tester en local, lance `py -3 serve.py` dans le dossier généré. Conserve les ressources et le dossier `__flashstudio/` au déploiement. Les projets connectés ont toujours besoin de leur serveur.

<a id="scripts"></a>

## 02　Du SWF au code source

Ouvre [SWFNova-Lab.swf](benchmarks/avm2/SWFNova-Lab.swf) et choisis **Scripts → studio.lab → Lab**. Dans `animateRobot`, repère le sinus qui fait flotter le robot. Passe à **Instructions** pour retrouver l’appel `callproperty` correspondant.

[![Dans la classe Lab, la démo suit Math.sin depuis le code ActionScript jusqu’à son instruction callproperty en P-code.](docs/media/studio-code-loop-fr.gif)](docs/media/studio-scripts-fr.jpg)

[▶ Voir la vidéo · MP4](website/public/studio-code-loop-fr.mp4)

**Dans l’éditeur**　[ActionScript](docs/media/studio-scripts-fr.jpg)　·　[P-code](docs/media/studio-pcode-fr.jpg)　·　[Code original du robot](benchmarks/avm2/Mascot.as)

**Recherche entre onglets** · Utilise `Ctrl+Maj+F` pour chercher un texte ou un identifiant AS2 ou AS3 dans le SWF actif ou tous les fichiers ouverts. Les résultats s’affichent par lots, sans plafond. Double-clique sur un résultat pour accéder à sa ligne.

**Suivre un symbole AS3** · Dans l’aperçu du script, fais un clic droit sur un nom ou appuie sur `Maj+F12`. SWF Nova distingue les variables locales, les paramètres et les membres homonymes grâce aux déclarations, aux types et à la portée. Choisis **Renommer** (`F2`) pour prévisualiser et appliquer le changement dans tout le SWF actif. Tu gardes la main sur l’enregistrement. Vérifie séparément les accès dynamiques et les chaînes de texte. En AS2 et en P-code, la recherche se fait par identifiant.

<a id="editing"></a>

## 03　Image par image

Ouvre [Studio-Robot.swf](benchmarks/avm2/Studio-Robot.swf) et parcours les 60 images du clip `docs.StudioRobot`. Sélectionne un œil, ouvre la **forme nº 44** et déplace une poignée de Bézier. Les deux yeux partagent cette forme et changent ensemble.

[![La tête de lecture suit le robot. L’éditeur de formes ouvre un œil du robot et une poignée de Bézier modifie son contour.](docs/media/studio-edit-loop-fr.gif)](docs/media/studio-timeline-fr.jpg)

[▶ Voir la vidéo · MP4](website/public/studio-edit-loop-fr.mp4)

**Dans l’éditeur**　[Clip](docs/media/studio-sprite-fr.jpg)　·　[Timeline](docs/media/studio-timeline-fr.jpg)　·　[Forme](docs/media/studio-shape-fr.jpg)

Dans **Éditer la scène** ou **Éditer la timeline**, fais glisser la tête de lecture sur la règle. Ouvre un tag `ShowFrame` pour accéder directement à son image.

Double-clique sur un **MovieClip** ou sélectionne-le et appuie sur **E** pour modifier son contenu sur la scène. Le décor reste visible en transparence. Clique sur un niveau du fil d’Ariane pour y revenir ou appuie sur **Échap** pour remonter d’un niveau après avoir quitté l’outil actif. Chaque timeline garde son historique. **Appliquer au SWF** regroupe les modifications de tous les niveaux. Modifier le contenu du clip affecte toutes ses occurrences. Pour déplacer une seule occurrence, transforme-la dans la timeline parente.

| Sur la scène | Commandes |
| --- | --- |
| Sélection | Trace un rectangle ou utilise **Maj+clic** sur la scène ou dans la liste des instances. **Ctrl+A** sélectionne les objets disponibles sur l’image. |
| Groupes | **Ctrl+G** groupe la sélection sur l’image active. Clique sur un membre pour déplacer ou transformer le groupe. **Ctrl+Maj+G** défait un niveau de groupement. SWF Nova conserve les groupes localement, sans changer les chemins ActionScript. |
| Convertir en symbole | Appuie sur **F8**, donne un nom et choisis l’un des neuf points d’origine. Un **MovieClip** conserve les noms des enfants. Un **bouton** démarre avec quatre états modifiables. Retrouve le symbole dans **Ajouter une ressource**. |
| Modifier plusieurs images | Active **Multi-image** et règle les bornes, ou sélectionne d’abord des cellules avec **Ctrl** et **Maj**. Déplace la sélection sur la scène ou ouvre **Transformer…** pour décaler, redimensionner et tourner chaque pose. Les cellules vides et les calques masqués ou verrouillés sont ignorés. **Ctrl+Z** annule le lot. |
| Dupliquer un symbole | Sélectionne une instance puis appuie sur **Ctrl+D**. Nomme la copie et choisis de l’utiliser immédiatement ou de la garder en bibliothèque. Tu peux aussi partir de **Ajouter une ressource → Dupliquer le symbole**. Les ressources imbriquées restent partagées et les liaisons de classe restent sur l’original. |
| Remplacer une occurrence | **Ctrl+Alt+R** ouvre la bibliothèque. Choisis un symbole pour l’image active ou la plage multi-image. La position, la rotation, l’échelle, l’inclinaison, le nom d’instance et les effets sont conservés. Si le dessin se décale, vérifie le point d’origine du nouveau symbole. |
| Modifier l’apparence | Sélectionne une occurrence et ouvre **Propriétés → Effets et fusion**. Règle l’opacité, la teinte, la luminosité ou chaque canal RVBA. Combine et réorganise huit types de filtres et choisis parmi 14 modes de fusion. Les filtres et la fusion nécessitent un SWF de version 8 ou supérieure. |
| Animer les effets | Active **Animer jusqu’à une image**, règle l’apparence finale et déplace le curseur d’aperçu. Les couleurs et les filtres suivent la courbe d’accélération. **Bascule (%)** fixe le moment où le mode de fusion change. Pour suivre un mouvement existant, coche **Interpoler les effets des deux poses** dans l’éditeur de mouvement. |
| Rouvrir une interpolation | Le SWF conserve les images calculées. SWF Nova garde les courbes de mouvement et d’effets dans les réglages locaux du fichier. Rouvre la première clé sur le même PC pour ajuster une plage qui correspond encore aux images. Les interpolations de forme deviennent un symbole de morphing. L’aperçu de certains modes de fusion, notamment la soustraction, reste approximatif. |
| Répartir sur des calques | **Ctrl+Maj+D** place chaque objet sélectionné sur son propre calque nommé. Les images voisines conservent leurs objets. **Ctrl+Z** annule toute la répartition. |
| Transformation libre | **Q** affiche les poignées. Tire un coin pour redimensionner ou le cercle supérieur pour tourner. **Maj** conserve les proportions ou règle l’angle par pas de 15°. Déplace le pivot central et maintiens **Alt** pour redimensionner autour de lui. **Ctrl** sur une poignée latérale incline la sélection. |
| Alignement | **S** active les repères magnétiques sur les bords et les centres. Les six commandes de **Propriétés** alignent les objets entre eux. |
| Repères fixes | Ouvre la flèche à côté de **Repères** pour placer une ligne à une coordonnée en pixels. Fais-la glisser pour l’ajuster ou double-clique pour la retirer. Ces repères restent dans les réglages locaux de la timeline. |

Ces commandes sont aussi dans **Objets** et au clic droit sur une instance. **F8** convertit l’image active et place le symbole au niveau de l’objet sélectionné le plus en avant. Si un script accède à un enfant, vérifie son chemin après la conversion.

**Ctrl+B** affiche ou masque la barre latérale. **Ctrl+Entrée** ouvre la scène ou la ressource modifiable sélectionnée. Fais glisser les séparateurs pour redimensionner la bibliothèque, la timeline de l’aperçu, les calques ou les propriétés. Double-clique sur un séparateur pour rétablir sa position par défaut.

Dans **Disposition des panneaux**, détache la bibliothèque, les tags, les membres ou la timeline de l’aperçu pour les installer sur un autre écran. Ferme la fenêtre pour rattacher le panneau. Dans l’éditeur de timeline, fais glisser la poignée à six points pour faire flotter un panneau dans l’espace de travail. Dépose-le sur un bord en surbrillance pour l’ancrer. Le bouton de réinitialisation en haut rétablit la disposition initiale.

| Touche | Dans l’éditeur de formes |
| --- | --- |
| **C** · Lasso | Entoure les sommets des formes à sélectionner. Maintiens **Maj** pour ajouter ou **Alt** pour retirer. |
| **V** · Formes | Sélectionne plusieurs surfaces avec **Maj + clic**. **Fusionner** reprend le style du fond, **Soustraire** y creuse les formes du dessus et **Intersection** garde la zone commune. **Découper** sélectionne le morceau détaché pour le déplacer (DefineShape 2 et suivants). |
| **E** · Gomme vectorielle | Règle le diamètre et gomme tout, les remplissages ou les traits. **Sélection seule** protège les autres éléments. Maintiens **Maj** au départ pour gommer en ligne droite, **Échap** pour annuler le geste ou **Alt + clic** pour supprimer un élément entier. Les traits entamés deviennent des contours remplis dans le SWF. |
| **X** · Couteau | Traverse la forme à main levée ou referme une boucle pour détacher une pièce sans créer d’espace. Maintiens **Maj** au départ pour une coupe droite. **Sélection seule** limite la coupe aux éléments choisis. Appuie sur **V** pour déplacer le morceau. Disponible à partir de DefineShape 2. |
| **M** · Dessin fusion | Avec un outil de dessin, active **Dessin fusion** pour unir les surfaces de même style et découper les couleurs recouvertes. Le pinceau dépose du remplissage. Un trait traversant sépare les surfaces et reste modifiable. Désactive ce mode pour dessiner des objets indépendants, comme au démarrage. |
| **A** · Sommets | Sélectionne plusieurs sommets avec **Maj + clic**, puis déplace-les à la souris ou avec les flèches. Règle le rayon et clique sur **Arrondir** aux jonctions droites de même style. **Redresser** aplatit les courbes. **Suppr** retire un sommet compatible. |
| **Q** · Transformation | Déplace le pivot rond avant de tourner. Maintiens **Maj** pour tourner par pas de 15° ou **Ctrl** en faisant glisser une poignée latérale pour incliner. |

| Action | Dans la timeline |
| --- | --- |
| Ajouter un calque | Clique sur **＋ Calque**, puis place une ressource. Le SWF conserve les calques occupés, chacun à sa propre profondeur. Supprimer le calque laisse les ressources en bibliothèque. |
| Organiser les calques | Fais glisser le nom d’un calque ou utilise les flèches. L’œil le masque et le cadenas le protège des modifications pendant la session d’édition. Le déplacement respecte les groupes de masquage. |
| Grouper des calques | Clique sur **Dossier de calques**, donne-lui un nom et choisis le dernier calque. Depuis l’en-tête du dossier, tu peux replier, masquer ou verrouiller tout le groupe. |
| Masquer une plage | Sélectionne un calque de forme, clique sur **Calque de masque**, puis choisis le dernier calque à révéler à travers la forme. SWF Nova enregistre un masque natif dans le SWF. |
| Tracer une trajectoire | Ouvre **Guide de mouvement** pour tracer une courbe de Bézier. Ajoute des points intermédiaires, déplace les poignées ou maintiens **Maj** pour aligner les tangentes. Applique le tracé avec **Interpolation**. |
| Éditer les courbes | Ouvre **Interpolation → Courbes de mouvement**. Règle **Ensemble**, puis donne un rythme différent à la position, à la rotation, à l’échelle, à l’inclinaison ou à la forme. Déplie les axes X et Y pour les dissocier. Le pointillé turquoise indique le trajet obtenu quand les axes évoluent différemment. |
| Réutiliser un mouvement | Dans **Interpolation → Préréglages**, donne un nom au mouvement et clique sur **Enregistrer**. La bibliothèque reste sur ce PC. Sur une autre occurrence, ouvre **Préréglages** et clique sur **Charger le mouvement**. Le trajet part de sa position. Vérifie l’aperçu, ajuste la durée ou désactive les effets de fin, puis clique sur **Créer l’interpolation**. |
| Partager ses mouvements | Utilise **Exporter…** pour le préréglage sélectionné ou **Tout exporter…** pour la bibliothèque. **Importer…** accepte plusieurs fichiers SWF Nova `.motion.json`. Les copies identiques sont ignorées et les mouvements différents de même nom sont numérotés. Un fichier invalide annule tout l’import. |
| Décaler plusieurs occurrences | Sélectionne les occurrences avec **Ctrl+clic** sur la scène ou dans la liste. Choisis **Mouvement en série** ou **Interpolation**, puis le préréglage, l’ordre, la durée et le décalage. Depuis l’image **2**, un décalage de **3** lance trois objets aux images **2, 5 et 8**. Avec **0**, ils démarrent ensemble. Vérifie les barres avant d’appliquer. **Ctrl+Z** annule toute la série. |
| Inverser ou répéter | Ouvre **Séquence de mouvement** dans les propriétés ou **Enchaîner, inverser ou répéter…** dans une interpolation. **Boucle** redémarre chaque passage. **Aller-retour** partage l’image du demi-tour. Deux cycles d’un trajet de 5 images prennent donc 17 images. **Inverser la séquence** lit les poses, les courbes et les effets à rebours. Le nombre de cycles est fini et les images sont enregistrées dans le SWF. |
| Enchaîner des préréglages | Dans **Séquence de mouvement**, utilise **+** à côté d’un préréglage pour l’ajouter à la fin. Sélectionne une étape pour régler sa durée et ses effets, la remplacer, la dupliquer ou la déplacer avec **↑ ↓**. L’étape suivante reprend la pose finale. Deux étapes de 5 images partagent une clé et durent 9 images. **Inverser la séquence** démarre à la dernière pose. Tu peux aussi décaler la même séquence sur plusieurs occurrences. |
| Répéter une étape | Avec plusieurs étapes, sélectionne une ligne et règle **Lecture de l’étape**, **Cycles** et **Inverser l’étape** indépendamment. Pour deux allers-retours au milieu du trajet, choisis **Aller-retour** et **2** cycles sur l’étape centrale. **Lecture de la séquence** agit ensuite sur l’ensemble. Les plages indiquent le premier passage. |
| Marquer une pause | Règle **Pause après (images)** sur une étape. À 24 i/s, 12 images maintiennent sa dernière pose une demi-seconde après ses cycles. Sur la dernière étape, cette pause retarde aussi la prochaine boucle. À zéro, les mouvements s’enchaînent directement. |
| Enregistrer une séquence complète | Choisis **Enregistrer la séquence…** et donne-lui un nom. Dans **Mes séquences**, tu peux la charger, la renommer, la remplacer ou la supprimer. Chaque séquence conserve ses mouvements, effets, durées, pauses, ordre et décalage. Charge-la sur une autre sélection, puis prévisualise et applique. L’autorisation de remplacer des clés reste décochée au chargement. |
| Partager des séquences | **Exporter la séquence…** crée un fichier autonome `.sequence.json` à partir du montage en cours. Dans **Mes séquences**, exporte un élément ou toute la bibliothèque. **Importer une séquence…** accepte plusieurs fichiers. Clique sur **Charger la séquence** pour la vérifier avant de l’appliquer. Les doublons sont ignorés, les noms en conflit reçoivent un suffixe et un fichier invalide annule tout le lot. Les mouvements isolés gardent le format `.motion.json`. |
| Modifier la piste Mouvements | Fais glisser un bloc orange pour réordonner les étapes ou une pause verte vers une autre jonction. Tire la poignée pour ajuster la durée, utilise Maj + glisser pour décaler la séquence ou double-clique pour les réglages précis. Raccourcir maintient la pose finale. Modifier une clé individuellement dissocie la séquence. Annuler la rétablit. |
| Copier des mouvements entre calques | Clique sur un mouvement ou sa pause. Ctrl+clic ajoute ou retire une étape, Maj+clic sélectionne une plage. Fais **Ctrl+C**, choisis une image sur un autre calque puis fais **Ctrl+V**. Un symbole existant conserve sa pose de départ. Un calque vide reçoit une nouvelle occurrence du symbole source. Les courbes, les pauses et la lecture restent modifiables. |
| Glisser entre calques | Déplace un ou plusieurs blocs orange vers la ligne du calque cible. La zone colorée indique la plage de dépôt. **Ctrl** copie, **Échap** annule. Les pauses suivent leurs mouvements. Si tu déplaces toute la séquence, le symbole source retrouve sa pose initiale. **Ctrl+Z** annule les deux modifications ensemble. |
| Prévisualiser la séquence | Choisis **Aperçu**, puis **▶** ou déplace la tête de lecture. La trajectoire surlignée suit l’étape en cours à la cadence du SWF. En série, l’aperçu montre la première occurrence dans l’ordre de départ. Clique sur **Préréglages** pour revenir à la liste. |
| Suivre un tracé | Active **Orienter selon la trajectoire**. L’axe X positif de l’occurrence suit le déplacement, même avec des courbes X et Y distinctes. Ajuste le **Décalage (°)** si le dessin pointe dans une autre direction. Modifie le tracé avec **P** pour recalculer les angles. Le SWF conserve les poses obtenues. |
| Ajuster une courbe | Déplace les poignées ou saisis **Temps %** et **Valeur %**. **+ Point** divise un segment sans changer son tracé. Double-clique pour placer un point sur le graphique. Utilise **Copier** et **Coller** entre propriétés ou **Hériter** pour reprendre le rythme parent. |
| Animer la couleur et les filtres | Choisis **Effets de fin…** pour régler la dernière pose. Déplie un canal de couleur pour séparer son multiplicateur et son décalage, ou un filtre pour régler son rayon, son intensité ou son angle. Utilise le curseur pour comparer l’aperçu aux courbes superposées. Tu peux aussi ouvrir **Courbes de mouvement** depuis une interpolation d’effets seuls. |
| Modifier le tracé sur la scène | Sélectionne une instance puis appuie sur **P**. Déplace un point ou une poignée, maintiens **Maj** pour aligner les tangentes. Double-clique sur le tracé pour ajouter un point, **Suppr** retire le point intermédiaire sélectionné. Une interpolation liée suit le tracé. Pour un nouveau guide, choisis **Interpolation** pour créer le mouvement. |
| Déplacer des clés | **F6** crée une clé. **Ctrl+clic** ajoute ou retire une cellule. **Maj+clic** sélectionne une plage sur plusieurs calques. Fais glisser une clé du groupe ou utilise **Ctrl+← / →** pour décaler la sélection d’une image. **Ctrl+Z** annule tout le déplacement. |
| Copier des images | Utilise **Ctrl+C**, choisis la cellule de destination en haut à gauche, puis **Ctrl+V**. Les intervalles entre les cellules sélectionnées restent intacts. Ça fonctionne aussi entre les états d’un bouton. |
| Comparer les poses | Active **Pelure d’oignon** et choisis une à trois images de chaque côté. En pause, les poses précédentes apparaissent en bleu et les suivantes en orange. |
| Interpoler une forme | Sélectionne une forme vectorielle, clique sur **Forme**, puis choisis une deuxième forme aux contours et styles compatibles. Vérifie l’aperçu à mi-parcours, règle l’image finale et le rythme, puis applique l’interpolation native au SWF. |
| Animer une instance | Choisis **Interpolation**, puis règle l’image finale, la position, la rotation, la taille et le rythme. Le SWF enregistre le mouvement image par image. **Ctrl+Z** annule toute l’interpolation. |
| Modifier un bouton | Sélectionne **Repos**, **Survol**, **Pressé** ou **Zone active** pour ajuster ses instances. Après **Appliquer au SWF**, réactive **Interactif** dans l’aperçu pour le tester à la souris. |

Les dossiers et les guides enregistrés restent sur ce PC, associés au chemin du fichier et au symbole. Le SWF conserve le masque et l’animation obtenue. Les tracés des guides restent invisibles à la lecture.

<details>
<summary><strong>Ressources, formats et raccourcis</strong></summary>

| Usage | Outils |
| --- | --- |
| Inspecter | [Grille de glyphes](docs/media/font-preview-fr.jpg), [aperçu hexadécimal et texte](docs/media/binary-preview-fr.jpg), images, sons et liaisons |
| Créer et éditer | Scène et cadence du SWF, formes, remplacement de ressources, timelines et scripts liés |
| Extraire | SVG, PNG, GIF, APNG, SVG animé, tags bruts et export du projet |
| Continuer dans Adobe Animate | [FLA modifiable, bibliothèque et sources ActionScript](#animate) |
| Naviguer | `Ctrl+O` ouvrir, `Ctrl+Maj+O` ouvrir un dossier, `Ctrl+Maj+F` rechercher dans les SWF ouverts, `F1` tous les raccourcis |

La langue et le thème se règlent dans **Paramètres**. Pour un projet HTML5 connecté, garde `flashstudio-network.json` dans le dossier source. Le guide exporté et `export-html5.log` détaillent la configuration et les points de portage.

Dans **Compilations HTML5**, sélectionne un film WASM pour voir ses **adaptations web**. Par exemple, `Socket` et `XMLSocket` utilisent WebSocket. Configure la route dans `__flashstudio/network.json`. Le journal distingue ces avertissements des conversions incomplètes. Une adaptation seule laisse le code de sortie du CLI à zéro.

</details>

<a id="animate"></a>

## Exporter un projet Adobe Animate modifiable

Ouvre un SWF dont tu es propriétaire et choisis **Exporter → Exporter pour Adobe Animate (.fla)…**. Sélectionne un dossier de destination. Dans le nouveau dossier `-fla`, ouvre le `.fla` en laissant les fichiers `.as` dans leurs sous-dossiers de packages. Choisis ensuite **Fichier → Publier** dans Animate. Consulte `export-fla.log` s’il est présent.

| Données du SWF | Ce que tu peux modifier |
| --- | --- |
| Affichage | Scènes, calques par profondeur, masques, étiquettes, images clés, noms et transformations des instances |
| Graphismes | Tracés vectoriels, dégradés, textures bitmap, clips, quatre états des boutons, filtres et modes de fusion courants |
| Texte et audio | Champs de saisie et textes dynamiques, contours des glyphes statiques, polices liées avec leur jeu de caractères, déclenchements de sons et pistes PCM ou MP3 |
| Vidéos incorporées | Vidéos en bibliothèque, position et durée sur la timeline. Les images compressées restent dans le FLA sans réencodage |
| Métadonnées | XMP du document et propriétés persistantes des instances pour les chaînes, entiers et nombres décimaux AMF3 |
| ActionScript | Classe du document AS3, liaisons et fichiers sources reconstruits. Les actions d’image AS1/2 restent sur la timeline et les autres scripts anciens sont enregistrés séparément |

Pour un SWF AS3 obfusqué, SWF Nova travaille sur une copie. Il simplifie les branchements et les expressions de chaînes qu’il reconnaît, puis harmonise les noms entre les sources et la bibliothèque. Le profil de publication autorise les conversions implicites. Vérifie le code reconstruit et les avertissements du compilateur d’Animate.

La compilation du SWF fait perdre des informations d’édition. Les noms de calques sont générés, les formes interpolées reprennent les états utilisés et les textes statiques deviennent des tracés. Animate utilise les polices installées pour publier les textes dynamiques et les symboles de police. Vérifie les filtres qui mélangent les canaux de couleur. La publication AS1/2 nécessite un ancien outil compatible.

**Limites de la republication.** Lors du test, Animate 2023 a gardé le XMP dans le FLA et l’a omis dans le SWF republié. Les tests vérifient les paquets Sorenson H.263 et Screen Video. Animate peut réinitialiser le lissage. La republication des vidéos VP6 avec et sans transparence reste à vérifier. Les dossiers `metadata/` et `video/` à côté du FLA conservent les données brutes que le projet ne peut pas représenter.

Sous Windows, lance `python tests/fla.py <FlashTool.exe> --animate "<chemin vers Animate.exe>"` pour republier les projets de test, vérifier les paquets vidéo et les propriétés des instances, puis comparer les rendus, dont les 60 images du clip du robot. Sans `--animate`, le test vérifie les archives seules.

## Joue avec les exports WebAssembly

| [Jouer à Orbit Hop](https://swf-nova.gregvido.com/?demo=OrbitHop&lang=fr) | [Explorer Prism](https://swf-nova.gregvido.com/?demo=Prism&lang=fr) |
| --- | --- |
| [![Le robot et trois cristaux au-dessus de plateformes flottantes.](docs/media/OrbitHop-fr.png)](https://swf-nova.gregvido.com/?demo=OrbitHop&lang=fr) | [![Courbes lumineuses de Prism sur fond bleu nuit.](docs/media/Prism.png)](https://swf-nova.gregvido.com/?demo=Prism&lang=fr) |
| Récupère neuf cristaux en trois niveaux. Maintiens **Espace** pour planer, utilise **← →** pour avancer et **R** pour recommencer. Chaque cristal déclenche un carillon. | Déplace le pointeur pour sculpter les courbes. Clique ou touche la scène pour changer de palette et jouer un accord. |
| [SWF](examples/web/OrbitHop.swf) · [ActionScript](examples/web/OrbitHop.as) | [SWF](examples/web/Prism.swf) · [ActionScript](examples/web/Prism.as) |

Dans les deux démos, utilise **M** ou le bouton de son pour couper et réactiver les effets.

Les deux démos partent d’un SWF compilé en ActionScript 3. [Reproduire la conversion avec FlashTool](examples/web/README.md).

<a id="performance"></a>

## Flash Player, WebAssembly et JavaScript à l’essai

**Cinq SWF, 45 lancements par version.** Sur le même PC, le calcul de gravité passe de **173 à 27 ms** en JavaScript. Le bruit de Perlin passe de **86 à 19 ms** en JavaScript et de **11 à 10 ms** en WebAssembly.

[![Le calcul de gravité prend 29 ms dans Flash Player, 13 ms en WebAssembly et 27 ms en JavaScript. Les trois moteurs délivrent environ 60 événements par seconde avec 3 072 sprites.](docs/media/performance-fr.svg)](benchmarks/performance/README.md)

<details>
<summary>Comparer les deux versions des exports JS et WASM</summary>

![Avant et après, temps des calculs, du rendu et des allocations, intervalle entre images et pic de mémoire privée](docs/media/changes-fr.svg)

Sur ces [quatre scènes AS3](benchmarks/rendering), JS et WASM produisent les mêmes pixels. Le graphique mesure l’écart moyen absolu par canal RVB avec Flash Player 32, avant et après correction. Plus on se rapproche de zéro, plus le rendu est fidèle.

![Flash Player 32 · RGB MAE](docs/media/rendering.svg)

Le parcours des 4 827 entrées du catalogue passe de 67,2 à **54,4 ms** en JS et de 67,5 à **52,8 ms** en WASM.

Les pics de mémoire privée restent proches sur le test de 128 Mio de données. Le traitement des bitmaps passe de 41 à 44 ms en JS et de 42 à 43 ms en WASM. La cadence mesure les événements ActionScript.

</details>

[Protocole et SWF à télécharger (EN)](benchmarks/performance/README.md) · [Données avant](benchmarks/performance/before.json) · [Données après](benchmarks/performance/results.json)

<a id="avm1"></a>

## AVM1 Lab

**Essaie le même SWF ActionScript 2 dans les deux modes d’export.** Le Lab dessine sa propre interface, anime le robot et réagit à la souris et au clavier.

Appuie sur **1** pour les tests, **2** pour le catalogue des API, **3** pour le bytecode ou **4** pour les écarts. Utilise **← →** pour changer de page.

[▶ Lancer WebAssembly](https://swf-nova.gregvido.com/?demo=LegacyWasm&lang=fr)　·　[▶ Lancer JavaScript](https://swf-nova.gregvido.com/?demo=LegacyJS&lang=fr)　·　[Télécharger AvmLab.swf](https://swf-nova.gregvido.com/AvmLab.swf)

[![258 scénarios, 532 contrôles multiversions, 102 instructions émises. Les 861 entrées concordent en type ou en présence, dont 13 avec des fonctionnalités web facultatives. 14 tests web réussis.](docs/media/avm1-coverage-fr.svg)](benchmarks/avm1/results.json)

<details>
<summary><strong>Voir le banc d’essai et comprendre les résultats</strong></summary>

[![AVM1 Lab compare chaque résultat observé à la valeur de référence de Flash Player.](website/public/avm1-lab.png)](https://swf-nova.gregvido.com/?demo=LegacyWasm&lang=fr)

- **Comportement.** Les deux exports reproduisent les résultats de Flash Player pour les **258 scénarios**, dont le dessin, le texte, les menus, les fonctions de rappel et les connexions multimédias locales. Le SWF contient les **102** codes d’instruction du [référentiel](benchmarks/avm1/opcodes.json).
- **Catalogue.** Les types de 831 membres concordent au démarrage. Les **532 contrôles** en SWF 8, 9, 10 et 16 confirment 28 lectures supplémentaires et la présence de deux propriétés qui renvoient `undefined` à la première lecture.
- **Navigateur.** `MovieClip.meth` reconnaît désormais GET et POST, quelle que soit la casse. Le [mode web facultatif](benchmarks/avm1/README.md#host-services) ajoute des fonctions à **13 entrées** du catalogue, dont le cache d’images et la création de diapositives PowerPoint. Les **14 tests web** vérifient ces fonctions et les requêtes locales en JS et en WASM.

[Reproduire les tests (EN)](benchmarks/avm1/README.md) · [Voir les scénarios](benchmarks/avm1/probes.py)

</details>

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

SWF Nova te demande si tu es propriétaire du fichier que tu ouvres. Pour un dossier, une seule réponse couvre les SWF recensés lors de l’indexation. La mention **Lecture seule** apparaît dans le titre des onglets concernés.

| Application Windows | Oui, autoriser l’édition | Non ou fermeture de la boîte de dialogue |
| --- | :---: | :---: |
| Prévisualiser, lire les scripts, rechercher, extraire des ressources et exporter les fichiers du projet | ✓ | ✓ |
| Modifier le SWF, le désobfusquer ou enregistrer une copie | ✓ | — |
| Exporter un projet Adobe Animate modifiable (.fla) | ✓ | — |
| Exporter en HTML5 avec JavaScript ou WebAssembly | ✓ | — |

**Mémoriser mon choix** est décoché par défaut. Les deux réponses sont mémorisables en local pour le même fichier et son contenu, ou le dossier et son inventaire. Tu peux effacer ces choix dans Paramètres. Le CLI reste indépendant. Les nouveaux SWF que tu crées sont modifiables dès le départ. **FlashTool** pose aussi la question dans un terminal interactif depuis la version 1.3.0. En mode automatisé, la lecture seule est le choix par défaut. Utilise `--read-only` pour l’imposer ou `--owner` avant la commande pour déclarer que tu es propriétaire du fichier ou de tous les SWF du dossier. Une opération refusée renvoie le code 3. En lecture seule, extrais les ressources vers de nouveaux fichiers.

**Tu utilises un fichier créé par quelqu’un d’autre ?** Vérifie les autorisations relatives au SWF, aux scripts et aux ressources avant de les utiliser ou de les diffuser. SWF Nova conserve ton choix pour le document ouvert. Cette déclaration ne prouve pas la propriété et n’accorde aucune autorisation.

SWF Nova est distribué sous [licence GNU GPL version 3 uniquement](LICENSE). Les composants intégrés ont leurs [propres licences](third_party/README.md). Ouvrir un SWF dans SWF Nova ne change pas sa licence.

## 🪟 Mises à jour sous Windows

**Tu utilises la 1.6.0 ou une version antérieure ?** Télécharge le dernier installateur ou ZIP depuis les [versions GitHub](https://github.com/GregVido/SWF-Nova/releases/latest). Ces versions vérifient encore les anciens noms du dépôt ou des fichiers.

Ouvre **Paramètres → Rechercher des mises à jour**. Choisis l’**installateur Windows** ou l’**archive ZIP portable** pour ton architecture. SWF Nova place le paquet dans Téléchargements et vérifie sa taille et son empreinte SHA-256 à partir des informations de la [version GitHub](https://github.com/GregVido/SWF-Nova/releases/latest). Enregistre ton travail, puis lance l’installation ou extrais le ZIP dans un nouveau dossier.

L’option **Vérifier au démarrage** est désactivée par défaut. Elle interroge GitHub et affiche une notification si une version stable plus récente existe. Tu choisis quand la télécharger et l’installer.

<a id="build"></a>

## Télécharger SWF Nova

Choisis **x64** pour un PC Intel ou AMD, **ARM64** pour Windows sur Arm. Dans [GitHub Releases](https://github.com/GregVido/SWF-Nova/releases/latest), télécharge l’installateur ou décompresse le ZIP portable et lance `SWFNova/SWFNova.exe`. Les éditeurs utilisent le runtime Edge WebView2.

<details>
<summary><strong>Compiler sous Windows et utiliser la ligne de commande</strong></summary>

Installe Visual Studio avec **Développement Desktop en C++** et le SDK Windows 10.0.26100. Lance ces commandes dans un PowerShell développeur.

```powershell
msbuild SWFNova.slnx -restore -m -p:Configuration=Release -p:Platform=x64
.\artifacts\bin\x64\Release\SWFNova\SWFNova.exe
$flash = ".\artifacts\bin\x64\Release\FlashTool\FlashTool.exe"
& $flash info film.swf
& $flash --owner export-fla film.swf film-fla
& $flash --owner export-html5 film.swf site --wasm
& $flash references examples/web/OrbitHop.swf OrbitHop 14 21
& $flash --owner rename-symbol examples/web/OrbitHop.swf OrbitHop 14 21 mist demo.swf
& $flash --help
```

Le dernier commit d’un push sur `main` déclenche une publication s’il contient `🚀`. Pour choisir la version, utilise le titre `🚀 Release SWF Nova X.Y.Z` en remplaçant les trois nombres. Sinon, le workflow incrémente le numéro de correctif. La compilation des sources AS3 utilise Java et les outils configurés.

[Workflow Build Windows](.github/workflows/build-windows.yml) · [Installation des outils AS3](scripts/install-as3-tools.ps1) · [Dépendances et notices](third_party/README.md)

</details>
