// Essai du cœur de Pixane Motion (sans fenêtre) : images clés et vitesses, parents, rendu (couleur, texte, forme,
// tracé qui se dessine), masques, effets, cache, modes de fusion, compositions imbriquées, .pixmot relu à l'identique.
// Usage : essai_coeur.exe <dossier de sortie>  (images d'essai écrites dedans)
#include "effets.h"
#include "projet.h"
#include "rendu.h"

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QPainter>

#include <cmath>
#include <cstdio>

using namespace motion;

static int erreurs = 0;

static void verifier(bool ok, const char *texte)
{
    std::printf("%s %s\n", ok ? "ok   " : "ÉCHEC", texte);
    if (!ok)
        ++erreurs;
}

static QRgb px(const QImage &i, int x, int y)
{
    return i.pixel(x, y);
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    const QString sortie = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QStringLiteral(".");
    QDir().mkpath(sortie);

    // ---- images clés
    Propriete p{QStringLiteral("position"), {0, 0}};
    p.ajouterCle(0, {0, 0});
    p.ajouterCle(2, {200, 100});
    verifier(std::abs(p.a(1)[0] - 100) < 1e-9 && std::abs(p.a(1)[1] - 50) < 1e-9, "linéaire : à mi-chemin au milieu");
    verifier(p.a(-1)[0] == 0 && p.a(5)[0] == 200, "avant la 1re clé / après la dernière : valeurs des bouts");
    appliquerVitesse(p, 0, Vitesse::Douce);
    verifier(p.a(0.2)[0] < 20 && std::abs(p.a(1)[0] - 100) < 1 && p.a(1.8)[0] > 180, "douce : lente au début et à la fin");
    appliquerVitesse(p, 0, Vitesse::Rebond);
    double maxi = 0;
    for (int i = 0; i <= 100; ++i)
        maxi = std::max(maxi, p.a(i * 0.02)[0]);
    verifier(maxi > 205, "rebond : dépasse la valeur d'arrivée puis revient");
    appliquerVitesse(p, 0, Vitesse::Maintien);
    verifier(p.a(1.99)[0] == 0 && p.a(2)[0] == 200, "maintien : saut d'un coup à la clé suivante");
    verifier(std::abs(courbe(0.5, {0.42, 0}, {0.58, 1}) - 0.5) < 1e-6, "courbe symétrique : 0,5 au milieu");

    // ---- composition
    Projet pr;
    Composition c;
    c.id = "comp1";
    c.nom = "Essai";
    c.largeur = 400;
    c.hauteur = 300;
    c.ips = 25;
    c.duree = 4;
    c.fond = QColor(10, 10, 30);

    Calque fond = nouveauCalque(Genre::Couleur, c);
    fond.couleur = QColor(40, 40, 60);
    Calque carre = nouveauCalque(Genre::Forme, c);
    carre.id = "carre";
    carre.taille_forme.valeur = {100, 100};
    carre.couleur = QColor(255, 0, 0);
    carre.position.ajouterCle(0, {60, 150});
    carre.position.ajouterCle(2, {340, 150});
    carre.rotation.ajouterCle(0, {0});
    carre.rotation.ajouterCle(2, {90});
    Calque enfant = nouveauCalque(Genre::Forme, c);
    enfant.id = "enfant";
    enfant.parent = "carre";
    enfant.forme = GenreForme::Ellipse;
    enfant.taille_forme.valeur = {30, 30};
    enfant.couleur = QColor(0, 255, 0);
    enfant.position.valeur = {0, -80};      // 80 px au-dessus du centre du parent
    Calque texte = nouveauCalque(Genre::Texte, c);
    texte.texte = "Pixane";
    texte.taille_texte.valeur = {48};
    texte.position.valeur = {200, 260};
    texte.effets.append(nouvelEffet("ombre"));
    Calque trait = nouveauCalque(Genre::Forme, c);
    trait.forme = GenreForme::Ellipse;
    trait.taille_forme.valeur = {200, 200};
    trait.remplir = false;
    trait.contourner = true;
    trait.couleur_contour = QColor(255, 201, 74);
    trait.epaisseur.valeur = {8};
    trait.fin_trace.ajouterCle(0, {0});
    trait.fin_trace.ajouterCle(3, {100});
    c.calques = {texte, enfant, carre, trait, fond};
    pr.compositions.append(c);
    pr.active = c.id;

    Rendu r;
    const QImage i0 = r.image(pr, c, 0);
    const QImage i1 = r.image(pr, c, 1);
    i0.save(sortie + "/coeur_0s.png");
    i1.save(sortie + "/coeur_1s.png");
    r.image(pr, c, 2).save(sortie + "/coeur_2s.png");
    verifier(qRed(px(i0, 60, 150)) > 200 && qGreen(px(i0, 60, 150)) < 50, "carré rouge à gauche à 0 s");
    verifier(qRed(px(i1, 200, 150)) > 200, "carré rouge au milieu à 1 s (animation de la position)");
    verifier(qGreen(px(i0, 60, 70)) > 200 && qRed(px(i0, 60, 70)) < 50, "enfant vert au-dessus du parent à 0 s");
    // à 1 s le parent (200, 150) a tourné de 45° : l'enfant (80 px « au-dessus ») est en haut à droite
    verifier(qGreen(px(i1, 257, 93)) > 200 && qGreen(px(i1, 200, 70)) < 100,
             "enfant qui suit la rotation du parent (45° à 1 s)");
    // tracé qui se dessine : à 0 s rien, à 3 s le cercle entier
    const QImage i3 = r.image(pr, c, 3.0);
    verifier(qRed(px(i3, 200 - 100, 150)) > 200 && qGreen(px(i3, 100, 150)) > 150, "tracé : cercle complet à 3 s");
    verifier(!(qRed(px(i0, 100, 150)) > 200 && qGreen(px(i0, 100, 150)) > 150), "tracé : rien encore à 0 s");

    // ---- masque, effets, cache, fusion
    Composition c2 = c;
    c2.id = "comp2";
    Calque plein = nouveauCalque(Genre::Couleur, c2);
    plein.couleur = Qt::white;
    Masque m;
    m.nom = "M";
    m.points = {{100, 100}, {300, 100}, {300, 200}, {100, 200}};
    m.contour = {"contour", {0}};
    m.opacite = {"opacite", {100}};
    m.expansion = {"expansion", {0}};
    plein.masques.append(m);
    c2.calques = {plein};
    c2.fond = Qt::black;
    QImage im = r.image(pr, c2, 0);
    verifier(qRed(px(im, 200, 150)) > 250 && qRed(px(im, 20, 20)) < 5, "masque : visible dedans, caché dehors");
    c2.calques[0].masques[0].inverse = true;
    im = r.image(pr, c2, 0);
    verifier(qRed(px(im, 200, 150)) < 5 && qRed(px(im, 20, 20)) > 250, "masque inversé");
    c2.calques[0].masques.clear();
    c2.calques[0].effets.append(nouvelEffet("teinte"));
    im = r.image(pr, c2, 0);
    verifier(qBlue(px(im, 200, 150)) > qRed(px(im, 200, 150)) + 50, "effet teinte (bleu)");
    // cache : un texte au-dessus sert de fenêtre
    Calque lettres = nouveauCalque(Genre::Forme, c2);
    lettres.taille_forme.valeur = {50, 50};
    lettres.position.valeur = {200, 150};
    Calque dessous = nouveauCalque(Genre::Couleur, c2);
    dessous.couleur = QColor(0, 255, 0);
    dessous.cache = Cache::Alpha;
    c2.calques = {lettres, dessous};
    im = r.image(pr, c2, 0);
    verifier(qGreen(px(im, 200, 150)) > 250 && qGreen(px(im, 20, 20)) < 5, "cache : le calque n'est visible qu'à travers celui du dessus");
    // fusion produit
    Calque haut = nouveauCalque(Genre::Couleur, c2);
    haut.couleur = QColor(128, 128, 128);
    haut.fusion = Fusion::Produit;
    Calque bas = nouveauCalque(Genre::Couleur, c2);
    bas.couleur = QColor(200, 200, 200);
    c2.calques = {haut, bas};
    im = r.image(pr, c2, 0);
    verifier(std::abs(qRed(px(im, 10, 10)) - 100) <= 2, "fusion « Produit » (200 × 128 / 255 = 100)");
    // flou
    c2.calques = {plein};
    c2.calques[0].masques = {m};
    c2.calques[0].effets = {nouvelEffet("flou")};
    im = r.image(pr, c2, 0);
    verifier(qRed(px(im, 100, 150)) > 60 && qRed(px(im, 100, 150)) < 200, "flou : bord adouci");

    // ---- composition imbriquée
    pr.compositions.append(c2);
    Calque imbr = nouveauCalque(Genre::Composition, c);
    imbr.fichier = "comp1";
    imbr.ancrage.valeur = {200, 150};
    imbr.echelle.valeur = {50, 50};
    Composition c3 = c;
    c3.id = "comp3";
    c3.fond = Qt::black;
    c3.calques = {imbr};
    pr.compositions.append(c3);
    im = r.image(pr, c3, 1);
    im.save(sortie + "/coeur_imbriquee.png");
    verifier(qRed(px(im, 200, 150)) > 200 && qRed(px(im, 20, 20)) < 20, "composition imbriquée, réduite de moitié");

    // ---- aperçu à moitié de la taille
    const QImage moitie = r.image(pr, c, 1, 0.5);
    verifier(moitie.width() == 200 && qRed(px(moitie, 100, 75)) > 200, "aperçu à 50 % : même image, plus petite");

    // projet d'essai pour la fenêtre
    {
        QFile f(sortie + "/demo.pixmot");
        Projet demo = pr;
        demo.active = "comp1";
        if (f.open(QIODevice::WriteOnly))
            f.write(QJsonDocument(demo.versJson()).toJson());
    }

    // ---- animation du texte
    {
        AnimTexte a;
        a.forme = FormeSelection::Carre;
        a.doux = false;
        a.debut.valeur = {0};
        a.fin.valeur = {50};
        verifier(partSelection(a, 0, 4, 0) == 1 && partSelection(a, 1, 4, 0) == 1 && partSelection(a, 2, 4, 0) == 0,
                 "texte : sélection nette 0-50 % = 2 lettres sur 4");
        a.fin.valeur = {62.5};
        verifier(std::abs(partSelection(a, 2, 4, 0) - 0.5) < 1e-9, "texte : lettre à moitié sur le bord de la sélection");
        a.entier = true;
        verifier(partSelection(a, 2, 4, 0) == 0, "texte : unités entières (milieu hors sélection = pas prise)");
        AnimTexte m;
        m.forme = FormeSelection::Montee;
        m.doux = false;
        verifier(partSelection(m, 0, 4, 0) < partSelection(m, 3, 4, 0) && partSelection(m, 3, 4, 0) < 1,
                 "texte : rampe montante");
        m.decalage.valeur = {-100};
        verifier(partSelection(m, 0, 4, 0) == 1 && partSelection(m, 3, 4, 0) == 1, "texte : rampe avant = tout pris (caché)");
        m.decalage.valeur = {100};
        verifier(partSelection(m, 0, 4, 0) == 0, "texte : rampe après = rien de pris (visible)");

        Composition ct;
        ct.id = "texte";
        ct.largeur = 640;
        ct.hauteur = 200;
        ct.duree = 2;
        Calque k = nouveauCalque(Genre::Texte, ct);
        k.texte = QStringLiteral("PIXANE");
        k.couleur = Qt::white;
        k.taille_texte.valeur = {100};
        k.position.valeur = {320, 100};
        k.ancrage.valeur = {0, 0};
        k.entree = 0;
        k.sortie = 2;
        const QVector<MorceauTexte> sans = morceauxTexte(k, 0);
        verifier(sans.size() == 6, "texte : 6 lettres découpées");
        k.animations_texte.append(preregTexte(2, true, 0, 1, 100));      // lettres qui montent
        const QVector<MorceauTexte> m0 = morceauxTexte(k, 0), m1 = morceauxTexte(k, 1), mm = morceauxTexte(k, 0.5);
        verifier(m0.size() == 6 && m0[0].opacite == 0 && m0[5].opacite == 0, "entrée : tout caché au début");
        verifier(m1[0].opacite == 1 && m1[5].opacite == 1 &&
                     std::abs(m1[0].chemin.boundingRect().center().y() - sans[0].chemin.boundingRect().center().y()) < 1e-6,
                 "entrée : tout à sa place à la fin");
        verifier(mm[0].opacite > mm[5].opacite && mm[0].chemin.boundingRect().top() < mm[5].chemin.boundingRect().top(),
                 "entrée : au milieu, la 1re lettre est plus avancée que la dernière");
        // sortie : le contraire
        Calque ks = k;
        ks.animations_texte = {preregTexte(0, false, 1, 1, 100)};
        verifier(morceauxTexte(ks, 1)[0].opacite == 1 && morceauxTexte(ks, 2)[0].opacite == 0, "sortie : visible puis caché");
        // ordre au hasard : toujours le même, différent de l'ordre normal
        AnimTexte h = preregTexte(7, true, 0, 1, 100);
        k.animations_texte = {h};
        const auto h1 = morceauxTexte(k, 0.4), h2 = morceauxTexte(k, 0.4);
        bool memes = true, normal = true;
        for (int i = 0; i < 6; ++i) {
            memes = memes && h1[i].opacite == h2[i].opacite;
            if (i > 0 && h1[i].opacite > h1[i - 1].opacite + 1e-9)
                normal = false;
        }
        verifier(memes && !normal, "au hasard : même tirage à chaque fois, pas dans l'ordre");
        // mot par mot
        k.texte = QStringLiteral("UN DEUX");
        k.animations_texte = {preregTexte(9, true, 0, 1, 100)};
        const auto w = morceauxTexte(k, 0.5);
        verifier(w.size() == 6 && w[0].opacite == w[1].opacite && w[2].opacite == w[5].opacite && w[0].opacite > w[2].opacite,
                 "mot par mot : les lettres d'un mot ensemble");
        // image : planche des préréglages (entrée, 5 moments)
        Rendu rt;
        const int L = 640, H = 200;
        QImage planche(L * 5, H * nombrePreregTexte(), QImage::Format_ARGB32_Premultiplied);
        planche.fill(QColor(30, 30, 40));
        k.texte = QStringLiteral("PIXANE Motion");
        k.taille_texte.valeur = {80};
        bool imagesOk = true;
        for (int n = 0; n < nombrePreregTexte(); ++n) {
            k.animations_texte = {preregTexte(n, true, 0, 1, 80)};
            Projet pt;
            ct.calques = {k};
            pt.compositions = {ct};
            pt.active = ct.id;
            QPainter q(&planche);
            for (int j = 0; j < 5; ++j) {
                const QImage im = rt.image(pt, ct, j * 0.25);
                q.drawImage(j * L, n * H, im);
                q.setPen(QColor(120, 120, 140));
                q.drawRect(j * L, n * H, L - 1, H - 1);
            }
            q.setPen(Qt::yellow);
            q.drawText(6, n * H + 16, nomPreregTexte(n));
            const QImage fin = rt.image(pt, ct, 1.0);
            imagesOk = imagesOk && qRed(px(fin, 320, 100)) + qRed(px(fin, 300, 100)) + qRed(px(fin, 340, 100)) > 0;
        }
        planche.save(sortie + "/texte_preregs.png");
        verifier(imagesOk, "préréglages : texte dessiné à la fin de l'entrée");
        // enregistré puis relu
        Projet pt;
        ct.calques = {k};
        pt.compositions = {ct};
        pt.active = ct.id;
        const Projet rl = Projet::depuisJson(pt.versJson());
        {   // projet d'essai à ouvrir dans le logiciel (calque « carre » : choisi par PIXANE_CAPTURE)
            Projet po = pt;
            po.compositions[0].calques[0].id = QStringLiteral("carre");
            po.compositions[0].duree = 2;
            QFile fo(sortie + "/texte_anim.pixmot");
            if (fo.open(QIODevice::WriteOnly))
                fo.write(QJsonDocument(po.versJson()).toJson());
        }
        verifier(QJsonDocument(rl.versJson()).toJson() == QJsonDocument(pt.versJson()).toJson() &&
                     rl.compositions[0].calques[0].animations_texte.size() == 1,
                 "animation du texte gardée dans le projet");
    }

    // ---- enregistrer / relire
    const QByteArray j = QJsonDocument(pr.versJson()).toJson();
    const Projet relu = Projet::depuisJson(QJsonDocument::fromJson(j).object());
    const QByteArray j2 = QJsonDocument(relu.versJson()).toJson();
    verifier(j == j2, ".pixmot relu à l'identique");
    const QImage a = r.image(pr, c, 1.3), b = r.image(relu, *relu.composition("comp1"), 1.3);
    verifier(a == b, "même image après relecture");

    std::printf("ERREURS : %s\n", erreurs ? QByteArray::number(erreurs).constData() : "aucune");
    return erreurs ? 1 : 0;
}
