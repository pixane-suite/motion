#include "journal_bord.h"
#include "visionneuse.h"
#include "marionnette.h"

#include "document.h"
#include "theme.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

using namespace motion;

Visionneuse::Visionneuse(Document *doc, QWidget *parent) : QWidget(parent), m_doc(doc)
{
    setMouseTracking(true);
    setMinimumSize(200, 120);
    connect(&m_tickEnreg, &QTimer::timeout, this, &Visionneuse::imageEnregistree);
    setFocusPolicy(Qt::ClickFocus);
    connect(doc, &Document::change, this, [this] {
        oublier();
        if (m_joue)             // modifié pendant la lecture : calcul repris avec le projet modifié
            lecture(true);
        update();
    });
    connect(doc, &Document::tempsChange, this, qOverload<>(&QWidget::update));
    connect(doc, &Document::selectionChange, this, qOverload<>(&QWidget::update));
    connect(doc, &Document::compositionChange, this, [this] { m_zoom = 0; m_decalage = {}; oublier(); update(); });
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
    m_zoom = 0;
    m_decalage = {};
    emit zoomChange(0);
    update();
}

void Visionneuse::setZoom(double z)
{
    m_zoom = z;
    emit zoomChange(z);
    update();
}

void Visionneuse::oublier()
{
    m_cache.clear();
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
        update();
        return;
    }
    if (!m_joue) {
        m_derniere = imageCourante();
        m_horlogeLecture.start();
        m_montrees = 0;
        m_numeroMontre = -1;
        m_joue = true;
    }
    if (qEnvironmentVariableIsSet("PIXANE_SANS_AVANCE"))   // essais : comparer avec le calcul dans la fenêtre
        return;
    m_avance.demarrer(m_doc->projet, m_doc->projet.active, qint64(c->image(m_doc->temps())), m_qualite,
                      [r = &m_doc->rendu](const QString &f, double t) { return r->imageVideo(f, t); });
}

QTransform Visionneuse::vue() const
{
    const Composition *c = m_doc->comp();
    if (!c)
        return {};
    double z = m_zoom;
    if (z <= 0)
        z = std::min((width() - 24.0) / c->largeur, (height() - 24.0) / c->hauteur);
    z = std::max(z, 0.01);
    QTransform t;
    t.translate(width() / 2.0 + m_decalage.x(), height() / 2.0 + m_decalage.y());
    t.scale(z, z);
    t.translate(-c->largeur / 2.0, -c->hauteur / 2.0);
    return t;
}

QImage Visionneuse::imageCourante()
{
    const Composition *c = m_doc->comp();
    if (!c)
        return {};
    const qint64 n = qint64(c->image(m_doc->temps()));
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
    const QImage img = m_doc->rendu.image(m_doc->projet, *c, m_doc->temps(), m_qualite);
    m_cache.insert(n, img);
    return img;
}

void Visionneuse::paintEvent(QPaintEvent *)
{
    const auto &coul = theme::courantes();
    QPainter p(this);
    p.fillRect(rect(), QColor(coul.canevas));
    const Composition *c = m_doc->comp();
    if (!c)
        return;
    const QTransform v = vue();
    const QRectF cadre = v.mapRect(QRectF(0, 0, c->largeur, c->hauteur));
    // damier sous la composition (transparence visible si le fond l'est)
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(cadre, imageCourante());
    p.setPen(QPen(QColor(coul.bordure), 1));
    p.setBrush(Qt::NoBrush);
    p.drawRect(cadre.adjusted(-0.5, -0.5, 0.5, 0.5));

    // calques choisis : cadre, point d'ancrage, poignées ; trajectoire de la position
    p.setRenderHint(QPainter::Antialiasing);
    const QColor accent(coul.accent);
    const double t = m_doc->temps();
    // lumières 3D : un soleil à leur place, un trait pointillé vers le point visé
    for (const Calque &kl : c->calques) {
        if (kl.genre != Genre::Lumiere || !kl.visible || !kl.actifA(t))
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

Visionneuse::Prise Visionneuse::priseSous(QPointF ecran, int *coin)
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
        for (int i = 0; i < k->position.cles.size(); ++i) {
            const ImageCle &cle = k->position.cles[i];
            if (QLineF(rp.map(QPointF(cle.valeur.value(0), cle.valeur.value(1))), ecran).length() < 7) {
                m_cleTrajet = i;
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

void Visionneuse::mousePressEvent(QMouseEvent *e)
{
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
    m_prise = priseSous(e->position(), &m_coin);
    if (m_prise == Prise::Aucune) {
        const QString id = calqueSous(e->position());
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
        if (e->modifiers() & Qt::ControlModifier) {
            m_prise = Prise::Tangente;
            m_sens = 1;
        }
        return;
    }
    if (m_prise == Prise::Tangente)
        return;
    if (m_prise == Prise::Deplacer)
        m_valeurDepart = k->position.brut(t);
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
    if (m_consultation) {
        if (m_prise == Prise::Vue) {
            m_decalage = m_decalageDepart + (e->position() - m_depart);
            update();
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
    if (m_prise == Prise::Aucune) {
        int coin = 0;
        const Prise p = priseSous(e->position(), &coin);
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
        const bool cle = m_prise == Prise::CleTrajet;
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
                const double lb = b.isNull() ? std::hypot(tg.x(), tg.y()) : std::hypot(b.x(), b.y());
                const double la = std::max(1e-9, std::hypot(tg.x(), tg.y()));
                b = -tg * (lb / la);
            }
        }, QStringLiteral("glisser-trajet"));
        return;
    }
    if (m_prise == Prise::Deplacer) {
        // déplacement de la souris, ramené dans le repère du parent
        QTransform parent;
        if (const Calque *pa = c->calque(k->parent))
            parent = Rendu::matrice(*c, *pa, t);
        const QTransform inv = (parent * vue()).inverted();
        QPointF d = inv.map(e->position()) - inv.map(m_depart);
        if (e->modifiers() & Qt::ShiftModifier)          // Maj : seulement horizontal ou vertical
            (std::abs(d.x()) > std::abs(d.y())) ? d.setY(0) : d.setX(0);
        m_doc->poserPropriete(id, "position", {m_valeurDepart.value(0) + d.x(), m_valeurDepart.value(1) + d.y()},
                              "glisser-position");
    } else if (m_prise == Prise::Coin) {
        const QTransform m = Rendu::matrice(*c, *k, t) * vue();
        const QPointF a = m.map(QPointF(k->ancrage.a(t).value(0), k->ancrage.a(t).value(1)));
        const double d0 = std::max(1.0, QLineF(a, m_depart).length());
        const double f = QLineF(a, e->position()).length() / d0;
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

void Visionneuse::mouseReleaseEvent(QMouseEvent *)
{
    if (m_consultation) {
        unsetCursor();
        m_prise = Prise::Aucune;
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
    m_prise = Prise::Aucune;
    m_doc->finGeste();
}

void Visionneuse::mouseDoubleClickEvent(QMouseEvent *e)
{
    // double-clic sur un point de la trajectoire : poignées enlevées (trait droit)
    int coin = 0;
    if (priseSous(e->position(), &coin) != Prise::CleTrajet)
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
    if (plumeTouche(e))
        return;
    QWidget::keyPressEvent(e);
}

bool Visionneuse::event(QEvent *e)
{
    if (e->type() == QEvent::MouseMove)
        m_souris = static_cast<QMouseEvent *>(e)->position();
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
