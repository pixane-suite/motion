// 27 effets de plus (27 et 28/12/2026) : gribouillage, fuites de lumière, netteté, objectifs, vieux écrans, dessin, eau, fonds animés, balayages.
#pragma once

#include "effets.h"

namespace motion {

QVector<DescriptionEffet> effetsPlus();
bool estEffetPlus(const QString &type);
// img : ARGB32 prémultiplié ; t en secondes ; echelle : taille de l'aperçu (1 = pleine taille)
void appliquerEffetPlus(QImage &img, const Effet &e, double t, double echelle);

} // namespace motion
