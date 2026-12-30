// Essai du cœur de Pixane Motion (sans fenêtre) : images clés et vitesses, parents, rendu (couleur, texte, forme,
// tracé qui se dessine), masques, effets, cache, modes de fusion, compositions imbriquées, .pixmot relu à l'identique.
// Usage : essai_coeur.exe <dossier de sortie>  (images d'essai écrites dedans)
#include "carte3d.h"
#include "changements.h"
#include "lumieres.h"
#include "integres.h"
#include <QBuffer>
#include "effets.h"
#include <QSet>
#include "ofx_hote.h"
#include "projet.h"
#include "lottie.h"
#include "marionnette.h"
#include "psd.h"
#include "auto_anim.h"
#include "scripts.h"
#include "page_web.h"
#include "particules.h"
#include "incrustation.h"
#include "etalonnage.h"
#include "modeles.h"
#include "cles.h"
#include "ligne_commande.h"
#include "detourage_ia.h"
#include "exportation.h"
#include "rendu.h"
#include <random>
#include <QMatrix4x4>
#include "relief.h"
#include "modele3d.h"
#include "scene3d.h"
#include "armature3d.h"
#include "environnement3d.h"
#include "trace.h"
#include "contours.h"
#include "agencement.h"
#include "expressions.h"
#include "animations_pretes.h"
#include "import_lottie.h"
#include "import_svg.h"
#include "suivi_camera.h"
#include "suivi.h"
#include "media.h"
#include "rythme.h"

#include <QDir>
#include <QFont>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QProcess>
#include <QFile>
#include <QGuiApplication>
#include <QJsonArray>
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

// ---- objets .obj, .stl, .ply et scènes en taches (.ply, .splat, .spz)
static void essaiObjetsEtScenes(const QString &sortie)
{
    auto ecrire = [&](const char *nom, const QByteArray &o) {
        QFile f(sortie + '/' + nom);
        f.open(QIODevice::WriteOnly);
        f.write(o);
        return f.fileName();
    };
    auto rendre = [&](const QString &f, double t, auto regler) {
        Composition c;
        c.id = "scene";
        c.largeur = 640;
        c.hauteur = 360;
        c.fond = QColor(0, 0, 0);
        Calque k = nouveauCalque(Genre::Modele, c);
        k.fichier = f;
        k.nuage = !chargerModele(f)->taches.empty();
        regler(k);
        c.calques = {k};
        Projet p;
        p.compositions = {c};
        Rendu r;
        return r.image(p, p.compositions[0], t).convertToFormat(QImage::Format_RGB32);
    };
    auto rien = [](Calque &) {};
    auto ecart = [](const QImage &a, const QImage &b) {
        int m = 0;
        for (int y = 0; y < a.height(); ++y)
            for (int x = 0; x < a.width(); ++x) {
                const QRgb p = a.pixel(x, y), q = b.pixel(x, y);
                m = std::max({m, std::abs(qRed(p) - qRed(q)), std::abs(qGreen(p) - qGreen(q)), std::abs(qBlue(p) - qBlue(q))});
            }
        return m;
    };
    auto allumes = [](const QImage &i) {
        int n = 0;
        for (int y = 0; y < i.height(); ++y)
            for (int x = 0; x < i.width(); ++x)
                n += qGray(i.pixel(x, y)) > 10;
        return n;
    };

    // un tétraèdre : le même dans chaque format (Z vers le haut en .stl)
    const QByteArray objet = "mtllib tetra.mtl\nv 0 0 0\nv 1 0 0\nv 0 1 0\nv 0 0 1\nvt 0 0\nvt 1 0\nvt 0 1\n"
                             "usemtl rouge peint\nf 1 3 2\nf 1 2 4\nusemtl image\nf -4/1 -1/2 -2/3\nf 2/1 3/2 \\\n 4/3\n";
    QImage tx(8, 8, QImage::Format_RGB32);
    tx.fill(QColor(0, 200, 0));
    tx.save(sortie + "/ma texture.png");
    ecrire("tetra.mtl", "newmtl rouge peint\r\nKd 0.9 0.1 0.1\r\nnewmtl image\r\nKd 1 1 1\r\nmap_Kd -s 1 1 1 C:\\ailleurs\\ma texture.png\r\n");
    const auto mo = chargerModele(ecrire("tetra.obj", objet));
    verifier(mo->ok() && mo->triangles == 4 && mo->primitives.size() == 2 && mo->matieres.size() == 2 && !mo->matieres[1].texture.isNull() &&
                 std::abs(mo->matieres[0].couleur.x() - 0.9f) < 1e-4f && mo->max == QVector3D(1, 1, 1),
             ".obj : faces, matières du .mtl et texture à côté du fichier");
    auto biais = [](Calque &k) { k.rotation_y.valeur = {-30}; k.rotation_x.valeur = {-20}; };
    const QImage io = rendre(sortie + "/tetra.obj", 0, biais);
    io.save(sortie + "/scene_obj.png");
    int vert = 0;
    for (int y = 0; y < 360; ++y)
        for (int x = 0; x < 640; ++x)
            vert += qGreen(io.pixel(x, y)) > 60 && qRed(io.pixel(x, y)) < 60;
    verifier(vert > 3000, ".obj : la texture est dessinée");

    const float T[4][3][3] = {{{0, 0, 0}, {0, 0, 1}, {1, 0, 0}}, {{0, 0, 0}, {1, 0, 0}, {0, -1, 0}},   // (x, y, z) rangé (x, -z, y)
                              {{0, 0, 0}, {0, -1, 0}, {0, 0, 1}}, {{1, 0, 0}, {0, 0, 1}, {0, -1, 0}}};
    QByteArray sb(80, ' '), st = "solid essai\n";
    sb.replace(0, 5, "solid");                       // piège courant : un binaire qui commence par « solid »
    const quint32 quatre = 4;
    sb.append(reinterpret_cast<const char *>(&quatre), 4);
    for (const auto &t : T) {
        sb.append(QByteArray(12, 0));
        sb.append(reinterpret_cast<const char *>(t), 36);
        sb.append(QByteArray(2, 0));
        st += "facet normal 0 0 0\n outer loop\n";
        for (const auto &v : t)
            st += "  vertex " + QByteArray::number(v[0]) + ' ' + QByteArray::number(v[1]) + ' ' + QByteArray::number(v[2]) + '\n';
        st += " endloop\nendfacet\n";
    }
    const auto m1 = chargerModele(ecrire("tetra.stl", sb)), m2 = chargerModele(ecrire("tetra_texte.stl", st + "endsolid\n"));
    verifier(m1->ok() && m2->ok() && m1->triangles == 4 && m2->triangles == 4 && m1->max == QVector3D(1, 1, 1) && m1->min == QVector3D(0, 0, 0),
             ".stl : binaire et texte, redressé");
    const QImage is = rendre(sortie + "/tetra.stl", 0, biais);
    verifier(ecart(is, rendre(sortie + "/tetra_texte.stl", 0, biais)) == 0 && std::abs(allumes(is) - allumes(io)) < 60,
             ".stl : même dessin en texte et en binaire, même forme que le .obj");
    const QByteArray ply = "ply\nformat ascii 1.0\ncomment essai\nelement vertex 4\nproperty float x\nproperty float y\nproperty float z\n"
                           "property uchar red\nproperty uchar green\nproperty uchar blue\nelement face 4\nproperty list uchar int vertex_indices\n"
                           "end_header\n0 0 0 0 0 255\n1 0 0 0 0 255\n0 1 0 0 0 255\n0 0 1 0 0 255\n3 0 2 1\n3 0 1 3\n3 0 3 2\n3 1 2 3\n";
    const auto mp = chargerModele(ecrire("tetra.ply", ply));
    const QImage ip = rendre(sortie + "/tetra.ply", 0, biais);
    int bleu = 0;
    for (int y = 0; y < 360; ++y)
        for (int x = 0; x < 640; ++x)
            bleu += qBlue(ip.pixel(x, y)) > 60 && qRed(ip.pixel(x, y)) < 60;
    verifier(mp->ok() && mp->triangles == 4 && std::abs(bleu - allumes(io)) < allumes(io) * 0.03,
             ".ply : maillage avec la couleur de chaque sommet");
    const QByteArray points = "ply\nformat ascii 1.0\nelement vertex 3\nproperty float x\nproperty float y\nproperty float z\n"
                              "property uchar red\nproperty uchar green\nproperty uchar blue\nend_header\n0 0 0 255 0 0\n1 0 0 255 0 0\n0 1 0 255 0 0\n";
    const auto mn = chargerModele(ecrire("points.ply", points));
    verifier(mn->ok() && mn->taches.size() == 3 && allumes(rendre(sortie + "/points.ply", 0, rien)) > 200, ".ply : nuage de points");

    // la même petite scène de taches allongées et tournées, dans chaque format
    struct T3 { float p[3], s[3], q[4]; int c[4]; };   // repère habituel de ces fichiers : Y vers le bas, Z vers le fond
    std::vector<T3> l;
    for (int i = 0; i < 40; ++i) {
        const float a = i * 0.7f, r = 0.3f + 0.02f * i;
        T3 t{{r * std::cos(a), r * std::sin(a) - 0.01f * i, 0.015f * i}, {0.25f, 0.05f, 0.02f}, {std::cos(a / 2), 0, 0, std::sin(a / 2)},
             {(i * 53) % 256, (i * 97) % 256, (i * 31) % 256, 230}};
        // valeurs que chaque format sait écrire presque exactement
        for (float &s : t.s)
            s = std::exp(std::round((std::log(s) + 10) * 16) / 16 - 10);
        l.push_back(t);
    }
    QByteArray splat, gs = "ply\nformat binary_little_endian 1.0\nelement vertex 40\n", spz2, spz3, comp;
    auto f32 = [](QByteArray &b, float x) { b.append(reinterpret_cast<const char *>(&x), 4); };
    for (const char *n : {"x", "y", "z", "nx", "ny", "nz", "f_dc_0", "f_dc_1", "f_dc_2", "f_rest_0", "opacity", "scale_0", "scale_1", "scale_2",
                          "rot_0", "rot_1", "rot_2", "rot_3"})
        gs += QByteArray("property float ") + n + '\n';
    gs += "end_header\n";
    QByteArray sp[2][5];                              // positions, opacités, couleurs, échelles, rotations
    for (const T3 &t : l) {
        for (float x : t.p) f32(splat, x);
        for (float x : t.s) f32(splat, x);
        for (int x : t.c) splat.append(char(x));
        for (float x : t.q) splat.append(char(std::clamp(int(std::lround(x * 128 + 128)), 0, 255)));
        for (float x : t.p) f32(gs, x);
        for (int i = 0; i < 3; ++i) f32(gs, 0);
        for (int i = 0; i < 3; ++i) f32(gs, (t.c[i] / 255.f - 0.5f) / 0.28209479f);
        f32(gs, 0.3f);
        f32(gs, -std::log(255.f / t.c[3] - 1));
        for (float x : t.s) f32(gs, std::log(x));
        for (float x : t.q) f32(gs, x);
        for (int v = 0; v < 2; ++v) {                 // .spz : Y vers le haut, Z vers l'avant ; versions 2 et 3
            const float p[3] = {t.p[0], -t.p[1], -t.p[2]}, q[4] = {t.q[1], -t.q[2], -t.q[3], t.q[0]};   // x, y, z, w
            for (float x : p) {
                const qint32 e = qint32(std::lround(x * 4096));
                sp[v][0].append(reinterpret_cast<const char *>(&e), 3);
            }
            sp[v][1].append(char(t.c[3]));
            for (int i = 0; i < 3; ++i)
                sp[v][2].append(char(std::clamp(int(std::lround(((t.c[i] / 255.f - 0.5f) / 0.28209479f * 0.15f + 0.5f) * 255)), 0, 255)));
            for (float x : t.s)
                sp[v][3].append(char(std::lround((std::log(x) + 10) * 16)));
            if (v == 0) {
                const float g = q[3] < 0 ? -1.f : 1.f;
                for (int i = 0; i < 3; ++i)
                    sp[v][4].append(char(std::clamp(int(std::lround((q[i] * g + 1) * 127.5f)), 0, 255)));
            } else {
                int grand = 0;
                for (int i = 1; i < 4; ++i)
                    if (std::abs(q[i]) > std::abs(q[grand]))
                        grand = i;
                quint32 e = quint32(grand);
                for (int i = 0; i < 4; ++i)
                    if (i != grand)
                        e = (e << 10) | (quint32((q[i] < 0) != (q[grand] < 0)) << 9) | quint32(511 * std::abs(q[i]) / 0.70710678f + 0.5f);
                sp[v][4].append(reinterpret_cast<const char *>(&e), 4);
            }
        }
    }
    for (int v = 0; v < 2; ++v) {
        QByteArray &o = v ? spz3 : spz2;
        const quint32 e[3] = {0x5053474e, quint32(v + 2), 40};
        o.append(reinterpret_cast<const char *>(e), 12);
        o.append(char(0)).append(char(12)).append(char(0)).append(char(0));
        for (const QByteArray &x : sp[v])
            o += x;
        o = qCompress(o).mid(4);                      // zlib : lu comme gzip
    }
    // .ply compressé : un paquet de 40 taches
    comp = "ply\nformat binary_little_endian 1.0\nelement chunk 1\n";
    for (const char *n : {"min_x", "min_y", "min_z", "max_x", "max_y", "max_z", "min_scale_x", "min_scale_y", "min_scale_z", "max_scale_x",
                          "max_scale_y", "max_scale_z"})
        comp += QByteArray("property float ") + n + '\n';
    comp += "element vertex 40\nproperty uint packed_position\nproperty uint packed_rotation\nproperty uint packed_scale\nproperty uint packed_color\nend_header\n";
    for (int i = 0; i < 6; ++i) f32(comp, i < 3 ? -2.f : 2.f);
    for (int i = 0; i < 6; ++i) f32(comp, i < 3 ? -5.f : 0.f);
    for (const T3 &t : l) {
        auto e = [](float x, int b) { return quint32(std::lround(std::clamp(x, 0.f, 1.f) * float((1 << b) - 1))); };
        auto trois = [&](float a, float b, float c) { return (e(a, 11) << 21) | (e(b, 10) << 11) | e(c, 11); };
        int grand = 0;
        for (int i = 1; i < 4; ++i)
            if (std::abs(t.q[i]) > std::abs(t.q[grand]))
                grand = i;
        quint32 r = quint32(grand);
        for (int i = 0; i < 4; ++i)
            if (i != grand)
                r = (r << 10) | e(t.q[i] * (t.q[grand] < 0 ? -1.f : 1.f) / 1.41421356f + 0.5f, 10);
        const quint32 o[4] = {trois((t.p[0] + 2) / 4, (t.p[1] + 2) / 4, (t.p[2] + 2) / 4), r,
                              trois((std::log(t.s[0]) + 5) / 5, (std::log(t.s[1]) + 5) / 5, (std::log(t.s[2]) + 5) / 5),
                              (quint32(t.c[0]) << 24) | (quint32(t.c[1]) << 16) | (quint32(t.c[2]) << 8) | quint32(t.c[3])};
        comp.append(reinterpret_cast<const char *>(o), 16);
    }
    auto tourne = [](Calque &k) { k.rotation_y.valeur = {25}; };
    const QImage ref = rendre(ecrire("scene.ply", gs), 0, tourne);
    ref.save(sortie + "/scene_taches.png");
    const QString autres[4] = {ecrire("scene.splat", splat), ecrire("scene2.spz", spz2), ecrire("scene3.spz", spz3), ecrire("scene_compresse.ply", comp)};
    verifier(chargerModele(sortie + "/scene.ply")->taches.size() == 40 && allumes(ref) > 5000, "scène en taches : .ply lu et dessiné");
    for (const QString &f : autres) {
        const int e = chargerModele(f)->ok() ? ecart(ref, rendre(f, 0, tourne)) : 999;
        std::printf("      (%s : écart le plus grand %d sur 255)\n", QFileInfo(f).fileName().toUtf8().constData(), e);
        verifier(e <= 24, "scène en taches : même image que le .ply");
    }
    // le haut du fichier (Y négatif) est en haut de l'image, la tache la plus proche (Z petit) devant
    {
        QByteArray s;
        auto une = [&](float x, float y, float z, int r, int v, int b) {
            for (float q : {x, y, z, 0.12f, 0.12f, 0.12f}) f32(s, q);
            s.append(char(r)).append(char(v)).append(char(b)).append(char(255));
            s.append(char(255)).append(char(128)).append(char(128)).append(char(128));
        };
        une(0, -1, 0, 255, 0, 0);
        une(0, 1, 1, 0, 255, 0);
        une(0, 1, 0, 0, 0, 255);
        const QImage i = rendre(ecrire("sens.splat", s), 0, rien);
        i.save(sortie + "/scene_sens.png");
        const QColor h = i.pixelColor(320, 72), b = i.pixelColor(320, 288);
        verifier(h.red() > 180 && h.blue() < 40 && b.blue() > 180 && b.green() < 60, "scène en taches : à l'endroit, la plus proche devant");
    }
    // fichiers coupés ou abîmés : refusés, jamais de plantage
    bool refuses = true;
    for (const auto &[ext, o] : {std::pair{"ply", gs}, std::pair{"spz", spz3}, std::pair{"splat", splat}, std::pair{"ply", comp},
                                 std::pair{"ply", ply}, std::pair{"stl", sb}, std::pair{"obj", objet}}) {
        int n = 0;
        for (const qsizetype t : {qsizetype(0), qsizetype(3), o.size() / 3, o.size() - 5}) {
            const auto m = chargerModele(ecrire(qPrintable(QStringLiteral("abime%1_%2.%3").arg(o.size()).arg(n++).arg(ext)), o.left(t)));
            refuses = refuses && (m->ok() == false || !strcmp(ext, "obj")) && (m->ok() || !m->erreur.isEmpty());
        }
        std::mt19937 h(7);
        for (int e = 0; e < 40; ++e) {                // octets changés au hasard
            QByteArray x = o;
            for (int j = 0; j < 6; ++j)
                x[qsizetype(h() % x.size())] = char(h());
            const QString f = ecrire(qPrintable(QStringLiteral("hasard%1_%2.%3").arg(o.size()).arg(e).arg(ext)), x);
            rendre(f, 0, rien);
            QFile::remove(f);
        }
    }
    verifier(refuses, "objets et scènes : fichiers coupés refusés avec un message");

    // apparition en points : rien, puis des points épars, puis l'image complète ; enregistrée et relue
    auto apparait = [](Calque &k) { k.rotation_y.valeur = {25}; apparitionEnPoints(k, 1, 4, true); };
    const QImage a0 = rendre(sortie + "/scene.ply", 0.5, apparait), a1 = rendre(sortie + "/scene.ply", 2.2, apparait),
                 a2 = rendre(sortie + "/scene.ply", 5.5, apparait);
    a1.save(sortie + "/scene_points.png");
    std::printf("      (apparition : %d, %d puis %d points allumés)\n", allumes(a0), allumes(a1), allumes(a2));
    verifier(allumes(a0) == 0 && allumes(a1) > 50 && allumes(a1) < allumes(a2) / 2 && ecart(a2, ref) == 0,
             "scène en taches : apparition en points");
    auto disparait = [](Calque &k) { k.rotation_y.valeur = {25}; apparitionEnPoints(k, 1, 4, false); };
    verifier(ecart(rendre(sortie + "/scene.ply", 0.5, disparait), ref) == 0 && allumes(rendre(sortie + "/scene.ply", 5.5, disparait)) == 0,
             "scène en taches : disparition en points");
    {
        Composition c;
        c.id = "s";
        Calque k = nouveauCalque(Genre::Modele, c);
        k.fichier = sortie + "/scene.ply";
        k.nuage = true;
        k.points_sens = 2;
        k.points_vitesse = 45;
        k.points_couleur = QColor(10, 20, 30);
        apparitionEnPoints(k, 1, 4, true);
        c.calques = {k};
        Projet p;
        p.compositions = {c};
        const Calque r = Projet::depuisJson(p.versJson()).compositions[0].calques[0];
        verifier(r.nuage && r.points_sens == 2 && r.points_vitesse == 45 && r.points_couleur == QColor(10, 20, 30) &&
                     r.points_revele.cles.size() == 2 && r.points_dispersion.cles.size() == 2,
                 "scène en taches : réglages enregistrés et relus");
    }

    // ce qui est devant s'efface : la caméra de départ est à 1,39 fois la largeur de la composition
    verifier(allumes(rendre(sortie + "/scene.ply", 0, [](Calque &k) { k.points_proche.valeur = {5000}; })) == 0 &&
                 ecart(rendre(sortie + "/scene.ply", 0, [](Calque &k) { k.points_proche.valeur = {300}; }), rendre(sortie + "/scene.ply", 0, rien)) == 0,
             "scène en taches : cacher ce qui est trop près de la caméra");

    // grande scène réelle (à la main) : PIXANE_ESSAI_SCENE=<fichier>[|rotation x|y|z]
    const QStringList reel = qEnvironmentVariable("PIXANE_ESSAI_SCENE").split('|');
    if (!reel[0].isEmpty()) {
        QElapsedTimer h;
        h.start();
        const auto m = chargerModele(reel[0]);
        std::printf("      %s : %zu points, lue en %lld ms %s\n", qPrintable(QFileInfo(reel[0]).fileName()), m->taches.size(), h.elapsed(), qPrintable(m->erreur));
        for (const double ech : {0.5, 1.0}) {
            Composition c;
            c.id = "r";
            c.fond = Qt::black;
            Calque k = nouveauCalque(Genre::Modele, c);
            k.fichier = reel[0];
            k.nuage = true;
            k.largeur = k.hauteur = int(c.largeur * 0.7);
            k.ancrage.valeur = {k.largeur / 2.0, k.largeur / 2.0};
            k.points_proche.valeur = {reel.value(4).toDouble()};
            k.rotation_x.valeur = {reel.value(1).toDouble()};
            k.rotation_y.valeur = {reel.value(2).toDouble()};
            k.rotation.valeur = {reel.value(3).toDouble()};
            apparitionEnPoints(k, 1, 4, true);
            c.calques = {k};
            Projet p;
            p.compositions = {c};
            Rendu r;
            for (const double t : {1.8, 3.0, 4.0, 6.0}) {
                h.restart();
                const QImage i = r.image(p, p.compositions[0], t, ech);
                std::printf("      %d × %d, temps %.1f : %lld ms\n", i.width(), i.height(), t, h.elapsed());
                if (ech == 1.0)
                    i.save(sortie + QStringLiteral("/reel_%1_%2.jpg").arg(QFileInfo(reel[0]).completeBaseName()).arg(int(t * 10)));
            }
        }
    }
}

// ---- menu 3D : formes, mouvements de caméra, éclairages, scène de départ
static void essaiMenu3D(const QString &sortie)
{
    auto base = [] {
        Composition c;
        c.id = "c";
        c.largeur = 640;
        c.hauteur = 360;
        c.duree = 10;
        c.fond = QColor(0, 0, 0);
        return c;
    };
    auto image = [](const Composition &c, double t) {
        Projet p;
        p.compositions = {c};
        Rendu r;
        return r.image(p, p.compositions[0], t).convertToFormat(QImage::Format_RGB32);
    };
    auto allumes = [](const QImage &i) {
        int n = 0;
        for (int y = 0; y < i.height(); ++y)
            for (int x = 0; x < i.width(); ++x)
                n += qGray(i.pixel(x, y)) > 10;
        return n;
    };
    QImage planche(640 * 4, 360 * 5, QImage::Format_RGB32);
    planche.fill(Qt::black);
    QPainter pl(&planche);
    int cas = 0;
    auto poser = [&](const QImage &i) { pl.drawImage((cas % 4) * 640, (cas / 4) * 360, i); ++cas; };
    bool dehors = true, vues = true;
    for (const Info3D &f : formes3D()) {
        Composition c = base();
        c.calques = {calqueForme3D(QString::fromLatin1(f.id), c)};
        const auto m = chargerModele(c.calques[0].fichier);
        // les normales regardent toutes vers l'extérieur (l'anneau : vers l'extérieur du tube)
        for (const PrimitiveModele &pr : m->primitives)
            for (int i = 0; i + 2 < pr.indices.size() && QByteArray(f.id) != "sol"; i += 3) {
                const SommetModele &a = pr.sommets[pr.indices[i]], &b = pr.sommets[pr.indices[i + 1]], &d = pr.sommets[pr.indices[i + 2]];
                const QVector3D g = (a.p + b.p + d.p) / 3, n = a.n + b.n + d.n, geo = QVector3D::crossProduct(b.p - a.p, d.p - a.p);
                QVector3D depuis = g;
                if (QByteArray(f.id) == "anneau")
                    depuis = g - QVector3D(g.x(), g.y(), 0).normalized() * 0.72f;
                if (geo.length() > 1e-6f)
                    dehors = dehors && QVector3D::dotProduct(n, depuis) > 0 && std::abs(QVector3D::dotProduct(n.normalized(), geo.normalized())) > 0.9f;
            }
        const QImage i = image(c, 0);
        const int n = allumes(i);
        std::printf("      (%s : %d triangles, %d pixels)\n", f.id, m->triangles, n);
        vues = vues && m->ok() && n > 4000;
        poser(i);
    }
    verifier(vues, "formes 3D : toutes dessinées");
    verifier(dehors, "formes 3D : normales vers l'extérieur");
    {
        Composition c = base();
        Calque k = calqueForme3D(QStringLiteral("sphere"), c);
        k.couleur = QColor(0, 0, 255);
        c.calques = {k};
        Projet p;
        p.compositions = {c};
        const Projet r = Projet::depuisJson(p.versJson());
        const QColor v = image(r.compositions[0], 0).pixelColor(300, 160);
        verifier(r.compositions[0].calques[0].couleur == QColor(0, 0, 255) && v.blue() > 100 && v.blue() > v.red() * 2,
                 "formes 3D : couleur choisie, enregistrée et relue");
    }
    // mouvements : la caméra vise toujours son centre (sauf en glissant), l'image change, la fin tient
    bool vise = true, bouge = true;
    for (int n = 0; n < mouvementsCamera().size(); ++n) {
        Composition c = base();
        c.calques = {calqueForme3D(QStringLiteral("cube"), c)};
        const QVector3D centre(200, 150, 40);
        const QString id = poserMouvementCamera(c, n, centre, 1, 4);
        const Calque *cam = cameraActive(c, 3);
        verifier(cam && cam->id == id && c.calques.size() == 3, "mouvement de caméra : caméra et centre posés");
        for (const double t : {1.0, 2.2, 3.7, 5.0, 8.0}) {
            QPointF e;
            const bool devant = projeter3D(c, centre, t, &e);
            if (QByteArray(mouvementsCamera()[n].id) != "glisser")
                vise = vise && devant && std::hypot(e.x() - 320, e.y() - 180) < 0.5;
        }
        const QImage a = image(c, 1.7), b = image(c, 3.4);
        bouge = bouge && a != b && image(c, 6) == image(c, 9);
        poser(b);
    }
    verifier(vise, "mouvements de caméra : le centre reste au milieu de l'image");
    verifier(bouge, "mouvements de caméra : l'image change puis s'arrête");
    {   // survol : la caméra est au-dessus (le sol se voit), pas en dessous
        Composition c = base();
        c.calques = {calqueForme3D(QStringLiteral("cube"), c)};
        const int survol = 4;
        poserMouvementCamera(c, survol, {320, 180, 0}, 0, 4);
        verifier(placeCalque3D(c, *cameraActive(c, 0), 0).y() < 0, "mouvements de caméra : le survol part d'en haut");
        // une deuxième caméra prend la suite sans rien changer avant
        const QImage avant = image(c, 2);
        poserMouvementCamera(c, 0, {320, 180, 0}, 5, 4);
        verifier(image(c, 2) == avant && image(c, 6) != image(c, 4.9), "mouvements de caméra : la deuxième caméra prend la suite");
    }
    for (int n = 0; n < eclairages3D().size(); ++n) {
        Composition c = base();
        c.calques = {calqueForme3D(QStringLiteral("sphere"), c)};
        const QStringList ids = poserEclairage(c, n);
        const QImage i = image(c, 0);
        verifier(ids.size() >= 2 && allumes(i) > 8000, "éclairage prêt : l'objet est éclairé");
        if (n < 2)
            poser(i);
    }
    Composition c = base();
    poserSceneDepart(c);
    const QImage d = image(c, 2), e = image(c, 8);
    poser(d);
    poser(e);
    pl.end();
    planche.scaledToWidth(1920, Qt::SmoothTransformation).save(sortie + "/menu3d.png");
    int orange = 1 << 30;                          // le cube se voit d'un bout à l'autre du mouvement
    for (const double t : {0.0, 2.0, 5.0, 8.0, 10.0 - 1e-3}) {
        const QImage i = image(c, t);
        int n = 0;
        for (int y = 0; y < 360; ++y)
            for (int x = 0; x < 640; ++x)
                n += qRed(i.pixel(x, y)) > 90 && qBlue(i.pixel(x, y)) < qRed(i.pixel(x, y)) / 2;
        orange = std::min(orange, n);
    }
    std::printf("      (scène de départ : cube %d pixels au moins)\n", orange);
    verifier(orange > 1500, "scène 3D pour commencer : le sol ne cache pas le cube");
    verifier(allumes(d) > 640 * 360 / 3 && d != e, "scène 3D pour commencer : visible et animée");
}

// ---- animations des objets 3D : un petit fichier fabriqué (deux carrés, un os, une déformation)
static void essaiObjetsAnimes(const QString &sortie)
{
    QByteArray bin;
    QJsonArray vues, acc;
    auto nombres = [&](const std::vector<float> &v, const char *type, int comp) {
        vues << QJsonObject{{"buffer", 0}, {"byteOffset", bin.size()}, {"byteLength", qint64(v.size() * 4)}};
        bin.append(reinterpret_cast<const char *>(v.data()), qsizetype(v.size() * 4));
        acc << QJsonObject{{"bufferView", vues.size() - 1}, {"componentType", 5126}, {"count", qint64(v.size()) / comp}, {"type", type}};
        return int(acc.size()) - 1;
    };
    auto octets = [&](const QByteArray &b) {
        vues << QJsonObject{{"buffer", 0}, {"byteOffset", bin.size()}, {"byteLength", b.size()}};
        bin += b;
        return int(vues.size()) - 1;
    };
    const int carre = nombres({0, 0, 0, 1, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 0, 0, 1, 0}, "VEC3", 3);
    const int poids = nombres({1, 0, 0, 0, 1, 0, 0, 0, 0.5f, 0.5f, 0, 0, 1, 0, 0, 0, 0.5f, 0.5f, 0, 0, 0, 1, 0, 0}, "VEC4", 4);
    acc << QJsonObject{{"bufferView", octets(QByteArray("\0\1\0\0", 4).repeated(6))}, {"componentType", 5121}, {"count", 6}, {"type", "VEC4"}};
    const int os = int(acc.size()) - 1;
    // déformation : valeurs éparses, seul le sommet 1 bouge
    const int vi = octets(QByteArray("\1\0\0\0", 4));
    const int vv = octets(QByteArray(reinterpret_cast<const char *>(std::array<float, 3>{2, 0, 0}.data()), 12));
    acc << QJsonObject{{"componentType", 5126}, {"count", 6}, {"type", "VEC3"},
                       {"sparse", QJsonObject{{"count", 1}, {"indices", QJsonObject{{"bufferView", vi}, {"componentType", 5121}}}, {"values", QJsonObject{{"bufferView", vv}}}}}};
    const int def = int(acc.size()) - 1;
    const int temps = nombres({0, 1, 2}, "SCALAR", 1), deux = nombres({0, 2}, "SCALAR", 1);
    const float r = std::sqrt(0.5f);
    const int place = nombres({0, 0, 0, 4, 0, 0, 4, 2, 0}, "VEC3", 3), rot = nombres({0, 0, 0, 1, 0, 0, r, r, 0, 0, 1, 0}, "VEC4", 4),
              force = nombres({0, 1}, "SCALAR", 1), courbe = nombres({0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0}, "VEC3", 3);
    auto canal = [](int s, int n, const char *q) { return QJsonObject{{"sampler", s}, {"target", QJsonObject{{"node", n}, {"path", q}}}}; };
    auto lecteur = [](int i, int o, const char *p) { return QJsonObject{{"input", i}, {"output", o}, {"interpolation", p}}; };
    const QJsonObject g{
        {"asset", QJsonObject{{"version", "2.0"}}}, {"buffers", QJsonArray{QJsonObject{{"byteLength", bin.size()}}}}, {"bufferViews", vues}, {"accessors", acc},
        {"meshes", QJsonArray{QJsonObject{{"primitives", QJsonArray{QJsonObject{{"attributes", QJsonObject{{"POSITION", carre}}}, {"targets", QJsonArray{QJsonObject{{"POSITION", def}}}}}}}, {"weights", QJsonArray{0}}},
                              QJsonObject{{"primitives", QJsonArray{QJsonObject{{"attributes", QJsonObject{{"POSITION", carre}, {"JOINTS_0", os}, {"WEIGHTS_0", poids}}}}}}}}},
        {"nodes", QJsonArray{QJsonObject{{"mesh", 0}}, QJsonObject{{"mesh", 1}, {"skin", 0}, {"translation", QJsonArray{50, 50, 50}}}, QJsonObject{{"children", QJsonArray{3}}}, QJsonObject{}}},
        {"skins", QJsonArray{QJsonObject{{"joints", QJsonArray{2, 3}}}}}, {"scenes", QJsonArray{QJsonObject{{"nodes", QJsonArray{0, 1, 2}}}}},
        {"animations", QJsonArray{QJsonObject{{"name", "Bouger"}, {"samplers", QJsonArray{lecteur(temps, place, "LINEAR"), lecteur(deux, force, "LINEAR"), lecteur(temps, rot, "LINEAR")}},
                                              {"channels", QJsonArray{canal(0, 0, "translation"), canal(1, 0, "weights"), canal(2, 3, "rotation")}}},
                                  QJsonObject{{"samplers", QJsonArray{lecteur(temps, place, "STEP"), lecteur(deux, courbe, "CUBICSPLINE")}},
                                              {"channels", QJsonArray{canal(0, 0, "translation"), canal(1, 3, "translation")}}}}}};
    QByteArray json = QJsonDocument(g).toJson(QJsonDocument::Compact);
    json.append(QByteArray((4 - json.size() % 4) % 4, ' '));
    bin.append(QByteArray((4 - bin.size() % 4) % 4, 0));
    QByteArray glb("glTF");
    auto u32 = [&](quint32 v) { glb.append(reinterpret_cast<const char *>(&v), 4); };
    u32(2); u32(quint32(28 + json.size() + bin.size()));
    u32(quint32(json.size())); u32(0x4E4F534A); glb += json;
    u32(quint32(bin.size())); u32(0x004E4942); glb += bin;
    const QString fichier = sortie + "/anime.glb";
    auto ecrire = [&](const QByteArray &o) { QFile f(fichier); f.open(QIODevice::WriteOnly); f.write(o); };
    ecrire(glb);
    const auto m = chargerModele(fichier);
    auto pres = [](const QVector3D &a, const QVector3D &b) { return (a - b).length() < 1e-3f; };
    verifier(m->ok() && m->armature && m->armature->animations.size() == 2 && m->armature->animations[0].nom == "Bouger" &&
                 std::abs(m->armature->animations[0].duree - 2) < 1e-6 && pres(m->max, {1, 1, 0}),
             "objet animé : deux animations lues, pose de repos juste (la peau ignore la place de son morceau)");
    if (!m->armature || m->armature->animations.size() != 2)
        return;
    auto s = [&](int a, double t, int p, int i) { return modeleAnime(m, a, t)->primitives[p].sommets[i].p; };
    verifier(pres(s(0, 0.5, 0, 0), {2, 0, 0}) && pres(s(0, 1.5, 0, 0), {4, 1, 0}) && pres(s(0, 9, 0, 0), {4, 2, 0}), "objet animé : déplacement");
    verifier(pres(s(0, 1, 0, 1), {4 + 1 + 1, 0, 0}) && pres(s(0, 2, 0, 1), {4 + 1 + 2, 2, 0}) && pres(s(0, 1, 0, 2), {5, 1, 0}), "objet animé : déformation");
    // os 1 tourné de 90° : le sommet (0, 1) qui ne suit que lui va en (-1, 0) ; (1, 1), moitié-moitié, au milieu
    verifier(pres(s(0, 1, 1, 5), {-1, 0, 0}) && pres(s(0, 1, 1, 1), {1, 0, 0}) && pres(s(0, 1, 1, 2), {0, 1, 0}), "objet animé : peau portée par les os");
    verifier(pres(s(1, 0.9, 0, 0), {0, 0, 0}) && pres(s(1, 1.1, 0, 0), {4, 0, 0}) && pres(s(1, 1, 1, 5), {4, 1, 0}), "objet animé : passages par palier et en courbe");
    verifier(std::abs(tempsAnimation(2.5, 1, 0, 2, true) - 0.5) < 1e-9 && tempsAnimation(2.5, 1, 0, 2, false) == 2 && std::abs(tempsAnimation(0.5, -1, 0, 2, true) - 1.5) < 1e-9 &&
                 std::abs(tempsAnimation(0.5, -1, 0, 2, false) - 1.5) < 1e-9 && std::abs(tempsAnimation(1, 0.5, 0.25, 2, true) - 0.75) < 1e-9,
             "objet animé : vitesse, envers, répétition, décalage");
    auto rendre = [&](const QString &f, int a, double t, double rx = 0) {
        Composition c;
        c.id = "c";
        c.largeur = 640;
        c.hauteur = 360;
        c.fond = QColor(30, 34, 44);
        Calque k = nouveauCalque(Genre::Modele, c);
        k.fichier = f;
        k.anim3d = a;
        k.rotation_y.valeur = {40};
        k.rotation_x.valeur = {rx};
        c.calques = {k};
        Projet p;
        p.compositions = {c};
        const Projet relu = Projet::depuisJson(p.versJson());
        Rendu r;
        return r.image(relu, relu.compositions[0], t);
    };
    verifier(rendre(fichier, 0, 0.5) != rendre(fichier, 0, 1.5) && rendre(fichier, 0, 0.5) == rendre(fichier, 0, 2.5) && rendre(fichier, -1, 0.5) == rendre(fichier, -1, 1.5),
             "objet animé : dessiné, répété, enregistré et relu ; immobile sans animation");
    // fichiers abîmés : jamais de plantage
    std::mt19937 h(11);
    for (int e = 0; e < 150; ++e) {
        QByteArray x = glb;
        for (int j = 0; j < 1 + e % 5; ++j)
            x[qsizetype(20 + h() % (x.size() - 20))] = e % 2 ? char('0' + h() % 10) : char(h());
        const QString f = sortie + QStringLiteral("/abime_anime_%1.glb").arg(e);
        QFile q(f);
        q.open(QIODevice::WriteOnly);
        q.write(x);
        q.close();
        const auto a = chargerModele(f);
        if (a->ok() && a->armature)
            for (int i = 0; i < int(a->armature->animations.size()); ++i)
                modeleAnime(a, i, 0.7);
        QFile::remove(f);
    }
    verifier(true, "objet animé : 150 fichiers abîmés sans plantage");

    // vrais objets (à la main) : PIXANE_ESSAI_ANIMES=<dossier>
    if (const QString d = qEnvironmentVariable("PIXANE_ESSAI_ANIMES"); !d.isEmpty()) {
        const QStringList l = QDir(d).entryList({"*.glb"});
        QImage planche(640 * 4, 360 * int(l.size()), QImage::Format_RGB32);
        QPainter p(&planche);
        for (int i = 0; i < l.size(); ++i) {
            const auto o = chargerModele(d + '/' + l[i]);
            std::printf("      %s : %d triangles, %d animation(s) %s\n", qPrintable(l[i]), o->triangles, o->armature ? int(o->armature->animations.size()) : 0, qPrintable(o->erreur));
            for (int j = 0; j < 4; ++j) {
                QElapsedTimer h2;
                h2.start();
                p.drawImage(j * 640, i * 360, rendre(d + '/' + l[i], o->armature ? std::min(1, int(o->armature->animations.size()) - 1) : -1, 0.15 + j * 0.25, 15));
                if (j == 3)
                    std::printf("      une image : %lld ms\n", h2.elapsed());
            }
        }
        p.end();
        planche.scaledToWidth(1920, Qt::SmoothTransformation).save(sortie + "/animes.png");
    }
}

// ---- ombres des objets, environnement, matières, objets qui se croisent
static void essaiRealiste(const QString &sortie)
{
    auto rendre = [](const Composition &c, double t = 0) {
        Projet p;
        p.compositions = {c};
        const Projet relu = Projet::depuisJson(p.versJson());
        Rendu r;
        return r.image(relu, relu.compositions[0], t).convertToFormat(QImage::Format_RGB32);
    };
    auto base = [] {
        Composition c;
        c.id = "c";
        c.largeur = 640;
        c.hauteur = 360;
        c.fond = QColor(20, 22, 28);
        return c;
    };
    // 1. le cube fait de l'ombre sur le sol, à l'opposé de la lumière, et sur lui-même
    Composition c = base();
    Calque sol = calqueForme3D(QStringLiteral("sol"), c), cube = calqueForme3D(QStringLiteral("cube"), c);
    sol.couleur = QColor(200, 200, 200);
    cube.largeur = cube.hauteur = 80;
    cube.ancrage.valeur = {40, 40};
    cube.rotation_x.valeur = cube.rotation_y.valeur = {0};
    cube.position.valeur = {320, 0.78 * 360 - 40};
    Calque lum = nouveauCalque(Genre::Lumiere, c);
    lum.lumiere = GenreLumiere::Parallele;
    lum.position.valeur = {0, -300};
    lum.position_z.valeur = {0};
    lum.cible.valeur = {320, 200, 0};
    lum.ombre_obscurite.valeur = {100};
    Calque cam = nouveauCalque(Genre::Camera, c);
    cam.position.valeur = {320, 60};
    cam.position_z.valeur = {-700};
    cam.rotation_x.valeur = {-12};
    c.calques = {cam, lum, cube, sol};
    const QImage avec = rendre(c);
    c.calques[2].projette_ombres = false;
    const QImage sans = rendre(c);
    auto sombre = [&](double x) {
        QPointF e;
        projeter3D(c, QVector3D(float(x), 0.78f * 360, 0), 0, &e);
        return qGray(sans.pixel(e.toPoint())) - qGray(avec.pixel(e.toPoint()));
    };
    std::printf("      (ombre : %d à droite, %d à gauche)\n", sombre(400), sombre(240));
    verifier(sombre(400) > 60 && std::abs(sombre(240)) <= 1, "ombre d'un objet : sur le sol, du bon côté");
    // l'ombre est-elle où la géométrie la met ? lumière (320, 500) : le haut du cube (360, 200.8) touche le sol à x = 360 + 80 × 320/500
    std::printf("      (longueur de l'ombre :");
    for (int x = 360; x < 460; x += 10)
        std::printf(" %d", sombre(x));
    std::printf(")\n");
    verifier(sombre(405) > 82 && sombre(417) < 82 && sombre(455) <= 2, "ombre d'un objet : longueur juste");
    int faux = 0;
    for (int y = 0; y < 360; ++y)
        for (int x = 0; x < 640; ++x)
            faux += qGray(avec.pixel(x, y)) > qGray(sans.pixel(x, y)) + 1;
    verifier(faux == 0, "ombre d'un objet : n'éclaircit rien");
    // une sphère seule : pas de taches d'ombre parasites du côté éclairé
    {
        Composition s = base();
        Calque b = calqueForme3D(QStringLiteral("sphere"), s);
        s.calques = {lum, b};
        const QImage a = rendre(s);
        s.calques[1].projette_ombres = false;
        const QImage z = rendre(s);
        int ecart = 0;
        for (int y = 0; y < 360; ++y)
            for (int x = 0; x < 640; ++x)
                if (qGray(z.pixel(x, y)) > 90)
                    ecart += std::abs(qGray(z.pixel(x, y)) - qGray(a.pixel(x, y))) > 3;
        std::printf("      (sphère : %d pixels tachés)\n", ecart);
        verifier(ecart < 10, "ombre d'un objet sur lui-même : pas de taches");
        s.calques = {lum, calqueForme3D(QStringLiteral("anneau"), s)};
        s.calques[1].rotation_x.valeur = {70};
        const QImage n1 = rendre(s);
        s.calques[1].projette_ombres = false;
        verifier(n1 != rendre(s), "ombre d'un objet sur lui-même : l'anneau");
    }
    // 2. deux cubes qui se croisent : chacun devant d'un côté, quel que soit l'ordre
    {
        Composition s = base();
        Calque a = calqueForme3D(QStringLiteral("cube"), s), b = a;
        b.id = "b";
        a.rotation_x.valeur = b.rotation_x.valeur = {0};
        a.rotation_y.valeur = {45};
        b.rotation_y.valeur = {45};
        a.couleur = QColor(255, 0, 0);
        b.couleur = QColor(0, 0, 255);
        a.position.valeur = {290, 180};
        b.position.valeur = {350, 180};
        s.calques = {a, b};
        const QImage i = rendre(s);
        std::swap(s.calques[0], s.calques[1]);
        const QImage j = rendre(s);
        auto rouge = [&](const QImage &x, int px) { return qRed(x.pixel(px, 180)) > qBlue(x.pixel(px, 180)); };
        verifier(rouge(i, 300) && !rouge(i, 340) && rouge(j, 300) && !rouge(j, 340), "objets qui se croisent : chacun devant de son côté");
        i.save(sortie + "/croises.png");
    }
    // 3. environnements : tous lisibles, clarté semblable ; miroir et mat
    bool tous = true;
    for (const Info3D &x : environnements3D()) {
        const auto e = chargerEnvironnement(QString::fromLatin1(x.id));
        tous = tous && e->ok() && e->niveaux.size() == 6;
    }
    verifier(tous, "environnement : les quatre du logiciel");
    const auto ciel = chargerEnvironnement(QStringLiteral("ciel"));
    verifier(ciel->diffus.en({0, -1, 0}).z() > ciel->diffus.en({0, 1, 0}).z() * 1.5f, "environnement : la lumière du ciel vient d'en haut");
    // fichier .hdr fabriqué : moitié haute rouge, moitié basse bleue ; à droite du panorama, une tache verte
    QByteArray hdr("#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 32 +X 64\n");
    for (int y = 0; y < 32; ++y) {
        QByteArray l[4];
        for (int x = 0; x < 64; ++x) {
            const bool vert = x >= 46 && x < 50 && y >= 14 && y < 18;
            l[0] += char(vert ? 0 : y < 16 ? 128 : 0);
            l[1] += char(vert ? 128 : 0);
            l[2] += char(vert ? 0 : y < 16 ? 0 : 128);
            l[3] += char(vert ? 132 : 129);
        }
        hdr += QByteArray("\2\2\0\100", 4);
        for (int k = 0; k < 4; ++k) {                       // une fois en paquets, une fois en répétitions
            if (y % 2) {
                hdr += char(64);
                hdr += l[k];
            } else {
                for (int x = 0; x < 64;) {
                    int n = 1;
                    while (x + n < 64 && l[k][x + n] == l[k][x])
                        ++n;
                    hdr += char(128 + n);
                    hdr += l[k][x];
                    x += n;
                }
            }
        }
    }
    auto ecrire = [&](const QString &nom, const QByteArray &o) { QFile f(sortie + nom); f.open(QIODevice::WriteOnly); f.write(o); return sortie + nom; };
    const auto e = chargerEnvironnement(ecrire("/panorama.hdr", hdr));
    const QVector3D haut = e->ok() ? e->niveaux[0].en({0, -1, 0}) : QVector3D(), bas = e->ok() ? e->niveaux[0].en({0, 1, 0}) : QVector3D(),
                    droite = e->ok() ? e->niveaux[0].en({1, 0, 0}) : QVector3D();
    verifier(e->ok() && e->hdr && haut.x() > 0 && haut.z() == 0 && bas.z() > 0 && bas.x() == 0 && droite.y() > haut.x() * 7, "environnement : fichier .hdr, bon sens, lumière plus forte que le blanc");
    bool refuse = true;
    for (int n : {0, 5, 40, 60, 200, int(hdr.size()) - 3})
        refuse = refuse && !chargerEnvironnement(ecrire(QStringLiteral("/coupe%1.hdr").arg(n), hdr.left(n)))->ok();
    verifier(refuse && !chargerEnvironnement(sortie + "/absent.hdr")->ok(), "environnement : fichiers coupés ou absents refusés");
    std::mt19937 h(3);
    for (int i = 0; i < 60; ++i) {
        QByteArray x = hdr;
        for (int j = 0; j < 4; ++j)
            x[qsizetype(30 + h() % (x.size() - 30))] = char(h());
        chargerEnvironnement(ecrire(QStringLiteral("/abime.hdr"), x + QByteArray(i, 'x')));
        QFile::remove(sortie + "/abime.hdr");
    }
    // miroir : le haut de la sphère reflète le haut (rouge), le bas le bas (bleu) ; le fond aussi
    {
        Composition s = base();
        Calque b = calqueForme3D(QStringLiteral("sphere"), s);
        b.couleur = Qt::white;
        b.matiere3d = true;
        b.metal.valeur = {100};
        b.rugosite.valeur = {0};
        s.calques = {b};
        s.env3d = sortie + "/panorama.hdr";
        s.env3d_fond = true;
        const QImage i = rendre(s);
        auto rouge = [&](int x, int y) { return qRed(i.pixel(x, y)) > qBlue(i.pixel(x, y)) + 40; };
        auto bleu = [&](int x, int y) { return qBlue(i.pixel(x, y)) > qRed(i.pixel(x, y)) + 40; };
        verifier(rouge(320, 110) && bleu(320, 250) && rouge(60, 60) && bleu(60, 300), "environnement : reflété dans le bon sens, et montré derrière");
        s.env3d_rotation = 180;
        verifier(rendre(s) != i, "environnement : tourné");
    }
    // 4. planche des matières et des environnements
    QImage planche(640 * 4, 360 * 4, QImage::Format_RGB32);
    QPainter pl(&planche);
    int cas = 0;
    auto poser = [&](const QImage &i) { pl.drawImage((cas % 4) * 640, (cas / 4) * 360, i); ++cas; };
    for (const Info3D &x : environnements3D())
        for (int f = 0; f < 2; ++f) {
            Composition s = base();
            s.env3d = QString::fromLatin1(x.id);
            s.env3d_fond = f;
            const double metaux[] = {0, 0, 100, 100, 100}, rugs[] = {90, 8, 40, 15, 0};
            for (int i = 0; i < 5; ++i) {
                Calque b = calqueForme3D(i == 2 ? QStringLiteral("cube") : i == 3 ? QStringLiteral("anneau") : QStringLiteral("sphere"), s);
                b.id = QStringLiteral("b%1").arg(i);
                b.largeur = b.hauteur = 130;
                b.ancrage.valeur = {65, 65};
                b.position.valeur = {70 + i * 125.0, 180};
                b.couleur = i == 0 ? QColor(220, 60, 50) : i == 1 ? QColor(40, 90, 220) : i == 3 ? QColor(255, 200, 90) : QColor(235, 235, 235);
                b.matiere3d = true;
                b.metal.valeur = {metaux[i]};
                b.rugosite.valeur = {rugs[i]};
                s.calques << b;
            }
            QElapsedTimer m;
            m.start();
            poser(rendre(s));
            if (f)
                std::printf("      (environnement %s : %lld ms)\n", x.id, m.elapsed());
        }
    for (int n = 0; n < eclairages3D().size(); ++n) {
        Composition s = base();
        poserSceneDepart(s);
        s.calques.removeIf([](const Calque &k) { return k.genre == Genre::Lumiere; });
        poserEclairage(s, n);
        poser(rendre(s, n * 2));
    }
    for (int n = 0; n < 4; ++n) {
        Composition s = base();
        poserSceneDepart(s);
        s.env3d = QString::fromLatin1(environnements3D()[n].id);
        s.env3d_fond = n > 0;
        s.env3d_intensite = 60;
        poser(rendre(s, n * 2));
    }
    pl.end();
    planche.save(sortie + "/realiste.png");
    // une grande image : temps de calcul
    {
        Composition s;
        s.id = "c";
        poserSceneDepart(s);
        Projet p;
        p.compositions = {s};
        Rendu r;
        QElapsedTimer m;
        m.start();
        r.image(p, p.compositions[0], 1);
        const qint64 a = m.restart();
        p.compositions[0].env3d = "studio";
        r.image(p, p.compositions[0], 1);
        std::printf("      (scène de départ en 1080p : %lld ms ; avec environnement : %lld ms)\n", a, m.elapsed());
    }
}

int main(int argc, char **argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);     // sortie immédiate (un plantage ne la coupe pas)
    QGuiApplication app(argc, argv);
    const QString sortie = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QStringLiteral(".");
    // modules OpenFX : celui d'essai seulement (construit à côté), pas ceux installés sur l'ordinateur
    qputenv("OFX_PLUGIN_PATH", QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("ofx-essai")).toLocal8Bit());
    qputenv("PIXANE_OFX_COMMUNS", "0");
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
        // douceur de chaque côté : sans effet à 0, bornes gardées, toujours dans le même sens, côté normal étiré par 100
        {
            AnimTexte e;
            e.forme = FormeSelection::Montee;
            e.doux = false;
            auto part = [&](double x) { e.decalage.valeur = {50 - x * 100}; return partSelection(e, 0, 1, 0); };
            verifier(std::abs(part(0.3) - 0.3) < 1e-9, "douceur : 0 et 0 = régulier");
            e.douceur_plein.valeur = {-50};
            e.douceur_normal.valeur = {100};
            bool croit = true;
            for (int i = 1; i <= 100; ++i)
                croit = croit && part(i / 100.0) >= part((i - 1) / 100.0) - 1e-9;
            verifier(croit && part(0) == 0 && part(1) == 1, "douceur : de 0 à 1, sans revenir en arrière");
            verifier(part(0.2) < 0.03 && part(0.9) < 0.8, "douceur : arrivée très douce, départ vif");
            e.douceur_plein.valeur = {100};
            verifier(std::abs(part(0.2) + part(0.8) - 1) < 1e-6 && std::abs(part(0.4) + part(0.6) - 1) < 1e-6 && part(0.8) > 0.9, "douceur : 100 des deux côtés = symétrique");
            Composition c0;
            c0.id = "douceur";
            Calque kd = nouveauCalque(Genre::Texte, c0);
            kd.animations_texte = {preregTexte(nombrePreregTexte() - 1, true, 0, 1, 100)};
            verifier(kd.animations_texte[0].unite == UniteTexte::Mot && kd.animations_texte[0].douceur_plein.a1(0) == -50 &&
                         kd.animations_texte[0].douceur_normal.a1(0) == 100, "préréglage : mot par mot, avec élan");
        }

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

    // ---- effets de distorsion, bruit, flous, transitions, écho
    {
        Composition ce;
        ce.id = "effets";
        ce.fond = Qt::transparent;          // fond transparent : on peut voir ce qui est vide
        ce.largeur = 480;
        ce.hauteur = 270;
        ce.duree = 2;
        Calque fond = nouveauCalque(Genre::Couleur, ce);
        fond.id = "fond";
        fond.couleur = QColor(40, 90, 200);
        fond.largeur = 480;
        fond.hauteur = 270;
        fond.ancrage.valeur = {240, 135};
        fond.position.valeur = {240, 135};
        Calque tx = nouveauCalque(Genre::Texte, ce);
        tx.id = "tx";
        tx.texte = QStringLiteral("PIXANE");
        tx.couleur = QColor(255, 220, 60);
        tx.taille_texte.valeur = {90};
        tx.position.valeur = {240, 135};
        tx.ancrage.valeur = {0, 0};
        tx.entree = 0;
        tx.sortie = 2;
        tx.position.ajouterCle(0, {120, 135});
        tx.position.ajouterCle(2, {360, 135});
        fond.entree = 0;
        fond.sortie = 2;
        struct Cas { const char *type; const char *nom; QVector<QPair<QString, double>> reglages; bool surFond; };
        const QVector<Cas> cas = {
            {nullptr, "sans effet", {}, false},
            {"bruit_fractal", "bruit fractal doux", {}, true},
            {"bruit_fractal", "bruit turbulent", {{"genre", 1}, {"taille", 80}}, true},
            {"bruit_fractal", "fumée (transparence)", {{"mode", 1}, {"contraste", 200}}, true},
            {"turbulence", "turbulence", {{"quantite", 25}, {"taille", 40}}, false},
            {"vagues", "vagues", {{"hauteur", 12}, {"largeur", 80}}, false},
            {"tourbillon", "tourbillon", {{"angle", 120}, {"rayon", 200}}, false},
            {"flou_radial", "flou radial", {{"quantite", 30}}, false},
            {"flou_tournoyant", "flou tournoyant", {{"angle", 25}}, false},
            {"ronge", "bords rongés 50 %", {{"progression", 50}, {"taille", 40}}, false},
            {"echo", "écho", {{"nombre", 8}, {"delai", 0.06}}, false},
            {"sphere", "sphère", {{"rayon", 140}}, false},
            {"miroir", "miroir", {}, false},
            {"kaleidoscope", "kaléidoscope", {{"parts", 8}}, false},
            {"bords", "bords resserrés", {{"taille", -4}}, false},
            {"damier", "damier", {{"taille", 30}}, true},
            {"rayons_fond", "rayons de soleil", {}, true},
            {"cercle", "anneau", {{"rayon", 90}}, true},
            {"grille", "grille", {{"taille", 40}}, true},
            {"eclair", "éclair", {{"branches", 4}}, true},
            {"lens_flare", "reflet d'objectif", {}, true},
            {"glitch", "glitch", {{"force", 70}}, false},
            {"neon", "néon", {}, false},
            {"demi_teinte", "trame", {{"taille", 8}}, false},
            {"peinture", "peinture à l'huile", {{"rayon", 4}}, false},
            {"stroboscope", "stroboscope", {}, false},
        };
        Rendu re;
        QImage planche(480 * 3, 270 * ((cas.size() + 2) / 3), QImage::Format_ARGB32_Premultiplied);
        planche.fill(QColor(20, 20, 20));
        QImage sans;
        bool tousDifferents = true, determinste = true;
        QString temps;
        for (int i = 0; i < cas.size(); ++i) {
            Calque f2 = fond, t2 = tx;
            if (cas[i].type) {
                Effet e = nouvelEffet(QString::fromLatin1(cas[i].type));
                for (const auto &rg : cas[i].reglages)
                    if (Propriete *pp = e.param(rg.first))
                        pp->valeur = {rg.second};
                (cas[i].surFond ? f2 : t2).effets.append(e);
            }
            ce.calques = {t2, f2};
            Projet pe;
            pe.compositions = {ce};
            pe.active = ce.id;
            const QImage im = re.image(pe, ce, 1.0);
            if (!cas[i].type)
                sans = im;
            else {
                tousDifferents = tousDifferents && im != sans;
                determinste = determinste && im == re.image(pe, ce, 1.0);
                // temps en pleine HD
                Composition hd = ce;
                hd.largeur = 1920;
                hd.hauteur = 1080;
                for (Calque &x : hd.calques)
                    if (x.genre == Genre::Couleur)
                        x.largeur = 1920, x.hauteur = 1080, x.ancrage.valeur = {960, 540}, x.position.valeur = {960, 540};
                Projet ph = pe;
                ph.compositions = {hd};
                QElapsedTimer ch;
                ch.start();
                re.image(ph, hd, 1.0);
                temps += QStringLiteral("%1 %2 ms ; ").arg(QString::fromUtf8(cas[i].nom)).arg(ch.elapsed());
            }
            QPainter q(&planche);
            q.drawImage((i % 3) * 480, (i / 3) * 270, im);
            q.setPen(Qt::white);
            q.drawText((i % 3) * 480 + 6, (i / 3) * 270 + 16, QString::fromUtf8(cas[i].nom));
        }
        planche.save(sortie + "/effets_planche.png");
        std::printf("      temps en 1920x1080 : %s\n", qPrintable(temps));
        verifier(tousDifferents, "nouveaux effets : chacun change l'image");
        {   // carte de déplacement : la moitié gauche (blanche) de la carte décale de 30 px ; la droite ne bouge pas
            Composition cd;
            cd.id = "depl";
            cd.largeur = 200;
            cd.hauteur = 100;
            cd.fond = Qt::black;
            Calque carte = nouveauCalque(Genre::Couleur, cd);
            carte.couleur = Qt::white;
            carte.largeur = 100;
            carte.hauteur = 100;
            carte.ancrage.valeur = {50, 50};
            carte.position.valeur = {50, 50};
            carte.visible = false;
            Calque raie = nouveauCalque(Genre::Couleur, cd);
            raie.couleur = Qt::white;
            raie.largeur = 20;
            raie.hauteur = 100;
            raie.ancrage.valeur = {10, 50};
            raie.position.valeur = {100, 50};
            Effet ed = nouvelEffet(QStringLiteral("deplacement"));
            ed.param(QStringLiteral("force_v"))->valeur = {0};
            raie.effets = {ed};
            cd.calques = {carte, raie};
            Projet pd;
            pd.compositions = {cd};
            Rendu rd;
            const QImage idp = rd.image(pd, cd, 0);
            std::printf("      (déplacement : %d à x=70, %d à x=95, %d à x=105)\n", qGray(idp.pixel(70, 50)), qGray(idp.pixel(95, 50)), qGray(idp.pixel(105, 50)));
            verifier(qGray(idp.pixel(70, 50)) > 200 && qGray(idp.pixel(95, 50)) < 30 && qGray(idp.pixel(105, 50)) > 200,
                     "carte de déplacement : un autre calque (caché) déplace les pixels");
        }
        verifier(determinste, "nouveaux effets : même image à chaque calcul");
        // bords rongés : 0 % = rien ne change ; 100 % = tout disparu
        auto avecRonge = [&](double prog) {
            Calque t2 = tx;
            Effet e = nouvelEffet("ronge");
            e.param("progression")->valeur = {prog};
            t2.effets = {e};
            Composition c2 = ce;
            c2.calques = {t2};
            Projet pe;
            pe.compositions = {c2};
            pe.active = c2.id;
            return re.image(pe, c2, 1.0);
        };
        Composition c0 = ce;
        c0.calques = {tx};
        Projet p0;
        p0.compositions = {c0};
        p0.active = c0.id;
        const QImage seul = re.image(p0, c0, 1.0), r100 = avecRonge(100);
        bool vide100 = true;
        for (int y = 0; y < r100.height(); y += 3)
            for (int x = 0; x < r100.width(); x += 3)
                vide100 = vide100 && qAlpha(r100.pixel(x, y)) == 0;
        std::printf("      rongé : 0 %% identique %d, 100 %% vide %d\n", int(avecRonge(0) == seul), int(vide100));
        verifier(avecRonge(0) == seul && vide100, "bords rongés : 0 % intact, 100 % disparu");
        // bruit fractal : aperçu à 50 % = même dessin, plus petit
        Calque f3 = fond;
        f3.effets = {nouvelEffet("bruit_fractal")};
        Composition c3 = ce;
        c3.calques = {f3};
        Projet p3;
        p3.compositions = {c3};
        p3.active = c3.id;
        const QImage plein = re.image(p3, c3, 0.5), moitie = re.image(p3, c3, 0.5 * 0.5);
        const QImage reduit = plein.scaled(moitie.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        double ecart = 0;
        for (int y = 0; y < moitie.height(); ++y)
            for (int x = 0; x < moitie.width(); ++x)
                ecart += std::abs(qRed(moitie.pixel(x, y)) - qRed(reduit.pixel(x, y)));
        ecart /= double(moitie.width()) * moitie.height();
        verifier(ecart < 6, "bruit fractal : même dessin à toutes les tailles d'aperçu");
        // écho : à 0 s (avant le calque, rien), après : des copies pâles derrière
        Calque t4 = tx;
        Effet ec = nouvelEffet("echo");
        ec.param("delai")->valeur = {0.2};
        ec.param("nombre")->valeur = {3};
        t4.effets = {ec};
        Composition c4 = ce;
        c4.calques = {t4};
        Projet p4;
        p4.compositions = {c4};
        p4.active = c4.id;
        const QImage eco = re.image(p4, c4, 1.0), san = re.image(p0, c0, 1.0);
        int plus = 0;
        for (int y = 0; y < eco.height(); y += 2)
            for (int x = 0; x < eco.width(); x += 2)
                if (qAlpha(eco.pixel(x, y)) > 0 && qAlpha(san.pixel(x, y)) == 0)
                    ++plus;
        std::printf("      écho : %d pixels en plus\n", plus);
        verifier(plus > 200, "écho : des traînées là où le calque est passé");
    }

    // ---- comportements et modulateurs
    {
        auto proche = [](double a, double b, double e = 1e-6) { return std::abs(a - b) <= e; };
        Propriete pos{QStringLiteral("position"), {100, 200}};
        Modulateur o;
        o.genre = GenreModulateur::Osciller;
        o.force = {50, 0};
        o.frequence = 1;
        o.debut = 1;
        pos.modulateurs.append(o);
        verifier(proche(pos.a(0.5)[0], 100), "osciller : rien avant le début");
        verifier(proche(pos.a(1.25)[0], 150) && proche(pos.a(1.75)[0], 50) && proche(pos.a(1.25)[1], 200),
                 "osciller : sinus juste (quart et trois quarts de cycle)");
        verifier(proche(pos.brut(1.25)[0], 100), "valeur brute sans les modulateurs");
        pos.modulateurs[0].forme = FormeOnde::Carre;
        verifier(proche(pos.a(1.1)[0], 150) && proche(pos.a(1.6)[0], 50), "osciller : carré");
        pos.modulateurs[0].forme = FormeOnde::Triangle;
        verifier(proche(pos.a(1.25)[0], 150) && proche(pos.a(1.125)[0], 125), "osciller : triangle");
        pos.modulateurs[0].forme = FormeOnde::Sinus;
        pos.modulateurs[0].montee = 1;
        verifier(std::abs(pos.a(1.25)[0] - 100) < 50 * 0.2, "osciller : arrivée douce");
        pos.modulateurs.clear();

        Modulateur v;
        v.genre = GenreModulateur::Vitesse;
        v.force = {10, -20};
        v.debut = 2;
        v.fin = 4;
        pos.modulateurs.append(v);
        verifier(proche(pos.a(3)[0], 110) && proche(pos.a(3)[1], 180), "vitesse constante");
        verifier(proche(pos.a(10)[0], 120), "vitesse : arrêtée à la fin, valeur gardée");
        pos.modulateurs.clear();
        Modulateur g;
        g.genre = GenreModulateur::Acceleration;
        g.force = {0, 100};
        pos.modulateurs.append(g);
        verifier(proche(pos.a(2)[1], 400), "accélération (gravité)");
        pos.modulateurs.clear();

        Modulateur w;
        w.genre = GenreModulateur::Trembler;
        w.force = {30, 30};
        w.frequence = 3;
        pos.modulateurs.append(w);
        double mini = 1e9, maxi = -1e9, saut = 0;
        QVector<double> avant = pos.a(0);
        for (int i = 1; i < 3000; ++i) {
            const auto x = pos.a(i / 300.0);
            mini = std::min(mini, x[0]);
            maxi = std::max(maxi, x[0]);
            saut = std::max(saut, std::abs(x[0] - avant[0]));
            avant = x;
        }
        std::printf("      trembler : de %.1f à %.1f, plus grand saut %.2f\n", mini, maxi, saut);
        verifier(mini >= 70 && maxi <= 130 && maxi - mini > 20, "trembler : dans l'amplitude, et bouge");
        verifier(saut < 2, "trembler : doux (pas de saut)");
        verifier(pos.a(1.234) == pos.a(1.234), "trembler : toujours le même au même temps");
        Propriete autre = pos;
        autre.modulateurs[0].graine = 7;
        verifier(autre.a(1.5) != pos.a(1.5), "trembler : un autre tirage change le mouvement");

        // chaque comportement tout prêt fait bouger le calque, et le projet le garde
        Composition cc;
        cc.id = "comport";
        cc.nom = "Comportements";
        cc.largeur = 320;
        cc.hauteur = 240;
        cc.duree = 4;
        cc.fond = Qt::transparent;
        Calque base = nouveauCalque(Genre::Forme, cc);
        base.taille_forme.valeur = {60, 60};
        base.position.valeur = {160, 120};
        int bougent = 0;
        for (int n = 0; n < nombreComportements(); ++n) {
            Calque kk = base;
            for (const auto &[chemin, m] : comportement(n, 0.5))
                if (Propriete *q = kk.propriete(chemin))
                    q->modulateurs.append(m);
            Projet pc;
            cc.calques = {kk};
            pc.compositions = {cc};
            pc.active = cc.id;
            Rendu rc;
            const QImage i0 = rc.image(pc, pc.compositions[0], 0.2);
            bool bouge = false;
            for (double t : {0.8, 1.0, 1.3, 1.6, 2.1})
                bouge = bouge || rc.image(pc, pc.compositions[0], t) != i0;
            if (bouge)
                ++bougent;
            else
                std::printf("      comportement immobile : %s\n", qUtf8Printable(nomComportement(n)));
            if (n == nombreComportements() - 1) {
                const Projet relu = Projet::depuisJson(pc.versJson());
                verifier(QJsonDocument(relu.versJson()).toJson() == QJsonDocument(pc.versJson()).toJson() &&
                             relu.compositions[0].calques[0].position.modulateurs.size() == 2,
                         "comportements gardés dans le projet");
            }
        }
        verifier(bougent == nombreComportements(), "chaque comportement fait bouger le calque");
        {   // projet pour les captures : un calque « carre » qui flotte
            Calque kk = base;
            kk.id = QStringLiteral("carre");
            for (const auto &[chemin, m] : comportement(1, 0))
                if (Propriete *q = kk.propriete(chemin))
                    q->modulateurs.append(m);
            Projet pc;
            cc.calques = {kk};
            pc.compositions = {cc};
            pc.active = cc.id;
            QFile fo(sortie + "/comportements.pixmot");
            if (fo.open(QIODevice::WriteOnly))
                fo.write(QJsonDocument(pc.versJson()).toJson());
        }
    }

    // ---- duplicateur
    {
        Composition cd;
        cd.id = "copies";
        cd.nom = "Copies";
        cd.largeur = 400;
        cd.hauteur = 300;
        cd.duree = 3;
        cd.fond = Qt::transparent;
        Calque k = nouveauCalque(Genre::Forme, cd);
        k.id = QStringLiteral("carre");
        k.taille_forme.valeur = {20, 20};
        k.position.valeur = {50, 150};
        k.couleur = Qt::white;
        k.copies.actif = true;
        k.copies.nombre = 3;
        k.copies.espacement.valeur = {100, 0};
        auto rendre = [&](const Calque &kk, double t) {
            Projet pc;
            cd.calques = {kk};
            pc.compositions = {cd};
            pc.active = cd.id;
            Rendu rc;
            return rc.image(pc, pc.compositions[0], t);
        };
        auto plein = [](const QImage &i, int x, int y) { return qAlpha(i.pixel(x, y)) > 200; };
        QImage im = rendre(k, 1);
        verifier(plein(im, 50, 150) && plein(im, 150, 150) && plein(im, 250, 150) && !plein(im, 350, 150),
                 "copies en ligne : 3 copies, écartées de 100 px");
        k.copies.disposition = DispositionCopies::Grille;
        k.copies.colonnes = 3;
        k.copies.lignes = 2;
        k.copies.espacement.valeur = {100, 100};
        k.position.valeur = {200, 150};
        im = rendre(k, 1);
        verifier(plein(im, 100, 100) && plein(im, 300, 200) && plein(im, 200, 100) && !plein(im, 200, 150),
                 "copies en grille : 3 × 2, centrées sur le calque");
        k.copies.disposition = DispositionCopies::Cercle;
        k.copies.nombre = 4;
        k.copies.rayon.valeur = {100};
        im = rendre(k, 1);
        verifier(plein(im, 200, 50) && plein(im, 300, 150) && plein(im, 200, 250) && plein(im, 100, 150) &&
                     !plein(im, 200, 150),
                 "copies en cercle : 4 copies sur un rayon de 100 px");
        // cascade : la copie 1 refait le mouvement 0,5 s plus tard
        k.copies.disposition = DispositionCopies::Ligne;
        k.copies.nombre = 2;
        k.copies.espacement.valeur = {0, 100};
        k.position.valeur = {50, 100};
        k.position.ajouterCle(0, {50, 100});
        k.position.ajouterCle(2, {350, 100});
        k.copies.delai.valeur = {0.5};
        im = rendre(k, 1.5);
        verifier(plein(im, 275, 100) && plein(im, 200, 200), "cascade : chaque copie en retard sur la précédente");
        k.copies.opacite.valeur = {-50};
        im = rendre(k, 1.5);
        verifier(qAlpha(im.pixel(200, 200)) > 100 && qAlpha(im.pixel(200, 200)) < 160, "copies de plus en plus pâles");
        Projet pc;
        cd.calques = {k};
        pc.compositions = {cd};
        pc.active = cd.id;
        const Projet relu = Projet::depuisJson(pc.versJson());
        verifier(QJsonDocument(relu.versJson()).toJson() == QJsonDocument(pc.versJson()).toJson() &&
                     relu.compositions[0].calques[0].copies.actif,
                 "duplicateur gardé dans le projet");
        {   // planche pour les yeux et projet pour les captures : étoiles en cercle qui tournent en cascade
            Calque e = nouveauCalque(Genre::Forme, cd);
            e.id = QStringLiteral("carre");
            e.forme = GenreForme::Etoile;
            e.taille_forme.valeur = {50, 50};
            e.position.valeur = {200, 150};
            e.copies.actif = true;
            e.copies.disposition = DispositionCopies::Cercle;
            e.copies.nombre = 12;
            e.copies.rayon.valeur = {110};
            e.copies.echelle.valeur = {-5};
            e.copies.delai.valeur = {0.08};
            e.echelle.ajouterCle(0, {0, 0});
            e.echelle.ajouterCle(0.6, {100, 100});
            for (const auto &[chemin, m] : comportement(7, 0))
                if (Propriete *q = e.propriete(chemin))
                    q->modulateurs.append(m);
            Projet pe;
            cd.calques = {e};
            pe.compositions = {cd};
            pe.active = cd.id;
            Rendu re;
            QImage planche(1600, 300, QImage::Format_ARGB32_Premultiplied);
            planche.fill(QColor(20, 24, 33));
            QPainter q(&planche);
            for (int i = 0; i < 4; ++i)
                q.drawImage(i * 400, 0, re.image(pe, pe.compositions[0], 0.3 + i * 0.4));
            q.end();
            planche.save(sortie + "/copies_planche.png");
            QFile fo(sortie + "/copies.pixmot");
            if (fo.open(QIODevice::WriteOnly))
                fo.write(QJsonDocument(pe.versJson()).toJson());
        }
    }

    // ---- styles de calque
    {
        // carré blanc de 100 px au milieu d'une image de 300 × 300
        auto carre = [] {
            QImage i(300, 300, QImage::Format_ARGB32_Premultiplied);
            i.fill(Qt::transparent);
            QPainter q(&i);
            q.fillRect(100, 100, 100, 100, QColor(128, 128, 128));
            return i;
        };
        auto avec = [](const QString &type, const QMap<QString, QVector<double>> &v) {
            Effet e = nouvelEffet(type);
            for (auto it = v.cbegin(); it != v.cend(); ++it)
                if (Propriete *q = e.param(it.key()))
                    q->valeur = it.value();
            return e;
        };
        QImage i = carre();
        appliquerEffet(i, avec("contour", {{"taille", {10}}, {"couleur", {255, 0, 0}}}), 0, 1);
        verifier(qRed(i.pixel(95, 150)) > 240 && qAlpha(i.pixel(95, 150)) > 240 && qAlpha(i.pixel(85, 150)) < 10 &&
                     qRed(i.pixel(150, 150)) == 128,
                 "contour extérieur : 10 px de large, le calque intact");
        verifier(qAlpha(i.pixel(95, 95)) > 240 && qAlpha(i.pixel(90, 90)) < 10, "contour extérieur : coins arrondis");
        i = carre();
        appliquerEffet(i, avec("contour", {{"taille", {10}}, {"couleur", {255, 0, 0}}, {"position", {2}}}), 0, 1);
        verifier(qRed(i.pixel(105, 150)) > 240 && qRed(i.pixel(115, 150)) == 128 && qAlpha(i.pixel(95, 150)) == 0,
                 "contour intérieur : dans la forme seulement");
        i = carre();
        appliquerEffet(i, avec("lueur_interieure", {{"rayon", {20}}, {"couleur", {255, 255, 255}}}), 0, 1);
        verifier(qRed(i.pixel(102, 150)) > qRed(i.pixel(150, 150)) + 30 && qAlpha(i.pixel(95, 150)) == 0,
                 "lueur intérieure : plus claire près du bord, rien dehors");
        i = carre();
        appliquerEffet(i, avec("ombre_interieure", {{"distance", {10}}, {"douceur", {4}}}), 0, 1);
        verifier(qRed(i.pixel(104, 150)) < 60 && qRed(i.pixel(196, 150)) > 110,
                 "ombre intérieure : du côté opposé à la lumière (en haut à gauche)");
        i = carre();
        appliquerEffet(i, avec("biseau", {{"taille", {10}}}), 0, 1);
        verifier(qRed(i.pixel(103, 150)) > 160 && qRed(i.pixel(197, 150)) < 100 && std::abs(qRed(i.pixel(150, 150)) - 128) < 4,
                 "biseau : bord éclairé en haut à gauche, sombre en bas à droite, centre à plat");
        i = carre();
        appliquerEffet(i, avec("degrade", {{"couleur1", {0, 0, 0}}, {"couleur2", {255, 255, 255}}, {"angle", {0}}}), 0, 1);
        verifier(qRed(i.pixel(101, 150)) < 10 && qRed(i.pixel(198, 150)) > 245 && std::abs(qRed(i.pixel(150, 150)) - 128) < 6 &&
                     qAlpha(i.pixel(90, 150)) == 0,
                 "dégradé linéaire : d'un bord à l'autre, dans la forme seulement");
        i = carre();
        appliquerEffet(i, avec("degrade", {{"couleur1", {0, 0, 0}}, {"couleur2", {255, 255, 255}}, {"genre", {2}}, {"angle", {0}}}), 0, 1);
        verifier(qRed(i.pixel(190, 151)) < 40 && qRed(i.pixel(110, 151)) > 215, "dégradé conique : tour complet");
        // éclatement : fissures depuis l'impact, puis morceaux qui tombent et s'effacent
        {
            auto lettres = [] {
                QImage im(640, 360, QImage::Format_ARGB32_Premultiplied);
                im.fill(Qt::transparent);
                QPainter q(&im);
                QFont f(QStringLiteral("Segoe UI"));
                f.setPixelSize(170);
                f.setBold(true);
                q.setFont(f);
                q.setPen(QColor(230, 220, 200));
                q.drawText(im.rect(), Qt::AlignCenter, QStringLiteral("CASSE"));
                return im;
            };
            auto opaques = [](const QImage &im, double *yMoyen) {
                long n = 0;
                double sy = 0;
                for (int y = 0; y < im.height(); ++y)
                    for (int x = 0; x < im.width(); ++x)
                        if (qAlpha(im.pixel(x, y)) > 128) {
                            ++n;
                            sy += y;
                        }
                if (yMoyen)
                    *yMoyen = n ? sy / n : 0;
                return n;
            };
            const Effet ec = avec("eclatement", {{"debut", {0.2}}, {"fissures", {0.5}}, {"epaisseur", {3}}});
            const QImage avant = lettres();
            double y0 = 0, y1 = 0;
            const long n0 = opaques(avant, &y0);
            QImage a = lettres();
            appliquerEffet(a, ec, 0.1, 1);
            verifier(a == avant, "éclatement : rien avant l'impact");
            QImage fi = lettres();
            appliquerEffet(fi, ec, 0.6, 1);
            int sombres = 0;
            for (int y = 0; y < fi.height(); ++y)
                for (int x = 0; x < fi.width(); ++x)
                    sombres += qAlpha(fi.pixel(x, y)) > 200 && qGray(fi.pixel(x, y)) < 80;
            verifier(sombres > 500 && opaques(fi, nullptr) == n0, "éclatement : fissures sombres, rien n'a encore bougé");
            QImage to = lettres();
            appliquerEffet(to, ec, 1.3, 1);
            const long n1 = opaques(to, &y1);
            verifier(y1 > y0 + 15 && to != fi, "éclatement : les morceaux partent et tombent");
            QImage fin = lettres();
            appliquerEffet(fin, ec, 4.0, 1);
            const long n2 = opaques(fin, nullptr);
            std::printf("      (éclatement : %ld pixels opaques, %ld en tombant, %ld à la fin ; %d de fissures)\n", n0, n1, n2, sombres);
            verifier(n2 < n0 / 20, "éclatement : les morceaux ont disparu à la fin");
            QImage planche(640, 360 * 4, QImage::Format_ARGB32_Premultiplied);
            planche.fill(QColor(30, 34, 44));
            QPainter q(&planche);
            int k = 0;
            for (const double tt : {0.45, 0.75, 0.95, 1.3}) {
                QImage im = lettres();
                appliquerEffet(im, ec, tt, 1);
                q.drawImage(0, 360 * k++, im);
            }
            q.end();
            planche.save(sortie + QStringLiteral("/eclatement.png"));
        }
        i = carre();
        appliquerEffet(i, avec("extrusion", {{"profondeur", {20}}, {"angle", {0}}, {"melange", {0}}, {"assombrir", {80}}}), 0, 1);
        verifier(qAlpha(i.pixel(210, 150)) == 255 && qRed(i.pixel(210, 150)) < 110 && qRed(i.pixel(218, 150)) < qRed(i.pixel(203, 150)) &&
                     qAlpha(i.pixel(226, 150)) == 0 && qRed(i.pixel(150, 150)) == 128 && qAlpha(i.pixel(150, 90)) == 0,
                 "épaisseur : côté du bon côté, plus sombre vers le fond, face intacte");
        i = carre();
        {
            QPainter q(&i);
            q.fillRect(100, 100, 100, 100, QColor(255, 0, 0));
        }
        appliquerEffet(i, avec("lueur", {{"source", {1}}, {"rayon", {10}}, {"couleur", {0, 255, 0}}}), 0, 1);
        verifier(qAlpha(i.pixel(205, 150)) > 20 && qRed(i.pixel(205, 150)) > 10 && qGreen(i.pixel(205, 150)) == 0,
                 "lueur aux couleurs du calque (pas la couleur choisie)");

        // planche : un texte avec chaque style ; temps en HD
        Composition cs;
        cs.id = "styles";
        cs.largeur = 1500;
        cs.hauteur = 200;
        cs.fond = QColor(40, 44, 56);
        Calque tx = nouveauCalque(Genre::Texte, cs);
        tx.texte = QStringLiteral("PIXANE");
        tx.taille_texte.valeur = {150};
        tx.couleur = QColor(255, 201, 74);
        tx.position.valeur = {250, 100};
        const QStringList types = {"contour", "lueur_interieure", "ombre_interieure", "biseau", "degrade", "degrade"};
        QImage planche(1500, 200 * types.size(), QImage::Format_ARGB32_Premultiplied);
        QPainter q(&planche);
        for (int n = 0; n < types.size(); ++n) {
            Calque kk = tx;
            Effet e = nouvelEffet(types[n]);
            if (n == 5)
                e.param("genre")->valeur = {2};
            kk.effets = {e};
            kk.texte = types[n] == "degrade" && n == 5 ? QStringLiteral("CONIQUE") : tx.texte;
            Projet ps;
            cs.calques = {kk};
            ps.compositions = {cs};
            ps.active = cs.id;
            Rendu rs;
            q.drawImage(0, n * 200, rs.image(ps, ps.compositions[0], 0));
        }
        q.end();
        planche.save(sortie + "/styles_planche.png");
        QImage hd(1920, 1080, QImage::Format_ARGB32_Premultiplied);
        hd.fill(Qt::transparent);
        {
            QPainter qh(&hd);
            qh.setBrush(Qt::white);
            qh.drawEllipse(QPointF(960, 540), 400, 300);
        }
        for (const QString &ty : {QStringLiteral("contour"), QStringLiteral("lueur_interieure"), QStringLiteral("biseau"),
                                  QStringLiteral("degrade")}) {
            QImage x = hd;
            QElapsedTimer ch;
            ch.start();
            appliquerEffet(x, nouvelEffet(ty), 0, 1);
            std::printf("      %s en HD : %lld ms\n", qUtf8Printable(ty), qlonglong(ch.elapsed()));
        }
    }

    // ---- valeurs publiées, début et fin protégés
    {
        Composition in;
        in.id = "titre";
        in.largeur = 200;
        in.hauteur = 100;
        in.duree = 4;
        in.fond = Qt::transparent;
        in.protege_debut = 1;
        in.protege_fin = 1;
        Calque fond = nouveauCalque(Genre::Couleur, in);
        fond.id = "fond";
        fond.largeur = 200;
        fond.hauteur = 100;
        fond.position.valeur = {100, 50};
        fond.couleur = QColor(255, 0, 0);
        Calque tx = nouveauCalque(Genre::Texte, in);
        tx.id = "tx";
        tx.texte = "Bonjour";
        tx.position.ajouterCle(0, {0, 50});
        tx.position.ajouterCle(4, {200, 50});
        in.calques = {tx, fond};
        in.publiees = {{"Titre", "tx", "texte"}, {"Fond", "fond", "couleur"}, {"Place", "tx", "position"},
                       {"Opacité", "fond", "opacite"}};
        verifier(std::abs(in.tempsAjuste(0.5, 8) - 0.5) < 1e-9 && std::abs(in.tempsAjuste(7.5, 8) - 3.5) < 1e-9 &&
                     std::abs(in.tempsAjuste(4, 8) - 2) < 1e-9 && std::abs(in.tempsAjuste(2, 4) - 2) < 1e-9,
                 "début et fin protégés : gardent leur vitesse, le milieu s'étire");
        verifier(valeurPubliee(in, in.publiees[0]).toString() == "Bonjour" &&
                     valeurPubliee(in, in.publiees[1]).toString() == "#ff0000" &&
                     valeurPubliee(in, in.publiees[2]).toArray().size() == 2,
                 "valeurs publiées : valeur actuelle lue");
        const QJsonObject reg{{"Titre", "Salut"}, {"Fond", "#00ff00"}, {"Place", QJsonArray{10, 60}}, {"Opacité", QJsonArray{50}}};
        const Composition ar = avecReglages(in, reg);
        verifier(ar.calques[0].texte == "Salut" && ar.calques[1].couleur == QColor(0, 255, 0) &&
                     std::abs(ar.calques[1].opacite.a1(0) - 50) < 1e-9,
                 "valeurs publiées : texte, couleur et nombre remplacés");
        verifier(std::abs(ar.calques[0].position.a(0)[0] - 10) < 1e-9 && std::abs(ar.calques[0].position.a(4)[0] - 210) < 1e-9 &&
                     std::abs(ar.calques[0].position.a(4)[1] - 60) < 1e-9,
                 "valeur publiée animée : l'animation est gardée, décalée");

        Composition pa;
        pa.id = "parent";
        pa.largeur = 200;
        pa.hauteur = 100;
        pa.duree = 8;
        Calque ki = nouveauCalque(Genre::Composition, pa);
        ki.fichier = "titre";
        ki.position.valeur = {100, 50};
        ki.ancrage.valeur = {100, 50};
        ki.largeur = 200;
        ki.hauteur = 100;
        ki.entree = 0;
        ki.sortie = 8;
        ki.reglages = QJsonObject{{"Fond", "#0000ff"}};
        pa.calques = {ki};
        Projet pp;
        pp.compositions = {pa, in};
        pp.active = "parent";
        Rendu rp;
        const QImage im = rp.image(pp, pp.compositions[0], 6, 1);
        verifier(qBlue(im.pixel(190, 10)) > 240 && qRed(im.pixel(190, 10)) < 10,
                 "composition imbriquée : la couleur choisie dans le calque parent est dessinée");
        {
            Projet pc = pp;
            pc.compositions[0].calques[0].id = "carre";
            QFile fc(sortie + "/publiees.pixmot");
            if (fc.open(QIODevice::WriteOnly))
                fc.write(QJsonDocument(pc.versJson()).toJson());
        }
        const Projet relu = Projet::depuisJson(pp.versJson());
        verifier(relu.compositions.size() == 2 && relu.compositions[1].publiees.size() == 4 &&
                     relu.compositions[1].publiees[2].chemin == "position" && relu.compositions[1].protege_fin == 1 &&
                     relu.compositions[0].calques[0].reglages["Fond"].toString() == "#0000ff",
                 "valeurs publiées et réglages : projet relu");
        verifier(pp.versJson()["compositions"].toArray()[1].toObject()["publiees"].toArray()[0].toObject()["valeur"].toString() == "Bonjour",
                 "valeurs publiées : valeur écrite dans le fichier (pour Pixane Video)");

        // image (logo) et police publiées ; modèle en un seul fichier
        const QString carre = sortie + "/logo-carre.png";
        QImage lc(40, 40, QImage::Format_ARGB32);
        lc.fill(Qt::red);
        lc.save(carre);
        Composition cl;
        cl.id = "logo";
        cl.largeur = 200;
        cl.hauteur = 100;
        cl.duree = 2;
        cl.fond = Qt::transparent;
        Calque kl = nouveauCalque(Genre::Image, cl);
        kl.id = "kl";
        kl.fichier = carre;
        kl.largeur = kl.hauteur = 40;
        kl.ancrage.valeur = {20, 20};
        kl.position.valeur = {100, 50};
        kl.echelle.valeur = {200, 200};
        kl.sortie = 2;
        Calque tp = nouveauCalque(Genre::Texte, cl);
        tp.id = "tp";
        tp.texte.clear();
        tp.sortie = 2;
        cl.calques = {kl, tp};
        cl.publiees = {{"Logo", "kl", "image"}, {"Police", "tp", "police"}};
        Projet pl;
        pl.compositions = {cl};
        pl.active = "logo";
        auto opaque = [&](const Composition &c) {
            Rendu r;
            const QImage i = r.image(pl, c, 1, 1).convertToFormat(QImage::Format_ARGB32);
            QRect z;
            for (int y = 0; y < i.height(); ++y)
                for (int x = 0; x < i.width(); ++x)
                    if (qAlpha(i.pixel(x, y)) > 128)
                        z |= QRect(x, y, 1, 1);
            return z;
        };
        verifier(opaque(cl) == QRect(60, 10, 80, 80), "logo publié : image d'origine à sa place");
        QImage large(900, 300, QImage::Format_ARGB32);
        large.fill(Qt::blue);
        QByteArray o;
        QBuffer tampon(&o);
        tampon.open(QIODevice::WriteOnly);
        large.save(&tampon, "PNG");
        const QString direct = "data:image/png;base64," + QString::fromLatin1(o.toBase64());
        const QRect z = opaque(avecReglages(cl, {{"Logo", direct}}));
        verifier(std::abs(z.width() - 80) <= 1 && std::abs(z.height() - 27) <= 2 && std::abs(z.center().x() - 99) <= 1 &&
                     std::abs(z.center().y() - 49) <= 1,
                 "logo publié : une autre image est ramenée dans la place, sans être déformée");
        {
            Calque ch = nouveauCalque(Genre::Texte, cl);
            ch.id = "ch";
            ch.texte = "{Titre} ({Année})";
            ch.colonnes = {"Titre", "Année"};
            ch.donnees = {{"Baby Baby", "1995"}};
            Composition cc = cl;
            cc.calques = {ch};
            cc.publiees = {{"Titre", "ch", "champ:Titre"}, {"Année", "ch", "champ:Année"}};
            verifier(valeurPubliee(cc, cc.publiees[1]).toString() == "1995" && cc.calques[0].texteA(0) == "Baby Baby (1995)",
                     "champs publiés : valeur lue");
            verifier(avecReglages(cc, {{"Titre", "Autre"}, {"Année", ""}}).calques[0].texteA(0) == "Autre" &&
                         avecReglages(cc, {{"Titre", ""}, {"Année", "2001"}}).calques[0].texteA(0) == "(2001)",
                     "champs publiés : remplacés, sans parenthèses vides");
            Calque lo = ch;
            lo.donnees = {{"Un titre vraiment très long pour ce petit bandeau", "1995"}};
            const double libre = cheminTexte(lo, 0).boundingRect().width();
            lo.largeur_max = 600;
            const double tenu = cheminTexte(lo, 0).boundingRect().width();
            verifier(libre > 1500 && tenu <= 600 && tenu > 540, "texte trop long : réduit à la largeur maximale");
            // lettre par lettre ou d'un seul tenant : les lettres au même endroit (« Ta », « AV » rapprochés)
            Calque cr = ch;
            cr.donnees.clear();
            cr.animations_texte.clear();
            cr.police = "Segoe UI";
            cr.largeur_max = 0;
            cr.texte = "Ta vidéo, AVATAR To Vé";
            QPainterPath un;
            un.setFillRule(Qt::WindingFill);
            for (const MorceauTexte &m : morceauxTexte(cr, 0))
                un.addPath(m.chemin);
            const QRectF ra = un.boundingRect(), rb = cheminTexte(cr, 0).boundingRect();
            double pire = std::max(std::abs(ra.left() - rb.left()), std::abs(ra.right() - rb.right()));
            const auto points = [](const QPainterPath &c) { QVector<double> v; for (const QPolygonF &p : c.toSubpathPolygons()) v << p.boundingRect().center().x(); std::sort(v.begin(), v.end()); return v; };
            const QVector<double> pa = points(un), pb = points(cheminTexte(cr, 0));
            for (int i = 0; i < std::min(pa.size(), pb.size()); ++i)
                pire = std::max(pire, std::abs(pa[i] - pb[i]));
            printf("      (texte animé et texte simple : écart de %.2f px, texte de %.0f px)\n", pire, cr.taille_texte.a1(0));
            verifier(pa.size() == pb.size() && pire < 3, "texte animé lettre par lettre : même espacement que le texte simple");
            Projet pj;
            pj.compositions = {cc};
            pj.compositions[0].calques[0] = lo;
            verifier(Projet::depuisJson(pj.versJson()).compositions[0].calques[0].largeur_max == 600, "largeur maximale : relue");
        }
        verifier(opaque(avecReglages(cl, {{"Logo", ""}})).isEmpty(), "logo publié : retiré");
        verifier(avecReglages(cl, {{"Police", "Arial"}}).calques[1].police == "Arial", "police publiée : remplacée");
        {
            const QByteArray avant = qgetenv("PIXANE_MODELES_TITRES");
            qputenv("PIXANE_MODELES_TITRES", (sortie + "/modeles").toUtf8());
            pl.medias.append({"m1", carre, "logo.png", 40, 40, 0, 0, false});
            QStringList restes;
            const QJsonObject un = integrerFichiers(pl.versJson(), &restes);
            verifier(restes.isEmpty() && un["integres"].toObject().size() == 1 &&
                         !QJsonDocument(un).toJson().contains("logo-carre"),
                     "modèle en un seul fichier : image rangée une fois, plus de chemin");
            QFile::remove(carre);
            pl = Projet::depuisJson(un);
            verifier(pl.medias[0].fichier == pl.compositions[0].calques[0].fichier && opaque(pl.compositions[0]) == QRect(60, 10, 80, 80),
                     "modèle en un seul fichier : relu sans l'image d'origine");
            QJsonObject piege = un;
            piege["integres"] = QJsonObject{{"../../x.exe", "AAAA"}};
            QJsonArray pm = piege["medias"].toArray();
            QJsonObject m0 = pm[0].toObject();
            m0["fichier"] = "integre:../../x.exe";
            pm[0] = m0;
            piege["medias"] = pm;
            deposerFichiers(piege);
            verifier(!QFileInfo::exists(sortie + "/x.exe") && !QFileInfo::exists(sortie + "/../x.exe"),
                     "modèle piégé : rien n'est écrit hors du dossier");
            avant.isEmpty() ? (void)qunsetenv("PIXANE_MODELES_TITRES") : (void)qputenv("PIXANE_MODELES_TITRES", avant);
        }
    }

    // ---- formes : décalage du tracé, dégradés, deuxième contour
    {
        Composition cf;
        cf.id = "formes";
        cf.largeur = 400;
        cf.hauteur = 400;
        cf.fond = Qt::black;
        Calque fo = nouveauCalque(Genre::Forme, cf);
        fo.forme = GenreForme::Rectangle;
        fo.taille_forme.valeur = {200, 200};
        fo.remplir = false;
        fo.contourner = true;
        fo.epaisseur.valeur = {10};
        fo.couleur_contour = Qt::white;
        fo.debut_trace.valeur = {0};
        fo.fin_trace.valeur = {25};               // un côté sur quatre
        auto rendre = [&](const Calque &k) {
            Composition c = cf;
            c.calques = {k};
            Projet pf;
            pf.compositions = {c};
            pf.active = c.id;
            Rendu rf;
            return rf.image(pf, pf.compositions[0], 0, 1);
        };
        // le rectangle commence en haut à gauche (100, 100) et va vers la droite
        QImage i0 = rendre(fo);
        Calque f2 = fo;
        f2.decalage_trace.valeur = {50};          // la partie passe au côté opposé (en bas)
        QImage i1 = rendre(f2);
        Calque f3 = fo;
        f3.decalage_trace.valeur = {87.5};        // à cheval sur le départ : moitié côté gauche, moitié côté haut
        QImage i2 = rendre(f3);
        auto blanc = [](const QImage &i, int x, int y) { return qRed(i.pixel(x, y)) > 200; };
        verifier(blanc(i0, 200, 100) && !blanc(i0, 200, 300) && blanc(i1, 200, 300) && !blanc(i1, 200, 100),
                 "décalage du tracé : la partie tracée fait le tour");
        verifier(blanc(i2, 120, 100) && blanc(i2, 100, 120) && !blanc(i2, 200, 300), "décalage du tracé : passe par le départ");
        Calque g = nouveauCalque(Genre::Forme, cf);
        g.forme = GenreForme::Rectangle;
        g.taille_forme.valeur = {200, 200};
        g.couleur = QColor(255, 0, 0);
        g.couleur2 = QColor(0, 0, 255);
        g.degrade_remplir = 1;
        QImage gl = rendre(g);
        verifier(qRed(gl.pixel(105, 200)) > 230 && qBlue(gl.pixel(295, 200)) > 230, "dégradé linéaire du remplissage");
        g.degrade_remplir = 3;
        QImage gc0 = rendre(g);
        g.angle_degrade.valeur = {180};
        QImage gc1 = rendre(g);
        verifier(qRed(gc0.pixel(290, 201)) > 200 && qBlue(gc1.pixel(290, 201)) > 200, "dégradé conique : tourne avec l'angle");
        g.degrade_remplir = 4;
        g.angle_degrade.valeur = {0};
        QImage ga = rendre(g);
        verifier(qRed(ga.pixel(290, 201)) > 200 && qGreen(ga.pixel(290, 201)) < 120 && qRed(ga.pixel(110, 201)) < 90 &&
                     qGreen(ga.pixel(110, 201)) > 150 && qBlue(ga.pixel(110, 201)) > 150,
                 "dégradé arc-en-ciel : toutes les teintes autour du centre");
        Calque e = fo;
        e.fin_trace.valeur = {100};
        e.contour_ext = true;
        e.couleur_ext = QColor(0, 255, 0);
        e.epaisseur_ext.valeur = {6};
        QImage ie = rendre(e);
        verifier(qGreen(ie.pixel(200, 91)) > 200 && qRed(ie.pixel(200, 100)) > 200, "deuxième contour autour du premier");
        Calque j2 = fo;
        j2.decalage_trace.valeur = {12};
        j2.degrade_contour = 3;
        j2.contour_ext = true;
        Projet pj;
        Composition cj = cf;
        cj.calques = {j2};
        pj.compositions = {cj};
        pj.active = cj.id;
        const Calque j2b = Projet::depuisJson(pj.versJson()).compositions[0].calques[0];
        verifier(j2b.decalage_trace.a1(0) == 12 && j2b.degrade_contour == 3 && j2b.contour_ext, "formes : nouveaux réglages relus");

        // planche : bouton à bordure lumineuse (contour conique qui tourne + lueur), 4 moments
        Calque bo = nouveauCalque(Genre::Forme, cf);
        bo.forme = GenreForme::Rectangle;
        bo.taille_forme.valeur = {320, 110};
        bo.arrondi.valeur = {55};
        bo.couleur = QColor(22, 24, 34);
        bo.contourner = true;
        bo.epaisseur.valeur = {6};
        bo.couleur_contour = QColor(255, 201, 74);
        bo.couleur_contour2 = QColor(232, 54, 111);
        bo.degrade_contour = 3;
        bo.angle_degrade.ajouterCle(0, {0});
        bo.angle_degrade.ajouterCle(4, {360});
        bo.effets = {nouvelEffet("lueur")};
        bo.effets[0].param("couleur")->valeur = {255, 120, 90};
        bo.effets[0].param("rayon")->valeur = {18};
        Calque tr2 = fo;
        tr2.taille_forme.valeur = {320, 110};
        tr2.arrondi.valeur = {55};
        tr2.epaisseur.valeur = {3};
        tr2.fin_trace.valeur = {20};
        tr2.decalage_trace.ajouterCle(0, {0});
        tr2.decalage_trace.ajouterCle(4, {100});
        QImage pl(1600, 400, QImage::Format_ARGB32_Premultiplied);
        QPainter q(&pl);
        for (int n = 0; n < 4; ++n) {
            Composition c = cf;
            c.calques = {tr2, bo};
            Projet pf;
            pf.compositions = {c};
            pf.active = c.id;
            Rendu rf;
            q.drawImage(n * 400, 0, rf.image(pf, pf.compositions[0], n * 0.7, 1));
        }
        q.end();
        pl.save(sortie + "/formes_planche.png");
    }

    // ---- projet pour l'image de l'éditeur de courbes (courbes.pixmot) : position animée, arrivée en rebond
    {
        Composition cc;
        cc.id = "courbes";
        cc.nom = "Courbes";
        cc.duree = 4;
        Calque k = nouveauCalque(Genre::Forme, cc);
        k.id = "carre";
        k.nom = "Balle";
        k.forme = GenreForme::Ellipse;
        k.taille_forme.valeur = {160, 160};
        k.position.ajouterCle(0, {300, 200});
        k.position.ajouterCle(1.5, {1500, 800});
        k.position.ajouterCle(3, {900, 540});
        appliquerVitesse(k.position, 0, Vitesse::Douce);
        appliquerVitesse(k.position, 1, Vitesse::Rebond);
        cc.calques = {k};
        Projet pc;
        pc.compositions = {cc};
        pc.active = cc.id;
        QFile fc(sortie + "/courbes.pixmot");
        if (fc.open(QIODevice::WriteOnly))
            fc.write(QJsonDocument(pc.versJson()).toJson());
        verifier(k.position.cles[1].interp == Interpolation::Courbe && k.position.cles[1].sortie.y() > 1,
                 "courbes : rebond = poignée au-delà de 100 %");
        const Calque kr = Projet::depuisJson(pc.versJson()).compositions[0].calques[0];
        verifier(std::abs(kr.position.cles[2].entree.y() - 1) < 1e-9 && std::abs(kr.position.cles[2].entree.x() - 0.64) < 1e-9 &&
                     std::abs(kr.position.a(2.2)[0] - k.position.a(2.2)[0]) < 1e-6,
                 "courbes : arrivée sur la dernière clé gardée à l'enregistrement");
    }

    // ---- trajectoire courbe (poignées dans l'espace), orientation le long du chemin
    {
        Composition ct;
        ct.id = "trajet";
        ct.largeur = 1200;
        ct.hauteur = 600;
        ct.duree = 3;
        Calque k = nouveauCalque(Genre::Forme, ct);
        k.position.ajouterCle(0, {100, 500});
        k.position.ajouterCle(1, {500, 500});
        k.position.cles[0].tan_sortie = {0, -300};
        k.position.cles[1].tan_entree = {0, -300};
        const auto m = k.position.a(0.5);
        verifier(std::abs(m[0] - 300) < 1 && m[1] < 300, "trajectoire : arc entre deux clés (poignées)");
        // vitesse régulière : à mi-temps, à mi-longueur
        double L1 = 0, L2 = 0;
        QPointF prec(100, 500);
        for (int i = 1; i <= 200; ++i) {
            const auto q = k.position.a(i / 200.0);
            const double l = std::hypot(q[0] - prec.x(), q[1] - prec.y());
            (i <= 100 ? L1 : L2) += l;
            prec = QPointF(q[0], q[1]);
        }
        verifier(std::abs(L1 - L2) < 0.03 * (L1 + L2), "trajectoire : parcourue à vitesse régulière");
        k.orienter_trajet = true;
        const QTransform m0 = Rendu::matrice(ct, k, 0.0), m5 = Rendu::matrice(ct, k, 0.5);
        const double a0 = std::atan2(m0.m12(), m0.m11()) * 180 / M_PI, a5 = std::atan2(m5.m12(), m5.m11()) * 180 / M_PI;
        verifier(std::abs(a0 + 90) < 3 && std::abs(a5) < 3, "orientation : vers le haut au départ, à plat au sommet");
        Projet pt;
        ct.calques = {k};
        pt.compositions = {ct};
        pt.active = ct.id;
        const Calque kr = Projet::depuisJson(pt.versJson()).compositions[0].calques[0];
        verifier(kr.orienter_trajet && kr.position.cles[0].tan_sortie == QPointF(0, -300) &&
                     kr.position.cles[1].tan_entree == QPointF(0, -300) && kr.position.cles[1].tan_sortie.isNull(),
                 "trajectoire : poignées et orientation relues");
        // planche : une flèche qui saute en deux arcs, orientée, 8 moments superposés
        Calque f = nouveauCalque(Genre::Forme, ct);
        f.id = "carre";
        f.forme = GenreForme::Polygone;
        f.cotes = 3;
        f.taille_forme.valeur = {70, 40};
        f.couleur = QColor(255, 201, 74);
        f.position.ajouterCle(0, {100, 500});
        f.position.ajouterCle(1, {600, 500});
        f.position.ajouterCle(2, {1100, 500});
        f.position.cles[0].tan_sortie = {120, -380};
        f.position.cles[1].tan_entree = {-120, -380};
        f.position.cles[1].tan_sortie = {120, -260};
        f.position.cles[2].tan_entree = {-120, -260};
        f.orienter_trajet = true;
        f.rotation.valeur = {90};                 // le triangle pointe vers la droite
        QImage pl(1200, 600, QImage::Format_ARGB32_Premultiplied);
        pl.fill(QColor(30, 32, 44));
        QPainter q(&pl);
        for (int n = 0; n <= 10; ++n) {
            Composition c2 = ct;
            c2.fond = Qt::transparent;
            c2.calques = {f};
            Projet p2;
            p2.compositions = {c2};
            p2.active = c2.id;
            Rendu r2;
            q.drawImage(0, 0, r2.image(p2, p2.compositions[0], n * 0.2, 1));
        }
        q.end();
        pl.save(sortie + "/trajet_planche.png");
        Projet p3;
        Composition c3 = ct;
        c3.calques = {f};
        p3.compositions = {c3};
        p3.active = c3.id;
        QFile f3(sortie + "/trajet.pixmot");
        if (f3.open(QIODevice::WriteOnly))
            f3.write(QJsonDocument(p3.versJson()).toJson());
    }

    // ---- texte : contour seul puis remplissage ; reflet
    {
        Composition ct;
        ct.id = "texte4";
        ct.largeur = 600;
        ct.hauteur = 300;
        ct.fond = Qt::black;
        Calque tx = nouveauCalque(Genre::Texte, ct);
        tx.texte = QStringLiteral("I");
        tx.taille_texte.valeur = {200};
        tx.couleur = QColor(255, 0, 0);
        tx.contourner = true;
        tx.couleur_contour = QColor(0, 255, 0);
        tx.epaisseur.valeur = {4};
        tx.position.valeur = {300, 150};
        AnimTexte an;
        an.opacite_remplir.valeur = {0};          // toute la sélection (0 à 100 %) : contour seul
        tx.animations_texte = {an};
        auto rendre = [&](const Calque &k, const Composition &c0) {
            Composition c = c0;
            c.calques = {k};
            Projet pp;
            pp.compositions = {c};
            pp.active = c.id;
            Rendu rr;
            return rr.image(pp, pp.compositions[0], 0, 1);
        };
        const QImage i0 = rendre(tx, ct);
        const QRectF bt = [&] { Rendu rr; Projet pp; return rr.contenu(pp, tx, 0); }();
        const QPointF centre = Rendu::matrice(ct, tx, 0).map(bt.center());
        int verts = 0;
        for (int x = 0; x < 600; ++x)
            verts += qGreen(i0.pixel(x, int(centre.y()))) > 200;
        verifier(qRed(i0.pixel(int(centre.x()), int(centre.y()))) < 30 && verts >= 4,
                 "texte : remplissage à 0 %, le contour reste");
        Calque tx2 = tx;
        tx2.animations_texte[0].opacite_remplir.valeur = {100};
        tx2.animations_texte[0].opacite_contour.valeur = {0};
        const QImage i1 = rendre(tx2, ct);
        int verts1 = 0;
        for (int x = 0; x < 600; ++x)
            verts1 += qGreen(i1.pixel(x, int(centre.y()))) > 200;
        verifier(qRed(i1.pixel(int(centre.x()), int(centre.y()))) > 200 && verts1 == 0, "texte : contour à 0 %, le remplissage reste");

        // reflet : carré blanc en haut, reflet dessous de plus en plus pâle
        Composition cr = ct;
        Calque ca = nouveauCalque(Genre::Couleur, cr);
        ca.largeur = 100;
        ca.hauteur = 100;
        ca.ancrage.valeur = {50, 50};
        ca.position.valeur = {300, 60};             // de y = 10 à 110
        ca.couleur = Qt::white;
        ca.effets = {nouvelEffet("reflet")};
        cr.fond = Qt::transparent;
        const QImage ir = rendre(ca, cr);
        verifier(qAlpha(ir.pixel(300, 112)) > 80 && qAlpha(ir.pixel(300, 112)) < 120 && qAlpha(ir.pixel(300, 150)) < qAlpha(ir.pixel(300, 112)) &&
                     qAlpha(ir.pixel(300, 175)) == 0 && qAlpha(ir.pixel(300, 50)) == 255,
                 "reflet : sous le calque, de plus en plus transparent");

        // planche : PIXANE en contour qui se remplit, avec reflet, 4 moments
        Composition cp;
        cp.id = "texte4p";
        cp.largeur = 1000;
        cp.hauteur = 320;
        cp.fond = QColor(24, 26, 36);
        Calque tp = nouveauCalque(Genre::Texte, cp);
        tp.texte = QStringLiteral("PIXANE");
        tp.taille_texte.valeur = {160};
        tp.couleur = QColor(255, 201, 74);
        tp.contourner = true;
        tp.couleur_contour = QColor(255, 201, 74);
        tp.epaisseur.valeur = {3};
        tp.position.valeur = {500, 130};
        AnimTexte ap;
        ap.forme = FormeSelection::Montee;
        ap.opacite_remplir.valeur = {0};
        ap.decalage.ajouterCle(0, {-100});
        ap.decalage.ajouterCle(2, {100});
        tp.animations_texte = {ap};
        Effet re = nouvelEffet("reflet");
        re.param("distance")->valeur = {6};
        tp.effets = {re};
        QImage pl(1000, 320 * 4, QImage::Format_ARGB32_Premultiplied);
        QPainter q(&pl);
        for (int n = 0; n < 4; ++n)
            q.drawImage(0, n * 320, rendre(tp, cp).isNull() ? QImage() : [&] {
                Composition c = cp;
                c.calques = {tp};
                Projet pp;
                pp.compositions = {c};
                pp.active = c.id;
                Rendu rr;
                return rr.image(pp, pp.compositions[0], n * 0.7, 1);
            }());
        q.end();
        pl.save(sortie + "/texte4_planche.png");
    }

    // ---- effets : cellules, niveaux, courbes, seuil, température, rayons, aberration
    {
        auto avec = [](const QString &type, const QMap<QString, QVector<double>> &v) {
            Effet e = nouvelEffet(type);
            for (auto it = v.cbegin(); it != v.cend(); ++it)
                if (Propriete *q = e.param(it.key()))
                    q->valeur = it.value();
            return e;
        };
        auto gris = [](int g) {
            QImage i(64, 64, QImage::Format_ARGB32_Premultiplied);
            i.fill(QColor(g, g, g));
            return i;
        };
        QImage i = gris(128);
        appliquerEffet(i, avec("niveaux", {{"noir_entree", {128}}}), 0, 1);
        QImage i2 = gris(128);
        appliquerEffet(i2, avec("niveaux", {{"gamma", {2}}}), 0, 1);
        verifier(qRed(i.pixel(5, 5)) < 3 && qRed(i2.pixel(5, 5)) > 170, "niveaux : noir d'entrée, gamma");
        i = gris(77);
        appliquerEffet(i, nouvelEffet("courbes"), 0, 1);
        i2 = gris(77);
        appliquerEffet(i2, avec("courbes", {{"ombres", {60}}}), 0, 1);
        verifier(std::abs(qRed(i.pixel(5, 5)) - 77) <= 1 && qRed(i2.pixel(5, 5)) > 100, "courbes : neutre à 0, ombres éclaircies");
        i = gris(100);
        appliquerEffet(i, nouvelEffet("seuil"), 0, 1);
        i2 = gris(160);
        appliquerEffet(i2, nouvelEffet("seuil"), 0, 1);
        verifier(qRed(i.pixel(5, 5)) == 0 && qRed(i2.pixel(5, 5)) == 255, "seuil : noir ou blanc net");
        i = gris(128);
        appliquerEffet(i, nouvelEffet("temperature"), 0, 1);
        verifier(qRed(i.pixel(5, 5)) > 135 && qBlue(i.pixel(5, 5)) < 120, "température : plus chaud");
        i = gris(200);
        appliquerEffet(i, nouvelEffet("cinema"), 0, 1);
        i2 = gris(40);
        appliquerEffet(i2, nouvelEffet("cinema"), 0, 1);
        verifier(qRed(i.pixel(5, 5)) > qBlue(i.pixel(5, 5)) + 20 && qBlue(i2.pixel(5, 5)) > qRed(i2.pixel(5, 5)) + 8,
                 "étalonnage cinéma : lumières chaudes, ombres froides");
        // aberration : carré blanc, frange rouge dehors à droite (rouge agrandi), bleu en retrait
        QImage ab(200, 200, QImage::Format_ARGB32_Premultiplied);
        ab.fill(Qt::black);
        {
            QPainter q(&ab);
            q.fillRect(140, 80, 40, 40, Qt::white);
        }
        appliquerEffet(ab, avec("aberration", {{"force", {10}}}), 0, 1);
        verifier(qRed(ab.pixel(183, 100)) > 200 && qGreen(ab.pixel(183, 100)) < 30 && qBlue(ab.pixel(178, 100)) < 60,
                 "aberration chromatique : franges colorées");
        // cellules : des fissures sombres et des cellules claires
        QImage ce(400, 400, QImage::Format_ARGB32_Premultiplied);
        ce.fill(Qt::white);
        appliquerEffet(ce, avec("cellules", {{"taille", {80}}}), 0, 1);
        int sombres = 0;
        for (int x = 0; x < 400; ++x)
            for (int y = 0; y < 400; y += 40)
                sombres += qRed(ce.pixel(x, y)) < 60;
        verifier(sombres > 30 && sombres < 2500, "cellules : fissures sombres sur fond clair");
        QImage ce2(400, 400, QImage::Format_ARGB32_Premultiplied);
        ce2.fill(Qt::white);
        appliquerEffet(ce2, avec("cellules", {{"taille", {80}}, {"evolution", {90}}}), 0, 1);
        verifier(ce2 != ce, "cellules : l'évolution fait bouger le motif");
        // rayons : un point lumineux, des rayons vers l'extérieur
        QImage ra(300, 300, QImage::Format_ARGB32_Premultiplied);
        ra.fill(Qt::black);
        {
            QPainter q(&ra);
            q.setBrush(Qt::white);
            q.setPen(Qt::NoPen);
            q.drawEllipse(QPointF(200, 150), 12, 12);
        }
        appliquerEffet(ra, avec("rayons", {{"centre_x", {50}}, {"centre_y", {50}}, {"longueur", {50}}}), 0, 1);
        verifier(qRed(ra.pixel(240, 150)) > 20 && qRed(ra.pixel(150, 240)) < 5, "rayons : la lumière s'étire depuis le centre");

        // planche
        QImage pl(1200, 800, QImage::Format_ARGB32_Premultiplied);
        pl.fill(Qt::black);
        QPainter q(&pl);
        for (int g = 0; g < 3; ++g) {
            QImage c3(400, 400, QImage::Format_ARGB32_Premultiplied);
            c3.fill(QColor(200, 170, 120));
            appliquerEffet(c3, avec("cellules", {{"genre", {double(g)}}, {"taille", {70}}, {"mode", {2}}}), 0, 1);
            q.drawImage(g * 400, 0, c3);
        }
        Composition cr;
        cr.id = "rayons";
        cr.largeur = 1200;
        cr.hauteur = 400;
        cr.fond = QColor(10, 12, 20);
        Calque tx = nouveauCalque(Genre::Texte, cr);
        tx.texte = QStringLiteral("LUMIÈRE");
        tx.taille_texte.valeur = {170};
        tx.couleur = QColor(255, 240, 210);
        tx.position.valeur = {600, 230};
        Calque aj = nouveauCalque(Genre::Ajustement, cr);
        aj.effets = {avec("rayons", {{"centre_x", {50}}, {"centre_y", {20}}, {"longueur", {45}}, {"intensite", {150}}}),
                     avec("aberration", {{"force", {6}}})};
        cr.calques = {aj, tx};
        // calque d'effets avec des effets calculés en parallèle (bruit fractal, cellules…) : pas de plantage
        {
            Composition c1 = cr;
            Calque aj2 = nouveauCalque(Genre::Ajustement, cr);
            aj2.effets = {nouvelEffet("bruit_fractal"), nouvelEffet("cellules"), nouvelEffet("turbulence")};
            c1.calques = {aj2, tx};
            Projet p1;
            p1.compositions = {c1};
            p1.active = c1.id;
            Rendu r1;
            verifier(!r1.image(p1, p1.compositions[0], 0, 1).isNull(), "calque d'effets : effets calculés en parallèle");
        }
        Projet pp;
        pp.compositions = {cr};
        pp.active = cr.id;
        Rendu rr;
        q.drawImage(0, 400, rr.image(pp, pp.compositions[0], 0, 1));
        q.end();
        pl.save(sortie + "/effets67_planche.png");
        QImage hd(1920, 1080, QImage::Format_ARGB32_Premultiplied);
        hd.fill(QColor(120, 120, 120));
        for (const QString &ty : {QStringLiteral("cellules"), QStringLiteral("rayons"), QStringLiteral("aberration"), QStringLiteral("courbes")}) {
            QImage x = hd;
            QElapsedTimer ch;
            ch.start();
            appliquerEffet(x, nouvelEffet(ty), 0, 1);
            std::printf("      %s en HD : %lld ms\n", qUtf8Printable(ty), qlonglong(ch.elapsed()));
        }
    }

    // ---- 3D : calques 3D, caméra, profondeur de champ
    {
        Composition c3;
        c3.id = "c3d";
        c3.largeur = 400;
        c3.hauteur = 300;
        c3.duree = 2;
        c3.fond = Qt::black;
        Calque f = nouveauCalque(Genre::Forme, c3);
        f.id = "f3";
        f.taille_forme.valeur = {100, 100};
        f.couleur = QColor(255, 0, 0);
        auto largeurRouge = [](const QImage &im, int y) {
            int n = 0;
            for (int x = 0; x < im.width(); ++x)
                n += qRed(im.pixel(x, y)) > 128 && qGreen(im.pixel(x, y)) < 100;
            return n;
        };
        auto rendre = [&](const QList<Calque> &ks) {
            Composition cc = c3;
            cc.calques = ks;
            Projet pp;
            pp.compositions = {cc};
            pp.active = cc.id;
            Rendu rr;
            return rr.image(pp, pp.compositions[0], 0, 1);
        };
        const int l2d = largeurRouge(rendre({f}), 150);
        Calque f3 = f;
        f3.trois_d = true;
        const int l3d = largeurRouge(rendre({f3}), 150);
        verifier(std::abs(l2d - l3d) <= 2 && l2d > 90, "3D : à la profondeur 0, même taille qu'en 2D");
        f3.position_z.valeur = {c3.largeur * 1.38889};     // deux fois plus loin
        const int loin = largeurRouge(rendre({f3}), 150);
        verifier(std::abs(loin - l2d / 2) <= 3, "3D : deux fois plus loin, deux fois plus petit");
        f3.position_z.valeur = {0};
        f3.rotation_y.valeur = {60};
        const int tourne = largeurRouge(rendre({f3}), 150);
        std::printf("      (rotation Y : %d px sur %d)\n", tourne, l2d);
        verifier(tourne > 35 && tourne < 65, "3D : rotation Y (le carré vu de biais)");
        f3.rotation_y.valeur = {0};
        // caméra qui avance : le calque grossit
        Calque cam = nouveauCalque(Genre::Camera, c3);
        cam.position_z.valeur = {-c3.largeur * 1.38889 / 2};
        const int pres = largeurRouge(rendre({cam, f3}), 150);
        verifier(std::abs(pres - 2 * l2d) <= 4, "caméra : deux fois plus près, deux fois plus grand");
        // caméra placée sur la droite : le calque part à gauche
        cam.position_z.valeur = {-c3.largeur * 1.38889};
        cam.position.valeur = {300, 150};
        {
            const QImage im = rendre({cam, f3});
            verifier(qRed(im.pixel(110, 150)) > 128 && qRed(im.pixel(200, 150)) < 50, "caméra : déplacée, la scène glisse");
        }
        // derrière la caméra : rien
        f3.position_z.valeur = {-c3.largeur * 2.0};
        verifier(largeurRouge(rendre({f3}), 150) == 0, "3D : calque derrière la caméra non dessiné");
        // ordre par la profondeur : le vert, plus près, passe devant même s'il est dessous dans la liste
        f3.position_z.valeur = {200};
        Calque v = f;
        v.id = "v3";
        v.trois_d = true;
        v.couleur = QColor(0, 255, 0);
        v.position_z.valeur = {-100};
        {
            const QImage im = rendre({f3, v});
            verifier(qGreen(im.pixel(200, 150)) > 200 && qRed(im.pixel(200, 150)) < 50, "3D : le plus proche passe devant");
        }
        // profondeur de champ : le calque loin est flou
        Calque camf = nouveauCalque(Genre::Camera, c3);
        camf.profondeur_champ = true;
        camf.ouverture.valeur = {20};
        f3.position_z.valeur = {c3.largeur * 1.38889};
        {
            const QImage net = rendre({f3}), flou = rendre({camf, f3});
            auto bord = [](const QImage &im) {    // nombre de pixels à demi-rouge (bord adouci)
                int n = 0;
                for (int x = 0; x < im.width(); ++x)
                    n += qRed(im.pixel(x, 150)) > 20 && qRed(im.pixel(x, 150)) < 200;
                return n;
            };
            verifier(bord(flou) > bord(net) + 8, "caméra : profondeur de champ (loin = flou)");
        }
        // enregistrer / relire
        Composition cj = c3;
        cam.profondeur_champ = true;
        cam.rotation_y.ajouterCle(0, {0});
        cam.rotation_y.ajouterCle(1, {20});
        cj.calques = {cam, f3};
        Projet pj;
        pj.compositions = {cj};
        pj.active = cj.id;
        const Projet rj = Projet::depuisJson(pj.versJson());
        const Calque &rc = rj.compositions[0].calques[0];
        const Calque &rf = rj.compositions[0].calques[1];
        verifier(rc.genre == Genre::Camera && rc.profondeur_champ && rc.rotation_y.cles.size() == 2 && rf.trois_d &&
                     std::abs(rf.position_z.a1(0) - f3.position_z.a1(0)) < 1e-6,
                 "3D : enregistré et relu");

        // planche : couloir de cartes, caméra en biais avec profondeur de champ
        Composition cp;
        cp.id = "plan3d";
        cp.largeur = 960;
        cp.hauteur = 540;
        cp.fond = QColor(14, 16, 26);
        QList<Calque> ks;
        Calque cm = nouveauCalque(Genre::Camera, cp);
        cm.position.valeur = {480, 250};
        cm.rotation_y.valeur = {8};
        cm.profondeur_champ = true;
        cm.mise_au_point.valeur = {cp.largeur * 1.38889 + 300};
        cm.ouverture.valeur = {14};
        ks << cm;
        const QColor teintes[] = {{167, 139, 250}, {79, 124, 255}, {31, 181, 122}, {255, 201, 74}, {232, 54, 111}};
        for (int i = 0; i < 10; ++i) {
            Calque k = nouveauCalque(Genre::Forme, cp);
            k.forme = GenreForme::Rectangle;
            k.taille_forme.valeur = {220, 150};
            k.arrondi.valeur = {16.0};
            k.couleur = teintes[i % 5];
            k.trois_d = true;
            k.position.valeur = {i % 2 ? 640.0 : 320.0, 270};
            k.position_z.valeur = {i * 260.0 - 200};
            k.rotation_y.valeur = {i % 2 ? 60.0 : -60.0};
            ks << k;
        }
        Calque sol = nouveauCalque(Genre::Forme, cp);
        sol.forme = GenreForme::Rectangle;
        sol.taille_forme.valeur = {900, 6000};
        sol.couleur = QColor(40, 44, 70);
        sol.trois_d = true;
        sol.position.valeur = {480, 360};
        sol.position_z.valeur = {800};
        sol.rotation_x.valeur = {90};
        ks << sol;
        Composition cpp = cp;
        cpp.calques = ks;
        Projet pp;
        pp.compositions = {cpp};
        pp.active = cpp.id;
        Rendu rr;
        rr.image(pp, pp.compositions[0], 0, 1).save(sortie + "/trois_d_planche.png");
    }

    // ---- rythme : clics réguliers à 120 temps par minute, analysés ; comportement « au rythme »
    {
        const int fr = 48000;
        QVector<float> mono(fr * 12, 0.0f);
        for (int b = 0; b < 24; ++b)
            for (int i = 0; i < 2400; ++i) {
                const int j = int((0.5 + b * 0.5) * fr) + i;
                if (j < mono.size())
                    mono[j] = float(0.8 * std::exp(-i / 300.0) * std::sin(i * 0.3) + 0.3 * std::exp(-i / 900.0) * std::sin(i * 0.05));
            }
        const rythme::Resultat r = rythme::suivre(rythme::attaques(mono, fr));
        double ecart = 0;
        for (double t : r.temps)
            ecart = std::max(ecart, std::abs(t - 0.5 - std::round((t - 0.5) / 0.5) * 0.5));
        std::printf("      (rythme : %.1f temps par minute, %d temps, écart %.3f s)\n", r.bpm, int(r.temps.size()), ecart);
        verifier(r.valide && std::abs(r.bpm - 120) < 2 && ecart < 0.03, "rythme : tempo et temps trouvés");
        Modulateur m;
        m.genre = GenreModulateur::Rythme;
        m.force = {10};
        m.temps_rythme = {1.0, 1.5, 2.0};
        verifier(m.ajout(0.9, 0) == 0 && std::abs(m.ajout(1.0, 0) - 10) < 1e-9 && m.ajout(1.3, 0) < 1 && m.ajout(1.5, 0) > 9.9,
                 "au rythme : un coup à chaque temps, qui retombe");
        m.chaque = 2;
        verifier(m.ajout(1.5, 0) < 1 && m.ajout(2.0, 0) > 9.9, "au rythme : un temps sur deux");
        verifier(tempsRythmeProche({1.0, 1.5, 2.0}, 1.3) == 1.5 && tempsRythmeProche({1.0, 1.5}, 0.2) == 1.0,
                 "rythme : temps le plus proche");
    }

    // ---- marionnette : déformation par épingles
    {
        // une épingle : simple déplacement ; deux épingles tournées : rotation rigide
        verifier(QLineF(deformer({{0, 0}}, {{10, 5}}, QPointF(3, 3)), QPointF(13, 8)).length() < 1e-9 &&
                     QLineF(deformer({{0, 0}, {100, 0}}, {{0, 0}, {0, 100}}, QPointF(50, 0)), QPointF(0, 50)).length() < 1e-6,
                 "marionnette : déplacement et rotation rigides");
        const QVector<QPointF> rp = {{0, 0}, {200, 0}, {200, 100}}, vs = {{0, 0}, {180, 60}, {150, 150}};
        const QPointF c = deformer(rp, vs, QPointF(120, 40));
        verifier(QLineF(reposDe(rp, vs, c), QPointF(120, 40)).length() < 0.01, "marionnette : place de repos retrouvée");
        // bras : un rectangle long, épingle à l'épaule fixe et à la main levée -> le bout monte, l'épaule reste
        Composition cm;
        cm.largeur = 400;
        cm.hauteur = 300;
        cm.duree = 2;
        cm.fond = Qt::black;
        Calque bras = nouveauCalque(Genre::Forme, cm);
        bras.taille_forme.valeur = {240, 30};
        bras.couleur = QColor(255, 0, 0);
        bras.position.valeur = {200, 200};
        Epingle e1, e2, e3;
        e1.repos = {-110, 0};
        e1.position = {QStringLiteral("epingle1"), {-110, 0}};
        e2.repos = {0, 0};
        e2.position = {QStringLiteral("epingle2"), {0, 0}};
        e3.repos = {110, 0};
        e3.position = {QStringLiteral("epingle3"), {110, 0}};
        e3.position.ajouterCle(0, {110, 0});
        e3.position.ajouterCle(1, {60, -100});
        bras.epingles = {e1, e2, e3};
        cm.calques = {bras};
        Projet pm;
        pm.compositions = {cm};
        pm.active = cm.id;
        Rendu rm;
        const QImage a = rm.image(pm, pm.compositions[0], 0, 1), b = rm.image(pm, pm.compositions[0], 1, 1);
        b.save(sortie + "/marionnette.png");
        verifier(qRed(a.pixel(300, 200)) > 200 && qRed(b.pixel(300, 200)) < 60 && qRed(b.pixel(260, 100)) > 200 &&
                     qRed(b.pixel(95, 200)) > 200,
                 "marionnette : le bout du bras monte, l'épaule reste");
        const Projet rj = Projet::depuisJson(pm.versJson());
        const Calque &kj = rj.compositions[0].calques[0];
        verifier(kj.epingles.size() == 3 && kj.epingles[2].position.cles.size() == 2 && kj.epingles[0].repos == QPointF(-110, 0) &&
                     const_cast<Calque &>(kj).propriete("epingle3") != nullptr,
                 "marionnette : épingles enregistrées et relues, animables");
    }

    // ---- PSD en calques (fichier d'essai fait par outils : PIXANE_ESSAI_PSD) et animation automatique
    if (const QString psd = qEnvironmentVariable("PIXANE_ESSAI_PSD"); !psd.isEmpty()) {
        QSize t;
        QVector<CalquePsd> cps;
        QString err;
        const bool ok = lirePsd(psd, &t, &cps, &err);
        std::printf("      (PSD : %s ; %d calques)\n", qUtf8Printable(err), int(cps.size()));
        verifier(ok && t == QSize(200, 100) && cps.size() == 3, "PSD : 3 calques d'image (séparateurs de groupe écartés)");
        if (cps.size() == 3) {
            verifier(cps[0].nom == "Fond" && qBlue(cps[0].image.pixel(5, 5)) == 200 && cps[0].visible,
                     "PSD : fond (brut) lu");
            verifier(!cps[1].visible && cps[1].position == QPoint(10, 10) && qGreen(cps[1].image.pixel(3, 3)) == 255,
                     "PSD : calque d'un groupe caché, caché, à sa place");
            verifier(cps[2].nom == QStringLiteral("Carré été") && std::abs(cps[2].opacite - 50.2) < 0.1 && cps[2].fusion == "scrn" &&
                         cps[2].image.size() == QSize(40, 40) && qRed(cps[2].image.pixel(20, 20)) == 250,
                     "PSD : nom Unicode, opacité, fusion, compression RLE");
            // décodeur PSD de FFmpeg (image aplatie) : contrôle indépendant de la structure du fichier d'essai
            Rendu rpsd;
            const QImage aplatie = rpsd.imageVideo(psd, 0);
            std::printf("      (FFmpeg : %dx%d, %08x au fond, %08x dans le carré)\n", aplatie.width(), aplatie.height(),
                        aplatie.isNull() ? 0u : aplatie.pixel(5, 5), aplatie.isNull() ? 0u : aplatie.pixel(140, 60));
            verifier(aplatie.size() == QSize(200, 100) && qBlue(aplatie.pixel(5, 5)) == 200 && qRed(aplatie.pixel(140, 60)) > 100,
                     "PSD : fichier d'essai lu aussi par FFmpeg");
        }
    }
    {
        Composition ca;
        ca.largeur = 1000;
        ca.hauteur = 500;
        ca.duree = 5;
        Calque fond = nouveauCalque(Genre::Couleur, ca);
        Calque titre = nouveauCalque(Genre::Texte, ca);
        titre.position.valeur = {500, 80};
        Calque petit = nouveauCalque(Genre::Forme, ca);
        petit.taille_forme.valeur = {60, 60};
        petit.position.valeur = {900, 400};
        Calque grand = nouveauCalque(Genre::Forme, ca);
        grand.taille_forme.valeur = {300, 200};
        grand.position.valeur = {200, 250};      // bord gauche le plus proche (200, contre 250 en haut et en bas)
        const double xg = 200;
        ca.calques = {titre, petit, grand, fond};
        Projet pa;
        pa.compositions = {ca};
        Rendu ra;
        ReglageAuto ra0;
        ra0.debut = 0.5;
        const int n = animerAutomatiquement(pa, pa.compositions[0], {}, ra0, ra);
        const Composition &cr = pa.compositions[0];
        verifier(n == 4 && cr.calques[3].echelle.animee() && cr.calques[0].animations_texte.size() == 1 &&
                     cr.calques[1].echelle.cles.size() == 2 && cr.calques[1].echelle.cles[0].valeur[0] == 0,
                 "animer automatiquement : fond (zoom), texte (lettres), petit (rebond)");
        // le grand élément glisse depuis la gauche (bord le plus proche) et finit à sa place ; ordre : titre puis grand
        const Calque &g = cr.calques[2];
        verifier(g.position.cles.size() == 2 && g.position.cles[0].valeur[0] < xg && std::abs(g.position.cles[1].valeur[0] - xg) < 1e-9 &&
                     cr.calques[0].animations_texte[0].debut.cles.value(0).temps < g.position.cles[0].temps,
                 "animer automatiquement : grand élément glissé du bord, ordre de lecture");
        const int n2 = animerAutomatiquement(pa, pa.compositions[0], {}, ra0, ra);
        verifier(n2 == 0, "animer automatiquement : déjà animé, rien n'est écrasé");
    }

    // ---- particules
    {
        auto regler = [](Effet &e, const char *id, QVector<double> v) {
            Propriete *q = e.param(QString::fromLatin1(id));
            if (q)
                q->valeur = v;
            return q != nullptr;
        };
        auto centreOpaque = [](const QImage &im, double &cx, double &cy) {
            double s = 0, sx = 0, sy = 0;
            for (int y = 0; y < im.height(); ++y)
                for (int x = 0; x < im.width(); ++x) {
                    const int a = qAlpha(im.pixel(x, y));
                    s += a, sx += a * (x + 0.5), sy += a * (y + 0.5);
                }
            if (s > 0)
                cx = sx / s, cy = sy / s;
            return s / 255;
        };
        // une seule particule, lâchée sans vitesse : chute libre y = ½ g t²
        Effet e = nouvelEffet("particules");
        bool ok = regler(e, "emission", {1}) && regler(e, "debit", {1}) && regler(e, "debut", {0}) && regler(e, "vitesse", {0}) &&
                  regler(e, "gravite", {400}) && regler(e, "vie", {10}) && regler(e, "var_vie", {0}) && regler(e, "apparition", {0}) &&
                  regler(e, "fondu", {0}) && regler(e, "flou_mouvement", {0}) && regler(e, "taille", {10}) &&
                  regler(e, "var_taille", {0}) && regler(e, "apparence", {1}) && regler(e, "x", {50}) && regler(e, "y", {20}) &&
                  regler(e, "mode", {1});
        QImage im(400, 400, QImage::Format_ARGB32_Premultiplied);
        im.fill(Qt::transparent);
        QImage a = im;
        dessinerParticules(a, e, 1.03, 1);       // née entre 0 et 0,03 s
        double cx = 0, cy = 0;
        const double masse = centreOpaque(a, cx, cy);
        std::printf("      (chute : %.1f, %.1f ; masse %.0f)\n", cx, cy, masse);
        verifier(ok && std::abs(cx - 200) < 1 && cy > 80 + 200 * 0.94 - 2 && cy < 80 + 200 + 2 && masse > 60 && masse < 100,
                 "particules : chute libre (½ g t²), taille d'une particule");
        QImage b = im;
        dessinerParticules(b, e, 1.03, 1);
        verifier(a == b, "particules : même image à chaque calcul");
        QImage c0 = im;
        dessinerParticules(c0, e, -0.5, 1);
        verifier(centreOpaque(c0, cx, cy) == 0, "particules : rien avant le début");
        // sol : la particule s'arrête dessus (avec du frottement : calcul pas à pas)
        regler(e, "sol", {2});
        regler(e, "sol_y", {60});
        regler(e, "frottement", {1});
        QImage d = im;
        dessinerParticules(d, e, 3, 1);
        centreOpaque(d, cx, cy);
        verifier(std::abs(cy - 240) < 1.5, "particules : arrêt sur le sol");
        // vent : poussée vers la droite
        regler(e, "sol", {0});
        regler(e, "vent", {200});
        QImage v = im;
        dessinerParticules(v, e, 1.03, 1);
        centreOpaque(v, cx, cy);
        verifier(cx > 200 + 80 && cx < 200 + 105, "particules : vent");
        // continue : environ « débit × durée » particules
        Effet f = nouvelEffet("particules");
        regler(f, "debit", {50});
        regler(f, "vie", {100});
        regler(f, "vitesse", {0});
        regler(f, "gravite", {0});
        regler(f, "emetteur", {3});
        regler(f, "largeur", {90});
        regler(f, "hauteur", {90});
        regler(f, "taille", {2});
        regler(f, "var_taille", {0});
        regler(f, "apparence", {1});
        regler(f, "apparition", {0});
        regler(f, "fondu", {0});
        regler(f, "mode", {1});
        QImage g = im;
        dessinerParticules(g, f, 2, 1);
        const double n = centreOpaque(g, cx, cy) / (M_PI * 1.0 * 1.0);
        std::printf("      (débit 50 / s pendant 2 s : environ %.0f particules)\n", n);
        verifier(n > 75 && n < 125, "particules : débit");
        // tous les modèles se calculent, en un temps raisonnable (pleine HD)
        for (const DescriptionEffet &de : effetsParticules()) {
            Effet x = nouvelEffet(de.type);
            QImage h(1920, 1080, QImage::Format_ARGB32_Premultiplied);
            h.fill(Qt::transparent);
            if (de.type == "particules_desintegration") {
                QPainter q(&h);
                q.setPen(Qt::white);
                QFont fo = q.font();
                fo.setPixelSize(300);
                fo.setBold(true);
                q.setFont(fo);
                q.drawText(h.rect(), Qt::AlignCenter, QStringLiteral("PIXANE"));
            }
            QElapsedTimer ch;
            ch.start();
            dessinerParticules(h, x, 2.5, 1);
            const qint64 ms = ch.elapsed();
            double sx = 0, sy = 0;
            const double m = centreOpaque(h, sx, sy);
            std::printf("      (%s : %lld ms)\n", qUtf8Printable(de.type), ms);
            verifier(m > 0 && ms < 4000, qUtf8Printable(QStringLiteral("particules : modèle %1").arg(de.type)));
        }
    }
    // désintégration : le calque s'efface de gauche à droite
    {
        QImage h(400, 200, QImage::Format_ARGB32_Premultiplied);
        h.fill(Qt::white);
        const Effet x = nouvelEffet("particules_desintegration");
        QImage avant = h, milieu = h, apres = h;
        dessinerParticules(avant, x, 0.3, 1);
        dessinerParticules(milieu, x, 1.5, 1);
        dessinerParticules(apres, x, 3.5, 1);
        auto opaque = [](const QImage &i, int x0, int x1) {
            int n = 0;
            for (int y = 0; y < i.height(); y += 4)
                for (int x = x0; x < x1; x += 4)
                    n += qAlpha(i.pixel(x, y)) > 250;
            return n;
        };
        verifier(opaque(avant, 0, 400) == 100 * 50 && opaque(milieu, 0, 120) < 300 && opaque(milieu, 280, 400) > 1400 &&
                     opaque(apres, 0, 400) < 200,
                 "particules : désintégration (le calque s'efface de gauche à droite)");
        verifier(nouveauxEffets("particules_feu").size() == 3 && nouveauxEffets("particules_explosion").size() == 4 &&
                     nouveauxEffets("flou").size() == 1,
                 "particules : modèles complets (feu, explosion)");
    }
    // images des modèles pour les juger à l'œil (PIXANE_ESSAI_PARTICULES=<dossier>)
    if (const QString dos = qEnvironmentVariable("PIXANE_ESSAI_PARTICULES"); !dos.isEmpty()) {
        for (const DescriptionEffet &de : effetsParticules()) {
            for (double t : {1.0, 2.5}) {
                QImage h(960, 540, QImage::Format_ARGB32_Premultiplied);
                h.fill(Qt::transparent);
                if (de.type == "particules_desintegration") {
                    QPainter q(&h);
                    q.setPen(QColor(255, 210, 120));
                    QFont fo = q.font();
                    fo.setPixelSize(150);
                    fo.setBold(true);
                    q.setFont(fo);
                    q.drawText(h.rect(), Qt::AlignCenter, QStringLiteral("PIXANE"));
                }
                for (const Effet &x : nouveauxEffets(de.type))
                    dessinerParticules(h, x, t, 0.5);
                QImage fond(h.size(), QImage::Format_ARGB32_Premultiplied);
                fond.fill(de.type == "particules_neige" || de.type == "particules_pluie" ? QColor(28, 34, 46) : QColor(14, 14, 18));
                QPainter q(&fond);
                q.drawImage(0, 0, h);
                q.end();
                fond.save(QDir(dos).filePath(QStringLiteral("%1_%2.png").arg(de.type).arg(t)));
            }
        }
    }

    // ---- feuille d'exposition : opérations sur les images clés
    {
        Composition c;
        c.largeur = 640;
        c.hauteur = 360;
        Calque a = nouveauCalque(Genre::Forme, c), b = nouveauCalque(Genre::Forme, c);
        a.id = QStringLiteral("A");
        b.id = QStringLiteral("B");
        a.position.ajouterCle(0, {0, 0});
        a.position.ajouterCle(1, {10, 0});
        a.position.ajouterCle(3, {30, 0});
        appliquerVitesse(a.position, 0, Vitesse::Entree);
        appliquerVitesse(a.position, 1, Vitesse::Rebond);
        a.opacite.ajouterCle(1, {50});
        c.calques = {a, b};
        auto pos = [&](const QString &id) -> Propriete & { return c.calques[c.indice(id)].position; };
        auto temps = [&](const Propriete &p) {
            QVector<double> l;
            for (const ImageCle &k : p.cles)
                l << std::round(p.cles.isEmpty() ? 0 : k.temps * 1000) / 1000;
            return l;
        };
        verifier(tempsDesCles(c, {}) == QVector<double>({0, 1, 3}) && clesAuTemps(c.calques[0], 1, 1e-6).size() == 2,
                 "feuille d'exposition : temps des clés et clés d'un calque à un temps");
        // copier (position à 1 s, opacité à 1 s) puis coller à 5 s
        const QVector<RefCle> deux = {{QStringLiteral("A"), QStringLiteral("position"), 1}, {QStringLiteral("A"), QStringLiteral("opacite"), 0}};
        const auto copie = copierCles(c, deux);
        auto poses = collerCles(c, copie, 5);
        verifier(poses.size() == 2 && temps(pos("A")) == QVector<double>({0, 1, 3, 5}) &&
                     c.calques[0].opacite.cles.size() == 2 && pos("A").cles[3].valeur == QVector<double>({10, 0}),
                 "feuille d'exposition : copier / coller des clés à la tête de lecture");
        poses = collerCles(c, copie, 2, QStringLiteral("B"));
        verifier(poses.size() == 2 && temps(pos("B")) == QVector<double>({2}) && c.calques[1].opacite.cles.size() == 1,
                 "feuille d'exposition : coller sur un autre calque");
        // étirer × 2 depuis 0 : 0, 1, 3 → 0, 2, 6
        QVector<RefCle> trois = {{QStringLiteral("A"), QStringLiteral("position"), 0}, {QStringLiteral("A"), QStringLiteral("position"), 1},
                                 {QStringLiteral("A"), QStringLiteral("position"), 2}};
        pos("A").cles.removeLast();     // la clé collée à 5 s
        trois = etirerCles(c, trois, 0, 2);
        verifier(trois.size() == 3 && temps(pos("A")) == QVector<double>({0, 2, 6}), "feuille d'exposition : étirer (0, 1, 3 s → 0, 2, 6 s)");
        // inverser : le mouvement joué à l'envers, vitesses comprises
        const Propriete avant = pos("A");
        trois = inverserCles(c, trois);
        double ecart = 0;
        for (double t = 0; t <= 6; t += 0.05)
            ecart = std::max(ecart, std::abs(pos("A").brut(t).value(0) - avant.brut(6 - t).value(0)));
        verifier(temps(pos("A")) == QVector<double>({0, 4, 6}) && ecart < 1e-3,
                 qPrintable(QStringLiteral("feuille d'exposition : inverser (écart au miroir %1)").arg(ecart)));
        trois = repartirCles(c, trois);
        verifier(temps(pos("A")) == QVector<double>({0, 3, 6}) && pos("A").cles[0].valeur.value(0) == 30,
                 "feuille d'exposition : répartir régulièrement");
        double d0 = 0, d1 = 0;
        verifier(bornesCles(c, trois, d0, d1) && d0 == 0 && d1 == 6, "feuille d'exposition : bornes des clés choisies");
        // PIXANE_ESSAI_EXPOSITION=<fichier.pixmot> : un projet animé (le bandeau) pour regarder la feuille d'exposition
        if (const QString f = qEnvironmentVariable("PIXANE_ESSAI_EXPOSITION"); !f.isEmpty()) {
            Composition parent;
            parent.largeur = 1920;
            parent.hauteur = 1080;
            Projet pe;
            Composition m = creerModele(0, parent);
            m.fond = QColor(40, 44, 56);
            pe.compositions = {m};
            pe.active = m.id;
            QFile fichier(f);
            if (fichier.open(QIODevice::WriteOnly))
                fichier.write(QJsonDocument(pe.versJson()).toJson());
        }
    }

    // ---- détourage par l'IA (fichier .masques ; avec PIXANE_IA=<pixane-ia.exe> : le vrai moteur sur une vidéo de synthèse)
    {
        FichierMasques fm;
        fm.ips = 25;
        fm.premiere = 3;
        QImage m1(64, 36, QImage::Format_Grayscale8);
        m1.fill(0);
        for (int y = 10; y < 20; ++y)
            for (int x = 20; x < 40; ++x)
                m1.scanLine(y)[x] = 255;
        QImage m0(64, 36, QImage::Format_Grayscale8);
        m0.fill(0);
        fm.ajouter(m1);
        fm.ajouter(m0);
        const QString fichierM = QDir(sortie).filePath(QStringLiteral("essai.masques"));
        FichierMasques relu;
        verifier(fm.ecrire(fichierM) && relu.ouvrir(fichierM) && relu.largeur == 64 && relu.premiere == 3 && relu.z.size() == 2 &&
                     relu.z[1].isEmpty() && relu.masque(3).pixelColor(30, 15).value() == 255 && relu.masque(3).pixelColor(5, 5).value() == 0 &&
                     relu.masque(0).pixelColor(30, 15).value() == 255 && relu.masque(9).pixelColor(30, 15).value() == 0,
                 "détourage IA : fichier .masques écrit, relu (avant la 1re image : la plus proche)");
        // la vidéo de synthèse : décor en dégradé avec des bandes, un disque orange qui traverse
        Projet pv;
        Composition cv;
        cv.id = QStringLiteral("synthese");
        cv.largeur = 640;
        cv.hauteur = 360;
        cv.ips = 25;
        cv.duree = 2;
        cv.fond = QColor(30, 60, 90);
        QVector<Calque> ks;
        for (int i = 0; i < 6; ++i) {
            Calque b = nouveauCalque(Genre::Forme, cv);
            b.taille_forme.valeur = {40, 360};
            b.position.valeur = {50.0 + i * 110, 180};
            b.couleur = QColor(60 + i * 20, 110, 80 + i * 10);
            ks.prepend(b);
        }
        Calque disque = nouveauCalque(Genre::Forme, cv);
        disque.forme = GenreForme::Ellipse;
        disque.taille_forme.valeur = {110, 110};
        disque.couleur = QColor(240, 120, 30);
        disque.position.ajouterCle(0, {150, 180});
        disque.position.ajouterCle(2, {490, 180});
        ks.prepend(disque);
        cv.calques = ks;
        pv.compositions = {cv};
        pv.active = cv.id;
        ReglagesExport re;
        re.format = QStringLiteral("mp4_h264");
        re.fichier = QDir(sortie).filePath(QStringLiteral("disque.mp4"));
        re.son = false;
        const bool video = exporter(pv, re, nullptr).ok;
        verifier(video, "détourage IA : vidéo de synthèse écrite");
        if (video) {   // tampon de clonage dans le temps : le décor d'une autre image recouvre le disque
            Projet pt2;
            Composition ct;
            ct.id = QStringLiteral("tampon");
            ct.largeur = 640;
            ct.hauteur = 360;
            ct.ips = 25;
            ct.duree = 2;
            Calque kv = nouveauCalque(Genre::Video, ct);
            kv.fichier = re.fichier;
            kv.largeur = 640;
            kv.hauteur = 360;
            kv.ancrage.valeur = {320, 180};
            kv.peindre = true;
            Trait tc;
            tc.points = {QPointF(320, 180)};
            tc.epaisseur = 60;
            tc.clone = true;
            tc.decalage_temps = -0.8;   // à 0,2 s le disque était en x = 184 : en 320, 180, le fond
            kv.dessinIci(1.0, 25).traits << tc;
            ct.calques = {kv};
            pt2.compositions = {ct};
            pt2.active = ct.id;
            Rendu rt;
            const QImage it = rt.image(pt2, ct, 1.0, 1);
            const QColor cc = it.pixelColor(320, 180), bord = it.pixelColor(320, 138);
            std::printf("      (tampon dans le temps : centre %d,%d,%d ; haut du disque %d,%d,%d)\n", cc.red(), cc.green(), cc.blue(),
                        bord.red(), bord.green(), bord.blue());
            verifier(std::abs(cc.red() - 30) < 25 && std::abs(cc.blue() - 90) < 25 && bord.red() > 200 && bord.blue() < 80,
                     "peinture : tampon de clonage pris dans une autre image de la vidéo");
            if (const QString dos = qEnvironmentVariable("PIXANE_ESSAI_PEINTURE"); !dos.isEmpty())
                it.save(QDir(dos).filePath(QStringLiteral("tampon_temps.png")));
        }
        const QString ia = qEnvironmentVariable("PIXANE_IA");
        if (video && !ia.isEmpty() && modelesSuiviManquants().isEmpty()) {
            const QString masques = QDir(sortie).filePath(QStringLiteral("disque.masques"));
            QFile::remove(masques);
            QProcess pr;
            pr.setWorkingDirectory(QFileInfo(ia).absolutePath());
            QElapsedTimer ch;
            ch.start();
            // cadre autour du disque à 1 s (centre 320, 180 ; rayon 55)
            pr.start(ia, {QStringLiteral("suivre"), QDir::toNativeSeparators(re.fichier), dossierModelesIA(), QDir::toNativeSeparators(masques),
                          QStringLiteral("0"), QStringLiteral("1.96"), QStringLiteral("1"),
                          QStringLiteral("%1,%2,%3,%4").arg(255 / 640.0).arg(115 / 360.0).arg(385 / 640.0).arg(245 / 360.0)});
            pr.waitForFinished(600000);
            std::printf("      (moteur IA : code %d en %lld ms)\n", pr.exitCode(), ch.elapsed());
            FichierMasques fr;
            const bool lu = pr.exitCode() == 0 && fr.ouvrir(masques);
            // disque à 0,2 s : x = 150 + 340 × 0,1 = 184 ; à 1,8 s : 456
            auto dans = [&](double t, double x, double y) {
                const QImage m = fr.masque(int(std::lround(t * fr.ips)));
                return m.pixelColor(int(x / 640 * m.width()), int(y / 360 * m.height())).value() > 127;
            };
            const bool juste = lu && dans(0.2, 184, 180) && dans(1.8, 456, 180) && !dans(0.2, 456, 180) && !dans(1.8, 184, 180) &&
                               !dans(1.0, 320, 40) && dans(1.0, 320, 180);
            verifier(juste, "détourage IA : le disque est suivi d'un bout à l'autre (et rien d'autre)");
            // rendu : calque vidéo détouré sur fond noir : le disque reste, le décor disparaît
            Projet pd;
            Composition cd;
            cd.id = QStringLiteral("rendu");
            cd.largeur = 640;
            cd.hauteur = 360;
            cd.ips = 25;
            cd.duree = 2;
            cd.fond = Qt::black;
            Calque kv = nouveauCalque(Genre::Video, cd);
            kv.fichier = re.fichier;
            kv.largeur = 640;
            kv.hauteur = 360;
            kv.ancrage.valeur = {320, 180};
            kv.masque_ia = masques;
            cd.calques = {kv};
            pd.compositions = {cd};
            pd.active = cd.id;
            Rendu rd;
            const QImage im = rd.image(pd, cd, 1.8, 1);
            const QColor disqueVu = im.pixelColor(456, 180), decor = im.pixelColor(60, 300);
            std::printf("      (rendu détouré à 1,8 s : disque %d,%d,%d, décor %d,%d,%d)\n", disqueVu.red(), disqueVu.green(), disqueVu.blue(),
                        decor.red(), decor.green(), decor.blue());
            verifier(disqueVu.red() > 200 && disqueVu.blue() < 80 && decor.red() + decor.green() + decor.blue() < 10,
                     "détourage IA : rendu (le disque reste, le décor devient transparent)");
            pd.compositions[0].calques[0].masque_ia_inverse = true;
            const QImage inv = rd.image(pd, pd.compositions[0], 1.8, 1);
            verifier(inv.pixelColor(456, 180).red() < 10 && inv.pixelColor(60, 300).green() > 60, "détourage IA : inversé (le disque enlevé)");
            if (const QString dos = qEnvironmentVariable("PIXANE_ESSAI_DETOURAGE"); !dos.isEmpty()) {
                im.save(QDir(dos).filePath(QStringLiteral("detoure.png")));
                inv.save(QDir(dos).filePath(QStringLiteral("inverse.png")));
            }
            // enlever le disque : le décor derrière lui refait (pris dans les autres images, sinon inventé)
            if (modelesEffacementManquants().isEmpty()) {
                const QString texte = QDir(sortie).filePath(QStringLiteral("disque.texte"));
                QFile::remove(texte);
                const QDir md(dossierModelesIA());
                QProcess pe;
                pe.setWorkingDirectory(QFileInfo(ia).absolutePath());
                ch.restart();
                pe.start(ia, {QStringLiteral("texte"), QDir::toNativeSeparators(re.fichier), md.filePath(QStringLiteral("pp-ocrv4-det.onnx")),
                              md.filePath(QStringLiteral("lama-pixane.onnx")), QDir::toNativeSeparators(texte), QStringLiteral("0"),
                              QStringLiteral("1.96"), QStringLiteral("rectangle"),
                              QStringLiteral("%1,%2,%3,%4").arg(255 / 640.0).arg(115 / 360.0).arg(385 / 640.0).arg(245 / 360.0),
                              QStringLiteral("suivre=%1|1|%2").arg(dossierModelesIA(), QDir::toNativeSeparators(masques))});
                pe.waitForFinished(900000);
                std::printf("      (moteur IA, enlever : code %d en %lld ms)\n", pe.exitCode(), ch.elapsed());
                FichierRetouches fr2;
                const bool luT = pe.exitCode() == 0 && fr2.ouvrir(texte);
                Projet pz = pd;
                pz.compositions[0].calques[0].masque_ia.clear();
                pz.compositions[0].calques[0].retouche_ia = texte;
                const QImage ef = rd.image(pz, pz.compositions[0], 1.8, 1);
                const QImage ef2 = rd.image(pz, pz.compositions[0], 0.4, 1);
                // à 1,8 s le disque était en 456, 180 (fond 30, 60, 90) ; à 0,4 s en 218, 180 (bande en 160-200 ou fond)
                const QColor c18 = ef.pixelColor(456, 180), c04 = ef2.pixelColor(218, 180);
                std::printf("      (élément enlevé : à 1,8 s %d,%d,%d ; à 0,4 s %d,%d,%d)\n", c18.red(), c18.green(), c18.blue(), c04.red(),
                            c04.green(), c04.blue());
                auto pasOrange = [](const QColor &c) { return c.red() < 140 && c.blue() > 60; };
                verifier(luT && pasOrange(c18) && pasOrange(c04) && std::abs(c18.blue() - 90) < 30,
                         "détourage IA : élément enlevé, le décor refait à sa place");
                if (const QString dos = qEnvironmentVariable("PIXANE_ESSAI_DETOURAGE"); !dos.isEmpty()) {
                    ef.save(QDir(dos).filePath(QStringLiteral("enleve_18.png")));
                    ef2.save(QDir(dos).filePath(QStringLiteral("enleve_04.png")));
                }
            }
        } else {
            std::printf("      (moteur IA non essayé : PIXANE_IA absent ou modèles manquants)\n");
        }
    }

    // ---- peinture sur un calque image : tampon de clonage, gomme, pinceau doux ; enregistrement
    {
        QImage src(200, 100, QImage::Format_RGB32);
        src.fill(QColor(220, 30, 30));
        for (int y = 0; y < 100; ++y)
            for (int x = 100; x < 200; ++x)
                src.setPixelColor(x, y, QColor(30, 30, 220));
        const QString fi = QDir(sortie).filePath(QStringLiteral("peinture.png"));
        src.save(fi);
        Projet pp;
        Composition cp;
        cp.id = QStringLiteral("peinture");
        cp.largeur = 200;
        cp.hauteur = 100;
        cp.ips = 25;
        cp.duree = 2;
        cp.fond = Qt::black;
        Calque ki = nouveauCalque(Genre::Image, cp);
        ki.fichier = fi;
        ki.ancrage.valeur = {100, 50};
        ki.position.valeur = {100, 50};
        ki.peindre = true;
        Trait tc;                        // tampon : le bleu de droite recopié à gauche
        tc.points = {QPointF(45, 50), QPointF(65, 50)};
        tc.epaisseur = 20;
        tc.clone = true;
        tc.decalage = {100, 0};
        Trait tg;                        // gomme : un trou à droite
        tg.points = {QPointF(150, 20)};
        tg.epaisseur = 12;
        tg.gomme = true;
        Trait tp;                        // pinceau doux blanc
        tp.points = {QPointF(30, 75)};
        tp.epaisseur = 40;
        tp.douceur = 1;
        tp.couleur = Qt::white;
        ki.dessinIci(0, 25).traits << tc << tg << tp;
        cp.calques = {ki};
        pp.compositions = {cp};
        pp.active = cp.id;
        Rendu rp;
        const QImage ip = rp.image(pp, cp, 0.5, 1);
        const QColor clo = ip.pixelColor(55, 50), rouge = ip.pixelColor(55, 20), trou = ip.pixelColor(150, 20),
                     bleu = ip.pixelColor(150, 60), centre = ip.pixelColor(30, 75), mi = ip.pixelColor(44, 75), loin = ip.pixelColor(30 + 24, 75);
        std::printf("      (peinture : tampon %d,%d,%d ; gomme %d,%d,%d ; doux centre %d,%d,%d, à 14 px %d,%d,%d, à 24 px %d,%d,%d)\n",
                    clo.red(), clo.green(), clo.blue(), trou.red(), trou.green(), trou.blue(), centre.red(), centre.green(), centre.blue(),
                    mi.red(), mi.green(), mi.blue(), loin.red(), loin.green(), loin.blue());
        const QColor clo2 = ip.pixelColor(38, 50), clo3 = ip.pixelColor(72, 50);   // les deux bouts arrondis du trait
        verifier(clo.blue() > 200 && clo.red() < 50 && rouge.red() > 200 && clo2.blue() > 200 && clo3.blue() > 200,
                 "peinture : tampon de clonage (décalage)");
        verifier(trou.red() + trou.green() + trou.blue() < 10 && bleu.blue() > 200, "peinture : gomme sur le calque (transparent)");
        verifier(centre.green() > 230 && mi.green() > 40 && mi.green() < 215 && loin.green() < 40, "peinture : pinceau au bord adouci");
        // enregistré puis relu : le même rendu
        const Projet relu = Projet::depuisJson(pp.versJson());
        const Calque *kr = relu.compositions.isEmpty() ? nullptr : relu.compositions[0].calque(ki.id);
        if (kr)
            std::printf("      (relu : peindre %d, dessins %d, traits %d, même image %d)\n", kr->peindre, int(kr->dessins.size()),
                        kr->dessins.isEmpty() ? -1 : int(kr->dessins[0].traits.size()), rp.image(relu, relu.compositions[0], 0.5, 1) == ip);
        else
            std::printf("      (relu : calque introuvable)\n");
        verifier(kr && kr->peindre && kr->dessins.size() == 1 && kr->dessins[0].traits.size() == 3 && kr->dessins[0].traits[0].clone &&
                     kr->dessins[0].traits[0].decalage == QPointF(100, 0) && kr->dessins[0].traits[2].douceur == 1 &&
                     rp.image(relu, relu.compositions[0], 0.5, 1) == ip,
                 "peinture : enregistrée et relue (même image)");
        if (const QString dos = qEnvironmentVariable("PIXANE_ESSAI_PEINTURE"); !dos.isEmpty())
            ip.scaled(800, 400).save(QDir(dos).filePath(QStringLiteral("peinture.png")));
    }

    // ---- couleurs en 16 bits et en 32 bits flottant
    {
        auto compo = [](int prof) {
            Projet pj;
            Composition cc;
            cc.id = QStringLiteral("prof");
            cc.largeur = 40;
            cc.hauteur = 20;
            cc.ips = 25;
            cc.duree = 1;
            cc.fond = Qt::black;
            cc.profondeur = prof;
            // un gris presque noir (1 sur 255) à moitié transparent : 0,5 / 255, qui ne tient pas en 8 bits
            Calque g = nouveauCalque(Genre::Couleur, cc);
            g.couleur = QColor(1, 1, 1);
            g.largeur = 20;
            g.hauteur = 20;
            g.ancrage.valeur = {10, 10};
            g.position.valeur = {10, 10};
            g.opacite.valeur = {50};
            // à droite : deux blancs additionnés (2 fois le blanc)
            Calque b1 = nouveauCalque(Genre::Couleur, cc);
            b1.couleur = Qt::white;
            b1.largeur = 20;
            b1.hauteur = 20;
            b1.ancrage.valeur = {10, 10};
            b1.position.valeur = {30, 10};
            Calque b2 = b1;
            b2.id = QStringLiteral("b2");
            b2.fusion = Fusion::Addition;
            cc.calques = {b2, b1, g};
            pj.compositions = {cc};
            pj.active = cc.id;
            return pj;
        };
        Rendu rp;
        const Projet p8 = compo(8), p16 = compo(16), p32 = compo(32);
        const QImage i8 = rp.image(p8, p8.compositions[0], 0, 1), i16 = rp.image(p16, p16.compositions[0], 0, 1),
                     i32 = rp.image(p32, p32.compositions[0], 0, 1);
        const QRgba64 g16 = i16.pixelColor(5, 5).rgba64();
        const float *f32 = reinterpret_cast<const float *>(i32.constScanLine(5)) + 4 * 30;
        const float g32 = reinterpret_cast<const float *>(i32.constScanLine(5))[4 * 5];
        std::printf("      (couleurs : 8 bits %d ; 16 bits %d/65535 ; 32 bits %.5f ; blanc + blanc : 8 bits %d, 32 bits %.3f ; formats %d %d %d)\n",
                    qRed(i8.pixel(5, 5)), g16.red(), g32 * 255, qRed(i8.pixel(30, 5)), f32[0], int(i8.format()), int(i16.format()),
                    int(i32.format()));
        verifier(i16.format() == QImage::Format_RGBA64_Premultiplied && std::abs(int(g16.red()) - 128) <= 3,
                 "couleurs 16 bits : un demi-niveau de gris gardé (128 / 65535)");
        verifier(i32.format() == QImage::Format_RGBA32FPx4_Premultiplied && std::abs(g32 * 255 - 0.5f) < 0.02f && f32[0] > 1.9f && f32[3] <= 1.0f,
                 "couleurs 32 bits : précision et blanc + blanc au-delà de 1 (lumière)");
        verifier(i8.format() == QImage::Format_ARGB32_Premultiplied && qRed(i8.pixel(30, 5)) == 255, "couleurs 8 bits : comme avant");
        const Projet relu = Projet::depuisJson(p32.versJson());
        verifier(relu.compositions[0].profondeur == 32 && Projet::depuisJson(p8.versJson()).compositions[0].profondeur == 8,
                 "couleurs : profondeur enregistrée et relue");
        // une composition 8 bits dans une 32 bits, un masque et un cache : pas de plantage, image juste
        Projet pm = compo(32);
        Composition in = compo(8).compositions[0];
        in.id = QStringLiteral("dedans");
        pm.compositions << in;
        Calque ki = nouveauCalque(Genre::Composition, pm.compositions[0]);
        ki.fichier = in.id;
        ki.largeur = 40;
        ki.hauteur = 20;
        ki.ancrage.valeur = {20, 10};
        ki.position.valeur = {20, 10};
        ki.masques << Masque{};
        ki.masques[0].points = {QPointF(0, 0), QPointF(40, 0), QPointF(40, 20), QPointF(0, 20)};
        ki.masques[0].opacite.valeur = {100};
        ki.masques[0].contour.valeur = {0};
        ki.masques[0].expansion.valeur = {0};
        pm.compositions[0].calques.prepend(ki);
        const QImage im = rp.image(pm, pm.compositions[0], 0, 1);
        verifier(im.format() == QImage::Format_RGBA32FPx4_Premultiplied && im.pixelColor(30, 5).red() == 255,
                 "couleurs : composition 8 bits imbriquée et masque dans une 32 bits");
    }

    // ---- modules OpenFX (module d'essai construit à côté : flottant et 8 bits)
    {
        const DescriptionEffet *dg = descriptionEffet(QStringLiteral("ofx:fr.pixane.essai.Gain"));
        const DescriptionEffet *dc = descriptionEffet(QStringLiteral("ofx:fr.pixane.essai.Canaux"));
        for (const QString &l : ofx::rapport())
            std::printf("      (OFX : %s)\n", l.toUtf8().constData());
        verifier(dg && dc && dg->params.size() == 3 && dg->params[0].id == QLatin1String("gain") && dg->params[0].max == 4 &&
                     dg->params[1].choix.size() == 2 && dg->params[2].couleur && dg->params[2].defaut == QVector<double>({255, 255, 255}) &&
                     QString::fromUtf8(dg->famille) == QStringLiteral("OpenFX : Pixane essais") &&
                     QString::fromUtf8(dc->nom) == QStringLiteral("Rouge et bleu échangés (essai)"),
                 "OpenFX : modules trouvés, réglages lus (nombre, case, couleur)");
        QImage im(64, 32, QImage::Format_ARGB32_Premultiplied);
        im.fill(QColor(200, 100, 50));
        for (int y = 0; y < 32; ++y)
            for (int x = 32; x < 64; ++x)
                im.setPixel(x, y, qRgba(50, 25, 12, 128));   // demi-transparent (prémultiplié)
        auto essai = [&](const Effet &e, double t) {
            QImage x = im;
            appliquerEffet(x, e, t, 1);
            return x;
        };
        if (dg && dc) {
            Effet g = nouvelEffet(QStringLiteral("ofx:fr.pixane.essai.Gain"));
            g.param(QStringLiteral("gain"))->valeur = {0.5};
            const QImage a = essai(g, 0);
            const QRgb a0 = a.pixel(5, 5), a1 = a.pixel(40, 5);
            std::printf("      (gain 0,5 : %d,%d,%d ; demi-transparent %d,%d,%d,%d)\n", qRed(a0), qGreen(a0), qBlue(a0), qRed(a1), qGreen(a1),
                        qBlue(a1), qAlpha(a1));
            verifier(std::abs(qRed(a0) - 100) <= 1 && std::abs(qGreen(a0) - 50) <= 1 && std::abs(qBlue(a0) - 25) <= 1 &&
                         std::abs(qRed(a1) - 25) <= 1 && qAlpha(a1) == 128 && a.pixel(5, 30) == a0,
                     "OpenFX : rendu en flottant (gain), alpha et sens des lignes gardés");
            g.param(QStringLiteral("gain"))->valeur = {1};
            g.param(QStringLiteral("inverser"))->valeur = {1};
            const QRgb b0 = essai(g, 0).pixel(5, 5);
            g.param(QStringLiteral("inverser"))->valeur = {0};
            g.param(QStringLiteral("teinte"))->valeur = {255, 0, 255};
            const QRgb c0 = essai(g, 0).pixel(5, 5);
            verifier(std::abs(qRed(b0) - 55) <= 1 && std::abs(qBlue(b0) - 205) <= 1 && std::abs(qRed(c0) - 200) <= 1 && qGreen(c0) == 0,
                     "OpenFX : case (inverser) et couleur (teinte) passées au module");
            g.param(QStringLiteral("teinte"))->valeur = {255, 255, 255};
            g.param(QStringLiteral("gain"))->ajouterCle(0, {0});
            g.param(QStringLiteral("gain"))->ajouterCle(1, {2});
            const QRgb d0 = essai(g, 0.5).pixel(5, 5), d1 = essai(g, 0).pixel(5, 5);
            verifier(std::abs(qRed(d0) - 200) <= 2 && qRed(d1) == 0, "OpenFX : réglage animé (images clés)");
            const QRgb e0 = essai(nouvelEffet(QStringLiteral("ofx:fr.pixane.essai.Canaux")), 0).pixel(5, 5);
            verifier(qRed(e0) == 50 && qGreen(e0) == 100 && qBlue(e0) == 200, "OpenFX : rendu en 8 bits (rouge et bleu échangés)");
            // aperçu réduit : même calcul, à l'échelle
            QImage petit = im.scaled(32, 16);
            Effet g2 = nouvelEffet(QStringLiteral("ofx:fr.pixane.essai.Gain"));
            g2.param(QStringLiteral("gain"))->valeur = {0.5};
            appliquerEffet(petit, g2, 0, 0.5);
            verifier(std::abs(qRed(petit.pixel(2, 2)) - 100) <= 1, "OpenFX : aperçu à demi-taille");
        }
        Effet inconnu;
        inconnu.type = QStringLiteral("ofx:fr.pixane.absent");
        verifier(essai(inconnu, 0) == im, "OpenFX : module absent, image inchangée");
    }

    // ---- lumières 3D et ombres
    {
        Projet pl;
        Composition c;
        c.id = QStringLiteral("lum");
        c.largeur = 640;
        c.hauteur = 360;
        c.duree = 2;
        c.fond = Qt::black;
        Calque fond = nouveauCalque(Genre::Couleur, c);
        fond.couleur = Qt::white;
        fond.largeur = 640;
        fond.hauteur = 360;
        fond.trois_d = true;
        fond.recoit_ombres = true;
        Calque carre = nouveauCalque(Genre::Forme, c);
        carre.couleur = QColor(255, 255, 255);
        carre.taille_forme.valeur = {60, 60};
        carre.position.valeur = {320, 180};
        carre.position_z.valeur = {-150};
        carre.trois_d = true;
        carre.projette_ombres = true;
        Calque lum = nouveauCalque(Genre::Lumiere, c);
        lum.lumiere = GenreLumiere::Projecteur;
        lum.couleur = Qt::white;
        lum.position.valeur = {250, 110};
        lum.position_z.valeur = {-400};
        lum.cible.valeur = {320, 180, 0};
        lum.cone.valeur = {60};
        lum.cone_doux.valeur = {30};
        lum.ombre_douceur.valeur = {2};
        lum.ombre_obscurite.valeur = {80};
        c.calques = {lum, carre, fond};
        pl.compositions = {c};
        pl.active = c.id;
        Rendu rl;
        auto lum1 = [](const QImage &im, int x, int y) { return qGray(im.pixel(x, y)); };
        QImage im = rl.image(pl, c, 0.5, 1);
        // le centre de l'ombre sur le fond : la droite lumière → carré prolongée jusqu'à Z = 0
        const double k = (0 - -400.0) / (-150.0 - -400.0);
        const int ox = int(250 + (320 - 250) * k), oy = int(110 + (180 - 110) * k);
        const int eclaire = lum1(im, 2 * 320 - ox, 2 * 180 - oy), ombre = lum1(im, ox, oy), coin = lum1(im, 5, 355);
        std::printf("      (projecteur : éclairé %d, ombre en %d,%d : %d, coin hors du cône %d)\n", eclaire, ox, oy, ombre, coin);
        verifier(eclaire > 150 && coin < 20, "lumières : le projecteur éclaire son cône, pas les coins");
        verifier(ombre < eclaire * 0.45, "lumières : le carré fait une ombre au bon endroit sur le fond");
        if (const QString dos = qEnvironmentVariable("PIXANE_ESSAI_LUMIERES"); !dos.isEmpty()) {
            im.save(QDir(dos).filePath(QStringLiteral("projecteur.png")));
            Projet pf = pl;                  // projet pour regarder la fenêtre (calques « carre » et « lumiere »)
            pf.compositions[0].calques[0].id = QStringLiteral("lumiere");
            pf.compositions[0].calques[1].id = QStringLiteral("carre");
            QFile f(QDir(dos).filePath(QStringLiteral("lumiere.pixmot")));
            if (f.open(QIODevice::WriteOnly))
                f.write(QJsonDocument(pf.versJson()).toJson());
        }
        // sans ombre (le carré ne projette plus) : le même point est éclairé
        pl.compositions[0].calques[1].projette_ombres = false;
        QImage sans = rl.image(pl, pl.compositions[0], 0.5, 1);
        verifier(lum1(sans, ox, oy) > eclaire * 0.8, "lumières : sans « projette une ombre », pas d'ombre");
        // ambiante à 50 % seule : tout le fond à moitié
        Composition &c2 = pl.compositions[0];
        c2.calques[0].lumiere = GenreLumiere::Ambiante;
        c2.calques[0].intensite.valeur = {50};
        im = rl.image(pl, c2, 0.5, 1);
        verifier(std::abs(lum1(im, 30, 30) - 128) <= 3 && std::abs(lum1(im, 600, 330) - 128) <= 3, "lumières : ambiante à 50 % = fond à moitié");
        // parallèle de face puis fond tourné de 60° : luminosité × cos 60° (loi de Lambert)
        c2.calques[0].lumiere = GenreLumiere::Parallele;
        c2.calques[0].intensite.valeur = {100};
        c2.calques[0].position.valeur = {320, 180};
        c2.calques[0].position_z.valeur = {-1000};
        c2.calques[0].ombres = false;
        c2.calques.removeAt(1);
        im = rl.image(pl, c2, 0.5, 1);
        const int face = lum1(im, 320, 180);
        c2.calques[1].rotation_y.valeur = {60};
        im = rl.image(pl, c2, 0.5, 1);
        const int penche = lum1(im, 320, 180);
        std::printf("      (parallèle : de face %d, tourné de 60° %d)\n", face, penche);
        verifier(face >= 250 && std::abs(penche - 128) <= 8, "lumières : parallèle, éclairage selon l'angle (Lambert)");
        // parallèle : un calque à 500 pixels du fond lui fait aussi de l'ombre
        {
            Scene3D sp;
            LumiereScene l;
            l.genre = 2;
            l.direction = QVector3D(0, 0, 1);
            l.couleur = QVector3D(1, 1, 1);
            l.ombres = true;
            l.obscurite = 1;
            sp.lumieres << l;
            ProjecteurOmbre o;
            o.id = "carton";
            o.origine = QVector3D(-50, -50, -500);
            o.ex = QVector3D(1, 0, 0);
            o.ey = QVector3D(0, 1, 0);
            o.alpha = QImage(100, 100, QImage::Format_ARGB32_Premultiplied);
            o.alpha.fill(Qt::white);
            o.rect = QRectF(0, 0, 100, 100);
            sp.ombres << o;
            verifier(ombreEn(sp, sp.lumieres[0], QVector3D(0, 0, 0), "fond") > 0.99 && ombreEn(sp, sp.lumieres[0], QVector3D(200, 0, 0), "fond") < 0.01,
                     "lumières : parallèle, ombre d'un calque proche");
        }
        // ce qu'une modification change : les images dites inchangées le sont vraiment (projets et modifications au hasard)
        {
            std::mt19937 h(7);
            auto au = [&](double a, double b) { return std::uniform_real_distribution<double>(a, b)(h); };
            auto forme = [&](const QString &id) {
                Calque k;
                k.id = id;
                k.genre = Genre::Couleur;
                k.largeur = 40;
                k.hauteur = 30;
                k.couleur = QColor(int(au(40, 255)), int(au(40, 255)), int(au(40, 255)));
                k.entree = std::floor(au(0, 40)) / 10;
                k.sortie = k.entree + 0.5 + std::floor(au(0, 25)) / 10;
                k.position.valeur = {au(20, 140), au(20, 70)};
                if (au(0, 1) < 0.6)
                    k.position.cles = {ImageCle{0.5, {au(20, 140), au(20, 70)}}, ImageCle{2, {au(20, 140), au(20, 70)}},
                                       ImageCle{3, {au(20, 140), au(20, 70)}}, ImageCle{4.5, {au(20, 140), au(20, 70)}}, ImageCle{5.5, {au(20, 140), au(20, 70)}}};
                return k;
            };
            int gardees = 0, vues = 0, fausses = 0;
            for (int essai = 0; essai < 270; ++essai) {
                Projet a;
                Composition dedans;
                dedans.id = "dedans";
                Composition c;
                c.id = "c";
                for (Composition *x : {&dedans, &c}) {
                    x->largeur = 160;
                    x->hauteur = 90;
                    x->ips = 10;
                    x->duree = 6;
                }
                dedans.calques = {forme("d0"), forme("d1")};
                for (int i = 0; i < 6; ++i)
                    c.calques << forme(QStringLiteral("k%1").arg(i));
                c.calques[2].parent = "k4";
                c.calques[4].genre = Genre::Nul;
                if (au(0, 1) < 0.5)
                    c.calques[1].cache = Cache::AlphaInverse;
                if (au(0, 1) < 0.3)
                    c.calques[3].flou_mouvement = true;
                Calque n = forme("n");
                n.genre = Genre::Composition;
                n.fichier = "dedans";
                n.largeur = 160;
                n.hauteur = 90;
                n.position.cles.clear();
                n.position.valeur = {80, 45};
                n.entree = 1;
                n.sortie = 4;
                c.calques << n;
                a.compositions = {c, dedans};
                a.active = "c";
                Projet b = a;
                Composition &d = b.compositions[0];
                Calque &k = d.calques[int(au(0, 5.99))];
                const int quoi = essai % 9;
                if (quoi == 0) k.couleur = Qt::red;
                else if (quoi == 1 && !k.position.cles.isEmpty()) k.position.cles[int(au(0, 4.99))].valeur = {au(0, 160), au(0, 90)};
                else if (quoi == 2) k.sortie += 0.7;
                else if (quoi == 3) d.calques.removeAt(int(au(0, 5.99)));
                else if (quoi == 4) d.calques.insert(int(au(0, 5.99)), forme("neuf"));
                else if (quoi == 5) b.compositions[1].calques[0].couleur = Qt::blue;
                else if (quoi == 6) k.opacite.valeur = {40};
                else if (quoi == 7) d.calques.swapItemsAt(0, 3);
                else if (quoi == 8 && !k.position.cles.isEmpty()) k.position.cles.append(ImageCle{5.8, {au(0, 160), au(0, 90)}});
                const Changements ch = changements(a, b, "c");
                Rendu ra, rb;
                for (int i = 0; i < 60; ++i) {
                    ++vues;
                    if (ch.touche(i / 10.0))
                        continue;
                    ++gardees;
                    if (ra.image(a, a.compositions[0], i / 10.0, 1) != rb.image(b, b.compositions[0], i / 10.0, 1)) {
                        ++fausses;
                        std::printf("      (fausse : essai %d, sorte %d, image %d)\n", essai, quoi, i);
                    }
                }
            }
            std::printf("      (modifications au hasard : %d images gardées sur %d, %d fausses)\n", gardees, vues, fausses);
            verifier(fausses == 0 && gardees > vues / 4, "aperçu d'avance : seules les images changées sont à refaire");
        }
        // la carte graphique et le processeur dessinent la même image (carte absente : rien à comparer)
        if (!carte3d::nom().isEmpty()) {
            Composition s3;
            s3.id = "s3";
            poserSceneDepart(s3);
            s3.env3d = "studio";
            Projet p3;
            p3.compositions = {s3};
            QImage deux[2];
            for (int i = 0; i < 2; ++i) {
                carte3d::activer(i);
                Rendu r3;
                deux[i] = r3.image(p3, p3.compositions[0], 1, 0.5);
            }
            qint64 loin = 0;
            for (int y = 0; y < deux[0].height(); ++y)
                for (int x = 0; x < deux[0].width() * 4; ++x)
                    loin += std::abs(deux[0].constScanLine(y)[x] - deux[1].constScanLine(y)[x]) > 8;
            verifier(loin < 200, "3D : carte graphique et processeur, même image");
        } else {
            std::printf("      (3D : pas de carte graphique, %s)\n", qPrintable(carte3d::erreur()));
        }
        // reflets : un fond brillant devient plus clair là où la lumière se reflète vers la caméra
        c2.calques[1].rotation_y.valeur = {0};
        c2.calques[1].couleur = QColor(80, 80, 80);
        c2.calques[1].brillance.valeur = {100};
        im = rl.image(pl, c2, 0.5, 1);
        verifier(lum1(im, 320, 180) > 80 + 60, "lumières : brillance (reflet)");
        // enregistré et relu
        Calque lj = nouveauCalque(Genre::Lumiere, c);
        lj.lumiere = GenreLumiere::Ponctuelle;
        lj.intensite.valeur = {140};
        lj.portee.valeur = {900};
        lj.ombres = false;
        lj.couleur = QColor(40, 120, 250);
        Composition cj = c;
        cj.calques = {lj, fond};
        cj.calques[1].projette_ombres = true;
        cj.calques[1].brillance.valeur = {35};
        Projet pj;
        pj.compositions = {cj};
        pj.active = cj.id;
        const Projet relu = Projet::depuisJson(pj.versJson());
        const Calque &a0 = relu.compositions[0].calques[0], &a1 = relu.compositions[0].calques[1];
        verifier(a0.genre == Genre::Lumiere && a0.lumiere == GenreLumiere::Ponctuelle && a0.intensite.valeur.value(0) == 140 &&
                     a0.portee.valeur.value(0) == 900 && !a0.ombres && a0.position_z.valeur.value(0) == lj.position_z.valeur.value(0) &&
                     a1.projette_ombres && a1.brillance.valeur.value(0) == 35 && a0.couleur == QColor(40, 120, 250),
                 "lumières : enregistrées et relues");
    }

    // ---- texte plus riche : sur un tracé, vague, expression par lettre, matière métal, ombre longue
    {
        Composition ct;
        ct.id = "texte4";
        ct.largeur = 600;
        ct.hauteur = 400;
        ct.duree = 4;
        Calque k = nouveauCalque(Genre::Texte, ct);
        k.texte = QStringLiteral("ABCDEFGH");
        k.taille_texte.valeur = {40};
        k.alignement = 0;
        // tracé : un arc de cercle ouvert (demi-cercle du haut), en coordonnées du calque
        Trace arc = traceEllipse(QRectF(-200, -200, 400, 400));
        Masque mq;
        mq.chemin.valeur = encoderTrace(arc);
        k.masques = {mq};
        const QRectF droit = cheminTexte(k, 0).boundingRect();
        k.trace_texte = 1;
        const QVector<MorceauTexte> mo = morceauxTexte(k, 0);
        // chaque lettre est près du cercle de rayon 200 (centre de la lettre à moins d'une hauteur de lettre)
        int pres = 0;
        for (const MorceauTexte &m : mo) {
            const QPointF c = m.chemin.boundingRect().center();
            pres += std::abs(std::hypot(c.x(), c.y()) - 200) < 40;
        }
        const QRectF surTrace = cheminTexte(k, 0).boundingRect();
        std::printf("      (texte droit %.0f×%.0f ; sur le cercle %.0f×%.0f ; %d lettres sur 8 près du cercle)\n",
                    droit.width(), droit.height(), surTrace.width(), surTrace.height(), pres);
        verifier(texteSurTrace(k) && mo.size() == 8 && pres == 8 && surTrace.height() > droit.height() * 2,
                 "texte sur un tracé : lettres posées le long du masque");
        const QPointF a0 = morceauxTexte(k, 0)[0].chemin.boundingRect().center();
        k.marge_trace.valeur = {25};
        const QPointF a1 = morceauxTexte(k, 0)[0].chemin.boundingRect().center();
        verifier(QLineF(a0, a1).length() > 100 && std::abs(std::hypot(a1.x(), a1.y()) - 200) < 40,
                 "texte sur un tracé : la position sur le tracé fait avancer le texte");
        // au rendu : le masque-tracé ne découpe pas le texte
        k.position.valeur = {300, 200};
        k.couleur = Qt::white;
        ct.calques = {k};
        ct.fond = Qt::black;
        Projet pt;
        pt.compositions = {ct};
        Rendu rt;
        const QImage it = rt.image(pt, ct, 0);
        int blancs = 0;
        for (int y = 0; y < it.height(); ++y)
            for (int x = 0; x < it.width(); ++x)
                blancs += qGray(it.pixel(x, y)) > 128;
        verifier(blancs > 1500, "texte sur un tracé : visible au rendu (le masque ne découpe pas)");
        k.trace_inverse = true;
        Projet ptj;
        ptj.compositions = {ct};
        ptj.compositions[0].calques[0].trace_inverse = true;
        ptj.compositions[0].calques[0].marge_trace.valeur = {12.5};
        const Projet rj = Projet::depuisJson(ptj.versJson());
        verifier(rj.compositions[0].calques[0].trace_texte == 1 && rj.compositions[0].calques[0].trace_inverse &&
                     std::abs(rj.compositions[0].calques[0].marge_trace.valeur.value(0) - 12.5) < 1e-9,
                 "texte sur un tracé : enregistré et relu");

        // vague et expression par lettre
        AnimTexte av;
        av.forme = FormeSelection::Vague;
        av.doux = false;
        av.debut.valeur = {0};
        av.fin.valeur = {50};                 // longueur d'onde : la moitié des lettres
        double s0 = partSelection(av, 0, 8, 0), s2 = partSelection(av, 2, 8, 0), s4 = partSelection(av, 4, 8, 0);
        std::printf("      (vague : %.2f %.2f %.2f)\n", s0, s2, s4);
        verifier(s2 > 0.8 && std::abs(s0 - s4) < 1e-6 && s0 < 0.2, "sélection en vague : répétée sur le texte");
        QString err;
        const double e3 = evaluerSelecteurTexte(QStringLiteral("textIndex * 10 + selectorValue / 10"), 3, 8, 0, 100, &err);
        QString err2;
        evaluerSelecteurTexte(QStringLiteral("textIndex +"), 3, 8, 0, 100, &err2);
        verifier(err.isEmpty() && std::abs(e3 - 40) < 1e-9 && !err2.isEmpty(), "sélection par expression : textIndex, selectorValue, erreur signalée");
        Calque ke = nouveauCalque(Genre::Texte, ct);
        ke.texte = QStringLiteral("ABCD");
        AnimTexte ae;
        ae.doux = false;
        ae.position.valeur = {0, -100};
        ae.expression = QStringLiteral("textIndex == 2 ? 100 : 0");
        ke.animations_texte = {ae};
        const QVector<MorceauTexte> me = morceauxTexte(ke, 0);
        verifier(me.size() == 4 && me[1].chemin.boundingRect().center().y() < me[0].chemin.boundingRect().center().y() - 80 &&
                     std::abs(me[2].chemin.boundingRect().center().y() - me[0].chemin.boundingRect().center().y()) < 5,
                 "sélection par expression : seule la 2e lettre monte");
        Calque kr;
        kr.animations_texte = {ae, av};
        Projet pa;
        Composition ca2 = ct;
        Calque kt = ke;
        kt.animations_texte = {ae, av};
        ca2.calques = {kt};
        pa.compositions = {ca2};
        const Projet ra = Projet::depuisJson(pa.versJson());
        verifier(ra.compositions[0].calques[0].animations_texte[0].expression == ae.expression &&
                     ra.compositions[0].calques[0].animations_texte[1].forme == FormeSelection::Vague,
                 "sélection en vague et par expression : enregistrées et relues");

        // matière métal (or) et ombre longue
        QImage carre(200, 200, QImage::Format_ARGB32_Premultiplied);
        carre.fill(Qt::transparent);
        {
            QPainter q(&carre);
            q.fillRect(QRect(60, 60, 60, 60), Qt::white);
        }
        QImage or_ = carre;
        Effet em = nouvelEffet(QStringLiteral("matiere"));
        appliquerEffet(or_, em, 0, 1);
        const QColor milieu = or_.pixelColor(90, 90);
        int teintes = 0;
        QSet<int> gris;
        for (int y = 62; y < 118; y += 4)
            gris.insert(qGray(or_.pixel(90, y)) / 16);
        teintes = gris.size();
        std::printf("      (or : milieu %d,%d,%d ; %d nuances de haut en bas)\n", milieu.red(), milieu.green(), milieu.blue(), teintes);
        verifier(milieu.red() > milieu.blue() + 40 && milieu.green() > milieu.blue() && teintes >= 4 && qAlpha(or_.pixel(30, 30)) == 0,
                 "matière : or (teinte dorée, reflets, transparence gardée)");
        QImage lo = carre;
        Effet el = nouvelEffet(QStringLiteral("ombre_longue"));
        el.param(QStringLiteral("angle"))->valeur = {45};
        el.param(QStringLiteral("longueur"))->valeur = {60};
        el.param(QStringLiteral("fondu"))->valeur = {0};
        el.param(QStringLiteral("opacite"))->valeur = {100};
        appliquerEffet(lo, el, 0, 1);
        const int dedans = qAlpha(lo.pixel(150, 150)), loin = qAlpha(lo.pixel(185, 185)), cote = qAlpha(lo.pixel(150, 70)),
                  dessus = qGray(lo.pixel(90, 90));
        std::printf("      (ombre longue : %d à 40 px, %d à 90 px, %d hors de la direction)\n", dedans, loin, cote);
        verifier(dedans > 200 && loin < 10 && cote < 10 && dessus > 200, "ombre longue : dans la direction, jusqu'à sa longueur, sous le calque");
        QImage lf = carre;
        el.param(QStringLiteral("fondu"))->valeur = {100};
        el.param(QStringLiteral("longueur"))->valeur = {100};
        appliquerEffet(lf, el, 0, 1);
        verifier(qAlpha(lf.pixel(130, 130)) > qAlpha(lf.pixel(170, 170)) + 40, "ombre longue : s'efface vers le bout");
        {   // image d'exemple : titre doré en arc, avec une ombre longue
            Composition cx;
            cx.id = "exemple_or";
            cx.largeur = 960;
            cx.hauteur = 540;
            cx.fond = QColor(40, 60, 110);
            Calque kx = nouveauCalque(Genre::Texte, cx);
            kx.texte = QStringLiteral("PIXANE MOTION");
            kx.taille_texte.valeur = {84};
            kx.position.valeur = {480, 380};
            kx.couleur = Qt::white;
            Masque mx;
            mx.chemin.valeur = encoderTrace(traceEllipse(QRectF(-330, -300, 660, 600)));
            kx.masques = {mx};
            kx.trace_texte = 1;
            kx.alignement = 1;
            kx.marge_trace.valeur = {50};
            Effet o2 = nouvelEffet(QStringLiteral("ombre_longue"));
            Effet m2 = nouvelEffet(QStringLiteral("matiere"));
            kx.effets = {m2, o2};
            cx.calques = {kx};
            Projet px;
            px.compositions = {cx};
            Rendu rx;
            rx.image(px, cx, 0).save(sortie + QStringLiteral("/exemple_texte_or.png"));
        }
    }

    // ---- animations prêtes, marqueurs, zone de travail
    {
        Composition ca;
        ca.id = "pretes";
        ca.largeur = 400;
        ca.hauteur = 300;
        ca.ips = 25;
        ca.duree = 6;
        Calque k = nouveauCalque(Genre::Forme, ca);
        k.entree = 1;
        k.sortie = 5;
        k.position.valeur = {200, 150};
        const Calque base = k;
        auto proche = [](double x, double y, double e = 1e-6) { return std::abs(x - y) < e; };
        verifier(appliquerAnimationPrete(k, ca, 1, 0.5, 0) && proche(k.position.a(1)[0], 200 - 400) &&
                     proche(k.position.a(1.5)[0], 200) && proche(k.position.a(3)[0], 200) && k.position.a(1.25)[0] > -200 + 100,
                 "animations prêtes : glisser depuis la gauche (au début du calque, arrivée douce)");
        k = base;
        appliquerAnimationPrete(k, ca, 10, 0.5, 0);
        verifier(proche(k.opacite.a(4.5)[0], 100) && proche(k.opacite.a(5)[0], 0) && proche(k.opacite.a(2)[0], 100),
                 "animations prêtes : disparaître en fondu (à la fin du calque)");
        k = base;
        appliquerAnimationPrete(k, ca, 6, 0.6, 0);
        double maxi = 0;
        for (int i = 0; i <= 60; ++i)
            maxi = std::max(maxi, k.echelle.a(1 + i * 0.01)[0]);
        verifier(proche(k.echelle.a(1)[0], 0) && proche(k.echelle.a(1.6)[0], 100) && maxi > 105,
                 "animations prêtes : surgir avec un rebond (dépasse puis revient)");
        k = base;
        appliquerAnimationPrete(k, ca, 20, 0.5, 2);
        verifier(proche(k.echelle.a(2)[0], 100) && k.echelle.a(2.2)[0] > 115 && proche(k.echelle.a(2.5)[0], 100),
                 "animations prêtes : pulsation à la tête de lecture");
        k = base;
        k.rotation.ajouterCle(1.2, {10});
        k.rotation.ajouterCle(1.3, {20});
        k.rotation.ajouterCle(4, {30});
        appliquerAnimationPrete(k, ca, 7, 1, 0);
        verifier(k.rotation.cleA(1.2) < 0 && k.rotation.cleA(1.3) < 0 && k.rotation.cleA(4) >= 0 &&
                     proche(k.rotation.a(1)[0], k.rotation.a(2)[0] - 360),
                 "animations prêtes : les clés au milieu sont remplacées, les autres gardées");
        int ok = 0;
        for (int n = 0; n < animationsPretes().size(); ++n) {
            Calque x = base;
            ok += appliquerAnimationPrete(x, ca, n, 0.6, 3);
        }
        Calque son = nouveauCalque(Genre::Son, ca);
        verifier(ok == animationsPretes().size() && !appliquerAnimationPrete(son, ca, 0, 0.6, 0),
                 "animations prêtes : toutes s'appliquent (pas sur un son)");

        // marqueurs et zone de travail
        ca.marqueurs = {{2.5, 1, QStringLiteral("Refrain"), QColor(255, 0, 0)}, {0.5, 0, QStringLiteral("Début"), QColor(0, 0, 255)}};
        Calque km = base;
        km.debut = 1;
        km.marqueurs = {{0.4, 0, QStringLiteral("Coup"), QColor(0, 255, 0)}};
        ca.calques = {km};
        ca.zone_debut = 1;
        ca.zone_fin = 4;
        Projet pm;
        pm.compositions = {ca};
        const Projet rm = Projet::depuisJson(pm.versJson());
        const Composition &cr = rm.compositions[0];
        verifier(cr.marqueurs.size() == 2 && cr.marqueurs[0].nom == QStringLiteral("Début") && proche(cr.marqueurs[1].duree, 1) &&
                     cr.marqueurs[1].couleur == QColor(255, 0, 0) && cr.calques[0].marqueurs.size() == 1 &&
                     cr.calques[0].marqueurs[0].nom == QStringLiteral("Coup") && proche(cr.debutZone(), 1) && proche(cr.finZone(), 4),
                 "marqueurs (composition et calque) et zone de travail : enregistrés et relus");
        Composition sz = ca;
        sz.zone_debut = sz.zone_fin = 0;
        Composition tout = ca;
        tout.zone_debut = 0;
        tout.zone_fin = 6;
        verifier(!sz.aZone() && proche(sz.finZone(), 6) && !tout.aZone(), "zone de travail : absente = toute la composition");
        Composition d = ca;
        d.calques[0].position.ajouterCle(2, {0, 0});
        decalerComposition(d, -1);
        verifier(proche(d.calques[0].entree, 0) && proche(d.calques[0].debut, 0) && d.calques[0].position.cleA(1) >= 0 &&
                     d.marqueurs.size() == 1 && proche(d.marqueurs[0].temps, 1.5),
                 "raccourcir à la zone : calques, clés et marqueurs décalés (ceux d'avant enlevés)");
        const QJsonObject lot = versLottie(pm, ca);
        verifier(lot["markers"].toArray().size() == 2 && lot["markers"].toArray()[1].toObject()["cm"].toString() == QStringLiteral("Refrain") &&
                     proche(lot["markers"].toArray()[1].toObject()["dr"].toDouble(), 25),
                 "marqueurs : exportés dans Lottie");
    }

    // ---- expressions
    {
        Composition ce;
        ce.id = "expr";
        ce.largeur = 400;
        ce.hauteur = 300;
        ce.duree = 5;
        ce.fond = QColor(0, 0, 0);
        Calque a = nouveauCalque(Genre::Forme, ce);
        a.nom = QStringLiteral("Meneur");
        a.rotation.ajouterCle(0, {0});
        a.rotation.ajouterCle(1, {100});
        for (ImageCle &k : a.rotation.cles)
            k.interp = Interpolation::Lineaire;
        Calque b = nouveauCalque(Genre::Forme, ce);
        b.nom = QStringLiteral("Suiveur");
        b.rotation.valeur = {10};
        ce.calques = {a, b};
        Projet pe;
        pe.compositions = {ce};
        auto ev = [&](int i, const char *ch, const QString &code, double t, QString *err = nullptr) {
            const QVector<double> v = evaluerExpression(pe, pe.compositions[0], i, QString::fromLatin1(ch), code, t, err);
            return v.value(0);
        };
        auto proche = [](double x, double y, double e = 1e-6) { return std::abs(x - y) < e; };
        verifier(proche(ev(1, "rotation", "value + time * 90", 1), 100) && proche(ev(1, "rotation", "valeur + temps * 90", 2), 190),
                 "expressions : time / value (et temps / valeur)");
        verifier(proche(ev(0, "rotation", "loopOut(\"cycle\")", 1.5), 50) && proche(ev(0, "rotation", "loopOut(\"pingpong\")", 1.25), 75) &&
                     proche(ev(0, "rotation", "loopOut(\"offset\")", 1.5), 150) && proche(ev(0, "rotation", "loopOut(\"continue\")", 2), 200, 0.5) &&
                     proche(ev(0, "rotation", "boucle(\"cycle\")", 2.25), 25) && proche(ev(0, "rotation", "loopOut()", 0.5), 50),
                 "expressions : loopOut cycle, pingpong, offset, continue (et boucle)");
        double mini = 1e9, maxi = -1e9;
        for (int i = 0; i < 200; ++i) {
            const double w = ev(1, "rotation", "wiggle(3, 30)", i * 0.05);
            mini = std::min(mini, w);
            maxi = std::max(maxi, w);
        }
        std::printf("      (wiggle(3, 30) autour de 10 : de %.1f à %.1f)\n", mini, maxi);
        verifier(mini >= 10 - 30.001 && maxi <= 10 + 30.001 && maxi - mini > 20 &&
                     proche(ev(1, "rotation", "wiggle(3, 30)", 1.234), ev(1, "rotation", "trembler(3, 30)", 1.234)) &&
                     proche(ev(1, "rotation", "wiggle(3, 30)", 1.234), ev(1, "rotation", "wiggle(3, 30)", 1.234)),
                 "expressions : wiggle dans ses limites, toujours le même (trembler pareil)");
        verifier(proche(ev(1, "rotation", "comp.calque(\"Meneur\").rotation", 0.5), 50) &&
                     proche(ev(1, "rotation", "thisComp.layer(1).valueAtTime(\"rotation\", time - 0.25)", 0.75), 50) &&
                     proche(ev(1, "rotation", "comp.calque(\"Meneur\").valeur(\"rotation\") * 2", 0.5), 100),
                 "expressions : valeur liée à un autre calque (avec retard)");
        verifier(proche(ev(1, "rotation", "ease(time, 1, 3, 0, 100)", 2), 50) && proche(ev(1, "rotation", "linear(time, 0, 4, 0, 100)", 1), 25) &&
                     proche(ev(1, "rotation", "clamp(500, 0, 100)", 0), 100),
                 "expressions : ease, linear, clamp");
        const double r1 = ev(1, "rotation", "seedRandom(Math.floor(time)); random(0, 100)", 1.2),
                     r2 = ev(1, "rotation", "seedRandom(Math.floor(time)); random(0, 100)", 1.8),
                     r3 = ev(1, "rotation", "seedRandom(Math.floor(time)); random(0, 100)", 2.2);
        verifier(proche(r1, r2) && !proche(r1, r3) && r1 >= 0 && r1 <= 100, "expressions : random avec seedRandom (même valeur dans la seconde)");
        const double b1 = ev(0, "rotation", "rebond(0.05, 2.5, 6)", 1.1), b2 = ev(0, "rotation", "rebond(0.05, 2.5, 6)", 3);
        std::printf("      (rebond : %.2f à 1,1 s, %.2f à 3 s, pour 100)\n", b1, b2);
        verifier(b1 > 100.5 && std::abs(b2 - 100) < std::abs(b1 - 100) * 0.1, "expressions : rebond après la dernière clé, puis amorti");
        QString err;
        const double e1 = ev(1, "rotation", "value +* 2", 0, &err);
        QString err2;
        ev(1, "rotation", "comp.calque(\"Personne\").rotation", 0, &err2);
        std::printf("      (erreurs : « %s » ; « %s »)\n", qPrintable(err), qPrintable(err2));
        verifier(!err.isEmpty() && proche(e1, 10) && !err2.isEmpty(), "expressions : erreur signalée, valeur sans expression gardée");
        // au rendu : la position d'un calque calculée par l'expression
        pe.compositions[0].calques[1].forme = GenreForme::Rectangle;
        pe.compositions[0].calques[1].taille_forme.valeur = {40, 40};
        pe.compositions[0].calques[1].couleur = Qt::white;
        pe.compositions[0].calques[1].rotation.valeur = {0};
        pe.compositions[0].calques[1].position.expression = QStringLiteral("[100 + time * 100, 150]");
        pe.compositions[0].calques[0].visible = false;
        Rendu re;
        const QImage i1 = re.image(pe, pe.compositions[0], 1);
        verifier(qGray(i1.pixel(200, 150)) > 200 && qGray(i1.pixel(100, 150)) < 20 && aDesExpressions(pe.compositions[0]),
                 "expressions : appliquées au rendu (position)");
        const Projet relu = Projet::depuisJson(pe.versJson());
        verifier(relu.compositions[0].calques[1].position.expression == QStringLiteral("[100 + time * 100, 150]"),
                 "expressions : enregistrées et relues");
        int nb = 0;
        for (const ExempleExpression &x : exemplesExpressions()) {
            QString e;
            ev(0, "rotation", x.code.contains(QLatin1String("calque(1)")) ? x.code.section(QLatin1Char('"'), 0, 0) + QStringLiteral("\"rotation\", time - 0.3)") : x.code, 1.5, &e);
            nb += e.isEmpty();
            if (!e.isEmpty())
                std::printf("      (exemple « %s » : %s)\n", qPrintable(x.nom), qPrintable(e));
        }
        verifier(nb == exemplesExpressions().size(), "expressions : tous les exemples se calculent sans erreur");
    }

    // ---- plume : tracés de Bézier, formes libres, masques, modificateurs
    {   // choisir un parent : le calque ne bouge pas à l'écran ; jamais son propre enfant
        Composition c;
        c.largeur = 1000, c.hauteur = 600, c.duree = 4, c.ips = 25;
        Calque nul = nouveauCalque(Genre::Nul, c), k = nouveauCalque(Genre::Forme, c);
        nul.position.valeur = {300, 200};
        nul.rotation.valeur = {30};
        nul.echelle.valeur = {200, 200};
        k.position.ajouterCle(0, {500, 100});
        k.position.ajouterCle(2, {700, 400});
        k.rotation.valeur = {15};
        c.calques << nul << k;
        const QTransform a0 = Rendu::matrice(c, c.calques[1], 0), a2 = Rendu::matrice(c, c.calques[1], 2);
        bool ok = changerParent(c, c.calques[1], nul.id, 0);
        auto pres = [](const QTransform &x, const QTransform &y) {
            const QPointF e = x.map(QPointF(50, 20)) - y.map(QPointF(50, 20)), g = x.map(QPointF()) - y.map(QPointF());
            return std::hypot(e.x(), e.y()) < 0.01 && std::hypot(g.x(), g.y()) < 0.01;
        };
        verifier(ok && pres(a0, Rendu::matrice(c, c.calques[1], 0)) && pres(a2, Rendu::matrice(c, c.calques[1], 2)), "parent choisi : le calque reste en place");
        verifier(!changerParent(c, c.calques[0], k.id, 0) && c.calques[0].parent.isEmpty(), "parent refuse : son propre enfant");
        ok = changerParent(c, c.calques[1], {}, 0);
        verifier(ok && pres(a0, Rendu::matrice(c, c.calques[1], 0)), "parent retire : le calque reste en place");
    }
    {   // tracer les contours : un anneau donne deux contours fermés, à leur place, avec les bonnes surfaces
        QImage im(400, 300, QImage::Format_ARGB32_Premultiplied);
        im.fill(Qt::transparent);
        QPainter q(&im);
        q.setRenderHint(QPainter::Antialiasing);
        QPainterPath an;
        an.addEllipse(QPointF(200, 150), 100, 100);
        an.addEllipse(QPointF(200, 150), 60, 60);
        q.fillPath(an, Qt::white);
        q.end();
        OptionsContours o;
        o.tolerance = 0.5;
        const auto l = contoursImage(im, o);
        const QRectF b = l.isEmpty() ? QRectF() : l[0].boundingRect();
        verifier(l.size() == 2 && std::abs(b.width() - 200) < 2 && std::abs(b.center().x() - 200) < 1, "contours d'un anneau : deux, a leur place");
        const QRectF c = cheminTrace(traceContours(im, o)).boundingRect();
        verifier(std::abs(c.width() - 200) < 3 && std::abs(c.height() - 200) < 3, "contours lisses : meme taille");
        o.inverser = true;
        verifier(contoursImage(im, o).size() == 3, "contours inverses : le bord de l'image en plus");
        o = {};
        o.aireMin = 1e6;
        verifier(contoursImage(im, o).isEmpty() && contoursImage(QImage(), {}).isEmpty(), "rien a tracer : pas de contour");
        // le calque seul : ni sa place, ni son echelle, ni ses effets ne changent le trace
        Projet p;
        Composition cc;
        cc.id = QStringLiteral("x");
        cc.largeur = 640, cc.hauteur = 360, cc.duree = 2, cc.ips = 25;
        Calque k = nouveauCalque(Genre::Forme, cc);
        k.position.valeur = {500, 40};
        k.echelle.valeur = {30, 30};
        QRectF place;
        const QImage seul = imageDuCalque(p, k, 0, &place);
        Rendu r;
        verifier(!seul.isNull() && place.contains(r.contenu(p, k, 0)) && contoursImage(seul, {}).size() == 1, "le calque seul, sans sa transformation");
    }

    {
        auto aire = [](const QPainterPath &ch) {
            QImage im(600, 600, QImage::Format_ARGB32_Premultiplied);
            im.fill(Qt::transparent);
            QPainter q(&im);
            q.translate(300, 300);
            q.fillPath(ch, Qt::white);
            q.end();
            int n = 0;
            for (int y = 0; y < 600; ++y)
                for (int x = 0; x < 600; ++x)
                    n += qAlpha(im.pixel(x, y)) > 127;
            return n;
        };
        Trace t1 = traceEllipse(QRectF(-100, -50, 200, 100));
        t1 << traceDepuisPolygone({{0, 0}, {10, 0}, {10, 10}}, false)[0];
        const Trace t2 = decoderTrace(encoderTrace(t1));
        verifier(t2.size() == 2 && t2[0].points.size() == 4 && t2[0].ferme && !t2[1].ferme && t2[1].points.size() == 3 &&
                 t2[0].points[1].sortie == t1[0].points[1].sortie, "plume : tracé rangé en nombres et relu à l'identique");
        QPainterPath el;
        el.addEllipse(QRectF(-80, -60, 160, 120));
        const Trace te = traceDepuisChemin(el);
        verifier(te.size() == 1 && te[0].ferme && te[0].points.size() == 4 &&
                 std::abs(aire(cheminTrace(te)) - aire(el)) < 60, "plume : chemin Qt (ellipse) repris en tracé de Bézier");
        SousTrace sc = traceEllipse(QRectF(-100, -100, 200, 200))[0];
        const double L0 = cheminTrace({sc}).length();
        couperSegment(sc, 1, 0.3);
        const double L1 = cheminTrace({sc}).length();
        double u = 0;
        verifier(sc.points.size() == 5 && std::abs(L1 - L0) < L0 * 0.002 &&
                 segmentProche(sc, sc.points[2].p + QPointF(2, 0), 5, &u) >= 0,
                 "plume : point ajouté sur une courbe sans la changer");
        SousTrace sl = traceDepuisPolygone({{0, 0}, {100, 0}, {100, 100}}, false)[0];
        rendreLisse(sl, 1);
        const bool lisse = !sl.points[1].entree.isNull() && !sl.points[1].sortie.isNull();
        rendreLisse(sl, 1);
        verifier(lisse && sl.points[1].entree.isNull(), "plume : point lisse puis angle vif (Alt + clic)");

        // forme libre animée : un carré qui devient un losange (même nombre de points)
        Composition cf;
        cf.id = "plume";
        cf.largeur = 600;
        cf.hauteur = 600;
        cf.duree = 3;
        cf.fond = QColor(0, 0, 0);
        Calque fl = nouveauCalque(Genre::Forme, cf);
        fl.forme = GenreForme::Trace;
        fl.couleur = Qt::white;
        fl.position.valeur = {300, 300};
        fl.ancrage.valeur = {0, 0};
        fl.chemin.ajouterCle(0, encoderTrace(traceDepuisPolygone({{-100, -100}, {100, -100}, {100, 100}, {-100, 100}}, true)));
        fl.chemin.ajouterCle(2, encoderTrace(traceDepuisPolygone({{0, -150}, {150, 0}, {0, 150}, {-150, 0}}, true)));
        cf.calques = {fl};
        Projet pf;
        pf.compositions = {cf};
        Rendu rf;
        auto blanc = [](const QImage &im, int x, int y) { return qGray(im.pixel(x, y)) > 128; };
        const QImage f0 = rf.image(pf, pf.compositions[0], 0), f2 = rf.image(pf, pf.compositions[0], 2);
        verifier(blanc(f0, 210, 210) && !blanc(f2, 210, 210) && blanc(f2, 300, 160) && !blanc(f0, 300, 160),
                 "plume : forme libre animée (carré vers losange)");
        const QImage f1 = rf.image(pf, pf.compositions[0], 1);
        f1.save(sortie + QStringLiteral("/plume_milieu.png"));
        verifier(blanc(f1, 300, 300) && blanc(f1, 300, 210) && !blanc(f1, 300, 175), "plume : à mi-chemin, forme entre les deux");

        // modificateurs
        const QPainterPath carre = cheminTrace(traceDepuisPolygone({{-100, -100}, {100, -100}, {100, 100}, {-100, 100}}, true));
        ModificateursForme md;
        md.arrondi = 40;
        const int aCarre = aire(carre), aArr = aire(appliquerModificateurs(carre, md));
        md = {};
        md.zigzag = 15;
        md.cretes = 20;
        const QPainterPath zz = appliquerModificateurs(carre, md);
        md = {};
        md.gonfler = 40;
        const int aGon = aire(appliquerModificateurs(carre, md));
        md.gonfler = -40;
        const int aPin = aire(appliquerModificateurs(carre, md));
        md = {};
        md.tourbillon = 90;
        const QPainterPath tb = appliquerModificateurs(carre, md);
        std::printf("      (carré %d px ; arrondi %d ; gonflé %d ; pincé %d ; zigzag %.0f px de tour pour %.0f)\n", aCarre, aArr,
                    aGon, aPin, zz.length(), carre.length());
        verifier(aArr < aCarre && aArr > aCarre * 0.9, "modificateurs : angles arrondis");
        verifier(zz.length() > carre.length() * 1.3, "modificateurs : zigzag (tracé plus long, crêtes)");
        verifier(aPin < aCarre * 0.9 && aGon > aCarre * 1.05, "modificateurs : gonfler / pincer");
        verifier(!tb.contains(QPointF(95, 95)) || tb.boundingRect() != carre.boundingRect(), "modificateurs : tourbillon");
        Trace deux = traceDepuisPolygone({{-100, -100}, {100, -100}, {100, 100}, {-100, 100}}, true);
        deux << traceDepuisPolygone({{0, 0}, {200, 0}, {200, 200}, {0, 200}}, true)[0];
        const QPainterPath dd = cheminTrace(deux);
        auto avecFusion = [&](FusionTraces f) {
            ModificateursForme m;
            m.fusion = f;
            return aire(appliquerModificateurs(dd, m));
        };
        const int u1 = avecFusion(FusionTraces::Union), s1 = avecFusion(FusionTraces::Soustraire),
                  i1 = avecFusion(FusionTraces::Intersection), x1 = avecFusion(FusionTraces::Exclusion);
        std::printf("      (fusion : union %d, soustraire %d, intersection %d, exclusion %d)\n", u1, s1, i1, x1);
        auto pres = [](int a, int b) { return std::abs(a - b) < b * 0.03 + 50; };
        verifier(pres(u1, 70000) && pres(s1, 30000) && pres(i1, 10000) && pres(x1, 60000),
                 "modificateurs : fusion des tracés (union, soustraire, intersection, exclusion)");

        // anciens projets : masque en polygone et forme « Trace » en points, repris en tracés
        QJsonObject ancien = pf.versJson();
        QJsonArray comps = ancien["compositions"].toArray();
        QJsonObject c0 = comps[0].toObject();
        QJsonArray cal = c0["calques"].toArray();
        QJsonObject k0 = cal[0].toObject();
        QJsonObject fo = k0["forme"].toObject();
        fo.remove("chemin");
        fo["trace"] = QJsonArray{QJsonArray{0, 0}, QJsonArray{50, 0}, QJsonArray{50, 50}};
        k0["forme"] = fo;
        k0["masques"] = QJsonArray{QJsonObject{{"nom", "M"}, {"points", QJsonArray{QJsonArray{0, 0}, QJsonArray{80, 0}, QJsonArray{80, 80}}},
                                               {"mode", 0}}};
        cal[0] = k0;
        c0["calques"] = cal;
        comps[0] = c0;
        ancien["compositions"] = comps;
        const Projet pa = Projet::depuisJson(ancien);
        const Calque &ka = pa.compositions[0].calques[0];
        verifier(!ka.masques.isEmpty() && decoderTrace(ka.masques[0].chemin.valeur).value(0).points.size() == 3 &&
                     decoderTrace(ka.chemin.valeur).value(0).points.size() == 3,
                 "plume : anciens masques et formes en points repris en tracés");
        const Projet pr2 = Projet::depuisJson(pf.versJson());
        verifier(pr2.compositions[0].calques[0].chemin.cles.size() == 2, "plume : tracé animé enregistré et relu");
    }

    // ---- objets 3D (glTF)
    {
        // un cube de 6 couleurs (+Z rouge, -Z jaune, +X vert, -X magenta, +Y bleu, -Y cyan), en .gltf et en .glb
        auto cube = [](bool glb) {
            QByteArray bin;
            auto f32 = [&](float x) { bin.append(reinterpret_cast<const char *>(&x), 4); };
            const float faces[6][9] = {{0, 0, 1, 1, 0, 0, 0, 1, 0}, {0, 0, -1, -1, 0, 0, 0, 1, 0}, {1, 0, 0, 0, 0, -1, 0, 1, 0},
                                       {-1, 0, 0, 0, 0, 1, 0, 1, 0}, {0, 1, 0, 1, 0, 0, 0, 0, -1}, {0, -1, 0, 1, 0, 0, 0, 0, 1}};
            for (const auto &fa : faces)
                for (const int c : {0, 1, 2, 3}) {
                    const float su = (c == 1 || c == 2) ? 1.f : -1.f, sv = c >= 2 ? 1.f : -1.f;
                    for (int k = 0; k < 3; ++k)
                        f32(fa[k] + su * fa[3 + k] + sv * fa[6 + k]);
                }
            for (const auto &fa : faces)
                for (int c = 0; c < 4; ++c)
                    for (int k = 0; k < 3; ++k)
                        f32(fa[k]);
            for (int fc = 0; fc < 6; ++fc)
                for (const int i : {0, 1, 2, 0, 2, 3}) {
                    const quint16 x = quint16(fc * 4 + i);
                    bin.append(reinterpret_cast<const char *>(&x), 2);
                }
            const float couleurs[6][3] = {{1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {1, 0, 1}, {0, 0, 1}, {0, 1, 1}};
            QJsonArray vues{QJsonObject{{"buffer", 0}, {"byteOffset", 0}, {"byteLength", 288}},
                            QJsonObject{{"buffer", 0}, {"byteOffset", 288}, {"byteLength", 288}}};
            QJsonArray acc{QJsonObject{{"bufferView", 0}, {"componentType", 5126}, {"count", 24}, {"type", "VEC3"},
                                       {"min", QJsonArray{-1, -1, -1}}, {"max", QJsonArray{1, 1, 1}}},
                           QJsonObject{{"bufferView", 1}, {"componentType", 5126}, {"count", 24}, {"type", "VEC3"}}};
            QJsonArray prims, mats;
            for (int fc = 0; fc < 6; ++fc) {
                vues.append(QJsonObject{{"buffer", 0}, {"byteOffset", 576 + fc * 12}, {"byteLength", 12}});
                acc.append(QJsonObject{{"bufferView", 2 + fc}, {"componentType", 5123}, {"count", 6}, {"type", "SCALAR"}});
                prims.append(QJsonObject{{"attributes", QJsonObject{{"POSITION", 0}, {"NORMAL", 1}}}, {"indices", 2 + fc}, {"material", fc}});
                mats.append(QJsonObject{{"pbrMetallicRoughness", QJsonObject{{"baseColorFactor",
                    QJsonArray{couleurs[fc][0], couleurs[fc][1], couleurs[fc][2], 1}}}}});
            }
            QJsonObject tampon{{"byteLength", bin.size()}};
            if (!glb)
                tampon["uri"] = QString::fromLatin1("data:application/octet-stream;base64," + bin.toBase64());
            const QJsonObject g{{"asset", QJsonObject{{"version", "2.0"}}}, {"scene", 0},
                                {"scenes", QJsonArray{QJsonObject{{"nodes", QJsonArray{0}}}}},
                                {"nodes", QJsonArray{QJsonObject{{"mesh", 0}}}},
                                {"meshes", QJsonArray{QJsonObject{{"primitives", prims}}}}, {"materials", mats},
                                {"buffers", QJsonArray{tampon}}, {"bufferViews", vues}, {"accessors", acc}};
            QByteArray json = QJsonDocument(g).toJson(QJsonDocument::Compact);
            if (!glb)
                return json;
            while (json.size() % 4)
                json.append(' ');
            QByteArray o;
            auto u32 = [&](quint32 x) { o.append(reinterpret_cast<const char *>(&x), 4); };
            o.append("glTF");
            u32(2);
            u32(quint32(12 + 8 + json.size() + 8 + bin.size()));
            u32(quint32(json.size()));
            u32(0x4E4F534A);
            o.append(json);
            u32(quint32(bin.size()));
            u32(0x004E4942);
            o.append(bin);
            return o;
        };
        const QString fg = sortie + QStringLiteral("/cube.gltf"), fb = sortie + QStringLiteral("/cube.glb");
        for (const auto &[f, glb] : {std::pair{fg, false}, std::pair{fb, true}}) {
            QFile x(f);
            x.open(QIODevice::WriteOnly);
            x.write(cube(glb));
        }
        const auto mg = chargerModele(fg), mb = chargerModele(fb);
        verifier(mg->ok() && mb->ok() && mg->triangles == 12 && mb->triangles == 12 && mg->matieres.size() == 6,
                 "objet 3D : cube lu en .gltf et en .glb (12 triangles, 6 matières)");
        QFile cass(sortie + QStringLiteral("/casse.glb"));
        cass.open(QIODevice::WriteOnly);
        cass.write("glTF n'importe quoi");
        cass.close();
        verifier(!chargerModele(cass.fileName())->ok() && !chargerModele(sortie + "/absent.gltf")->ok(),
                 "objet 3D : fichier abîmé ou absent refusé sans planter");

        essaiObjetsEtScenes(sortie);
        essaiMenu3D(sortie);
        essaiObjetsAnimes(sortie);
        essaiRealiste(sortie);
        if (qEnvironmentVariableIsSet("PIXANE_ESSAI_SCENE"))
            return erreurs;

        Composition cm;
        cm.id = "objet";
        cm.largeur = 640;
        cm.hauteur = 360;
        cm.fond = QColor(0, 0, 0);
        Calque ko = nouveauCalque(Genre::Modele, cm);
        ko.fichier = fb;
        cm.calques = {ko};
        Projet pm;
        pm.compositions = {cm};
        Rendu rm;
        auto teinte = [](const QImage &im, int x, int y) { return im.pixelColor(x, y); };
        const QImage face = rm.image(pm, pm.compositions[0], 0);
        face.save(sortie + QStringLiteral("/objet_face.png"));
        const QColor cf = teinte(face, 320, 180);
        verifier(cf.red() > 120 && cf.green() < 40 && cf.blue() < 40 && qGray(face.pixel(10, 10)) < 5,
                 "objet 3D : vu de face, la face rouge (+Z du fichier) regarde la caméra");
        int n = 0;
        for (int y = 0; y < 360; ++y)
            for (int x = 0; x < 640; ++x)
                n += qGray(face.pixel(x, y)) > 10;
        std::printf("      (objet de face : %d pixels, attendu près de %d)\n", n, 216 * 216);
        verifier(n > 216 * 216 * 0.75 && n < 216 * 216 * 1.3, "objet 3D : taille du carré du calque (60 % de la hauteur)");
        pm.compositions[0].calques[0].rotation_y.valeur = {35};
        pm.compositions[0].calques[0].rotation_x.valeur = {-25};
        const QImage biais = rm.image(pm, pm.compositions[0], 0);
        biais.save(sortie + QStringLiteral("/objet_biais.png"));
        int rouges = 0, verts = 0, bleus = 0, magentas = 0;
        for (int y = 0; y < 360; ++y)
            for (int x = 0; x < 640; ++x) {
                const QColor q = biais.pixelColor(x, y);
                rouges += q.red() > 80 && q.green() < 30 && q.blue() < 30;
                verts += q.green() > 80 && q.red() < 30 && q.blue() < 30;
                bleus += q.blue() > 80 && q.red() < 30 && q.green() < 30;
                magentas += q.red() > 80 && q.blue() > 80 && q.green() < 30;
            }
        std::printf("      (tourné : rouge %d, vert %d, bleu %d, magenta %d)\n", rouges, verts, bleus, magentas);
        verifier(rouges > 2000 && (verts > 2000) != (magentas > 2000) && bleus + rouges + verts + magentas > 8000,
                 "objet 3D : tourné, trois faces visibles (devant, un côté, dessus ou dessous)");
        // la caméra de la composition : plus près = plus grand
        Calque cam = nouveauCalque(Genre::Camera, pm.compositions[0]);
        cam.position_z.valeur = {cam.position_z.valeur.value(0) * 0.6};
        pm.compositions[0].calques[0].rotation_y.valeur = {0};
        pm.compositions[0].calques[0].rotation_x.valeur = {0};
        pm.compositions[0].calques.prepend(cam);
        const QImage pres = rm.image(pm, pm.compositions[0], 0);
        int n2 = 0;
        for (int y = 0; y < 360; ++y)
            for (int x = 0; x < 640; ++x)
                n2 += qGray(pres.pixel(x, y)) > 10;
        verifier(n2 > n * 1.6, "objet 3D : vu par la caméra (plus près, plus grand)");
        // lumière de la scène : une lumière ambiante faible assombrit l'objet
        Calque lu = nouveauCalque(Genre::Lumiere, pm.compositions[0]);
        lu.lumiere = GenreLumiere::Ambiante;
        lu.intensite.valeur = {30};
        pm.compositions[0].calques.prepend(lu);
        const QImage sombre = rm.image(pm, pm.compositions[0], 0);
        sombre.save(sortie + QStringLiteral("/objet_lumiere.png"));
        const QColor cs = teinte(sombre, 320, 180);
        std::printf("      (rouge au centre : %d en lumière de studio, %d en ambiante 30 %%)\n", cf.red(), cs.red());
        verifier(cs.red() > 30 && cs.red() < cf.red() * 0.6 && cs.green() < 20, "objet 3D : éclairé par les lumières de la composition");
        const Projet relu = Projet::depuisJson(pm.versJson());
        const Calque &kr = relu.compositions[0].calques[2];
        verifier(kr.genre == Genre::Modele && kr.fichier == fb && kr.trois_d && kr.largeur == 216, "objet 3D : enregistré et relu");
    }

    // ---- relief en volume (calques 3D)
    {
        // contours d'une image : disque plein (1 contour), anneau (2 contours, sens opposés)
        QImage dq(200, 200, QImage::Format_ARGB32_Premultiplied);
        dq.fill(Qt::transparent);
        {
            QPainter q(&dq);
            q.setRenderHint(QPainter::Antialiasing);
            q.setPen(Qt::NoPen);
            q.setBrush(Qt::white);
            q.drawEllipse(QPointF(100, 100), 50, 50);
        }
        QVector<QPolygonF> cs = contoursAlpha(dq);
        double aire = 0;
        if (cs.size() == 1)
            for (int i = 0; i < cs[0].size(); ++i) {
                const QPointF &a = cs[0][i], &b = cs[0][(i + 1) % cs[0].size()];
                aire += (a.x() * b.y() - b.x() * a.y()) / 2;
            }
        std::printf("      (contour du disque : %d contour(s), %d points, aire %.0f pour %.0f)\n", int(cs.size()),
                    cs.isEmpty() ? 0 : int(cs[0].size()), std::abs(aire), M_PI * 2500);
        verifier(cs.size() == 1 && std::abs(std::abs(aire) / (M_PI * 2500) - 1) < 0.02 && cs[0].size() < 120,
                 "relief : contour d'un disque (un seul, bonne aire, simplifié)");
        {
            QPainter q(&dq);
            q.setRenderHint(QPainter::Antialiasing);
            q.setCompositionMode(QPainter::CompositionMode_Clear);
            q.setPen(Qt::NoPen);
            q.setBrush(Qt::white);
            q.drawEllipse(QPointF(100, 100), 25, 25);
        }
        cs = contoursAlpha(dq);
        auto aireDe = [](const QPolygonF &p) {
            double a = 0;
            for (int i = 0; i < p.size(); ++i)
                a += (p[i].x() * p[(i + 1) % p.size()].y() - p[(i + 1) % p.size()].x() * p[i].y()) / 2;
            return a;
        };
        verifier(cs.size() == 2 && aireDe(cs[0]) * aireDe(cs[1]) < 0, "relief : anneau = deux contours en sens opposés (trou)");

        // texte 3D tourné : avec du relief, les côtés apparaissent (plus de pixels couverts), de la couleur choisie
        Composition cr;
        cr.id = "relief";
        cr.largeur = 640;
        cr.hauteur = 360;
        cr.fond = QColor(0, 0, 0);
        Calque tx = nouveauCalque(Genre::Texte, cr);
        tx.texte = QStringLiteral("PIX 3D");
        tx.taille_texte.valeur = {150};
        tx.couleur = QColor(250, 200, 40);
        tx.trois_d = true;
        tx.rotation_y.valeur = {38};
        tx.rotation_x.valeur = {-18};
        cr.calques = {tx};
        Projet prr;
        prr.compositions = {cr};
        Rendu rr;
        auto couverts = [](const QImage &im) {
            int n = 0;
            for (int y = 0; y < im.height(); ++y)
                for (int x = 0; x < im.width(); ++x)
                    n += qGray(im.pixel(x, y)) > 20;
            return n;
        };
        const QImage plat = rr.image(prr, prr.compositions[0], 0);
        prr.compositions[0].calques[0].relief.valeur = {70};
        const QImage vol = rr.image(prr, prr.compositions[0], 0);
        vol.save(sortie + QStringLiteral("/relief_texte.png"));
        const int np = couverts(plat), nv = couverts(vol);
        std::printf("      (relief : %d pixels à plat, %d en volume)\n", np, nv);
        verifier(nv > np * 1.25, "relief : les côtés du texte apparaissent quand il est tourné");
        // la face avant reste devant : le centre d'une lettre garde la couleur du texte
        prr.compositions[0].calques[0].couleur_relief = QColor(0, 200, 255);
        const QImage bleu = rr.image(prr, prr.compositions[0], 0);
        bleu.save(sortie + QStringLiteral("/relief_couleur.png"));
        int nb = 0, nj = 0;
        for (int y = 0; y < bleu.height(); ++y)
            for (int x = 0; x < bleu.width(); ++x) {
                const QColor q = bleu.pixelColor(x, y);
                nb += q.blue() > 2 * q.red() + 20 && q.blue() > 60;
                nj += q.red() > 200 && q.green() > 150 && q.blue() < 90;
            }
        std::printf("      (couleur choisie : %d pixels bleus de côté, %d jaunes de face)\n", nb, nj);
        verifier(nb > 2000 && nj > np * 0.8, "relief : côtés de la couleur choisie, face avant intacte");
        // vu de dos : le calque reste visible (dos et côtés), sans planter
        prr.compositions[0].calques[0].rotation_y.valeur = {180 + 30};
        const QImage dos = rr.image(prr, prr.compositions[0], 0);
        dos.save(sortie + QStringLiteral("/relief_dos.png"));
        verifier(couverts(dos) > np * 0.8, "relief : vu de dos, dos et côtés dessinés");
        // avec une lumière : un côté tourné vers elle est plus clair qu'à l'opposé
        prr.compositions[0].calques[0].rotation_y.valeur = {38};
        prr.compositions[0].calques[0].couleur_relief = QColor(200, 200, 200);
        Calque lu = nouveauCalque(Genre::Lumiere, cr);
        lu.lumiere = GenreLumiere::Parallele;
        lu.ombres = false;
        lu.position.valeur = {-2000, 180};
        lu.position_z.valeur = {0};
        lu.cible.valeur = {320, 180, 0};
        prr.compositions[0].calques.prepend(lu);
        const QImage eclaire = rr.image(prr, prr.compositions[0], 0);
        eclaire.save(sortie + QStringLiteral("/relief_lumiere.png"));
        verifier(couverts(eclaire) > np, "relief : éclairé par les lumières de la composition");
        // enregistré et relu
        const Projet relu = Projet::depuisJson(prr.versJson());
        const Calque &k1 = relu.compositions[0].calques[1];
        verifier(k1.relief.valeur.value(0) == 70 && k1.couleur_relief == QColor(200, 200, 200), "relief : enregistré et relu");
    }

    // ---- suivi de caméra 3D : vidéo fabriquée par Motion (scène 3D texturée, caméra qui bouge), caméra retrouvée
    {
        // angles : R = Rz Ry Rx comme un calque 3D
        {
            QMatrix4x4 m;
            m.rotate(25, 0, 0, 1);
            m.rotate(-40, 0, 1, 0);
            m.rotate(70, 1, 0, 0);
            std::array<double, 9> R;
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j)
                    R[size_t(i) * 3 + j] = m(i, j);
            double ax, ay, az;
            anglesDepuis(R, &ax, &ay, &az);
            verifier(std::abs(ax - 70) < 1e-3 && std::abs(ay + 40) < 1e-3 && std::abs(az - 25) < 1e-3, "suivi de caméra : angles d'une rotation (Z, Y, X)");
        }
        // texture pleine de détails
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
        const QString ftex = sortie + QStringLiteral("/camera_texture.png");
        tex.save(ftex);
        Composition cs;
        cs.id = "scene";
        cs.largeur = 960;
        cs.hauteur = 540;
        cs.ips = 25;
        cs.duree = 2.4;
        cs.fond = QColor(70, 80, 95);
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
        Projet pc;
        pc.compositions = {cs};
        Rendu rc;
        QElapsedTimer chrono;
        chrono.start();
        const CameraSuivie res = suivreCamera([&](double t) { return rc.image(pc, pc.compositions[0], t); }, 0, 2.36, 1.0 / 25);
        std::printf("      (suivi de caméra : %.1f s, %d pistes, %d points 3D, focale %.0f (vraie 1100), écart %.2f px, %s%s)\n",
                    chrono.elapsed() / 1000.0, res.pistes, int(res.points.size()), res.focale, res.erreur,
                    res.rotationSeule ? "rotation seule" : "complet", res.probleme.isEmpty() ? "" : qPrintable(QStringLiteral(" ; ") + res.probleme));
        verifier(res.probleme.isEmpty() && !res.rotationSeule && res.erreur < 0.6 && std::abs(res.focale / 1100 - 1) < 0.03,
                 "suivi de caméra : caméra retrouvée (petit écart, bonne focale)");
        // mouvement relatif comparé au vrai (rotation et direction du déplacement depuis la première image)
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
        double pireAngle = 0, pireDir = 0;
        if (res.poses.size() > 10) {
            QMatrix4x4 R0, Rn;
            QVector3D C0, Cn;
            vraie(0, &R0, &C0);
            vraie(res.temps.last(), &Rn, &Cn);
            const QMatrix4x4 R0i = R0.inverted();
            const double longVraie = (R0i.mapVector(Cn - C0)).length();
            auto mat = [](const std::array<double, 9> &a) {
                QMatrix4x4 m;
                for (int i = 0; i < 3; ++i)
                    for (int j = 0; j < 3; ++j)
                        m(i, j) = float(a[size_t(i) * 3 + j]);
                return m;
            };
            const QMatrix4x4 S0i = mat(res.poses[0].R).inverted();
            const QVector3D D0(float(res.poses[0].C[0]), float(res.poses[0].C[1]), float(res.poses[0].C[2]));
            const QVector3D Dn(float(res.poses.last().C[0]), float(res.poses.last().C[1]), float(res.poses.last().C[2]));
            const double longSuivie = S0i.mapVector(Dn - D0).length();
            for (int i = 1; i < res.poses.size(); ++i) {
                QMatrix4x4 Ri;
                QVector3D Ci;
                vraie(res.temps[i], &Ri, &Ci);
                const QMatrix4x4 a = R0i * Ri, b = S0i * mat(res.poses[i].R);
                const QMatrix4x4 d = a.transposed() * b;
                const double tr = (d(0, 0) + d(1, 1) + d(2, 2) - 1) / 2;
                pireAngle = std::max(pireAngle, std::acos(std::clamp(tr, -1.0, 1.0)) * 180 / M_PI);
                const QVector3D v1 = R0i.mapVector(Ci - C0) / float(longVraie);
                const QVector3D Di(float(res.poses[i].C[0]), float(res.poses[i].C[1]), float(res.poses[i].C[2]));
                const QVector3D v2 = S0i.mapVector(Di - D0) / float(longSuivie);
                pireDir = std::max(pireDir, double((v1 - v2).length()));
            }
        }
        std::printf("      (suivi de caméra : écart de rotation au pire %.2f°, de trajet %.3f)\n", pireAngle, pireDir);
        verifier(pireAngle < 0.4 && pireDir < 0.02, "suivi de caméra : rotation et trajet comme la vraie caméra");
        // appliqué : caméra animée, nuls sur des points, sol ; un nul reste collé à son point dans l'image
        Composition cv;
        cv.id = "video";
        cv.largeur = 960;
        cv.hauteur = 540;
        cv.ips = 25;
        cv.duree = 2.4;
        Calque vid = nouveauCalque(Genre::Video, cv);
        vid.largeur = 960;
        vid.hauteur = 540;
        vid.ancrage.valeur = {480, 270};
        cv.calques = {vid};
        const QString idCam = appliquerCamera(cv, vid.id, res, 6);
        int nuls = 0, sols = 0;
        for (const Calque &k : cv.calques) {
            nuls += k.genre == Genre::Nul && k.nom.startsWith(QStringLiteral("Point"));
            sols += k.genre == Genre::Nul && k.nom.startsWith(QStringLiteral("Sol"));
        }
        verifier(!idCam.isEmpty() && cv.calque(idCam) && cv.calque(idCam)->position.cles.size() == res.poses.size() && nuls == 6 && sols == 1,
                 "suivi de caméra : caméra animée, 6 points et le sol créés");
        // chaque nul, projeté par la caméra Motion, suit le même point de la scène que dans la vidéo : on compare au
        // point projeté par la pose retrouvée (pixels de la vidéo = de la composition ici)
        double pire = 0;
        for (const Calque &k : cv.calques) {
            if (k.genre != Genre::Nul || !k.nom.startsWith(QStringLiteral("Point")))
                continue;
            const QVector3D pm = positionMonde(cv, k, 0);
            QPointF e0, e1;
            const int dern = int(res.poses.size()) - 2;          // (à 2,4 s pile, la caméra n'est plus active)
            if (dern < 1 || !projeter3D(cv, pm, 0, &e0) || !projeter3D(cv, pm, res.temps[dern], &e1))
                continue;
            // le même point, avec les poses retrouvées : le nul a été mis à l'échelle ; on retrouve son point par
            // l'image 0 (même rayon), puis on compare l'image de la fin
            QPointF r0, r1;
            double meilleur = 1e9;
            for (const PointScene &ps : res.points) {
                QPointF a;
                if (!projeterPose(res.poses.first(), res.focale, res.taille, ps.p, &a))
                    continue;
                const double d = std::hypot(a.x() - e0.x(), a.y() - e0.y());
                QPointF b;
                if (d < meilleur && projeterPose(res.poses[dern], res.focale, res.taille, ps.p, &b)) {
                    meilleur = d;
                    r0 = a;
                    r1 = b;
                }
            }
            if (meilleur < 0.5)
                pire = std::max(pire, std::hypot(r1.x() - e1.x(), r1.y() - e1.y()));
        }
        std::printf("      (suivi de caméra : nul et point de la scène à la fin, écart %.3f px)\n", pire);
        verifier(pire < 0.5, "suivi de caméra : la caméra Motion voit les points comme la vidéo");
        // image d'essai : la scène et les points 3D projetés à la fin
        QImage fin = rc.image(pc, pc.compositions[0], 2.4).convertToFormat(QImage::Format_RGB32);
        {
            QPainter q(&fin);
            q.setRenderHint(QPainter::Antialiasing);
            q.setPen(QPen(QColor(255, 60, 200), 2));
            for (const PointScene &ps : res.points) {
                QPointF a;
                if (projeterPose(res.poses.last(), res.focale, res.taille, ps.p, &a))
                    q.drawEllipse(a, 3, 3);
            }
        }
        fin.save(sortie + QStringLiteral("/camera_points.png"));
    }

    // ---- rendu en ligne de commande
    {
        verifier(formatDepuisExtension(QStringLiteral("a.mp4")) == QLatin1String("mp4_h264") &&
                     formatDepuisExtension(QStringLiteral("a.png")) == QLatin1String("seq_png") &&
                     formatDepuisExtension(QStringLiteral("a.exr")) == QLatin1String("seq_exr_half") &&
                     formatDepuisExtension(QStringLiteral("a.mov")).startsWith(QLatin1String("mov_")) &&
                     formatDepuisExtension(QStringLiteral("a.xyz")).isEmpty(),
                 "ligne de commande : format d'après l'extension");
        OptionsRendu o = lireOptions({QStringLiteral("p.pixmot"), QStringLiteral("-o"), QStringLiteral("x.mov"), QStringLiteral("--format"),
                                      QStringLiteral("mov_prores_4444"), QStringLiteral("--debut"), QStringLiteral("1,5"),
                                      QStringLiteral("--valeur"), QStringLiteral("Nom=Zoé = la reine"), QStringLiteral("--sans-son")});
        verifier(o.erreur.isEmpty() && o.projet == QLatin1String("p.pixmot") && o.sortie == QLatin1String("x.mov") && o.debut == 1.5 &&
                     !o.son && o.valeurs.size() == 1 && o.valeurs[0].second == QStringLiteral("Zoé = la reine"),
                 "ligne de commande : lecture des options");
        verifier(!lireOptions({QStringLiteral("p.pixmot"), QStringLiteral("-o"), QStringLiteral("x.mp4"), QStringLiteral("--truc")}).erreur.isEmpty() &&
                     !lireOptions({QStringLiteral("p.pixmot")}).erreur.isEmpty() &&
                     !lireOptions({QStringLiteral("p.pixmot"), QStringLiteral("-o"), QStringLiteral("x.mp4"), QStringLiteral("--fin")}).erreur.isEmpty(),
                 "ligne de commande : erreurs (option inconnue, sortie manquante, valeur manquante)");
        Composition parent;
        parent.largeur = 1280;
        parent.hauteur = 720;
        Projet pc;
        Composition m = creerModele(0, parent);
        m.nom = QStringLiteral("Bandeau");
        m.publiees.append({QStringLiteral("Place"), m.calques[0].id, QStringLiteral("position")});
        pc.compositions = {m};
        pc.active = m.id;
        QString e;
        o = lireOptions({QStringLiteral("p.pixmot"), QStringLiteral("-o"), QStringLiteral("sortie"), QStringLiteral("-f"), QStringLiteral("webm_vp9"),
                         QStringLiteral("-c"), QStringLiteral("bandeau"), QStringLiteral("--valeur"), QStringLiteral("Nom=Léa"),
                         QStringLiteral("--valeur"), QStringLiteral("Place=960,540")});
        auto rs = preparerRendus(o, pc, &e);
        verifier(rs.size() == 1 && rs[0].fichier.endsWith(QLatin1String("sortie.webm")) && rs[0].reglages[QStringLiteral("Nom")].toString() == QStringLiteral("Léa") &&
                     rs[0].reglages[QStringLiteral("Place")].toArray().size() == 2 && rs[0].reglages[QStringLiteral("Place")].toArray()[1].toDouble() == 540,
                 qPrintable(QStringLiteral("ligne de commande : un rendu, valeurs publiées (texte, nombres) %1").arg(e)));
        o.valeurs = {{QStringLiteral("Inconnu"), QStringLiteral("x")}};
        verifier(preparerRendus(o, pc, &e).isEmpty() && e.contains(QLatin1String("Nom")), "ligne de commande : valeur publiée inconnue refusée");
        const QString csv = QDir(sortie).filePath(QStringLiteral("liste.csv"));
        QFile fc(csv);
        fc.open(QIODevice::WriteOnly);
        fc.write("Nom;Fonction;fichier\nAlice;Chef;alice\nBob;Monteur;\n");
        fc.close();
        o = lireOptions({QStringLiteral("p.pixmot"), QStringLiteral("-o"), QStringLiteral("d/serie.png"), QStringLiteral("--tableau"), csv});
        rs = preparerRendus(o, pc, &e);
        verifier(rs.size() == 2 && rs[0].fichier.endsWith(QLatin1String("d/alice_00000.png")) && rs[1].fichier.endsWith(QLatin1String("d/serie_002_00000.png")) &&
                     rs[1].reglages[QStringLiteral("Fonction")].toString() == QLatin1String("Monteur"),
                 qPrintable(QStringLiteral("ligne de commande : tableau (un rendu par ligne, noms des fichiers) %1").arg(e)));
    }

    // ---- modèles prêts à l'emploi
    {
        Composition parent;
        parent.largeur = 1280;
        parent.hauteur = 720;
        const QString dos = qEnvironmentVariable("PIXANE_ESSAI_MODELES");
        Rendu rm;
        bool tous = true;
        for (int n = 0; n < modeles().size(); ++n) {
            Projet pm;
            Composition c = creerModele(n, parent);
            c.fond = QColor(40, 44, 56);
            pm.compositions = {c};
            pm.active = c.id;
            auto couvert = [&](double t) {           // part de l'image recouverte (autre que le fond)
                const QImage im = rm.image(pm, c, t, 0.25);
                int n = 0;
                for (int y = 0; y < im.height(); ++y)
                    for (int x = 0; x < im.width(); ++x)
                        n += im.pixel(x, y) != QColor(40, 44, 56).rgb();
                return double(n) / (im.width() * im.height());
            };
            const double debut = couvert(0);
            const double milieu = couvert(c.duree / 2), fin = couvert(c.duree - 0.02);
            const bool transition = QString::fromLatin1(modeles()[n].famille) == QLatin1String("Transitions");
            const bool ok = !c.publiees.isEmpty() && milieu > (transition ? 0.95 : 0.004) && debut < 0.05 && fin < 0.05;
            std::printf("      (modèle %d : début %.3f, milieu %.3f, fin %.3f)\n", n, debut, milieu, fin);
            tous = tous && ok;
            if (!dos.isEmpty())
                for (double t : {0.4, 1.0, c.duree / 2, c.duree - 0.5})
                    rm.image(pm, c, t, 0.5).save(QDir(dos).filePath(QStringLiteral("modele%1_%2.png").arg(n).arg(t, 0, 'f', 2)));
        }
        verifier(tous, "modèles : chacun apparaît, se voit au milieu (transitions : tout l'écran), disparaît à la fin");
    }

    // ---- étalonnage
    {
        auto unPixel = [](QColor c) {
            QImage i(1, 1, QImage::Format_ARGB32_Premultiplied);
            i.setPixel(0, 0, c.rgba());
            return i;
        };
        auto lu = [](const QImage &i) { return QColor::fromRgba(qUnpremultiply(i.pixel(0, 0))); };
        auto proche = [](QColor a, QColor b, int tol) {
            return std::abs(a.red() - b.red()) <= tol && std::abs(a.green() - b.green()) <= tol && std::abs(a.blue() - b.blue()) <= tol;
        };
        // balance des blancs : la couleur choisie devient grise
        Effet bb = nouvelEffet("balance_blancs");
        bb.param("neutre")->valeur = {200, 170, 120};
        QImage i1 = unPixel(QColor(200, 170, 120));
        appliquerEffet(i1, bb, 0, 1);
        const QColor g1 = lu(i1);
        verifier(std::abs(g1.red() - g1.green()) <= 2 && std::abs(g1.green() - g1.blue()) <= 2, "étalonnage : balance des blancs");
        // roues : sans réglage, rien ne change ; ombres teintées en bleu : un gris sombre bleuit, le blanc reste blanc
        Effet ro = nouvelEffet("roues");
        QImage i2 = unPixel(QColor(60, 60, 60)), i3 = unPixel(QColor(255, 255, 255));
        appliquerEffet(i2, ro, 0, 1);
        const bool neutre = proche(lu(i2), QColor(60, 60, 60), 1);
        ro.param("ombres_force")->valeur = {100};
        i2 = unPixel(QColor(60, 60, 60));
        appliquerEffet(i2, ro, 0, 1);
        appliquerEffet(i3, ro, 0, 1);
        verifier(neutre && lu(i2).blue() > lu(i2).red() + 8 && proche(lu(i3), Qt::white, 1), "étalonnage : roues de couleur (ombres)");
        // teinte / saturation sur les rouges seulement : le rouge change, le bleu non
        Effet ts = nouvelEffet("teinte_saturation");
        ts.param("gamme")->valeur = {1};
        ts.param("teinte")->valeur = {120};
        QImage rouge = unPixel(QColor(220, 30, 30)), bleu = unPixel(QColor(30, 30, 220));
        appliquerEffet(rouge, ts, 0, 1);
        appliquerEffet(bleu, ts, 0, 1);
        verifier(lu(rouge).green() > 150 && lu(rouge).red() < 80 && proche(lu(bleu), QColor(30, 30, 220), 1),
                 "étalonnage : teinte d'une seule gamme de couleurs");
        // LUT .cube : identité 2 × 2 × 2 puis inversion ; 1D
        const QString dos = QDir::temp().filePath(QStringLiteral("pixane-essai-lut"));
        QDir().mkpath(dos);
        auto ecrire = [&](const QString &nom, const QString &txt) {
            QFile f(QDir(dos).filePath(nom));
            f.open(QIODevice::WriteOnly);
            f.write(txt.toUtf8());
            return f.fileName();
        };
        QString inv = QStringLiteral("TITLE \"inverse\"\nLUT_3D_SIZE 2\n");
        for (int b = 0; b < 2; ++b)
            for (int g = 0; g < 2; ++g)
                for (int r = 0; r < 2; ++r)
                    inv += QStringLiteral("%1 %2 %3\n").arg(1 - r).arg(1 - g).arg(1 - b);
        Effet lut = nouvelEffet("lut");
        lut.fichier = ecrire(QStringLiteral("inverse.cube"), inv);
        QImage i4 = unPixel(QColor(255, 64, 0));
        appliquerEffet(i4, lut, 0, 1);
        lut.fichier = ecrire(QStringLiteral("assombrir.cube"), QStringLiteral("LUT_1D_SIZE 3\n0 0 0\n0.25 0.25 0.25\n0.5 0.5 0.5\n"));
        QImage i5 = unPixel(QColor(255, 255, 255));
        appliquerEffet(i5, lut, 0, 1);
        lut.fichier = ecrire(QStringLiteral("abime.cube"), QStringLiteral("LUT_3D_SIZE 3\n0 0 0\n"));
        QImage i6 = unPixel(QColor(10, 20, 30));
        appliquerEffet(i6, lut, 0, 1);
        verifier(proche(lu(i4), QColor(0, 191, 255), 1) && proche(lu(i5), QColor(128, 128, 128), 1) &&
                     !lireLut(lut.fichier).valide() && proche(lu(i6), QColor(10, 20, 30), 0),
                 "étalonnage : LUT .cube 3D et 1D, fichier abîmé sans effet");
        // gardé dans le projet
        Projet pl;
        Composition cl;
        Calque kl = nouveauCalque(Genre::Couleur, cl);
        kl.effets = {lut};
        cl.calques = {kl};
        pl.compositions = {cl};
        verifier(Projet::depuisJson(pl.versJson()).compositions[0].calques[0].effets[0].fichier == lut.fichier,
                 "étalonnage : fichier de la LUT gardé dans le projet");
        // colorama : le noir prend la couleur des ombres, le décalage fait tourner
        Effet co = nouvelEffet("colorama");
        QImage i7 = unPixel(Qt::black);
        appliquerEffet(i7, co, 0, 1);
        co.param("decalage")->valeur = {100.0 / 3};
        QImage i8 = unPixel(Qt::black);
        appliquerEffet(i8, co, 0, 1);
        verifier(proche(lu(i7), QColor(30, 10, 90), 1) && proche(lu(i8), QColor(230, 60, 120), 2), "étalonnage : Colorama");
        // niveaux sur le canal rouge seulement
        Effet ni = nouvelEffet("niveaux");
        ni.param("blanc_sortie")->valeur = {128};
        ni.param("canal")->valeur = {1};
        QImage i9 = unPixel(QColor(255, 255, 255));
        appliquerEffet(i9, ni, 0, 1);
        verifier(proche(lu(i9), QColor(128, 255, 255), 1), "étalonnage : niveaux d'un seul canal");
    }

    {   // texte : nombre animé ; forme : contour en tirets ; les deux relus du fichier
        Projet pn;
        Composition cn;
        cn.largeur = cn.hauteur = 400;
        cn.duree = 20;
        Calque tx = nouveauCalque(Genre::Texte, cn);
        tx.texte = "Plus que # jours";
        tx.nombre_actif = true;
        tx.nombre.ajouterCle(0, {10});
        tx.nombre.ajouterCle(10, {0});
        const QString proche = tx.texteA(2.6);
        tx.nombre_arrondi = 1;
        const QString haut = tx.texteA(2.6), juste = tx.texteA(3);
        tx.nombre_arrondi = 2;
        tx.nombre_chiffres = 2;
        const QString bas = tx.texteA(2.6);
        tx.texte = "5";
        tx.nombre.cles.clear();
        tx.nombre.valeur = {3725.5};
        tx.nombre_format = 2;
        const QString heures = tx.texteA(0);
        tx.nombre_format = 1;
        tx.nombre.valeur = {65};
        const QString minutes = tx.texteA(0);
        tx.nombre_format = 0;
        tx.nombre_arrondi = 0;
        tx.nombre_decimales = 2;
        tx.nombre.valeur = {-3.14159};
        const QString decimal = tx.texteA(0);
        verifier(proche == "Plus que 7 jours" && haut == "Plus que 8 jours" && juste == "Plus que 7 jours" && bas == "Plus que 07 jours",
                 "nombre animé : # remplacé, arrondis, chiffres au moins");
        verifier(heures == "01:02:05" && minutes == "01:05" && decimal == "-03,14", "nombre animé : heures, minutes, décimales");
        Calque fo = nouveauCalque(Genre::Forme, cn);
        fo.forme = GenreForme::Ellipse;
        fo.taille_forme.valeur = {300, 300};
        fo.remplir = false;
        fo.contourner = true;
        fo.epaisseur.valeur = {20};
        fo.tirets.valeur = {30};
        fo.tirets_ecart.valeur = {30};
        cn.calques = {fo};
        pn.compositions = {cn};
        pn.active = cn.id;
        Rendu rn;
        auto morceaux = [&](const QImage &im) {     // passages plein / vide en faisant le tour du rond
            int n = 0;
            bool avant = false;
            for (int i = 0; i <= 3600; ++i) {
                const double a = (i + 50) * M_PI / 1800;
                const bool plein = qAlpha(im.pixel(int(200 + 150 * std::cos(a)), int(200 + 150 * std::sin(a)))) > 127 &&
                                   qGray(im.pixel(int(200 + 150 * std::cos(a)), int(200 + 150 * std::sin(a)))) > 60;
                n += i && plein != avant;
                avant = plein;
            }
            return n / 2;
        };
        const QImage tir = rn.image(pn, pn.compositions[0], 0, 1);
        pn.compositions[0].calques[0].tirets_ronds = true;
        const QImage pts = rn.image(pn, pn.compositions[0], 0, 1);
        std::printf("      (%d tirets, %d points)\n", morceaux(tir), morceaux(pts));
        verifier(morceaux(tir) == 16 && morceaux(pts) == 16, "contour en tirets : 16 tirets entiers autour du rond");
        pn.compositions[0].calques << tx;
        const Projet rl = Projet::depuisJson(pn.versJson());
        verifier(QJsonDocument(rl.versJson()).toJson() == QJsonDocument(pn.versJson()).toJson() && rl.compositions[0].calques[1].texteA(0) == decimal &&
                     rl.compositions[0].calques[0].tirets_ronds, "nombre animé et tirets : relus du fichier");
    }
    {   // incrustation : les points isolés partent, le sujet et ce qui le touche restent
        QImage im(200, 100, QImage::Format_ARGB32_Premultiplied);
        im.fill(QColor(0, 177, 64));
        for (int y = 30; y < 70; ++y)
            for (int x = 80; x < 120; ++x)
                im.setPixelColor(x, y, QColor(200, 60, 60));
        for (int x = 120; x < 126; ++x)
            im.setPixelColor(x, 50, QColor(200, 60, 60));          // un fil qui touche le sujet
        for (int k = 0; k < 4; ++k)
            im.setPixelColor(20 + k % 2, 20 + k / 2, QColor(200, 60, 60));   // une tache de 2 x 2
        auto essai = [&](double taille) {
            QImage r = im.copy();
            Effet e = nouvelEffet("incrustation");
            e.param("adoucir")->valeur = {0};
            e.param("isoles")->valeur = {taille};
            appliquerEffet(r, e, 0, 1);
            return r;
        };
        const QImage avant = essai(0), apres = essai(4);
        verifier(qAlpha(avant.pixel(20, 20)) > 250 && qAlpha(apres.pixel(20, 20)) == 0 && qAlpha(apres.pixel(100, 50)) > 250 &&
                     qAlpha(apres.pixel(125, 50)) > 250, "incrustation : points isolés enlevés, le sujet reste entier");
    }
    // ---- incrustation (fond vert)
    {
        // fond vert éclairé inégalement et bruité ; sujet rouge, bord avec débordement vert, mèche à moitié transparente
        QImage im(200, 100, QImage::Format_ARGB32_Premultiplied);
        quint32 g = 7;
        for (int y = 0; y < 100; ++y)
            for (int x = 0; x < 200; ++x) {
                g = g * 1664525u + 1013904223u;
                const int bruit = int((g >> 24) % 13) - 6;
                const double ecl = 0.8 + 0.4 * x / 200.0;          // plus sombre à gauche
                QColor c(std::clamp(int(10 * ecl) + bruit, 0, 255), std::clamp(int(180 * ecl) + bruit, 0, 255),
                         std::clamp(int(70 * ecl) + bruit, 0, 255));
                if (x >= 60 && x < 140 && y >= 20 && y < 80)
                    c = QColor(200, 60, 50);                          // sujet
                if ((x == 140 || x == 141) && y >= 20 && y < 80)
                    c = QColor(150, 150, 60);                         // bord taché de vert
                if (x >= 150 && x < 155)
                    c = QColor(35, 115, 55);                          // mèche de cheveux bruns, à moitié sur le vert
                im.setPixel(x, y, c.rgba());
            }
        Effet e = nouvelEffet("incrustation");
        QImage r = im;
        incruster(r, e, 0, 1);
        auto A = [&](int x, int y) { return qAlpha(r.pixel(x, y)); };
        const QColor bord = QColor::fromRgba(qUnpremultiply(r.pixel(140, 50)));
        std::printf("      (fond %d / %d, sujet %d, bord %d (vert %d rouge %d), mèche %d)\n", A(10, 10), A(195, 90), A(100, 50),
                    A(140, 50), bord.green(), bord.red(), A(152, 50));
        verifier(A(10, 10) < 8 && A(195, 90) < 8 && A(100, 50) > 250, "incrustation : fond enlevé, sujet gardé (éclairage inégal, bruit)");
        verifier(A(140, 50) > 200 && bord.green() < bord.red(), "incrustation : débordement vert enlevé du bord");
        verifier(A(152, 50) > 40 && A(152, 50) < 230, "incrustation : mèche à moitié transparente");
        QImage cache = im;
        Propriete *vue = e.param("vue");
        vue->valeur = {1};
        incruster(cache, e, 0, 1);
        verifier(qGray(cache.pixel(10, 10)) < 8 && qGray(cache.pixel(100, 50)) > 250 && qAlpha(cache.pixel(10, 10)) == 255,
                 "incrustation : vue du cache en noir et blanc");
        vue->valeur = {0};
        e.param("resserrer")->valeur = {3};
        e.param("adoucir")->valeur = {0};
        QImage serre = im;
        incruster(serre, e, 0, 1);
        verifier(qAlpha(serre.pixel(61, 50)) < 10 && qAlpha(serre.pixel(64, 50)) > 250, "incrustation : bords resserrés");
        e.param("cle")->valeur = {20, 60, 220};                        // fond bleu : le vert n'est plus enlevé
        QImage bleu = im;
        incruster(bleu, e, 0, 1);
        verifier(qAlpha(bleu.pixel(10, 10)) > 250, "incrustation : couleur du fond réglable (bleu)");
    }

    // ---- page web interactive
    {
        const QJsonObject l{{"fr", 30}, {"ip", 0}, {"op", 90}, {"w", 400}, {"h", 200}, {"nm", "Essai <b>"},
                            {"layers", QJsonArray{QJsonObject{{"nm", "</script><script>alert(1)</script>"}}}}};
        ReglagePage rp;
        rp.declencheur = Declencheur::Clic;
        rp.etapes = {2, 1, 5, 0};                     // triés ; 5 s (hors de l'animation) et 0 enlevés
        const QString p = pageInteractive(l, rp, QStringLiteral("var lottie = {};"));
        verifier(p.count(QStringLiteral("</script>")) == 2 && p.contains(QStringLiteral("\"etapes\":[30,60]")) &&
                     p.contains(QStringLiteral("role=\"button\"")) && p.contains(QStringLiteral("Essai &lt;b&gt;")) &&
                     p.contains(QStringLiteral("Copyright (c) 2015 Bodymovin")) && p.contains(QStringLiteral("max-width: 400px")),
                 "page web : réglages, étapes, échappement, avis de licence");
        Projet pf;
        Composition cf;
        cf.fond = Qt::black;
        cf.calques = {nouveauCalque(Genre::Forme, cf)};
        pf.compositions = {cf};
        verifier(versLottie(pf, pf.compositions[0])["layers"].toArray().size() == 2 &&
                     versLottie(pf, pf.compositions[0], nullptr, false)["layers"].toArray().size() == 1,
                 "page web : fond transparent (sans le calque du fond)");
    }

    // pages d'essai pour un vrai navigateur (PIXANE_ESSAI_PAGE=<dossier>) : chaque page simule les gestes et écrit
    // les images atteintes dans <pre id="essai">
    if (const QString dos = qEnvironmentVariable("PIXANE_ESSAI_PAGE"); !dos.isEmpty()) {
        Projet pw;
        Composition c;
        c.largeur = 400;
        c.hauteur = 200;
        c.ips = 30;
        c.duree = 3;
        Calque k = nouveauCalque(Genre::Forme, c);
        k.position.ajouterCle(0, {50, 100});
        k.position.ajouterCle(3, {350, 100});
        c.calques = {k};
        pw.compositions = {c};
        pw.active = c.id;
        QFile js(QCoreApplication::applicationDirPath() + QStringLiteral("/../ressources/web/lottie.min.js"));
        js.open(QIODevice::ReadOnly);
        const QString lecteur = QString::fromUtf8(js.readAll());
        const QString outils = QStringLiteral(
            // navigateur sans fenêtre : pas de cadence d'images, remplacée par une minuterie (essai seulement)
            "window.requestAnimationFrame = function (f) { return setTimeout(function () { f(performance.now()); }, 16); };\n"
            "var A = window.pixaneAnimation, E = document.getElementById('pixane-anim'), N = [];\n"
            "function note(x) { N.push(x + '=' + Math.round(A.currentFrame + A.firstFrame)); }\n"
            "function fin() { var p = document.createElement('pre'); p.id = 'essai'; p.textContent = N.join(' '); document.body.appendChild(p); }\n"
            "function ev(n, o) { E.dispatchEvent(new MouseEvent(n, Object.assign({bubbles: true}, o || {}))); }\n"
            "function suite(l) { if (!l.length) return fin(); var x = l.shift(); x[0](); setTimeout(function () { suite(l); }, x[1]); }\n"
            "A.addEventListener('DOMLoaded', function () { setTimeout(function () { suite(ESSAI); }, 300); });\n");
        struct Cas { const char *nom; Declencheur d; QVector<double> etapes; const char *suite; };
        const Cas cas[] = {
            {"chargement", Declencheur::Chargement, {}, "[[function(){note('a')},4000],[function(){note('b')},0]]"},
            {"clic", Declencheur::Clic, {1, 2},
             "[[function(){note('a');ev('click')},2000],[function(){note('b');ev('click')},2000],[function(){note('c');ev('click')},2000],"
             "[function(){note('d');ev('click')},500],[function(){note('e')},0]]"},
            {"allerretour", Declencheur::Clic, {},
             "[[function(){ev('click')},4000],[function(){note('a');ev('click')},4000],[function(){note('b')},0]]"},
            {"survol", Declencheur::Survol, {},
             "[[function(){ev('mouseenter')},1500],[function(){note('a')},2500],[function(){note('b');ev('mouseleave')},4000],[function(){note('c')},0]]"},
            {"souris", Declencheur::Souris, {},
             "[[function(){var b=E.getBoundingClientRect();ev('mousemove',{clientX:b.left+b.width/2,clientY:b.top+5})},300],[function(){note('a')},0]]"},
            {"defilement", Declencheur::Defilement, {},
             "[[function(){note('a');var b=E.getBoundingClientRect();window.scrollTo(0,window.scrollY+b.top+b.height/2-innerHeight/2);window.dispatchEvent(new Event('scroll'))},500],"
             "[function(){note('b')},0]]"},
        };
        for (const Cas &x : cas) {
            ReglagePage rp;
            rp.declencheur = x.d;
            rp.etapes = x.etapes;
            rp.essai = outils + QStringLiteral("var ESSAI = ") + QString::fromLatin1(x.suite) + QStringLiteral(";");
            QFile f(QDir(dos).filePath(QString::fromLatin1(x.nom) + QStringLiteral(".html")));
            f.open(QIODevice::WriteOnly);
            f.write(pageInteractive(versLottie(pw, pw.compositions[0]), rp, lecteur).toUtf8());
        }
        std::printf("      (pages d'essai écrites dans %s)\n", qUtf8Printable(dos));
    }

    // ---- scripts
    {
        Projet ps;
        Composition c;
        c.duree = 15;
        Calque a = nouveauCalque(Genre::Forme, c);
        a.id = "a";
        a.nom = "Carré";
        a.position.ajouterCle(1, {100, 100});
        a.position.ajouterCle(2, {200, 100});
        Calque b = nouveauCalque(Genre::Texte, c);
        b.id = "b";
        c.calques = {a, b};
        ps.compositions = {c};
        ps.active = c.id;
        auto lire = [](const QString &f) {   // exemples : dans les sources (ressources/scripts)
            QFile x(QCoreApplication::applicationDirPath() + QStringLiteral("/../ressources/scripts/") + QString(f).remove(QStringLiteral(":/scripts/")));
            x.open(QIODevice::ReadOnly);
            return QString::fromUtf8(x.readAll());
        };
        // API de base
        ResultatScript r = lancerScript(ps, R"(
            var ids = motion.calques().map(function (k) { return k.id; });
            motion.cle("Carré", "rotation", 0, 0);
            motion.cle("Carré", "rotation", 2, 90, "rebond");
            motion.poser("b", "echelle", 50, 0);
            motion.regler("b", "texte", "Bonjour");
            motion.regler("b", "couleur", "#ff0000");
            motion.ecrire(ids.join(",") + " ; " + motion.valeur("a", "position", 1.5));
            motion.comportement("a", "Flotter");
            var n = motion.nouveauCalque("nul", "Contrôle");
            motion.regler("a", "parent", n);
        )", 0, {});
        std::printf("      (script : %s %s)\n", qUtf8Printable(r.erreur), qUtf8Printable(r.messages.join(" | ")));
        const Composition &cs = ps.compositions[0];
        verifier(r.ok && r.messages.value(0) == "a,b ; 150,100" && cs.calques.size() == 3 && cs.calques[0].genre == Genre::Nul &&
                     cs.calques[1].rotation.cles.size() == 2 && cs.calques[1].parent == cs.calques[0].id &&
                     cs.calques[2].texte == "Bonjour" && cs.calques[2].couleur == QColor(255, 0, 0) &&
                     cs.calques[2].echelle.valeur == QVector<double>{50, 50} &&
                     std::any_of(cs.calques[1].proprietes().begin(), cs.calques[1].proprietes().end(),
                                 [](const Propriete *x) { return !x->modulateurs.isEmpty(); }),
                 "script : calques, clés avec vitesse, valeurs, texte, couleur, comportement, parent");
        // une erreur : le projet n'est pas touché
        const QJsonObject avant = ps.versJson();
        r = lancerScript(ps, "motion.regler('a', 'nom', 'x'); motion.cle('a', 'inconnue', 0, 1);", 0, {});
        verifier(!r.ok && r.erreur.contains("inconnue") && ps.versJson() == avant, "script : erreur signalée, projet intact");
        // boucle sans fin : arrêtée
        r = lancerScript(ps, "while (true) {}", 0, {}, 1);
        verifier(!r.ok && r.erreur.contains("1 s"), "script : boucle sans fin arrêtée");
        // les exemples livrés
        r = lancerScript(ps, lire(":/scripts/compte_a_rebours.js"), 0, {});
        verifier(r.ok && ps.compositions[0].calques.size() == 14 && ps.compositions[0].calques[0].texte == "0" &&
                     std::abs(ps.compositions[0].calques[0].entree - 10) < 1e-9,
                 "script : exemple « compte à rebours »");
        r = lancerScript(ps, lire(":/scripts/escalier.js"), 0, {"a", "b"});
        const Calque *ka = ps.compositions[0].calque("a"), *kb = ps.compositions[0].calque("b");
        verifier(r.ok && kb && ka && ka->entree == 0 && std::abs(kb->entree - 0.15) < 1e-9, "script : exemple « escalier »");
        r = lancerScript(ps, "motion.decaler('a', 0.5)", 0, {});
        verifier(r.ok && std::abs(ps.compositions[0].calque("a")->position.cles[0].temps - 1.5) < 1e-9, "script : décaler (clés comprises)");
        r = lancerScript(ps, lire(":/scripts/hasard.js"), 0, {"a"});
        verifier(r.ok && ps.compositions[0].calque("a")->echelle.cles.size() == 2, "script : exemple « au hasard »");
    }

    // ---- squelette : cinématique inverse (longueurs gardées, racine fixe, enfants qui suivent)
    {
        const QVector<QPointF> repos = {{0, 0}, {100, 0}, {200, 0}, {230, 0}};   // épaule, coude, main, doigt
        const QVector<int> parents = {-1, 0, 1, 2};
        const QVector<QPointF> np = tirerSquelette(repos, parents, repos, 2, QPointF(120, -100));
        const double l1 = QLineF(np[0], np[1]).length(), l2 = QLineF(np[1], np[2]).length(), l3 = QLineF(np[2], np[3]).length();
        std::printf("      (squelette : os %.2f %.2f %.2f ; main %.2f,%.2f)\n", l1, l2, l3, np[2].x(), np[2].y());
        verifier(np[0] == QPointF(0, 0) && std::abs(l1 - 100) < 0.05 && std::abs(l2 - 100) < 0.05 && std::abs(l3 - 30) < 0.05 &&
                     QLineF(np[2], QPointF(120, -100)).length() < 0.05,
                 "squelette : la main atteint la cible, os de même longueur, épaule fixe");
        const QVector<QPointF> loin = tirerSquelette(repos, parents, repos, 2, QPointF(0, -500));
        verifier(std::abs(QLineF(loin[0], loin[2]).length() - 200) < 0.05 && loin[2].y() < -199, "squelette : trop loin, le bras se tend");
    }

    // ---- export Lottie : structure, temps, vitesses (valeurs recalculées depuis le JSON = valeurs de Motion)
    {
        Projet pl;
        Composition sous;
        sous.id = "sous";
        sous.nom = "Sous";
        sous.duree = 4;
        sous.fond = Qt::transparent;
        Calque et = nouveauCalque(Genre::Forme, sous);
        et.forme = GenreForme::Etoile;
        et.creux.ajouterCle(0, {30});
        et.creux.ajouterCle(2, {70});
        sous.calques = {et};
        Composition cl;
        cl.id = "principale";
        cl.nom = "Lottie";
        cl.ips = 30;
        cl.duree = 4;
        Calque nul = nouveauCalque(Genre::Nul, cl);
        nul.id = "nul";
        nul.rotation.ajouterCle(0, {0});
        nul.rotation.ajouterCle(3, {90});
        appliquerVitesse(nul.rotation, 0, Vitesse::Rebond);
        Calque fo = nouveauCalque(Genre::Forme, cl);
        fo.id = "fo";
        fo.parent = "nul";
        fo.position.ajouterCle(0.5, {100, 100});
        fo.position.ajouterCle(2.5, {900, 500});
        fo.position.cles[1].interp = Interpolation::Maintien;
        fo.position.ajouterCle(3.5, {300, 700});
        appliquerVitesse(fo.position, 0, Vitesse::Douce);
        fo.opacite.modulateurs << Modulateur{};
        fo.opacite.modulateurs[0].force = {20};
        fo.contourner = true;
        fo.fin_trace.ajouterCle(0, {0});
        fo.fin_trace.ajouterCle(1, {100});
        Calque tx = nouveauCalque(Genre::Texte, cl);
        tx.texte = "Ok";
        tx.cache = Cache::Alpha;
        Calque li = nouveauCalque(Genre::Composition, cl);
        li.fichier = "sous";
        li.debut = 1;
        li.entree = 1;
        li.sortie = 4;
        Calque vi = nouveauCalque(Genre::Video, cl);
        cl.calques = {nul, fo, tx, li, vi};
        pl.compositions = {cl, sous};
        pl.active = cl.id;
        QStringList av;
        const QJsonObject lo = versLottie(pl, pl.compositions[0], &av);
        {
            QFile f(sortie + "/essai.json");
            f.open(QIODevice::WriteOnly);
            f.write(QJsonDocument(lo).toJson(QJsonDocument::Compact));
        }
        {
            Rendu rl;
            rl.image(pl, pl.compositions[0], 2.0, 1).save(sortie + "/lottie_motion.png");
        }
        const QJsonArray ls = lo["layers"].toArray();
        verifier(lo["fr"].toDouble() == 30 && lo["op"].toDouble() == 120 && ls.size() == 5 && lo["assets"].toArray().size() == 1,
                 "Lottie : composition, calques (vidéo écartée, fond ajouté), composition imbriquée");
        verifier(ls[1].toObject()["parent"].toInt() == 1 && ls[2].toObject()["tt"].toInt() == 1 && ls[1].toObject()["td"].toInt() == 1 &&
                     ls[3].toObject()["st"].toDouble() == 30 && ls[3].toObject()["ty"].toInt() == 0,
                 "Lottie : parent, cache, décalage de la composition imbriquée");
        verifier(av.size() == 1 && av[0].contains("Vidéo"), "Lottie : avertissement pour la vidéo seulement");
        // valeur d'une propriété Lottie à l'image f (clés, vitesses de Bézier, maintien)
        auto evaluer = [](const QJsonObject &p, double f, int d) {
            if (p["a"].toInt() == 0) {
                const QJsonValue k = p["k"];
                return k.isArray() ? k.toArray()[d].toDouble() : k.toDouble();
            }
            const QJsonArray k = p["k"].toArray();
            if (f <= k[0].toObject()["t"].toDouble())
                return k[0].toObject()["s"].toArray()[d].toDouble();
            for (int i = 0; i + 1 < k.size(); ++i) {
                const QJsonObject a = k[i].toObject(), b = k[i + 1].toObject();
                const double ta = a["t"].toDouble(), tb = b["t"].toDouble();
                if (f >= tb)
                    continue;
                const double va = a["s"].toArray()[d].toDouble(), vb = b["s"].toArray()[d].toDouble();
                if (a["h"].toInt() == 1)
                    return va;
                const QPointF o(a["o"].toObject()["x"].toArray()[0].toDouble(), a["o"].toObject()["y"].toArray()[0].toDouble());
                const QPointF e(a["i"].toObject()["x"].toArray()[0].toDouble(), a["i"].toObject()["y"].toArray()[0].toDouble());
                return va + (vb - va) * courbe((f - ta) / (tb - ta), o, e);
            }
            return k.last().toObject()["s"].toArray()[d].toDouble();
        };
        double pire = 0;
        const QJsonObject ksn = ls[0].toObject()["ks"].toObject(), ksf = ls[1].toObject()["ks"].toObject();
        for (int n = 0; n < 120; n += 7) {
            const double t = n / 30.0;
            pire = std::max(pire, std::abs(evaluer(ksn["r"].toObject(), n, 0) - nul.rotation.a1(t)));
            pire = std::max(pire, std::abs(evaluer(ksf["p"].toObject(), n, 0) - fo.position.a(t)[0]));
            pire = std::max(pire, std::abs(evaluer(ksf["p"].toObject(), n, 1) - fo.position.a(t)[1]));
            pire = std::max(pire, std::abs(evaluer(ksf["o"].toObject(), n, 0) - fo.opacite.a1(t)));
        }
        std::printf("      (Lottie : écart %.4f ; %d octets)\n", pire, int(QJsonDocument(lo).toJson(QJsonDocument::Compact).size()));
        verifier(pire < 0.01, "Lottie : rotation (rebond), position (douce, maintien), comportement : mêmes valeurs");
        const QJsonArray formes = lo["assets"].toArray()[0].toObject()["layers"].toArray()[0].toObject()["shapes"].toArray();
        verifier(formes.size() == 1 && formes[0].toObject()["it"].toArray()[0].toObject()["ks"].toObject()["a"].toInt() == 1,
                 "Lottie : étoile au creux animé (tracé animé)");
    }

    Projet pv0;
    // ---- Lottie visuel : comparaison avec un lecteur Lottie (lottie_visuel.json et lottie_visuel_motion.png à 1,5 s)
    {
        Projet pv;
        Composition c;
        c.id = "v";
        c.nom = "Visuel";
        c.largeur = 960;
        c.hauteur = 540;
        c.ips = 30;
        c.duree = 3;
        c.fond = QColor(20, 24, 40);
        Calque nul = nouveauCalque(Genre::Nul, c);
        nul.id = "nul";
        nul.position.valeur = {480, 270};
        nul.rotation.ajouterCle(0, {0});
        nul.rotation.ajouterCle(3, {60});
        appliquerVitesse(nul.rotation, 0, Vitesse::Douce);
        Calque rect = nouveauCalque(Genre::Forme, c);
        rect.parent = "nul";
        rect.position.valeur = {200, 0};
        rect.taille_forme.valeur = {160, 90};
        rect.arrondi.valeur = {18};
        rect.couleur = QColor(79, 124, 255);
        Calque et = nouveauCalque(Genre::Forme, c);
        et.forme = GenreForme::Etoile;
        et.position.ajouterCle(0, {200, 360});
        et.position.ajouterCle(3, {320, 200});
        et.position.cles[0].tan_sortie = {0, -200};
        et.taille_forme.valeur = {180, 180};
        et.creux.ajouterCle(0, {30});
        et.creux.ajouterCle(3, {70});
        et.contourner = true;
        et.epaisseur.valeur = {8};
        et.couleur_contour = Qt::white;
        et.couleur = QColor(255, 201, 74);
        Calque cercle = nouveauCalque(Genre::Forme, c);
        cercle.forme = GenreForme::Ellipse;
        cercle.position.valeur = {760, 380};
        cercle.taille_forme.valeur = {200, 200};
        cercle.remplir = false;
        cercle.contourner = true;
        cercle.epaisseur.valeur = {14};
        cercle.couleur_contour = QColor(232, 54, 111);
        cercle.fin_trace.ajouterCle(0, {0});
        cercle.fin_trace.ajouterCle(3, {100});
        Calque tx = nouveauCalque(Genre::Texte, c);
        tx.texte = "Pixane Motion";
        tx.taille_texte.valeur = {64};
        tx.position.valeur = {480, 90};
        tx.opacite.ajouterCle(0, {0});
        tx.opacite.ajouterCle(1, {100});
        Calque deg = nouveauCalque(Genre::Forme, c);
        deg.position.valeur = {760, 120};
        deg.taille_forme.valeur = {240, 80};
        deg.degrade_remplir = 1;
        deg.couleur = QColor(167, 139, 250);
        deg.couleur2 = QColor(79, 124, 255);
        c.calques = {tx, nul, rect, et, cercle, deg};
        pv.compositions = {c};
        pv.active = c.id;
        pv0 = pv;
        QStringList av;
        QFile f(sortie + "/lottie_visuel.json");
        f.open(QIODevice::WriteOnly);
        f.write(QJsonDocument(versLottie(pv, pv.compositions[0], &av)).toJson(QJsonDocument::Compact));
        f.close();
        Rendu rv;
        rv.image(pv, pv.compositions[0], 1.5, 1).save(sortie + "/lottie_visuel_motion.png");
        verifier(av.isEmpty(), "Lottie visuel : rien à signaler");
    }

    // ---- import Lottie : l'animation exportée, réimportée, donne les mêmes images (formes, parents, vitesses, tracé partiel)
    {
        const ImportLottie im = importerLottie(sortie + "/lottie_visuel.json", sortie + "/lottie_images");
        verifier(im.ok(), "import Lottie : fichier lu");
        Projet pi;
        pi.compositions = im.compositions;
        if (!pi.compositions.isEmpty())
            pi.active = pi.compositions[0].id;
        // le fond exporté (couleur unie) est repris en calque
        bool fond = false, nul = false, etoileAnimee = false;
        int formes = 0;
        for (const Calque &k : im.compositions.value(0).calques) {
            fond = fond || k.genre == Genre::Couleur;
            nul = nul || k.genre == Genre::Nul;
            if (k.genre == Genre::Forme) {
                ++formes;
                etoileAnimee = etoileAnimee || k.chemin.animee();
            }
        }
        verifier(fond && nul && formes >= 4 && etoileAnimee, "import Lottie : fond, objet nul, formes, tracé animé");
        Rendu ra, rb;
        double pire = 0;
        for (double t : {0.0, 0.8, 1.5, 2.4}) {
            const QImage a = ra.image(pv0, pv0.compositions[0], t, 1).convertToFormat(QImage::Format_ARGB32);
            const QImage b = rb.image(pi, pi.compositions[0], t, 1).convertToFormat(QImage::Format_ARGB32);
            if (t == 1.5)
                b.save(sortie + "/lottie_reimporte.png");
            // écart moyen hors du texte (le haut de l'image : sa ligne de base est placée à peu près)
            double somme = 0;
            int n = 0;
            for (int y = 160; y < a.height(); y += 2)
                for (int x = 0; x < a.width(); x += 2) {
                    const QRgb u = a.pixel(x, y), v = b.pixel(x, y);
                    somme += (std::abs(qRed(u) - qRed(v)) + std::abs(qGreen(u) - qGreen(v)) + std::abs(qBlue(u) - qBlue(v))) / 765.0;
                    ++n;
                }
            pire = std::max(pire, somme / n);
        }
        std::printf("      (import Lottie : écart moyen %.4f)\n", pire);
        verifier(pire < 0.01, "import Lottie : mêmes images que l'original (0 ; 0,8 ; 1,5 ; 2,4 s)");
        verifier(importerLottieJson(QJsonObject{{"v", "5"}}, ".", ".", "x").erreur.size() > 0, "import Lottie : fichier sans calques refusé");
    }

    // ---- PIXANE_ESSAI_IMPORTS=<dossier> : chaque .json / .lot / .svg du dossier importé, image au milieu -> sortie/importes
    if (const QString d = qEnvironmentVariable("PIXANE_ESSAI_IMPORTS"); !d.isEmpty()) {
        QDir().mkpath(sortie + "/importes");
        for (const QFileInfo &fi : QDir(d).entryInfoList({"*.json", "*.lot", "*.svg"}, QDir::Files, QDir::Name)) {
            Projet px;
            QStringList av;
            QString err;
            if (fi.suffix() == "svg") {
                const ImportSvg r = importerSvg(fi.absoluteFilePath(), 30, 2);
                px.compositions = {r.composition};
                av = r.avertissements;
                err = r.erreur;
            } else {
                const ImportLottie r = importerLottie(fi.absoluteFilePath(), sortie + "/importes/images");
                px.compositions = r.compositions;
                av = r.avertissements;
                err = r.erreur;
            }
            std::printf("      %s : %s\n", qUtf8Printable(fi.fileName()), err.isEmpty() ? qUtf8Printable(av.join(" | ")) : qUtf8Printable("ERREUR " + err));
            if (!err.isEmpty() || px.compositions.isEmpty())
                continue;
            px.active = px.compositions[0].id;
            px.compositions[0].fond = Qt::white;
            const double t = qEnvironmentVariable("PIXANE_ESSAI_IMPORTS_T", "0.5").toDouble() * px.compositions[0].duree;
            Rendu rx;
            rx.image(px, px.compositions[0], t, 1).save(sortie + "/importes/" + fi.completeBaseName() + "-" + fi.suffix() + ".png");
        }
    }

    // ---- import SVG : chemins (arcs collés, relatifs, courbes douces), rectangle arrondi, cercle, groupe transformé, dégradé, texte
    {
        const QByteArray svg = R"svg(<?xml version="1.0"?>
<svg xmlns="http://www.w3.org/2000/svg" width="400" height="200" viewBox="0 0 200 100">
 <defs><linearGradient id="g"><stop offset="0" stop-color="#ff0000"/><stop offset="1" style="stop-color:#0000ff"/></linearGradient>
 <style>.vert{fill:#00ff00}</style></defs>
 <rect x="10" y="10" width="40" height="30" rx="5" fill="url(#g)"/>
 <circle class="vert" cx="100" cy="25" r="15"/>
 <g transform="translate(150 50) rotate(45)" opacity="0.5"><rect x="-10" y="-10" width="20" height="20" fill="#ffff00" stroke="black" stroke-width="2"/></g>
 <path d="M10 70a10 10 0 011 0h20v20H10z" fill="none" stroke="#ff00ff" stroke-width="3"/>
 <path d="M60 90c10-20 20-20 30 0s20 20 30 0" fill="#00ffff"/>
 <text x="100" y="95" font-size="10" text-anchor="middle" fill="white">Bonjour</text>
 <rect x="0" y="0" width="5" height="5" display="none"/>
</svg>)svg";
        const ImportSvg is = importerSvgTexte(svg, "essai", 30, 4);
        verifier(is.ok() && is.composition.largeur == 1024 && is.composition.hauteur == 512, "import SVG : taille (petit dessin agrandi à 1024)");
        int formes = 0, textes = 0;
        bool degrade = false, contour = false, demi = false;
        for (const Calque &k : is.composition.calques) {
            formes += k.genre == Genre::Forme;
            textes += k.genre == Genre::Texte;
            degrade = degrade || (k.degrade_remplir == 1 && k.couleur == QColor(255, 0, 0) && k.couleur2 == QColor(0, 0, 255));
            contour = contour || (k.contourner && !k.remplir && k.couleur_contour == QColor(255, 0, 255));
            demi = demi || (k.genre == Genre::Forme && std::abs(k.opacite.valeur.value(0) - 50) < 0.1);
        }
        verifier(formes == 5 && textes == 1, "import SVG : 5 formes et 1 texte (élément caché écarté)");
        verifier(degrade && contour && demi, "import SVG : dégradé, contour seul, opacité du groupe");
        Projet ps;
        ps.compositions = {is.composition};
        ps.compositions[0].fond = Qt::black;
        ps.active = is.composition.id;
        Rendu rs;
        const QImage im = rs.image(ps, ps.compositions[0], 0, 1);
        im.save(sortie + "/import_svg.png");
        // le cercle vert (100, 25) -> (512, 128) ; le carré jaune tourné (150, 50) -> (768, 256) ; la vague cyan (75, 85) -> (384, 430)
        const QRgb vert = im.pixel(512, 128), jaune = im.pixel(768, 256), cyan = im.pixel(390, 425);
        verifier(qGreen(vert) > 200 && qRed(vert) < 50, "import SVG : cercle (classe CSS) à sa place");
        verifier(qRed(jaune) > 90 && qGreen(jaune) > 90 && qBlue(jaune) < 40, "import SVG : groupe tourné et à moitié transparent");
        verifier(qGreen(cyan) > 200 && qBlue(cyan) > 200 && qRed(cyan) < 60, "import SVG : courbes « c » et « s » relatives");
        verifier(!importerSvgTexte("<html/>", "x", 30, 4).ok(), "import SVG : autre fichier refusé");
    }

    // ---- projet avec des liens (pour la capture du schéma : PIXANE_SCHEMA=1 avec schema.pixmot)
    {
        Projet ps;
        Composition titre;
        titre.id = "titre";
        titre.nom = "Titre";
        Calque tt = nouveauCalque(Genre::Texte, titre);
        tt.id = "tt";
        tt.nom = "Texte du titre";
        Calque fond = nouveauCalque(Genre::Forme, titre);
        fond.id = "fond";
        fond.nom = "Bandeau";
        titre.calques = {tt, fond};
        titre.publiees = {{"Texte", "tt", "texte"}};
        Composition pr;
        pr.id = "principale";
        pr.nom = "Principale";
        Calque nul = nouveauCalque(Genre::Nul, pr);
        nul.id = "nul";
        nul.nom = "Contrôle";
        Calque lien = nouveauCalque(Genre::Composition, pr);
        lien.id = "lien";
        lien.nom = "Titre";
        lien.fichier = "titre";
        lien.parent = "nul";
        Calque mot = nouveauCalque(Genre::Texte, pr);
        mot.id = "mot";
        mot.nom = "Masque du texte";
        Calque video = nouveauCalque(Genre::Couleur, pr);
        video.id = "video";
        video.nom = "Image du fond";
        video.cache = Cache::Alpha;
        video.parent = "nul";
        pr.calques = {nul, lien, mot, video};
        ps.compositions = {pr, titre};
        ps.active = "principale";
        QFile f(sortie + "/schema.pixmot");
        verifier(f.open(QIODevice::WriteOnly) && f.write(QJsonDocument(ps.versJson()).toJson()) > 0, "schéma : projet d'essai écrit");
    }

    // ---- calque de dessin : dessins image par image, gomme, maintien jusqu'au suivant, JSON
    {
        Composition cd;
        cd.largeur = 320;
        cd.hauteur = 180;
        cd.ips = 25;
        cd.duree = 2;
        cd.fond = Qt::black;
        Calque dk = nouveauCalque(Genre::Dessin, cd);
        dk.couleur = QColor(255, 0, 0);
        Trait t1;
        t1.points = {{40, 90}, {160, 90}, {280, 90}};
        t1.couleur = Qt::red;
        t1.epaisseur = 12;
        dk.dessinIci(0, 25).traits << t1;
        Trait g;
        g.points = {{160, 60}, {160, 120}};
        g.epaisseur = 20;
        g.gomme = true;
        dk.dessinIci(0.01, 25).traits << g;              // même image (arrondi à 0)
        Trait t2;
        t2.points = {{160, 30}, {160, 150}};
        t2.couleur = Qt::green;
        t2.epaisseur = 10;
        dk.dessinIci(0.48, 25).traits << t2;
        verifier(dk.dessins.size() == 2 && dk.dessinA(0.3) == 0 && dk.dessinA(0.5) == 1 && dk.dessinA(1.9) == 1,
                 "dessin : images rangées, chaque dessin reste jusqu'au suivant");
        cd.calques = {dk};
        Projet pd;
        pd.compositions = {cd};
        pd.active = cd.id;
        Rendu rd;
        const QImage a = rd.image(pd, pd.compositions[0], 0.2, 1), b = rd.image(pd, pd.compositions[0], 1.0, 1);
        a.save(sortie + "/dessin_a.png");
        verifier(qRed(a.pixel(80, 90)) > 200 && qRed(a.pixel(160, 90)) < 30 && qGreen(b.pixel(160, 40)) > 200 &&
                     qRed(b.pixel(80, 90)) < 30,
                 "dessin : traits, gomme et changement d'image rendus");
        const Projet rj = Projet::depuisJson(pd.versJson());
        const Calque &kj = rj.compositions[0].calques[0];
        verifier(kj.genre == Genre::Dessin && kj.dessins.size() == 2 && kj.dessins[0].traits.size() == 2 &&
                     kj.dessins[0].traits[1].gomme && kj.dessins[1].traits[0].points.size() == 2,
                 "dessin : enregistré et relu");
    }

    // ---- données (CSV) : lecture, champs, nombres qui comptent ; graphique à barres
    {
        const QString csv = sortie + "/donnees.csv";
        {
            QFile f(csv);
            f.open(QIODevice::WriteOnly);
            f.write(QStringLiteral("Pays;Score;Note\n\"Belgique; Wallonie\";1 250;3,5\nFrance;980;4,25\nItalie;\"1 500\";2\n").toLatin1());
        }
        QStringList cols;
        QVector<QStringList> lignes;
        verifier(lireCsv(csv, cols, lignes) && cols == QStringList{"Pays", "Score", "Note"} && lignes.size() == 3 &&
                     lignes[0][0] == QStringLiteral("Belgique; Wallonie"),
                 "données : CSV lu (point-virgule, guillemets, Windows-1252)");
        Composition cd;
        Calque td = nouveauCalque(Genre::Texte, cd);
        td.texte = QStringLiteral("{pays} : {Score} pts ({note}) {inconnu}");
        td.colonnes = cols;
        td.donnees = lignes;
        verifier(td.texteA(0) == QStringLiteral("Belgique; Wallonie : 1 250 pts (3,5) {inconnu}"), "données : champs remplacés");
        td.ligne_donnees.ajouterCle(0, {1});
        td.ligne_donnees.ajouterCle(1, {2});
        const QString milieu = td.texteA(0.5);
        std::printf("      (données à mi-chemin : %s)\n", qUtf8Printable(milieu));
        verifier(milieu.contains(QStringLiteral(" 1115 pts (3,88)")) || milieu.contains(QStringLiteral(" 1115 pts (3,87)")),
                 "données : les nombres comptent d'une ligne à l'autre");
        const Composition g = graphiqueBarres(cd, {"A", "B", "C"}, {10, 20, 5}, 0);
        verifier(g.calques.size() == 10, "graphique à barres : barres, valeurs, noms et axe");
        const Calque &bv = g.calques[3];   // valeur de la 2e barre
        verifier(bv.texteA(5) == QStringLiteral("20") && bv.texteA(0) == QStringLiteral("0"), "graphique à barres : la valeur compte de 0 à 20");
        Projet pg;
        Composition gg = g;
        pg.compositions = {gg};
        pg.active = gg.id;
        Rendu rg;
        rg.image(pg, pg.compositions[0], 1.5, 0.5).save(sortie + "/graphique.png");
        const Projet rgj = Projet::depuisJson(pg.versJson());
        verifier(rgj.compositions[0].calques[0].donnees.size() == 2 && rgj.compositions[0].calques[0].texteA(5) == QStringLiteral("10"),
                 "données : enregistrées et relues");
    }

    // ---- police variable : graisse et largeur
    {
        Composition cv;
        cv.largeur = 800;
        cv.hauteur = 200;
        Calque tv = nouveauCalque(Genre::Texte, cv);
        tv.texte = QStringLiteral("Pixane");
        tv.police = QStringLiteral("Bahnschrift");
        tv.taille_texte.valeur = {100};
        tv.police_variable = true;
        auto surface = [](const QPainterPath &c) {     // pixels couverts
            QImage im(900, 300, QImage::Format_ARGB32_Premultiplied);
            im.fill(Qt::transparent);
            QPainter q(&im);
            q.translate(450, 150);
            q.fillPath(c, Qt::white);
            q.end();
            int n = 0;
            for (int y = 0; y < im.height(); ++y)
                for (int x = 0; x < im.width(); ++x)
                    n += qAlpha(im.pixel(x, y)) > 128;
            return n;
        };
        tv.graisse.valeur = {300};
        const int fin = surface(cheminTexte(tv, 0));
        tv.graisse.valeur = {700};
        const int gras = surface(cheminTexte(tv, 0));
        tv.graisse.valeur = {500};
        const int moyen = surface(cheminTexte(tv, 0));
        std::printf("      (police variable : graisse 300 / 500 / 700 : %d / %d / %d px)\n", fin, moyen, gras);
        verifier(gras > fin * 1.3 && moyen > fin && moyen < gras, "police variable : la graisse change en douceur");
        tv.graisse.valeur = {400};
        const double l100 = cheminTexte(tv, 0).boundingRect().width();
        tv.largeur_police.valeur = {75};
        const double l75 = cheminTexte(tv, 0).boundingRect().width();
        verifier(l75 < l100 * 0.92, "police variable : lettres plus étroites");
        // graisse par lettre (animateur)
        tv.largeur_police.valeur = {100};
        AnimTexte an;
        an.graisse.valeur = {300};
        an.fin.valeur = {50};
        tv.animations_texte = {an};
        const int moitie = surface(cheminTexte(tv, 0));
        verifier(moitie > surface([&] { Calque x = tv; x.animations_texte.clear(); return cheminTexte(x, 0); }()) * 1.05,
                 "police variable : graisse animée lettre par lettre");
        {   // planche : graisse croissante d'une lettre à l'autre, puis une ligne étroite
            QImage pl(900, 300, QImage::Format_ARGB32_Premultiplied);
            pl.fill(QColor(14, 16, 26));
            QPainter q(&pl);
            q.setRenderHint(QPainter::Antialiasing);
            Calque a1 = tv;
            a1.texte = QStringLiteral("VARIABLE");
            a1.graisse.valeur = {300};
            AnimTexte rampe;
            rampe.graisse.valeur = {400};
            rampe.forme = FormeSelection::Montee;
            a1.animations_texte = {rampe};
            q.translate(450, 90);
            q.fillPath(cheminTexte(a1, 0), QColor(167, 139, 250));
            Calque a2 = tv;
            a2.texte = QStringLiteral("étroit et gras");
            a2.animations_texte.clear();
            a2.graisse.valeur = {700};
            a2.largeur_police.valeur = {75};
            q.translate(0, 130);
            q.fillPath(cheminTexte(a2, 0), QColor(79, 124, 255));
            q.end();
            pl.save(sortie + "/variable_planche.png");
        }
        Projet pv;
        Composition cj = cv;
        cj.calques = {tv};
        pv.compositions = {cj};
        pv.active = cj.id;
        const Projet rv = Projet::depuisJson(pv.versJson());
        const Calque &kv = rv.compositions[0].calques[0];
        verifier(kv.police_variable && kv.graisse.a1(0) == 400 && kv.animations_texte[0].graisse.a1(0) == 300,
                 "police variable : enregistrée et relue");
    }

    // ---- mouvement enregistré : une clé par image, simplifié ; lissage
    {
        Propriete pos{QStringLiteral("position"), {0, 0}};
        for (int i = 0; i <= 100; ++i) {          // cercle parcouru en 4 s, avec un peu de tremblement
            const double t = i / 25.0, a = t * M_PI / 2;
            pos.ajouterCle(t, {500 + 200 * std::cos(a) + 0.4 * std::sin(i * 2.3), 300 + 200 * std::sin(a) + 0.4 * std::cos(i * 1.7)});
        }
        simplifierCles(pos, 0, 4, 3);
        double ecart = 0;
        for (int i = 0; i <= 400; ++i) {
            const double t = i / 100.0, a = t * M_PI / 2;
            const auto v = pos.a(t);
            ecart = std::max(ecart, std::hypot(v.value(0) - 500 - 200 * std::cos(a), v.value(1) - 300 - 200 * std::sin(a)));
        }
        std::printf("      (mouvement enregistré : %d clés sur 101, écart %.2f px)\n", int(pos.cles.size()), ecart);
        verifier(pos.cles.size() < 40 && ecart < 3, "mouvement enregistré : clés simplifiées, trajet gardé");
        Propriete z{QStringLiteral("rotation"), {0}};
        for (int i = 0; i < 7; ++i)
            z.ajouterCle(i, {i % 2 ? 10.0 : 0.0});
        lisserCles(z, {0, 1, 2, 3, 4, 5, 6});
        verifier(z.cles[0].valeur[0] == 0 && z.cles[6].valeur[0] == 0 && std::abs(z.cles[3].valeur[0] - 5) < 2.6,
                 "lisser les images clés : les écarts diminuent, les bouts restent");
    }

    // ---- suivi de mouvement : texture qui glisse et tourne, mouvement connu
    {
        QImage petite(120, 90, QImage::Format_RGB32);
        uint32_t h = 12345;
        for (int y = 0; y < petite.height(); ++y)
            for (int x = 0; x < petite.width(); ++x) {
                h = h * 1664525u + 1013904223u;
                const int g = int(h >> 24);
                petite.setPixel(x, y, qRgb(g, (g * 3) & 255, 255 - g));
            }
        const QImage texture = petite.scaled(960, 720, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        const QPointF C(320, 180);
        auto mouvement = [&](double t, QPointF &d, double &ang) {
            d = QPointF(60 * t + 8 * std::sin(3 * t), -25 * t);
            ang = 6 * t;    // degrés
        };
        auto scene = [&](double t, const QPointF &p) {   // où se trouve à l'image t le point p de l'image 0
            QPointF d;
            double ang;
            mouvement(t, d, ang);
            QTransform m;
            m.translate(C.x() + d.x(), C.y() + d.y());
            m.rotate(ang);
            m.translate(-C.x(), -C.y());
            return m.map(p);
        };
        auto image = [&](double t) {
            QImage im(640, 360, QImage::Format_ARGB32_Premultiplied);
            im.fill(Qt::black);
            QPainter q(&im);
            q.setRenderHint(QPainter::SmoothPixmapTransform);
            QPointF d;
            double ang;
            mouvement(t, d, ang);
            q.translate(C.x() + d.x(), C.y() + d.y());
            q.rotate(ang);
            q.translate(-C.x(), -C.y());
            q.drawImage(QPointF(-160, -180), texture);
            return im;
        };
        const QPointF p1(200, 150), p2(440, 210);
        QElapsedTimer ch;
        ch.start();
        int appels = 0;
        const ResultatSuivi r = suivre(image, 0, 2, 1.0 / 25, {{p1, 16, 40}, {p2, 16, 40}}, [&](int, int) { ++appels; return true; });
        const qint64 ms = ch.elapsed();
        double err = 0;
        for (int i = 0; i < r.temps.size(); ++i) {
            // centre des pixels : le pixel x couvre [x, x + 1] pour le dessin
            const QPointF h(0.5, 0.5);
            err = std::max(err, QLineF(r.points[i][0], scene(r.temps[i], p1 + h) - h).length());
            err = std::max(err, QLineF(r.points[i][1], scene(r.temps[i], p2 + h) - h).length());
            if (qEnvironmentVariableIntValue("PIXANE_DETAIL") > 0)
                std::printf("        %.2f : %.2f %.2f\n", r.temps[i], QLineF(r.points[i][0], scene(r.temps[i], p1 + h) - h).length(),
                            QLineF(r.points[i][1], scene(r.temps[i], p2 + h) - h).length());
        }
        std::printf("      (suivi : %d images, erreur maximale %.2f px, %lld ms)\n", int(r.temps.size()), err, qlonglong(ms));
        verifier(r.temps.size() == 51 && appels == 50 && err < 0.75 && r.perdu() < 0, "suivi : deux points suivis à moins d'un pixel");
        // arrêt demandé
        const ResultatSuivi ra = suivre(image, 0, 2, 1.0 / 25, {{p1, 16, 40}}, [](int f, int) { return f < 5; });
        verifier(ra.interrompu && ra.temps.size() == 5, "suivi : arrêt demandé");

        // appliquer : un objet nul suit le mouvement (position, rotation, échelle)
        Composition cs;
        cs.id = "cs";
        cs.largeur = 640;
        cs.hauteur = 360;
        cs.duree = 2;
        Calque v = nouveauCalque(Genre::Video, cs);
        v.id = "v";
        v.largeur = 640;
        v.hauteur = 360;
        v.ancrage.valeur = {320, 180};
        Calque nul = nouveauCalque(Genre::Nul, cs);
        nul.id = "nul";
        nul.position.valeur = {100, 100};
        cs.calques = {nul, v};
        Composition c1 = cs;
        verifier(appliquerSuivi(c1, "v", "nul", r, ApplicationSuivi::PositionRotationEchelle), "suivi appliqué");
        const Calque &n1 = c1.calques[0];
        const auto fin = n1.position.a(2);
        const double e1 = QLineF(QPointF(fin.value(0), fin.value(1)), scene(2, {100, 100})).length();
        std::printf("      (calque qui suit : écart %.2f px, rotation %.2f°, échelle %.2f %%)\n", e1, n1.rotation.a1(2),
                    n1.echelle.a(2).value(0));
        verifier(e1 < 1.5 && std::abs(n1.rotation.a1(2) - 12) < 0.3 && std::abs(n1.echelle.a(2).value(0) - 100) < 0.5 &&
                     n1.position.cles.size() == 51,
                 "suivi : le calque suit (position, rotation, échelle)");
        // stabiliser : le point suivi ne bouge plus à l'écran
        Composition c2 = cs;
        appliquerSuivi(c2, "v", "v", r, ApplicationSuivi::PositionRotationEchelle);
        double bouge = 0;
        for (int i = 0; i < r.temps.size(); i += 5) {
            const QPointF ecran = Rendu::matrice(c2, c2.calques[1], r.temps[i]).map(scene(r.temps[i], p1));
            bouge = std::max(bouge, QLineF(ecran, p1).length());
            const QPointF ecran2 = Rendu::matrice(c2, c2.calques[1], r.temps[i]).map(scene(r.temps[i], {320, 300}));
            bouge = std::max(bouge, QLineF(ecran2, QPointF(320, 300)).length());
        }
        {   // quatre coins : une image collée sur la texture qui bouge (suivi planaire)
            const QPointF c4[4] = {{180, 110}, {460, 120}, {450, 270}, {190, 260}};
            const ResultatSuivi r4 = suivre(image, 0, 2, 1.0 / 25, {{c4[0], 16, 40}, {c4[1], 16, 40}, {c4[2], 16, 40}, {c4[3], 16, 40}});
            Composition c3 = cs;
            Calque im = nouveauCalque(Genre::Couleur, cs);
            im.id = "ecran";
            im.largeur = 300;
            im.hauteur = 200;
            im.couleur = QColor(255, 0, 255);
            c3.calques = {im, v};
            verifier(appliquerSuivi(c3, "v", "ecran", r4, ApplicationSuivi::Coins), "quatre coins appliqués");
            const Calque &ke = c3.calques[0];
            double pire = 0;
            for (double t : {0.0, 1.0, 2.0}) {
                // coin du cadre de l'image après l'effet = point de la scène suivi
                QImage x(640, 360, QImage::Format_ARGB32_Premultiplied);
                x.fill(Qt::transparent);
                appliquerEffet(x, ke.effets[0], t, 1);   // (image vide : on lit les coins de l'effet)
                for (int q = 0; q < 4; ++q) {
                    const char *ids[4] = {"haut_gauche", "haut_droit", "bas_droit", "bas_gauche"};
                    const auto vv = ke.effets[0].param(QString::fromLatin1(ids[q]))->a(t);
                    const QPointF ecran(vv.value(0) / 100 * 640, vv.value(1) / 100 * 360);
                    const QPointF h(0.5, 0.5);
                    pire = std::max(pire, QLineF(ecran, scene(t, c4[q] + h) - h).length());
                }
            }
            std::printf("      (quatre coins : écart %.2f px ; échelle de l'image %.0f %% x %.0f %%)\n", pire,
                        ke.echelle.a(0).value(0), ke.echelle.a(0).value(1));
            verifier(pire < 1 && std::abs(ke.echelle.a(0).value(0) - 640.0 / 300 * 100) < 0.1, "suivi planaire : coins épinglés sur la scène");
            // rendu : l'image magenta couvre le centre du quadrilatère à 2 s, pas l'extérieur
            Projet p3;
            p3.compositions = {c3};
            p3.active = c3.id;
            Rendu rr3;
            const QImage img3 = rr3.image(p3, p3.compositions[0], 1.9, 1);
            const QPointF mil = scene(1.9, QPointF(320, 190));
            img3.save(sortie + "/coins_rendu.png");
            std::printf("      (pixel %08x à %.0f,%.0f)\n", img3.pixel(mil.toPoint()), mil.x(), mil.y());
            verifier(qRed(img3.pixel(mil.toPoint())) > 200 && qBlue(img3.pixel(mil.toPoint())) > 200 && qGreen(img3.pixel(mil.toPoint())) < 40,
                     "suivi planaire : l'image est dessinée dans le cadre");
        }
        std::printf("      (stabilisation : %.2f px)\n", bouge);
        verifier(bouge < 1.5, "suivi : vidéo stabilisée");
    }
    // PIXANE_ESSAI_SUIVI=<vidéo>|x|y (x, y : 0..1) : suivi sur une vraie vidéo, images avec une croix (suivi_reel_<n>.png)
    if (const QStringList es = qEnvironmentVariable("PIXANE_ESSAI_SUIVI").split('|'); es.size() == 3) {
        Videos vids;
        const QString fic = es[0];
        const QImage i0 = vids.image(fic, 0);
        const QPointF dep(es[1].toDouble() * i0.width(), es[2].toDouble() * i0.height());
        const InfoMedia inf = lireInfos(fic);
        const ResultatSuivi r = suivre([&](double t) { return vids.image(fic, t); }, 0, inf.duree - 0.1, 1.0 / inf.ips, {{dep, 16, 48}});
        {   // étalonnage cinéma sur la première image : avant / après (suivi_reel_cinema.png)
            QImage av = i0.convertToFormat(QImage::Format_ARGB32_Premultiplied).scaledToWidth(640, Qt::SmoothTransformation);
            QImage ap = av;
            appliquerEffet(ap, nouvelEffet("cinema"), 0, 1);
            QImage deux(640, av.height() * 2, QImage::Format_RGB32);
            QPainter q(&deux);
            q.drawImage(0, 0, av);
            q.drawImage(0, av.height(), ap);
            q.end();
            deux.save(sortie + QStringLiteral("/suivi_reel_cinema.png"));
        }
        std::printf("      (vraie vidéo : %d images, perdu %.2f)\n", int(r.temps.size()), r.perdu());
        for (int i = 0; i < r.temps.size(); i += std::max(1, int(r.temps.size()) / 4)) {
            QImage im = vids.image(fic, r.temps[i]).convertToFormat(QImage::Format_RGB32);
            QPainter q(&im);
            q.setPen(QPen(QColor(255, 60, 200), 3));
            const QPointF c = r.points[i][0];
            q.drawLine(c - QPointF(30, 0), c + QPointF(30, 0));
            q.drawLine(c - QPointF(0, 30), c + QPointF(0, 30));
            q.drawRect(QRectF(c.x() - 16, c.y() - 16, 32, 32));
            q.end();
            im.scaledToWidth(640, Qt::SmoothTransformation).save(sortie + QStringLiteral("/suivi_reel_%1.png").arg(i));
        }
    }

    // ---- enregistrer / relire
    const QByteArray j = QJsonDocument(pr.versJson()).toJson();
    const Projet relu = Projet::depuisJson(QJsonDocument::fromJson(j).object());
    const QByteArray j2 = QJsonDocument(relu.versJson()).toJson();
    verifier(j == j2, ".pixmot relu à l'identique");
    const QImage a = r.image(pr, c, 1.3), b = r.image(relu, *relu.composition("comp1"), 1.3);
    verifier(a == b, "même image après relecture");

    {   // exportation : image d'avant réutilisée quand rien ne bouge, jamais quand quelque chose change
        Projet pm;
        Composition cm;
        cm.id = "fixe";
        cm.duree = 4;
        Calque f = nouveauCalque(Genre::Forme, cm);
        f.position.ajouterCle(0, {300, 300});
        f.position.ajouterCle(1, {900, 600});
        f.flou_mouvement = true;
        cm.calques = {f};
        verifier(!Rendu::memeImage(pm, cm, 0.5, 0.54) && !Rendu::memeImage(pm, cm, 1.0, 0.96) && Rendu::memeImage(pm, cm, 2.0, 1.96),
                 "même image : pas pendant le mouvement, oui une fois arrêté");
        cm.calques[0].orienter_trajet = true;
        verifier(!Rendu::memeImage(pm, cm, 1.02, 0.98), "même image : jamais pour un calque tourné selon sa trajectoire");
        cm.calques[0] = f;
        cm.calques[0].opacite.expression = "time < 3 ? 100 : 50";
        verifier(Rendu::memeImage(pm, cm, 2.0, 1.96) && !Rendu::memeImage(pm, cm, 3.0, 2.96), "même image : valeurs des expressions comparées");
    }

    {   // sphère qui pince une image pleine : vide sur les côtés, sauf avec les bords en miroir
        Projet ps;
        Composition cs;
        cs.id = "pince";
        cs.largeur = 480;
        cs.hauteur = 270;
        cs.duree = 1;
        cs.fond = Qt::black;
        Calque b = nouveauCalque(Genre::Couleur, cs);
        b.couleur = Qt::white;
        Effet s = nouvelEffet(QStringLiteral("sphere"));
        s.param("rayon")->valeur = {300};
        s.param("force")->valeur = {-90};
        b.effets = {s};
        cs.calques = {b};
        Rendu rs;
        const int vide = qRed(rs.image(ps, cs, 0, 1).pixel(240, 12));
        cs.calques[0].effets[0].param("bords")->valeur = {1};
        const int plein = qRed(rs.image(ps, cs, 0, 1).pixel(240, 12));
        verifier(vide < 5 && plein > 250, "sphère qui pince : bords en miroir sans vide");
    }

    {   // Transformer : inclinaison (45° : le haut d'un trait debout va vers la droite, le bas vers la gauche, le milieu reste)
        Projet pi;
        Composition ci;
        ci.id = "penche";
        ci.largeur = 480;
        ci.hauteur = 270;
        ci.duree = 1;
        ci.fond = Qt::black;
        Calque b = nouveauCalque(Genre::Forme, ci);
        b.couleur = Qt::white;
        b.taille_forme.valeur = {20, 200};
        b.position.valeur = {240, 135};
        Effet e = nouvelEffet(QStringLiteral("transformer"));
        e.param("inclinaison")->valeur = {45};
        b.effets = {e};
        ci.calques = {b};
        Rendu ri;
        const QImage im = ri.image(pi, ci, 0, 1);
        verifier(qRed(im.pixel(240, 135)) > 250 && qRed(im.pixel(300, 75)) > 250 && qRed(im.pixel(180, 195)) > 250 && qRed(im.pixel(240, 75)) < 5,
                 "transformer : inclinaison");
    }

    {   // flou de mouvement sur la toute première image d'une vidéo ou d'une composition : aussi claire que sans flou
        Projet pv;
        Composition dedans, cv;
        dedans.id = "dedans";
        cv.id = "dehors";
        for (Composition *x : {&dedans, &cv}) {
            x->largeur = 320;
            x->hauteur = 180;
            x->duree = 2;
        }
        cv.fond = Qt::black;
        Calque b = nouveauCalque(Genre::Couleur, dedans);
        b.couleur = Qt::white;
        dedans.calques = {b};
        Calque kv = nouveauCalque(Genre::Video, cv), kc = nouveauCalque(Genre::Composition, cv);
        kv.fichier = "blanc.mp4";
        kc.fichier = dedans.id;
        pv.compositions = {dedans, cv};
        Rendu rv;
        rv.video = [](const QString &, double ts) {
            QImage f(320, 180, QImage::Format_ARGB32_Premultiplied);
            f.fill(Qt::white);
            return ts < 0 ? QImage() : f;
        };
        int clair = 255;
        for (Calque k : {kv, kc}) {
            k.flou_mouvement = true;
            cv.calques = {k};
            clair = std::min(clair, qRed(rv.image(pv, cv, 0, 1).pixel(160, 90)));
        }
        verifier(clair > 250, "flou de mouvement : la première image d'une vidéo reste claire");
    }

    {   // lueur des zones claires : un carré blanc rayonne, un carré sombre non ; couleur choisie ; fond transparent éclairé aussi
        auto essai = [](QColor carre, double source, QColor fond) {
            QImage im(400, 200, QImage::Format_ARGB32_Premultiplied);
            im.fill(fond);
            for (int y = 80; y < 120; ++y)
                for (int x = 180; x < 220; ++x)
                    im.setPixelColor(x, y, carre);
            Effet e = nouvelEffet("eclat_clair");
            e.param("source")->valeur = {source};
            e.param("couleur")->valeur = {255, 0, 0};
            e.param("intensite")->valeur = {300};
            appliquerEffet(im, e, 0, 1);
            return im;
        };
        const QImage clair = essai(Qt::white, 0, Qt::black), sombre = essai(QColor(90, 90, 90), 0, Qt::black),
                     rouge = essai(Qt::white, 1, Qt::black), vide = essai(Qt::white, 0, Qt::transparent);
        const QRgb p = clair.pixel(235, 100), q = clair.pixel(390, 100), r = rouge.pixel(235, 100);
        verifier(qRed(p) > 40 && qRed(p) > qRed(clair.pixel(260, 100)) && qRed(q) < 6 && qRed(sombre.pixel(235, 100)) == 0,
                 "lueur des zones claires : le blanc rayonne, de moins en moins loin, le gris non");
        verifier(qRed(r) > 40 && qGreen(r) < 3 && qAlpha(vide.pixel(235, 100)) > 40 && qAlpha(vide.pixel(390, 100)) < 6,
                 "lueur des zones claires : couleur choisie, et bord d'un calque transparent");
    }

    {   // calque d'effets : ce que l'effet rend transparent ne laisse pas voir l'original, même à moitié
        Projet pm;
        Composition cm;
        cm.largeur = cm.hauteur = 200;
        cm.fond = QColor(0, 0, 0);
        Calque aj = nouveauCalque(Genre::Ajustement, cm), fond = nouveauCalque(Genre::Couleur, cm);
        fond.couleur = QColor(200, 200, 200);
        Effet e = nouvelEffet("cathodique");
        e.param("courbure")->valeur = {100};
        aj.effets = {e};
        cm.calques = {aj, fond};
        Rendu rm;
        const QImage plein = rm.image(pm, cm, 0, 1);
        cm.calques[0].opacite.valeur = {50};
        const QImage demi = rm.image(pm, cm, 0, 1);
        const QColor a = plein.pixelColor(1, 1), b = demi.pixelColor(1, 1);
        verifier(a.red() * a.alpha() / 255 <= 2 && std::abs(b.red() * b.alpha() / 255 - 100) <= 3, "calque d'effets : le résultat remplace l'image, il ne se pose pas dessus");
    }
    {   // copies en cascade : l'opacité animée se rejoue pour chaque copie
        Projet pm;
        Composition cm;
        cm.largeur = 300;
        cm.hauteur = 100;
        cm.fond = QColor(0, 0, 0);
        Calque k = nouveauCalque(Genre::Forme, cm);
        k.taille_forme.valeur = {60, 60};
        k.couleur = QColor(255, 255, 255);
        k.position.valeur = {50, 50};
        k.opacite.ajouterCle(0, {100});
        k.opacite.ajouterCle(1, {0});
        k.copies.actif = true;
        k.copies.nombre = 2;
        k.copies.espacement.valeur = {200, 0};
        k.copies.delai.valeur = {1};
        cm.calques = {k};
        Rendu rm;
        const QImage im = rm.image(pm, cm, 1, 1);
        verifier(im.pixelColor(50, 50).red() <= 2 && im.pixelColor(250, 50).red() >= 253, "copies en cascade : chaque copie a sa propre opacité");
    }
    {   // papier froissé : change à la cadence voulue, transparence gardée, sans plis ni usure : seulement la couleur du papier
        auto essai = [](double t, double cadence, double force) {
            QImage im(400, 400, QImage::Format_ARGB32_Premultiplied);
            im.fill(Qt::transparent);
            for (int y = 100; y < 400; ++y)
                for (int x = 0; x < 400; ++x)
                    im.setPixelColor(x, y, QColor(255, 255, 255));
            Effet e = nouvelEffet("papier_froisse");
            e.param("cadence")->valeur = {cadence};
            for (const char *p : {"plis", "froisse", "decalage", "usure"})
                e.param(QString::fromLatin1(p))->valeur = {force};
            appliquerEffet(im, e, t, 1);
            return im;
        };
        const QColor plat = essai(0, 0, 0).pixelColor(200, 300);
        verifier(std::abs(plat.red() - 240) <= 1 && std::abs(plat.blue() - 226) <= 1 && essai(0, 0, 50).pixelColor(200, 20).alpha() == 0,
                 "papier froissé : couleur du papier, transparence gardée");
        verifier(essai(0, 5, 50) == essai(0.19, 5, 50) && essai(0, 5, 50) != essai(0.2, 5, 50) && essai(0, 0, 50) == essai(3, 0, 50),
                 "papier froissé : change à la cadence voulue");
    }
    {   // reflet dans l'eau : au-dessus de la ligne rien ne change, dessous l'image à l'envers, et l'eau bouge
        auto essai = [](double t, double force) {
            QImage im(400, 400, QImage::Format_ARGB32_Premultiplied);
            im.fill(QColor(0, 0, 0));
            for (int y = 120; y < 180; ++y)
                for (int x = 100; x < 300; ++x)
                    im.setPixelColor(x, y, QColor(255, 0, 0));
            Effet e = nouvelEffet("reflet_eau");
            e.param("horizon")->valeur = {50};
            e.param("force")->valeur = {force};
            e.param("teinte")->valeur = {0};
            e.param("lumiere")->valeur = {0};
            appliquerEffet(im, e, t, 1);
            return im;
        };
        const QImage calme = essai(0, 0), a = essai(0, 40), b = essai(1, 40);
        verifier(calme.pixelColor(200, 150).red() == 255 && calme.pixelColor(200, 250).red() == 255 && calme.pixelColor(200, 210).red() == 0 &&
                     calme.pixelColor(200, 300).red() == 0, "reflet dans l'eau : l'image à l'envers sous la ligne d'eau");
        verifier(a != b && a.copy(0, 0, 400, 200) == calme.copy(0, 0, 400, 200), "reflet dans l'eau : l'eau bouge, le dessus reste intact");
    }
    {   // calque d'effets avec un masque : l'effet n'agit que dedans, à moitié avec une opacité de 50 %
        Projet pm;
        Composition cm;
        cm.largeur = cm.hauteur = 200;
        Calque aj = nouveauCalque(Genre::Ajustement, cm), fond = nouveauCalque(Genre::Couleur, cm);
        fond.couleur = QColor(200, 200, 200);
        Effet e = nouvelEffet("inverser");
        aj.effets = {e};
        Masque mq;
        const QTransform inv = Rendu::matrice(cm, aj, 0).inverted();
        mq.chemin.valeur = encoderTrace(traceRectangle(inv.mapRect(QRectF(0, 0, 100, 200))));
        mq.contour = {QStringLiteral("contour"), {0}};
        mq.opacite = {QStringLiteral("opacite"), {100}};
        mq.expansion = {QStringLiteral("expansion"), {0}};
        aj.masques = {mq};
        cm.calques = {aj, fond};
        Rendu rm;
        const QImage plein = rm.image(pm, cm, 0, 1);
        cm.calques[0].opacite.valeur = {50};
        const QImage demi = rm.image(pm, cm, 0, 1);
        const QColor g = plein.pixelColor(50, 100), d = plein.pixelColor(150, 100), h = demi.pixelColor(50, 100);
        verifier(std::abs(g.red() - 55) <= 1 && d.red() == 200 && g.alpha() == 255 && std::abs(h.red() - 127) <= 2 && h.alpha() >= 254,
                 "calque d'effets avec un masque : l'effet n'agit que dedans");
    }
    {   // cylindre : la copie de devant au centre, celle de derrière à l'envers, devant seul + derrière seul, tour complet
        auto essai = [](double rot, double faces, double inc, double copies = 2) {
            QImage im(800, 400, QImage::Format_ARGB32_Premultiplied);
            im.fill(Qt::transparent);
            for (int y = 170; y < 230; ++y)
                for (int x = 300; x < 500; ++x)
                    im.setPixelColor(x, y, x < 400 ? QColor(255, 0, 0) : QColor(0, 0, 255));
            Effet e = nouvelEffet("cylindre");
            e.param("copies")->valeur = {copies};
            e.param("rotation")->valeur = {rot};
            e.param("faces")->valeur = {faces};
            e.param("inclinaison")->valeur = {inc};
            appliquerEffet(im, e, 0, 1);
            return im;
        };
        const QImage devant = essai(0, 1, 0), derriere = essai(0, 2, 0), tour = essai(360, 1, 0), penche = essai(0, 0, -30);
        const QColor g = devant.pixelColor(380, 200), d = devant.pixelColor(420, 200), g2 = derriere.pixelColor(380, 200), d2 = derriere.pixelColor(420, 200);
        verifier(g.red() > 240 && d.blue() > 240 && g2.blue() > 90 && g2.blue() < 160 && g2.red() < 5 && d2.red() > 90 && d2.blue() < 5,
                 "cylindre : devant à l'endroit, derrière à l'envers et plus sombre");
        verifier(devant == tour && penche.pixelColor(380, 200).alpha() == 0, "cylindre : 360 degrés = un tour ; penché, on voit au milieu de l'anneau");
        essai(1e9, 0, 90, 60);
    }

    {   // flou de mouvement d'un trait fin très rapide : une bande continue, sans trous (8 images superposées en laissaient)
        Projet pf;
        Composition cf;
        cf.id = "file";
        cf.largeur = 1920;
        cf.hauteur = 200;
        cf.ips = 25;
        cf.duree = 2;
        cf.fond = Qt::black;
        Calque trait = nouveauCalque(Genre::Forme, cf);
        trait.couleur = Qt::white;
        trait.taille_forme.valeur = {12, 150};
        trait.position.ajouterCle(0, {0, 100});
        trait.position.ajouterCle(0.16, {1920, 100});             // 480 pixels par image, 240 pendant le flou
        for (ImageCle &q : trait.position.cles)
            q.interp = Interpolation::Lineaire;
        trait.flou_mouvement = true;
        cf.calques = {trait};
        Rendu rf;
        const QImage b = rf.image(pf, cf, 0.08, 1);
        int creux = 255, plein = 0;
        for (int x = 740; x < 940; ++x) {
            creux = std::min(creux, qRed(b.pixel(x, 100)));
            plein = std::max(plein, qRed(b.pixel(x, 100)));
        }
        printf("      (flou d'un trait rapide : de %d à %d)\n", creux, plein);
        verifier(creux > 4 && plein < 40, "flou de mouvement rapide : continu, sans stries");
    }

    // --- taille réduite qui ne tombe pas juste : pas de trait sombre au bord (vu par l'assistant le 26/12/2026)
    for (const QSize &s : {QSize(1920, 1080), QSize(1080, 1920)}) {
        Projet pb;
        Composition cb;
        cb.id = "bord";
        cb.largeur = s.width();
        cb.hauteur = s.height();
        cb.duree = 2;
        cb.fond = Qt::black;
        Calque blanc = nouveauCalque(Genre::Couleur, cb);
        blanc.couleur = Qt::white;
        cb.calques = {blanc};
        Rendu rb;
        const QImage b = rb.image(pb, cb, 0, 1400.0 / 1920);     // 787,5
        int sombre = 255;
        for (int y = 0; y < b.height(); ++y)
            sombre = std::min(sombre, qRed(b.pixel(b.width() - 1, y)));
        for (int x = 0; x < b.width(); ++x)
            sombre = std::min(sombre, qRed(b.pixel(x, b.height() - 1)));
        verifier(b.size() == (s.width() > s.height() ? QSize(1400, 788) : QSize(788, 1400)) && sombre > 250,
                 QStringLiteral("aperçu réduit : bord net (%1)").arg(sombre).toUtf8().constData());
    }

    std::printf("ERREURS : %s\n", erreurs ? QByteArray::number(erreurs).constData() : "aucune");
    return erreurs ? 1 : 0;
}
