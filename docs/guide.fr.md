*Version 0.4.0 — **encore en cours** : des fonctions arrivent, et il peut rester des défauts.*

## Installer

L'installateur **Pixane-Motion-Setup-x.y.z-64bits.exe** met Pixane Motion dans `Pixane\Pixane Motion` (le dossier
`Pixane` réunit la Suite), pour vous seul (sans droits administrateur) ou pour tous les utilisateurs. Options :
icône sur le Bureau, **ouvrir les projets .pixmot** par un double-clic, taille de l'interface. Rien n'est téléchargé.
Une nouvelle version s'installe par-dessus, en gardant vos réglages. À la désinstallation, les réglages et le dossier
de travail ne sont supprimés que si vous le demandez ; vos projets et vos exportations ne sont jamais touchés.

## La fenêtre

- **Visionneuse** (au centre) : l'image de la composition au temps de la tête de lecture. Sous l'image : début,
  image précédente, **lire / pause** (Espace), image suivante, fin, le temps (heures:minutes:secondes.image), la
  **qualité de l'aperçu** (pleine, moitié, quart : plus rapide) et le bouton qui remet toute la composition dans la
  fenêtre. Pendant la lecture, les images suivantes sont calculées d'avance, à côté : la fenêtre reste libre et le son
  continue ; si une composition est trop lourde pour le temps réel, des images sont sautées (baissez alors la qualité
  de l'aperçu, ou calculez le passage d'avance : voir « Calculer l'aperçu d'avance »).
- **PROJET** (à gauche) : les compositions du projet (double-clic pour en ouvrir une) et les médias importés
  (double-clic pour en refaire un calque).
- **PROPRIÉTÉS** (à droite) : tout ce qui se règle sur le calque choisi, rangé en **cartes** (Position et taille, Effets, Masques,
  Animations…). Un clic ouvre une carte et referme les autres. Un calque ajouté ouvre tout seul sa carte (Forme, Texte, Lumière…). Un **point de couleur** montre les cartes où quelque chose a été réglé.
  **Chercher un réglage…** (en haut) ouvre seulement ce qui contient ces lettres. Dans Effets, Masques et Animations, chaque élément est
  une ligne : un clic ouvre ses réglages, l'œil le montre ou le cache, ✕ le retire ; ⠿ se tire pour changer l'ordre des effets.
- **LIGNE DE TEMPS** (en bas) : une ligne par calque, avec sa barre de durée.
- **Occupation du PC** (au milieu de la barre du bas) : jauges du processeur (CPU), de la carte graphique (GPU), de sa
  mémoire (VRAM) et de la mémoire du PC (RAM), une mesure par seconde ; verte jusqu'à 60 %, orange jusqu'à 85 %, rouge
  au-delà. Détail dans la bulle d'aide ; masquable dans **Affichage > Afficher l'occupation du PC**.

Chaque panneau peut être déplacé, détaché ou fermé ; **Affichage > Panneaux** les remet. Pixane Motion se souvient
de leur place.

**Barre d'outils** (sous les menus) : ouvrir, enregistrer, annuler, rétablir, importer, exporter, nouveau texte,
nouvelle forme. **Affichage > Personnaliser la barre d'outils…** (ou clic droit sur la barre) : à gauche toutes les
commandes des menus, à droite celles de la barre dans l'ordre ; **Ajouter →** (ou double-clic), **← Retirer**,
**Monter / Descendre**, **Ajouter un séparateur**, **Par défaut**. Le choix est gardé, même en changeant de langue.
Chaque commande a sa propre icône : la barre ne montre que les icônes, le nom s'affiche en passant la souris dessus.

**Barre d'options** (juste en dessous) : les réglages courants de l'outil en main ou du calque choisi. Elle change toute seule :

