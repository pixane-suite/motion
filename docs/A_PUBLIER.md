# À publier (prochaine version)

Pas encore publié : le dépôt est privé (décision du 09/12/2026).

## Nouveautés

- **Galerie d'effets et de préréglages** (Ctrl+G) : 75 préréglages (entrées, sorties, transitions, ambiances, styles de titre, fonds animés) et tous
  les effets en vignettes animées, recherche, favoris, vos propres préréglages (.pixpre) ; aussi par script et par l'assistant IA.
- **25 nouveaux effets** : netteté, flou d'objectif, diorama, vieux film, cassette vidéo, écran cathodique, hologramme, aquarelle, crayon, bande
  dessinée, écran à LED, caractères et pluie de code, verre, eau, onde de choc, métal liquide, étoiles, aurore boréale, couleurs qui coulent…
- **Gribouillage** et **Fuites de lumière** : deux effets de plus (traits à la main qui se dessinent et tremblent ; lumière chaude par les
  bords). EN : *Scribble, Light leaks*.
- **Tracer les contours…** (menu Calque) : un dessin, un logo ou un texte devient une forme à animer, ou un masque. EN : *Trace outlines*.
- **Choisir toutes les images clés** des calques choisis (Ctrl+Alt+A). EN : *Select all keyframes*.
- **Texte animé : doser l'élan** de chaque lettre, mot ou ligne (deux réglages « Douceur ») et préréglage **Mot par mot, avec élan**. EN : *Text animation: ease of each side, preset “Word by word, with momentum”*.
- **Barre d'options** sous la barre d'outils : elle change selon l'outil ou le calque choisi (texte, forme, masque, plume, pinceau, rotation,
  ancrage, zoom, position) ; avec Rectangle et Ellipse, on choisit entre un masque et une nouvelle forme. EN : *Options bar*.
- **Règle du temps** plus claire : secondes numérotées (nombre au-dessus de son trait) et demi-secondes marquées d'un trait ; en agrandissant, les images apparaissent
  jusqu'à une par une ; temps écrits 0:04:20. EN : *Clearer time ruler*.
- **Aperçu calculé d'avance** (Maj+Espace, bouton éclair) : la zone de travail est calculée, puis se lit sans saccade ; barre verte des images
  prêtes sur la règle ; s'arrête avant de remplir la mémoire. EN : *Preview rendered ahead*.
- Quatre effets : **Transformer** (zoom, rotation, déplacement avec flou de mouvement), **Secousse**, **Carreaux**, **Exposition** ;
  bords **en miroir**, répétés ou étirés (aussi pour Turbulence et Vagues) : transitions de clips sans bandes noires.
