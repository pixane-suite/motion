#include "editeur_courbes.h"

#include "document.h"
#include "theme.h"

#include <QComboBox>
#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

using namespace motion;

namespace {

QString trm(const char *s)
{
    return QCoreApplication::translate("EditeurCourbes", s);
}

const QColor COULEURS[4] = {{240, 106, 42}, {31, 181, 122}, {79, 124, 255}, {167, 139, 250}};

} // namespace

// ================================================================== canevas
CanevasCourbes::CanevasCourbes(Document *doc, QWidget *parent) : QWidget(parent), m_doc(doc)
{
    setMouseTracking(true);
    setFocusPolicy(Qt::ClickFocus);
    setMinimumHeight(fontMetrics().height() * 8);
    m_tire.genre = -1;
    connect(doc, &Document::change, this, qOverload<>(&QWidget::update));
    connect(doc, &Document::tempsChange, this, qOverload<>(&QWidget::update));
    connect(doc, &Document::compositionChange, this, [this] { montrer({}, {}); });
}

void CanevasCourbes::montrer(const QString &idCalque, const QString &idProp)
{
    if (idCalque == m_calque && idProp == m_prop)
        return;
    m_calque = idCalque;
    m_prop = idProp;
    m_choisie = -1;
    m_fige = false;
    update();
}

void CanevasCourbes::setVitesse(bool v)
{
    m_vitesse = v;
    m_fige = false;
    update();
}

void CanevasCourbes::ajuster()
{
    m_fige = false;
    update();
}

const Propriete *CanevasCourbes::propriete() const
{
    const Composition *c = m_doc->comp();
    if (!c || m_calque.isEmpty() || m_prop.isEmpty())
        return nullptr;
    const int i = c->indice(m_calque);
    if (i < 0)
        return nullptr;
    // trouverPropriete demande un calque modifiable : pointeur dans le projet, lu seulement
    return trouverPropriete(const_cast<Calque &>(c->calques[i]), m_prop);
}

QRectF CanevasCourbes::zone() const
{
    const double m = fontMetrics().height();
    return QRectF(m * 3.5, m * 0.6, std::max(10.0, width() - m * 4), std::max(10.0, height() - m * 1.8));
}

double CanevasCourbes::xDe(double t) const
{
    const QRectF z = zone();
    return z.left() + (t - m_t0) / std::max(1e-9, m_t1 - m_t0) * z.width();
}

double CanevasCourbes::tDe(double x) const
{
    const QRectF z = zone();
    return m_t0 + (x - z.left()) / z.width() * (m_t1 - m_t0);
}

double CanevasCourbes::yDe(double v) const
{
    const QRectF z = zone();
    return z.bottom() - (v - m_v0) / std::max(1e-12, m_v1 - m_v0) * z.height();
}

double CanevasCourbes::vDe(double y) const
{
    const QRectF z = zone();
    return m_v0 + (z.bottom() - y) / z.height() * (m_v1 - m_v0);
}

void CanevasCourbes::cadre()
{
    if (m_fige)
        return;
    const Propriete *p = propriete();
    const Composition *c = m_doc->comp();
    m_t0 = 0;
    m_t1 = c ? c->duree : 10;
    if (p && p->cles.size() >= 2) {
        const double a = p->cles.first().temps, b = p->cles.last().temps, marge = std::max(0.1, (b - a) * 0.08);
        m_t0 = a - marge;
        m_t1 = b + marge;
    }
    if (m_vitesse) {
        m_v0 = -0.15;
        m_v1 = 1.15;
        if (p)
            for (const ImageCle &k : p->cles)
                for (const double y : {k.sortie.y(), k.entree.y()}) {
                    m_v0 = std::min(m_v0, y - 0.1);
                    m_v1 = std::max(m_v1, y + 0.1);
                }
        return;
    }
    double lo = 1e300, hi = -1e300;
    if (p) {
        for (int n = 0; n <= 200; ++n)
            for (double v : p->brut(m_t0 + (m_t1 - m_t0) * n / 200)) {
                lo = std::min(lo, v);
                hi = std::max(hi, v);
            }
        for (const Point &pt : points())         // les poignées restent visibles
            if (pt.genre > 0) {
                const ImageCle &k0 = p->cles[pt.cle - (pt.genre == 2 ? 1 : 0)];
                const ImageCle &k1 = p->cles[pt.cle + (pt.genre == 1 ? 1 : 0)];
                const int d = pt.composante;
                const double a = k0.valeur.value(d), b = k1.valeur.value(d);
                const double y = pt.genre == 1 ? k0.sortie.y() : k1.entree.y();
                lo = std::min(lo, a + (b - a) * y);
                hi = std::max(hi, a + (b - a) * y);
            }
    }
    if (lo > hi) {
        lo = 0;
        hi = 1;
    }
    const double marge = std::max(1e-3, (hi - lo) * 0.12);
    m_v0 = lo - marge;
    m_v1 = hi + marge;
}

