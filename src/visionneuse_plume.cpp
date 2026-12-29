// Visionneuse : outil plume (tracés de Bézier des formes libres et des masques). Voir trace.h.
//   clic : un point ; clic-glisser : un point lisse (poignées) ; clic sur le premier point : tracé fermé ;
//   Entrée / Échap : tracé laissé ouvert ; clic sur un point : le choisir et le déplacer ; tirer une poignée : la courbe
//   (Alt : poignées indépendantes) ; Alt + clic sur un point : lisse / angle vif ; clic sur le tracé : un point de plus ;
//   Suppr : enlever le point choisi. Sans calque choisi : nouvelle forme ; sur un autre calque : nouveau masque.
#include "visionneuse.h"

#include "document.h"
#include "rendu.h"
#include "theme.h"
#include "trace.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>

#include <cmath>

using namespace motion;

namespace {

bool calqueVisuel(const Calque &k)
{
    return k.genre != Genre::Nul && k.genre != Genre::Son && k.genre != Genre::Camera && k.genre != Genre::Lumiere &&
           k.genre != Genre::Ajustement && k.genre != Genre::Modele;
}

bool formeLibre(const Calque &k)
{
    return k.genre == Genre::Forme && k.forme == GenreForme::Trace;
}

} // namespace

void Visionneuse::setPlume(bool oui)
{
    m_modePlume = oui;
    m_dessinePlume = false;
    m_pointPlume = -1;
    setCursor(oui ? Qt::CrossCursor : Qt::ArrowCursor);
    update();
    emit plumeChange();
}

Visionneuse::EtatPlume Visionneuse::etatPlume() const
{
    EtatPlume e;
    const CiblePlume c = ciblePlume();
    e.prop = c.prop;
    e.enCours = m_dessinePlume;
    const Trace t = tracePlume(c);
    if (m_sousPlume >= 0 && m_sousPlume < t.size()) {
        e.point = m_pointPlume >= 0 && m_pointPlume < t[m_sousPlume].points.size();
        e.ferme = t[m_sousPlume].ferme;
    }
    return e;
}

void Visionneuse::commanderPlume(CommandePlume c)
{
    const int s = m_sousPlume, i = m_pointPlume;
    if (c == CommandePlume::Finir || c == CommandePlume::Enlever) {      // comme Entrée et Suppr dans l'image
        QKeyEvent e(QEvent::KeyPress, c == CommandePlume::Finir ? Qt::Key_Return : Qt::Key_Delete, Qt::NoModifier);
        plumeTouche(&e);
    } else if (c == CommandePlume::Fermer) {
        ecrirePlume(tr("Fermer le tracé"), [s](Trace &x) {
            if (s >= 0 && s < x.size() && x[s].points.size() >= 2)
                x[s].ferme = !x[s].ferme;
        }, true);
        m_dessinePlume = false;
    } else {
        ecrirePlume(tr("Point lisse / angle vif"), [s, i](Trace &x) {
            if (s >= 0 && s < x.size() && i >= 0 && i < x[s].points.size())
                rendreLisse(x[s], i);
        }, false);
    }
    m_doc->finGeste();
    oublier();
    update();
    emit plumeChange();
}

Visionneuse::CiblePlume Visionneuse::ciblePlume() const
{
    const Calque *k = const_cast<Document *>(m_doc)->calqueChoisi();
    if (!k || m_doc->choisis().size() != 1)
        return {};
    if (formeLibre(*k))
        return {k->id, QStringLiteral("chemin")};
    if (!calqueVisuel(*k) || k->masques.isEmpty())
        return {};
    const int i = (m_calquePlume == k->id && m_masquePlume >= 0 && m_masquePlume < k->masques.size()) ? m_masquePlume
                                                                                                       : int(k->masques.size()) - 1;
    return {k->id, QStringLiteral("masque%1/chemin").arg(i)};
}

