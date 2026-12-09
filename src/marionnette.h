// Marionnette : une image déformée par des épingles (place de repos -> position animée), en gardant les formes le
// plus raides possible (moindres carrés mobiles « rigides » sur une grille de triangles).
#pragma once

#include <QImage>
#include <QPointF>
#include <QRectF>
#include <QVector>

namespace motion {

// Où va le point v (place de repos) quand les épingles vont de « repos » à « vers ».
QPointF deformer(const QVector<QPointF> &repos, const QVector<QPointF> &vers, QPointF v);
// Place de repos d'un point déformé (inverse approché).
QPointF reposDe(const QVector<QPointF> &repos, const QVector<QPointF> &vers, QPointF cible);
// Déforme « source » (couvre « rectSource » en coordonnées du calque, « f » pixels par unité) ; rend l'image
// déformée et son rectangle (coordonnées du calque) dans « rectSortie ».
QImage deformerImage(const QImage &source, const QRectF &rectSource, double f, const QVector<QPointF> &repos,
                     const QVector<QPointF> &vers, QRectF *rectSortie);

} // namespace motion
