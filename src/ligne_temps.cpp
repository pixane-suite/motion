#include "ligne_temps.h"

#include "cles.h"
#include "document.h"
#include "effets.h"
#include "media.h"
#include "temps_affiche.h"
#include "theme.h"

#include <QColorDialog>
#include <QContextMenuEvent>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QCoreApplication>
#include <QFontMetrics>
#include <QMenu>
#include <QMouseEvent>
#include <QFileInfo>
#include <QPainter>
#include <QLineEdit>
#include <QScrollBar>
#include <QSettings>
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

// Règle du temps. De base : chaque seconde a son nombre, chaque demi-seconde un trait court. Plus près : des images entre
// les deux, numérotées dès qu'il y a la place, jusqu'à une par une ; plus loin : un nombre toutes les 2, 5, 10 s…
QVector<LigneTemps::Graduation> LigneTemps::graduations(double pxSeconde, double ips, double debut, double fin, int chiffre)
{
    QVector<Graduation> l;
    if (pxSeconde <= 0 || ips <= 0 || fin <= debut)
        return l;
    constexpr double SERRE = 5;                      // pixels entre deux traits, au moins
    const auto facon = temps_affiche::facon();
    const bool enSecondes = facon == temps_affiche::Facon::Secondes;
    const auto numero = [ips](double t) { return QString::number(std::llround(t * ips)); };
    const int n = std::max(1, int(std::lround(ips)));
    const double pxImage = pxSeconde / ips;
    int nombres = 1, traits = 0, imagesNombre = n, imagesTrait = 0;   // secondes ; images
    if (pxSeconde < chiffre * 7) {                   // « 1:15 s » ne tient pas à chaque seconde
        const int pas[] = {2, 5, 10, 15, 30, 60, 120, 300, 600, 1800, 3600};
        nombres = 3600;
        for (int s : pas)
            if (s * pxSeconde >= chiffre * 7) {
                nombres = s;
                break;
            }
        for (int s : {1, 5, 10, 30, 60, 300, 600})
            if (s < nombres && nombres % s == 0 && s * pxSeconde >= SERRE) {
                traits = s;
                break;
            }
    } else if (enSecondes) {
        // seulement des temps où la tête de lecture peut s'arrêter (une image) : 0,25 à 24 images/s, 0,20 à 25, 0,10 à 30.
        // Parts d'une seconde qui s'emboîtent (rien ne disparaît en agrandissant), justes au centième ; de près, chaque image.
        int partNombre = n, partTrait = 0;
        const auto part = [&](int d) {
            if (d * pxImage >= chiffre * 8)                // « 1:15,50 »
                partNombre = d;
            else if (d * pxImage >= SERRE)
                partTrait = d;
        };
        int d = n;
        for (int cent : {50, 20, 10, 25, 5, 4, 2, 1})
            if (const int k = n * cent / 100; n * cent % 100 == 0 && k > 0 && k < d && d % k == 0)
                part(d = k);
        if (d > 1)
            part(1);
        const int petit = partTrait ? partTrait : partNombre;
        for (qint64 s = qint64(std::floor(std::max(0.0, debut))); s <= fin; ++s) {
            const qint64 image = std::llround(s * ips), suivante = std::llround((s + 1) * ips);   // 29,97 : l'image la plus proche
            for (int k = 0; k < n && image + k < suivante; k += petit) {
                const double t = (image + k) / ips;
                if (t > fin + 1e-6)
                    break;
                const bool nomme = k % partNombre == 0;
                l.append({t, k == 0 ? 0 : nomme || k * 2 == n ? 1 : 2,
                          !nomme ? QString() : k ? temps_affiche::seconde(t, ips > 100 && std::abs(t * 100 - std::round(t * 100)) > 1e-6 ? 3 : 2) : temps_affiche::seconde(double(s), 0)});
            }
        }
        return l;
    } else {
        // parts d'une seconde qui s'emboîtent (30 images/s : 15, 5, 1) : rien ne disparaît en agrandissant
        for (int d = n % 2 == 0 ? n / 2 : n;;) {
            if (d < n && d * pxImage >= chiffre * 11)      // « 1:15 s 12 i »
                imagesNombre = d;
            else if (d < n && d * pxImage >= SERRE && pxSeconde >= chiffre * 15)
                imagesTrait = d;
            if (d == 1)
                break;
            int f = 2;
            while (d % f)
                ++f;
            d /= f;
        }
    }
    const int pas = traits ? traits : nombres;
    for (qint64 s = qint64(std::floor(std::max(0.0, debut) / pas)) * pas; s <= fin; s += pas) {
        const QString seconde = enSecondes ? temps_affiche::seconde(double(s), 0) : temps_affiche::secondeImages(s, 0);
        const bool numeros = facon == temps_affiche::Facon::Numero;
        const bool grand = s % nombres == 0;
        l.append({double(s), grand ? 0 : 1, !grand ? QString() : numeros ? numero(double(s)) : seconde});
        if (nombres > 1)
            continue;
        const bool demi = pxSeconde / 2 >= SERRE;
        if (demi && !(n % 2 == 0 && n / 2 % imagesNombre == 0 && imagesNombre < n))
            l.append({s + 0.5, 1, {}});              // seulement un trait
        const int petit = imagesTrait ? imagesTrait : imagesNombre;
        for (int k = petit; k < n; k += petit) {
            const bool nomme = k % imagesNombre == 0;
            if (nomme || k * 2 != n)
                l.append({s + k / ips, nomme ? 1 : 2, !nomme ? QString() : numeros ? numero(s + k / ips) : temps_affiche::secondeImages(s, k)});
        }
    }
    return l;
}

