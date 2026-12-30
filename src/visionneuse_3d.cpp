// Aperçu, travail en 3D : vues de travail (dessus, face, côté, libre), que l'exportation ne voit jamais, et poignées 3D
// (flèches et anneaux de couleur) pour placer et tourner un calque, une caméra, une lumière ou le point visé.
#include "document.h"
#include "modele3d.h"
#include "scene3d.h"
#include "theme.h"
#include "visionneuse.h"

#include <QCoreApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

using namespace motion;

#define N_(x) QT_TRANSLATE_NOOP("motion", x)

namespace {

const QColor AXES[3] = {QColor(240, 80, 80), QColor(90, 205, 100), QColor(90, 150, 255)};

bool est3D(const Calque &k)
{
    return k.trois_d || k.genre == Genre::Camera || k.genre == Genre::Lumiere;
}

// enveloppe convexe
QPolygonF enveloppe(QVector<QPointF> p)
{
    if (p.size() < 3)
        return QPolygonF(p);
    std::sort(p.begin(), p.end(), [](const QPointF &a, const QPointF &b) { return a.x() != b.x() ? a.x() < b.x() : a.y() < b.y(); });
    auto croix = [](const QPointF &o, const QPointF &a, const QPointF &b) { return (a.x() - o.x()) * (b.y() - o.y()) - (a.y() - o.y()) * (b.x() - o.x()); };
    QVector<QPointF> h;
    for (int tour = 0; tour < 2; ++tour) {
        const qsizetype base = h.size();
        for (const QPointF &q : std::as_const(p)) {
            while (h.size() >= base + 2 && croix(h[h.size() - 2], h.last(), q) <= 0)
                h.removeLast();
            h << q;
        }
        h.removeLast();
        std::reverse(p.begin(), p.end());
    }
    return QPolygonF(h);
}

double distance(const QPointF &p, const QPointF &a, const QPointF &b)
{
    const QPointF d = b - a;
    const double l = QPointF::dotProduct(d, d), u = l < 1e-9 ? 0 : std::clamp(QPointF::dotProduct(p - a, d) / l, 0.0, 1.0);
    return QLineF(p, a + d * u).length();
}

QVector<double> trois(const Calque &k, double t)
{
    const auto p = k.position.brut(t);
    return {p.value(0), p.value(1), k.position_z.brut(t).value(0)};
}

} // namespace

const QVector<QPair<Visionneuse::Vue3D, const char *>> &Visionneuse::vues3D()
{
    static const QVector<QPair<Vue3D, const char *>> l = {
        {Vue3D::Camera, N_("Caméra")}, {Vue3D::Dessus, N_("Dessus")}, {Vue3D::Face, N_("Face")},
        {Vue3D::Gauche, N_("Côté gauche")}, {Vue3D::Droite, N_("Côté droit")}, {Vue3D::Arriere, N_("Arrière")},
        {Vue3D::Libre, N_("Libre")}};
    return l;
}

void Visionneuse::setVue3D(Vue3D v)
{
    if (v == m_vue3d)
        return;
    if (m_vue3d == Vue3D::Camera) {          // place de l'image gardée pour le retour
        m_zoomAvant = m_zoom;
        m_decalageAvant = m_decalage;
    }
    const bool premiere = m_centre3d.isNull() && m_haut3d <= 0;
    m_vue3d = v;
    m_prise = Prise::Aucune;
    m_prise3d = -1;
    m_zoom = v == Vue3D::Camera ? m_zoomAvant : 0;
    m_decalage = v == Vue3D::Camera ? m_decalageAvant : QPointF();
    if (premiere && v != Vue3D::Camera)
        cadrer3D();
    changer3D();
    emit vue3DChange();
}

void Visionneuse::changer3D()
{
    m_cache.clear();
    refaireVue3D();
    if (m_joue)
        lecture(true);
    update();
}

