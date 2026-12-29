#include "lottie.h"
#include "trace.h"

#include "rendu.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QImageReader>
#include <QJsonArray>
#include <QPainterPath>
#include <QSet>

#include <algorithm>
#include <cmath>

namespace motion {
namespace {

QString tr(const char *s) { return QCoreApplication::translate("motion", s); }

double arrondi(double v) { return std::round(v * 1000) / 1000; }

QJsonArray tableau(const QVector<double> &v, double mul = 1, double add = 0)
{
    QJsonArray a;
    for (double x : v)
        a << arrondi(x * mul + add);
    return a;
}

QJsonArray couleurL(const QColor &c)
{
    return {arrondi(c.redF()), arrondi(c.greenF()), arrondi(c.blueF()), 1};
}

// ---------------------------------------------------------------- tracés
struct Contour {
    QVector<QPointF> v, i, o;
    bool ferme = false;
    bool operator==(const Contour &b) const { return v == b.v && i == b.i && o == b.o && ferme == b.ferme; }
};

QVector<Contour> contours(const QPainterPath &ch, bool fermer)
{
    QVector<Contour> r;
    auto finir = [&] {
        if (r.isEmpty())
            return;
        Contour &c = r.last();
        if (c.v.size() > 1 && QLineF(c.v.first(), c.v.last()).length() < 1e-6) {
            c.i[0] = c.i.last();
            c.v.removeLast();
            c.i.removeLast();
            c.o.removeLast();
            c.ferme = true;
        }
        if (fermer)
            c.ferme = true;
    };
    for (int k = 0; k < ch.elementCount(); ++k) {
        const QPainterPath::Element e = ch.elementAt(k);
        const QPointF p(e.x, e.y);
        if (e.type == QPainterPath::MoveToElement) {
            finir();
            r.append(Contour{{p}, {QPointF()}, {QPointF()}, false});
        } else if (e.type == QPainterPath::LineToElement && !r.isEmpty()) {
            r.last().v << p;
            r.last().i << QPointF();
            r.last().o << QPointF();
        } else if (e.type == QPainterPath::CurveToElement && !r.isEmpty() && k + 2 < ch.elementCount()) {
            const QPainterPath::Element c2 = ch.elementAt(k + 1), fin = ch.elementAt(k + 2);
            Contour &c = r.last();
            c.o.last() = p - c.v.last();
            const QPointF f(fin.x, fin.y);
            c.v << f;
            c.i << QPointF(c2.x, c2.y) - f;
            c.o << QPointF();
            k += 2;
        }
    }
    finir();
    r.erase(std::remove_if(r.begin(), r.end(), [](const Contour &c) { return c.v.size() < 2; }), r.end());
    return r;
}

QJsonObject formeL(const Contour &c)
{
    QJsonArray v, i, o;
    for (int k = 0; k < c.v.size(); ++k) {
        v << QJsonArray{arrondi(c.v[k].x()), arrondi(c.v[k].y())};
        i << QJsonArray{arrondi(c.i[k].x()), arrondi(c.i[k].y())};
        o << QJsonArray{arrondi(c.o[k].x()), arrondi(c.o[k].y())};
    }
    return {{"c", c.ferme}, {"v", v}, {"i", i}, {"o", o}};
}

QJsonObject statique(const QJsonValue &v) { return {{"a", 0}, {"k", v}}; }

QJsonObject transformationGroupe(const QJsonObject &opacite = statique(100))
{
    return {{"ty", "tr"}, {"p", statique(QJsonArray{0, 0})}, {"a", statique(QJsonArray{0, 0})},
            {"s", statique(QJsonArray{100, 100})}, {"r", statique(0)}, {"o", opacite}, {"sk", statique(0)},
            {"sa", statique(0)}};
}

// opacité 100 pendant [f0, f1[ (images), 0 ailleurs, par clés de maintien
QJsonObject visibleEntre(double f0, double f1)
{
    QJsonArray k;
    if (f0 > 0)
        k << QJsonObject{{"t", 0}, {"s", QJsonArray{0}}, {"h", 1}};
    k << QJsonObject{{"t", f0}, {"s", QJsonArray{100}}, {"h", 1}};
    k << QJsonObject{{"t", f1}, {"s", QJsonArray{0}}, {"h", 1}};
    return {{"a", 1}, {"k", k}};
}

class Exporteur
{
public:
    Exporteur(const Projet &p, QStringList *av) : m_p(p), m_av(av) {}

