// Incrustation (fond vert, fond bleu ou toute couleur) : transparence par différence de couleur, suppression du
// débordement (le vert renvoyé sur les bords et les cheveux) en gardant la lumière, bords resserrés / élargis et
// adoucis, vue du cache en noir et blanc pour le vérifier.
#pragma once

#include "effets.h"

namespace motion {

QVector<DescriptionEffet> effetsIncrustation();
bool estIncrustation(const QString &type);
void incruster(QImage &img, const Effet &e, double t, double echelle);

} // namespace motion
