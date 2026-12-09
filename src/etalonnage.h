// Étalonnage : roues de couleur (ombres, tons moyens, hautes lumières), teinte / saturation / luminosité par gamme de
// couleurs, balance des blancs, LUT .cube (1D ou 3D, interpolation trilinéaire), Colorama (dégradé selon la lumière).
#pragma once

#include "effets.h"

namespace motion {

QVector<DescriptionEffet> effetsEtalonnage();
bool estEtalonnage(const QString &type);
void etalonner(QImage &img, const Effet &e, double t);

// LUT .cube lue (gardée en mémoire tant que le fichier ne change pas) ; vide si illisible
struct Lut {
    int taille = 0;                     // côtés du cube (3D) ; 0 : 1D
    int taille1d = 0;
    double mini[3] = {0, 0, 0}, maxi[3] = {1, 1, 1};
    std::vector<float> v;               // r, g, b ; rouge le plus rapide
    QString erreur;
    bool valide() const { return (taille > 1 || taille1d > 1) && erreur.isEmpty(); }
    void appliquer(double &r, double &g, double &b) const;
};
Lut lireLut(const QString &fichier);

} // namespace motion
