// Modèles prêts à l'emploi : bandeaux nom / fonction, titres, logo animé, transitions, bouton « S'abonner ». Chaque
// modèle est une composition (taille de la composition ouverte, fond transparent) dont les textes et la couleur sont
// publiés : on les change dans PROPRIÉTÉS sans ouvrir la composition.
#pragma once

#include "projet.h"

namespace motion {

struct InfoModele {
    const char *nom;
    const char *famille;
    double duree;
};

const QVector<InfoModele> &modeles();
Composition creerModele(int n, const Composition &parent);

} // namespace motion
