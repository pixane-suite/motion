#include "suivi.h"
#include "effets.h"
#include "rendu.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace motion {

namespace {

// image en niveaux de gris (nombres à virgule)
struct Gris {
    int l = 0, h = 0;
    std::vector<float> v;
    float at(int x, int y) const { return v[size_t(std::clamp(y, 0, h - 1)) * l + std::clamp(x, 0, l - 1)]; }
    float bil(double x, double y) const
    {
        const int x0 = int(std::floor(x)), y0 = int(std::floor(y));
        const float fx = float(x - x0), fy = float(y - y0);
        return (at(x0, y0) * (1 - fx) + at(x0 + 1, y0) * fx) * (1 - fy) + (at(x0, y0 + 1) * (1 - fx) + at(x0 + 1, y0 + 1) * fx) * fy;
    }
};

Gris gris(const QImage &src)
{
    const QImage im = src.convertToFormat(QImage::Format_ARGB32);
    Gris g;
    g.l = im.width();
    g.h = im.height();
    g.v.resize(size_t(g.l) * g.h);
    for (int y = 0; y < g.h; ++y) {
        const QRgb *s = reinterpret_cast<const QRgb *>(im.constScanLine(y));
        for (int x = 0; x < g.l; ++x)
            g.v[size_t(y) * g.l + x] = 0.299f * qRed(s[x]) + 0.587f * qGreen(s[x]) + 0.114f * qBlue(s[x]);
    }
    return g;
}

Gris reduire(const Gris &g)
{
    Gris r;
    r.l = std::max(1, g.l / 2);
    r.h = std::max(1, g.h / 2);
    r.v.resize(size_t(r.l) * r.h);
    for (int y = 0; y < r.h; ++y)
        for (int x = 0; x < r.l; ++x)
            r.v[size_t(y) * r.l + x] = 0.25f * (g.at(2 * x, 2 * y) + g.at(2 * x + 1, 2 * y) + g.at(2 * x, 2 * y + 1) + g.at(2 * x + 1, 2 * y + 1));
    return r;
}

constexpr int NIVEAUX = 3;
using Pyramide = std::vector<Gris>;

Pyramide pyramide(const QImage &im)
{
    Pyramide p;
    p.push_back(gris(im));
    for (int i = 1; i < NIVEAUX; ++i)
        p.push_back(reduire(p.back()));
    return p;
}

// motif centré (sous le pixel), moyenne retirée, norme 1
struct Motif {
    int m = 0;
    std::vector<float> v;
    bool plat = true;
};

Motif motif(const Gris &g, double cx, double cy, int m)
{
    Motif t;
    t.m = m;
    t.v.resize(size_t(2 * m + 1) * (2 * m + 1));
    double s = 0;
    size_t k = 0;
    for (int j = -m; j <= m; ++j)
        for (int i = -m; i <= m; ++i, ++k) {
            t.v[k] = g.bil(cx + i, cy + j);
            s += t.v[k];
        }
    const float moy = float(s / t.v.size());
    double n = 0;
    for (float &x : t.v) {
        x -= moy;
        n += double(x) * x;
    }
    n = std::sqrt(n);
    t.plat = n < 1e-3 * t.v.size();
    if (!t.plat)
        for (float &x : t.v)
            x = float(x / n);
    return t;
}

// ressemblance (corrélation normalisée, -1..1) du motif avec l'image centrée en (x, y) entiers
double ressemblance(const Gris &g, const Motif &t, int x, int y)
{
    const int m = t.m;
    double s = 0, s2 = 0, st = 0;
    size_t k = 0;
    const bool dedans = x - m >= 0 && y - m >= 0 && x + m < g.l && y + m < g.h;
    for (int j = -m; j <= m; ++j) {
        const float *ligne = dedans ? &g.v[size_t(y + j) * g.l + (x - m)] : nullptr;
        for (int i = -m; i <= m; ++i, ++k) {
            const float v = dedans ? ligne[i + m] : g.at(x + i, y + j);
            s += v;
            s2 += double(v) * v;
            st += double(v) * t.v[k];
        }
    }
    const double n = double(t.v.size());
    const double var = s2 - s * s / n;
    if (var <= 1e-6)
        return -1;
    return st / std::sqrt(var);   // le motif a une moyenne nulle : Σ(v - moy)·t = Σ v·t
}

// meilleure place autour de (cx, cy) dans ±r ; rend la ressemblance, place (sous le pixel si fin)
double chercher(const Gris &g, const Motif &t, double cx, double cy, int r, bool fin, double &bx, double &by)
{
    const int x0 = int(std::lround(cx)), y0 = int(std::lround(cy));
    double meilleur = -2;
    int mx = x0, my = y0;
    for (int dy = -r; dy <= r; ++dy)
        for (int dx = -r; dx <= r; ++dx) {
            const double s = ressemblance(g, t, x0 + dx, y0 + dy);
            if (s > meilleur) {
                meilleur = s;
                mx = x0 + dx;
                my = y0 + dy;
            }
        }
    bx = mx;
    by = my;
    if (fin) {   // parabole sur les voisins : place sous le pixel
        const double c = meilleur, gx = ressemblance(g, t, mx - 1, my), dx = ressemblance(g, t, mx + 1, my);
        const double hy = ressemblance(g, t, mx, my - 1), by2 = ressemblance(g, t, mx, my + 1);
        const double ddx = gx - 2 * c + dx, ddy = hy - 2 * c + by2;
        if (ddx < -1e-9)
            bx += std::clamp(0.5 * (gx - dx) / ddx, -0.5, 0.5);
        if (ddy < -1e-9)
            by += std::clamp(0.5 * (hy - by2) / ddy, -0.5, 0.5);
    }
    return meilleur;
}

// affinage sous le pixel (Lucas-Kanade, translation seule, luminosité corrigée) : le motif (pris dans l'image
// d'avant) est cherché autour de (x, y) dans l'image d'après
void affiner(const Gris &avant, double ax, double ay, const Gris &apres, double &x, double &y, int m)
{
    const int n = 2 * m + 1;
    std::vector<float> t(size_t(n) * n);
    double mt = 0;
    for (int j = -m, k = 0; j <= m; ++j)
        for (int i = -m; i <= m; ++i, ++k) {
            t[k] = avant.bil(ax + i, ay + j);
            mt += t[k];
        }
    mt /= t.size();
    for (int it = 0; it < 8; ++it) {
        double gxx = 0, gxy = 0, gyy = 0, bx = 0, by = 0, mi = 0;
        std::vector<float> v(t.size());
        for (int j = -m, k = 0; j <= m; ++j)
            for (int i = -m; i <= m; ++i, ++k) {
                v[k] = apres.bil(x + i, y + j);
                mi += v[k];
            }
        mi /= v.size();
        for (int j = -m, k = 0; j <= m; ++j)
            for (int i = -m; i <= m; ++i, ++k) {
                const double gx = 0.5 * (apres.bil(x + i + 1, y + j) - apres.bil(x + i - 1, y + j));
                const double gy = 0.5 * (apres.bil(x + i, y + j + 1) - apres.bil(x + i, y + j - 1));
                const double e = (v[k] - mi) - (t[k] - mt);
                gxx += gx * gx;
                gxy += gx * gy;
                gyy += gy * gy;
                bx += gx * e;
                by += gy * e;
            }
        const double det = gxx * gyy - gxy * gxy;
        if (std::abs(det) < 1e-9)
            return;
        const double dx = -(gyy * bx - gxy * by) / det, dy = -(gxx * by - gxy * bx) / det;
        x += std::clamp(dx, -1.0, 1.0);
        y += std::clamp(dy, -1.0, 1.0);
        if (std::hypot(dx, dy) < 0.005)
            return;
    }
}

// recalage sur le motif du départ, qui peut avoir tourné et changé de taille depuis : similitude (a, b : rotation et
// échelle, x, y : place). x' = x + (1 + a) i - b j ; y' = y + b i + (1 + a) j. Rend faux si le calcul échoue.
bool recaler(const Gris &ref, double rx, double ry, const Gris &img, double &x, double &y, double &a, double &b, int m)
{
    const int n = 2 * m + 1;
    std::vector<float> t(size_t(n) * n);
    double mt = 0;
    for (int j = -m, k = 0; j <= m; ++j)
        for (int i = -m; i <= m; ++i, ++k) {
            t[k] = ref.bil(rx + i, ry + j);
            mt += t[k];
        }
    mt /= t.size();
    std::vector<float> v(t.size());
    for (int it = 0; it < 12; ++it) {
        double mi = 0;
        for (int j = -m, k = 0; j <= m; ++j)
            for (int i = -m; i <= m; ++i, ++k) {
                v[k] = img.bil(x + (1 + a) * i - b * j, y + b * i + (1 + a) * j);
                mi += v[k];
            }
        mi /= v.size();
        double H[4][4] = {}, g[4] = {};
        for (int j = -m, k = 0; j <= m; ++j)
            for (int i = -m; i <= m; ++i, ++k) {
                const double X = x + (1 + a) * i - b * j, Y = y + b * i + (1 + a) * j;
                const double gx = 0.5 * (img.bil(X + 1, Y) - img.bil(X - 1, Y)), gy = 0.5 * (img.bil(X, Y + 1) - img.bil(X, Y - 1));
                const double J[4] = {gx * i + gy * j, -gx * j + gy * i, gx, gy};
                const double e = (v[k] - mi) - (t[k] - mt);
                for (int r = 0; r < 4; ++r) {
                    g[r] += J[r] * e;
                    for (int c = 0; c < 4; ++c)
                        H[r][c] += J[r] * J[c];
                }
            }
        // H d = -g (élimination de Gauss)
        double d[4];
        for (int r = 0; r < 4; ++r)
            d[r] = -g[r];
        for (int c = 0; c < 4; ++c) {
            int piv = c;
            for (int r = c + 1; r < 4; ++r)
                if (std::abs(H[r][c]) > std::abs(H[piv][c]))
                    piv = r;
            if (std::abs(H[piv][c]) < 1e-9)
                return false;
            std::swap(H[c], H[piv]);
            std::swap(d[c], d[piv]);
            for (int r = c + 1; r < 4; ++r) {
                const double f = H[r][c] / H[c][c];
                for (int q = c; q < 4; ++q)
                    H[r][q] -= f * H[c][q];
                d[r] -= f * d[c];
            }
        }
        for (int c = 3; c >= 0; --c) {
            for (int q = c + 1; q < 4; ++q)
                d[c] -= H[c][q] * d[q];
            d[c] /= H[c][c];
        }
        a += std::clamp(d[0], -0.1, 0.1);
        b += std::clamp(d[1], -0.1, 0.1);
        x += std::clamp(d[2], -1.0, 1.0);
        y += std::clamp(d[3], -1.0, 1.0);
        if (std::hypot(d[2], d[3]) < 0.003 && std::abs(d[0]) + std::abs(d[1]) < 1e-4)
            break;
    }
    return std::abs(a) < 0.6 && std::abs(b) < 0.8;
}

} // namespace