    bool avecFond = true;               // faux : sans le fond de la composition principale
    const Composition *m_principale = nullptr;
    QJsonObject racine(const Composition &c)
    {
        m_principale = &c;
        QJsonObject o{{"v", "5.7.4"}, {"fr", c.ips}, {"ip", 0}, {"op", std::round(c.duree * c.ips)}, {"w", c.largeur},
                      {"h", c.hauteur}, {"nm", c.nom}, {"ddd", 0}};
        m_fr = c.ips;
        m_vues.insert(c.id);
        o["layers"] = calques(c);
        o["assets"] = m_assets;
        if (!c.marqueurs.isEmpty()) {          // repères lus par les lecteurs Lottie (playSegments…)
            QJsonArray mq;
            QVector<Marqueur> tries = c.marqueurs;
            std::stable_sort(tries.begin(), tries.end(), [](const Marqueur &x, const Marqueur &y) { return x.temps < y.temps; });
            for (const Marqueur &m : tries)
                mq.append(QJsonObject{{"tm", std::round(m.temps * c.ips)}, {"cm", m.nom}, {"dr", std::round(m.duree * c.ips)}});
            o["markers"] = mq;
        }
        return o;
    }

private:
    const Projet &m_p;
    QStringList *m_av;
    double m_fr = 30;
    QJsonArray m_assets;
    QSet<QString> m_vues;
    QHash<QString, QString> m_images;   // fichier -> id de l'asset

    void avertir(const QString &s)
    {
        if (m_av && !m_av->contains(s))
            *m_av << s;
    }

    // ---- propriété animable ; st : début du temps du calque (secondes)
    QJsonObject prop(const Propriete &p, double st, double t0, double t1, double mul = 1, double add = 0,
                     bool spatial = false, bool scalaire = false)
    {
        auto valeur = [&](const QVector<double> &v) -> QJsonValue {
            if (scalaire)
                return arrondi(v.value(0) * mul + add);
            return tableau(v, mul, add);
        };
        bool module = false;
        for (const Modulateur &m : p.modulateurs)
            module = module || m.actif;
        if (module) {                    // comportements : une clé par image
            QJsonArray k;
            const int n0 = int(std::floor(t0 * m_fr)), n1 = int(std::ceil(t1 * m_fr));
            for (int n = n0; n <= n1; ++n) {
                const double t = n / m_fr;
                QJsonObject cle{{"t", arrondi((t - st) * m_fr)}, {"s", tableau(p.a(t), mul, add)}};
                if (n < n1) {
                    cle["o"] = QJsonObject{{"x", QJsonArray{0}}, {"y", QJsonArray{0}}};
                    cle["i"] = QJsonObject{{"x", QJsonArray{1}}, {"y", QJsonArray{1}}};
                }
                k << cle;
            }
            return {{"a", 1}, {"k", k}};
        }
        if (p.cles.size() < 2)
            return statique(valeur(p.cles.isEmpty() ? p.valeur : p.cles[0].valeur));
        QJsonArray k;
        for (int i = 0; i < p.cles.size(); ++i) {
            const ImageCle &c = p.cles[i];
            QJsonObject cle{{"t", arrondi((c.temps - st) * m_fr)}, {"s", tableau(c.valeur, mul, add)}};
            if (i + 1 < p.cles.size()) {
                const ImageCle &s = p.cles[i + 1];
                if (c.interp == Interpolation::Maintien) {
                    cle["h"] = 1;
                } else {
                    const bool lin = c.interp == Interpolation::Lineaire;
                    const QPointF o = lin ? QPointF(1.0 / 3, 1.0 / 3) : c.sortie, e = lin ? QPointF(2.0 / 3, 2.0 / 3) : s.entree;
                    cle["o"] = QJsonObject{{"x", QJsonArray{arrondi(o.x())}}, {"y", QJsonArray{arrondi(o.y())}}};
                    cle["i"] = QJsonObject{{"x", QJsonArray{arrondi(e.x())}}, {"y", QJsonArray{arrondi(e.y())}}};
                }
                if (spatial) {
                    cle["to"] = QJsonArray{arrondi(c.tan_sortie.x() * mul), arrondi(c.tan_sortie.y() * mul)};
                    cle["ti"] = QJsonArray{arrondi(s.tan_entree.x() * mul), arrondi(s.tan_entree.y() * mul)};
                }
            }
            k << cle;
        }
        return {{"a", 1}, {"k", k}};
    }

