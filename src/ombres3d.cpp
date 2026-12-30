// Ombres des objets 3D : l'objet est vu depuis la lumière (carte des distances) ; ce qui est derrière lui est à l'ombre.
// Une carte par lumière et par objet, cadrée sur l'objet. Une deuxième carte, plus grossière, donne le bord doux sur les autres
// calques ; l'objet se fait aussi de l'ombre à lui-même (carte fine).
#include "lumieres.h"
#include "modele3d.h"

#include <algorithm>
#include <cmath>
#include <execution>
#include <limits>

namespace motion {

namespace {

const float LOIN = std::numeric_limits<float>::max();

void axes(const QVector3D &z, QVector3D *x, QVector3D *y)
{
    *x = QVector3D::crossProduct(std::abs(z.y()) < 0.9f ? QVector3D(0, 1, 0) : QVector3D(1, 0, 0), z).normalized();
    *y = QVector3D::crossProduct(z, *x);
}

// place dans la carte (0..1) et distance ; faux : hors du champ de la carte
bool placer(const OmbreMaillage &o, const QVector3D &p, float *u, float *v, float *z)
{
    const QVector3D d = p - o.oeil;
    *z = QVector3D::dotProduct(d, o.az);
    const float k = o.perspective ? *z * o.demi : o.demi;
    if (k <= 1e-6f)
        return false;
    *u = 0.5f + 0.5f * QVector3D::dotProduct(d, o.ax) / k;
    *v = 0.5f + 0.5f * QVector3D::dotProduct(d, o.ay) / k;
    return *u > -0.1f && *v > -0.1f && *u < 1.1f && *v < 1.1f;
}

// part de la carte (n × n) devant la distance z, lissée sur 4 × 4 cases
float couvert(const std::vector<float> &prof, const std::vector<float> *plein, int n, float u, float v, float z, float adouci)
{
    const float x = u * n - 0.5f, y = v * n - 0.5f;
    const int x0 = int(std::floor(x)), y0 = int(std::floor(y));
    const float fx = x - x0, fy = y - y0;
    auto poids = [](float t, float *w) {
        const float t2 = t * t, t3 = t2 * t;
        w[0] = (1 - 3 * t + 3 * t2 - t3) / 6;
        w[1] = (4 - 6 * t2 + 3 * t3) / 6;
        w[2] = (1 + 3 * t + 3 * t2 - 3 * t3) / 6;
        w[3] = t3 / 6;
    };
    float wx[4], wy[4], r = 0;
    poids(fx, wx);
    poids(fy, wy);
    for (int j = 0; j < 4; ++j) {
        const int yy = y0 - 1 + j;
        if (yy < 0 || yy >= n)
            continue;
        for (int i = 0; i < 4; ++i) {
            const int xx = x0 - 1 + i;
            if (xx < 0 || xx >= n)
                continue;
            const size_t q = size_t(yy) * n + xx;
            if (prof[q] == LOIN)
                continue;
            const float devant = std::clamp((z - prof[q]) / adouci, 0.f, 1.f);
            r += wx[i] * wy[j] * devant * (plein ? (*plein)[q] : 1.f);
        }
    }
    return r;
}

} // namespace

double ombreMaillage(const OmbreMaillage &o, const QVector3D &p, const QVector3D &n, bool lui)
{
    float u, v, z;
    if (!lui) {
        if (!placer(o, p, &u, &v, &z))
            return 0;
        return couvert(o.grosse, &o.plein, o.ng, u, v, z - o.rayon * 0.002f, o.rayon * 0.006f);
    }
    // l'objet sur lui-même : le point est un peu décollé de la surface, sinon elle se ferait de l'ombre
    const float pas = 2 * o.rayon / o.nf;
    if (!placer(o, p + n * (pas * 2.5f), &u, &v, &z))
        return 0;
    return couvert(o.fine, nullptr, o.nf, u, v, z - pas * 1.5f, pas * 1.5f);
}

void ajouterOmbreModele(Scene3D &s, const Modele3D &m, const QMatrix4x4 &placement, const QString &id, const QVector<double> &douceurs, int finesse)
{
    if (!m.ok() || m.triangles == 0 || std::none_of(s.lumieres.begin(), s.lumieres.end(), [](const LumiereScene &l) { return l.ombres; }))
        return;
    std::vector<std::vector<QVector3D>> monde;
    QVector3D mini(LOIN, LOIN, LOIN), maxi(-LOIN, -LOIN, -LOIN);
    for (const PrimitiveModele &pr : m.primitives) {
        std::vector<QVector3D> w;
        w.reserve(size_t(pr.sommets.size()));
        for (const SommetModele &x : pr.sommets) {
            w.push_back(placement.map(x.p));
            for (int k = 0; k < 3; ++k) {
                mini[k] = std::min(mini[k], w.back()[k]);
                maxi[k] = std::max(maxi[k], w.back()[k]);
            }
        }
        monde.push_back(std::move(w));
    }
    const QVector3D centre = (mini + maxi) / 2;
    float rayon = 1e-3f;
    for (const auto &w : monde)
        for (const QVector3D &p : w)
            rayon = std::max(rayon, (p - centre).length());
    rayon *= 1.02f;
    for (int li = 0; li < s.lumieres.size(); ++li) {
        const LumiereScene &l = s.lumieres[li];
        if (!l.ombres || l.genre == 3)
            continue;
        OmbreMaillage o;
        o.id = id;
        o.lumiere = li;
        o.rayon = rayon;
        o.nf = finesse;
        if (l.genre == 2) {
            o.az = l.direction;
            o.oeil = centre - l.direction * (rayon * 2);
            o.demi = rayon;
        } else {
            o.perspective = true;
            o.oeil = l.position;
            const QVector3D d = centre - l.position;
            const float dist = d.length();
            o.az = dist > 1e-3f ? d / dist : QVector3D(0, 1, 0);
            // lumière très près de l'objet ou dedans : champ limité (160° en tout)
            o.demi = dist > rayon * 1.02f ? std::min(5.6f, rayon / std::sqrt(dist * dist - rayon * rayon)) : 5.6f;
        }
        axes(o.az, &o.ax, &o.ay);
        const int n = o.nf;
        o.fine.assign(size_t(n) * n, LOIN);
        const float pres = rayon * 1e-3f;
        for (qsizetype pi = 0; pi < m.primitives.size(); ++pi) {
            const auto &w = monde[size_t(pi)];
            std::vector<QVector3D> e(w.size());                 // x, y dans la carte ; z : distance (< 0 : derrière)
            for (size_t i = 0; i < w.size(); ++i) {
                float u = 0, v = 0, z = 0;
                placer(o, w[i], &u, &v, &z);
                e[i] = {u * n, v * n, o.perspective && z < pres ? -1.f : z};
            }
            const QVector<quint32> &ix = m.primitives[pi].indices;
            static const int parts[16] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};   // bandes de lignes, un fil chacune
            std::for_each(std::execution::par, std::begin(parts), std::end(parts), [&](int part) {
            const int haut = n * part / 16, bas = n * (part + 1) / 16 - 1;
            for (qsizetype k = 0; k + 2 < ix.size(); k += 3) {
                const QVector3D &a = e[ix[k]], &b = e[ix[k + 1]], &c = e[ix[k + 2]];
                if (a.z() < 0 || b.z() < 0 || c.z() < 0)
                    continue;
                if (std::max({a.y(), b.y(), c.y()}) < haut || std::min({a.y(), b.y(), c.y()}) > bas + 1)
                    continue;
                const float aire = (b.x() - a.x()) * (c.y() - a.y()) - (b.y() - a.y()) * (c.x() - a.x());
                if (std::abs(aire) < 1e-9f)
                    continue;
                const int x0 = int(std::max(0.f, std::floor(std::min({a.x(), b.x(), c.x()})))), x1 = int(std::min(float(n - 1), std::ceil(std::max({a.x(), b.x(), c.x()}))));
                const int y0 = int(std::max(float(haut), std::floor(std::min({a.y(), b.y(), c.y()})))), y1 = int(std::min(float(bas), std::ceil(std::max({a.y(), b.y(), c.y()}))));
                const bool pp = o.perspective;                  // 1/z varie régulièrement dans l'image, z en parallèle
                const float ia = pp ? 1 / a.z() : a.z(), ib = pp ? 1 / b.z() : b.z(), ic = pp ? 1 / c.z() : c.z();
                for (int y = y0; y <= y1; ++y)
                    for (int x = x0; x <= x1; ++x) {
                        const float px = x + 0.5f, py = y + 0.5f;
                        const float w0 = ((b.x() - px) * (c.y() - py) - (b.y() - py) * (c.x() - px)) / aire;
                        const float w1 = ((c.x() - px) * (a.y() - py) - (c.y() - py) * (a.x() - px)) / aire, w2 = 1 - w0 - w1;
                        if (w0 < 0 || w1 < 0 || w2 < 0)
                            continue;
                        const float i = w0 * ia + w1 * ib + w2 * ic, z = pp ? 1 / i : i;
                        float &q = o.fine[size_t(y) * n + x];
                        q = std::min(q, z);
                    }
            }
            });
        }
        // carte grossière : la taille d'une case fait la douceur du bord
        const double pasFin = 2.0 * rayon / n, voulu = std::max(pasFin, douceurs.value(li) / 0.65);
        o.ng = std::clamp(int(std::lround(2.0 * rayon / voulu)), 6, n);
        const int g = o.ng;
        o.grosse.assign(size_t(g) * g, LOIN);
        o.plein.assign(size_t(g) * g, 0.f);
        for (int y = 0; y < g; ++y) {
            const int y0 = int(qint64(y) * n / g), y1 = std::max(y0 + 1, int(qint64(y + 1) * n / g));
            for (int x = 0; x < g; ++x) {
                const int x0 = int(qint64(x) * n / g), x1 = std::max(x0 + 1, int(qint64(x + 1) * n / g));
                int pleins = 0;
                float z = LOIN;
                for (int j = y0; j < y1; ++j)
                    for (int i = x0; i < x1; ++i)
                        if (const float q = o.fine[size_t(j) * n + i]; q != LOIN) {
                            ++pleins;
                            z = std::min(z, q);
                        }
                o.grosse[size_t(y) * g + x] = z;
                o.plein[size_t(y) * g + x] = float(pleins) / float((y1 - y0) * (x1 - x0));
            }
        }
        s.maillages.append(std::move(o));
    }
}

} // namespace motion
