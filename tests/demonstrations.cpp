// Fabrique trois projets de démonstration (assez longs pour bien voir) des nouveautés du 10/12/2026 :
//   1. relief en volume (texte et formes 3D épais, caméra qui tourne autour, lumières et ombres) ;
//   2. éclatement (des titres et un logo se fissurent puis tombent en morceaux) ;
//   3. suivi de caméra 3D (une vidéo de drone : caméra retrouvée, titre posé sur le sol de la vidéo).
//
//   fabrique_demos <dossier de sortie> <vidéo de drone> <logo (png)> <musique>
//
// Les projets .pixmot sont écrits dans le dossier de sortie ; le rendu se fait ensuite avec pixane-motion-export.
#include "effets.h"
#include "media.h"
#include "projet.h"
#include "rendu.h"
#include "suivi_camera.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QMatrix4x4>
#include <QPainter>

#include <random>

#include <cmath>
#include <cstdio>

using namespace motion;

namespace {

using Valeurs = std::initializer_list<std::pair<const char *, QVector<double>>>;
int g_erreurs = 0;

Effet fx(const char *type, Valeurs v = {})
{
    Effet e = nouvelEffet(QString::fromLatin1(type));
    if (e.params.isEmpty()) {
        std::printf("effet inconnu : %s\n", type);
        ++g_erreurs;
    }
    for (const auto &[id, val] : v) {
        if (Propriete *p = e.param(QString::fromLatin1(id)))
            p->valeur = val;
        else {
            std::printf("réglage inconnu : %s / %s\n", type, id);
            ++g_erreurs;
        }
    }
    return e;
}

void anim(Propriete &p, std::initializer_list<std::pair<double, QVector<double>>> cles, Vitesse v = Vitesse::Douce)
{
    for (const auto &[t, val] : cles)
        p.ajouterCle(t, val);
    p.trier();
    for (int i = 0; i + 1 < p.cles.size(); ++i)
        appliquerVitesse(p, i, v);
}

Composition comp(const QString &nom, double duree, QColor fond, double ips = 30)
{
    Composition c;
    c.id = nouvelId(QStringLiteral("comp"));
    c.nom = nom;
    c.largeur = 1920;
    c.hauteur = 1080;
    c.ips = ips;
    c.duree = duree;
    c.fond = fond;
    return c;
}

Calque &poser(Composition &c, const Calque &k)   // du dessous vers le dessus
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

Calque texte(const Composition &c, const QString &txt, double taille, QColor couleur, double entree = 0, double sortie = -1)
{
    Calque k = calque(Genre::Texte, c, txt, entree, sortie);
    k.texte = txt;
    k.police = QStringLiteral("Segoe UI Black");
    k.gras = true;
    k.taille_texte.valeur = {taille};
    k.couleur = couleur;
    return k;
}

void fondu(Calque &k, double a, double b, double c, double d)
{
    k.opacite.cles.clear();
    anim(k.opacite, {{a, {0}}, {b, {100}}, {c, {100}}, {d, {0}}});
}

Calque fond(const Composition &c, QColor centre, QColor bord)
{
    Calque k = calque(Genre::Couleur, c, QStringLiteral("Fond"));
    k.couleur = bord;
    k.effets << fx("degrade", {{"couleur1", {double(centre.red()), double(centre.green()), double(centre.blue())}},
                               {"couleur2", {double(bord.red()), double(bord.green()), double(bord.blue())}},
                               {"genre", {1}}, {"echelle", {120}}});
    return k;
}

Calque musique(const Composition &c, const QString &fichier)
{
    Calque son = calque(Genre::Son, c, QStringLiteral("Musique"));
    son.fichier = fichier;
    anim(son.volume, {{c.duree - 3, {0}}, {c.duree, {-60}}});
    return son;
}

// caméra qui tourne autour du point (cx, cy, 0) : angle a (degrés, 0 = de face), distance R, hauteur h (au-dessus)
void orbite(Calque &cam, double t0, double t1, double a0, double a1, double R, double h, double cx, double cy)
{
    for (double t = t0; t <= t1 + 1e-9; t += 0.2) {
        const double u = (t - t0) / (t1 - t0);
        const double s = u * u * (3 - 2 * u);
        const double a = (a0 + (a1 - a0) * s) * M_PI / 180;
        cam.position.ajouterCle(t, {cx + R * std::sin(a), cy - h});
        cam.position_z.ajouterCle(t, {-R * std::cos(a)});
        cam.rotation_y.ajouterCle(t, {-a * 180 / M_PI});
        cam.rotation_x.ajouterCle(t, {-std::asin(h / std::hypot(R, h)) * 180 / M_PI});
    }
}

Projet projet(const Composition &c)
{
    Projet p;
    p.compositions = {c};
    p.active = c.id;
    return p;
}

// ================================================================== 1. relief en volume
Projet relief(const QString &son)
{
    Composition c = comp(QStringLiteral("Relief en volume"), 45, QColor(6, 8, 16));
    poser(c, fond(c, QColor(34, 44, 78), QColor(5, 6, 14)));
    // sol : reçoit la lumière et les ombres
    Calque sol = calque(Genre::Forme, c, QStringLiteral("Sol"));
    sol.forme = GenreForme::Rectangle;
    sol.taille_forme.valeur = {5200, 5200};
    sol.couleur = QColor(46, 50, 66);
    sol.trois_d = true;
    sol.position.valeur = {960, 540 + 230};
    sol.position_z.valeur = {300};
    sol.rotation_x.valeur = {90};
    sol.brillance.valeur = {25};
    poser(c, sol);

    // 0-15 s : PIXANE doré, la caméra tourne autour
    Calque pix = texte(c, QStringLiteral("PIXANE"), 330, QColor(255, 190, 60), 0, 15.2);
    pix.trois_d = true;
    pix.relief.valeur = {150};
    pix.brillance.valeur = {90};
    pix.projette_ombres = true;
    fondu(pix, 0, 1.5, 14, 15.2);
    poser(c, pix);

    // 15-30 s : une étoile qui tourne sur elle-même et « 3D » rouge et blanc
    Calque et = calque(Genre::Forme, c, QStringLiteral("Étoile"), 14.6, 30.2);
    et.forme = GenreForme::Etoile;
    et.cotes = 5;
    et.taille_forme.valeur = {560, 560};
    et.couleur = QColor(80, 190, 255);
    et.trois_d = true;
    et.position.valeur = {640, 520};
    et.relief.valeur = {110};
    et.couleur_relief = QColor(20, 70, 140);
    et.brillance.valeur = {120};
    et.projette_ombres = true;
    anim(et.rotation_y, {{14.6, {0}}, {30.2, {540}}}, Vitesse::Lineaire);
    fondu(et, 14.6, 16, 29, 30.2);
    poser(c, et);
    Calque d3 = texte(c, QStringLiteral("3D"), 420, QColor(245, 245, 250), 14.6, 30.2);
    d3.trois_d = true;
    d3.position.valeur = {1330, 540};
    d3.relief.valeur = {170};
    d3.couleur_relief = QColor(200, 30, 60);
    d3.brillance.valeur = {60};
    d3.projette_ombres = true;
    anim(d3.rotation_y, {{14.6, {-35}}, {22, {35}}, {30.2, {-20}}});
    fondu(d3, 14.6, 16, 29, 30.2);
    poser(c, d3);

    // 30-45 s : EN VOLUME bascule en avant (un tour complet), lumière qui balaie
    Calque ev = texte(c, QStringLiteral("EN VOLUME"), 250, QColor(235, 238, 250), 29.6, 45);
    ev.trois_d = true;
    ev.relief.valeur = {110};
    ev.brillance.valeur = {140};
    ev.projette_ombres = true;
    anim(ev.rotation_x, {{32, {0}}, {39, {360}}});
    fondu(ev, 29.6, 31, 43.5, 45);
    poser(c, ev);

    // lumières : projecteur chaud (ombres), ambiante, contre-jour froid
    Calque spot = calque(Genre::Lumiere, c, QStringLiteral("Projecteur"));
    spot.lumiere = GenreLumiere::Projecteur;
    spot.couleur = QColor(255, 232, 200);
    spot.intensite.valeur = {135};
    spot.position.valeur = {420, -320};
    spot.position_z.valeur = {-1100};
    spot.cible.valeur = {960, 560, 0};
    spot.cone.valeur = {85};
    spot.cone_doux.valeur = {60};
    spot.ombres = true;
    spot.ombre_douceur.valeur = {18};
    anim(spot.position, {{30, {420, -320}}, {37, {1650, -320}}, {44, {420, -320}}});
    poser(c, spot);
    Calque amb = calque(Genre::Lumiere, c, QStringLiteral("Ambiante"));
    amb.lumiere = GenreLumiere::Ambiante;
    amb.couleur = QColor(150, 165, 210);
    amb.intensite.valeur = {32};
    poser(c, amb);
    Calque bleu = calque(Genre::Lumiere, c, QStringLiteral("Contre-jour"));
    bleu.lumiere = GenreLumiere::Parallele;
    bleu.couleur = QColor(110, 150, 255);
    bleu.intensite.valeur = {45};
    bleu.ombres = false;
    bleu.position.valeur = {2600, 200};
    bleu.position_z.valeur = {1600};
    bleu.cible.valeur = {960, 540, 0};
    poser(c, bleu);

    Calque cam = calque(Genre::Camera, c, QStringLiteral("Caméra"));
    cam.zoom.valeur = {2000};
    orbite(cam, 0, 15, -55, 55, 2100, 260, 960, 540);
    orbite(cam, 15.2, 30, 55, -25, 2100, 360, 960, 540);
    orbite(cam, 30.2, 45, -25, 15, 2300, 200, 960, 540);
    poser(c, cam);
    c.calques.append(musique(c, son));
    return projet(c);
}

// ================================================================== 2. éclatement
Projet eclatement(const QString &logo, const QString &son)
{
    Composition c = comp(QStringLiteral("Éclatement"), 42, QColor(14, 12, 16));
    poser(c, fond(c, QColor(58, 48, 52), QColor(10, 9, 12)));

    Calque f = texte(c, QStringLiteral("FISSURES"), 300, QColor(236, 226, 206), 0, 14);
    f.effets << fx("ombre", {{"distance", {14}}, {"douceur", {18}}, {"opacite", {70}}})
             << fx("eclatement", {{"debut", {3.5}}, {"fissures", {3.0}}, {"centre_x", {40}}, {"centre_y", {50}},
                                  {"morceaux", {90}}, {"force", {240}}, {"gravite", {650}}, {"rotation", {150}},
                                  {"epaisseur", {3}}, {"disparition", {5}}});
    fondu(f, 0, 1, 13, 14);
    poser(c, f);

    Calque l = calque(Genre::Image, c, QStringLiteral("Logo"), 13.5, 28);
    l.fichier = logo;
    const QImage li(logo);
    if (li.isNull()) {
        std::printf("logo illisible : %s\n", qPrintable(logo));
        ++g_erreurs;
    }
    l.largeur = li.width();
    l.hauteur = li.height();
    l.ancrage.valeur = {li.width() / 2.0, li.height() / 2.0};
    l.echelle.valeur = {150, 150};
    l.effets << fx("lueur", {{"rayon", {40}}, {"force", {60}}})
             << fx("eclatement", {{"debut", {18}}, {"fissures", {2.2}}, {"centre_x", {50}}, {"centre_y", {42}},
                                  {"morceaux", {150}}, {"force", {380}}, {"gravite", {800}}, {"rotation", {260}},
                                  {"epaisseur", {2}}, {"couleur", {255, 255, 255}}, {"disparition", {4}}});
    fondu(l, 13.5, 15, 27, 28);
    poser(c, l);

    Calque p = texte(c, QStringLiteral("PIXANE MOTION"), 210, QColor(255, 196, 70), 25.5, 42);
    p.effets << fx("extrusion", {{"profondeur", {26}}, {"angle", {65}}, {"melange", {55}}, {"assombrir", {75}}})
             << fx("eclatement", {{"debut", {30}}, {"fissures", {3.0}}, {"centre_x", {62}}, {"centre_y", {48}},
                                  {"morceaux", {180}}, {"force", {300}}, {"gravite", {600}}, {"rotation", {200}},
                                  {"epaisseur", {2.5}}, {"disparition", {6}}});
    fondu(p, 25.5, 27, 41, 42);
    poser(c, p);
    c.calques.append(musique(c, son));
    return projet(c);
}

// ================================================================== 3. suivi de caméra 3D
Projet suiviCamera(const QString &video, double duree, QString *rapport)
{
    const InfoMedia info = lireInfos(video);
    if (!info.ok) {
        std::printf("vidéo illisible : %s\n", qPrintable(video));
        ++g_erreurs;
        return {};
    }
    duree = std::min(duree, info.duree - 0.2);
    const double ips = info.ips > 1 ? info.ips : 30;
    Composition c = comp(QStringLiteral("Suivi de caméra 3D"), duree, Qt::black, ips);
    Calque v = calque(Genre::Video, c, QFileInfo(video).completeBaseName());
    v.fichier = video;
    v.largeur = info.largeur;
    v.hauteur = info.hauteur;
    v.ancrage.valeur = {info.largeur / 2.0, info.hauteur / 2.0};
    const double e = 100.0 * std::max(c.largeur / double(info.largeur), c.hauteur / double(info.hauteur));
    v.echelle.valeur = {e, e};
    v.son = false;
    poser(c, v);

    Videos vids;
    QElapsedTimer chrono;
    chrono.start();
    int dernier = -1;
    const CameraSuivie cs = suivreCamera([&](double t) { return vids.image(video, t); }, 0, duree - 1.0 / ips, 1.0 / ips, {},
                                         [&](int fait, int total) {
                                             const int pc = fait * 100 / std::max(1, total);
                                             if (pc / 10 != dernier) {
                                                 dernier = pc / 10;
                                                 std::printf("  suivi : %d %%\n", pc);
                                             }
                                             return true;
                                         });
    *rapport = QStringLiteral("%1 images, %2 points suivis, %3 points 3D, focale %4 px (angle de vue %5°), écart moyen %6 px, %7, %8 s%9")
                   .arg(cs.poses.size())
                   .arg(cs.pistes)
                   .arg(cs.points.size())
                   .arg(cs.focale, 0, 'f', 0)
                   .arg(2 * std::atan(cs.taille.width() / 2.0 / std::max(1.0, cs.focale)) * 180 / M_PI, 0, 'f', 1)
                   .arg(cs.erreur, 0, 'f', 2)
                   .arg(cs.rotationSeule ? QStringLiteral("rotation seule") : QStringLiteral("caméra complète"))
                   .arg(chrono.elapsed() / 1000)
                   .arg(cs.probleme.isEmpty() ? QString() : QStringLiteral(" ; ") + cs.probleme);
    std::printf("  %s\n", qPrintable(*rapport));
    if (cs.poses.isEmpty()) {
        ++g_erreurs;
        return projet(c);
    }
    appliquerCamera(c, v.id, cs, 10);
    // marques sur les points suivis (les premières secondes), titre couché sur le sol
    QString idSol;
    QVector<QString> points;
    for (const Calque &k : c.calques) {
        if (k.genre != Genre::Nul)
            continue;
        if (k.nom.startsWith(QStringLiteral("Sol")))
            idSol = k.id;
        else
            points << k.id;
    }
    for (const QString &id : points) {
        Calque m = calque(Genre::Forme, c, QStringLiteral("Marque"), 0, 9);
        m.forme = GenreForme::Ellipse;
        m.taille_forme.valeur = {30, 30};
        m.couleur = QColor(255, 60, 200);
        m.contourner = true;
        m.couleur_contour = Qt::white;
        m.epaisseur.valeur = {4};
        m.trois_d = true;
        m.parent = id;
        m.position.valeur = {0, 0};
        fondu(m, 0.3, 1, 8, 9);
        poser(c, m);
    }
    if (!idSol.isEmpty()) {
        // place du titre : sur le sol, là où la caméra regarde (un peu sous le centre) aux trois quarts du film,
        // pour qu'il reste visible longtemps pendant que le drone avance
        const Calque &sol = *c.calque(idSol);
        auto monde = [](const Calque &k, double t) {
            QMatrix4x4 m;
            const auto p = k.position.a(t);
            m.translate(float(p[0]), float(p[1]), float(k.position_z.a1(t)));
            m.rotate(float(k.rotation.a1(t)), 0, 0, 1);
            m.rotate(float(k.rotation_y.a1(t)), 0, 1, 0);
            m.rotate(float(k.rotation_x.a1(t)), 1, 0, 0);
            return m;
        };
        const Calque *cam = nullptr;
        for (const Calque &k : c.calques)
            if (k.genre == Genre::Camera)
                cam = &k;
        const QMatrix4x4 ms = monde(sol, 0);
        QPointF ici(0, 0);
        if (cam) {
            const double tf = duree * 0.72;
            const QMatrix4x4 mc = monde(*cam, tf);
            const double z = cam->zoom.a1(tf);
            const QVector3D C = mc.map(QVector3D(0, 0, 0));
            const QVector3D d = mc.mapVector(QVector3D(float(0 / z), float(190 / z), 1));
            const QVector3D g = ms.map(QVector3D(0, 0, 0)), n = ms.mapVector(QVector3D(0, 0, 1));
            const float den = QVector3D::dotProduct(d, n);
            if (std::abs(den) > 1e-6f) {
                const QVector3D P = C + d * (QVector3D::dotProduct(g - C, n) / den);
                const QVector3D l = ms.inverted().map(P);
                ici = QPointF(l.x(), l.y());
            }
        }
        Calque t = texte(c, QStringLiteral("CÔTE SAUVAGE"), 230, QColor(255, 255, 255), 1.5);
        t.trois_d = true;
        t.parent = idSol;
        t.position.valeur = {ici.x(), ici.y()};
        // couché sur la colline, puis il se redresse sur sa base, comme un panneau planté dans le paysage
        t.ancrage.valeur = {0, 230 * 0.36};
        t.relief.valeur = {38};
        anim(t.rotation_x, {{2.5, {0}}, {6, {90}}});
        t.couleur_relief = QColor(120, 135, 160);
        fondu(t, 1.5, 2.5, duree - 1.5, duree);
        poser(c, t);
    }
    Calque leg = texte(c, QStringLiteral("Suivi de caméra 3D : caméra retrouvée, titre posé sur la scène"), 44, Qt::white, 0, 8);
    leg.police = QStringLiteral("Segoe UI");
    leg.position.valeur = {960, 1000};
    leg.effets << fx("ombre", {{"distance", {4}}, {"douceur", {8}}, {"opacite", {80}}});
    fondu(leg, 0.3, 1, 7, 8);
    poser(c, leg);
    return projet(c);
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
    return true;
}

// essai rapide du suivi de caméra : scène 3D texturée filmée par une caméra connue (comme dans essai_coeur)
int essaiCamera()
{
    QImage tex(1200, 1200, QImage::Format_RGB32);
    {
        std::mt19937 rng(3);
        std::uniform_int_distribution<int> u(0, 255);
        tex.fill(QColor(120, 110, 100));
        QPainter q(&tex);
        q.setPen(Qt::NoPen);
        for (int i = 0; i < 2600; ++i) {
            q.setBrush(QColor(u(rng), u(rng), u(rng)));
            const int x = u(rng) * 1200 / 256, y = u(rng) * 1200 / 256, s = 6 + u(rng) % 40;
            if (i % 2)
                q.drawRect(x, y, s, s * (1 + u(rng) % 3) / 2);
            else
                q.drawEllipse(QPoint(x, y), s / 2, s / 2);
        }
    }
    const QString ftex = QDir::temp().filePath(QStringLiteral("pixane_essai_texture.png"));
    tex.save(ftex);
    Composition cs = comp(QStringLiteral("scene"), 2.4, QColor(70, 80, 95), 25);
    cs.largeur = 960;
    cs.hauteur = 540;
    auto plan = [&](double x, double y, double z, double rx, double ry) {
        Calque k = nouveauCalque(Genre::Image, cs);
        k.fichier = ftex;
        k.trois_d = true;
        k.ancrage.valeur = {600, 600};
        k.position.valeur = {x, y};
        k.position_z.valeur = {z};
        k.rotation_x.valeur = {rx};
        k.rotation_y.valeur = {ry};
        return k;
    };
    Calque cam = nouveauCalque(Genre::Camera, cs);
    cam.zoom.valeur = {1100};
    cam.position.ajouterCle(0, {380, 470});
    cam.position.ajouterCle(2.4, {640, 420});
    cam.position_z.ajouterCle(0, {-1300});
    cam.position_z.ajouterCle(2.4, {-950});
    cam.rotation_y.ajouterCle(0, {-6});
    cam.rotation_y.ajouterCle(2.4, {8});
    cam.rotation_x.ajouterCle(0, {3});
    cam.rotation_x.ajouterCle(2.4, {-4});
    cs.calques = {cam, plan(480, 270, 700, 0, 0), plan(480, 640, 100, 90, 0), plan(-120, 270, 100, 0, 90)};
    Projet pc = projet(cs);
    Rendu rc;
    QElapsedTimer chrono;
    chrono.start();
    const CameraSuivie res = suivreCamera([&](double t) { return rc.image(pc, pc.compositions[0], t); }, 0, 2.36, 1.0 / 25);
    std::printf("suivi : %.1f s, %d pistes, %d points 3D, focale %.0f (vraie 1100), écart %.2f px%s\n", chrono.elapsed() / 1000.0,
                res.pistes, int(res.points.size()), res.focale, res.erreur, res.rotationSeule ? " ROTATION SEULE" : "");
    auto vraie = [&](double t, QMatrix4x4 *R, QVector3D *C) {
        QMatrix4x4 m;
        const auto p = cam.position.a(t);
        m.translate(float(p[0]), float(p[1]), float(cam.position_z.a1(t)));
        m.rotate(float(cam.rotation.a1(t)), 0, 0, 1);
        m.rotate(float(cam.rotation_y.a1(t)), 0, 1, 0);
        m.rotate(float(cam.rotation_x.a1(t)), 1, 0, 0);
        *R = m;
        *C = m.map(QVector3D(0, 0, 0));
    };
    auto mat = [](const std::array<double, 9> &a) {
        QMatrix4x4 m;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                m(i, j) = float(a[size_t(i) * 3 + j]);
        return m;
    };
    QMatrix4x4 R0, Rn;
    QVector3D C0, Cn;
    vraie(0, &R0, &C0);
    vraie(res.temps.last(), &Rn, &Cn);
    const QMatrix4x4 R0i = R0.inverted(), S0i = mat(res.poses[0].R).inverted();
    auto pos = [&](int i) { return QVector3D(float(res.poses[i].C[0]), float(res.poses[i].C[1]), float(res.poses[i].C[2])); };
    const double lv = R0i.mapVector(Cn - C0).length(), ls = S0i.mapVector(pos(res.poses.size() - 1) - pos(0)).length();
    double pa = 0, pd = 0;
    for (int i = 1; i < res.poses.size(); ++i) {
        QMatrix4x4 Ri;
        QVector3D Ci;
        vraie(res.temps[i], &Ri, &Ci);
        const QMatrix4x4 d = (R0i * Ri).transposed() * (S0i * mat(res.poses[i].R));
        pa = std::max(pa, std::acos(std::clamp((d(0, 0) + d(1, 1) + d(2, 2) - 1) / 2.0, -1.0, 1.0)) * 180 / M_PI);
        pd = std::max(pd, double((R0i.mapVector(Ci - C0) / float(lv) - S0i.mapVector(pos(i) - pos(0)) / float(ls)).length()));
    }
    std::printf("écart de rotation au pire %.3f°, de trajet %.4f\n", pa, pd);
    return 0;
}

} // namespace