    // ---- tracés changeants (texte, polygone, étoile…) : une clé par image, groupes par structure
    QJsonArray groupesTraces(const std::function<QPainterPath(double)> &chemin, bool fermer, double st, double t0,
                             double t1, const QJsonArray &styles)
    {
        struct Image { double t; QVector<Contour> c; };
        QVector<Image> images;
        const int n0 = int(std::floor(t0 * m_fr)), n1 = std::max(n0, int(std::ceil(t1 * m_fr)) - 1);
        const int pas = std::max(1, (n1 - n0) / 1500);
        for (int n = n0; n <= n1; n += pas)
            images << Image{n / m_fr, contours(chemin(n / m_fr), fermer)};
        auto structure = [](const QVector<Contour> &c) {
            QVector<int> s;
            for (const Contour &x : c)
                s << int(x.v.size()) * 2 + x.ferme;
            return s;
        };
        QJsonArray groupes;
        int a = 0;
        while (a < images.size()) {
            int b = a + 1;
            while (b < images.size() && structure(images[b].c) == structure(images[a].c))
                ++b;
            // [a, b[ : même structure
            QJsonArray it;
            const QVector<Contour> &premier = images[a].c;
            for (int j = 0; j < premier.size(); ++j) {
                bool change = false;
                for (int x = a + 1; x < b && !change; ++x)
                    change = !(images[x].c[j] == premier[j]);
                QJsonObject ks;
                if (!change) {
                    ks = statique(formeL(premier[j]));
                } else {
                    QJsonArray k;
                    for (int x = a; x < b; ++x) {
                        const bool garder = x == a || x == b - 1 || !(images[x].c[j] == images[x - 1].c[j]) ||
                                            !(images[x].c[j] == images[x + 1].c[j]);
                        if (!garder)
                            continue;
                        QJsonObject cle{{"t", arrondi((images[x].t - st) * m_fr)}, {"s", QJsonArray{formeL(images[x].c[j])}}};
                        if (x < b - 1) {
                            cle["o"] = QJsonObject{{"x", QJsonArray{0}}, {"y", QJsonArray{0}}};
                            cle["i"] = QJsonObject{{"x", QJsonArray{1}}, {"y", QJsonArray{1}}};
                        }
                        k << cle;
                    }
                    ks = QJsonObject{{"a", 1}, {"k", k}};
                }
                it << QJsonObject{{"ty", "sh"}, {"ks", ks}, {"nm", QStringLiteral("Tracé %1").arg(j + 1)}};
            }
            for (const QJsonValue &s : styles)
                it << s;
            const bool seul = a == 0 && b == images.size();
            const double fa = (images[a].t - st) * m_fr, fb = b < images.size() ? (images[b].t - st) * m_fr : 1e9;
            it << transformationGroupe(seul ? statique(100) : visibleEntre(fa, fb));
            if (!premier.isEmpty() || !seul)
                groupes << QJsonObject{{"ty", "gr"}, {"nm", QStringLiteral("Forme %1").arg(groupes.size() + 1)}, {"it", it}};
            a = b;
        }
        return groupes;
    }

    QJsonObject remplissage(const QColor &c, int regle = 1)
    {
        return {{"ty", "fl"}, {"c", statique(couleurL(c))}, {"o", statique(arrondi(c.alphaF() * 100))}, {"r", regle}};
    }
    QJsonObject trait(const QColor &c, const QJsonObject &largeur)
    {
        return {{"ty", "st"}, {"c", statique(couleurL(c))}, {"o", statique(arrondi(c.alphaF() * 100))}, {"w", largeur},
                {"lc", 2}, {"lj", 2}, {"ml", 4}};
    }

