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