QVector<CanevasCourbes::Point> CanevasCourbes::points() const
{
    QVector<Point> r;
    const Propriete *p = propriete();
    if (!p)
        return r;
    const int dims = p->cles.isEmpty() ? 0 : int(p->cles.first().valeur.size());
    for (int i = 0; i < p->cles.size(); ++i) {
        const ImageCle &k = p->cles[i];
        if (m_vitesse) {
            r.append({0, i, 0, QPointF(xDe(k.temps), yDe(i == 0 ? 0 : 1))});
        } else {
            for (int d = 0; d < dims; ++d)
                r.append({0, i, d, QPointF(xDe(k.temps), yDe(k.valeur.value(d)))});
        }
        if (i + 1 >= p->cles.size() || k.interp != Interpolation::Courbe)
            continue;
        const ImageCle &k1 = p->cles[i + 1];
        const double dt = k1.temps - k.temps;
        if (m_vitesse) {
            const double base = 0;                   // chaque segment de 0 % à 100 %
            r.append({1, i, 0, QPointF(xDe(k.temps + dt * k.sortie.x()), yDe(base + k.sortie.y()))});
            r.append({2, i + 1, 0, QPointF(xDe(k.temps + dt * k1.entree.x()), yDe(base + k1.entree.y()))});
        } else {
            for (int d = 0; d < dims; ++d) {
                const double a = k.valeur.value(d), b = k1.valeur.value(d);
                if (std::abs(b - a) < 1e-9)
                    continue;                        // valeur qui ne change pas : la forme se règle en « Vitesse »
                r.append({1, i, d, QPointF(xDe(k.temps + dt * k.sortie.x()), yDe(a + (b - a) * k.sortie.y()))});
                r.append({2, i + 1, d, QPointF(xDe(k.temps + dt * k1.entree.x()), yDe(a + (b - a) * k1.entree.y()))});
            }
        }
    }
    return r;
}