    QJsonObject degrade(const Calque &k, bool contour, const QRectF &boite, double st, double t0, double t1)
    {
        const int genre = contour ? k.degrade_contour : k.degrade_remplir;
        const QColor a = contour ? k.couleur_contour : k.couleur, b = contour ? k.couleur_contour2 : k.couleur2;
        if (genre == 3)
            avertir(tr("Dégradé conique : remplacé par un dégradé radial"));
        const double an = k.angle_degrade.a1(t0) * M_PI / 180;
        const QPointF c = boite.center();
        QPointF s, e;
        if (genre == 1) {
            const QPointF u(std::cos(an), std::sin(an));
            const double demi = std::max(1.0, (std::abs(boite.width() * u.x()) + std::abs(boite.height() * u.y())) / 2);
            s = c - u * demi;
            e = c + u * demi;
        } else {
            s = c;
            e = c + QPointF(std::max(1.0, std::hypot(boite.width(), boite.height()) / 2), 0);
        }
        QJsonObject g{{"ty", contour ? "gs" : "gf"}, {"t", genre == 1 ? 1 : 2}, {"o", statique(100)},
                      {"s", statique(QJsonArray{arrondi(s.x()), arrondi(s.y())})},
                      {"e", statique(QJsonArray{arrondi(e.x()), arrondi(e.y())})},
                      {"g", QJsonObject{{"p", 2}, {"k", statique(QJsonArray{0, arrondi(a.redF()), arrondi(a.greenF()), arrondi(a.blueF()),
                                                                           1, arrondi(b.redF()), arrondi(b.greenF()), arrondi(b.blueF())})}}}};
        if (contour) {
            g["w"] = prop(k.epaisseur, st, t0, t1, 1, 0, false, true);
            g["lc"] = 2;
            g["lj"] = 2;
        } else {
            g["r"] = 1;
        }
        return g;
    }

    // ---- contenu d'un calque de forme
    QJsonArray formes(const Calque &k, double st)
    {
        const double t0 = k.entree, t1 = k.sortie;
        QJsonArray styles;
        const QRectF boite = cheminForme(k, t0).boundingRect();
        if (k.contourner)
            styles << (k.degrade_contour ? degrade(k, true, boite, st, t0, t1)
                                         : trait(k.couleur_contour, prop(k.epaisseur, st, t0, t1, 1, 0, false, true)));
        if (k.remplir)
            styles << (k.degrade_remplir ? degrade(k, false, boite, st, t0, t1) : remplissage(k.couleur));
        if (k.contour_ext) {
            // deuxième contour, plus large, dessous : largeur = trait + 2 × bord (valeur au début)
            const double w = (k.contourner ? k.epaisseur.a1(t0) : 0) + 2 * k.epaisseur_ext.a1(t0);
            styles << trait(k.couleur_ext, statique(arrondi(w)));
            if (k.epaisseur.animee() || k.epaisseur_ext.animee())
                avertir(tr("Bordure double animée : gardée à sa valeur du début"));
        }
        if (k.contourner && (k.tirets.animee() || k.tirets.a1(t0) > 0))
            avertir(tr("Contour en tirets : exporté en trait plein"));
        QJsonArray it;
        const bool coupe = k.debut_trace.animee() || k.fin_trace.animee() || k.decalage_trace.animee() ||
                           k.debut_trace.a1(t0) > 0 || k.fin_trace.a1(t0) < 100 || std::abs(k.decalage_trace.a1(t0)) > 0;
        QJsonObject tm;
        if (coupe)
            tm = {{"ty", "tm"}, {"s", prop(k.debut_trace, st, t0, t1, 1, 0, false, true)},
                  {"e", prop(k.fin_trace, st, t0, t1, 1, 0, false, true)},
                  {"o", prop(k.decalage_trace, st, t0, t1, 3.6, 0, false, true)}, {"m", 1}};
        // rectangle et ellipse tout faits de Lottie, sauf si le trait se dessine (point de départ différent : on garde
        // le tracé de Motion)
        if ((k.forme == GenreForme::Rectangle || k.forme == GenreForme::Ellipse) && !coupe) {
            QJsonObject f{{"ty", k.forme == GenreForme::Rectangle ? "rc" : "el"}, {"d", 1},
                          {"s", prop(k.taille_forme, st, t0, t1)}, {"p", statique(QJsonArray{0, 0})}};
            if (k.forme == GenreForme::Rectangle)
                f["r"] = prop(k.arrondi, st, t0, t1, 1, 0, false, true);
            it << f;
            if (coupe)
                it << tm;
            for (const QJsonValue &s : styles)
                it << s;
            it << transformationGroupe();
            return {QJsonObject{{"ty", "gr"}, {"nm", k.nom}, {"it", it}}};
        }
        QJsonArray st2 = styles;
        if (coupe)
            st2.prepend(tm);
        return groupesTraces([&k](double t) { return cheminForme(k, t); }, k.forme != GenreForme::Trace, st, t0, t1, st2);
    }

