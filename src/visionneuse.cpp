#include "journal_bord.h"
#include "visionneuse.h"
#include "marionnette.h"

#include "agencement.h"
#include "trace.h"
#include "document.h"
#include "theme.h"

#include <QApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QSettings>
#include <QWheelEvent>

#include <windows.h>

#include <algorithm>
#include <cmath>

using namespace motion;

Visionneuse::Visionneuse(Document *doc, QWidget *parent) : QWidget(parent), m_doc(doc)
{
    styleForme.genre = Genre::Forme;
    styleForme.couleur = QColor(255, 201, 74);
    setMouseTracking(true);
    setMinimumSize(200, 120);
    connect(&m_tickEnreg, &QTimer::timeout, this, &Visionneuse::imageEnregistree);
    setFocusPolicy(Qt::ClickFocus);
    m_aides = QSettings().value("affichage/aides_placement", int(Accrochage)).toInt();
    connect(doc, &Document::change, this, [this] {
        oublier();
        if (m_joue)             // modifié pendant la lecture : calcul repris avec le projet modifié
            lecture(true);
        update();
    });
    connect(doc, &Document::tempsChange, this, qOverload<>(&QWidget::update));
    m_pause.setSingleShot(true);
    m_pause.setInterval(1200);
    connect(&m_pause, &QTimer::timeout, this, &Visionneuse::calculerSeul);
    connect(doc, &Document::tempsChange, this, [this] {
        if (!m_joue)
            prevoirCalcul();
    });
    // essais (réglages à part) : seulement si l'essai le demande
    m_automatique = QSettings().value("apercu/automatique", !qEnvironmentVariableIsSet("PIXANE_REGLAGES")).toBool();
    connect(doc, &Document::selectionChange, this, qOverload<>(&QWidget::update));
    connect(doc, &Document::compositionChange, this, [this] { m_zoom = 0; m_decalage = {}; m_haut3d = 0; m_centre3d = {};
        if (m_vue3d != Vue3D::Camera)
            cadrer3D();
        oublier(); update(); });
}

void Visionneuse::setQualite(double q)
{
    m_qualite = q;
    oublier();
    if (m_joue)
        lecture(true);
    update();
}

void Visionneuse::ajuster()
{
    if (m_vue3d != Vue3D::Camera) {
        cadrer3D();
        return changer3D();
    }
    m_zoom = 0;
    m_decalage = {};
    emit zoomChange(0);
    update();
}

void Visionneuse::setZoom(double z)
{
    if (m_vue3d != Vue3D::Camera)
        return;
    m_zoom = z;
    emit zoomChange(z);
    update();
}

void Visionneuse::oublier()
{
    m_cache.clear();
    m_sansMasque = {};
    refaireVue3D();
    m_pret.verifier(m_doc->projet);
    prevoirCalcul();
}

void Visionneuse::setAutomatique(bool oui)
{
    m_automatique = oui;
    if (oui)
        prevoirCalcul();
    else if (m_pause.stop(); m_pret.enCours() && m_pret.automatique())
        m_pret.arreter();
}

// On travaille : le calcul lancé tout seul s'arrête, et reprendra à la prochaine pause
void Visionneuse::prevoirCalcul()
{
    if (!m_automatique)
        return;
    if (m_pret.enCours() && m_pret.automatique())
        m_pret.arreter();
    m_pause.start();
}

void Visionneuse::calculerSeul()
{
    const Composition *c = m_doc->comp();
    if (!m_automatique || !c || m_joue || m_pret.enCours())
        return;
    SYSTEM_POWER_STATUS courant{};       // portable sur sa batterie : pas de calcul qu'on n'a pas demandé
    const bool batterie = GetSystemPowerStatus(&courant) && courant.ACLineStatus == 0;
    if (batterie || m_modeEnreg || QApplication::mouseButtons() != Qt::NoButton || QApplication::activePopupWidget() ||
        QApplication::activeModalWidget() || !isVisible() || window()->isMinimized() || (occupe && occupe())) {
        m_pause.start();
        return;
    }
    const qint64 a = qint64(std::floor(c->debutZone() * c->ips + 0.5)), b = qint64(std::ceil(c->finZone() * c->ips - 1e-6));
    m_pret.demarrer(m_doc->projet, m_doc->projet.active, a, std::max(a + 1, b), m_qualite, qint64(c->image(m_doc->temps())), true);
}

QVector<QPair<qint64, qint64>> Visionneuse::plagesPretes() const
{
    return m_pret.plages(m_doc->projet.active, m_qualite);
}

void Visionneuse::calculerDAvance()
{
    if (const Composition *c = m_doc->comp()) {
        const qint64 a = qint64(std::floor(c->debutZone() * c->ips + 0.5));
        const qint64 b = qint64(std::ceil(c->finZone() * c->ips - 1e-6));
        m_pret.demarrer(m_doc->projet, m_doc->projet.active, a, std::max(a + 1, b), m_qualite);
    }
}

void Visionneuse::lecture(bool oui)
{
    const Composition *c = m_doc->comp();
    if (!oui || !c) {
        if (m_joue && c) {             // fluidité de la lecture, dans le journal de bord
            const double s = m_horlogeLecture.elapsed() / 1000.0;
            const int attendues = std::max(1, int(s * c->ips));
            JB_INFO("lecture : %.1f s, %d images montrées sur %d (%d %%), aperçu %.0f %%, %dx%d", s, m_montrees,
                    attendues, std::min(100, m_montrees * 100 / attendues), m_qualite * 100, c->largeur, c->hauteur);
        }
        m_joue = false;
        m_avance.arreter();
        m_derniere = {};
        prevoirCalcul();
        update();
        return;
    }
    m_pause.stop();
    if (m_pret.enCours() && m_pret.automatique())      // la lecture passe d'abord
        m_pret.arreter();
    if (!m_joue) {
        m_derniere = imageCourante();
        m_horlogeLecture.start();
        m_montrees = 0;
        m_numeroMontre = -1;
        m_joue = true;
    }
    if (qEnvironmentVariableIsSet("PIXANE_SANS_AVANCE"))   // essais : comparer avec le calcul dans la fenêtre
        return;
    const bool camera = m_vue3d == Vue3D::Camera;
    m_avance.demarrer(projetVu(), m_doc->projet.active, qint64(c->image(m_doc->temps())), m_qualite,
                      [r = &m_doc->rendu](const QString &f, double t) { return r->imageVideo(f, t); },
                      [this, camera, id = m_doc->projet.active, q = m_qualite](qint64 n) { return camera ? m_pret.image(id, q, n) : QImage(); });
}

QTransform Visionneuse::vue() const
{
    const Composition *c = m_doc->comp();
    if (!c)
        return {};
    double z = m_zoom;
    if (z <= 0)
    {   // place des règles gardée autour de l'image
        const double marge = m_aides & Regles ? 24.0 + 2 * REGLE : 24.0;
        z = std::min((width() - marge) / c->largeur, (height() - marge) / c->hauteur);
    }
    z = std::max(z, 0.01);
    QTransform t;
    t.translate(width() / 2.0 + m_decalage.x(), height() / 2.0 + m_decalage.y());
    t.scale(z, z);
    t.translate(-c->largeur / 2.0, -c->hauteur / 2.0);
    return t;
}

QRectF Visionneuse::cadreComposition() const
{
    const Composition *c = m_doc->comp();
    return c ? vue().mapRect(QRectF(0, 0, c->largeur, c->hauteur)) : QRectF();
}

QImage Visionneuse::imageCourante()
{
    const Composition *c = m_doc->comp();
    if (!c)
        return {};
    const qint64 n = qint64(c->image(m_doc->temps()));
    if (const int mq = masqueEnTrace(); mq >= 0) {   // masque pas encore fermé : le calque reste entier sous les points
        if (m_sansMasque.isNull() || m_sansMasqueNumero != n) {
            Projet pj = m_doc->projet;
            Composition *cc = pj.composition(pj.active);
            cc->calques[cc->indice(m_calquePlume)].masques[mq].chemin = Propriete{QStringLiteral("chemin"), {}};
            m_sansMasque = m_doc->rendu.image(pj, *cc, m_doc->temps(), m_qualite);
            m_sansMasqueNumero = n;
        }
        return m_sansMasque;
    }
    if (const QImage pret = m_vue3d == Vue3D::Camera ? m_pret.image(m_doc->projet.active, m_qualite, n) : QImage(); !pret.isNull()) {
        QImage img;
        if (m_avance.actif())           // le fil de lecture suit, pour la suite pas encore calculée
            m_avance.prendre(n, img);
        if (m_joue && n != m_numeroMontre) {
            m_numeroMontre = n;
            ++m_montrees;
        }
        return m_derniere = pret;
    }
    if (m_avance.actif()) {             // lecture : image prête, sinon la précédente (jamais de calcul ici)
        QImage img;
        qint64 numero = -1;
        if (m_avance.prendre(n, img, &numero)) {
            m_derniere = img;
            if (numero != m_numeroMontre) {
                m_numeroMontre = numero;
                ++m_montrees;
            }
        }
        if (!m_derniere.isNull())
            return m_derniere;
    }
    if (m_joue && n != m_numeroMontre) { // sans calcul d'avance (essais) : chaque image calculée ici est montrée
        m_numeroMontre = n;
        ++m_montrees;
    }
    auto i = m_cache.constFind(n);
    if (i != m_cache.constEnd())
        return i.value();
    if (m_cache.size() > 400)          // environ 400 images d'aperçu gardées
        m_cache.clear();
    // vue de travail qu'on fait tourner ou glisser : image plus grossière le temps du geste
    const double q = m_prise == Prise::Tourner3D || m_prise == Prise::Glisser3D ? std::min(0.25, m_qualite) : m_qualite;
    const QImage img = m_doc->rendu.image(projetVu(), *compVue(), m_doc->temps(), q);
    m_cache.insert(n, img);
    return img;
}

