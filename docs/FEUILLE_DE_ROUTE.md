# Pixane Motion — feuille de route

But (Christophe, 09/12/2026) : savoir faire **tout ce que fait un logiciel d'animation et d'effets professionnel**.
On avance par étapes ; chaque étape donne un logiciel qui marche. [x] = fait, [~] = commencé, [ ] = à faire.

## Ce qui reste (relu dans le code le 30/12/2026)

Le détail est dans les étapes plus bas ; l'ordre est à choisir avec chrypox.

**Montage et temps**
- Ralentis plus fluides (images intermédiaires) ; son ralenti ou accéléré sans changer la hauteur ; vitesse étirée à la souris
- Flou de mouvement par pixels ; la force du son transformée en images clés

**Compositing**
- « Placer derrière » : un texte passe derrière une personne, un pont…
- Masque attaché à un suivi de mouvement ; masque « ligne » pour les objets fins
- Animation « Effet de vitesse » ; flou radial avec une zone nette ; relief d'une matière selon la taille du texte
- Déformation par maillage ; effets calculés en 32 bits flottant

**3D**
- Calque toujours tourné vers la caméra ; texte plat et objet 3D qui s'entrecoupent
- Fichiers glTF compressés (Draco), .spz version 4 ; scènes en taches : reflets selon l'angle, calcul par la carte graphique

**IA**
- Images et fonds créés par l'IA (moteur ComfyUI de la Suite)
- Affiche aplatie découpée en éléments
- Calculs de l'IA gardés avec le projet

**Assistant IA**
- Masques, détourage et suivi de mouvement ; vue d'une zone à 100 % ; lecture d'un fichier JSON par les scripts

**Échanges et contenu**
- Lottie : dégradés à plusieurs couleurs, répéteurs, animations du texte ; SVG : « use » et motifs
- Packs Pixane, fenêtre « Contenu à télécharger », extensions
- Panneau PROPRIÉTÉS trop étroit à la largeur de départ

## Étape 1 — ouvrir, animer, exporter

- [x] Projet **.pixmot** (JSON), plusieurs compositions, Annuler / Rétablir, un seul Pixane Motion ouvert
- [x] Compositions : taille (HD, 4K, vertical, carré, 4:5, personnalisée), images par seconde, durée, fond
- [x] Calques : couleur unie, image, texte, forme (rectangle, ellipse, polygone, étoile), objet nul, calque
      d'effets, composition imbriquée (précomposer)
- [x] Calques vidéo et son (décodage FFmpeg, image juste à chaque temps, rotation des téléphones, transparence),
      volume animable, son pendant la lecture
- [x] Transformation : point d'ancrage, position, échelle, rotation, opacité ; **parent / enfant**
- [x] **Images clés** sur toutes les valeurs, chronomètre, ◆ ici, aller à la précédente / suivante
- [x] **Vitesse** des images clés : linéaire, douce, démarrage doux, arrivée douce, rebond, élastique, maintien
- [x] Ligne de temps : barres, rogner, déplacer dans le temps, couper, ordre des calques, losanges à glisser,
      choix au rectangle, zoom du temps, œil / solo / cadenas
- [x] Visionneuse : déplacer, agrandir, tourner à la souris ; trajectoire visible ; zoom, qualité d'aperçu
- [x] **Masques** (rectangle, ellipse) : inverser, adoucir, opacité, agrandir, ajouter / soustraire / intersection
- [x] **Cache** par le calque du dessus (transparence, luminosité, inversés)
- [x] **Modes de fusion** (produit, écran, incrustation, addition, différence, éclaircir, assombrir, lumière douce)
- [x] Effets de base : flou gaussien, flou directionnel, ombre portée, lueur, luminosité / contraste / saturation,
      teinte, remplir, inverser, noir et blanc, mosaïque, vignette, grain