int Visionneuse::masqueEnTrace() const
{
    const Composition *co = m_dessinePlume && !m_joue ? m_doc->comp() : nullptr;
    const Calque *k = co ? co->calque(m_calquePlume) : nullptr;
    if (!k || m_masquePlume < 0 || m_masquePlume >= k->masques.size() || !ciblePlume().prop.startsWith(QLatin1String("masque")))
        return -1;
    const Trace t = decoderTrace(k->masques[m_masquePlume].chemin.brut(m_doc->temps()));
    return t.size() == 1 && !t[0].ferme ? m_masquePlume : -1;
}

Trace Visionneuse::tracePlume(const CiblePlume &c) const
{
    const Composition *co = m_doc->comp();
    const Calque *k = co ? co->calque(c.calque) : nullptr;
    if (!k)
        return {};
    Calque copie = *k;
    const Propriete *p = proprieteParChemin(copie, c.prop);
    return p ? decoderTrace(p->brut(m_doc->temps())) : Trace{};
}

QTransform Visionneuse::reperePlume(const CiblePlume &c) const
{
    const Composition *co = m_doc->comp();
    const Calque *k = co ? co->calque(c.calque) : nullptr;
    return k ? Rendu::matrice(*co, *k, m_doc->temps()) * vue() : vue();
}

// structure : le changement touche toutes les images clés (même nombre de points partout) ;
// sinon seulement la valeur au temps courant (une clé si le tracé est animé)
void Visionneuse::ecrirePlume(const QString &nom, const std::function<void(Trace &)> &f, bool structure,
                              const QString &fusion)
{
    const CiblePlume c = ciblePlume();
    if (!c.ok())
        return;
    const double t = m_doc->temps();
    m_doc->modifier(nom, [&](Projet &pj) {
        Composition *cc = pj.composition(pj.active);
        const int i = cc ? cc->indice(c.calque) : -1;
        if (i < 0)
            return;
        Propriete *p = proprieteParChemin(cc->calques[i], c.prop);
        if (!p)
            return;
        if (structure) {
            Trace v = decoderTrace(p->valeur);
            f(v);
            p->valeur = encoderTrace(v);
            for (ImageCle &k : p->cles) {
                Trace x = decoderTrace(k.valeur);
                f(x);
                k.valeur = encoderTrace(x);
            }
        } else {
            Trace v = decoderTrace(p->brut(t));
            f(v);
            p->poser(t, encoderTrace(v));
        }
    }, fusion);
}