void Visionneuse::paintEvent(QPaintEvent *)
{
    const auto &coul = theme::courantes();
    QPainter p(this);
    p.fillRect(rect(), QColor(coul.canevas));
    const Composition *c = m_doc->comp();
    if (!c) {                                // projet fermé
        p.setPen(QColor(coul.discret));
        p.drawText(rect().adjusted(20, 20, -20, -20), Qt::AlignCenter | Qt::TextWordWrap,
                   tr("Aucun projet ouvert.\n\nFichier > Nouveau projet ou Ouvrir…, ou glissez ici un projet, une vidéo, une image ou un son."));
        return;
    }
    const QTransform v = vue();
    const QRectF cadre = v.mapRect(QRectF(0, 0, c->largeur, c->hauteur));
    // damier sous la composition (transparence visible si le fond l'est)
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    if (c->fond.alpha() < 255) {
        static const QBrush damier = [] {
            QPixmap x(20, 20);
            x.fill(QColor(0x4a, 0x4a, 0x4a));
            QPainter q(&x);
            q.fillRect(0, 0, 10, 10, QColor(0x60, 0x60, 0x60));
            q.fillRect(10, 10, 10, 10, QColor(0x60, 0x60, 0x60));
            return QBrush(x);
        }();
        p.setBrushOrigin(cadre.topLeft());
        p.fillRect(cadre, damier);
    }
    p.drawImage(cadre, imageCourante());
    p.setPen(QPen(QColor(coul.bordure), 1));
    p.setBrush(Qt::NoBrush);
    p.drawRect(cadre.adjusted(-0.5, -0.5, 0.5, 0.5));

    if (m_vue3d != Vue3D::Camera)            // vue de travail : ses propres repères
        return dessinerVue3D(p, cadre);
    dessinerAides(p, v, cadre);
    if (m_prise == Prise::Zone) {            // outil zoom : ce qui sera agrandi
        QColor f(coul.accent);
        p.setPen(QPen(f, 1.5, Qt::DashLine));
        f.setAlpha(40);
        p.setBrush(f);
        const QRectF z = QRectF(m_depart, m_coinZone).normalized();
        m_outil == Outil::Ellipse ? p.drawEllipse(z) : p.drawRect(z);
        p.setBrush(Qt::NoBrush);
    }
    // calques choisis : cadre, point d'ancrage, poignées ; trajectoire de la position
    p.setRenderHint(QPainter::Antialiasing);
    const QColor accent(coul.accent);
    const double t = m_doc->temps();
    // lumières 3D : un soleil à leur place, un trait pointillé vers le point visé ; rien de choisi : l'image seule, comme pour les cadres
    const bool reperesLumieres = !m_doc->choisis().isEmpty();
    for (const Calque &kl : c->calques) {
        if (!reperesLumieres || kl.genre != Genre::Lumiere || !kl.visible || !kl.actifA(t))
            continue;
        QPointF q;
        if (!projeter3D(*c, positionMonde(*c, kl, t), t, &q))
            continue;
        const QPointF e = v.map(q);
        const bool choisie = m_doc->choisis().contains(kl.id);
        const QColor col = choisie ? accent : QColor(255, 236, 160);
        if (kl.lumiere != GenreLumiere::Ambiante) {
            const auto ci = kl.cible.a(t);
            QPointF qc;
            if (projeter3D(*c, QVector3D(float(ci.value(0)), float(ci.value(1)), float(ci.value(2))), t, &qc)) {
                p.setPen(QPen(col, 1.2, Qt::DashLine));
                p.drawLine(e, v.map(qc));
                p.drawEllipse(v.map(qc), 4, 4);
            }
        }
        p.setPen(QPen(QColor(0, 0, 0, 160), 4));
        p.drawEllipse(e, 7, 7);
        p.setPen(QPen(col, 2));
        p.setBrush(kl.couleur);
        p.drawEllipse(e, 7, 7);
        p.setBrush(Qt::NoBrush);
        for (int i = 0; i < 8; ++i) {
            const double a = i * M_PI / 4;
            p.drawLine(e + QPointF(std::cos(a), std::sin(a)) * 10, e + QPointF(std::cos(a), std::sin(a)) * 15);
        }
    }
    if (m_modePlume)
        dessinerPlume(p);
    // marionnette : les épingles du calque choisi
    if (const Calque *ke = m_doc->calqueChoisi(); ke && !ke->epingles.isEmpty()) {
        const QTransform m = Rendu::matrice(*c, *ke, t) * v;
        // os : un trait de chaque épingle à son parent
        for (const Epingle &ep : ke->epingles)
            for (const Epingle &pa : ke->epingles)
                if (!ep.parent.isEmpty() && pa.position.id == ep.parent) {
                    const auto a = ep.position.a(t), b = pa.position.a(t);
                    p.setPen(QPen(QColor(255, 255, 255, 170), 4, Qt::SolidLine, Qt::RoundCap));
                    p.drawLine(m.map(QPointF(a.value(0), a.value(1))), m.map(QPointF(b.value(0), b.value(1))));
                }
        for (const Epingle &ep : ke->epingles) {
            const auto val = ep.position.a(t);
            const QPointF q = m.map(QPointF(val.value(0), val.value(1)));
            p.setPen(QPen(QColor(20, 20, 30), 1.5));
            p.setBrush(m_modeEpingles ? QColor(255, 201, 74) : QColor(255, 201, 74, 120));
            p.drawEllipse(q, m_modeEpingles ? 6 : 4, m_modeEpingles ? 6 : 4);
        }
        p.setBrush(Qt::NoBrush);
    }
    // calque de dessin : pelures d'oignon (dessin d'avant en rouge, d'après en vert) et trait en cours
    if (const Calque *kd = m_doc->calqueChoisi();
        kd && (kd->genre == Genre::Dessin || ((kd->genre == Genre::Image || kd->genre == Genre::Video) && kd->peindre))) {
        const QTransform m = Rendu::matrice(*c, *kd, t) * v;
        p.save();
        p.setClipRect(cadre);
        p.setTransform(m);
        if (kd->pelures && !m_joue) {
            const int i = kd->dessinA(t);
            const double tl = t - kd->debut;
            const bool ici = i >= 0 && std::abs(kd->dessins[i].temps - tl) < 0.5 / std::max(1.0, c->ips);
            const int avant = ici ? i - 1 : i;
            const int apres = i + 1;
            p.setOpacity(0.35);
            if (avant >= 0 && (ici || i < 0 || avant != i)) {
                const QColor rouge(232, 54, 111);
                if (avant != i || ici)
                    dessinerTraits(p, kd->dessins[avant].traits, &rouge);
            }
            if (apres < kd->dessins.size()) {
                const QColor vert(31, 181, 122);
                dessinerTraits(p, kd->dessins[apres].traits, &vert);
            }
            p.setOpacity(1);
        }
        if (m_dessine && !m_trait.isEmpty()) {
            Trait tr;
            tr.points = m_trait;
            tr.couleur = kd->gomme || kd->tampon ? QColor(255, 255, 255, 140) : kd->couleur;
            tr.epaisseur = kd->epaisseur_pinceau;
            dessinerTraits(p, {tr});
        }
        if (kd->tampon) {   // tampon : croix sur le point source (suit le pinceau pendant le trait)
            QPointF s = m_sourceTampon;
            if (m_dessine && !m_trait.isEmpty())
                s = m_trait.last() + (m_sourceNouvelle ? m_sourceTampon - m_trait.first() : kd->tampon_decalage);
            if (m_dessine || m_sourceNouvelle) {
                const double r = std::max(4.0, kd->epaisseur_pinceau / 2);
                p.setPen(QPen(QColor(255, 255, 255, 220), 0));
                p.setBrush(Qt::NoBrush);
                p.drawEllipse(s, r, r);
                p.drawLine(s - QPointF(r, 0), s + QPointF(r, 0));
                p.drawLine(s - QPointF(0, r), s + QPointF(0, r));
            }
        }
        p.restore();
    }
    for (const QString &id : m_doc->choisis()) {
        const Calque *k = c->calque(id);
        if (!k)
            continue;
        const QTransform m = Rendu::matrice(*c, *k, t) * v;
        const QRectF r = m_doc->rendu.contenu(m_doc->projet, *k, t);
        if (!r.isEmpty() && !m_modePlume) {         // plume : seuls les points du tracé (pas le cadre)
            p.setPen(QPen(accent, 1.5));
            p.drawPolygon(m.map(QPolygonF(r)));
            if (id == m_doc->choisi()) {
                p.setBrush(QColor(coul.panneau));
                const QPolygonF coins = m.map(QPolygonF(r));
                for (int i = 0; i < 4; ++i)
                    p.drawRect(QRectF(coins[i] - QPointF(4, 4), QSizeF(8, 8)));
                // poignée de rotation au-dessus du milieu du bord haut
                const QPointF haut = (coins[0] + coins[1]) / 2;
                const QPointF centre = m.map(r.center());
                QPointF dir = haut - centre;
                const double l = std::hypot(dir.x(), dir.y());
                if (l > 1) {
                    const QPointF rot = haut + dir / l * 24;
                    p.drawLine(haut, rot);
                    p.drawEllipse(rot, 5, 5);
                }
                p.setBrush(Qt::NoBrush);
            }
        }
        // point d'ancrage
        const QPointF a = m.map(QPointF(k->ancrage.a(t).value(0), k->ancrage.a(t).value(1)));
        p.setPen(QPen(accent, 1.5));
        p.drawEllipse(a, 5, 5);
        p.drawLine(a - QPointF(9, 0), a + QPointF(9, 0));
        p.drawLine(a - QPointF(0, 9), a + QPointF(0, 9));
        // trajectoire
        if (k->position.animee()) {
            const double t0 = k->position.cles.first().temps, t1 = k->position.cles.last().temps;
            QTransform parent;
            if (const Calque *pa = c->calque(k->parent))
                parent = Rendu::matrice(*c, *pa, t);
            QPainterPath chemin;
            const int n = std::max(2, int((t1 - t0) * c->ips));
            for (int i = 0; i <= n; ++i) {
                const auto pos = k->position.a(t0 + (t1 - t0) * i / n);
                const QPointF e = (parent * v).map(QPointF(pos.value(0), pos.value(1)));
                i ? chemin.lineTo(e) : chemin.moveTo(e);
                if (n < 400)
                    p.fillRect(QRectF(e - QPointF(1, 1), QSizeF(2, 2)), accent);
            }
            QColor trait = accent;
            trait.setAlpha(140);
            p.setPen(QPen(trait, 1, Qt::DashLine));
            p.drawPath(chemin);
            p.setPen(QPen(accent, 1.5));
            p.setBrush(QColor(coul.panneau));
            for (const ImageCle &cle : k->position.cles) {
                const QPointF e = (parent * v).map(QPointF(cle.valeur.value(0), cle.valeur.value(1)));
                if (id == m_doc->choisi() && cle.tangentes()) {   // poignées de la trajectoire
                    const QPointF base(cle.valeur.value(0), cle.valeur.value(1));
                    for (const QPointF &tg : {cle.tan_entree, cle.tan_sortie}) {
                        if (tg.isNull())
                            continue;
                        const QPointF h = (parent * v).map(base + tg);
                        p.drawLine(e, h);
                        p.drawEllipse(h, 4, 4);
                    }
                }
                p.drawRect(QRectF(e - QPointF(3.5, 3.5), QSizeF(7, 7)));
            }
            p.setBrush(Qt::NoBrush);
        }
    }
    dessinerPoignees3D(p);
    if (m_aides & Regles)
        dessinerRegles(p, v);
}

