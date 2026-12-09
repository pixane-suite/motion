*Version 0.1.0 — **version en cours de développement, pas encore finie** : beaucoup de fonctions manquent encore.*

## La fenêtre

- **Visionneuse** (au centre) : l'image de la composition au temps de la tête de lecture. Sous l'image : début,
  image précédente, **lire / pause** (Espace), image suivante, fin, le temps (heures:minutes:secondes.image), la
  **qualité de l'aperçu** (pleine, moitié, quart : plus rapide) et le bouton qui remet toute la composition dans la
  fenêtre.
- **PROJET** (à gauche) : les compositions du projet (double-clic pour en ouvrir une) et les médias importés
  (double-clic pour en refaire un calque).
- **PROPRIÉTÉS** (à droite) : tout ce qui se règle sur le calque choisi.
- **LIGNE DE TEMPS** (en bas) : une ligne par calque, avec sa barre de durée.

Chaque panneau peut être déplacé, détaché ou fermé ; **Affichage > Panneaux** les remet. Pixane Motion se souvient
de leur place.

## Projets et compositions

- Un projet est un fichier **.pixmot**. **Fichier > Enregistrer** (Ctrl+S), **Enregistrer sous…** (Ctrl+Maj+S),
  **Ouvrir…** (Ctrl+O), **Nouveau projet**. Les images importées ne sont pas copiées dedans : le projet retient où
  elles se trouvent.
- Une **composition** est une animation : sa taille, ses images par seconde, sa durée et sa couleur de fond.
  **Composition > Nouvelle composition…** (Ctrl+N) ou **Réglages de la composition…** (Ctrl+K) : formats tout prêts
  (HD 1080p, 4K, 720p, vertical pour les réseaux sociaux, carré, portrait 4:5) ou taille libre.
- Un projet peut avoir plusieurs compositions ; une composition peut en contenir une autre comme un calque
  (voir *Précomposer*).

## Calques

**Calque > Nouveau** :
- **Texte** (Ctrl+T) : le texte s'écrit dans PROPRIÉTÉS (plusieurs lignes possibles), avec la police, gras,
  italique, l'alignement, la taille, l'espace entre les lettres, la couleur et un contour.
- **Forme** (Ctrl+Maj+F) : rectangle (coins arrondis), ellipse, polygone, étoile (nombre de branches, creux) ;
  remplissage et contour.
- **Couleur unie** : un aplat de la taille choisie.
- **Objet nul** : invisible, il sert de **parent** pour guider d'autres calques.
- **Calque d'effets** : ses effets s'appliquent à tout ce qui est en dessous de lui.

**Fichier > Importer…** (Ctrl+I) pose une **image** comme calque (ramenée à la taille de la composition si elle est
plus grande).

Dans la **ligne de temps** :
- le calque du **haut** est devant les autres ; **glisser son nom** vers le haut ou le bas change l'ordre ;
- **◉** cache ou montre le calque, **S** (solo) ne montre que lui, le **cadenas** empêche de le modifier ;
- **▸** déplie le calque pour voir ses propriétés et leurs images clés ;
- **glisser la barre** déplace le calque dans le temps (avec ses images clés) ; **glisser un bout** le raccourcit
  ou l'allonge.

**Édition** : **Dupliquer** (Ctrl+D), **Couper le calque ici** (Ctrl+Maj+D, à la tête de lecture), **Supprimer**
(Suppr). **Composition > Précomposer les calques choisis** (Ctrl+Maj+C) les met dans une nouvelle composition,
qui les remplace par un seul calque.

## Placer à la souris

Dans la visionneuse, un clic choisit le calque sous la souris (Ctrl+clic : plusieurs).
- **glisser** le calque le déplace (**Maj** : seulement horizontalement ou verticalement) ;
- **glisser un coin** l'agrandit ou le réduit ;
- **glisser le rond au-dessus** le fait tourner (**Maj** : par 15°) ;
- la **roulette** zoome à l'endroit de la souris ; **bouton du milieu** (ou **Alt** + glisser) déplace la vue.

