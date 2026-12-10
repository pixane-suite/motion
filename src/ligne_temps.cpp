#include "ligne_temps.h"

#include "cles.h"
#include "document.h"
#include "effets.h"
#include "media.h"
#include "theme.h"

#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QFontMetrics>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QTimer>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

using namespace motion;

static QString nomParamEffet(const Effet &e, const QString &id)
{
    const DescriptionEffet *d = descriptionEffet(e.type);
    if (!d)
        return e.type + QStringLiteral(" · ") + id;
    QString nom = QCoreApplication::translate("motion", d->nom) + QStringLiteral(" · ");
    for (const DescriptionParam &p : d->params)
        if (p.id == id)
            return nom + QCoreApplication::translate("motion", p.nom);
    return nom + id;
}

LigneTemps::LigneTemps(Document *doc, QWidget *parent) : QAbstractScrollArea(parent), m_doc(doc)
{
    viewport()->setMouseTracking(true);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    setFocusPolicy(Qt::ClickFocus);
    auto refaire = [this] { construire(); viewport()->update(); };
    connect(doc, &Document::change, this, refaire);
    connect(doc, &Document::selectionChange, this, refaire);
    connect(doc, &Document::compositionChange, this, [this] { m_debutVue = 0; toutVoir(); });
    connect(doc, &Document::tempsChange, this, [this](double t) {
        // la tête de lecture reste visible pendant la lecture
        const double x = xDe(t);
        const int droite = viewport()->width() - 20;
        if (x > droite || x < largeurNoms()) {
            m_debutVue = std::max(0.0, t - (droite - largeurNoms()) * 0.1 / m_pxSeconde);
            horizontalScrollBar()->setValue(int(m_debutVue * 100));
        }
        viewport()->update();
    });
    connect(horizontalScrollBar(), &QScrollBar::valueChanged, this, [this](int v) {
        m_debutVue = v / 100.0;
        viewport()->update();
    });
    connect(verticalScrollBar(), &QScrollBar::valueChanged, viewport(), qOverload<>(&QWidget::update));
    construire();
}

int LigneTemps::hauteurLigne() const
{
    return QFontMetrics(font()).height() + 10;
}

int LigneTemps::largeurNoms() const
{
    return QFontMetrics(font()).horizontalAdvance(QLatin1Char('M')) * 22 + 70;
}

int LigneTemps::hauteurRegle() const
{
    return QFontMetrics(font()).height() + 12;
}

// Forme d'onde du son d'un calque dans sa barre : crêtes (par centième de seconde) prises dans la partie de la source
// sous chaque pixel, volume du calque compris (animé ou non). Son pas encore décodé : redessiné un peu plus tard.
void LigneTemps::dessinerOnde(QPainter &p, const motion::Calque &k, const QRectF &barre, int ln, int W, QColor couleur)
{
    const auto cretes = motion::cretesSon(k.fichier);
    if (!cretes || cretes->isEmpty()) {
        if (!motion::sonPret(k.fichier) && !m_attenteOndes) {
            m_attenteOndes = true;
            motion::prechaufferSon(k.fichier);
            QTimer::singleShot(400, this, [this] {
                m_attenteOndes = false;
                viewport()->update();
            });
        }
        return;
    }
    couleur.setAlpha(k.son ? 150 : 60);
    p.setPen(couleur);
    const double milieu = barre.center().y(), demi = barre.height() / 2 - 1;
    const int x0 = std::max<int>(ln, int(std::floor(barre.left()))), x1 = std::min<int>(W, int(std::ceil(barre.right())));
    const qsizetype n = cretes->size();
    for (int x = x0; x < x1; ++x) {
        const double t = tDe(x), t2 = tDe(x + 1);
        double sa = k.tempsSource(t) * 100, sb = k.tempsSource(t2) * 100;   // vitesse, inversé, remappage
        if (sb < sa)
            std::swap(sa, sb);
        const qsizetype i0 = std::max<qsizetype>(0, qsizetype(std::floor(sa)));
        const qsizetype i1 = std::min<qsizetype>(n, std::max(i0 + 1, qsizetype(std::ceil(sb))));
        if (i0 >= n)
            continue;
        float crete = 0;
        for (qsizetype i = i0; i < i1; ++i)
            crete = std::max(crete, (*cretes)[i]);
        const double db = k.volume.a1(t);
        const double h = std::min(demi, crete * (db <= -60 ? 0 : std::pow(10.0, db / 20.0)) * demi);
        if (h >= 0.5)
            p.drawLine(QPointF(x + 0.5, milieu - h), QPointF(x + 0.5, milieu + h));
    }
}