- [x] Tracé qui se dessine (début / fin du tracé), contour des textes et des formes
- [x] Flou de mouvement (par calque)
- [x] **Exportation** : 63 formats avec le son (dont 11 formats son seul) (MP4 H.264 / H.265 / AV1 par la carte graphique, ProRes dont 4444 avec
      transparence, DNxHR, CineForm, WebM VP9 / VP8 avec transparence, sans perte, GIF / APNG / WebP / AVIF animés,
      suites d'images dont OpenEXR et DPX, MPEG-2, WMV…) ; file d'exportation en arrière-plan ; image affichée
- [x] Son dans les exportations ; Lottie : étape 6
- [x] Formes d'onde du son dans la ligne de temps ; décodage vidéo par la carte graphique (option, processeur par défaut :
      plus rapide ici) ; journal de bord de la Suite
- [x] Vitesse d'un calque vidéo / son / composition, lecture inversée, remappage du temps, image figée (son compris)
- [x] Lecture des vidéos plus rapide : conversion sur tous les cœurs (4K : 17 → 74 i/s au processeur, 44 à 48 par la
      carte), images sautées non converties ; flou (et ombre) sur tous les cœurs
- [x] Lecture fluide : images calculées d'avance dans un fil à part (lecteurs vidéo partagés), image la plus récente
      montrée si le calcul est en retard ; fluidité notée dans le journal à chaque arrêt