// Copie du projet où la composition est filmée par la vue de travail ; seulement les calques 3D.
void Visionneuse::refaireVue3D()
{
    const Composition *c = m_doc->comp();
    if (m_vue3d == Vue3D::Camera || !c) {
        m_projetVue = {};
        return;
    }
    m_projetVue = m_doc->projet;
    Composition &v = *m_projetVue.composition(m_projetVue.active);
    v.env3d_fond = v.env3d_fond && m_vue3d == Vue3D::Libre;
    v.fond = QColor(38, 41, 50);
    for (Calque &k : v.calques)
        if (k.genre == Genre::Camera || (!k.trois_d && k.genre != Genre::Lumiere && k.genre != Genre::Son))
            k.visible = false;
    double lacet = 0, tangage = 0;
    switch (m_vue3d) {
    case Vue3D::Dessus: tangage = -90; break;
    case Vue3D::Gauche: lacet = 90; break;
    case Vue3D::Droite: lacet = -90; break;
    case Vue3D::Arriere: lacet = 180; break;
    case Vue3D::Libre: lacet = m_lacet; tangage = m_tangage; break;
    default: break;
    }
    // vues droites : une caméra très loin, au zoom très fort (la perspective ne se voit plus)
    const double haut = std::max(1.0, m_haut3d);
    const double loin = m_vue3d == Vue3D::Libre ? c->largeur * 1.38889 * haut / c->hauteur : haut * 20;
    Calque k = nouveauCalque(Genre::Camera, v);
    k.entree = k.debut = -1e6;
    k.sortie = 1e6;
    k.zoom.valeur = {loin * c->hauteur / haut};
    k.rotation_x.valeur = {tangage};
    k.rotation_y.valeur = {lacet};
    const double a = lacet * M_PI / 180, b = tangage * M_PI / 180;
    const QVector3D devant(float(std::sin(a) * std::cos(b)), float(-std::sin(b)), float(std::cos(a) * std::cos(b)));
    const QVector3D p = m_centre3d - devant * float(loin);
    k.position.valeur = {p.x(), p.y()};
    k.position_z.valeur = {p.z()};
    v.calques.append(k);                     // en dernier : les numéros des autres calques ne changent pas
}

const Projet &Visionneuse::projetVu() const
{
    return m_vue3d == Vue3D::Camera ? m_doc->projet : m_projetVue;
}

const Composition *Visionneuse::compVue() const
{
    if (m_vue3d == Vue3D::Camera)
        return m_doc->comp();
    return const_cast<Projet &>(m_projetVue).composition(m_projetVue.active);
}

// huit coins de la boîte du calque, dans l'espace (objet 3D : sa vraie taille ; relief : son épaisseur)
QVector<QVector3D> Visionneuse::boite3D(const Calque &k) const
{
    const Composition *c = m_doc->comp();
    const double t = m_doc->temps();
    if (!c)
        return {};
    if (k.genre == Genre::Modele)
        return coinsModele(*c, k, t);
    const QRectF r = m_doc->rendu.contenu(m_doc->projet, k, t);
    if (r.isEmpty())
        return {};
    const QMatrix4x4 m = matriceMonde(*c, k, t);
    QVector<QVector3D> l;
    for (const double z : {0.0, k.relief.a1(t)})
        for (const QPointF &q : {r.topLeft(), r.topRight(), r.bottomRight(), r.bottomLeft()})
            l << m.map(QVector3D(float(q.x()), float(q.y()), float(z)));
    return l;
}

// Vue de travail : tout ce qui est en 3D tient dans l'image (le sol, immense, ne compte pas).
void Visionneuse::cadrer3D()
{
    const Composition *c = m_doc->comp();
    if (!c)
        return;
    const double t = m_doc->temps();
    QVector<QVector3D> pts;
    for (const Calque &k : c->calques) {
        if (!k.visible || !k.actifA(t))
            continue;
        if (k.genre == Genre::Camera || k.genre == Genre::Lumiere)
            pts << positionMonde(*c, k, t);
        else if (k.trois_d && k.fichier != QLatin1String("forme3d:sol"))
            pts << boite3D(k);
    }
    if (!cameraActive(*c, t))
        pts << QVector3D(c->largeur / 2.f, c->hauteur / 2.f, -1.38889f * c->largeur);
    pts << QVector3D(0, 0, 0) << QVector3D(c->largeur, c->hauteur, 0);
    QVector3D a = pts.first(), b = a;
    for (const QVector3D &p : std::as_const(pts))
        for (int i = 0; i < 3; ++i) {
            a[i] = std::min(a[i], p[i]);
            b[i] = std::max(b[i], p[i]);
        }
    m_centre3d = (a + b) / 2;
    const QVector3D d = b - a;
    const double f = double(c->hauteur) / c->largeur;
    double haut = 0;
    switch (m_vue3d) {
    case Vue3D::Dessus: haut = std::max(double(d.z()), d.x() * f); break;
    case Vue3D::Gauche: case Vue3D::Droite: haut = std::max(double(d.y()), d.z() * f); break;
    case Vue3D::Libre: haut = d.length() * 0.8; break;
    default: haut = std::max(double(d.y()), d.x() * f); break;
    }
    m_haut3d = std::max(10.0, haut * 1.15);
}