void CanevasCourbes::paintEvent(QPaintEvent *)
{
    const theme::Couleurs &co = theme::courantes();
    QPainter p(this);
    p.fillRect(rect(), QColor(co.canevas));
    const Propriete *pr = propriete();
    const QRectF z = zone();
    p.setPen(QColor(co.discret));
    if (!pr || pr->cles.isEmpty()) {
        p.drawText(rect().adjusted(12, 0, -12, 0), Qt::AlignCenter | Qt::TextWordWrap,
                   trm("Choisissez une valeur animée dans la ligne de temps (son nom ou une de ses images clés) pour voir "
                       "et modifier sa courbe."));
        return;
    }
    cadre();
    // grille : temps (secondes) et valeurs
    p.setPen(QPen(QColor(co.bordure), 1));
    const double pasT = [&] {
        const double brut = (m_t1 - m_t0) / std::max(2.0, z.width() / 90);
        for (double s : {0.05, 0.1, 0.25, 0.5, 1.0, 2.0, 5.0, 10.0, 30.0, 60.0})
            if (s >= brut)
                return s;
        return 120.0;
    }();
    for (double t = std::ceil(m_t0 / pasT) * pasT; t <= m_t1; t += pasT) {
        const double x = xDe(t);
        p.setPen(QPen(QColor(co.bordure), 1));
        p.drawLine(QPointF(x, z.top()), QPointF(x, z.bottom()));
        p.setPen(QColor(co.discret));
        p.drawText(QRectF(x - 40, z.bottom() + 2, 80, fontMetrics().height()), Qt::AlignHCenter,
                   QString::number(t, 'g', 4) + QStringLiteral(" s"));
    }
    const double brutV = (m_v1 - m_v0) / std::max(2.0, z.height() / 40);
    const double puis = std::pow(10, std::floor(std::log10(std::max(1e-12, brutV))));
    double pasV = puis;
    for (double m : {1.0, 2.0, 5.0, 10.0})
        if (puis * m >= brutV) {
            pasV = puis * m;
            break;
        }
    for (double v = std::ceil(m_v0 / pasV) * pasV; v <= m_v1; v += pasV) {
        const double y = yDe(v);
        p.setPen(QPen(QColor(co.bordure), 1));
        p.drawLine(QPointF(z.left(), y), QPointF(z.right(), y));
        p.setPen(QColor(co.discret));
        const QString txt = m_vitesse ? QString::number(std::round(v * 100)) + QStringLiteral(" %") : QString::number(v, 'g', 5);
        p.drawText(QRectF(0, y - fontMetrics().height() / 2.0, z.left() - 4, fontMetrics().height()),
                   Qt::AlignRight | Qt::AlignVCenter, txt);
    }
    // tête de lecture
    const double xt = xDe(m_doc->temps());
    p.setPen(QPen(QColor(co.accent), 1.5));
    p.drawLine(QPointF(xt, z.top()), QPointF(xt, z.bottom()));

    p.setRenderHint(QPainter::Antialiasing);
    p.setClipRect(z.adjusted(-8, -8, 8, 8));
    const int dims = int(pr->cles.first().valeur.size());
    if (m_vitesse) {
        // progression de chaque segment, de 0 à 100 %
        for (int i = 0; i + 1 < pr->cles.size(); ++i) {
            const ImageCle &k0 = pr->cles[i], &k1 = pr->cles[i + 1];
            QPainterPath ch;
            for (int n = 0; n <= 80; ++n) {
                const double x = n / 80.0;
                double y = k0.interp == Interpolation::Lineaire ? x : courbe(x, k0.sortie, k1.entree);
                if (k0.interp == Interpolation::Maintien)
                    y = n < 80 ? 0 : 1;
                const QPointF q(xDe(k0.temps + (k1.temps - k0.temps) * x), yDe(y));
                n ? ch.lineTo(q) : ch.moveTo(q);
            }
            p.setPen(QPen(QColor(co.accent), 2));
            p.drawPath(ch);
        }
    } else {
        for (int d = 0; d < dims; ++d) {
            QPainterPath ch;
            const int n = std::max(50, int(z.width() / 2));
            for (int j = 0; j <= n; ++j) {
                const double t = m_t0 + (m_t1 - m_t0) * j / n;
                const QPointF q(xDe(t), yDe(pr->brut(t).value(d)));
                j ? ch.lineTo(q) : ch.moveTo(q);
            }
            p.setPen(QPen(COULEURS[d % 4], 2));
            p.drawPath(ch);
        }
    }
    // poignées puis clés
    const QVector<Point> pts = points();
    for (const Point &pt : pts) {
        if (pt.genre == 0)
            continue;
        const int ic = pt.genre == 1 ? pt.cle : pt.cle;
        const double tk = pr->cles[ic].temps;
        const QPointF ancre(xDe(tk), m_vitesse ? yDe(pt.genre == 1 ? 0 : 1)
                                               : yDe(pr->cles[ic].valeur.value(pt.composante)));
        p.setPen(QPen(QColor(co.discret), 1));
        p.drawLine(ancre, pt.ecran);
        p.setBrush(QColor(co.panneau));
        p.setPen(QPen(m_vitesse ? QColor(co.accent) : COULEURS[pt.composante % 4], 1.5));
        p.drawEllipse(pt.ecran, 4, 4);
    }
    for (const Point &pt : pts) {
        if (pt.genre != 0)
            continue;
        const bool sel = pt.cle == m_choisie;
        p.setBrush(sel ? QColor(co.accent) : QColor(co.texte));
        p.setPen(QPen(QColor(co.panneau), 1));
        const double r = 5;
        QPolygonF l;
        l << pt.ecran + QPointF(0, -r) << pt.ecran + QPointF(r, 0) << pt.ecran + QPointF(0, r) << pt.ecran + QPointF(-r, 0);
        p.drawPolygon(l);
    }
    // légende des composantes
    p.setClipping(false);
    if (!m_vitesse && dims > 1) {
        static const char *noms[4] = {"x", "y", "z", "w"};
        for (int d = 0; d < dims && d < 4; ++d) {
            p.setPen(COULEURS[d]);
            p.drawText(QPointF(z.right() - (dims - d) * fontMetrics().height() * 1.2, z.top() + fontMetrics().ascent()),
                       QString::fromLatin1(noms[d]));
        }
    }
}

