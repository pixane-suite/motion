#include "contours.h"
#include "rendu.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace motion {

namespace {

double aire(const QPolygonF &p)
{
    double s = 0;
    for (int i = 0, n = int(p.size()); i < n; ++i) {
        const QPointF &a = p[i], &b = p[(i + 1) % n];
        s += a.x() * b.y() - b.x() * a.y();
    }
    return s / 2;
}

double ecartSegment(const QPointF &p, const QPointF &a, const QPointF &b)
{
    const QPointF d = b - a;
    const double l2 = QPointF::dotProduct(d, d);
    const double u = l2 > 0 ? std::clamp(QPointF::dotProduct(p - a, d) / l2, 0.0, 1.0) : 0;
    const QPointF e = p - (a + d * u);
    return std::hypot(e.x(), e.y());
}

// Douglas-Peucker sur un polygone fermé, coupé à ses deux points les plus éloignés (sans récursion)
QPolygonF simplifier(const QPolygonF &p, double tol)
{
    const int n = int(p.size());
    if (n < 5 || tol <= 0)
        return p;
    int loin = 0;
    double dm = -1;
    for (int i = 1; i < n; ++i)
        if (const double d = std::hypot(p[i].x() - p[0].x(), p[i].y() - p[0].y()); d > dm)
            dm = d, loin = i;
    std::vector<char> garde(size_t(n) + 1, 0);
    garde[0] = garde[size_t(loin)] = garde[size_t(n)] = 1;
    std::vector<std::pair<int, int>> pile{{0, loin}, {loin, n}};
    while (!pile.empty()) {
        const auto [a, b] = pile.back();
        pile.pop_back();
        int k = -1;
        double e = tol;
        for (int i = a + 1; i < b; ++i)
            if (const double d = ecartSegment(p[i], p[a], p[b % n]); d > e)
                e = d, k = i;
        if (k > 0) {
            garde[size_t(k)] = 1;
            pile.push_back({a, k});
            pile.push_back({k, b});
        }
    }
    QPolygonF r;
    for (int i = 0; i < n; ++i)
        if (garde[size_t(i)])
            r << p[i];
    return r;
}

} // namespace

