// Import d'une animation Lottie. Voir import_lottie.h.
//
// Correspondances : calque de formes -> objet nul (sa transformation) + un calque de forme par groupe de tracés (tracés
// de Bézier, rectangle, ellipse, étoile), avec remplissage / contour / dégradé / tracé partiel / coins arrondis ; les
// groupes transformés deviennent des objets nuls parents. Un calque de formes avec masques ou cache est rangé dans une
// composition imbriquée (le masque et le cache s'appliquent alors au tout). Couleur unie, image, objet nul, texte et
// composition imbriquée ont leur calque. Les temps des images clés sont ceux du calque (décalés de « st »).
#include "import_lottie.h"
#include "trace.h"
#include "effets.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QFontMetricsF>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>

#include <cmath>
#include <functional>

namespace motion {

namespace {

QString tr(const char *s) { return QCoreApplication::translate("motion", s); }

QVector<double> nombres(const QJsonValue &v)
{
    QVector<double> r;
    if (v.isArray())
        for (const QJsonValue &x : v.toArray())
            r << x.toDouble();
    else if (v.isDouble())
        r << v.toDouble();
    return r;
}

double premier(const QJsonValue &v, double d)
{
    if (v.isArray())
        return v.toArray().isEmpty() ? d : v.toArray().at(0).toDouble(d);
    return v.isDouble() ? v.toDouble() : d;
}

bool anime(const QJsonValue &p)
{
    const QJsonObject o = p.toObject();
    if (o.contains(QLatin1String("a")))
        return o[QLatin1String("a")].toInt() == 1;
    const QJsonValue k = o[QLatin1String("k")];
    return k.isArray() && !k.toArray().isEmpty() && k.toArray().at(0).isObject() &&
           k.toArray().at(0).toObject().contains(QLatin1String("t"));
}

QVector<double> traceLottie(const QJsonValue &v)
{
    const QJsonObject o = v.isArray() ? v.toArray().at(0).toObject() : v.toObject();
    const QJsonArray vs = o[QLatin1String("v")].toArray(), is = o[QLatin1String("i")].toArray(), os = o[QLatin1String("o")].toArray();
    SousTrace s;
    s.ferme = o[QLatin1String("c")].toBool();
    auto pt = [](const QJsonValue &x) { const QJsonArray a = x.toArray(); return QPointF(a.at(0).toDouble(), a.at(1).toDouble()); };
    for (int i = 0; i < vs.size(); ++i)
        s.points.append({pt(vs[i]), i < is.size() ? pt(is[i]) : QPointF(), i < os.size() ? pt(os[i]) : QPointF()});
    return encoderTrace(Trace{s});
}

using Decodeur = std::function<QVector<double>(const QJsonValue &)>;

struct Opacite {
    double facteur = 1;
    QJsonValue animee;                  // une opacité animée (groupe ou calque), reprise par les feuilles
    double stAnimee = 0;
};

struct Style {
    QJsonObject fl, st, gf, gs, tm, rd;
};

struct Lecteur {
    double fr = 30;
    double dureeRacine = 10;
    QString dossierJson, dossierImages;
    QHash<QString, QJsonObject> assets;
    QHash<QString, QString> compsFaites;
    QHash<QString, QPair<QString, QString>> polices;   // nom -> famille, style
    ImportLottie *res = nullptr;
    QSet<QString> avertis;
    int profondeur = 0;

    void avertir(const QString &m)
    {
        if (!avertis.contains(m)) {
            avertis.insert(m);
            res->avertissements << m;
        }
    }

    // valeur Lottie (fixe ou animée) -> valeur / images clés
    void prop(Propriete &p, const QJsonValue &v, double st, const Decodeur &dec)
    {
        if (!v.isObject())
            return;
        const QJsonValue k = v.toObject()[QLatin1String("k")];
        if (!anime(v)) {
            const QVector<double> x = dec(k);
            if (!x.isEmpty()) {
                p.valeur = x;
                p.cles.clear();
            }
            return;
        }
        const QJsonArray a = k.toArray();
        p.cles.clear();
        QVector<QJsonObject> src;
        QVector<double> prec;
        for (int i = 0; i < a.size(); ++i) {
            const QJsonObject kj = a[i].toObject();
            QVector<double> s;
            if (kj.contains(QLatin1String("s")))
                s = dec(kj[QLatin1String("s")]);
            else if (i > 0 && a[i - 1].toObject().contains(QLatin1String("e")))   // ancien format : fin de la clé d'avant
                s = dec(a[i - 1].toObject()[QLatin1String("e")]);
            else
                s = prec;
            if (s.isEmpty())
                continue;
            prec = s;
            ImageCle c;
            c.temps = (kj[QLatin1String("t")].toDouble() + st) / fr;
            c.valeur = s;
            if (kj[QLatin1String("h")].toInt() == 1) {
                c.interp = Interpolation::Maintien;
            } else {
                c.interp = Interpolation::Courbe;
                const QJsonObject o = kj[QLatin1String("o")].toObject();
                if (!o.isEmpty())
                    c.sortie = QPointF(premier(o[QLatin1String("x")], 1.0 / 3), premier(o[QLatin1String("y")], 1.0 / 3));
            }
            if (kj.contains(QLatin1String("to"))) {
                const QVector<double> to = nombres(kj[QLatin1String("to")]);
                if (to.size() >= 2)
                    c.tan_sortie = QPointF(to[0], to[1]);
            }
            p.cles.append(c);
            src.append(kj);
        }
        for (int i = 0; i + 1 < p.cles.size(); ++i) {
            const QJsonObject in = src[i][QLatin1String("i")].toObject();
            if (!in.isEmpty())
                p.cles[i + 1].entree = QPointF(premier(in[QLatin1String("x")], 2.0 / 3), premier(in[QLatin1String("y")], 2.0 / 3));
            if (src[i].contains(QLatin1String("ti"))) {
                const QVector<double> ti = nombres(src[i][QLatin1String("ti")]);
                if (ti.size() >= 2)
                    p.cles[i + 1].tan_entree = QPointF(ti[0], ti[1]);
            }
        }
        p.trier();
        if (p.cles.size() == 1) {
            p.valeur = p.cles[0].valeur;
            p.cles.clear();
        }
    }