void CanevasCourbes::modifierCle(const std::function<void(Propriete &)> &f, const QString &titre)
{
    const QString idc = m_calque, idp = m_prop;
    m_doc->modifier(titre, [&](Projet &pj) {
        Composition *c = pj.composition(pj.active);
        const int i = c ? c->indice(idc) : -1;
        if (i < 0)
            return;
        if (Propriete *p = trouverPropriete(c->calques[i], idp))
            f(*p);
    }, QStringLiteral("courbe"));
}

void CanevasCourbes::mousePressEvent(QMouseEvent *e)
{
    m_tire.genre = -1;
    if (e->button() != Qt::LeftButton)
        return;
    const QPointF pos = e->position();
    double meilleur = 9 * 9;
    // poignées d'abord (elles sont souvent sur la courbe, près des clés)
    for (const Point &pt : points()) {
        const QPointF d = pt.ecran - pos;
        const double d2 = d.x() * d.x() + d.y() * d.y() - (pt.genre ? 4 : 0);
        if (d2 < meilleur) {
            meilleur = d2;
            m_tire = pt;
        }
    }
    if (m_tire.genre >= 0) {
        m_fige = true;
        if (m_tire.genre == 0)
            m_choisie = m_tire.cle;
        update();
        return;
    }
    // ailleurs : déplacer la tête de lecture
    if (zone().contains(pos))
        m_doc->allerA(std::max(0.0, tDe(pos.x())));
}

void CanevasCourbes::mouseMoveEvent(QMouseEvent *e)
{
    if (m_tire.genre < 0) {
        if (e->buttons() & Qt::LeftButton && zone().contains(e->position()))
            m_doc->allerA(std::max(0.0, tDe(e->position().x())));
        return;
    }
    const Propriete *pr = propriete();
    const Composition *c = m_doc->comp();
    if (!pr || !c)
        return;
    const QPointF pos = e->position();
    const Point tp = m_tire;
    const bool vitesse = m_vitesse;
    if (tp.genre == 0) {
        // clé : temps (arrondi à l'image, entre ses voisines) et, en « Valeur », la valeur de la composante
        double t = std::round(tDe(pos.x()) * c->ips) / c->ips;
        const double img = 1.0 / c->ips;
        if (tp.cle > 0)
            t = std::max(t, pr->cles[tp.cle - 1].temps + img);
        if (tp.cle + 1 < pr->cles.size())
            t = std::min(t, pr->cles[tp.cle + 1].temps - img);
        const double v = vDe(pos.y());
        const bool seulTemps = vitesse || (e->modifiers() & Qt::ShiftModifier);
        const bool seulValeur = !vitesse && (e->modifiers() & Qt::ControlModifier);
        modifierCle([&](Propriete &p) {
            if (tp.cle >= p.cles.size())
                return;
            if (!seulValeur)
                p.cles[tp.cle].temps = std::max(0.0, t);
            if (!seulTemps && tp.composante < p.cles[tp.cle].valeur.size())
                p.cles[tp.cle].valeur[tp.composante] = v;
        }, trm("Déplacer une image clé"));
        return;
    }
    // poignée : forme de la courbe entre deux clés (x de 0 à 1, y libre : dépasse pour un rebond)
    const int i0 = tp.genre == 1 ? tp.cle : tp.cle - 1;
    if (i0 < 0 || i0 + 1 >= pr->cles.size())
        return;
    const ImageCle &k0 = pr->cles[i0], &k1 = pr->cles[i0 + 1];
    const double x = std::clamp((tDe(pos.x()) - k0.temps) / std::max(1e-9, k1.temps - k0.temps), 0.0, 1.0);
    double y;
    if (vitesse) {
        y = vDe(pos.y());
    } else {
        const double a = k0.valeur.value(tp.composante), b = k1.valeur.value(tp.composante);
        y = (vDe(pos.y()) - a) / (b - a);
    }
    y = std::clamp(y, -3.0, 4.0);
    modifierCle([&](Propriete &p) {
        if (i0 + 1 >= p.cles.size())
            return;
        p.cles[i0].interp = Interpolation::Courbe;
        if (tp.genre == 1)
            p.cles[i0].sortie = QPointF(x, y);
        else
            p.cles[i0 + 1].entree = QPointF(x, y);
    }, trm("Modifier une courbe"));
}

