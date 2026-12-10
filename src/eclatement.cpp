#include "eclatement.h"

#include <QPainter>
#include <QPointF>
#include <QRect>

#include <algorithm>
#include <cmath>
#include <execution>
#include <numeric>
#include <random>
#include <vector>

namespace motion {

namespace {

struct Graine {
    QPointF p;
    double vx, vy, tourne, bascule, retard;
};

// carte des morceaux (numéro de la graine la plus proche ; -1 : transparent), gardée d'une image à l'autre
struct Carte {
    QRect boite;
    int w = 0, h = 0, n = 0, germe = 0;
    double cx = 0, cy = 0;
    std::vector<int> num;
    std::vector<QPointF> graines;
};

} // namespace

void eclater(QImage &img, const ParamsEclatement &p)
{
    if (p.temps < 0 || img.isNull())
        return;
    if (img.format() != QImage::Format_ARGB32_Premultiplied)
        img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const int W = img.width(), H = img.height();
    // partie opaque
    int x0 = W, y0 = H, x1 = -1, y1 = -1;
    for (int y = 0; y < H; ++y) {
        const QRgb *l = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = 0; x < W; ++x)
            if (qAlpha(l[x])) {
                x0 = std::min(x0, x);
                x1 = std::max(x1, x);
                y0 = std::min(y0, y);
                y1 = std::max(y1, y);
            }
    }
    if (x1 < 0)
        return;
    const QRect boite(x0, y0, x1 - x0 + 1, y1 - y0 + 1);
    const int n = std::clamp(p.morceaux, 2, 2000);
    double rmax = 1;
    for (const QPoint &c : {boite.topLeft(), boite.topRight(), boite.bottomLeft(), boite.bottomRight()})
        rmax = std::max(rmax, std::hypot(c.x() - p.cx, c.y() - p.cy));

    static thread_local Carte carteDuFil;
    Carte &carte = carteDuFil;            // (référence : les fils du calcul parallèle voient celle-ci)
    if (carte.boite != boite || carte.w != W || carte.h != H || carte.n != n || carte.germe != p.germe ||
        std::abs(carte.cx - p.cx) > 0.5 || std::abs(carte.cy - p.cy) > 0.5) {
        carte = Carte{boite, W, H, n, p.germe, p.cx, p.cy, {}, {}};
        std::mt19937 rng(uint32_t(p.germe) * 7919u + uint32_t(n));
        std::uniform_real_distribution<double> u(0, 1);
        // près de l'impact, des morceaux plus petits (graines plus serrées)
        const double rayon = std::max(boite.width(), boite.height()) * 0.45;
        for (int i = 0; i < n; ++i) {
            if (i % 5 < 2) {
                const double a = u(rng) * 2 * M_PI, r = rayon * std::pow(u(rng), 1.6);
                carte.graines.emplace_back(std::clamp(p.cx + std::cos(a) * r, double(x0), double(x1)),
                                           std::clamp(p.cy + std::sin(a) * r, double(y0), double(y1)));
            } else {
                carte.graines.emplace_back(x0 + u(rng) * boite.width(), y0 + u(rng) * boite.height());
            }
        }
        carte.num.assign(size_t(boite.width()) * boite.height(), -1);
        std::vector<int> lignes(size_t(boite.height()));
        std::iota(lignes.begin(), lignes.end(), 0);
        std::for_each(std::execution::par, lignes.begin(), lignes.end(), [&](int j) {
            const QRgb *l = reinterpret_cast<const QRgb *>(img.constScanLine(y0 + j));
            int *dest = carte.num.data() + size_t(j) * boite.width();
            for (int i = 0; i < boite.width(); ++i) {
                if (!qAlpha(l[x0 + i]))
                    continue;
                const double x = x0 + i + 0.5, y = y0 + j + 0.5;
                double meilleur = 1e300;
                int k = 0;
                for (int g = 0; g < n; ++g) {
                    const double dx = carte.graines[size_t(g)].x() - x, dy = carte.graines[size_t(g)].y() - y;
                    const double d = dx * dx + dy * dy;
                    if (d < meilleur) {
                        meilleur = d;
                        k = g;
                    }
                }
                dest[i] = k;
            }
        });
    }
    const int bw = boite.width(), bh = boite.height();
    auto num = [&](int i, int j) { return (i < 0 || j < 0 || i >= bw || j >= bh) ? -1 : carte.num[size_t(j) * bw + i]; };

