// Animations des objets 3D. Voir armature3d.h.
#include "armature3d.h"

#include <algorithm>
#include <cmath>
#include <execution>
#include <numeric>

namespace motion {

namespace {

void valeurs(const CanalModele &c, double temps, float *r)
{
    const int n = int(c.temps.size()), k = c.comp;
    const bool courbe = c.passage == CanalModele::Courbe;
    auto cle = [&](int i, int part) { return c.valeurs.data() + size_t(courbe ? i * 3 + part : i) * size_t(k); };
    const float t = float(temps);
    const int apres = int(std::upper_bound(c.temps.begin(), c.temps.end(), t) - c.temps.begin());
    if (apres == 0 || apres == n || c.passage == CanalModele::Palier) {
        std::copy_n(cle(std::max(0, apres - 1), 1), k, r);
        return;
    }
    const int i = apres - 1;
    const float d = c.temps[size_t(apres)] - c.temps[size_t(i)], u = d > 1e-9f ? (t - c.temps[size_t(i)]) / d : 0;
    const float *a = cle(i, 1), *b = cle(apres, 1);
    if (courbe) {
        const float *da = cle(i, 2), *db = cle(apres, 0), u2 = u * u, u3 = u2 * u;
        for (int j = 0; j < k; ++j)
            r[j] = (2 * u3 - 3 * u2 + 1) * a[j] + d * (u3 - 2 * u2 + u) * da[j] + (3 * u2 - 2 * u3) * b[j] + d * (u3 - u2) * db[j];
    } else if (c.cible == CanalModele::Rotation) {
        const QQuaternion q = QQuaternion::slerp(QQuaternion(a[3], a[0], a[1], a[2]).normalized(), QQuaternion(b[3], b[0], b[1], b[2]).normalized(), u);
        r[0] = q.x(); r[1] = q.y(); r[2] = q.z(); r[3] = q.scalar();
    } else {
        for (int j = 0; j < k; ++j)
            r[j] = a[j] + (b[j] - a[j]) * u;
    }
}

QVector3D direction(const QMatrix4x4 &m, const QVector3D &v)
{
    return {m(0, 0) * v.x() + m(0, 1) * v.y() + m(0, 2) * v.z(), m(1, 0) * v.x() + m(1, 1) * v.y() + m(1, 2) * v.z(),
            m(2, 0) * v.x() + m(2, 1) * v.y() + m(2, 2) * v.z()};
}

} // namespace

void poserArmature(Modele3D &m, const Armature3D &a, int animation, double temps)
{
    // 1. chaque morceau à sa place
    std::vector<NoeudModele> noeuds = a.noeuds;
    if (animation >= 0 && animation < int(a.animations.size())) {
        std::vector<float> v;
        for (const CanalModele &c : a.animations[size_t(animation)].canaux) {
            v.assign(size_t(std::max(4, c.comp)), 0.f);
            valeurs(c, temps, v.data());
            NoeudModele &n = noeuds[size_t(c.noeud)];
            n.matrice = false;
            switch (c.cible) {
            case CanalModele::Place: n.t = {v[0], v[1], v[2]}; break;
            case CanalModele::Rotation: n.r = QQuaternion(v[3], v[0], v[1], v[2]).normalized(); break;
            case CanalModele::Echelle: n.s = {v[0], v[1], v[2]}; break;
            case CanalModele::Poids: n.poids.assign(v.begin(), v.begin() + c.comp); break;
            }
        }
    }
    std::vector<QMatrix4x4> monde(noeuds.size());
    for (const int i : a.ordre) {
        const NoeudModele &n = noeuds[size_t(i)];
        QMatrix4x4 l = n.m;
        if (!n.matrice) {
            l.setToIdentity();
            l.translate(n.t);
            l.rotate(n.r);
            l.scale(n.s);
        }
        monde[size_t(i)] = n.parent >= 0 ? monde[size_t(n.parent)] * l : l;
    }

    // 2. les sommets : déformés, puis portés par les os ou par leur morceau
    for (size_t p = 0; p < a.sources.size() && p < size_t(m.primitives.size()); ++p) {
        const SourceModele &s = a.sources[p];
        QVector<SommetModele> r = s.sommets;
        SommetModele *d = r.data();
        const std::vector<float> &w = noeuds[size_t(s.noeud)].poids;
        std::vector<QMatrix4x4> os;
        if (s.peau >= 0) {
            const PeauModele &q = a.peaux[size_t(s.peau)];
            for (size_t j = 0; j < q.os.size(); ++j)
                os.push_back(monde[size_t(q.os[j])] * q.inverses[j]);
        }
        const QMatrix4x4 &place = monde[size_t(s.noeud)];
        const QMatrix4x4 normales(place.normalMatrix());
        const int paquet = 2048;
        std::vector<int> l(size_t((r.size() + paquet - 1) / paquet));
        std::iota(l.begin(), l.end(), 0);
        std::for_each(std::execution::par, l.begin(), l.end(), [&](int k) {
            for (qsizetype i = qsizetype(k) * paquet; i < std::min<qsizetype>(s.sommets.size(), qsizetype(k + 1) * paquet); ++i) {
                SommetModele &v = d[i];
                for (size_t j = 0; j < s.deformations.size() && j < w.size(); ++j) {
                    if (std::abs(w[j]) < 1e-6f)
                        continue;
                    if (!s.deformations[j].p.empty())
                        v.p += s.deformations[j].p[size_t(i)] * w[j];
                    if (!s.deformations[j].n.empty())
                        v.n += s.deformations[j].n[size_t(i)] * w[j];
                }
                if (os.empty()) {
                    v.p = place.map(v.p);
                    v.n = direction(normales, v.n);
                } else {
                    QVector3D pos, nor;
                    float somme = 0;
                    for (int j = 0; j < 4; ++j) {
                        const float q = s.poids[size_t(i)][size_t(j)];
                        if (q <= 0)
                            continue;
                        const QMatrix4x4 &o = os[s.os[size_t(i)][size_t(j)]];
                        pos += o.map(v.p) * q;
                        nor += direction(o, v.n) * q;
                        somme += q;
                    }
                    if (somme > 1e-6f) {
                        v.p = pos / somme;
                        v.n = nor;
                    }
                }
                v.n.normalize();
            }
        });
        m.primitives[qsizetype(p)].sommets = r;
    }
}

std::shared_ptr<const Modele3D> modeleAnime(const std::shared_ptr<const Modele3D> &m, int animation, double temps)
{
    if (!m || !m->armature || animation < 0 || animation >= int(m->armature->animations.size()))
        return m;
    auto r = std::make_shared<Modele3D>(*m);     // les matières et les triangles sont partagés, pas recopiés
    poserArmature(*r, *m->armature, animation, temps);
    return r;
}

double tempsAnimation(double secondes, double vitesse, double decalage, double duree, bool boucle)
{
    double t = secondes * vitesse + decalage;
    if (duree <= 0)
        return 0;
    if (!boucle)
        return std::clamp(vitesse < 0 ? t + duree : t, 0.0, duree);
    t = std::fmod(t, duree);
    return t < 0 ? t + duree : t;
}

} // namespace motion
