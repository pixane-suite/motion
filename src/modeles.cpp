#include "modeles.h"
#include "effets.h"

#include <QCoreApplication>

#include <cmath>
#include <tuple>

namespace motion {

const QVector<InfoModele> &modeles()
{
    static const QVector<InfoModele> m = {
        {N_("Bandeau : barre qui glisse (nom, fonction)"), N_("Bandeaux"), 5},
        {N_("Bandeau : ligne qui se dessine (nom, fonction)"), N_("Bandeaux"), 5},
        {N_("Titre centré (titre, sous-titre)"), N_("Titres"), 5},
        {N_("Titre de chapitre (numéro, titre)"), N_("Titres"), 5},
        {N_("Logo : apparition avec éclat"), N_("Logos"), 4},
        {N_("Transition : volets de couleur"), N_("Transitions"), 1.2},
        {N_("Transition : cercle qui s'ouvre"), N_("Transitions"), 1.2},
        {N_("Bouton « S'abonner » (réseaux sociaux)"), N_("Réseaux sociaux"), 4},
    };
    return m;
}

namespace {

QString trm(const char *s)
{
    return QCoreApplication::translate("motion", s);
}

using Cle = std::tuple<double, QVector<double>, Vitesse>;
void cles(Propriete &p, std::initializer_list<Cle> l)
{
    for (const Cle &c : l)
        p.ajouterCle(std::get<0>(c), std::get<1>(c));
    for (const Cle &c : l)
        appliquerVitesse(p, p.cleA(std::get<0>(c)), std::get<2>(c));
}

struct Fabrique {
    Composition c;
    double s, W, H, D;
    Calque forme(const QString &nom, GenreForme g, double l, double h, QColor coul, double x, double y)
    {
        Calque k = nouveauCalque(Genre::Forme, c);
        k.nom = nom;
        k.forme = g;
        k.taille_forme.valeur = {l, h};
        k.couleur = coul;
        k.position.valeur = {x, y};
        return k;
    }
    Calque texte(const QString &t, double taille, QColor coul, double x, double y, int align, bool gras = true)
    {
        Calque k = nouveauCalque(Genre::Texte, c);
        k.texte = t;
        k.nom = t;
        k.taille_texte.valeur = {taille};
        k.couleur = coul;
        k.position.valeur = {x, y};
        k.alignement = align;
        k.gras = gras;
        return k;
    }
    void publier(const QString &nom, const Calque &k, const QString &chemin) { c.publiees.append({nom, k.id, chemin}); }
};

const QColor ACCENT(79, 124, 255), JAUNE(255, 201, 74), BLANC(255, 255, 255);

} // namespace

Composition creerModele(int n, const Composition &parent)
{
    const InfoModele &info = modeles().value(n, modeles()[0]);
    Fabrique f;
    f.c.id = nouvelId(QStringLiteral("comp"));
    f.c.nom = trm(info.nom);
    f.c.largeur = parent.largeur;
    f.c.hauteur = parent.hauteur;
    f.c.ips = parent.ips;
    f.c.duree = info.duree;
    f.c.fond = Qt::transparent;
    f.W = parent.largeur;
    f.H = parent.hauteur;
    f.s = parent.hauteur / 1080.0;
    f.D = info.duree;
    const double s = f.s, W = f.W, H = f.H, D = f.D;
    QVector<Calque> ks;                      // du dessous au-dessus
    const auto E = Vitesse::Entree, S = Vitesse::Sortie, Do = Vitesse::Douce, R = Vitesse::Rebond, L = Vitesse::Lineaire;

    switch (n) {
    default:
    case 0: [&] {                                // bandeau : barre qui glisse
        Calque barre = f.forme(trm(N_("Barre")), GenreForme::Rectangle, 760 * s, 120 * s, ACCENT, 120 * s, 880 * s);
        barre.arrondi.valeur = {6 * s};
        barre.ancrage.valeur = {-380 * s, 0};          // grandit depuis son bord gauche
        cles(barre.echelle, {{0.1, {0, 100}, S}, {0.7, {100, 100}, L}, {D - 0.6, {100, 100}, E}, {D - 0.15, {0, 100}, L}});
        Calque trait = f.forme(trm(N_("Trait")), GenreForme::Rectangle, 12 * s, 120 * s, JAUNE, 126 * s, 880 * s);
        cles(trait.echelle, {{0, {100, 0}, S}, {0.35, {100, 100}, L}, {D - 0.3, {100, 100}, E}, {D, {100, 0}, L}});
        Calque nom = f.texte(trm(N_("Prénom Nom")), 58 * s, BLANC, 160 * s, 852 * s, 0);
        nom.animations_texte = {preregTexte(2, true, 0.35, 0.6, 58 * s)};
        cles(nom.opacite, {{D - 0.8, {100}, E}, {D - 0.45, {0}, L}});
        Calque fonc = f.texte(trm(N_("Fonction ou titre")), 34 * s, QColor(222, 230, 255), 162 * s, 908 * s, 0, false);
        fonc.animations_texte = {preregTexte(0, true, 0.6, 0.6, 34 * s)};
        cles(fonc.opacite, {{D - 0.8, {100}, E}, {D - 0.45, {0}, L}});
        ks = {barre, trait, fonc, nom};
        f.publier(trm(N_("Nom")), nom, QStringLiteral("texte"));
        f.publier(trm(N_("Fonction")), fonc, QStringLiteral("texte"));
        f.publier(trm(N_("Couleur")), barre, QStringLiteral("couleur"));
    }();
        break;
    case 1: [&] {                                // bandeau : ligne qui se dessine
        Calque ligne = f.forme(trm(N_("Ligne")), GenreForme::Rectangle, 6 * s, 112 * s, JAUNE, 120 * s, 872 * s);
        cles(ligne.echelle, {{0, {100, 0}, S}, {0.45, {100, 100}, L}, {D - 0.45, {100, 100}, E}, {D - 0.05, {100, 0}, L}});
        Calque nom = f.texte(trm(N_("Prénom Nom")), 56 * s, BLANC, 146 * s, 846 * s, 0);
        nom.animations_texte = {preregTexte(8, true, 0.3, 0.7, 56 * s)};
        cles(nom.opacite, {{D - 0.75, {100}, E}, {D - 0.4, {0}, L}});
        Calque fonc = f.texte(trm(N_("Fonction ou titre")), 32 * s, QColor(215, 215, 222), 148 * s, 900 * s, 0, false);
        fonc.animations_texte = {preregTexte(0, true, 0.65, 0.6, 32 * s)};
        cles(fonc.opacite, {{D - 0.75, {100}, E}, {D - 0.4, {0}, L}});
        Calque ombre = f.forme(trm(N_("Ombre")), GenreForme::Rectangle, 820 * s, 150 * s, QColor(0, 0, 0), 520 * s, 872 * s);
        ombre.effets = {nouvelEffet(QStringLiteral("flou"))};
        ombre.effets[0].param(QStringLiteral("rayon"))->valeur = {40 * s};
        cles(ombre.opacite, {{0, {0}, Do}, {0.6, {35}, L}, {D - 0.6, {35}, Do}, {D, {0}, L}});
        ks = {ombre, ligne, fonc, nom};
        f.publier(trm(N_("Nom")), nom, QStringLiteral("texte"));
        f.publier(trm(N_("Fonction")), fonc, QStringLiteral("texte"));
        f.publier(trm(N_("Couleur")), ligne, QStringLiteral("couleur"));
    }();
        break;
    case 2: [&] {                                // titre centré
        Calque titre = f.texte(trm(N_("Votre titre")), 130 * s, BLANC, W / 2, H / 2 - 40 * s, 1);
        titre.animations_texte = {preregTexte(5, true, 0.2, 1.1, 130 * s)};
        Calque ligne = f.forme(trm(N_("Ligne")), GenreForme::Rectangle, 620 * s, 4 * s, JAUNE, W / 2, H / 2 + 50 * s);
        cles(ligne.echelle, {{0.6, {0, 100}, Do}, {1.3, {100, 100}, L}});
        Calque sous = f.texte(trm(N_("Sous-titre")), 42 * s, QColor(215, 218, 230), W / 2, H / 2 + 105 * s, 1, false);
        sous.animations_texte = {preregTexte(0, true, 1.0, 0.7, 42 * s)};
        for (Calque *k : {&titre, &ligne, &sous})
            cles(k->opacite, {{D - 0.7, {100}, E}, {D - 0.1, {0}, L}});
        ks = {ligne, sous, titre};
        f.publier(trm(N_("Titre")), titre, QStringLiteral("texte"));
        f.publier(trm(N_("Sous-titre")), sous, QStringLiteral("texte"));
        f.publier(trm(N_("Couleur")), ligne, QStringLiteral("couleur"));
    }();
        break;
    case 3: [&] {                                // titre de chapitre
        Calque num = f.texte(QStringLiteral("01"), 260 * s, JAUNE, W / 2 - 45 * s, H / 2, 2);
        num.animations_texte = {preregTexte(4, true, 0.1, 0.7, 260 * s)};
        Calque sep = f.forme(trm(N_("Séparation")), GenreForme::Rectangle, 5 * s, 210 * s, BLANC, W / 2, H / 2);
        cles(sep.echelle, {{0.3, {100, 0}, S}, {0.8, {100, 100}, L}});
        Calque mot = f.texte(trm(N_("CHAPITRE")), 30 * s, JAUNE, W / 2 + 46 * s, H / 2 - 62 * s, 0);
        mot.interlettre.valeur = {8 * s};
        mot.animations_texte = {preregTexte(0, true, 0.6, 0.5, 30 * s)};
        Calque titre = f.texte(trm(N_("Titre du chapitre")), 76 * s, BLANC, W / 2 + 44 * s, H / 2 + 12 * s, 0);
        titre.animations_texte = {preregTexte(8, true, 0.7, 0.8, 76 * s)};
        for (Calque *k : {&num, &sep, &mot, &titre})
            cles(k->opacite, {{D - 0.6, {100}, E}, {D - 0.1, {0}, L}});
        ks = {sep, num, mot, titre};
        f.publier(trm(N_("Numéro")), num, QStringLiteral("texte"));
        f.publier(trm(N_("Titre")), titre, QStringLiteral("texte"));
        f.publier(trm(N_("Couleur")), num, QStringLiteral("couleur"));
    }();
        break;
    case 4: [&] {                                // logo : apparition avec éclat
        Calque anneau = f.forme(trm(N_("Anneau")), GenreForme::Ellipse, 340 * s, 340 * s, ACCENT, W / 2, H / 2);
        anneau.remplir = false;
        anneau.contourner = true;
        anneau.couleur_contour = ACCENT;
        anneau.epaisseur.valeur = {10 * s};
        cles(anneau.echelle, {{0.3, {30, 30}, S}, {1.1, {190, 190}, L}});
        cles(anneau.opacite, {{0.3, {100}, Do}, {1.1, {0}, L}});
        Calque rayons = f.forme(trm(N_("Rayons")), GenreForme::Rectangle, 8 * s, 46 * s, JAUNE, W / 2, H / 2);
        rayons.arrondi.valeur = {4 * s};
        rayons.copies.actif = true;
        rayons.copies.disposition = DispositionCopies::Cercle;
        rayons.copies.nombre = 14;
        rayons.copies.orienter = true;
        cles(rayons.copies.rayon, {{0.35, {110 * s}, S}, {1.0, {330 * s}, L}});
        cles(rayons.opacite, {{0.3, {0}, L}, {0.4, {100}, L}, {0.75, {100}, Do}, {1.05, {0}, L}});
        Calque logo = f.texte(trm(N_("LOGO")), 170 * s, BLANC, W / 2, H / 2, 1);
        cles(logo.echelle, {{0.15, {0, 0}, R}, {0.95, {100, 100}, L}});
        Effet lueur = nouvelEffet(QStringLiteral("lueur"));
        lueur.param(QStringLiteral("couleur"))->valeur = {79, 124, 255};
        lueur.param(QStringLiteral("rayon"))->valeur = {40 * s};
        cles(*lueur.param(QStringLiteral("force")), {{0.6, {180}, Do}, {1.6, {60}, L}});
        logo.effets = {lueur};
        cles(logo.opacite, {{D - 0.5, {100}, E}, {D - 0.05, {0}, L}});
        ks = {anneau, rayons, logo};
        f.publier(trm(N_("Logo (texte)")), logo, QStringLiteral("texte"));
        f.publier(trm(N_("Couleur des rayons")), rayons, QStringLiteral("couleur"));
    }();
        break;
    case 5: [&] {                                // transition : volets de couleur
        const QColor cs[3] = {ACCENT, QColor(24, 26, 38), JAUNE};
        for (int i = 0; i < 3; ++i) {
            Calque v = f.forme(trm(N_("Volet %1")).arg(i + 1), GenreForme::Rectangle, W * 1.25, H * 1.1, cs[i], -W * 0.7, H / 2);
            // arrivent l'un après l'autre (le dernier par-dessus), repartent dans l'autre ordre pour découvrir l'image
            const double d = i * 0.07, r = (2 - i) * 0.07;
            cles(v.position, {{d, {-W * 0.7, H / 2}, Do}, {0.45 + d * 0.5, {W / 2, H / 2}, L},
                              {0.6 + r * 0.5, {W / 2, H / 2}, Do}, {1.0 + r, {W * 1.7, H / 2}, L}});
            ks.append(v);
            f.publier(trm(N_("Couleur %1")).arg(i + 1), v, QStringLiteral("couleur"));
        }
    }();
        break;
    case 6: [&] {                                // transition : cercle
        const double diag = std::hypot(W, H) * 1.05;
        Calque c1 = f.forme(trm(N_("Cercle")), GenreForme::Ellipse, diag, diag, ACCENT, W / 2, H / 2);
        cles(c1.echelle, {{0, {0, 0}, E}, {0.55, {100, 100}, L}});
        cles(c1.opacite, {{0.6, {100}, Do}, {1.15, {0}, L}});
        Calque c2 = f.forme(trm(N_("Cercle intérieur")), GenreForme::Ellipse, diag, diag, QColor(24, 26, 38), W / 2, H / 2);
        cles(c2.echelle, {{0.12, {0, 0}, E}, {0.62, {100, 100}, L}});
        cles(c2.opacite, {{0.62, {100}, Do}, {1.1, {0}, L}});
        ks = {c1, c2};
        f.publier(trm(N_("Couleur")), c1, QStringLiteral("couleur"));
        f.publier(trm(N_("Couleur intérieure")), c2, QStringLiteral("couleur"));
    }();
        break;
    case 7: [&] {                                // bouton « S'abonner »
        Calque bouton = f.forme(trm(N_("Bouton")), GenreForme::Rectangle, 400 * s, 96 * s, QColor(226, 38, 38), W / 2, H * 0.82);
        bouton.arrondi.valeur = {48 * s};
        cles(bouton.echelle, {{0.1, {0, 0}, R}, {0.8, {100, 100}, L}, {1.8, {100, 100}, Do}, {1.9, {90, 90}, Do},
                              {2.05, {100, 100}, L}, {D - 0.5, {100, 100}, E}, {D - 0.1, {0, 0}, L}});
        Calque gris = f.forme(trm(N_("Bouton (après le clic)")), GenreForme::Rectangle, 400 * s, 96 * s, QColor(90, 92, 100), 0, 0);
        gris.arrondi.valeur = {48 * s};
        gris.parent = bouton.id;
        gris.position.valeur = {0, 0};
        cles(gris.opacite, {{1.85, {0}, L}, {1.95, {100}, L}});
        Calque t1 = f.texte(trm(N_("S'ABONNER")), 40 * s, BLANC, 0, 0, 1);
        t1.parent = bouton.id;
        cles(t1.opacite, {{1.85, {100}, L}, {1.95, {0}, L}});
        Calque t2 = f.texte(trm(N_("ABONNÉ ✓")), 40 * s, BLANC, 0, 0, 1);
        t2.parent = bouton.id;
        cles(t2.opacite, {{1.85, {0}, L}, {1.95, {100}, L}});
        // le pointeur de la souris arrive et clique
        Calque fleche = f.forme(trm(N_("Pointeur")), GenreForme::Polygone, 46 * s, 46 * s, BLANC, W / 2 + 330 * s, H * 0.82 + 160 * s);
        fleche.cotes = 3;
        fleche.rotation.valeur = {-20};
        fleche.contourner = true;
        fleche.couleur_contour = QColor(20, 20, 24);
        fleche.epaisseur.valeur = {4 * s};
        cles(fleche.position, {{0.9, {W / 2 + 330 * s, H * 0.82 + 160 * s}, Do}, {1.75, {W / 2 + 80 * s, H * 0.82 + 22 * s}, L}});
        cles(fleche.echelle, {{1.8, {100, 100}, Do}, {1.9, {80, 80}, Do}, {2.05, {100, 100}, L}});
        cles(fleche.opacite, {{0.8, {0}, L}, {1.0, {100}, L}, {2.6, {100}, Do}, {3.0, {0}, L}});
        ks = {bouton, gris, t1, t2, fleche};
        f.publier(trm(N_("Texte")), t1, QStringLiteral("texte"));
        f.publier(trm(N_("Texte après le clic")), t2, QStringLiteral("texte"));
        f.publier(trm(N_("Couleur")), bouton, QStringLiteral("couleur"));
    }();
        break;
    }
    // la liste des calques va du dessus au dessous
    for (int i = ks.size() - 1; i >= 0; --i) {
        ks[i].entree = 0;
        ks[i].sortie = D;
        f.c.calques.append(ks[i]);
    }
    return f.c;
}

} // namespace motion
