// Tracés de Bézier (plume) : formes libres et masques, animables. Un tracé est rangé dans une valeur animable
// (Propriete) sous forme de nombres : [nombre de sous-tracés, puis pour chacun : nombre de points, fermé (0 / 1),
// puis par point : x, y, poignée d'entrée (dx, dy), poignée de sortie (dx, dy)]. Deux images clés qui ont le même
// nombre de points se fondent l'une dans l'autre (masques animés, formes qui changent).
// Modificateurs de forme : arrondir les angles, zigzag, tourbillon, gonfler / pincer, fusion des sous-tracés.
#pragma once

#include <QPainterPath>
#include <QPointF>
#include <QVector>

namespace motion {

struct PointTrace {
    QPointF p;
    QPointF entree, sortie;             // poignées (décalage depuis p) ; nulles : angle vif
};

struct SousTrace {
    QVector<PointTrace> points;
    bool ferme = false;
};

using Trace = QVector<SousTrace>;

QVector<double> encoderTrace(const Trace &t);
Trace decoderTrace(const QVector<double> &v);
QPainterPath cheminTrace(const Trace &t);
// Tracé d'un chemin Qt (droites et courbes ; les quadratiques deviennent cubiques)
Trace traceDepuisChemin(const QPainterPath &c);
// Polygone (anciens masques et anciennes formes « Trace »)
Trace traceDepuisPolygone(const QVector<QPointF> &pts, bool ferme);
// Rectangle et ellipse (nouveaux masques)
Trace traceRectangle(const QRectF &r);
Trace traceEllipse(const QRectF &r);

// Coupe le segment i (du point i au suivant) au paramètre u (0..1) : un point de plus, la courbe ne change pas.
void couperSegment(SousTrace &s, int i, double u);
// Le point le plus proche du segment : rend l'indice du segment et u, ou -1 si plus loin que dmax.
int segmentProche(const SousTrace &s, QPointF q, double dmax, double *u, double *d = nullptr);
// Point lisse : poignées alignées, dans la direction de ses voisins ; ou angle vif (poignées nulles).
void rendreLisse(SousTrace &s, int i);

// ------------------------------------------------------------------ modificateurs
enum class FusionTraces { Aucune, Union, Soustraire, Intersection, Exclusion };

struct ModificateursForme {
    double arrondi = 0;                 // rayon des angles (px)
    double zigzag = 0;                  // taille des crêtes (px), 0 = aucun
    int cretes = 10;                    // crêtes par sous-tracé
    bool zigzagLisse = false;
    double tourbillon = 0;              // degrés au centre
    double gonfler = 0;                 // % : + gonfle, − pince
    FusionTraces fusion = FusionTraces::Aucune;
};

QPainterPath appliquerModificateurs(const QPainterPath &c, const ModificateursForme &m);

} // namespace motion
