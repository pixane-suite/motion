#include "effets.h"
#include "eclatement.h"
#include "ofx_hote.h"
#include "particules.h"
#include "incrustation.h"
#include "etalonnage.h"

#include <QPainter>

#include <algorithm>
#include <array>
#include <cstring>
#include <execution>
#include <numeric>
#include <thread>
#include <cmath>
#include <vector>

namespace motion {

const QVector<DescriptionEffet> &catalogueEffets()
{
    static const QVector<DescriptionEffet> c = [] {
    QVector<DescriptionEffet> v = {
        {"flou", N_("Flou gaussien"), N_("Flou et netteté"), {{"rayon", N_("Rayon"), {10}, 0, 500}}},
        {"flou_direction", N_("Flou directionnel"), N_("Flou et netteté"),
         {{"rayon", N_("Longueur"), {20}, 0, 500}, {"angle", N_("Angle"), {0}, -360, 360}}},
        {"ombre", N_("Ombre portée"), N_("Perspective"),
         {{"couleur", N_("Couleur"), {0, 0, 0}, 0, 255, true}, {"opacite", N_("Opacité"), {60}, 0, 100},
          {"angle", N_("Direction"), {135}, -360, 360}, {"distance", N_("Distance"), {12}, 0, 1000},
          {"douceur", N_("Douceur"), {12}, 0, 500}}},
        {"lueur", N_("Lueur"), N_("Styles"),
         {{"couleur", N_("Couleur"), {255, 201, 74}, 0, 255, true}, {"rayon", N_("Rayon"), {25}, 0, 500},
          {"force", N_("Intensité"), {100}, 0, 400},
          {"source", N_("Couleurs de la lueur"), {0}, 0, 1, false, {N_("Couleur choisie"), N_("Couleurs du calque")}}}},
        {"couleurs", N_("Luminosité et contraste"), N_("Couleurs"),
         {{"luminosite", N_("Luminosité"), {0}, -100, 100}, {"contraste", N_("Contraste"), {0}, -100, 100},
          {"saturation", N_("Saturation"), {0}, -100, 100}}},
        {"teinte", N_("Teinte"), N_("Couleurs"),
         {{"couleur", N_("Couleur"), {79, 124, 255}, 0, 255, true}, {"force", N_("Force"), {100}, 0, 100}}},
        {"remplir", N_("Remplir d'une couleur"), N_("Couleurs"),
         {{"couleur", N_("Couleur"), {255, 255, 255}, 0, 255, true}, {"opacite", N_("Opacité"), {100}, 0, 100}}},
        {"inverser", N_("Inverser les couleurs"), N_("Couleurs"), {{"force", N_("Force"), {100}, 0, 100}}},
        {"noir_blanc", N_("Noir et blanc"), N_("Couleurs"), {{"force", N_("Force"), {100}, 0, 100}}},
        {"mosaique", N_("Mosaïque"), N_("Styles"), {{"taille", N_("Taille des carrés"), {20}, 1, 500}}},
        {"vignette", N_("Vignette"), N_("Styles"),
         {{"force", N_("Force"), {60}, 0, 100}, {"taille", N_("Taille"), {70}, 0, 100}}},
        {"bruit", N_("Grain"), N_("Bruit"), {{"force", N_("Force"), {20}, 0, 100}}},
        {"bruit_fractal", N_("Bruit fractal"), N_("Bruit"),
         {{"genre", N_("Genre"), {0}, 0, 2, false, {N_("Doux"), N_("Turbulent"), N_("Crêtes")}},
          {"taille", N_("Taille"), {200}, 2, 5000}, {"complexite", N_("Complexité"), {5}, 1, 10},
          {"evolution", N_("Évolution"), {0}, -100000, 100000}, {"contraste", N_("Contraste"), {100}, 0, 1000},
          {"luminosite", N_("Luminosité"), {0}, -100, 100}, {"deplacement_x", N_("Défilement horizontal"), {0}, -100000, 100000},
          {"deplacement_y", N_("Défilement vertical"), {0}, -100000, 100000},
          {"mode", N_("Mode"), {0}, 0, 2, false, {N_("Remplacer les couleurs"), N_("Transparence (fumée, brume)"), N_("Mélanger (incrustation)")}},
          {"opacite", N_("Opacité"), {100}, 0, 100}, {"variante", N_("Variante"), {1}, 1, 1000}}},
        {"turbulence", N_("Turbulence"), N_("Distorsion"),
         {{"quantite", N_("Quantité"), {30}, -1000, 1000}, {"taille", N_("Taille"), {120}, 2, 5000},
          {"complexite", N_("Complexité"), {3}, 1, 10}, {"evolution", N_("Évolution"), {0}, -100000, 100000},
          {"variante", N_("Variante"), {1}, 1, 1000}}},
        {"coins", N_("Épingler les coins (perspective)"), N_("Distorsion"),
         {{"haut_gauche", N_("Coin haut gauche (%)"), {0, 0}, -500, 600}, {"haut_droit", N_("Coin haut droit (%)"), {100, 0}, -500, 600},
          {"bas_droit", N_("Coin bas droit (%)"), {100, 100}, -500, 600}, {"bas_gauche", N_("Coin bas gauche (%)"), {0, 100}, -500, 600}}},
        {"vagues", N_("Vagues"), N_("Distorsion"),
         {{"hauteur", N_("Hauteur"), {20}, -1000, 1000}, {"largeur", N_("Largeur"), {200}, 2, 5000},
          {"angle", N_("Direction"), {0}, -360, 360}, {"vitesse", N_("Vitesse (par seconde)"), {1}, -100, 100}}},
        {"eclatement", N_("Éclatement (fissures et morceaux)"), N_("Distorsion"),
         {{"debut", N_("Moment de l'impact (s)"), {1}, -100000, 100000},
          {"fissures", N_("Durée des fissures (s)"), {0.6}, 0, 60},
          {"centre_x", N_("Point d'impact horizontal (%)"), {50}, -100, 200},
          {"centre_y", N_("Point d'impact vertical (%)"), {50}, -100, 200},
          {"morceaux", N_("Nombre de morceaux"), {80}, 2, 2000},
          {"force", N_("Force de l'éclatement"), {300}, 0, 20000},
          {"gravite", N_("Gravité"), {1400}, -50000, 50000},
          {"rotation", N_("Rotation des morceaux (°/s)"), {220}, 0, 5000},
          {"bascule", N_("Morceaux qui basculent (3D)"), {1}, 0, 1, false, {N_("Non"), N_("Oui")}},
          {"epaisseur", N_("Épaisseur des fissures"), {2}, 0, 24},
          {"couleur", N_("Couleur des fissures"), {25, 20, 18}, 0, 255, true},
          {"disparition", N_("Disparition des morceaux (s)"), {1.2}, 0, 60},
          {"germe", N_("Variante"), {1}, 1, 1000}}},
        {"tourbillon", N_("Tourbillon"), N_("Distorsion"),
         {{"angle", N_("Angle"), {180}, -3600, 3600}, {"rayon", N_("Rayon"), {400}, 1, 10000},
          {"centre_x", N_("Centre horizontal (%)"), {50}, -100, 200}, {"centre_y", N_("Centre vertical (%)"), {50}, -100, 200}}},
        {"flou_radial", N_("Flou radial (zoom)"), N_("Flou et netteté"),
         {{"quantite", N_("Quantité"), {20}, 0, 100}, {"centre_x", N_("Centre horizontal (%)"), {50}, -100, 200},
          {"centre_y", N_("Centre vertical (%)"), {50}, -100, 200}}},
        {"flou_tournoyant", N_("Flou tournoyant"), N_("Flou et netteté"),
         {{"angle", N_("Angle"), {20}, 0, 360}, {"centre_x", N_("Centre horizontal (%)"), {50}, -100, 200},
          {"centre_y", N_("Centre vertical (%)"), {50}, -100, 200}}},
        {"ronge", N_("Bords rongés, brûlure"), N_("Transitions"),
         {{"progression", N_("Progression"), {0}, 0, 100}, {"taille", N_("Taille"), {120}, 2, 5000},
          {"complexite", N_("Complexité"), {5}, 1, 10}, {"douceur", N_("Douceur"), {3}, 0, 100},
          {"largeur_bord", N_("Largeur du bord brûlé"), {8}, 0, 100},
          {"couleur_bord", N_("Couleur du bord"), {255, 120, 20}, 0, 255, true},
          {"evolution", N_("Évolution"), {0}, -100000, 100000}, {"variante", N_("Variante"), {1}, 1, 1000}}},
        {"contour", N_("Contour"), N_("Styles de calque"),
         {{"couleur", N_("Couleur"), {255, 255, 255}, 0, 255, true}, {"taille", N_("Épaisseur"), {6}, 0, 500},
          {"position", N_("Position"), {0}, 0, 2, false, {N_("Extérieur"), N_("Centré"), N_("Intérieur")}},
          {"opacite", N_("Opacité"), {100}, 0, 100}}},
        {"lueur_interieure", N_("Lueur intérieure"), N_("Styles de calque"),
         {{"couleur", N_("Couleur"), {255, 240, 200}, 0, 255, true}, {"rayon", N_("Rayon"), {15}, 0, 500},
          {"force", N_("Intensité"), {100}, 0, 400}}},
        {"ombre_interieure", N_("Ombre intérieure"), N_("Styles de calque"),
         {{"couleur", N_("Couleur"), {0, 0, 0}, 0, 255, true}, {"opacite", N_("Opacité"), {70}, 0, 100},
          {"angle", N_("Direction"), {135}, -360, 360}, {"distance", N_("Distance"), {8}, 0, 1000},
          {"douceur", N_("Douceur"), {8}, 0, 500}}},
        {"biseau", N_("Biseau et relief"), N_("Styles de calque"),
         {{"taille", N_("Taille"), {12}, 1, 500}, {"profondeur", N_("Profondeur"), {100}, 0, 1000},
          {"angle", N_("Direction de la lumière"), {135}, -360, 360}, {"hauteur", N_("Hauteur de la lumière"), {35}, 0, 90},
          {"lumiere", N_("Couleur de la lumière"), {255, 255, 255}, 0, 255, true},
          {"force_lumiere", N_("Force de la lumière"), {75}, 0, 100},
          {"ombre", N_("Couleur de l'ombre"), {0, 0, 0}, 0, 255, true}, {"force_ombre", N_("Force de l'ombre"), {60}, 0, 100}}},
        {"extrusion", N_("Épaisseur (relief extrudé)"), N_("Styles de calque"),
         {{"profondeur", N_("Profondeur"), {24}, 0, 400}, {"angle", N_("Direction"), {60}, -360, 360},
          {"couleur", N_("Couleur des côtés"), {60, 60, 66}, 0, 255, true},
          {"melange", N_("Couleur des côtés : mélange (%)"), {50}, 0, 100},
          {"assombrir", N_("Ombre vers le fond (%)"), {70}, 0, 100}}},
        {"matiere", N_("Matière (or, argent, chrome…)"), N_("Styles de calque"),
         {{"matiere", N_("Matière"), {0}, 0, 5, false, {N_("Or"), N_("Argent"), N_("Chrome"), N_("Bronze"), N_("Cuivre"), N_("Or rose")}},
          {"taille", N_("Relief (taille du biseau)"), {10}, 0, 300}, {"angle", N_("Direction de la lumière"), {120}, -360, 360},
          {"brillance", N_("Reflets"), {70}, 0, 100}, {"reflets", N_("Bandes de reflet"), {1.6}, 0.2, 6},
          {"melange", N_("Mélange avec les couleurs du calque (%)"), {0}, 0, 100}}},
        {"ombre_longue", N_("Ombre longue"), N_("Styles de calque"),
         {{"couleur", N_("Couleur"), {0, 0, 0}, 0, 255, true}, {"opacite", N_("Opacité"), {45}, 0, 100},
          {"angle", N_("Direction"), {45}, -360, 360}, {"longueur", N_("Longueur"), {600}, 0, 10000},
          {"fondu", N_("S'efface vers le bout (%)"), {100}, 0, 100}}},
        {"degrade", N_("Dégradé"), N_("Styles de calque"),
         {{"couleur1", N_("Couleur de départ"), {255, 201, 74}, 0, 255, true},
          {"couleur2", N_("Couleur d'arrivée"), {240, 106, 42}, 0, 255, true},
          {"genre", N_("Genre"), {0}, 0, 2, false, {N_("Linéaire"), N_("Radial"), N_("Conique (tour complet)")}},
          {"angle", N_("Angle"), {90}, -3600, 3600}, {"echelle", N_("Étendue"), {100}, 1, 1000},
          {"decalage", N_("Décalage"), {0}, -100000, 100000}, {"opacite", N_("Opacité"), {100}, 0, 100}}},
        {"cellules", N_("Cellules (fissures, pierres)"), N_("Bruit"),
         {{"genre", N_("Genre"), {0}, 0, 2, false, {N_("Fissures"), N_("Pierres"), N_("Bulles (doux)")}},
          {"taille", N_("Taille"), {120}, 4, 5000}, {"epaisseur", N_("Épaisseur des fissures"), {6}, 0.5, 200},
          {"evolution", N_("Évolution"), {0}, -100000, 100000}, {"contraste", N_("Contraste"), {100}, 0, 1000},
          {"luminosite", N_("Luminosité"), {0}, -100, 100},
          {"mode", N_("Mode"), {0}, 0, 2, false, {N_("Remplacer les couleurs"), N_("Transparence (fumée, brume)"), N_("Mélanger (incrustation)")}},
          {"opacite", N_("Opacité"), {100}, 0, 100}, {"variante", N_("Variante"), {1}, 1, 1000}}},
        {"niveaux", N_("Niveaux"), N_("Couleurs"),
         {{"noir_entree", N_("Noir (entrée)"), {0}, 0, 255}, {"blanc_entree", N_("Blanc (entrée)"), {255}, 0, 255},
          {"gamma", N_("Tons moyens (gamma)"), {1}, 0.1, 10}, {"noir_sortie", N_("Noir (sortie)"), {0}, 0, 255},
          {"blanc_sortie", N_("Blanc (sortie)"), {255}, 0, 255},
          {"canal", N_("Canal"), {0}, 0, 3, false, {N_("Rouge, vert et bleu"), N_("Rouge"), N_("Vert"), N_("Bleu")}}}},
        {"courbes", N_("Courbes"), N_("Couleurs"),
         {{"ombres", N_("Ombres"), {0}, -100, 100}, {"tons_moyens", N_("Tons moyens"), {0}, -100, 100},
          {"hautes_lumieres", N_("Hautes lumières"), {0}, -100, 100},
          {"canal", N_("Canal"), {0}, 0, 3, false, {N_("Rouge, vert et bleu"), N_("Rouge"), N_("Vert"), N_("Bleu")}}}},
        {"seuil", N_("Seuil (noir et blanc net)"), N_("Couleurs"),
         {{"niveau", N_("Niveau"), {50}, 0, 100}, {"douceur", N_("Douceur"), {0}, 0, 50}}},
        {"temperature", N_("Température (chaud, froid)"), N_("Couleurs"),
         {{"temperature", N_("Température"), {30}, -100, 100}, {"teinte", N_("Teinte (vert, magenta)"), {0}, -100, 100}}},
        {"cinema", N_("Étalonnage cinéma (chaud)"), N_("Couleurs"),
         {{"chaud", N_("Hautes lumières chaudes"), {60}, 0, 100}, {"froid", N_("Ombres froides"), {40}, 0, 100},
          {"contraste", N_("Contraste (courbe en S)"), {30}, 0, 100}, {"saturation", N_("Saturation"), {10}, -100, 100},
          {"force", N_("Force"), {100}, 0, 100}}},
        {"rayons", N_("Rayons de lumière"), N_("Styles"),
         {{"centre_x", N_("Centre horizontal (%)"), {50}, -100, 200}, {"centre_y", N_("Centre vertical (%)"), {30}, -100, 200},
          {"longueur", N_("Longueur"), {40}, 0, 95}, {"intensite", N_("Intensité"), {100}, 0, 400},
          {"seuil", N_("Seuil de lumière"), {60}, 0, 100}, {"couleur", N_("Couleur"), {255, 230, 180}, 0, 255, true}}},
        {"aberration", N_("Aberration chromatique"), N_("Styles"),
         {{"force", N_("Force"), {8}, -200, 200}, {"centre_x", N_("Centre horizontal (%)"), {50}, -100, 200},
          {"centre_y", N_("Centre vertical (%)"), {50}, -100, 200}}},
        {"reflet", N_("Reflet"), N_("Styles de calque"),
         {{"distance", N_("Écart"), {0}, -1000, 1000}, {"opacite", N_("Opacité"), {40}, 0, 100},
          {"longueur", N_("Longueur du fondu"), {60}, 1, 100}, {"flou", N_("Flou"), {0}, 0, 200}}},
        {"echo", N_("Écho (traînées)"), N_("Temps"),
         {{"nombre", N_("Nombre d'échos"), {6}, 1, 50}, {"delai", N_("Écart (secondes)"), {0.04}, -2, 2},
          {"attenuation", N_("Force gardée à chaque écho"), {70}, 0, 100}}},
    };
    v += effetsParticules();
    v += effetsIncrustation();
    v += effetsEtalonnage();
    v += ofx::descriptions();   // modules OpenFX trouvés sur l'ordinateur
    return v;
    }();
    return c;
}

const DescriptionEffet *descriptionEffet(const QString &type)
{
    for (const DescriptionEffet &d : catalogueEffets())
        if (d.type == type)
            return &d;
    return nullptr;
}

Effet nouvelEffet(const QString &type)
{
    Effet e;
    e.type = type;
    if (const DescriptionEffet *d = descriptionEffet(type))
        for (const DescriptionParam &p : d->params)
            e.params.append({p.id, p.defaut});
    return e;
}

// ------------------------------------------------------------------ flou
namespace {

// flou en boîte sur une ligne (4 canaux prémultipliés), rayon r, de src vers dst
void boite(const uchar *src, uchar *dst, int n, int pas, int r)
{
    if (r <= 0) {
        for (int i = 0; i < n; ++i)
            for (int c = 0; c < 4; ++c)
                dst[i * pas + c] = src[i * pas + c];
        return;
    }
    const int d = 2 * r + 1;
    int s[4] = {0, 0, 0, 0};
    auto px = [&](int i) { return src + std::clamp(i, 0, n - 1) * pas; };
    for (int i = -r; i <= r; ++i)
        for (int c = 0; c < 4; ++c)
            s[c] += px(i)[c];
    for (int i = 0; i < n; ++i) {
        for (int c = 0; c < 4; ++c)
            dst[i * pas + c] = uchar((s[c] + d / 2) / d);
        const uchar *a = px(i - r), *b = px(i + r + 1);
        for (int c = 0; c < 4; ++c)
            s[c] += b[c] - a[c];
    }
}

// trois boîtes ≈ gaussienne d'écart type sigma
void rayonsBoites(double sigma, int r[3])
{
    const double ideal = std::sqrt(12 * sigma * sigma / 3 + 1);
    int wl = int(std::floor(ideal));
    if (wl % 2 == 0)
        --wl;
    const int wu = wl + 2;
    const double mIdeal = (12 * sigma * sigma - 3 * wl * wl - 12 * wl - 9) / (-4.0 * wl - 4);
    const int m = int(std::round(mIdeal));
    for (int i = 0; i < 3; ++i)
        r[i] = ((i < m ? wl : wu) - 1) / 2;
}

// boîte verticale sur les colonnes [x0, x1[ (en octets) : parcours ligne par ligne, une somme par colonne (lecture
// de la mémoire dans l'ordre : bien plus rapide que colonne par colonne) ; même calcul que boite()
void boiteVerticale(const uchar *src, uchar *dst, qsizetype ligne, int h, int x0, int x1, int r, std::vector<int> &s)
{
    const int largeur = x1 - x0;
    if (r <= 0) {
        for (int y = 0; y < h; ++y)
            std::memcpy(dst + y * ligne + x0, src + y * ligne + x0, size_t(largeur));
        return;
    }
    const int d = 2 * r + 1;
    s.assign(size_t(largeur), 0);
    auto rang = [&](int y) { return src + std::clamp(y, 0, h - 1) * ligne + x0; };
    for (int y = -r; y <= r; ++y) {
        const uchar *l = rang(y);
        for (int x = 0; x < largeur; ++x)
            s[size_t(x)] += l[x];
    }
    for (int y = 0; y < h; ++y) {
        uchar *o = dst + y * ligne + x0;
        const uchar *a = rang(y - r), *b = rang(y + r + 1);
        for (int x = 0; x < largeur; ++x) {
            o[x] = uchar((s[size_t(x)] + d / 2) / d);
            s[size_t(x)] += b[x] - a[x];
        }
    }
}

void flouAxe(QImage &img, double sigma, bool horizontal)
{
    if (sigma < 0.3)
        return;
    int r[3];
    rayonsBoites(sigma, r);
    const int w = img.width(), h = img.height();
    uchar *base = img.bits();                   // une seule fois (copie éventuelle de l'image faite ici)
    const qsizetype ligne = img.bytesPerLine();
    const int coeurs = std::max(1, int(std::thread::hardware_concurrency()));
    if (horizontal) {
        // chaque ligne est contiguë : toutes les lignes en même temps, par paquets
        const int paquets = std::max(1, std::min(h, coeurs * 4));
        std::vector<int> numeros(static_cast<size_t>(paquets));
        std::iota(numeros.begin(), numeros.end(), 0);
        std::for_each(std::execution::par, numeros.begin(), numeros.end(), [&](int k) {
            std::vector<uchar> a(size_t(w) * 4), b(size_t(w) * 4);
            for (int l = k * h / paquets; l < (k + 1) * h / paquets; ++l) {
                uchar *depart = base + l * ligne;
                std::memcpy(a.data(), depart, size_t(w) * 4);
                boite(a.data(), b.data(), w, 4, r[0]);
                boite(b.data(), a.data(), w, 4, r[1]);
                boite(a.data(), b.data(), w, 4, r[2]);
                std::memcpy(depart, b.data(), size_t(w) * 4);
            }
        });
        return;
    }
    // vertical : bandes de colonnes en même temps, trois passes par une image de travail
    std::vector<uchar> tampon(size_t(ligne) * h);
    const int octets = w * 4;
    const int paquets = std::max(1, std::min(octets / 64, coeurs * 2));
    std::vector<int> numeros(static_cast<size_t>(paquets));
    std::iota(numeros.begin(), numeros.end(), 0);
    std::for_each(std::execution::par, numeros.begin(), numeros.end(), [&](int k) {
        const int x0 = k * octets / paquets / 4 * 4, x1 = (k + 1) * octets / paquets / 4 * 4;
        if (x1 <= x0)
            return;
        std::vector<int> s;
        boiteVerticale(base, tampon.data(), ligne, h, x0, x1, r[0], s);
        boiteVerticale(tampon.data(), base, ligne, h, x0, x1, r[1], s);
        boiteVerticale(base, tampon.data(), ligne, h, x0, x1, r[2], s);
        for (int y = 0; y < h; ++y)
            std::memcpy(base + y * ligne + x0, tampon.data() + y * ligne + x0, size_t(x1 - x0));
    });
}

QColor couleurParam(const Effet &e, const QString &id, double t)
{
    const Propriete *p = e.param(id);
    if (!p)
        return Qt::black;
    const auto v = p->a(t);
    return QColor(std::clamp(int(v.value(0)), 0, 255), std::clamp(int(v.value(1)), 0, 255),
                  std::clamp(int(v.value(2)), 0, 255));
}

double val(const Effet &e, const QString &id, double t, double defaut = 0)
{
    const Propriete *p = e.param(id);
    return p ? p->a1(t) : defaut;
}

// image remplie d'une couleur là où img a de l'alpha (silhouette)
QImage silhouette(const QImage &img, const QColor &c, double opacite)
{
    QImage s(img.size(), QImage::Format_ARGB32_Premultiplied);
    s.fill(Qt::transparent);
    QPainter p(&s);
    p.drawImage(0, 0, img);
    p.setCompositionMode(QPainter::CompositionMode_SourceIn);
    QColor k = c;
    k.setAlphaF(std::clamp(opacite, 0.0, 1.0));
    p.fillRect(s.rect(), k);
    return s;
}

template<typename F> void pixels(QImage &img, F f)
{
    for (int y = 0; y < img.height(); ++y) {
        QRgb *l = reinterpret_cast<QRgb *>(img.scanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            const int a = qAlpha(l[x]);
            if (a == 0)
                continue;
            // dé-prémultiplier, calculer en 0..1, re-prémultiplier
            double r = qRed(l[x]) * 255.0 / a / 255, g = qGreen(l[x]) * 255.0 / a / 255,
                   b = qBlue(l[x]) * 255.0 / a / 255;
            f(r, g, b, x, y);
            auto c8 = [&](double v) { return int(std::clamp(v, 0.0, 1.0) * a + 0.5); };
            l[x] = qRgba(c8(r), c8(g), c8(b), a);
        }
    }
}

// ---- bruit de Perlin 3D (toujours le même pour une variante) et bruit fractal
struct Perlin {
    int p[512];
    explicit Perlin(int graine)
    {
        for (int i = 0; i < 256; ++i)
            p[i] = i;
        uint32_t x = uint32_t(graine) * 2654435761u + 1013904223u;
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
    double bruit(double x, double y, double z) const     // environ -1..1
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
    // somme d'octaves ; genre 0 : doux (-1..1 environ), 1 : turbulent (0..1), 2 : crêtes (0..1)
    double fractal(double x, double y, double z, int octaves, int genre) const
    {
        double s = 0, a = 1, total = 0;
        for (int o = 0; o < octaves; ++o) {
            double n = bruit(x, y, z + o * 17.3);
            if (genre == 1)
                n = std::abs(n);
            else if (genre == 2)
                n = 1 - std::abs(n), n *= n;
            s += n * a;
            total += a;
            a *= 0.5;
            x *= 2;
            y *= 2;
        }
        return s / total;
    }
};

// lignes de l'image calculées en parallèle
template<typename F> void parLignes(int h, F f)
{
    std::vector<int> l(size_t(std::max(0, h)));
    std::iota(l.begin(), l.end(), 0);
    std::for_each(std::execution::par, l.begin(), l.end(), f);
}

// pixel (prémultiplié) entre quatre pixels ; dehors : transparent
inline void lire(const QImage &s, double x, double y, double out[4])
{
    out[0] = out[1] = out[2] = out[3] = 0;
    const int w = s.width(), h = s.height();
    const double fx = std::floor(x), fy = std::floor(y);
    const int x0 = int(fx), y0 = int(fy);
    const double ax = x - fx, ay = y - fy;
    for (int j = 0; j < 2; ++j) {
        const int yy = y0 + j;
        if (yy < 0 || yy >= h)
            continue;
        const QRgb *l = reinterpret_cast<const QRgb *>(s.constScanLine(yy));
        for (int i = 0; i < 2; ++i) {
            const int xx = x0 + i;
            if (xx < 0 || xx >= w)
                continue;
            const double k = (i ? ax : 1 - ax) * (j ? ay : 1 - ay);
            const QRgb c = l[xx];
            out[0] += qRed(c) * k;
            out[1] += qGreen(c) * k;
            out[2] += qBlue(c) * k;
            out[3] += qAlpha(c) * k;
        }
    }
}

inline QRgb ecrire(const double v[4], double n)
{
    auto c = [&](double x) { return std::clamp(int(x / n + 0.5), 0, 255); };
    const int a = c(v[3]);
    return qRgba(std::min(c(v[0]), a), std::min(c(v[1]), a), std::min(c(v[2]), a), a);
}

// déforme : chaque pixel (x, y) prend la couleur de source(x, y) donnée par f (en pixels de l'image)
template<typename F> void deformer(QImage &img, F f)
{
    const QImage src = img.copy();
    parLignes(img.height(), [&](int y) {
        QRgb *l = reinterpret_cast<QRgb *>(img.scanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            double sx, sy, v[4];
            f(x + 0.5, y + 0.5, sx, sy);
            lire(src, sx - 0.5, sy - 0.5, v);
            l[x] = ecrire(v, 1);
        }
    });
}

// flou le long d'un chemin en 3 passes : chaque passe fait la moyenne de m points le long d'une part du chemin (1,
// 1/m, 1/m²) ; ensemble, cela fait m³ points régulièrement répartis, pour 3 m calculs par pixel.
// f(x, y, s, sx, sy) : point du chemin pour s (en part de la longueur totale ; s peut être négatif).
template<typename F> void flouChemin(QImage &img, int m, bool centre, F f)
{
    m = std::clamp(m, 1, 12);
    if (m < 2)
        return;
    double part = 1;
    for (int passe = 0; passe < 3; ++passe) {
        const QImage src = img.copy();
        parLignes(img.height(), [&](int y) {
            QRgb *l = reinterpret_cast<QRgb *>(img.scanLine(y));
            for (int x = 0; x < img.width(); ++x) {
                double somme[4] = {0, 0, 0, 0}, v[4];
                for (int i = 0; i < m; ++i) {
                    double sx, sy;
                    const double u = (i + 0.5) / m;
                    f(x + 0.5, y + 0.5, (centre ? u - 0.5 : u) * part, sx, sy);
                    lire(src, sx - 0.5, sy - 0.5, v);
                    for (int c = 0; c < 4; ++c)
                        somme[c] += v[c];
                }
                l[x] = ecrire(somme, m);
            }
        });
        part /= m;
    }
}

// nombre de points par passe pour qu'ensemble ils soient espacés d'environ 1 pixel sur une longueur de L pixels
inline int pointsParPasse(double L)
{
    return std::clamp(int(std::ceil(std::cbrt(std::max(1.0, L)))), 1, 12);
}

// ---- cellules : un point par case de la grille, toujours le même pour une variante
inline uint32_t hacher(int x, int y, int v)
{
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(v) * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
inline double hasard01(uint32_t h)
{
    return (h & 0xffffff) / double(0x1000000);
}

// ---- styles de calque : transparence, distances au bord
std::vector<float> alphas(const QImage &img)
{
    std::vector<float> a(size_t(img.width()) * img.height());
    for (int y = 0; y < img.height(); ++y) {
        const QRgb *l = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = 0; x < img.width(); ++x)
            a[size_t(y) * img.width() + x] = qAlpha(l[x]) / 255.f;
    }
    return a;
}

// distance (au carré) 1D de Felzenszwalb et Huttenlocher : d[i] = min_j (i - j)² + f[j]
void distance1D(const float *f, float *d, int n, std::vector<int> &v, std::vector<float> &z)
{
    const float infini = 1e20f;
    v.resize(size_t(n));
    z.resize(size_t(n) + 1);
    int k = 0;
    v[0] = 0;
    z[0] = -infini;
    z[1] = infini;
    for (int q = 1; q < n; ++q) {
        float s;
        while (true) {
            const int p = v[size_t(k)];
            s = ((f[q] + float(q) * q) - (f[p] + float(p) * p)) / (2.f * q - 2.f * p);
            if (s <= z[size_t(k)] && k > 0)
                --k;
            else
                break;
        }
        if (s <= z[size_t(k)]) {             // k == 0
            v[0] = q;
            z[0] = -infini;
            z[1] = infini;
            continue;
        }
        ++k;
        v[size_t(k)] = q;
        z[size_t(k)] = s;
        z[size_t(k) + 1] = infini;
    }
    k = 0;
    for (int q = 0; q < n; ++q) {
        while (z[size_t(k) + 1] < q)
            ++k;
        const int p = v[size_t(k)];
        d[q] = float(q - p) * (q - p) + f[p];
    }
}

// distance (pixels) de chaque pixel au plus proche pixel « dedans » (opaque à moitié ou plus) ou « dehors »
std::vector<float> distances(const std::vector<float> &a, int w, int h, bool versOpaque)
{
    const float infini = 1e20f;
    std::vector<float> g(a.size());
    for (size_t i = 0; i < a.size(); ++i)
        g[i] = ((a[i] >= 0.5f) == versOpaque) ? 0.f : infini;
    parLignes(h, [&](int y) {
        thread_local std::vector<int> v;
        thread_local std::vector<float> z, f, d;
        f.assign(g.begin() + qsizetype(y) * w, g.begin() + qsizetype(y + 1) * w);
        d.resize(size_t(w));
        distance1D(f.data(), d.data(), w, v, z);
        std::copy(d.begin(), d.end(), g.begin() + qsizetype(y) * w);
    });
    parLignes(w, [&](int x) {
        thread_local std::vector<int> v;
        thread_local std::vector<float> z, f, d;
        f.resize(size_t(h));
        d.resize(size_t(h));
        for (int y = 0; y < h; ++y)
            f[size_t(y)] = g[size_t(y) * w + x];
        distance1D(f.data(), d.data(), h, v, z);
        for (int y = 0; y < h; ++y)
            g[size_t(y) * w + x] = std::sqrt(d[size_t(y)]);
    });
    return g;
}

// image d'une couleur unie dont la transparence est donnée (0..1 par pixel)
QImage depuisAlphas(const std::vector<float> &a, int w, int h, const QColor &c, double opacite)
{
    QImage s(w, h, QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < h; ++y) {
        QRgb *l = reinterpret_cast<QRgb *>(s.scanLine(y));
        for (int x = 0; x < w; ++x) {
            const int al = std::clamp(int(a[size_t(y) * w + x] * opacite * 255 + 0.5), 0, 255);
            l[x] = qRgba(c.red() * al / 255, c.green() * al / 255, c.blue() * al / 255, al);
        }
    }
    return s;
}

// rectangle des pixels visibles (vide : rien)
QRect boiteVisible(const QImage &img)
{
    int x0 = img.width(), y0 = img.height(), x1 = -1, y1 = -1;
    for (int y = 0; y < img.height(); ++y) {
        const QRgb *l = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = 0; x < img.width(); ++x)
            if (qAlpha(l[x]) > 4) {
                x0 = std::min(x0, x);
                x1 = std::max(x1, x);
                y0 = std::min(y0, y);
                y1 = std::max(y1, y);
            }
    }
    return x1 < 0 ? QRect() : QRect(QPoint(x0, y0), QPoint(x1, y1));
}

} // namespace

void flouter(QImage &img, double rayonX, double rayonY)
{
    if (img.format() != QImage::Format_ARGB32_Premultiplied)
        img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    flouAxe(img, rayonX / 2.0, true);
    flouAxe(img, rayonY / 2.0, false);
}

void appliquerEffet(QImage &img, const Effet &e, double t, double echelle)
{
    if (!e.actif)
        return;
    // image à soi avant tout calcul en parallèle : une image partagée (calque d'effets) serait sinon « détachée »
    // par plusieurs fils à la fois (plantage)
    if (img.format() != QImage::Format_ARGB32_Premultiplied)
        img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    (void)img.bits();
    const QString &ty = e.type;
    if (ty.startsWith(QLatin1String("ofx:"))) {   // module OpenFX (absent ou en panne : image inchangée)
        ofx::appliquer(img, e, t, echelle);
        return;
    }
    if (ty == "flou") {
        const double r = val(e, "rayon", t) * echelle;
        flouter(img, r, r);
    } else if (ty == "flou_direction") {
        const double r = val(e, "rayon", t) * echelle, a = val(e, "angle", t) * M_PI / 180;
        flouter(img, std::abs(std::cos(a)) * r, std::abs(std::sin(a)) * r);
    } else if (ty == "ombre") {
        const double a = val(e, "angle", t) * M_PI / 180, d = val(e, "distance", t) * echelle;
        QImage s = silhouette(img, couleurParam(e, "couleur", t), val(e, "opacite", t) / 100);
        flouter(s, val(e, "douceur", t) * echelle, val(e, "douceur", t) * echelle);
        QImage r(img.size(), QImage::Format_ARGB32_Premultiplied);
        r.fill(Qt::transparent);
        QPainter p(&r);
        p.drawImage(QPointF(std::sin(a) * d, -std::cos(a) * d), s);
        p.drawImage(0, 0, img);
        p.end();
        img = r;
    } else if (ty == "lueur") {
        // couleur choisie, ou les couleurs du calque lui-même (un bord arc-en-ciel garde ses couleurs)
        QImage s = val(e, "source", t) > 0.5 ? img.convertToFormat(QImage::Format_ARGB32_Premultiplied)
                                             : silhouette(img, couleurParam(e, "couleur", t), 1);
        const double r = val(e, "rayon", t) * echelle;
        flouter(s, r, r);
        QImage res(img.size(), QImage::Format_ARGB32_Premultiplied);
        res.fill(Qt::transparent);
        QPainter p(&res);
        double force = val(e, "force", t) / 100;
        while (force > 0) {                     // au-delà de 100 % : la lueur est posée plusieurs fois
            p.setOpacity(std::min(1.0, force));
            p.drawImage(0, 0, s);
            force -= 1;
        }
        p.setOpacity(1);
        p.drawImage(0, 0, img);
        p.end();
        img = res;
    } else if (ty == "contour") {
        const int w = img.width(), h = img.height();
        const double ep = val(e, "taille", t) * echelle, op = val(e, "opacite", t) / 100;
        const int pos = int(val(e, "position", t) + 0.5);
        const QColor k = couleurParam(e, "couleur", t);
        const std::vector<float> a = alphas(img);
        QImage res(img.size(), QImage::Format_ARGB32_Premultiplied);
        res.fill(Qt::transparent);
        QPainter p(&res);
        if (pos != 2) {                         // extérieur (ou moitié dehors) : sous le calque
            const double e2 = pos == 1 ? ep / 2 : ep;
            std::vector<float> d = distances(a, w, h, true);
            for (float &v : d)
                v = float(std::clamp(e2 + 0.5 - v, 0.0, 1.0));
            p.drawImage(0, 0, depuisAlphas(d, w, h, k, op));
        }
        p.drawImage(0, 0, img);
        if (pos != 0) {                         // intérieur (ou moitié dedans) : sur le calque, dans sa forme
            const double e2 = pos == 1 ? ep / 2 : ep;
            std::vector<float> d = distances(a, w, h, false);
            for (size_t i = 0; i < d.size(); ++i)
                d[i] = float(std::clamp(e2 + 0.5 - d[i], 0.0, 1.0));
            p.setCompositionMode(QPainter::CompositionMode_SourceAtop);
            p.drawImage(0, 0, depuisAlphas(d, w, h, k, op));
        }
        p.end();
        img = res;
    } else if (ty == "lueur_interieure" || ty == "ombre_interieure") {
        // l'extérieur du calque (transparence inversée), flouté, vu seulement à l'intérieur
        const bool ombre = ty == "ombre_interieure";
        const int w = img.width(), h = img.height();
        std::vector<float> a = alphas(img);
        for (float &v : a)
            v = 1.f - v;
        QImage s = depuisAlphas(a, w, h, couleurParam(e, "couleur", t), 1);
        if (ombre) {
            const double an = val(e, "angle", t) * M_PI / 180, d = val(e, "distance", t) * echelle;
            QImage dec(img.size(), QImage::Format_ARGB32_Premultiplied);
            dec.fill(couleurParam(e, "couleur", t));    // ce qui entre par le bord opposé : de l'ombre aussi
            QPainter q(&dec);
            q.setCompositionMode(QPainter::CompositionMode_Source);
            q.drawImage(QPointF(std::sin(an) * d, -std::cos(an) * d), s);
            q.end();
            s = dec;
            flouter(s, val(e, "douceur", t) * echelle, val(e, "douceur", t) * echelle);
        } else {
            const double rr = val(e, "rayon", t) * echelle;
            flouter(s, rr, rr);
        }
        QPainter p(&img);
        p.setCompositionMode(QPainter::CompositionMode_SourceAtop);
        double force = ombre ? val(e, "opacite", t) / 100 : val(e, "force", t) / 100;
        while (force > 0) {
            p.setOpacity(std::min(1.0, force));
            p.drawImage(0, 0, s);
            force -= 1;
        }
    } else if (ty == "extrusion") {
        // épaisseur : le calque recopié pas à pas dans une direction, sous l'image, de plus en plus sombre vers le fond
        // (lettres en relief) ; les côtés gardent la matière du calque, mêlée à la couleur choisie
        const double prof = val(e, "profondeur", t) * echelle;
        const int n = std::clamp(int(std::ceil(prof)), 0, 400);
        if (n > 0) {
            const double an = val(e, "angle", t) * M_PI / 180;
            const double melange = std::clamp(val(e, "melange", t) / 100, 0.0, 1.0);
            const double sombre = std::clamp(val(e, "assombrir", t) / 100, 0.0, 1.0);
            QImage cote = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
            {
                QPainter p(&cote);
                p.setCompositionMode(QPainter::CompositionMode_SourceAtop);
                p.setOpacity(melange);
                p.fillRect(cote.rect(), couleurParam(e, "couleur", t));
            }
            const QImage noir = silhouette(img, Qt::black, 1);
            QImage res(img.size(), QImage::Format_ARGB32_Premultiplied);
            res.fill(Qt::transparent);
            QPainter p(&res);
            const QPointF u(std::cos(an), std::sin(an));
            for (int i = n; i >= 1; --i) {
                const double f = i / double(n);         // 1 : au fond
                const QPointF d = u * (prof * f);
                p.setOpacity(1);
                p.drawImage(d, cote);
                p.setOpacity(sombre * (0.25 + 0.75 * f));
                p.drawImage(d, noir);
            }
            p.setOpacity(1);
            p.drawImage(0, 0, img);
            p.end();
            img = res;
        }
    } else if (ty == "matiere") {
        // métal : relief du bord (transparence floutée) ; la couleur vient d'un dégradé de reflets (environnement
        // fictif : ciel clair, horizon sombre) selon la hauteur dans l'objet et la pente ; plus un reflet de lumière
        const int w = img.width(), h = img.height();
        const QRect bo = boiteVisible(img);
        if (bo.isEmpty())
            return;
        const double taille = val(e, "taille", t) * echelle;
        const std::vector<float> a0 = alphas(img);
        std::vector<float> z = a0;
        if (taille >= 0.5) {
            QImage haut = depuisAlphas(a0, w, h, Qt::white, 1);
            flouter(haut, taille, taille);
            z = alphas(haut);
            for (size_t i = 0; i < z.size(); ++i)
                z[i] = std::min(z[i], a0[i]);
        }
        static const int pal[6][4][3] = {
            {{58, 34, 6}, {176, 122, 32}, {244, 206, 96}, {255, 247, 214}},      // or
            {{58, 60, 66}, {148, 153, 160}, {222, 226, 232}, {255, 255, 255}},   // argent
            {{16, 18, 24}, {84, 94, 110}, {226, 232, 242}, {255, 255, 255}},     // chrome
            {{48, 26, 10}, {138, 84, 40}, {206, 150, 88}, {250, 222, 172}},      // bronze
            {{66, 22, 8}, {168, 78, 44}, {236, 146, 100}, {255, 218, 190}},      // cuivre
            {{88, 44, 40}, {188, 118, 108}, {242, 192, 178}, {255, 238, 228}}};  // or rose
        const int mat = std::clamp(int(val(e, "matiere", t) + 0.5), 0, 5);
        auto palette = [&](double v, double out[3]) {
            v = std::clamp(v, 0.0, 1.0) * 3;
            const int i = std::min(2, int(v));
            const double f = v - i;
            for (int c = 0; c < 3; ++c)
                out[c] = (pal[mat][i][c] + (pal[mat][i + 1][c] - pal[mat][i][c]) * f) / 255.0;
        };
        const double an = val(e, "angle", t) * M_PI / 180;
        const double lx = -std::sin(an) * 0.6, ly = std::cos(an) * 0.6, lz = 0.8;
        const double hx = lx, hy = ly, hz = lz + 1, hn = std::sqrt(hx * hx + hy * hy + hz * hz);
        const double brill = val(e, "brillance", t) / 100, bandes = val(e, "reflets", t), mel = val(e, "melange", t) / 100;
        const double k = std::max(1.0, taille) * 1.5;
        pixels(img, [&](double &r, double &g, double &b, int x, int y) {
            auto Z = [&](int xx, int yy) { return z[size_t(std::clamp(yy, 0, h - 1)) * w + std::clamp(xx, 0, w - 1)]; };
            const double dx = taille >= 0.5 ? (Z(x + 1, y) - Z(x - 1, y)) / 2 * k : 0;
            const double dy = taille >= 0.5 ? (Z(x, y + 1) - Z(x, y - 1)) / 2 * k : 0;
            const double n = std::sqrt(dx * dx + dy * dy + 1);
            const double nx = -dx / n, ny = -dy / n, nz = 1 / n;
            const double yn = (y + 0.5 - bo.top()) / std::max(1, bo.height());
            // reflet de l'environnement : bandes claires / sombres le long de la hauteur, tordues par la pente
            double v = 0.5 + 0.5 * std::cos(M_PI * (bandes * yn + 1.3 * ny - 0.5 * nx));
            if (mat == 2)                     // chrome : horizon net
                v = v < 0.45 ? v * 0.5 : 0.35 + (v - 0.45) * 1.18;
            double c[3];
            palette(v, c);
            const double lambert = std::max(0.0, nx * lx + ny * ly + nz * lz);
            const double spec = std::pow(std::max(0.0, (nx * hx + ny * hy + nz * hz) / hn), 40) * brill;
            const double ombre = 0.55 + 0.45 * lambert;
            for (double &q : c)
                q = std::min(1.0, q * ombre + spec);
            r = r * mel + c[0] * (1 - mel);
            g = g * mel + c[1] * (1 - mel);
            b = b * mel + c[2] * (1 - mel);
        });
    } else if (ty == "ombre_longue") {
        // ombre qui s'étire loin dans une direction : un seul passage (chaque pixel reprend l'ombre du pixel d'avant
        // dans la direction, avec la distance parcourue), quelle que soit la longueur
        const int w = img.width(), h = img.height();
        const double L = val(e, "longueur", t) * echelle;
        const double op = val(e, "opacite", t) / 100, fondu = val(e, "fondu", t) / 100;
        if (L < 0.5 || op <= 0)
            return;
        const double an = val(e, "angle", t) * M_PI / 180;
        const double cx = std::cos(an), cy = std::sin(an);
        const bool selonX = std::abs(cx) >= std::abs(cy);
        const double m = std::max(std::abs(cx), std::abs(cy));
        const double fx = cx / m, fy = cy / m;              // un pas : 1 pixel sur le grand axe
        const double pas = 1 / m;
        const std::vector<float> a = alphas(img);
        std::vector<float> V(a.size(), 0.f), D(a.size(), 0.f);
        auto attenue = [&](double v, double d) { return d > L ? 0.0 : v * (1 - fondu * d / L); };
        const int nA = selonX ? w : h, nB = selonX ? h : w;   // A : grand axe (parcouru dans l'ordre), B : l'autre
        const int sA = (selonX ? fx : fy) >= 0 ? 1 : -1;
        const double gB = selonX ? fy : fx;                     // glissement sur l'autre axe à chaque pas
        auto idx = [&](int ia, int ib) { return selonX ? size_t(ib) * w + ia : size_t(ia) * w + ib; };
        for (int k2 = 0; k2 < nA; ++k2) {
            const int ia = sA > 0 ? k2 : nA - 1 - k2, ip = ia - sA;
            for (int ib = 0; ib < nB; ++ib) {
                const size_t i = idx(ia, ib);
                double v = 0, d = 0;
                if (ip >= 0 && ip < nA) {
                    const double pb = ib - gB;
                    const int b0 = int(std::floor(pb));
                    const double f = pb - b0;
                    double sv = 0, sd = 0, sw = 0;
                    for (int j = 0; j < 2; ++j) {
                        const int bb = b0 + j;
                        if (bb < 0 || bb >= nB)
                            continue;
                        const double wj = j ? f : 1 - f;
                        const size_t q = idx(ip, bb);
                        sv += V[q] * wj;
                        sd += D[q] * wj * V[q];
                        sw += wj;
                    }
                    if (sv > 1e-6) {
                        d = sd / sv + pas;
                        v = sv;
                    }
                }
                if (a[i] >= attenue(v, d)) {
                    V[i] = a[i];
                    D[i] = 0;
                } else {
                    V[i] = float(v);
                    D[i] = float(d);
                }
            }
        }
        std::vector<float> s(a.size());
        for (size_t i = 0; i < s.size(); ++i)
            s[i] = float(attenue(V[i], D[i]));
        QImage res = depuisAlphas(s, w, h, couleurParam(e, "couleur", t), op);
        QPainter p(&res);
        p.drawImage(0, 0, img);
        p.end();
        img = res;
    } else if (ty == "biseau") {
        // relief : la transparence floutée sert de hauteur ; chaque pixel est éclairé selon sa pente
        const int w = img.width(), h = img.height();
        const double taille = std::max(1.0, val(e, "taille", t) * echelle);
        QImage haut = depuisAlphas(alphas(img), w, h, Qt::white, 1);
        flouter(haut, taille, taille);
        std::vector<float> z = alphas(haut);
        const std::vector<float> a0 = alphas(img);
        for (size_t i = 0; i < z.size(); ++i)
            z[i] = std::min(z[i], a0[i]);            // le bord monte depuis le contour vers l'intérieur
        const double an = val(e, "angle", t) * M_PI / 180, alt = val(e, "hauteur", t) * M_PI / 180;
        const double k = taille * val(e, "profondeur", t) / 100 * 1.5;
        const double lx = -std::sin(an) * std::cos(alt), ly = std::cos(an) * std::cos(alt), lz = std::sin(alt);
        const QColor cl = couleurParam(e, "lumiere", t), co = couleurParam(e, "ombre", t);
        const double fl = val(e, "force_lumiere", t) / 100, fo = val(e, "force_ombre", t) / 100;
        pixels(img, [&](double &r, double &g, double &b, int x, int y) {
            auto Z = [&](int xx, int yy) {
                return z[size_t(std::clamp(yy, 0, h - 1)) * w + std::clamp(xx, 0, w - 1)];
            };
            const double dx = (Z(x + 1, y) - Z(x - 1, y)) / 2 * k, dy = (Z(x, y + 1) - Z(x, y - 1)) / 2 * k;
            const double n = std::sqrt(dx * dx + dy * dy + 1);
            // pente vers la lumière : plus claire ; à l'opposé : plus sombre ; à plat : inchangée
            const double eclair = (-dx * lx - dy * ly + lz) / n - lz;
            if (eclair > 0) {
                const double f = std::min(1.0, eclair * 2) * fl;
                r += (cl.redF() - r) * f;
                g += (cl.greenF() - g) * f;
                b += (cl.blueF() - b) * f;
            } else if (eclair < 0) {
                const double f = std::min(1.0, -eclair * 2) * fo;
                r += (co.redF() - r) * f;
                g += (co.greenF() - g) * f;
                b += (co.blueF() - b) * f;
            }
        });
    } else if (ty == "degrade") {
        const QRect bo = boiteVisible(img);
        if (bo.isEmpty())
            return;
        const QColor c1 = couleurParam(e, "couleur1", t), c2 = couleurParam(e, "couleur2", t);
        const int genre = int(val(e, "genre", t) + 0.5);
        const double an = val(e, "angle", t) * M_PI / 180, et = std::max(0.01, val(e, "echelle", t) / 100);
        const double dec = val(e, "decalage", t) / 100, op = val(e, "opacite", t) / 100;
        const QPointF centre = QRectF(bo).center();
        const double ux = std::cos(an), uy = std::sin(an);
        const double demi = (std::abs(bo.width() * ux) + std::abs(bo.height() * uy)) / 2 * et;
        const double rayon = std::hypot(bo.width(), bo.height()) / 2 * et;
        pixels(img, [&](double &r, double &g, double &b, int x, int y) {
            const double px = x + 0.5 - centre.x(), py = y + 0.5 - centre.y();
            double u;
            if (genre == 0) {
                u = 0.5 + (px * ux + py * uy) / (2 * std::max(1.0, demi)) + dec;
                u = std::clamp(u, 0.0, 1.0);
            } else if (genre == 1) {
                u = std::clamp(std::hypot(px, py) / std::max(1.0, rayon) + dec, 0.0, 1.0);
            } else {                            // conique : tour complet, de la 1re à la 2e couleur et retour
                double v = (std::atan2(py, px) - an) / (2 * M_PI) + dec;
                v -= std::floor(v);
                u = 1 - std::abs(2 * v - 1);
            }
            r += (c1.redF() + (c2.redF() - c1.redF()) * u - r) * op;
            g += (c1.greenF() + (c2.greenF() - c1.greenF()) * u - g) * op;
            b += (c1.blueF() + (c2.blueF() - c1.blueF()) * u - b) * op;
        });
    } else if (ty == "coins") {
        // le cadre de l'image posé sur 4 points (en % de l'image) : perspective
        auto coin = [&](const char *id, double dx, double dy) {
            const Propriete *p = e.param(QString::fromLatin1(id));
            const auto v = p ? p->a(t) : QVector<double>{dx, dy};
            return QPointF(v.value(0, dx) / 100 * img.width(), v.value(1, dy) / 100 * img.height());
        };
        const QPolygonF vers = {coin("haut_gauche", 0, 0), coin("haut_droit", 100, 0), coin("bas_droit", 100, 100), coin("bas_gauche", 0, 100)};
        const QPolygonF de = {QPointF(0, 0), QPointF(img.width(), 0), QPointF(img.width(), img.height()), QPointF(0, img.height())};
        QTransform h;
        if (vers != de && QTransform::quadToQuad(de, vers, h)) {
            const QImage src = img.copy();
            img.fill(Qt::transparent);
            QPainter p(&img);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.setRenderHint(QPainter::Antialiasing);
            p.setTransform(h);
            p.drawImage(0, 0, src);
        }
    } else if (ty == "cellules") {
        // motif de Voronoï : distance au point le plus proche (F1) et au 2e (F2) ; fissures = là où F2 ≈ F1
        const int var = int(val(e, "variante", t, 1));
        const int genre = std::clamp(int(val(e, "genre", t) + 0.5), 0, 2), mode = std::clamp(int(val(e, "mode", t) + 0.5), 0, 2);
        const double taille = std::max(4.0, val(e, "taille", t)), ep = std::max(0.5, val(e, "epaisseur", t, 6));
        const double evo = val(e, "evolution", t) * M_PI / 180;
        const double contraste = val(e, "contraste", t, 100) / 100, lum = val(e, "luminosite", t) / 100;
        const double op = val(e, "opacite", t, 100) / 100;
        parLignes(img.height(), [&](int y) {
            QRgb *l = reinterpret_cast<QRgb *>(img.scanLine(y));
            for (int x = 0; x < img.width(); ++x) {
                const int a = qAlpha(l[x]);
                if (a == 0)
                    continue;
                const double X = (x + 0.5) / echelle / taille, Y = (y + 0.5) / echelle / taille;
                const int cx = int(std::floor(X)), cy = int(std::floor(Y));
                // points des 5 × 5 cases voisines ; le plus proche donne la cellule, la distance au bord est
                // celle de la plus proche médiatrice (bord exact, sans traînées près des coins)
                double ptx[25], pty[25];
                uint32_t hs[25];
                int k = 0, plus = 0;
                double f1 = 1e9;
                for (int j = -2; j <= 2; ++j)
                    for (int i = -2; i <= 2; ++i, ++k) {
                        const uint32_t h = hacher(cx + i, cy + j, var);
                        // le point tourne doucement dans sa case quand l'évolution avance
                        const double ph = hasard01(h * 7u + 3u) * 2 * M_PI;
                        ptx[k] = cx + i + 0.5 + 0.38 * std::cos(evo + ph) * (0.4 + hasard01(h));
                        pty[k] = cy + j + 0.5 + 0.38 * std::sin(evo * 0.8 + ph) * (0.4 + hasard01(h >> 3));
                        hs[k] = h;
                        const double d = std::hypot(X - ptx[k], Y - pty[k]);
                        if (d < f1) {
                            f1 = d;
                            plus = k;
                        }
                    }
                double bord = 1e9;
                for (int q = 0; q < 25; ++q) {
                    if (q == plus)
                        continue;
                    const double ux = ptx[q] - ptx[plus], uy = pty[q] - pty[plus], lu = std::hypot(ux, uy);
                    if (lu < 1e-9)
                        continue;
                    const double mx = (ptx[q] + ptx[plus]) / 2, my = (pty[q] + pty[plus]) / 2;
                    bord = std::min(bord, ((mx - X) * ux + (my - Y) * uy) / lu);
                }
                const uint32_t id = hs[plus];
                const double f2 = f1 + 2 * std::max(0.0, bord);     // (f2 - f1) remplacé par 2 × distance au bord
                double n;
                if (genre == 0)                  // fissures : noir sur le bord des cellules, blanc dedans
                    n = std::clamp((f2 - f1) * taille / ep, 0.0, 1.0);
                else if (genre == 1)             // pierres : une teinte par cellule, joints sombres
                    n = (0.35 + 0.65 * hasard01(id >> 5)) * std::clamp((f2 - f1) * taille / ep, 0.0, 1.0);
                else                             // bulles : clair au centre, sombre au bord
                    n = std::clamp(1 - f1 * 1.4, 0.0, 1.0);
                n = std::clamp((n - 0.5) * contraste + 0.5 + lum, 0.0, 1.0);
                const double r0 = qRed(l[x]) / double(a), g0 = qGreen(l[x]) / double(a), b0 = qBlue(l[x]) / double(a);
                double rr = n, gg = n, bb = n, al = a / 255.0;
                if (mode == 1) {
                    rr = r0, gg = g0, bb = b0;
                    al *= 1 - op + op * n;
                } else {
                    if (mode == 2) {
                        auto inc = [&](double c) { return c < 0.5 ? 2 * c * n : 1 - 2 * (1 - c) * (1 - n); };
                        rr = inc(r0), gg = inc(g0), bb = inc(b0);
                    }
                    rr = r0 + (rr - r0) * op, gg = g0 + (gg - g0) * op, bb = b0 + (bb - b0) * op;
                }
                const int A = std::clamp(int(al * 255 + 0.5), 0, 255);
                l[x] = qRgba(int(std::clamp(rr, 0.0, 1.0) * A + 0.5), int(std::clamp(gg, 0.0, 1.0) * A + 0.5),
                             int(std::clamp(bb, 0.0, 1.0) * A + 0.5), A);
            }
        });
    } else if (ty == "niveaux" || ty == "courbes" || ty == "seuil" || ty == "temperature") {
        // table de 256 valeurs (ou calcul direct pour la température)
        std::array<double, 256> lut{};
        if (ty == "niveaux") {
            const double ni = val(e, "noir_entree", t) / 255, bi = std::max(ni + 1e-3, val(e, "blanc_entree", t, 255) / 255);
            const double g = std::clamp(val(e, "gamma", t, 1), 0.1, 10.0);
            const double no = val(e, "noir_sortie", t) / 255, bo = val(e, "blanc_sortie", t, 255) / 255;
            for (int i = 0; i < 256; ++i) {
                const double v = std::clamp((i / 255.0 - ni) / (bi - ni), 0.0, 1.0);
                lut[i] = no + (bo - no) * std::pow(v, 1 / g);
            }
        } else if (ty == "courbes") {
            // courbe douce passant par 0, 1/4 (ombres), 1/2 (tons moyens), 3/4 (hautes lumières), 1
            const double ys[5] = {0, 0.25 + val(e, "ombres", t) / 400, 0.5 + val(e, "tons_moyens", t) / 400,
                                  0.75 + val(e, "hautes_lumieres", t) / 400, 1};
            for (int i = 0; i < 256; ++i) {
                const double x = i / 255.0 * 4;
                const int k = std::min(3, int(x));
                const double u = x - k;
                auto Y = [&](int j) { return ys[std::clamp(j, 0, 4)]; };
                const double p0 = Y(k - 1), p1 = Y(k), p2 = Y(k + 1), p3 = Y(k + 2);   // Catmull-Rom
                lut[i] = std::clamp(0.5 * (2 * p1 + (p2 - p0) * u + (2 * p0 - 5 * p1 + 4 * p2 - p3) * u * u +
                                           (3 * p1 - p0 - 3 * p2 + p3) * u * u * u), 0.0, 1.0);
            }
        }
        if (ty == "niveaux" || ty == "courbes") {
            const int canal = int(std::round(val(e, "canal", t)));   // 0 : les trois ; 1, 2, 3 : rouge, vert, bleu
            pixels(img, [&](double &r, double &g, double &b, int, int) {
                double *c[3] = {&r, &g, &b};
                for (int k = 0; k < 3; ++k)
                    if (canal == 0 || canal == k + 1)
                        *c[k] = lut[std::clamp(int(*c[k] * 255 + 0.5), 0, 255)];
            });
        } else if (ty == "seuil") {
            const double niv = val(e, "niveau", t, 50) / 100, dz = std::max(1e-4, val(e, "douceur", t) / 100);
            pixels(img, [&](double &r, double &g, double &b, int, int) {
                const double y = 0.2126 * r + 0.7152 * g + 0.0722 * b;
                const double s = std::clamp((y - niv) / (2 * dz) + 0.5, 0.0, 1.0);
                r = g = b = s * s * (3 - 2 * s);
            });
        } else {
            const double te = val(e, "temperature", t) / 100, ti = val(e, "teinte", t) / 100;
            pixels(img, [&](double &r, double &g, double &b, int, int) {
                r *= 1 + 0.25 * te;
                b *= 1 - 0.25 * te;
                g *= 1 - 0.18 * ti;
                r *= 1 + 0.06 * ti;
                b *= 1 + 0.06 * ti;
            });
        }
    } else if (ty == "cinema") {
        // lumières vers l'orangé, ombres vers le bleu-vert, courbe en S, saturation
        const double chaud = val(e, "chaud", t, 60) / 100, froid = val(e, "froid", t, 40) / 100;
        const double ct = val(e, "contraste", t, 30) / 100, sat = val(e, "saturation", t, 10) / 100;
        const double force = val(e, "force", t, 100) / 100;
        auto lisse = [](double a, double b, double x) {
            const double u = std::clamp((x - a) / (b - a), 0.0, 1.0);
            return u * u * (3 - 2 * u);
        };
        pixels(img, [&](double &r, double &g, double &b, int, int) {
            const double r0 = r, g0 = g, b0 = b;
            for (double *v : {&r, &g, &b})
                *v += ct * (lisse(0, 1, *v) - *v);
            const double y = 0.2126 * r + 0.7152 * g + 0.0722 * b;
            const double hi = lisse(0.35, 1, y), lo = 1 - lisse(0, 0.55, y);
            r += chaud * hi * 0.12 - froid * lo * 0.07;
            g += chaud * hi * 0.035 + froid * lo * 0.025;
            b += -chaud * hi * 0.11 + froid * lo * 0.09;
            const double y2 = 0.2126 * r + 0.7152 * g + 0.0722 * b;
            r = y2 + (r - y2) * (1 + sat);
            g = y2 + (g - y2) * (1 + sat);
            b = y2 + (b - y2) * (1 + sat);
            r = r0 + (r - r0) * force;
            g = g0 + (g - g0) * force;
            b = b0 + (b - b0) * force;
        });
    } else if (ty == "rayons") {
        // les parties claires, étirées depuis le centre (rayons), ajoutées à l'image
        const double cx = val(e, "centre_x", t, 50) / 100 * img.width(), cy = val(e, "centre_y", t, 30) / 100 * img.height();
        const double q = std::clamp(val(e, "longueur", t, 40) / 100, 0.0, 0.95), force = val(e, "intensite", t, 100) / 100;
        const double seuil = val(e, "seuil", t, 60) / 100;
        const QColor k = couleurParam(e, "couleur", t);
        if (q > 1e-3 && force > 0) {
            QImage lum(img.size(), QImage::Format_ARGB32_Premultiplied);
            for (int y = 0; y < img.height(); ++y) {
                const QRgb *s = reinterpret_cast<const QRgb *>(img.constScanLine(y));
                QRgb *dl = reinterpret_cast<QRgb *>(lum.scanLine(y));
                for (int x = 0; x < img.width(); ++x) {
                    const double y8 = (0.2126 * qRed(s[x]) + 0.7152 * qGreen(s[x]) + 0.0722 * qBlue(s[x])) / 255;
                    const double v = std::clamp((y8 - seuil) / std::max(1e-3, 1 - seuil), 0.0, 1.0);
                    const int a = int(v * 255 + 0.5);
                    dl[x] = qRgba(k.red() * a / 255, k.green() * a / 255, k.blue() * a / 255, a);
                }
            }
            const double L = q * std::max({std::hypot(cx, cy), std::hypot(img.width() - cx, cy), std::hypot(cx, img.height() - cy),
                                           std::hypot(img.width() - cx, img.height() - cy)});
            const double lg = -std::log(1 - q);
            flouChemin(lum, pointsParPasse(L), false, [&](double x, double y, double s, double &sx, double &sy) {
                const double f = std::exp(-lg * s);
                sx = cx + (x - cx) * f;
                sy = cy + (y - cy) * f;
            });
            QPainter p(&img);
            p.setCompositionMode(QPainter::CompositionMode_Plus);
            double f = force;
            while (f > 0) {
                p.setOpacity(std::min(1.0, f));
                p.drawImage(0, 0, lum);
                f -= 1;
            }
        }
    } else if (ty == "aberration") {
        // rouge un peu agrandi, bleu un peu réduit autour du centre : franges colorées vers les bords
        const double fo = val(e, "force", t, 8) * echelle;
        const double cx = val(e, "centre_x", t, 50) / 100 * img.width(), cy = val(e, "centre_y", t, 50) / 100 * img.height();
        const double rmax = std::max(1.0, std::hypot(std::max(cx, img.width() - cx), std::max(cy, img.height() - cy)));
        if (std::abs(fo) > 0.05) {
            const QImage src = img.copy();
            const double k = fo / rmax;
            parLignes(img.height(), [&](int y) {
                QRgb *l = reinterpret_cast<QRgb *>(img.scanLine(y));
                for (int x = 0; x < img.width(); ++x) {
                    const double X = x + 0.5, Y = y + 0.5;
                    double vr[4], vg[4], vb[4];
                    lire(src, cx + (X - cx) * (1 - k) - 0.5, cy + (Y - cy) * (1 - k) - 0.5, vr);
                    lire(src, X - 0.5, Y - 0.5, vg);
                    lire(src, cx + (X - cx) * (1 + k) - 0.5, cy + (Y - cy) * (1 + k) - 0.5, vb);
                    const int a = std::clamp(int(std::max({vr[3], vg[3], vb[3]}) + 0.5), 0, 255);
                    l[x] = qRgba(std::min(a, int(vr[0] + 0.5)), std::min(a, int(vg[1] + 0.5)), std::min(a, int(vb[2] + 0.5)), a);
                }
            });
        }
    } else if (ty == "reflet") {
        // copie retournée sous le bas de ce qui est visible, de plus en plus transparente
        const QRect bo = boiteVisible(img);
        if (bo.isEmpty())
            return;
        const int ecart = int(std::lround(val(e, "distance", t) * echelle));
        const double op = val(e, "opacite", t) / 100;
        const int lg = std::max(1, int(bo.height() * val(e, "longueur", t) / 100));
        QImage ref(img.size(), QImage::Format_ARGB32_Premultiplied);
        ref.fill(Qt::transparent);
        const int y0 = bo.bottom() + 1 + ecart;
        for (int y = y0; y < std::min(img.height(), y0 + lg); ++y) {
            const int ys = bo.bottom() - (y - y0);
            if (ys < 0 || ys >= img.height())
                continue;
            const double f = op * (1 - double(y - y0) / lg);
            const QRgb *s = reinterpret_cast<const QRgb *>(img.constScanLine(ys));
            QRgb *dl = reinterpret_cast<QRgb *>(ref.scanLine(y));
            for (int x = 0; x < img.width(); ++x) {
                const QRgb c = s[x];
                if (!qAlpha(c))
                    continue;
                dl[x] = qRgba(int(qRed(c) * f), int(qGreen(c) * f), int(qBlue(c) * f), int(qAlpha(c) * f));
            }
        }
        if (const double fl = val(e, "flou", t) * echelle; fl > 0.3)
            flouter(ref, fl, fl);
        QPainter p(&img);
        p.setCompositionMode(QPainter::CompositionMode_DestinationOver);
        p.drawImage(0, 0, ref);
    } else if (ty == "couleurs") {
        const double l = val(e, "luminosite", t) / 100, c = 1 + val(e, "contraste", t) / 100,
                     s = 1 + val(e, "saturation", t) / 100;
        pixels(img, [&](double &r, double &g, double &b, int, int) {
            for (double *v : {&r, &g, &b})
                *v = (*v - 0.5) * c + 0.5 + l;
            const double y = 0.2126 * r + 0.7152 * g + 0.0722 * b;
            r = y + (r - y) * s;
            g = y + (g - y) * s;
            b = y + (b - y) * s;
        });
    } else if (ty == "teinte" || ty == "noir_blanc") {
        const QColor k = ty == "teinte" ? couleurParam(e, "couleur", t) : QColor(255, 255, 255);
        const double f = val(e, "force", t) / 100;
        pixels(img, [&](double &r, double &g, double &b, int, int) {
            const double y = 0.2126 * r + 0.7152 * g + 0.0722 * b;
            r += (y * k.redF() - r) * f;
            g += (y * k.greenF() - g) * f;
            b += (y * k.blueF() - b) * f;
        });
    } else if (ty == "remplir") {
        const QColor k = couleurParam(e, "couleur", t);
        const double f = val(e, "opacite", t) / 100;
        pixels(img, [&](double &r, double &g, double &b, int, int) {
            r += (k.redF() - r) * f;
            g += (k.greenF() - g) * f;
            b += (k.blueF() - b) * f;
        });
    } else if (ty == "inverser") {
        const double f = val(e, "force", t) / 100;
        pixels(img, [&](double &r, double &g, double &b, int, int) {
            r += (1 - 2 * r) * f;
            g += (1 - 2 * g) * f;
            b += (1 - 2 * b) * f;
        });
    } else if (ty == "mosaique") {
        const int n = std::max(1, int(val(e, "taille", t) * echelle + 0.5));
        const QImage petite = img.scaled(std::max(1, img.width() / n), std::max(1, img.height() / n),
                                         Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        img = petite.scaled(img.size(), Qt::IgnoreAspectRatio, Qt::FastTransformation)
                  .convertToFormat(QImage::Format_ARGB32_Premultiplied);
    } else if (ty == "vignette") {
        const double f = val(e, "force", t) / 100, taille = std::max(0.05, val(e, "taille", t) / 100);
        const double cx = img.width() / 2.0, cy = img.height() / 2.0, rmax = std::hypot(cx, cy);
        pixels(img, [&](double &r, double &g, double &b, int x, int y) {
            const double d = std::hypot(x - cx, y - cy) / rmax;
            const double k = 1 - f * std::clamp((d - taille * 0.7) / (1 - taille * 0.7 + 1e-6), 0.0, 1.0);
            r *= k;
            g *= k;
            b *= k;
        });
    } else if (ty == "bruit_fractal") {
        // calculé en pixels de la composition (même dessin à toutes les tailles d'aperçu)
        const Perlin pn(int(val(e, "variante", t, 1)));
        const int genre = std::clamp(int(val(e, "genre", t) + 0.5), 0, 2), mode = std::clamp(int(val(e, "mode", t) + 0.5), 0, 2);
        const double taille = std::max(2.0, val(e, "taille", t)), z = val(e, "evolution", t) / 360.0;
        const int oct = std::clamp(int(val(e, "complexite", t, 5) + 0.5), 1, 10);
        const double contraste = val(e, "contraste", t, 100) / 100, lum = val(e, "luminosite", t) / 100;
        const double dx = val(e, "deplacement_x", t), dy = val(e, "deplacement_y", t), op = val(e, "opacite", t, 100) / 100;
        parLignes(img.height(), [&](int y) {
            QRgb *l = reinterpret_cast<QRgb *>(img.scanLine(y));
            for (int x = 0; x < img.width(); ++x) {
                const int a = qAlpha(l[x]);
                if (a == 0)
                    continue;
                const double X = ((x + 0.5) / echelle - dx) / taille, Y = ((y + 0.5) / echelle - dy) / taille;
                double n = pn.fractal(X, Y, z, oct, genre);
                n = genre == 0 ? 0.5 + n * 0.75 : n;            // 0..1
                n = std::clamp((n - 0.5) * contraste + 0.5 + lum, 0.0, 1.0);
                const double r0 = qRed(l[x]) / double(a), g0 = qGreen(l[x]) / double(a), b0 = qBlue(l[x]) / double(a);
                double r = n, g = n, b = n, al = a / 255.0;
                if (mode == 1) {                // transparence : la couleur reste, le bruit donne l'opacité
                    r = r0, g = g0, b = b0;
                    al *= 1 - op + op * n;
                } else {
                    if (mode == 2) {            // incrustation : assombrit ou éclaircit la couleur d'origine
                        auto inc = [&](double c) { return c < 0.5 ? 2 * c * n : 1 - 2 * (1 - c) * (1 - n); };
                        r = inc(r0), g = inc(g0), b = inc(b0);
                    }
                    r = r0 + (r - r0) * op, g = g0 + (g - g0) * op, b = b0 + (b - b0) * op;
                }
                const int A = std::clamp(int(al * 255 + 0.5), 0, 255);
                l[x] = qRgba(int(std::clamp(r, 0.0, 1.0) * A + 0.5), int(std::clamp(g, 0.0, 1.0) * A + 0.5),
                             int(std::clamp(b, 0.0, 1.0) * A + 0.5), A);
            }
        });
    } else if (ty == "turbulence") {
        const Perlin pn(int(val(e, "variante", t, 1)));
        const double q = val(e, "quantite", t) * echelle, taille = std::max(2.0, val(e, "taille", t));
        const double z = val(e, "evolution", t) / 360.0;
        const int oct = std::clamp(int(val(e, "complexite", t, 3) + 0.5), 1, 10);
        if (std::abs(q) > 0.01)
            deformer(img, [&](double x, double y, double &sx, double &sy) {
                const double X = x / echelle / taille, Y = y / echelle / taille;
                sx = x + pn.fractal(X, Y, z, oct, 0) * q;
                sy = y + pn.fractal(X + 31.7, Y + 47.1, z, oct, 0) * q;
            });
    } else if (ty == "vagues") {
        const double hgt = val(e, "hauteur", t) * echelle, larg = std::max(2.0, val(e, "largeur", t)) * echelle;
        const double a = val(e, "angle", t) * M_PI / 180, phase = val(e, "vitesse", t, 1) * t * 2 * M_PI;
        const double ca = std::cos(a), sa = std::sin(a);
        if (std::abs(hgt) > 0.01)
            deformer(img, [&](double x, double y, double &sx, double &sy) {
                // vagues qui avancent dans la direction choisie, déplaçant les pixels de côté
                const double d = std::sin((x * ca + y * sa) / larg * 2 * M_PI - phase) * hgt;
                sx = x - sa * d;
                sy = y + ca * d;
            });
    } else if (ty == "eclatement") {
        ParamsEclatement pe;
        pe.temps = t - val(e, "debut", t, 1);
        pe.fissures = std::max(0.0, val(e, "fissures", t, 0.6));
        pe.cx = val(e, "centre_x", t, 50) / 100 * img.width();
        pe.cy = val(e, "centre_y", t, 50) / 100 * img.height();
        pe.morceaux = int(val(e, "morceaux", t, 80) + 0.5);
        pe.force = val(e, "force", t, 300) * echelle;
        pe.gravite = val(e, "gravite", t, 1400) * echelle;
        pe.rotation = val(e, "rotation", t, 220);
        pe.bascule = val(e, "bascule", t, 1) > 0.5;
        pe.epaisseur = val(e, "epaisseur", t, 2) * echelle;
        pe.couleur = couleurParam(e, "couleur", t);
        pe.disparition = std::max(0.0, val(e, "disparition", t, 1.2));
        pe.germe = int(val(e, "germe", t, 1) + 0.5);
        eclater(img, pe);
    } else if (ty == "tourbillon") {
        const double ang = val(e, "angle", t) * M_PI / 180, rayon = std::max(1.0, val(e, "rayon", t) * echelle);
        const double cx = val(e, "centre_x", t, 50) / 100 * img.width(), cy = val(e, "centre_y", t, 50) / 100 * img.height();
        if (std::abs(ang) > 1e-4)
            deformer(img, [&](double x, double y, double &sx, double &sy) {
                const double dx = x - cx, dy = y - cy, d = std::hypot(dx, dy);
                const double k = d < rayon ? (1 - d / rayon) * (1 - d / rayon) * ang : 0;
                const double c = std::cos(-k), s = std::sin(-k);
                sx = cx + dx * c - dy * s;
                sy = cy + dx * s + dy * c;
            });
    } else if (ty == "flou_radial") {
        const double q = std::clamp(val(e, "quantite", t) / 100, 0.0, 1.0) * 0.6;
        const double cx = val(e, "centre_x", t, 50) / 100 * img.width(), cy = val(e, "centre_y", t, 50) / 100 * img.height();
        if (q > 1e-4) {
            // longueur du flou au coin le plus loin du centre
            const double L = q * std::max({std::hypot(cx, cy), std::hypot(img.width() - cx, cy), std::hypot(cx, img.height() - cy),
                                           std::hypot(img.width() - cx, img.height() - cy)});
            const double lg = -std::log(1 - q);    // agrandissements multipliés : réguliers en logarithme
            flouChemin(img, pointsParPasse(L), false, [&](double x, double y, double s, double &sx, double &sy) {
                const double k = std::exp(-lg * s);     // vers le centre
                sx = cx + (x - cx) * k;
                sy = cy + (y - cy) * k;
            });
        }
    } else if (ty == "flou_tournoyant") {
        const double ang = std::clamp(val(e, "angle", t), 0.0, 360.0) * M_PI / 180;
        const double cx = val(e, "centre_x", t, 50) / 100 * img.width(), cy = val(e, "centre_y", t, 50) / 100 * img.height();
        if (ang > 1e-4) {
            const double L = ang * std::max({std::hypot(cx, cy), std::hypot(img.width() - cx, cy), std::hypot(cx, img.height() - cy),
                                             std::hypot(img.width() - cx, img.height() - cy)});
            flouChemin(img, pointsParPasse(L), true, [&](double x, double y, double s, double &sx, double &sy) {
                const double k = ang * s, c = std::cos(k), si = std::sin(k);
                const double dx = x - cx, dy = y - cy;
                sx = cx + dx * c - dy * si;
                sy = cy + dx * si + dy * c;
            });
        }
    } else if (ty == "ronge") {
        // le bruit fixe l'ordre où les pixels disparaissent ; un bord brûlé coloré suit la limite
        const Perlin pn(int(val(e, "variante", t, 1)));
        const double prog = std::clamp(val(e, "progression", t) / 100, 0.0, 1.0);
        const double taille = std::max(2.0, val(e, "taille", t)), z = val(e, "evolution", t) / 360.0;
        const int oct = std::clamp(int(val(e, "complexite", t, 5) + 0.5), 1, 10);
        const double doux = std::max(1e-3, val(e, "douceur", t, 3) / 100), bord = val(e, "largeur_bord", t, 4) / 100;
        const QColor cb = couleurParam(e, "couleur_bord", t);
        if (prog > 0)
            parLignes(img.height(), [&](int y) {
                QRgb *l = reinterpret_cast<QRgb *>(img.scanLine(y));
                for (int x = 0; x < img.width(); ++x) {
                    const int a = qAlpha(l[x]);
                    if (a == 0)
                        continue;
                    const double X = (x + 0.5) / echelle / taille, Y = (y + 0.5) / echelle / taille;
                    const double n = std::clamp(0.5 + pn.fractal(X, Y, z, oct, 0) * 0.75, 0.0, 1.0);
                    // seuil qui avance de -bord à 1 + douceur : à 100 %, tout a disparu
                    const double s = prog * (1 + doux + bord) - bord;
                    const double garde = std::clamp((n - s) / doux, 0.0, 1.0);
                    const double brule = bord > 0 ? std::clamp(1 - (n - s - doux) / (bord + 1e-9), 0.0, 1.0) : 0;
                    double r = qRed(l[x]) / double(a), g = qGreen(l[x]) / double(a), b = qBlue(l[x]) / double(a);
                    const double k = brule;
                    r += (cb.redF() - r) * k;
                    g += (cb.greenF() - g) * k;
                    b += (cb.blueF() - b) * k;
                    const int A = std::clamp(int(a * garde + 0.5), 0, 255);
                    l[x] = qRgba(int(std::clamp(r, 0.0, 1.0) * A + 0.5), int(std::clamp(g, 0.0, 1.0) * A + 0.5),
                                 int(std::clamp(b, 0.0, 1.0) * A + 0.5), A);
                }
            });
    } else if (estEtalonnage(ty)) {
        etalonner(img, e, t);
    } else if (estIncrustation(ty)) {
        incruster(img, e, t, echelle);
    } else if (estParticules(ty)) {
        dessinerParticules(img, e, t, echelle);
    } else if (ty == "bruit") {
        const double f = val(e, "force", t) / 100 * 0.4;
        quint32 graine = quint32(t * 1000 + 17);
        pixels(img, [&](double &r, double &g, double &b, int, int) {
            graine = graine * 1664525u + 1013904223u;
            const double n = ((graine >> 8) / double(1 << 24) - 0.5) * f;
            r += n;
            g += n;
            b += n;
        });
    }
}

} // namespace motion