double ResultatSuivi::perdu(double seuil) const
{
    for (int i = 0; i < confiance.size(); ++i)
        if (confiance[i] < seuil)
            return temps[i];
    return -1;
}

ResultatSuivi suivre(const ImageSuivie &image, double t0, double t1, double pas, const QVector<PisteSuivi> &pistes,
                     const AvanceSuivi &avance)
{
    ResultatSuivi r;
    if (pistes.isEmpty() || pas <= 0 || t1 < t0)
        return r;
    const int n = int(std::floor((t1 - t0) / pas + 1e-6)) + 1;
    QImage im = image(t0);
    if (im.isNull())
        return r;
    r.taille = im.size();
    Pyramide avant = pyramide(im);
    const Pyramide depart = avant;
    QVector<QPointF> pos, vit(pistes.size());
    QVector<QPointF> forme(pistes.size());   // rotation et échelle du motif depuis le départ (a, b)
    for (const PisteSuivi &p : pistes)
        pos << p.depart;
    r.temps << t0;
    r.points << pos;
    r.confiance << 1;
    for (int i = 1; i < n; ++i) {
        if (avance && !avance(i, n - 1)) {
            r.interrompu = true;
            break;
        }
        const double t = t0 + i * pas;
        im = image(t);
        if (im.isNull())
            break;
        const Pyramide apres = pyramide(im);
        double conf = 1;
        QVector<QPointF> nouv = pos;
        for (int k = 0; k < pistes.size(); ++k) {
            const PisteSuivi &ps = pistes[k];
            // de l'image réduite à l'image entière, en partant de la place prévue (même vitesse)
            double px = pos[k].x() + vit[k].x(), py = pos[k].y() + vit[k].y();
            double s = 0;
            for (int niv = NIVEAUX - 1; niv >= 0; --niv) {
                const double f = 1.0 / (1 << niv);
                const int m = std::max(3, int(std::lround(ps.motif * f)));
                const Motif t = motif(avant[niv], pos[k].x() * f, pos[k].y() * f, m);
                const int rayon = niv == NIVEAUX - 1 ? std::max(2, int(std::ceil(ps.zone * f))) : 2;
                double bx, by;
                s = t.plat ? 0 : chercher(apres[niv], t, px * f, py * f, rayon, false, bx, by);
                if (t.plat)
                    break;
                px = bx / f;
                py = by / f;
            }
            if (s > 0) {
                affiner(avant[0], pos[k].x(), pos[k].y(), apres[0], px, py, ps.motif);
                // contre la dérive : recaler sur le motif du départ s'il ressemble encore (tout près)
                double qx = px, qy = py, qa = forme[k].x(), qb = forme[k].y();
                if (recaler(depart[0], ps.depart.x(), ps.depart.y(), apres[0], qx, qy, qa, qb, ps.motif) &&
                    std::hypot(qx - px, qy - py) < 2) {
                    px = qx;
                    py = qy;
                    forme[k] = QPointF(qa, qb);
                }
            }
            vit[k] = QPointF(px, py) - pos[k];
            nouv[k] = QPointF(px, py);
            conf = std::min(conf, s);
        }
        pos = nouv;
        avant = apres;
        r.temps << t;
        r.points << pos;
        r.confiance << conf;
    }
    return r;
}

