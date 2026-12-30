#include "changements.h"
#include "expressions.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

#include <algorithm>
#include <limits>

namespace motion {

namespace {

constexpr double INFINI = std::numeric_limits<double>::infinity();
using Passage = QPair<double, double>;

QJsonObject sans(QJsonObject o, std::initializer_list<const char *> cles)
{
    for (const char *c : cles)
        o.remove(QLatin1String(c));
    return o;
}

QByteArray texte(const QJsonObject &o) { return QJsonDocument(o).toJson(QJsonDocument::Compact); }

// Temps touchés par la modification d'une propriété ; tout le calque si ce n'est pas seulement des images clés
Passage passagePropriete(const QJsonValue &a, const QJsonValue &b)
{
    const Passage tout{-INFINI, INFINI};
    if (!a.isObject() || !b.isObject())
        return tout;
    const QJsonObject x = a.toObject(), y = b.toObject();
    const QJsonArray p = x["cles"].toArray(), q = y["cles"].toArray();
    if (p.isEmpty() || q.isEmpty() || x.contains("modulateurs") || y.contains("modulateurs") || x.contains("expression") || y.contains("expression"))
        return tout;
    int d = 0, f = 0;
    while (d < p.size() && d < q.size() && p[d] == q[d])
        ++d;
    while (f < p.size() - d && f < q.size() - d && p[p.size() - 1 - f] == q[q.size() - 1 - f])
        ++f;
    // une clé de plus de chaque côté : une courbe peut dépendre de ses voisines
    const int i = d - 2, j = f - 2;
    return {i >= 0 ? p[i].toObject()["t"].toDouble() : -INFINI, j >= 0 ? p[p.size() - 1 - j].toObject()["t"].toDouble() : INFINI};
}

struct Comparaison {
    const Projet &avant, &apres;
    QHash<QString, QJsonObject> ja, jb;          // compositions
    QHash<QString, Changements> faites;
    QSet<QString> enCours;

    Changements comparer(const QString &id)
    {
        if (const auto it = faites.constFind(id); it != faites.constEnd())
            return *it;
        Changements r;
        if (enCours.contains(id)) {
            r.tout = true;
            return r;
        }
        enCours.insert(id);
        r = calculer(id);
        enCours.remove(id);
        faites[id] = r;
        return r;
    }

