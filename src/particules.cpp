#include "particules.h"

#include <QColor>
#include <QPainter>

#include <algorithm>
#include <array>
#include <cmath>
#include <execution>
#include <numeric>
#include <vector>

namespace motion {

namespace {

enum Apparence { Doux, Net, Etincelle, Fumee, Flamme, Flocon, Goutte, Confetti, Bokeh, NbApparences };
enum Emetteur { Point, Ligne, Cercle, Rectangle, Pixels };
enum Sol { SansSol, Rebondit, Arrete, Eclabousse };
enum Mode { ParDessus, Seules, Derriere };

// ------------------------------------------------------------------ catalogue

QVector<DescriptionParam> paramsDeBase()
{
    return {
        {"emission", N_("Émission"), {0}, 0, 1, false, {N_("Continue"), N_("Rafale (tout d'un coup)")}},
        {"debit", N_("Particules par seconde (rafale : nombre)"), {60}, 0, 5000},
        {"debut", N_("Début (secondes)"), {0}, -1000, 1000},
        {"duree_emission", N_("Durée d'émission (0 : sans fin)"), {0}, 0, 1000},
        {"emetteur", N_("Émetteur"), {0}, 0, 4, false,
         {N_("Point"), N_("Ligne"), N_("Cercle"), N_("Rectangle"), N_("Pixels du calque (désintégration)")}},
        {"x", N_("Émetteur : horizontal (%)"), {50}, -200, 300},
        {"y", N_("Émetteur : vertical (%)"), {50}, -200, 300},
        {"largeur", N_("Émetteur : largeur (%)"), {20}, 0, 400},
        {"hauteur", N_("Émetteur : hauteur (%)"), {0}, 0, 400},
        {"profondeur", N_("Profondeur (3D, pixels)"), {0}, 0, 5000},
        {"direction", N_("Direction (0 : vers le haut, 90 : à droite)"), {0}, -360, 360},
        {"ouverture", N_("Ouverture (degrés)"), {60}, 0, 360},
        {"vitesse", N_("Vitesse (pixels / s)"), {300}, 0, 10000},
        {"var_vitesse", N_("Variation de vitesse (%)"), {30}, 0, 100},
        {"heritage", N_("Hérite du mouvement de l'émetteur (%)"), {0}, 0, 200},
        {"gravite", N_("Gravité (négative : monte)"), {300}, -10000, 10000},
        {"vent", N_("Vent"), {0}, -10000, 10000},
        {"frottement", N_("Résistance de l'air"), {0}, 0, 100},
        {"turbulence", N_("Tourbillons : force"), {0}, 0, 5000},
        {"taille_turbulence", N_("Tourbillons : taille"), {200}, 5, 5000},
        {"evolution_turbulence", N_("Tourbillons : évolution"), {0.5}, 0, 20},
        {"sol", N_("Sol"), {0}, 0, 3, false, {N_("Aucun"), N_("Rebondit"), N_("S'arrête"), N_("Éclabousse (pluie)")}},
        {"sol_y", N_("Sol : hauteur (% de l'image)"), {90}, -100, 300},
        {"rebond", N_("Rebond (%)"), {40}, 0, 100},
        {"vie", N_("Durée de vie (secondes)"), {2}, 0.02, 60},
        {"var_vie", N_("Variation de la durée de vie (%)"), {30}, 0, 100},
        {"apparence", N_("Apparence"), {0}, 0, NbApparences - 1, false,
         {N_("Disque doux"), N_("Disque net"), N_("Étincelle"), N_("Fumée"), N_("Flamme"), N_("Flocon"), N_("Goutte"),
          N_("Confetti"), N_("Bokeh (lumière floue)")}},
        {"taille", N_("Taille"), {12}, 0.1, 2000},
        {"var_taille", N_("Variation de taille (%)"), {40}, 0, 100},
        {"taille_fin", N_("Taille en fin de vie (%)"), {100}, 0, 2000},
        {"rotation", N_("Rotation (degrés / s)"), {0}, -3600, 3600},
        {"couleur", N_("Couleur à la naissance"), {255, 255, 255}, 0, 255, true},
        {"couleur_milieu", N_("Couleur au milieu de la vie"), {255, 255, 255}, 0, 255, true},
        {"couleur_fin", N_("Couleur en fin de vie"), {255, 255, 255}, 0, 255, true},
        {"var_couleur", N_("Variation de couleur (%)"), {0}, 0, 100},
        {"couleur_calque", N_("Couleur prise sur le calque"), {0}, 0, 1, false, {N_("Non"), N_("Oui")}},
        {"effacer", N_("Effacer le calque (désintégration)"), {0}, 0, 5, false,
         {N_("Non"), N_("De gauche à droite"), N_("De droite à gauche"), N_("De haut en bas"), N_("De bas en haut"),
          N_("Au hasard")}},
        {"duree_effacement", N_("Durée de l'effacement (secondes)"), {2}, 0.05, 600},
        {"opacite", N_("Opacité"), {100}, 0, 100},
        {"apparition", N_("Apparition (% de la vie)"), {5}, 0, 100},
        {"fondu", N_("Disparition (% de la vie)"), {40}, 0, 100},
        {"scintillement", N_("Scintillement (%)"), {0}, 0, 100},
        {"lumiere", N_("Lumière à la naissance (%)"), {0}, 0, 100},
        {"lumiere_fin", N_("Lumière en fin de vie (%)"), {0}, 0, 100},
        {"halo", N_("Halo : force"), {0}, 0, 400},
        {"halo_rayon", N_("Halo : rayon"), {20}, 0, 500},
        {"flou_mouvement", N_("Flou de mouvement (%)"), {50}, 0, 400},
        {"mode", N_("Mode"), {0}, 0, 2, false,
         {N_("Par-dessus le calque"), N_("Seulement les particules"), N_("Derrière le calque")}},
        {"graine", N_("Variante"), {1}, 1, 1000},
    };
}

DescriptionEffet modele(const char *type, const char *nom, std::initializer_list<std::pair<const char *, QVector<double>>> v)
{
    DescriptionEffet d{QString::fromLatin1(type), nom, N_("Particules"), paramsDeBase()};
    for (const auto &[id, val] : v) {
        bool trouve = false;
        for (DescriptionParam &p : d.params)
            if (p.id == QLatin1String(id)) {
                p.defaut = val;
                trouve = true;
            }
        Q_ASSERT(trouve);
    }
    return d;
}

} // namespace

QVector<DescriptionEffet> effetsParticules()
{
    return {
        modele("particules", N_("Particules (réglage libre)"), {}),
        // flammes seules (le modèle « Feu » y ajoute la fumée et les braises)
        modele("particules_feu", N_("Feu"),
               {{"debit", {150}}, {"debut", {-1.5}}, {"emetteur", {1}}, {"y", {80}}, {"largeur", {10}}, {"ouverture", {22}},
                {"vitesse", {140}}, {"var_vitesse", {45}}, {"gravite", {-330}}, {"frottement", {30}}, {"turbulence", {170}},
                {"taille_turbulence", {140}}, {"evolution_turbulence", {2}}, {"vie", {1.3}}, {"var_vie", {40}},
                {"apparence", {Flamme}}, {"taille", {105}}, {"var_taille", {40}}, {"taille_fin", {30}}, {"rotation", {40}},
                {"couleur", {255, 214, 120}}, {"couleur_milieu", {255, 120, 25}}, {"couleur_fin", {130, 30, 8}},
                {"opacite", {70}}, {"apparition", {10}}, {"fondu", {55}}, {"scintillement", {35}}, {"lumiere", {85}},
                {"lumiere_fin", {40}}, {"halo", {60}}, {"halo_rayon", {55}}, {"flou_mouvement", {0}}}),
        modele("particules_fumee", N_("Fumée"),
               {{"debit", {28}}, {"debut", {-7}}, {"y", {85}}, {"ouverture", {20}}, {"vitesse", {120}}, {"var_vitesse", {40}},
                {"gravite", {-210}}, {"frottement", {20}}, {"turbulence", {70}}, {"taille_turbulence", {220}},
                {"evolution_turbulence", {0.35}}, {"vie", {6.5}}, {"var_vie", {30}}, {"apparence", {Fumee}},
                {"taille", {50}}, {"var_taille", {40}}, {"taille_fin", {1000}}, {"rotation", {14}},
                {"couleur", {190, 190, 195}}, {"couleur_milieu", {150, 150, 156}}, {"couleur_fin", {120, 120, 126}},
                {"var_couleur", {6}}, {"opacite", {24}}, {"apparition", {15}}, {"fondu", {60}}, {"flou_mouvement", {0}}}),
        modele("particules_etincelles", N_("Étincelles"),
               {{"debit", {120}}, {"debut", {-1.5}}, {"y", {60}}, {"ouverture", {70}}, {"vitesse", {650}}, {"var_vitesse", {45}},
                {"gravite", {900}}, {"frottement", {8}}, {"vie", {1.4}}, {"var_vie", {50}}, {"apparence", {Etincelle}},
                {"taille", {6}}, {"var_taille", {50}}, {"taille_fin", {35}}, {"couleur", {255, 255, 230}},
                {"couleur_milieu", {255, 190, 80}}, {"couleur_fin", {255, 70, 20}}, {"fondu", {40}},
                {"scintillement", {40}}, {"lumiere", {100}}, {"lumiere_fin", {100}}, {"halo", {160}}, {"halo_rayon", {10}},
                {"flou_mouvement", {140}}, {"sol", {Rebondit}}, {"sol_y", {92}}, {"rebond", {35}}}),
        // débris lumineux (le modèle « Explosion » y ajoute l'éclair, la boule de feu et la fumée)
        modele("particules_explosion", N_("Explosion"),
               {{"emission", {1}}, {"debit", {450}}, {"debut", {0.5}}, {"ouverture", {360}}, {"vitesse", {1500}},
                {"var_vitesse", {70}}, {"frottement", {65}}, {"gravite", {350}}, {"turbulence", {60}},
                {"evolution_turbulence", {1}}, {"vie", {1.8}}, {"var_vie", {50}}, {"apparence", {Etincelle}},
                {"taille", {6}}, {"var_taille", {60}}, {"taille_fin", {25}}, {"couleur", {255, 255, 235}},
                {"couleur_milieu", {255, 170, 60}}, {"couleur_fin", {200, 40, 10}}, {"apparition", {0}},
                {"scintillement", {30}}, {"lumiere", {100}}, {"lumiere_fin", {90}}, {"halo", {120}},
                {"halo_rayon", {14}}, {"flou_mouvement", {120}}, {"profondeur", {400}}}),
        modele("particules_neige", N_("Neige"),
               {{"debit", {80}}, {"debut", {-22}}, {"emetteur", {3}}, {"y", {-8}}, {"largeur", {130}}, {"direction", {180}},
                {"ouverture", {20}}, {"vitesse", {60}}, {"var_vitesse", {40}}, {"gravite", {150}}, {"frottement", {40}},
                {"vent", {40}}, {"turbulence", {55}}, {"taille_turbulence", {260}}, {"evolution_turbulence", {0.3}},
                {"vie", {22}}, {"var_vie", {10}}, {"apparence", {Flocon}}, {"taille", {9}}, {"var_taille", {60}},
                {"opacite", {92}}, {"apparition", {3}}, {"fondu", {6}}, {"profondeur", {1500}}, {"flou_mouvement", {20}}}),
        modele("particules_pluie", N_("Pluie"),
               {{"debit", {650}}, {"debut", {-2}}, {"emetteur", {3}}, {"y", {-8}}, {"largeur", {140}}, {"direction", {188}},
                {"ouverture", {2}}, {"vitesse", {1800}}, {"var_vitesse", {15}}, {"gravite", {1500}}, {"vie", {1.3}},
                {"var_vie", {5}}, {"apparence", {Goutte}}, {"taille", {2.6}}, {"var_taille", {40}},
                {"couleur", {215, 225, 240}}, {"couleur_milieu", {215, 225, 240}}, {"couleur_fin", {215, 225, 240}},
                {"opacite", {50}}, {"apparition", {0}}, {"fondu", {0}}, {"flou_mouvement", {250}}, {"sol", {Eclabousse}},
                {"sol_y", {95}}, {"profondeur", {1200}}}),
        modele("particules_magie", N_("Poussière magique"),
               {{"debit", {90}}, {"debut", {-2}}, {"emetteur", {2}}, {"largeur", {15}}, {"ouverture", {360}}, {"vitesse", {60}},
                {"var_vitesse", {60}}, {"gravite", {-30}}, {"frottement", {40}}, {"turbulence", {120}},
                {"taille_turbulence", {150}}, {"evolution_turbulence", {1}}, {"vie", {2.5}}, {"var_vie", {50}},
                {"apparence", {Bokeh}}, {"taille", {10}}, {"var_taille", {70}}, {"taille_fin", {20}},
                {"couleur", {255, 240, 200}}, {"couleur_milieu", {185, 140, 255}}, {"couleur_fin", {90, 160, 255}},
                {"scintillement", {60}}, {"lumiere", {100}}, {"lumiere_fin", {100}}, {"halo", {150}},
                {"halo_rayon", {18}}, {"profondeur", {600}}}),
        modele("particules_confettis", N_("Confettis"),
               {{"emission", {1}}, {"debit", {280}}, {"debut", {0.3}}, {"y", {104}}, {"ouverture", {45}},
                {"vitesse", {2600}}, {"var_vitesse", {35}}, {"gravite", {700}}, {"frottement", {65}}, {"turbulence", {220}},
                {"taille_turbulence", {180}}, {"evolution_turbulence", {1}}, {"vie", {6}}, {"var_vie", {20}},
                {"apparence", {Confetti}}, {"taille", {18}}, {"var_taille", {30}}, {"rotation", {400}},
                {"couleur", {235, 110, 125}}, {"couleur_milieu", {235, 110, 125}}, {"couleur_fin", {235, 110, 125}},
                {"var_couleur", {100}}, {"apparition", {0}}, {"fondu", {12}}, {"profondeur", {500}}, {"flou_mouvement", {30}}}),
        modele("particules_desintegration", N_("Désintégration (le calque part en poussière)"),
               {{"debit", {6000}}, {"debut", {0.5}}, {"duree_emission", {2.2}}, {"emetteur", {Pixels}}, {"couleur_calque", {1}},
                {"effacer", {1}}, {"duree_effacement", {2}}, {"direction", {70}}, {"ouverture", {70}}, {"vitesse", {110}},
                {"var_vitesse", {80}}, {"vent", {220}}, {"gravite", {-60}}, {"turbulence", {220}}, {"taille_turbulence", {110}},
                {"evolution_turbulence", {1}}, {"vie", {2.2}}, {"var_vie", {50}}, {"taille", {3}}, {"var_taille", {60}},
                {"taille_fin", {15}}, {"apparition", {0}}, {"fondu", {70}}, {"flou_mouvement", {30}}, {"halo", {30}},
                {"halo_rayon", {6}}}),
    };
}

namespace {
Effet avec(const char *type, std::initializer_list<std::pair<const char *, QVector<double>>> v)
{
    Effet e = nouvelEffet(QString::fromLatin1(type));
    for (const auto &[id, val] : v)
        if (Propriete *p = e.param(QString::fromLatin1(id)))
            p->valeur = val;
    return e;
}
} // namespace

QVector<Effet> nouveauxEffets(const QString &type)
{
    // modèles complets : plusieurs systèmes posés ensemble, du dessous au-dessus
    if (type == QLatin1String("particules_feu"))
        return {avec("particules_fumee", {{"y", {66}}, {"debit", {16}}, {"debut", {-6}}, {"vie", {5}}, {"gravite", {-80}},
                                          {"taille", {110}}, {"taille_fin", {520}}, {"opacite", {28}},
                                          {"couleur", {70, 66, 64}}, {"couleur_milieu", {88, 86, 86}}, {"couleur_fin", {110, 110, 114}}}),
                nouvelEffet(type),
                avec("particules_etincelles", {{"y", {78}}, {"debit", {16}}, {"debut", {-3}}, {"ouverture", {40}}, {"vitesse", {220}},
                                               {"var_vitesse", {60}}, {"gravite", {-160}}, {"frottement", {20}}, {"turbulence", {170}},
                                               {"taille_turbulence", {120}}, {"evolution_turbulence", {1.5}}, {"vie", {2.4}},
                                               {"taille", {3.5}}, {"sol", {0}}, {"couleur", {255, 225, 150}},
                                               {"couleur_milieu", {255, 130, 40}}, {"couleur_fin", {200, 50, 10}},
                                               {"flou_mouvement", {60}}, {"halo", {90}}, {"halo_rayon", {8}}, {"scintillement", {60}}})};
    if (type == QLatin1String("particules_explosion"))
        return {avec("particules_fumee", {{"emission", {1}}, {"debit", {70}}, {"debut", {0.55}}, {"y", {50}}, {"ouverture", {360}},
                                          {"vitesse", {650}}, {"var_vitesse", {60}}, {"frottement", {90}}, {"gravite", {-70}},
                                          {"turbulence", {90}}, {"taille_turbulence", {250}}, {"vie", {5}}, {"taille", {170}},
                                          {"taille_fin", {380}}, {"opacite", {55}}, {"apparition", {8}}, {"couleur", {58, 54, 52}},
                                          {"couleur_milieu", {80, 78, 78}}, {"couleur_fin", {105, 105, 108}}}),
                avec("particules_fumee", {{"emission", {1}}, {"debit", {90}}, {"debut", {0.5}}, {"y", {50}}, {"ouverture", {360}},
                                          {"vitesse", {700}}, {"var_vitesse", {50}}, {"frottement", {90}}, {"gravite", {-80}},
                                          {"turbulence", {60}}, {"vie", {1}}, {"var_vie", {30}}, {"taille", {150}}, {"taille_fin", {260}},
                                          {"opacite", {90}}, {"apparition", {0}}, {"fondu", {60}}, {"couleur", {255, 250, 220}},
                                          {"couleur_milieu", {255, 150, 40}}, {"couleur_fin", {120, 30, 10}}, {"lumiere", {100}},
                                          {"lumiere_fin", {20}}, {"halo", {80}}, {"halo_rayon", {60}}}),
                nouvelEffet(type),
                avec("particules", {{"emission", {1}}, {"debit", {1}}, {"debut", {0.5}}, {"vitesse", {0}}, {"gravite", {0}},
                                    {"vie", {0.28}}, {"var_vie", {0}}, {"taille", {700}}, {"var_taille", {0}}, {"taille_fin", {160}},
                                    {"couleur", {255, 240, 210}}, {"couleur_milieu", {255, 200, 140}}, {"couleur_fin", {255, 160, 90}},
                                    {"opacite", {90}}, {"apparition", {0}}, {"fondu", {100}}, {"lumiere", {100}},
                                    {"lumiere_fin", {100}}, {"halo", {100}}, {"halo_rayon", {120}}, {"flou_mouvement", {0}}})};
    return {nouvelEffet(type)};
}

bool estParticules(const QString &type)
{
    return type.startsWith(QLatin1String("particules"));
}

// ------------------------------------------------------------------ calcul

namespace {

uint32_t hacher(uint32_t a, uint32_t b, uint32_t c)
{
    uint32_t h = a * 374761393u + b * 668265263u + c * 2246822519u + 0x9e3779b9u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    h *= 2246822519u;
    return h ^ (h >> 13);
}
double au_hasard(uint32_t i, uint32_t k, uint32_t g)
{
    return (hacher(i, k, g) & 0xffffff) / double(0x1000000);
}

// bruit de gradient 3D (Perlin), fixe
struct Bruit {
    int p[512];
    Bruit()
    {
        uint32_t x = 2463534242u;
        for (int i = 0; i < 256; ++i)
            p[i] = i;
        for (int i = 255; i > 0; --i) {
            x ^= x << 13;
            x ^= x >> 17;
            x ^= x << 5;
            std::swap(p[i], p[int(x % uint32_t(i + 1))]);
        }
        for (int i = 0; i < 256; ++i)
            p[256 + i] = p[i];
    }
    static double lisse(double t) { return t * t * t * (t * (t * 6 - 15) + 10); }
    static double grad(int h, double x, double y, double z)
    {
        h &= 15;
        const double u = h < 8 ? x : y, v = h < 4 ? y : (h == 12 || h == 14 ? x : z);
        return ((h & 1) ? -u : u) + ((h & 2) ? -v : v);
    }
    double operator()(double x, double y, double z) const
    {
        const double fx = std::floor(x), fy = std::floor(y), fz = std::floor(z);
        const int X = int(fx) & 255, Y = int(fy) & 255, Z = int(fz) & 255;
        x -= fx;
        y -= fy;
        z -= fz;
        const double u = lisse(x), v = lisse(y), w = lisse(z);
        const int A = p[X] + Y, AA = p[A] + Z, AB = p[A + 1] + Z, B = p[X + 1] + Y, BA = p[B] + Z, BB = p[B + 1] + Z;
        auto L = [](double t, double a, double b) { return a + t * (b - a); };
        return L(w, L(v, L(u, grad(p[AA], x, y, z), grad(p[BA], x - 1, y, z)), L(u, grad(p[AB], x, y - 1, z), grad(p[BB], x - 1, y - 1, z))),
                 L(v, L(u, grad(p[AA + 1], x, y, z - 1), grad(p[BA + 1], x - 1, y, z - 1)),
                   L(u, grad(p[AB + 1], x, y - 1, z - 1), grad(p[BB + 1], x - 1, y - 1, z - 1))));
    }
    double fractal(double x, double y, double z, int oct) const
    {
        double s = 0, a = 1, tot = 0;
        for (int o = 0; o < oct; ++o) {
            s += (*this)(x, y, z + o * 13.7) * a;
            tot += a;
            a *= 0.5;
            x *= 2;
            y *= 2;
        }
        return s / tot;
    }
};
const Bruit &bruit()
{
    static const Bruit b;
    return b;
}

// ---- textures (transparence seule, 64 × 64, de -1 à 1) : fumée et flammes en plusieurs variantes
constexpr int TT = 64;
struct Texture {
    std::array<float, TT * TT> a{};
    float lire(double u, double v) const     // u, v dans -1..1 ; dehors : 0
    {
        const double x = (u + 1) * 0.5 * (TT - 1), y = (v + 1) * 0.5 * (TT - 1);
        if (x < 0 || y < 0 || x > TT - 1 || y > TT - 1)
            return 0;
        const int x0 = std::min(int(x), TT - 2), y0 = std::min(int(y), TT - 2);
        const double fx = x - x0, fy = y - y0;
        const float *l = a.data() + y0 * TT + x0;
        return float((l[0] * (1 - fx) + l[1] * fx) * (1 - fy) + (l[TT] * (1 - fx) + l[TT + 1] * fx) * fy);
    }
};
struct Textures {
    std::array<Texture, 8> fumee;
    std::array<Texture, 6> flamme;
    Textures()
    {
        const Bruit &b = bruit();
        for (int k = 0; k < 8; ++k)
            for (int y = 0; y < TT; ++y)
                for (int x = 0; x < TT; ++x) {
                    const double u = x / double(TT - 1) * 2 - 1, v = y / double(TT - 1) * 2 - 1, r = std::hypot(u, v);
                    // volutes : bruit fractal, bords arrondis et irréguliers
                    const double n = b.fractal(u * 1.6 + k * 7.1, v * 1.6 + k * 3.3, k * 1.9, 5);
                    const double bord = 1 - std::clamp((r - 0.35 - n * 0.35) / 0.55, 0.0, 1.0);
                    const double dens = std::clamp(0.45 + n * 1.6, 0.0, 1.0);
                    fumee[k].a[y * TT + x] = float(bord * bord * (3 - 2 * bord) * (0.35 + 0.65 * dens));
                }
        for (int k = 0; k < 6; ++k)
            for (int y = 0; y < TT; ++y)
                for (int x = 0; x < TT; ++x) {
                    const double u = x / double(TT - 1) * 2 - 1, v = y / double(TT - 1) * 2 - 1;
                    // langue de feu : large en bas, pointue en haut, bords déchirés par le bruit
                    const double h = (1 - v) * 0.5;                    // 0 en bas, 1 en haut
                    const double larg = 0.75 * std::pow(std::max(0.0, 1 - h), 0.7) * (0.35 + 0.65 * std::sin(std::min(1.0, h * 3 + 0.2) * 1.5708));
                    const double n = b.fractal(u * 2.5 + k * 5.3, v * 2.0 + k * 2.9, k * 0.7 + 3, 4);
                    const double d = std::abs(u + n * 0.25 * h) / std::max(0.02, larg);
                    double a = std::clamp(1 - d, 0.0, 1.0);
                    a *= std::clamp((1 - std::abs(v)) * 3, 0.0, 1.0);      // fondu en haut et en bas
                    a *= std::clamp(0.7 + n * 0.8, 0.0, 1.0);
                    flamme[k].a[y * TT + x] = float(a * a * (3 - 2 * a));
                }
    }
};
const Textures &textures()
{
    static const Textures t;
    return t;
}

// ---- une particule prête à dessiner
struct Particule {
    double x = 0, y = 0, z = 0;                // position dans la composition (pixels), profondeur
    double vx = 0, vy = 0;                     // vitesse (pour le flou de mouvement)
    double u = 0;                              // fraction de la vie écoulée
    double taille = 0, rot = 0, retourne = 0;
    float r = 1, g = 1, b = 1, a = 1, lum = 0;
    int variante = 0;
    bool vivante = false;
    // éclaboussure (pluie touchant le sol)
    bool impact = false;
    double ix = 0, iy = 0, depuis = 0;
    uint32_t id = 0;
};

struct Reglage {
    const Effet &e;
    double W, H;
    uint32_t graine;
    double gravite, vent, frottement, turb, tailleTurb, evolTurb, solY, rebond, t;
    int sol;
    bool simple;
    double v(const char *id, double tb, double defaut = 0) const
    {
        const Propriete *p = e.param(QString::fromLatin1(id));
        return p ? p->a1(tb) : defaut;
    }
    QColor c(const char *id, double tb) const
    {
        const Propriete *p = e.param(QString::fromLatin1(id));
        if (!p)
            return Qt::white;
        const auto x = p->a(tb);
        return QColor(std::clamp(int(x.value(0)), 0, 255), std::clamp(int(x.value(1)), 0, 255), std::clamp(int(x.value(2)), 0, 255));
    }
};

// tourbillons : rotationnel d'un bruit (champ sans divergence : la matière tourne sans s'accumuler)
inline void tourbillon(const Reglage &R, double x, double y, double z, double temps, double &fx, double &fy)
{
    const Bruit &b = bruit();
    const double s = R.tailleTurb, X = x / s, Y = y / s, T = temps * R.evolTurb + z / s * 0.37, e = 0.05;
    const double dy = (b(X, Y + e, T) - b(X, Y - e, T)) / (2 * e);
    const double dx = (b(X + e, Y, T) - b(X - e, Y, T)) / (2 * e);
    fx = dy * R.turb;
    fy = -dx * R.turb;
}

double maxParam(const Effet &e, const char *id, double defaut)
{
    const Propriete *p = e.param(QString::fromLatin1(id));
    if (!p)
        return defaut;
    double m = p->valeur.value(0);
    for (const ImageCle &k : p->cles)
        m = std::max(m, k.valeur.value(0));
    return m;
}

struct Pixel {
    float x, y, r, g, b, seuil;
};

// ordre d'effacement d'un point (0 : effacé d'abord, 1 : en dernier) ; bord irrégulier
double seuilEffacement(int sens, double x, double y, double W, double H)
{
    const double n = 0.5 + 0.5 * bruit().fractal(x / 70, y / 70, 9.1, 4);
    double base;
    switch (sens) {
    case 1: base = x / W; break;
    case 2: base = 1 - x / W; break;
    case 3: base = y / H; break;
    case 4: base = 1 - y / H; break;
    default: return std::clamp(n * 1.4 - 0.2, 0.0, 1.0);
    }
    return std::clamp(base * 0.82 + n * 0.18, 0.0, 1.0);
}

} // namespace

void dessinerParticules(QImage &img, const Effet &e, double t, double echelle)
{
    const double W = img.width() / echelle, H = img.height() / echelle;
    Reglage R{e, W, H, 1, 0, 0, 0, 0, 0, 0, 0, 0, t, 0, true};
    R.graine = uint32_t(std::max(1.0, std::round(R.v("graine", t, 1))));
    R.gravite = R.v("gravite", t);
    R.vent = R.v("vent", t);
    R.frottement = R.v("frottement", t) / 100 * 6;
    R.turb = R.v("turbulence", t);
    R.tailleTurb = std::max(5.0, R.v("taille_turbulence", t, 200));
    R.evolTurb = R.v("evolution_turbulence", t, 0.5);
    R.sol = int(std::round(R.v("sol", t)));
    R.solY = R.v("sol_y", t, 90) / 100 * H;
    R.rebond = std::clamp(R.v("rebond", t, 40) / 100, 0.0, 1.0);
    R.simple = R.turb <= 0 && R.frottement <= 0 && R.sol == SansSol;
    const int mode = int(std::round(R.v("mode", t)));
    const bool rafale = R.v("emission", t) >= 0.5;
    const double debut = R.v("debut", t), dureeEm = R.v("duree_emission", t);
    const int emet = int(std::round(R.v("emetteur", t)));
    const bool couleurCalque = R.v("couleur_calque", t) >= 0.5;
    const int apparence = std::clamp(int(std::round(R.v("apparence", t))), 0, NbApparences - 1);
    const int effacer = int(std::round(R.v("effacer", t)));
    const double dureeEff = std::max(0.05, R.v("duree_effacement", t, 2));
    auto front = [&](double tt) { return std::clamp((tt - debut) / dureeEff, 0.0, 1.0) * 1.04 - 0.02; };

    // pixels du calque (émetteur « pixels » ou couleur prise sur le calque)
    std::vector<Pixel> pixels;
    if (emet == Pixels || couleurCalque) {
        const int pas = std::max(1, int(std::sqrt(double(img.width()) * img.height() / 250000.0)));
        for (int y = 0; y < img.height(); y += pas) {
            const QRgb *l = reinterpret_cast<const QRgb *>(img.constScanLine(y));
            for (int x = 0; x < img.width(); x += pas) {
                const int a = qAlpha(l[x]);
                if (a > 100)
                    pixels.push_back({float((x + 0.5) / echelle), float((y + 0.5) / echelle), qRed(l[x]) / float(a),
                                      qGreen(l[x]) / float(a), qBlue(l[x]) / float(a),
                                      float(seuilEffacement(effacer, (x + 0.5) / echelle, (y + 0.5) / echelle, W, H))});
            }
        }
    }

    // effacement : points rangés par seuil ; une particule naît sur le bord qui se défait
    std::vector<int> parSeuil;
    std::vector<int> debutCase(202, 0);
    if (effacer > 0 && !pixels.empty()) {
        for (const Pixel &px : pixels)
            ++debutCase[size_t(std::clamp(int(px.seuil * 200), 0, 199)) + 1];
        for (int k = 1; k < 202; ++k)
            debutCase[size_t(k)] += debutCase[size_t(k - 1)];
        parSeuil.resize(pixels.size());
        std::vector<int> pos(debutCase.begin(), debutCase.end() - 1);
        for (int k = 0; k < int(pixels.size()); ++k)
            parSeuil[size_t(pos[size_t(std::clamp(int(pixels[size_t(k)].seuil * 200), 0, 199))]++)] = k;
    }

    // naissances : des places régulières au débit le plus fort, gardées selon le débit du moment (débit animable
    // sans que les particules déjà nées changent)
    const double vieMax = maxParam(e, "vie", 2) * (1 + maxParam(e, "var_vie", 30) / 100) + 0.3;
    struct Naissance { uint32_t id; double tb; };
    std::vector<Naissance> nes;
    constexpr int MAXI = 40000;
    if (rafale) {
        if (t >= debut && t - debut <= vieMax) {
            const int n = std::min(MAXI, int(std::round(R.v("debit", debut))));
            for (int i = 0; i < n; ++i)
                nes.push_back({uint32_t(i), debut + au_hasard(i, 1, R.graine) * 0.03});
        }
    } else {
        const double rmax = std::clamp(maxParam(e, "debit", 60), 0.0, 5000.0);
        if (rmax > 0 && t >= debut) {
            double fin = t - debut;
            if (dureeEm > 0)
                fin = std::min(fin, dureeEm);
            const long long j0 = std::max(0LL, (long long)std::floor((t - debut - vieMax) * rmax));
            const long long j1 = (long long)std::floor(fin * rmax);
            for (long long j = std::max(j0, j1 - MAXI * 4); j <= j1; ++j) {
                const uint32_t id = uint32_t(j);
                const double tb = debut + (j + au_hasard(id, 1, R.graine)) / rmax;
                if (tb > t || (dureeEm > 0 && tb > debut + dureeEm))
                    continue;
                if (au_hasard(id, 2, R.graine) * rmax >= R.v("debit", tb))
                    continue;
                nes.push_back({id, tb});
                if (nes.size() >= size_t(MAXI))
                    break;
            }
        }
    }

    // vie de chaque particule, calculée en parallèle
    std::vector<Particule> ps(nes.size());
    const Bruit &br = bruit();
    std::vector<size_t> idx(nes.size());
    std::iota(idx.begin(), idx.end(), size_t(0));
    std::for_each(std::execution::par, idx.begin(), idx.end(), [&](size_t n) {
        const uint32_t i = nes[n].id;
        const double tb = nes[n].tb, age = t - tb;
        auto H01 = [&](uint32_t k) { return au_hasard(i, k, R.graine); };
        Particule &P = ps[n];
        P.id = i;
        const double vie = std::max(0.02, R.v("vie", tb, 2) * (1 + (H01(3) * 2 - 1) * R.v("var_vie", tb) / 100));
        if (age < 0 || age > vie + 0.3)
            return;
        // naissance
        const double ex = R.v("x", tb, 50) / 100 * W, ey = R.v("y", tb, 50) / 100 * H;
        const double lx = R.v("largeur", tb) / 100 * W, ly = R.v("hauteur", tb) / 100 * H;
        double x = ex, y = ey;
        float pr = -1, pg = 0, pb = 0;
        switch (emet) {
        case Ligne:
            x += (H01(4) - 0.5) * lx;
            break;
        case Cercle: {
            const double a = H01(4) * 2 * M_PI;
            x += std::cos(a) * lx / 2;
            y += std::sin(a) * lx / 2;
            break;
        }
        case Rectangle:
            x += (H01(4) - 0.5) * lx;
            y += (H01(5) - 0.5) * ly;
            break;
        case Pixels:
            if (pixels.empty())
                return;
            [[fallthrough]];
        default:
            break;
        }
        if (!pixels.empty() && (emet == Pixels || couleurCalque)) {
            size_t k = size_t(H01(6) * pixels.size()) % pixels.size();
            if (effacer > 0 && emet == Pixels) {       // sur le bord qui s'efface à la naissance
                const double f = front(tb);
                const int c1 = std::clamp(int(f * 200), 0, 199), c0 = std::clamp(int((f - 0.04) * 200), 0, 199);
                const int a0 = debutCase[size_t(c0)], a1 = debutCase[size_t(c1) + 1];
                if (a1 <= a0)
                    return;
                k = size_t(parSeuil[size_t(a0 + int(H01(6) * (a1 - a0)) % (a1 - a0))]);
            }
            const Pixel &px = pixels[k];
            if (emet == Pixels) {
                x = px.x;
                y = px.y;
            }
            if (couleurCalque)
                pr = px.r, pg = px.g, pb = px.b;
        }
        const double z = (H01(7) * 2 - 1) * R.v("profondeur", tb);
        const double ang = (R.v("direction", tb) + (H01(8) - 0.5) * R.v("ouverture", tb, 60)) * M_PI / 180;
        const double vit = R.v("vitesse", tb, 300) * std::max(0.0, 1 + (H01(9) * 2 - 1) * R.v("var_vitesse", tb, 30) / 100);
        double vx = std::sin(ang) * vit, vy = -std::cos(ang) * vit;
        if (const double her = R.v("heritage", tb) / 100; her != 0) {
            const double d = 0.02;
            vx += her * (R.v("x", tb + d / 2, 50) - R.v("x", tb - d / 2, 50)) / 100 * W / d;
            vy += her * (R.v("y", tb + d / 2, 50) - R.v("y", tb - d / 2, 50)) / 100 * H / d;
        }
        // mouvement jusqu'à maintenant
        double fx = 0, fy = 0;
        bool pose = false, touche = false;
        double tImpact = 0, ixx = 0, iyy = 0;
        const double vivant = std::min(age, vie);
        if (R.simple) {
            x += vx * vivant + 0.5 * R.vent * vivant * vivant;
            y += vy * vivant + 0.5 * R.gravite * vivant * vivant;
            vx += R.vent * vivant;
            vy += R.gravite * vivant;
        } else {
            const int n = std::clamp(int(std::ceil(vivant * 30)), 1, 900);
            const double dt = vivant / n, amort = std::exp(-R.frottement * dt);
            for (int s = 0; s < n && !pose && !touche; ++s) {
                vx = (vx + R.vent * dt) * amort;
                vy = (vy + R.gravite * dt) * amort;
                if (R.turb > 0)
                    tourbillon(R, x, y, z, tb + s * dt, fx, fy);
                x += (vx + fx) * dt;
                y += (vy + fy) * dt;
                if (R.sol != SansSol && y > R.solY && vy + fy > 0) {
                    if (R.sol == Rebondit) {
                        y = R.solY - (y - R.solY) * R.rebond;
                        vy = -std::abs(vy) * R.rebond;
                        vx *= 0.8;
                        if (std::abs(vy) < 20)
                            pose = true, vy = 0, y = R.solY;
                    } else if (R.sol == Arrete) {
                        y = R.solY;
                        vx = vy = 0;
                        pose = true;
                    } else {
                        touche = true;
                        tImpact = (s + 1) * dt;
                        ixx = x;
                        iyy = R.solY;
                    }
                }
            }
            if (pose)
                fx = fy = 0;
        }
        if (touche) {                               // la goutte a touché le sol : éclaboussure pendant 0,25 s
            P.impact = true;
            P.ix = ixx;
            P.iy = iyy;
            P.depuis = age - tImpact;
            P.z = z;
            if (P.depuis > 0.25)
                return;
        } else if (age > vie) {
            return;
        }
        P.vivante = true;
        P.x = x;
        P.y = y;
        P.z = z;
        P.vx = vx + fx;
        P.vy = vy + fy;
        P.u = std::clamp(age / vie, 0.0, 1.0);
        const double u = P.u;
        P.taille = R.v("taille", tb, 12) * std::max(0.05, 1 + (H01(10) * 2 - 1) * R.v("var_taille", tb, 40) / 100) *
                   (1 + (R.v("taille_fin", t, 100) / 100 - 1) * u);
        const double spin = R.v("rotation", tb) * (0.5 + H01(11)) * (H01(12) < 0.5 ? -1 : 1);
        P.rot = H01(13) * 2 * M_PI + spin * M_PI / 180 * age;
        P.retourne = H01(14) * M_PI + (2 + H01(15) * 4) * 2 * M_PI * age * (std::abs(R.v("rotation", tb)) > 0 ? 1 : 0);
        P.variante = int(H01(16) * 8);
        // couleur au fil de la vie
        QColor c0 = R.c("couleur", tb), c1 = R.c("couleur_milieu", tb), c2 = R.c("couleur_fin", tb);
        double r, g, b;
        if (u < 0.5) {
            const double k = u * 2;
            r = c0.redF() + (c1.redF() - c0.redF()) * k;
            g = c0.greenF() + (c1.greenF() - c0.greenF()) * k;
            b = c0.blueF() + (c1.blueF() - c0.blueF()) * k;
        } else {
            const double k = (u - 0.5) * 2;
            r = c1.redF() + (c2.redF() - c1.redF()) * k;
            g = c1.greenF() + (c2.greenF() - c1.greenF()) * k;
            b = c1.blueF() + (c2.blueF() - c1.blueF()) * k;
        }
        if (pr >= 0)
            r = pr, g = pg, b = pb;
        if (const double vc = R.v("var_couleur", tb); vc > 0) {
            QColor q = QColor::fromRgbF(float(std::clamp(r, 0.0, 1.0)), float(std::clamp(g, 0.0, 1.0)), float(std::clamp(b, 0.0, 1.0)));
            float h, s, l, a;
            q.getHslF(&h, &s, &l, &a);
            h = float(std::fmod((h < 0 ? 0 : h) + (H01(17) * 2 - 1) * vc / 100 * 0.5 + 2.0, 1.0));
            l = float(std::clamp(l + (H01(18) * 2 - 1) * vc / 100 * 0.15, 0.0, 1.0));
            q = QColor::fromHslF(h, s, l);
            r = q.redF(), g = q.greenF(), b = q.blueF();
        }
        P.r = float(r), P.g = float(g), P.b = float(b);
        // transparence : apparition, disparition, scintillement
        double a = R.v("opacite", tb, 100) / 100;
        const double app = R.v("apparition", tb, 5) / 100, fon = R.v("fondu", tb, 40) / 100;
        if (app > 0 && u < app)
            a *= u / app;
        if (fon > 0 && u > 1 - fon)
            a *= (1 - u) / fon;
        if (const double sc = R.v("scintillement", tb) / 100; sc > 0)
            a *= 1 - sc * (0.5 + 0.5 * br(i * 0.731, age * 14, 5.5));
        P.a = float(std::clamp(a, 0.0, 1.0));
        P.lum = float(std::clamp((R.v("lumiere", tb) + (R.v("lumiere_fin", tb) - R.v("lumiere", tb)) * u) / 100, 0.0, 1.0));
    });

    // ordre de dessin : du plus loin au plus proche, puis du plus vieux au plus jeune
    std::vector<const Particule *> ordre;
    ordre.reserve(ps.size());
    for (const Particule &P : ps)
        if (P.vivante || P.impact)
            ordre.push_back(&P);
    std::stable_sort(ordre.begin(), ordre.end(), [](const Particule *a, const Particule *b) {
        if (a->z != b->z)
            return a->z > b->z;
        return a->u > b->u;
    });

    // dessin dans une image en nombres à virgule (prémultipliée)
    // grandes volutes floues (fumée) : calculées à demi-résolution, sans différence visible, quatre fois plus vite
    const double rs = apparence == Fumee ? 0.5 : 1.0, ech = echelle * rs;
    const int w = std::max(1, int(std::ceil(img.width() * rs))), h = std::max(1, int(std::ceil(img.height() * rs)));
    std::vector<float> buf(size_t(w) * h * 4, 0.f);
    const Textures &tx = textures();
    const double focale = std::max(1000.0, maxParam(e, "profondeur", 0) * 1.6), cxv = W / 2, cyv = H / 2;
    const double obtur = R.v("flou_mouvement", t, 50) / 100 * 0.02;     // durée de « pose » (secondes)
    auto poser = [&](double cx, double cy, double rayon, double rot, double lx, double ly, int app, int variante,
                     double retourne, float r, float g, float b, float a, float lum) {
        // cx, cy, rayon, lx, ly en pixels de l'image
        if (a <= 0.002)
            return;
        double L = std::hypot(lx, ly);
        double ux = L > 1e-6 ? lx / L : 1, uy = L > 1e-6 ? ly / L : 0;
        if (rayon < 0.7) {                         // très petit : même lumière sur un point d'un pixel
            a *= float((rayon / 0.7) * (rayon / 0.7));
            rayon = 0.7;
        }
        // traînée : la même lumière étalée ; une petite source vive sature la caméra et reste visible
        const double etale = 2 * rayon / (2 * rayon + L);
        a *= float(app == Etincelle || app == Goutte ? std::pow(etale, 0.4) : etale);
        const double haut = app == Flamme ? 1.8 : 1.0;   // une flamme est plus haute que large
        const double ext = rayon * haut + L / 2 + 1;
        const int x0 = std::max(0, int(std::floor(cx - ext))), x1 = std::min(w - 1, int(std::ceil(cx + ext)));
        const int y0 = std::max(0, int(std::floor(cy - ext))), y1 = std::min(h - 1, int(std::ceil(cy + ext)));
        if (x0 > x1 || y0 > y1)
            return;
        const double cr = std::cos(-rot), sr = std::sin(-rot);
        const double flip = std::max(0.06, std::abs(std::cos(retourne)));
        const float ombre = app == Confetti ? float(0.55 + 0.45 * std::abs(std::cos(retourne))) : 1.f;
        const double aa = 1.2 / rayon;             // bord net : un peu plus d'un pixel
        for (int y = y0; y <= y1; ++y) {
            float *l = buf.data() + (size_t(y) * w + x0) * 4;
            for (int x = x0; x <= x1; ++x, l += 4) {
                double dx = x + 0.5 - cx, dy = y + 0.5 - cy;
                if (L > 0) {                       // traînée : le point le plus proche sur le segment parcouru
                    const double s = std::clamp(dx * ux + dy * uy, -L / 2, L / 2);
                    dx -= ux * s;
                    dy -= uy * s;
                }
                double u = (dx * cr - dy * sr) / rayon, v = (dx * sr + dy * cr) / rayon;
                if (haut != 1.0)
                    v /= haut;
                double al;
                float eclaire = 1.f;
                switch (app) {
                case Net: {
                    const double d = std::hypot(u, v);
                    al = std::clamp((1 - d) / aa + 0.5, 0.0, 1.0);
                    break;
                }
                case Etincelle:
                case Goutte: {
                    const double d2 = u * u + v * v;
                    al = d2 > 4 ? 0 : std::exp(-d2 * 3.0);
                    break;
                }
                case Fumee: {
                    const Texture &T = tx.fumee[size_t(variante) % 8];
                    al = T.lire(u, v);
                    if (al > 0) {                  // lumière venant d'en haut : le dessus des volutes plus clair
                        const double hu = -sr * 0.2, hv = -cr * 0.2;   // « vers le haut de l'écran », dans la texture
                        const double dessus = T.lire(u + hu, v + hv);
                        eclaire = float(std::clamp(0.82 + (al - dessus) * 1.8 - dy / rayon * 0.08, 0.45, 1.3));
                    }
                    break;
                }
                case Flamme:
                    al = tx.flamme[size_t(variante) % 6].lire(u, v);
                    break;
                case Flocon: {
                    const double d = std::hypot(u, v);
                    al = std::clamp((1 - d) / std::max(aa, 0.35) + 0.2, 0.0, 1.0);
                    al = al * al * (3 - 2 * al);
                    break;
                }
                case Confetti: {
                    const double uu = u / flip;
                    al = std::clamp((1 - std::abs(uu)) / (aa / flip) + 0.5, 0.0, 1.0) *
                         std::clamp((0.55 - std::abs(v)) / aa + 0.5, 0.0, 1.0);
                    break;
                }
                case Bokeh: {
                    const double d = std::hypot(u, v);
                    const double bord = std::clamp((1 - d) / std::max(aa, 0.08) + 0.5, 0.0, 1.0);
                    al = bord * (0.55 + 0.45 * std::clamp((d - 0.6) / 0.35, 0.0, 1.0));
                    break;
                }
                default: {                         // disque doux
                    const double d2 = u * u + v * v;
                    al = d2 > 1 ? 0 : (1 - d2) * (1 - d2);
                    break;
                }
                }
                if (al <= 0)
                    continue;
                const float A = float(al) * a;
                const float garde = 1 - A * (1 - lum);   // lumière : s'ajoute ; sinon : recouvre
                const float k = ombre * eclaire * A;
                l[0] = std::min(r * k, 1.f) + l[0] * garde;
                l[1] = std::min(g * k, 1.f) + l[1] * garde;
                l[2] = std::min(b * k, 1.f) + l[2] * garde;
                l[3] = A + l[3] * (1 - A);
            }
        }
    };

    for (const Particule *P : ordre) {
        const double f = focale / std::max(50.0, focale + P->z);
        auto ecran = [&](double x, double y, double &sx, double &sy) {
            sx = (cxv + (x - cxv) * f) * ech;
            sy = (cyv + (y - cyv) * f) * ech;
        };
        if (P->impact && !P->vivante) {
            // éclaboussure : quelques gouttelettes projetées, une couronne qui s'étale
            const double tau = P->depuis, k = 1 - tau / 0.25;
            for (int j = 0; j < 5; ++j) {
                const double ang = (au_hasard(P->id, 40 + j, R.graine) - 0.5) * 2.4;
                const double v = 120 + au_hasard(P->id, 50 + j, R.graine) * 260;
                const double x = P->ix + std::sin(ang) * v * tau, y = P->iy - std::cos(ang) * v * tau + 0.5 * 1800 * tau * tau;
                double sx, sy;
                ecran(x, std::min(y, P->iy), sx, sy);
                poser(sx, sy, 0.9 * f * ech, 0, 0, 0, Doux, 0, 0, 0.85f, 0.88f, 0.95f, float(0.6 * k), 0);
            }
            continue;
        }
        double sx, sy;
        ecran(P->x, P->y, sx, sy);
        const double rayon = P->taille / 2 * f * ech;
        double lx = P->vx * obtur * f * ech, ly = P->vy * obtur * f * ech;
        int app = apparence;
        if (app == Flamme || app == Fumee || app == Confetti || app == Bokeh)
            lx *= 0.4, ly *= 0.4;                  // grandes formes : traînée plus courte
        double rot = P->rot;
        if (app == Flamme)                         // une flamme pointe vers le haut, à peine penchée
            rot = std::sin(P->rot) * 0.25;
        float a = P->a;
        double ray = rayon;
        if (f < 1)                                 // au loin : un peu d'air entre l'œil et la particule
            a *= float(0.45 + 0.55 * f);
        if (f > 1.45 && (app == Flocon || app == Doux || app == Bokeh || app == Net)) {
            // trop près pour la mise au point : grand et flou, plus transparent
            ray *= 1 + (f - 1.45) * 0.6;
            a *= float(1 / (1 + (f - 1.45) * 1.5));
            app = Doux;
        }
        poser(sx, sy, ray, rot, lx, ly, app, P->variante, P->retourne, P->r, P->g, P->b, a, P->lum);
    }

    if (effacer > 0) {
        const double f = front(t);
        if (f > -0.02) {
            const int ww = img.width(), hh = img.height();
            for (int y = 0; y < hh; ++y) {
                QRgb *l = reinterpret_cast<QRgb *>(img.scanLine(y));
                for (int x = 0; x < ww; ++x) {
                    if (!qAlpha(l[x]))
                        continue;
                    const double s0 = seuilEffacement(effacer, (x + 0.5) / echelle, (y + 0.5) / echelle, W, H);
                    const double garde = std::clamp((s0 - f) / 0.015, 0.0, 1.0);
                    if (garde >= 1)
                        continue;
                    const int k = int(garde * 256);
                    l[x] = qRgba(qRed(l[x]) * k >> 8, qGreen(l[x]) * k >> 8, qBlue(l[x]) * k >> 8, qAlpha(l[x]) * k >> 8);
                }
            }
        }
    }

    // vers une image 8 bits (la lumière additive peut dépasser : la transparence suit)
    QImage part(w, h, QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < h; ++y) {
        QRgb *l = reinterpret_cast<QRgb *>(part.scanLine(y));
        const float *s = buf.data() + size_t(y) * w * 4;
        for (int x = 0; x < w; ++x, s += 4) {
            const float r = std::min(1.f, s[0]), g = std::min(1.f, s[1]), b = std::min(1.f, s[2]);
            const float a = std::min(1.f, std::max({s[3], r, g, b}));
            l[x] = qRgba(int(r * 255 + 0.5f), int(g * 255 + 0.5f), int(b * 255 + 0.5f), int(a * 255 + 0.5f));
        }
    }
    if (rs != 1.0)
        part = part.scaled(img.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    // halo : la lumière des particules diffusée autour
    if (const double force = R.v("halo", t) / 100; force > 0) {
        QImage halo = part;
        const double rayon = R.v("halo_rayon", t, 20) * echelle;
        flouter(halo, rayon, rayon);
        QPainter q(&part);
        q.setCompositionMode(QPainter::CompositionMode_Plus);
        for (double f = force; f > 0; f -= 1) {
            q.setOpacity(std::min(1.0, f));
            q.drawImage(0, 0, halo);
        }
    }
    if (mode == Seules) {
        img = part;
    } else if (mode == Derriere) {
        QPainter q(&part);
        q.drawImage(0, 0, img);
        q.end();
        img = part;
    } else {
        QPainter q(&img);
        q.drawImage(0, 0, part);
    }
}

} // namespace motion