double LigneTemps::xDe(double t) const
{
    return largeurNoms() + (t - m_debutVue) * m_pxSeconde;
}

double LigneTemps::tDe(double x) const
{
    return m_debutVue + (x - largeurNoms()) / m_pxSeconde;
}

// glisser les clés choisies ; avec Alt : les étirer ou les resserrer depuis la première
void LigneTemps::commencerGlisserCles(bool etirer)
{
    m_geste = Geste::Cles;
    m_ecart = 0;
    double a = 0, b = 0;
    if (etirer && m_doc->comp() && bornesCles(*m_doc->comp(), m_doc->clesChoisies, a, b) && b - a > 1e-6) {
        m_geste = Geste::Etirer;
        m_pivot = a;
        m_etendue = m_etendueDepart = b - a;
    }
    viewport()->update();
}

void LigneTemps::setSeulementAnimees(bool oui)
{
    m_seulementAnimees = oui;
    construire();
    viewport()->update();
}

void LigneTemps::construire()
{
    m_lignes.clear();
    const Composition *c = m_doc->comp();
    if (c) {
        for (const Calque &k : c->calques) {
            m_lignes.append({k.id, {}, k.nom, 0});
            if (!k.ouvert && !m_seulementAnimees)
                continue;
            if (m_seulementAnimees) {                 // feuille d'exposition : seulement ce qui bouge, calques fermés compris
                Calque copie = k;
                for (const ValeurNommee &v : valeursNommees(copie))
                    if (v.propriete && v.propriete->animee())
                        m_lignes.append({k.id, v.chemin, v.nom, 1});
                continue;
            }
            for (const Propriete *p : k.proprietes())
                m_lignes.append({k.id, p->id, nomPropriete(p->id), 1});
            for (int i = 0; i < k.masques.size(); ++i)
                for (const QString &q : {QStringLiteral("chemin"), QStringLiteral("contour"), QStringLiteral("opacite"), QStringLiteral("expansion")})
                    m_lignes.append({k.id, QStringLiteral("masque%1/%2").arg(i).arg(q),
                                     k.masques[i].nom + QStringLiteral(" · ") +
                                         (q == "chemin" ? tr("Tracé") : q == "contour" ? tr("Adoucir") : q == "opacite" ? tr("Opacité") : tr("Agrandir")),
                                     1});
            for (int i = 0; i < k.animations_texte.size(); ++i)
                for (const Propriete *p : k.animations_texte[i].proprietes())
                    m_lignes.append({k.id, QStringLiteral("anim%1/%2").arg(i).arg(p->id),
                                     k.animations_texte[i].nom + QStringLiteral(" · ") + nomParamTexte(p->id), 1});
            for (int i = 0; i < k.effets.size(); ++i)
                for (const Propriete &p : k.effets[i].params)
                    m_lignes.append({k.id, QStringLiteral("effet%1/%2").arg(i).arg(p.id), nomParamEffet(k.effets[i], p.id), 1});
        }
    }
    verticalScrollBar()->setRange(0, std::max(0, int(m_lignes.size() * hauteurLigne() - viewport()->height() +
                                                     hauteurRegle() + hauteurLigne())));
    verticalScrollBar()->setPageStep(viewport()->height());
    const double duree = c ? c->duree : 10;
    horizontalScrollBar()->setRange(0, std::max(0, int((duree - (viewport()->width() - largeurNoms()) / m_pxSeconde) * 100) + 100));
    horizontalScrollBar()->setPageStep(int((viewport()->width() - largeurNoms()) / m_pxSeconde * 100));
}

void LigneTemps::toutVoir()
{
    const Composition *c = m_doc->comp();
    if (!c)
        return;
    m_pxSeconde = std::max(4.0, (viewport()->width() - largeurNoms() - 30) / std::max(0.1, c->duree));
    m_debutVue = 0;
    construire();
    viewport()->update();
}

void LigneTemps::zoomer(double f)
{
    const double t = m_doc->temps();
    const double xt = xDe(t);
    m_pxSeconde = std::clamp(m_pxSeconde * f, 2.0, 4000.0);
    m_debutVue = std::max(0.0, t - (xt - largeurNoms()) / m_pxSeconde);
    construire();
    horizontalScrollBar()->setValue(int(m_debutVue * 100));
    viewport()->update();
}

int LigneTemps::ligneA(int y) const
{
    const int i = (y - hauteurRegle() + verticalScrollBar()->value()) / hauteurLigne();
    return (y >= hauteurRegle() && i >= 0 && i < m_lignes.size()) ? i : -1;
}

