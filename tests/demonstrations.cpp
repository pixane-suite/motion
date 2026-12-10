// Fabrique trois projets de démonstration (assez longs pour bien voir) des nouveautés du 10/12/2026 :
//   1. relief en volume (texte et formes 3D épais, caméra qui tourne autour, lumières et ombres) ;
//   2. éclatement (des titres et un logo se fissurent puis tombent en morceaux) ;
//   3. suivi de caméra 3D (une vidéo de drone : caméra retrouvée, titre posé sur le sol de la vidéo) ;
//   4. objets 3D (glTF fabriqués ici : nœud doré, cube au logo, gemme), lumières et caméra qui tourne.
//
//   fabrique_demos <dossier de sortie> <vidéo de drone> <logo (png)> <musique>
//
// Les projets .pixmot sont écrits dans le dossier de sortie ; le rendu se fait ensuite avec pixane-motion-export.
#include "effets.h"
#include "media.h"
#include "projet.h"
#include "rendu.h"
#include "suivi_camera.h"

#include <QBuffer>
#include <QDir>
#include <QJsonArray>
#include <QJsonObject>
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

// ================================================================== 4. objets 3D (glTF fabriqués ici)
struct Maillage {
    QVector<float> pos, nor, uv;
    QVector<quint32> idx;
    QVector<double> couleur{1, 1, 1, 1};          // linéaire (comme dans le format)
    QVector<double> emission{0, 0, 0};
    QByteArray png;                               // texture de couleur (vide : aucune)
};

bool ecrireGlb(const QString &fichier, const Maillage &m)
{
    QByteArray bin;
    QJsonArray vues, acc;
    auto bloc = [&](const QByteArray &o) {
        while (bin.size() % 4)
            bin.append('\0');
        vues.append(QJsonObject{{"buffer", 0}, {"byteOffset", bin.size()}, {"byteLength", o.size()}});
        bin.append(o);
        return vues.size() - 1;
    };
    auto flottants = [&](const QVector<float> &v, int c, const char *type) {
        const int b = bloc(QByteArray(reinterpret_cast<const char *>(v.constData()), v.size() * 4));
        QJsonObject a{{"bufferView", b}, {"componentType", 5126}, {"count", v.size() / c}, {"type", type}};
        if (c == 3) {                              // boîte englobante (obligatoire pour POSITION)
            float mn[3] = {1e30f, 1e30f, 1e30f}, mx[3] = {-1e30f, -1e30f, -1e30f};
            for (int i = 0; i < v.size(); ++i) {
                mn[i % 3] = std::min(mn[i % 3], v[i]);
                mx[i % 3] = std::max(mx[i % 3], v[i]);
            }
            a["min"] = QJsonArray{mn[0], mn[1], mn[2]};
            a["max"] = QJsonArray{mx[0], mx[1], mx[2]};
        }
        acc.append(a);
        return acc.size() - 1;
    };
    QJsonObject attr{{"POSITION", flottants(m.pos, 3, "VEC3")}};
    if (!m.nor.isEmpty())
        attr["NORMAL"] = flottants(m.nor, 3, "VEC3");
    if (!m.uv.isEmpty())
        attr["TEXCOORD_0"] = flottants(m.uv, 2, "VEC2");
    const int bi = bloc(QByteArray(reinterpret_cast<const char *>(m.idx.constData()), m.idx.size() * 4));
    acc.append(QJsonObject{{"bufferView", bi}, {"componentType", 5125}, {"count", m.idx.size()}, {"type", "SCALAR"}});
    QJsonObject pbr{{"baseColorFactor", QJsonArray{m.couleur[0], m.couleur[1], m.couleur[2], m.couleur[3]}},
                    {"metallicFactor", 0.0}, {"roughnessFactor", 0.5}};
    QJsonObject g{{"asset", QJsonObject{{"version", "2.0"}, {"generator", "Pixane Motion (démonstration)"}}}, {"scene", 0},
                  {"scenes", QJsonArray{QJsonObject{{"nodes", QJsonArray{0}}}}},
                  {"nodes", QJsonArray{QJsonObject{{"mesh", 0}}}},
                  {"meshes", QJsonArray{QJsonObject{{"primitives", QJsonArray{QJsonObject{{"attributes", attr},
                                                                                         {"indices", acc.size() - 1},
                                                                                         {"material", 0}}}}}}}};
    if (!m.png.isEmpty()) {
        const int iv = bloc(m.png);
        g["images"] = QJsonArray{QJsonObject{{"bufferView", iv}, {"mimeType", "image/png"}}};
        g["textures"] = QJsonArray{QJsonObject{{"source", 0}}};
        pbr["baseColorTexture"] = QJsonObject{{"index", 0}};
    }
    g["materials"] = QJsonArray{QJsonObject{{"pbrMetallicRoughness", pbr},
                                            {"emissiveFactor", QJsonArray{m.emission[0], m.emission[1], m.emission[2]}}}};
    while (bin.size() % 4)
        bin.append('\0');
    g["buffers"] = QJsonArray{QJsonObject{{"byteLength", bin.size()}}};
    g["bufferViews"] = vues;
    g["accessors"] = acc;
    QByteArray json = QJsonDocument(g).toJson(QJsonDocument::Compact);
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
    QFile f(fichier);
    return f.open(QIODevice::WriteOnly) && f.write(o) == o.size();
}

