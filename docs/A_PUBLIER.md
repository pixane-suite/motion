# À publier (prochaine version)

Carnet tenu à chaque modification : on ne publie que quand chrypox le dit. Ce jour-là, cette liste sert à écrire le README et les notes de
version ; puis le carnet est vidé.

**Dernière publication : 0.2.0** (30/12/2026, pré-version, signée : pixane-maj.json + .sig ; wiki à jour).
Une version publiée se corrige avec le numéro suivant.

## Nouveautés

- **Menu 3D** : scène pour commencer, formes 3D (cube, sphère, cylindre, cône, pyramide, anneau, capsule, sol), texte en relief,
  huit mouvements de caméra et quatre éclairages prêts.
- **Objets 3D animés** : les animations contenues dans les fichiers glTF (squelettes, déplacements, déformations) sont jouées ;
  choix de l'animation, vitesse, départ, répétition.
- **3D plus réaliste** : ombres portées par les objets, environnements qui éclairent et se reflètent (quatre prêts, ou une image
  panoramique .hdr, .jpg, .png), matières (mate, laquée, métal, miroir…), objets qui se croisent.
- **Vues de travail 3D** : dessus, face, côtés, arrière et vue libre ; flèches et anneaux pour déplacer et tourner sur un seul axe ;
  caméra à point visé.
- **Scènes 3D filmées (Gaussian Splatting)** : `.ply`, `.splat` et `.spz` s'importent, se tournent et se filment avec la caméra ;
  nuages de points `.ply` aussi. « Cacher devant la caméra » enlève les taches gênantes devant le sujet.
- **Apparition en points** : la scène arrive en points épars qui se rassemblent jusqu'à l'image complète, ou se défait de la même façon
  (sens, dispersion, mouvement, taille et couleur des points réglables et animables).
- **Objets 3D `.obj`** (matières et images), **`.stl`** et **`.ply`**, en plus du glTF.

## Optimisations

- **Objets 3D dessinés plus vite** : le dessin, les ombres et l'éclairage se partagent tous les cœurs du processeur (environ un quart de temps en moins sur la scène de départ), images identiques.
## Corrections
