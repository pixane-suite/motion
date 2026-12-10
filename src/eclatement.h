// Éclatement : le calque se fissure à partir d'un point d'impact, puis se casse en morceaux qui partent, tournent,
// basculent et tombent (gravité), et s'effacent. Les morceaux sont des cellules de Voronoï, plus petites près de
// l'impact ; les fissures avancent depuis l'impact pendant la durée choisie, et restent au bord des morceaux.
#pragma once

#include <QColor>
#include <QImage>

namespace motion {

struct ParamsEclatement {
    double temps = 0;          // secondes depuis l'impact (négatif : rien encore)
    double fissures = 0.6;     // secondes pendant lesquelles les fissures avancent, avant que les morceaux partent
    double cx = 0, cy = 0;     // point d'impact (pixels de l'image)
    int morceaux = 80;
    double force = 300;        // vitesse de départ (pixels de l'image par seconde)
    double gravite = 1400;     // pixels de l'image par seconde²
    double rotation = 220;     // degrés par seconde (au plus)
    bool bascule = true;       // les morceaux basculent aussi en profondeur
    double epaisseur = 2;      // fissures (pixels de l'image)
    QColor couleur{25, 20, 18};
    double disparition = 1.2;  // secondes pour s'effacer après le départ (0 : jamais)
    int germe = 1;
};

void eclater(QImage &img, const ParamsEclatement &p);

} // namespace motion