// nœud torique (2, 3) : un tube lisse
Maillage noeud()
{
    Maillage m;
    const int nu = 420, nv = 28;
    // calcul en double (un pas trop fin en float rend le repère du tube instable : le tube se pince)
    struct V3 { double x, y, z; };
    auto courbe = [](double a) {
        const double R = 2, r = 0.85;
        return V3{(R + r * std::cos(3 * a)) * std::cos(2 * a), (R + r * std::cos(3 * a)) * std::sin(2 * a), -r * std::sin(3 * a)};
    };
    auto vec = [](const V3 &v) { return QVector3D(float(v.x), float(v.y), float(v.z)); };
    for (int i = 0; i < nu; ++i) {
        const double a = 2 * M_PI * i / nu, d = 1e-2;
        const V3 p0 = courbe(a - d), p1 = courbe(a), p2 = courbe(a + d);
        const QVector3D c = vec(p1);
        const QVector3D T = vec(V3{p2.x - p0.x, p2.y - p0.y, p2.z - p0.z}).normalized();
        QVector3D N = vec(V3{p2.x + p0.x - 2 * p1.x, p2.y + p0.y - 2 * p1.y, p2.z + p0.z - 2 * p1.z}).normalized();
        const QVector3D B = QVector3D::crossProduct(T, N).normalized();
        N = QVector3D::crossProduct(B, T);
        for (int j = 0; j < nv; ++j) {
            const double b = 2 * M_PI * j / nv;
            const QVector3D n = N * float(std::cos(b)) + B * float(std::sin(b));
            const QVector3D p = c + n * 0.42f;
            m.pos << p.x() << p.y() << p.z();
            m.nor << n.x() << n.y() << n.z();
        }
    }
    for (int i = 0; i < nu; ++i)
        for (int j = 0; j < nv; ++j) {
            const quint32 a = quint32(i * nv + j), b = quint32(((i + 1) % nu) * nv + j), c = quint32(((i + 1) % nu) * nv + (j + 1) % nv),
                          d = quint32(i * nv + (j + 1) % nv);
            m.idx << a << b << c << a << c << d;
        }
    m.couleur = {0.95, 0.55, 0.08, 1};
    return m;
}

// cube : le logo sur chaque face
Maillage cubeLogo(const QString &logo)
{
    Maillage m;
    const float faces[6][9] = {{0, 0, 1, 1, 0, 0, 0, -1, 0}, {0, 0, -1, -1, 0, 0, 0, -1, 0}, {1, 0, 0, 0, 0, -1, 0, -1, 0},
                               {-1, 0, 0, 0, 0, 1, 0, -1, 0}, {0, 1, 0, 1, 0, 0, 0, 0, 1}, {0, -1, 0, 1, 0, 0, 0, 0, -1}};
    for (int f = 0; f < 6; ++f) {
        const auto &fa = faces[f];
        for (const int c : {0, 1, 2, 3}) {
            const float su = (c == 1 || c == 2) ? 1.f : -1.f, sv = c >= 2 ? 1.f : -1.f;
            for (int k = 0; k < 3; ++k)
                m.pos << fa[k] + su * fa[3 + k] + sv * fa[6 + k];
            for (int k = 0; k < 3; ++k)
                m.nor << fa[k];
            m.uv << (su + 1) / 2 << (sv + 1) / 2;
        }
        for (const int i : {0, 1, 2, 0, 2, 3})
            m.idx << quint32(f * 4 + i);
    }
    // texture : le logo sur un fond sombre, avec un cadre
    QImage t(512, 512, QImage::Format_ARGB32);
    t.fill(QColor(22, 24, 40));
    {
        QPainter q(&t);
        q.setRenderHint(QPainter::Antialiasing);
        q.setRenderHint(QPainter::SmoothPixmapTransform);
        q.setPen(QPen(QColor(167, 139, 250), 18));
        q.drawRect(QRectF(9, 9, 494, 494));
        const QImage l = QImage(logo);
        if (!l.isNull())
            q.drawImage(QRectF(76, 76, 360, 360), l);
    }
    QBuffer b(&m.png);
    b.open(QIODevice::WriteOnly);
    t.save(&b, "PNG");
    return m;
}