bool appliquerSuivi(Composition &c, const QString &idVideo, const QString &idCible, const ResultatSuivi &r,
                    ApplicationSuivi a)
{
    const int iv = c.indice(idVideo), ic = c.indice(idCible);
    if (iv < 0 || ic < 0 || r.points.isEmpty() || r.taille.isEmpty())
        return false;
    const Calque video = c.calques[iv];
    Calque &k = c.calques[ic];
    if (a == ApplicationSuivi::Coins) {
        if (iv == ic || r.points[0].size() < 4)
            return false;
        const double fx = double(video.largeur) / r.taille.width(), fy = double(video.hauteur) / r.taille.height();
        // la cible remplit la composition (sans images clés de transformation), puis ses coins sont épinglés
        if (k.genre == Genre::Image || k.genre == Genre::Video || k.genre == Genre::Composition || k.genre == Genre::Couleur) {
            double l = k.largeur, h = k.hauteur;
            l = std::max(1.0, l);
            h = std::max(1.0, h);
            for (Propriete *p : {&k.position, &k.ancrage, &k.echelle, &k.rotation})
                p->cles.clear();
            k.parent.clear();
            k.trois_d = false;
            k.ancrage.valeur = {l / 2, h / 2};
            k.position.valeur = {c.largeur / 2.0, c.hauteur / 2.0};
            k.echelle.valeur = {c.largeur / l * 100, c.hauteur / h * 100};
            k.rotation.valeur = {0};
        }
        int ie = -1;
        for (int i = 0; i < k.effets.size(); ++i)
            if (k.effets[i].type == QLatin1String("coins"))
                ie = i;
        if (ie < 0) {
            k.effets.append(nouvelEffet(QStringLiteral("coins")));
            ie = int(k.effets.size()) - 1;
        }
        Effet &e = k.effets[ie];
        const char *ids[4] = {"haut_gauche", "haut_droit", "bas_droit", "bas_gauche"};
        const double t0 = r.temps[0], t1 = r.temps.last();
        for (const char *id : ids)
            if (Propriete *p = e.param(QString::fromLatin1(id)))
                p->cles.erase(std::remove_if(p->cles.begin(), p->cles.end(),
                                             [&](const ImageCle &x) { return x.temps >= t0 - 1e-9 && x.temps <= t1 + 1e-9; }),
                              p->cles.end());
        for (int i = 0; i < r.temps.size(); ++i) {
            const QTransform mv = Rendu::matrice(c, video, r.temps[i]);
            for (int q = 0; q < 4; ++q) {
                const QPointF ecran = mv.map(QPointF(r.points[i][q].x() * fx, r.points[i][q].y() * fy));
                if (Propriete *p = e.param(QString::fromLatin1(ids[q])))
                    p->ajouterCle(r.temps[i], {ecran.x() / c.largeur * 100, ecran.y() / c.hauteur * 100});
            }
        }
        return true;
    }
    const bool deux = a == ApplicationSuivi::PositionRotationEchelle && r.points[0].size() >= 2;
    // image de la vidéo -> calque vidéo
    const double fx = double(video.largeur) / r.taille.width(), fy = double(video.hauteur) / r.taille.height();
    auto dansCalque = [&](const QPointF &q) { return QPointF(q.x() * fx, q.y() * fy); };
    auto angle = [](const QPointF &a, const QPointF &b) { return std::atan2(b.y() - a.y(), b.x() - a.x()) * 180 / M_PI; };
    auto longueur = [](const QPointF &a, const QPointF &b) { return std::hypot(b.x() - a.x(), b.y() - a.y()); };

    const double t0 = r.temps[0];
    const auto pos0 = k.position.a(t0), ech0 = k.echelle.a(t0);
    const double rot0 = k.rotation.a1(t0);
    const QPointF L0 = dansCalque(r.points[0][0]);
    const QPointF L0b = deux ? dansCalque(r.points[0][1]) : QPointF();

    // anciennes clés remplacées dans le temps suivi
    const double t1 = r.temps.last();
    auto vider = [&](Propriete &p) {
        p.cles.erase(std::remove_if(p.cles.begin(), p.cles.end(), [&](const ImageCle &x) { return x.temps >= t0 - 1e-9 && x.temps <= t1 + 1e-9; }),
                     p.cles.end());
    };
    vider(k.position);
    if (deux) {
        vider(k.rotation);
        vider(k.echelle);
    }
    const bool stabiliser = iv == ic;
    const QTransform mv0 = Rendu::matrice(c, video, t0);
    const QPointF A0 = mv0.map(L0);        // point suivi à l'écran au départ
    for (int i = 0; i < r.temps.size(); ++i) {
        const double t = r.temps[i];
        const QPointF Li = dansCalque(r.points[i][0]);
        double th = 0, s = 1;
        if (deux) {
            const QPointF Lib = dansCalque(r.points[i][1]);
            th = angle(Li, Lib) - angle(L0, L0b);
            if (longueur(L0, L0b) > 1e-6)
                s = longueur(Li, Lib) / longueur(L0, L0b);
        }
        if (stabiliser) {
            // la vidéo bouge à l'envers : le point suivi reste là où il était au départ
            const double rot = rot0 - th, sx = ech0.value(0) / 100 / s, sy = ech0.value(1) / 100 / s;
            QTransform m;
            m.rotate(rot);
            m.scale(sx, sy);
            const auto an = k.ancrage.a(t);
            const QPointF d = m.map(Li - QPointF(an.value(0), an.value(1)));
            k.position.ajouterCle(t, {A0.x() - d.x(), A0.y() - d.y()});
            if (deux) {
                k.rotation.ajouterCle(t, {rot});
                k.echelle.ajouterCle(t, {sx * 100, sy * 100});
            }
        } else {
            // la cible garde sa place par rapport au point suivi (tournée et agrandie avec deux points)
            const QPointF Ai = Rendu::matrice(c, video, t).map(Li);
            QTransform m;
            m.rotate(th);
            m.scale(s, s);
            const QPointF d = m.map(QPointF(pos0.value(0), pos0.value(1)) - A0);
            k.position.ajouterCle(t, {Ai.x() + d.x(), Ai.y() + d.y()});
            if (deux) {
                k.rotation.ajouterCle(t, {rot0 + th});
                k.echelle.ajouterCle(t, {ech0.value(0) * s, ech0.value(1) * s});
            }
        }
    }
    return true;
}

} // namespace motion