- **texte** : police, taille, gras, italique, alignement, espacement, couleur, contour ;
- **forme** : taille, remplissage, contour et son épaisseur, coins arrondis ;
- **tout calque visible** : position, échelle, angle, opacité, alignement dans l'image ;
- **outils Rectangle et Ellipse** : dessiner **un masque** ou **une nouvelle forme** (d'office : un masque si un calque est choisi) ;
  la prochaine forme prend les couleurs, le contour et les coins réglés là ;
- **plume** : fermer le tracé, terminer, point lisse ou angle vif, enlever un point ; sur un masque : inverser, bord adouci ;
- **pinceau** (calque de dessin) : épaisseur, douceur, couleur, gomme ;
- **Zoom et Main** : ajuster, 50, 100, 200 % ; **Rotation** : angle exact, quarts de tour, remettre droit ; **Point d'ancrage** :
  coordonnées et neuf places toutes prêtes.

Plusieurs calques de la même sorte choisis sont réglés ensemble. Une valeur animée reçoit une image clé au temps affiché. Dans une
fenêtre étroite, la flèche au bout de la barre montre la suite. **Affichage > Barre d'options** la cache ; le panneau PROPRIÉTÉS
garde tous les réglages.

**Panneaux** : tirez un titre pour déplacer un panneau, le détacher ou l'empiler sur un autre. **Affichage > Dispositions des
panneaux** : **Enregistrer la disposition…**, la reprendre d'un clic, ou revenir à la **Disposition de départ**.

## Projets et compositions

- Un projet est un fichier **.pixmot**. **Fichier > Enregistrer** (Ctrl+S), **Enregistrer sous…** (Ctrl+Maj+S),
  **Ouvrir…** (Ctrl+O), **Nouveau projet** (Ctrl+N), **Fermer le projet** (Ctrl+W). Les images importées ne sont pas copiées dedans : le projet retient où
  elles se trouvent.
- Une **composition** est une animation : sa taille, ses images par seconde, sa durée et sa couleur de fond,
  ou un **fond transparent** (case de la fenêtre) : un damier montre alors ce qui est vide. À choisir pour un titre ou un logo
  à poser sur une vidéo ; exporté en MP4, qui ne garde pas la transparence, le vide devient noir.
  **Composition > Nouvelle composition…** (Ctrl+Maj+N) ou **Réglages de la composition…** (Ctrl+K) : formats tout prêts
  (HD 1080p, 4K, 720p, vertical pour les réseaux sociaux, carré, portrait 4:5) ou taille libre.
- Un projet peut avoir plusieurs compositions ; une composition peut en contenir une autre comme un calque
  (voir *Précomposer*).
- **Couleurs** (dans les réglages de la composition) : **8 bits** (habituel, le plus rapide), **16 bits** (dégradés
  et fondus très doux sans « marches ») ou **32 bits flottant** (les lumières peuvent dépasser le blanc : deux calques
  blancs en mode **Addition** font « deux fois le blanc », gardé jusqu'à l'exportation **OpenEXR**). Le dessin des
  calques, les fondus et le mélange se font dans cette précision ; les **effets** travaillent encore en 8 bits (sous
  un calque d'effets, la précision redevient 8 bits). Exportez ensuite en PNG / TIFF / DPX 16 bits ou en OpenEXR pour
  garder la différence.

### Le panneau PROJET

- **Glissez un fichier** de l'Explorateur dans PROJET : il est ajouté au projet, sans créer de calque. **Double-clic** (ou glissez-le
  dans l'image ou la ligne de temps) : un calque. Lâché directement dans l'image ou la ligne de temps, un fichier devient tout de
  suite un calque ; un projet **.pixmot** s'ouvre.
- **Dossiers** : bouton du bas ou clic droit ; glissez les éléments dedans pour ranger.
- **F2** (ou clic droit) : renommer, dans le projet seulement. **Suppr** : retirer du projet ; le fichier reste sur le disque.
- Clic droit > **Remplacer par un autre fichier…** : partout où il sert, avec les mêmes animations et effets. Un fichier déplacé
  s'affiche **en rouge** : double-clic pour montrer où il est ; ceux du même dossier sont retrouvés en même temps.
- Un clic sur un fichier montre sa première image, sa taille, ses images par seconde et sa durée, en bas de PROJET.
- Clic droit sur une vidéo > **Choisir un extrait…** : regardez-la, marquez le début (I) et la fin (O), puis **Poser dans la composition** : l'extrait
  commence à la tête de lecture. Case **Pousser la suite** : les autres calques commencent après lui (ceux qu'il traverse sont coupés).
- Clic droit sur une composition > **Dupliquer la composition** : une copie indépendante.
- Clic droit sur une vidéo ou une image > **Nouvelle composition à partir de ce fichier** : même taille, mêmes images par seconde, même durée.
- Une composition glissée dans l'image devient un calque de la composition ouverte.

## Calques

**Calque > Nouveau** :
- **Ajouter une police** : **Fichier > Ajouter une police…**, ou le bouton **+** à côté de la liste **Police**. Choisissez un ou
  plusieurs fichiers .ttf, .otf ou .ttc, ou directement le **.zip** téléchargé. La police est installée pour votre compte Windows :
  elle sert aussi dans les autres logiciels, et se retire dans **Paramètres de Windows > Personnalisation > Polices**.
- **Texte** (Ctrl+T) : le texte s'écrit dans PROPRIÉTÉS (plusieurs lignes possibles), avec la police, gras,
  italique, l'alignement, la taille, l'espace entre les lettres, la couleur et un contour.
- **Forme** (Ctrl+Maj+F) : rectangle (coins arrondis), ellipse, polygone, étoile (nombre de branches, creux) ;
  remplissage et contour.
- **Couleur unie** : un aplat de la taille choisie.
- **Objet nul** : invisible, il sert de **parent** pour guider d'autres calques. Un calque garde sa place à l'écran
  quand on lui choisit (ou retire) un parent.
- **Calque d'effets** : ses effets s'appliquent à tout ce qui est en dessous de lui. Avec un **masque**, ils n'agissent que
  dans le masque (flouter une plaque, éclaircir un visage…) ; son contour progressif adoucit le passage.

**Fichier > Importer…** (Ctrl+I) pose une **image** comme calque (ramenée à la taille de la composition si elle est
plus grande).

Dans la **ligne de temps** :
- **affichage du temps** : clic droit sur la règle > **Affichage du temps** (ou Préférences > Affichage) : **secondes** (1 – 1,50 – 2), **secondes et images** (1 s, 12 i, 1 s 12 i : « i » = images, pour couper à l'image près) ou **numéro d'image** ; Pixane Motion le demande à la première ouverture ; le projet et les images clés ne changent pas ;
- le calque du **haut** est devant les autres ; **glisser son nom** vers le haut ou le bas change l'ordre ;
- **◉** cache ou montre le calque, **S** (solo) ne montre que lui, le **cadenas** empêche de le modifier ;
- **double-clic sur le nom** (ou **F2**) : renommer ; **clic droit** : renommer, couleur d'étiquette, remplacer le fichier, aligner…
- **I** et **O** : aller au début, à la fin du calque choisi ; **Maj+I** et **Maj+O** : le calque commence, ou finit, à la tête de lecture (il est coupé) ;
- **Ctrl+Maj+I** et **Ctrl+Maj+O** : le calque **se déplace** (avec ses images clés) pour que son début, ou sa fin, arrive à la tête de lecture ;
- **▸** déplie le calque pour voir ses propriétés et leurs images clés ;
- **glisser la barre** déplace le calque dans le temps (avec ses images clés) ; **glisser un bout** le raccourcit
  ou l'allonge.

**Édition** : **Dupliquer** (Ctrl+D), **Couper le calque ici** (Ctrl+Maj+D, à la tête de lecture), **Supprimer**
(Suppr). **Composition > Précomposer les calques choisis** (Ctrl+Maj+C) les met dans une nouvelle composition,
qui les remplace par un seul calque.

## Modèles prêts à l'emploi

**Calque > Nouveau > Modèle** pose à la tête de lecture une animation toute faite :

- **Bandeaux** (nom et fonction, en bas à gauche) : barre qui glisse, ou ligne qui se dessine ;
- **Titres** : titre centré avec sous-titre, titre de chapitre (numéro et titre) ;
- **Logo** : apparition en rebond avec un anneau et des rayons ;
- **Transitions** : volets de couleur, cercle qui s'ouvre — à poser au-dessus de la coupe entre deux plans ; elles
  couvrent tout l'écran en leur milieu ;
- **Réseaux sociaux** : bouton « S'abonner » cliqué par un pointeur.

Les **textes** et les **couleurs** se changent dans PROPRIÉTÉS (valeurs publiées), sans ouvrir le modèle ; un
double-clic sur sa composition dans PROJET permet de tout modifier (vitesse, places, police…). Le modèle prend la
taille de la composition ouverte.

## Étalonnage : les couleurs

Dans **Ajouter un effet > Couleurs** :

- **Roues de couleur** : une teinte et une luminosité pour les **ombres**, les **tons moyens** et les **hautes
  lumières** (ombres bleutées et lumières chaudes, par exemple), et la saturation. Les ombres bougent sans toucher au
  blanc, les lumières sans toucher au noir ;
- **Teinte, saturation, luminosité** : sur toutes les couleurs ou seulement les rouges, jaunes, verts, cyans, bleus ou
  magentas (un ciel plus bleu sans toucher aux visages) ; **Coloriser** donne une seule teinte à toute l'image ;
- **Balance des blancs** : indiquez la couleur de ce qui devrait être blanc ou gris (un mur, une feuille) ; toute
  l'image est corrigée ;
- **LUT (fichier .cube)** : un « look » préparé ailleurs (fichiers .cube 3D ou 1D, très répandus), avec sa force ;
- **Colorama** : remplace les couleurs selon la lumière par un dégradé de trois couleurs ; en animant le
  **décalage**, les couleurs tournent ;
- **Niveaux** et **Courbes** : sur les trois canaux ou un seul (rouge, vert ou bleu) ; plusieurs courbes à la suite
  pour régler chaque canal ;
- et toujours : luminosité / contraste / saturation, température, teinte, étalonnage cinéma, seuil, noir et blanc.

## Fond vert (incrustation)

Sur une vidéo filmée devant un fond vert (ou bleu) : **Ajouter un effet > Fond vert et détourage > Incrustation**.
Le fond devient transparent, même s'il est éclairé inégalement ; les calques du dessous apparaissent à sa place.

- **Couleur du fond** : vert par défaut ; choisir la couleur de votre fond (bleu, ou une autre) ;
- **Garder / Enlever** : en dessous de « Garder », c'est le sujet (opaque) ; au-dessus d'« Enlever », c'est le fond
  (transparent) ; entre les deux, les cheveux, les voiles et le flou de mouvement restent à moitié transparents ;
- **Supprimer le débordement** : enlève le vert renvoyé par le fond sur les bords, la peau et les cheveux ;
  « Garder la lumière » rend cette lumière en gris pour ne pas assombrir ; limite douce ou forte ;
- **Resserrer / élargir les bords**, **Adoucir les bords**, **Nettoyer le cache** (petits restes dans le fond ou
  trous dans le sujet) ;
- **Enlever les points isolés** : les petites taches qui restent dans le fond, loin du sujet, disparaissent ; la valeur est la
  taille de la plus grande tache à enlever (10 = 10 × 10 pixels). Les bords du sujet et les cheveux ne changent pas ;
- **Voir > Cache (noir et blanc)** : blanc = gardé, noir = enlevé ; le meilleur moyen de régler les deux seuils.

Pour enlever ce qui dépasse du fond vert (pieds de projecteur, bords du studio), ajoutez un **masque** autour du sujet.

## Particules : feu, fumée, neige, explosion…

**Calque > Nouveau > Particules** crée un calque transparent avec un modèle prêt à l'emploi :

- **Feu** : flammes, fumée qui monte et braises (trois systèmes posés ensemble, réglables un par un) ;
- **Fumée** : un panache qui monte en tournoyant et s'élargit ;
- **Étincelles** : traînées lumineuses qui retombent et rebondissent au sol ;
- **Explosion** : éclair, boule de feu, débris lumineux puis nuage de fumée (part de la tête de lecture) ;
- **Neige** et **Pluie** : déjà en place dès la première image ; les flocons proches sont grands et flous, les
  gouttes éclaboussent le sol ;
- **Poussière magique**, **Confettis** (qui se retournent en tombant) ;
- **Désintégration** : le calque choisi (texte, logo) s'efface de gauche à droite et part en poussière de ses propres
  couleurs, à partir de la tête de lecture.

Tous les réglages sont dans PROPRIÉTÉS (ou **Ajouter un effet > Particules** sur n'importe quel calque) :
l'**émission** (continue ou en rafale, début, durée), l'**émetteur** (point, ligne, cercle, rectangle, pixels du calque ;
place et taille animables), la **direction**, l'**ouverture** et la **vitesse**, la **gravité** (négative : ça monte,
comme la fumée), le **vent**, la **résistance de l'air**, les **tourbillons** (le mouvement d'une fumée), le **sol**
(rebond, arrêt, éclaboussures), la **durée de vie**, l'**apparence** (disque, étincelle, fumée, flamme, flocon, goutte,
confetti, bokeh), la taille et sa variation au fil de la vie, **trois couleurs** (naissance, milieu, fin), la
**lumière** (les particules s'additionnent comme de la lumière, puis s'éteignent : feu → fumée), le **halo**, le
**scintillement**, le **flou de mouvement**, la **profondeur** (perspective) et la **variante** (un autre tirage).

Chaque image est recalculée depuis le début : le résultat est le même dans l'aperçu et à l'exportation, et une
particule ne « saute » pas quand on change le débit au cours du temps.

## Page web interactive

**Fichier > Exporter en page web interactive…** : un seul fichier **.html** avec l'animation (au format Lottie) et
son petit lecteur, à ouvrir dans un navigateur ou à mettre tel quel sur un site. Elle **se joue** :

- **au chargement de la page** (en boucle si on veut) ;
- **quand elle apparaît à l'écran** (en boucle, ou une seule fois) ;
- **au survol de la souris** : elle avance, et revient en arrière quand la souris s'en va (un bouton animé) ;
- **au clic** : aller puis retour à chaque clic ; ou, avec des **arrêts** (ex. « 1 ; 2,5 »), d'une étape à la
  suivante à chaque clic, puis retour au début (des états : menu fermé / ouvert…). Elle se commande aussi au
  clavier (Entrée, Espace) ;
- en **suivant le défilement** de la page : du début quand elle entre par le bas à la fin quand elle sort par le
  haut ;
- en **suivant la souris**, de gauche à droite.

**Fond transparent** : sans le fond de la composition, pour se poser sur la couleur du site. Si l'ordinateur de la
personne demande moins de mouvements (réglage d'accessibilité), la page montre l'image finale sans animer. Ce que
Lottie ne sait pas faire (effets, vidéos, 3D…) est signalé, comme pour l'export Lottie.

## Scripts

Un script est un petit programme en **JavaScript** (fichier .js) qui fait en un clic un travail répétitif : décaler
cinquante calques, créer un compte à rebours, placer des éléments au hasard… Menu **Scripts** :

- **Exemples** : trois scripts livrés (calques en escalier, compte à rebours, placer au hasard) ;
- **Mes scripts** : les fichiers .js du dossier *Documents\Pixane Motion\Scripts* ;
- **Ouvrir le dossier des scripts** : l'ouvre, avec une copie des exemples à modifier librement ;
- **Lancer un script…** : un fichier .js pris ailleurs.

La première ligne du fichier donne son nom dans le menu : `// Nom français | English name`. Un script travaille sur
une copie du projet : s'il s'arrête sur une erreur, rien n'est changé (le message dit laquelle et à quelle ligne) ;
s'il réussit, **Ctrl+Z** annule tout son travail d'un coup. Une boucle sans fin est arrêtée au bout de 20 s.
N'utilisez que des scripts dont vous connaissez l'auteur.

Ce que le script peut faire, avec l'objet `motion` (un calque est désigné par son identifiant ou son nom) :

| Fonction | Rôle |
|---|---|
| `motion.temps()` | temps de la tête de lecture (secondes) |
| `motion.composition()` | `{id, nom, largeur, hauteur, ips, duree}` |
| `motion.calques()` | liste `{id, nom, genre}`, du haut vers le bas |
| `motion.choisis()` | identifiants des calques choisis |
| `motion.proprietes(calque)` | noms des propriétés (`position`, `echelle`, `rotation`, `opacite`…) |
| `motion.valeur(calque, propriété, temps?)` | valeur (nombre ou tableau) |
| `motion.poser(calque, propriété, valeur, temps?)` | change la valeur (ou la clé à ce temps) |
| `motion.cle(calque, propriété, temps, valeur, vitesse?)` | image clé ; vitesse : `lineaire`, `douce`, `entree`, `sortie`, `rebond`, `elastique`, `maintien` |
| `motion.effacerCles(calque, propriété)` | enlève l'animation |
| `motion.lire(calque, champ)` / `motion.regler(calque, champ, valeur)` | `nom`, `texte`, `couleur`, `visible`, `entree`, `sortie`, `debut`, `police`, `parent` |
| `motion.nouveauCalque(genre, nom?)` | `couleur`, `texte`, `forme`, `nul`, `dessin`, `camera` ; rend l'identifiant |
| `motion.dupliquer(calque)` / `motion.supprimer(calque)` | copie / enlève un calque |
| `motion.decaler(calque, secondes)` | tout le calque plus tard (clés comprises) |
| `motion.comportement(calque, nom, temps?)` | ajoute un comportement (`Flotter`, `Battement`…) |
| `motion.prereglage(nom, [calques], temps?)` | pose un préréglage de la galerie (`Or massif`, `Flash blanc`…) |
| `motion.choisir([calques])` | calques choisis à la fin |
| `motion.ecrire(texte)` | message affiché à la fin |
| `motion.projetJson()` / `motion.remplacerProjet(objet)` | tout le projet (format .pixmot), pour les cas avancés |

Exemple : `motion.cle("Titre", "opacite", 0, 0); motion.cle("Titre", "opacite", 1, 100, "douce");`

## Dessins SVG et animations Lottie

**Fichier > Importer…** (ou glisser le fichier) accepte aussi :

- un **dessin SVG** (.svg) : Pixane Motion demande **Formes modifiables** ou **Image**. En formes, chaque élément
  dessiné (chemins, rectangles, cercles, ellipses, lignes, polygones) devient un calque de **forme tracée à la plume**,
  avec son remplissage, son contour, son dégradé (deux couleurs) et son opacité ; les groupes et leurs rotations sont
  appliqués, les textes deviennent des calques de texte. Le tout arrive dans une nouvelle composition à la taille du
  dessin (un petit dessin, une icône, est agrandi pour rester net). Chaque forme s'anime ensuite comme les autres
  (trait qui se dessine, modificateurs, morphose…).
- une **animation Lottie** (.json exporté de Bodymovin, d'un site d'animations ou de Pixane Motion lui-même) : chaque
  calque devient un calque modifiable, **avec ses images clés et leurs vitesses** : formes (tracés, rectangles,
  ellipses, étoiles, tracé partiel, coins arrondis), couleurs unies, images (même incluses dans le fichier), textes,
  objets nuls, parents, masques, caches et compositions imbriquées. Une couleur animée devient l'effet « Remplir
  d'une couleur » animé.

Ce qui n'a pas d'équivalent est signalé à la fin de l'import (fenêtre « À savoir ») : dégradés à plus de deux couleurs
(la première et la dernière sont gardées), répéteurs (utilisez **Copies**), fusion de tracés, inclinaison, animations du
texte de Lottie, motifs et découpes SVG, éléments SVG réutilisés (use).

## Modèle de titre pour Pixane Video

**Fichier > Enregistrer comme modèle de titre pour Pixane Video…** : la composition ouverte (avec tout le projet) est
rangée, avec une vignette, dans le dossier commun de la Suite (`%LOCALAPPDATA%\Pixane\modeles-titres`). Dans Pixane
Video, **Montage > Titres de Pixane Motion…** la montre ; un double-clic la pose à la tête de lecture. Les **valeurs
publiées** (bouton « Publier une valeur » d'un calque : texte, couleurs, place…) se règlent alors dans Pixane Video, sans
ouvrir Pixane Motion : un même générique ou bandeau resservira pour chaque vidéo. Un modèle du même nom est remplacé
(Pixane Motion le demande).

Le modèle est **un seul fichier** : ses images, sons et vidéos sont rangés dedans (100 Mo en tout), on peut donc le donner
à quelqu'un, qui l'ajoute dans Pixane Video par **Ajouter un modèle…**. Pour un bandeau facile à remplir, publiez le
**logo**, la **police**, les **couleurs** et les **champs** du texte (voir « Valeurs publiées »).

## Affiche ou PSD : calques et animation automatique

**Fichier > Importer un PSD en calques…** (ou un .psd glissé, puis **Chaque calque**) : chaque calque du document
Photoshop devient une image à sa place, dans une nouvelle composition à la taille du document (posée dans la
composition ouverte ; double-clic dans PROJET pour l'ouvrir). Gardés : noms, opacité, calques cachés (et ceux des
groupes cachés), modes de fusion courants. Documents en 8 bits, RVB ou niveaux de gris. Les calques de réglage et
les effets de Photoshop ne sont pas repris ; les textes arrivent en image.

**Animation > Animer automatiquement (affiche, PSD)** : chaque élément de la composition reçoit une entrée, dans
l'ordre de lecture (de haut en bas, de gauche à droite), l'une après l'autre à partir de la tête de lecture :

- le **fond** (qui couvre presque toute l'image) apparaît en fondu puis fait un lent zoom ;
- un **texte** : lettres qui montent ;
- un **petit élément** (logo, pastille) : arrive en rebond ;
- un **grand élément** : glisse depuis le bord le plus proche, en fondu.

Ce qui est déjà animé n'est pas touché ; avec plusieurs calques choisis, seuls ceux-là sont animés. Tout se
modifie ensuite comme d'habitude (images clés), ou Ctrl+Z.

## Vidéos et sons

**Fichier > Importer…** (Ctrl+I) accepte les images, les **vidéos** (MP4, MOV, MKV, WebM, AVI, MXF, MTS, WMV, GIF
animé…) et les **sons** (WAV, MP3, M4A, FLAC, Ogg, Opus, AIFF…). Chaque fichier devient un calque, posé au début de la
composition :

- une **vidéo** s'affiche image par image, au bon temps, même en reculant ; les vidéos filmées au téléphone sont
  remises droites, et la **transparence** des vidéos ProRes 4444, WebM VP9 / VP8, QuickTime Animation est gardée ;
- un **son** n'a pas d'image : il apparaît dans la ligne de temps, sans transformation.

Le groupe **Son** des PROPRIÉTÉS règle le **Volume** en dB (0 = tel quel, −60 = muet, jusqu'à +24) ; il s'anime avec
le chronomètre, pour faire monter ou descendre le son. Le volume d'une composition imbriquée règle tout son son.
**Son actif** coupe ou rend le son d'un calque. Le son est entendu **pendant la lecture** et
mis dans les **exportations**.

Le groupe **Temps** des PROPRIÉTÉS (vidéo, son, composition imbriquée) :

- **Vitesse** en % : 50 % = ralenti de moitié, 200 % = deux fois plus vite. La durée du calque s'adapte (l'image du
  début reste la même) et le son suit, plus grave ou plus aigu ;
- **Lecture inversée** : la partie visible du calque est lue à l'envers, son compris ;
- **Remappage du temps** : le **temps de la source** montré à chaque instant devient une valeur animable, avec deux
  images clés au départ (même mouvement qu'avant). Ajoutez des clés pour un ralenti progressif, un retour en arrière
  ou un arrêt sur image (vitesse « Maintien (saut) ») ;
- **Figer l'image ici** : le calque montre l'image de la tête de lecture pendant toute sa durée.

La barre d'un calque vidéo ou son montre la **forme d'onde** de son son dans la ligne de temps (volume compris : elle
grandit ou rapetisse avec lui) ; elle apparaît quelques instants après l'import, le temps de lire le son.

**Préférences > Aperçu > Calculer la 3D par la carte graphique** (coché au départ) : les objets 3D, leurs ombres et leurs reflets
sont dessinés par la carte graphique, à l'aperçu comme à l'exportation. C'est plusieurs fois plus rapide et l'image est la même.
Si la carte ne convient pas, le processeur prend la suite tout seul.

**Affichage > Décoder les vidéos par la carte graphique** : les vidéos sont lues par la carte graphique au lieu du
processeur. Utile si le processeur est peu puissant ; sur un processeur récent, il est souvent plus rapide de laisser
la case décochée (réglage de départ). S'applique aux vidéos ouvertes ensuite, et aux exportations.

## Piloter Pixane Motion par un assistant IA

Un assistant IA (Claude Code, Claude Desktop ou un autre logiciel compatible **MCP**, un protocole ouvert) peut animer à
votre place : « ajoute le titre Vacances 2026 en jaune, centre-le, fais-le entrer en rebondissant, puis exporte en MP4 ».

- **Édition > Préférences > Intelligence artificielle** : **Brancher à Claude Code**, **Claude Desktop**, **Codex**, **Gemini CLI**
  ou **LM Studio**. Pixane Motion s'inscrit lui-même dans l'assistant (le reste de sa configuration est gardé, avec une copie
  terminée par `.avant-pixane`) et coche **Laisser un assistant IA piloter Pixane Motion** (décoché au départ). Cliquez
  **OK**, puis redémarrez l'assistant. C'est à faire une seule fois. Autre assistant : **Copier le texte d'installation**.
- Encore plus simple : **Scripts > Ouvrir Claude Code (assistant IA)** l'ouvre dans un terminal, déjà branché. Claude Code doit
  être installé (compte Claude nécessaire). Il s'ouvre toujours dans le même dossier, où il retrouve sa mémoire et ses
  conversations : **Dossier de Claude Code**, dans les mêmes Préférences (au départ, le dossier des projets).
- À l'installation, la case **Brancher Pixane Motion aux assistants IA installés sur ce PC** fait la même chose.
- En bas de la fenêtre, la pastille **Assistant IA** : grise (non connecté), orange (il démarre), verte (connecté), rouge (problème).
- Pixane Motion doit être ouvert. Le branchement ne marche que **sur cet ordinateur**, protégé par une clé tirée au hasard.
  Pixane Motion n'envoie rien sur Internet ; ce que vous dites à l'assistant (et les images qu'il regarde) suit les règles de
  l'assistant choisi.
- Il peut : lire le projet, **voir une image** de la composition, ajouter et régler des calques, poser des images clés, des effets,
  des animations prêtes à l'emploi, aligner, répartir, importer ou remplacer un fichier, créer une composition, lancer un script,
  enregistrer et exporter. Il n'annule que **ses propres** changements, ne remplace jamais un fichier existant et n'ouvre pas
  un autre projet si le vôtre n'est pas enregistré.
- **Tout reste sous votre contrôle** : chaque changement va dans l'historique (Ctrl+Z) et dans le panneau **Changements de
  l'assistant**. **Garder** les accepte ; **Tout refuser** remet le projet comme il était avant le premier.

## Projets récents, sauvegarde automatique, Préférences

- **Fichier > Projets récents** : les 12 derniers projets ouverts ou enregistrés.
- **Sauvegarde automatique** : chaque minute (réglable), une copie du projet modifié est gardée. Si Pixane Motion
  ne se ferme pas normalement (plantage, coupure de courant), il propose de la **récupérer** au démarrage suivant ;
  le projet récupéré est à enregistrer.
- **Édition > Préférences** (Ctrl+,) : les rubriques sont à gauche, la page choisie à droite (la fenêtre rouvre sur
  la dernière rubrique vue) :
  - **Affichage** : langue, avec **Traduire Pixane Motion dans une autre langue** qui se déplie en dessous (voir plus
    bas) ; thème ; **police** et **taille du texte** (9 à 28 points ; police vide : Segoe UI, celle de Pixane),
    appliquées tout de suite dans toutes les fenêtres ; **taille de l'interface** (75 à 200 %, elle agrandit tout ; la
    langue et la taille de l'interface changent au prochain démarrage) ;
  - **Aperçu** : qualité de départ de l'aperçu, décodage des vidéos par la carte graphique ;
  - **Dossiers** : projets, exportations, sauvegardes automatiques, travail (avec sa taille et **Vider**) ;
  - **Intelligence artificielle** : **puissance de l'IA**. *Minimum* : processeur et carte graphique limités, environ deux
    fois plus lent, l'ordinateur reste utilisable ; *Normal* : pleine vitesse, les autres logiciels passent d'abord ;
    *Maximum* : le plus rapide, les autres logiciels peuvent ramer. Ce choix vaut pour toute la Suite et change tout de
    suite, même pendant un calcul ;
  - **Sauvegarde** : toutes les 1, 2, 5 ou 10 minutes, ou jamais ; vider la liste des projets récents ;
  - **Mises à jour** : vérifier au démarrage.
- **Pendant un calcul** (rythme de la musique, caméra 3D) : la composition reste consultable, roulette pour zoomer, glisser
  pour la déplacer, défiler dans la ligne de temps. Ce qui modifie le projet attend la fin.
- Les fenêtres de travail ont des boutons **réduire / agrandir / fermer** ; réduire l'une d'elles réduit tout Pixane Motion.

## Langues et traductions

Le français et l'anglais sont complets ; d'autres langues, traduites par des utilisateurs, s'ajoutent d'elles-mêmes à la
liste (**Affichage > Langue** ou Préférences > Affichage) avec leur part traduite (« Nederlands — 87 % ») : un texte
qu'elles n'ont pas encore s'affiche en anglais. Au premier démarrage, Pixane Motion prend la langue de Windows s'il l'a,
sinon l'anglais. Le guide et la licence restent en français ou en anglais (en anglais pour les autres langues).

**Traduire Pixane Motion dans votre langue**, sans savoir programmer : **Préférences > Affichage > Traduire Pixane
Motion dans une autre langue** (cliquez sur ce titre pour le déplier)
1. Choisissez votre langue, puis **Créer le fichier de traduction…** : un classeur Excel (.xlsx) à trois colonnes,
   Français, English et Traduction (sur fond jaune), qui s'ouvre aussi dans LibreOffice ou Google Sheets. Une langue déjà
   commencée est reprise : vous complétez au lieu de repartir de zéro.
2. Remplissez la colonne **Traduction**. Gardez tels quels les repères **%1**, **%2**… et le **&** qui souligne la
   lettre d'un menu ; laissez la première ligne comme elle est (elle garde le code de la langue).
3. **Charger une traduction pour l'essayer…** : les textes abîmés sont écartés (il le dit) ; au prochain démarrage, votre
   langue s'affiche avec « (traduction en essai) », **sur ce PC seulement**. **Retirer les traductions en essai**
   revient aux langues livrées.
4. Envoyez le classeur en pièce jointe d'une **Issue** sur la page GitHub de Pixane Motion : il sera ajouté dans une
   prochaine version, et vous figurerez d'office parmi les **aidants** (« À propos » et page GitHub), sous le nom ou le
   pseudo de votre choix (jamais votre adresse e-mail). Un fichier à moitié rempli est utile aussi. Seul l'auteur
   ajoute les traductions au logiciel.

## Aide

Menu **Aide** : ce **guide** (chapitres à gauche, recherche en haut), **Raccourcis** (F1), **Rechercher une mise à
jour** (sur demande, ou au démarrage si la case est cochée : la nouvelle version est téléchargée, sa signature
vérifiée, puis installée à la fermeture), **À propos** (licence, éléments tiers, page du projet).

## Journal de fonctionnement

**Aide > Journal de fonctionnement…** : ce que fait Pixane Motion, jour par jour (avec son exportation), dans
`%LOCALAPPDATA%\Pixane\logs`. Toujours actif, il note l'essentiel : démarrage et fermeture (version, Windows, langue,
processeur, mémoire, carte graphique), projets ouverts et enregistrés, imports, exportations (durée, réussite ou
échec), mises à jour, chaque message d'erreur affiché et les erreurs de lecture des vidéos. Si Pixane Motion
**plante**, ou si sa fenêtre **ne répond plus** pendant 10 secondes, il y écrit où en était chacun de ses fils de
calcul. Gardé **60 jours et 50 Mo** au plus. **Rien de personnel**, même dans le fichier : chemins, adresses, noms entre
guillemets, noms de fichiers, nom de votre compte et du PC sont remplacés par `<chemin>`, `<adresse>`, `<nom>` ; un
projet est désigné par un repère anonyme (« projet #3fa2 »). **Rien n'est envoyé** tout seul.

La fenêtre montre les lignes, la plus récente en haut, les **erreurs en rouge** et le détail en gris, avec des cases
par partie du logiciel, **Détail technique**, **Erreurs seulement**, une période (aujourd'hui, 7, 30 ou 60 jours) et une
recherche (Ctrl+F) ; elle suit les nouvelles lignes en direct, et une ligne choisie s'affiche en entier en bas.

- **Mode dépannage** (case en bas, jusqu'à la fermeture de Pixane Motion) : note aussi chaque commande avec sa touche,
  son menu ou son bouton, la réponse donnée aux questions, chaque fichier importé avec sa sorte et sa taille (jamais son
  nom), les blocages de la fenêtre de plus d'1,5 seconde, la mémoire toutes les 5 minutes, les messages de FFmpeg et, à
  l'activation, l'environnement et les réglages enregistrés. Sur une journée, le détail s'arrête à 25 Mo.
- **Signaler un bug…** : prépare une fiche (résumé, étapes pour reproduire, résultat obtenu et attendu, fréquence,
  environnement, réglages, journal replié), la copie dans le presse-papiers et ouvre la page « New issue » de GitHub
  avec la fiche dedans (si elle est trop longue, collez la fiche complète avec Ctrl+V). Vous relisez et cliquez
  vous-même sur « Create » : rien n'est envoyé sans vous.

**Où voir ce qui s'est passé ?** Aide > Journal de fonctionnement, case **Erreurs seulement**. **J'ai trouvé un bug** :
allumez le mode dépannage, refaites ce qui provoque le problème, puis **Signaler un bug…**.

**Aide > Préparer un rapport pour l'auteur…** : un fichier .zip sur le **Bureau**, avec ce que vous écrivez (ce qui s'est
passé, votre avis), la description du PC (Windows, processeur, mémoire, cartes graphiques et pilotes, écrans,
logiciels Pixane installés) et les journaux des 7 derniers jours : logiciels de la Suite, installateurs, moteur IA.
Ni vidéo, ni projet ; le nom de votre compte Windows et celui du PC sont remplacés. **Rien n'est envoyé** : ouvrez-le
pour le lire, puis envoyez-le vous-même (courriel, messagerie, ou joint à une Issue sur GitHub).

## Aligner, répartir, repères

- **Aligner** (PROPRIÉTÉS, carte **Position et taille**, ou **Calque > Aligner**) : à gauche, au milieu, à droite, en haut, en bas, ou **au centre
  exact** (Ctrl+Maj+E). Par rapport à la composition, ou les calques choisis entre eux.
- **Répartir** : le même espace entre trois calques choisis ou plus, en largeur ou en hauteur.
- **Calque > Ajuster à la composition** : en entier, remplir (les bords dépassent) ou étirer (déforme).
- **Réinitialiser** (dans Transformation, ou le menu Calque) : tout, ou une seule valeur.
- Les **petites flèches** des champs (et la molette) changent aussi la valeur ; les durées avancent de 0,1 seconde.
- **Tirer une valeur** à la souris, à gauche ou à droite, la change (Maj : dix fois plus vite ; Ctrl : plus précis). Un clic simple permet de
  l'écrire.
- **Coins d'un calque**, dans l'image : la taille garde ses proportions ; avec **Ctrl**, largeur et hauteur changent séparément.
- **Règle du temps** : chaque seconde est numérotée (le nombre est au-dessus de son trait), chaque demi-seconde marquée d'un trait (s'il y a une image à cet endroit). En agrandissant (Ctrl + roulette), les
  parties de seconde apparaissent entre les deux, seulement là où il y a une image, donc là où la tête de lecture peut s'arrêter :
  0,25 – 0,50 à 24 images par seconde, 0,20 – 0,40 à 25, 0,10 – 0,20 à 30 ; de tout près, chaque image. En affichage « Secondes et images », ce sont les images, jusqu'à une
  par une : « 4 s 20 i » veut dire 4 secondes et 20 images.
- **Choisir plusieurs calques** dans la ligne de temps : clic sur le premier, **Maj + clic** sur le dernier (tous ceux entre les
  deux) ; **Ctrl + clic** en ajoute ou en retire un.
- **Plusieurs calques choisis** : une valeur changée dans Transformation (ou l'opacité) change pour tous. Pour la position, seulement en
  largeur ou en hauteur : chacun garde l'autre.
- **P**, **S**, **R**, **T**, **A** : la ligne de temps ne montre que la position, l'échelle, la rotation, l'opacité ou le point d'ancrage des
  calques choisis. La même touche replie.
- **Outils de la souris** (menu Affichage) : **V** choisir et déplacer, **H** main (déplacer la vue), **Z** zoom (entourez une partie de l'image ;
  clic : plus près, Alt + clic : plus loin), **W** rotation (tirez n'importe où ; Maj : par 15°), **Q** rectangle et **Maj+Q** ellipse (tirez dans l'image : un masque
  sur le calque choisi, ou une nouvelle forme si aucun calque n'est choisi ; Maj : carré, cercle), **Y** point d'ancrage (tirez-le dans l'image : le calque ne bouge pas ; il se colle au milieu et aux
  coins, Ctrl : libre). Échap revient à V. **Ctrl+Alt+Origine** : point d'ancrage au milieu du calque.
- **Maj** en tirant la tête de lecture ou un bord de la zone de travail : elle se colle aux images clés, aux bords des calques, aux marqueurs.
- **Clic droit sur une valeur** : la copier, la coller sur un autre calque, la réinitialiser, effacer toutes ses images clés.
- **Échelle** : le maillon garde les proportions ; relâchez-le pour changer seulement la largeur ou la hauteur.
- **Affichage > Règles et repères** (Ctrl+R) : **tirez depuis une règle** pour poser un repère, tirez-le pour le déplacer, ramenez-le
  sur la règle pour l'enlever. **Verrouiller les repères**, **Enlever tous les repères**.
- **Accrochage (aimant)** (Ctrl+Maj+A) : un calque glissé se colle aux bords et au milieu de l'image, aux repères et aux autres
  calques ; des traits roses le montrent. Aussi dans la ligne de temps. **Ctrl** pendant le geste : sans aimant.
- **Grille des tiers** et **Zones de sécurité des titres** : seulement dans l'aperçu, jamais exportées.
- **Flèches** du clavier (dans l'image) : un pixel ; avec **Maj** : dix.

## Placer à la souris

Dans la visionneuse, un clic choisit le calque sous la souris (Ctrl+clic : plusieurs).
- **glisser** le calque le déplace (**Maj** : seulement horizontalement ou verticalement) ;
- **glisser un coin** l'agrandit ou le réduit ;
- **glisser le rond au-dessus** le fait tourner (**Maj** : par 15°) ;
- la **roulette**, **Ctrl+=** et **Ctrl+-** zooment à l'endroit de la souris ; **bouton du milieu** (ou **Alt** + glisser) déplace la vue.

Le petit rond barré d'une croix est le **point d'ancrage** : le calque tourne et grandit autour de lui.

**Trajectoire** : quand la position est animée, son chemin est dessiné en pointillés, avec un petit carré par image
clé.
- **glisser un carré** déplace ce point du chemin (si le calque est posé dessus à un autre moment, c'est le calque
  qu'on tire : une nouvelle image clé) ;
- **Ctrl + glisser un carré** en tire deux **poignées** : le chemin devient un **arc** (une balle qui rebondit, une
  lettre qui saute) ; on le parcourt à vitesse régulière ;
- **glisser une poignée** courbe le chemin (les deux poignées restent alignées ; maintenir **Alt** pendant qu'on
  tire pour les régler à part : un angle net, comme un rebond) ;
- **double-clic sur un carré** : retour au trait droit.

Case **S'orienter le long de la trajectoire** (PROPRIÉTÉS, carte **Calque**) : le calque tourne dans le sens de son
mouvement (voiture, flèche, avion) ; sa propre rotation s'y ajoute.

## Animer : les images clés

Une **image clé** retient une valeur à un moment ; entre deux images clés, Pixane Motion calcule le mouvement.

1. Placez la tête de lecture au début (clic sur la règle du temps).
2. Dans PROPRIÉTÉS, cliquez sur le **chronomètre** d'une valeur (position, échelle, rotation, opacité, taille…) :
   une première image clé est posée.
3. Avancez la tête de lecture, puis changez la valeur (dans PROPRIÉTÉS ou à la souris dans la visionneuse) : une
   deuxième image clé est posée toute seule.
4. **Espace** lit l'animation.

- **Animation > Enregistrer un mouvement à la souris** : appuyez sur un calque dans l'image et bougez ; le temps
  avance pendant que vous bougez et la position suit la main. Relâchez pour arrêter (une seule étape d'Annuler).
  Les images clés inutiles sont retirées et la trajectoire est arrondie.
- **Animation > Lisser les images clés choisies** : adoucit un mouvement tremblé (au moins trois losanges choisis ;
  recommencez pour lisser davantage).
- Le bouton **◆** pose une image clé au temps courant (ou l'enlève s'il y en a une) ; **‹ ›** vont à la précédente
  ou à la suivante. **Animation > Image clé ici** (K) en pose une sur toutes les valeurs animées du calque.
- Un nouveau clic sur le chronomètre **arrête l'animation** (la valeur vue à ce moment est gardée).
- La **couleur d'un effet** (teinte, contour, ombre, lueur…) s'anime de la même façon : chronomètre, puis une autre
  couleur à un autre moment. La case montre la couleur du moment où vous êtes.
- Dans la ligne de temps (calque déplié), chaque image clé est un **losange** : clic pour le choisir (Ctrl : en
  ajouter), **glisser** pour changer son moment, rectangle à la souris pour en choisir plusieurs, **double-clic**
  dans une ligne pour en ajouter une, **Suppr** pour supprimer les losanges choisis.
- La **trajectoire** de la position est dessinée dans la visionneuse (pointillés, un point par image, un carré par
  image clé).

### Feuille d'exposition : régler le temps de plusieurs clés

- **Affichage > Feuille d'exposition** (U) : la ligne de temps ne montre plus que les valeurs animées, de tous les
  calques (même fermés). Un appui de plus revient à la vue complète.
- Sur la ligne d'un calque, un **petit losange** résume chaque moment où il a des images clés : un clic les choisit
  toutes (Ctrl : en ajouter), on peut alors les glisser ensemble.
- **Alt + glisser** des losanges choisis : les **étirer** ou les **resserrer** depuis le premier (l'animation devient
  plus lente ou plus rapide). **Animation > Étirer ou resserrer…** le fait avec un pourcentage précis.
- **Ctrl+C / Ctrl+V** : copie les losanges choisis et les colle à la **tête de lecture** (sur le calque choisi s'ils
  venaient d'un seul calque) ; sans losange choisi, copie et colle les **calques**.
- **Animation > Inverser le temps des images clés choisies** : le mouvement est joué à l'envers (vitesses comprises) ;
  pratique pour faire une sortie à partir d'une entrée.
- **Animation > Répartir régulièrement** : espace les losanges choisis de façon égale entre le premier et le dernier.
- **Alt+← / Alt+→** : image clé précédente / suivante (des calques choisis, sinon de tous).

### Vitesse

Clic droit sur un losange (ou **Animation > Vitesse des images clés choisies**) :
- **Linéaire** : vitesse constante ;
- **Douce** (F9) : démarre et arrive en douceur (le plus naturel) ;
- **Démarrage doux** / **Arrivée douce** : douceur d'un seul côté ;
- **Rebond** : dépasse l'arrivée puis revient ;
- **Élastique** : recule un peu avant de partir, puis rebondit ;
- **Maintien** : la valeur reste fixe, puis saute d'un coup à l'image clé suivante.

Les losanges en rond sont « doux », les carrés « maintien ».

### L'éditeur de courbes

Onglet **COURBES**, à côté de la LIGNE DE TEMPS : il montre la valeur choisie dans la ligne de temps (clic sur son nom
ou sur une de ses images clés).

- **Valeur** : chaque composante (x en orange, y en vert…) dans le temps. Tirer une **clé** change son temps et sa
  valeur (Maj : le temps seul, Ctrl : la valeur seule) ; tirer une **poignée** (rond au bout d'un trait) change la
  forme de la courbe : départ sec et arrivée douce, ou l'inverse.
- **Vitesse** : la progression de 0 à 100 % d'une clé à la suivante, la même pour x et y. Une poignée au-dessus de
  100 % fait dépasser l'arrivée puis revenir (rebond).
- **Double-clic** : nouvelle image clé sur la courbe. **Clic droit** sur une clé : vitesse vers la suivante,
  supprimer (ou touche Suppr). **Roulette** : zoom du temps, **Ctrl + roulette** : zoom des valeurs, **F** ou
  **Tout voir** : tout montrer. Clic ailleurs : déplace la tête de lecture.

## Animer le texte lettre par lettre

Sur un calque de texte, le bouton **Animer le texte** (PROPRIÉTÉS, carte **Animations**) ajoute une animation :

- **Entrée** ou **Sortie** puis un préréglage : fondu lettre par lettre, machine à écrire, lettres qui montent,
  qui tombent, qui tournent, zoom, flou de cinéma, lettres au hasard, glissé depuis la gauche, mot par mot (avec ou sans élan), ligne
  par ligne. L'entrée part de la tête de lecture (ou du début du calque) et dure au plus 1,5 s ; la sortie finit à
  la fin du calque. Déplacez ou modifiez ensuite ses images clés comme les autres ;
- **Animation vide** : à régler soi-même.

Chaque animation a une **sélection** : **Début**, **Fin** et **Décalage** (en % des lettres, des mots ou des
lignes, choix **Par**). Les valeurs **Position**, **Échelle**, **Rotation**, **Opacité**, **Flou**, **Couleur** (et
sa force) s'appliquent pleinement aux unités sélectionnées, autour de leur centre. La **forme** de la sélection :
nette (à moitié sur les bords), rampe montante ou descendante (les unités passent l'une après l'autre en se
chevauchant), triangle, arrondie, **vague** (répétée sur tout le texte : l'écart entre Début et Fin donne la
longueur de la vague ; animez le **Décalage** pour qu'elle coure). **Ordre** : du début, de la fin, du milieu vers les bords, au hasard (avec un
**tirage** à changer). **Mouvement doux** adoucit le départ et l'arrivée de chaque lettre ; **Unités entières**
prend une lettre entièrement ou pas du tout. Plusieurs animations s'additionnent.

**Douceur, effet plein** et **Douceur, texte normal** (de -100 à 100 %, animables) dosent l'élan de chaque lettre, mot ou
ligne : 100 = très doux, 0 = régulier, -100 = vif. « Effet plein » est le côté où le texte est caché ou déplacé, « texte
normal » celui où il est à sa place. Pour une arrivée vive qui se pose en douceur : -50 et 100. Elles remplacent
« Mouvement doux » dès qu'une des deux n'est pas à 0. Le préréglage **Mot par mot, avec élan** les utilise.

**Expression** (sous les cases) : une petite formule donne la part de chaque unité, en % : `textIndex` (son numéro,
1, 2…), `textTotal` (leur nombre), `selectorValue` (la valeur de la forme), `time`, et tout ce que permettent les
expressions (`wiggle`, `random`…). Par exemple `50 + 50 * Math.sin(time * 4 - textIndex * 0.6)` : une vague qui
court sans fin ; `textIndex % 2 ? 100 : 0` : une lettre sur deux. Une formule fausse s'écrit en rouge.

**Texte sur un tracé** : dessinez un masque sur le calque de texte avec la **plume** (touche G, le texte choisi ;
laissez-le ouvert avec Entrée, ou fermez-le pour un cercle), puis choisissez-le dans PROPRIÉTÉS > **Sur un tracé**.
Les lettres suivent le tracé, tournées selon sa pente (ce masque ne découpe plus le texte). **Position sur le
tracé** (%, animable) fait glisser le texte le long du tracé ; **Dans l'autre sens** le pose de l'autre côté. Les
animations lettre par lettre, l'alignement et l'espace entre les lettres continuent de s'appliquer. Sur une ellipse,
le tracé part du haut : 50 % centre le texte en haut.

**Opacité du remplissage** et **Opacité du contour** règlent l'un sans l'autre. Le préréglage **Contour puis
remplissage** (menu Animer le texte) montre d'abord le texte en contour seul, puis remplit chaque lettre l'une après
l'autre (le contour est activé s'il ne l'était pas).

**Police variable** (case dans PROPRIÉTÉS, sous la taille du texte) : avec une police variable comme **Bahnschrift**
ou **Segoe UI Variable** (livrées avec Windows), la **Graisse** (100 fin … 900 très gras) et la **Largeur des
lettres** s'animent en douceur. Une animation du texte peut aussi changer la **Graisse** lettre par lettre (une
vague de lettres qui s'épaississent). Avec une police ordinaire, la graisse passe d'un palier à l'autre.

Effet **Reflet** (Ajouter un effet > Styles de calque) : une copie retournée sous le texte, qui s'efface (écart,
opacité, longueur du fondu, flou).

## Comportements : bouger sans images clés

Bouton **Comportements** (PROPRIÉTÉS, carte **Animations**) : le calque bouge tout seul, à partir de la tête de lecture.

| Comportement | Ce qu'il fait |
|---|---|
| Osciller | va et vient de gauche à droite |
| Flotter | monte et descend doucement, avec un léger tremblement |
| Balancer | se balance comme un pendule |
| Battre | grossit et rapetisse comme un cœur |
| Clignoter | s'efface à moitié deux fois par seconde |
| Trembler | bouge un peu au hasard |
| Secousse | tremblement fort (choc, séisme) |
| Tourner | tourne sans s'arrêter |
| Dériver | glisse lentement |
| Grandir | grossit lentement |
| Tomber | tombe de plus en plus vite |
| Lancer | part vers le haut puis retombe |

Chaque comportement a sa ligne dans la carte **Animations** : **amplitude** (ou vitesse, accélération), **fréquence** (allers-retours
par seconde), **forme** (sinus doux, triangle, carré qui saute, dent de scie), **phase**, **tirage** (un autre
tremblement), **début**, **fin** (« jusqu'au bout »), **arrivée douce**, **Actif**, **Retirer**. Il s'ajoute aux images
clés : on peut animer une position et la faire trembler en plus.

**Modulateur sur une valeur** (dans le même menu) : osciller, trembler, vitesse constante ou accélération sur
**n'importe quelle valeur** du calque, effets et animations du texte compris (par exemple faire trembler la force d'une
lueur, ou faire tourner le décalage d'une animation du texte).

## Au rythme de la musique

1. Choisissez le calque de la musique (un son, ou une vidéo avec du son), puis **Composition > Trouver le rythme de la
   musique** : les temps apparaissent en petits traits sur la règle du temps (plus longs au début de chaque mesure).
2. **Animation > Caler les images clés choisies sur les temps de la musique** : chaque losange choisi va sur le temps
   le plus proche.
3. **Comportements > Battre au rythme de la musique** : le calque grossit d'un coup à chaque temps, puis revient.
   Réglages : **Amplitude**, **Retombée** (temps pour revenir), **Un temps sur** (2 : un temps sur deux, 4 : une fois
   par mesure). Le modulateur **Au rythme de la musique** fait de même sur n'importe quelle valeur (opacité, rotation,
   lueur…).

Tout est calculé sur l'ordinateur. Si la musique change, refaites « Trouver le rythme » : les comportements suivent.

## Dessin image par image

**Calque > Nouveau > Dessin (image par image)** (Ctrl+Maj+B) : tant que ce calque est choisi, le bouton gauche
**dessine dans l'image** (Ctrl + clic : choisir ou déplacer un autre calque). Chaque trait va dans le dessin de
l'image de la tête de lecture ; un dessin reste affiché jusqu'au dessin suivant (un trait blanc par dessin sur la
ligne de temps).

- Avancez d'une ou deux images (Page suivante) et dessinez la suivante : c'est l'animation traditionnelle.
- **Pelures d'oignon** : le dessin d'avant apparaît en rouge, celui d'après en vert, seulement dans l'aperçu.
- PROPRIÉTÉS > Dessin : **couleur**, **épaisseur**, **outil** (pinceau, gomme qui efface le dessin seulement, tampon de
  clonage), **douceur** du bord, **Image vide ici**,
  **Copier le dessin ici** (pour le modifier un peu), **Enlever ce dessin**. Ctrl+Z retire le dernier trait.
- Le calque se déplace, s'anime et reçoit des effets comme les autres (par exemple une lueur sur des traits
  dessinés par-dessus une vidéo).

### Peindre sur une vidéo ou une image (pinceau, tampon de clonage, gomme)

Pour retoucher une vidéo image par image (cacher un fil, une tache, un reflet…) : choisissez le calque vidéo ou image,
puis PROPRIÉTÉS > **Peinture** > cochez **Peindre sur ce calque**. Le bouton gauche peint alors directement sur son
image (Ctrl + clic : choisir ou déplacer le calque).

- **Outil** : **Pinceau** (couleur), **Gomme** (rend le calque transparent sous le trait), **Tampon de clonage**
  (recopie une autre partie de l'image). **Douceur** : bord net (0 %) ou fondu.
- Tampon : **Alt + clic** sur l'endroit à recopier (une croix le montre), puis peignez là où il faut cacher quelque
  chose ; le décalage reste le même pour les traits suivants (il se règle aussi à la main). **Source : temps** prend
  la source dans une autre image de la vidéo, par exemple −0,5 s, quand l'élément à cacher n'était pas encore là.
- Chaque image peinte reste jusqu'à la suivante, comme pour le dessin : avancez d'une image et faites **Image vide
  ici** pour repartir de l'image d'origine, ou **Copier le dessin ici** pour garder les traits et les ajuster.
- Le tampon recopie toujours l'image d'origine (pas ce qui est déjà peint).

## Modules d'effets OpenFX

Pixane Motion charge les **modules OpenFX** (norme ouverte d'effets d'image, fichiers `*.ofx.bundle`) installés sur
l'ordinateur, dans `C:\Program Files\Common Files\OFX\Plugins` et dans les dossiers de la variable d'environnement
`OFX_PLUGIN_PATH`. Chaque effet trouvé apparaît dans **Ajouter un effet**, famille **OpenFX** ; ses réglages
(nombres, cases, listes, couleurs) s'animent comme les autres.

- **Aide > Modules OpenFX…** montre les dossiers lus et les modules pris (ou la raison s'ils ne le sont pas).
- Sont pris les effets qui transforment une image (« filtres »), en 8 bits ou en couleurs flottantes. Les
  générateurs, transitions, effets à plusieurs entrées ou à dessin dans l'aperçu ne le sont pas encore.
- Un module qui plante est mis de côté : l'image reste telle quelle. Vérifiez la licence de chaque module :
  certains sont payants ou réservés à un logiciel.

## Données : textes et graphiques depuis un tableau

Enregistrez un tableau en **CSV** (Excel ou LibreOffice : Enregistrer sous > CSV ; point-virgule, virgule ou
tabulation, accents d'Excel compris). La première ligne donne les noms des colonnes.

- **Dans un texte** : PROPRIÉTÉS > Texte > **Données (CSV)…**, puis écrivez `{nom de colonne}` dans le texte (ou
  **Insérer un champ**). **Ligne des données** choisit la ligne affichée ; animez-la (1 à 0 s, 10 à 5 s) : le texte
  passe d'une ligne à l'autre et **les nombres comptent** (1 250 → 980, décimales et virgule gardées). Un champ
  inconnu reste écrit tel quel.
- **Graphique à barres** : Calque > Nouveau > **Graphique à barres (données CSV)…**, choisissez la colonne des noms
  puis celle des valeurs (60 lignes au plus). Une composition est créée : une barre par ligne qui monte l'une après
  l'autre à partir du temps de la tête de lecture, sa valeur qui compte au-dessus et son nom dessous. Double-cliquez
  dessus pour changer les couleurs, les tailles ou les temps.

## Copies : le duplicateur

Dans PROPRIÉTÉS, carte **Calque**, case **Dupliquer le calque** : le calque est dessiné plusieurs fois.

- **Disposition** : **en ligne** (nombre de copies, écart en x et y d'une copie à la suivante), **en grille**
  (colonnes, lignes, écart ; centrée sur le calque), **en cercle** (nombre, rayon, place de la première copie ; chaque
  copie peut être tournée selon sa place).
- D'une copie à la suivante : **rotation**, **échelle**, **opacité** en plus (négative : de plus en plus pâle) et
  **retard** : chaque copie refait l'animation du calque un peu plus tard (cascade, vague, spirale).
- Ces valeurs s'animent (chronomètre) et peuvent recevoir un comportement (par exemple faire osciller le rayon).
- Les masques et les effets du calque s'appliquent à l'ensemble des copies.

## Styles de calque

Dans **Ajouter un effet > Styles de calque** :

- **Contour** : un trait autour de la forme (texte, logo, image détourée), **extérieur**, **centré** ou **intérieur**,
  avec épaisseur, couleur et opacité ; coins arrondis.
- **Lueur intérieure** : la couleur entre par les bords, vers l'intérieur.
- **Ombre intérieure** : comme si la forme était creusée (direction, distance, douceur).
- **Biseau et relief** : bords bombés, éclairés d'un côté et sombres de l'autre (taille, profondeur, direction et
  hauteur de la lumière, couleurs et forces de la lumière et de l'ombre) : texte en métal ou en or avec un dégradé.
- **Épaisseur (relief extrudé)** : le calque prend de l'épaisseur, comme des lettres taillées dans un bloc
  (**profondeur**, **direction**, **couleur des côtés** mêlée à la matière du calque, **ombre vers le fond**). À poser
  après les textures et le biseau, avant l'ombre portée : texte de pierre, de métal, logo en relief.
- **Dégradé** : deux couleurs **linéaire**, **radial** ou **conique** (tour complet) sur la forme ; **Décalage** et
  **Angle** s'animent : un dégradé qui défile ou qui tourne (bordure lumineuse d'un bouton).
- **Matière (or, argent, chrome…)** : le calque devient un métal poli : **or**, **argent**, **chrome**, **bronze**,
  **cuivre**, **or rose** ; **relief** (taille du biseau), **direction de la lumière**, **reflets** (éclat) et
  **bandes de reflet**, mélange avec les couleurs du calque. Idéal pour un titre doré.
- **Ombre longue** : une ombre plate qui s'étire loin dans une **direction** (style graphique « flat ») :
  **longueur**, **couleur**, **opacité**, et **s'efface vers le bout**.

Comme tous les effets, ils s'empilent dans l'ordre (par exemple Dégradé, puis Biseau, puis Contour) et s'animent.

## Valeurs publiées

Une composition (un titre, un générique, un bandeau) peut montrer quelques réglages à l'extérieur, pour la réutiliser
sans l'ouvrir :

1. Dans la composition, choisir un calque, bouton **Publier une valeur** : son **texte**, sa **couleur** ou n'importe
   quelle valeur (position, taille, valeur d'un effet…), puis lui donner un nom (« Titre », « Couleur du bandeau »).
   Se publient aussi : la **police**, la **couleur du contour**, la **deuxième couleur** d'un dégradé, l'**image** d'un calque
   (un logo à remplacer : le nouveau prend la même place sans être déformé) et chaque **champ** d'un texte : avec
   « {Titre} ({Année}) », le titre et l'année se règlent à part ; une année vide enlève aussi les parenthèses.
   **Largeur maximale** (PROPRIÉTÉS du texte) : un texte plus long est réduit pour tenir.
2. Poser cette composition dans une autre : le calque montre un cadre **Réglages de la composition** avec ces valeurs.
   Chaque copie posée peut avoir son propre texte et ses couleurs. **Valeurs d'origine** reprend celles de la
   composition. Une valeur animée garde son animation, simplement décalée.
3. **Composition > Réglages de la composition** : liste des **valeurs publiées** (double-clic pour renommer,
   **Retirer**), et **début protégé** / **fin protégée** : si la composition est posée plus longue ou plus courte
   que sa durée, l'entrée et la sortie gardent leur vitesse, seul le milieu s'étire.

Pixane Video lit aussi ces valeurs : clic droit sur un projet Pixane Motion dans MÉDIAS.

## 3D : calques dans l'espace, caméra

- Cochez **Calque 3D** (PROPRIÉTÉS, carte **Position et taille**) : le calque reste plat, mais il est placé dans l'espace.
  **Profondeur (Z)** l'éloigne (valeur positive) ou le rapproche ; **Rotation X** et **Rotation Y** le penchent et le
  tournent. Les calques 3D sont dessinés du plus loin au plus proche, quel que soit leur ordre dans la liste.
- **Calque > Nouveau > Caméra** : la composition est vue par cette caméra. Animez sa **Position**, sa **Profondeur**
  (avancer, reculer : travelling) et ses rotations ; **Zoom de la caméra** : plus grand, l'image se resserre. Sans
  caméra, un calque 3D à la profondeur 0 garde sa taille, comme un calque ordinaire.
- **Profondeur de champ** (caméra) : les calques 3D loin de la **Distance nette** deviennent flous ; **Flou hors de
  la distance nette** règle la force. Animez la distance nette pour passer d'un plan à l'autre.
- Idée : des photos à des profondeurs différentes et une caméra qui avance doucement : effet de parallaxe, comme une
  histoire racontée avec des photos. Un sol (forme couchée, Rotation X 90°) peut passer sous la caméra.
- La caméra peut avoir un **Parent** (un objet nul) pour la faire tourner autour d'un point.

### Lumières et ombres

**Calque > Nouveau > Lumière** éclaire les **calques 3D** (les calques 2D ne changent pas). Dès qu'il y a une
lumière, ce qu'elle n'atteint pas devient sombre : ajoutez une lumière **ambiante** faible pour déboucher les ombres.

- **Genre** : **ponctuelle** (une ampoule, dans toutes les directions), **projecteur** (un cône vers le point visé,
  bord réglable), **parallèle** (le soleil : mêmes rayons partout), **ambiante** (partout, sans ombre).
- Réglages : **couleur**, **intensité** (plus de 100 % pour une lumière forte), **point visé** (X, Y, Z), **angle du
  cône** et **bord adouci** (projecteur), **portée** (distance où la lumière s'éteint ; 0 : toute distance). Tout
  s'anime ; la lumière se déplace aussi avec sa position et sa profondeur (Z), ou en la liant à un parent.
- Dans l'image, un **petit soleil** montre la lumière et un pointillé le point visé ; cliquez à côté de l'image (aucun calque choisi) pour ne plus les voir.
- **Ombres** : cochez « Fait des ombres » sur la lumière (obscurité et douceur réglables), puis, sur un calque 3D,
  **Projette une ombre** (dans « Matériau ») : sa forme, transparence comprise, fait de l'ombre sur les autres calques
  3D placés derrière lui.
- **Matériau** de chaque calque 3D : reçoit la lumière, projette une ombre, reçoit les ombres, **brillance** (reflets
  de la lumière vers la caméra).

### Relief en volume

Un calque 3D (texte, forme, image avec transparence, composition…) peut prendre une vraie **épaisseur** : dans
PROPRIÉTÉS, groupe **Relief en volume**, réglez **Épaisseur en volume** (en pixels, vers l'arrière). Ses côtés et son
dos sont dessinés en perspective : quand la caméra tourne autour, ou quand le calque pivote (Rotation X, Y), on voit
le volume comme un objet réel, même de dos.

- **Côtés** : *Couleurs du bord du calque* (les côtés prennent la couleur du calque près de son bord : un texte
  multicolore garde ses couleurs) ou *Une couleur* au choix.
- Avec des **lumières**, chaque côté est éclairé selon sa direction (Brillance comprise) ; sans lumière, un éclairage
  de studio venu d'en haut à gauche les rend lisibles. L'épaisseur s'anime (des lettres qui sortent du fond).
- Pour un effet d'épaisseur sur un calque 2D, sans caméra, l'effet **Épaisseur (relief extrudé)** (Styles de calque)
  reste plus simple.

### Le menu 3D

Tout ce qui sert à la 3D est dans le menu **3D** :

- **Scène 3D pour commencer** : un sol, un texte en relief, un cube, une sphère, des lumières et une caméra qui bouge. Ce
  sont des calques ordinaires : changez le texte, les couleurs, supprimez ce qui ne sert pas ;
- **Importer un objet ou une scène 3D…** (voir plus bas) ;
- **Ajouter une forme 3D** : cube, sphère, cylindre, cône, pyramide, anneau, capsule, sol. Sa **forme** et sa **couleur** se
  changent dans PROPRIÉTÉS, groupe Objet 3D ;
- **Ajouter un texte en relief**, ou **Mettre les calques choisis en relief** (texte, forme, logo, image) ;
- **Mouvement de caméra** : tour complet, balancer, approcher, reculer, survoler, monter, glisser, tourner en s'approchant.
  Il commence à la tête de lecture et tourne autour du calque 3D choisi (sinon du centre de l'image) ; sa **durée** se
  choisit dans le même menu. Deux calques sont posés : la caméra et le **centre de la caméra**, le point qu'elle regarde ;
  déplacez ce centre pour viser autre chose. Si une caméra filme déjà, la nouvelle prend la suite à partir de là ;
- **Éclairage prêt** : studio, soleil, soir, projecteur de scène ; **Ajouter une caméra**, **Ajouter une lumière**.

Seuls les calques 3D suivent la caméra : cochez **Calque 3D** dans PROPRIÉTÉS pour les autres.

### Objets 3D (glTF, OBJ, STL, PLY)

**Fichier > Importer** accepte les objets 3D : **glTF** (`.gltf` ou `.glb`, le format ouvert que proposent Blender, les
sites de modèles 3D et la plupart des logiciels 3D), **`.obj`** (avec ses matières `.mtl` et ses images, laissées dans le
même dossier), **`.stl`** (impression 3D, sans couleur) et **`.ply`**. L'objet devient un calque 3D « Objet 3D » :

- il tient dans un carré de 60 % de la hauteur de la composition, au centre ; **Position**, **Échelle**, **Rotation X,
  Y, Z** et **parent** le placent et l'animent comme tout calque 3D ; la **caméra** le voit en perspective, de tous les
  côtés ;
- ses **couleurs** et **textures** (couleur de base) et sa lumière propre sont gardées ; il est éclairé par les
  **lumières** de la composition (Brillance comprise), sinon par un éclairage de studio ;
- PROPRIÉTÉS, groupe **Objet 3D** : nombre de triangles et de matières lus.

**Objets animés** : beaucoup de fichiers `.glb` contiennent des animations (personnage qui marche, animal qui court, moteur
qui tourne). L'objet bouge dès l'importation ; PROPRIÉTÉS, groupe **Objet 3D** :

- **Animation** : celle du fichier à jouer, avec sa durée, ou **(immobile)** ;
- **Vitesse de l'animation** : 100 % normale, 50 % deux fois plus lente, négative à l'envers, 0 arrêtée ;
- **Commencer plus loin** : le moment de l'animation montré au début du calque ;
- **Répéter** : l'animation recommence sans fin ; sinon, l'objet garde sa dernière pose.

L'animation joue l'objet sur place : pour qu'il avance, animez aussi la **Position** du calque.

Pas encore : les fichiers compressés (Draco).

### Vues de travail et poignées 3D

Dès qu'il y a de la 3D, la liste **Vue** apparaît sous l'aperçu (aussi **3D > Vue de travail**) : **Caméra** (l'image
exportée), **Dessus**, **Face**, **Côté gauche**, **Côté droit**, **Arrière** et **Libre**. Une vue de travail ne change rien au
projet ni à l'exportation : elle montre la scène d'ailleurs, avec les caméras, ce qu'elles filment, et les lumières. Les calques
qui ne sont pas en 3D y sont cachés.

- **roulette** : avancer ou reculer ; **bouton du milieu** (ou outil Main) : glisser la vue ;
- vue **Libre** : tirer dans le vide, ou avec le **bouton droit**, tourne autour de la scène ;
- bouton **Toute la composition** : tout remettre dans la vue ;
- cliquer un calque, une caméra ou une lumière le choisit ; le tirer le déplace dans le plan de la vue (vue de dessus : à
  droite, à gauche, devant, derrière, sans changer la hauteur).

**Poignées** du calque 3D choisi, dans toutes les vues : trois flèches, **rouge X** (droite), **verte Y** (vers le bas), **bleue Z**
(vers le fond), déplacent sur un seul axe (**Maj** : de 10 en 10 pixels). Avec l'outil **Rotation**, trois anneaux des mêmes
couleurs le tournent (**Maj** : de 15 en 15 degrés). Le chronomètre fonctionne comme d'habitude : si la valeur est animée, une
image clé est posée.

**Caméra à point visé** (menu 3D, ou **Viser un point** dans PROPRIÉTÉS de la caméra) : elle reste tournée vers son point, où
qu'elle aille. Dans une vue de travail, la caméra et le point ont chacun leurs flèches.

### Ombres, reflets et matières

**Ombres** : avec une lumière qui fait des ombres (**3D > Éclairage prêt**), les objets et les formes 3D projettent leur vraie
ombre sur le sol, sur les autres calques 3D et sur eux-mêmes. L'obscurité et la douceur se règlent dans la lumière ;
**Projette une ombre** et **Reçoit les ombres** dans le calque, groupe Matériau.

**Environnement** : **3D > Environnement (reflets)** entoure la scène d'un décor qui éclaire les objets et se reflète dedans :
studio photo, ciel et soleil, coucher de soleil, néons, ou **Image panoramique** à vous : une image à 360° `.hdr` (la
meilleure, elle garde la vraie force des lumières), `.jpg` ou `.png`. **Régler l'environnement…** : intensité, tourner, et
**Montrer derrière la scène**. Avec des lumières en plus, baissez son intensité (50 à 70 %). L'environnement ne fait pas
d'ombre : gardez une lumière pour poser les objets au sol.

**Matière** (PROPRIÉTÉS, groupe Objet 3D) : mate, satinée, laquée, métal brossé, métal poli, miroir, ou celle du fichier ;
**Métal** et **Rugosité** se règlent et s'animent. Pour un objet importé, la matière du fichier (métal, rugosité, petits
reliefs) est utilisée dès qu'il y a un environnement.

Des objets 3D qui se touchent dans la ligne de temps peuvent se croiser : chacun passe devant l'autre au bon endroit. Un
calque plat (texte, image) est toujours entièrement devant ou derrière un objet.

### Scènes 3D filmées (Gaussian Splatting)

Une scène **Gaussian Splatting** est un lieu ou un objet réel, filmé de tous les côtés puis transformé en centaines de
milliers de petites taches de couleur : on tourne autour comme si on y était. Pixane Motion ne fabrique pas la scène à
partir de la vidéo (d'autres logiciels et services le font) ; il la lit, la filme et l'anime.

1. **Fichier > Importer** : fichier `.ply`, `.splat` ou `.spz`. La scène devient un calque « Objet 3D » ; son sujet
   remplit l'image, le décor autour est gardé. Un nuage de points `.ply` (scanner, photogrammétrie) se lit aussi.
2. **Rotation X, Y, Z** la tournent, **Échelle** la grossit. Certains fichiers arrivent couchés : tournez **Rotation X**
   de 90 ou 180°.
3. Pour tourner autour, animez **Rotation Y**, ou ajoutez une **caméra** et animez-la.
4. Des taches floues passent devant le sujet ? **Cacher devant la caméra** (groupe Objet 3D) enlève tout ce qui est plus
   près que cette distance. La caméra de départ est à 1,39 fois la largeur de la composition (2667 px en 1920).

**Apparition en points** (PROPRIÉTÉS) : placez la tête de lecture, puis cliquez sur **Apparaître**. La scène arrive en
points épars, qui se rassemblent et grossissent jusqu'à l'image complète, en 4 secondes. **Disparaître** fait l'inverse.
Les images clés posées se déplacent et se modifient comme les autres :

- **Image révélée** : 0 % = seulement des points, 100 % = l'image complète ; **Sens** : du centre vers les bords, de bas
  en haut, de gauche à droite ou partout à la fois ; **Passage adouci** : largeur de la zone où l'un devient l'autre ;
- **Points montrés** (combien), **Taille des points** ;
- **Dispersion** (jusqu'où ils s'écartent, en % de la taille du sujet), **Finesse du mouvement** (grandes vagues ou
  petits tourbillons), **Vitesse du mouvement** (0 : immobiles) ;
- **Teinte des points** et **Couleur des points** : pour des points d'une seule couleur, qui reprennent la leur ensuite.

À savoir : ces fichiers sont lourds (souvent des dizaines ou des centaines de Mo) et comptent 25 millions de points au
plus. Si l'aperçu est lent, choisissez une qualité d'aperçu de 1/2 : au-dessus de 1,5 million de points, une partie est
alors laissée de côté à l'écran, jamais à l'exportation. La lumière de la scène est celle du tournage : les lumières de la
composition ne la changent pas. Les reflets qui varient selon l'angle ne sont pas repris. Les `.spz` de version 4 ne sont
pas encore lus.

## Schéma des liens

**Affichage > Schéma des liens** (F4) : une fenêtre montre chaque composition en colonne (celle ouverte d'abord, puis
celles qu'elle contient) et ses calques en boîtes, avec les liens : **parent** (jaune), **cache** par le calque du
dessus (vert, tirets), **composition imbriquée** (violet, vers sa colonne), **valeur publiée** (cyan, pointillés).
Pratique pour s'y retrouver dans un gros projet. Un clic choisit le calque ; double-clic : ouvre sa composition.
Roulette : zoom ; glisser : déplacer la vue. Le schéma suit chaque modification.

## Marionnette : plier une image avec des épingles

Pour faire bouger un personnage, un bras, une plante, un logo souple : choisissez le calque (image, forme, texte,
dessin, composition…), puis **Animation > Marionnette : planter et tirer des épingles** (Ctrl+Maj+P).

- **Cliquez** sur le calque pour planter une épingle : aux articulations et aux bouts (épaule, coude, main).
- **Tirez** une épingle : l'image se plie autour en gardant ses formes (elle ne s'étire pas comme du caoutchouc).
  Les épingles non tirées tiennent leur partie en place.
- **Animer** : dans la ligne de temps, chaque épingle a son chronomètre (Épingle 1, 2…) ; avancez dans le temps et
  tirez de nouveau. Les positions se règlent aussi dans PROPRIÉTÉS > Marionnette (✕ : enlever une épingle).
- Ctrl + clic : choisir un autre calque ; décochez le menu pour retrouver le déplacement habituel.

Conseil : une épingle seule déplace tout ; deux épingles font tourner ; trois ou plus plient. Pour un bras, plantez
l'épaule, le coude et la main, puis ne tirez que la main.

**Squelette** : **Maj + clic** plante une épingle attachée à la précédente (un os, trait blanc entre les deux) ; ainsi
épaule → coude → main forment une chaîne. Tirez alors la **main** : le coude suit tout seul, les os gardent leur
longueur et l'épaule (le début de la chaîne) reste en place (cinématique inverse). Les épingles attachées plus loin
(doigts) tournent avec leur os. Dans PROPRIÉTÉS > Marionnette, **Attachée à** change ou détache une épingle.

## Parent

Dans PROPRIÉTÉS, **Parent** : le calque suit les déplacements, l'échelle et la rotation d'un autre. Exemple : une
lune qui tourne autour d'une planète, ou un **objet nul** qui déplace plusieurs calques d'un coup. Le nom du parent
s'affiche à côté du calque dans la ligne de temps (↳).

## Détourer un élément de la vidéo (IA)

**L'IA de Pixane Motion travaille sur votre ordinateur, pas en ligne dans le cloud.** Un service payant, qui calcule sur de gros serveurs, sera souvent plus rapide : un peu d'attente, c'est le compromis que Pixane vous propose. En échange, c'est gratuit et vos vidéos restent chez vous. Plus votre ordinateur est puissant, surtout la **carte graphique**, moins il faut attendre.

Pour garder une personne ou un objet d'une vidéo sans fond vert (rotoscopie) :

1. Choisissez le calque vidéo et placez la tête de lecture sur une image où l'élément se voit bien.
2. **Animation > Détourer un élément de la vidéo (IA)…** (ou le bouton **Détourer un élément…** dans PROPRIÉTÉS).
3. Tracez un **cadre** autour de l'élément, puis **Détourer** : l'IA le retrouve dans toutes les images du calque ;
   le reste devient transparent. « Enlever l'élément » fait l'inverse (l'élément disparaît, le reste est gardé).
4. Dans PROPRIÉTÉS, groupe **Détourage (IA)** : **élargir / resserrer** le bord, **l'adoucir** (réglages animables),
   inverser, refaire avec un autre cadre, ou retirer.

Le calcul est fait par le **moteur IA** livré avec Pixane Motion (modèle SAM 2.1 de Meta, licence Apache 2.0, sur la carte
graphique si possible). Le modèle est téléchargé une seule fois pour toute la Suite, quand vous l'acceptez. Le résultat est gardé dans le dossier de travail : refaire le
même détourage est immédiat.

### Enlever un élément de la vidéo (IA)

**Animation > Enlever un élément de la vidéo (IA)…** (ou **Enlever un élément…** dans PROPRIÉTÉS) efface une
personne, un objet ou un logo : tracez un cadre autour, laissez cochée **L'élément bouge** s'il se déplace (l'IA le
suit ; sinon le cadre reste en place), puis **Enlever**. Le décor derrière lui est **pris dans les autres images** de la
vidéo quand il s'y voit, sinon **inventé** d'après ce qui l'entoure (modèle LaMa, licence Apache 2.0). **Retirer**
remet l'élément. Le moteur IA est livré avec Pixane Motion ; ses modèles (PP-OCRv4, LaMa et SAM 2.1, 378 Mo, licence Apache 2.0)
sont téléchargés une seule fois, quand vous l'acceptez : à l'installation, au premier usage ou dans **Préférences > Intelligence
artificielle > Modèles d'IA**. Ils servent à toute la Suite. Sur un décor très uni ou à motifs réguliers, de petites traces peuvent rester.

**Grand élément immobile et caméra fixe** (un monument, une affiche) : l'IA le voit toute seule. Le décor caché est alors inventé **une
seule fois**, puis posé sur tout le plan : il ne tremble pas, et les voitures ou les passants qui étaient devant restent. Dans le ciel, les traînées d'avion et les fils coupés par l'élément sont prolongés et avancent avec les vrais.
Si la caméra bouge ou si le décor autour est vivant (mer, feuillage), la méthode habituelle est utilisée.

Si le moteur IA de la Suite (ComfyUI, installé avec Pixane Photo) a les modèles **Wan VACE** ou **Flux Fill**, cette plus grosse
IA **redessine ensuite le décor inventé**, plus net : le moteur démarre tout seul et le calcul dure plusieurs minutes. Pour s'en
passer : **Préférences > Intelligence artificielle > Redessiner en haute définition le décor inventé**.

## Tracer les contours d'un dessin, d'un logo, d'un texte

**Calque > Tracer les contours…** transforme le bord du calque choisi en tracé, à modifier à la plume :

- **Résultat** : une **nouvelle forme** posée exactement sur le dessin (animez **Fin du tracé** : le trait se dessine
  tout seul), ou un **masque** sur le calque ;
- **D'après** : la transparence (dessin, logo, texte) ou la lumière (photo, dessin sur fond uni), avec un **seuil** ;
- **Simplifier** : plus grand, moins de points ; les petites taches sont laissées de côté ; **Inverser** : le reste.

Le trait de couleur montre le résultat avant de valider.

## Suivre un mouvement de la vidéo

Pour poser un titre sur un bâtiment dans une vue aérienne, ou faire suivre une flèche à une voiture :

1. Choisissez le calque **vidéo**, placez la tête de lecture là où le suivi commence.
2. **Animation > Suivre un mouvement de la vidéo…** : posez le carré sur un détail bien net et contrasté (un coin de
   fenêtre, une tache, une lettre) qui reste visible jusqu'au bout. **Deux points** (assez écartés) suivent aussi la
   rotation et le changement de taille (caméra qui tourne, qui s'approche).
3. **Taille du carré suivi** : plus grand pour un détail flou ; **Zone de recherche** : plus grande pour un mouvement
   rapide.
4. **Appliquer à** :
   - **Nouvel objet nul** : il suit le mouvement ; dans le titre, choisissez ce nul comme **Parent** : le titre le
     suit en gardant sa place ;
   - un calque existant : il reçoit directement les images clés ;
   - **la vidéo elle-même** : **stabilisation**, le point suivi reste immobile (agrandissez un peu la vidéo pour
     cacher les bords).
5. **Suivre** : une image clé par image. Si le suivi se perd, le logiciel donne le moment : recommencez de là avec
   un autre détail.

**Coller une image sur un écran, un panneau, un mur** : importez l'image (ou une vidéo), choisissez la vidéo filmée,
**Suivre > Quatre coins**, posez les 4 carrés sur les coins de l'écran (haut gauche, haut droit, bas droit, bas
gauche), et dans **Appliquer à** choisissez l'image. Elle est étirée sur toute la composition puis reçoit l'effet
**Épingler les coins (perspective)**, animé sur les 4 coins suivis. Cet effet sert aussi seul (Ajouter un effet >
Distorsion) : chaque coin se règle en % de l'image.

## Suivre la caméra 3D de la vidéo

Pour poser un titre **sur le sol** d'une vue de drone, ou un objet 3D dans une rue filmée en marchant : le logiciel
retrouve le mouvement de la caméra qui a filmé, en 3D.

1. Choisissez le calque **vidéo** (il est suivi sur toute sa durée dans la composition).
2. **Animation > Suivre la caméra 3D de la vidéo…** : des centaines de détails sont suivis d'image en image, puis la
   caméra (place, rotations, angle de vue) et les points de la scène sont calculés en 3D. Comptez de quelques
   secondes à quelques minutes selon la longueur.
3. Le logiciel ajoute :
   - une **Caméra suivie**, animée image par image, qui bouge comme celle de la vidéo ;
   - un nul **Sol (plan de la scène)**, couché sur la surface principale (le sol, la mer, un mur) ;
   - des nuls **Point suivi** posés sur des détails de la scène.
4. Faites de votre titre un **calque 3D** et choisissez comme **Parent** le sol ou un point suivi : il reste collé à
   la scène pendant que la caméra bouge. Avec **Relief en volume**, le titre a même une épaisseur.

Le message de fin donne l'**écart moyen** (en pixels : moins de 1, c'est très bon). Conseils : une vidéo nette, avec du
relief et des détails (pas un ciel uni) ; si la caméra ne fait que **tourner sur place** (panoramique), seules ses
rotations sont retrouvées et les points sont posés à la même distance.

## Animations prêtes à l'emploi

**Animation > Animations prêtes à l'emploi** anime d'un clic les calques choisis (texte, forme, image, vidéo…) :

- **Entrées**, au début du calque : apparaître en fondu, glisser depuis la gauche / la droite / le haut / le bas,
  grandir, surgir avec un rebond, arriver en tournant, tomber d'en haut et rebondir, arriver de loin ;
- **Sorties**, à la fin du calque : disparaître en fondu, glisser vers un bord, rétrécir, partir avec un élan, partir
  en tournant, tomber, foncer vers l'écran ;
- **Accents**, à la tête de lecture : pulsation, secouer, sauter, balancer, clignoter.

La **Durée** (0,3 à 3 secondes) se choisit dans le même menu et reste retenue. L'animation pose des **images clés
ordinaires** (position, échelle, rotation, opacité) : on les retrouve dans la ligne de temps pour les déplacer ou
changer leur vitesse. Les clés déjà là pendant l'animation sont remplacées, les autres sont gardées. Pour les textes,
les animations lettre par lettre restent dans PROPRIÉTÉS > Animation du texte.

## Galerie d'effets et de préréglages

**Animation > Effets et préréglages (galerie)…** (**Ctrl+G**, ou le bouton **Galerie…** à côté de *Ajouter un effet*)
montre tous les effets et 75 préréglages en **vignettes animées**, rangés par famille à gauche. La recherche regarde
partout, avec ou sans accents. Double-clic ou **Poser** :

- **Entrées**, **Sorties** : au début ou à la fin des calques choisis ;
- **Transitions** : mettez la tête de lecture sur la coupe entre deux plans ; un calque d'effets est créé au-dessus,
  centré sur elle ;
- **Ambiances de couleur** : sur les calques choisis ; si aucun n'est choisi, un calque d'effets colore toute la
  composition ;
- **Styles de titre** : sur un texte, un logo ou une forme ;
- **Fonds animés** : un nouveau calque, tout en dessous.

Ce ne sont que des effets et des images clés ordinaires : tout se modifie ensuite dans PROPRIÉTÉS, et s'annule d'un
Ctrl+Z.

- **Ajouter aux favoris** : retrouvés dans la famille *Favoris*.
- **Garder les effets du calque choisi…** (aussi menu Animation > **Garder les effets du calque comme préréglage…**) :
  vos réglages et leurs images clés deviennent un préréglage, dans *Mes préréglages*. Un fichier `.pixpre` par
  préréglage : il se copie sur un autre ordinateur (dossier `prereglages`, à côté des sauvegardes automatiques).

## Marqueurs et zone de travail

Les **marqueurs** sont des repères nommés dans le temps (un couplet, un refrain, une coupe, un coup de batterie) :

- **M** (Composition > Ajouter un marqueur de composition) : un fanion sur la règle de la ligne de temps, à la tête de
  lecture ; **Maj+M** : un marqueur sur le **calque choisi** (petit triangle sous sa barre, il suit le calque quand on
  le déplace) ;
- **double-clic** sur un marqueur (ou M là où il y en a déjà un) : son **nom**, sa **durée** (0 : un simple repère ;
  plus : une plage, dessinée en couleur) et sa **couleur** ; clic droit : modifier ou supprimer ;
- tirer le fanion d'un marqueur le déplace ; **Ctrl+Alt+← / →** : marqueur précédent / suivant (ceux de la
  composition et des calques choisis).

La **zone de travail** limite la lecture et l'exportation à une partie de la composition : **B** pose son début à la
tête de lecture, **N** sa fin (ou clic droit sur la règle). Elle est dessinée par une bande au bas de la règle (ses
bords se tirent à la souris) ; le reste de la ligne de temps est voilé. La **lecture** tourne en boucle dans la zone,
et l'**exportation** propose « Zone de travail » (choisie d'office). **Composition > Zone de travail : toute la
composition** l'enlève ; **Raccourcir la composition à la zone de travail** coupe ce qui est avant et après (calques,
images clés et marqueurs sont avancés d'autant).

### Calculer l'aperçu d'avance

Une composition trop lourde saute des images à la lecture ? **Composition > Calculer l'aperçu d'avance** (**Maj+Espace**, ou le
bouton éclair sous l'image) calcule toutes les images de la zone de travail, puis **Espace** les lit sans saccade.

- La **barre verte** au bas de la règle montre les images prêtes. On peut continuer à travailler pendant le calcul.
- Encore **Maj+Espace** l'arrête : les images prêtes sont gardées, et le calcul reprend où il en était la fois suivante.
- **Tout seul** : par défaut, la zone de travail se calcule dès que vous faites une pause, à partir de la tête de lecture. Le calcul
  s'arrête quand vous reprenez le travail, pendant la lecture, pendant une exportation et sur la batterie d'un portable.
  **Composition > Toujours calculer l'aperçu d'avance** l'éteint ou le rallume.
- Après une modification, seules les images qu'elle change sont recalculées ; annulée, les images d'avant reviennent. Un calque
  présent partout (fond, caméra, lumière) ou une expression oblige à tout refaire. Déplacer la tête de lecture, choisir un
  calque ou changer la zone de travail ne l'efface pas.
- Il est gardé en mémoire : si elle est presque pleine, le calcul s'arrête et le dit. Choisissez alors une **qualité d'aperçu** plus
  basse (Moitié prend quatre fois moins de place) ou une zone plus courte. **Effacer l'aperçu calculé** libère la mémoire.

Les marqueurs de la composition sont gardés dans l'exportation **Lottie** (une page web peut jouer une seule partie).

## Expressions

Une **expression** est une petite formule qui calcule une valeur à chaque image, à la place des images clés (ou en
plus d'elles). Dans PROPRIÉTÉS, le bouton **=** à côté de chaque valeur animable ouvre un menu :

- **Exemples** : trembler, boucler l'animation, aller-retour, continuer sur sa lancée, rebond à chaque clé, tourner
  sans fin, clignoter, battre comme un cœur, suivre un autre calque avec retard, valeur au hasard chaque seconde… ;
- **Lier à une autre valeur** : choisissez un calque puis une de ses valeurs (position, rotation, réglage d'un
  effet…) : cette valeur la suit ;
- **Écrire une expression…** : la fenêtre montre tout de suite la **valeur obtenue** à l'instant affiché, ou
  l'**erreur** ;
- **Enlever l'expression**.

Le bouton **=** reste enfoncé tant qu'une expression est posée (la formule s'affiche dans sa bulle d'aide).

Les formules sont écrites en **JavaScript**. Noms reconnus :

| Nom | Rôle |
|---|---|
| `time` (`temps`) | le temps en secondes |
| `value` (`valeur`) | la valeur sans l'expression (images clés comprises) |
| `wiggle(fréquence, taille)` (`trembler`) | tremblement doux autour de la valeur (toujours le même) |
| `loopOut("cycle")` (`boucle`) | répète les images clés ; aussi `"pingpong"`, `"offset"` (en avançant), `"continue"` ; `loopIn` avant la 1re clé |
| `rebond(amplitude, fréquence, amortissement)` | rebond après chaque image clé |
| `linear(t, t0, t1, v0, v1)`, `ease(…)` | passer de v0 à v1 entre t0 et t1, droit ou en douceur |
| `random(a, b)`, `seedRandom(n)` | hasard reproductible ; `noise(x)` : bruit doux |
| `comp.calque("Nom")` ou `comp.calque(1)` | un autre calque : `.position`, `.rotation`, `.echelle`, `.opacite`, `.valeur("effet0/force")`, `.visible` (vrai ou faux), `.valueAtTime("position", time - 0.3)` |
| `add`, `sub`, `mul`, `div`, `length`, `clamp` | calculs sur les valeurs à plusieurs nombres |

Une valeur à deux nombres (position, échelle) s'écrit `[x, y]`, par exemple `[value[0], 540 + Math.sin(time * 3) * 50]`.
Les valeurs lues sur les autres calques le sont **sans leur propre expression**. Si une formule est fausse, la valeur
garde ses images clés. Les expressions ne passent pas dans l'exportation **Lottie** (un avertissement le dit).

## Plume : tracés libres et masques

**Animation > Plume : tracés libres et masques** (touche **G**) dessine des tracés de Bézier dans l'image :

- **clic** : un point (angle vif) ; **cliquer-glisser** : un point lisse, la courbe suit la souris ;
- **clic sur le premier point** : le tracé se ferme ; **Entrée** (ou Échap) : il reste ouvert (un trait) ;
- sans calque choisi, la plume crée une **forme** « Tracé libre » (remplie, avec un contour) ; si une forme libre est
  choisie, un nouveau clic ailleurs ajoute un **tracé de plus** dans la même forme ; sur un autre calque choisi
  (vidéo, image, texte…), la plume dessine un **masque** de ce calque. Le calque reste visible en entier pendant que
  vous posez les points ; le masque le découpe quand le tracé se ferme.

Pour modifier : **cliquez sur un point** et tirez-le ; ses **poignées** apparaissent (tirez-les pour courber ; **Alt**
pour les rendre indépendantes) ; **Alt + clic** sur un point le rend lisse ou en angle vif ; **clic sur le tracé** :
un point de plus ; **Suppr** : enlève le point choisi. Ctrl + clic choisit un autre calque comme d'habitude.

Le **Tracé** s'anime comme une autre valeur (chronomètre dans PROPRIÉTÉS ou ligne de temps) : déplacez les points à
un autre moment, la forme ou le masque passe en douceur de l'un à l'autre (même nombre de points dans chaque clé : un
point ajouté ou enlevé l'est dans toutes les clés).

Une forme (rectangle, ellipse, polygone, étoile) passe en **Tracé libre (plume)** dans PROPRIÉTÉS > Genre : elle garde
son dessin et devient modifiable point par point.

**Modificateurs de forme** (PROPRIÉTÉS, groupe de la forme, tous animables) : **Coins arrondis**, **Zigzag** (taille,
nombre de crêtes, en angles ou en vagues), **Tourbillon** (plus fort au centre), **Gonfler / pincer** ; pour une forme
libre à plusieurs tracés, **Fusion des tracés** : union, soustraire, intersection, exclusion. Pour répéter une forme,
le **duplicateur** (Copies) fait office de répéteur.

## Masques et caches

- **Ajouter un masque** (rectangle ou ellipse) dans PROPRIÉTÉS, ou dessinez-le à la **plume** (voir plus haut) : seule la partie dans le masque reste visible.
  Réglages : **Inverser**, **Adoucir** (bord flou), **Opacité**, **Agrandir** (ou rétrécir), et pour plusieurs
  masques **Ajouter / Soustraire / Intersection**. Ces valeurs s'animent aussi.
- **Cache** : le calque n'est visible qu'à travers le calque **juste au-dessus** de lui, qui est alors caché.
  *Transparence* : à travers ses parties opaques (une vidéo visible seulement dans les lettres d'un texte) ;
  *Luminosité* : à travers ses parties claires ; les versions *inversées* font l'inverse.

## Fusion, effets, flou de mouvement

- **Fusion** : la façon dont le calque se mélange à ce qui est dessous : Produit (assombrit), Écran (éclaircit),
  Incrustation, Addition (lumières), Différence, Éclaircir, Assombrir, Lumière douce.
- **Ajouter un effet** (PROPRIÉTÉS) : flou gaussien, flou directionnel, ombre portée, lueur, luminosité et contraste,
  teinte, remplir d'une couleur, inverser les couleurs, noir et blanc, mosaïque, vignette, grain. Chaque réglage
  s'anime. Les effets s'appliquent dans l'ordre (▲ ▼ pour le changer), **Actif** les coupe sans les perdre.
- 31 effets de plus, à voir dans la **galerie** (Ctrl+G) :
  - **Flou et netteté** : Netteté, Flou d'objectif (points lumineux), Diorama (effet maquette) ;
  - **Styles** : Vieux film, Cassette vidéo, Écran cathodique, Hologramme, Aquarelle, Dessin au crayon, Bande dessinée,
    Contours de l'image, Gaufrage, Écran à LED ;
    **Lueur des zones claires** : ce qui est clair dans l'image rayonne autour de lui (néons, traits blancs, reflets, phares…) :
    rayon, intensité, **seuil** (0 % : tout éclaire ; 90 % : seulement le presque blanc), avec les couleurs de l'image ou la
    couleur choisie. À poser sur un calque, ou sur un calque d'effets pour toute l'image ;
    **Papier plié et froissé** : l'image semble imprimée sur une feuille : **plis debout** et **couchés**, froissures, encre
    usée sur les arêtes, image cassée par les plis, couleur du papier. Avec 4 à 8 **changements par seconde**, la feuille
    change à chaque fois, comme un film fait photo par photo. À poser sur un calque d'effets, au-dessus d'un fond clair ;
    **Gribouillage** : le bord du calque, son intérieur en hachures, ou les deux, en traits à la main qui bougent
    (désordre, nombre de passages, cadence) ; animez **Fin du tracé** de 0 à 100 % : le dessin se fait tout seul ;
  - **Couleurs** : Postériser, Garder une seule couleur ;
  - **Générer** : Caractères et pluie de code, Métal liquide, Champ d'étoiles, Aurore boréale, Couleurs qui coulent,
    **Fuites de lumière** (lumière chaude qui entre par les bords, comme dans un vieil appareil ; sur un calque
    d'effets, elle éclaire toute la vidéo) ;
  - **Distorsion** : Verre (dépoli, cannelé, briques), Surface de l'eau, Onde de choc ;
  - **Transitions** : Balayage, Tranches.
- Effets pour les matières et les transformations :
  - **Bruit fractal** (doux, turbulent, crêtes) : nuages, fumée, brume, textures. **Évolution** le fait bouger sur
    place (animez-la), **Défilement** le fait glisser ; mode **Transparence** pour une fumée ou une brume, mode
    **Mélanger** pour salir ou user une image ;
  - **Turbulence**, **Vagues**, **Tourbillon** : déforment le calque (eau, chaleur, tourbillon) ;
  - **Flou radial (zoom)** et **Flou tournoyant** autour d'un centre : impression de vitesse, de rotation rapide ;
  - **Bords rongés, brûlure** : animez la **Progression** de 0 à 100 % : le calque se ronge et disparaît, avec un
    bord brûlé de la couleur choisie (largeur 0 : sans brûlure) ;
  - **Écho (traînées)** : le calque laisse des copies de plus en plus pâles là où il est passé ;
  - **Cellules** : fissures, pierres ou bulles ; **Évolution** fait bouger le motif, mode **Mélanger** pour un mur
    craquelé, mode **Transparence** pour découper le calque en morceaux ;
  - **Éclatement (fissures et morceaux)** : au **moment de l'impact**, des fissures partent du **point d'impact** et
    s'étendent pendant la **durée des fissures**, puis le calque se casse en morceaux (plus petits près de l'impact)
    qui partent, tournent, **basculent** en profondeur, tombent (**gravité** ; négative : ils montent) et
    **disparaissent**. Réglez le nombre de morceaux, la force, la couleur et l'épaisseur des fissures ; **Variante**
    donne un autre découpage. Placé après Épaisseur ou Ombre portée, les morceaux les gardent ;
  - **Niveaux**, **Courbes** (ombres, tons moyens, hautes lumières), **Seuil** (noir et blanc net, avec une douceur) :
    pour régler une image, ou fabriquer un cache net à partir d'un bruit (mettre Seuil après Bruit fractal) ;
  - **Température** : image plus chaude (orangée) ou plus froide (bleutée), et teinte vert / magenta ;
  - **Rayons de lumière** : les parties claires s'étirent depuis un centre (sur un calque d'effets, au-dessus d'un
    texte : rayons qui sortent derrière les lettres) ;
  - **Aberration chromatique** : rouge et bleu décalés vers les bords, comme un objectif bon marché ou un « glitch » ;
  - **Étalonnage cinéma (chaud)** : lumières orangées, ombres bleu-vert, contraste en S ; **Force** pour le doser
    (sur un calque d'effets, il colore toute la vidéo).
  - **Transformer** : zoom, rotation, inclinaison et déplacement de l'image, avec son propre **flou de mouvement** (obturateur en degrés :
    180 comme une caméra, 360 et plus pour un effet appuyé). Sur un calque d'effets, il bouge tout ce qui est dessous :
    un coup de zoom sur une coupe, par exemple ;
  - **Secousse** : la caméra tremble (amplitude, secousses par seconde, rotation, zoom), avec flou de mouvement ; animez
    l'amplitude de 60 à 0 pour un choc qui se calme ;
  - **Carreaux** : l'image répétée, un carreau sur deux en miroir si on veut ;
  - **Bords** (Transformer, Secousse, Turbulence, Vagues) : ce qui apparaît quand l'image est déplacée : rien (vides),
    l'image **en miroir** (le plus discret), répétée, ou le dernier pixel étiré ;
  - **Exposition** : comme le diaphragme d'une caméra, +1 double la lumière ; animée de 4 à 0, un flash ;
  - **Sphère, loupe** (bombe le centre ; force négative : le pince ; **Bords** en miroir : aucun vide sur les côtés), **Miroir** (une moitié recopiée en reflet de
    l'autre, ligne tournée par l'angle), **Kaléidoscope** (parts en reflet autour d'un centre ; animez la rotation) ;
  - **Reflet dans l'eau** : sous la **ligne d'eau** (en % de la hauteur), l'image d'au-dessus se reflète dans une eau qui bouge,
    calme au loin et agitée devant. À poser sur un calque d'effets, au-dessus d'une ville, d'un logo, d'un titre. Réglez la
    **taille des vagues**, la **déformation**, les reflets de lumière, la couleur de l'eau et la **vitesse** (0 : eau figée) ;
  - **Cylindre, anneau de texte** : le dessin du calque (un texte, un logo, une image) est répété et enroulé autour d'un cylindre en
    perspective. Animez **Rotation** de 0 à 360 pour un tour complet. **Nombre de copies** et **Espace** donnent la taille de
    l'anneau (les lettres ne sont jamais déformées), **Inclinaison** le montre d'en haut (négative) ou d'en bas. Pour qu'il tourne
    **autour d'un objet** : deux copies du calque, « Derrière seulement » sous l'objet, « Devant seulement » au-dessus ;
  - **Carte de déplacement (par un autre calque)** : un autre calque de la composition (son **numéro** dans la liste,
    1 en haut ; cachez-le avec l'œil) pousse les pixels : là où il est clair ils partent d'un côté, sombre de l'autre,
    gris moyen ils ne bougent pas ; canal au choix (luminosité, rouge, vert, bleu, transparence) pour chaque sens.
    Avec un Bruit fractal animé comme carte : eau, chaleur, verre dépoli ;
  - **Resserrer / élargir les bords** : rogne ou épaissit le bord d'un calque détouré, avec une douceur ;
  - famille **Générer** : **Damier** et **Rayons de soleil (fond)** remplissent le calque (un calque de couleur unie
    sert de fond ; animez la rotation des rayons) ; **Cercle, anneau** et **Grille** se dessinent par-dessus ;
    **Éclair** entre un point de départ et d'arrivée, avec branches, zigzags, lueur, qui change tout seul plusieurs
    fois par seconde ; **Reflet d'objectif** : halo, traînée et reflets colorés vers le centre de l'image (animez la
    source pour qu'il suive une lumière) ;
  - **Glitch (image abîmée)** : bandes qui glissent et couleurs séparées, qui changent plusieurs fois par seconde ;
    **Néon** : le contour devient un tube lumineux avec sa lueur (scintillement possible) ; **Trame (demi-teinte)** :
    points d'imprimerie, de couleur ou noirs sur blanc ; **Peinture à l'huile** : touches de pinceau ;
    **Stroboscope** : le calque devient blanc, disparaît ou s'inverse en éclairs réguliers.
  Changez la **Variante** pour un autre dessin du bruit.
- **Flou de mouvement** : un calque qui bouge vite devient flou dans le sens du mouvement, comme filmé.
- **Nombre animé (compteur)** (textes) : le signe **#** du texte devient un nombre que vous animez : « Plus que # jours », « # % ».
  Sans #, tout le texte est le nombre. **Écriture** : nombre, minutes : secondes, ou heures : minutes : secondes. **Arrondi** vers
  le haut pour un compte à rebours, vers le bas pour un chronomètre. **Chiffres au moins** : 2 donne 05. **Décimales** : 0 à 6.
- **Tirets** (contour d'une forme) : **longueur** de chaque tiret (0 : trait plein), **écart** entre deux tirets, **décalage** (animez-le :
  les tirets avancent). Sur un rond ou un rectangle, ils sont ajustés pour tomber juste. **Bouts ronds** : avec une longueur égale
  à l'épaisseur, ce sont des points.
- **Début du tracé / Fin du tracé** (formes) : animez-les de 0 à 100 % pour qu'un contour **se dessine**.
  **Décalage du tracé** : la partie tracée glisse le long de la forme et fait le tour (animez de 0 à 100 % : un trait
  qui tourne autour d'un bouton).
- **Dégradé du remplissage / du contour** (formes) : linéaire, radial ou **conique** vers une deuxième couleur, ou
  **arc-en-ciel** (toutes les teintes en un tour) ; **Angle du dégradé** s'anime (un dégradé qui tourne + l'effet
  Lueur = bordure lumineuse). Dans l'effet **Lueur**, **Couleurs de la lueur > Couleurs du calque** : la lueur garde
  les couleurs du calque (une bordure arc-en-ciel brille en arc-en-ciel) au lieu d'une seule couleur.
- **Deuxième contour** (formes) : une bordure de plus autour du contour, avec sa couleur et son épaisseur.

## Exporter

**Fichier > Exporter…** (Ctrl+M) : choisissez un **préréglage** (YouTube, réseaux sociaux, famille, à poser sur une vidéo
avec transparence, site web, GIF, qualité maximale) ou réglez vous-même le **format**, la **taille** (comme la composition,
4K, 2K, Full HD, HD, 480p, ou un pourcentage de 5 à 400 %), la **qualité**, **garder la transparence** et **exporter le
son**. **Enregistrer…** garde vos réglages comme préréglage, sous un nom à vous. Choisissez aussi le **fichier** et la
**durée** (toute la composition ou une partie). Le **résumé** donne la durée, le nombre d'images et, d'après vos exportations
précédentes, la taille du fichier et le temps de calcul ; il signale un fichier qui existe déjà. Le bouton **Ajouter à
la file d'exportation** met l'exportation dans la file ; elle part quand vous cliquez sur **Démarrer**. Le calcul se fait
en arrière-plan : vous pouvez continuer à travailler et ajouter d'autres exportations, qui se feront l'une après l'autre.

Le panneau **FILE D'EXPORTATION** (onglet à côté de PROPRIÉTÉS) montre une ligne par fichier, avec sa couleur : grise en
attente, couleur d'accent en cours, verte finie, rouge en échec (avec la raison). Une exportation en cours montre sa
**barre**, le pourcentage, l'image calculée, le temps écoulé et le temps restant ; une exportation finie, sa durée de
calcul et la taille du fichier. Boutons d'une ligne :

- **pause / reprendre** : le calcul s'arrête là où il en est et repart au même endroit ;
- **Refaire** : la même exportation, avec le projet tel qu'il était au moment de l'ajout ;
- **Modifier** : nom, format, qualité… (celle en cours repart de zéro) ;
- **dossier** : montre le fichier dans l'Explorateur ;
- **carré** (arrêter, le fichier commencé est effacé) ou **croix** (retirer de la liste).

En haut : **Démarrer / Tout en pause**, **Arrêter** (la file attend de nouveau « Démarrer »), **enregistrer la file** dans
un fichier .pixmotfile et la **rouvrir**. En bas : **Éteindre l'ordinateur à la fin** (une minute pour annuler). Après une
coupure, ou si vous quittez en choisissant de les finir plus tard, les exportations pas finies sont proposées au
démarrage suivant.

Les formats, rangés par famille :

| Famille | Formats |
|---|---|
| Partager | MP4 en H.264, H.265 (aussi en 10 bits) ou AV1 ; MOV et MKV en H.264 / H.265 ; MPEG-TS. Calculés par la carte graphique (NVIDIA, AMD ou Intel) quand c'est possible, sinon par le processeur. |
| Web (transparence possible) | WebM VP9 et VP8 **avec transparence**, WebM AV1 |
| Montage (qualité maximale) | ProRes 422 Proxy, LT, 422, HQ ; **ProRes 4444 et 4444 XQ avec transparence** ; DNxHR LB, SQ, HQ, HQX, 444 (MOV ou MXF) ; CineForm, QuickTime Animation et MOV PNG avec transparence |
| Sans perte (archives) | FFV1, Ut Video, MagicYUV, HuffYUV, AVI non compressé (avec transparence), MOV non compressé 10 bits |
| Anciens formats | MPEG-2 (DVD), AVI MPEG-4 (Xvid), AVI Motion JPEG, WMV |
| Animation pour le web | GIF, PNG animé (APNG), WebP animé (avec transparence), AVIF animé |
| Suite d'images | PNG (8 ou 16 bits), JPEG, TIFF (8 ou 16 bits, LZW), OpenEXR (16 bits « demi » ou 32 bits, couleurs linéaires, ZIP), DPX, TGA, BMP, WebP, QOI, JPEG 2000 |
| Son seul | WAV (16, 24 ou 32 bits à virgule), AIFF, FLAC, Apple Lossless, MP3, AAC (M4A), Opus, AC-3, WMA |

Les vidéos emportent le son de la composition (AAC pour le MP4, Opus pour le WebM, son sans perte pour le ProRes, le DNxHR et les formats sans perte…). Les animations web et les suites d'images n'ont pas de son.

Pour poser une animation sur une vidéo dans Pixane Video ou un autre logiciel de montage, choisissez un format **avec
transparence** : ProRes 4444 (le plus courant), QuickTime Animation, WebM VP9 ou une suite PNG. Sans transparence, le
fond vide devient noir.

**Fichier > Exporter l'image affichée…** (Ctrl+Alt+S) enregistre l'image du temps courant, en pleine taille, en PNG
(avec transparence), JPEG, TIFF, WebP ou BMP.

### Lottie (sites et applications)

**Fichier > Exporter en Lottie (sites, applications)…** : un fichier **.json** léger, lu par les sites (lottie-web),
les applications Android et iOS et de nombreux logiciels ; l'animation reste nette à toutes les tailles. Exportés :
couleurs unies, images (incorporées dans le fichier), formes (avec contour, dégradés, trait qui se dessine), textes
(changés en tracés : la police n'est pas nécessaire), dessins, objets nuls, compositions imbriquées ; position,
ancrage, échelle, rotation, opacité avec leurs images clés, leurs vitesses et leurs trajectoires courbes ; parents,
caches, modes de fusion, masques. Les comportements sont calculés image par image. Ce que Lottie ne sait pas faire
(effets, vidéos, sons, 3D, flou de mouvement…) est listé à la fin de l'export.

### Rendu en ligne de commande (sans fenêtre)

Pour automatiser (scripts, rendus en série, rendu sur un autre ordinateur), le programme
**pixane-motion-export.exe**, installé à côté de Pixane Motion, rend un projet sans ouvrir de fenêtre :

```
pixane-motion-export "Mon projet.pixmot" -o "C:\Rendus\film.mp4"
pixane-motion-export "Mon projet.pixmot" -o rendu.mov -f mov_prores_4444 -c "Générique" --fin 10
pixane-motion-export "Bandeau.pixmot" -o nom.mp4 --valeur "Nom=Alice Martin" --valeur "Couleur=#c0392b"
pixane-motion-export "Bandeau.pixmot" -o "C:\Rendus\bandeau.mov" --tableau invites.csv
```

- Le **format suit l'extension** (.mp4 = H.264, .png / .exr / .tif = suite d'images, .gif, .webm, .wav…) ;
  `--format` en choisit un précis (`--formats` les liste tous).
- `--valeur "Nom=valeur"` change une **valeur publiée** (texte, couleur `#rrggbb`, nombres `960,540`) ;
  `--compositions` liste les compositions du projet et leurs valeurs publiées.
- `--tableau fichier.csv` fait **un rendu par ligne** : une colonne par valeur publiée (même nom), et une colonne
  `fichier` pour le nom de chaque rendu (sinon : nom_001, nom_002…).
- Autres options : `--debut`, `--fin`, `--duree`, `--echelle`, `--qualite`, `--sans-son`, `--opaque`,
  `--silencieux` ; `--aide` les explique toutes. Les mêmes options existent en anglais (`--output`, `--value`,
  `--csv`…).
- Code de sortie : 0 réussi, 1 échec du rendu, 2 erreur dans la commande.

## Raccourcis

| Touche | Action |
|---|---|
| F1 | Raccourcis (ce tableau) |
| Ctrl+, | Préférences |
| Espace | Lire / pause |
| Page précédente / suivante | Image précédente / suivante (Maj : 10 images) |
| Origine / Fin | Début / fin de la composition |
| K | Image clé ici |
| F9 | Vitesse douce sur les images clés choisies |
| Ctrl+Alt+A | Choisir toutes les images clés des calques choisis |
| U | Feuille d'exposition (propriétés animées seules) |
| Alt+← / Alt+→ | Image clé précédente / suivante |
| M, Maj+M | Marqueur de composition, marqueur sur le calque choisi |
| Ctrl+Alt+← / Ctrl+Alt+→ | Marqueur précédent / suivant |
| Maj+Espace | Calculer d'avance l'aperçu de la zone de travail (ou arrêter ce calcul) |
| B, N | Début, fin de la zone de travail à la tête de lecture |
| Alt + glisser des losanges | Étirer / resserrer les images clés |
| Ctrl+C, Ctrl+V | Copier, coller (images clés à la tête de lecture, ou calques) |
| Ctrl+T, Ctrl+Maj+F | Nouveau texte, nouvelle forme |
| Ctrl+Maj+B | Nouveau calque de dessin |
| G | Plume (tracés libres et masques) ; Entrée : laisser le tracé ouvert ; Suppr : enlever le point |
| Ctrl+Maj+P | Marionnette (épingles) |
| F4 | Schéma des liens |
| Ctrl+D, Ctrl+Maj+D, Suppr | Dupliquer, couper le calque, supprimer |
| Ctrl+Maj+C | Précomposer |
| Ctrl+N, Ctrl+W | Nouveau projet, fermer le projet |
| Ctrl+Maj+N, Ctrl+K | Nouvelle composition, réglages de la composition |
| F2 | Renommer (calque, ou élément de PROJET) |
| V, H, Z, W, Y | Choisir, main, zoom, rotation, point d'ancrage (image) |
| Q, Maj+Q | Rectangle, ellipse : masque du calque choisi, sinon nouvelle forme |
| Maj + roulette (calque de dessin) | Taille du pinceau |
| Ctrl+← / Ctrl+→ | Image précédente / suivante |
| Ctrl+A | Choisir tous les calques |
| Ctrl+X, Ctrl+Maj+V | Couper ; coller les calques à la tête de lecture |
| P, S, R, T, A | Ligne de temps : seulement position, échelle, rotation, opacité, point d'ancrage |
| Ctrl+Alt+Origine | Point d'ancrage au milieu du calque |
| Maj + tirer la tête de lecture | Se coller aux images clés |
| I, O | Début, fin du calque choisi |
| Maj+I, Maj+O | Commencer, finir le calque à la tête de lecture |
| Ctrl+Maj+I, Ctrl+Maj+O | Amener le début, la fin du calque à la tête de lecture (il se déplace) |
| Ctrl+Maj+E | Au centre exact de la composition |
| Ctrl+G | Galerie d'effets et de préréglages |
| Flèches, Maj+flèches (image) | Déplacer d'un pixel, de dix |
| Ctrl+R, Ctrl+Maj+A | Règles et repères, accrochage |
| Ctrl+Z, Ctrl+Y ou Ctrl+Maj+Z | Annuler, rétablir |
| Ctrl+M, Ctrl+Alt+S | Exporter, exporter l'image affichée |
| Ctrl+0, Ctrl+1 | Toute la composition, taille réelle |
| Ctrl+roulette (ligne de temps), Maj+Z | Zoom du temps à l'endroit de la souris, tout voir |
| F, Suppr (COURBES) | Tout voir, supprimer la clé choisie |
