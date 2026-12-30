# À publier (prochaine version)

Carnet tenu à chaque modification : on ne publie que quand chrypox le dit. Ce jour-là, cette liste sert à écrire le README et les notes de
version ; puis le carnet est vidé.

**Dernière publication : 0.1.0** (28/12/2026, première version, pré-version, signée : pixane-maj.json + .sig). Une version publiée se corrige
avec le numéro suivant.

## Nouveautés

- Affichage du temps au choix (clic droit sur la règle, ou Préférences > Affichage) : secondes (1 – 1,50 – 2 ; 5,50 s sous
  l'image) ; secondes et images (1 s 12 i, avant : 0:00:01:12) ; numéro d'image. **Demandé à la première ouverture**.
- Effet « Sphère, loupe » : réglage **Bords** (vides, en miroir, répétés, étirés) : image pincée sans vide sur les côtés.
- Effet **« Lueur des zones claires »** : ce qui est clair dans l'image rayonne (néons, traits, reflets) ; rayon, intensité, seuil, couleurs de
  l'image ou couleur choisie. (README : 90 effets.)
- Texte : **Nombre animé (compteur)** : compte à rebours, chronomètre, pourcentage, prix… (« Plus que # jours »).
- Formes : contour en **tirets** ou en points, animables, ajustés pour tomber juste sur un rond ou un rectangle.
- Effets : la **couleur** d'un effet (teinte, contour, ombre, lueur…) s'anime comme une valeur : chronomètre, image clé, expression.
- Fond vert : **Enlever les points isolés** (petites taches qui restent autour du sujet).
- Effet **« Papier plié et froissé »** : plis, froissures, encre usée, papier qui change par à-coups (film photo par photo).
- Effet **« Reflet dans l'eau »** : une ville, un logo ou un titre se reflètent dans une eau qui bouge, en perspective.
- Effet **« Cylindre, anneau de texte »** : un texte, un logo ou une image enroulés autour d'un cylindre qui tourne, en perspective ; devant et
  derrière séparés, pour tourner autour d'un objet.
- Effet « Transformer » : **Inclinaison** (l'image se penche), animable, avec le flou de mouvement.
- Calque > **Amener le début du calque ici** (Ctrl+Maj+I) et **la fin** (Ctrl+Maj+O) : le calque se déplace jusqu'à la tête de lecture, avec ses
  images clés, sans être coupé.
- PROPRIÉTÉS : petites flèches dans les champs de nombre (en plus de tirer la valeur ou de l'écrire).

## Optimisations

- « Enlever un élément de la vidéo (IA) » : le décor inventé est redessiné par une plus grosse IA (Wan VACE, sinon Flux Fill) quand le
  moteur IA de la Suite l'a, comme dans Pixane Video ; réglage dans Préférences > Intelligence artificielle.
- « Enlever un élément » : grand élément immobile sur un plan à caméra fixe (monument, affiche) : décor inventé une seule fois puis posé sur
  tout le plan, stable ; ce qui passe devant reste. Dans le ciel, les traînées d'avion et les fils coupés sont prolongés.
- « Détourer » et « Enlever un élément » marchent **sans Pixane Video** : moteur IA livré avec Pixane Motion, modèles (378 Mo) téléchargés à la
  demande, à l'installation (case) ou dans les Préférences.

## Corrections

- Aperçu : quand aucun calque n'est choisi, les repères des lumières 3D (soleil et trait) ne cachent plus l'image.
- Copies avec un retard : l'opacité animée se rejoue pour chaque copie (avant, toutes disparaissaient en même temps que l'original).
- Calque d'effets : quand un effet laisse du vide (écran bombé, éclatement…), l'image d'origine ne se voit plus derrière.
- Masque dessiné sur un calque d'effets : les effets n'agissent maintenant que dans le masque (avant, il était ignoré).
- Flou de mouvement sur une vidéo : la première image n'est plus sombre, et l'image de la vidéo n'est plus dédoublée.
- Flou de mouvement d'un calque très rapide : lisse (avant, 8 images superposées laissaient voir des stries) ; il s'adapte à la vitesse.
- Texte animé lettre par lettre : l'espacement est celui du texte simple (après « Ta », « Va », « To »…, une lettre était mal placée).
- « Choisir toutes les images clés des calques choisis » (Ctrl + Alt + A) prend aussi celles des effets, des masques et des animations de
  texte ; avant, seulement position, échelle, rotation, opacité…
- Plume : pendant qu'on dessine un masque, le calque reste visible en entier (il disparaissait dès le premier clic) ; il est découpé quand le
  tracé se ferme.
- PROPRIÉTÉS : les nombres s'affichent en entier à côté des petites flèches (Position montrait « 96 » pour 960).
- Durées et autres champs en secondes : les flèches et la molette avancent de 0,1 s (0,5 s possible sans taper le nombre).
- Forme avec un contour : « Tirets : écart » (et les réglages du zigzag, du nombre animé et du temps) apparaît tout de suite quand on règle la longueur ; avant, il fallait
  choisir un autre calque et revenir.