bool Visionneuse::plumeAppui(QMouseEvent *e)
{
    const Composition *c = m_doc->comp();
    if (!c)
        return false;
    const QPointF ecran = e->position();
    const bool alt = e->modifiers() & Qt::AltModifier;
    CiblePlume cible = ciblePlume();
    Calque *k = m_doc->calqueChoisi();
    // un autre masque du calque, sous la souris : il devient celui qu'on modifie
    if (k && !formeLibre(*k) && calqueVisuel(*k) && !m_dessinePlume) {
        const QTransform m = Rendu::matrice(*c, *k, m_doc->temps()) * vue();
        for (int i = 0; i < k->masques.size(); ++i) {
            const Trace trc = decoderTrace(k->masques[i].chemin.brut(m_doc->temps()));
            bool pres = false;
            for (const SousTrace &s : trc) {
                double u = 0;
                for (const PointTrace &p : s.points)
                    pres = pres || QLineF(m.map(p.p), ecran).length() < 8;
                SousTrace sf = s;
                sf.ferme = true;
                QTransform inv = m.inverted();
                const double dmax = 6 / std::max(1e-6, std::sqrt(std::abs(m.determinant())));
                pres = pres || segmentProche(sf, inv.map(ecran), dmax, &u) >= 0;
            }
            if (pres) {
                if (m_calquePlume != k->id || m_masquePlume != i)
                    m_pointPlume = -1;
                m_calquePlume = k->id;
                m_masquePlume = i;
                cible = ciblePlume();
                break;
            }
        }
    }
    const QTransform m = reperePlume(cible);
    const QPointF q = m.inverted().map(ecran);
    Trace trc = cible.ok() ? tracePlume(cible) : Trace{};

    if (cible.ok()) {
        // poignées du point choisi
        if (m_sousPlume >= 0 && m_sousPlume < trc.size() && m_pointPlume >= 0 && m_pointPlume < trc[m_sousPlume].points.size()) {
            const PointTrace &p = trc[m_sousPlume].points[m_pointPlume];
            if (!p.sortie.isNull() && QLineF(m.map(p.p + p.sortie), ecran).length() < 7) {
                m_prisePlume = PrisePlume::Sortie;
                return true;
            }
            if (!p.entree.isNull() && QLineF(m.map(p.p + p.entree), ecran).length() < 7) {
                m_prisePlume = PrisePlume::Entree;
                return true;
            }
        }
        // un point
        for (int s = 0; s < trc.size(); ++s)
            for (int i = 0; i < trc[s].points.size(); ++i) {
                if (QLineF(m.map(trc[s].points[i].p), ecran).length() >= 7)
                    continue;
                if (m_dessinePlume && s == m_sousPlume && i == 0 && trc[s].points.size() >= 2) {   // fermer
                    ecrirePlume(tr("Fermer le tracé"), [s](Trace &x) { if (s < x.size()) x[s].ferme = true; }, true);
                    m_dessinePlume = false;
                    m_pointPlume = 0;
                    m_prisePlume = PrisePlume::Aucune;
                    update();
                    return true;
                }
                m_sousPlume = s;
                m_pointPlume = i;
                if (alt) {
                    ecrirePlume(tr("Point lisse / angle vif"), [s, i](Trace &x) {
                        if (s < x.size()) rendreLisse(x[s], i);
                    }, false);
                    m_doc->finGeste();
                    m_prisePlume = PrisePlume::Aucune;
                } else {
                    m_prisePlume = PrisePlume::Point;
                }
                update();
                return true;
            }
        // un point de plus sur le tracé
        if (!m_dessinePlume) {
            const double dmax = 6 / std::max(1e-6, std::sqrt(std::abs(m.determinant())));
            for (int s = 0; s < trc.size(); ++s) {
                SousTrace st = trc[s];
                if (cible.prop.startsWith(QLatin1String("masque")))
                    st.ferme = true;
                double u = 0;
                const int seg = segmentProche(st, q, dmax, &u);
                if (seg < 0)
                    continue;
                const bool masque = cible.prop.startsWith(QLatin1String("masque"));
                ecrirePlume(tr("Ajouter un point"), [s, seg, u, masque](Trace &x) {
                    if (s >= x.size())
                        return;
                    const bool f = x[s].ferme;
                    if (masque)
                        x[s].ferme = true;
                    couperSegment(x[s], seg, u);
                    x[s].ferme = f;
                }, true);
                m_sousPlume = s;
                m_pointPlume = seg + 1;
                m_prisePlume = PrisePlume::Point;
                update();
                return true;
            }
        }
    }

    // un nouveau point au bout du tracé en cours
    if (m_dessinePlume && cible.ok() && m_sousPlume >= 0 && m_sousPlume < trc.size()) {
        const int s = m_sousPlume;
        ecrirePlume(tr("Plume"), [s, q](Trace &x) {
            if (s < x.size())
                x[s].points << PointTrace{q, {}, {}};
        }, true);
        m_pointPlume = trc[s].points.size();
        m_prisePlume = PrisePlume::Nouveau;
        update();
        return true;
    }

    // un nouveau tracé : dans la forme libre choisie, en masque d'un autre calque, ou une nouvelle forme
    const double t = m_doc->temps();
    if (k && formeLibre(*k) && m_doc->choisis().size() == 1) {
        ecrirePlume(tr("Plume"), [q](Trace &x) {
            SousTrace s;
            s.points << PointTrace{q, {}, {}};
            x << s;
        }, true);
        m_sousPlume = int(trc.size());
    } else if (k && calqueVisuel(*k) && m_doc->choisis().size() == 1) {
        const QPointF qk = (Rendu::matrice(*c, *k, t) * vue()).inverted().map(ecran);
        const QString id = k->id;
        int n = 0;
        m_doc->modifier(tr("Nouveau masque à la plume"), [&](Projet &pj) {
            Composition *cc = pj.composition(pj.active);
            const int i = cc ? cc->indice(id) : -1;
            if (i < 0)
                return;
            Calque &kk = cc->calques[i];
            Masque mq;
            mq.nom = tr("Masque %1").arg(kk.masques.size() + 1);
            mq.contour = {QStringLiteral("contour"), {0}};
            mq.opacite = {QStringLiteral("opacite"), {100}};
            mq.expansion = {QStringLiteral("expansion"), {0}};
            SousTrace s;
            s.points << PointTrace{qk, {}, {}};
            mq.chemin.valeur = encoderTrace({s});
            kk.masques.append(mq);
            n = kk.masques.size();
        });
        m_calquePlume = id;
        m_masquePlume = n - 1;
        m_sousPlume = 0;
    } else {
        Calque nk = nouveauCalque(Genre::Forme, *c);
        nk.nom = tr("Tracé %1").arg(c->calques.size() + 1);
        nk.forme = GenreForme::Trace;
        nk.remplir = true;
        nk.contourner = true;
        nk.couleur_contour = QColor(255, 255, 255);
        nk.epaisseur.valeur = {4};
        const QPointF qk = (Rendu::matrice(*c, nk, t) * vue()).inverted().map(ecran);
        SousTrace s;
        s.points << PointTrace{qk, {}, {}};
        nk.chemin.valeur = encoderTrace({s});
        m_doc->modifier(tr("Nouvelle forme à la plume"), [&](Projet &pj) {
            if (Composition *cc = pj.composition(pj.active))
                cc->calques.prepend(nk);
        });
        m_doc->choisir(nk.id);
        m_sousPlume = 0;
    }
    m_dessinePlume = true;
    m_pointPlume = 0;
    m_prisePlume = PrisePlume::Nouveau;
    update();
    return true;
}

