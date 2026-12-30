#include "agencement.h"
#include "modele3d.h"
#include "armature3d.h"

#include <cmath>
#include <functional>

#include <QFileInfo>
#include <QTransform>

namespace motion {

namespace {

QVector<int> indices(const Composition &c, const QStringList &ids)
{
    QVector<int> l;
    for (int i = 0; i < c.calques.size(); ++i)
        if (ids.contains(c.calques[i].id) && !c.calques[i].verrou)
            l << i;
    return l;
}

QTransform repereParent(const Composition &c, const Calque &k, double t)
{
    const Calque *pa = k.parent.isEmpty() ? nullptr : c.calque(k.parent);
    return pa ? Rendu::matrice(c, *pa, t) : QTransform();
}

} // namespace

QRectF placeCalque(Rendu &r, const Projet &p, const Composition &c, const Calque &k, double t)
{
    if (k.genre == Genre::Son || k.genre == Genre::Camera || k.genre == Genre::Lumiere || k.genre == Genre::Ajustement)
        return {};
    const QRectF o = r.contenu(p, k, t);
    return o.isEmpty() ? QRectF() : Rendu::matrice(c, k, t).mapRect(o);
}

void pousserCalque(const Composition &c, Calque &k, double t, QPointF d)
{
    if (d.isNull())
        return;
    bool ok = false;
    const QTransform inv = repereParent(c, k, t).inverted(&ok);
    if (!ok)
        return;
    d = inv.map(d) - inv.map(QPointF(0, 0));
    QVector<double> v = k.position.brut(t);
    v.resize(std::max<qsizetype>(2, v.size()));
    v[0] += d.x();
    v[1] += d.y();
    k.position.poser(t, v);
}

int alignerCalques(Rendu &r, Projet &p, const QStringList &ids, Bord b, bool surChoix, double t)
{
    Composition *c = p.composition(p.active);
    if (!c)
        return 0;
    const QVector<int> l = indices(*c, ids);
    QRectF cible(0, 0, c->largeur, c->hauteur);
    QVector<QRectF> places;
    QRectF tous;
    for (int i : l) {
        places << placeCalque(r, p, *c, c->calques[i], t);
        tous |= places.last();
    }
    if (surChoix && l.size() > 1)
        cible = tous;
    int n = 0;
    for (int j = 0; j < l.size(); ++j) {
        const QRectF &q = places[j];
        if (q.isEmpty())
            continue;
        QPointF d;
        switch (b) {
        case Bord::Gauche: d.setX(cible.left() - q.left()); break;
        case Bord::MilieuH: d.setX(cible.center().x() - q.center().x()); break;
        case Bord::Droite: d.setX(cible.right() - q.right()); break;
        case Bord::Haut: d.setY(cible.top() - q.top()); break;
        case Bord::MilieuV: d.setY(cible.center().y() - q.center().y()); break;
        case Bord::Bas: d.setY(cible.bottom() - q.bottom()); break;
        }
        pousserCalque(*c, c->calques[l[j]], t, d);
        ++n;
    }
    return n;
}

int repartirCalques(Rendu &r, Projet &p, const QStringList &ids, bool horizontal, double t)
{
    Composition *c = p.composition(p.active);
    if (!c)
        return 0;
    struct Place { int i; double a, b; };
    QVector<Place> l;
    for (int i : indices(*c, ids))
        if (const QRectF q = placeCalque(r, p, *c, c->calques[i], t); !q.isEmpty())
            l.append(horizontal ? Place{i, q.left(), q.right()} : Place{i, q.top(), q.bottom()});
    if (l.size() < 3)
        return 0;
    std::sort(l.begin(), l.end(), [](const Place &x, const Place &y) { return x.a + x.b < y.a + y.b; });
    double libre = l.last().b - l.first().a;
    for (const Place &x : l)
        libre -= x.b - x.a;
    const double espace = libre / double(l.size() - 1);
    double x = l.first().b + espace;
    for (int j = 1; j + 1 < l.size(); ++j) {
        const double d = x - l[j].a;
        pousserCalque(*c, c->calques[l[j].i], t, horizontal ? QPointF(d, 0) : QPointF(0, d));
        x += l[j].b - l[j].a + espace;
    }
    return int(l.size());
}

int ajusterCalques(Rendu &r, Projet &p, const QStringList &ids, Ajustement a, double t)
{
    Composition *c = p.composition(p.active);
    if (!c)
        return 0;
    int n = 0;
    for (int i : indices(*c, ids)) {
        const QRectF q = placeCalque(r, p, *c, c->calques[i], t);
        if (q.width() < 1e-6 || q.height() < 1e-6)
            continue;
        const double fx = c->largeur / q.width(), fy = c->hauteur / q.height();
        const double f = a == Ajustement::Largeur ? fx : a == Ajustement::Hauteur ? fy : a == Ajustement::Entier ? std::min(fx, fy) : std::max(fx, fy);
        Calque &k = c->calques[i];
        QVector<double> v = k.echelle.brut(t);
        v.resize(std::max<qsizetype>(2, v.size()));
        v[0] *= a == Ajustement::Etirer ? fx : f;
        v[1] *= a == Ajustement::Etirer ? fy : f;
        k.echelle.poser(t, v);
        const QRectF apres = placeCalque(r, p, *c, k, t);
        pousserCalque(*c, k, t, QRectF(0, 0, c->largeur, c->hauteur).center() - apres.center());
        ++n;
    }
    return n;
}

bool descendDe(const Composition &c, const QString &id, const QString &ancetre)
{
    QString x = id;
    for (int n = 0; !x.isEmpty() && n < 64; ++n) {
        if (x == ancetre)
            return true;
        const Calque *k = c.calque(x);
        x = k ? k->parent : QString();
    }
    return false;
}

bool changerParent(const Composition &c, Calque &k, const QString &parent, double t)
{
    if (descendDe(c, parent, k.id))
        return false;
    if (parent == k.parent)
        return true;
    const Calque *avant = c.calque(k.parent), *apres = c.calque(parent);
    if (k.trois_d || (avant && avant->trois_d) || (apres && apres->trois_d)) {   // en 3D : pas de compensation
        k.parent = parent;
        return true;
    }
    const QTransform de = avant ? Rendu::matrice(c, *avant, t) : QTransform(), vers = apres ? Rendu::matrice(c, *apres, t) : QTransform();
    k.parent = parent;
    bool ok = false;
    const QTransform m = de * vers.inverted(&ok);           // ancien repère -> nouveau
    if (!ok)
        return true;                                        // parent réduit à rien : rien à garder
    const double tour = std::atan2(m.m12(), m.m11()) * 180 / M_PI;
    const double sx = std::hypot(m.m11(), m.m12()), sy = sx > 1e-12 ? m.determinant() / sx : 1;
    auto partout = [](Propriete &p, const std::function<void(QVector<double> &)> &f) {
        f(p.valeur);
        for (ImageCle &x : p.cles)
            f(x.valeur);
    };
    partout(k.position, [&](QVector<double> &v) {
        if (v.size() >= 2) {
            const QPointF q = m.map(QPointF(v[0], v[1]));
            v[0] = q.x(), v[1] = q.y();
        }
    });
    const QTransform lin(m.m11(), m.m12(), m.m21(), m.m22(), 0, 0);
    for (ImageCle &x : k.position.cles)                     // poignées de la trajectoire : tournées et mises à l'échelle
        x.tan_entree = lin.map(x.tan_entree), x.tan_sortie = lin.map(x.tan_sortie);
    if (std::abs(tour) > 1e-9)
        partout(k.rotation, [&](QVector<double> &v) { if (!v.isEmpty()) v[0] += tour; });
    if (std::abs(sx - 1) > 1e-9 || std::abs(sy - 1) > 1e-9)
        partout(k.echelle, [&](QVector<double> &v) { if (v.size() >= 2) v[0] *= sx, v[1] *= sy; });
    return true;
}

void deplacerAncrage(const Composition &c, Calque &k, double t, QPointF q)
{
    if (k.trois_d)
        return;
    QTransform parent;
    if (const Calque *pa = c.calque(k.parent))
        parent = Rendu::matrice(c, *pa, t);
    const QTransform m = Rendu::matrice(c, k, t) * parent.inverted();     // repère du calque -> repère de sa position
    const auto a = k.ancrage.a(t);
    const QPointF d = m.map(q) - m.map(QPointF(a.value(0), a.value(1)));
    k.ancrage.poser(t, {q.x(), q.y()});
    auto decaler = [d](QVector<double> &v) {
        if (v.size() >= 2) {
            v[0] += d.x();
            v[1] += d.y();
        }
    };
    decaler(k.position.valeur);
    for (ImageCle &cle : k.position.cles)                                 // tout le trajet se décale d'autant
        decaler(cle.valeur);
}

QVector<double> valeurOrigine(const Composition &c, const Calque &k, const QString &prop)
{
    const bool taille = k.genre == Genre::Couleur || k.genre == Genre::Image || k.genre == Genre::Video || k.genre == Genre::Composition ||
                        k.genre == Genre::Dessin || k.genre == Genre::Modele;
    if (prop == QLatin1String("position") && k.genre != Genre::Lumiere)
        return {c.largeur / 2.0, c.hauteur / 2.0};
    if (prop == QLatin1String("ancrage"))
        return taille ? QVector<double>{k.largeur / 2.0, k.hauteur / 2.0} : QVector<double>{0, 0};
    if (prop == QLatin1String("echelle")) {
        double f = 1;   // image ou vidéo trop grande : ramenée à la composition, comme à l'importation
        if ((k.genre == Genre::Image || k.genre == Genre::Video) && k.largeur > 0 && k.hauteur > 0)
            f = std::min(1.0, std::min(double(c.largeur) / k.largeur, double(c.hauteur) / k.hauteur));
        return {f * 100, f * 100};
    }
    if (prop == QLatin1String("rotation") || prop == QLatin1String("rotation_x") || prop == QLatin1String("rotation_y"))
        return {0};
    if (prop == QLatin1String("position_z") && k.genre != Genre::Camera && k.genre != Genre::Lumiere)
        return {0};
    if (prop == QLatin1String("opacite"))
        return {100};
    return {};
}

int remplacerFichier(Projet &p, const QString &ancien, const Media &nouveau, const QString &idCalque)
{
    int n = 0;
    for (Composition &c : p.compositions)
        for (Calque &k : c.calques) {
            if (idCalque.isEmpty() ? k.fichier != ancien || k.genre == Genre::Composition : k.id != idCalque)
                continue;
            const QString nomAncien = QFileInfo(k.fichier).fileName();
            k.fichier = nouveau.fichier;
            if (k.genre == Genre::Modele)
{
                const auto m3 = chargerModele(k.fichier);
                k.nuage = !m3->taches.empty();
                k.anim3d = m3->armature ? std::clamp(k.anim3d, 0, int(m3->armature->animations.size()) - 1) : -1;
            }
            if (k.nom == nomAncien)
                k.nom = nouveau.nom;
            if (nouveau.largeur > 0 && k.largeur > 0 && k.hauteur > 0 && (nouveau.largeur != k.largeur || nouveau.hauteur != k.hauteur)) {
                // autre taille : point d'ancrage au même endroit de l'image, même largeur à l'écran
                const double fx = double(nouveau.largeur) / k.largeur, fy = double(nouveau.hauteur) / k.hauteur;
                auto facteur = [](Propriete &pr, double a, double b) {
                    auto un = [&](QVector<double> &v) {
                        if (v.size() > 0) v[0] *= a;
                        if (v.size() > 1) v[1] *= b;
                    };
                    un(pr.valeur);
                    for (ImageCle &cle : pr.cles)
                        un(cle.valeur);
                };
                facteur(k.ancrage, fx, fy);
                facteur(k.echelle, 1 / fx, 1 / fx);
                k.largeur = nouveau.largeur;
                k.hauteur = nouveau.hauteur;
            }
            ++n;
        }
    if (idCalque.isEmpty()) {
        bool deja = p.media(nouveau.fichier) != nullptr;
        for (qsizetype i = p.medias.size() - 1; i >= 0; --i)
            if (p.medias[i].fichier == ancien) {
                if (deja && nouveau.fichier != ancien) {
                    p.medias.removeAt(i);
                    continue;
                }
                Media m = nouveau;
                m.id = p.medias[i].id;
                m.dossier = p.medias[i].dossier;
                if (p.medias[i].nom != QFileInfo(ancien).fileName())
                    m.nom = p.medias[i].nom;   // nom donné par l'utilisateur : gardé
                p.medias[i] = m;
            }
    } else if (!p.media(nouveau.fichier)) {
        p.medias.append(nouveau);
    }
    return n;
}

QStringList fichiersManquants(const Projet &p)
{
    QStringList l;
    for (const Media &m : p.medias)
        if (!m.fichier.isEmpty() && !l.contains(m.fichier) && !QFileInfo::exists(m.fichier))
            l << m.fichier;
    return l;
}

} // namespace motion