QString Visionneuse::calqueSous(QPointF ecran)
{
    const Composition *c = m_doc->comp();
    if (!c)
        return {};
    const double t = m_doc->temps();
    const QPointF pc = vue().inverted().map(ecran);
    for (const Calque &k : c->calques) {         // du haut vers le bas
        if (!k.visible || k.verrou || !k.actifA(t) || k.genre == Genre::Son)
            continue;
        const QRectF r = m_doc->rendu.contenu(m_doc->projet, k, t);
        if (r.isEmpty())
            continue;
        bool ok = false;
        const QPointF local = Rendu::matrice(*c, k, t).inverted(&ok).map(pc);
        if (ok && r.contains(local))
            return k.id;
    }
    return {};
}

QTransform Visionneuse::repereTrajet() const
{
    const Composition *c = m_doc->comp();
    const Calque *k = c ? c->calque(m_doc->choisi()) : nullptr;
    QTransform parent;
    if (k)
        if (const Calque *pa = c->calque(k->parent))
            parent = Rendu::matrice(*c, *pa, m_doc->temps());
    return parent * vue();
}

Visionneuse::Prise Visionneuse::priseSous(QPointF ecran, int *coin, bool courber)
{
    const Composition *c = m_doc->comp();
    const Calque *k = c ? c->calque(m_doc->choisi()) : nullptr;
    if (!k || k->verrou)
        return Prise::Aucune;
    const double t = m_doc->temps();
    if (k->position.animee() && k->position.cles.first().valeur.size() >= 2) {
        const QTransform rp = repereTrajet();
        for (int i = 0; i < k->position.cles.size(); ++i) {
            const ImageCle &cle = k->position.cles[i];
            const QPointF base(cle.valeur.value(0), cle.valeur.value(1));
            if (!cle.tan_sortie.isNull() && QLineF(rp.map(base + cle.tan_sortie), ecran).length() < 7) {
                m_cleTrajet = i;
                m_sens = 1;
                return Prise::Tangente;
            }
            if (!cle.tan_entree.isNull() && QLineF(rp.map(base + cle.tan_entree), ecran).length() < 7) {
                m_cleTrajet = i;
                m_sens = -1;
                return Prise::Tangente;
            }
        }
        // plusieurs clés au même endroit (boucle) : celle du moment d'abord
        int sous = -1;
        for (int i = 0; i < k->position.cles.size(); ++i) {
            const ImageCle &cle = k->position.cles[i];
            if (QLineF(rp.map(QPointF(cle.valeur.value(0), cle.valeur.value(1))), ecran).length() >= 7)
                continue;
            const bool ici = std::abs(cle.temps - t) * c->ips < 0.5;
            if (sous < 0 || ici)
                sous = i;
            if (ici)
                break;
        }
        if (sous >= 0) {
            // le calque est encore posé sur une clé d'un autre moment : on tire le calque (nouvelle image clé), pas l'ancienne clé
            const auto pos = k->position.a(t);
            const bool ici = std::abs(k->position.cles[sous].temps - t) * c->ips < 0.5;
            const bool calqueDessus = QLineF(rp.map(QPointF(pos.value(0), pos.value(1))), ecran).length() < 7;
            if (courber || ici || !calqueDessus) {
                m_cleTrajet = sous;
                return Prise::CleTrajet;
            }
        }
    }
    const QTransform m = Rendu::matrice(*c, *k, t) * vue();
    const QRectF r = m_doc->rendu.contenu(m_doc->projet, *k, t);
    if (r.isEmpty())
        return Prise::Aucune;
    const QPolygonF coins = m.map(QPolygonF(r));
    const QPointF haut = (coins[0] + coins[1]) / 2, centre = m.map(r.center());
    const QPointF dir = haut - centre;
    const double l = std::hypot(dir.x(), dir.y());
    if (l > 1 && QLineF(haut + dir / l * 24, ecran).length() < 9)
        return Prise::Rotation;
    for (int i = 0; i < 4; ++i)
        if (QLineF(coins[i], ecran).length() < 8) {
            *coin = i;
            return Prise::Coin;
        }
    if (coins.containsPoint(ecran, Qt::OddEvenFill))
        return Prise::Deplacer;
    return Prise::Aucune;
}

void Visionneuse::setEnregistrement(bool oui)
{
    m_modeEnreg = oui;
    if (!oui && m_enreg)
        finirEnregistrement();
    setCursor(oui ? Qt::CrossCursor : Qt::ArrowCursor);
}

void Visionneuse::commencerEnregistrement(QPointF ecran)
{
    const Composition *c = m_doc->comp();
    if (!c)
        return;
    QString id = calqueSous(ecran);
    if (id.isEmpty())
        id = m_doc->choisi();
    if (id.isEmpty())
        return;
    m_doc->choisir(id);
    const Calque *k = c->calque(id);
    if (!k || k->verrou)
        return;
    const double t0 = m_doc->temps();
    m_enregFin = std::min(k->sortie, c->duree);
    if (t0 >= m_enregFin - 1e-6)
        return;
    QTransform parent;
    if (const Calque *pa = c->calque(k->parent))
        parent = Rendu::matrice(*c, *pa, t0);
    m_inverseEnreg = (parent * vue()).inverted();
    m_valeurDepart = k->position.brut(t0);
    m_depart = m_sourisEnreg = ecran;
    m_idEnreg = id;
    m_enregT0 = t0;
    const QVector<double> v0 = m_valeurDepart;
    const double fin = m_enregFin;
    // une seule étape d'Annuler pour tout l'enregistrement
    m_doc->modifier(tr("Enregistrer un mouvement"), [&](Projet &p) {
        Composition *cc = p.composition(c->id);
        const int i = cc ? cc->indice(id) : -1;
        if (i < 0)
            return;
        Propriete &pos = cc->calques[i].position;
        pos.cles.erase(std::remove_if(pos.cles.begin(), pos.cles.end(),
                                      [&](const ImageCle &x) { return x.temps >= t0 - 1e-9 && x.temps <= fin + 1e-9; }),
                       pos.cles.end());
        pos.ajouterCle(t0, v0);
    }, QStringLiteral("enregistrer-mouvement"));
    m_enreg = true;
    m_horlogeEnreg.start();
    m_tickEnreg.setInterval(std::max(5, int(1000 / std::max(1.0, c->ips))));
    m_tickEnreg.start();
}