// gemme : icosaèdre partagé une fois, à facettes (sans normales : une par triangle)
Maillage gemme()
{
    const double p = (1 + std::sqrt(5.0)) / 2;
    QVector<QVector3D> v = {{-1, float(p), 0}, {1, float(p), 0}, {-1, float(-p), 0}, {1, float(-p), 0},
                            {0, -1, float(p)}, {0, 1, float(p)}, {0, -1, float(-p)}, {0, 1, float(-p)},
                            {float(p), 0, -1}, {float(p), 0, 1}, {float(-p), 0, -1}, {float(-p), 0, 1}};
    QVector<int> f = {0, 11, 5, 0, 5, 1, 0, 1, 7, 0, 7, 10, 0, 10, 11, 1, 5, 9, 5, 11, 4, 11, 10, 2, 10, 7, 6, 7, 1, 8,
                      3, 9, 4, 3, 4, 2, 3, 2, 6, 3, 6, 8, 3, 8, 9, 4, 9, 5, 2, 4, 11, 6, 2, 10, 8, 6, 7, 9, 8, 1};
    for (QVector3D &x : v)
        x.normalize();
    QVector<int> f2;
    for (int i = 0; i < f.size(); i += 3) {
        int m[3];
        for (int k = 0; k < 3; ++k) {
            v << ((v[f[i + k]] + v[f[i + (k + 1) % 3]]) / 2).normalized();
            m[k] = v.size() - 1;
        }
        f2 << f[i] << m[0] << m[2] << f[i + 1] << m[1] << m[0] << f[i + 2] << m[2] << m[1] << m[0] << m[1] << m[2];
    }
    Maillage g;
    std::mt19937 h(7);
    std::uniform_real_distribution<float> bosse(0.88f, 1.08f);
    QVector<float> r(v.size());
    for (float &x : r)
        x = bosse(h);
    for (int i = 0; i < f2.size(); ++i) {
        const QVector3D x = v[f2[i]] * r[f2[i]] * QVector3D(1, 1.35f, 1);
        g.pos << x.x() << x.y() << x.z();
        g.idx << quint32(i);
    }
    g.couleur = {0.30, 0.10, 0.95, 1};
    g.emission = {0.05, 0.02, 0.12};
    return g;
}

