// Fabrique les projets d'« épreuves » : six animations refaites avec Pixane Motion pour les comparer à des vidéos de
// référence (texte flou, bord lumineux, texte créatif, texte usé, scène 3D, ouverture d'un film de festival).
//
//   fabrique_epreuves <dossier de sortie> <dossier des vidéos> <peinture (image)> <logo (png)>
//
// Le dossier des vidéos doit contenir les vidéos d'essai (côte vue du ciel, bateau, ville de nuit) et une musique.
// Chaque projet est écrit en .pixmot dans le dossier de sortie ; le rendu se fait ensuite avec pixane-motion-export.
#include "effets.h"
#include "media.h"
#include "particules.h"
#include "projet.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <cstdio>

using namespace motion;

namespace {

using Valeurs = std::initializer_list<std::pair<const char *, QVector<double>>>;

int g_erreurs = 0;

void regler(Effet &e, Valeurs v)
{
    for (const auto &[id, val] : v) {
        if (Propriete *p = e.param(QString::fromLatin1(id)))
            p->valeur = val;
        else {
            std::printf("réglage inconnu : %s / %s\n", qPrintable(e.type), id);
            ++g_erreurs;
        }
    }
}

Effet fx(const char *type, Valeurs v = {})
{
    Effet e = nouvelEffet(QString::fromLatin1(type));
    if (e.params.isEmpty() && !estParticules(e.type)) {
        std::printf("effet inconnu : %s\n", type);
        ++g_erreurs;
    }
    regler(e, v);
    return e;
}

// images clés (temps, valeur), avec une vitesse entre chacune
void anim(Propriete &p, std::initializer_list<std::pair<double, QVector<double>>> cles, Vitesse v = Vitesse::Douce)
{
    for (const auto &[t, val] : cles)
        p.ajouterCle(t, val);
    p.trier();
    for (int i = 0; i + 1 < p.cles.size(); ++i)
        appliquerVitesse(p, i, v);
}

Propriete &param(Effet &e, const char *id)
{
    Propriete *p = e.param(QString::fromLatin1(id));
    if (!p) {
        std::printf("réglage inconnu : %s / %s\n", qPrintable(e.type), id);
        ++g_erreurs;
        static Propriete vide;
        return vide;
    }
    return *p;
}

Composition nouvelleComposition(const QString &nom, double duree, QColor fond = Qt::black)
{
    Composition c;
    c.id = nouvelId(QStringLiteral("comp"));
    c.nom = nom;
    c.largeur = 1920;
    c.hauteur = 1080;
    c.ips = 30;
    c.duree = duree;
    c.fond = fond;
    return c;
}

// les calques sont ajoutés du dessous vers le dessus
Calque &poser(Composition &c, const Calque &k)
{
    c.calques.prepend(k);
    return c.calques.first();
}

Calque calque(Genre g, const Composition &c, const QString &nom, double entree = 0, double sortie = -1)
{
    Calque k = nouveauCalque(g, c);
    k.nom = nom;
    k.entree = entree;
    k.sortie = sortie < 0 ? c.duree : sortie;
    return k;
}

Calque texte(const Composition &c, const QString &txt, const QString &police, double taille, QColor couleur,
             double entree = 0, double sortie = -1)
{
    Calque k = calque(Genre::Texte, c, txt, entree, sortie);
    k.texte = txt;
    k.police = police;
    k.taille_texte.valeur = {taille};
    k.couleur = couleur;
    return k;
}

// calque transparent qui porte des particules
Calque particules(const Composition &c, const QString &nom, const QString &type, Valeurs v, double entree = 0,
                  double sortie = -1)
{
    Calque k = calque(Genre::Couleur, c, nom, entree, sortie);
    k.couleur = Qt::transparent;
    k.effets = nouveauxEffets(type);
    if (!k.effets.isEmpty())
        regler(k.effets.last(), v);
    return k;
}

Calque video(const Composition &c, const QString &fichier, double entree, double sortie, double depuis)
{
    Calque k = calque(Genre::Video, c, QFileInfo(fichier).completeBaseName(), entree, sortie);
    k.fichier = fichier;
    const InfoMedia i = lireInfos(fichier);
    if (!i.ok) {
        std::printf("vidéo illisible : %s\n", qPrintable(fichier));
        ++g_erreurs;
    }
    k.largeur = std::max(1, i.largeur);
    k.hauteur = std::max(1, i.hauteur);
    k.ancrage.valeur = {k.largeur / 2.0, k.hauteur / 2.0};
    const double e = 100.0 * std::max(c.largeur / double(k.largeur), c.hauteur / double(k.hauteur));   // remplir
    k.echelle.valeur = {e, e};
    k.debut = entree - depuis;          // la source commence « depuis » secondes plus loin
    k.son = false;
    k.volume.valeur = {-60};
    return k;
}

Calque image(const Composition &c, const QString &fichier, const QString &nom)
{
    Calque k = calque(Genre::Image, c, nom);
    k.fichier = fichier;
    const QImage i(fichier);
    if (i.isNull()) {
        std::printf("image illisible : %s\n", qPrintable(fichier));
        ++g_erreurs;
    }
    k.largeur = i.width();
    k.hauteur = i.height();
    k.ancrage.valeur = {i.width() / 2.0, i.height() / 2.0};
    return k;
}

// apparition lettre par lettre (sélection qui avance de « t0 » à « t1 ») avec les valeurs de départ données
AnimTexte apparition(double t0, double t1, double flou, double opacite, QVector<double> position = {0, 0},
                     double echelle = 100, UniteTexte u = UniteTexte::Lettre)
{
    AnimTexte a;
    a.nom = QStringLiteral("Apparition");
    a.unite = u;
    a.forme = FormeSelection::Carre;
    a.flou.valeur = {flou};
    a.opacite.valeur = {opacite};
    a.position.valeur = position;
    a.echelle.valeur = {echelle, echelle};
    anim(a.debut, {{t0, {0}}, {t1, {100}}}, Vitesse::Lineaire);
    return a;
}

// machine à écrire : les lettres apparaissent d'un coup, l'une après l'autre
AnimTexte machine(double t0, double t1)
{
    AnimTexte a;
    a.nom = QStringLiteral("Machine à écrire");
    a.entier = true;
    a.doux = false;
    a.opacite.valeur = {0};
    anim(a.debut, {{t0, {0}}, {t1, {100}}}, Vitesse::Lineaire);
    return a;
}

void fondu(Calque &k, double a, double b, double c, double d)
{
    k.opacite.cles.clear();
    anim(k.opacite, {{a, {0}}, {b, {100}}, {c, {100}}, {d, {0}}});
}

// ================================================================== 1. texte flou bleu
Projet texteFlou()
{
    Composition c = nouvelleComposition(QStringLiteral("Texte flou"), 9.5);
    const QColor blanc(Qt::white);

    // fond bleu nuit qui s'allume avec le titre
    Calque fond = calque(Genre::Couleur, c, QStringLiteral("Fond"), 2.4, 7.0);
    fond.couleur = QColor(2, 6, 14);
    fond.effets = {fx("degrade", {{"couleur1", {14, 42, 84}}, {"couleur2", {0, 0, 0}}, {"genre", {1}}, {"echelle", {130}}})};
    fondu(fond, 2.4, 3.4, 6.6, 7.0);
    poser(c, fond);

    // 1) le texte tapé, en blanc
    Calque tape = texte(c, QStringLiteral("BLUR TEXT"), QStringLiteral("Montserrat"), 64, blanc, 0, 2.5);
    tape.police = QStringLiteral("Segoe UI Semibold");
    tape.animations_texte = {machine(0.15, 1.0)};
    anim(tape.opacite, {{2.2, {100}}, {2.5, {0}}});
    poser(c, tape);

    // 2) le titre qui sort du flou, lettre par lettre, avec une lueur bleue
    Calque titre = texte(c, QStringLiteral("BLUR TEXT"), QStringLiteral("Segoe UI Black"), 150, QColor(190, 232, 255),
                         2.6, 7.0);
    titre.interlettre.valeur = {2};
    titre.animations_texte = {apparition(2.7, 5.0, 45, 0, {0, 0}, 135)};
    titre.effets = {fx("lueur", {{"couleur", {30, 140, 255}}, {"rayon", {18}}, {"force", {170}}}),
                    fx("lueur", {{"couleur", {20, 90, 255}}, {"rayon", {70}}, {"force", {110}}}),
                    fx("aberration", {{"force", {3}}})};
    anim(titre.opacite, {{6.6, {100}}, {7.0, {0}}});
    poser(c, titre);

    Calque sous = texte(c, QStringLiteral("texte bleu en douceur"), QStringLiteral("Segoe UI"), 26,
                        QColor(170, 215, 255), 3.6, 7.0);
    sous.position.valeur = {960, 640};
    sous.interlettre.valeur = {12};
    sous.animations_texte = {apparition(3.8, 5.6, 20, 0)};
    sous.effets = {fx("lueur", {{"couleur", {30, 140, 255}}, {"rayon", {12}}, {"force", {120}}})};
    anim(sous.opacite, {{6.6, {100}}, {7.0, {0}}});
    poser(c, sous);

    // 3) un deuxième texte tapé
    Calque fin = texte(c, QStringLiteral("Texte flou, astuce facile"), QStringLiteral("Segoe UI Semibold"), 56, blanc,
                       7.1, 9.5);
    fin.animations_texte = {machine(7.2, 8.4)};
    poser(c, fin);

    Projet p;
    p.compositions = {c};
    p.active = c.id;
    return p;
}

// ================================================================== 2. bouton au bord lumineux
Projet bordLumineux()
{
    Composition c = nouvelleComposition(QStringLiteral("Bord lumineux"), 8);

    Calque bouton = calque(Genre::Forme, c, QStringLiteral("Bouton"));
    bouton.forme = GenreForme::Rectangle;
    bouton.taille_forme.valeur = {560, 130};
    bouton.arrondi.valeur = {65};
    bouton.couleur = QColor(6, 6, 10);
    bouton.contourner = true;
    bouton.epaisseur.valeur = {6};
    bouton.degrade_contour = 4;                     // arc-en-ciel
    anim(bouton.angle_degrade, {{0, {0}}, {8, {900}}}, Vitesse::Lineaire);
    anim(bouton.fin_trace, {{0.3, {0}}, {1.6, {100}}});
    anim(bouton.echelle, {{0, {70, 70}}, {1.0, {100, 100}}});
    anim(bouton.opacite, {{0, {0}}, {0.4, {100}}});
    bouton.effets = {fx("lueur", {{"source", {1}}, {"rayon", {10}}, {"force", {220}}}),
                     fx("lueur", {{"source", {1}}, {"rayon", {35}}, {"force", {200}}}),
                     fx("lueur", {{"source", {1}}, {"rayon", {110}}, {"force", {160}}})};
    poser(c, bouton);

    // le reflet sous le bouton : une lueur colorée écrasée
    Calque sol = bouton;
    sol.id = nouvelId(QStringLiteral("c"));
    sol.nom = QStringLiteral("Lueur au sol");
    sol.position.valeur = {960, 640};
    sol.echelle.cles.clear();
    anim(sol.echelle, {{0, {70, 20}}, {1.0, {100, 28}}});
    sol.effets = {fx("flou", {{"rayon", {40}}}), fx("lueur", {{"source", {1}}, {"rayon", {80}}, {"force", {80}}})};
    sol.opacite.cles.clear();
    anim(sol.opacite, {{0.4, {0}}, {1.6, {45}}});
    c.calques.append(sol);                          // tout en dessous

    Calque mot = texte(c, QStringLiteral("Edge Glow"), QStringLiteral("Segoe UI Semibold"), 54, Qt::white, 1.0);
    AnimTexte a = apparition(1.2, 2.4, 25, 0, {0, 0}, 120);
    a.couleur.valeur = {255, 40, 200};
    a.force_couleur.valeur = {100};
    mot.animations_texte = {a};
    mot.effets = {fx("lueur", {{"couleur", {255, 255, 255}}, {"rayon", {10}}, {"force", {50}}})};
    poser(c, mot);

    Projet p;
    p.compositions = {c};
    p.active = c.id;
    return p;
}

// ================================================================== 3. texte créatif « MOTION »
Composition motionNoir()
{
    Composition c = nouvelleComposition(QStringLiteral("MOTION (blanc sur transparent)"), 6, Qt::transparent);
    const double x0 = 960, y0 = 540;

    // le trait qui arrive de la gauche
    Calque trait = calque(Genre::Forme, c, QStringLiteral("Trait"));
    trait.forme = GenreForme::Trace;
    trait.trace = {{-1100, 60}, {-330, 60}};
    trait.remplir = false;
    trait.contourner = true;
    trait.epaisseur.valeur = {5};
    trait.position.valeur = {x0, y0};
    anim(trait.fin_trace, {{0.0, {0}}, {0.7, {100}}}, Vitesse::Sortie);
    anim(trait.debut_trace, {{0.45, {0}}, {1.0, {100}}}, Vitesse::Entree);
    poser(c, trait);

    // le mot : chaque lettre monte et rebondit, l'une après l'autre
    Calque mot = texte(c, QStringLiteral("MOTION"), QStringLiteral("Segoe UI Black"), 190, Qt::white);
    mot.position.valeur = {x0, y0};
    AnimTexte a;
    a.nom = QStringLiteral("Lettres qui montent");
    a.position.valeur = {0, 260};
    a.rotation.valeur = {-25};
    a.opacite.valeur = {0};
    anim(a.debut, {{0.8, {0}}, {2.2, {100}}}, Vitesse::Lineaire);
    AnimTexte contour;                              // les lettres arrivent en contour, puis se remplissent
    contour.nom = QStringLiteral("Contour puis plein");
    contour.opacite_remplir.valeur = {0};
    anim(contour.debut, {{1.6, {0}}, {3.0, {100}}}, Vitesse::Lineaire);
    mot.contourner = true;
    mot.couleur_contour = Qt::white;
    mot.epaisseur.valeur = {4};
    mot.animations_texte = {a, contour};
    mot.effets = {fx("reflet", {{"distance", {0}}, {"opacite", {35}}, {"longueur", {45}}, {"flou", {2}}})};
    poser(c, mot);

    // la balle qui saute de lettre en lettre (un nul avance, la balle monte et descend)
    Calque guide = calque(Genre::Nul, c, QStringLiteral("Avance de la balle"));
    guide.position.valeur = {0, 0};
    const double l = 108;                           // largeur d'une lettre (environ)
    anim(guide.position, {{1.0, {x0 - 3 * l - 300, 0}}, {1.6, {x0 - 2.5 * l, 0}}, {3.4, {x0 + 2.5 * l, 0}},
                          {4.0, {x0 + 2.5 * l + 120, 0}}},
         Vitesse::Lineaire);
    poser(c, guide);

    Calque balle = calque(Genre::Forme, c, QStringLiteral("Balle"), 1.0, 6);
    balle.forme = GenreForme::Ellipse;
    balle.taille_forme.valeur = {34, 34};
    balle.couleur = Qt::white;
    balle.parent = guide.id;
    const double haut = y0 - 100, sommet = y0 - 300;
    QVector<std::pair<double, QVector<double>>> cles;
    cles.append({1.0, {0, y0 + 60}});
    double t = 1.6;
    for (int i = 0; i < 6; ++i, t += 0.36) {
        cles.append({t, {0, haut}});
        if (i < 5)
            cles.append({t + 0.18, {0, sommet + i * 15}});
    }
    cles.append({4.0, {0, y0 + 70}});
    for (const auto &[tc, v] : cles)
        balle.position.ajouterCle(tc, v);
    balle.position.trier();
    for (int i = 0; i + 1 < balle.position.cles.size(); ++i)   // monte en ralentissant, retombe en accélérant
        appliquerVitesse(balle.position, i, balle.position.cles[i].valeur[1] < balle.position.cles[i + 1].valeur[1]
                                                ? Vitesse::Entree : Vitesse::Sortie);
    anim(balle.echelle, {{3.9, {100, 100}}, {4.0, {160, 50}}, {4.15, {0, 0}}});
    poser(c, balle);

    // à la fin, le mot bascule et s'efface
    anim(mot.opacite, {{5.3, {100}}, {5.9, {0}}});
    return c;
}

Projet texteCreatif()
{
    Projet p;
    Composition mot = motionNoir();
    Composition c = nouvelleComposition(QStringLiteral("Texte créatif"), 12);

    Calque noir = calque(Genre::Couleur, c, QStringLiteral("Fond noir"), 0, 6);
    noir.couleur = Qt::black;
    poser(c, noir);
    Calque blanc = calque(Genre::Couleur, c, QStringLiteral("Fond blanc"), 6, 12);
    blanc.couleur = Qt::white;
    poser(c, blanc);

    Calque a = calque(Genre::Composition, c, QStringLiteral("MOTION blanc"), 0, 6);
    a.fichier = mot.id;
    a.ancrage.valeur = {960, 540};
    poser(c, a);
    Calque b = calque(Genre::Composition, c, QStringLiteral("MOTION noir"), 6, 12);
    b.fichier = mot.id;
    b.debut = 6;
    b.ancrage.valeur = {960, 540};
    b.effets = {fx("inverser", {{"force", {100}}})};
    poser(c, b);

    p.compositions = {c, mot};
    p.active = c.id;
    return p;
}

// ================================================================== 4. texte de pierre usée « DECAY »
Projet texteUse()
{
    Composition c = nouvelleComposition(QStringLiteral("Texte usé"), 10);

    Calque fond = calque(Genre::Couleur, c, QStringLiteral("Fond"));
    fond.couleur = QColor(8, 18, 22);
    Effet brume = fx("bruit_fractal", {{"genre", {0}}, {"taille", {500}}, {"complexite", {5}}, {"contraste", {120}},
                                       {"luminosite", {-25}}, {"mode", {2}}, {"opacite", {55}}});
    anim(param(brume, "evolution"), {{0, {0}}, {10, {60}}}, Vitesse::Lineaire);
    anim(param(brume, "deplacement_x"), {{0, {0}}, {10, {-80}}}, Vitesse::Lineaire);
    fond.effets = {fx("degrade", {{"couleur1", {38, 72, 82}}, {"couleur2", {3, 8, 10}}, {"genre", {1}}, {"echelle", {85}}}),
                   brume};
    poser(c, fond);

    // poussière dans la lumière
    poser(c, particules(c, QStringLiteral("Poussière"), QStringLiteral("particules_neige"),
                        {{"debit", {45}}, {"taille", {3.2}}, {"var_taille", {70}}, {"gravite", {12}}, {"vitesse", {12}},
                         {"vent", {15}}, {"turbulence", {60}}, {"opacite", {55}}, {"couleur", {200, 210, 205}},
                         {"couleur_milieu", {180, 195, 190}}, {"couleur_fin", {160, 175, 170}}, {"profondeur", {1500}},
                         {"flou_mouvement", {0}}}));

    Calque mot = texte(c, QStringLiteral("DECAY"), QStringLiteral("Impact"), 330, QColor(112, 132, 134));
    mot.gras = false;
    mot.interlettre.valeur = {6};
    mot.trois_d = true;
    anim(mot.rotation_y, {{0, {14}}, {10, {-6}}}, Vitesse::Lineaire);
    anim(mot.position_z, {{0, {250}}, {10, {-120}}}, Vitesse::Lineaire);
    anim(mot.opacite, {{0, {0}}, {1.5, {100}}, {9.2, {100}}, {10, {0}}});
    mot.effets = {
        fx("cellules", {{"genre", {1}}, {"taille", {70}}, {"contraste", {90}}, {"mode", {2}}, {"opacite", {35}}}),
        fx("bruit_fractal", {{"genre", {1}}, {"taille", {38}}, {"complexite", {6}}, {"contraste", {160}}, {"mode", {2}},
                             {"opacite", {65}}, {"variante", {7}}}),
        fx("cellules", {{"genre", {0}}, {"taille", {110}}, {"epaisseur", {2.5}}, {"contraste", {180}},
                        {"luminosite", {-30}}, {"mode", {2}}, {"opacite", {60}}, {"variante", {3}}}),
        fx("couleurs", {{"saturation", {-55}}, {"contraste", {15}}, {"luminosite", {-18}}}),
        fx("biseau", {{"taille", {9}}, {"profondeur", {250}}, {"angle", {120}}, {"hauteur", {35}}}),
        fx("extrusion", {{"profondeur", {26}}, {"angle", {75}}, {"couleur", {40, 52, 56}}, {"melange", {45}},
                         {"assombrir", {75}}}),
        fx("ombre", {{"opacite", {80}}, {"distance", {14}}, {"douceur", {22}}}),
    };
    poser(c, mot);

    Calque camera = calque(Genre::Camera, c, QStringLiteral("Caméra"));
    camera.zoom.valeur = {2666.7};
    anim(camera.position_z, {{0, {-2666.7}}, {10, {-2350}}}, Vitesse::Lineaire);
    poser(c, camera);

    Calque reglage = calque(Genre::Ajustement, c, QStringLiteral("Lumière et grain"));
    reglage.effets = {fx("rayons", {{"centre_x", {32}}, {"centre_y", {-12}}, {"longueur", {55}}, {"intensite", {55}},
                                    {"seuil", {45}}, {"couleur", {210, 235, 240}}}),
                      fx("cinema", {{"chaud", {10}}, {"froid", {45}}, {"contraste", {35}}, {"force", {80}}}),
                      fx("vignette", {{"force", {65}}}), fx("bruit", {{"force", {10}}})};
    poser(c, reglage);

    Projet p;
    p.compositions = {c};
    p.active = c.id;
    return p;
}

// ================================================================== 5. scène 3D à partir d'un tableau
Projet scene3D(const QString &peinture)
{
    Composition c = nouvelleComposition(QStringLiteral("Scène 3D"), 15);

    // ciel étoilé du début
    Calque etoiles = particules(c, QStringLiteral("Étoiles"), QStringLiteral("particules_magie"),
                                {{"emetteur", {3}}, {"x", {50}}, {"y", {50}}, {"largeur", {110}}, {"hauteur", {110}},
                                 {"debit", {40}}, {"debut", {-30}}, {"vie", {60}}, {"var_vie", {0}}, {"vitesse", {4}},
                                 {"gravite", {0}}, {"turbulence", {0}}, {"taille", {3}}, {"var_taille", {80}},
                                 {"couleur", {255, 255, 255}}, {"couleur_milieu", {230, 235, 255}},
                                 {"couleur_fin", {255, 255, 255}}, {"halo", {60}}, {"halo_rayon", {6}}},
                                0, 8.2);
    anim(etoiles.opacite, {{7.4, {100}}, {8.2, {0}}});
    poser(c, etoiles);

    const QString police = QStringLiteral("Segoe UI Semibold");
    Calque l1 = texte(c, QStringLiteral("nous allons recréer"), police, 60, QColor(255, 236, 200), 0.5, 2.3);
    l1.animations_texte = {apparition(0.6, 1.4, 18, 0, {0, 0}, 100, UniteTexte::Mot)};
    anim(l1.opacite, {{2.0, {100}}, {2.3, {0}}});
    poser(c, l1);
    Calque l2 = texte(c, QStringLiteral("TOUTE CETTE SCÈNE EN 3D"), QStringLiteral("Georgia"), 64, QColor(200, 232, 255), 2.4, 4.3);
    l2.animations_texte = {apparition(2.5, 3.3, 30, 0, {0, 0}, 160)};
    l2.effets = {fx("lueur", {{"couleur", {90, 170, 255}}, {"rayon", {20}}, {"force", {90}}})};
    anim(l2.opacite, {{4.0, {100}}, {4.3, {0}}});
    poser(c, l2);
    Calque l3 = texte(c, QStringLiteral("À PARTIR DE ZÉRO"), police, 60, Qt::white, 4.4, 6.0);
    l3.interlettre.valeur = {10};
    anim(l3.interlettre, {{4.4, {40}}, {6.0, {8}}});
    anim(l3.opacite, {{4.4, {0}}, {4.7, {100}}, {5.7, {100}}, {6.0, {0}}});
    poser(c, l3);

    // l'année, lumineuse, qui approche
    Calque annee = texte(c, QStringLiteral("1830"), QStringLiteral("Georgia"), 230, QColor(235, 235, 240), 6.0, 8.2);
    annee.animations_texte = {apparition(6.1, 6.9, 30, 0)};
    annee.effets = {fx("lueur", {{"couleur", {255, 255, 255}}, {"rayon", {22}}, {"force", {120}}})};
    anim(annee.echelle, {{6.0, {85, 85}}, {8.2, {115, 115}}}, Vitesse::Lineaire);
    anim(annee.opacite, {{7.8, {100}}, {8.2, {0}}});
    poser(c, annee);

    // la scène : le tableau au fond, une fenêtre devant, un titre doré entre les deux ; la caméra avance et glisse
    const double debutScene = 8.0;
    Calque fondTableau = image(c, peinture, QStringLiteral("Tableau"));
    fondTableau.entree = debutScene;
    fondTableau.trois_d = true;
    fondTableau.position.valeur = {960, 560};
    fondTableau.position_z.valeur = {900};
    fondTableau.echelle.valeur = {300, 300};
    anim(fondTableau.opacite, {{debutScene, {0}}, {debutScene + 0.8, {100}}});
    fondTableau.effets = {fx("cinema", {{"chaud", {50}}, {"froid", {30}}, {"contraste", {30}}, {"force", {80}}})};
    poser(c, fondTableau);

    poser(c, particules(c, QStringLiteral("Poussière dans la lumière"), QStringLiteral("particules_neige"),
                        {{"debit", {30}}, {"taille", {3}}, {"var_taille", {70}}, {"gravite", {8}}, {"vitesse", {10}},
                         {"turbulence", {50}}, {"opacite", {50}}, {"couleur", {255, 230, 190}},
                         {"couleur_milieu", {255, 220, 170}}, {"couleur_fin", {255, 210, 160}}}, debutScene));

    Calque titre = texte(c, QStringLiteral("PARIS"), QStringLiteral("Georgia"), 150, QColor(232, 186, 92), debutScene + 2.5);
    titre.trois_d = true;
    titre.position.valeur = {1250, 330};
    titre.position_z.valeur = {300};
    titre.rotation_y.valeur = {-25};
    titre.animations_texte = {apparition(debutScene + 2.6, debutScene + 3.8, 20, 0, {0, 0}, 100)};
    titre.effets = {fx("biseau", {{"taille", {5}}, {"profondeur", {200}}}),
                    fx("ombre", {{"opacite", {70}}, {"distance", {10}}, {"douceur", {14}}})};
    poser(c, titre);

    // fenêtre (cadre et croisillons) au premier plan
    auto barre = [&](const QString &nom, double x, double y, double l, double h) {
        Calque b = calque(Genre::Forme, c, nom, debutScene);
        b.forme = GenreForme::Rectangle;
        b.taille_forme.valeur = {l, h};
        b.couleur = QColor(28, 20, 14);
        b.trois_d = true;
        b.position.valeur = {x, y};
        b.position_z.valeur = {-900};
        b.effets = {fx("biseau", {{"taille", {6}}, {"profondeur", {120}}}),
                    fx("bruit_fractal", {{"genre", {1}}, {"taille", {30}}, {"mode", {2}}, {"opacite", {40}}})};
        poser(c, b);
    };
    barre(QStringLiteral("Fenêtre : haut"), 960, -40, 2600, 260);
    barre(QStringLiteral("Fenêtre : bas"), 960, 1120, 2600, 260);
    barre(QStringLiteral("Fenêtre : gauche"), -280, 540, 420, 1500);
    barre(QStringLiteral("Fenêtre : droite"), 2200, 540, 420, 1500);
    barre(QStringLiteral("Fenêtre : montant"), 960, 540, 50, 1500);
    barre(QStringLiteral("Fenêtre : traverse"), 960, 540, 2600, 50);

    Calque camera = calque(Genre::Camera, c, QStringLiteral("Caméra"), debutScene);
    camera.zoom.valeur = {2666.7};
    camera.profondeur_champ = true;
    camera.ouverture.valeur = {18};
    anim(camera.position, {{debutScene, {760, 560}}, {15, {1120, 520}}}, Vitesse::Douce);
    anim(camera.position_z, {{debutScene, {-2700}}, {15, {-700}}}, Vitesse::Douce);
    anim(camera.mise_au_point, {{debutScene, {1900}}, {15, {1500}}}, Vitesse::Douce);
    poser(c, camera);

    Calque reglage = calque(Genre::Ajustement, c, QStringLiteral("Lumière"), debutScene);
    reglage.effets = {fx("rayons", {{"centre_x", {75}}, {"centre_y", {10}}, {"longueur", {40}}, {"intensite", {45}},
                                    {"seuil", {60}}, {"couleur", {255, 225, 170}}}),
                      fx("vignette", {{"force", {55}}})};
    poser(c, reglage);

    Projet p;
    p.compositions = {c};
    p.active = c.id;
    return p;
}

// ================================================================== 6. ouverture de film de festival
Projet filmFestival(const QString &videos, const QString &logo)
{
    Composition c = nouvelleComposition(QStringLiteral("Film de festival"), 16);
    const QDir d(videos);
    const QString cote = d.filePath(QStringLiteral("drone coast-Serg Alesenko.mp4"));
    const QString ville = d.filePath(QStringLiteral("ville de nuit-Corentin Jacquemaire.mp4"));
    const QString bateau = d.filePath(QStringLiteral("bateau-Los Muertos Crew.mp4"));
    const QString musique = d.filePath(QStringLiteral("lo-fi-music-BLESKSOUND-640993-Pixabay.mp3"));

    // plans, du dessous vers le dessus
    Calque v1 = video(c, cote, 3.4, 6.4, 2);
    v1.effets = {fx("cinema", {{"chaud", {60}}, {"froid", {40}}, {"contraste", {40}}, {"force", {90}}})};
    anim(v1.echelle, {{3.4, {v1.echelle.valeur[0] * 1.12, v1.echelle.valeur[1] * 1.12}},
                      {6.4, {v1.echelle.valeur[0], v1.echelle.valeur[1]}}}, Vitesse::Lineaire);
    poser(c, v1);
    Calque v2 = video(c, ville, 6.4, 9.2, 4);
    v2.effets = {fx("cinema", {{"chaud", {20}}, {"froid", {70}}, {"contraste", {45}}, {"force", {90}}}),
                 fx("teinte", {{"couleur", {30, 200, 210}}, {"force", {18}}})};
    poser(c, v2);
    Calque v3 = video(c, bateau, 9.2, 11.6, 3);
    v3.effets = {fx("cinema", {{"chaud", {70}}, {"froid", {25}}, {"contraste", {35}}, {"force", {90}}})};
    anim(v3.rotation, {{9.2, {-2}}, {11.6, {2}}}, Vitesse::Lineaire);
    anim(v3.echelle, {{9.2, {v3.echelle.valeur[0] * 1.08, v3.echelle.valeur[1] * 1.08}},
                      {11.6, {v3.echelle.valeur[0] * 1.08, v3.echelle.valeur[1] * 1.08}}});
    poser(c, v3);
    Calque v4 = video(c, cote, 11.6, 16, 12);
    v4.effets = {fx("cinema", {{"chaud", {55}}, {"froid", {35}}, {"contraste", {30}}, {"force", {85}}})};
    anim(v4.opacite, {{15.2, {100}}, {16, {0}}});
    poser(c, v4);

    // ouverture : le logo s'allume dans le noir
    Calque eclat = particules(c, QStringLiteral("Poussière lumineuse"), QStringLiteral("particules_magie"),
                              {{"x", {50}}, {"y", {50}}, {"largeur", {30}}, {"debit", {70}}, {"couleur", {200, 230, 255}},
                               {"couleur_milieu", {90, 160, 255}}, {"couleur_fin", {60, 100, 255}}},
                              0.4, 3.6);
    poser(c, eclat);
    Calque marque = image(c, logo, QStringLiteral("Logo"));
    marque.entree = 0.3;
    marque.sortie = 3.6;
    marque.position.valeur = {960, 520};
    anim(marque.echelle, {{0.3, {20, 20}}, {1.4, {62, 62}}, {3.6, {72, 72}}});
    anim(marque.opacite, {{0.3, {0}}, {0.9, {100}}, {3.2, {100}}, {3.6, {0}}});
    marque.effets = {fx("lueur", {{"couleur", {80, 150, 255}}, {"rayon", {40}}, {"force", {120}}}),
                     fx("rayons", {{"longueur", {35}}, {"intensite", {60}}, {"seuil", {40}}, {"couleur", {170, 200, 255}}})};
    poser(c, marque);

    // titres
    Calque film = texte(c, QStringLiteral("UN FILM PIXANE"), QStringLiteral("Bahnschrift"), 56, Qt::white, 4.0, 6.2);
    film.gras = false;
    anim(film.interlettre, {{4.0, {12}}, {6.2, {26}}}, Vitesse::Lineaire);
    anim(film.opacite, {{4.0, {0}}, {4.6, {100}}, {5.8, {100}}, {6.2, {0}}});
    poser(c, film);

    Calque fin = texte(c, QStringLiteral("À L'ANNÉE PROCHAINE"), QStringLiteral("Bahnschrift"), 96, Qt::white, 12.2);
    anim(fin.interlettre, {{12.2, {40}}, {16, {8}}});
    fin.animations_texte = {apparition(12.3, 13.6, 25, 0, {0, 0}, 100)};
    fin.effets = {fx("ombre", {{"opacite", {60}}, {"distance", {4}}, {"douceur", {18}}})};
    anim(fin.opacite, {{15.2, {100}}, {16, {0}}});
    poser(c, fin);

    // éclairs blancs aux changements de plan
    Calque flash = calque(Genre::Couleur, c, QStringLiteral("Éclairs"), 3.2);
    flash.couleur = Qt::white;
    flash.fusion = Fusion::Addition;
    anim(flash.opacite, {{3.2, {0}}, {3.4, {75}}, {3.8, {0}}, {6.3, {0}}, {6.4, {80}}, {6.7, {0}}, {9.1, {0}},
                         {9.2, {70}}, {9.5, {0}}, {11.5, {0}}, {11.6, {70}}, {11.9, {0}}});
    poser(c, flash);

    Calque reglage = calque(Genre::Ajustement, c, QStringLiteral("Image cinéma"), 3.4);
    reglage.effets = {fx("vignette", {{"force", {50}}}), fx("bruit", {{"force", {8}}}), fx("aberration", {{"force", {2}}})};
    poser(c, reglage);

    Calque son = calque(Genre::Son, c, QStringLiteral("Musique"));
    son.fichier = musique;
    anim(son.volume, {{14.5, {0}}, {16, {-60}}});
    c.calques.append(son);

    Projet p;
    p.compositions = {c};
    p.active = c.id;
    return p;
}

bool ecrire(const Projet &p, const QString &fichier)
{
    QFile f(fichier);
    if (!f.open(QIODevice::WriteOnly)) {
        std::printf("impossible d'écrire %s\n", qPrintable(fichier));
        ++g_erreurs;
        return false;
    }
    f.write(QJsonDocument(p.versJson()).toJson());
    std::printf("écrit : %s\n", qPrintable(fichier));
    return true;
}

} // namespace

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    const QStringList a = app.arguments();
    if (a.size() < 5) {
        std::printf("fabrique_epreuves <dossier de sortie> <dossier des vidéos> <peinture> <logo>\n");
        return 2;
    }
    const QDir sortie(a[1]);
    QDir().mkpath(sortie.path());
    ecrire(texteFlou(), sortie.filePath(QStringLiteral("1-texte-flou.pixmot")));
    ecrire(bordLumineux(), sortie.filePath(QStringLiteral("2-bord-lumineux.pixmot")));
    ecrire(texteCreatif(), sortie.filePath(QStringLiteral("3-texte-creatif.pixmot")));
    ecrire(texteUse(), sortie.filePath(QStringLiteral("4-texte-use.pixmot")));
    ecrire(scene3D(a[3]), sortie.filePath(QStringLiteral("0-scene-3d.pixmot")));
    ecrire(filmFestival(a[2], a[4]), sortie.filePath(QStringLiteral("5-film-festival.pixmot")));
    std::printf("ERREURS : %s\n", g_erreurs ? qPrintable(QString::number(g_erreurs)) : "aucune");
    return g_erreurs ? 1 : 0;
}