    // fissures : bords entre deux morceaux, jusqu'où l'avancée est arrivée
    const double avance = p.fissures > 1e-6 ? std::clamp(p.temps / p.fissures, 0.0, 1.0) : 1.0;
    const double portee = avance * rmax * 1.02;
    const int r = std::clamp(int(std::round(p.epaisseur / 2)), 0, 12);
    if (p.epaisseur > 0.05 && portee > 0) {
        std::vector<uchar> bord(size_t(bw) * bh, 0);
        for (int j = 0; j < bh; ++j)
            for (int i = 0; i < bw; ++i) {
                const int a = num(i, j);
                if (a < 0)
                    continue;
                const int b = num(i + 1, j), c = num(i, j + 1);
                if ((b >= 0 && b != a) || (c >= 0 && c != a))
                    if (std::hypot(x0 + i - p.cx, y0 + j - p.cy) <= portee)
                        for (int dj = -r; dj <= r; ++dj)
                            for (int di = -r; di <= r; ++di)
                                if (di * di + dj * dj <= r * r + r && i + di >= 0 && j + dj >= 0 && i + di < bw && j + dj < bh)
                                    bord[size_t(j + dj) * bw + i + di] = 1;
            }
        const double force = std::clamp(p.epaisseur, 0.0, 1.0) * 0.92;   // fissure fine : moins marquée
        const int cr = p.couleur.red(), cg = p.couleur.green(), cb = p.couleur.blue();
        for (int j = 0; j < bh; ++j) {
            QRgb *l = reinterpret_cast<QRgb *>(img.scanLine(y0 + j));
            for (int i = 0; i < bw; ++i)
                if (bord[size_t(j) * bw + i]) {
                    QRgb &q = l[x0 + i];
                    const int a = qAlpha(q);
                    auto m = [&](int v, int c) { return int(v * (1 - force) + c * a / 255.0 * force + 0.5); };
                    q = qRgba(m(qRed(q), cr), m(qGreen(q), cg), m(qBlue(q), cb), a);
                }
        }
    }
    const double depart = p.temps - p.fissures;
    if (depart <= 0)
        return;

