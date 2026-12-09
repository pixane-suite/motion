#include "auto_anim.h"

#include "rendu.h"

#include <algorithm>
#include <cmath>

namespace motion {

int animerAutomatiquement(const Projet &p, Composition &c, const QStringList &ids, const ReglageAuto &r, Rendu &rendu)
{
    const double t0 = r.debut;
    struct Element {
        int i;
        QRectF boite;                    // à l'écran (composition)
        bool fond;
    };
    QVector<Element> els;
    const double aireComp = double(c.largeur) * c.hauteur;
    for (int i = 0; i < c.calques.size(); ++i) {
        const Calque &k = c.calques[i];
        if (!ids.isEmpty() ? !ids.contains(k.id) : !k.visible)
            continue;
        if (k.genre == Genre::Son || k.genre == Genre::Nul || k.genre == Genre::Camera || k.genre == Genre::Lumiere || k.genre == Genre::Ajustement)
            continue;
        const QRectF b = Rendu::matrice(c, k, t0).mapRect(rendu.contenu(p, k, t0)).intersected(QRectF(0, 0, c.largeur, c.hauteur));
        if (b.isEmpty())
            continue;
        els.append({i, b, b.width() * b.height() >= 0.8 * aireComp});
    }
    // ordre de lecture : fonds d'abord, puis de haut en bas (par bandes), de gauche à droite
    const double bande = c.hauteur / 12.0;
    std::stable_sort(els.begin(), els.end(), [&](const Element &a, const Element &b) {
        if (a.fond != b.fond)
            return a.fond;
        const int ya = int(a.boite.top() / bande), yb = int(b.boite.top() / bande);
        return ya != yb ? ya < yb : a.boite.left() < b.boite.left();
    });
    int n = 0, rang = 0;
    for (const Element &e : els) {
        Calque &k = c.calques[e.i];
        const double ts = e.fond ? t0 : t0 + r.ecart * rang++;
        const double tf = ts + r.duree;
        bool fait = false;
        if (e.fond) {
            if (r.zoomFond && !k.echelle.animee()) {          // lent zoom sur toute la durée
                const auto s = k.echelle.a(t0);
                k.echelle.ajouterCle(t0, s);
                k.echelle.ajouterCle(std::max(t0 + 1, std::min(k.sortie, c.duree)), {s.value(0) * 1.08, s.value(1) * 1.08});
                appliquerVitesse(k.echelle, 0, Vitesse::Douce);
                fait = true;
            }
            if (!k.opacite.animee()) {
                const double o = k.opacite.a1(t0);
                k.opacite.ajouterCle(t0, {0});
                k.opacite.ajouterCle(t0 + 0.6, {o});
                fait = true;
            }
            n += fait;
            continue;
        }
        const double aire = e.boite.width() * e.boite.height() / aireComp;
        if (k.genre == Genre::Texte && k.animations_texte.isEmpty()) {
            // texte : lettres qui montent (préréglage 2)
            k.animations_texte.append(preregTexte(2, true, ts, std::max(0.4, r.duree), k.taille_texte.a1(ts)));
            fait = true;
        } else if (aire < 0.06) {
            if (!k.echelle.animee()) {                        // petit : rebond depuis rien
                const auto s = k.echelle.a(ts);
                k.echelle.ajouterCle(ts, {0, 0});
                k.echelle.ajouterCle(tf, s);
                appliquerVitesse(k.echelle, 0, Vitesse::Rebond);
                fait = true;
            }
        } else if (!k.position.animee()) {
            // grand : glisse depuis le bord le plus proche
            const QPointF m = e.boite.center();
            const double dg = m.x(), dd = c.largeur - m.x(), dh = m.y(), db = c.hauteur - m.y();
            const double mini = std::min({dg, dd, dh, db});
            const double l = c.largeur * 0.12, h = c.hauteur * 0.12;
            const QPointF dec = mini == dg ? QPointF(-l, 0) : mini == dd ? QPointF(l, 0) : mini == dh ? QPointF(0, -h) : QPointF(0, h);
            const auto pos = k.position.a(ts);
            k.position.ajouterCle(ts, {pos.value(0) + dec.x(), pos.value(1) + dec.y()});
            k.position.ajouterCle(tf, pos);
            appliquerVitesse(k.position, 0, Vitesse::Douce);
            fait = true;
        }
        if (k.genre != Genre::Texte && !k.opacite.animee()) {    // et un fondu
            const double o = k.opacite.a1(ts);
            k.opacite.ajouterCle(ts, {0});
            k.opacite.ajouterCle(ts + std::min(0.35, r.duree), {o});
            fait = true;
        }
        n += fait;
    }
    return n;
}

} // namespace motion