    void propN(Propriete &p, const QJsonValue &v, double st, int n, double mul = 1, double add = 0)
    {
        prop(p, v, st, [n, mul, add](const QJsonValue &x) {
            QVector<double> r = nombres(x);
            if (r.isEmpty())
                return r;
            while (r.size() < n)
                r << r.last();
            r.resize(n);
            for (double &y : r)
                y = y * mul + add;
            return r;
        });
    }

    void transformation(Calque &k, const QJsonObject &ks, double st)
    {
        k.ancrage.valeur = {0, 0};
        if (ks.contains(QLatin1String("a")))
            propN(k.ancrage, ks[QLatin1String("a")], st, 2);
        const QJsonObject p = ks[QLatin1String("p")].toObject();
        if (p[QLatin1String("s")].toBool()) {          // position en deux valeurs séparées
            Propriete px{QStringLiteral("x"), {0}}, py{QStringLiteral("y"), {0}};
            propN(px, p[QLatin1String("x")], st, 1);
            propN(py, p[QLatin1String("y")], st, 1);
            if (!px.animee() && !py.animee()) {
                k.position.valeur = {px.valeur.value(0), py.valeur.value(0)};
            } else {
                double t0 = 1e18, t1 = -1e18;
                for (const Propriete *q : {&px, &py})
                    for (const ImageCle &c : q->cles) {
                        t0 = std::min(t0, c.temps);
                        t1 = std::max(t1, c.temps);
                    }
                k.position.cles.clear();
                for (double t = t0; t <= t1 + 1e-9; t += 1 / fr)
                    k.position.ajouterCle(t, {px.a1(t), py.a1(t)});
                simplifierCles(k.position, t0, t1, 0.3);
            }
        } else if (ks.contains(QLatin1String("p"))) {
            propN(k.position, ks[QLatin1String("p")], st, 2);
        } else {
            k.position.valeur = {0, 0};
        }
        k.echelle.valeur = {100, 100};
        if (ks.contains(QLatin1String("s")))
            propN(k.echelle, ks[QLatin1String("s")], st, 2);
        k.rotation.valeur = {0};
        if (ks.contains(QLatin1String("r")))
            propN(k.rotation, ks[QLatin1String("r")], st, 1);
        else if (ks.contains(QLatin1String("rz")))
            propN(k.rotation, ks[QLatin1String("rz")], st, 1);
        k.opacite.valeur = {100};
        if (ks.contains(QLatin1String("o")))
            propN(k.opacite, ks[QLatin1String("o")], st, 1);
        if (std::abs(premier(ks[QLatin1String("sk")].toObject()[QLatin1String("k")], 0)) > 1e-6)
            avertir(tr("Inclinaison (skew) : non reprise"));
    }

    static bool identite(const QJsonObject &tr0)
    {
        if (tr0.isEmpty())
            return true;
        for (const char *c : {"p", "a", "s", "r", "o", "sk"})
            if (anime(tr0[QLatin1String(c)]))
                return false;
        const QVector<double> p = nombres(tr0[QLatin1String("p")].toObject()[QLatin1String("k")]),
                              a = nombres(tr0[QLatin1String("a")].toObject()[QLatin1String("k")]),
                              s = nombres(tr0[QLatin1String("s")].toObject()[QLatin1String("k")]);
        const double r = premier(tr0[QLatin1String("r")].toObject()[QLatin1String("k")], 0);
        const double sk = premier(tr0[QLatin1String("sk")].toObject()[QLatin1String("k")], 0);
        return std::abs(p.value(0) - a.value(0)) < 1e-9 && std::abs(p.value(1) - a.value(1)) < 1e-9 &&
               std::abs(s.value(0, 100) - 100) < 1e-9 && std::abs(s.value(1, 100) - 100) < 1e-9 && std::abs(r) < 1e-9 &&
               std::abs(sk) < 1e-9;
    }

    void appliquerOpacite(Calque &k, const Opacite &o)
    {
        if (!o.animee.isUndefined() && !o.animee.isNull())
            propN(k.opacite, o.animee, o.stAnimee, 1);
        if (std::abs(o.facteur - 1) > 1e-9) {
            for (double &x : k.opacite.valeur)
                x *= o.facteur;
            for (ImageCle &c : k.opacite.cles)
                for (double &x : c.valeur)
                    x *= o.facteur;
        }
    }

    // la part d'opacité d'une transformation (groupe ou calque de formes) passe à ses feuilles
    Opacite opaciteDe(const QJsonObject &tr0, double st, Opacite o)
    {
        const QJsonValue v = tr0[QLatin1String("o")];
        if (anime(v)) {
            if (!o.animee.isUndefined() && !o.animee.isNull())
                avertir(tr("Opacités animées imbriquées : seule la plus proche est gardée"));
            o.animee = v;
            o.stAnimee = st;
        } else if (v.isObject()) {
            o.facteur *= premier(v.toObject()[QLatin1String("k")], 100) / 100;
        }
        return o;
    }

