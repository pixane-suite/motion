// Ce qu'une modification change dans les images d'une composition : les passages à recalculer. Sert à l'aperçu calculé
// d'avance. Dans le doute, tout est à refaire : une image gardée doit toujours être juste.
#pragma once

#include "projet.h"

#include <QPair>
#include <QVector>

namespace motion {

struct Changements {
    bool tout = false;
    QVector<QPair<double, double>> passages;     // secondes, dans la composition ; vide et tout faux : aucune image ne change
    bool touche(double t) const;
};

Changements changements(const Projet &avant, const Projet &apres, const QString &comp);

} // namespace motion
