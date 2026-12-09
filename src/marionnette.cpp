#include "marionnette.h"

#include <algorithm>
#include <cmath>
#include <complex>

namespace motion {

using Cx = std::complex<double>;

QPointF deformer(const QVector<QPointF> &repos, const QVector<QPointF> &vers, QPointF v)
{
    const int n = int(std::min(repos.size(), vers.size()));
    if (n == 0)
        return v;
    if (n == 1)
        return v + (vers[0] - repos[0]);
    // poids : 1 / distance²
    QVector<double> w(n);
    double sw = 0;
    Cx ps(0, 0), qs(0, 0);
    for (int i = 0; i < n; ++i) {
        const QPointF d = repos[i] - v;
        const double d2 = d.x() * d.x() + d.y() * d.y();
        if (d2 < 1e-12)
            return vers[i];
        w[i] = 1.0 / d2;
        sw += w[i];
        ps += w[i] * Cx(repos[i].x(), repos[i].y());
        qs += w[i] * Cx(vers[i].x(), vers[i].y());
    }
    ps /= sw;
    qs /= sw;
    // rotation la mieux ajustée autour de v (forme complexe des moindres carrés mobiles rigides)
    Cx somme(0, 0);
    for (int i = 0; i < n; ++i) {
        const Cx ph = Cx(repos[i].x(), repos[i].y()) - ps, qh = Cx(vers[i].x(), vers[i].y()) - qs;
        somme += w[i] * qh * std::conj(ph);
    }
    const Cx d = Cx(v.x(), v.y()) - ps;
    Cx r = d;
    if (std::abs(somme) > 1e-12)
        r = somme / std::abs(somme) * d;
    const Cx f = r + qs;
    return {f.real(), f.imag()};
}

QPointF reposDe(const QVector<QPointF> &repos, const QVector<QPointF> &vers, QPointF cible)
{
    QPointF v = cible;
    for (int k = 0; k < 40; ++k) {
        const QPointF e = cible - deformer(repos, vers, v);
        v += e * 0.8;
        if (std::hypot(e.x(), e.y()) < 1e-4)
            break;
    }
    return v;
}

QVector<QPointF> tirerSquelette(const QVector<QPointF> &repos, const QVector<int> &parents, const QVector<QPointF> &positions,
                                int i, QPointF cible)
{
    const int n = int(positions.size());
    QVector<QPointF> pos = positions;
    if (i < 0 || i >= n)
        return pos;
    auto parent = [&](int j) { return j >= 0 && j < parents.size() && parents[j] >= 0 && parents[j] < n ? parents[j] : -1; };
    // chaîne : racine ... i
    QVector<int> chaine{i};
    for (int j = parent(i); j >= 0 && !chaine.contains(j) && chaine.size() < n; j = parent(j))
        chaine.prepend(j);
    const int m = int(chaine.size());
    if (m == 1) {
        pos[i] = cible;
    } else {
        QVector<double> L(m - 1);
        double total = 0;
        for (int j = 0; j + 1 < m; ++j) {
            L[j] = QLineF(repos[chaine[j]], repos[chaine[j + 1]]).length();
            total += L[j];
        }
        QVector<QPointF> p(m);
        for (int j = 0; j < m; ++j)
            p[j] = pos[chaine[j]];
        const QPointF racine = p[0];
        auto vers = [](QPointF a, QPointF b, double l) {
            const double d = QLineF(a, b).length();
            return d < 1e-9 ? a + QPointF(l, 0) : a + (b - a) * (l / d);
        };
        if (QLineF(racine, cible).length() >= total) {            // trop loin : le bras se tend
            for (int j = 1; j < m; ++j)
                p[j] = vers(p[j - 1], cible, L[j - 1]);
        } else {                                                   // FABRIK : aller-retours jusqu'à toucher la cible
            for (int it = 0; it < 30; ++it) {
                p[m - 1] = cible;
                for (int j = m - 2; j >= 0; --j)
                    p[j] = vers(p[j + 1], p[j], L[j]);
                p[0] = racine;
                for (int j = 1; j < m; ++j)
                    p[j] = vers(p[j - 1], p[j], L[j - 1]);
                if (QLineF(p[m - 1], cible).length() < 0.01)
                    break;
            }
        }
        for (int j = 0; j < m; ++j)
            pos[chaine[j]] = p[j];
    }
    // les autres épingles suivent leur parent (dans l'ordre de profondeur), en tournant avec l'os du parent
    QVector<int> profondeur(n, 0);
    for (int j = 0; j < n; ++j)
        for (int a = parent(j), s = 0; a >= 0 && s < n; a = parent(a), ++s)
            ++profondeur[j];
    QVector<int> ordre(n);
    for (int j = 0; j < n; ++j)
        ordre[j] = j;
    std::stable_sort(ordre.begin(), ordre.end(), [&](int a, int b) { return profondeur[a] < profondeur[b]; });
    for (int j : ordre) {
        const int pa = parent(j);
        if (pa < 0 || chaine.contains(j))
            continue;
        double angle = 0;
        if (const int pp = parent(pa); pp >= 0) {
            const QPointF a0 = positions[pa] - positions[pp], a1 = pos[pa] - pos[pp];
            angle = std::atan2(a1.y(), a1.x()) - std::atan2(a0.y(), a0.x());
        }
        const QPointF d = positions[j] - positions[pa];
        const double c = std::cos(angle), s = std::sin(angle);
        pos[j] = pos[pa] + QPointF(d.x() * c - d.y() * s, d.x() * s + d.y() * c);
    }
    return pos;
}

namespace {

inline QRgb echantillon(const QImage &img, double x, double y)
{
    x -= 0.5;
    y -= 0.5;
    const int x0 = int(std::floor(x)), y0 = int(std::floor(y));
    const double fx = x - x0, fy = y - y0;
    const int w = img.width(), h = img.height();
    auto px = [&](int a, int b) -> QRgb {
        if (a < 0 || b < 0 || a >= w || b >= h)
            return 0;
        return reinterpret_cast<const QRgb *>(img.constScanLine(b))[a];
    };
    const QRgb a = px(x0, y0), b = px(x0 + 1, y0), c = px(x0, y0 + 1), d = px(x0 + 1, y0 + 1);
    auto canal = [&](int s) {
        const double v = ((a >> s) & 255) * (1 - fx) * (1 - fy) + ((b >> s) & 255) * fx * (1 - fy) +
                         ((c >> s) & 255) * (1 - fx) * fy + ((d >> s) & 255) * fx * fy;
        return uint(std::clamp(int(v + 0.5), 0, 255));
    };
    return (canal(24) << 24) | (canal(16) << 16) | (canal(8) << 8) | canal(0);
}

} // namespace

QImage deformerImage(const QImage &source0, const QRectF &rectSource, double f, const QVector<QPointF> &repos,
                     const QVector<QPointF> &vers, QRectF *rectSortie)
{
    const QImage source = source0.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    // grille : environ 10 pixels par case, 80 cases au plus par côté
    const int nx = std::clamp(int(source.width() / 10.0), 2, 80), ny = std::clamp(int(source.height() / 10.0), 2, 80);
    QVector<QPointF> s((nx + 1) * (ny + 1)), d((nx + 1) * (ny + 1));
    QRectF boite;
    for (int j = 0; j <= ny; ++j)
        for (int i = 0; i <= nx; ++i) {
            const QPointF p(rectSource.left() + rectSource.width() * i / nx, rectSource.top() + rectSource.height() * j / ny);
            const int k = j * (nx + 1) + i;
            s[k] = p;
            d[k] = deformer(repos, vers, p);
            boite = boite.isNull() ? QRectF(d[k], QSizeF(0.001, 0.001)) : boite.united(QRectF(d[k], QSizeF(0.001, 0.001)));
        }
    // image de sortie (taille limitée)
    const double fs = std::min(f, 8000.0 / std::max({1.0, boite.width(), boite.height()}));
    const QRectF rs(std::floor(boite.left() * fs) / fs, std::floor(boite.top() * fs) / fs, 0, 0);
    const int W = std::max(1, int(std::ceil((boite.right() - rs.left()) * fs)) + 1),
              H = std::max(1, int(std::ceil((boite.bottom() - rs.top()) * fs)) + 1);
    QImage sortie(W, H, QImage::Format_ARGB32_Premultiplied);
    sortie.fill(Qt::transparent);
    QVector<uchar> pris(size_t(W) * H, 0);
    auto triangle = [&](int a, int b, int c) {
        const QPointF D[3] = {(d[a] - rs.topLeft()) * fs, (d[b] - rs.topLeft()) * fs, (d[c] - rs.topLeft()) * fs};
        const QPointF S[3] = {(s[a] - rectSource.topLeft()) * f, (s[b] - rectSource.topLeft()) * f, (s[c] - rectSource.topLeft()) * f};
        const double aire = (D[1].x() - D[0].x()) * (D[2].y() - D[0].y()) - (D[2].x() - D[0].x()) * (D[1].y() - D[0].y());
        if (std::abs(aire) < 1e-9)
            return;
        const int x0 = std::max(0, int(std::floor(std::min({D[0].x(), D[1].x(), D[2].x()})))),
                  x1 = std::min(W - 1, int(std::ceil(std::max({D[0].x(), D[1].x(), D[2].x()})))),
                  y0 = std::max(0, int(std::floor(std::min({D[0].y(), D[1].y(), D[2].y()})))),
                  y1 = std::min(H - 1, int(std::ceil(std::max({D[0].y(), D[1].y(), D[2].y()}))));
        for (int y = y0; y <= y1; ++y) {
            QRgb *ligne = reinterpret_cast<QRgb *>(sortie.scanLine(y));
            for (int x = x0; x <= x1; ++x) {
                const double px = x + 0.5, py = y + 0.5;
                const double l1 = ((D[2].x() - D[0].x()) * (py - D[0].y()) - (px - D[0].x()) * (D[2].y() - D[0].y())) / -aire;
                const double l2 = ((D[1].x() - D[0].x()) * (py - D[0].y()) - (px - D[0].x()) * (D[1].y() - D[0].y())) / aire;
                const double l0 = 1 - l1 - l2;
                if (l0 < -1e-6 || l1 < -1e-6 || l2 < -1e-6)
                    continue;
                uchar &p = pris[size_t(y) * W + x];
                if (p)
                    continue;
                p = 1;
                const QPointF q = S[0] * l0 + S[1] * l1 + S[2] * l2;
                ligne[x] = echantillon(source, q.x(), q.y());
            }
        }
    };
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i) {
            const int a = j * (nx + 1) + i, b = a + 1, c = a + nx + 1, e = c + 1;
            triangle(a, b, e);
            triangle(a, e, c);
        }
    if (rectSortie)
        *rectSortie = QRectF(rs.left(), rs.top(), W / fs, H / fs);
    return sortie;
}

} // namespace motion