    static QColor couleur(const QJsonValue &c)
    {
        QVector<double> v = nombres(c.toObject()[QLatin1String("k")]);
        if (anime(c))
            v = nombres(c.toObject()[QLatin1String("k")].toArray().at(0).toObject()[QLatin1String("s")]);
        if (v.size() < 3)
            return Qt::white;
        const bool sur1 = v[0] <= 1.0001 && v[1] <= 1.0001 && v[2] <= 1.0001;
        auto c8 = [&](double x) { return std::clamp(int(std::lround(sur1 ? x * 255 : x)), 0, 255); };
        return QColor(c8(v[0]), c8(v[1]), c8(v[2]));
    }

    // une feuille : les tracés d'un même niveau de groupe, avec leur style
    void feuille(const QVector<QJsonObject> &geo, const Style &s, const QString &parent, const Opacite &op, const Calque &modele,
                 double st, const Composition &c, QVector<Calque> &sortie)
    {
        if (s.fl.isEmpty() && s.st.isEmpty() && s.gf.isEmpty() && s.gs.isEmpty())
            return;                                     // rien de visible
        Calque k = nouveauCalque(Genre::Forme, c);
        k.nom = geo.first()[QLatin1String("nm")].toString(modele.nom);
        k.parent = parent;
        k.entree = modele.entree;
        k.sortie = modele.sortie;
        k.ancrage.valeur = {0, 0};
        k.position.valeur = {0, 0};
        k.echelle.valeur = {100, 100};
        k.rotation.valeur = {0};
        k.opacite.valeur = {100};
        const QString ty0 = geo.first()[QLatin1String("ty")].toString();
        if (geo.size() == 1 && (ty0 == QLatin1String("rc") || ty0 == QLatin1String("el"))) {
            const QJsonObject &g = geo.first();
            k.forme = ty0 == QLatin1String("rc") ? GenreForme::Rectangle : GenreForme::Ellipse;
            propN(k.taille_forme, g[QLatin1String("s")], st, 2);
            propN(k.position, g[QLatin1String("p")], st, 2);
            if (ty0 == QLatin1String("rc"))
                propN(k.arrondi, g[QLatin1String("r")], st, 1);
        } else {
            k.forme = GenreForme::Trace;
            // tracés réunis dans un seul calque (les trous des lettres restent des trous) ; animés : clés au même temps
            QVector<Propriete> parts;
            for (const QJsonObject &g : geo) {
                Propriete pr{QStringLiteral("chemin"), {}};
                const QString ty = g[QLatin1String("ty")].toString();
                if (ty == QLatin1String("sh")) {
                    prop(pr, g[QLatin1String("ks")], st, traceLottie);
                } else if (ty == QLatin1String("rc") || ty == QLatin1String("el")) {
                    if (anime(g[QLatin1String("s")]) || anime(g[QLatin1String("p")]))
                        avertir(tr("Rectangle ou ellipse animé réuni à d'autres tracés : forme du début gardée"));
                    const QVector<double> sz = nombres(anime(g[QLatin1String("s")]) ? g[QLatin1String("s")].toObject()[QLatin1String("k")].toArray().at(0).toObject()[QLatin1String("s")]
                                                                                    : g[QLatin1String("s")].toObject()[QLatin1String("k")]);
                    const QVector<double> pc = nombres(anime(g[QLatin1String("p")]) ? g[QLatin1String("p")].toObject()[QLatin1String("k")].toArray().at(0).toObject()[QLatin1String("s")]
                                                                                    : g[QLatin1String("p")].toObject()[QLatin1String("k")]);
                    const QRectF r(pc.value(0) - sz.value(0) / 2, pc.value(1) - sz.value(1) / 2, sz.value(0), sz.value(1));
                    pr.valeur = encoderTrace(ty == QLatin1String("rc") ? traceRectangle(r) : traceEllipse(r));
                } else if (ty == QLatin1String("sr")) {
                    if (anime(g[QLatin1String("pt")]) || anime(g[QLatin1String("or")]) || anime(g[QLatin1String("r")]))
                        avertir(tr("Étoile animée : forme du début gardée"));
                    auto v1 = [&](const char *id, double d) {
                        const QJsonValue x = g[QLatin1String(id)];
                        return anime(x) ? premier(x.toObject()[QLatin1String("k")].toArray().at(0).toObject()[QLatin1String("s")], d)
                                        : premier(x.toObject()[QLatin1String("k")], d);
                    };
                    const int n = std::max(3, int(std::lround(v1("pt", 5))));
                    const bool etoile = g[QLatin1String("sy")].toInt(1) == 1;
                    const double ro = v1("or", 100), ri = v1("ir", 50), rot = v1("r", 0);
                    const QVector<double> pc = nombres(g[QLatin1String("p")].toObject()[QLatin1String("k")]);
                    QVector<QPointF> pts;
                    const int m = etoile ? 2 * n : n;
                    for (int i = 0; i < m; ++i) {
                        const double a = (rot - 90 + 360.0 * i / m) * M_PI / 180, r = etoile && (i % 2) ? ri : ro;
                        pts << QPointF(pc.value(0) + r * std::cos(a), pc.value(1) + r * std::sin(a));
                    }
                    pr.valeur = encoderTrace(traceDepuisPolygone(pts, true));
                }
                if (!pr.valeur.isEmpty() || pr.animee())
                    parts.append(pr);
            }
            if (parts.isEmpty())
                return;
            bool memesTemps = true;
            for (const Propriete &q : parts)
                memesTemps = memesTemps && q.cles.size() == parts.first().cles.size();
            for (int j = 0; memesTemps && j < parts.first().cles.size(); ++j)
                for (const Propriete &q : parts)
                    memesTemps = memesTemps && std::abs(q.cles[j].temps - parts.first().cles[j].temps) < 1e-6;
            bool animees = false;
            for (const Propriete &q : parts)
                animees = animees || q.animee();
            auto reunir = [](const QVector<QVector<double>> &vs) {
                Trace t;
                for (const QVector<double> &v : vs)
                    t += decoderTrace(v);
                return encoderTrace(t);
            };
            if (!animees) {
                QVector<QVector<double>> vs;
                for (const Propriete &q : parts)
                    vs << q.valeur;
                k.chemin.valeur = reunir(vs);
            } else if (memesTemps) {
                k.chemin.cles = parts.first().cles;
                for (int j = 0; j < k.chemin.cles.size(); ++j) {
                    QVector<QVector<double>> vs;
                    for (const Propriete &q : parts)
                        vs << q.cles[j].valeur;
                    k.chemin.cles[j].valeur = reunir(vs);
                }
            } else {
                // temps différents : un calque par tracé (les trous éventuels se remplissent)
                avertir(tr("Tracés animés à des temps différents : séparés en plusieurs calques"));
                for (const QJsonObject &g : geo)
                    feuille({g}, s, parent, op, modele, st, c, sortie);
                return;
            }
        }
        // style
        double opRemplir = 1;
        if (!s.fl.isEmpty()) {
            k.remplir = true;
            k.couleur = couleur(s.fl[QLatin1String("c")]);
            opRemplir = premier(s.fl[QLatin1String("o")].toObject()[QLatin1String("k")], 100) / 100;
        } else if (!s.gf.isEmpty()) {
            k.remplir = true;
            degrade(s.gf, k.degrade_remplir, k.couleur, k.couleur2, k, st);
            opRemplir = premier(s.gf[QLatin1String("o")].toObject()[QLatin1String("k")], 100) / 100;
        } else {
            k.remplir = false;
        }
        if (!s.st.isEmpty() || !s.gs.isEmpty()) {
            const QJsonObject &so = s.st.isEmpty() ? s.gs : s.st;
            k.contourner = true;
            if (!s.st.isEmpty())
                k.couleur_contour = couleur(so[QLatin1String("c")]);
            else
                degrade(so, k.degrade_contour, k.couleur_contour, k.couleur_contour2, k, st);
            propN(k.epaisseur, so[QLatin1String("w")], st, 1);
            if (s.fl.isEmpty() && s.gf.isEmpty())
                opRemplir = premier(so[QLatin1String("o")].toObject()[QLatin1String("k")], 100) / 100;
        } else {
            k.contourner = false;
        }
        if (!s.tm.isEmpty()) {
            propN(k.debut_trace, s.tm[QLatin1String("s")], st, 1);
            propN(k.fin_trace, s.tm[QLatin1String("e")], st, 1);
            propN(k.decalage_trace, s.tm[QLatin1String("o")], st, 1, 1 / 3.6);
        }
        if (!s.rd.isEmpty())
            propN(k.arrondi, s.rd[QLatin1String("r")], st, 1);
        // couleur animée : effet « Remplir d'une couleur » animé (si un seul des deux, remplissage ou contour, est dessiné)
        const QJsonValue cAnimee = !s.fl.isEmpty() && anime(s.fl[QLatin1String("c")]) ? s.fl[QLatin1String("c")]
                                  : !s.st.isEmpty() && anime(s.st[QLatin1String("c")]) ? s.st[QLatin1String("c")] : QJsonValue();
        if (cAnimee.isObject()) {
            if (k.remplir && k.contourner) {
                avertir(tr("Couleur animée d'une forme remplie et contournée : couleur du début gardée"));
            } else {
                Effet e = nouvelEffet(QStringLiteral("remplir"));
                if (Propriete *pc = e.param(QStringLiteral("couleur")))
                    prop(*pc, cAnimee, st, [](const QJsonValue &x) {
                        QVector<double> v = nombres(x);
                        v.resize(std::min<qsizetype>(v.size(), 3));
                        const bool sur1 = std::all_of(v.begin(), v.end(), [](double y) { return y <= 1.0001; });
                        for (double &y : v)
                            y = std::clamp(sur1 ? y * 255 : y, 0.0, 255.0);
                        return v.size() == 3 ? v : QVector<double>();
                    });
                k.effets.append(e);
            }
        }
        Opacite o2 = op;
        o2.facteur *= opRemplir;
        appliquerOpacite(k, o2);
        sortie.append(k);
    }