QVector<QPolygonF> contoursImage(const QImage &source, const OptionsContours &o)
{
    QVector<QPolygonF> res;
    if (source.isNull())
        return res;
    const QImage img = source.format() == QImage::Format_ARGB32_Premultiplied ? source : source.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    // valeurs aux centres des pixels, avec une bordure vide : chaque contour se referme
    const int W = img.width() + 2, H = img.height() + 2;
    const float iso = float(std::clamp(o.seuil, 0.5, 99.5) * 2.55);
    std::vector<float> v(size_t(W) * H, 0.f);
    for (int y = 0; y < img.height(); ++y) {
        const QRgb *l = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        float *d = &v[size_t(y + 1) * W + 1];
        for (int x = 0; x < img.width(); ++x) {
            const float a = o.canal == 0 ? float(qAlpha(l[x])) : 0.299f * qRed(l[x]) + 0.587f * qGreen(l[x]) + 0.114f * qBlue(l[x]);
            d[x] = o.inverser ? 255 - a : a;
        }
    }
    // chaque case de 4 valeurs relie ses arêtes traversées, le dedans toujours du même côté
    const int horiz = W * H;                         // arêtes : horizontales d'abord, puis verticales
    std::vector<int> suite(size_t(horiz) * 2, -1);
    for (int y = 0; y + 1 < H; ++y)
        for (int x = 0; x + 1 < W; ++x) {
            const int i = y * W + x;
            const int cas = (v[size_t(i)] >= iso ? 1 : 0) | (v[size_t(i) + 1] >= iso ? 2 : 0) | (v[size_t(i) + W + 1] >= iso ? 4 : 0) |
                            (v[size_t(i) + W] >= iso ? 8 : 0);
            if (cas == 0 || cas == 15)
                continue;
            const int ht = i, ba = i + W, ga = horiz + i, dr = horiz + i + 1;
            auto lien = [&](int a, int b) { suite[size_t(a)] = b; };
            switch (cas) {
            case 1: lien(ga, ht); break;
            case 2: lien(ht, dr); break;
            case 3: lien(ga, dr); break;
            case 4: lien(dr, ba); break;
            case 5: lien(ga, ht); lien(dr, ba); break;
            case 6: lien(ht, ba); break;
            case 7: lien(ga, ba); break;
            case 8: lien(ba, ga); break;
            case 9: lien(ba, ht); break;
            case 10: lien(ht, dr); lien(ba, ga); break;
            case 11: lien(ba, dr); break;
            case 12: lien(dr, ga); break;
            case 13: lien(dr, ht); break;
            case 14: lien(ht, ga); break;
            }
        }
    auto point = [&](int e) {
        const bool ho = e < horiz;
        const int i = ho ? e : e - horiz, x = i % W, y = i / W;
        const float a = v[size_t(i)], b = v[size_t(i) + (ho ? 1 : W)];
        const double u = std::abs(b - a) > 1e-6f ? std::clamp(double((iso - a) / (b - a)), 0.0, 1.0) : 0.5;
        return QPointF(x - 0.5 + (ho ? u : 0), y - 0.5 + (ho ? 0 : u));       // −1 de bordure, +0,5 : centre du pixel
    };
    QVector<QPair<double, QPolygonF>> tous;
    for (int d = 0; d < horiz * 2; ++d) {
        if (suite[size_t(d)] < 0)
            continue;
        QPolygonF p;
        for (int e = d; e >= 0 && suite[size_t(e)] >= 0;) {
            p << point(e);
            const int s = suite[size_t(e)];
            suite[size_t(e)] = -1;
            e = s;
        }
        if (p.size() < 3)
            continue;
        if (const double a = std::abs(aire(p)); a >= o.aireMin)
            tous << qMakePair(a, p);
    }
    std::stable_sort(tous.begin(), tous.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    for (int i = 0; i < std::min<int>(int(tous.size()), std::max(1, o.nombreMax)); ++i)
        if (const QPolygonF p = simplifier(tous[i].second, o.tolerance); p.size() >= 3)
            res << p;
    return res;
}

Trace traceContours(const QImage &img, const OptionsContours &o)
{
    Trace t;
    for (const QPolygonF &p : contoursImage(img, o)) {
        const int n = int(p.size());
        SousTrace s;
        s.ferme = true;
        for (int i = 0; i < n; ++i) {
            PointTrace q;
            q.p = p[i];
            const QPointF av = p[i] - p[(i + n - 1) % n], ap = p[(i + 1) % n] - p[i];
            const double la = std::hypot(av.x(), av.y()), lp = std::hypot(ap.x(), ap.y());
            if (la > 1e-6 && lp > 1e-6 && QPointF::dotProduct(av, ap) / (la * lp) > 0.6) {   // moins de 53° : une courbe
                QPointF d = av / la + ap / lp;
                d /= std::max(1e-6, std::hypot(d.x(), d.y()));
                q.entree = -d * (la / 3);
                q.sortie = d * (lp / 3);
            }
            s.points << q;
        }
        t << s;
    }
    return t;
}

QImage imageDuCalque(const Projet &p, const Calque &k, double t, QRectF *place)
{
    Rendu r;
    const QRectF b = r.contenu(p, k, t).toAlignedRect();
    if (place)
        *place = b;
    if (b.isEmpty() || b.width() > 16384 || b.height() > 16384)
        return {};
    Calque s = k;
    s.parent.clear();
    s.ancrage = Propriete{QStringLiteral("ancrage"), {0, 0}};
    s.position = Propriete{QStringLiteral("position"), {-b.x(), -b.y()}};
    s.echelle = Propriete{QStringLiteral("echelle"), {100, 100}};
    s.rotation = Propriete{QStringLiteral("rotation"), {0}};
    s.opacite = Propriete{QStringLiteral("opacite"), {100}};
    s.trois_d = s.flou_mouvement = s.orienter_trajet = false;
    s.visible = true;
    s.solo = false;
    s.fusion = Fusion::Normal;
    s.cache = Cache::Aucun;
    s.copies.actif = false;
    s.effets.clear();
    if (!s.trace_texte)                 // (un masque peut porter le texte)
        s.masques.clear();
    Composition c;
    c.id = QStringLiteral("contours");
    c.largeur = int(b.width());
    c.hauteur = int(b.height());
    c.fond = Qt::transparent;
    c.calques << s;
    return r.image(p, c, std::clamp(t, k.entree, std::max(k.entree, k.sortie - 1e-4)), 1.0);
}

} // namespace motion