    QJsonArray texte(const Calque &k, double st)
    {
        if (texteAnime(k))
            avertir(tr("Texte animé lettre par lettre : les formes suivent, pas les couleurs, flous et opacités de chaque lettre"));
        QJsonArray styles;
        styles << remplissage(k.couleur, 2);
        if (k.contourner)
            styles << trait(k.couleur_contour, prop(k.epaisseur, st, k.entree, k.sortie, 1, 0, false, true));
        return groupesTraces([&k](double t) { return cheminTexte(k, t); }, true, st, k.entree, k.sortie, styles);
    }

    QJsonArray dessin(const Calque &k)
    {
        QJsonArray groupes;
        for (int d = 0; d < k.dessins.size(); ++d) {
            const double f0 = (k.debut + k.dessins[d].temps) * m_fr;
            const double f1 = d + 1 < k.dessins.size() ? (k.debut + k.dessins[d + 1].temps) * m_fr : 1e9;
            QJsonArray it;
            for (const Trait &tr0 : k.dessins[d].traits) {
                if (tr0.clone) {
                    avertir(tr("Tampon de clonage : non exporté"));
                    continue;
                }
                if (tr0.gomme) {
                    avertir(tr("Gomme des calques de dessin : non exportée (les traits effacés réapparaissent)"));
                    continue;
                }
                QPainterPath ch(tr0.points.value(0));
                for (int i = 1; i + 1 < tr0.points.size(); ++i)
                    ch.quadTo(tr0.points[i], (tr0.points[i] + tr0.points[i + 1]) / 2);
                if (tr0.points.size() > 1)
                    ch.lineTo(tr0.points.last());
                else
                    ch.lineTo(tr0.points.value(0) + QPointF(0.01, 0));
                QJsonArray un;
                for (const Contour &c : contours(ch, false))
                    un << QJsonObject{{"ty", "sh"}, {"ks", statique(formeL(c))}};
                un << trait(tr0.couleur, statique(arrondi(tr0.epaisseur)));
                un << transformationGroupe();
                it << QJsonObject{{"ty", "gr"}, {"it", un}};
            }
            it << transformationGroupe(visibleEntre(f0, f1));
            groupes << QJsonObject{{"ty", "gr"}, {"nm", QStringLiteral("Dessin %1").arg(d + 1)}, {"it", it}};
        }
        return groupes;
    }

    QString assetImage(const Calque &k, QSize *taille)
    {
        if (m_images.contains(k.fichier)) {
            QImageReader r(k.fichier);
            r.setAutoTransform(true);
            *taille = r.size();
            return m_images.value(k.fichier);
        }
        QImageReader r(k.fichier);
        r.setAutoTransform(true);
        const QImage img = r.read();
        if (img.isNull())
            return {};
        *taille = img.size();
        QByteArray octets;
        QBuffer b(&octets);
        b.open(QIODevice::WriteOnly);
        const bool opaque = !img.hasAlphaChannel();
        img.save(&b, opaque ? "JPG" : "PNG", opaque ? 90 : -1);
        const QString id = QStringLiteral("image_%1").arg(m_images.size());
        m_assets << QJsonObject{{"id", id}, {"w", img.width()}, {"h", img.height()}, {"u", ""}, {"e", 1},
                                {"p", QStringLiteral("data:image/%1;base64,").arg(opaque ? "jpeg" : "png") +
                                          QString::fromLatin1(octets.toBase64())}};
        m_images.insert(k.fichier, id);
        return id;
    }