    void degrade(const QJsonObject &g, int &genre, QColor &c1, QColor &c2, Calque &k, double st)
    {
        Q_UNUSED(st);
        genre = g[QLatin1String("t")].toInt(1) == 2 ? 2 : 1;
        const QJsonObject gg = g[QLatin1String("g")].toObject();
        const int n = std::max(1, gg[QLatin1String("p")].toInt(2));
        QJsonValue kk = gg[QLatin1String("k")].toObject()[QLatin1String("k")];
        if (anime(gg[QLatin1String("k")])) {
            kk = kk.toArray().at(0).toObject()[QLatin1String("s")];
            avertir(tr("Dégradé animé : couleurs du début gardées"));
        }
        const QVector<double> v = nombres(kk);
        auto arret = [&](int i) {
            auto c8 = [](double x) { return std::clamp(int(std::lround(x * 255)), 0, 255); };
            return QColor(c8(v.value(i * 4 + 1)), c8(v.value(i * 4 + 2)), c8(v.value(i * 4 + 3)));
        };
        c1 = arret(0);
        c2 = arret(n - 1);
        if (n > 2)
            avertir(tr("Dégradé à plus de deux couleurs : la première et la dernière sont gardées"));
        const QVector<double> s = nombres(g[QLatin1String("s")].toObject()[QLatin1String("k")]),
                              e = nombres(g[QLatin1String("e")].toObject()[QLatin1String("k")]);
        if (s.size() >= 2 && e.size() >= 2)
            k.angle_degrade.valeur = {std::atan2(e[1] - s[1], e[0] - s[0]) * 180 / M_PI};
    }