    // mouvement de chaque morceau
    std::mt19937 rng(uint32_t(p.germe) * 104729u + 17u);
    std::uniform_real_distribution<double> u(0, 1);
    std::vector<Graine> gr(static_cast<size_t>(n));
    for (int g = 0; g < n; ++g) {
        Graine &x = gr[size_t(g)];
        x.p = carte.graines[size_t(g)];
        double dx = x.p.x() - p.cx, dy = x.p.y() - p.cy;
        const double d = std::hypot(dx, dy);
        if (d < 1e-6) {
            const double a = u(rng) * 2 * M_PI;
            dx = std::cos(a);
            dy = std::sin(a);
        } else {
            dx /= d;
            dy /= d;
        }
        const double v = p.force * (0.35 + 0.65 * u(rng)) * (1.25 - 0.75 * std::min(1.0, d / rmax));
        x.vx = dx * v + (u(rng) - 0.5) * p.force * 0.25;
        x.vy = dy * v + (u(rng) - 0.5) * p.force * 0.25 - p.force * 0.15 * u(rng);   // petit saut vers le haut
        x.tourne = (u(rng) * 2 - 1) * p.rotation;
        x.bascule = (u(rng) * 2 - 1) * p.rotation * M_PI / 180 * 0.9;
        x.retard = std::min(1.0, d / rmax) * 0.3 + u(rng) * 0.06;   // l'impact d'abord, puis vers les bords
    }
    // morceaux découpés (rectangle de chacun)
    std::vector<QRect> rect(static_cast<size_t>(n));
    for (int j = 0; j < bh; ++j)
        for (int i = 0; i < bw; ++i)
            if (const int a = num(i, j); a >= 0)
                rect[size_t(a)] |= QRect(x0 + i, y0 + j, 1, 1);
    std::vector<QImage> morceau(static_cast<size_t>(n));
    for (int g = 0; g < n; ++g)
        if (!rect[size_t(g)].isEmpty()) {
            morceau[size_t(g)] = QImage(rect[size_t(g)].size(), QImage::Format_ARGB32_Premultiplied);
            morceau[size_t(g)].fill(Qt::transparent);
        }
    for (int j = 0; j < bh; ++j) {
        const QRgb *l = reinterpret_cast<const QRgb *>(img.constScanLine(y0 + j));
        for (int i = 0; i < bw; ++i)
            if (const int a = num(i, j); a >= 0) {
                const QRect &rc = rect[size_t(a)];
                reinterpret_cast<QRgb *>(morceau[size_t(a)].scanLine(y0 + j - rc.y()))[x0 + i - rc.x()] = l[x0 + i];
            }
    }
    QImage res(img.size(), QImage::Format_ARGB32_Premultiplied);
    res.fill(Qt::transparent);
    QPainter q(&res);
    q.setRenderHint(QPainter::SmoothPixmapTransform);
    q.setRenderHint(QPainter::Antialiasing);
    // ce qui n'appartient à aucun morceau (hors de la boîte) reste
    {
        QImage reste = img.copy();
        QPainter e(&reste);
        e.setCompositionMode(QPainter::CompositionMode_Clear);
        e.fillRect(boite, Qt::transparent);
        e.end();
        q.drawImage(0, 0, reste);
    }
    // d'abord les morceaux encore en place, puis ceux qui tombent
    for (const int passe : {0, 1})
        for (int g = 0; g < n; ++g) {
            if (morceau[size_t(g)].isNull())
                continue;
            const Graine &x = gr[size_t(g)];
            const double tau = depart - x.retard;
            if ((tau > 0) != (passe == 1))
                continue;
            const QRect &rc = rect[size_t(g)];
            if (tau <= 0) {
                q.drawImage(rc.topLeft(), morceau[size_t(g)]);
                continue;
            }
            const double op = p.disparition > 1e-6 ? std::clamp(1 - tau / p.disparition, 0.0, 1.0) : 1.0;
            if (op <= 0)
                continue;
            const QPointF centre = QRectF(rc).center();
            const QPointF dep(x.vx * tau, x.vy * tau + 0.5 * p.gravite * tau * tau);
            q.save();
            q.setOpacity(op);
            q.translate(centre + dep);
            q.rotate(x.tourne * tau);
            double sx = 1;
            if (p.bascule)
                sx = std::cos(x.bascule * tau);
            q.scale(std::abs(sx) < 0.04 ? 0.04 : sx, 1);
            q.translate(-centre);
            q.drawImage(rc.topLeft(), morceau[size_t(g)]);
            if (p.bascule && std::abs(sx) < 0.999) {   // morceau penché : moins de lumière
                QImage ombre = morceau[size_t(g)];
                QPainter o(&ombre);
                o.setCompositionMode(QPainter::CompositionMode_SourceIn);
                o.fillRect(ombre.rect(), QColor(0, 0, 0, int((1 - std::abs(sx)) * (sx < 0 ? 170 : 120))));
                o.end();
                q.drawImage(rc.topLeft(), ombre);
            }
            q.restore();
        }
    q.end();
    img = res;
}

} // namespace motion