int main(int argc, char **argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    QGuiApplication app(argc, argv);
    const QStringList a = app.arguments();
    if (a.size() > 1 && a[1] == QLatin1String("--essai-camera"))
        return essaiCamera();
    if (a.size() < 5) {
        std::printf("fabrique_demos <dossier de sortie> <vidéo de drone> <logo> <musique> [durée du suivi]\n");
        return 2;
    }
    const QDir sortie(a[1]);
    QDir().mkpath(sortie.path());
    ecrire(relief(a[4]), sortie.filePath(QStringLiteral("1-relief-en-volume.pixmot")));
    ecrire(eclatement(a[3], a[4]), sortie.filePath(QStringLiteral("2-eclatement.pixmot")));
    if (a[2] == QLatin1String("-")) {             // sans le suivi de caméra
        std::printf("ERREURS : %s\n", g_erreurs ? qPrintable(QString::number(g_erreurs)) : "aucune");
        return g_erreurs ? 1 : 0;
    }
    QString rapport;
    const Projet s = suiviCamera(a[2], a.size() > 5 ? a[5].toDouble() : 40, &rapport);
    ecrire(s, sortie.filePath(QStringLiteral("3-suivi-camera.pixmot")));
    QFile r(sortie.filePath(QStringLiteral("suivi-camera.txt")));
    if (r.open(QIODevice::WriteOnly | QIODevice::Text))
        r.write(rapport.toUtf8() + '\n');
    std::printf("ERREURS : %s\n", g_erreurs ? qPrintable(QString::number(g_erreurs)) : "aucune");
    return g_erreurs ? 1 : 0;
}