    // un niveau de groupe : ses styles s'appliquent à ses tracés et à ses sous-groupes (sauf s'ils ont les leurs)
    void groupe(const QJsonArray &items, Style herite, const QString &parent, Opacite op, const Calque &modele, double st,
                const Composition &c, QVector<Calque> &sortie)
    {
        Style s = herite;
        bool flIci = false, stIci = false;
        QJsonObject tr0;
        for (const QJsonValue &v : items) {
            const QJsonObject o = v.toObject();
            if (o[QLatin1String("hd")].toBool())
                continue;
            const QString ty = o[QLatin1String("ty")].toString();
            if (ty == QLatin1String("fl") || ty == QLatin1String("gf")) {
                if (!flIci) {                               // le premier rencontré est celui du dessus
                    s.fl = ty == QLatin1String("fl") ? o : QJsonObject();
                    s.gf = ty == QLatin1String("gf") ? o : QJsonObject();
                    flIci = true;
                }
            } else if (ty == QLatin1String("st") || ty == QLatin1String("gs")) {
                if (!stIci) {
                    s.st = ty == QLatin1String("st") ? o : QJsonObject();
                    s.gs = ty == QLatin1String("gs") ? o : QJsonObject();
                    stIci = true;
                }
            } else if (ty == QLatin1String("tm")) {
                s.tm = o;
            } else if (ty == QLatin1String("rd")) {
                s.rd = o;
            } else if (ty == QLatin1String("tr")) {
                tr0 = o;
            } else if (ty == QLatin1String("rp")) {
                avertir(tr("Répéteur : non repris (utilisez Copies)"));
            } else if (ty == QLatin1String("mm")) {
                avertir(tr("Fusion de tracés (merge) : non reprise"));
            }
        }
        QString ici = parent;
        if (!identite(tr0)) {
            Calque n = nouveauCalque(Genre::Nul, c);
            n.nom = tr("Groupe") + QStringLiteral(" ") + modele.nom;
            n.parent = parent;
            n.entree = modele.entree;
            n.sortie = modele.sortie;
            transformation(n, tr0, st);
            n.opacite.valeur = {100};
            n.opacite.cles.clear();
            ici = n.id;
            sortie.append(n);
        }
        op = opaciteDe(tr0, st, op);
        QVector<QJsonObject> geo;
        bool posee = false;
        for (const QJsonValue &v : items) {
            const QJsonObject o = v.toObject();
            if (o[QLatin1String("hd")].toBool())
                continue;
            const QString ty = o[QLatin1String("ty")].toString();
            if (ty == QLatin1String("sh") || ty == QLatin1String("rc") || ty == QLatin1String("el") || ty == QLatin1String("sr"))
                geo << o;
        }
        for (const QJsonValue &v : items) {
            const QJsonObject o = v.toObject();
            if (o[QLatin1String("hd")].toBool())
                continue;
            const QString ty = o[QLatin1String("ty")].toString();
            if (ty == QLatin1String("gr")) {
                groupe(o[QLatin1String("it")].toArray(), s, ici, op, modele, st, c, sortie);
            } else if (!posee && !geo.isEmpty() &&
                       (ty == QLatin1String("sh") || ty == QLatin1String("rc") || ty == QLatin1String("el") || ty == QLatin1String("sr"))) {
                feuille(geo, s, ici, op, modele, st, c, sortie);
                posee = true;
            }
        }
    }

    void masques(Calque &k, const QJsonArray &mq, double st)
    {
        for (const QJsonValue &v : mq) {
            const QJsonObject o = v.toObject();
            const QString mode = o[QLatin1String("mode")].toString(QStringLiteral("a"));
            if (mode == QLatin1String("n"))
                continue;
            Masque m;
            m.nom = o[QLatin1String("nm")].toString();
            m.contour = {QStringLiteral("contour"), {0}};
            m.opacite = {QStringLiteral("opacite"), {100}};
            m.expansion = {QStringLiteral("expansion"), {0}};
            prop(m.chemin, o[QLatin1String("pt")], st, traceLottie);
            propN(m.opacite, o[QLatin1String("o")], st, 1);
            propN(m.expansion, o[QLatin1String("x")], st, 1);
            m.inverse = o[QLatin1String("inv")].toBool();
            m.mode = mode == QLatin1String("s") ? Masque::Mode::Soustraire : mode == QLatin1String("i") ? Masque::Mode::Intersection
                                                                                                      : Masque::Mode::Ajouter;
            if (mode != QLatin1String("a") && mode != QLatin1String("s") && mode != QLatin1String("i"))
                avertir(tr("Mode de masque inconnu : ajouté"));
            k.masques.append(m);
        }
    }

    Fusion fusion(int bm)
    {
        switch (bm) {
        case 0: return Fusion::Normal;
        case 1: return Fusion::Produit;
        case 2: return Fusion::Ecran;
        case 3: return Fusion::Incrustation;
        case 4: return Fusion::Assombrir;
        case 5: return Fusion::Eclaircir;
        case 9: return Fusion::Lumiere;
        case 10: return Fusion::Difference;
        case 16: return Fusion::Addition;
        default:
            avertir(tr("Mode de fusion sans équivalent : Normal"));
            return Fusion::Normal;
        }
    }