int LigneTemps::hauteurRegle() const
{
    return QFontMetrics(font()).height() + 14;   // nombres en haut, traits dessous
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

QRectF LigneTemps::rectCalque(const QString &id, const QString &prop) const
{
    for (int i = 0; i < m_lignes.size(); ++i)
        if (m_lignes[i].calque == id && m_lignes[i].prop == prop)
            return QRectF(0, hauteurRegle() + i * hauteurLigne() - verticalScrollBar()->value(), viewport()->width(),
                          hauteurLigne());
    return {};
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
    m_cleSeule = -1;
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

void LigneTemps::montrerSeulement(const QString &prop)
{
    const QStringList l = m_doc->choisis();
    const bool replier = prop == m_seule && l == m_calquesSeule;
    m_seule = replier ? QString() : prop;
    m_calquesSeule = replier ? QStringList() : l;
    construire();
    viewport()->update();
}

void LigneTemps::setNomsSource(bool oui)
{
    m_nomsSource = oui;
    viewport()->update();
}

double LigneTemps::coller(double t, bool maj) const
{
    const Composition *c = m_doc->comp();
    if (!maj || !c)
        return t;
    QVector<double> l{0, c->duree, c->debutZone(), c->finZone()};
    if (m_geste != Geste::Temps)
        l << m_doc->temps();
    QStringList ids;
    for (const Calque &k : c->calques) {
        l << k.entree << k.sortie;
        ids << k.id;
    }
    for (const Marqueur &m : c->marqueurs)
        l << m.temps;
    l << tempsDesCles(*c, ids);
    double mieux = t, ecart = 12 / m_pxSeconde;
    for (double x : std::as_const(l))
        if (const double d = std::abs(x - t); d < ecart) {
            ecart = d;
            mieux = x;
        }
    return mieux;
}

void LigneTemps::construire()
{
    m_lignes.clear();
    const Composition *c = m_doc->comp();
    if (c) {
        for (const Calque &k : c->calques) {
            m_lignes.append({k.id, {}, k.nom, 0});
            if (!m_seulementAnimees && m_calquesSeule.contains(k.id)) {
                Calque copie = k;
                if (trouverPropriete(copie, m_seule))
                    m_lignes.append({k.id, m_seule, nomPropriete(m_seule), 1});
                continue;
            }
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

void LigneTemps::zoomer(double f, double ancreX)
{
    // le temps sous la souris (sinon la tête de lecture) reste au même endroit à l'écran
    const double t = ancreX >= 0 ? tDe(ancreX) : m_doc->temps();
    const double xt = ancreX >= 0 ? ancreX : xDe(t);
    m_pxSeconde = std::clamp(m_pxSeconde * f, 2.0, 4000.0);
    const double debut = t - (xt - largeurNoms()) / m_pxSeconde;
    construire(); // peut changer m_debutVue (barre de défilement)
    horizontalScrollBar()->setValue(int(std::lround(debut * 100)));
    m_debutVue = std::clamp(debut, 0.0, horizontalScrollBar()->maximum() / 100.0); // la barre arrondit au 1/100 s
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
            if (m_nomsSource) {
                const Composition *x = k->genre == Genre::Composition ? m_doc->projet.composition(k->fichier) : nullptr;
                nom = QStringLiteral("[%1]").arg(x ? x->nom : k->fichier.isEmpty() || k->genre == Genre::Composition ? nomGenre(k->genre) : QFileInfo(k->fichier).fileName());
            }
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
            // marqueurs du calque : petit triangle au bas de la barre, avec son nom s'il y a la place
            for (int mi = 0; mi < k->marqueurs.size(); ++mi) {
                const Marqueur &mq = k->marqueurs[mi];
                const double x = xDe(k->debut + mq.temps);
                if (x < ln - 40 || x > W)
                    continue;
                p.setRenderHint(QPainter::Antialiasing);
                p.setPen(Qt::NoPen);
                if (mq.duree > 0) {
                    QColor cd = mq.couleur;
                    cd.setAlpha(90);
                    p.fillRect(QRectF(std::max<double>(x, ln), y + hl - 7, std::max(0.0, xDe(k->debut + mq.temps + mq.duree) - std::max<double>(x, ln)), 3), cd);
                }
                if (x >= ln) {
                    p.setBrush(mq.couleur);
                    p.drawPolygon(QPolygonF{QPointF(x - 4, y + hl - 3), QPointF(x + 4, y + hl - 3), QPointF(x, y + hl - 9)});
                    p.setBrush(Qt::NoBrush);
                }
                p.setRenderHint(QPainter::Antialiasing, false);
                if (!mq.nom.isEmpty() && x + 6 >= ln) {
                    p.setPen(texte);
                    QFont f = p.font();
                    f.setPointSizeF(f.pointSizeF() * 0.85);
                    p.save();
                    p.setFont(f);
                    p.drawText(QPointF(std::max<double>(x + 6, ln + 2), y + hl - 3), mq.nom);
                    p.restore();
                }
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
    // graduations : traits en bas, nombres centrés au-dessus de leur trait (celui du début reste dans la règle)
    const int basNombres = p.fontMetrics().height() + 1;
    QColor pale(discret);
    pale.setAlpha(120);
    const int chiffre = p.fontMetrics().horizontalAdvance(QLatin1Char('0'));
    for (const Graduation &g : graduations(m_pxSeconde, c->ips, m_debutVue, tDe(W), chiffre)) {
        const double x = xDe(g.temps);
        if (x < ln)
            continue;
        p.setPen(g.rang == 2 ? pale : discret);
        p.drawLine(QPointF(x, hr - (g.rang == 0 ? 11 : g.rang == 1 ? 7 : 4)), QPointF(x, hr - 1));
        if (!g.nombre.isEmpty()) {
            p.setPen(discret);
            const double l = p.fontMetrics().horizontalAdvance(g.nombre);
            p.drawText(QPointF(std::max(x - l / 2, ln + 2.0), 1 + p.fontMetrics().ascent()), g.nombre);
        }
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
            p.drawLine(QPointF(x, basNombres), QPointF(x, basNombres + (i % 4 == 0 ? 7 : 4)));
        }
    }
    // zone de travail : bande au bas de la règle ; dehors, les pistes sont un peu voilées
    if (c->aZone()) {
        const double xa = std::max<double>(xDe(c->debutZone()), ln), xb = std::min<double>(xDe(c->finZone()), W);
        QColor cz(accent);
        cz.setAlpha(150);
        if (xb > xa)
            p.fillRect(QRectF(xa, hr - 6, xb - xa, 5), cz);
        p.setPen(QPen(accent, 2));
        for (const double xz : {xDe(c->debutZone()), xDe(c->finZone())})
            if (xz >= ln && xz <= W)
                p.drawLine(QPointF(xz, hr - 9), QPointF(xz, hr - 1));
        QColor voile(co.fond);
        voile.setAlpha(110);
        if (xa > ln)
            p.fillRect(QRectF(ln, hr, xa - ln, H - hr), voile);
        if (xb < W)
            p.fillRect(QRectF(xb, hr, W - xb, H - hr), voile);
    }
    if (plagesPretes) {
        p.setPen(Qt::NoPen);
        for (const auto &[a, b] : plagesPretes()) {
            const double xa = std::max<double>(xDe(a / c->ips), ln), xb = std::min<double>(xDe(b / c->ips), W);
            if (xb > xa)
                p.fillRect(QRectF(xa, hr - 4, std::max(1.0, xb - xa), 3), QColor(0x2e, 0xb8, 0x5c));
        }
    }
    // marqueurs de la composition : fanion en haut de la règle, nom à côté, trait fin sur les pistes
    for (const Marqueur &mq : c->marqueurs) {
        const double x = xDe(mq.temps);
        if (x > W || xDe(mq.temps + mq.duree) < ln)
            continue;
        QColor cm = mq.couleur;
        if (mq.duree > 0) {
            cm.setAlpha(70);
            const double xa = std::max<double>(x, ln);
            p.fillRect(QRectF(xa, 0, std::max(0.0, std::min<double>(xDe(mq.temps + mq.duree), W) - xa), hr - 7), cm);
            cm.setAlpha(255);
        }
        if (x < ln)
            continue;
        cm.setAlpha(90);
        p.setPen(QPen(cm, 1, Qt::DashLine));
        p.drawLine(QPointF(x, hr), QPointF(x, H));
        cm.setAlpha(255);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(cm);
        p.drawPolygon(QPolygonF{QPointF(x - 5, 1), QPointF(x + 5, 1), QPointF(x + 5, hr - 13), QPointF(x, hr - 8), QPointF(x - 5, hr - 13)});
        p.setBrush(Qt::NoBrush);
        p.setRenderHint(QPainter::Antialiasing, false);
        if (!mq.nom.isEmpty()) {
            p.setPen(texte);
            const QRectF r(x + 7, 0, 160, hr - 8);
            p.fillRect(QRectF(x + 6, 2, p.fontMetrics().horizontalAdvance(mq.nom) + 4, p.fontMetrics().height()), QColor(co.panneau));
            p.drawText(r, Qt::AlignLeft | Qt::AlignTop, mq.nom);
        }
    }
    // tête de lecture : sous les nombres, pour ne pas les cacher
    const double xt = xDe(t);
    if (xt >= ln) {
        p.setPen(QPen(accent, 1.5));
        p.drawLine(QPointF(xt, basNombres), QPointF(xt, H));
        p.setBrush(accent);
        p.setPen(Qt::NoPen);
        p.drawPolygon(QPolygonF{QPointF(xt - 6, basNombres), QPointF(xt + 6, basNombres), QPointF(xt + 6, hr - 8), QPointF(xt, hr - 2),
                                QPointF(xt - 6, hr - 8)});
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
            if (const int mi = marqueurA(pos); mi >= 0) {
                m_geste = Geste::Marqueur;
                m_indiceGeste = mi;
                m_doc->allerA(c->marqueurs[mi].temps);
                return;
            }
            if (c->aZone() && pos.y() >= hauteurRegle() - 10) {
                if (std::abs(pos.x() - xDe(c->debutZone())) < 6) {
                    m_geste = Geste::ZoneDebut;
                    return;
                }
                if (std::abs(pos.x() - xDe(c->finZone())) < 6) {
                    m_geste = Geste::ZoneFin;
                    return;
                }
            }
            m_geste = Geste::Temps;
            m_doc->allerA(coller(tDe(pos.x()), e->modifiers() & Qt::ShiftModifier));
        }
        return;
    }
    const int i = ligneA(int(pos.y()));
    if (i < 0) {
        if (pos.x() < ln) {
            m_doc->choisir({});
            return;
        }
        // espace vide sous les calques : on peut y commencer à entourer des images clés (simple clic : plus rien de choisi)
        if (!(e->modifiers() & Qt::ControlModifier))
            m_doc->clesChoisies.clear();
        m_geste = Geste::Rectangle;
        m_rectangle = QRectF(pos, pos);
        viewport()->update();
        return;
    }
    const Ligne l = m_lignes[i];
    const Calque *k = c->calque(l.calque);
    if (!k)
        return;
    const bool ctrl = e->modifiers() & Qt::ControlModifier;
    // Maj + clic : tous les calques montrés entre le premier choisi et celui-ci
    auto choisir = [&](const QString &id) {
        QStringList ids;
        for (const auto &x : m_lignes)
            if (!x.calque.isEmpty() && !ids.contains(x.calque))
                ids << x.calque;
        const qsizetype de = m_doc->choisis().isEmpty() ? -1 : ids.indexOf(m_doc->choisis().first()), a = ids.indexOf(id);
        if (!(e->modifiers() & Qt::ShiftModifier) || de < 0 || a < 0 || de == a) {
            m_doc->choisir(id, ctrl);
            return;
        }
        QStringList suite;
        for (qsizetype i = de;; i += a > de ? 1 : -1) {
            suite << ids[i];
            if (i == a)
                break;
        }
        m_doc->choisirListe(suite);
    };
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
                m_calquesSeule.removeAll(id);
                cc->calques[cc->indice(id)].ouvert = !cc->calques[cc->indice(id)].ouvert;
                construire();
                viewport()->update();
            } else {
                choisir(id);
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
            m_cleSeule = deja && !ctrl && !(e->modifiers() & Qt::AltModifier) ? j : -1;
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
        choisir(k->id);
        m_calqueGeste = k->id;
        m_geste = std::abs(pos.x() - x0) <= 5 ? Geste::BordDebut : std::abs(pos.x() - x1) <= 5 ? Geste::BordFin
                                                                                              : Geste::Barre;
        m_ecart = 0;
        m_entreeDepart = k->entree;
        m_sortieDepart = k->sortie;
    } else {
        choisir(k->id);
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
        m_doc->allerA(coller(tDe(pos.x()), e->modifiers() & Qt::ShiftModifier));
    } else if (m_geste == Geste::Marqueur) {
        const double tn = std::clamp(image(tDe(pos.x())), 0.0, c->duree);
        const int mi = m_indiceGeste;
        if (mi >= 0 && mi < c->marqueurs.size() && std::abs(c->marqueurs[mi].temps - tn) > 1e-9) {
            m_doc->modifier(tr("Déplacer un marqueur"), [&](Projet &p) { p.composition(p.active)->marqueurs[mi].temps = tn; });
            m_doc->allerA(tn);
        }
    } else if (m_geste == Geste::ZoneDebut || m_geste == Geste::ZoneFin) {
        const double tn = std::clamp(image(coller(tDe(pos.x()), e->modifiers() & Qt::ShiftModifier)), 0.0, c->duree);
        const bool debut = m_geste == Geste::ZoneDebut;
        m_doc->modifier(tr("Zone de travail"), [&](Projet &p) {
            Composition *cc = p.composition(p.active);
            const double a = cc->debutZone(), b = cc->finZone();
            cc->zone_debut = debut ? std::min(tn, b - 1.0 / cc->ips) : a;
            cc->zone_fin = debut ? b : std::max(tn, a + 1.0 / cc->ips);
        });
    } else if (m_geste == Geste::Barre || m_geste == Geste::BordDebut || m_geste == Geste::BordFin) {
        double total = image(dt);
        if (!(e->modifiers() & Qt::ControlModifier))   // Ctrl : sans aimant
            total = aimant(total, m_geste == Geste::Barre ? QVector<double>{m_entreeDepart, m_sortieDepart}
                                  : m_geste == Geste::BordDebut ? QVector<double>{m_entreeDepart} : QVector<double>{m_sortieDepart});
        const double d = total - m_ecart;
        if (std::abs(d) < 1e-9)
            return;
        m_ecart = total;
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

double LigneTemps::aimant(double total, const QVector<double> &bords) const
{
    const Composition *c = m_doc->comp();
    if (!c || !(QSettings().value("affichage/aides_placement", 2).toInt() & 2)) // Affichage > Accrochage
        return total;
    QVector<double> l{0, c->duree, m_doc->temps()};
    for (const Calque &k : c->calques)
        if (k.id != m_calqueGeste)
            l << k.entree << k.sortie;
    for (const Marqueur &m : c->marqueurs)
        l << m.temps;
    if (c->aZone())
        l << c->zone_debut << c->zone_fin;
    double mieux = total, ecart = 6 / m_pxSeconde;
    for (double b : bords)
        for (double x : std::as_const(l))
            if (const double d = std::abs(b + total - x); d < ecart) {
                ecart = d;
                mieux = x - b;
            }
    return mieux;
}

void LigneTemps::renommer(const QString &ident)
{
    const QString id = ident.isEmpty() ? m_doc->choisi() : ident;
    const Composition *c = m_doc->comp();
    const Calque *k = c ? c->calque(id) : nullptr;
    const QRectF r = rectCalque(id);
    if (!k || r.isEmpty())
        return;
    if (r.top() < hauteurRegle() || r.bottom() > viewport()->height())
        verticalScrollBar()->setValue(int(verticalScrollBar()->value() + r.top() - hauteurRegle()));
    auto *champ = new QLineEdit(k->nom, viewport());
    champ->setObjectName("nom_calque");
    champ->setGeometry(QRectF(84, rectCalque(id).top(), largeurNoms() - 86, r.height()).toRect());
    champ->selectAll();
    champ->show();
    champ->setFocus();
    connect(champ, &QLineEdit::editingFinished, this, [this, champ, id] { // Entrée, ou un clic ailleurs
        if (champ->property("fini").toBool())
            return;
        champ->setProperty("fini", true);
        const QString nom = champ->text().trimmed();
        champ->hide();
        champ->deleteLater();
        const Calque *q = m_doc->comp() ? m_doc->comp()->calque(id) : nullptr;
        if (q && !nom.isEmpty() && nom != q->nom)
            m_doc->modifier(tr("Renommer le calque"), [&](Projet &p) {
                for (Calque &x : p.composition(p.active)->calques)
                    if (x.id == id)
                        x.nom = nom;
            });
    });
}

void LigneTemps::mouseReleaseEvent(QMouseEvent *e)
{
    const Composition *c = m_doc->comp();
    if (m_geste == Geste::Cles && m_cleSeule >= 0 && (e->position() - m_depart).manhattanLength() < 4) {
        if (const int i = ligneA(int(m_depart.y())); i >= 0)
            m_doc->clesChoisies = {{m_lignes[i].calque, m_lignes[i].prop, m_cleSeule}};
    } else if (m_geste == Geste::Ordre && m_ordreCible >= 0 && c) {
        const QString id = m_calqueGeste;
        const int cible = m_ordreCible;
        const int depart = c->indice(id);
        if (depart >= 0 && cible != depart && cible != depart + 1)
            m_doc->modifier(tr("Changer l'ordre des calques"), [&](Projet &p) {
                Composition *cc = p.composition(p.active);
                Calque k = cc->calques.takeAt(depart);
                cc->calques.insert(cible > depart ? cible - 1 : cible, k);
            });
    } else if (m_geste == Geste::Rectangle && c && m_rectangle.width() < 4 && m_rectangle.height() < 4 && ligneA(int(m_depart.y())) < 0) {
        m_doc->choisir({});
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
    if (const int mi = marqueurA(e->position()); mi >= 0) {
        m_geste = Geste::Aucun;
        editerMarqueurCompo(mi);
        return;
    }
    if (const auto [idc, mi] = marqueurCalqueA(e->position()); mi >= 0) {
        editerMarqueurCalque(idc, mi);
        return;
    }
    // double-clic dans une ligne de propriété : image clé au temps courant
    const int i = ligneA(int(e->position().y()));
    if (i >= 0 && m_lignes[i].prop.isEmpty() && e->position().x() >= 86 && e->position().x() < largeurNoms()) {
        m_geste = Geste::Aucun;              // double-clic sur le nom : le changer
        renommer(m_lignes[i].calque);
        return;
    }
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
        if (e->angleDelta().y())
            zoomer(e->angleDelta().y() > 0 ? 1.25 : 0.8, std::max<double>(largeurNoms(), e->position().x()));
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
    if (const Composition *c = m_doc->comp(); c && pos.y() < hauteurRegle() && pos.x() >= largeurNoms()) {
        QMenu m(this);
        const double tc = std::clamp(c->image(tDe(pos.x())) / c->ips, 0.0, c->duree);
        if (const int mi = marqueurA(pos); mi >= 0) {
            m.addAction(tr("Modifier le marqueur…"), this, [this, mi] { editerMarqueurCompo(mi); });
            m.addAction(tr("Supprimer le marqueur"), this, [this, mi] {
                m_doc->modifier(tr("Supprimer un marqueur"), [&](Projet &p) { p.composition(p.active)->marqueurs.removeAt(mi); });
            });
        } else {
            m.addAction(tr("Ajouter un marqueur ici"), this, [this, tc] {
                m_doc->modifier(tr("Ajouter un marqueur"), [&](Projet &p) {
                    Marqueur mq;
                    mq.temps = tc;
                    p.composition(p.active)->marqueurs.append(mq);
                });
            });
        }
        m.addSeparator();
        m.addAction(tr("Début de la zone de travail ici"), this, [this, tc] {
            m_doc->modifier(tr("Zone de travail"), [&](Projet &p) {
                Composition *cc = p.composition(p.active);
                const double b = cc->finZone();
                cc->zone_debut = std::min(tc, b - 1.0 / cc->ips);
                cc->zone_fin = b;
            });
        });
        m.addAction(tr("Fin de la zone de travail ici"), this, [this, tc] {
            m_doc->modifier(tr("Zone de travail"), [&](Projet &p) {
                Composition *cc = p.composition(p.active);
                const double a = cc->debutZone();
                cc->zone_debut = a;
                cc->zone_fin = std::max(tc, a + 1.0 / cc->ips);
            });
        });
        m.addAction(tr("Zone de travail : toute la composition"), this, [this] {
            m_doc->modifier(tr("Zone de travail"), [&](Projet &p) {
                Composition *cc = p.composition(p.active);
                cc->zone_debut = cc->zone_fin = 0;
            });
        })->setEnabled(c->aZone());
        m.addSeparator();
        QMenu *temps = m.addMenu(tr("Affichage du temps"));
        for (const auto f : {temps_affiche::Facon::Secondes, temps_affiche::Facon::Images, temps_affiche::Facon::Numero}) {
            QAction *a = temps->addAction(temps_affiche::nom(f), this, [this, f] {
                temps_affiche::regler(f);
                viewport()->update();
                emit affichageTempsChange();
            });
            a->setCheckable(true);
            a->setChecked(temps_affiche::facon() == f);
        }
        m.exec(e->globalPos());
        return;
    }
    if (const auto [idc, mi] = marqueurCalqueA(pos); mi >= 0) {
        QMenu m(this);
        m.addAction(tr("Modifier le marqueur…"), this, [this, idc, mi] { editerMarqueurCalque(idc, mi); });
        m.addAction(tr("Supprimer le marqueur"), this, [this, idc, mi] {
            m_doc->modifier(tr("Supprimer un marqueur"), [&](Projet &p) {
                Composition *cc = p.composition(p.active);
                if (const int i = cc->indice(idc); i >= 0 && mi < cc->calques[i].marqueurs.size())
                    cc->calques[i].marqueurs.removeAt(mi);
            });
        });
        m.exec(e->globalPos());
        return;
    }
    const auto cles = clesA(pos);
    if (cles.isEmpty()) {
        const int i = pos.y() < hauteurRegle() ? -1 : ligneA(int(pos.y()));
        if (i >= 0 && m_lignes[i].prop.isEmpty()) {
            if (!m_doc->choisis().contains(m_lignes[i].calque))
                m_doc->choisir(m_lignes[i].calque);
            emit menuCalqueDemande(e->globalPos());
        } else if (i < 0 && pos.y() >= hauteurRegle()) {   // dans le vide : nouveau calque, coller
            m_doc->choisir({});
            emit menuCalqueDemande(e->globalPos());
        }
        return;
    }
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

int LigneTemps::marqueurA(QPointF p) const
{
    const Composition *c = m_doc->comp();
    if (!c || p.y() >= hauteurRegle() || p.x() < largeurNoms())
        return -1;
    int meilleur = -1;
    double ecart = 7;
    for (int i = 0; i < c->marqueurs.size(); ++i)
        if (const double d = std::abs(xDe(c->marqueurs[i].temps) - p.x()); d < ecart) {
            ecart = d;
            meilleur = i;
        }
    return meilleur;
}

QPair<QString, int> LigneTemps::marqueurCalqueA(QPointF p) const
{
    const Composition *c = m_doc->comp();
    const int i = ligneA(int(p.y()));
    if (!c || i < 0 || p.x() < largeurNoms() || !m_lignes[i].prop.isEmpty())
        return {QString(), -1};
    const Calque *k = c->calque(m_lignes[i].calque);
    if (!k)
        return {QString(), -1};
    const int y = hauteurRegle() + i * hauteurLigne() - verticalScrollBar()->value();
    if (p.y() < y + hauteurLigne() - 12)
        return {QString(), -1};
    for (int m = 0; m < k->marqueurs.size(); ++m)
        if (std::abs(xDe(k->debut + k->marqueurs[m].temps) - p.x()) < 6)
            return {k->id, m};
    return {QString(), -1};
}

void LigneTemps::editerMarqueurCompo(int i)
{
    const Composition *c = m_doc->comp();
    if (!c || i < 0 || i >= c->marqueurs.size())
        return;
    Marqueur mq = c->marqueurs[i];
    bool supprimer = false;
    if (!editerMarqueur(this, mq, supprimer))
        return;
    m_doc->modifier(supprimer ? tr("Supprimer un marqueur") : tr("Modifier un marqueur"), [&](Projet &p) {
        Composition *cc = p.composition(p.active);
        if (supprimer)
            cc->marqueurs.removeAt(i);
        else
            cc->marqueurs[i] = mq;
    });
    m_doc->finGeste();
}

void LigneTemps::editerMarqueurCalque(const QString &idCalque, int i)
{
    const Composition *c = m_doc->comp();
    const Calque *k = c ? c->calque(idCalque) : nullptr;
    if (!k || i < 0 || i >= k->marqueurs.size())
        return;
    Marqueur mq = k->marqueurs[i];
    bool supprimer = false;
    if (!editerMarqueur(this, mq, supprimer))
        return;
    m_doc->modifier(supprimer ? tr("Supprimer un marqueur") : tr("Modifier un marqueur"), [&](Projet &p) {
        Composition *cc = p.composition(p.active);
        const int j = cc->indice(idCalque);
        if (j < 0 || i >= cc->calques[j].marqueurs.size())
            return;
        if (supprimer)
            cc->calques[j].marqueurs.removeAt(i);
        else
            cc->calques[j].marqueurs[i] = mq;
    });
    m_doc->finGeste();
}

bool editerMarqueur(QWidget *parent, Marqueur &m, bool &supprimer)
{
    supprimer = false;
    QDialog dl(parent);
    dl.setWindowTitle(LigneTemps::tr("Marqueur"));
    auto *f = new QFormLayout(&dl);
    auto *nom = new QLineEdit(m.nom);
    nom->setPlaceholderText(LigneTemps::tr("Refrain, chapitre, coupe…"));
    f->addRow(LigneTemps::tr("Nom"), nom);
    auto *duree = new QDoubleSpinBox;
    duree->setRange(0, 36000);
    duree->setSingleStep(0.1); // flèches et molette : 0,5 s possible sans taper le nombre
    duree->setAccelerated(true);
    duree->setDecimals(2);
    duree->setSuffix(LigneTemps::tr(" s"));
    duree->setValue(m.duree);
    duree->setToolTip(LigneTemps::tr("0 : un simple repère ; plus : une plage (un refrain, un chapitre…)"));
    f->addRow(LigneTemps::tr("Durée"), duree);
    auto *couleur = new QPushButton;
    QColor choisie = m.couleur;
    auto peindre = [couleur, &choisie] {
        couleur->setText(choisie.name());
        couleur->setStyleSheet(QStringLiteral("background:%1;color:%2").arg(choisie.name(), choisie.lightness() > 140 ? "#000" : "#fff"));
    };
    peindre();
    QObject::connect(couleur, &QPushButton::clicked, &dl, [&] {
        const QColor c = QColorDialog::getColor(choisie, &dl, LigneTemps::tr("Couleur du marqueur"));
        if (c.isValid()) {
            choisie = c;
            peindre();
        }
    });
    f->addRow(LigneTemps::tr("Couleur"), couleur);
    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    QPushButton *enlever = boutons->addButton(LigneTemps::tr("Supprimer"), QDialogButtonBox::DestructiveRole);
    QObject::connect(enlever, &QPushButton::clicked, &dl, [&] {
        supprimer = true;
        dl.accept();
    });
    QObject::connect(boutons, &QDialogButtonBox::accepted, &dl, &QDialog::accept);
    QObject::connect(boutons, &QDialogButtonBox::rejected, &dl, &QDialog::reject);
    f->addRow(boutons);
    if (dl.exec() != QDialog::Accepted)
        return false;
    m.nom = nom->text().trimmed();
    m.duree = duree->value();
    m.couleur = choisie;
    return true;
}