    QJsonArray calques(const Composition &c)
    {
        QJsonArray r;
        QHash<QString, int> indices;
        for (int i = 0; i < c.calques.size(); ++i)
            indices.insert(c.calques[i].id, i + 1);
        QSet<int> caches;                // calques qui servent de cache au calque du dessous
        for (int i = 1; i < c.calques.size(); ++i)
            if (c.calques[i].cache != Cache::Aucun)
                caches.insert(i - 1);
        for (int i = 0; i < c.calques.size(); ++i) {
            const Calque &k = c.calques[i];
            QJsonObject o{{"ddd", 0}, {"ind", i + 1}, {"nm", k.nom}, {"sr", 1}};
            double st = 0;
            switch (k.genre) {
            case Genre::Couleur:
                o["ty"] = 1;
                o["sc"] = k.couleur.name();
                o["sw"] = k.largeur;
                o["sh"] = k.hauteur;
                break;
            case Genre::Image: {
                QSize t;
                const QString id = assetImage(k, &t);
                if (id.isEmpty()) {
                    avertir(tr("Image introuvable : %1").arg(k.fichier));
                    continue;
                }
                o["ty"] = 2;
                o["refId"] = id;
                break;
            }
            case Genre::Forme:
                o["ty"] = 4;
                o["shapes"] = formes(k, 0);
                break;
            case Genre::Texte:
                o["ty"] = 4;
                o["shapes"] = texte(k, 0);
                break;
            case Genre::Dessin:
                o["ty"] = 4;
                o["shapes"] = dessin(k);
                break;
            case Genre::Nul:
                o["ty"] = 3;
                break;
            case Genre::Composition: {
                const Composition *ci = m_p.composition(k.fichier);
                if (!ci) {
                    avertir(tr("Composition imbriquée introuvable"));
                    continue;
                }
                if (!k.reglages.isEmpty())
                    avertir(tr("Valeurs publiées réglées dans un calque de composition : les valeurs d'origine sont exportées"));
                if (!m_vues.contains(ci->id)) {
                    m_vues.insert(ci->id);
                    const double fr = m_fr;
                    m_assets << QJsonObject{{"id", ci->id}, {"nm", ci->nom}, {"fr", ci->ips}, {"layers", calques(*ci)}};
                    m_fr = fr;
                }
                o["ty"] = 0;
                o["refId"] = ci->id;
                o["w"] = ci->largeur;
                o["h"] = ci->hauteur;
                // temps de la source : décalage simple (st) ou temps remappé image par image (tm, en secondes)
                bool simple = true;
                auto source = [&](double t) {
                    double ts = k.tempsSource(t);
                    if (!k.tempsModifie())
                        ts = ci->tempsAjuste(ts, k.sortie - k.debut);
                    return ts;
                };
                for (double t = k.entree; t < k.sortie && simple; t += 1 / m_fr)
                    simple = std::abs(source(t) - (t - k.debut)) < 1e-4;
                if (simple) {
                    st = k.debut;
                } else {
                    QJsonArray kk;
                    const int n0 = int(std::floor(k.entree * m_fr)), n1 = int(std::ceil(k.sortie * m_fr));
                    for (int n = n0; n <= n1; ++n) {
                        QJsonObject cle{{"t", n}, {"s", QJsonArray{arrondi(source(n / m_fr))}}};
                        if (n < n1) {
                            cle["o"] = QJsonObject{{"x", QJsonArray{0}}, {"y", QJsonArray{0}}};
                            cle["i"] = QJsonObject{{"x", QJsonArray{1}}, {"y", QJsonArray{1}}};
                        }
                        kk << cle;
                    }
                    o["tm"] = QJsonObject{{"a", 1}, {"k", kk}};
                }
                break;
            }
            case Genre::Video:
                avertir(tr("Vidéos : Lottie ne les lit pas (calques non exportés)"));
                continue;
            case Genre::Son:
                avertir(tr("Sons : non exportés"));
                continue;
            case Genre::Ajustement:
                avertir(tr("Calques d'effets : non exportés"));
                continue;
            case Genre::Camera:
                avertir(tr("Caméra et 3D : exportées à plat (2D)"));
                continue;
            case Genre::Lumiere:
                avertir(tr("Lumières 3D : non exportées"));
                continue;
            }
            o["st"] = arrondi(st * m_fr);
            o["ip"] = arrondi(k.entree * m_fr);
            o["op"] = arrondi(k.sortie * m_fr);
            o["ks"] = QJsonObject{{"o", prop(k.opacite, st, k.entree, k.sortie, 1, 0, false, true)},
                                  {"r", prop(k.rotation, st, k.entree, k.sortie, 1, 0, false, true)},
                                  {"p", prop(k.position, st, k.entree, k.sortie, 1, 0, true)},
                                  {"a", prop(k.ancrage, st, k.entree, k.sortie)},
                                  {"s", prop(k.echelle, st, k.entree, k.sortie)}};
            o["ao"] = k.orienter_trajet ? 1 : 0;
            static const int fusions[] = {0, 1, 2, 3, 16, 10, 5, 4, 9};
            o["bm"] = fusions[std::clamp(int(k.fusion), 0, 8)];
            if (!k.visible)
                o["hd"] = true;
            if (indices.contains(k.parent))
                o["parent"] = indices.value(k.parent);
            if (k.cache != Cache::Aucun && i > 0)
                o["tt"] = int(k.cache);
            if (caches.contains(i))
                o["td"] = 1;
            if (k.trois_d)
                avertir(tr("Caméra et 3D : exportées à plat (2D)"));
            if (!k.effets.isEmpty())
                avertir(tr("Effets et styles de calque : non exportés"));
            if (k.copies.actif)
                avertir(tr("Duplicateur : seule la première copie est exportée"));
            if (!k.epingles.isEmpty())
                avertir(tr("Marionnette et squelette : image exportée sans déformation"));
            if (k.flou_mouvement)
                avertir(tr("Flou de mouvement : non exporté"));
            for (const Propriete *pe : const_cast<Calque &>(k).toutesProprietes())
                if (!pe->expression.isEmpty()) {
                    avertir(tr("Expressions : non exportées (valeurs sans l'expression)"));
                    break;
                }
            if (!k.masques.isEmpty()) {
                QJsonArray mq;
                for (int imq = 0; imq < k.masques.size(); ++imq) {
                    const Masque &m = k.masques[imq];
                    if (texteSurTrace(k) && imq == k.trace_texte - 1)
                        continue;                    // tracé du texte (le texte est exporté déjà posé dessus)
                    const Trace tm = decoderTrace(m.chemin.a(k.entree));
                    if (tm.isEmpty() || tm[0].points.size() < 2)
                        continue;
                    Contour ct;
                    for (const PointTrace &pt : tm[0].points) {
                        ct.v << pt.p;
                        ct.i << pt.entree;
                        ct.o << pt.sortie;
                    }
                    ct.ferme = true;
                    if (m.chemin.animee() || tm.size() > 1)
                        avertir(tr("Masques animés : forme du début dans Lottie"));
                    if (m.contour.a1(k.entree) > 0 || m.contour.animee())
                        avertir(tr("Masques adoucis : bord net dans Lottie"));
                    mq << QJsonObject{{"inv", m.inverse}, {"nm", m.nom},
                                      {"mode", m.mode == Masque::Mode::Soustraire ? "s" : m.mode == Masque::Mode::Intersection ? "i" : "a"},
                                      {"pt", statique(formeL(ct))}, {"o", prop(m.opacite, st, k.entree, k.sortie, 1, 0, false, true)},
                                      {"x", prop(m.expansion, st, k.entree, k.sortie, 1, 0, false, true)}};
                }
                if (!mq.isEmpty()) {
                    o["hasMask"] = true;
                    o["masksProperties"] = mq;
                }
            }
            r << o;
        }
        // fond de la composition : un calque de couleur tout en bas
        if ((avecFond || &c != m_principale) && c.fond.alpha() > 0) {
            QJsonObject f{{"ddd", 0}, {"ind", int(c.calques.size()) + 1}, {"ty", 1}, {"nm", tr("Fond")}, {"sr", 1},
                          {"sc", c.fond.name()}, {"sw", c.largeur}, {"sh", c.hauteur}, {"st", 0}, {"ip", 0},
                          {"op", arrondi(c.duree * m_fr)}, {"bm", 0}, {"ao", 0},
                          {"ks", QJsonObject{{"o", statique(arrondi(c.fond.alphaF() * 100))}, {"r", statique(0)},
                                             {"p", statique(QJsonArray{0, 0})}, {"a", statique(QJsonArray{0, 0})},
                                             {"s", statique(QJsonArray{100, 100})}}}};
            r << f;
        }
        return r;
    }
};

} // namespace

QJsonObject versLottie(const Projet &p, const Composition &c, QStringList *avertissements, bool avecFond)
{
    Exporteur e(p, avertissements);
    e.avecFond = avecFond;
    return e.racine(c);
}

} // namespace motion