    QString image(const QJsonObject &a)
    {
        const QString p = a[QLatin1String("p")].toString();
        if (p.startsWith(QLatin1String("data:"))) {
            const int virgule = p.indexOf(QLatin1Char(','));
            const QByteArray donnees = QByteArray::fromBase64(p.mid(virgule + 1).toLatin1());
            QString ext = QStringLiteral("png");
            if (p.startsWith(QLatin1String("data:image/jpeg")) || p.startsWith(QLatin1String("data:image/jpg")))
                ext = QStringLiteral("jpg");
            else if (p.startsWith(QLatin1String("data:image/webp")))
                ext = QStringLiteral("webp");
            QDir().mkpath(dossierImages);
            const QString f = QDir(dossierImages).filePath(
                QStringLiteral("lottie-%1.%2").arg(QString::fromLatin1(QCryptographicHash::hash(donnees, QCryptographicHash::Sha1).toHex().left(16)), ext));
            if (!QFileInfo::exists(f)) {
                QFile out(f);
                if (out.open(QIODevice::WriteOnly))
                    out.write(donnees);
            }
            return f;
        }
        return QDir(dossierJson).filePath(a[QLatin1String("u")].toString() + p);
    }

    QString composition(const QString &ref, int w, int h, const QString &nom)
    {
        if (compsFaites.contains(ref))
            return compsFaites[ref];
        const QJsonObject a = assets.value(ref);
        Composition sub;
        sub.id = nouvelId(QStringLiteral("comp"));
        sub.nom = a[QLatin1String("nm")].toString(nom.isEmpty() ? ref : nom);
        sub.largeur = a.contains(QLatin1String("w")) ? a[QLatin1String("w")].toInt(w) : w;
        sub.hauteur = a.contains(QLatin1String("h")) ? a[QLatin1String("h")].toInt(h) : h;
        sub.ips = fr;
        sub.duree = dureeRacine;
        sub.fond = Qt::transparent;
        compsFaites.insert(ref, sub.id);
        if (++profondeur < 20)
            sub.calques = calques(a[QLatin1String("layers")].toArray(), sub);
        --profondeur;
        res->compositions.append(sub);
        return sub.id;
    }