void Visionneuse::imageEnregistree()
{
    if (!m_enreg)
        return;
    const double t = std::min(m_enregFin, m_enregT0 + m_horlogeEnreg.elapsed() / 1000.0);
    const QPointF d = m_inverseEnreg.map(m_sourisEnreg) - m_inverseEnreg.map(m_depart);
    m_doc->allerA(t);
    m_doc->poserPropriete(m_idEnreg, QStringLiteral("position"), {m_valeurDepart.value(0) + d.x(), m_valeurDepart.value(1) + d.y()},
                          QStringLiteral("enregistrer-mouvement"));
    if (t >= m_enregFin - 1e-9)
        finirEnregistrement();
}

void Visionneuse::finirEnregistrement()
{
    if (!m_enreg)
        return;
    m_enreg = false;
    m_tickEnreg.stop();
    const Composition *c = m_doc->comp();
    if (!c)
        return;
    const QString id = m_idEnreg;
    const double t0 = m_enregT0, t1 = m_doc->temps();
    m_doc->modifier(tr("Enregistrer un mouvement"), [&](Projet &p) {
        Composition *cc = p.composition(c->id);
        const int i = cc ? cc->indice(id) : -1;
        if (i >= 0)
            simplifierCles(cc->calques[i].position, t0, t1, 3);
    }, QStringLiteral("enregistrer-mouvement"));
    m_doc->finGeste();
}

void Visionneuse::setEpingles(bool oui)
{
    m_modeEpingles = oui;
    setCursor(oui ? Qt::CrossCursor : Qt::ArrowCursor);
    update();
}

int Visionneuse::epingleSous(QPointF ecran) const
{
    const Composition *c = m_doc->comp();
    const Calque *k = const_cast<Document *>(m_doc)->calqueChoisi();
    if (!c || !k)
        return -1;
    const QTransform m = Rendu::matrice(*c, *k, m_doc->temps()) * vue();
    int r = -1;
    double meilleur = 10;
    for (int i = 0; i < k->epingles.size(); ++i) {
        const auto v = k->epingles[i].position.a(m_doc->temps());
        const double d = QLineF(m.map(QPointF(v.value(0), v.value(1))), ecran).length();
        if (d < meilleur) {
            meilleur = d;
            r = i;
        }
    }
    return r;
}

bool Visionneuse::calqueDessinChoisi(Qt::KeyboardModifiers m) const
{
    const Calque *k = m_doc->calqueChoisi();
    return k && (k->genre == Genre::Dessin || ((k->genre == Genre::Image || k->genre == Genre::Video) && k->peindre)) && k->visible &&
           !(m & (Qt::ControlModifier | Qt::AltModifier)) &&
           m_doc->choisis().size() == 1;
}

void Visionneuse::setConsultation(bool oui)
{
    m_consultation = oui;
    if (m_prise == Prise::Vue)
        unsetCursor();
    m_prise = Prise::Aucune;
}

void Visionneuse::setOutil(Outil o)
{
    m_outil = o;
    m_prise = Prise::Aucune;
    setCursor(o == Outil::Main ? Qt::OpenHandCursor : o == Outil::Choisir ? Qt::ArrowCursor : Qt::CrossCursor);
    emit outilChange();
    update();
}

void Visionneuse::zoomerSur(const QRectF &ecran)
{
    if (!m_doc->comp() || ecran.width() < 1 || ecran.height() < 1)
        return;
    const double z = m_zoom > 0 ? m_zoom : vue().m11();
    const QPointF milieu = vue().inverted().map(ecran.center());
    m_zoom = std::clamp(z * std::min(width() / ecran.width(), height() / ecran.height()), 0.02, 32.0);
    m_decalage += QPointF(width() / 2.0, height() / 2.0) - vue().map(milieu);
    emit zoomChange(m_zoom);
    update();
}

QPointF Visionneuse::coinZone(QPointF souris, Qt::KeyboardModifiers m) const
{
    if (m_outil == Outil::Zoom || !(m & Qt::ShiftModifier))
        return souris;
    const QPointF d = souris - m_depart;
    const double c = std::max(std::abs(d.x()), std::abs(d.y()));
    return m_depart + QPointF(d.x() < 0 ? -c : c, d.y() < 0 ? -c : c);
}

bool Visionneuse::dessineMasque() const
{
    const Calque *k = m_doc->comp() ? m_doc->calqueChoisi() : nullptr;
    return dessiner != Dessiner::Forme && k && k->genre != Genre::Son && k->genre != Genre::Camera && k->genre != Genre::Lumiere &&
           k->genre != Genre::Nul;
}

void Visionneuse::dessinerDansImage(const QRectF &ecran, bool ellipse)
{
    const Composition *c = m_doc->comp();
    if (!c || ecran.width() < 4 || ecran.height() < 4)
        return emit message(tr("Tirez dans l'image pour tracer (Maj : carré ou cercle)."));
    const QRectF r = vue().inverted().mapRect(ecran);
    const Calque *k = dessiner == Dessiner::Forme ? nullptr : m_doc->calqueChoisi();
    if (dessiner == Dessiner::Masque && !dessineMasque())
        return emit message(tr("Choisissez d'abord le calque qui recevra le masque."));
    if (k && (k->verrou || k->trois_d))
        return emit message(k->verrou ? tr("Ce calque est verrouillé.") : tr("Calque 3D : ajoutez son masque dans PROPRIÉTÉS."));
    if (dessineMasque()) {
        const QTransform inv = Rendu::matrice(*c, *k, m_doc->temps()).inverted();
        const QPointF zero = inv.map(QPointF(0, 0));
        Trace tr0 = ellipse ? traceEllipse(r) : traceRectangle(r);
        for (SousTrace &s : tr0)                                       // image -> repère du calque (points et poignées)
            for (PointTrace &p : s.points)
                p = {inv.map(p.p), inv.map(p.entree) - zero, inv.map(p.sortie) - zero};
        const QString id = k->id, nom = k->nom;
        m_doc->modifier(tr("Ajouter un masque"), [&](Projet &pj) {
            Calque &x = pj.composition(pj.active)->calques[pj.composition(pj.active)->indice(id)];
            Masque m;
            m.nom = tr("Masque %1").arg(x.masques.size() + 1);
            m.chemin.valeur = encoderTrace(tr0);
            m.contour = {QStringLiteral("contour"), {0}};
            m.opacite = {QStringLiteral("opacite"), {100}};
            m.expansion = {QStringLiteral("expansion"), {0}};
            x.masques.append(m);
        });
        emit message(tr("Masque ajouté au calque « %1 ».").arg(nom));
        return;
    }
    Calque n = motion::nouveauCalque(Genre::Forme, *c);
    n.nom = (ellipse ? tr("Ellipse %1") : tr("Rectangle %1")).arg(c->calques.size() + 1);
    n.forme = ellipse ? GenreForme::Ellipse : GenreForme::Rectangle;
    n.taille_forme.valeur = {r.width(), r.height()};
    n.position.valeur = {r.center().x(), r.center().y()};
    n.remplir = styleForme.remplir;
    n.couleur = styleForme.couleur;
    n.contourner = styleForme.contourner;
    n.couleur_contour = styleForme.couleur_contour;
    n.epaisseur.valeur = styleForme.epaisseur.valeur;
    n.arrondi.valeur = styleForme.arrondi.valeur;
    m_doc->modifier(tr("Nouvelle forme"), [&](Projet &pj) { pj.composition(pj.active)->calques.prepend(n); });
    m_doc->choisir(n.id);
    if (dessiner == Dessiner::Auto)
        emit message(tr("Nouvelle forme. Avec un calque choisi, ce serait un masque."));
}

void Visionneuse::tirerAncrage(QPointF ecran, bool libre)
{
    const Composition *c = m_doc->comp();
    const Calque *k = m_doc->calqueChoisi();
    if (!c || !k)
        return;
    const double t = m_doc->temps();
    const QTransform m = Rendu::matrice(*c, *k, t) * vue();
    QPointF q = m.inverted().map(ecran);
    const QRectF r = m_doc->rendu.contenu(m_doc->projet, *k, t);
    if (!libre && m_aides & Accrochage && !r.isEmpty()) {    // milieu, coins et milieux des bords
        double ecart = 10;
        const QPointF brut = q;
        for (double x : {r.left(), r.center().x(), r.right()})
            for (double y : {r.top(), r.center().y(), r.bottom()})
                if (const double d = QLineF(m.map(QPointF(x, y)), m.map(brut)).length(); d < ecart) {
                    ecart = d;
                    q = {x, y};
                }
    }
    const QString id = k->id;
    m_doc->modifier(tr("Déplacer le point d'ancrage"), [&](Projet &p) {
        Composition *cc = p.composition(p.active);
        if (const int i = cc->indice(id); i >= 0)
            deplacerAncrage(*cc, cc->calques[i], t, q);
    }, QStringLiteral("glisser-ancrage"));
}