    Changements calculer(const QString &id)
    {
        Changements r;
        const Composition *ca = avant.composition(id), *cb = apres.composition(id);
        r.tout = true;
        if (!ca || !cb)
            return r;
        const QJsonObject a = ja.value(id), b = jb.value(id);
        const auto cadre = [](const QJsonObject &o) { return sans(o, {"calques", "nom", "zone", "dossier", "reperes_v", "reperes_h", "publiees"}); };
        if (cadre(a) != cadre(b))
            return r;
        const QJsonArray la = a["calques"].toArray(), lb = b["calques"].toArray();
        // ce qui ne sert qu'à travailler est mis de côté
        const auto calque = [](const QJsonValue &v) { return sans(v.toObject(), {"nom", "etiquette", "verrou"}); };
        QHash<QString, QJsonObject> pa, pb;
        QHash<QString, QString> dessusA, dessusB;            // calque du dessus (cache)
        QStringList oa, ob;
        for (int n = 0; n < 2; ++n)
            for (const QJsonValue &v : n ? lb : la) {
                const QString i = v.toObject()["id"].toString();
                QStringList &o = n ? ob : oa;
                if (i.isEmpty() || o.contains(i))
                    return r;
                (n ? dessusB : dessusA)[i] = o.isEmpty() ? QString() : o.last();
                (n ? pb : pa)[i] = calque(v);
                o << i;
            }
        // calques modifiés, avec le passage touché
        QHash<QString, Passage> touches;
        const auto etendue = [&](const QString &i) {
            Passage p{INFINI, -INFINI};
            for (const auto *l : {&pa, &pb})
                if (const auto it = l->constFind(i); it != l->constEnd())
                    p = {std::min(p.first, (*it)["entree"].toDouble()), std::max(p.second, (*it)["sortie"].toDouble())};
            return p;
        };
        for (const QString &i : oa + ob) {
            if (touches.contains(i))
                continue;
            if (!pa.contains(i) || !pb.contains(i)) {
                touches[i] = etendue(i);
                continue;
            }
            const QJsonObject &x = pa[i], &y = pb[i];
            if (x != y) {
                Passage p = etendue(i);
                // seulement la place, la taille ou l'opacité d'un calque simple : entre les images clés qui ont changé
                const auto reste = [](const QJsonObject &o) { return sans(o, {"transformation", "3d"}); };
                if (reste(x) == reste(y) && !x.contains("effets") && !x.contains("copies")) {
                    Passage q{INFINI, -INFINI};
                    for (const char *g : {"transformation", "3d"}) {
                        const QJsonObject u = x[QLatin1String(g)].toObject(), v = y[QLatin1String(g)].toObject();
                        for (const QString &c : QStringList(u.keys() + v.keys()))
                            if (u[c] != v[c]) {
                                const Passage w = passagePropriete(u[c], v[c]);
                                q = {std::min(q.first, w.first), std::max(q.second, w.second)};
                            }
                    }
                    p = {std::max(p.first, q.first), std::min(p.second, q.second)};
                }
                touches[i] = p;
            } else if (x["genre"] == QLatin1String("composition")) {
                if (const Changements d = comparer(x["fichier"].toString()); d.tout || !d.passages.isEmpty())
                    touches[i] = etendue(i);
            }
        }
        // un calque qui sert de cache à celui du dessous n'est pas montré : s'il commence ou cesse, il change aussi
        const auto cachant = [](const QHash<QString, QJsonObject> &l, const QHash<QString, QString> &dessus) {
            QSet<QString> r;
            for (auto it = l.constBegin(); it != l.constEnd(); ++it)
                if (it->contains("cache"))
                    r.insert(dessus[it.key()]);
            return r;
        };
        const QSet<QString> ka = cachant(pa, dessusA), kb = cachant(pb, dessusB);
        for (const QString &i : oa + ob)
            if (ka.contains(i) != kb.contains(i))
                touches[i] = etendue(i);
        const bool memeOrdre = [&] {
            QStringList x, y;
            for (const QString &i : oa) if (pb.contains(i)) x << i;
            for (const QString &i : ob) if (pa.contains(i)) y << i;
            return x == y;
        }();
        if (touches.isEmpty() && oa == ob) {
            r.tout = false;
            return r;
        }
        // une expression peut regarder n'importe quel calque, à n'importe quel instant
        if (!memeOrdre || aDesExpressions(*ca) || aDesExpressions(*cb))
            return r;
        bool numeros = false;                                // « déplacement » : l'autre calque est désigné par son numéro
        for (const auto *l : {&pa, &pb})
            for (auto it = l->constBegin(); it != l->constEnd(); ++it) {
                if ((*it)["solo"].toBool() && (!pa.contains(it.key()) || !pb.contains(it.key()) || pa[it.key()]["solo"] != pb[it.key()]["solo"]))
                    return r;                                // les autres calques apparaissent ou disparaissent
                const bool filtre = (*it)["genre"] == QLatin1String("ajustement");
                for (const QJsonValue &e : (*it)["effets"].toArray()) {
                    const QString type = e.toObject()["type"].toString();
                    numeros = numeros || type == QLatin1String("deplacement");
                    if (filtre && type == QLatin1String("echo"))
                        return r;
                }
            }
        // les calques qui dépendent d'un calque touché : parent, cache, tout ce qui cite son nom de code
        for (bool encore = true; encore;) {
            encore = false;
            for (const QString &i : oa + ob) {
                if (const auto it = touches.constFind(i); it != touches.constEnd() && *it == etendue(i))
                    continue;
                bool suit = false;
                for (int n = 0; n < 2 && !suit; ++n) {
                    const auto &l = n ? pb : pa;
                    if (!l.contains(i))
                        continue;
                    const QJsonObject o = l[i];
                    if (o.contains("cache"))
                        suit = touches.contains((n ? dessusB : dessusA)[i]) || dessusA.value(i) != dessusB.value(i);
                    const QByteArray t = texte(o);
                    if (numeros && t.contains("\"deplacement\""))
                        suit = true;
                    for (auto k = touches.constBegin(); k != touches.constEnd() && !suit; ++k)
                        suit = k.key() != i && t.contains('"' + k.key().toUtf8() + '"');
                }
                if (suit) {
                    touches[i] = etendue(i);
                    encore = true;
                }
            }
        }
        r.tout = false;
        // deux images de marge : arrondis, et flou de mouvement qui regarde un peu avant
        const double marge = 2 / std::max(1.0, cb->ips);
        for (const Passage &p : std::as_const(touches))
            if (p.second >= p.first)
                r.passages.append({p.first - marge, p.second + marge});
        return r;
    }
};

} // namespace

bool Changements::touche(double t) const
{
    return tout || std::any_of(passages.begin(), passages.end(), [&](const Passage &p) { return t >= p.first && t <= p.second; });
}

Changements changements(const Projet &avant, const Projet &apres, const QString &comp)
{
    Changements r;
    QJsonObject a = avant.versJson(), b = apres.versJson();
    Comparaison c{avant, apres, {}, {}, {}, {}};
    for (const QJsonValue &v : a["compositions"].toArray())
        c.ja[v.toObject()["id"].toString()] = v.toObject();
    for (const QJsonValue &v : b["compositions"].toArray())
        c.jb[v.toObject()["id"].toString()] = v.toObject();
    // un média ajouté ne change aucune image ; un média remplacé, si
    QHash<QString, QJsonValue> medias;
    for (const QJsonValue &v : b["medias"].toArray())
        medias[v.toObject()["id"].toString()] = v;
    for (const QJsonValue &v : a["medias"].toArray())
        if (const auto it = medias.constFind(v.toObject()["id"].toString());
            it != medias.constEnd() && sans(v.toObject(), {"dossier", "nom"}) != sans(it->toObject(), {"dossier", "nom"}))
            r.tout = true;
    for (const char *s : {"active", "dossiers", "compositions", "medias"}) {
        a.remove(QLatin1String(s));
        b.remove(QLatin1String(s));
    }
    if (r.tout || a != b) {
        r.tout = true;
        return r;
    }
    return c.comparer(comp);
}

} // namespace motion