- [x] Plusieurs fils de calcul (aperçu calculé d'avance, 27/12/2026) ; avant : plusieurs fils de calcul d'avance (compositions très lourdes en pleine qualité : environ 7 i/s),
      effets par la carte graphique
- [x] Pixane Video ouvre les .pixmot sur sa ligne de temps (calculés en ProRes 4444, « Mettre à jour depuis Pixane Motion »)
- [x] Aide intégrée (guide, F1, licence, éléments tiers, À propos), recherche de mise à jour signée (reprise de
      Pixane Video ; marchera quand le dépôt aura des versions publiées)
- [x] Projets récents, sauvegarde automatique et récupération
- [x] Préférences (dossiers, sauvegarde, aperçu, décodage, thème, langue, taille de l'interface, mises à jour)
- [x] Installateur (case et identifiant d'essai à part), association des .pixmot

## Épreuves : exemples à refaire dans Pixane Motion (demande de Christophe, 09/12/2026)

Quand la base sera solide, refaire ces exemples (tutoriels vidéo choisis par Christophe) et comparer. Titres lus sur
les pages ; le contenu exact reste à voir (captures de Christophe, ou téléchargement avec son accord).

1. youtube.com/watch?v=xQStKjKnT7A, les 6 premières secondes : « Generic Movie Title Trailer Text » (titre de bande
   annonce de film). Il faut : texte en matière (dégradé métal / or, biseau), lueurs et reflets de lumière qui
   balayent, halo d'objectif, espacement des lettres animé, caméra 3D qui avance, profondeur de champ, poussières,
   brume, couleurs de cinéma.
2. youtube.com/watch?v=YTntizUeOwA : « Creative Text Animation », sans module externe. Il faut : animation du texte
   lettre par lettre / mot par mot (sélecteurs, décalage), caches par calque, formes qui dévoilent, courbes de vitesse,
   flou de mouvement.
3. youtube.com/watch?v=gmC5251SLxg : « Advanced Damage & Decay FX » (dégâts, décomposition). Il faut : bruit
   fractal animé, déformation par une image (carte de déplacement), turbulence, bords rongés, resserrer / élargir une
   transparence, désintégration en particules, brûlure, fissures.
4. youtube.com/watch?v=-ykJ8NxDMCE à partir de 0:58 (fin à préciser) : « Advanced Spin FX ». Il faut : rotation avec
   flou de mouvement fort, flou radial / tournoyant, écho (traînées), rampes de vitesse (remappage, fait), déformations
   en tourbillon.

### Ce que montrent les vidéos d'essai (regardées le 09/12/2026, dans D:\dev-pixane\epreuves, hors dépôt)

Ordre de travail décidé : d'abord finir Motion avec ce qu'elles demandent ; ensuite seulement les refaire pour comparer.

1. ✅ (09/12/2026 : dégradés des formes, décalage du tracé, 2e contour ; dégradé de calque dans les styles)
   **Dégradés** de remplissage et de contour (linéaire, radial, **conique** qui tourne), **décalage du tracé**
   (le trait qui fait le tour), plusieurs contours dans une forme : bouton à bordure lumineuse.
2. ✅ (09/12/2026) **Éditeur de courbes** (vitesse et valeur, poignées) : texte flou, animation créative (arrivées sèches puis douces).
3. ✅ (09/12/2026) **Trajectoire** modifiable à la souris, avec poignées : une lettre qui saute de lettre en lettre (rebonds en arcs).
4. ✅ (09/12/2026) **Texte : contour seul puis remplissage lettre par lettre** (opacité du remplissage et du contour à part dans
   l'animation du texte) ; **reflet** (miroir sous le texte, en fondu).
5. ✅ (09/12/2026) **Calques 3D, caméra** (travelling, zoom), **profondeur de champ** : images à plat placées dans l'espace (parallaxe,
   effet 2,5D), comme une histoire racontée avec des photos.
6. ✅ (09/12/2026 ; poussière : avec Grain / Bruit) **Matière** : **biseau / relief** éclairé (à partir de la transparence), **Cellules** (motif de fissures de Voronoï),
   **Niveaux / Courbes / Seuil** pour fabriquer des caches à partir du bruit, texture vue à travers le texte (cache
   déjà fait), rayons de lumière, poussière.
7. ✅ (09/12/2026) **Aberration chromatique** (couleurs décalées), **lueur** plus forte (déjà faite), **flou par lettre** (fait).
8. ✅ (10/12/2026 ; suivi de points 2D, la caméra 3D reste à l'étape 5) **Suivi de caméra** pour poser un titre dans une vue aérienne qui bouge (aftermovie) ; étalonnage chaud de cinéma.

✅ **Refaites le 10/12/2026** (6 épreuves : projets fabriqués par `build/fabrique_epreuves.exe`, rendus et comparaisons
dans D:\dev-pixane\epreuves\resultats, hors dépôt). Ajouté en chemin : effet **Épaisseur (relief extrudé)**, dégradé
**arc-en-ciel**, **Lueur aux couleurs du calque**. Faits ensuite le 10/12/2026 : **relief en volume** (calques 3D
épais), **éclatement** (fissures puis morceaux), **suivi de caméra 3D** (démonstrations : `build/fabrique_demos.exe`,
vidéos dans D:\dev-pixane\epreuves\demonstrations), puis **objets 3D glTF** (même jour). Épreuves 1 et 4 (tutoriels YouTube) :
abandonnées (décision de Christophe, 10/12/2026).

## Étape 2 — animation avancée

- [x] **Comportements** (12 tout prêts : osciller, flotter, balancer, battre, clignoter, trembler, secousse, tourner,
      dériver, grandir, tomber, lancer) et **modulateurs** sur n'importe quelle valeur (osciller, trembler, vitesse,
      accélération), sans images clés (09/12/2026)
- [x] **Duplicateur** (copies en ligne, en grille, en cercle) avec rotation, échelle, opacité et retard d'une copie à
      l'autre, valeurs animables (09/12/2026) ; plus tard : le long d'un tracé
- [x] **Styles de calque** : contour (extérieur, centré, intérieur), lueur intérieure, ombre intérieure, biseau et
      relief, dégradé linéaire / radial / conique (09/12/2026) ; la lueur extérieure et l'ombre portée existaient
- [x] (09/12/2026) **Propriétés publiées** : choisir les valeurs d'une composition (texte, couleur, logo) réglables depuis
      Pixane Video ou depuis la composition parente, sans l'ouvrir ; début et fin protégés quand on l'allonge
- [x] Éditeur de **courbes** (vitesse et valeur), poignées de Bézier (09/12/2026) ; plus tard : clés « itinérantes »
- [x] Trajectoire modifiable à la souris (poignées), orientation automatique le long du chemin (09/12/2026)
- [x] **Plume** : tracés libres pour les formes et les masques, points modifiables, masques animés (10/12/2026)
- [x] Calques de forme : plusieurs tracés, répéteur (duplicateur), décaler le tracé, arrondir, zigzag, tourbillon,
      gonfler / pincer, fusion des tracés, dégradés (10/12/2026) ; plus tard : groupes dans un même calque
- [x] **Animation du texte** lettre par lettre / mot par mot / ligne par ligne (sélection début / fin / décalage,
      formes, ordre au hasard), 11 préréglages d'entrée et de sortie
- [x] Texte : sur un tracé, dégradé et matière (métal, or), biseau, ombre longue, sélection par expression (vagues) (10/12/2026)
- [x] **Expressions** (langage simple : wiggle, loopOut, time, lien entre valeurs), lier une valeur à une autre (10/12/2026)
- [x] Marqueurs de composition et de calque ; travail par zone (début / fin de la zone de travail) (10/12/2026)
- [x] Remappage du temps, vitesse d'un calque, image figée, lecture inversée
- [ ] Plus tard : son à vitesse changée sans changer la hauteur (étirement du temps), images intermédiaires (ralenti
      lissé par flot optique), vitesse par la souris dans la ligne de temps (Alt + étirer)
- [x] Préréglages d'animation (entrées / sorties de texte et de formes) à appliquer d'un clic (10/12/2026)

## Étape 3 — 3D, caméra, lumière

- [x] Calques **3D** (position Z, rotations X / Y / Z), tri par la profondeur, coupe au plan de la caméra
- [x] **Caméra** (zoom, profondeur de champ)
- [x] Caméra à point visé, vues de dessus / de côté (30/12/2026) ; reste : un calque toujours tourné vers la caméra
- [x] **Lumières** (ponctuelle, spot, parallèle, ambiante), ombres portées (10/12/2026)
- [x] Texte et formes en **relief en volume** (calques 3D épais, côtés éclairés) (10/12/2026)
- [x] **Objets 3D glTF** (.gltf / .glb : couleurs, textures, lumières de la scène) (10/12/2026) ; plus tard :
  Draco, ombres portées par l'objet
- [x] Objets 3D **.obj, .stl, .ply**, scènes **Gaussian Splatting** (.ply, .splat, .spz) et **apparition en points** (30/12/2026) ;
  plus tard : reflets selon l'angle (harmoniques sphériques), .spz version 4 (zstd), calcul par la carte graphique

### Toute la 3D accessible (demande de chrypox, 30/12/2026 ; ordre proposé, accord donné le jour même)

- [x] 1. **Menu 3D** (30/12/2026) : tout au même endroit (objet, scène, caméra, lumières, texte en relief), formes 3D prêtes (cube, sphère, cylindre,
  cône, tore, sol) et mouvements de caméra prêts (tour complet, approche, survol)
- [x] 2. **Animations des fichiers .glb** (30/12/2026) : squelettes, déplacements, déformations ; choix de l'animation, vitesse, boucle
- [x] 3. (30/12/2026) **Rendu plus réaliste** : ombres portées par les objets, reflets d'un environnement (image HDR), métal et rugosité
- [x] 4. (30/12/2026) **Vues de travail** : dessus, face, côté ; tourner autour à la souris ; caméra à point visé ; poignées de déplacement et de rotation 3D
- [x] 5. (30/12/2026) **Calcul par la carte graphique**, pour une lecture fluide, avec le calcul actuel en secours

## Étape 4 — effets

- [x] Couleurs : courbes et niveaux par canal, roues, LUT .cube, balance des blancs, teinte / saturation par gamme, colorama
- [x] Incrustation : **fond vert** / bleu / toute couleur, nettoyage des bords, suppression du débordement (le détourage à la main se fait par les masques)
- [x] Bruit fractal (doux, turbulent, crêtes ; fumée), turbulence, vagues, tourbillon, flou radial et tournoyant, bords
      rongés / brûlure, écho (09/12/2026)
- [x] (10/12/2026 ; plus tard : déformation par maillage) Distorsion (marionnette à épingles : faite) : déformation par maillage, sphère, miroir, kaléidoscope, déplacement par un
      autre calque (carte de déplacement), resserrer / élargir la transparence, fissures, désintégration (éclatement en morceaux : fait le 10/12/2026)
- [x] (10/12/2026) Générer : dégradés, damier, bruit fractal, rayons, éclair, lens flare, grille, cercle, trait
- [x] (10/12/2026) Styles : glitch, chromatique, néon, demi-teinte, peinture, contour lumineux, échos, stroboscope
- [x] Temps : écho, stroboscope ; reste : flou de mouvement par pixels, images intermédiaires
- [x] **Particules** réalistes (émetteurs, gravité, vent, tourbillons, sol, textures de fumée et de flammes, 10 modèles)
- [x] Modules **OpenFX** (10/12/2026)

## Étape 5 — suivi et IA (moteur IA de la Suite, sur le PC)

- [x] **Suivi de points** (un ou deux points : position, rotation, échelle ; stabiliser)
- [x] Quatre coins pour remplacer un écran (suivi planaire)
- [x] **Suivi de caméra 3D** (caméra, points de la scène, sol) (10/12/2026)
- [x] **Détourage par l'IA** (personne, objet, qui suit le mouvement) (10/12/2026)
- [x] Enlever un objet sur toute la durée (10/12/2026, amélioré le 29/12/2026)
- [x] Rotoscopie assistée par l'IA (10/12/2026)
- [ ] Génération d'images et de fonds par l'IA (moteur ComfyUI de la Suite)

## Étape 6 — son et échanges

- [x] Son : forme d'onde, volume animé, calage sur le rythme ; reste : la force du son transformée en images clés
- [x] Import **Lottie** (Bodymovin : formes, images clés et vitesses, parents, masques, caches, slots) ; import **SVG** en formes modifiables (10/12/2026)
- [x] Modèles de titres partagés avec Pixane Video (Fichier > Enregistrer comme modèle de titre ; Video : Montage > Titres de Pixane Motion ; valeurs publiées) (10/12/2026)
- [ ] Plus tard : import Lottie des dégradés à plusieurs couleurs, répéteurs, animations du texte ; SVG « use » et motifs
- [x] File d'exportation en arrière-plan (26/12/2026), 3D par la carte graphique (30/12/2026)

## Idées des autres logiciels, à notre sauce (Christophe : « oui fais tout », 09/12/2026)

Après les 4 de l'étape 2 (comportements, duplicateur, styles de calque, propriétés publiées), puis les 8 idées des
vidéos d'essai, à placer dans les étapes :

- [x] **Suivi planaire** (coller une image sur un mur ou un écran qui bouge en perspective) — étape 5
- [x] **Pinceau, clone, gomme** image par image (retouche d'une vidéo) — étape 4 (10/12/2026)
- [x] **Calque de dessin** image par image avec pelures d'oignon (comme Grease Pencil) — étape 4
- [x] **Enregistrer un mouvement à la souris** (le calque suit la main) et **lisser** des images clés — étape 2
- [x] **Polices variables** (animer la graisse, la largeur, graisse lettre par lettre) — étape 2
- [x] **Squelette** (os, cinématique inverse) sur la marionnette — étape 4
- [x] **Animations pilotées par des données** (fichier CSV / Excel : graphiques, listes, résultats) — étape 6
- [x] **Vue « schéma »** des liens entre calques, parents, caches et compositions — étape 6
- [x] **Animer automatiquement** une affiche ou un PSD (une entrée pour chaque élément, choisie par règles) ; PSD en calques
- [ ] Affiche **aplatie** (JPEG, PNG) découpée en éléments par l'IA locale (textes, personnes, objets ; fond refait) — étape 5
- [x] Export **Lottie** — étape 6
- [x] Animations **interactives** pour le web (page .html : chargement, apparition, survol, clic par étapes, défilement, souris)
- [x] **Calage sur le rythme** de la musique (temps trouvés comme dans Pixane Video) — étape 6
- [x] **Scripts** (JavaScript, menu Scripts, trois exemples)
- [ ] **Extensions** (panneaux, effets ajoutés par d'autres) — plus tard

## Liste « effets spéciaux et compositing » (Christophe, 09/12/2026 : tout faire, une par une, avec essais)

Ce qui manquait encore (le reste est déjà dans les étapes 3 à 5) :

- [x] **Modèles prêts à l'emploi** : bandeaux nom / fonction, titres, transitions, logo animé, bouton « S'abonner » (8)
- [x] **Feuille d'exposition** : toutes les images clés de tous les calques sur une vue, à décaler ensemble
- [x] **Rendu en ligne de commande** (sans fenêtre, pour automatiser)
- [x] Export en **suite TIFF / OpenEXR** (EXR 16 bits demi et 32 bits, linéaire, ZIP ; TIFF LZW)
- [x] **Lumières 3D et ombres** : ponctuelle, projecteur, parallèle, ambiante ; ombres portées, brillance (10/12/2026)
- [x] **Rotoscopie / détourage par l'IA** (SAM 2.1 par le moteur IA de la Suite, installé avec Pixane Video) (10/12/2026)
- [x] **Enlever un objet (remplissage par l'IA)** : décor des autres images, sinon LaMa (moteur IA de la Suite) (10/12/2026)
- [x] **Pinceau / tampon de clonage / gomme image par image** sur les calques vidéo et image (bord doux, source dans une autre image) (10/12/2026)
- [x] **Modules OpenFX** (hôte OFX : filtres 8 bits / flottants, réglages animables, module d'essai) (10/12/2026)
- [x] Couleurs en **16 bits et 32 bits flottant** (dessin et mélange des calques, OpenEXR au-delà du blanc, PNG / TIFF 16 bits) ; reste : les effets en flottant (10/12/2026)

## Idées notées en passant

- Panneau PROPRIÉTÉS plus étroit que son contenu à la largeur de départ (boutons coupés à droite) : à revoir

## Demandes du 26/12/2026

- [x] **Calculer un passage d'avance** (fait le 27/12/2026) : un bouton calcule la zone de travail, puis elle se lit sans saccade ; barre des
  images prêtes sur la ligne de temps (aujourd'hui : 400 images en mémoire, effacées à chaque changement)

## Retours de l'assistant de Motion (26/12/2026, proposés, ordre à confirmer)

- [ ] Assistant : masques (add_mask), détourage par l'IA (ai_cutout), suivi de mouvement (track_motion) : l'interface les a, pas l'assistant
- [ ] Assistant : view_frame sur une zone à 100 % ; run_script : exemple d'une ligne et lecture d'un fichier JSON
- [ ] Commande « Placer derrière » (un texte passe derrière un pont, une personne…)
- [ ] Masque attaché à un suivi de mouvement ; masque « ligne » (deux points + épaisseur) pour les objets fins
- [ ] Animation « Effet de vitesse » ; flou radial : zone nette protégée ; matière : relief selon la taille du texte
- [x] Ligne sombre en bas de l'aperçu réduit (hauteur arrondie) : corrigée le 27/12/2026 (aussi l'exportation rapide réduite)

## Exportation plus rapide (constaté le 26/12/2026, à confirmer par Christophe)

- [x] Une composition qui contient une vidéo est calculée image après image (2 cœurs sur 16) : calculer d'avance, à plusieurs, les
  compositions imbriquées et calques sans vidéo (227 effets de particules dans l'exemple), ou un lecteur de vidéo par fil

## Demandes du 28/12/2026

- [x] Gribouillage, fuites de lumière, tracer les contours, choisir toutes les images clés, parent sans saut (28/12/2026)
- [ ] Garder le calcul de l'IA (détourage, élément enlevé) avec le projet : aujourd'hui dans le dossier de travail, perdu sur un autre ordinateur

## Packs et contenu à télécharger, pour toute la Suite (accord de Christophe pour le noter, 28/12/2026 ; pour plus tard)

- [ ] Pixane Motion accepte les **packs Pixane** (.pixpack), comme Pixane Video : LUT, vidéos d'effets, images, animations Lottie, modèles.
- [ ] Fenêtre **« Contenu à télécharger »**, la même dans les trois logiciels : liste avec image, taille et licence, boutons **Installer** et
  **Retirer** ; le logiciel range tout au bon endroit ; packs **signés** comme les mises à jour.
- Principe : nos effets restent **dans** les logiciels (ils ne pèsent presque rien, et un projet s'ouvre pareil partout) ; seul le contenu lourd
  se télécharge à part.