QVector<QPair<int, int>> LigneTemps::clesA(QPointF p) const
{
    QVector<QPair<int, int>> r;
    const Composition *c = m_doc->comp();
    const int i = ligneA(int(p.y()));
    if (!c || i < 0 || m_lignes[i].prop.isEmpty())
        return r;
    const Calque *k = c->calque(m_lignes[i].calque);
    if (!k)
        return r;
    Calque copie = *k;
    const Propriete *pr = trouverPropriete(copie, m_lignes[i].prop);
    if (!pr)
        return r;
    for (int j = 0; j < pr->cles.size(); ++j)
        if (std::abs(xDe(pr->cles[j].temps) - p.x()) <= 6)
            r.append({i, j});
    return r;
}

void LigneTemps::paintEvent(QPaintEvent *)
{
    const auto &co = theme::courantes();
    QPainter p(viewport());
    const int W = viewport()->width(), H = viewport()->height();
    const int hl = hauteurLigne(), hr = hauteurRegle(), ln = largeurNoms();
    p.fillRect(viewport()->rect(), QColor(co.fond));
    const Composition *c = m_doc->comp();
    if (!c)
        return;
    const QColor accent(co.accent), texte(co.texte), discret(co.discret), bordure(co.bordure);
    const int dy = verticalScrollBar()->value();
    const double t = m_doc->temps();

    // fond hors durée
    p.fillRect(QRectF(xDe(c->duree), hr, W, H), QColor(co.canevas));

    // lignes
    p.setClipRect(0, hr, W, H - hr);
    for (int i = 0; i < m_lignes.size(); ++i) {
        const int y = hr + i * hl - dy;
        if (y + hl < hr || y > H)
            continue;
        const Ligne &l = m_lignes[i];
        const Calque *k = c->calque(l.calque);
        if (!k)
            continue;
        const bool choisi = m_doc->choisis().contains(k->id);
        if (choisi && l.prop.isEmpty())
            p.fillRect(QRect(0, y, W, hl), QColor(co.accentDoux));
        p.setPen(bordure);
        p.drawLine(0, y + hl - 1, W, y + hl - 1);
        const QRect zoneNom(0, y, ln, hl);
        p.fillRect(zoneNom, choisi && l.prop.isEmpty() ? QColor(co.accentDoux) : QColor(co.panneau));
        if (l.prop.isEmpty()) {
            // étiquette, œil, solo, cadenas, flèche, nom
            p.fillRect(QRect(0, y, 4, hl), k->etiquette);
            const int cx = 8;
            p.setPen(k->visible ? texte : discret);
            p.drawText(QRect(cx, y, 18, hl), Qt::AlignCenter, k->visible ? QStringLiteral("◉") : QStringLiteral("○"));
            p.setPen(k->solo ? accent : discret);
            p.drawText(QRect(cx + 20, y, 18, hl), Qt::AlignCenter, QStringLiteral("S"));
            p.setPen(k->verrou ? accent : discret);
            p.drawText(QRect(cx + 40, y, 18, hl), Qt::AlignCenter, k->verrou ? QStringLiteral("🔒") : QStringLiteral("·"));
            p.setPen(texte);
            p.drawText(QRect(cx + 60, y, 14, hl), Qt::AlignCenter, k->ouvert ? QStringLiteral("▾") : QStringLiteral("▸"));
            QString nom = l.nom;
            if (!k->parent.isEmpty())
                if (const Calque *pa = c->calque(k->parent))
                    nom += QStringLiteral("  ↳ ") + pa->nom;
            p.drawText(QRect(cx + 78, y, ln - cx - 82, hl), Qt::AlignVCenter | Qt::AlignLeft,
                       p.fontMetrics().elidedText(nom, Qt::ElideRight, ln - cx - 86));
            // barre de durée
            const QRectF barre(xDe(k->entree), y + 3, (k->sortie - k->entree) * m_pxSeconde, hl - 7);
            QColor fondBarre = k->etiquette;
            fondBarre.setAlpha(choisi ? 200 : 120);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(Qt::NoPen);
            p.setBrush(fondBarre);
            p.drawRoundedRect(barre.intersected(QRectF(ln, y, W, hl)), 3, 3);
            p.setBrush(Qt::NoBrush);
            p.setRenderHint(QPainter::Antialiasing, false);
            if (k->genre == Genre::Son || k->genre == Genre::Video)
                dessinerOnde(p, *k, barre, ln, W, texte);
            if (k->genre == Genre::Dessin) {             // un trait par dessin
                p.setPen(QPen(QColor(255, 255, 255, 190), 1.5));
                for (const ImageDessin &dd : k->dessins)
                    if (const double x = xDe(k->debut + dd.temps); x >= ln && x <= W)
                        p.drawLine(QPointF(x, y + 5), QPointF(x, y + hl - 6));
            }
            // résumé des images clés du calque
            if (!k->ouvert || m_seulementAnimees) {
                // résumé : un petit losange par temps où le calque a des clés (cliquer : les choisir toutes)
                p.setRenderHint(QPainter::Antialiasing);
                for (const double tc : tempsDesCles(*c, {k->id})) {
                    const double x = xDe(tc);
                    if (x < ln || x > W)
                        continue;
                    bool sel = false;
                    for (const auto &cc : m_doc->clesChoisies)
                        sel |= cc.calque == k->id;
                    sel = sel && [&] {
                        for (const RefCle &rc : clesAuTemps(*k, tc, 1e-6)) {
                            bool trouve = false;
                            for (const auto &cc : m_doc->clesChoisies)
                                trouve |= cc.calque == rc.calque && cc.prop == rc.prop && cc.indice == rc.indice;
                            if (!trouve)
                                return false;
                        }
                        return true;
                    }();
                    const double cy = y + hl / 2.0, r = 4.5;
                    QPolygonF l;
                    l << QPointF(x, cy - r) << QPointF(x + r, cy) << QPointF(x, cy + r) << QPointF(x - r, cy);
                    p.setPen(QPen(QColor(0, 0, 0, 120), 1));
                    p.setBrush(sel ? accent : QColor(co.texte));
                    p.drawPolygon(l);
                }
                p.setBrush(Qt::NoBrush);
                p.setRenderHint(QPainter::Antialiasing, false);
            }
        } else {
            Calque copie = *k;
            const Propriete *pr = trouverPropriete(copie, l.prop);
            p.setPen(pr && pr->animee() ? accent : discret);
            p.drawText(QRect(18, y, 18, hl), Qt::AlignCenter, QStringLiteral("⏱"));
            p.setPen(texte);
            p.drawText(QRect(40, y, ln - 44, hl), Qt::AlignVCenter | Qt::AlignLeft,
                       p.fontMetrics().elidedText(l.nom, Qt::ElideRight, ln - 48));
            if (pr) {
                p.setRenderHint(QPainter::Antialiasing);
                // courbe de la valeur (1re dimension), discrète, entre les clés
                for (int j = 0; j < pr->cles.size(); ++j) {
                    const ImageCle &cle = pr->cles[j];
                    const double x = xDe(cle.temps);
                    if (x < ln - 8 || x > W + 8)
                        continue;
                    bool sel = false;
                    for (const auto &cc : m_doc->clesChoisies)
                        sel |= cc.calque == k->id && cc.prop == l.prop && cc.indice == j;
                    QPolygonF losange;
                    const double cy = y + hl / 2.0, r = 6;
                    if (cle.interp == Interpolation::Maintien)
                        losange << QPointF(x - r, cy - r) << QPointF(x + r, cy - r) << QPointF(x + r, cy + r)
                                << QPointF(x - r, cy + r);
                    else
                        losange << QPointF(x, cy - r) << QPointF(x + r, cy) << QPointF(x, cy + r) << QPointF(x - r, cy);
                    p.setPen(QPen(sel ? accent : texte, 1.4));
                    p.setBrush(sel ? accent : (cle.interp == Interpolation::Courbe ? QColor(co.pastille) : QColor(co.panneau)));
                    if (cle.interp == Interpolation::Courbe) {
                        p.drawEllipse(QPointF(x, cy), r - 1, r - 1);
                    } else {
                        p.drawPolygon(losange);
                    }
                }
                p.setBrush(Qt::NoBrush);
                p.setRenderHint(QPainter::Antialiasing, false);
            }
        }
    }
    // cible du changement d'ordre
    if (m_geste == Geste::Ordre && m_ordreCible >= 0) {
        p.setPen(QPen(accent, 2));
        int y = hr - dy;
        int n = 0;
        for (int i = 0; i < m_lignes.size(); ++i) {
            if (m_lignes[i].prop.isEmpty()) {
                if (n == m_ordreCible)
                    break;
                ++n;
            }
            y += hl;
        }
        p.drawLine(0, y, W, y);
    }
    if (m_geste == Geste::Rectangle) {
        p.setPen(QPen(accent, 1, Qt::DashLine));
        p.drawRect(m_rectangle);
    }
    p.setClipping(false);

    // règle
    p.fillRect(QRect(0, 0, W, hr), QColor(co.panneau));
    p.setPen(bordure);
    p.drawLine(0, hr - 1, W, hr - 1);
    p.drawLine(ln - 1, 0, ln - 1, H);
    // pas des graduations : au moins 70 px entre deux nombres
    const double pas[] = {1.0 / c->ips, 2.0 / c->ips, 5.0 / c->ips, 10.0 / c->ips, 0.5, 1, 2, 5, 10, 15, 30, 60, 120, 300};
    double g = 300;
    for (double s : pas)
        if (s * m_pxSeconde >= 70) {
            g = s;
            break;
        }
    p.setPen(discret);
    const double t0 = std::floor(m_debutVue / g) * g;
    for (double s = t0; xDe(s) < W; s += g) {
        const double x = xDe(s);
        if (x < ln)
            continue;
        p.drawLine(QPointF(x, hr - 6), QPointF(x, hr - 1));
        const int min = int(s / 60), sec = int(std::fmod(s, 60));
        const int img = int(std::round((s - std::floor(s)) * c->ips));
        const QString txt = g < 1 ? QStringLiteral("%1:%2.%3").arg(min).arg(sec, 2, 10, QLatin1Char('0')).arg(img, 2, 10, QLatin1Char('0'))
                                  : QStringLiteral("%1:%2").arg(min).arg(sec, 2, 10, QLatin1Char('0'));
        p.drawText(QPointF(x + 3, hr - 8), txt);
    }
    // temps de la musique (Composition > Trouver le rythme) : petits traits sur la règle
    if (!c->temps_rythme.isEmpty()) {
        QColor ct(accent);
        ct.setAlpha(170);
        p.setPen(QPen(ct, 1.5));
        for (int i = 0; i < c->temps_rythme.size(); ++i) {
            const double x = xDe(c->temps_rythme[i]);
            if (x < ln || x > W)
                continue;
            p.drawLine(QPointF(x, 0), QPointF(x, i % 4 == 0 ? 7 : 4));
        }
    }
    // tête de lecture
    const double xt = xDe(t);
    if (xt >= ln) {
        p.setPen(QPen(accent, 1.5));
        p.drawLine(QPointF(xt, 0), QPointF(xt, H));
        p.setBrush(accent);
        p.setPen(Qt::NoPen);
        p.drawPolygon(QPolygonF{QPointF(xt - 6, 0), QPointF(xt + 6, 0), QPointF(xt + 6, hr - 10), QPointF(xt, hr - 4),
                                QPointF(xt - 6, hr - 10)});
    }
}

