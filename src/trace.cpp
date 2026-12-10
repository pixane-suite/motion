// Tracés de Bézier et modificateurs de forme. Voir trace.h.
#include "trace.h"

#include <QLineF>
#include <QPolygonF>
#include <algorithm>
#include <cmath>

namespace motion {

namespace {

double longueur(QPointF a)
{
    return std::hypot(a.x(), a.y());
}

QPointF norme(QPointF a)
{
    const double l = longueur(a);
    return l > 1e-12 ? a / l : QPointF();
}

bool nul(QPointF a)
{
    return std::abs(a.x()) < 1e-9 && std::abs(a.y()) < 1e-9;
}

void segment(QPainterPath &c, const PointTrace &a, const PointTrace &b)
{
    if (nul(a.sortie) && nul(b.entree))
        c.lineTo(b.p);
    else
        c.cubicTo(a.p + a.sortie, b.p + b.entree, b.p);
}

QPointF bezier(QPointF p0, QPointF p1, QPointF p2, QPointF p3, double u)
{
    const double v = 1 - u;
    return p0 * (v * v * v) + p1 * (3 * v * v * u) + p2 * (3 * v * u * u) + p3 * (u * u * u);
}

double distanceSegment(QPointF q, QPointF a, QPointF b, double *u)
{
    const QPointF ab = b - a;
    const double l2 = ab.x() * ab.x() + ab.y() * ab.y();
    double s = l2 > 1e-12 ? ((q - a).x() * ab.x() + (q - a).y() * ab.y()) / l2 : 0;
    s = std::clamp(s, 0.0, 1.0);
    *u = s;
    return longueur(q - (a + ab * s));
}

// chemin d'un seul sous-tracé
QPainterPath cheminSous(const SousTrace &s)
{
    return cheminTrace(Trace{s});
}

// arrondir les angles vifs d'un sous-tracé
SousTrace arrondir(const SousTrace &s, double r)
{
    const int n = s.points.size();
    if (n < 3 || r <= 0)
        return s;
    SousTrace o;
    o.ferme = s.ferme;
    const double k = 0.5523;                   // cercle par une cubique
    for (int i = 0; i < n; ++i) {
        const PointTrace &p = s.points[i];
        const bool bout = !s.ferme && (i == 0 || i == n - 1);
        if (bout || !nul(p.entree) || !nul(p.sortie)) {
            o.points << p;
            continue;
        }
        const QPointF av = s.points[(i + n - 1) % n].p, ap = s.points[(i + 1) % n].p;
        const double ra = std::min({r, longueur(av - p.p) / 2, longueur(ap - p.p) / 2});
        if (ra < 1e-6) {
            o.points << p;
            continue;
        }
        const QPointF a = p.p + norme(av - p.p) * ra, b = p.p + norme(ap - p.p) * ra;
        o.points << PointTrace{a, {}, (p.p - a) * k} << PointTrace{b, (p.p - b) * k, {}};
    }
    return o;
}

// gonfler (+) / pincer (−) autour du centre
SousTrace gonfler(const SousTrace &s, QPointF c, double f)
{
    SousTrace o = s;
    for (PointTrace &p : o.points) {
        const QPointF d = p.p - c;
        p.p -= d * f;
        p.entree += d * (2 * f);
        p.sortie += d * (2 * f);
    }
    // les segments droits deviennent des courbes
    return o;
}

// points répartis le long d'un sous-tracé (pas en pixels) ; ferme : sans répéter le premier
QVector<QPointF> echantillons(const QPainterPath &c, bool ferme, double pas)
{
    const double L = c.length();
    QVector<QPointF> r;
    if (L <= 1e-9)
        return r;
    const int n = std::clamp(int(std::ceil(L / pas)), 8, 4000);
    for (int i = 0; i < (ferme ? n : n + 1); ++i)
        r << c.pointAtPercent(c.percentAtLength(L * i / n));
    return r;
}

QPainterPath polyligne(const QVector<QPointF> &pts, bool ferme, bool lisse)
{
    QPainterPath c;
    const int n = pts.size();
    if (n < 2)
        return c;
    if (!lisse) {
        c.moveTo(pts[0]);
        for (int i = 1; i < n; ++i)
            c.lineTo(pts[i]);
    } else {                                   // Catmull-Rom en cubiques
        auto P = [&](int i) { return ferme ? pts[(i % n + n) % n] : pts[std::clamp(i, 0, n - 1)]; };
        c.moveTo(pts[0]);
        const int m = ferme ? n : n - 1;
        for (int i = 0; i < m; ++i) {
            const QPointF p0 = P(i - 1), p1 = P(i), p2 = P(i + 1), p3 = P(i + 2);
            c.cubicTo(p1 + (p2 - p0) / 6, p2 - (p3 - p1) / 6, p2);
        }
    }
    if (ferme)
        c.closeSubpath();
    return c;
}

} // namespace

QVector<double> encoderTrace(const Trace &t)
{
    QVector<double> v{double(t.size())};
    for (const SousTrace &s : t) {
        v << double(s.points.size()) << (s.ferme ? 1.0 : 0.0);
        for (const PointTrace &p : s.points)
            v << p.p.x() << p.p.y() << p.entree.x() << p.entree.y() << p.sortie.x() << p.sortie.y();
    }
    return v;
}

Trace decoderTrace(const QVector<double> &v)
{
    Trace t;
    if (v.isEmpty())
        return t;
    const int ns = std::clamp(int(std::lround(v[0])), 0, 10000);
    int i = 1;
    for (int k = 0; k < ns && i + 2 <= v.size(); ++k) {
        SousTrace s;
        const int n = std::clamp(int(std::lround(v[i])), 0, 1000000);
        s.ferme = v[i + 1] > 0.5;
        i += 2;
        for (int j = 0; j < n && i + 6 <= v.size(); ++j, i += 6)
            s.points << PointTrace{{v[i], v[i + 1]}, {v[i + 2], v[i + 3]}, {v[i + 4], v[i + 5]}};
        t << s;
    }
    return t;
}

QPainterPath cheminTrace(const Trace &t)
{
    QPainterPath c;
    for (const SousTrace &s : t) {
        const int n = s.points.size();
        if (n == 0)
            continue;
        c.moveTo(s.points[0].p);
        for (int i = 1; i < n; ++i)
            segment(c, s.points[i - 1], s.points[i]);
        if (s.ferme && n > 1) {
            segment(c, s.points[n - 1], s.points[0]);
            c.closeSubpath();
        }
    }
    return c;
}

Trace traceDepuisChemin(const QPainterPath &c)
{
    Trace t;
    SousTrace cur;
    auto finir = [&] {
        if (cur.points.size() >= 3 && longueur(cur.points.first().p - cur.points.last().p) < 1e-6) {
            cur.points.first().entree = cur.points.last().entree;
            cur.points.removeLast();
            cur.ferme = true;
        }
        if (!cur.points.isEmpty())
            t << cur;
        cur = {};
    };
    for (int i = 0; i < c.elementCount(); ++i) {
        const QPainterPath::Element e = c.elementAt(i);
        const QPointF q(e.x, e.y);
        if (e.type == QPainterPath::MoveToElement) {
            finir();
            cur.points << PointTrace{q, {}, {}};
        } else if (e.type == QPainterPath::LineToElement) {
            if (cur.points.isEmpty())
                cur.points << PointTrace{q, {}, {}};
            else
                cur.points << PointTrace{q, {}, {}};
        } else if (e.type == QPainterPath::CurveToElement && i + 2 < c.elementCount()) {
            const QPointF c2(c.elementAt(i + 1).x, c.elementAt(i + 1).y), b(c.elementAt(i + 2).x, c.elementAt(i + 2).y);
            if (cur.points.isEmpty())
                cur.points << PointTrace{q, {}, {}};
            cur.points.last().sortie = q - cur.points.last().p;
            cur.points << PointTrace{b, c2 - b, {}};
            i += 2;
        }
    }
    finir();
    return t;
}

Trace traceDepuisPolygone(const QVector<QPointF> &pts, bool ferme)
{
    SousTrace s;
    s.ferme = ferme;
    for (const QPointF &p : pts)
        s.points << PointTrace{p, {}, {}};
    return s.points.isEmpty() ? Trace{} : Trace{s};
}

Trace traceRectangle(const QRectF &r)
{
    return traceDepuisPolygone({r.topLeft(), r.topRight(), r.bottomRight(), r.bottomLeft()}, true);
}

Trace traceEllipse(const QRectF &r)
{
    const double k = 0.5523, rx = r.width() / 2, ry = r.height() / 2;
    const QPointF c = r.center();
    SousTrace s;
    s.ferme = true;
    s.points << PointTrace{c + QPointF(0, -ry), {-rx * k, 0}, {rx * k, 0}}
             << PointTrace{c + QPointF(rx, 0), {0, -ry * k}, {0, ry * k}}
             << PointTrace{c + QPointF(0, ry), {rx * k, 0}, {-rx * k, 0}}
             << PointTrace{c + QPointF(-rx, 0), {0, ry * k}, {0, -ry * k}};
    return {s};
}

void couperSegment(SousTrace &s, int i, double u)
{
    const int n = s.points.size();
    if (n < 2 || i < 0 || i >= n || (!s.ferme && i == n - 1))
        return;
    PointTrace &a = s.points[i];
    PointTrace &b = s.points[(i + 1) % n];
    PointTrace m;
    if (nul(a.sortie) && nul(b.entree)) {
        m.p = a.p + (b.p - a.p) * u;
    } else {                                   // de Casteljau
        const QPointF p0 = a.p, p1 = a.p + a.sortie, p2 = b.p + b.entree, p3 = b.p;
        const QPointF q0 = p0 + (p1 - p0) * u, q1 = p1 + (p2 - p1) * u, q2 = p2 + (p3 - p2) * u;
        const QPointF r0 = q0 + (q1 - q0) * u, r1 = q1 + (q2 - q1) * u;
        m.p = r0 + (r1 - r0) * u;
        m.entree = r0 - m.p;
        m.sortie = r1 - m.p;
        a.sortie = q0 - p0;
        b.entree = q2 - p3;
    }
    s.points.insert(i + 1, m);
}

int segmentProche(const SousTrace &s, QPointF q, double dmax, double *u, double *d)
{
    const int n = s.points.size();
    const int m = s.ferme ? n : n - 1;
    int best = -1;
    double bd = dmax;
    for (int i = 0; i < m; ++i) {
        const PointTrace &a = s.points[i], &b = s.points[(i + 1) % n];
        const QPointF p0 = a.p, p1 = a.p + a.sortie, p2 = b.p + b.entree, p3 = b.p;
        constexpr int N = 32;
        QPointF prec = p0;
        for (int k = 1; k <= N; ++k) {
            const QPointF x = bezier(p0, p1, p2, p3, double(k) / N);
            double v = 0;
            const double dd = distanceSegment(q, prec, x, &v);
            if (dd < bd) {
                bd = dd;
                best = i;
                *u = (k - 1 + v) / N;
            }
            prec = x;
        }
    }
    if (d)
        *d = bd;
    return best;
}

void rendreLisse(SousTrace &s, int i)
{
    const int n = s.points.size();
    if (i < 0 || i >= n)
        return;
    PointTrace &p = s.points[i];
    if (!nul(p.entree) || !nul(p.sortie)) {     // lisse -> angle vif
        p.entree = p.sortie = {};
        return;
    }
    const bool premier = i == 0 && !s.ferme, dernier = i == n - 1 && !s.ferme;
    const QPointF av = premier ? p.p : s.points[(i + n - 1) % n].p;
    const QPointF ap = dernier ? p.p : s.points[(i + 1) % n].p;
    QPointF dir = norme(ap - av);
    if (nul(dir))
        dir = QPointF(1, 0);
    p.entree = premier ? QPointF() : -dir * (longueur(p.p - av) / 3);
    p.sortie = dernier ? QPointF() : dir * (longueur(ap - p.p) / 3);
}

QPainterPath appliquerModificateurs(const QPainterPath &c, const ModificateursForme &m)
{
    const bool rien = m.arrondi <= 0 && std::abs(m.zigzag) < 1e-9 && std::abs(m.tourbillon) < 1e-9 &&
                      std::abs(m.gonfler) < 1e-9 && m.fusion == FusionTraces::Aucune;
    if (rien || c.isEmpty())
        return c;
    Trace t = traceDepuisChemin(c);
    const QPointF centre = c.boundingRect().center();
    for (SousTrace &s : t) {
        if (m.arrondi > 0)
            s = arrondir(s, m.arrondi);
        if (std::abs(m.gonfler) > 1e-9)
            s = gonfler(s, centre, std::clamp(m.gonfler / 100, -2.0, 2.0));
    }
    // zigzag et tourbillon : sur des points répartis le long du tracé
    QVector<QPainterPath> sous;
    for (const SousTrace &s : t) {
        QPainterPath ch = cheminSous(s);
        if (std::abs(m.zigzag) > 1e-9) {
            const int n = std::max(1, m.cretes) * 2;
            const double L = ch.length();
            QVector<QPointF> pts;
            if (L > 1e-9) {
                for (int i = 0; i < (s.ferme ? n : n + 1); ++i) {
                    const double pc = ch.percentAtLength(L * i / n);
                    const double a = ch.angleAtPercent(pc) * M_PI / 180;
                    const QPointF nrm(-std::sin(a), -std::cos(a));   // perpendiculaire (y vers le bas)
                    const bool bout = !s.ferme && (i == 0 || i == n);
                    pts << ch.pointAtPercent(pc) + nrm * (bout ? 0.0 : (i % 2 ? m.zigzag : -m.zigzag));
                }
            }
            ch = polyligne(pts, s.ferme, m.zigzagLisse);
        }
        if (std::abs(m.tourbillon) > 1e-9) {
            const QVector<QPointF> pts0 = echantillons(ch, s.ferme, 3);
            double R = 1e-9;
            for (const QPointF &p : pts0)
                R = std::max(R, longueur(p - centre));
            QVector<QPointF> pts;
            for (const QPointF &p : pts0) {
                const double a = m.tourbillon * M_PI / 180 * (1 - longueur(p - centre) / R);
                const QPointF d = p - centre;
                pts << centre + QPointF(d.x() * std::cos(a) - d.y() * std::sin(a), d.x() * std::sin(a) + d.y() * std::cos(a));
            }
            ch = polyligne(pts, s.ferme, false);
        }
        sous << ch;
    }
    QPainterPath r;
    if (m.fusion == FusionTraces::Aucune || sous.size() < 2) {
        for (const QPainterPath &x : sous)
            r.addPath(x);
        return r;
    }
    r = sous[0];
    r.setFillRule(Qt::WindingFill);
    for (int i = 1; i < sous.size(); ++i) {
        QPainterPath b = sous[i];
        b.setFillRule(Qt::WindingFill);
        switch (m.fusion) {
        case FusionTraces::Union: r = r.united(b); break;
        case FusionTraces::Soustraire: r = r.subtracted(b); break;
        case FusionTraces::Intersection: r = r.intersected(b); break;
        case FusionTraces::Exclusion: r = r.united(b).subtracted(r.intersected(b)); break;
        default: break;
        }
    }
    return r.simplified();
}

} // namespace motion