void Visionneuse::mousePressEvent(QMouseEvent *e)
{
    if (appui3D(e))
        return;
    if (!m_consultation && m_outil != Outil::Choisir && e->button() == Qt::LeftButton && m_doc->comp()) {
        m_depart = m_coinZone = e->position();
        if (m_outil == Outil::Main) {
            m_prise = Prise::Vue;
            m_decalageDepart = m_decalage;
            setCursor(Qt::ClosedHandCursor);
        } else if (m_outil == Outil::Zoom || m_outil == Outil::Rectangle || m_outil == Outil::Ellipse) {
            m_prise = Prise::Zone;
        } else {
            if (m_outil == Outil::Rotation && !m_doc->calqueChoisi())
                m_doc->choisir(calqueSous(e->position()));
            const Calque *k = m_doc->calqueChoisi();
            if (k && !k->verrou && m_outil == Outil::Rotation) {     // tirer n'importe où : le calque tourne autour de son point d'ancrage
                const double t = m_doc->temps();
                m_valeurDepart = k->rotation.brut(t);
                const QPointF a = (Rendu::matrice(*m_doc->comp(), *k, t) * vue()).map(QPointF(k->ancrage.a(t).value(0), k->ancrage.a(t).value(1)));
                m_angleDepart = std::atan2(e->position().y() - a.y(), e->position().x() - a.x());
                m_prise = Prise::Rotation;
                return;
            }
            if (!k || k->verrou || k->trois_d) {
                emit message(!k ? tr("Choisissez d'abord un calque (outil Choisir : V).") : k->verrou ? tr("Ce calque est verrouillé.")
                                : tr("Calque 3D : réglez son point d'ancrage dans PROPRIÉTÉS."));
                return;
            }
            if (m_outil == Outil::Rotation)
                return;
            m_prise = Prise::Ancrage;
            tirerAncrage(e->position(), e->modifiers() & Qt::ControlModifier);
        }
        return;
    }
    if (m_consultation) {
        m_depart = e->position();
        m_decalageDepart = m_decalage;
        m_prise = Prise::Vue;
        setCursor(Qt::ClosedHandCursor);
        return;
    }
    if (e->button() == Qt::LeftButton && m_modePlume && !(e->modifiers() & Qt::ControlModifier) && plumeAppui(e))
        return;
    if (e->button() == Qt::LeftButton && m_modeEpingles && !(e->modifiers() & (Qt::ControlModifier | Qt::AltModifier))) {
        const bool attacher = e->modifiers() & Qt::ShiftModifier;
        const Composition *c = m_doc->comp();
        const Calque *k = m_doc->calqueChoisi();
        if (c && k && k->genre != Genre::Nul && k->genre != Genre::Son && k->genre != Genre::Camera && k->genre != Genre::Lumiere) {
            m_epingle = epingleSous(e->position());
            if (m_epingle < 0) {             // nouvelle épingle là où on clique
                const double t = m_doc->temps();
                const QPointF q = (Rendu::matrice(*c, *k, t) * vue()).inverted().map(e->position());
                QVector<QPointF> repos, vers;
                for (const Epingle &ep : k->epingles) {
                    const auto v = ep.position.a(t);
                    repos << ep.repos;
                    vers << QPointF(v.value(0), v.value(1));
                }
                const QPointF rp = reposDe(repos, vers, q);
                const QString id = k->id;
                QString parent;
                if (attacher)
                    for (const Epingle &x : k->epingles)
                        if (x.position.id == m_derniereEpingle)
                            parent = x.position.id;
                m_doc->modifier(tr("Planter une épingle"), [&](Projet &pj) {
                    Composition *cc = pj.composition(pj.active);
                    const int i = cc ? cc->indice(id) : -1;
                    if (i < 0)
                        return;
                    Calque &kk = cc->calques[i];
                    int n = 0;
                    for (const Epingle &x : kk.epingles)
                        n = std::max(n, x.position.id.mid(7).toInt());
                    Epingle ep;
                    ep.repos = rp;
                    ep.position = {QStringLiteral("epingle%1").arg(n + 1), {q.x(), q.y()}};
                    ep.parent = parent;
                    // calque déjà animé par ses épingles : la nouvelle reste à sa place pendant toute l'animation
                    kk.epingles.append(ep);
                });
                m_epingle = int(m_doc->calqueChoisi()->epingles.size()) - 1;
            }
            if (const Calque *kc = m_doc->calqueChoisi(); kc && m_epingle >= 0 && m_epingle < kc->epingles.size())
                m_derniereEpingle = kc->epingles[m_epingle].position.id;
            update();
            return;
        }
    }
    if (e->button() == Qt::LeftButton && !m_modeEnreg && (e->modifiers() & Qt::AltModifier) &&
        calqueDessinChoisi(e->modifiers() & ~Qt::AltModifier) && m_doc->calqueChoisi()->tampon) {
        // tampon de clonage : Alt + clic choisit le point source
        const Calque *k = m_doc->calqueChoisi();
        m_sourceTampon = (Rendu::matrice(*m_doc->comp(), *k, m_doc->temps()) * vue()).inverted().map(e->position());
        m_sourceNouvelle = true;
        update();
        return;
    }
    if (e->button() == Qt::LeftButton && !m_modeEnreg && calqueDessinChoisi(e->modifiers())) {
        // calque de dessin choisi : le bouton gauche dessine (Ctrl : choisir / déplacer comme d'habitude)
        const Composition *c = m_doc->comp();
        const Calque *k = m_doc->calqueChoisi();
        const QTransform inv = (Rendu::matrice(*c, *k, m_doc->temps()) * vue()).inverted();
        m_trait = {inv.map(e->position())};
        m_idDessin = k->id;
        m_dessine = true;
        update();
        return;
    }
    m_depart = e->position();
    if (m_modeEnreg && e->button() == Qt::LeftButton && !(e->modifiers() & Qt::AltModifier)) {
        commencerEnregistrement(e->position());
        return;
    }
    if (e->button() == Qt::MiddleButton || (e->button() == Qt::LeftButton && e->modifiers() & Qt::AltModifier)) {
        m_prise = Prise::Vue;
        m_decalageDepart = m_decalage;
        setCursor(Qt::ClosedHandCursor);
        return;
    }
    if (e->button() != Qt::LeftButton)
        return;
    if (m_aides & Regles && m_doc->comp() && (e->position().x() < REGLE || e->position().y() < REGLE)) {
        // tirer depuis une règle : un nouveau repère (règle du haut : horizontal ; règle de gauche : vertical)
        m_prise = Prise::Repere;
        m_repere = -1;
        m_repereVertical = e->position().x() < REGLE;
        m_placeRepere = -1e9;
        return;
    }
    m_prise = priseSous(e->position(), &m_coin, e->modifiers() & Qt::ControlModifier);
    if (m_prise == Prise::Aucune || m_prise == Prise::Deplacer) {
        bool vertical = false;
        if (const int i = m_aides & ReperesFixes ? -1 : repereSous(e->position(), &vertical); i >= 0) {
            m_prise = Prise::Repere;
            m_repere = i;
            m_repereVertical = vertical;
            m_placeRepere = vertical ? m_doc->comp()->reperes_v[i] : m_doc->comp()->reperes_h[i];
            return;
        }
    }
    if (m_prise == Prise::Aucune) {
        const QString id = calqueSous(e->position());
        // un des calques déjà choisis ensemble : ils bougeront ensemble
        if (id.isEmpty() || e->modifiers() & Qt::ControlModifier || !m_doc->choisis().contains(id))
            m_doc->choisir(id, e->modifiers() & Qt::ControlModifier);
        m_prise = id.isEmpty() ? Prise::Aucune : Prise::Deplacer;
    }
    Calque *k = m_doc->calqueChoisi();
    if (!k) {
        m_prise = Prise::Aucune;
        return;
    }
    const double t = m_doc->temps();
    if (m_prise == Prise::CleTrajet && m_cleTrajet < k->position.cles.size()) {
        const ImageCle &cle = k->position.cles[m_cleTrajet];
        m_valeurDepart = cle.valeur;
        // Ctrl : tirer des poignées depuis la clé (trajectoire en arc)
        m_poigneesNeuves = e->modifiers() & Qt::ControlModifier;
        if (m_poigneesNeuves) {
            m_prise = Prise::Tangente;
            m_sens = 1;
        }
        return;
    }
    if (m_prise == Prise::Tangente) {
        m_poigneesNeuves = false;
        return;
    }
    if (m_prise == Prise::Deplacer) {
        m_departs.clear();
        m_rectDepart = {};
        for (const Calque &x : m_doc->comp()->calques)
            // un enfant dont le parent bouge aussi le suit déjà
            if (m_doc->choisis().contains(x.id) && !x.verrou && !m_doc->choisis().contains(x.parent)) {
                m_departs.append({x.id, x.position.brut(t)});
                m_rectDepart |= placeCalque(m_doc->rendu, m_doc->projet, *m_doc->comp(), x, t);
            }
    }
    else if (m_prise == Prise::Coin)
        m_valeurDepart = k->echelle.brut(t);
    else if (m_prise == Prise::Rotation) {
        m_valeurDepart = k->rotation.brut(t);
        const QTransform m = Rendu::matrice(*m_doc->comp(), *k, t) * vue();
        const QPointF a = m.map(QPointF(k->ancrage.a(t).value(0), k->ancrage.a(t).value(1)));
        m_angleDepart = std::atan2(e->position().y() - a.y(), e->position().x() - a.x());
    }
}