void LigneTemps::mousePressEvent(QMouseEvent *e)
{
    const QPointF pos = e->position();
    m_depart = pos;
    const Composition *c = m_doc->comp();
    if (!c || e->button() != Qt::LeftButton)
        return;
    const int ln = largeurNoms();
    if (pos.y() < hauteurRegle()) {
        if (pos.x() >= ln) {
            m_geste = Geste::Temps;
            m_doc->allerA(tDe(pos.x()));
        }
        return;
    }
    const int i = ligneA(int(pos.y()));
    if (i < 0) {
        m_doc->choisir({});
        return;
    }
    const Ligne l = m_lignes[i];
    const Calque *k = c->calque(l.calque);
    if (!k)
        return;
    const bool ctrl = e->modifiers() & Qt::ControlModifier;
    if (pos.x() < ln) {
        if (l.prop.isEmpty()) {
            const int x = int(pos.x());
            const QString id = k->id;
            if (x >= 8 && x < 28) {
                m_doc->modifier(tr("Afficher / cacher le calque"), [&](Projet &p) {
                    Calque &q = p.composition(p.active)->calques[p.composition(p.active)->indice(id)];
                    q.visible = !q.visible;
                });
            } else if (x >= 28 && x < 48) {
                m_doc->modifier(tr("Solo"), [&](Projet &p) {
                    Calque &q = p.composition(p.active)->calques[p.composition(p.active)->indice(id)];
                    q.solo = !q.solo;
                });
            } else if (x >= 48 && x < 68) {
                m_doc->modifier(tr("Verrouiller le calque"), [&](Projet &p) {
                    Calque &q = p.composition(p.active)->calques[p.composition(p.active)->indice(id)];
                    q.verrou = !q.verrou;
                });
            } else if (x >= 68 && x < 86) {
                // déplier : pas une modification du projet à annuler, mais gardé dans le fichier
                Composition *cc = m_doc->comp();
                cc->calques[cc->indice(id)].ouvert = !cc->calques[cc->indice(id)].ouvert;
                construire();
                viewport()->update();
            } else {
                m_doc->choisir(id, ctrl);
                m_geste = Geste::Ordre;
                m_calqueGeste = id;
                m_ordreCible = -1;
            }
        } else {
            m_doc->choisir(k->id);
            if (pos.x() >= 18 && pos.x() < 36)
                m_doc->basculerAnimation(k->id, l.prop);
            emit proprieteChoisie(k->id, l.prop);
        }
        return;
    }
    // zone du temps
    if (!l.prop.isEmpty()) {
        const auto cles = clesA(pos);
        if (!cles.isEmpty()) {
            const int j = cles.first().second;
            bool deja = false;
            for (const auto &cc : m_doc->clesChoisies)
                deja |= cc.calque == k->id && cc.prop == l.prop && cc.indice == j;
            if (!ctrl && !deja)
                m_doc->clesChoisies.clear();
            if (!deja)
                m_doc->clesChoisies.append({k->id, l.prop, j});
            emit proprieteChoisie(k->id, l.prop);
            commencerGlisserCles(e->modifiers() & Qt::AltModifier);
            return;
        }
        if (!ctrl)
            m_doc->clesChoisies.clear();
        m_geste = Geste::Rectangle;
        m_rectangle = QRectF(pos, pos);
        viewport()->update();
        return;
    }
    // losange du résumé (calque fermé) : toutes les clés du calque à ce temps
    if (!k->ouvert || m_seulementAnimees)
        for (const double tc : tempsDesCles(*c, {k->id}))
            if (std::abs(xDe(tc) - pos.x()) <= 5) {
                if (!ctrl)
                    m_doc->clesChoisies.clear();
                for (const RefCle &rc : clesAuTemps(*k, tc, 1e-6)) {
                    bool deja = false;
                    for (const auto &cc : m_doc->clesChoisies)
                        deja |= cc.calque == rc.calque && cc.prop == rc.prop && cc.indice == rc.indice;
                    if (!deja)
                        m_doc->clesChoisies.append(rc);
                }
                m_doc->choisir(k->id, ctrl);
                commencerGlisserCles(e->modifiers() & Qt::AltModifier);
                return;
            }
    // barre du calque
    const double x0 = xDe(k->entree), x1 = xDe(k->sortie);
    if (pos.x() >= x0 - 5 && pos.x() <= x1 + 5 && !k->verrou) {
        m_doc->choisir(k->id, ctrl);
        m_calqueGeste = k->id;
        m_geste = std::abs(pos.x() - x0) <= 5 ? Geste::BordDebut : std::abs(pos.x() - x1) <= 5 ? Geste::BordFin
                                                                                              : Geste::Barre;
        m_ecart = 0;
    } else {
        m_doc->choisir(k->id, ctrl);
    }
}

