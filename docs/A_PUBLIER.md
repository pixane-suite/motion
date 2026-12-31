# À publier (prochaine version)

Carnet tenu à chaque modification : on ne publie que quand chrypox le dit. Ce jour-là, cette liste sert à écrire le README et les notes de
version ; puis le carnet est vidé.

**Dernière publication : 0.3.0** (30/12/2026, pré-version, signée : pixane-maj.json + .sig ; wiki à jour).
Une version publiée se corrige avec le numéro suivant.

## Nouveautés

- **PROPRIÉTÉS rangé en cartes** : un sujet par carte, une seule ouverte à la fois, un point de couleur là où quelque chose est réglé,
  « Chercher un réglage… » en haut. Les effets, masques et animations tiennent chacun sur une ligne ; le dernier ajouté s'ouvre tout seul ;
  l'ordre des effets se change en tirant. Un calque ajouté ouvre sa carte : Forme, Texte, Lumière, Caméra, Effets… Les boutons d'images clés n'apparaissent que sur les valeurs animées.

## Optimisations

## Corrections

- **Enlever un élément de la vidéo (IA)** : la finition par l'IA vidéo pouvait laisser une tache de couleur à la place de l'élément ; elle est
  maintenant repérée et refusée (moteur de Pixane Video, ia_video.inc).
- **PROPRIÉTÉS : chaque nombre a son nom** (Horizontal, Vertical, Largeur, Hauteur, Profondeur), aussi dans la barre d'options ; les cases de
  couleur sont plus petites et alignées avec les autres réglages ; un compteur n'a plus de deuxième champ inutile.
- **Règle du temps en secondes** : elle n'écrit plus que des temps où la tête de lecture peut s'arrêter (0,25 à 24 images par seconde, 0,20 à 25,
  0,10 à 30) ; avant, elle montrait 0,10 – 0,20 – 0,30 même quand aucune image n'y tombait.
- **Cases à cocher** : bien visibles sur le fond des cartes, même vides, en thème sombre et en thème clair.
- **Panneau détaché** : en changeant de disposition, PROPRIÉTÉS pouvait revenir vide ; il reprend toujours sa place.
- **Icône à la bonne taille** : dans la barre des tâches et les raccourcis, elle est aussi grande que celles de Pixane Photo et des autres programmes.