Projet objets3D(const QString &dossier, const QString &logo, const QString &son)
{
    const QString fn = QDir(dossier).filePath(QStringLiteral("noeud-dore.glb")),
                  fc = QDir(dossier).filePath(QStringLiteral("cube-logo.glb")),
                  fg = QDir(dossier).filePath(QStringLiteral("gemme.glb"));
    if (!ecrireGlb(fn, noeud()) || !ecrireGlb(fc, cubeLogo(logo)) || !ecrireGlb(fg, gemme())) {
        std::printf("objets 3D : écriture impossible\n");
        ++g_erreurs;
    }
    Composition c = comp(QStringLiteral("Objets 3D"), 45, QColor(6, 8, 16));
    poser(c, fond(c, QColor(40, 34, 70), QColor(5, 6, 14)));
    Calque sol = calque(Genre::Forme, c, QStringLiteral("Sol"));
    sol.forme = GenreForme::Rectangle;
    sol.taille_forme.valeur = {5200, 5200};
    sol.couleur = QColor(44, 46, 62);
    sol.trois_d = true;
    sol.position.valeur = {960, 540 + 300};
    sol.position_z.valeur = {300};
    sol.rotation_x.valeur = {90};
    sol.brillance.valeur = {30};
    poser(c, sol);
    auto objet = [&](const QString &f, const QString &nom, double entree, double sortie) {
        Calque k = calque(Genre::Modele, c, nom, entree, sortie);
        k.fichier = f;
        k.brillance.valeur = {120};
        return k;
    };
    // 0-15 s : le nœud doré tourne, la caméra tourne autour
    Calque n = objet(fn, QStringLiteral("Nœud doré"), 0, 15.2);
    n.position.valeur = {960, 500};
    anim(n.rotation_y, {{0, {0}}, {15.2, {200}}}, Vitesse::Lineaire);
    anim(n.rotation_x, {{0, {-10}}, {7, {25}}, {15.2, {-10}}});
    fondu(n, 0, 1.5, 14, 15.2);
    poser(c, n);
    // 15-30 s : le cube au logo bascule, la gemme flotte à côté
    Calque cu = objet(fc, QStringLiteral("Cube au logo"), 14.6, 30.2);
    cu.position.valeur = {700, 520};
    cu.echelle.valeur = {75, 75};
    anim(cu.rotation_y, {{14.6, {-30}}, {30.2, {330}}}, Vitesse::Lineaire);
    anim(cu.rotation_x, {{14.6, {-20}}, {22, {20}}, {30.2, {-20}}});
    fondu(cu, 14.6, 16, 29, 30.2);
    poser(c, cu);
    Calque ge = objet(fg, QStringLiteral("Gemme"), 14.6, 30.2);
    ge.position.valeur = {1260, 480};
    ge.echelle.valeur = {70, 70};
    anim(ge.rotation_y, {{14.6, {0}}, {30.2, {-280}}}, Vitesse::Lineaire);
    anim(ge.position, {{14.6, {1260, 500}}, {18.5, {1260, 440}}, {22.4, {1260, 500}}, {26.3, {1260, 440}}, {30.2, {1260, 500}}});
    fondu(ge, 14.6, 16, 29, 30.2);
    poser(c, ge);
    // 30-45 s : les trois ensemble
    Calque n2 = objet(fn, QStringLiteral("Nœud (fin)"), 29.6, 45);
    n2.position.valeur = {960, 560};
    n2.echelle.valeur = {60, 60};
    anim(n2.rotation_y, {{29.6, {0}}, {45, {180}}}, Vitesse::Lineaire);
    fondu(n2, 29.6, 31, 43.5, 45);
    poser(c, n2);
    Calque c2 = objet(fc, QStringLiteral("Cube (fin)"), 29.6, 45);
    c2.position.valeur = {500, 600};
    c2.echelle.valeur = {50, 50};
    anim(c2.rotation_y, {{29.6, {20}}, {45, {-160}}}, Vitesse::Lineaire);
    fondu(c2, 29.6, 31, 43.5, 45);
    poser(c, c2);
    Calque g2 = objet(fg, QStringLiteral("Gemme (fin)"), 29.6, 45);
    g2.position.valeur = {1420, 580};
    g2.echelle.valeur = {50, 50};
    anim(g2.rotation_y, {{29.6, {0}}, {45, {240}}}, Vitesse::Lineaire);
    fondu(g2, 29.6, 31, 43.5, 45);
    poser(c, g2);
    Calque leg = texte(c, QStringLiteral("Objets 3D importés (glTF) : couleurs, textures, lumières de la scène"), 34,
                       QColor(235, 235, 245));
    leg.police = QStringLiteral("Segoe UI Semibold");
    leg.position.valeur = {960, 1020};
    fondu(leg, 0.5, 1.5, 9, 10);
    poser(c, leg);

    Calque spot = calque(Genre::Lumiere, c, QStringLiteral("Projecteur"));
    spot.lumiere = GenreLumiere::Projecteur;
    spot.couleur = QColor(255, 236, 210);
    spot.intensite.valeur = {130};
    spot.position.valeur = {420, -320};
    spot.position_z.valeur = {-1100};
    spot.cible.valeur = {960, 560, 0};
    spot.cone.valeur = {85};
    spot.cone_doux.valeur = {60};
    spot.ombres = false;
    anim(spot.position, {{30, {420, -320}}, {37, {1650, -320}}, {44, {420, -320}}});
    poser(c, spot);
    Calque amb = calque(Genre::Lumiere, c, QStringLiteral("Ambiante"));
    amb.lumiere = GenreLumiere::Ambiante;
    amb.couleur = QColor(150, 165, 210);
    amb.intensite.valeur = {35};
    poser(c, amb);
    Calque bleu = calque(Genre::Lumiere, c, QStringLiteral("Contre-jour"));
    bleu.lumiere = GenreLumiere::Parallele;
    bleu.couleur = QColor(120, 150, 255);
    bleu.intensite.valeur = {55};
    bleu.ombres = false;
    bleu.position.valeur = {2600, 200};
    bleu.position_z.valeur = {1600};
    bleu.cible.valeur = {960, 540, 0};
    poser(c, bleu);

    Calque cam = calque(Genre::Camera, c, QStringLiteral("Caméra"));
    cam.zoom.valeur = {2000};
    orbite(cam, 0, 15, -50, 50, 2000, 240, 960, 540);
    orbite(cam, 15.2, 30, 40, -30, 2000, 320, 960, 540);
    orbite(cam, 30.2, 45, -30, 30, 2200, 260, 960, 540);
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
    QDir().mkpath(sortie.filePath(QStringLiteral("objets")));
    ecrire(objets3D(sortie.filePath(QStringLiteral("objets")), a[3], a[4]), sortie.filePath(QStringLiteral("4-objets-3d.pixmot")));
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