void LigneTemps::mouseMoveEvent(QMouseEvent *e)
{
    const QPointF pos = e->position();
    const Composition *c = m_doc->comp();
    if (!c)
        return;
    if (m_geste == Geste::Aucun) {
        const int i = ligneA(int(pos.y()));
        Qt::CursorShape forme = Qt::ArrowCursor;
        if (i >= 0 && m_lignes[i].prop.isEmpty() && pos.x() > largeurNoms())
            if (const Calque *k = c->calque(m_lignes[i].calque)) {
                if (std::abs(pos.x() - xDe(k->entree)) <= 5 || std::abs(pos.x() - xDe(k->sortie)) <= 5)
                    forme = Qt::SizeHorCursor;
            }
        viewport()->setCursor(forme);
        return;
    }
    const double dt = (pos.x() - m_depart.x()) / m_pxSeconde;
    // aimant : sur les images entières
    auto image = [&](double t) { return c->image(t) / c->ips; };
    if (m_geste == Geste::Temps) {
        m_doc->allerA(tDe(pos.x()));
    } else if (m_geste == Geste::Barre || m_geste == Geste::BordDebut || m_geste == Geste::BordFin) {
        const double d = image(dt) - image(m_ecart);
        if (std::abs(d) < 1e-9)
            return;
        m_ecart = image(dt);
        const QString id = m_calqueGeste;
        const Geste g = m_geste;
        m_doc->modifier(g == Geste::Barre ? tr("Déplacer dans le temps") : tr("Rogner le calque"), [&](Projet &p) {
            Composition *cc = p.composition(p.active);
            const int i = cc->indice(id);
            if (i < 0)
                return;
            Calque &k = cc->calques[i];
            if (g == Geste::Barre) {
                k.entree += d;
                k.sortie += d;
                k.debut += d;
                for (Propriete *pr : k.toutesProprietes()) {
                    for (ImageCle &cle : pr->cles)
                        cle.temps += d;
                    for (Modulateur &m : pr->modulateurs) {
                        m.debut += d;
                        if (m.fin >= 0)
                            m.fin += d;
                    }
                }
            } else if (g == Geste::BordDebut) {
                k.entree = std::min(k.entree + d, k.sortie - 1 / cc->ips);
            } else {
                k.sortie = std::max(k.sortie + d, k.entree + 1 / cc->ips);
            }
        }, QStringLiteral("barre"));
    } else if (m_geste == Geste::Cles) {
        const double d = image(dt) - image(m_ecart);
        if (std::abs(d) < 1e-9)
            return;
        m_ecart = image(dt);
        auto choisies = m_doc->clesChoisies;
        m_doc->modifier(tr("Déplacer des images clés"), [&](Projet &p) {
            Composition *cc = p.composition(p.active);
            // déplacer, puis trier chaque propriété touchée ; les clés choisies sont retrouvées par leur temps
            QVector<double> nouveaux;
            for (auto &ch : choisies) {
                const int i = cc->indice(ch.calque);
                Propriete *pr = i < 0 ? nullptr : trouverPropriete(cc->calques[i], ch.prop);
                if (pr && ch.indice >= 0 && ch.indice < pr->cles.size()) {
                    pr->cles[ch.indice].temps = std::max(0.0, pr->cles[ch.indice].temps + d);
                    nouveaux.append(pr->cles[ch.indice].temps);
                } else {
                    nouveaux.append(-1);
                }
            }
            for (int n = 0; n < choisies.size(); ++n) {
                const int i = cc->indice(choisies[n].calque);
                Propriete *pr = i < 0 ? nullptr : trouverPropriete(cc->calques[i], choisies[n].prop);
                if (pr) {
                    pr->trier();
                    choisies[n].indice = pr->cleA(nouveaux[n]);
                }
            }
        }, QStringLiteral("cles"));
        m_doc->clesChoisies = choisies;
        viewport()->update();
    } else if (m_geste == Geste::Etirer) {
        const double voulue = std::max(1.0 / c->ips, image(m_etendueDepart + dt));
        if (std::abs(voulue - m_etendue) < 1e-9)
            return;
        const double f = voulue / m_etendue;
        m_etendue = voulue;
        auto choisies = m_doc->clesChoisies;
        const double pivot = m_pivot;
        m_doc->modifier(tr("Étirer des images clés"), [&](Projet &p) {
            choisies = etirerCles(*p.composition(p.active), choisies, pivot, f);
        }, QStringLiteral("etirer"));
        m_doc->clesChoisies = choisies;
        viewport()->update();
    } else if (m_geste == Geste::Ordre) {
        if (std::abs(pos.y() - m_depart.y()) < 4)
            return;
        // position d'insertion parmi les calques
        const int i = ligneA(int(pos.y() + hauteurLigne() / 2));
        int n = 0;
        for (int j = 0; j < (i < 0 ? m_lignes.size() : i); ++j)
            if (m_lignes[j].prop.isEmpty())
                ++n;
        m_ordreCible = n;
        viewport()->update();
    } else if (m_geste == Geste::Rectangle) {
        m_rectangle = QRectF(m_depart, pos).normalized();
        viewport()->update();
    }
}

