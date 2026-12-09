#include "effets.h"

#include <QPainter>

#include <algorithm>
#include <cstring>
#include <execution>
#include <numeric>
#include <thread>
#include <cmath>
#include <vector>

namespace motion {

const QVector<DescriptionEffet> &catalogueEffets()
{
    static const QVector<DescriptionEffet> c = {
        {"flou", N_("Flou gaussien"), N_("Flou et netteté"), {{"rayon", N_("Rayon"), {10}, 0, 500}}},
        {"flou_direction", N_("Flou directionnel"), N_("Flou et netteté"),
         {{"rayon", N_("Longueur"), {20}, 0, 500}, {"angle", N_("Angle"), {0}, -360, 360}}},
        {"ombre", N_("Ombre portée"), N_("Perspective"),
         {{"couleur", N_("Couleur"), {0, 0, 0}, 0, 255, true}, {"opacite", N_("Opacité"), {60}, 0, 100},
          {"angle", N_("Direction"), {135}, -360, 360}, {"distance", N_("Distance"), {12}, 0, 1000},
          {"douceur", N_("Douceur"), {12}, 0, 500}}},
        {"lueur", N_("Lueur"), N_("Styles"),
         {{"couleur", N_("Couleur"), {255, 201, 74}, 0, 255, true}, {"rayon", N_("Rayon"), {25}, 0, 500},
          {"force", N_("Intensité"), {100}, 0, 400}}},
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
        {"vagues", N_("Vagues"), N_("Distorsion"),
         {{"hauteur", N_("Hauteur"), {20}, -1000, 1000}, {"largeur", N_("Largeur"), {200}, 2, 5000},
          {"angle", N_("Direction"), {0}, -360, 360}, {"vitesse", N_("Vitesse (par seconde)"), {1}, -100, 100}}},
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
        {"echo", N_("Écho (traînées)"), N_("Temps"),
         {{"nombre", N_("Nombre d'échos"), {6}, 1, 50}, {"delai", N_("Écart (secondes)"), {0.04}, -2, 2},
          {"attenuation", N_("Force gardée à chaque écho"), {70}, 0, 100}}},
    };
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
    const QString &ty = e.type;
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
        QImage s = silhouette(img, couleurParam(e, "couleur", t), 1);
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
