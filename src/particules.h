// Particules réalistes (effet « Particules » et ses modèles : feu, fumée, étincelles, explosion, neige, pluie, poussière
// magique, confettis, désintégration). Chaque particule est recalculée depuis sa naissance à chaque image : même
// résultat dans l'aperçu, à l'exportation et quel que soit l'ordre des images.
//
// Réalisme : tourbillons « fluides » (rotationnel d'un bruit, sans source ni puits, comme une fumée), résistance de
// l'air, poussée (gravité négative), vent, sol (rebond, arrêt, éclaboussures), profondeur avec perspective, textures de
// fumée et de flammes faites par le programme, flou de mouvement selon la vitesse, couleur qui change au fil de la vie
// (trois teintes), lumière additive qui s'éteint (feu → fumée), halo, scintillement, confettis qui se retournent.
#pragma once

#include "effets.h"

namespace motion {

QVector<DescriptionEffet> effetsParticules();          // ajoutés au catalogue (famille « Particules »)
bool estParticules(const QString &type);
// effets posés par le menu : plusieurs systèmes pour les modèles complets (feu : fumée, flammes, braises…)
QVector<Effet> nouveauxEffets(const QString &type);
void dessinerParticules(QImage &img, const Effet &e, double t, double echelle);

} // namespace motion