void Visionneuse::mouseMoveEvent(QMouseEvent *e)
{
    if (glisse3D(e))
        return;
    if (m_consultation) {
        if (m_prise == Prise::Vue) {
            m_decalage = m_decalageDepart + (e->position() - m_depart);
            update();
        }
        return;
    }
    if (m_outil != Outil::Choisir && m_prise != Prise::Vue && m_prise != Prise::Rotation) {
        if (m_prise == Prise::Zone) {
            m_coinZone = coinZone(e->position(), e->modifiers());
            update();
        } else if (m_prise == Prise::Ancrage) {
            tirerAncrage(e->position(), e->modifiers() & Qt::ControlModifier);
        }
        return;
    }
    if (m_modePlume) {
        if (plumeGlisse(e))
            return;
        if (m_dessinePlume)
            update();                            // le segment qui suit la souris
    }
    if (m_epingle >= 0 && (e->buttons() & Qt::LeftButton)) {
        const Composition *c = m_doc->comp();
        const Calque *k = m_doc->calqueChoisi();
        if (c && k && m_epingle < k->epingles.size()) {
            const double t = m_doc->temps();
            const QPointF q = (Rendu::matrice(*c, *k, t) * vue()).inverted().map(e->position());
            bool squelette = false;
            for (const Epingle &x : k->epingles)
                squelette = squelette || !x.parent.isEmpty();
            if (!squelette) {
                m_doc->poserPropriete(k->id, k->epingles[m_epingle].position.id, {q.x(), q.y()}, "glisser-epingle");
            } else {                         // squelette : la chaîne suit en gardant la longueur des os
                QVector<QPointF> repos, pos;
                QVector<int> parents;
                for (const Epingle &x : k->epingles) {
                    const auto v = x.position.a(t);
                    repos << x.repos;
                    pos << QPointF(v.value(0), v.value(1));
                    int pa = -1;
                    for (int j = 0; j < k->epingles.size(); ++j)
                        if (!x.parent.isEmpty() && k->epingles[j].position.id == x.parent)
                            pa = j;
                    parents << pa;
                }
                const QVector<QPointF> np = tirerSquelette(repos, parents, pos, m_epingle, q);
                const QString id = k->id;
                m_doc->modifier(tr("Tirer le squelette"), [&](Projet &pj) {
                    Composition *cc = pj.composition(pj.active);
                    const int ic = cc ? cc->indice(id) : -1;
                    if (ic < 0)
                        return;
                    Calque &kk = cc->calques[ic];
                    for (int j = 0; j < kk.epingles.size() && j < np.size(); ++j)
                        if (QLineF(np[j], pos[j]).length() > 1e-6)
                            kk.epingles[j].position.poser(t, {np[j].x(), np[j].y()});
                }, QStringLiteral("glisser-epingle"));
            }
        }
        return;
    }
    if (m_dessine) {
        const Composition *c = m_doc->comp();
        const Calque *k = c ? c->calque(m_idDessin) : nullptr;
        if (k) {
            const QPointF q = (Rendu::matrice(*c, *k, m_doc->temps()) * vue()).inverted().map(e->position());
            if (QLineF(q, m_trait.last()).length() >= 0.75)
                m_trait << q;
            update();
        }
        return;
    }
    if (m_prise == Prise::Aucune && calqueDessinChoisi(e->modifiers())) {
        setCursor(Qt::CrossCursor);
        return;
    }
    if (m_enreg) {
        m_sourisEnreg = e->position();
        return;
    }
    if (m_prise == Prise::Repere) {
        const QPointF q = vue().inverted().map(e->position());
        const bool dehors = m_repereVertical ? e->position().x() < REGLE : e->position().y() < REGLE;
        const Composition *cr = m_doc->comp();
        m_placeRepere = dehors || !cr ? -1e9 : std::round(m_repereVertical ? q.x() : q.y());
        if (!dehors && cr && m_aides & Accrochage) {   // le milieu et les bords de l'image attirent aussi les repères
            const double taille = m_repereVertical ? cr->largeur : cr->hauteur;
            for (double x : {0.0, taille / 2, taille})
                if (std::abs(m_placeRepere - x) * vue().m11() < 6)
                    m_placeRepere = x;
        }
        setCursor(m_repereVertical ? Qt::SplitHCursor : Qt::SplitVCursor);
        update();
        return;
    }
    if (m_prise == Prise::Aucune) {
        int coin = 0;
        const Prise p = priseSous(e->position(), &coin, e->modifiers() & Qt::ControlModifier);
        bool vertical = false;
        if ((p == Prise::Aucune || p == Prise::Deplacer) && !(m_aides & ReperesFixes) && repereSous(e->position(), &vertical) >= 0) {
            setCursor(vertical ? Qt::SplitHCursor : Qt::SplitVCursor);
            return;
        }
        setCursor(p == Prise::Coin ? (coin % 2 ? Qt::SizeBDiagCursor : Qt::SizeFDiagCursor)
                  : p == Prise::Rotation ? Qt::CrossCursor
                  : p == Prise::Deplacer ? Qt::SizeAllCursor : Qt::ArrowCursor);
        return;
    }
    if (m_prise == Prise::Vue) {
        m_decalage = m_decalageDepart + (e->position() - m_depart);
        update();
        return;
    }
    Calque *k = m_doc->calqueChoisi();
    const Composition *c = m_doc->comp();
    if (!k || !c)
        return;
    const double t = m_doc->temps();
    const QString id = k->id;
    if (m_prise == Prise::CleTrajet || m_prise == Prise::Tangente) {
        const QTransform inv = repereTrajet().inverted();
        const int i = m_cleTrajet;
        const int sens = m_sens;
        const bool libre = m_prise == Prise::Tangente && (e->modifiers() & Qt::AltModifier);
        const QPointF souris = inv.map(e->position());
        const QPointF d = souris - inv.map(m_depart);
        const bool cle = m_prise == Prise::CleTrajet, neuves = m_poigneesNeuves;
        const QVector<double> depart = m_valeurDepart;
        const QString comp = c->id;
        m_doc->modifier(cle ? tr("Déplacer un point de la trajectoire") : tr("Courber la trajectoire"), [&](Projet &pj) {
            Composition *cc = pj.composition(comp);
            const int j = cc ? cc->indice(id) : -1;
            if (j < 0 || i >= cc->calques[j].position.cles.size())
                return;
            ImageCle &ic = cc->calques[j].position.cles[i];
            if (cle) {
                ic.valeur[0] = depart.value(0) + d.x();
                ic.valeur[1] = depart.value(1) + d.y();
                return;
            }
            const QPointF tg = souris - QPointF(ic.valeur.value(0), ic.valeur.value(1));
            QPointF &a = sens > 0 ? ic.tan_sortie : ic.tan_entree;
            QPointF &b = sens > 0 ? ic.tan_entree : ic.tan_sortie;
            a = tg;
            if (!libre) {                        // poignées alignées (courbe sans cassure) ; Alt : indépendantes
                const double lb = neuves || b.isNull() ? std::hypot(tg.x(), tg.y()) : std::hypot(b.x(), b.y());
                const double la = std::max(1e-9, std::hypot(tg.x(), tg.y()));
                b = -tg * (lb / la);
            }
        }, QStringLiteral("glisser-trajet"));
        return;
    }
    if (m_prise == Prise::Deplacer) {
        // déplacement de la souris dans la composition, collé à ce qui est proche, puis ramené dans le repère du parent
        const QTransform iv = vue().inverted();
        QPointF d = iv.map(e->position()) - iv.map(m_depart);
        bool ax = true, ay = true;
        if (e->modifiers() & Qt::ShiftModifier)          // Maj : seulement horizontal ou vertical
            (std::abs(d.x()) > std::abs(d.y())) ? (d.setY(0), ay = false) : (d.setX(0), ax = false);
        m_colleX.clear();
        m_colleY.clear();
        if (m_aides & Accrochage && !(e->modifiers() & Qt::ControlModifier) && !m_rectDepart.isEmpty()) // Ctrl : sans aimant
            d += accrocher(m_rectDepart.translated(d), ax, ay);
        for (const auto &[ident, depart] : std::as_const(m_departs)) {
            const Composition *cc = m_doc->comp();         // refait à chaque modification
            const Calque *x = cc ? cc->calque(ident) : nullptr;
            if (!x)
                continue;
            QTransform parent;
            if (const Calque *pa = cc->calque(x->parent))
                parent = Rendu::matrice(*cc, *pa, t);
            const QTransform inv = parent.inverted();
            const QPointF dp = inv.map(d) - inv.map(QPointF(0, 0));
            m_doc->poserPropriete(ident, "position", {depart.value(0) + dp.x(), depart.value(1) + dp.y()}, "glisser-position");
        }
    } else if (m_prise == Prise::Coin) {
        const QTransform m = Rendu::matrice(*c, *k, t) * vue();
        const QPointF a = m.map(QPointF(k->ancrage.a(t).value(0), k->ancrage.a(t).value(1)));
        const double d0 = std::max(1.0, QLineF(a, m_depart).length());
        const double f = QLineF(a, e->position()).length() / d0;
        if (e->modifiers() & Qt::ControlModifier) {      // Ctrl : largeur et hauteur séparées
            const QPointF z = m.map(QPointF(0, 0));
            QLineF ux(z, m.map(QPointF(1, 0))), uy(z, m.map(QPointF(0, 1)));
            auto part = [&](const QLineF &u, QPointF p) { return QPointF::dotProduct(p - a, QPointF(u.dx(), u.dy())) / std::max(1e-9, u.length()); };
            QVector<double> v = m_valeurDepart;
            for (int i = 0; i < 2 && i < v.size(); ++i)
                if (const double p0 = part(i ? uy : ux, m_depart); std::abs(p0) > 2)
                    v[i] *= part(i ? uy : ux, e->position()) / p0;
            if (std::all_of(v.cbegin(), v.cend(), [](double x) { return std::abs(x) > 0.1; }))
                m_doc->poserPropriete(id, "echelle", v, "glisser-echelle");
            return;
        }
        m_doc->poserPropriete(id, "echelle", {m_valeurDepart.value(0) * f, m_valeurDepart.value(1) * f},
                              "glisser-echelle");
    } else if (m_prise == Prise::Rotation) {
        const QTransform m = Rendu::matrice(*c, *k, t) * vue();
        const QPointF a = m.map(QPointF(k->ancrage.a(t).value(0), k->ancrage.a(t).value(1)));
        double angle = (std::atan2(e->position().y() - a.y(), e->position().x() - a.x()) - m_angleDepart) * 180 / M_PI;
        double r = m_valeurDepart.value(0) + angle;
        if (e->modifiers() & Qt::ShiftModifier)          // Maj : par pas de 15°
            r = std::round(r / 15) * 15;
        m_doc->poserPropriete(id, "rotation", {r}, "glisser-rotation");
    }
}

