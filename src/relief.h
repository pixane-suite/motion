// Relief en volume d'un calque 3D : le contour du calque (texte, forme, image avec transparence…) est tiré en
// profondeur ; côtés et dos sont dessinés en perspective vue par la caméra, éclairés par les lumières de la
// composition (ou par une lumière de studio s'il n'y en a pas). La face avant reste l'image du calque.
#pragma once

#include "lumieres.h"

#include <QColor>
#include <QImage>
#include <QMatrix4x4>
#include <QPolygonF>
#include <QRectF>
#include <QString>
#include <QVector>

namespace motion {

// Contours fermés de la partie opaque d'une image (alpha ≥ 50 %), en pixels de l'image, simplifiés (tolérance en
// pixels) ; chaque contour est orienté : l'intérieur est à gauche quand on le parcourt (x vers la droite, y vers le bas).
QVector<QPolygonF> contoursAlpha(const QImage &img, double tolerance = 0.4);

struct Relief {
    QImage contenu;          // le calque seul, dans ses coordonnées (ARGB prémultiplié)
    QRectF rect;             // rectangle couvert par « contenu » (coordonnées du calque)
    double profondeur = 0;   // épaisseur (unités du calque), vers l'arrière
    QColor couleur;          // côtés ; invalide : les couleurs du bord du calque
    QMatrix4x4 vue;          // calque → repère de la caméra (x droite, y bas, z devant)
    QMatrix4x4 monde;        // calque → espace (lumières)
    double zoom = 1;         // distance focale (pixels de la composition)
    double largeur = 1920, hauteur = 1080;   // composition
    double echelle = 1;      // pixels de l'image par pixel de la composition
    const Scene3D *scene = nullptr;          // lumières (nulle ou vide : lumière de studio)
    QString id;
    bool recoitOmbres = true;
    double brillance = 0;
};

// Ajoute le volume à l'image du calque déjà projetée (face avant) : côtés et dos dessinés dessous si la face avant est
// tournée vers la caméra, par-dessus sinon.
void ajouterRelief(QImage &face, const Relief &r);

} // namespace motion