void CanevasCourbes::mouseReleaseEvent(QMouseEvent *)
{
    if (m_tire.genre >= 0)
        m_doc->finGeste();
    m_tire.genre = -1;
}

void CanevasCourbes::mouseDoubleClickEvent(QMouseEvent *e)
{
    // double-clic sur la zone : une image clé à ce moment (valeur de la courbe)
    const Propriete *pr = propriete();
    const Composition *c = m_doc->comp();
    if (!pr || !c || !zone().contains(e->position()))
        return;
    const double t = std::max(0.0, std::round(tDe(e->position().x()) * c->ips) / c->ips);
    if (pr->cleA(t, 0.5 / c->ips) >= 0)
        return;
    const QVector<double> v = pr->brut(t);
    modifierCle([&](Propriete &p) {
        p.ajouterCle(t, v);
        const int i = p.cleA(t);
        if (i >= 0 && i > 0)
            p.cles[i].interp = p.cles[i - 1].interp;
    }, trm("Ajouter une image clé"));
    m_doc->finGeste();
}

void CanevasCourbes::wheelEvent(QWheelEvent *e)
{
    // roulette : zoom du temps ; Ctrl + roulette : zoom des valeurs (autour de la souris)
    const double f = e->angleDelta().y() > 0 ? 0.8 : 1.25;
    const QPointF pos = e->position();
    m_fige = true;
    if (e->modifiers() & Qt::ControlModifier) {
        const double v = vDe(pos.y());
        m_v0 = v + (m_v0 - v) * f;
        m_v1 = v + (m_v1 - v) * f;
    } else {
        const double t = tDe(pos.x());
        m_t0 = t + (m_t0 - t) * f;
        m_t1 = t + (m_t1 - t) * f;
    }
    update();
}

void CanevasCourbes::contextMenuEvent(QContextMenuEvent *e)
{
    const Propriete *pr = propriete();
    if (!pr)
        return;
    int cle = -1;
    for (const Point &pt : points())
        if (pt.genre == 0 && QLineF(pt.ecran, e->pos()).length() < 9)
            cle = pt.cle;
    QMenu m(this);
    if (cle >= 0) {
        m_choisie = cle;
        update();
        QMenu *mv = m.addMenu(trm("Vitesse vers la clé suivante"));
        const QList<QPair<QString, Vitesse>> vitesses = {
            {trm("Linéaire"), Vitesse::Lineaire},   {trm("Douce (entrée et sortie)"), Vitesse::Douce},
            {trm("Démarrage doux"), Vitesse::Entree}, {trm("Arrivée douce"), Vitesse::Sortie},
            {trm("Rebond"), Vitesse::Rebond},       {trm("Élastique"), Vitesse::Elastique},
            {trm("Maintien (saut)"), Vitesse::Maintien}};
        for (const auto &[nom, v] : vitesses)
            mv->addAction(nom, this, [this, cle, v = v] {
                modifierCle([&](Propriete &p) { appliquerVitesse(p, cle, v); }, trm("Vitesse des images clés"));
                m_doc->finGeste();
                m_fige = false;
                update();
            });
        mv->setEnabled(cle + 1 < pr->cles.size());
        m.addAction(trm("Supprimer l'image clé"), this, [this, cle] {
            modifierCle([&](Propriete &p) {
                if (cle < p.cles.size()) {
                    const QVector<double> v = p.cles[cle].valeur;
                    p.cles.remove(cle);
                    if (p.cles.isEmpty())
                        p.valeur = v;
                }
            }, trm("Supprimer une image clé"));
            m_doc->finGeste();
            m_choisie = -1;
        });
        m.addSeparator();
    }
    m.addAction(trm("Tout voir"), this, [this] { ajuster(); });
    m.exec(e->globalPos());
}

