// Animations prêtes à l'emploi. Voir animations_pretes.h.
#include "animations_pretes.h"

#include <QPair>

#define N_(x) x

namespace motion {

const QVector<InfoAnimPrete> &animationsPretes()
{
    static const QVector<InfoAnimPrete> l = {
        {N_("Apparaître en fondu"), FamilleAnimPrete::Entree},
        {N_("Glisser depuis la gauche"), FamilleAnimPrete::Entree},
        {N_("Glisser depuis la droite"), FamilleAnimPrete::Entree},
        {N_("Glisser depuis le haut"), FamilleAnimPrete::Entree},
        {N_("Glisser depuis le bas"), FamilleAnimPrete::Entree},
        {N_("Grandir"), FamilleAnimPrete::Entree},
        {N_("Surgir avec un rebond"), FamilleAnimPrete::Entree},
        {N_("Arriver en tournant"), FamilleAnimPrete::Entree},
        {N_("Tomber d'en haut et rebondir"), FamilleAnimPrete::Entree},
        {N_("Arriver de loin (dézoom)"), FamilleAnimPrete::Entree},
        {N_("Disparaître en fondu"), FamilleAnimPrete::Sortie},
        {N_("Glisser vers la gauche"), FamilleAnimPrete::Sortie},
        {N_("Glisser vers la droite"), FamilleAnimPrete::Sortie},
        {N_("Glisser vers le haut"), FamilleAnimPrete::Sortie},
        {N_("Glisser vers le bas"), FamilleAnimPrete::Sortie},
        {N_("Rétrécir"), FamilleAnimPrete::Sortie},
        {N_("Partir avec un élan"), FamilleAnimPrete::Sortie},
        {N_("Partir en tournant"), FamilleAnimPrete::Sortie},
        {N_("Tomber"), FamilleAnimPrete::Sortie},
        {N_("Foncer vers l'écran (zoom)"), FamilleAnimPrete::Sortie},
        {N_("Pulsation"), FamilleAnimPrete::Accent},
        {N_("Secouer"), FamilleAnimPrete::Accent},
        {N_("Sauter"), FamilleAnimPrete::Accent},
        {N_("Balancer"), FamilleAnimPrete::Accent},
        {N_("Clignoter"), FamilleAnimPrete::Accent},
    };
    return l;
}

namespace {

using Cles = QVector<QPair<double, QVector<double>>>;

// Pose une suite de clés (temps croissants) : celles qui étaient entre la première et la dernière sont enlevées.
void poser(Propriete &p, const Cles &cles, Vitesse v)
{
    if (cles.size() < 2)
        return;
    const double t0 = cles.first().first, t1 = cles.last().first, e = 1e-6;
    for (int i = p.cles.size() - 1; i >= 0; --i)
        if (p.cles[i].temps > t0 + e && p.cles[i].temps < t1 - e)
            p.cles.removeAt(i);
    for (const auto &[t, val] : cles)
        p.ajouterCle(t, val);
    for (int j = 0; j + 1 < cles.size(); ++j)
        appliquerVitesse(p, p.cleA(cles[j].first), v);
}

QVector<double> fois(QVector<double> v, double k)
{
    for (double &x : v)
        x *= k;
    return v;
}

QVector<double> plus(QVector<double> v, double dx, double dy = 0)
{
    if (!v.isEmpty())
        v[0] += dx;
    if (v.size() > 1)
        v[1] += dy;
    return v;
}

} // namespace

bool appliquerAnimationPrete(Calque &k, const Composition &c, int n, double duree, double t)
{
    if (n < 0 || n >= animationsPretes().size())
        return false;
    if (k.genre == Genre::Son || k.genre == Genre::Camera || k.genre == Genre::Lumiere)
        return false;
    const double longueur = std::max(1.0 / c.ips, k.sortie - k.entree);
    const double d = std::clamp(duree, 1.0 / c.ips, longueur);
    const double W = c.largeur, H = c.hauteur;
    const FamilleAnimPrete f = animationsPretes()[n].famille;
    // entrée : de entree à entree + d, vers la valeur d'arrivée ; sortie : de sortie - d à sortie, depuis la valeur
    // de départ ; accent : de t à t + d autour de la valeur à t
    const double a = f == FamilleAnimPrete::Entree ? k.entree : f == FamilleAnimPrete::Sortie ? k.sortie - d : t;
    const double b = a + d;
    const double ici = f == FamilleAnimPrete::Entree ? b : a;
    const QVector<double> pos = k.position.brut(ici), ech = k.echelle.brut(ici), rot = k.rotation.brut(ici),
                          op = k.opacite.brut(ici);
    // entrée : de « autre » vers « ici » ; sortie : de « ici » vers « autre »
    auto aller = [&](Propriete &p, const QVector<double> &v, const QVector<double> &autre, Vitesse vit) {
        if (f == FamilleAnimPrete::Entree)
            poser(p, {{a, autre}, {b, v}}, vit);
        else
            poser(p, {{a, v}, {b, autre}}, vit);
    };
    const bool entree = f == FamilleAnimPrete::Entree;
    const Vitesse arrivee = entree ? Vitesse::Sortie : Vitesse::Entree;   // ralentit en arrivant / accélère en partant
    switch (n) {
    case 0: case 10:
        aller(k.opacite, op, {0}, Vitesse::Douce);
        break;
    case 1: case 11: aller(k.position, pos, plus(pos, -W), arrivee); break;
    case 2: case 12: aller(k.position, pos, plus(pos, W), arrivee); break;
    case 3: case 13: aller(k.position, pos, plus(pos, 0, -H), arrivee); break;
    case 4: case 14: aller(k.position, pos, plus(pos, 0, H), arrivee); break;
    case 5: case 15:
        aller(k.echelle, ech, fois(ech, 0), arrivee);
        aller(k.opacite, op, {0}, Vitesse::Douce);
        break;
    case 6:
        aller(k.echelle, ech, fois(ech, 0), Vitesse::Rebond);
        break;
    case 16:   // recule un peu (élan) puis disparaît
        aller(k.echelle, ech, fois(ech, 0), Vitesse::Elastique);
        break;
    case 7: case 17:
        aller(k.rotation, rot, plus(rot, entree ? -360 : 360), arrivee);
        aller(k.echelle, ech, fois(ech, 0), arrivee);
        break;
    case 8:
        aller(k.position, pos, plus(pos, 0, -H), Vitesse::Rebond);
        break;
    case 18:
        aller(k.position, pos, plus(pos, 0, H * 1.2), Vitesse::Entree);
        aller(k.rotation, rot, plus(rot, 25), Vitesse::Entree);
        break;
    case 9: case 19:
        aller(k.echelle, ech, fois(ech, 4), arrivee);
        aller(k.opacite, op, {0}, Vitesse::Douce);
        break;
    case 20:   // pulsation
        poser(k.echelle, {{a, ech}, {a + d * 0.4, fois(ech, 1.2)}, {b, ech}}, Vitesse::Douce);
        break;
    case 21: { // secouer : de moins en moins fort
        Cles l{{a, pos}};
        const int nb = 6;
        for (int i = 1; i < nb; ++i)
            l.append({a + d * i / nb, plus(pos, (i % 2 ? 1 : -1) * W * 0.012 * (nb - i) / nb * 2)});
        l.append({b, pos});
        poser(k.position, l, Vitesse::Douce);
        break;
    }
    case 22:   // sauter
        poser(k.position, {{a, pos}, {a + d * 0.45, plus(pos, 0, -H * 0.08)}, {b, pos}}, Vitesse::Douce);
        poser(k.echelle, {{a, ech}, {a + d * 0.12, {ech.value(0) * 1.06, ech.value(1) * 0.92}}, {a + d * 0.45, ech},
                          {b - d * 0.1, {ech.value(0) * 1.06, ech.value(1) * 0.92}}, {b, ech}}, Vitesse::Douce);
        break;
    case 23:   // balancer
        poser(k.rotation, {{a, rot}, {a + d * 0.25, plus(rot, 12)}, {a + d * 0.5, plus(rot, -9)}, {a + d * 0.75, plus(rot, 5)},
                           {b, rot}}, Vitesse::Douce);
        break;
    case 24: { // clignoter : 3 éclipses
        Cles l;
        for (int i = 0; i <= 6; ++i)
            l.append({a + d * i / 6, i % 2 ? QVector<double>{0} : op});
        poser(k.opacite, l, Vitesse::Maintien);
        break;
    }
    default:
        return false;
    }
    return true;
}

void apparitionEnPoints(Calque &k, double t, double duree, bool entree)
{
    auto poser = [&](Propriete &p, double a, double va, double b, double vb) {   // a, b : parts de la durée
        if (!entree) {
            std::swap(a, b);
            std::swap(va, vb);
            a = 1 - a;
            b = 1 - b;
        }
        p.cles.removeIf([&](const ImageCle &c) { return c.temps > t - 1e-6 && c.temps < t + duree + 1e-6; });
        p.ajouterCle(t + a * duree, {va});
        p.ajouterCle(t + b * duree, {vb});
        appliquerVitesse(p, p.cleA(t + a * duree), Vitesse::Douce);
    };
    poser(k.points_visibles, 0, 0, 0.4, 100);
    poser(k.points_revele, 0.25, 0, 1, 100);
    poser(k.points_dispersion, 0, 25, 1, 5);
}

} // namespace motion