void LigneTemps::mouseReleaseEvent(QMouseEvent *)
{
    const Composition *c = m_doc->comp();
    if (m_geste == Geste::Ordre && m_ordreCible >= 0 && c) {
        const QString id = m_calqueGeste;
        const int cible = m_ordreCible;
        const int depart = c->indice(id);
        if (depart >= 0 && cible != depart && cible != depart + 1)
            m_doc->modifier(tr("Changer l'ordre des calques"), [&](Projet &p) {
                Composition *cc = p.composition(p.active);
                Calque k = cc->calques.takeAt(depart);
                cc->calques.insert(cible > depart ? cible - 1 : cible, k);
            });
    } else if (m_geste == Geste::Rectangle && c) {
        // choisir les clés dans le rectangle
        for (int i = 0; i < m_lignes.size(); ++i) {
            const int y = hauteurRegle() + i * hauteurLigne() - verticalScrollBar()->value() + hauteurLigne() / 2;
            if (m_lignes[i].prop.isEmpty() || y < m_rectangle.top() || y > m_rectangle.bottom())
                continue;
            const Calque *k = c->calque(m_lignes[i].calque);
            if (!k)
                continue;
            Calque copie = *k;
            const Propriete *pr = trouverPropriete(copie, m_lignes[i].prop);
            for (int j = 0; pr && j < pr->cles.size(); ++j) {
                const double x = xDe(pr->cles[j].temps);
                if (x >= m_rectangle.left() && x <= m_rectangle.right())
                    m_doc->clesChoisies.append({k->id, m_lignes[i].prop, j});
            }
        }
    }
    m_geste = Geste::Aucun;
    m_ordreCible = -1;
    m_doc->finGeste();
    viewport()->update();
}