void CanevasCourbes::keyPressEvent(QKeyEvent *e)
{
    const Propriete *pr = propriete();
    if (pr && m_choisie >= 0 && m_choisie < pr->cles.size() &&
        (e->key() == Qt::Key_Delete || e->key() == Qt::Key_Backspace)) {
        const int cle = m_choisie;
        modifierCle([&](Propriete &p) {
            if (cle < p.cles.size()) {
                const QVector<double> v = p.cles[cle].valeur;
                p.cles.remove(cle);
                if (p.cles.isEmpty())
                    p.valeur = v;
            }
        }, trm("Supprimer une image clé"));
        m_doc->finGeste();
        m_choisie = -1;
        return;
    }
    if (e->key() == Qt::Key_F) {
        ajuster();
        return;
    }
    QWidget::keyPressEvent(e);
}

// ================================================================== éditeur
EditeurCourbes::EditeurCourbes(Document *doc, QWidget *parent) : QWidget(parent), m_doc(doc)
{
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(4, 4, 4, 4);
    v->setSpacing(4);
    auto *barre = new QHBoxLayout;
    m_nom = new QLabel;
    m_nom->setObjectName("discret");
    m_mode = new QComboBox;
    m_mode->addItems({trm("Valeur"), trm("Vitesse")});
    m_mode->setToolTip(trm("Valeur : la valeur dans le temps. Vitesse : la progression d'une clé à la suivante "
                           "(accélérer, ralentir, dépasser puis revenir)"));
    auto *tout = new QPushButton(trm("Tout voir"));
    tout->setToolTip(trm("Montre toutes les images clés (touche F) ; roulette : zoom du temps, Ctrl + roulette : zoom "
                         "des valeurs"));
    barre->addWidget(m_nom, 1);
    barre->addWidget(m_mode);
    barre->addWidget(tout);
    v->addLayout(barre);
    m_canevas = new CanevasCourbes(doc, this);
    m_canevas->setToolTip(trm("Tirer une clé : temps et valeur (Maj : le temps seul, Ctrl : la valeur seule). Tirer une "
                              "poignée : forme de la courbe. Double-clic : nouvelle clé. Clic droit : vitesse, supprimer"));
    v->addWidget(m_canevas, 1);
    connect(m_mode, &QComboBox::currentIndexChanged, this, [this](int i) { m_canevas->setVitesse(i == 1); });
    connect(tout, &QPushButton::clicked, m_canevas, &CanevasCourbes::ajuster);
    connect(doc, &Document::selectionChange, this, &EditeurCourbes::suivreSelection);
    connect(doc, &Document::change, this, [this] {
        // nom à jour (calque renommé, propriété disparue)
        montrer(m_canevas->calque(), m_canevas->prop());
    });
    montrer({}, {});
}

void EditeurCourbes::montrer(const QString &idCalque, const QString &idProp)
{
    m_canevas->montrer(idCalque, idProp);
    QString nom;
    if (const Composition *c = m_doc->comp())
        if (const Calque *k = c->calque(idCalque)) {
            Calque copie = *k;
            for (const ValeurNommee &v : valeursNommees(copie))
                if (v.chemin == idProp)
                    nom = k->nom + QStringLiteral(" · ") + v.nom;
        }
    m_nom->setText(nom);
}

void EditeurCourbes::suivreSelection()
{
    // image clé choisie dans la ligne de temps : sa propriété ; sinon, le calque choisi garde sa propriété montrée,
    // ou montre sa première valeur animée
    if (!m_doc->clesChoisies.isEmpty()) {
        montrer(m_doc->clesChoisies.first().calque, m_doc->clesChoisies.first().prop);
        return;
    }
    const QString id = m_doc->choisi();
    if (id == m_canevas->calque())
        return;
    const Composition *c = m_doc->comp();
    const Calque *k = c ? c->calque(id) : nullptr;
    if (!k) {
        montrer({}, {});
        return;
    }
    Calque copie = *k;
    for (const ValeurNommee &v : valeursNommees(copie))
        if (v.propriete->animee()) {
            montrer(id, v.chemin);
            return;
        }
    montrer({}, {});
}