bool Visionneuse::plumeGlisse(QMouseEvent *e)
{
    if (m_prisePlume == PrisePlume::Aucune || !(e->buttons() & Qt::LeftButton))
        return false;
    const CiblePlume cible = ciblePlume();
    if (!cible.ok())
        return true;
    const QPointF q = reperePlume(cible).inverted().map(e->position());
    const int s = m_sousPlume, i = m_pointPlume;
    const PrisePlume pr = m_prisePlume;
    const bool alt = e->modifiers() & Qt::AltModifier;
    ecrirePlume(tr("Modifier le tracé"), [=](Trace &x) {
        if (s < 0 || s >= x.size() || i < 0 || i >= x[s].points.size())
            return;
        PointTrace &p = x[s].points[i];
        switch (pr) {
        case PrisePlume::Point:
            p.p = q;
            break;
        case PrisePlume::Nouveau:                  // tirer en posant le point : poignées symétriques
            p.sortie = q - p.p;
            p.entree = -(q - p.p);
            break;
        case PrisePlume::Sortie:
        case PrisePlume::Entree: {
            QPointF &a = pr == PrisePlume::Sortie ? p.sortie : p.entree;
            QPointF &b = pr == PrisePlume::Sortie ? p.entree : p.sortie;
            a = q - p.p;
            if (!alt && !b.isNull()) {             // l'autre poignée reste alignée (même longueur gardée)
                const double lb = std::hypot(b.x(), b.y()), la = std::hypot(a.x(), a.y());
                if (la > 1e-9)
                    b = -a * (lb / la);
            }
            break;
        }
        default:
            break;
        }
    }, false, QStringLiteral("glisser-plume"));
    update();
    return true;
}

bool Visionneuse::plumeRelache()
{
    if (m_prisePlume == PrisePlume::Aucune)
        return false;
    m_prisePlume = PrisePlume::Aucune;
    m_doc->finGeste();
    oublier();
    update();
    emit plumeChange();
    return true;
}

