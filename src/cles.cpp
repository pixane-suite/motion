#include "cles.h"

#include <QMap>

#include <algorithm>
#include <cmath>
#include <functional>

namespace motion {

QStringList cheminsAnimables(const Calque &k0)
{
    Calque k = k0;
    QStringList l;
    for (const Propriete *p : k.proprietes())
        l << p->id;
    for (int i = 0; i < k.masques.size(); ++i)
        for (const char *q : {"chemin", "contour", "opacite", "expansion"})
            l << QStringLiteral("masque%1/%2").arg(i).arg(QLatin1String(q));
    for (int i = 0; i < k.animations_texte.size(); ++i)
        for (const Propriete *p : k.animations_texte[i].proprietes())
            l << QStringLiteral("anim%1/%2").arg(i).arg(p->id);
    for (int i = 0; i < k.effets.size(); ++i)
        for (const Propriete &p : k.effets[i].params)
            l << QStringLiteral("effet%1/%2").arg(i).arg(p.id);
    return l;
}

QVector<RefCle> clesAuTemps(const Calque &k0, double t, double tolerance)
{
    Calque k = k0;
    QVector<RefCle> r;
    for (const QString &ch : cheminsAnimables(k))
        if (const Propriete *p = proprieteParChemin(k, ch))
            for (int j = 0; j < p->cles.size(); ++j)
                if (std::abs(p->cles[j].temps - t) <= tolerance)
                    r.append({k.id, ch, j});
    return r;
}

QVector<double> tempsDesCles(const Composition &c, const QStringList &calques)
{
    QVector<double> l;
    for (const Calque &k0 : c.calques) {
        if (!calques.isEmpty() && !calques.contains(k0.id))
            continue;
        Calque k = k0;
        for (const QString &ch : cheminsAnimables(k))
            if (const Propriete *p = proprieteParChemin(k, ch))
                for (const ImageCle &cle : p->cles)
                    l.append(cle.temps);
    }
    std::sort(l.begin(), l.end());
    l.erase(std::unique(l.begin(), l.end(), [](double a, double b) { return std::abs(a - b) < 1e-6; }), l.end());
    return l;
}

namespace {

Propriete *prop(Composition &c, const QString &calque, const QString &chemin)
{
    const int i = c.indice(calque);
    return i < 0 ? nullptr : proprieteParChemin(c.calques[i], chemin);
}

// pose des clés dans une propriété (une clé déjà au même temps est remplacée) ; rend leurs indices
QVector<int> poser(Propriete &p, const QVector<ImageCle> &nouvelles)
{
    for (const ImageCle &n : nouvelles) {
        for (int j = p.cles.size() - 1; j >= 0; --j)
            if (std::abs(p.cles[j].temps - n.temps) < 1e-6)
                p.cles.removeAt(j);
        p.cles.append(n);
    }
    p.trier();
    QVector<int> r;
    for (const ImageCle &n : nouvelles)
        r.append(p.cleA(n.temps));
    return r;
}

// pour chaque propriété touchée : sort les clés choisies (triées par temps), les transforme, les repose
QVector<RefCle> transformer(Composition &c, const QVector<RefCle> &refs, const std::function<void(QVector<ImageCle> &)> &f)
{
    QMap<QPair<QString, QString>, QVector<int>> groupes;
    for (const RefCle &r : refs)
        groupes[qMakePair(r.calque, r.prop)] << r.indice;
    QVector<RefCle> sortie;
    for (auto it = groupes.begin(); it != groupes.end(); ++it) {
        Propriete *p = prop(c, it.key().first, it.key().second);
        if (!p)
            continue;
        QVector<int> ind = it.value();
        std::sort(ind.begin(), ind.end());
        ind.erase(std::unique(ind.begin(), ind.end()), ind.end());
        ind.erase(std::remove_if(ind.begin(), ind.end(), [&](int j) { return j < 0 || j >= p->cles.size(); }), ind.end());
        if (ind.isEmpty())
            continue;
        QVector<ImageCle> choisies;
        for (int j : ind)
            choisies.append(p->cles[j]);
        for (int n = ind.size() - 1; n >= 0; --n)
            p->cles.removeAt(ind[n]);
        f(choisies);
        for (ImageCle &k : choisies)
            k.temps = std::max(0.0, k.temps);
        for (int j : poser(*p, choisies))
            if (j >= 0)
                sortie.append({it.key().first, it.key().second, j});
    }
    return sortie;
}

QPointF miroir(QPointF p)
{
    return {1 - p.x(), 1 - p.y()};
}

} // namespace

bool bornesCles(const Composition &c0, const QVector<RefCle> &refs, double &debut, double &fin)
{
    Composition c = c0;
    debut = 1e18;
    fin = -1e18;
    for (const RefCle &r : refs)
        if (Propriete *p = prop(c, r.calque, r.prop); p && r.indice >= 0 && r.indice < p->cles.size()) {
            debut = std::min(debut, p->cles[r.indice].temps);
            fin = std::max(fin, p->cles[r.indice].temps);
        }
    return fin >= debut;
}

QVector<CleCopiee> copierCles(const Composition &c0, const QVector<RefCle> &refs)
{
    Composition c = c0;
    double debut, fin;
    if (!bornesCles(c, refs, debut, fin))
        return {};
    QVector<CleCopiee> l;
    for (const RefCle &r : refs)
        if (Propriete *p = prop(c, r.calque, r.prop); p && r.indice >= 0 && r.indice < p->cles.size())
            l.append({r.calque, r.prop, p->cles[r.indice].temps - debut, p->cles[r.indice]});
    return l;
}

QVector<RefCle> collerCles(Composition &c, const QVector<CleCopiee> &copie, double t, const QString &cible)
{
    bool unSeul = !copie.isEmpty();
    for (const CleCopiee &k : copie)
        unSeul = unSeul && k.calque == copie.first().calque;
    QVector<RefCle> sortie;
    QMap<QPair<QString, QString>, QVector<ImageCle>> groupes;
    for (const CleCopiee &k : copie) {
        const QString calque = unSeul && !cible.isEmpty() ? cible : k.calque;
        ImageCle n = k.cle;
        n.temps = std::max(0.0, t + k.decalage);
        groupes[qMakePair(calque, k.prop)] << n;
    }
    for (auto it = groupes.cbegin(); it != groupes.cend(); ++it)
        if (Propriete *p = prop(c, it.key().first, it.key().second)) {
            // même nombre de valeurs (on ne colle pas une position sur une opacité)
            QVector<ImageCle> ok;
            for (const ImageCle &n : it.value())
                if (n.valeur.size() == std::max<qsizetype>(p->valeur.size(), p->cles.isEmpty() ? 0 : p->cles[0].valeur.size()))
                    ok << n;
            for (int j : poser(*p, ok))
                sortie.append({it.key().first, it.key().second, j});
        }
    return sortie;
}

QVector<RefCle> etirerCles(Composition &c, const QVector<RefCle> &refs, double pivot, double facteur)
{
    return transformer(c, refs, [&](QVector<ImageCle> &l) {
        for (ImageCle &k : l)
            k.temps = pivot + (k.temps - pivot) * facteur;
    });
}

QVector<RefCle> inverserCles(Composition &c, const QVector<RefCle> &refs)
{
    double debut, fin;
    if (!bornesCles(c, refs, debut, fin))
        return refs;
    return transformer(c, refs, [&](QVector<ImageCle> &l) {
        const int n = l.size() - 1;
        QVector<ImageCle> r(l.size());
        for (int m = 0; m <= n; ++m) {
            const ImageCle &o = l[n - m];
            ImageCle k = o;
            k.temps = debut + fin - o.temps;
            // le morceau entre deux clés est parcouru à l'envers : poignées en miroir, échangées
            k.sortie = miroir(o.entree);
            k.entree = miroir(o.sortie);
            k.tan_sortie = o.tan_entree;
            k.tan_entree = o.tan_sortie;
            k.interp = m < n ? l[n - m - 1].interp : l[n].interp;
            r[m] = k;
        }
        l = r;
    });
}

QVector<RefCle> repartirCles(Composition &c, const QVector<RefCle> &refs)
{
    return transformer(c, refs, [&](QVector<ImageCle> &l) {
        if (l.size() < 3)
            return;
        const double a = l.first().temps, b = l.last().temps;
        for (int m = 0; m < l.size(); ++m)
            l[m].temps = a + (b - a) * m / (l.size() - 1);
    });
}

} // namespace motion