// repère de la caméra de la vue montrée : œil, sens de ses axes, pixels d'écran par unité à cet endroit
double Visionneuse::pixelsParUnite(const QVector3D &p) const
{
    const Composition *v = compVue();
    double zoom = 1;
    const double z = matriceVue(*v, m_doc->temps(), &zoom).map(p).z();
    return z > 1 ? zoom / z * vue().m11() : 0;
}

bool Visionneuse::ecran3D(const QVector3D &p, QPointF *e) const
{
    QPointF q;
    if (!projeter3D(*compVue(), p, m_doc->temps(), &q))
        return false;
    *e = vue().map(q);
    return true;
}

// flèches (déplacer) ou anneaux (outil Rotation) du calque choisi ; le point visé a ses flèches
QVector<Visionneuse::Poignee3D> Visionneuse::poignees3D() const
{
    const Composition *c = m_doc->comp();
    const Calque *k = c ? m_doc->calqueChoisi() : nullptr;
    if (!k || !est3D(*k) || k->verrou || !k->actifA(m_doc->temps()) || m_modePlume || m_modeEpingles || m_modeEnreg || m_joue ||
        (m_outil != Outil::Choisir && m_outil != Outil::Rotation))
        return {};
    const double t = m_doc->temps();
    // dans la vue Caméra, la caméra elle-même n'a pas de poignées : l'image entière bougerait
    if (m_vue3d == Vue3D::Camera && k->genre == Genre::Camera)
        return {};
    QMatrix4x4 parent;
    if (const Calque *pa = c->calque(k->parent))
        parent = matriceMonde(*c, *pa, t);
    const QVector3D ici = k->genre == Genre::Camera || k->genre == Genre::Lumiere ? positionMonde(*c, *k, t) : placeCalque3D(*c, *k, t);
    const QVector3D U[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    QVector<Poignee3D> l;
    if (m_outil == Outil::Rotation) {
        if (k->genre == Genre::Lumiere || (k->genre == Genre::Camera && k->vise))
            return {};
        QMatrix4x4 m = parent;
        l.append({true, false, 2, ici, m.mapVector(U[2]).normalized()});
        m.rotate(float(k->rotation.a1(t)), 0, 0, 1);
        l.append({true, false, 1, ici, m.mapVector(U[1]).normalized()});
        m.rotate(float(k->rotation_y.a1(t)), 0, 1, 0);
        l.append({true, false, 0, ici, m.mapVector(U[0]).normalized()});
        return l;
    }
    for (int i = 0; i < 3; ++i)
        l.append({false, false, i, ici, parent.mapVector(U[i])});
    if ((k->genre == Genre::Lumiere && k->lumiere != GenreLumiere::Ambiante) || (k->genre == Genre::Camera && k->vise)) {
        const auto v = k->cible.a(t);
        for (int i = 0; i < 3; ++i)
            l.append({false, true, i, QVector3D(float(v.value(0)), float(v.value(1)), float(v.value(2))), U[i]});
    }
    return l;
}

// tracé à l'écran : la flèche (deux points) ou l'anneau ; vide si on la voit par le bout
QPolygonF Visionneuse::tracePoignee(const Poignee3D &g) const
{
    const double s = pixelsParUnite(g.origine);
    QPolygonF r;
    if (s <= 0)
        return r;
    const float L = float((g.cible ? 55 : 78) / s);
    if (!g.anneau) {
        QPointF a, b;
        if (!ecran3D(g.origine, &a) || !ecran3D(g.origine + g.axe.normalized() * L, &b) || QLineF(a, b).length() < 12)
            return r;
        return r << a << b;
    }
    const QVector3D u = QVector3D::crossProduct(std::abs(g.axe.y()) < 0.9f ? QVector3D(0, 1, 0) : QVector3D(1, 0, 0), g.axe).normalized(),
                    v = QVector3D::crossProduct(g.axe, u);
    for (int i = 0; i <= 72; ++i) {
        const float a = float(i * M_PI / 36);
        QPointF e;
        if (ecran3D(g.origine + (u * std::cos(a) + v * std::sin(a)) * L, &e))
            r << e;
    }
    return r;
}

int Visionneuse::poigneeSous(QPointF p) const
{
    const auto l = poignees3D();
    double mieux = 8;
    int r = -1;
    for (int i = 0; i < l.size(); ++i) {
        const QPolygonF t = tracePoignee(l[i]);
        for (int j = 0; j + 1 < t.size(); ++j) {
            QPointF a = t[j];
            if (!l[i].anneau && QLineF(p, a).length() < 14)      // le centre reste libre : il déplace dans l'image
                continue;
            if (const double d = distance(p, a, t[j + 1]); d < mieux) {
                mieux = d;
                r = i;
            }
        }
    }
    return r;
}

// angle de la souris autour de l'anneau (degrés) ; faux : anneau vu par la tranche
bool Visionneuse::angleAnneau(const Poignee3D &g, QPointF p, double *angle) const
{
    double zoom = 1;
    const Composition *v = compVue();
    const QMatrix4x4 inv = matriceVue(*v, m_doc->temps(), &zoom).inverted();
    const QPointF q = vue().inverted().map(p);
    const QVector3D oeil = inv.map(QVector3D(0, 0, 0));
    const QVector3D d = inv.mapVector(QVector3D(float((q.x() - v->largeur / 2.0) / zoom), float((q.y() - v->hauteur / 2.0) / zoom), 1)).normalized();
    const float k = QVector3D::dotProduct(d, g.axe);
    if (std::abs(k) < 0.15f)
        return false;
    const QVector3D r = oeil + d * (QVector3D::dotProduct(g.origine - oeil, g.axe) / k) - g.origine;
    const QVector3D u = QVector3D::crossProduct(std::abs(g.axe.y()) < 0.9f ? QVector3D(0, 1, 0) : QVector3D(1, 0, 0), g.axe).normalized(),
                    w = QVector3D::crossProduct(g.axe, u);
    *angle = std::atan2(QVector3D::dotProduct(r, w), QVector3D::dotProduct(r, u)) * 180 / M_PI;
    return true;
}

QString Visionneuse::calqueSous3D(QPointF p) const
{
    const Composition *c = m_doc->comp();
    if (!c)
        return {};
    const double t = m_doc->temps();
    double zoom = 1;
    const QMatrix4x4 mv = matriceVue(*compVue(), t, &zoom);
    QString r;
    double proche = 1e30;
    for (const Calque &k : c->calques) {
        if (!k.visible || k.verrou || !k.actifA(t) || !est3D(k) || k.genre == Genre::Nul)
            continue;
        if (k.genre == Genre::Camera || k.genre == Genre::Lumiere) {
            QPointF e;
            if (ecran3D(positionMonde(*c, k, t), &e) && QLineF(e, p).length() < 13)
                return k.id;
            continue;
        }
        QVector<QPointF> l;
        QVector3D milieu;
        const auto coins = boite3D(k);
        for (const QVector3D &x : coins) {
            QPointF e;
            milieu += x / float(coins.size());
            if (ecran3D(x, &e))
                l << e;
        }
        if (l.size() < 3)
            continue;
        const QPolygonF h = enveloppe(l);
        bool dedans = h.containsPoint(p, Qt::OddEvenFill);
        for (int i = 0; i < h.size() && !dedans; ++i)        // vu par la tranche : à quelques pixels près
            dedans = distance(p, h[i], h[(i + 1) % h.size()]) < 5;
        const double d = k.fichier == QLatin1String("forme3d:sol") ? 1e29 : mv.map(milieu).z();
        if (dedans && d < proche) {
            proche = d;
            r = k.id;
        }
    }
    return r;
}

bool Visionneuse::appui3D(QMouseEvent *e)
{
    const bool travail = m_vue3d != Vue3D::Camera;
    if (!m_doc->comp() || m_consultation)
        return false;
    m_depart = e->position();
    const bool gauche = e->button() == Qt::LeftButton, alt = e->modifiers() & Qt::AltModifier;
    if (gauche && !alt)
        if (const int i = poigneeSous(e->position()); i >= 0) {
            const Calque *k = m_doc->calqueChoisi();
            const double t = m_doc->temps();
            m_poignee = poignees3D()[i];
            m_prise3d = i;
            if (m_poignee.anneau) {
                m_valeurDepart = (m_poignee.axeNumero == 0 ? k->rotation_x : m_poignee.axeNumero == 1 ? k->rotation_y : k->rotation).brut(t);
                m_angleFait = 0;
                if (!angleAnneau(m_poignee, e->position(), &m_angleDepart))
                    m_angleDepart = 1e9;
            } else {
                m_valeurDepart = m_poignee.cible ? k->cible.brut(t) : trois(*k, t);
            }
            return true;
        }
    if (!travail)
        return false;
    m_centreDepart = m_centre3d;
    m_lacetDepart = m_lacet;
    m_tangageDepart = m_tangage;
    const bool tourner = m_vue3d == Vue3D::Libre && (e->button() == Qt::RightButton || (gauche && alt));
    if (tourner) {
        m_prise = Prise::Tourner3D;
        setCursor(Qt::ClosedHandCursor);
        return true;
    }
    if (!gauche || alt || m_outil == Outil::Main) {
        m_prise = Prise::Glisser3D;
        setCursor(Qt::ClosedHandCursor);
        return true;
    }
    const QString id = calqueSous3D(e->position());
    if (id.isEmpty() || e->modifiers() & Qt::ControlModifier || !m_doc->choisis().contains(id))
        m_doc->choisir(id, e->modifiers() & Qt::ControlModifier);
    if (id.isEmpty()) {                      // dans le vide : la vue tourne (libre) ou glisse
        m_prise = m_vue3d == Vue3D::Libre ? Prise::Tourner3D : Prise::Glisser3D;
        return true;
    }
    m_departs.clear();
    for (const Calque &x : m_doc->comp()->calques)
        if (est3D(x) && m_doc->choisis().contains(x.id) && !x.verrou && !m_doc->choisis().contains(x.parent))
            m_departs.append({x.id, trois(x, m_doc->temps())});
    m_prise = Prise::Deplacer3D;
    return true;
}

bool Visionneuse::glisse3D(QMouseEvent *e)
{
    const Composition *c = m_doc->comp();
    if (!c || m_consultation)
        return false;
    const double t = m_doc->temps();
    const QPointF d = e->position() - m_depart;
    auto poser = [&](const QString &id, const QVector<double> &avant, const QVector<double> &v) {
        if (std::abs(v[0] - avant[0]) > 1e-6 || std::abs(v[1] - avant[1]) > 1e-6 || m_bouge3d & 1) {
            m_bouge3d |= 1;
            m_doc->poserPropriete(id, "position", {v[0], v[1]}, "glisser-3d");
        }
        if (std::abs(v[2] - avant[2]) > 1e-6 || m_bouge3d & 2) {
            m_bouge3d |= 2;
            m_doc->poserPropriete(id, "position_z", {v[2]}, "glisser-3d-z");
        }
    };
    if (m_prise3d >= 0) {
        const QString id = m_doc->choisi();
        if (id.isEmpty())
            return true;
        if (m_poignee.anneau) {
            double a = 0, tourne = 0;
            if (m_angleDepart < 1e8 && angleAnneau(m_poignee, e->position(), &a)) {
                m_angleFait += std::remainder(a - m_angleDepart, 360.0);       // plusieurs tours possibles
                m_angleDepart = a;
                tourne = m_angleFait;
            } else if (m_angleDepart >= 1e8) {                                // vu par la tranche : la souris tire le bord avant
                double zoom = 1;
                const QVector3D oeil = matriceVue(*compVue(), t, &zoom).inverted().map(QVector3D(0, 0, 0));
                const QVector3D vers = (oeil - m_poignee.origine).normalized();
                const QVector3D sens = QVector3D::crossProduct(m_poignee.axe, vers).normalized();
                const double s = pixelsParUnite(m_poignee.origine);
                QPointF p0, p1;
                if (s > 0 && ecran3D(m_poignee.origine, &p0) && ecran3D(m_poignee.origine + sens * float(78 / s), &p1))
                    tourne = QPointF::dotProduct(d, p1 - p0) / 78 / 78 * 180 / M_PI;
            } else {
                tourne = m_angleFait;
            }
            double v = m_valeurDepart.value(0) + tourne;
            if (e->modifiers() & Qt::ShiftModifier)          // Maj : par pas de 15°
                v = std::round(v / 15) * 15;
            m_doc->poserPropriete(id, m_poignee.axeNumero == 0 ? "rotation_x" : m_poignee.axeNumero == 1 ? "rotation_y" : "rotation", {v}, "glisser-3d");
            return true;
        }
        const double s = pixelsParUnite(m_poignee.origine), u = s > 0 ? 60 / s / std::max(1e-9f, m_poignee.axe.length()) : 0;
        QPointF a, b;
        if (u <= 0 || !ecran3D(m_poignee.origine, &a) || !ecran3D(m_poignee.origine + m_poignee.axe * float(u), &b))
            return true;
        const QPointF l = b - a;
        QVector<double> v = m_valeurDepart;
        v.resize(3);
        double &x = v[m_poignee.axeNumero];
        x += QPointF::dotProduct(d, l) / std::max(1.0, QPointF::dotProduct(l, l)) * u;
        if (e->modifiers() & Qt::ShiftModifier)              // Maj : par pas de 10 pixels
            x = std::round(x / 10) * 10;
        if (m_poignee.cible)
            m_doc->poserPropriete(id, "cible", v, "glisser-3d");
        else
            poser(id, m_valeurDepart, v);
        return true;
    }
    if (m_prise == Prise::Tourner3D) {
        m_lacet = std::remainder(m_lacetDepart + d.x() * 0.4, 360.0);
        m_tangage = std::clamp(m_tangageDepart - d.y() * 0.4, -90.0, 90.0);
        changer3D();
        return true;
    }
    if (m_prise == Prise::Glisser3D || m_prise == Prise::Deplacer3D) {
        double zoom = 1;
        const QMatrix4x4 inv = matriceVue(*compVue(), t, &zoom).inverted();
        const QVector3D X = inv.mapVector(QVector3D(1, 0, 0)), Y = inv.mapVector(QVector3D(0, 1, 0));
        if (m_prise == Prise::Glisser3D) {
            const double s = std::max(1e-9, pixelsParUnite(m_centre3d));
            m_centre3d = m_centreDepart - (X * float(d.x() / s) + Y * float(d.y() / s));
            changer3D();
            return true;
        }
        for (const auto &[id, avant] : std::as_const(m_departs)) {
            const Composition *cc = m_doc->comp();             // refait à chaque modification
            const Calque *k = cc ? cc->calque(id) : nullptr;
            if (!k)
                continue;
            QMatrix4x4 parent;
            if (const Calque *pa = cc->calque(k->parent))
                parent = matriceMonde(*cc, *pa, t);
            const double s = pixelsParUnite(parent.map(QVector3D(float(avant[0]), float(avant[1]), float(avant[2]))));
            if (s <= 0)
                continue;
            const QVector3D g = parent.inverted().mapVector(X * float(d.x() / s) + Y * float(d.y() / s));
            QVector<double> v = avant;
            for (int i = 0; i < 3; ++i)
                if (std::abs(g[i]) > 1e-3 * g.length())        // vue droite : la profondeur ne bouge pas du tout
                    v[i] += g[i];
            poser(id, avant, v);
        }
        return true;
    }
    if (m_vue3d == Vue3D::Camera) {
        if (m_prise == Prise::Aucune && !(e->buttons() & Qt::LeftButton) && poigneeSous(e->position()) >= 0) {
            setCursor(Qt::PointingHandCursor);
            return true;
        }
        return false;
    }
    setCursor(m_outil == Outil::Main ? Qt::OpenHandCursor : poigneeSous(e->position()) >= 0 ? Qt::PointingHandCursor
              : !calqueSous3D(e->position()).isEmpty() ? Qt::SizeAllCursor : Qt::ArrowCursor);
    return true;
}

bool Visionneuse::relache3D()
{
    const bool a_nous = m_prise3d >= 0 || m_prise == Prise::Tourner3D || m_prise == Prise::Glisser3D || m_prise == Prise::Deplacer3D;
    if (!a_nous)
        return m_vue3d != Vue3D::Camera;
    const bool vueBougee = m_prise == Prise::Tourner3D || m_prise == Prise::Glisser3D;
    m_prise3d = -1;
    m_bouge3d = 0;
    m_prise = Prise::Aucune;
    unsetCursor();
    m_doc->finGeste();
    if (vueBougee)
        m_cache.clear();                     // l'image du geste était plus grossière
    update();
    return true;
}

void Visionneuse::roulette3D(double f, QPointF p)
{
    const double t = m_doc->temps();
    double zoom = 1;
    const QMatrix4x4 inv = matriceVue(*compVue(), t, &zoom).inverted();
    const double s = std::max(1e-9, pixelsParUnite(m_centre3d));
    const QPointF d = p - vue().map(QPointF(compVue()->largeur / 2.0, compVue()->hauteur / 2.0));
    const double avant = m_haut3d;
    m_haut3d = std::clamp(m_haut3d / f, 5.0, 500000.0);
    // le point sous la souris y reste
    const double k = (1 - m_haut3d / avant) / s;
    m_centre3d += inv.mapVector(QVector3D(float(d.x() * k), float(d.y() * k), 0));
    changer3D();
}

void Visionneuse::dessinerPoignees3D(QPainter &p)
{
    const auto l = poignees3D();
    if (l.isEmpty())
        return;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(Qt::NoBrush);
    for (int i = 0; i < l.size(); ++i) {
        const QPolygonF t = tracePoignee(l[i]);
        if (t.size() < 2)
            continue;
        const QColor c = m_prise3d == i ? QColor(255, 235, 120) : AXES[l[i].axeNumero];
        p.setPen(QPen(QColor(0, 0, 0, 120), 5, Qt::SolidLine, Qt::RoundCap));
        p.drawPolyline(t);
        p.setPen(QPen(c, 2.5, Qt::SolidLine, Qt::RoundCap));
        p.drawPolyline(t);
        if (!l[i].anneau) {
            QLineF b(t[1], t[0]);
            b.setLength(11);
            QLineF g = b, h = b;
            g.setAngle(b.angle() + 24);
            h.setAngle(b.angle() - 24);
            p.setBrush(c);
            p.drawPolygon(QPolygonF({t[1], g.p2(), h.p2()}));
            p.setBrush(Qt::NoBrush);
            QLineF n(t[0], t[1]);
            n.setLength(n.length() + 11);
            p.drawText(QRectF(n.p2() - QPointF(8, 8), QSizeF(16, 16)), Qt::AlignCenter, QStringLiteral("XYZ").mid(l[i].axeNumero, 1));
        }
    }
    p.restore();
}

// Vue de travail, par-dessus l'image : cadre de la composition, caméras, lumières, boîte des calques choisis, axes.
void Visionneuse::dessinerVue3D(QPainter &p, const QRectF &cadre)
{
    const Composition *c = m_doc->comp();
    const double t = m_doc->temps();
    const auto &coul = theme::courantes();
    const QColor accent(coul.accent);
    p.save();
    p.setClipRect(cadre);
    p.setRenderHint(QPainter::Antialiasing);
    auto trait = [&](const QVector3D &a, const QVector3D &b) {
        QPointF x, y;
        if (ecran3D(a, &x) && ecran3D(b, &y))
            p.drawLine(x, y);
    };
    const float L = float(c->largeur), H = float(c->hauteur);
    p.setPen(QPen(QColor(255, 255, 255, 90), 1, Qt::DashLine));     // l'image, à la profondeur 0
    const QVector3D im[4] = {{0, 0, 0}, {L, 0, 0}, {L, H, 0}, {0, H, 0}};
    for (int i = 0; i < 4; ++i)
        trait(im[i], im[(i + 1) % 4]);
    // caméras : ce qu'elles voient, jusqu'à la distance où un calque garde sa taille
    auto camera = [&](const QMatrix4x4 &m, double zoom, const QColor &q, const QString &nom) {
        const float z = float(zoom);
        const QVector3D o = m.map(QVector3D(0, 0, 0));
        QVector3D e[4];
        const float sx[4] = {-1, 1, 1, -1}, sy[4] = {-1, -1, 1, 1};
        QColor leger = q;
        leger.setAlpha(110);
        for (int i = 0; i < 4; ++i)
            e[i] = m.map(QVector3D(sx[i] * L / 2, sy[i] * H / 2, z));
        p.setPen(QPen(leger, 1.2));
        for (int i = 0; i < 4; ++i) {
            trait(o, e[i]);
            trait(e[i], e[(i + 1) % 4]);
        }
        p.setPen(QPen(q, 2));
        for (int i = 0; i < 4; ++i)                               // le boîtier
            trait(o, o + (e[i] - o) * 0.07f), trait(o + (e[i] - o) * 0.07f, o + (e[(i + 1) % 4] - o) * 0.07f);
        QPointF s;
        if (ecran3D(o, &s)) {
            p.setBrush(q);
            p.drawEllipse(s, 5, 5);
            p.setBrush(Qt::NoBrush);
            p.drawText(s + QPointF(9, -8), nom);
        }
    };
    const Calque *active = cameraActive(*c, t);
    for (const Calque &k : c->calques)
        if (k.genre == Genre::Camera && k.visible && k.actifA(t)) {
            camera(matriceMonde(*c, k, t), std::max(1.0, k.zoom.a1(t)), m_doc->choisis().contains(k.id) ? accent : QColor(255, 255, 255, &k == active ? 230 : 110), k.nom);
            if (k.vise) {
                const auto v = k.cible.a(t);
                p.setPen(QPen(QColor(255, 255, 255, 150), 1, Qt::DashLine));
                trait(positionMonde(*c, k, t), QVector3D(float(v.value(0)), float(v.value(1)), float(v.value(2))));
            }
        }
    if (!active) {
        QMatrix4x4 m;
        m.translate(L / 2, H / 2, -1.38889f * L);
        camera(m, 1.38889 * L, QColor(255, 255, 255, 110), tr("Vue d'office"));
    }
    for (const Calque &k : c->calques) {
        if (k.genre != Genre::Lumiere || !k.visible || !k.actifA(t))
            continue;
        const QVector3D o = positionMonde(*c, k, t);
        QPointF e, f;
        if (!ecran3D(o, &e))
            continue;
        const QColor q = m_doc->choisis().contains(k.id) ? accent : QColor(255, 236, 160);
        if (k.lumiere != GenreLumiere::Ambiante) {
            const auto v = k.cible.a(t);
            p.setPen(QPen(q, 1, Qt::DashLine));
            if (ecran3D(QVector3D(float(v.value(0)), float(v.value(1)), float(v.value(2))), &f))
                p.drawLine(e, f);
        }
        p.setPen(QPen(q, 2));
        p.setBrush(k.couleur);
        p.drawEllipse(e, 6, 6);
        p.setBrush(Qt::NoBrush);
        for (int i = 0; i < 8; ++i)
            p.drawLine(e + QPointF(std::cos(i * M_PI / 4), std::sin(i * M_PI / 4)) * 9, e + QPointF(std::cos(i * M_PI / 4), std::sin(i * M_PI / 4)) * 13);
    }
    for (const QString &id : m_doc->choisis()) {
        const Calque *k = c->calque(id);
        if (!k || !k->trois_d)
            continue;
        const auto b = boite3D(*k);
        p.setPen(QPen(accent, 1.3));
        if (b.size() == 8)
            for (int i = 0; i < 4; ++i) {
                trait(b[i], b[(i + 1) % 4]);
                trait(b[i + 4], b[(i + 1) % 4 + 4]);
                trait(b[i], b[i + 4]);
            }
        if (k->position.animee() || k->position_z.animee()) {      // chemin parcouru
            double t0 = 1e30, t1 = -1e30;
            for (const Propriete *q : {&k->position, &k->position_z})
                for (const ImageCle &i : q->cles)
                    t0 = std::min(t0, i.temps), t1 = std::max(t1, i.temps);
            p.setPen(QPen(accent, 1, Qt::DashLine));
            const int n = std::clamp(int((t1 - t0) * 15), 2, 200);
            for (int i = 0; i < n; ++i)
                trait(placeCalque3D(*c, *k, t0 + (t1 - t0) * i / n), placeCalque3D(*c, *k, t0 + (t1 - t0) * (i + 1) / n));
        }
    }
    p.restore();
    dessinerPoignees3D(p);
    // nom de la vue, et sens des axes en bas à gauche
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    QString nom;
    for (const auto &[v, n] : vues3D())
        if (v == m_vue3d)
            nom = QCoreApplication::translate("motion", n);
    p.setPen(QColor(255, 255, 255, 200));
    p.drawText(cadre.adjusted(12, 8, -12, -8), Qt::AlignLeft | Qt::AlignTop, tr("Vue de travail : %1").arg(nom));
    double zoom = 1;
    const QMatrix4x4 mv = matriceVue(*compVue(), t, &zoom);
    const QPointF o = cadre.bottomLeft() + QPointF(46, -46);
    for (int i = 0; i < 3; ++i) {
        QVector3D a;
        a[i] = 1;
        const QVector3D d = mv.mapVector(a);
        if (std::hypot(d.x(), d.y()) < 0.2)
            continue;
        p.setPen(QPen(AXES[i], 2));
        p.drawLine(o, o + QPointF(d.x(), d.y()) * 26);
        p.drawText(QRectF(o + QPointF(d.x(), d.y()) * 36 - QPointF(8, 8), QSizeF(16, 16)), Qt::AlignCenter, QStringLiteral("XYZ").mid(i, 1));
    }
    p.restore();
}