- **Maj + clic** dans la ligne de temps : tous les calques entre le premier choisi et celui-ci.
- **Exportation plus rapide avec une vidéo** : plusieurs images calculées à la fois (jusqu'à 4 à 5 fois plus vite avec des effets).
- **Fond transparent** au choix pour une composition, montré par un damier.
- **Exporter** : préréglages (fournis et à vous), taille en pixels (4K à 480p), estimation de la taille et du temps de calcul.
- **File d'exportation** refaite : une ligne par fichier avec couleur, barre, temps écoulé et restant ; Démarrer, pause,
  arrêter, refaire, modifier ; file enregistrée, rouverte, ou reprise après une coupure ; éteindre l'ordinateur à la fin.
- **Assistant IA** : Claude Code, Claude Desktop, Codex, Gemini CLI, LM Studio (MCP) peuvent piloter Pixane Motion ; décoché au départ, sur cet ordinateur seulement, chaque changement annulable, panneau Garder / Tout refuser, dossier de Claude Code au choix (relais pixane-mcp.exe, case de l'installateur).
- **PROJET** : fichiers glissés depuis l'Explorateur (aussi dans l'image et la ligne de temps), dossiers, renommer, retirer, remplacer un fichier, retrouver les fichiers déplacés ; composition glissée = calque.
- **Fermer le projet** (Ctrl+W) ; Nouveau projet (Ctrl+N), Nouvelle composition devient Ctrl+Maj+N.
- **Aligner, répartir, ajuster à la composition, réinitialiser** (menu Calque et PROPRIÉTÉS).
- **Règles, repères, accrochage**, grille des tiers, zones de sécurité ; accrochage dans la ligne de temps ; flèches du clavier.
- Calques : renommer sur la ligne (F2, double-clic), couleur d'étiquette, clic droit ; I / O : début, fin du calque ; Maj+I / Maj+O : le calque commence, finit ici ; valeur copiée / collée / réinitialisée au clic droit ; échelle à proportions liées ; composition à partir d'un fichier ; choisir un extrait avant de le poser ; dupliquer une composition ; outils main, zoom et point d'ancrage (V, H, Z, Y) ; P, S, R, T, A : une seule propriété dans la ligne de temps ; une valeur pour plusieurs calques ; Maj : la tête de lecture se colle aux images clés ; outils rotation, rectangle et ellipse (W, Q, Maj+Q) dans la barre d'outils ; valeurs tirées à la souris ; Ctrl+X, Ctrl+A, coller à la tête de lecture ; choisir par étiquette ; texte vertical ; image et informations des fichiers dans PROJET ; ajuster à la largeur ou à la hauteur ; noms des fichiers d'origine ; extrait qui pousse la suite.
- **Dispositions des panneaux** enregistrées ; recherche dans « Ajouter un effet ».
- README, guide, À propos : l'IA travaille sur l'ordinateur, pas en ligne ; plus lent qu'un service payant, mais gratuit et privé.
- **Zoom de la ligne de temps** (Ctrl + roulette) à l'endroit de la souris (avant : autour de la tête de lecture) ; **Ctrl+= / Ctrl+-** aussi, dans la composition.
- **Ajouter une police…** (Fichier, et bouton + des propriétés d'un texte) : .ttf, .otf, .ttc ou directement le .zip téléchargé ;
  une police installée pendant que Pixane Motion est ouvert apparaît tout de suite.
- **Occupation du PC** au milieu de la barre du bas : jauges en couleur CPU, GPU, VRAM, RAM (Affichage > Afficher l'occupation du PC).
- **Aide > Préparer un rapport pour l'auteur** : un .zip sur le Bureau avec votre avis, la description du PC et les journaux (logiciels, installateurs, moteur IA) ; rien n'est envoyé, vous l'envoyez vous-même.

- **Modèles de titres complets** : un seul fichier avec ses images ; police, logo, couleurs de contour et de dégradé et
  champs d'un texte publiables ; largeur maximale d'un texte ; `.visible` dans les expressions.
- **Rendu plus rapide** : contour calculé seulement autour du calque, flou de mouvement sauté sur ce qui ne bouge pas.
- **Exportation bien plus rapide** : plusieurs images calculées à la fois (selon le processeur et la mémoire libre), seule la
  partie utile de chaque calque est calculée, images qui ne changent pas réutilisées ; ProRes sur plusieurs cœurs.
- Relief en volume : toujours exactement la même image d'un calcul à l'autre.
- **Regarder la composition pendant un calcul** (zoom, déplacement) ; boutons **réduire / agrandir / fermer** sur les fenêtres de travail ; **puissance de l'IA** au choix (minimum, normal, maximum), commune à la Suite.
- Barre d'outils : une icône pour chaque commande des menus (140 dessinées) ; la barre ne montre que des icônes, le nom s'affiche en passant la souris dessus.

- **Barre d'outils** sous les menus, **personnalisable** (Affichage > Personnaliser la barre d'outils…, ou clic droit) : commandes les plus utilisées, ordre, séparateurs, retour par défaut ; la même que dans Pixane Video.
- **16 effets de plus** : carte de déplacement (par un autre calque), sphère / loupe, miroir, kaléidoscope, resserrer / élargir les bords ; famille Générer (damier, rayons de soleil, cercle / anneau, grille, éclair, reflet d'objectif) ; glitch, néon, trame (demi-teinte), peinture à l'huile, stroboscope.
- **Texte plus riche** : texte sur un tracé (masque dessiné à la plume, position animable), sélection en vague et par expression (une formule par lettre), styles **Matière** (or, argent, chrome, bronze, cuivre, or rose) et **Ombre longue**.
- **Animations prêtes à l'emploi** (menu Animation) : 25 entrées, sorties et accents posés d'un clic sur les calques choisis (images clés modifiables), durée au choix.
- **Marqueurs** de composition (M) et de calque (Maj+M) avec nom, durée et couleur ; **zone de travail** (B, N) : lecture en boucle et exportation de la zone, raccourcir la composition à la zone ; marqueurs gardés dans Lottie.
- **Expressions** (bouton = à côté de chaque valeur) : petites formules qui calculent une valeur à chaque image : trembler, boucler, rebond, hasard, lier une valeur à celle d'un autre calque ; exemples tout faits, valeur ou erreur affichée en écrivant.
- **Plume** (touche G) : tracés de Bézier pour dessiner des formes libres et des masques, points et poignées modifiables, tracés animés ; une forme devient un tracé libre ; modificateurs : coins arrondis, zigzag, tourbillon, gonfler / pincer, fusion de plusieurs tracés.
- **Objets 3D** (glTF : .gltf, .glb) : importés comme calques 3D, avec leurs couleurs et textures, vus par la caméra de tous les côtés et éclairés par les lumières de la composition.
- **Relief en volume** : un calque 3D (texte, forme, image, composition) prend une vraie épaisseur ; côtés et dos en perspective, éclairés par les lumières, visibles quand la caméra tourne autour.
- **Éclatement** (effet) : le calque se fissure depuis un point d'impact, puis se casse en morceaux qui tournent, basculent, tombent et s'effacent.
- **Suivre la caméra 3D de la vidéo** (menu Animation) : la caméra qui a filmé est retrouvée en 3D ; caméra animée, points de la scène et sol pour poser un titre sur le paysage.
- Premier squelette de **Pixane Motion** : projets .pixmot, compositions, calques (couleur, image, texte, forme,
  objet nul, calque d'effets, composition imbriquée), parent / enfant, images clés et vitesses, masques, caches,
  modes de fusion, 12 effets, flou de mouvement, ligne de temps et visionneuse à la souris.
- **Vidéos et sons** : import, volume animable, son pendant la lecture.
- **Exportation** dans 63 formats, avec le son (vidéo, transparence, montage, sans perte, animations web, suites d'images),
  par une file d'exportation en arrière-plan ; exporter l'image affichée.
- **Formes d'onde** du son dans la ligne de temps ; décodage des vidéos **par la carte graphique** (option).
- **Journal de bord** (Aide > Ouvrir le dossier des journaux) : actions, erreurs, plantages et fenêtre figée.
- **Couleurs 16 bits et 32 bits flottant** (réglages de la composition) : dégradés sans marches, lumières au-delà du blanc gardées jusqu'à l'OpenEXR, vraies valeurs 16 bits en PNG / TIFF / DPX.
- **Modules d'effets OpenFX** : les effets OFX installés sur l'ordinateur (filtres) apparaissent dans « Ajouter un effet », réglages animables ; Aide > Modules OpenFX….
- **Peindre sur une vidéo ou une image** : pinceau, gomme et tampon de clonage image par image (Alt + clic : source, source prise dans une autre image de la vidéo), bord doux ; aussi pour le calque de dessin.
- **Enlever un élément de la vidéo (IA)** : un cadre autour d'un objet qui bouge ou non ; l'IA l'efface et refait le décor (pris dans les autres images, sinon inventé).
- **Détourer un élément de la vidéo (IA)** : un cadre autour d'une personne ou d'un objet, l'IA le suit sur toute la durée ; le reste devient transparent (ou l'inverse), bord réglable. Utilise le moteur IA de la Suite (installé avec Pixane Video).
- **Lumières 3D et ombres** : lumière ponctuelle, projecteur, parallèle (soleil), ambiante ; ombres portées d'un calque 3D sur un autre, brillance ; repère de la lumière dans l'image.
- **OpenEXR 16 bits (demi)** ajouté ; EXR compressés sans perte (ZIP), TIFF compressés (LZW) : fichiers bien plus légers.
- **Rendu en ligne de commande** : pixane-motion-export <projet> -o <sortie> (format d'après l'extension, composition, morceau, taille, valeurs publiées, rendu en série depuis un tableau CSV).
- **Feuille d'exposition** : propriétés animées seules (U), clés d'un calque choisies d'un clic, étirer (Alt + glisser), copier / coller des clés à la tête de lecture, inverser le temps, répartir, clé précédente / suivante (Alt+← / →) ; copier / coller des calques.
- **Modèles prêts à l'emploi** : bandeaux nom / fonction, titres, logo animé, transitions, bouton « S'abonner » ; textes et couleurs réglables sans ouvrir le modèle.
- **Étalonnage** : roues de couleur, teinte / saturation par gamme de couleurs, balance des blancs, LUT .cube, Colorama, niveaux et courbes par canal.
- **Fond vert** (incrustation) : fond enlevé même mal éclairé, cheveux à moitié transparents, débordement vert enlevé, bords réglables, vue du cache.
- **Particules** réalistes : feu, fumée, étincelles, explosion, neige, pluie, poussière magique, confettis, désintégration d'un texte ou d'un logo (Calque > Nouveau > Particules).
- **Page web interactive** : un fichier .html qui se joue au chargement, à l'apparition, au survol, au clic (aller-retour ou par étapes), en suivant le défilement ou la souris.
- **Scripts** (JavaScript) : un travail répétitif en un clic (menu Scripts, trois exemples, vos scripts dans Documents\Pixane Motion\Scripts) ; Ctrl+Z annule tout le script.
- **PSD en calques** et **Animer automatiquement** : chaque calque d'un document Photoshop à sa place ; une entrée pour chaque élément d'une affiche (fond, textes, petits et grands éléments), dans l'ordre de lecture.
- **Marionnette** : épingles plantées dans un calque, l'image se plie autour (formes gardées), épingles animables.
- **Squelette** : épingles attachées en chaînes (os) ; tirer la main fait suivre le coude (cinématique inverse).
- **Export Lottie** (.json pour les sites et les applications) : formes, textes en tracés, images, compositions imbriquées, images clés et vitesses, parents, caches, masques.
- **Schéma des liens** (F4) : compositions, calques, parents, caches, compositions imbriquées, valeurs publiées.
- **Calque de dessin** image par image : pinceau, gomme, pelures d'oignon, un dessin gardé jusqu'au suivant.
- **Données (CSV)** : champs {colonne} dans les textes, nombres qui comptent d'une ligne à l'autre ; graphique à barres animé.
- **Suivi planaire** : une image collée sur un écran qui bouge (quatre coins suivis) ; effet « Épingler les coins ».
- **Au rythme de la musique** : temps trouvés, images clés calées dessus, comportement « Battre au rythme ».
- **Polices variables** : graisse et largeur animées, graisse lettre par lettre.
- **Enregistrer un mouvement à la souris** et **lisser** des images clés.
- **Suivre un mouvement de la vidéo** (un ou deux points) : un titre suit un détail, ou la vidéo est stabilisée.
- **Étalonnage cinéma (chaud)**.
- **3D** : calques 3D (profondeur, rotations X et Y), caméra (travelling, zoom), profondeur de champ.
- **Effets** : Cellules (fissures, pierres, bulles), Niveaux, Courbes, Seuil, Température, Rayons de lumière,
  Aberration chromatique.
- **Texte** : opacité du remplissage et du contour à part dans l'animation du texte, préréglage « Contour puis
  remplissage » ; effet **Reflet**.
- **Trajectoire en arc** : poignées tirées depuis les points du chemin dans l'image (Ctrl + glisser), vitesse
  régulière le long de l'arc ; **s'orienter le long de la trajectoire**.
- **Éditeur de courbes** (onglet COURBES) : valeur et vitesse des images clés, poignées à la souris, double-clic pour
  une clé, zoom.
- **Formes** : dégradé du remplissage et du contour (linéaire, radial, conique animable), décalage du tracé (le trait
  fait le tour), deuxième contour.
- **Valeurs publiées** : texte, couleur ou toute valeur d'une composition réglable depuis la composition parente
  (et depuis Pixane Video) ; début et fin protégés quand la composition est allongée.
- **Styles de calque** : contour, lueur intérieure, ombre intérieure, biseau et relief, dégradé linéaire / radial /
  conique.
- **Duplicateur** : copies du calque en ligne, en grille ou en cercle, avec rotation, échelle, opacité et retard
  (cascade) d'une copie à la suivante.
- **Comportements** : 12 mouvements tout prêts sans images clés (flotter, trembler, tourner, tomber, lancer…) et
  modulateurs sur n'importe quelle valeur (osciller, trembler, vitesse, accélération).
- **Installateur** (Pixane-Motion-Setup) : dossier Pixane\Pixane Motion, pour soi ou pour tous, icône, ouverture
  des .pixmot, taille de l'interface, mise à jour par-dessus, désinstallation qui garde projets et exportations.
- **Projets récents**, **sauvegarde automatique** avec récupération après un plantage, **Préférences** (affichage,
  taille de l'interface, aperçu, dossiers, sauvegarde, mises à jour).
- **Aide** : guide intégré avec recherche, F1 pour les raccourcis, licence, éléments tiers, recherche de mise à jour
  signée.
- **Nouveaux effets** : bruit fractal (nuages, fumée, brume), turbulence, vagues, tourbillon, flou radial et
  tournoyant, bords rongés avec brûlure, écho (traînées).
- **Animer le texte** lettre par lettre, mot par mot ou ligne par ligne : 11 préréglages d'entrée et de sortie,
  sélection réglable (position, échelle, rotation, opacité, flou, couleur).
- **Vitesse** d'un calque (ralenti, accéléré), **lecture inversée**, **remappage du temps** animable et **image
  figée**, son compris.
- **Épaisseur (relief extrudé)** dans les styles de calque (lettres taillées dans un bloc), dégradé **arc-en-ciel**
  des formes, **Lueur aux couleurs du calque** (bordure arc-en-ciel lumineuse).
- **Lecture fluide** : images calculées d'avance pendant la lecture ; vidéos lues 4 fois plus vite (4K), flou et ombre
  bien plus rapides.

- **Import Lottie** : une animation Lottie (.json) devient des calques modifiables, avec ses images clés, ses vitesses, ses parents, ses masques et ses caches.
- **Import SVG** : un dessin SVG devient des formes modifiables (tracés à la plume, remplissages, contours, dégradés, textes).
- **Modèles de titres pour Pixane Video** : Fichier > Enregistrer comme modèle de titre ; Pixane Video les pose et règle leurs valeurs publiées.
- **Journal de fonctionnement et « Signaler un bug »** (Aide > Journal de fonctionnement…) : 60 jours / 50 Mo, rien de
  personnel, mode dépannage, fiche de bug vers GitHub (rien n'est envoyé tout seul) ; plus de fichiers .dmp.
  EN : *Activity log and “Report a bug”*.

- **Traduire Pixane Motion dans une autre langue** (Préférences > Affichage > Traduire Pixane Motion dans une autre langue, partie qui se déplie) :
  même système que Pixane Video (classeur Excel, essai sur son PC, textes abîmés écartés, texte absent en anglais,
  aidants dans « À propos » et le README). EN : *Translating Pixane Motion into another language*. Tant que le dépôt
  est privé, l'envoi par une Issue ne marche pas pour les autres : à revoir au moment de rendre le dépôt public.
- **Préférences à la façon de TwinPanel** : rubriques en liste à gauche, page à droite (titre, libellés au-dessus
  des champs), « Traduire Pixane Motion dans une autre langue » qui se déplie dans Affichage ; **police** et **taille du
  texte** réglables (9 à 28 points), appliquées tout de suite dans toutes les fenêtres.

## Corrections

- Choisir ou retirer un **parent** : le calque garde sa place à l'écran (il sautait) ; un calque ne peut plus avoir l'un de ses enfants pour parent.
- Panneau PROPRIÉTÉS plus vif : ses icônes ne sont plus redessinées à chaque changement.
- Aperçu réduit et exportation rapide en plus petit : plus de trait sombre sur le bord du bas ou de droite.
- Fermer pendant un aperçu calculé d'avance ne plante plus.
- Images par seconde : une valeur impossible (texte « nan », projet abîmé) est refusée ; elle rendait la composition inutilisable.
- Assistant IA : ne modifie plus le projet pendant qu'une fenêtre de réglages est ouverte (cela pouvait faire planter) ; il est prévenu.
- Dispositions : un panneau détaché ne peut plus revenir vide quand on change de disposition.
- Un clic sur une image clé, quand plusieurs sont choisies, la choisit **elle seule** (Suppr effaçait toutes les autres aussi) ; la glisser les déplace toujours ensemble.
- **Ctrl + glisser un carré** du chemin : les deux poignées sortent à la même longueur (celle d'en face restait minuscule, la courbe était bosselée).
- Entourer des images clés à la souris peut commencer dans l'**espace vide** sous les calques de la ligne de temps.
- Tirer un calque encore posé sur le carré d'une image clé d'un autre moment crée bien une **nouvelle image clé** (avant : l'ancienne était déplacée, et rien ne bougeait).
- Un projet rouvert garde les réglages d'un effet dans leur ordre (ils revenaient par ordre alphabétique).
- Vidéo **à l'envers** : une image sur trois environ pouvait être celle d'à côté (petites saccades).
- Panneaux détachés : un panneau resté sur un écran débranché revient sur l'écran de la fenêtre ; la disposition est aussi retenue pendant le travail (arrêt brutal).
- La plume, prise juste après le rectangle, l'ellipse ou un autre outil, ne dessinait rien : un seul outil à la fois maintenant.
- Le temps total sous l'image suit tout de suite une durée changée dans les réglages de la composition.
- PROPRIÉTÉS ne remonte plus tout en haut quand on change une couleur ou qu'on coche une case.
- Boutons fournis par Qt (« Cancel »…) et messages du moteur (PSD, OpenFX, scripts, LUT) dans la langue choisie.

- Contour d'un texte ou d'un calque : bords lisses (avant, en escalier) ; une exportation plus grande que la composition
  est dessinée en grand, plus étirée.

- Plantage possible en changeant « Ordre » (ou une autre liste) d'une animation du texte.
- La case de couleur d'un effet ou d'un contour se met à jour dès que la couleur change.
- « Opacité » d'un calque 3D : dans le cadre « Transformation », comme pour les autres calques.
- **Flou de mouvement** : les bords des textes et des formes gardent leur épaisseur (ils étaient trop pâles). Il marche aussi quand le
  mouvement vient d'une expression.
- Plantage possible avec certains effets (bruit fractal, turbulence, vagues…) sur un calque d'effets.
- L'arrivée d'une vitesse « Rebond » ou « Élastique » sur la dernière image clé était perdue en rouvrant le projet.
- Champs du panneau PROPRIÉTÉS (Échelle…) assez larges pour lire la valeur et son unité.