void LigneTemps::mouseDoubleClickEvent(QMouseEvent *e)
{
    // double-clic dans une ligne de propriété : image clé au temps courant
    const int i = ligneA(int(e->position().y()));
    if (i < 0 || e->position().x() < largeurNoms())
        return;
    const Ligne l = m_lignes[i];
    if (l.prop.isEmpty())
        return;
    const Calque *k = m_doc->comp()->calque(l.calque);
    if (!k)
        return;
    const double t = m_doc->comp()->image(tDe(e->position().x())) / m_doc->comp()->ips;
    m_doc->modifier(tr("Ajouter une image clé"), [&](Projet &p) {
        Composition *cc = p.composition(p.active);
        Calque &q = cc->calques[cc->indice(l.calque)];
        if (Propriete *pr = trouverPropriete(q, l.prop))
            pr->ajouterCle(t, pr->brut(t));
    });
}

void LigneTemps::wheelEvent(QWheelEvent *e)
{
    if (e->modifiers() & Qt::ControlModifier) {
        zoomer(e->angleDelta().y() > 0 ? 1.25 : 0.8);
        return;
    }
    if (e->modifiers() & Qt::ShiftModifier) {
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - e->angleDelta().y());
        return;
    }
    QAbstractScrollArea::wheelEvent(e);
}

