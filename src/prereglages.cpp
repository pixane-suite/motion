#include "prereglages.h"
#include "effets.h"
#include "particules.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

#include <algorithm>
#include <cmath>

namespace motion {

namespace {

using V = QVector<double>;
using Regle = std::initializer_list<std::pair<const char *, V>>;
struct Pas { double u; V v; Vitesse vitesse = Vitesse::Douce; };     // u : 0 (début) à 1 (fin)

// ajoute un effet avec ses réglages ; rend sa place (les pointeurs changeraient en ajoutant d'autres effets)
int effet(Calque &k, const char *type, Regle r = {})
{
    Effet e = nouvelEffet(QString::fromLatin1(type));
    for (const auto &[id, v] : r) {
        Propriete *p = e.param(QString::fromLatin1(id));
        if (p)
            p->valeur = v;
        else
            qWarning("prereglage : reglage inconnu %s/%s", type, id);   // (contrôlé par essai_prereglages)
    }
    k.effets.append(e);
    return int(k.effets.size()) - 1;
}

void cles(Propriete &p, double a, double b, const QVector<Pas> &l)
{
    for (int i = int(p.cles.size()) - 1; i >= 0; --i)       // les clés d'avant, dans cet intervalle, laissent la place
        if (p.cles[i].temps > a - 1e-6 && p.cles[i].temps < b + 1e-6)
            p.cles.removeAt(i);
    for (const Pas &x : l)
        p.ajouterCle(a + (b - a) * x.u, x.v);
    for (int i = 0; i + 1 < l.size(); ++i)
        appliquerVitesse(p, p.cleA(a + (b - a) * l[i].u), l[i].vitesse);
}

void anime(Calque &k, int e, const char *id, double a, double b, const QVector<Pas> &l)
{
    if (Propriete *p = k.effets[e].param(QString::fromLatin1(id)))
        cles(*p, a, b, l);
    else
        qWarning("prereglage : reglage inconnu %s", id);
}

// avance toute seule, sans fin : « parSeconde » unités par seconde
void avance(Calque &k, int e, const char *id, double parSeconde, double debut)
{
    if (Propriete *p = k.effets[e].param(QString::fromLatin1(id))) {
        Modulateur m;
        m.genre = GenreModulateur::Vitesse;
        m.force = {parSeconde};
        m.debut = debut;
        p->modulateurs.append(m);
    }
}

// opacité du calque : de 0 à sa valeur (entrée) ou de sa valeur à 0 (sortie)
void fondu(Calque &k, double a, double b, bool entree)
{
    const V v = k.opacite.brut(entree ? b : a);
    cles(k.opacite, a, b, entree ? QVector<Pas>{{0, {0}}, {1, v}} : QVector<Pas>{{0, v}, {1, {0}}});
}

const Vitesse L = Vitesse::Lineaire, D = Vitesse::Douce, E = Vitesse::Entree, S = Vitesse::Sortie;

} // namespace

const QVector<Prereglage> &prereglages()
{
    using P = PosePrereglage;
    static const char *ent = N_("Entrées"), *sor = N_("Sorties"), *tra = N_("Transitions"), *cou = N_("Ambiances de couleur"),
                      *tit = N_("Styles de titre"), *fon = N_("Fonds animés");
    using K = Calque &;
    using C = const Composition &;
    // px : les longueurs sont pensées pour une image de 1080 pixels de haut
    static auto px = [](C c, double v) { return v * std::max(1, std::min(c.largeur, c.hauteur)) / 1080.0; };
    static const QVector<Prereglage> l = {
        // ------------------------------------------------ entrées
        {"entree_flou", N_("Mise au point"), ent, P::Entree, 0.9, [](K k, C c, double a, double b) {
            anime(k, effet(k, "flou"), "rayon", a, b, {{0, {px(c, 70)}, S}, {1, {0}}});
            fondu(k, a, a + (b - a) * 0.6, true);
        }},
        {"entree_balayage", N_("Se dévoile de gauche à droite"), ent, P::Entree, 0.9, [](K k, C, double a, double b) {
            anime(k, effet(k, "balayage", {{"angle", {270}}, {"douceur", {15}}}), "progression", a, b, {{0, {100}, D}, {1, {0}}});
        }},
        {"entree_iris", N_("Iris qui s'ouvre"), ent, P::Entree, 0.9, [](K k, C, double a, double b) {
            anime(k, effet(k, "balayage", {{"genre", {2}}, {"douceur", {3}}}), "progression", a, b, {{0, {100}, D}, {1, {0}}});
        }},
        {"entree_volets", N_("Volets qui s'ouvrent"), ent, P::Entree, 0.8, [](K k, C c, double a, double b) {
            anime(k, effet(k, "balayage", {{"genre", {4}}, {"angle", {90}}, {"taille", {px(c, 130)}}, {"douceur", {4}}}), "progression", a, b, {{0, {100}, D}, {1, {0}}});
        }},
        {"entree_horloge", N_("Aiguille d'horloge"), ent, P::Entree, 1.0, [](K k, C, double a, double b) {
            anime(k, effet(k, "balayage", {{"genre", {1}}, {"angle", {0}}, {"sens", {1}}, {"douceur", {2}}}), "progression", a, b, {{0, {100}, D}, {1, {0}}});
        }},
        {"entree_blocs", N_("Blocs qui apparaissent"), ent, P::Entree, 0.9, [](K k, C c, double a, double b) {
            anime(k, effet(k, "balayage", {{"genre", {6}}, {"taille", {px(c, 90)}}, {"douceur", {12}}}), "progression", a, b, {{0, {100}, L}, {1, {0}}});
        }},
        {"entree_mosaique", N_("Mosaïque qui se précise"), ent, P::Entree, 0.9, [](K k, C c, double a, double b) {
            anime(k, effet(k, "mosaique"), "taille", a, b, {{0, {px(c, 160)}, S}, {1, {1}}});
            fondu(k, a, a + (b - a) * 0.35, true);
        }},
        {"entree_glitch", N_("Image abîmée qui se répare"), ent, P::Entree, 0.8, [](K k, C c, double a, double b) {
            const int e = effet(k, "glitch", {{"vitesse", {24}}, {"bandes", {px(c, 34)}}});
            anime(k, e, "force", a, b, {{0, {100}, D}, {0.6, {70}, D}, {1, {0}}});
            anime(k, e, "couleurs", a, b, {{0, {px(c, 50)}, D}, {1, {0}}});
            fondu(k, a, a + (b - a) * 0.25, true);
        }},
        {"entree_fouet", N_("Coup de fouet"), ent, P::Entree, 0.6, [](K k, C c, double a, double b) {
            const int e = effet(k, "transformer", {{"obturateur", {300}}});
            anime(k, e, "deplacement_x", a, b, {{0, {-c.largeur * 1.3}, S}, {1, {0}}});
        }},
        {"entree_tranches", N_("Tranches qui s'assemblent"), ent, P::Entree, 0.9, [](K k, C, double a, double b) {
            anime(k, effet(k, "tranches", {{"nombre", {14}}}), "progression", a, b, {{0, {100}, S}, {1, {0}}});
        }},
        // ------------------------------------------------ sorties
        {"sortie_flou", N_("Se perd dans le flou"), sor, P::Sortie, 0.9, [](K k, C c, double a, double b) {
            anime(k, effet(k, "flou"), "rayon", a, b, {{0, {0}, E}, {1, {px(c, 70)}}});
            fondu(k, a + (b - a) * 0.4, b, false);
        }},
        {"sortie_balayage", N_("S'efface de gauche à droite"), sor, P::Sortie, 0.9, [](K k, C, double a, double b) {
            anime(k, effet(k, "balayage", {{"angle", {90}}, {"douceur", {15}}}), "progression", a, b, {{0, {0}, D}, {1, {100}}});
        }},
        {"sortie_iris", N_("Iris qui se ferme"), sor, P::Sortie, 0.9, [](K k, C, double a, double b) {
            anime(k, effet(k, "balayage", {{"genre", {2}}, {"douceur", {3}}}), "progression", a, b, {{0, {0}, D}, {1, {100}}});
        }},
        {"sortie_portes", N_("Portes qui se ferment"), sor, P::Sortie, 0.8, [](K k, C, double a, double b) {
            anime(k, effet(k, "balayage", {{"genre", {5}}, {"angle", {90}}, {"douceur", {2}}}), "progression", a, b, {{0, {0}, D}, {1, {100}}});
        }},
        {"sortie_damier", N_("Damier qui se vide"), sor, P::Sortie, 0.9, [](K k, C c, double a, double b) {
            anime(k, effet(k, "balayage", {{"genre", {7}}, {"taille", {px(c, 120)}}, {"douceur", {3}}}), "progression", a, b, {{0, {0}, L}, {1, {100}}});
        }},
        {"sortie_brulure", N_("Papier qui brûle"), sor, P::Sortie, 1.6, [](K k, C c, double a, double b) {
            anime(k, effet(k, "ronge", {{"taille", {px(c, 220)}}, {"largeur_bord", {12}}}), "progression", a, b, {{0, {0}, L}, {1, {100}}});
        }},
        {"sortie_glitch", N_("Coupure du signal"), sor, P::Sortie, 0.8, [](K k, C c, double a, double b) {
            const int e = effet(k, "glitch", {{"vitesse", {24}}, {"bandes", {px(c, 34)}}});
            anime(k, e, "force", a, b, {{0, {0}, E}, {1, {100}}});
            anime(k, e, "couleurs", a, b, {{0, {0}, E}, {1, {px(c, 60)}}});
            fondu(k, a + (b - a) * 0.75, b, false);
        }},
        {"sortie_fouet", N_("Part d'un coup de fouet"), sor, P::Sortie, 0.6, [](K k, C c, double a, double b) {
            const int e = effet(k, "transformer", {{"obturateur", {300}}});
            anime(k, e, "deplacement_x", a, b, {{0, {0}, E}, {1, {c.largeur * 1.3}}});
        }},
        {"sortie_tranches", N_("Tranches qui s'en vont"), sor, P::Sortie, 1.0, [](K k, C, double a, double b) {
            anime(k, effet(k, "tranches", {{"nombre", {14}}, {"genre", {1}}}), "progression", a, b, {{0, {0}, L}, {1, {100}}});
        }},
        {"sortie_morceaux", N_("Se brise en morceaux"), sor, P::Sortie, 1.8, [](K k, C c, double a, double b) {
            effet(k, "eclatement", {{"debut", {a}}, {"fissures", {(b - a) * 0.25}}, {"disparition", {(b - a) * 0.7}},
                                    {"force", {px(c, 420)}}, {"gravite", {px(c, 1400)}}, {"morceaux", {90}}});
        }},
        // ------------------------------------------------ transitions (calque d'effets autour de la tête de lecture)
        {"trans_flash", N_("Flash blanc"), tra, P::Transition, 0.6, [](K k, C, double a, double b) {
            anime(k, effet(k, "remplir"), "opacite", a, b, {{0, {0}, E}, {0.5, {100}, S}, {1, {0}}});
        }},
        {"trans_noir", N_("Passage au noir"), tra, P::Transition, 1.2, [](K k, C, double a, double b) {
            anime(k, effet(k, "remplir", {{"couleur", {0, 0, 0}}}), "opacite", a, b, {{0, {0}, D}, {0.45, {100}, D}, {0.55, {100}, D}, {1, {0}}});
        }},
        {"trans_flou", N_("Passage par le flou"), tra, P::Transition, 0.8, [](K k, C c, double a, double b) {
            anime(k, effet(k, "flou"), "rayon", a, b, {{0, {0}, E}, {0.5, {px(c, 90)}, S}, {1, {0}}});
        }},
        {"trans_zoom", N_("Zoom rapide"), tra, P::Transition, 0.6, [](K k, C, double a, double b) {
            const int e = effet(k, "transformer", {{"bords", {1}}});
            anime(k, e, "echelle", a, b, {{0, {100}, E}, {0.499, {260}, Vitesse::Maintien}, {0.5, {45}, S}, {1, {100}}});
            anime(k, effet(k, "flou_radial"), "quantite", a, b, {{0, {0}, E}, {0.5, {55}, S}, {1, {0}}});
        }},
        {"trans_fouet", N_("Coup de caméra sur le côté"), tra, P::Transition, 0.6, [](K k, C c, double a, double b) {
            const int e = effet(k, "transformer", {{"bords", {1}}});
            anime(k, e, "deplacement_x", a, b, {{0, {0}, E}, {0.499, {-c.largeur * 1.0}, Vitesse::Maintien}, {0.5, {c.largeur * 1.0}, S}, {1, {0}}});
            anime(k, effet(k, "flou_direction", {{"angle", {0}}}), "rayon", a, b, {{0, {0}, E}, {0.5, {px(c, 160)}, S}, {1, {0}}});
        }},
        {"trans_haut", N_("Coup de caméra vers le haut"), tra, P::Transition, 0.6, [](K k, C c, double a, double b) {
            const int e = effet(k, "transformer", {{"bords", {1}}});
            anime(k, e, "deplacement_y", a, b, {{0, {0}, E}, {0.499, {c.hauteur * 1.0}, Vitesse::Maintien}, {0.5, {-c.hauteur * 1.0}, S}, {1, {0}}});
            anime(k, effet(k, "flou_direction", {{"angle", {90}}}), "rayon", a, b, {{0, {0}, E}, {0.5, {px(c, 160)}, S}, {1, {0}}});
        }},
        {"trans_rotation", N_("Caméra qui tourne"), tra, P::Transition, 0.7, [](K k, C, double a, double b) {
            const int e = effet(k, "transformer", {{"bords", {1}}});
            anime(k, e, "rotation", a, b, {{0, {0}, E}, {0.499, {90}, Vitesse::Maintien}, {0.5, {-90}, S}, {1, {0}}});
            anime(k, effet(k, "flou_tournoyant"), "angle", a, b, {{0, {0}, E}, {0.5, {45}, S}, {1, {0}}});
        }},
        {"trans_glitch", N_("Signal brouillé"), tra, P::Transition, 0.6, [](K k, C c, double a, double b) {
            const int e = effet(k, "glitch", {{"vitesse", {30}}, {"bandes", {px(c, 40)}}});
            anime(k, e, "force", a, b, {{0, {0}, E}, {0.5, {100}, S}, {1, {0}}});
            anime(k, e, "couleurs", a, b, {{0, {0}, E}, {0.5, {px(c, 70)}, S}, {1, {0}}});
        }},
        {"trans_mosaique", N_("Gros carrés"), tra, P::Transition, 0.8, [](K k, C c, double a, double b) {
            anime(k, effet(k, "mosaique"), "taille", a, b, {{0, {1}, E}, {0.5, {px(c, 140)}, S}, {1, {1}}});
        }},
        {"trans_onde", N_("Onde de choc"), tra, P::Transition, 0.9, [](K k, C c, double a, double b) {
            anime(k, effet(k, "onde_choc", {{"force", {px(c, 110)}}, {"largeur", {px(c, 300)}}, {"eclat", {90}}}), "progression", a, b, {{0, {0}, S}, {1, {100}}});
            anime(k, effet(k, "exposition"), "exposition", a, b, {{0, {0}, E}, {0.5, {1.6}, S}, {1, {0}}});
        }},
        {"trans_choc", N_("Choc"), tra, P::Transition, 0.7, [](K k, C c, double a, double b) {
            const int e = effet(k, "secousse", {{"frequence", {16}}});
            anime(k, e, "amplitude", a, b, {{0, {0}, E}, {0.5, {px(c, 130)}, S}, {1, {0}}});
            anime(k, e, "rotation", a, b, {{0, {0}, E}, {0.5, {4}, S}, {1, {0}}});
            anime(k, effet(k, "exposition"), "exposition", a, b, {{0.35, {0}, E}, {0.5, {2}, S}, {0.8, {0}}});
        }},
        {"trans_couleurs", N_("Couleurs qui se séparent"), tra, P::Transition, 0.7, [](K k, C c, double a, double b) {
            anime(k, effet(k, "aberration"), "force", a, b, {{0, {0}, E}, {0.5, {std::min(200.0, px(c, 110))}, S}, {1, {0}}});
            anime(k, effet(k, "flou_radial"), "quantite", a, b, {{0, {0}, E}, {0.5, {25}, S}, {1, {0}}});
        }},
        {"trans_cassette", N_("Cassette qui saute"), tra, P::Transition, 0.8, [](K k, C c, double a, double b) {
            const int e = effet(k, "cassette");
            anime(k, e, "couleurs", a, b, {{0, {0}, E}, {0.5, {px(c, 40)}, S}, {1, {0}}});
            anime(k, e, "bavure", a, b, {{0, {0}, E}, {0.5, {px(c, 60)}, S}, {1, {0}}});
            anime(k, e, "ondulation", a, b, {{0, {0}, E}, {0.5, {px(c, 90)}, S}, {1, {0}}});
            anime(k, e, "parasites", a, b, {{0, {0}, E}, {0.5, {100}, S}, {1, {0}}});
            anime(k, e, "bande", a, b, {{0, {0}, E}, {0.5, {100}, S}, {1, {0}}});
            anime(k, e, "lignes", a, b, {{0, {0}, E}, {0.5, {30}, S}, {1, {0}}});
        }},
        {"trans_lumiere", N_("Coup de soleil"), tra, P::Transition, 1.0, [](K k, C, double a, double b) {
            anime(k, effet(k, "exposition"), "exposition", a, b, {{0, {0}, E}, {0.5, {2.6}, S}, {1, {0}}});
            anime(k, effet(k, "remplir", {{"couleur", {255, 196, 96}}}), "opacite", a, b, {{0, {0}, E}, {0.5, {72}, S}, {1, {0}}});
        }},
        {"trans_tourbillon", N_("Tourbillon"), tra, P::Transition, 0.9, [](K k, C c, double a, double b) {
            const int e = effet(k, "tourbillon", {{"rayon", {std::hypot(c.largeur, c.hauteur) * 0.62}}});
            anime(k, e, "angle", a, b, {{0, {0}, E}, {0.499, {300}, Vitesse::Maintien}, {0.5, {-300}, S}, {1, {0}}});
            anime(k, effet(k, "flou"), "rayon", a, b, {{0.2, {0}, E}, {0.5, {px(c, 26)}, S}, {0.8, {0}}});
        }},
        // ------------------------------------------------ ambiances de couleur
        {"coul_cinema", N_("Grand film"), cou, P::Couleurs, 0, [](K k, C, double, double) {
            effet(k, "cinema", {{"chaud", {70}}, {"froid", {55}}, {"contraste", {40}}});
            effet(k, "vignette", {{"force", {35}}, {"taille", {75}}});
        }},
        {"coul_nb", N_("Noir et blanc contrasté"), cou, P::Couleurs, 0, [](K k, C, double, double) {
            effet(k, "noir_blanc");
            effet(k, "courbes", {{"ombres", {-35}}, {"hautes_lumieres", {30}}});
            effet(k, "vignette", {{"force", {40}}});
        }},
        {"coul_mat", N_("Noir et blanc doux"), cou, P::Couleurs, 0, [](K k, C, double, double) {
            effet(k, "noir_blanc");
            effet(k, "niveaux", {{"noir_sortie", {38}}, {"blanc_sortie", {236}}, {"gamma", {1.15}}});
            effet(k, "bruit", {{"force", {10}}});
        }},
        {"coul_sepia", N_("Photo ancienne"), cou, P::Couleurs, 0, [](K k, C, double, double) {
            effet(k, "teinte_saturation", {{"coloriser", {1}}, {"teinte", {36}}, {"saturation", {-12}}});
            effet(k, "niveaux", {{"noir_sortie", {30}}, {"blanc_sortie", {240}}});
            effet(k, "vignette", {{"force", {55}}, {"taille", {65}}});
            effet(k, "bruit", {{"force", {14}}});
        }},
        {"coul_ete", N_("Été doré"), cou, P::Couleurs, 0, [](K k, C, double, double) {
            effet(k, "temperature", {{"temperature", {45}}, {"teinte", {6}}});
            effet(k, "couleurs", {{"luminosite", {5}}, {"contraste", {10}}, {"saturation", {18}}});
        }},
        {"coul_nuit", N_("Nuit en plein jour"), cou, P::Couleurs, 0, [](K k, C, double, double) {
            effet(k, "couleurs", {{"luminosite", {-10}}, {"contraste", {5}}, {"saturation", {-50}}});
            effet(k, "teinte", {{"couleur", {70, 120, 230}}, {"force", {60}}});
            effet(k, "vignette", {{"force", {45}}, {"taille", {70}}});
        }},
        {"coul_hiver", N_("Hiver bleu"), cou, P::Couleurs, 0, [](K k, C, double, double) {
            effet(k, "temperature", {{"temperature", {-45}}});
            effet(k, "couleurs", {{"luminosite", {7}}, {"contraste", {8}}, {"saturation", {-25}}});
        }},
        {"coul_pastel", N_("Rêve pastel"), cou, P::Couleurs, 0, [](K k, C c, double, double) {
            effet(k, "niveaux", {{"noir_sortie", {55}}, {"gamma", {1.2}}});
            effet(k, "temperature", {{"temperature", {10}}, {"teinte", {-22}}});
            effet(k, "flou_objectif", {{"rayon", {px(c, 2.5)}}, {"lumieres", {120}}});
        }},
        {"coul_delave", N_("Film délavé"), cou, P::Couleurs, 0, [](K k, C, double, double) {
            effet(k, "couleurs", {{"contraste", {30}}, {"saturation", {-55}}});
            effet(k, "courbes", {{"hautes_lumieres", {20}}});
            effet(k, "bruit", {{"force", {12}}});
        }},
        {"coul_retro", N_("Coucher de soleil violet"), cou, P::Couleurs, 0, [](K k, C, double, double) {
            effet(k, "colorama", {{"cycles", {0.66}}, {"force", {65}}});
        }},
        {"coul_nocturne", N_("Vision nocturne"), cou, P::Couleurs, 0, [](K k, C c, double, double) {
            effet(k, "exposition", {{"exposition", {0.8}}});
            effet(k, "teinte_saturation", {{"coloriser", {1}}, {"teinte", {125}}, {"saturation", {10}}});
            effet(k, "cathodique", {{"courbure", {0}}, {"lignes", {35}}, {"taille", {std::max(2.0, px(c, 4))}}, {"trame", {0}}, {"vignette", {85}}});
            effet(k, "bruit", {{"force", {35}}});
        }},
        {"coul_thermique", N_("Caméra thermique"), cou, P::Couleurs, 0, [](K k, C c, double, double) {
            effet(k, "flou", {{"rayon", {px(c, 5)}}});
            effet(k, "colorama", {{"couleur1", {15, 0, 110}}, {"couleur2", {235, 40, 60}}, {"couleur3", {255, 250, 120}}, {"cycles", {0.66}}});
        }},
        {"coul_rouge", N_("Seul le rouge reste"), cou, P::Couleurs, 0, [](K k, C, double, double) {
            effet(k, "garder_couleur", {{"tolerance", {12}}});
            effet(k, "couleurs", {{"contraste", {15}}, {"saturation", {15}}});
        }},
        {"coul_bd", N_("Page de bande dessinée"), cou, P::Couleurs, 0, [](K k, C c, double, double) {
            effet(k, "bande_dessinee", {{"epaisseur", {std::max(0.5, px(c, 2.2))}}, {"lissage", {px(c, 4)}}});
        }},
        {"coul_film", N_("Bobine retrouvée au grenier"), cou, P::Couleurs, 0, [](K k, C c, double, double) {
            effet(k, "vieux_film", {{"rayures", {55}}, {"poussieres", {55}}, {"tremblement", {px(c, 6)}}, {"vignette", {70}}});
            effet(k, "flou", {{"rayon", {px(c, 0.8)}}});
        }},
        // ------------------------------------------------ styles de titre
        {"titre_or", N_("Or massif"), tit, P::Titre, 0, [](K k, C c, double, double) {
            effet(k, "matiere", {{"matiere", {0}}, {"taille", {px(c, 9)}}});
            effet(k, "extrusion", {{"profondeur", {px(c, 14)}}, {"couleur", {90, 50, 10}}, {"melange", {15}}});
            effet(k, "ombre", {{"distance", {px(c, 16)}}, {"douceur", {px(c, 18)}}});
        }},
        {"titre_chrome", N_("Chrome"), tit, P::Titre, 0, [](K k, C c, double, double) {
            effet(k, "matiere", {{"matiere", {2}}, {"taille", {px(c, 8)}}, {"brillance", {90}}});
            effet(k, "contour", {{"couleur", {16, 20, 36}}, {"taille", {px(c, 4)}}});
            effet(k, "ombre", {{"distance", {px(c, 10)}}, {"douceur", {px(c, 14)}}});
        }},
        {"titre_neon", N_("Néon rose"), tit, P::Titre, 0, [](K k, C c, double, double) {
            effet(k, "neon", {{"epaisseur", {std::max(1.0, px(c, 9))}}, {"lueur", {px(c, 30)}}, {"intensite", {420}}});
            effet(k, "lueur", {{"source", {1}}, {"rayon", {px(c, 45)}}, {"force", {130}}});
        }},
        {"titre_neon_bleu", N_("Enseigne bleue qui grésille"), tit, P::Titre, 0, [](K k, C c, double, double) {
            effet(k, "neon", {{"couleur", {40, 170, 255}}, {"epaisseur", {std::max(1.0, px(c, 9))}}, {"lueur", {px(c, 30)}}, {"intensite", {420}}, {"scintillement", {55}}});
            effet(k, "lueur", {{"source", {1}}, {"rayon", {px(c, 45)}}, {"force", {130}}});
        }},
        {"titre_feu", N_("Lettres de braise"), tit, P::Titre, 0, [](K k, C c, double a, double) {
            effet(k, "degrade", {{"couleur1", {255, 240, 150}}, {"couleur2", {230, 50, 10}}, {"angle", {90}}});
            const int e = effet(k, "turbulence", {{"quantite", {px(c, 9)}}, {"taille", {px(c, 60)}}});
            avance(k, e, "evolution", 260, a);
            effet(k, "lueur", {{"couleur", {255, 90, 10}}, {"rayon", {px(c, 34)}}, {"force", {190}}});
        }},
        {"titre_glace", N_("Glace"), tit, P::Titre, 0, [](K k, C c, double, double) {
            effet(k, "degrade", {{"couleur1", {240, 252, 255}}, {"couleur2", {90, 180, 235}}, {"angle", {90}}});
            effet(k, "biseau", {{"taille", {px(c, 10)}}, {"profondeur", {160}}, {"ombre", {20, 70, 130}}});
            effet(k, "lueur", {{"couleur", {130, 215, 255}}, {"rayon", {px(c, 22)}}, {"force", {90}}});
        }},
        {"titre_bd", N_("Titre de BD"), tit, P::Titre, 0, [](K k, C c, double, double) {
            effet(k, "degrade", {{"couleur1", {255, 226, 40}}, {"couleur2", {255, 120, 20}}, {"angle", {90}}});
            effet(k, "contour", {{"couleur", {20, 16, 24}}, {"taille", {px(c, 9)}}});
            effet(k, "extrusion", {{"profondeur", {px(c, 20)}}, {"angle", {135}}, {"couleur", {20, 16, 24}}, {"melange", {0}}, {"assombrir", {0}}});
        }},
        {"titre_80", N_("Années 80"), tit, P::Titre, 0, [](K k, C c, double, double) {
            effet(k, "degrade", {{"couleur1", {255, 240, 120}}, {"couleur2", {255, 40, 160}}, {"angle", {90}}});
            effet(k, "contour", {{"couleur", {60, 240, 255}}, {"taille", {px(c, 4)}}});
            effet(k, "extrusion", {{"profondeur", {px(c, 26)}}, {"angle", {135}}, {"couleur", {90, 20, 150}}, {"melange", {0}}});
        }},
        {"titre_contour", N_("Double contour"), tit, P::Titre, 0, [](K k, C c, double, double) {
            effet(k, "contour", {{"couleur", {24, 26, 38}}, {"taille", {px(c, 7)}}});
            effet(k, "contour", {{"couleur", {255, 255, 255}}, {"taille", {px(c, 6)}}});
            effet(k, "ombre", {{"distance", {px(c, 8)}}, {"douceur", {px(c, 12)}}});
        }},
        {"titre_longue", N_("Ombre longue"), tit, P::Titre, 0, [](K k, C c, double, double) {
            effet(k, "ombre_longue", {{"longueur", {px(c, 420)}}, {"angle", {135}}});
        }},
        {"titre_lueur", N_("Lueur douce"), tit, P::Titre, 0, [](K k, C c, double, double) {
            effet(k, "lueur", {{"source", {1}}, {"rayon", {px(c, 40)}}, {"force", {130}}});
        }},
        {"titre_holo", N_("Projection d'hologramme"), tit, P::Titre, 0, [](K k, C c, double, double) {
            effet(k, "hologramme", {{"taille", {std::max(2.0, px(c, 7))}}, {"vitesse", {px(c, 40)}}});
        }},
        {"titre_cassette", N_("Titre de vidéocassette"), tit, P::Titre, 0, [](K k, C c, double, double) {
            effet(k, "cassette", {{"couleurs", {px(c, 9)}}, {"bavure", {px(c, 18)}}, {"ondulation", {px(c, 5)}}, {"bande", {35}}});
            effet(k, "lueur", {{"source", {1}}, {"rayon", {px(c, 14)}}, {"force", {60}}});
        }},
        {"titre_liquide", N_("Métal liquide"), tit, P::Titre, 0, [](K k, C c, double, double) {
            effet(k, "metal_liquide", {{"genre", {4}}, {"taille", {std::max(8.0, px(c, 300))}}, {"contraste", {60}}});
            effet(k, "biseau", {{"taille", {std::max(1.0, px(c, 7))}}});
            effet(k, "ombre", {{"distance", {px(c, 12)}}, {"douceur", {px(c, 16)}}});
        }},
        {"titre_reflet", N_("Reflet sur le sol"), tit, P::Titre, 0, [](K k, C c, double, double) {
            effet(k, "reflet", {{"distance", {px(c, 6)}}, {"opacite", {45}}, {"flou", {px(c, 2)}}});
        }},
        // ------------------------------------------------ fonds animés
        {"fond_coule", N_("Couleurs qui coulent"), fon, P::Fond, 0, [](K k, C, double, double) { effet(k, "fond_couleurs"); }},
        {"fond_chaud", N_("Coucher de soleil"), fon, P::Fond, 0, [](K k, C, double, double) {
            effet(k, "fond_couleurs", {{"couleur1", {255, 140, 60}}, {"couleur2", {230, 50, 90}}, {"couleur3", {255, 205, 110}}, {"couleur4", {70, 20, 90}}, {"variante", {4}}});
        }},
        {"fond_aurore", N_("Aurore boréale"), fon, P::Fond, 0, [](K k, C c, double, double) {
            effet(k, "etoiles", {{"genre", {2}}, {"fond", {100}}, {"taille", {std::max(0.3, px(c, 2))}}, {"nombre", {350}}});
            effet(k, "aurore");
        }},
        {"fond_hyper", N_("Voyage dans les étoiles"), fon, P::Fond, 0, [](K k, C c, double, double) {
            effet(k, "etoiles", {{"fond", {100}}, {"nombre", {900}}, {"vitesse", {180}}, {"trainee", {120}}, {"taille", {std::max(0.3, px(c, 3.5))}}});
        }},
        {"fond_ciel", N_("Ciel étoilé"), fon, P::Fond, 0, [](K k, C c, double, double) {
            effet(k, "etoiles", {{"genre", {2}}, {"fond", {100}}, {"nombre", {700}}, {"taille", {std::max(0.3, px(c, 2.6))}}, {"scintillement", {60}}});
        }},
        {"fond_or", N_("Or liquide"), fon, P::Fond, 0, [](K k, C c, double, double) {
            effet(k, "metal_liquide", {{"taille", {std::max(8.0, px(c, 420))}}, {"vitesse", {70}}});
        }},
        {"fond_eau", N_("Sous l'eau"), fon, P::Fond, 0, [](K k, C c, double, double) {
            effet(k, "degrade", {{"couleur1", {60, 190, 215}}, {"couleur2", {4, 40, 90}}, {"angle", {90}}});
            effet(k, "eau", {{"taille", {std::max(4.0, px(c, 260))}}, {"lumiere", {110}}, {"teinte", {10}}});
        }},
        {"fond_rayons", N_("Rayons qui tournent"), fon, P::Fond, 0, [](K k, C, double a, double) {
            avance(k, effet(k, "rayons_fond", {{"nombre", {14}}, {"douceur", {4}}}), "angle", 8, a);
            effet(k, "vignette", {{"force", {35}}});
        }},
        {"fond_code", N_("Pluie de code"), fon, P::Fond, 0, [](K k, C c, double, double) {
            effet(k, "remplir", {{"couleur", {0, 0, 0}}});
            effet(k, "caracteres", {{"genre", {1}}, {"taille", {std::max(4.0, px(c, 26))}}});
            effet(k, "lueur", {{"source", {1}}, {"rayon", {px(c, 8)}}, {"force", {70}}});
        }},
        {"fond_brume", N_("Brume dans la nuit"), fon, P::Fond, 0, [](K k, C c, double a, double) {
            effet(k, "degrade", {{"couleur1", {30, 38, 66}}, {"couleur2", {8, 10, 20}}, {"angle", {90}}});
            const int e = effet(k, "bruit_fractal", {{"mode", {2}}, {"taille", {std::max(2.0, px(c, 420))}}, {"contraste", {120}}, {"opacite", {60}}});
            avance(k, e, "evolution", 18, a);
            avance(k, e, "deplacement_x", px(c, 45), a);
        }},
    };
    return l;
}

const Prereglage *prereglage(const QString &id)
{
    for (const Prereglage &p : prereglages())
        if (p.id == id)
            return &p;
    return nullptr;
}

bool accepteEffets(const Calque &k)
{
    return k.genre != Genre::Son && k.genre != Genre::Camera && k.genre != Genre::Lumiere && k.genre != Genre::Nul && !k.verrou;
}

int poserPrereglage(Composition &c, const QStringList &ids, const Prereglage &p, double t, QString *nouveau)
{
    if (!p.regler || c.duree <= 0)
        return 0;
    const double image = 1 / std::max(1.0, c.ips);
    auto nom = [&] { return QCoreApplication::translate("motion", p.nom); };
    if (p.pose == PosePrereglage::Fond) {
        Calque k = nouveauCalque(Genre::Couleur, c);
        k.nom = nom();
        p.regler(k, c, 0, c.duree);
        c.calques.append(k);
        if (nouveau)
            *nouveau = k.id;
        return 1;
    }
    bool aucun = true;
    for (const QString &id : ids)
        if (const int i = c.indice(id); i >= 0 && accepteEffets(c.calques[i]))
            aucun = false;
    if (p.pose == PosePrereglage::Transition || (p.pose == PosePrereglage::Couleurs && ids.isEmpty())) {
        Calque k = nouveauCalque(Genre::Ajustement, c);
        k.nom = nom();
        if (p.pose == PosePrereglage::Transition) {     // le milieu sur la tête de lecture, sans sortir de la composition
            const double d = std::min(p.duree, c.duree);
            const double a = std::clamp(t - d / 2, 0.0, std::max(0.0, c.duree - d));
            k.entree = k.debut = a;
            k.sortie = std::max(a + image, a + d);
        }
        p.regler(k, c, k.entree, k.sortie);
        c.calques.prepend(k);
        if (nouveau)
            *nouveau = k.id;
        return 1;
    }
    if (aucun)
        return 0;
    int n = 0;
    for (const QString &id : ids) {
        const int i = c.indice(id);
        if (i < 0 || !accepteEffets(c.calques[i]))
            continue;
        Calque &k = c.calques[i];
        // le calque d'entrée et de sortie se partagent sa durée, sans se chevaucher
        const double lon = std::max(image, k.sortie - k.entree), d = std::max(image, std::min(p.duree, lon / 2));
        const double a = p.pose == PosePrereglage::Sortie ? k.sortie - d : k.entree;
        p.regler(k, c, a, p.pose == PosePrereglage::Entree || p.pose == PosePrereglage::Sortie ? a + d : k.sortie);
        ++n;
    }
    return n;
}

// ------------------------------------------------------------------ préréglages de l'utilisateur

bool enregistrerPrereglage(const QString &fichier, const Calque &k, const Composition &c, QString *erreur)
{
    Projet p;
    Composition x;
    x.id = QStringLiteral("prereglage");
    x.nom = k.nom;
    x.largeur = c.largeur;
    x.hauteur = c.hauteur;
    x.ips = c.ips;
    x.duree = std::max(0.1, k.sortie - k.entree);
    Calque v = nouveauCalque(Genre::Couleur, x);        // seulement les effets : ni texte, ni fichier du projet
    v.entree = k.entree;
    v.debut = k.entree;
    v.sortie = k.sortie;
    v.effets = k.effets;
    x.calques = {v};
    p.compositions = {x};
    p.active = x.id;
    QSaveFile f(fichier);
    if (!f.open(QIODevice::WriteOnly) || f.write(QJsonDocument(p.versJson()).toJson()) < 0 || !f.commit()) {
        if (erreur)
            *erreur = f.errorString();
        return false;
    }
    return true;
}

bool lirePrereglage(const QString &fichier, Calque &modele)
{
    QFile f(fichier);
    if (f.size() > 32 * 1024 * 1024 || !f.open(QIODevice::ReadOnly))
        return false;
    QString erreur;
    const QJsonDocument d = QJsonDocument::fromJson(f.readAll());
    if (!d.isObject())
        return false;
    const Projet p = Projet::depuisJson(d.object(), &erreur);
    if (p.compositions.isEmpty() || p.compositions[0].calques.isEmpty() || p.compositions[0].calques[0].effets.isEmpty())
        return false;
    modele = p.compositions[0].calques[0];
    return true;
}

void poserEffetsDe(const Calque &modele, Calque &k)
{
    const double d = k.entree - modele.entree;
    for (Effet e : modele.effets) {
        for (Propriete &p : e.params) {
            for (ImageCle &x : p.cles)
                x.temps += d;
            for (Modulateur &m : p.modulateurs) {
                m.debut += d;
                if (m.fin >= 0)
                    m.fin += d;
                m.temps_rythme.clear();
            }
        }
        if (e.type == QLatin1String("eclatement"))      // moment donné en secondes de la composition
            if (Propriete *q = e.param(QStringLiteral("debut")); q && !q->animee() && !q->valeur.isEmpty())
                q->valeur[0] += d;
        k.effets.append(e);
    }
}

} // namespace motion