void Visionneuse::mouseReleaseEvent(QMouseEvent *e)
{
    if (relache3D())
        return;
    if (m_consultation) {
        unsetCursor();
        m_prise = Prise::Aucune;
        return;
    }
    if (m_outil != Outil::Choisir && m_prise != Prise::Aucune) {
        const Prise prise = m_prise;
        m_prise = Prise::Aucune;
        if (prise == Prise::Zone) {
            const QRectF r = QRectF(m_depart, coinZone(e->position(), e->modifiers())).normalized();
            if (m_outil != Outil::Zoom)
                dessinerDansImage(r, m_outil == Outil::Ellipse);
            else if (r.width() > 8 && r.height() > 8)
                zoomerSur(r);
            else
                zoomerEn(e->modifiers() & Qt::AltModifier ? 1 / 1.5 : 1.5, e->position());
        }
        setCursor(m_outil == Outil::Main ? Qt::OpenHandCursor : Qt::CrossCursor);
        m_doc->finGeste();
        update();
        return;
    }
    if (plumeRelache())
        return;
    if (m_epingle >= 0) {
        m_epingle = -1;
        m_doc->finGeste();
        return;
    }
    if (m_dessine) {
        m_dessine = false;
        const QString id = m_idDessin;
        const QVector<QPointF> pts = m_trait;
        m_trait.clear();
        const double t = m_doc->temps();
        m_doc->modifier(tr("Dessiner"), [&](Projet &pj) {
            Composition *cc = pj.composition(pj.active);
            const int i = cc ? cc->indice(id) : -1;
            if (i < 0)
                return;
            Calque &k = cc->calques[i];
            Trait tr;
            tr.points = pts;
            tr.couleur = k.couleur;
            tr.epaisseur = k.epaisseur_pinceau;
            tr.gomme = k.gomme;
            tr.douceur = k.douceur_pinceau;
            if (k.tampon) {
                // le décalage vient du dernier Alt + clic (il reste ensuite le même : traits alignés)
                if (m_sourceNouvelle && !pts.isEmpty())
                    k.tampon_decalage = m_sourceTampon - pts.first();
                tr.clone = true;
                tr.gomme = false;
                tr.decalage = k.tampon_decalage;
                tr.decalage_temps = k.tampon_temps;
            }
            k.dessinIci(t, cc->ips).traits << tr;
        });
        m_sourceNouvelle = false;
        oublier();
        update();
        return;
    }
    if (m_enreg) {
        finirEnregistrement();
        return;
    }
    if (m_prise == Prise::Vue)
        unsetCursor();
    if (m_prise == Prise::Repere) {
        const bool v = m_repereVertical;
        const int i = m_repere;
        const double place = m_placeRepere;
        const Composition *c = m_doc->comp();
        const double taille = !c ? 0 : v ? c->largeur : c->hauteur;
        const bool garder = place > -taille && place < 2 * taille;
        const QVector<double> avant = !c ? QVector<double>() : v ? c->reperes_v : c->reperes_h;
        if (c && (i >= 0 ? !garder || avant.value(i) != place : garder))
            m_doc->modifier(i < 0 ? tr("Ajouter un repère") : garder ? tr("Déplacer un repère") : tr("Enlever un repère"), [&](Projet &p) {
                QVector<double> &l = v ? p.composition(p.active)->reperes_v : p.composition(p.active)->reperes_h;
                if (i < 0)
                    l.append(place);
                else if (garder)
                    l[i] = place;
                else
                    l.removeAt(i);
            });
        m_repere = -1;
        unsetCursor();
    }
    m_colleX.clear();
    m_colleY.clear();
    m_prise = Prise::Aucune;
    m_doc->finGeste();
    update();
}

void Visionneuse::leaveEvent(QEvent *e)
{
    QWidget::leaveEvent(e);
    if (m_aides & Regles)
        update();
}

void Visionneuse::setAide(Aide a, bool oui)
{
    m_aides = oui ? m_aides | a : m_aides & ~a;
    QSettings().setValue("affichage/aides_placement", m_aides);
    update();
}

int Visionneuse::repereSous(QPointF ecran, bool *vertical) const
{
    const Composition *c = m_doc->comp();
    if (!c || !(m_aides & Regles))
        return -1;
    const QTransform v = vue();
    for (int i = 0; i < c->reperes_v.size(); ++i)
        if (std::abs(v.map(QPointF(c->reperes_v[i], 0)).x() - ecran.x()) < 4) {
            *vertical = true;
            return i;
        }
    for (int i = 0; i < c->reperes_h.size(); ++i)
        if (std::abs(v.map(QPointF(0, c->reperes_h[i])).y() - ecran.y()) < 4) {
            *vertical = false;
            return i;
        }
    return -1;
}

// bords et milieu de r, contre : bords et milieu de la composition, repères, tiers et autres calques
QPointF Visionneuse::accrocher(QRectF r, bool x, bool y)
{
    const Composition *c = m_doc->comp();
    if (!c)
        return {};
    QVector<double> lx{0, c->largeur / 2.0, double(c->largeur)}, ly{0, c->hauteur / 2.0, double(c->hauteur)};
    if (m_aides & Regles) {
        lx += c->reperes_v;
        ly += c->reperes_h;
    }
    if (m_aides & Tiers) {
        lx << c->largeur / 3.0 << c->largeur * 2 / 3.0;
        ly << c->hauteur / 3.0 << c->hauteur * 2 / 3.0;
    }
    const double t = m_doc->temps();
    for (const Calque &k : c->calques) {
        if (!k.visible || !k.actifA(t) || m_doc->choisis().contains(k.id))
            continue;
        if (const QRectF q = placeCalque(m_doc->rendu, m_doc->projet, *c, k, t); !q.isEmpty()) {
            lx << q.left() << q.center().x() << q.right();
            ly << q.top() << q.center().y() << q.bottom();
        }
    }
    const double tolerance = 7 / std::max(1e-6, vue().m11());
    auto coller = [&](const QVector<double> &lignes, std::initializer_list<double> bords, QVector<double> &colle) {
        double d = tolerance;
        for (double b : bords)
            for (double l : lignes)
                if (std::abs(l - b) < std::abs(d))
                    d = l - b;
        if (std::abs(d) >= tolerance)
            return 0.0;
        for (double b : bords)
            for (double l : lignes)
                if (std::abs(b + d - l) < 0.01 && !colle.contains(l))
                    colle << l;
        return d;
    };
    return {x ? coller(lx, {r.center().x(), r.left(), r.right()}, m_colleX) : 0.0, y ? coller(ly, {r.center().y(), r.top(), r.bottom()}, m_colleY) : 0.0};
}

void Visionneuse::dessinerAides(QPainter &p, const QTransform &v, const QRectF &cadre)
{
    const Composition *c = m_doc->comp();
    p.save();
    p.setRenderHint(QPainter::Antialiasing, false);
    auto ligne = [&](bool vertical, double place, const QColor &coul, bool partout) {
        const QPointF e = v.map(QPointF(place, place));
        p.setPen(QPen(coul, 1));
        if (vertical)
            p.drawLine(QLineF(e.x(), partout ? 0 : cadre.top(), e.x(), partout ? height() : cadre.bottom()));
        else
            p.drawLine(QLineF(partout ? 0 : cadre.left(), e.y(), partout ? width() : cadre.right(), e.y()));
    };
    if (m_aides & Tiers)
        for (int i = 1; i < 3; ++i) {
            ligne(true, c->largeur * i / 3.0, QColor(255, 255, 255, 110), false);
            ligne(false, c->hauteur * i / 3.0, QColor(255, 255, 255, 110), false);
        }
    if (m_aides & Securite)   // 90 % : l'action ; 80 % : les textes
        for (double part : {0.9, 0.8}) {
            const double l = c->largeur * part, h = c->hauteur * part;
            p.setPen(QPen(QColor(255, 255, 255, 150), 1, part > 0.85 ? Qt::SolidLine : Qt::DashLine));
            p.drawRect(v.mapRect(QRectF((c->largeur - l) / 2, (c->hauteur - h) / 2, l, h)));
        }
    if (m_aides & Regles) {
        const QColor bleu(0, 190, 255);
        for (int i = 0; i < c->reperes_v.size(); ++i)
            if (!(m_prise == Prise::Repere && m_repereVertical && i == m_repere))
                ligne(true, c->reperes_v[i], bleu, true);
        for (int i = 0; i < c->reperes_h.size(); ++i)
            if (!(m_prise == Prise::Repere && !m_repereVertical && i == m_repere))
                ligne(false, c->reperes_h[i], bleu, true);
        if (m_prise == Prise::Repere && m_placeRepere > -1e8)
            ligne(m_repereVertical, m_placeRepere, QColor(255, 220, 60), true);
    }
    for (double x : std::as_const(m_colleX))
        ligne(true, x, QColor(255, 60, 200), true);
    for (double y : std::as_const(m_colleY))
        ligne(false, y, QColor(255, 60, 200), true);
    p.restore();
}