Le petit rond barré d'une croix est le **point d'ancrage** : le calque tourne et grandit autour de lui.

## Animer : les images clés

Une **image clé** retient une valeur à un moment ; entre deux images clés, Pixane Motion calcule le mouvement.

1. Placez la tête de lecture au début (clic sur la règle du temps).
2. Dans PROPRIÉTÉS, cliquez sur le **chronomètre** d'une valeur (position, échelle, rotation, opacité, taille…) :
   une première image clé est posée.
3. Avancez la tête de lecture, puis changez la valeur (dans PROPRIÉTÉS ou à la souris dans la visionneuse) : une
   deuxième image clé est posée toute seule.
4. **Espace** lit l'animation.

- Le bouton **◆** pose une image clé au temps courant (ou l'enlève s'il y en a une) ; **‹ ›** vont à la précédente
  ou à la suivante. **Animation > Image clé ici** (K) en pose une sur toutes les valeurs animées du calque.
- Un nouveau clic sur le chronomètre **arrête l'animation** (la valeur vue à ce moment est gardée).
- Dans la ligne de temps (calque déplié), chaque image clé est un **losange** : clic pour le choisir (Ctrl : en
  ajouter), **glisser** pour changer son moment, rectangle à la souris pour en choisir plusieurs, **double-clic**
  dans une ligne pour en ajouter une, **Suppr** pour supprimer les losanges choisis.
- La **trajectoire** de la position est dessinée dans la visionneuse (pointillés, un point par image, un carré par
  image clé).

### Vitesse

Clic droit sur un losange (ou **Animation > Vitesse des images clés choisies**) :
- **Linéaire** : vitesse constante ;
- **Douce** (F9) : démarre et arrive en douceur (le plus naturel) ;
- **Démarrage doux** / **Arrivée douce** : douceur d'un seul côté ;
- **Rebond** : dépasse l'arrivée puis revient ;
- **Élastique** : recule un peu avant de partir, puis rebondit ;
- **Maintien** : la valeur reste fixe, puis saute d'un coup à l'image clé suivante.

Les losanges en rond sont « doux », les carrés « maintien ».

## Parent

Dans PROPRIÉTÉS, **Parent** : le calque suit les déplacements, l'échelle et la rotation d'un autre. Exemple : une
lune qui tourne autour d'une planète, ou un **objet nul** qui déplace plusieurs calques d'un coup. Le nom du parent
s'affiche à côté du calque dans la ligne de temps (↳).

## Masques et caches

- **Ajouter un masque** (rectangle ou ellipse) dans PROPRIÉTÉS : seule la partie dans le masque reste visible.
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
- **Flou de mouvement** : un calque qui bouge vite devient flou dans le sens du mouvement, comme filmé.
- **Début du tracé / Fin du tracé** (formes) : animez-les de 0 à 100 % pour qu'un contour **se dessine**.

## Raccourcis

| Touche | Action |
|---|---|
| Espace | Lire / pause |
| Page précédente / suivante | Image précédente / suivante (Maj : 10 images) |
| Origine / Fin | Début / fin de la composition |
| K | Image clé ici |
| F9 | Vitesse douce sur les images clés choisies |
| Ctrl+T, Ctrl+Maj+F | Nouveau texte, nouvelle forme |
| Ctrl+D, Ctrl+Maj+D, Suppr | Dupliquer, couper le calque, supprimer |
| Ctrl+Maj+C | Précomposer |
| Ctrl+N, Ctrl+K | Nouvelle composition, réglages de la composition |
| Ctrl+Z, Ctrl+Y | Annuler, rétablir |
| Ctrl+0, Ctrl+1 | Toute la composition, taille réelle |
| Ctrl+roulette (ligne de temps), Maj+Z | Zoom du temps, tout voir |