bool Visionneuse::plumeTouche(QKeyEvent *e)
{
    if (!m_modePlume)
        return false;
    if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter || e->key() == Qt::Key_Escape) {
        if (!m_dessinePlume && e->key() == Qt::Key_Escape)
            m_pointPlume = -1;
        m_dessinePlume = false;
        update();
        emit plumeChange();
        return true;
    }
    if ((e->key() == Qt::Key_Delete || e->key() == Qt::Key_Backspace) && m_pointPlume >= 0 && ciblePlume().ok()) {
        const int s = m_sousPlume, i = m_pointPlume;
        ecrirePlume(tr("Enlever un point"), [s, i](Trace &x) {
            if (s < 0 || s >= x.size() || i < 0 || i >= x[s].points.size())
                return;
            x[s].points.removeAt(i);
            if (x[s].points.size() < 2)
                x[s].ferme = false;
            if (x[s].points.isEmpty())
                x.removeAt(s);
        }, true);
        m_doc->finGeste();
        m_pointPlume = -1;
        m_dessinePlume = false;
        oublier();
        update();
        return true;
    }
    return false;
}

void Visionneuse::dessinerPlume(QPainter &p)
{
    const CiblePlume cible = ciblePlume();
    const Calque *k = const_cast<Document *>(m_doc)->calqueChoisi();
    const Composition *c = m_doc->comp();
    if (!c || !k)
        return;
    const QColor accent(theme::courantes().accent);
    const double t = m_doc->temps();
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    // les autres masques du calque, discrets
    if (!formeLibre(*k)) {
        const QTransform m = Rendu::matrice(*c, *k, t) * vue();
        for (int i = 0; i < k->masques.size(); ++i) {
            if (cible.ok() && cible.prop == QStringLiteral("masque%1/chemin").arg(i))
                continue;
            p.setPen(QPen(QColor(255, 255, 255, 110), 1, Qt::DashLine));
            p.drawPath(m.map(k->masques[i].cheminA(t)));
        }
    }
    if (!cible.ok()) {
        p.restore();
        return;
    }
    const QTransform m = reperePlume(cible);
    Trace trc = tracePlume(cible);
    const bool masque = cible.prop.startsWith(QLatin1String("masque"));
    Trace vu = trc;
    if (masque && !(m_dessinePlume))
        for (SousTrace &s : vu)
            s.ferme = true;
    p.setPen(QPen(QColor(0, 0, 0, 150), 3));
    p.drawPath(m.map(cheminTrace(vu)));
    p.setPen(QPen(accent, 1.5));
    p.drawPath(m.map(cheminTrace(vu)));
    // tracé en cours : le segment qui suivra la souris
    if (m_dessinePlume && m_sousPlume >= 0 && m_sousPlume < trc.size() && !trc[m_sousPlume].points.isEmpty() &&
        m_prisePlume == PrisePlume::Aucune && !property("sans_souris").toBool()) {
        const PointTrace &der = trc[m_sousPlume].points.last();
        QPainterPath s;
        s.moveTo(m.map(der.p));
        const QPointF souris = mapFromGlobal(QCursor::pos());
        if (der.sortie.isNull())
            s.lineTo(souris);
        else
            s.quadTo(m.map(der.p + der.sortie), souris);
        p.setPen(QPen(accent, 1, Qt::DashLine));
        p.drawPath(s);
    }
    for (int s = 0; s < trc.size(); ++s)
        for (int i = 0; i < trc[s].points.size(); ++i) {
            const PointTrace &pt = trc[s].points[i];
            const QPointF e = m.map(pt.p);
            const bool choisi = s == m_sousPlume && i == m_pointPlume;
            if (choisi) {                          // poignées
                for (const QPointF &h : {pt.entree, pt.sortie}) {
                    if (h.isNull())
                        continue;
                    const QPointF eh = m.map(pt.p + h);
                    p.setPen(QPen(accent, 1));
                    p.drawLine(e, eh);
                    p.setBrush(Qt::white);
                    p.drawEllipse(eh, 4, 4);
                }
            }
            p.setPen(QPen(choisi ? Qt::white : accent, 1.2));
            p.setBrush(choisi ? accent : QColor(Qt::white));
            const bool premier = m_dessinePlume && s == m_sousPlume && i == 0;
            p.drawRect(QRectF(e - QPointF(premier ? 5 : 4, premier ? 5 : 4), QSizeF(premier ? 10 : 8, premier ? 10 : 8)));
        }
    p.restore();
}