void LigneTemps::resizeEvent(QResizeEvent *e)
{
    QAbstractScrollArea::resizeEvent(e);
    construire();
}

void LigneTemps::contextMenuEvent(QContextMenuEvent *e)
{
    const QPointF pos = viewport()->mapFrom(this, e->pos());
    const auto cles = clesA(pos);
    if (cles.isEmpty())
        return;
    const Ligne l = m_lignes[cles.first().first];
    const int j = cles.first().second;
    bool deja = false;
    for (const auto &cc : m_doc->clesChoisies)
        deja |= cc.calque == l.calque && cc.prop == l.prop && cc.indice == j;
    if (!deja)
        m_doc->clesChoisies = {{l.calque, l.prop, j}};
    QMenu m(this);
    const QList<QPair<QString, Vitesse>> vitesses = {
        {tr("Linéaire"), Vitesse::Lineaire},   {tr("Douce (entrée et sortie)"), Vitesse::Douce},
        {tr("Démarrage doux"), Vitesse::Entree}, {tr("Arrivée douce"), Vitesse::Sortie},
        {tr("Rebond"), Vitesse::Rebond},       {tr("Élastique"), Vitesse::Elastique},
        {tr("Maintien (saut)"), Vitesse::Maintien}};
    for (const auto &[nom, v] : vitesses) {
        m.addAction(nom, this, [this, v = v] {
            auto choisies = m_doc->clesChoisies;
            m_doc->modifier(tr("Vitesse des images clés"), [&](Projet &p) {
                Composition *cc = p.composition(p.active);
                for (const auto &ch : choisies) {
                    const int i = cc->indice(ch.calque);
                    if (i < 0)
                        continue;
                    if (Propriete *pr = trouverPropriete(cc->calques[i], ch.prop))
                        appliquerVitesse(*pr, ch.indice, v);
                }
            });
            m_doc->clesChoisies = choisies;
        });
    }
    m.addSeparator();
    m.addAction(tr("Supprimer"), this, [this] {
        auto choisies = m_doc->clesChoisies;
        m_doc->clesChoisies.clear();
        m_doc->modifier(tr("Supprimer des images clés"), [&](Projet &p) {
            Composition *cc = p.composition(p.active);
            std::sort(choisies.begin(), choisies.end(), [](const auto &a, const auto &b) { return a.indice > b.indice; });
            for (const auto &ch : choisies) {
                const int i = cc->indice(ch.calque);
                if (i < 0)
                    continue;
                Propriete *pr = trouverPropriete(cc->calques[i], ch.prop);
                if (pr && ch.indice < pr->cles.size()) {
                    if (pr->cles.size() == 1)
                        pr->valeur = pr->cles[0].valeur;
                    pr->cles.removeAt(ch.indice);
                }
            }
        });
    });
    m.exec(e->globalPos());
}
