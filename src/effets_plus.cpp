#include "effets_plus.h"

#include "contours.h"

#include <QFont>
#include <QFontMetricsF>
#include <QPainter>
#include <QSet>

#include <algorithm>
#include <cmath>
#include <execution>
#include <numeric>
#include <vector>

namespace motion {

// ------------------------------------------------------------------ catalogue

QVector<DescriptionEffet> effetsPlus()
{
    const DescriptionParam cx{"centre_x", N_("Centre horizontal (%)"), {50}, -100, 200};
    const DescriptionParam cy{"centre_y", N_("Centre vertical (%)"), {50}, -100, 200};
    const DescriptionParam variante{"variante", N_("Variante"), {1}, 1, 1000};
    const DescriptionParam opacite{"opacite", N_("Opacité"), {100}, 0, 100};
    return {
        {"nettete", N_("Netteté"), N_("Flou et netteté"),
         {{"force", N_("Force"), {100}, 0, 500}, {"rayon", N_("Rayon"), {2}, 0.3, 100}, {"seuil", N_("Seuil (laisser les petits détails)"), {0}, 0, 100}}},
        {"flou_objectif", N_("Flou d'objectif (points lumineux)"), N_("Flou et netteté"),
         {{"rayon", N_("Rayon"), {14}, 0, 200}, {"lumieres", N_("Points lumineux"), {60}, 0, 400},
          {"forme", N_("Forme du diaphragme"), {0}, 0, 1, false, {N_("Rond"), N_("Hexagone")}}}},
        {"diorama", N_("Diorama (effet maquette)"), N_("Flou et netteté"),
         {{"centre_y", N_("Centre vertical (%)"), {55}, -100, 200}, {"nette", N_("Hauteur nette (%)"), {18}, 0, 200},
          {"transition", N_("Passage au flou (%)"), {30}, 1, 200}, {"rayon", N_("Rayon"), {14}, 0, 200},
          {"angle", N_("Angle"), {0}, -3600, 3600}, {"saturation", N_("Saturation"), {25}, -100, 100}}},
        {"vieux_film", N_("Vieux film"), N_("Styles"),
         {{"sepia", N_("Sépia"), {80}, 0, 100}, {"rayures", N_("Rayures"), {40}, 0, 100}, {"poussieres", N_("Poussières"), {40}, 0, 100},
          {"papillotement", N_("Papillotement"), {30}, 0, 100}, {"tremblement", N_("Image qui saute"), {4}, 0, 200},
          {"grain", N_("Grain"), {25}, 0, 100}, {"vignette", N_("Vignette"), {50}, 0, 100},
          {"cadence", N_("Images par seconde"), {16}, 1, 60}, variante}},
        {"cassette", N_("Cassette vidéo"), N_("Styles"),
         {{"couleurs", N_("Couleurs séparées"), {6}, 0, 200}, {"bavure", N_("Couleurs qui bavent"), {14}, 0, 200},
          {"ondulation", N_("Lignes qui ondulent"), {3}, 0, 200}, {"parasites", N_("Parasites"), {40}, 0, 100},
          {"bande", N_("Bande abîmée"), {60}, 0, 100}, {"lignes", N_("Lignes de l'écran"), {25}, 0, 100}, variante}},
        {"cathodique", N_("Écran cathodique"), N_("Styles"),
         {{"courbure", N_("Courbure"), {20}, 0, 100}, {"lignes", N_("Lignes de l'écran"), {40}, 0, 100},
          {"taille", N_("Hauteur des lignes"), {4}, 1, 100}, {"trame", N_("Points rouges, verts, bleus"), {30}, 0, 100},
          {"lueur", N_("Lueur"), {30}, 0, 200}, {"vignette", N_("Vignette"), {40}, 0, 100},
          {"papillotement", N_("Papillotement"), {10}, 0, 100}}},
        {"hologramme", N_("Hologramme"), N_("Styles"),
         {{"couleur", N_("Couleur"), {70, 200, 255}, 0, 255, true}, {"lignes", N_("Lignes de l'écran"), {50}, 0, 100},
          {"taille", N_("Hauteur des lignes"), {6}, 1, 200}, {"vitesse", N_("Vitesse des lignes"), {40}, -5000, 5000},
          {"coupures", N_("Coupures"), {30}, 0, 100}, {"scintillement", N_("Scintillement"), {20}, 0, 100},
          {"lueur", N_("Lueur"), {60}, 0, 400}, {"opacite", N_("Opacité"), {80}, 0, 100}, variante}},
        {"aquarelle", N_("Aquarelle"), N_("Styles"),
         {{"taille", N_("Taille des taches"), {8}, 1, 200}, {"bords", N_("Bords plus foncés"), {60}, 0, 200},
          {"papier", N_("Grain du papier"), {40}, 0, 100}, {"delave", N_("Couleurs délavées"), {25}, 0, 100}, variante}},
        {"crayon", N_("Dessin au crayon"), N_("Styles"),
         {{"taille", N_("Taille des traits"), {6}, 0.5, 100}, {"force", N_("Force"), {100}, 0, 300},
          {"hachures", N_("Hachures"), {40}, 0, 100}, {"couleurs", N_("Garder les couleurs (%)"), {0}, 0, 100},
          {"papier", N_("Couleur du papier"), {250, 248, 240}, 0, 255, true},
          {"cadence", N_("Traits qui bougent (fois par seconde)"), {0}, 0, 60}, variante}},
        {"bande_dessinee", N_("Bande dessinée"), N_("Styles"),
         {{"niveaux", N_("Nombre de tons"), {5}, 2, 32}, {"contours", N_("Traits noirs"), {100}, 0, 300},
          {"epaisseur", N_("Épaisseur des traits"), {2}, 0.5, 50}, {"lissage", N_("Aplats plus grands"), {3}, 0, 50},
          {"saturation", N_("Saturation"), {40}, -100, 200}}},
        {"posteriser", N_("Postériser (peu de couleurs)"), N_("Couleurs"),
         {{"niveaux", N_("Nombre de tons"), {4}, 2, 64}, {"force", N_("Force"), {100}, 0, 100}}},
        {"traits", N_("Contours de l'image (dessin au trait)"), N_("Styles"),
         {{"epaisseur", N_("Épaisseur des traits"), {1.5}, 0.5, 50}, {"force", N_("Force"), {200}, 0, 1000},
          {"genre", N_("Genre"), {0}, 0, 2, false, {N_("Traits de couleur sur noir"), N_("Traits noirs sur blanc"), N_("Traits seuls (fond transparent)")}},
          {"couleur", N_("Couleur"), {255, 255, 255}, 0, 255, true}, {"origine", N_("Couleurs de l'image (%)"), {0}, 0, 100}}},
        {"eclat_clair", N_("Lueur des zones claires"), N_("Styles"),
         {{"rayon", N_("Rayon"), {60}, 0, 1000}, {"intensite", N_("Intensité"), {100}, 0, 2000},
          {"seuil", N_("Seuil de lumière"), {60}, 0, 100},
          {"source", N_("Couleurs de la lueur"), {0}, 0, 1, false, {N_("Couleurs de l'image"), N_("Couleur choisie")}},
          {"couleur", N_("Couleur"), {255, 140, 50}, 0, 255, true}}},
        {"cylindre", N_("Cylindre, anneau de texte"), N_("Distorsion"),
         {{"copies", N_("Nombre de copies"), {3}, 1, 60}, {"espace", N_("Espace entre les copies"), {60}, 0, 10000},
          {"rotation", N_("Rotation"), {0}, -100000, 100000}, {"inclinaison", N_("Inclinaison"), {-15}, -90, 90},
          {"perspective", N_("Perspective"), {50}, 0, 100},
          {"faces", N_("Côtés visibles"), {0}, 0, 2, false, {N_("Devant et derrière"), N_("Devant seulement"), N_("Derrière seulement")}},
          {"ombre", N_("Derrière plus sombre"), {50}, 0, 100}}},
        {"gaufrage", N_("Gaufrage (image en relief)"), N_("Styles"),
         {{"angle", N_("Direction de la lumière"), {135}, -3600, 3600}, {"hauteur", N_("Hauteur"), {2}, 0.2, 100},
          {"force", N_("Force"), {150}, 0, 1000}, {"melange", N_("Garder les couleurs (%)"), {0}, 0, 100}}},
        {"garder_couleur", N_("Garder une seule couleur"), N_("Couleurs"),
         {{"couleur", N_("Couleur à garder"), {220, 40, 40}, 0, 255, true}, {"tolerance", N_("Tolérance"), {20}, 0, 100},
          {"douceur", N_("Douceur"), {12}, 0, 100}, {"force", N_("Force"), {100}, 0, 100}}},
        {"ecran_led", N_("Écran à LED"), N_("Styles"),
         {{"taille", N_("Taille des points"), {12}, 2, 400}, {"espace", N_("Espace entre les points (%)"), {25}, 0, 90},
          {"luminosite", N_("Luminosité"), {140}, 0, 400},
          {"genre", N_("Genre"), {0}, 0, 2, false, {N_("Points ronds"), N_("Carrés"), N_("Barres rouges, vertes, bleues")}}}},
        {"caracteres", N_("Caractères (image en lettres, pluie de code)"), N_("Générer"),
         {{"genre", N_("Genre"), {0}, 0, 1, false, {N_("L'image en caractères"), N_("Pluie de code")}},
          {"taille", N_("Taille"), {18}, 4, 400}, {"couleur", N_("Couleur"), {80, 255, 120}, 0, 255, true},
          {"origine", N_("Couleurs de l'image (%)"), {0}, 0, 100}, {"vitesse", N_("Vitesse"), {100}, 0, 1000},
          {"densite", N_("Densité (%)"), {70}, 0, 100}, {"fond", N_("Fond noir (%)"), {100}, 0, 100}, variante}},
        {"verre", N_("Verre (dépoli, cannelé, briques)"), N_("Distorsion"),
         {{"genre", N_("Genre"), {0}, 0, 2, false, {N_("Dépoli"), N_("Cannelé"), N_("Briques de verre")}},
          {"force", N_("Force"), {14}, 0, 500}, {"taille", N_("Taille"), {50}, 2, 2000},
          {"angle", N_("Angle"), {0}, -3600, 3600}, {"reflets", N_("Reflets"), {30}, 0, 100}, variante}},
        {"eau", N_("Surface de l'eau"), N_("Distorsion"),
         {{"taille", N_("Taille des vagues"), {160}, 4, 5000}, {"force", N_("Déformation"), {12}, 0, 500},
          {"lumiere", N_("Reflets de lumière"), {60}, 0, 300}, {"couleur", N_("Couleur de l'eau"), {30, 130, 180}, 0, 255, true},
          {"teinte", N_("Force de la couleur"), {20}, 0, 100}, {"vitesse", N_("Vitesse"), {100}, -2000, 2000}, variante}},
        {"reflet_eau", N_("Reflet dans l'eau"), N_("Distorsion"),
         {{"horizon", N_("Ligne d'eau (%)"), {60}, 0, 100}, {"taille", N_("Taille des vagues"), {60}, 4, 5000},
          {"force", N_("Déformation"), {40}, 0, 1000}, {"lumiere", N_("Reflets de lumière"), {40}, 0, 300},
          {"couleur", N_("Couleur de l'eau"), {12, 44, 84}, 0, 255, true}, {"teinte", N_("Force de la couleur"), {35}, 0, 100},
          {"vitesse", N_("Vitesse"), {100}, -2000, 2000}, variante}},
        {"papier_froisse", N_("Papier plié et froissé"), N_("Styles"),
         {{"colonnes", N_("Plis debout"), {3}, 0, 40}, {"rangees", N_("Plis couchés"), {1}, 0, 40},
          {"plis", N_("Force des plis"), {60}, 0, 200}, {"froisse", N_("Papier froissé"), {50}, 0, 200},
          {"taille", N_("Taille des froissures"), {260}, 10, 5000}, {"decalage", N_("Image cassée par les plis"), {10}, 0, 500},
          {"usure", N_("Encre usée"), {45}, 0, 100}, {"papier", N_("Couleur du papier"), {240, 236, 226}, 0, 255, true},
          {"cadence", N_("Changements par seconde (0 : aucun)"), {0}, 0, 60}, variante}},
        {"onde_choc", N_("Onde de choc"), N_("Distorsion"),
         {{"progression", N_("Progression"), {35}, 0, 100}, cx, cy, {"force", N_("Force"), {60}, -1000, 1000},
          {"largeur", N_("Largeur"), {120}, 2, 5000}, {"eclat", N_("Éclat"), {40}, 0, 300}}},
        {"metal_liquide", N_("Métal liquide"), N_("Générer"),
         {{"genre", N_("Matière"), {0}, 0, 4, false, {N_("Or"), N_("Argent"), N_("Cuivre"), N_("Chrome bleu"), N_("Irisé")}},
          {"taille", N_("Taille"), {320}, 8, 5000}, {"vitesse", N_("Vitesse"), {100}, -2000, 2000},
          {"contraste", N_("Contraste"), {100}, 0, 400}, opacite, variante}},
        {"etoiles", N_("Champ d'étoiles"), N_("Générer"),
         {{"genre", N_("Genre"), {0}, 0, 2, false, {N_("Elles foncent vers nous"), N_("Elles défilent"), N_("Ciel étoilé qui scintille")}},
          {"nombre", N_("Nombre d'étoiles"), {500}, 0, 10000}, {"taille", N_("Taille"), {3}, 0.3, 100},
          {"vitesse", N_("Vitesse"), {100}, -5000, 5000}, {"trainee", N_("Traînées"), {30}, 0, 400},
          {"couleur", N_("Couleur"), {225, 235, 255}, 0, 255, true}, {"scintillement", N_("Scintillement"), {30}, 0, 100},
          cx, cy, {"fond", N_("Fond noir (%)"), {0}, 0, 100}, variante}},
        {"aurore", N_("Aurore boréale"), N_("Générer"),
         {{"couleur1", N_("Couleur du bas"), {60, 255, 160}, 0, 255, true}, {"couleur2", N_("Couleur du haut"), {140, 80, 255}, 0, 255, true},
          {"position", N_("Position verticale (%)"), {62}, -100, 200}, {"hauteur", N_("Hauteur (%)"), {50}, 1, 300},
          {"intensite", N_("Intensité"), {100}, 0, 400}, {"vitesse", N_("Vitesse"), {100}, -2000, 2000},
          {"fond", N_("Ciel de nuit (%)"), {0}, 0, 100}, variante}},
        {"fond_couleurs", N_("Couleurs qui coulent (fond)"), N_("Générer"),
         {{"couleur1", N_("Couleur 1"), {79, 124, 255}, 0, 255, true}, {"couleur2", N_("Couleur 2"), {167, 139, 250}, 0, 255, true},
          {"couleur3", N_("Couleur 3"), {255, 90, 140}, 0, 255, true}, {"couleur4", N_("Couleur 4"), {20, 24, 60}, 0, 255, true},
          {"vitesse", N_("Vitesse"), {100}, -2000, 2000}, {"melange", N_("Douceur du mélange"), {50}, 1, 100},
          {"ondulation", N_("Ondulation"), {40}, 0, 200}, opacite, variante}},
        {"balayage", N_("Balayage (volets, iris, horloge…)"), N_("Transitions"),
         {{"progression", N_("Progression"), {0}, 0, 100},
          {"genre", N_("Genre"), {0}, 0, 7, false,
           {N_("Droit"), N_("Horloge"), N_("Iris rond"), N_("Iris en losange"), N_("Volets"), N_("Portes"), N_("Blocs au hasard"), N_("Damier")}},
          {"angle", N_("Angle"), {90}, -36000, 36000}, {"douceur", N_("Douceur (%)"), {5}, 0, 100},
          {"taille", N_("Taille (volets, blocs, damier)"), {120}, 4, 5000}, cx, cy,
          {"sens", N_("Sens"), {0}, 0, 1, false, {N_("Normal"), N_("Inverse")}}, variante}},
        {"tranches", N_("Tranches qui glissent"), N_("Transitions"),
         {{"progression", N_("Progression"), {0}, 0, 100}, {"nombre", N_("Nombre de tranches"), {10}, 1, 500},
          {"sens", N_("Sens"), {0}, 0, 1, false, {N_("Horizontales"), N_("Verticales")}},
          {"genre", N_("Genre"), {0}, 0, 2, false, {N_("Une sur deux"), N_("L'une après l'autre"), N_("Au hasard")}},
          {"obturateur", N_("Flou de mouvement (%)"), {40}, 0, 100}, variante}},
        {"gribouillage", N_("Gribouillage (traits à la main)"), N_("Styles"),
         {{"genre", N_("Genre"), {0}, 0, 2, false, {N_("Le bord"), N_("L'intérieur, en hachures"), N_("Le bord et l'intérieur")}},
          {"dessous", N_("Le calque dessous"), {0}, 0, 1, false, {N_("Caché : les traits seuls"), N_("Gardé")}},
          {"couleur", N_("Couleur"), {255, 255, 255}, 0, 255, true}, {"epaisseur", N_("Épaisseur des traits"), {6}, 0.5, 200},
          {"passages", N_("Nombre de passages"), {3}, 1, 12}, {"desordre", N_("Désordre"), {12}, 0, 500},
          {"cadence", N_("Traits qui bougent (fois par seconde)"), {8}, 0, 60},
          {"espacement", N_("Écart des hachures"), {22}, 2, 1000}, {"angle", N_("Angle des hachures"), {45}, -3600, 3600},
          {"debut", N_("Début du tracé"), {0}, 0, 100}, {"fin", N_("Fin du tracé"), {100}, 0, 100}, variante}},
        {"fuite_lumiere", N_("Fuites de lumière"), N_("Générer"),
         {{"couleur1", N_("Couleur 1"), {255, 120, 40}, 0, 255, true}, {"couleur2", N_("Couleur 2"), {255, 40, 110}, 0, 255, true},
          {"intensite", N_("Intensité"), {90}, 0, 400}, {"largeur", N_("Largeur (%)"), {45}, 1, 200},
          {"cote", N_("Côté"), {0}, 0, 4, false, {N_("Gauche et droite"), N_("Gauche"), N_("Droite"), N_("Haut"), N_("Bas")}},
          {"eclats", N_("Éclats (la lumière va et vient)"), {60}, 0, 100}, {"vitesse", N_("Vitesse"), {100}, -2000, 2000}, variante}},
    };
}

bool estEffetPlus(const QString &type)
{
    static const QSet<QString> s = [] {
        QSet<QString> r;
        for (const DescriptionEffet &d : effetsPlus())
            r.insert(d.type);
        return r;
    }();
    return s.contains(type);
}

// ------------------------------------------------------------------ outils de calcul

namespace {

struct C4 {
    float r = 0, g = 0, b = 0, a = 0;       // prémultiplié, 0..255
    C4 operator+(const C4 &o) const { return {r + o.r, g + o.g, b + o.b, a + o.a}; }
    C4 operator*(float k) const { return {r * k, g * k, b * k, a * k}; }
};
struct Coul { float r, g, b; };             // 0..1

inline float borne(float v, float a = 0, float b = 1) { return v < a ? a : v > b ? b : v; }   // (non-nombre : a ou b, jamais propagé)
inline float mixf(float a, float b, float k) { return a + (b - a) * k; }
inline float marche(float a, float b, float x)
{
    if (b <= a)
        return x < a ? 0.f : 1.f;
    x = borne((x - a) / (b - a));
    return x * x * (3 - 2 * x);
}
inline float lum(const Coul &c) { return 0.299f * c.r + 0.587f * c.g + 0.114f * c.b; }
inline Coul melange(const Coul &a, const Coul &b, float k) { return {mixf(a.r, b.r, k), mixf(a.g, b.g, k), mixf(a.b, b.b, k)}; }

template<typename F> void lignes(int h, F f)
{
    std::vector<int> l(size_t(std::max(0, h)));
    std::iota(l.begin(), l.end(), 0);
    std::for_each(std::execution::par, l.begin(), l.end(), f);
}

inline C4 c4(QRgb p) { return {float(qRed(p)), float(qGreen(p)), float(qBlue(p)), float(qAlpha(p))}; }
inline QRgb versPixel(const C4 &c)
{
    const int a = std::clamp(int(c.a + 0.5f), 0, 255);
    return qRgba(std::clamp(int(c.r + 0.5f), 0, a), std::clamp(int(c.g + 0.5f), 0, a), std::clamp(int(c.b + 0.5f), 0, a), a);
}
inline Coul couleurDe(QRgb p)
{
    const int a = qAlpha(p);
    if (!a)
        return {0, 0, 0};
    const float k = 1.f / a;
    return {qRed(p) * k, qGreen(p) * k, qBlue(p) * k};
}
inline QRgb versPixel(const Coul &c, float a)       // a : 0..255
{
    return versPixel(C4{borne(c.r) * a, borne(c.g) * a, borne(c.b) * a, a});
}

// pixels de l'image, avec le dernier pixel étiré dehors
struct Source {
    const QImage &i;
    int w, h;
    std::vector<const QRgb *> l;
    explicit Source(const QImage &img) : i(img), w(img.width()), h(img.height()), l(size_t(img.height()))
    {
        for (int y = 0; y < h; ++y)
            l[size_t(y)] = reinterpret_cast<const QRgb *>(img.constScanLine(y));
    }
    QRgb pixel(int x, int y) const { return l[size_t(std::clamp(y, 0, h - 1))][std::clamp(x, 0, w - 1)]; }
    C4 lire(float x, float y) const                 // x, y : centre du pixel en .5
    {
        x = borne(x - 0.5f, -2.f, float(w) + 2);
        y = borne(y - 0.5f, -2.f, float(h) + 2);
        const int x0 = int(std::floor(x)), y0 = int(std::floor(y));
        const float fx = x - x0, fy = y - y0;
        return c4(pixel(x0, y0)) * ((1 - fx) * (1 - fy)) + c4(pixel(x0 + 1, y0)) * (fx * (1 - fy)) +
               c4(pixel(x0, y0 + 1)) * ((1 - fx) * fy) + c4(pixel(x0 + 1, y0 + 1)) * (fx * fy);
    }
    // pareil, mais transparent en dehors de l'image
    C4 lireVide(float x, float y) const
    {
        if (!(x > -1 && y > -1 && x < w + 1 && y < h + 1))
            return {};
        const float k = borne(std::min({x + 0.5f, y + 0.5f, w + 0.5f - x, h + 0.5f - y}));
        return lire(x, y) * k;
    }
};

template<typename F> void chaquePixel(QImage &img, F f)     // f(x, y, pixel) -> pixel
{
    const int w = img.width();
    uchar *bits = img.bits();
    const qsizetype pas = img.bytesPerLine();
    lignes(img.height(), [&](int y) {
        QRgb *l = reinterpret_cast<QRgb *>(bits + pas * y);
        for (int x = 0; x < w; ++x)
            l[x] = f(x, y, l[x]);
    });
}

inline uint32_t hache(int32_t x, int32_t y, uint32_t v)
{
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + v * 2246822519u + 0x9e3779b9u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    h *= 2654435761u;
    return h ^ (h >> 15);
}
inline float hasard(int32_t x, int32_t y, uint32_t v) { return float(hache(x, y, v) >> 8) / float(1 << 24); }

inline int32_t entier(double v) { return int32_t(std::clamp(std::floor(v), -1e9, 1e9)); }

// bruit doux 3D, 0..1
float bruit(double x, double y, double z, uint32_t g)
{
    const int32_t xi = entier(x), yi = entier(y), zi = entier(z);
    float fx = borne(float(x - xi)), fy = borne(float(y - yi)), fz = borne(float(z - zi));
    fx = fx * fx * fx * (fx * (fx * 6 - 15) + 10);
    fy = fy * fy * fy * (fy * (fy * 6 - 15) + 10);
    fz = fz * fz * (3 - 2 * fz);
    float v[2];
    for (int k = 0; k < 2; ++k) {
        const uint32_t gz = g + uint32_t(zi + k) * 7919u;
        v[k] = mixf(mixf(hasard(xi, yi, gz), hasard(xi + 1, yi, gz), fx), mixf(hasard(xi, yi + 1, gz), hasard(xi + 1, yi + 1, gz), fx), fy);
    }
    return mixf(v[0], v[1], fz);
}
float bruits(double x, double y, double z, uint32_t g, int octaves)
{
    float s = 0, a = 0.5f, t = 0;
    for (int i = 0; i < octaves; ++i) {
        s += a * bruit(x, y, z, g + uint32_t(i) * 101u);
        t += a;
        a *= 0.5f;
        x = x * 2 + 13.7;
        y = y * 2 + 7.3;
    }
    return s / t;
}

// force des contours (Sobel sur la luminosité, posée sur blanc ou noir selon l'alpha), pas de « d » pixels
float bord(const Source &s, float x, float y, float d)
{
    float v[8];
    int n = 0;
    for (int j = -1; j <= 1; ++j)
        for (int i = -1; i <= 1; ++i) {
            if (!i && !j)
                continue;
            const C4 c = s.lire(x + i * d, y + j * d);
            v[n++] = (0.299f * c.r + 0.587f * c.g + 0.114f * c.b + 0.35f * c.a) / 255;
        }
    const float gx = (v[2] + 2 * v[4] + v[7]) - (v[0] + 2 * v[3] + v[5]), gy = (v[5] + 2 * v[6] + v[7]) - (v[0] + 2 * v[1] + v[2]);
    return std::sqrt(gx * gx + gy * gy) / 4;
}

Coul saturer(const Coul &c, float s)                // s : 1 = pareil
{
    const float l = lum(c);
    return {l + (c.r - l) * s, l + (c.g - l) * s, l + (c.b - l) * s};
}

// lumière en nombres à virgule, réduite « pas » fois puis adoucie : une lueur large ne fait ni bandes ni attente
struct Lumiere {
    int w = 0, h = 0, pas = 1;
    std::vector<C4> l;                              // r, g, b : 0..1 ou plus ; a : inutilisé
    template<typename F> Lumiere(int W, int H, float rayon, F f) : pas(std::clamp(int(rayon / 8), 1, 32))
    {
        w = (W + pas - 1) / pas;
        h = (H + pas - 1) / pas;
        l.resize(size_t(w) * h);
        lignes(h, [&](int y) {
            for (int x = 0; x < w; ++x) {
                C4 s;
                const int x1 = std::min(W, (x + 1) * pas), y1 = std::min(H, (y + 1) * pas);
                for (int j = y * pas; j < y1; ++j)
                    for (int i = x * pas; i < x1; ++i)
                        s = s + f(i, j);
                l[size_t(y) * w + x] = s * (1.f / ((x1 - x * pas) * (y1 - y * pas)));
            }
        });
        for (int i = 0; i < 3; ++i) {               // trois moyennes glissantes : presque un flou gaussien
            lignes(h, [&](int y) { moyenne(&l[size_t(y) * w], w, 1, rayon / (2 * pas)); });
            lignes(w, [&](int x) { moyenne(&l[size_t(x)], h, w, rayon / (2 * pas)); });
        }
    }
    static void moyenne(C4 *p, int n, int saut, float r)
    {
        if (r <= 0.01f)
            return;
        const int e = int(r);
        const float reste = r - e, k = 1 / (2 * r + 1);
        std::vector<C4> v(static_cast<size_t>(n));
        for (int i = 0; i < n; ++i)
            v[size_t(i)] = p[size_t(i) * saut];
        auto en = [&](int i) { return v[size_t(std::clamp(i, 0, n - 1))]; };
        C4 s;
        for (int i = -e; i <= e; ++i)
            s = s + en(i);
        for (int i = 0; i < n; ++i) {
            p[size_t(i) * saut] = (s + (en(i - e - 1) + en(i + e + 1)) * reste) * k;
            s = s + en(i + e + 1) + en(i - e) * -1;
        }
    }
    C4 lire(int X, int Y) const
    {
        const float x = std::max(0.f, (X + 0.5f) / pas - 0.5f), y = std::max(0.f, (Y + 0.5f) / pas - 0.5f);
        const int x0 = std::min(int(x), w - 1), y0 = std::min(int(y), h - 1), x1 = std::min(x0 + 1, w - 1), y1 = std::min(y0 + 1, h - 1);
        const float fx = x - x0, fy = y - y0;
        return l[size_t(y0) * w + x0] * ((1 - fx) * (1 - fy)) + l[size_t(y0) * w + x1] * (fx * (1 - fy)) +
               l[size_t(y1) * w + x0] * ((1 - fx) * fy) + l[size_t(y1) * w + x1] * (fx * fy);
    }
};

// place des caractères : une petite image par signe (alpha seulement)
struct Lettres {
    int l = 1, h = 1, n = 0;
    std::vector<uchar> a;
    float en(int signe, float x, float y) const     // x, y : 0..1 dans la case
    {
        if (n <= 0)
            return 0;
        const int px = std::clamp(int(x * l), 0, l - 1), py = std::clamp(int(y * h), 0, h - 1);
        return a[(size_t(std::clamp(signe, 0, n - 1)) * h + py) * l + px] / 255.f;
    }
};
Lettres lettres(const QString &signes, int l, int h)
{
    Lettres r;
    r.l = std::clamp(l, 1, 512);
    r.h = std::clamp(h, 1, 512);
    r.n = int(signes.size());
    QImage im(r.l, r.h * r.n, QImage::Format_ARGB32_Premultiplied);
    im.fill(Qt::transparent);
    QFont f(QStringLiteral("Consolas"));
    f.setStyleHint(QFont::Monospace);
    f.setBold(true);
    f.setPixelSize(std::max(2, int(r.h * 0.88)));
    QPainter p(&im);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setFont(f);
    p.setPen(Qt::white);
    for (int i = 0; i < r.n; ++i) {
        const QRect c(0, i * r.h, r.l, r.h);
        p.setClipRect(c);
        p.drawText(c, Qt::AlignCenter | Qt::TextDontClip, signes.mid(i, 1));
    }
    p.end();
    r.a.resize(size_t(r.l) * r.h * r.n);
    for (int y = 0; y < im.height(); ++y) {
        const QRgb *s = reinterpret_cast<const QRgb *>(im.constScanLine(y));
        for (int x = 0; x < r.l; ++x)
            r.a[size_t(y) * r.l + x] = uchar(qAlpha(s[x]));
    }
    return r;
}

} // namespace

// ------------------------------------------------------------------ effets

void appliquerEffetPlus(QImage &img, const Effet &e, double t, double echelle)
{
    const int w = img.width(), h = img.height();
    if (w < 1 || h < 1)
        return;
    if (!std::isfinite(t))
        t = 0;
    echelle = std::isfinite(echelle) && echelle > 0 ? echelle : 1;
    const QString &ty = e.type;
    const DescriptionEffet *desc = descriptionEffet(ty);
    // valeur d'un réglage, toujours dans les bornes du catalogue (un projet abîmé ou une expression peut donner n'importe quoi)
    auto valeur = [&](const char *id, int i) -> double {
        const QString q = QString::fromLatin1(id);
        const DescriptionParam *d = nullptr;
        if (desc)
            for (const DescriptionParam &p : desc->params)
                if (p.id == q)
                    d = &p;
        const Propriete *p = e.param(q);
        double v = p ? p->a(t).value(i, d ? d->defaut.value(i) : 0) : d ? d->defaut.value(i) : 0;
        if (!std::isfinite(v))
            v = d ? d->defaut.value(i) : 0;
        return d ? std::clamp(v, d->min, d->max) : v;
    };
    auto v = [&](const char *id) { return float(valeur(id, 0)); };
    auto pc = [&](const char *id) { return float(valeur(id, 0) / 100); };
    auto px = [&](const char *id) { return float(valeur(id, 0) * echelle); };
    auto choix = [&](const char *id) { return int(valeur(id, 0) + 0.5); };
    auto coul = [&](const char *id) { return Coul{float(valeur(id, 0) / 255), float(valeur(id, 1) / 255), float(valeur(id, 2) / 255)}; };
    const uint32_t graine = uint32_t(desc && e.param(QStringLiteral("variante")) ? valeur("variante", 0) : 1);
    const float W = float(w), H = float(h), diag = std::hypot(W, H);

    if (ty == "nettete") {
        const float f = pc("force"), seuil = v("seuil") * 0.5f;
        if (f <= 0)
            return;
        QImage flou = img.copy();
        flouter(flou, px("rayon"), px("rayon"));
        const Source s(flou);
        chaquePixel(img, [&](int x, int y, QRgb p) {
            const QRgb q = s.pixel(x, y);
            auto un = [&](int a, int b) {
                const float d = float(a - b);
                return std::abs(d) <= seuil ? float(a) : a + d * f;
            };
            return versPixel(C4{un(qRed(p), qRed(q)), un(qGreen(p), qGreen(q)), un(qBlue(p), qBlue(q)), float(qAlpha(p))});
        });
    } else if (ty == "flou_objectif") {
        const float r = px("rayon"), lumieres = pc("lumieres");
        if (r < 0.4f)
            return;
        const int n = std::clamp(int(r * r * 0.8f), 12, 150);
        const bool hexa = choix("forme") == 1;
        std::vector<std::pair<float, float>> pts;
        for (int i = 0; i < n; ++i) {
            const float a = i * 2.39996323f;
            float d = std::sqrt((i + 0.5f) / n) * r;
            if (hexa) {
                const float m = std::fmod(a, float(M_PI / 3)) - float(M_PI / 6);
                d *= std::cos(float(M_PI / 6)) / std::cos(m);
            }
            pts.push_back({std::cos(a) * d, std::sin(a) * d});
        }
        QImage src = img.copy();
        const double lisse = r / std::sqrt(double(n)) * 0.8;         // comble l'écart entre les points
        if (lisse > 0.5)
            flouter(src, lisse, lisse);
        const Source s(src);
        chaquePixel(img, [&](int x, int y, QRgb) {
            C4 c;
            float poids = 0;
            for (const auto &[dx, dy] : pts) {
                const C4 q = c4(s.pixel(int(x + dx + 0.5f), int(y + dy + 0.5f)));
                const float l = (0.299f * q.r + 0.587f * q.g + 0.114f * q.b) / 255;
                const float k = 1 + lumieres * 12 * l * l * l * l * l * l;
                c = c + q * k;
                poids += k;
            }
            return versPixel(c * (1 / poids));
        });
    } else if (ty == "diorama") {
        const float a = float(valeur("angle", 0) * M_PI / 180), nx = -std::sin(a), ny = std::cos(a);
        const float cy = pc("centre_y") * H, demi = pc("nette") * H / 2, passe = std::max(1.f, pc("transition") * H), r = px("rayon");
        QImage f1 = img.copy(), f2;
        flouter(f1, r / 2.5, r / 2.5);
        f2 = f1.copy();
        flouter(f2, r, r);
        const Source s1(f1), s2(f2);
        const float sat = 1 + pc("saturation");
        chaquePixel(img, [&](int x, int y, QRgb p) {
            const float d = std::abs((x + 0.5f - W / 2) * nx + (y + 0.5f - cy) * ny) - demi;
            const float k = marche(0, passe, d) * 2;
            C4 c = k < 1 ? c4(p) * (1 - k) + c4(s1.pixel(x, y)) * k : c4(s1.pixel(x, y)) * (2 - k) + c4(s2.pixel(x, y)) * (k - 1);
            const float l = 0.299f * c.r + 0.587f * c.g + 0.114f * c.b;
            return versPixel(C4{l + (c.r - l) * sat, l + (c.g - l) * sat, l + (c.b - l) * sat, c.a});
        });
    } else if (ty == "vieux_film") {
        const int n = entier(t * v("cadence"));
        const float saut = px("tremblement"), sepia = pc("sepia"), ray = pc("rayures"), pou = pc("poussieres"), grain = pc("grain"),
                    vig = pc("vignette");
        const float dx = (hasard(n, 1, graine) - 0.5f) * saut, dy = (hasard(n, 2, graine) - 0.5f) * saut * 2 + (hasard(n, 9, graine) > 0.96f ? saut * 3 : 0);
        const float lumiere = 1 + (hasard(n, 3, graine) - 0.5f) * 0.7f * pc("papillotement");
        struct Trait { float x, l, f; };
        std::vector<Trait> traits;
        for (int i = 0; i < int(ray * 14 + 0.99f); ++i) {        // une rayure reste quelques images, en bougeant un peu
            const int age = entier(double(n + i * 5) / 9);
            if (hasard(age, i, graine + 5) < ray)
                traits.push_back({hasard(age, i, graine + 6) * W + (hasard(n, i, graine + 7) - 0.5f) * 3 * float(echelle),
                                  std::max(0.6f, float((0.5 + hasard(age, i, graine + 8)) * echelle)), hasard(age, i, graine + 9) > 0.35f ? 0.5f : -0.5f});
        }
        struct Tache { float x, y, r, a; };
        std::vector<Tache> taches;
        for (int i = 0; i < int(pou * 26); ++i)
            if (hasard(n, i, graine + 11) < 0.6f) {
                const float q = hasard(n, i, graine + 14);
                taches.push_back({hasard(n, i, graine + 12) * W, hasard(n, i, graine + 13) * H, std::max(0.7f, float((1 + 7 * q * q * q) * echelle)), hasard(n, i, graine + 15)});
            }
        const QImage copie = img.copy();
        const Source s(copie);
        chaquePixel(img, [&](int x, int y, QRgb) {
            const C4 c = s.lire(x + 0.5f + dx, y + 0.5f + dy);
            if (c.a < 0.5f)
                return QRgb(0);
            Coul k{c.r / c.a, c.g / c.a, c.b / c.a};
            const float l = lum(k);
            k = melange(k, {l * 1.08f + 0.03f, l * 0.92f + 0.015f, l * 0.7f}, sepia);
            float m = lumiere, plus = (hasard(x, y, graine + uint32_t(n) * 31u) - 0.5f) * grain * 0.45f;
            const float ex = (x + 0.5f) / W - 0.5f, ey = (y + 0.5f) / H - 0.5f;
            m *= 1 - vig * marche(0.35f, 0.85f, std::sqrt(ex * ex + ey * ey) * 1.25f) * 0.9f;
            for (const Trait &q : traits)
                plus += q.f * borne(1 - std::abs(x + 0.5f - q.x) / q.l) * 0.7f;
            for (const Tache &q : taches) {
                const float d = std::hypot(x + 0.5f - q.x, (y + 0.5f - q.y) * (0.6f + q.a));
                if (d < q.r)
                    m *= 0.15f + 0.85f * marche(q.r * 0.6f, q.r, d);
            }
            return versPixel(Coul{k.r * m + plus, k.g * m + plus, k.b * m + plus}, c.a);
        });
    } else if (ty == "cassette") {
        const float dc = px("couleurs"), bav = px("bavure"), ond = px("ondulation"), par = pc("parasites"), bande = pc("bande"), li = pc("lignes");
        const int n = entier(t * 25);
        QImage chroma = img.copy();
        flouter(chroma, bav, 0);
        const QImage copie = img.copy();
        const Source s(copie), sc(chroma);
        const float yb = float(std::fmod(std::fmod(t * 0.17 + graine * 0.31, 1.0) + 1.0, 1.0)) * 1.3f * H - 0.15f * H, hb = 0.06f * H + 1;
        const float pasLigne = std::max(2.f, float(3 * echelle));
        chaquePixel(img, [&](int x, int y, QRgb) {
            const int ly = int(y / std::max(1.0, 2 * echelle));
            float dx = (bruit(ly * 0.13, t * 6, 0, graine) - 0.5f) * 2 * ond;
            const float b = bande * borne(1 - std::abs(y + 0.5f - yb) / hb);
            dx += b * (hasard(ly, n, graine + 3) - 0.3f) * W * 0.06f;
            const float bas = borne((y - H * 0.965f) / (H * 0.035f + 1)) * bande;     // bas de l'image décroché
            dx += bas * (hasard(ly, n, graine + 4) * 0.5f + 0.5f) * W * 0.08f;
            const float fx = x + 0.5f + dx, fy = y + 0.5f;
            const C4 net = s.lire(fx, fy), r = sc.lire(fx - dc, fy), g = sc.lire(fx, fy), bl = sc.lire(fx + dc, fy);
            const float a = std::max(net.a, std::max(r.a, bl.a));
            if (a < 0.5f)
                return QRgb(0);
            // la luminosité reste nette, les couleurs bavent
            const float l = 0.299f * net.r + 0.587f * net.g + 0.114f * net.b, lc = 0.299f * r.r + 0.587f * g.g + 0.114f * bl.b;
            C4 c{l + (r.r - lc), l + (g.g - lc), l + (bl.b - lc), a};
            const float neige = hasard(int(x / std::max(1.0, 3 * echelle)), ly, graine + uint32_t(n) * 17u);
            const float seuilNeige = 1 - par * 0.012f - b * 0.35f - bas * 0.3f;
            if (neige > seuilNeige)
                c = c * 0.3f + C4{a, a, a, a} * 0.7f;
            const float grain = (hasard(x, y, graine + uint32_t(n) * 13u) - 0.5f) * par * 0.16f * a;
            const float m = 1 - li * 0.6f * (std::fmod(y + 0.5f, pasLigne) < pasLigne / 2 ? 0.f : 1.f);
            return versPixel(C4{(c.r + grain) * m, (c.g + grain) * m, (c.b + grain) * m, a});
        });
    } else if (ty == "cathodique") {
        const float cb = pc("courbure") * 0.35f, li = pc("lignes"), tl = std::max(2.f, px("taille")), tr = pc("trame"), vig = pc("vignette");
        const float lu = pc("lueur"), pap = 1 + pc("papillotement") * 0.35f * float(std::sin(t * 77.0) * 0.6 + std::sin(t * 31.0) * 0.4);
        QImage halo;
        if (lu > 0) {
            halo = img.copy();
            flouter(halo, 10 * echelle, 10 * echelle);
        }
        const QImage copie = img.copy();
        const Source s(copie), sh(lu > 0 ? halo : copie);
        const float pt = std::max(1.f, float(echelle));
        chaquePixel(img, [&](int x, int y, QRgb) {
            const float ux = (x + 0.5f) / W * 2 - 1, uy = (y + 0.5f) / H * 2 - 1;
            const float sx = ux * (1 + cb * uy * uy * 0.6f), sy = uy * (1 + cb * ux * ux);
            const float dedans = cb > 0 ? (1 - marche(0.985f, 1.0f, std::abs(sx))) * (1 - marche(0.985f, 1.0f, std::abs(sy))) : 1.f;
            const float fx = (sx + 1) / 2 * W, fy = (sy + 1) / 2 * H;
            C4 c = s.lire(fx, fy);
            if (lu > 0) {
                const C4 q = sh.lire(fx, fy);
                c = {c.r + q.r * lu, c.g + q.g * lu, c.b + q.b * lu, std::max(c.a, q.a * borne(lu))};
            }
            float m = 1 - li * (0.5f + 0.5f * std::cos((fy / tl) * float(2 * M_PI))) * 0.75f;
            m *= (1 - vig * borne((sx * sx + sy * sy) * 0.42f)) * pap;
            const int col = int(x / pt) % 3;
            const float fort = 1 + tr * 0.45f, faible = 1 - tr * 0.55f;
            return versPixel(C4{c.r * m * (col == 0 ? fort : faible), c.g * m * (col == 1 ? fort : faible), c.b * m * (col == 2 ? fort : faible), c.a} * dedans);
        });
    } else if (ty == "hologramme") {
        const Coul k = coul("couleur");
        const float li = pc("lignes"), tl = std::max(2.f, px("taille")), cp = pc("coupures"), lu = pc("lueur"), op = pc("opacite");
        const double defile = std::fmod(t * v("vitesse") * echelle, double(tl) * 1000);
        const int n = entier(t * 14);
        const float sc = 1 - pc("scintillement") * 0.6f * hasard(n, 5, graine) * (hasard(entier(t * 3), 6, graine) > 0.4f ? 1.f : 0.3f);
        const bool coupe = hasard(entier(t * 5), 7, graine) < cp;
        const float yBarre = float(std::fmod(std::fmod(t * 0.35, 1.0) + 1.0, 1.0)) * 1.4f * H - 0.2f * H;
        const QImage copie = img.copy();
        const Source s(copie);
        chaquePixel(img, [&](int x, int y, QRgb) {
            float dx = 0;
            if (coupe) {
                const int b = int(y / std::max(2.0, 26 * echelle));
                if (hasard(b, n, graine + 2) < 0.22f)
                    dx = (hasard(b, n, graine + 3) - 0.5f) * W * 0.05f * (0.4f + cp);
            }
            const float d = float(3 * echelle);
            const C4 a = s.lireVide(x + 0.5f + dx - d, y + 0.5f), c = s.lireVide(x + 0.5f + dx, y + 0.5f), b = s.lireVide(x + 0.5f + dx + d, y + 0.5f);
            const float al = std::max(c.a, std::max(a.a, b.a) * 0.45f);
            if (al < 0.5f)
                return QRgb(0);
            const float l = (0.299f * c.r + 0.587f * c.g + 0.114f * c.b) / 255 * 0.75f + 0.32f * c.a / 255;
            const float onde = 0.5f + 0.5f * std::cos(float((y + 0.5 - defile) / tl * 2 * M_PI));
            float m = (1 - li * 0.8f * onde) * sc;
            m *= 1 + 0.5f * borne(1 - std::abs(y - yBarre) / (H * 0.09f + 1));
            const float A = al * op * borne(m, 0, 1);
            Coul r{k.r * (0.35f + l), k.g * (0.35f + l), k.b * (0.35f + l)};
            r.r += borne(a.a - c.a, 0, 255) / 255 * 0.8f;           // franges de couleur sur les bords
            r.b += borne(b.a - c.a, 0, 255) / 255 * 0.8f;
            r = melange(r, {1, 1, 1}, borne(l - 0.75f) * 0.7f);
            return versPixel(r, A);
        });
        if (lu > 0) {
            QImage halo = img.copy();
            flouter(halo, 14 * echelle, 14 * echelle);
            QPainter p(&halo);
            p.setCompositionMode(QPainter::CompositionMode_DestinationIn);
            p.fillRect(halo.rect(), QColor(0, 0, 0, int(borne(lu) * 255)));
            p.setCompositionMode(QPainter::CompositionMode_Plus);
            if (lu > 1) {
                p.setOpacity(borne((lu - 1) / 3));
                p.drawImage(0, 0, halo.copy());
                p.setOpacity(1);
            }
            p.setCompositionMode(QPainter::CompositionMode_SourceOver);
            p.drawImage(0, 0, img);
            p.end();
            img = halo;
        }
    } else if (ty == "aquarelle") {
        const float ta = std::max(1.f, px("taille")), bo = pc("bords"), pa = pc("papier"), de = pc("delave");
        QImage doux = img.copy();
        flouter(doux, ta * 0.35, ta * 0.35);
        const Source s(doux);
        QImage taches(w, h, QImage::Format_ARGB32_Premultiplied);
        taches.fill(Qt::transparent);
        chaquePixel(taches, [&](int x, int y, QRgb) {           // bords irréguliers : chaque point est pris un peu plus loin
            const double u = x / (ta * 2.2), q = y / (ta * 2.2);
            const float dx = (bruits(u, q, 0.5, graine, 3) - 0.5f) * ta * 4.5f, dy = (bruits(u, q, 0.5, graine + 77, 3) - 0.5f) * ta * 4.5f;
            const C4 c = s.lire(x + 0.5f + dx, y + 0.5f + dy);
            if (c.a < 0.5f)
                return QRgb(0);
            Coul k{c.r / c.a, c.g / c.a, c.b / c.a};
            const float l = lum(k), n = 7, cible = (std::floor(l * n) + marche(0.35f, 0.65f, l * n - std::floor(l * n))) / n;
            const float f = l > 0.004f ? mixf(1, cible / l, 0.8f) : 1;
            return versPixel(Coul{k.r * f, k.g * f, k.b * f}, c.a);
        });
        const Source st(taches);
        const float d = std::max(0.7f, ta * 0.22f);
        chaquePixel(img, [&](int x, int y, QRgb) {
            const QRgb p = st.pixel(x, y);
            if (!qAlpha(p))
                return QRgb(0);
            Coul k = saturer(couleurDe(p), 1.15f);
            const float pigment = bruits(x / (ta * 5.0), y / (ta * 5.0), 0, graine + 5, 3);
            const float grain = bruits(x / (2.2 * echelle), y / (2.2 * echelle), 0, graine + 9, 2) - 0.5f;
            const float b = borne(bord(st, x + 0.5f, y + 0.5f, d) * 2.2f) * bo;
            float m = 1 - b * 0.55f;
            k = melange(k, {1, 1, 1}, borne(de * (0.35f + pigment * 0.9f)));
            m *= 1 + grain * pa * 0.45f;
            m *= mixf(1, 0.86f + pigment * 0.28f, 0.8f);
            return versPixel(Coul{k.r * m, k.g * m, k.b * m}, float(qAlpha(p)));
        });
    } else if (ty == "crayon") {
        const float r = std::max(0.5f, px("taille")), fo = pc("force"), ha = pc("hachures"), gc = pc("couleurs"), cad = v("cadence");
        const Coul papier = coul("papier");
        const uint32_t g = graine + (cad > 0 ? uint32_t(entier(t * cad)) * 97u : 0u);
        QImage flou = img.copy();
        flouter(flou, r, r);
        const Source sf(flou);
        const QImage copie = img.copy();
        const Source s(copie);
        const float ph = std::max(2.f, float(5 * echelle));
        chaquePixel(img, [&](int x, int y, QRgb) {
            const float tr = float(1.4 * echelle);                  // main qui tremble un peu
            const float dx = (bruit(x / (28 * echelle), y / (28 * echelle), 0, g) - 0.5f) * tr * 3, dy = (bruit(x / (28 * echelle), y / (28 * echelle), 1, g + 3) - 0.5f) * tr * 3;
            const C4 c = s.lire(x + 0.5f + dx, y + 0.5f + dy), q = sf.lire(x + 0.5f + dx, y + 0.5f + dy);
            const float al = float(qAlpha(s.pixel(x, y)));
            if (al < 0.5f)
                return QRgb(0);
            const float fond = 1.f;                                 // le transparent compte comme du papier
            const float l = (0.299f * c.r + 0.587f * c.g + 0.114f * c.b) / 255 + (1 - c.a / 255) * fond;
            const float lf = (0.299f * q.r + 0.587f * q.g + 0.114f * q.b) / 255 + (1 - q.a / 255) * fond;
            float trait = borne((1 - (l + 0.02f) / (lf + 0.02f)) * 2.6f) + borne(((lf + 0.02f) / (l + 0.02f) - 1.12f) * 0.8f) * 0.6f;
            trait = borne(trait * 1.7f) * fo * (0.6f + 0.6f * hasard(x, y, g + 11));
            trait += borne(0.85f - l) * 0.42f * fo * (0.55f + 0.9f * bruit(x / (2.0 * echelle), y / (2.0 * echelle), 3, g));   // estompe
            // hachures croisées dans les ombres
            const float u = (x + y) / ph, u2 = (x - y) / ph, on = bruit(x / (40 * echelle), y / (40 * echelle), 2, g) * 1.5f;
            const float h1 = borne(std::cos((u + on) * float(M_PI)) * 1.6f - 0.5f), h2 = borne(std::cos((u2 + on) * float(M_PI)) * 1.6f - 0.5f);
            trait += ha * 1.3f * (h1 * borne((0.72f - l) * 2.6f) + h2 * borne((0.4f - l) * 3)) * (0.5f + 0.5f * hasard(x, y, g + 12));
            const Coul mine = melange({0.16f, 0.16f, 0.18f}, c.a > 0.5f ? Coul{c.r / c.a * 0.85f, c.g / c.a * 0.85f, c.b / c.a * 0.85f} : Coul{0.16f, 0.16f, 0.18f}, gc);
            Coul fd = papier;
            if (gc > 0 && c.a > 0.5f)
                fd = melange(papier, Coul{papier.r * c.r / c.a, papier.g * c.g / c.a, papier.b * c.b / c.a}, gc * 0.75f);
            return versPixel(melange(fd, mine, borne(trait) * 0.92f), al);
        });
    } else if (ty == "bande_dessinee") {
        const float n = std::max(2.f, std::round(v("niveaux"))), co = pc("contours"), ep = std::max(0.5f, px("epaisseur")), sa = 1 + pc("saturation"), li = px("lissage");
        QImage doux = img.copy();
        if (li > 0.3f)
            flouter(doux, li, li);
        const Source s(doux);
        chaquePixel(img, [&](int x, int y, QRgb p) {
            const float al = float(qAlpha(p));
            if (al < 0.5f)
                return QRgb(0);
            const QRgb q = s.pixel(x, y);
            Coul k = saturer(qAlpha(q) ? couleurDe(q) : couleurDe(p), sa);
            const float l = borne(lum(k)), e1 = l * n, cible = (std::floor(e1) + marche(0.42f, 0.58f, e1 - std::floor(e1))) / n;
            const float f = l > 0.004f ? std::min(3.f, (cible * 0.9f + 0.1f) / l) : 1;
            k = {k.r * f, k.g * f, k.b * f};
            const float b = marche(0.10f, 0.22f, bord(s, x + 0.5f, y + 0.5f, ep)) * borne(co) + (co > 1 ? marche(0.04f, 0.12f, bord(s, x + 0.5f, y + 0.5f, ep)) * (co - 1) / 2 : 0);
            return versPixel(melange(k, {0.03f, 0.03f, 0.05f}, borne(b)), al);
        });
    } else if (ty == "posteriser") {
        const float n = std::max(2.f, std::round(v("niveaux"))) - 1, f = pc("force");
        chaquePixel(img, [&](int, int, QRgb p) {
            if (!qAlpha(p))
                return p;
            const Coul k = couleurDe(p);
            const Coul q{std::round(k.r * n) / n, std::round(k.g * n) / n, std::round(k.b * n) / n};
            return versPixel(melange(k, q, f), float(qAlpha(p)));
        });
    } else if (ty == "traits") {
        const float ep = std::max(0.5f, px("epaisseur")), fo = pc("force") * 1.6f, og = pc("origine");
        const int genre = choix("genre");
        const Coul k = coul("couleur");
        const QImage copie = img.copy();
        const Source s(copie);
        chaquePixel(img, [&](int x, int y, QRgb p) {
            const float b = borne(bord(s, x + 0.5f, y + 0.5f, ep) * fo - 0.03f), al = float(qAlpha(p));
            const Coul c = melange(genre == 1 ? Coul{0, 0, 0} : k, couleurDe(p), og);
            if (genre == 2)
                return versPixel(c, b * al);
            return versPixel(genre == 1 ? melange({1, 1, 1}, c, b) : Coul{c.r * b, c.g * b, c.b * b}, al);
        });
    } else if (ty == "eclat_clair") {
        const float r = px("rayon"), fo = pc("intensite"), se = pc("seuil");
        if (r <= 0 || fo <= 0)
            return;
        const bool choisie = choix("source") == 1;
        const Coul k = coul("couleur");
        const Source s(img);
        auto claire = [&](int x, int y) {
            const QRgb p = s.pixel(x, y);
            C4 c{qRed(p) / 255.f, qGreen(p) / 255.f, qBlue(p) / 255.f, 0};      // prémultiplié : un bord transparent éclaire moins
            const float l = std::max({c.r, c.g, c.b}), g = se >= 1 ? (l >= 1 ? 1.f : 0.f) : borne((l - se) / (1 - se));
            return choisie ? C4{k.r * g, k.g * g, k.b * g, 0} : c * g;
        };
        const Lumiere pres(w, h, r / 4, claire), loin(w, h, r, claire);         // un cœur vif et un halo large
        chaquePixel(img, [&](int x, int y, QRgb p) {
            const C4 g = (pres.lire(x, y) + loin.lire(x, y)) * fo;
            if (std::max({g.r, g.g, g.b}) < 0.0005f)
                return p;
            const float grain = hasard(x, y, 11) - 0.5f;                         // un dégradé sombre sans bandes
            auto un = [&](int a, float l) { return 255 - (255 - a) * std::exp(-l) + grain; };
            const float al = std::max({g.r, g.g, g.b});
            return versPixel(C4{un(qRed(p), g.r), un(qGreen(p), g.g), un(qBlue(p), g.b), qAlpha(p) == 255 ? 255.f : 255 - (255 - qAlpha(p)) * std::exp(-al) + grain});
        });
    } else if (ty == "cylindre") {
        // le dessin du calque, répété, collé autour d'un cylindre assez grand pour ne pas le déformer
        const QImage copie = img.copy();
        const Source s(copie);
        int x0 = w, x1 = -1, y0 = h, y1 = -1;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                if (qAlpha(s.l[size_t(y)][x]) > 8) {
                    x0 = std::min(x0, x);
                    x1 = std::max(x1, x);
                    y0 = std::min(y0, y);
                    y1 = y;
                }
        if (x1 < x0)
            return;
        const float n = std::max(1.f, std::round(v("copies"))), l = float(x1 - x0 + 1), tour = (l + px("espace")) * n, r = tour / float(2 * M_PI);
        const float cx = (x0 + x1 + 1) / 2.f, cy = (y0 + y1 + 1) / 2.f, demi = (y1 - y0 + 1) / 2.f;
        const double rot = std::fmod(valeur("rotation", 0), 360.0) / 360 * tour, inc = valeur("inclinaison", 0) * M_PI / 180;
        const float si = float(std::sin(inc)), co = float(std::cos(inc)), pe = pc("perspective"), sombre = 1 - pc("ombre");
        const bool plat = pe < 0.005f;
        const float recul = plat ? 0 : r * (1.15f + 1.4f / pe);              // distance de l'œil au centre
        const int faces = choix("faces");
        // couleur du cylindre au point (x, y) de l'écran ; œil en (0, 0, -recul), cylindre penché autour de l'axe horizontal
        auto rayon = [&](float x, float y) {
            C4 dessus;
            const float ox = plat ? x : 0, oy0 = plat ? y : 0, oz0 = plat ? -4 * r : -recul;
            const float dx = plat ? 0 : x, dy0 = plat ? 0 : y, dz0 = plat ? 1 : recul;
            const float oy = oy0 * co - oz0 * si, oz = oy0 * si + oz0 * co, dy = dy0 * co - dz0 * si, dz = dy0 * si + dz0 * co;
            const float a = dx * dx + dz * dz, b = ox * dx + oz * dz, c = ox * ox + oz * oz - r * r, d = b * b - a * c;
            if (d <= 0 || a < 1e-12f)
                return dessus;
            const float rd = std::sqrt(d);
            for (int k = 0; k < 2; ++k) {                                    // d'abord le côté le plus proche de l'œil
                const float q = (-b + (k ? rd : -rd)) / a, v3 = oy + dy * q;
                if (q <= 0 || (k ? faces == 1 : faces == 2) || std::abs(v3) > demi + 1)
                    continue;
                double u = std::atan2(ox + dx * q, -(oz + dz * q)) * r - rot + l / 2;
                const double pasCopie = tour / n;
                u -= std::floor(u / pasCopie) * pasCopie;
                if (u > l + 1 && u < pasCopie - 1)
                    continue;
                C4 z = s.lireVide(cx - l / 2 + float(u > l + 1 ? u - pasCopie : u), cy + v3);
                const float reste = 1 - dessus.a / 255;
                if (k)
                    z = {z.r * sombre, z.g * sombre, z.b * sombre, z.a};     // plus sombre, mais toujours couvrant
                dessus = dessus + z * reste;
            }
            return dessus;
        };
        chaquePixel(img, [&](int x, int y, QRgb) {
            const float X = x + 0.5f - cx, Y = y + 0.5f - cy;
            C4 c;                                                            // 9 points par pixel : bords nets, côtés serrés lisses
            for (int j = -1; j <= 1; ++j)
                for (int i = -1; i <= 1; ++i)
                    c = c + rayon(X + i / 3.f, Y + j / 3.f);
            return versPixel(c * (1 / 9.f));
        });
    } else if (ty == "gaufrage") {
        const float a = float(valeur("angle", 0) * M_PI / 180), d = std::max(0.3f, px("hauteur")), f = pc("force"), m = pc("melange");
        const float dx = std::sin(a) * d, dy = -std::cos(a) * d;
        const QImage copie = img.copy();
        const Source s(copie);
        chaquePixel(img, [&](int x, int y, QRgb p) {
            if (!qAlpha(p))
                return p;
            const C4 q = s.lire(x + 0.5f + dx, y + 0.5f + dy), r = s.lire(x + 0.5f - dx, y + 0.5f - dy);
            const float l = ((r.r - q.r) * 0.299f + (r.g - q.g) * 0.587f + (r.b - q.b) * 0.114f) / 255 * f;
            const Coul k = couleurDe(p);
            const float g = 0.5f + l;
            return versPixel(melange({g, g, g}, {k.r + l, k.g + l, k.b + l}, m), float(qAlpha(p)));
        });
    } else if (ty == "garder_couleur") {
        const Coul k = coul("couleur");
        const float tol = pc("tolerance"), dou = std::max(0.001f, pc("douceur")), f = pc("force");
        auto chroma = [](const Coul &c, float &u, float &q) {
            const float l = lum(c);
            u = c.r - l;
            q = c.b - l;
        };
        float ku, kv;
        chroma(k, ku, kv);
        const float kn = std::max(1e-3f, std::hypot(ku, kv));
        chaquePixel(img, [&](int, int, QRgb p) {
            if (!qAlpha(p))
                return p;
            const Coul c = couleurDe(p);
            float u, q;
            chroma(c, u, q);
            const float n = std::hypot(u, q);
            const float cosinus = n > 1e-4f ? (u * ku + q * kv) / (n * kn) : -1;
            const float ecart = std::acos(borne(cosinus, -1, 1)) / float(M_PI);        // 0 : même teinte, 1 : opposée
            const float garde = (1 - marche(tol, tol + dou, ecart)) * marche(0.02f, 0.09f, n);
            const float l = lum(c);
            return versPixel(melange(c, {l, l, l}, (1 - garde) * f), float(qAlpha(p)));
        });
    } else if (ty == "ecran_led") {
        const float ta = std::max(2.f, px("taille")), plein = 1 - pc("espace"), lu = pc("luminosite");
        const int genre = choix("genre");
        const int nx = int(W / ta) + 2, ny = int(H / ta) + 2;
        std::vector<C4> cases(size_t(nx) * ny);
        const QImage copie = img.copy();
        const Source s(copie);
        lignes(ny, [&](int j) {                         // couleur moyenne de chaque case
            for (int i = 0; i < nx; ++i) {
                const int x0 = int(i * ta), y0 = int(j * ta), x1 = std::min(w, std::max(x0 + 1, int((i + 1) * ta))), y1 = std::min(h, std::max(y0 + 1, int((j + 1) * ta)));
                const int px1 = std::max(1, (x1 - x0) / 8), py1 = std::max(1, (y1 - y0) / 8);
                C4 c;
                int n = 0;
                for (int y = y0; y < y1; y += py1)
                    for (int x = x0; x < x1; x += px1, ++n)
                        c = c + c4(s.pixel(x, y));
                cases[size_t(j) * nx + i] = n ? c * (1.f / n) : C4{};
            }
        });
        chaquePixel(img, [&](int x, int y, QRgb) {
            const int i = std::min(nx - 1, int((x + 0.5f) / ta)), j = std::min(ny - 1, int((y + 0.5f) / ta));
            const C4 c = cases[size_t(j) * nx + i];
            const float ux = (x + 0.5f) / ta - i - 0.5f, uy = (y + 0.5f) / ta - j - 0.5f, doux = std::max(0.02f, 0.7f / ta);
            float m = 0;
            C4 r{0, 0, 0, c.a};
            if (genre == 2) {
                const float bx = (ux + 0.5f) * 3;
                const int b = std::clamp(int(bx), 0, 2);
                m = (1 - marche(0.5f * plein - doux, 0.5f * plein + doux, std::abs(bx - b - 0.5f))) * (1 - marche(0.5f * (0.5f + plein / 2) - doux, 0.5f * (0.5f + plein / 2) + doux, std::abs(uy)));
                r.r = b == 0 ? c.r * 2 : 0;
                r.g = b == 1 ? c.g * 2 : 0;
                r.b = b == 2 ? c.b * 2 : 0;
            } else {
                const float d = genre == 0 ? std::hypot(ux, uy) : std::max(std::abs(ux), std::abs(uy));
                m = 1 - marche(0.5f * plein - doux, 0.5f * plein + doux, d);
                if (genre == 0)
                    m *= 1.12f - 0.5f * borne(d * 2);
                r = c;
            }
            const float k = m * lu;
            return versPixel(C4{r.r * k + c.a * 0.02f, r.g * k + c.a * 0.02f, r.b * k + c.a * 0.02f, c.a});
        });
    } else if (ty == "caracteres") {
        const float ta = std::max(3.f, px("taille")), tl = std::max(2.f, ta * 0.6f), og = pc("origine"), fond = pc("fond"), dens = pc("densite");
        const Coul k = coul("couleur");
        const double vit = v("vitesse") / 100;
        const bool pluie = choix("genre") == 1;
        // du plus clair (peu d'encre) au plus plein
        static const QString rampe = QStringLiteral(" .'`:-~+=*csaoe#%8B@");
        static const QString code = QStringLiteral("0123456789ABCDEFGHJKLNPRSTVXYZ<>=+*#%&{}[]$?/");
        const Lettres le = lettres(pluie ? code : rampe, int(std::ceil(tl)), int(std::ceil(ta)));
        const QImage copie = img.copy();
        const Source s(copie);
        chaquePixel(img, [&](int x, int y, QRgb p) {
            const int i = int((x + 0.5f) / tl), j = int((y + 0.5f) / ta);
            const float ux = (x + 0.5f) / tl - i, uy = (y + 0.5f) / ta - j;
            const C4 c = s.lire((i + 0.5f) * tl, (j + 0.5f) * ta);
            const float al = float(qAlpha(p));
            if (!pluie) {
                const float l = c.a > 0.5f ? (0.299f * c.r + 0.587f * c.g + 0.114f * c.b) / 255 : 0;
                const float m = le.en(int(borne(l) * (le.n - 1) + 0.5f), ux, uy);
                const Coul q = melange(k, c.a > 0.5f ? Coul{c.r / c.a, c.g / c.a, c.b / c.a} : k, og);
                const float A = std::max(m, fond) * al;
                return A < 0.5f ? QRgb(0) : versPixel(Coul{q.r * m, q.g * m, q.b * m}, A);
            }
            // chaque colonne : une ou deux gouttes qui descendent, avec une traînée qui pâlit
            float force = 0, tete = 0;
            const int nj = int(H / ta) + 1;
            for (int q = 0; q < 2; ++q) {
                if (hasard(i, q, graine + 1) > dens)
                    continue;
                const float longueur = 6 + hasard(i, q, graine + 2) * nj * 0.7f, tour = nj + longueur;
                const double pos = std::fmod(t * vit * (6 + 12 * hasard(i, q, graine + 3)) + hasard(i, q, graine + 4) * tour, double(tour));
                const float d = float(std::floor(pos)) - j;
                if (d >= 0 && d < longueur) {
                    force = std::max(force, 1 - d / longueur);
                    if (d < 1)
                        tete = 1;
                }
            }
            const int change = entier(t * 7 * (0.3 + hasard(i, j, graine + 6)) + hasard(i, j, graine + 7) * 10);
            const float m = force > 0 ? le.en(int(hasard(i * 131 + change, j, graine + 8) * le.n), ux, uy) * (0.15f + 0.85f * force) : 0;
            const Coul q = melange(melange(k, c.a > 0.5f ? Coul{c.r / c.a, c.g / c.a, c.b / c.a} : k, og), {0.92f, 1, 0.94f}, tete * 0.8f);
            const C4 dessous = c4(p) * (1 - fond) + C4{0, 0, 0, 255} * fond;
            const float reste = 1 - m;
            return versPixel(C4{dessous.r * reste + q.r * m * 255, dessous.g * reste + q.g * m * 255, dessous.b * reste + q.b * m * 255, dessous.a * reste + m * 255});
        });
    } else if (ty == "verre") {
        const int genre = choix("genre");
        const float fo = px("force"), ta = std::max(2.f, px("taille")), re = pc("reflets"), a = float(valeur("angle", 0) * M_PI / 180), ca = std::cos(a), sa = std::sin(a);
        const QImage copie = img.copy();
        const Source s(copie);
        chaquePixel(img, [&](int x, int y, QRgb) {
            const float X = x + 0.5f, Y = y + 0.5f;
            if (genre == 0) {                           // dépoli : petits éclats au hasard, 6 lectures pour rester doux
                C4 c;
                for (int i = 0; i < 6; ++i) {
                    const float an = hasard(x + i * 7919, y, graine) * float(2 * M_PI), d = std::sqrt(hasard(x, y + i * 6151, graine + 1)) * fo;
                    c = c + s.lire(X + std::cos(an) * d, Y + std::sin(an) * d);
                }
                c = c * (1.f / 6);
                const float g = (bruit(X / (ta * 0.12), Y / (ta * 0.12), 0, graine + 2) - 0.5f) * re * 0.35f * c.a;
                return versPixel(C4{c.r + g, c.g + g, c.b + g, c.a});
            }
            const float u = X * ca + Y * sa, q = -X * sa + Y * ca;
            const float fu = u / ta - std::floor(u / ta) - 0.5f, fq = q / ta - std::floor(q / ta) - 0.5f;
            float du, dq = 0, ombre;
            if (genre == 1) {
                du = fu * 2 * std::abs(fu * 2) * fo * 2;
                ombre = (std::pow(std::abs(fu * 2), 6.f) * -0.6f + borne(1 - std::abs(fu + 0.22f) * 9) * 0.45f) * re;
            } else {
                du = std::pow(std::abs(fu * 2), 3.f) * (fu > 0 ? 1 : -1) * fo * 3 + fu * fo;
                dq = std::pow(std::abs(fq * 2), 3.f) * (fq > 0 ? 1 : -1) * fo * 3 + fq * fo;
                const float bo = std::max(std::abs(fu), std::abs(fq)) * 2;
                ombre = (marche(0.9f, 1.f, bo) * -0.8f + borne(1 - std::abs(fu + fq + 0.45f) * 6) * 0.35f * borne(1 - bo * 0.8f)) * re;
            }
            C4 c = s.lire(X + du * ca - dq * sa, Y + du * sa + dq * ca);
            const float g = ombre * c.a;
            return versPixel(C4{c.r + g, c.g + g, c.b + g, c.a});
        });
    } else if (ty == "eau") {
        const float ta = std::max(2.f, px("taille")), fo = px("force"), lu = pc("lumiere"), te = pc("teinte");
        const Coul k = coul("couleur");
        const double T = t * v("vitesse") / 100;
        // hauteur de l'eau : trois couches qui glissent dans des sens différents
        auto hauteur = [&](double x, double y) {
            return bruit(x / ta + T * 0.35, y / ta * 1.6 + T * 0.2, T * 0.5, graine) + 0.55f * bruit(x / ta * 2.1 - T * 0.4, y / ta * 3.1, T * 0.8, graine + 21) +
                   0.3f * bruit(x / ta * 4.3, y / ta * 5.7 - T * 0.5, T * 1.1, graine + 43);
        };
        const QImage copie = img.copy();
        const Source s(copie);
        const double d = std::max(1.0, ta * 0.03);
        chaquePixel(img, [&](int x, int y, QRgb p) {
            if (!qAlpha(p) && fo < 0.01f)
                return p;
            const float h0 = hauteur(x, y), hx = (hauteur(x + d, y) - h0) / float(d) * ta * 0.33f, hy = (hauteur(x, y + d) - h0) / float(d) * ta * 0.33f;
            C4 c = s.lire(x + 0.5f + hx * fo, y + 0.5f + hy * fo);
            const float m = c.a / 255;
            c = c * (1 - te) + C4{k.r * 255 * m, k.g * 255 * m, k.b * 255 * m, c.a} * te;
            // lignes de lumière : là où deux nappes de bruit ont la même hauteur
            const float n1 = bruit(x / ta * 1.7 + T * 0.3, y / ta * 2.2, T * 0.7, graine + 60), n2 = bruit(x / ta * 1.7, y / ta * 2.2 - T * 0.25, T * 0.6, graine + 90);
            const float n3 = bruit(x / ta * 0.8 - T * 0.15, y / ta * 1.1, T * 0.4, graine + 120), n4 = bruit(x / ta * 3.9 - T * 0.3, y / ta * 4.8, T * 0.9, graine + 150);
            // plus fortes par endroits, et une deuxième trame plus fine
            const float l = (std::pow(borne(1 - std::abs(n1 - n2) * 3.4f), 6.f) * marche(0.25f, 0.75f, n3) + 0.45f * std::pow(borne(1 - std::abs(n4 - n1) * 3.f), 6.f) * marche(0.4f, 0.8f, 1 - n3)) * lu * 190 * m, creux = (h0 / 1.85f - 0.5f) * 60 * m * borne(lu + te);
            return versPixel(C4{c.r + l + creux, c.g + l + creux, c.b + l + creux, c.a});
        });
    } else if (ty == "reflet_eau") {
        // une étendue d'eau vue de côté : sous la ligne d'eau, l'image d'au-dessus à l'envers, déplacée par des vagues en
        // perspective (serrées et calmes au loin, larges et fortes devant)
        const float hz = pc("horizon") * H, ta = std::max(2.f, px("taille")), fo = px("force"), lu = pc("lumiere"), te = pc("teinte");
        const Coul k = coul("couleur");
        const double T = t * v("vitesse") / 100;
        const float fond = std::max(1.f, H - hz);
        const QImage copie = img.copy();
        const Source s(copie);
        chaquePixel(img, [&](int x, int y, QRgb p) {
            const float sous = y + 0.5f - hz;
            if (sous <= 0)
                return p;
            const float d = sous / fond, g = 0.07f + 0.93f * d;                       // g : grandeur des vagues à cette distance
            const double X = (x - W / 2) / double(ta) / g * 0.42, Z = std::log(double(g)) * fond / ta * 2.2;
            const float a = bruit(X + T * 0.25, Z + T * 0.7, T * 0.45, graine), b = bruit(X * 2.3 - T * 0.3, Z * 2.2 + T * 1.1, T * 0.8, graine + 31),
                        e = bruit(X * 5.1 + T * 0.2, Z * 4.4 + T * 1.6, T * 1.2, graine + 67);
            const float pente = (a - 0.5f) * 1.1f + (b - 0.5f) * 0.65f + (e - 0.5f) * 0.28f;
            const float cote = bruit(X * 1.7 + 40, Z * 1.8 + T * 0.8, T * 0.6, graine + 113) - 0.5f;
            const float bouge = fo * (0.12f + 0.88f * d);
            // jamais plus bas que la ligne d'eau, ni plus haut que l'image : le reflet y revient en miroir
            float yy = hz - std::abs(sous * std::min(1.f, hz / fond) + pente * bouge * 2.2f);
            yy = std::clamp(std::abs(yy), 0.5f, std::max(0.5f, H - 0.5f));
            const float xx = std::clamp(x + 0.5f + cote * bouge * 0.9f, 0.5f, W - 0.5f);
            C4 c = s.lire(xx, yy);
            const float m = c.a / 255, f = te * (0.55f + 0.45f * d);
            c = c * (1 - f) + C4{k.r * 255 * m, k.g * 255 * m, k.b * 255 * m, c.a} * f;
            // crêtes éclairées, creux plus sombres
            const float crete = std::pow(borne((pente + 0.12f) * 1.6f), 3.f) * lu, creux = borne(-pente * 1.2f) * lu * 0.5f;
            const float clair = (c.r + c.g + c.b) / 3 * 0.9f + (k.r + k.g + k.b) * 30 * m;
            return versPixel(C4{(c.r + clair * crete) * (1 - creux), (c.g + clair * crete) * (1 - creux), (c.b + clair * crete) * (1 - creux), c.a});
        });
    } else if (ty == "papier_froisse") {
        // l'image imprimée sur une feuille : facettes froissées, plis marqués, encre partie sur les arêtes
        const int nc = int(std::lround(v("colonnes"))), nl = int(std::lround(v("rangees")));
        const float fp = pc("plis"), ff = pc("froisse"), ta = std::max(4.f, px("taille")), de = px("decalage"), us = pc("usure"), ech = float(echelle);
        const double cad = v("cadence");
        const uint32_t g = graine + uint32_t(cad > 0 ? entier(t * cad + 1e-6) : 0) * 7919u;
        const Coul k = coul("papier");
        const QImage copie = img.copy();
        const Source s(copie);
        struct Relief { float nx = 0, ny = 0, arete = 0, pente = 0; };
        const auto facettes = [&](float x, float y, float cote, uint32_t gr) {     // une facette plate par point, une arête entre deux
            const float X = x / cote, Y = y / cote;
            const int ix = entier(X), iy = entier(Y);
            float d1 = 9, d2 = 9;
            int cx1 = 0, cy1 = 0, cx2 = 0, cy2 = 0;
            for (int j = -1; j <= 1; ++j)
                for (int i = -1; i <= 1; ++i) {
                    const int a = ix + i, b = iy + j;
                    const float d = std::hypot(a + hasard(a, b, gr) - X, b + hasard(a, b, gr + 1) - Y);
                    if (d < d1) {
                        d2 = d1, cx2 = cx1, cy2 = cy1;
                        d1 = d, cx1 = a, cy1 = b;
                    } else if (d < d2) {
                        d2 = d, cx2 = a, cy2 = b;
                    }
                }
            const float m = 0.5f - 0.5f * marche(0.f, 0.10f, d2 - d1);             // l'arête est arrondie
            Relief r;
            r.nx = mixf(hasard(cx1, cy1, gr + 2), hasard(cx2, cy2, gr + 2), m) * 2 - 1;
            r.ny = mixf(hasard(cx1, cy1, gr + 3), hasard(cx2, cy2, gr + 3), m) * 2 - 1;
            const float gx = X - (cx1 + hasard(cx1, cy1, gr)), gy = Y - (cy1 + hasard(cx1, cy1, gr + 1));
            r.pente = (gx * r.nx + gy * r.ny) * marche(0.f, 0.25f, d2 - d1);          // la facette est un peu courbe
            r.arete = 1 - marche(0.f, 0.045f, d2 - d1);
            return r;
        };
        const auto pli = [&](float p, float le_long, float total, int n, uint32_t gr, float &ombre, float &marque, float &pousse) {
            for (int i = 1; i <= n; ++i) {
                const float place = total * (i + (hasard(i, 3, gr) - 0.5f) * 0.12f) / (n + 1);
                const float d = (p - place) / ech - (bruit(le_long / ech / 90, i * 7.3, 0, gr) - 0.5f) * 9 - (bruit(le_long / ech / 9, i * 3.1, 5, gr) - 0.5f) * 3;
                const float sens = hasard(i, 9, gr) < 0.5f ? -1.f : 1.f, a = std::abs(d);
                ombre += sens * (d < 0 ? -1.f : 1.f) * (0.16f * std::exp(-a / 90) + 0.20f * std::exp(-a / 14)) - 0.55f * std::exp(-d * d / 3.5f);
                marque = std::max(marque, std::exp(-a / (5 + 9 * bruit(le_long / ech / 40, i * 1.7, 9, gr))));
                pousse += sens * (d < 0 ? -1.f : 1.f) * std::exp(-a / 70);
            }
        };
        chaquePixel(img, [&](int x, int y, QRgb) {
            const float X = x + 0.5f, Y = y + 0.5f;
            const float wx = X + (bruit(X / ta * 1.7, Y / ta * 1.7, 0, g + 50) - 0.5f) * ta * 0.22f, wy = Y + (bruit(X / ta * 1.7, Y / ta * 1.7, 3, g + 60) - 0.5f) * ta * 0.22f;
            const Relief A = facettes(wx, wy, ta, g + 100), B = facettes(wx + 31, wy + 17, ta * 0.37f, g + 200);
            const float ou = 0.35f + 0.65f * bruit(X / ta * 0.6, Y / ta * 0.6, 7, g + 70);      // plus froissé par endroits
            const float nx = (A.nx + B.nx * 0.45f) * ou, ny = (A.ny + B.ny * 0.45f) * ou;
            float ombre = 0, marque = 0, px1 = 0, py1 = 0;
            pli(X, Y, W, nc, g + 300, ombre, marque, px1);
            pli(Y, X, H, nl, g + 400, ombre, marque, py1);
            const float arete = std::max(A.arete, B.arete * 0.5f) * ou;
            // éclairé d'en haut à gauche
            float clair = 1 + ff * (-(nx * 0.6f + ny * 0.8f) * 0.15f + arete * 0.07f - (A.pente + B.pente * 0.5f) * ou * 0.16f) + fp * ombre * 0.62f;
            clair += (ff + fp) * 0.5f * ((bruit(X / ech / 1.6, Y / ech / 1.6, 1, g + 500) - 0.5f) * 0.09f + (bruit(X / ech / 14, Y / ech / 14, 2, g + 510) - 0.5f) * 0.06f);
            const float dx = de * (nx * 0.55f * std::min(1.f, ff * 2) + px1 * std::min(1.f, fp * 2)), dy = de * (ny * 0.55f * std::min(1.f, ff * 2) + py1 * std::min(1.f, fp * 2));
            C4 c = s.lire(std::clamp(X + dx, 0.5f, W - 0.5f), std::clamp(Y + dy, 0.5f, H - 0.5f));
            const float m = c.a / 255;
            // encre partie : grains sur les plis et les arêtes, quelques-uns ailleurs
            const float grain = bruit(X / ech / 2.2, Y / ech / 2.2, 4, g + 600) * 0.6f + bruit(X / ech / 7, Y / ech / 7, 6, g + 610) * 0.4f;
            const float bas = 1.02f - us * (0.16f + 0.80f * std::max(marque * std::min(1.f, fp * 2), arete * 0.62f * std::min(1.f, ff * 2)));
            const float use = std::min(1.f, us * 2) * marche(bas, bas + 0.10f, grain + 0.18f);
            c.r = mixf(c.r, 255 * m, use);
            c.g = mixf(c.g, 255 * m, use);
            c.b = mixf(c.b, 255 * m, use);
            clair = std::max(0.f, clair);
            return versPixel(C4{std::min(c.a, c.r * k.r * clair), std::min(c.a, c.g * k.g * clair), std::min(c.a, c.b * k.b * clair), c.a});
        });
    } else if (ty == "onde_choc") {
        const float pr = pc("progression");
        if (pr <= 0 || pr >= 1)
            return;
        const float cx = pc("centre_x") * W, cy = pc("centre_y") * H, la = std::max(2.f, px("largeur")), f = px("force") * (1 - pr * pr), ec = pc("eclat") * (1 - pr);
        const float loin = std::max({std::hypot(cx, cy), std::hypot(W - cx, cy), std::hypot(cx, H - cy), std::hypot(W - cx, H - cy)});
        const float r = pr * (loin + la);
        const QImage copie = img.copy();
        const Source s(copie);
        chaquePixel(img, [&](int x, int y, QRgb p) {
            const float dx = x + 0.5f - cx, dy = y + 0.5f - cy, d = std::hypot(dx, dy), u = (d - r) / la * 2;
            if (std::abs(u) >= 1 || d < 1e-3f)
                return p;
            const float bosse = (1 - u * u) * (1 - u * u), pousse = std::sin(u * float(M_PI)) * bosse * f;
            const C4 c = s.lire(x + 0.5f + dx / d * pousse, y + 0.5f + dy / d * pousse);
            const float l = bosse * borne(0.4f - u * 0.6f) * ec * c.a * 0.8f;
            return versPixel(C4{c.r + l, c.g + l, c.b + l, c.a});
        });
    } else if (ty == "metal_liquide") {
        const int genre = choix("genre");
        const float ta = std::max(4.f, px("taille")), co = pc("contraste"), op = pc("opacite");
        const double T = t * v("vitesse") / 100 * 0.35;
        static const Coul tons[5][4] = {{{0.16f, 0.07f, 0.01f}, {0.72f, 0.42f, 0.08f}, {1.0f, 0.80f, 0.32f}, {1.0f, 0.97f, 0.80f}},
                                        {{0.09f, 0.10f, 0.12f}, {0.42f, 0.45f, 0.50f}, {0.80f, 0.83f, 0.87f}, {1, 1, 1}},
                                        {{0.14f, 0.03f, 0.01f}, {0.60f, 0.24f, 0.10f}, {0.95f, 0.56f, 0.34f}, {1.0f, 0.90f, 0.80f}},
                                        {{0.01f, 0.03f, 0.12f}, {0.08f, 0.25f, 0.62f}, {0.45f, 0.72f, 1.0f}, {0.94f, 0.98f, 1.0f}},
                                        {{0.10f, 0.05f, 0.20f}, {0.60f, 0.40f, 0.80f}, {0.75f, 0.90f, 0.95f}, {1, 1, 1}}};
        // calculé au quart de la taille puis agrandi : la matière est lisse, et l'effet reste rapide
        const int pas = std::clamp(int(ta / 60), 1, 6), pw = w / pas + 2, ph = h / pas + 2;
        std::vector<float> ht(size_t(pw) * ph), hz(size_t(pw) * ph);
        lignes(ph, [&](int j) {
            for (int i = 0; i < pw; ++i) {
                const double x = double(i) * pas / ta, y = double(j) * pas / ta;
                const float a = bruits(x, y, T, graine, 2), b = bruits(x + 5.2, y + 1.3, T, graine + 31, 2);
                const double X = x + 2.6 * a, Y = y + 2.6 * b;
                ht[size_t(j) * pw + i] = bruits(X, Y, T * 1.3, graine + 57, 2);
                hz[size_t(j) * pw + i] = b;
            }
        });
        auto lireH = [&](const std::vector<float> &q, float x, float y) {
            x = borne(x / pas, 0, float(pw) - 1.001f);
            y = borne(y / pas, 0, float(ph) - 1.001f);
            const int i = int(x), j = int(y);
            const float fx = x - i, fy = y - j;
            const float *l = q.data() + size_t(j) * pw + i, *m = l + (j + 1 < ph ? pw : 0);
            const int un = i + 1 < pw ? 1 : 0;
            return mixf(mixf(l[0], l[un], fx), mixf(m[0], m[un], fx), fy);
        };
        const float d = std::max(1.f, float(pas));
        chaquePixel(img, [&](int x, int y, QRgb p) {
            if (!qAlpha(p))
                return p;
            const float h0 = lireH(ht, float(x), float(y));
            const float nx = (lireH(ht, x + d, float(y)) - h0) / d * ta * 0.9f, ny = (lireH(ht, float(x), y + d) - h0) / d * ta * 0.9f;
            const float inc = 1 / std::sqrt(1 + nx * nx + ny * ny);
            // reflet d'un décor imaginaire : bandes claires et sombres selon la pente
            float l = 0.5f + 0.5f * std::sin((h0 * 5.5f + ny * 0.8f - nx * 0.4f) * float(M_PI));
            l = mixf(l, borne((-nx * 0.5f - ny * 0.8f) * inc * 0.7f + 0.5f), 0.45f);
            l = borne((l - 0.5f) * (0.4f + co * 0.9f) + 0.5f);
            const Coul *q = tons[std::clamp(genre, 0, 4)];
            Coul c = l < 0.4f ? melange(q[0], q[1], l / 0.4f) : l < 0.8f ? melange(q[1], q[2], (l - 0.4f) / 0.4f) : melange(q[2], q[3], (l - 0.8f) / 0.2f);
            if (genre == 4) {
                const float an = (h0 * 2 + lireH(hz, float(x), float(y)) * 1.5f + l * 0.4f) * float(2 * M_PI);
                c = melange(c, {0.55f + 0.45f * std::cos(an), 0.55f + 0.45f * std::cos(an - 2.1f), 0.6f + 0.4f * std::cos(an + 2.1f)}, 0.55f);
            }
            return versPixel(melange(couleurDe(p), c, op), float(qAlpha(p)));
        });
    } else if (ty == "etoiles") {
        const int genre = choix("genre"), n = std::clamp(int(v("nombre")), 0, 10000);
        const float ta = px("taille"), tr = pc("trainee"), sc = pc("scintillement"), cx = pc("centre_x") * W, cy = pc("centre_y") * H, fond = pc("fond");
        const Coul k = coul("couleur");
        const double T = t * v("vitesse") / 100;
        if (fond > 0) {
            QPainter p(&img);
            p.fillRect(img.rect(), QColor(2, 3, 10, int(fond * 255 + 0.5f)));
        }
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing);
        for (int i = 0; i < n; ++i) {
            const float a = hasard(i, 1, graine), b = hasard(i, 2, graine), q = hasard(i, 3, graine), eclat = hasard(i, 4, graine);
            float x, y, r, m, x2, y2;
            if (genre == 0) {                               // profondeur z : 1 (loin) vers 0 (près)
                double z = std::fmod(q - T * 0.22, 1.0);
                if (z < 0)
                    z += 1;
                const float zf = std::max(0.02f, float(z)), ax = (a - 0.5f) * diag * 1.2f, ay = (b - 0.5f) * diag * 1.2f;
                const float z2 = std::min(1.2f, zf + std::min(0.35f, tr * 0.12f * std::max(0.15f, std::abs(v("vitesse")) / 100)) * zf);
                x = cx + ax * 0.16f / zf;
                y = cy + ay * 0.16f / zf;
                x2 = cx + ax * 0.16f / z2;
                y2 = cy + ay * 0.16f / z2;
                r = ta * std::min(2.2f, 0.12f / zf + 0.12f);
                m = borne((1 - zf) * 2.2f) * borne(zf * 14);
            } else if (genre == 1) {                        // trois profondeurs, les plus proches vont plus vite
                const float pr = 0.15f + 0.85f * q * q;
                double u = std::fmod(a - T * 0.12 * pr, 1.0);
                if (u < 0)
                    u += 1;
                const float marge = ta * 2 + tr * pr * W * 0.1f;
                x = float(u) * (W + 2 * marge) - marge;
                y = b * H;
                x2 = x + tr * pr * W * 0.08f * (v("vitesse") < 0 ? -1.f : 1.f);
                y2 = y;
                r = ta * (0.2f + 0.8f * pr);
                m = 0.3f + 0.7f * pr;
            } else {
                x = x2 = a * W;
                y = y2 = b * H;
                r = ta * (0.15f + 0.85f * q * q * q);
                m = 0.35f + 0.65f * eclat;
            }
            if (x < -diag || x > W + diag || y < -diag || y > H + diag)
                continue;
            const float si = genre == 2 ? std::max(sc, 0.f) : sc * 0.6f;
            m *= 1 - si * (0.5f + 0.5f * float(std::sin(t * (2 + 7 * eclat) * (genre == 2 ? std::max(0.f, std::abs(v("vitesse")) / 100) : 1.f) + i * 1.7)));
            if (m < 0.01f)
                continue;
            const float chaud = hasard(i, 5, graine) - 0.5f;    // étoiles un peu plus bleues ou plus orangées
            const QColor c(std::clamp(int((k.r + chaud * 0.2f) * 255), 0, 255), std::clamp(int(k.g * 255), 0, 255), std::clamp(int((k.b - chaud * 0.2f) * 255), 0, 255));
            QColor d = c;
            const float rr = std::max(r, 0.45f);
            if (r < rr)
                m *= std::max(0.25f, r / rr);                   // plus petite qu'un pixel : plus pâle
            if (std::hypot(x2 - x, y2 - y) > 1.2f) {
                QLinearGradient g(QPointF(x, y), QPointF(x2, y2));
                d.setAlphaF(borne(m));
                g.setColorAt(0, d);
                d.setAlphaF(0);
                g.setColorAt(1, d);
                p.setPen(QPen(QBrush(g), rr * 1.4, Qt::SolidLine, Qt::RoundCap));
                p.drawLine(QPointF(x, y), QPointF(x2, y2));
            }
            p.setPen(Qt::NoPen);
            if (rr > 1.6f) {
                QRadialGradient g(QPointF(x, y), rr * 2.4);
                d = c;
                d.setAlphaF(borne(m * 0.45f));
                g.setColorAt(0, d);
                d.setAlphaF(0);
                g.setColorAt(1, d);
                p.setBrush(g);
                p.drawEllipse(QPointF(x, y), rr * 2.4, rr * 2.4);
            }
            d = c;
            d.setAlphaF(borne(m));
            p.setBrush(d);
            p.drawEllipse(QPointF(x, y), rr, rr);
        }
    } else if (ty == "aurore") {
        const Coul c1 = coul("couleur1"), c2 = coul("couleur2");
        const float po = pc("position") * H, ha = std::max(1.f, pc("hauteur") * H), in = pc("intensite"), fond = pc("fond");
        const double T = t * v("vitesse") / 100;
        // trois rideaux : une ligne de base qui ondule et des rayons verticaux, calculés une fois par colonne
        struct Colonne { float base, force, haut; };
        std::vector<Colonne> cols(size_t(w) * 3);
        lignes(w, [&](int x) {
            for (int q = 0; q < 3; ++q) {
                const double u = x / double(W) * (2.2 + q) + q * 7.1;
                const float base = po + (bruits(u + T * 0.08 * (q % 2 ? -1 : 1), q * 3.0, T * 0.10, graine + uint32_t(q) * 13u, 3) - 0.5f) * ha * 1.1f - q * ha * 0.13f;
                const float rayons = 0.35f + 0.65f * bruits(u * 11 + T * 0.25, q, T * 0.4, graine + 200 + uint32_t(q), 2);
                const float nappe = marche(0.3f, 0.7f, bruit(u * 0.9 - T * 0.06, q + 0.5, T * 0.13, graine + 300));
                cols[size_t(x) * 3 + q] = {base, rayons * nappe * (1 - q * 0.22f), ha * (0.45f + 0.75f * bruit(u * 3, 9, T * 0.2, graine + 400 + uint32_t(q)))};
            }
        });
        chaquePixel(img, [&](int x, int y, QRgb p) {
            const float Y = y + 0.5f;
            C4 c = c4(p);
            if (fond > 0) {
                const float k = Y / H;
                c = c * (1 - fond) + C4{(2 + 8 * k) , (4 + 14 * k), (16 + 26 * k), 255} * fond;
            }
            float r = 0, g = 0, b = 0;
            for (int q = 0; q < 3; ++q) {
                const Colonne &o = cols[size_t(x) * 3 + q];
                const float d = (o.base - Y) / o.haut;          // 0 : bas du rideau, 1 : haut
                if (d < -0.12f || d > 1.6f)
                    continue;
                const float f = (d < 0 ? marche(-0.12f, 0, d) : std::exp(-d * 2.6f) * (1 - marche(1.2f, 1.6f, d))) * o.force * in;
                const Coul k = melange(c1, c2, marche(0.05f, 0.75f, d));
                r += k.r * f;
                g += k.g * f;
                b += k.b * f;
            }
            r = 1 - std::exp(-r * 1.3f);
            g = 1 - std::exp(-g * 1.3f);
            b = 1 - std::exp(-b * 1.3f);
            const float al = std::max({r, g, b});               // posée comme une lumière (mode Écran)
            return versPixel(C4{255 * r + c.r * (1 - r), 255 * g + c.g * (1 - g), 255 * b + c.b * (1 - b), 255 * al + c.a * (1 - al)});
        });
    } else if (ty == "fond_couleurs") {
        const Coul k[4] = {coul("couleur1"), coul("couleur2"), coul("couleur3"), coul("couleur4")};
        const double T = t * v("vitesse") / 100 * 0.35;
        const float dur = 26 - 22 * std::sqrt(pc("melange")), on = pc("ondulation") * 0.35f, op = pc("opacite"), ra = W / H;
        float px4[4], py4[4];
        for (int i = 0; i < 4; ++i) {
            const double a = hasard(i, 1, graine) * 2 * M_PI, b = hasard(i, 2, graine) * 2 * M_PI;
            px4[i] = (0.5f + 0.42f * float(std::sin(T * (0.7 + 0.23 * i) + a + i * M_PI / 2))) * ra;
            py4[i] = 0.5f + 0.42f * float(std::cos(T * (0.55 + 0.19 * i) + b + i * M_PI / 2));
        }
        chaquePixel(img, [&](int x, int y, QRgb p) {
            if (!qAlpha(p))
                return p;
            float u = (x + 0.5f) / H, q = (y + 0.5f) / H;
            if (on > 0) {
                const float du = bruit(u * 2.1, q * 2.1, T * 0.8, graine + 5) - 0.5f, dq = bruit(u * 2.1 + 9, q * 2.1, T * 0.8, graine + 6) - 0.5f;
                u += du * on * 2;
                q += dq * on * 2;
            }
            float s = 0;
            Coul c{0, 0, 0};
            for (int i = 0; i < 4; ++i) {
                const float d2 = (u - px4[i]) * (u - px4[i]) + (q - py4[i]) * (q - py4[i]), m = std::exp(-d2 * dur * 0.35f) + 1e-6f;
                c = {c.r + k[i].r * m, c.g + k[i].g * m, c.b + k[i].b * m};
                s += m;
            }
            // un peu de hasard, pour éviter les bandes dans les dégradés
            const float g = (hasard(x, y, graine + 40) - 0.5f) / 170;
            c = {c.r / s + g, c.g / s + g, c.b / s + g};
            return versPixel(melange(couleurDe(p), c, op), float(qAlpha(p)));
        });
    } else if (ty == "balayage") {
        const float pr = pc("progression");
        if (pr <= 0)
            return;
        if (pr >= 1) {
            img.fill(Qt::transparent);
            return;
        }
        const int genre = choix("genre");
        const bool inverse = choix("sens") == 1;
        const float a = float(std::fmod(valeur("angle", 0), 360.0) * M_PI / 180), dx = std::sin(a), dy = -std::cos(a), dou = std::max(0.002f, pc("douceur")), ta = std::max(2.f, px("taille"));
        const float cx = pc("centre_x") * W, cy = pc("centre_y") * H, lg = (std::abs(dx) * W + std::abs(dy) * H) / 2 + 1e-3f;
        const float loin = std::max({std::hypot(cx, cy), std::hypot(W - cx, cy), std::hypot(cx, H - cy), std::hypot(W - cx, H - cy)}) + 1e-3f;
        const float loinL = std::max(std::abs(cx), std::abs(W - cx)) + std::max(std::abs(cy), std::abs(H - cy)) + 1e-3f;
        chaquePixel(img, [&](int x, int y, QRgb p) {
            const float X = x + 0.5f, Y = y + 0.5f, u = (X - W / 2) * dx + (Y - H / 2) * dy, q = -(X - W / 2) * dy + (Y - H / 2) * dx;
            float m = 0;                                        // 0 : caché en premier, 1 : caché en dernier
            switch (genre) {
            case 0: m = u / lg / 2 + 0.5f; break;
            case 1: {
                m = (std::atan2(X - cx, -(Y - cy)) - a) / float(2 * M_PI);
                m -= std::floor(m);
                break;
            }
            case 2: m = 1 - std::hypot(X - cx, Y - cy) / loin; break;
            case 3: m = 1 - (std::abs(X - cx) + std::abs(Y - cy)) / loinL; break;
            case 4: m = u / ta - std::floor(u / ta); break;
            case 5: m = 1 - std::abs(u) / lg; break;
            case 6: m = hasard(int(X / ta), int(Y / ta), graine); break;
            default: {
                const int i = int(std::floor(u / ta)), j = int(std::floor(q / ta));
                m = (u / ta - i) / 2 + ((i + j) & 1 ? 0.5f : 0.f);
                break;
            }
            }
            if (inverse)
                m = 1 - m;
            const float garde = marche(0, dou, m - pr * (1 + dou) + dou);
            return garde >= 1 ? p : versPixel(c4(p) * garde);
        });
    } else if (ty == "tranches") {
        const float pr = pc("progression");
        if (pr <= 0)
            return;
        if (pr >= 1) {
            img.fill(Qt::transparent);
            return;
        }
        const bool vert = choix("sens") == 1;
        const int genre = choix("genre"), n = std::clamp(int(v("nombre")), 1, 500);
        const float lon = vert ? H : W, ob = pc("obturateur");
        std::vector<float> dep(size_t(n) + 1), vit(size_t(n) + 1);
        for (int i = 0; i <= n; ++i) {
            const float ret = genre == 0 ? 0 : genre == 1 ? float(i) / n * 0.6f : hasard(i, 1, graine) * 0.6f;
            const float cote = genre == 2 ? (hasard(i, 2, graine) < 0.5f ? -1.f : 1.f) : genre == 1 ? 1.f : (i % 2 ? -1.f : 1.f);
            const float u = genre == 0 ? pr : borne((pr - ret) / 0.4f);
            dep[size_t(i)] = cote * u * u * (3 - 2 * u) * (lon + 2);
            vit[size_t(i)] = 6 * u * (1 - u) * lon * 0.12f * ob;            // longueur du flou
        }
        const QImage copie = img.copy();
        const Source s(copie);
        chaquePixel(img, [&](int x, int y, QRgb) {
            const float X = x + 0.5f, Y = y + 0.5f;
            const int i = std::clamp(int((vert ? X / W : Y / H) * n), 0, n);
            const float d = dep[size_t(i)], l = vit[size_t(i)];
            const int m = std::clamp(int(l / 3) + 1, 1, 24);
            C4 c;
            for (int k = 0; k < m; ++k) {
                const float q = d + (m > 1 ? ((k + 0.5f) / m - 0.5f) * l : 0);
                c = c + (vert ? s.lireVide(X, Y - q) : s.lireVide(X - q, Y));
            }
            return versPixel(c * (1.f / m));
        });
    } else if (ty == "gribouillage") {
        const int genre = choix("genre"), passages = std::clamp(choix("passages"), 1, 12);
        const float ep = std::max(0.3f, px("epaisseur")), amp = px("desordre");
        const float a0 = std::min(pc("debut"), pc("fin")), a1 = std::max(pc("debut"), pc("fin"));
        const int32_t image = entier(t * v("cadence") + 1e-6);       // les traits changent d'un coup, comme redessinés
        const Coul c = coul("couleur");
        OptionsContours o;
        o.tolerance = std::max(0.5, 0.8 * echelle);
        o.aireMin = std::max(4.0, 40 * echelle * echelle);
        o.nombreMax = 200;
        const QVector<QPolygonF> cs = contoursImage(img, o);
        const QImage forme = img.copy();
        if (choix("dessous") == 0)
            img.fill(Qt::transparent);
        if (cs.isEmpty() || a1 <= a0)
            return;
        QRectF boite;
        for (const QPolygonF &q : cs)
            boite |= q.boundingRect();
        // écart d'un point : un bruit attaché au dessin (il suit le calque), un autre à chaque passage et à chaque image
        auto bouge = [&](const QPointF &p, int passage) {
            const double x = (p.x() - boite.x()) / (46 * echelle), y = (p.y() - boite.y()) / (46 * echelle);
            const uint32_t g = graine * 977u + uint32_t(passage) * 131u + uint32_t(image) * 7919u;
            const float k = amp * (passage ? 1.f : 0.6f);
            return p + QPointF((bruits(x, y, 0.5, g, 2) - 0.5f) * 2 * k, (bruits(x, y, 0.5, g + 51u, 2) - 0.5f) * 2 * k);
        };
        QPainter q(&img);
        q.setRenderHint(QPainter::Antialiasing);
        const QColor teinte = QColor::fromRgbF(borne(c.r), borne(c.g), borne(c.b));
        // une ligne brisée dont on ne dessine que la partie [a, b] (en longueur) ; par morceaux : bien plus rapide
        auto tracer = [&](const QPolygonF &l, double a, double b, double trait) {
            if (l.size() < 2 || b <= a)
                return;
            q.setPen(QPen(teinte, trait, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            std::vector<double> d(size_t(l.size()), 0);
            for (int i = 1; i < l.size(); ++i)
                d[size_t(i)] = d[size_t(i) - 1] + std::hypot(l[i].x() - l[i - 1].x(), l[i].y() - l[i - 1].y());
            const double L = d.back(), da = a * L, db = b * L;
            auto en = [&](int i, double s) {
                const double e = d[size_t(i)] - d[size_t(i) - 1];
                return l[i - 1] + (l[i] - l[i - 1]) * (e > 1e-9 ? std::clamp((s - d[size_t(i) - 1]) / e, 0.0, 1.0) : 0);
            };
            QPolygonF m;
            for (int i = 1; i < l.size(); ++i) {
                if (d[size_t(i)] < da || d[size_t(i) - 1] > db)
                    continue;
                if (m.isEmpty())
                    m << en(i, da);
                m << en(i, db);
                if (m.size() >= 120) {
                    q.drawPolyline(m);
                    m = QPolygonF{m.last()};
                }
            }
            if (m.size() > 1)
                q.drawPolyline(m);
        };
        if (genre != 0) {                                  // hachures : un seul trait qui va et vient dans la forme
            const double ang = std::fmod(double(v("angle")), 360.0) * M_PI / 180;
            const QPointF u(std::cos(ang), std::sin(ang)), n(-u.y(), u.x()), centre = boite.center();
            const double demi = std::hypot(boite.width(), boite.height()) / 2 + 1;
            const double pas = std::max({double(px("espacement")), 1.5, demi / 1500});
            const double saut = std::max(1.0, 3 * echelle), long_ = std::max(6.0, 24 * echelle);
            const Source s(forme);
            QVector<QPolygonF> traits;
            QPolygonF cours;
            bool retour = false;
            for (double y = -demi; y <= demi; y += pas, retour = !retour) {
                QVector<QPair<QPointF, QPointF>> bouts;
                bool dedans = false;
                QPointF debut, avant;
                for (double x = -demi; x <= demi + saut; x += saut) {
                    const QPointF p = centre + u * (retour ? -x : x) + n * y;
                    const bool la = x <= demi && p.x() >= 0 && p.y() >= 0 && p.x() < W && p.y() < H && qAlpha(s.pixel(int(p.x()), int(p.y()))) > 127;
                    if (la && !dedans)
                        debut = p;
                    if (!la && dedans)
                        bouts << qMakePair(debut, avant);
                    dedans = la;
                    avant = p;
                }
                for (const auto &[a, b] : bouts) {
                    if (!cours.isEmpty() && std::hypot(cours.last().x() - a.x(), cours.last().y() - a.y()) > pas * 3) {
                        traits << cours;
                        cours.clear();
                    }
                    const int k = std::clamp(int(std::hypot(b.x() - a.x(), b.y() - a.y()) / long_) + 1, 1, 400);
                    for (int i = 0; i <= k; ++i)
                        cours << bouge(a + (b - a) * (double(i) / k), 20);
                }
            }
            if (!cours.isEmpty())
                traits << cours;
            double total = 0, fait = 0;
            std::vector<double> lon;
            for (const QPolygonF &l : traits) {
                double d = 0;
                for (int i = 1; i < l.size(); ++i)
                    d += std::hypot(l[i].x() - l[i - 1].x(), l[i].y() - l[i - 1].y());
                lon.push_back(d);
                total += d;
            }
            for (int i = 0; i < traits.size(); ++i) {
                const double d = lon[size_t(i)];
                if (d > 1e-6)
                    tracer(traits[i], std::clamp((a0 * total - fait) / d, 0.0, 1.0), std::clamp((a1 * total - fait) / d, 0.0, 1.0), ep * 0.8);
                fait += d;
            }
        }
        if (genre != 1)
            for (const QPolygonF &f : cs) {
                // points réguliers le long du contour, depuis son coin en haut à gauche ; un peu plus d'un tour
                int dep = 0;
                for (int i = 1; i < f.size(); ++i)
                    if (f[i].x() + f[i].y() < f[dep].x() + f[dep].y())
                        dep = i;
                const double pas = std::max(2.0, 9 * echelle);
                QPolygonF tour;
                for (int i = 0; i < f.size(); ++i) {
                    const QPointF a = f[(dep + i) % f.size()], b = f[(dep + i + 1) % f.size()];
                    const int k = std::clamp(int(std::hypot(b.x() - a.x(), b.y() - a.y()) / pas) + 1, 1, 4000);
                    for (int j = 0; j < k; ++j)
                        tour << a + (b - a) * (double(j) / k);
                }
                const int n = int(tour.size()), plus = std::max(1, n / 25);
                for (int p = 0; p < passages; ++p) {
                    QPolygonF l;
                    for (int i = 0; i <= n + plus; ++i)
                        l << bouge(tour[i % n], i > n ? p + 40 : p);
                    tracer(l, a0, a1, ep * (p ? 0.45 + 0.35 * hasard(p, 3, graine) : 1.0));
                }
            }
    } else if (ty == "fuite_lumiere") {
        const Coul c1 = coul("couleur1"), c2 = coul("couleur2");
        const float in = pc("intensite"), la = std::max(0.01f, pc("largeur")), ecl = pc("eclats");
        const int cote = choix("cote");
        const double T = t * v("vitesse") / 100;
        const bool couche = cote >= 3;                     // haut ou bas : la bande est couchée
        const int nl = couche ? w : h;
        // le long du bord : force et largeur de la lumière, qui respire
        struct Bande { float f[2], l[2], m[2]; };
        std::vector<Bande> bs(size_t(std::max(1, nl)));
        for (int q = 0; q < 2; ++q) {
            const uint32_t g = graine * 31u + uint32_t(q) * 501u;
            const float va = mixf(1.f, marche(0.32f, 0.68f, bruit(T * 1.7, q * 4.0, 0.5, g)) * 1.5f, ecl);
            for (int i = 0; i < nl; ++i) {
                const double y = double(i) / std::max(1, nl);
                bs[size_t(i)].f[q] = va * marche(0.12f, 0.75f, bruits(y * 1.5 + T * 0.12, T * 0.33, q, g + 7, 2));
                bs[size_t(i)].l[q] = la * (0.45f + 1.0f * bruit(y * 2.1 - T * 0.2, T * 0.45, q + 3.0, g + 19));
                bs[size_t(i)].m[q] = bruit(y * 1.9 + 5, T * 0.4, q + 8.0, g + 29);
            }
        }
        const bool gauche = cote == 0 || cote == 1 || cote == 3, droite = cote == 0 || cote == 2 || cote == 4;
        chaquePixel(img, [&](int x, int y, QRgb p) {
            const float u = couche ? (y + 0.5f) / H : (x + 0.5f) / W;
            const Bande &b = bs[size_t(couche ? x : y)];
            float r = 0, g = 0, bl = 0;
            for (int q = 0; q < 2; ++q) {
                if (!(q ? droite : gauche))
                    continue;
                const float d = (q ? 1 - u : u) / b.l[q];
                if (d > 3)
                    continue;
                const float f = b.f[q] * std::exp(-d * d * 1.8f) * in;
                const Coul c = melange(c1, c2, borne(b.m[q] * 0.7f + d * 0.45f));
                const float blanc = borne(1 - d * 2.2f) * 0.45f;       // le cœur est presque blanc
                r += f * mixf(c.r, 1, blanc);
                g += f * mixf(c.g, 1, blanc);
                bl += f * mixf(c.b, 1, blanc);
            }
            r = borne(r) * 255, g = borne(g) * 255, bl = borne(bl) * 255;
            const C4 c = c4(p);
            const float a = std::max({r, g, bl});
            return versPixel(C4{c.r + r * (1 - c.r / 255), c.g + g * (1 - c.g / 255), c.b + bl * (1 - c.b / 255), c.a + a * (1 - c.a / 255)});
        });
    }
}

} // namespace motion
