// Formes, mouvements de caméra et éclairages du menu 3D. Voir scene3d.h.
#include "scene3d.h"
#include "modele3d.h"

#include <QCoreApplication>

#include <cmath>

#define N_(x) x

namespace motion {

namespace {

const QString PREFIXE = QStringLiteral("forme3d:");

QString tr(const char *s) { return QCoreApplication::translate("motion", s); }

// surface tournée autour de l'axe vertical : profil (rayon, hauteur) avec ses normales ; « lisse » : normales fondues
struct PointProfil { double r, y, nr, ny; };

void tourner(PrimitiveModele &pr, const std::vector<PointProfil> &profil, int parts)
{
    const quint32 base = quint32(pr.sommets.size());
    const int n = int(profil.size());
    for (int i = 0; i <= parts; ++i) {
        const double a = 2 * M_PI * i / parts, s = std::sin(a), c = std::cos(a);
        for (int j = 0; j < n; ++j) {
            const PointProfil &q = profil[size_t(j)];
            SommetModele v;
            v.p = QVector3D(float(q.r * s), float(q.y), float(q.r * c));
            v.n = QVector3D(float(q.nr * s), float(q.ny), float(q.nr * c)).normalized();
            v.uv = QVector2D(float(i) / parts, float(j) / std::max(1, n - 1));
            pr.sommets << v;
        }
    }
    for (int i = 0; i < parts; ++i)
        for (int j = 0; j + 1 < n; ++j) {
            const quint32 a = base + quint32(i * n + j), b = a + quint32(n);
            pr.indices << a << b << b + 1 << a << b + 1 << a + 1;
        }
}

void disque(PrimitiveModele &pr, double r, double y, double ny, int parts)
{
    tourner(pr, {{0, y, 0, ny}, {r, y, 0, ny}}, parts);
}

// face plane (points dans l'ordre), normale calculée
void face(PrimitiveModele &pr, const std::vector<QVector3D> &p)
{
    const quint32 base = quint32(pr.sommets.size());
    const QVector3D n = QVector3D::normal(p[0], p[1], p[2]);
    for (size_t i = 0; i < p.size(); ++i) {
        SommetModele v;
        v.p = p[i];
        v.n = n;
        v.uv = QVector2D(i == 1 || i == 2 ? 1.f : 0.f, i >= 2 ? 1.f : 0.f);
        pr.sommets << v;
    }
    for (quint32 i = 2; i < p.size(); ++i)
        pr.indices << base << base + i - 1 << base + i;
}

Propriete cles(const QString &id, double t0, double v0, double t1, double v1, bool doux)
{
    Propriete p{id, {v0}};
    p.ajouterCle(t0, {v0});
    p.ajouterCle(t1, {v1});
    if (doux)
        appliquerVitesse(p, 0, Vitesse::Douce);
    return p;
}

QString nomLibre(const Composition &c, const QString &nom)
{
    QString r = nom;
    for (int n = 2; std::any_of(c.calques.begin(), c.calques.end(), [&](const Calque &k) { return k.nom == r; }); ++n)
        r = QStringLiteral("%1 %2").arg(nom).arg(n);
    return r;
}

} // namespace

const QVector<Info3D> &formes3D()
{
    static const QVector<Info3D> l = {{"cube", N_("Cube")}, {"sphere", N_("Sphère")}, {"cylindre", N_("Cylindre")}, {"cone", N_("Cône")},
                                      {"pyramide", N_("Pyramide")}, {"anneau", N_("Anneau")}, {"capsule", N_("Capsule")}, {"sol", N_("Sol")}};
    return l;
}

bool estForme3D(const QString &fichier) { return fichier.startsWith(PREFIXE); }

// chaque forme tient dans un cube de 2 de côté (Y vers le haut)
void construireForme(const QString &fichier, Modele3D *m)
{
    const QString id = fichier.mid(PREFIXE.size());
    PrimitiveModele pr;
    const int parts = 96;
    if (id == QLatin1String("cube")) {
        for (int axe = 0; axe < 3; ++axe)
            for (const float s : {1.f, -1.f}) {
                QVector3D n, u, v;
                n[axe] = s;
                u[(axe + 1) % 3] = s;
                v[(axe + 2) % 3] = 1;
                face(pr, {n - u - v, n + u - v, n + u + v, n - u + v});
            }
    } else if (id == QLatin1String("sphere") || id == QLatin1String("capsule")) {
        const bool capsule = id == QLatin1String("capsule");
        const double r = capsule ? 0.5 : 1, droit = capsule ? 0.5 : 0;
        std::vector<PointProfil> p;
        const int n = 48;
        for (int i = 0; i <= n; ++i) {
            const double a = -M_PI / 2 + M_PI * i / n, c = i == 0 || i == n ? 0 : std::cos(a), s = std::sin(a);
            p.push_back({r * c, r * s + (i <= n / 2 ? -droit : droit), c, s});
            if (capsule && i == n / 2)
                p.push_back({r, droit, 1, 0});
        }
        tourner(pr, p, parts);
    } else if (id == QLatin1String("cylindre")) {
        tourner(pr, {{1, -1, 1, 0}, {1, 1, 1, 0}}, parts);
        disque(pr, 1, 1, 1, parts);
        disque(pr, 1, -1, -1, parts);
    } else if (id == QLatin1String("cone")) {
        tourner(pr, {{1, -1, 2, 1}, {0, 1, 2, 1}}, parts);
        disque(pr, 1, -1, -1, parts);
    } else if (id == QLatin1String("pyramide")) {
        const QVector3D s(0, 1, 0), a(-1, -1, 1), b(1, -1, 1), c(1, -1, -1), d(-1, -1, -1);
        for (const auto &[x, y] : {std::pair{a, b}, std::pair{b, c}, std::pair{c, d}, std::pair{d, a}})
            face(pr, {x, y, s});
        face(pr, {d, c, b, a});
    } else if (id == QLatin1String("anneau")) {
        std::vector<PointProfil> p;
        for (int i = 0; i <= 40; ++i) {
            const double a = 2 * M_PI * i / 40;
            p.push_back({0.72 + 0.28 * std::cos(a), 0.28 * std::sin(a), std::cos(a), std::sin(a)});
        }
        tourner(pr, p, 128);
        for (SommetModele &v : pr.sommets) {     // debout, face à la caméra
            v.p = {v.p.x(), -v.p.z(), v.p.y()};
            v.n = {v.n.x(), -v.n.z(), v.n.y()};
        }
    } else if (id == QLatin1String("sol")) {
        // en petits carreaux : ceux qui passent derrière la caméra ne sont pas dessinés, les autres restent
        const int n = 64;
        for (int j = 0; j <= n; ++j)
            for (int i = 0; i <= n; ++i) {
                SommetModele v;
                v.p = QVector3D(2.f * i / n - 1, 0, 1 - 2.f * j / n);
                v.n = {0, 1, 0};
                v.uv = {float(i) / n, float(j) / n};
                pr.sommets << v;
            }
        for (int j = 0; j < n; ++j)
            for (int i = 0; i < n; ++i) {
                const quint32 a = quint32(j * (n + 1) + i), b = a + n + 1;
                pr.indices << a << a + 1 << b + 1 << a << b + 1 << b;
            }
    }
    if (!pr.indices.isEmpty())
        m->primitives << pr;
}

Calque calqueForme3D(const QString &id, const Composition &c)
{
    Calque k = nouveauCalque(Genre::Modele, c);
    k.fichier = PREFIXE + id;
    for (const Info3D &f : formes3D())
        if (id == QLatin1String(f.id))
            k.nom = nomLibre(c, tr(f.nom));
    k.couleur = QColor(240, 106, 42);
    const bool sol = id == QLatin1String("sol");
    k.largeur = k.hauteur = std::max(1, int(std::lround(sol ? c.largeur * 3 : c.hauteur * 0.5)));
    k.ancrage.valeur = {k.largeur / 2.0, k.hauteur / 2.0};
    if (sol) {
        k.couleur = QColor(120, 126, 140);
        k.position.valeur = {c.largeur / 2.0, c.hauteur * 0.78};
    }
    k.projette_ombres = !sol;                  // le sol reçoit les ombres
    if (!sol && id != QLatin1String("sphere")) {  // un peu de biais : on voit tout de suite que c'est en volume
        k.rotation_x.valeur = {id == QLatin1String("anneau") ? 0.0 : 20.0};
        k.rotation_y.valeur = {30};
    }
    return k;
}

const QVector<Info3D> &mouvementsCamera()
{
    static const QVector<Info3D> l = {
        {"tour", N_("Tour complet")}, {"balancer", N_("Balancer d'un côté à l'autre")}, {"approche", N_("Approcher")},
        {"recul", N_("Reculer")}, {"survol", N_("Survoler puis descendre")}, {"monter", N_("Monter")},
        {"glisser", N_("Glisser sur le côté")}, {"spirale", N_("Tourner en s'approchant")}};
    return l;
}

QString poserMouvementCamera(Composition &c, int n, const QVector3D &centre, double t, double duree)
{
    if (n < 0 || n >= mouvementsCamera().size())
        return {};
    duree = std::max(duree, 1 / std::max(1.0, c.ips));
    const QString id = QString::fromLatin1(mouvementsCamera()[n].id);
    const bool premiere = std::none_of(c.calques.begin(), c.calques.end(), [](const Calque &k) { return k.genre == Genre::Camera; });
    Calque pivot = nouveauCalque(Genre::Nul, c), cam = nouveauCalque(Genre::Camera, c);
    // une autre caméra filme déjà : celle-ci prend la suite à partir de t
    pivot.entree = cam.entree = premiere ? 0 : t;
    pivot.nom = nomLibre(c, tr("Centre de la caméra"));
    cam.nom = nomLibre(c, tr("Caméra") + QStringLiteral(" : ") + tr(mouvementsCamera()[n].nom).toLower());
    pivot.trois_d = true;
    pivot.ancrage.valeur = {0, 0};
    pivot.position.valeur = {centre.x(), centre.y()};
    pivot.position_z.valeur = {centre.z()};
    cam.parent = pivot.id;
    cam.position.valeur = {0, 0};
    const double z = c.largeur * 1.38889, f = t + duree;      // distance habituelle : un calque sur le centre garde sa taille
    auto tourne = [&](double a, double b, bool doux) { pivot.rotation_y = cles(QStringLiteral("rotation_y"), t, a, f, b, doux); };
    auto penche = [&](double a, double b) { pivot.rotation_x = cles(QStringLiteral("rotation_x"), t, a, f, b, true); };
    auto loin = [&](double a, double b) { cam.position_z = cles(QStringLiteral("position_z"), t, -z * a, f, -z * b, true); };
    auto place = [&](QPointF a, QPointF b) {
        cam.position = Propriete{QStringLiteral("position"), {a.x(), a.y()}};
        cam.position.ajouterCle(t, {a.x(), a.y()});
        cam.position.ajouterCle(f, {b.x(), b.y()});
        appliquerVitesse(cam.position, 0, Vitesse::Douce);
    };
    if (id == QLatin1String("tour"))
        tourne(0, 360, false);                   // régulier : se répète sans à-coup
    else if (id == QLatin1String("balancer"))
        tourne(-35, 35, true);
    else if (id == QLatin1String("approche"))
        loin(1.6, 0.8);
    else if (id == QLatin1String("recul"))
        loin(0.7, 1.5);
    else if (id == QLatin1String("survol"))
        penche(-60, -8), loin(1.5, 1);
    else if (id == QLatin1String("monter"))
        penche(0, -40);
    else if (id == QLatin1String("glisser"))
        place({-c.largeur * 0.3, 0}, {c.largeur * 0.3, 0});
    else
        tourne(-180, 0, true), penche(-35, -5), loin(1.8, 1);
    const QString cree = cam.id;
    c.calques.prepend(pivot);
    c.calques.prepend(cam);
    return cree;
}

const QVector<Info3D> &eclairages3D()
{
    static const QVector<Info3D> l = {{"studio", N_("Studio (trois lumières)")}, {"soleil", N_("Soleil")},
                                      {"soir", N_("Soir (chaud et froid)")}, {"scene", N_("Projecteur de scène")}};
    return l;
}

QStringList poserEclairage(Composition &c, int n)
{
    if (n < 0 || n >= eclairages3D().size())
        return {};
    const QString id = QString::fromLatin1(eclairages3D()[n].id);
    const double L = c.largeur, H = c.hauteur;
    QStringList ids;
    auto lumiere = [&](GenreLumiere g, const char *nom, QColor couleur, double force, QVector3D p, bool ombres) {
        Calque k = nouveauCalque(Genre::Lumiere, c);
        k.lumiere = g;
        k.nom = nomLibre(c, tr(nom));
        k.couleur = couleur;
        k.intensite.valeur = {force};
        k.position.valeur = {p.x(), p.y()};
        k.position_z.valeur = {p.z()};
        k.cible.valeur = {L / 2, H / 2, 0};
        k.ombres = ombres;
        ids << k.id;
        c.calques.prepend(k);
    };
    auto p = [&](double x, double y, double z) { return QVector3D(float(L * x), float(H * y), float(L * z)); };
    if (id == QLatin1String("studio")) {
        lumiere(GenreLumiere::Ambiante, N_("Lumière d'ambiance"), QColor(255, 255, 255), 25, p(0.5, 0.5, 0), false);
        lumiere(GenreLumiere::Ponctuelle, N_("Contre-jour"), QColor(200, 220, 255), 60, p(0.6, -0.4, 0.6), false);
        lumiere(GenreLumiere::Ponctuelle, N_("Lumière douce"), QColor(215, 228, 255), 40, p(1.1, 0.4, -0.6), false);
        lumiere(GenreLumiere::Ponctuelle, N_("Lumière principale"), QColor(255, 246, 232), 90, p(0.1, -0.3, -0.7), true);
    } else if (id == QLatin1String("soleil")) {
        lumiere(GenreLumiere::Ambiante, N_("Ciel"), QColor(190, 214, 255), 40, p(0.5, 0.5, 0), false);
        lumiere(GenreLumiere::Parallele, N_("Soleil"), QColor(255, 240, 214), 100, p(0.05, -0.9, -0.5), true);
    } else if (id == QLatin1String("soir")) {
        lumiere(GenreLumiere::Ambiante, N_("Lumière d'ambiance"), QColor(150, 160, 220), 22, p(0.5, 0.5, 0), false);
        lumiere(GenreLumiere::Ponctuelle, N_("Lumière froide"), QColor(70, 120, 255), 90, p(1.15, 0.2, -0.35), false);
        lumiere(GenreLumiere::Ponctuelle, N_("Lumière chaude"), QColor(255, 140, 50), 110, p(-0.15, 0.2, -0.35), true);
    } else {
        lumiere(GenreLumiere::Ambiante, N_("Lumière d'ambiance"), QColor(255, 255, 255), 12, p(0.5, 0.5, 0), false);
        lumiere(GenreLumiere::Projecteur, N_("Projecteur"), QColor(255, 250, 240), 140, p(0.5, -1.0, -0.6), true);
    }
    return ids;
}

void poserSceneDepart(Composition &c)
{
    const double H = c.hauteur, L = c.largeur;
    Calque sol = calqueForme3D(QStringLiteral("sol"), c);
    c.calques.prepend(sol);
    Calque cube = calqueForme3D(QStringLiteral("cube"), c);
    cube.largeur = cube.hauteur = std::max(1, int(H * 0.22));
    cube.ancrage.valeur = {cube.largeur / 2.0, cube.hauteur / 2.0};
    cube.rotation_x.valeur = {0};
    cube.position.valeur = {L * 0.24, H * 0.78 - cube.hauteur / 2.0};
    cube.position_z.valeur = {L * 0.08};
    c.calques.prepend(cube);
    Calque boule = calqueForme3D(QStringLiteral("sphere"), c);
    boule.largeur = boule.hauteur = std::max(1, int(H * 0.26));
    boule.ancrage.valeur = {boule.largeur / 2.0, boule.hauteur / 2.0};
    boule.couleur = QColor(79, 124, 255);
    boule.brillance.valeur = {80};
    boule.position.valeur = {L * 0.77, H * 0.78 - boule.hauteur / 2.0};
    boule.position_z.valeur = {L * 0.05};
    c.calques.prepend(boule);
    Calque texte = nouveauCalque(Genre::Texte, c);
    texte.trois_d = texte.projette_ombres = true;
    texte.texte = tr("Votre texte");
    texte.nom = nomLibre(c, texte.texte);
    texte.taille_texte.valeur = {std::round(H * 0.2)};
    texte.relief.valeur = {std::round(H * 0.045)};
    texte.position.valeur = {L / 2, H * 0.52};
    c.calques.prepend(texte);
    poserEclairage(c, 0);
    poserMouvementCamera(c, 1, QVector3D(float(L / 2), float(H * 0.52), 0), 0, c.duree);
    c.calques[1].rotation_x.valeur = {-14};      // centre de la caméra : vue d'un peu plus haut
}

} // namespace motion