    QVector<Calque> calques(const QJsonArray &layers, const Composition &c)
    {
        QVector<Calque> r;
        QHash<int, QString> idDe;                       // « ind » Lottie -> calque (ou objet nul de tête)
        QVector<QPair<int, int>> parents;               // (indice dans r, ind du parent)
        for (const QJsonValue &lv : layers) {
            const QJsonObject L = lv.toObject();
            const int ty = L[QLatin1String("ty")].toInt(-1);
            const double ip = L[QLatin1String("ip")].toDouble(), op = L[QLatin1String("op")].toDouble(c.duree * fr);
            const double st = L[QLatin1String("st")].toDouble();
            const QString nom = L[QLatin1String("nm")].toString();
            const QJsonObject ks = L[QLatin1String("ks")].toObject();
            if (L[QLatin1String("ddd")].toInt() == 1)
                avertir(tr("Calques 3D de Lottie : repris en 2D"));
            auto commun = [&](Calque &k) {
                if (!nom.isEmpty())
                    k.nom = nom;
                k.entree = ip / fr;
                k.sortie = op / fr;
                k.visible = !L[QLatin1String("hd")].toBool();
                k.fusion = fusion(L[QLatin1String("bm")].toInt());
                const int tt = L[QLatin1String("tt")].toInt();
                if (tt >= 1 && tt <= 4)
                    k.cache = Cache(tt);
                masques(k, L[QLatin1String("masksProperties")].toArray(), st);
            };
            const int debut = r.size();
            switch (ty) {
            case 1: {   // couleur unie
                Calque k = nouveauCalque(Genre::Couleur, c);
                k.couleur = QColor(L[QLatin1String("sc")].toString(QStringLiteral("#000000")));
                k.largeur = L[QLatin1String("sw")].toInt(c.largeur);
                k.hauteur = L[QLatin1String("sh")].toInt(c.hauteur);
                transformation(k, ks, st);
                commun(k);
                r.append(k);
                break;
            }
            case 2: {   // image
                const QJsonObject a = assets.value(L[QLatin1String("refId")].toString());
                Calque k = nouveauCalque(Genre::Image, c);
                k.fichier = image(a);
                k.largeur = a[QLatin1String("w")].toInt(100);
                k.hauteur = a[QLatin1String("h")].toInt(100);
                if (!res->images.contains(k.fichier))
                    res->images << k.fichier;
                transformation(k, ks, st);
                commun(k);
                r.append(k);
                break;
            }
            case 3: {   // objet nul
                Calque k = nouveauCalque(Genre::Nul, c);
                transformation(k, ks, st);
                commun(k);
                r.append(k);
                break;
            }
            case 0: {   // composition imbriquée
                const int w = L[QLatin1String("w")].toInt(c.largeur), h = L[QLatin1String("h")].toInt(c.hauteur);
                Calque k = nouveauCalque(Genre::Composition, c);
                k.fichier = composition(L[QLatin1String("refId")].toString(), w, h, nom);
                k.largeur = w;
                k.hauteur = h;
                k.debut = st / fr;
                if (L.contains(QLatin1String("tm")))
                    avertir(tr("Remappage du temps d'une composition : non repris"));
                transformation(k, ks, st);
                commun(k);
                r.append(k);
                break;
            }
            case 5: {   // texte
                Calque k = nouveauCalque(Genre::Texte, c);
                const QJsonObject t = L[QLatin1String("t")].toObject();
                const QJsonArray dk = t[QLatin1String("d")].toObject()[QLatin1String("k")].toArray();
                const QJsonObject s = dk.at(0).toObject()[QLatin1String("s")].toObject();
                if (dk.size() > 1)
                    avertir(tr("Texte qui change en cours d'animation : le premier texte est gardé"));
                if (!t[QLatin1String("a")].toArray().isEmpty())
                    avertir(tr("Animations du texte de Lottie : non reprises"));
                k.texte = s[QLatin1String("t")].toString().replace(QLatin1Char('\r'), QLatin1Char('\n')).replace(QChar(3), QLatin1Char('\n'));
                const double taille = s[QLatin1String("s")].toDouble(48);
                k.taille_texte.valeur = {taille};
                const auto police = polices.value(s[QLatin1String("f")].toString(), {s[QLatin1String("f")].toString(), QString()});
                if (!police.first.isEmpty())
                    k.police = police.first;
                k.gras = police.second.contains(QLatin1String("Bold"), Qt::CaseInsensitive) ||
                         police.second.contains(QLatin1String("Black"), Qt::CaseInsensitive);
                k.italique = police.second.contains(QLatin1String("Italic"), Qt::CaseInsensitive);
                const QVector<double> fc = nombres(s[QLatin1String("fc")]);
                if (fc.size() >= 3) {
                    const bool sur1 = fc[0] <= 1.0001 && fc[1] <= 1.0001 && fc[2] <= 1.0001;
                    auto c8 = [&](double x) { return std::clamp(int(std::lround(sur1 ? x * 255 : x)), 0, 255); };
                    k.couleur = QColor(c8(fc[0]), c8(fc[1]), c8(fc[2]));
                }
                const int j = s[QLatin1String("j")].toInt();
                k.alignement = j == 1 ? 2 : j == 2 ? 1 : 0;
                k.interlettre.valeur = {s[QLatin1String("tr")].toDouble() / 1000 * taille};
                transformation(k, ks, st);
                // Lottie : ligne de base de la 1re ligne en 0 ; Motion : texte centré en hauteur
                QFont f(k.police);
                f.setPixelSize(std::max(1, int(taille + 0.5)));
                f.setBold(k.gras);
                const QFontMetricsF fm(f);
                const int n = int(k.texte.count(QLatin1Char('\n'))) + 1;
                const double y0 = -fm.lineSpacing() * n / 2 + fm.ascent();
                if (k.ancrage.valeur.size() >= 2)
                    k.ancrage.valeur[1] += y0;
                for (ImageCle &cl : k.ancrage.cles)
                    if (cl.valeur.size() >= 2)
                        cl.valeur[1] += y0;
                commun(k);
                r.append(k);
                break;
            }
            case 4: {   // calque de formes
                Calque tete = nouveauCalque(Genre::Nul, c);
                tete.nom = nom;
                tete.entree = ip / fr;
                tete.sortie = op / fr;
                transformation(tete, ks, st);
                tete.opacite.valeur = {100};
                tete.opacite.cles.clear();
                const bool aPart = !L[QLatin1String("masksProperties")].toArray().isEmpty() || L[QLatin1String("td")].toInt() == 1 ||
                                   L[QLatin1String("tt")].toInt() > 0;
                const Opacite o = aPart ? Opacite() : opaciteDe(ks, st, {});
                QVector<Calque> dedans{tete};
                groupe(L[QLatin1String("shapes")].toArray(), {}, tete.id, o, tete, st, c, dedans);
                for (int i = 1; i < dedans.size(); ++i)
                    dedans[i].visible = !L[QLatin1String("hd")].toBool();
                if (!aPart) {
                    // les formes d'abord (dans leur ordre), la tête (objet nul, invisible) en dessous
                    const Calque t0 = dedans.takeFirst();
                    for (const Calque &k : dedans)
                        r.append(k);
                    Calque t1 = t0;
                    t1.fusion = fusion(L[QLatin1String("bm")].toInt());
                    if (t1.fusion != Fusion::Normal)
                        for (int i = debut; i < r.size(); ++i)
                            r[i].fusion = t1.fusion;
                    r.append(t1);
                    idDe.insert(L[QLatin1String("ind")].toInt(), t1.id);
                    if (L.contains(QLatin1String("parent")))
                        parents.append({r.size() - 1, L[QLatin1String("parent")].toInt()});
                    continue;
                }
                // masques ou cache : les formes sont rangées dans une composition imbriquée, dans le repère du calque Lottie
                // (décalé de la taille de la composition : les coordonnées négatives restent dedans) ; le calque de
                // composition reprend la transformation, le parent et les masques.
                const double dx = c.largeur, dy = c.hauteur;
                Composition sub;
                sub.id = nouvelId(QStringLiteral("comp"));
                sub.nom = nom.isEmpty() ? tr("Formes") : nom;
                sub.largeur = 3 * c.largeur;
                sub.hauteur = 3 * c.hauteur;
                sub.ips = fr;
                sub.duree = c.duree;
                sub.fond = Qt::transparent;
                Calque t0 = dedans.takeFirst();
                t0.ancrage.cles.clear(); t0.ancrage.valeur = {0, 0};
                t0.position.cles.clear(); t0.position.valeur = {dx, dy};
                t0.echelle.cles.clear(); t0.echelle.valeur = {100, 100};
                t0.rotation.cles.clear(); t0.rotation.valeur = {0};
                sub.calques = dedans;
                sub.calques.append(t0);
                res->compositions.append(sub);
                Calque k = nouveauCalque(Genre::Composition, c);
                k.fichier = sub.id;
                k.largeur = sub.largeur;
                k.hauteur = sub.hauteur;
                transformation(k, ks, st);
                k.ancrage.valeur = {k.ancrage.valeur.value(0) + dx, k.ancrage.valeur.value(1) + dy};
                for (ImageCle &cl : k.ancrage.cles)
                    if (cl.valeur.size() >= 2) {
                        cl.valeur[0] += dx;
                        cl.valeur[1] += dy;
                    }
                commun(k);
                // masques : repère du calque Lottie -> repère de la composition imbriquée
                for (Masque &m : k.masques) {
                    auto decaler = [&](QVector<double> &v) {
                        Trace t = decoderTrace(v);
                        for (SousTrace &s0 : t)
                            for (PointTrace &pt : s0.points)
                                pt.p += QPointF(dx, dy);
                        v = encoderTrace(t);
                    };
                    decaler(m.chemin.valeur);
                    for (ImageCle &cl : m.chemin.cles)
                        decaler(cl.valeur);
                }
                r.append(k);
                break;
            }
            default:
                avertir(tr("Genre de calque Lottie non repris (%1)").arg(ty));
                continue;
            }
            idDe.insert(L[QLatin1String("ind")].toInt(), r.last().id);
            if (L.contains(QLatin1String("parent")))
                parents.append({r.size() - 1, L[QLatin1String("parent")].toInt()});
        }
        for (const auto &[i, ind] : parents)
            if (idDe.contains(ind))
                r[i].parent = idDe[ind];
        return r;
    }
};

} // namespace

ImportLottie importerLottieRacine(const QJsonObject &racine, const QString &dossierJson, const QString &dossierImages, const QString &nom);

bool estLottie(const QString &fichier)
{
    if (!fichier.endsWith(QLatin1String(".json"), Qt::CaseInsensitive) && !fichier.endsWith(QLatin1String(".lottie"), Qt::CaseInsensitive))
        return false;
    QFile f(fichier);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QByteArray debut = f.read(4096);
    return debut.contains("\"layers\"") || (debut.contains("\"fr\"") && debut.contains("\"op\""));
}

ImportLottie importerLottie(const QString &fichier, const QString &dossierImages)
{
    ImportLottie r;
    QFile f(fichier);
    if (!f.open(QIODevice::ReadOnly)) {
        r.erreur = tr("Fichier illisible.");
        return r;
    }
    QJsonParseError e;
    const QJsonDocument d = QJsonDocument::fromJson(f.readAll(), &e);
    if (!d.isObject()) {
        r.erreur = tr("Ce n'est pas un fichier JSON valable (%1).").arg(e.errorString());
        return r;
    }
    return importerLottieJson(d.object(), QFileInfo(fichier).absolutePath(), dossierImages, QFileInfo(fichier).completeBaseName());
}

ImportLottie importerLottieJson(const QJsonObject &racine, const QString &dossierJson, const QString &dossierImages, const QString &nom)
{
    ImportLottie r;
    if (!racine.contains(QLatin1String("layers")) || !racine.contains(QLatin1String("fr"))) {
        r.erreur = tr("Ce fichier n'est pas une animation Lottie.");
        return r;
    }
    // « slots » : valeurs qui remplacent les propriétés marquées d'un « sid »
    QJsonObject racine2 = racine;
    const QJsonObject emplacements = racine[QLatin1String("slots")].toObject();
    if (!emplacements.isEmpty()) {
        std::function<QJsonValue(const QJsonValue &)> remplacer = [&](const QJsonValue &v) -> QJsonValue {
            if (v.isArray()) {
                QJsonArray a = v.toArray();
                for (int i = 0; i < a.size(); ++i)
                    a[i] = remplacer(a[i]);
                return a;
            }
            if (!v.isObject())
                return v;
            QJsonObject o = v.toObject();
            const QString sid = o[QLatin1String("sid")].toString();
            if (!sid.isEmpty() && emplacements.contains(sid)) {
                const QJsonObject p = emplacements[sid].toObject()[QLatin1String("p")].toObject();
                if (!p.isEmpty())
                    return p;
            }
            for (auto it = o.begin(); it != o.end(); ++it)
                it.value() = remplacer(it.value());
            return o;
        };
        racine2 = remplacer(racine).toObject();
    }
    return importerLottieRacine(racine2, dossierJson, dossierImages, nom);
}

ImportLottie importerLottieRacine(const QJsonObject &racine, const QString &dossierJson, const QString &dossierImages, const QString &nom)
{
    ImportLottie r;
    Lecteur l;
    l.res = &r;
    l.fr = std::max(1.0, racine[QLatin1String("fr")].toDouble(30));
    l.dossierJson = dossierJson;
    l.dossierImages = dossierImages;
    for (const QJsonValue &a : racine[QLatin1String("assets")].toArray())
        l.assets.insert(a.toObject()[QLatin1String("id")].toString(), a.toObject());
    for (const QJsonValue &p : racine[QLatin1String("fonts")].toObject()[QLatin1String("list")].toArray()) {
        const QJsonObject o = p.toObject();
        l.polices.insert(o[QLatin1String("fName")].toString(), {o[QLatin1String("fFamily")].toString(), o[QLatin1String("fStyle")].toString()});
    }
    Composition c;
    c.id = nouvelId(QStringLiteral("comp"));
    c.nom = racine[QLatin1String("nm")].toString(nom);
    if (c.nom.isEmpty())
        c.nom = nom;
    c.largeur = std::max(1, racine[QLatin1String("w")].toInt(512));
    c.hauteur = std::max(1, racine[QLatin1String("h")].toInt(512));
    c.ips = l.fr;
    c.duree = std::max(1.0 / l.fr, racine[QLatin1String("op")].toDouble(l.fr) / l.fr);
    c.fond = Qt::transparent;
    l.dureeRacine = c.duree;
    if (racine[QLatin1String("ip")].toDouble() > 0)
        r.avertissements << tr("L'animation ne commence pas à 0 : le début reste vide");
    if (!racine[QLatin1String("markers")].toArray().isEmpty())
        for (const QJsonValue &m : racine[QLatin1String("markers")].toArray()) {
            const QJsonObject o = m.toObject();
            Marqueur x;
            x.temps = o[QLatin1String("tm")].toDouble() / l.fr;
            x.duree = o[QLatin1String("dr")].toDouble() / l.fr;
            x.nom = o[QLatin1String("cm")].toString();
            c.marqueurs.append(x);
        }
    c.calques = l.calques(racine[QLatin1String("layers")].toArray(), c);
    r.compositions.prepend(c);
    return r;
}

} // namespace motion
