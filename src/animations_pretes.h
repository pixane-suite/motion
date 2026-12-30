// Animations prêtes à l'emploi, posées d'un clic sur les calques choisis : entrées (au début du calque), sorties (à
// sa fin) et accents (à la tête de lecture). Elles posent des images clés ordinaires (position, échelle, rotation,
// opacité), modifiables ensuite comme les autres.
#pragma once

#include "projet.h"

namespace motion {

enum class FamilleAnimPrete { Entree, Sortie, Accent };

struct InfoAnimPrete {
    const char *nom;                    // texte français (traduit à l'affichage)
    FamilleAnimPrete famille;
};

const QVector<InfoAnimPrete> &animationsPretes();
// Pose l'animation n sur le calque (durée en secondes ; t : tête de lecture, pour les accents). Rend faux si le
// calque ne s'y prête pas (son, caméra, lumière).
bool appliquerAnimationPrete(Calque &k, const Composition &c, int n, double duree, double t);
// Scène 3D en taches : elle arrive en points qui s'assemblent (ou se défait en points), de t à t + duree.
void apparitionEnPoints(Calque &k, double t, double duree, bool entree);

} // namespace motion
