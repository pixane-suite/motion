// Contours d'une image (sa transparence ou sa lumière) : polygones fermés, ou tracé de Bézier modifiable à la plume.
// Sert à « Tracer les contours » (menu Calque) et à l'effet Gribouillage.
#pragma once

#include "projet.h"
#include "trace.h"

#include <QImage>
#include <QPolygonF>
#include <QVector>

namespace motion {

struct OptionsContours {
    int canal = 0;                      // 0 : transparence, 1 : lumière (parties claires)
    double seuil = 50;                  // %
    bool inverser = false;              // l'extérieur (ou les parties sombres)
    double tolerance = 1.5;             // écart toléré en pixels : plus grand, moins de points
    double aireMin = 20;                // les taches plus petites sont laissées (pixels carrés)
    int nombreMax = 400;                // les plus grands contours seulement
};

// Polygones fermés (le dernier point ne répète pas le premier), du plus grand au plus petit
QVector<QPolygonF> contoursImage(const QImage &img, const OptionsContours &o);
// Les mêmes en courbes lisses, avec les angles gardés
Trace traceContours(const QImage &img, const OptionsContours &o);

// Le calque seul, sans déplacement, masque ni effet, au temps t ; r : sa place en coordonnées du calque
QImage imageDuCalque(const Projet &p, const Calque &k, double t, QRectF *r);

} // namespace motion