void Visionneuse::dessinerRegles(QPainter &p, const QTransform &v)
{
    const auto &co = theme::courantes();
    p.save();
    p.setRenderHint(QPainter::Antialiasing, false);
    p.fillRect(0, 0, width(), REGLE, QColor(co.panneau));
    p.fillRect(0, 0, REGLE, height(), QColor(co.panneau));
    QFont f = p.font();
    f.setPixelSize(9);
    p.setFont(f);
    // un nombre tous les 60 pixels d'écran au moins : 1, 2, 5, 10, 20, 50…
    const double z = std::max(1e-6, v.m11());
    double pas = 1;
    while (pas * z < 60)
        pas *= QString::number(pas).startsWith(QLatin1Char('2')) ? 2.5 : 2;
    const QTransform inv = v.inverted();
    for (int axe = 0; axe < 2; ++axe) {
        const int longueur = axe ? height() : width();
        const QPointF a = inv.map(QPointF(REGLE, REGLE)), b = inv.map(QPointF(width(), height()));
        const double d = axe ? a.y() : a.x(), fin = axe ? b.y() : b.x();
        for (double x = std::floor(d / pas) * pas; x <= fin; x += pas / 5) {
            const QPointF e = v.map(QPointF(x, x));
            const double q = axe ? e.y() : e.x();
            if (q < REGLE || q > longueur)
                continue;
            const bool grand = std::abs(x / pas - std::round(x / pas)) < 1e-6;
            const int h = grand ? REGLE - 2 : 4;
            p.setPen(QColor(grand ? co.discret : co.bordure));
            if (axe)
                p.drawLine(QLineF(REGLE - h, q, REGLE, q));
            else
                p.drawLine(QLineF(q, REGLE - h, q, REGLE));
            if (!grand)
                continue;
            p.setPen(QColor(co.texte));
            const QString t = QString::number(std::lround(x));
            if (axe) {
                p.save();
                p.translate(9, q + 2);
                p.rotate(90);
                p.drawText(0, 0, t);
                p.restore();
            } else {
                p.drawText(QPointF(q + 2, 9), t);
            }
        }
    }
    if (m_souris.x() >= 0) {                 // place de la souris
        p.setPen(QColor(co.accent));
        p.drawLine(QLineF(m_souris.x(), 0, m_souris.x(), REGLE));
        p.drawLine(QLineF(0, m_souris.y(), REGLE, m_souris.y()));
    }
    p.fillRect(0, 0, REGLE, REGLE, QColor(co.panneau));
    p.setPen(QColor(co.bordure));
    p.drawLine(REGLE, REGLE, width(), REGLE);
    p.drawLine(REGLE, REGLE, REGLE, height());
    p.restore();
}

void Visionneuse::mouseDoubleClickEvent(QMouseEvent *e)
{
    if (m_vue3d != Vue3D::Camera)
        return mousePressEvent(e);
    // double-clic sur un point de la trajectoire : poignées enlevées (trait droit)
    int coin = 0;
    if (priseSous(e->position(), &coin, true) != Prise::CleTrajet)
        return;
    const Calque *k = m_doc->calqueChoisi();
    const Composition *c = m_doc->comp();
    if (!k || !c)
        return;
    const QString id = k->id, comp = c->id;
    const int i = m_cleTrajet;
    m_doc->modifier(tr("Trajectoire droite"), [&](Projet &pj) {
        Composition *cc = pj.composition(comp);
        const int j = cc ? cc->indice(id) : -1;
        if (j >= 0 && i < cc->calques[j].position.cles.size()) {
            cc->calques[j].position.cles[i].tan_entree = {};
            cc->calques[j].position.cles[i].tan_sortie = {};
        }
    });
    m_doc->finGeste();
    m_prise = Prise::Aucune;
}

void Visionneuse::wheelEvent(QWheelEvent *e)
{
    if (e->modifiers() & Qt::ShiftModifier && calqueDessinChoisi({}) && e->angleDelta().y()) {   // Maj : taille du pinceau
        const QString id = m_doc->choisi();
        double n = m_doc->calqueChoisi()->epaisseur_pinceau;
        n = std::clamp(std::round(e->angleDelta().y() > 0 ? std::max(n + 1, n * 1.15) : std::min(n - 1, n / 1.15)), 1.0, 1000.0);
        m_doc->modifier(tr("Taille du pinceau"), [&](Projet &p) {
            Composition *c = p.composition(p.active);
            c->calques[c->indice(id)].epaisseur_pinceau = n;
        }, QStringLiteral("taille-pinceau"));
        emit message(tr("Pinceau : %1 pixels").arg(n));
        return;
    }
    if (e->angleDelta().y())
        zoomerEn(e->angleDelta().y() > 0 ? 1.15 : 1 / 1.15, e->position());
}

void Visionneuse::zoomer(double facteur)
{
    zoomerEn(facteur, m_souris.x() >= 0 ? m_souris : QPointF(width() / 2.0, height() / 2.0));
}

double Visionneuse::ecartZoom(QPointF souris)
{
    const QPointF avant = vue().inverted().map(souris);
    double ecart = 0;
    for (const double f : {1.25, 1.25, 1 / 1.25}) {
        zoomer(f);
        ecart = std::max(ecart, QLineF(vue().map(avant), souris).length());
    }
    return ecart;
}

void Visionneuse::zoomerEn(double f, QPointF ecran)
{
    const Composition *c = m_doc->comp();
    if (!c)
        return;
    if (m_vue3d != Vue3D::Camera)
        return roulette3D(f, ecran);
    const double z = m_zoom > 0 ? m_zoom : vue().m11();
    // garder sous la souris le même point de la composition
    const QPointF avant = vue().inverted().map(ecran);
    m_zoom = std::clamp(z * f, 0.02, 32.0);
    const QPointF apres = vue().map(avant);
    m_decalage += ecran - apres;
    emit zoomChange(m_zoom);
    update();
}

void Visionneuse::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Escape && m_outil != Outil::Choisir)
        return setOutil(Outil::Choisir);
    if (plumeTouche(e))
        return;
    // flèches : les calques choisis bougent d'un pixel (Maj : dix)
    const double n = e->modifiers() & Qt::ShiftModifier ? 10 : 1;
    const QPointF d = e->key() == Qt::Key_Left ? QPointF(-n, 0) : e->key() == Qt::Key_Right ? QPointF(n, 0)
                    : e->key() == Qt::Key_Up ? QPointF(0, -n) : e->key() == Qt::Key_Down ? QPointF(0, n) : QPointF();
    if (!d.isNull() && !(e->modifiers() & (Qt::AltModifier | Qt::ControlModifier)) && !m_doc->choisis().isEmpty() && m_doc->comp()) {
        const QStringList ids = m_doc->choisis();
        m_doc->modifier(tr("Déplacer"), [&](Projet &p) {
            Composition *c = p.composition(p.active);
            for (Calque &k : c->calques)
                if (ids.contains(k.id) && !k.verrou && !ids.contains(k.parent))
                    pousserCalque(*c, k, m_doc->temps(), d);
        }, QStringLiteral("fleches"));
        return;
    }
    QWidget::keyPressEvent(e);
}

bool Visionneuse::event(QEvent *e)
{
    if (e->type() == QEvent::MouseMove) {
        m_souris = static_cast<QMouseEvent *>(e)->position();
        if (m_aides & Regles)                // la souris est suivie sur les règles
            update(0, 0, width(), REGLE + 1), update(0, 0, REGLE + 1, height());
    }
    else if (e->type() == QEvent::Leave)
        m_souris = {-1, -1};
    // plume : Entrée, Échap et Suppr restent à la visionneuse (pas aux raccourcis de la fenêtre)
    if (e->type() == QEvent::ShortcutOverride && m_modePlume) {
        const int k = static_cast<QKeyEvent *>(e)->key();
        if (k == Qt::Key_Return || k == Qt::Key_Enter || k == Qt::Key_Escape ||
            ((k == Qt::Key_Delete || k == Qt::Key_Backspace) && m_pointPlume >= 0)) {
            e->accept();
            return true;
        }
    }
    return QWidget::event(e);
}

void Visionneuse::resizeEvent(QResizeEvent *)
{
    update();
}
