#include "incrustation.h"

#include <algorithm>
#include <cmath>
#include <execution>
#include <numeric>
#include <vector>

namespace motion {

QVector<DescriptionEffet> effetsIncrustation()
{
    return {
        {"incrustation", N_("Incrustation (fond vert, fond bleu)"), N_("Fond vert et détourage"),
         {{"cle", N_("Couleur du fond"), {0, 177, 64}, 0, 255, true},
          {"opaque", N_("Garder (en dessous : opaque, %)"), {20}, 0, 100},
          {"transparent", N_("Enlever (au-dessus : transparent, %)"), {65}, 0, 200},
          {"debordement", N_("Supprimer le débordement (%)"), {100}, 0, 100},
          {"methode", N_("Débordement : limite"), {0}, 0, 1, false, {N_("Moyenne des autres couleurs (doux)"), N_("La plus forte des autres (fort)")}},
          {"lumiere", N_("Garder la lumière du débordement (%)"), {50}, 0, 100},
          {"resserrer", N_("Resserrer (+) / élargir (−) les bords (pixels)"), {0}, -30, 30},
          {"adoucir", N_("Adoucir les bords (pixels)"), {0.7}, 0, 50},
          {"contraste", N_("Nettoyer le cache (bruit dans le fond et le sujet, %)"), {0}, 0, 100},
          {"isoles", N_("Enlever les points isolés (taille, pixels)"), {0}, 0, 500},
          {"vue", N_("Voir"), {0}, 0, 2, false, {N_("Résultat"), N_("Cache (noir et blanc)"), N_("Débordement enlevé (sans transparence)")}}}},
    };
}

bool estIncrustation(const QString &type)
{
    return type == QLatin1String("incrustation");
}

namespace {
double v(const Effet &e, const char *id, double t, double d = 0)
{
    const Propriete *p = e.param(QString::fromLatin1(id));
    return p ? p->a1(t) : d;
}

// minimum (érosion) ou maximum (dilatation) sur un carré de rayon r, séparable
void minMax(std::vector<float> &a, int w, int h, int r, bool mini)
{
    if (r <= 0)
        return;
    std::vector<float> tmp(a.size());
    auto f = [mini](float x, float y) { return mini ? std::min(x, y) : std::max(x, y); };
    std::vector<int> lignes(static_cast<size_t>(std::max(0, h)));
    std::iota(lignes.begin(), lignes.end(), 0);
    std::for_each(std::execution::par, lignes.begin(), lignes.end(), [&](int y) {
        const float *s = a.data() + size_t(y) * w;
        float *d = tmp.data() + size_t(y) * w;
        for (int x = 0; x < w; ++x) {
            float m = s[x];
            for (int k = std::max(0, x - r); k <= std::min(w - 1, x + r); ++k)
                m = f(m, s[k]);
            d[x] = m;
        }
    });
    std::vector<int> cols(static_cast<size_t>(std::max(0, w)));
    std::iota(cols.begin(), cols.end(), 0);
    std::for_each(std::execution::par, cols.begin(), cols.end(), [&](int x) {
        for (int y = 0; y < h; ++y) {
            float m = tmp[size_t(y) * w + x];
            for (int k = std::max(0, y - r); k <= std::min(h - 1, y + r); ++k)
                m = f(m, tmp[size_t(k) * w + x]);
            a[size_t(y) * w + x] = m;
        }
    });
}

// petites taches loin du sujet : chaque groupe de points qui se touchent et qui couvre moins de `aire` pixels est enlevé
void enleverIsoles(std::vector<float> &a, int w, int h, double aire)
{
    std::vector<uchar> vu(a.size(), 0);
    std::vector<int> groupe;
    for (int i0 = 0; i0 < int(a.size()); ++i0) {
        if (vu[size_t(i0)] || a[size_t(i0)] <= 0.004f)
            continue;
        groupe.assign(1, i0);
        vu[size_t(i0)] = 1;
        for (size_t n = 0; n < groupe.size(); ++n) {
            const int x = groupe[n] % w, y = groupe[n] / w;
            for (int yy = std::max(0, y - 1); yy <= std::min(h - 1, y + 1); ++yy)
                for (int xx = std::max(0, x - 1); xx <= std::min(w - 1, x + 1); ++xx) {
                    const size_t j = size_t(yy) * w + xx;
                    if (!vu[j] && a[j] > 0.004f) {
                        vu[j] = 1;
                        groupe.push_back(int(j));
                    }
                }
        }
        if (double(groupe.size()) <= aire)
            for (int i : groupe)
                a[size_t(i)] = 0;
    }
}
} // namespace

void incruster(QImage &img, const Effet &e, double t, double echelle)
{
    const Propriete *pc = e.param(QStringLiteral("cle"));
    const QVector<double> kc = pc ? pc->a(t) : QVector<double>{0, 177, 64};
    const double K[3] = {kc.value(0) / 255, kc.value(1) / 255, kc.value(2) / 255};
    const int dom = int(std::max_element(K, K + 3) - K), o1 = (dom + 1) % 3, o2 = (dom + 2) % 3;
    const double sK = std::max(0.02, K[dom] - std::max(K[o1], K[o2]));
    const double bas = v(e, "opaque", t, 20) / 100, haut = std::max(bas + 0.01, v(e, "transparent", t, 65) / 100);
    const double deb = v(e, "debordement", t, 100) / 100, lum = v(e, "lumiere", t, 50) / 100;
    const bool fort = v(e, "methode", t) >= 0.5;
    const int vue = int(std::round(v(e, "vue", t)));
    const double nettoyer = v(e, "contraste", t) / 100;
    const int w = img.width(), h = img.height();

    // 1. transparence et couleurs sans débordement
    std::vector<float> alpha(size_t(w) * h), rgb(size_t(w) * h * 3);
    std::vector<int> lignes(static_cast<size_t>(std::max(0, h)));
    std::iota(lignes.begin(), lignes.end(), 0);
    std::for_each(std::execution::par, lignes.begin(), lignes.end(), [&](int y) {
        const QRgb *l = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = 0; x < w; ++x) {
            const size_t i = size_t(y) * w + x;
            const int A = qAlpha(l[x]);
            if (!A) {
                alpha[i] = 0;
                rgb[i * 3] = rgb[i * 3 + 1] = rgb[i * 3 + 2] = 0;
                continue;
            }
            double p[3] = {qRed(l[x]) / double(A), qGreen(l[x]) / double(A), qBlue(l[x]) / double(A)};
            // force du fond : la couleur dominante du fond dépasse les deux autres, comparée au fond lui-même
            const double s = (p[dom] - std::max(p[o1], p[o2])) / sK;
            double a = 1 - std::clamp((s - bas) / (haut - bas), 0.0, 1.0);
            if (nettoyer > 0) {                    // petits restes : poussés vers tout transparent ou tout opaque
                const double c = 1 + nettoyer * 4;
                a = std::clamp((a - 0.5) * c + 0.5, 0.0, 1.0);
            }
            alpha[i] = float(a * A / 255.0);
            // débordement : la couleur du fond ramenée à la limite des autres ; ce qui est enlevé revient en lumière
            const double limite = fort ? std::max(p[o1], p[o2]) : (p[o1] + p[o2]) / 2;
            const double trop = std::max(0.0, p[dom] - limite) * deb;
            p[dom] -= trop;
            const double rendu = trop * lum * 0.5;
            for (int c = 0; c < 3; ++c)
                rgb[i * 3 + size_t(c)] = float(std::clamp(p[c] + rendu, 0.0, 1.0));
        }
    });
    if (const double cote = v(e, "isoles", t) * echelle; cote > 0)
        enleverIsoles(alpha, w, h, std::max(1.0, cote * cote));
    // 2. bords : resserrer / élargir, adoucir
    const double rs = v(e, "resserrer", t) * echelle;
    if (std::abs(rs) >= 0.5)
        minMax(alpha, w, h, int(std::round(std::abs(rs))), rs > 0);
    if (const double ad = v(e, "adoucir", t, 0.7) * echelle; ad > 0.05) {
        QImage m(w, h, QImage::Format_ARGB32_Premultiplied);
        for (int y = 0; y < h; ++y) {
            QRgb *l = reinterpret_cast<QRgb *>(m.scanLine(y));
            for (int x = 0; x < w; ++x) {
                const int a = int(alpha[size_t(y) * w + x] * 255 + 0.5f);
                l[x] = qRgba(a, a, a, a);
            }
        }
        flouter(m, ad, ad);
        for (int y = 0; y < h; ++y) {
            const QRgb *l = reinterpret_cast<const QRgb *>(m.constScanLine(y));
            for (int x = 0; x < w; ++x)
                alpha[size_t(y) * w + x] = qAlpha(l[x]) / 255.f;
        }
    }
    // 3. image finale
    for (int y = 0; y < h; ++y) {
        QRgb *l = reinterpret_cast<QRgb *>(img.scanLine(y));
        const QRgb *src = l;
        for (int x = 0; x < w; ++x) {
            const size_t i = size_t(y) * w + x;
            if (vue == 1) {                        // cache : blanc = gardé
                const int a = int(alpha[i] * 255 + 0.5f);
                l[x] = qRgba(a, a, a, 255);
                continue;
            }
            const float a = vue == 2 ? qAlpha(src[x]) / 255.f : alpha[i];
            const int A = int(a * 255 + 0.5f);
            l[x] = qRgba(int(rgb[i * 3] * a * 255 + 0.5f), int(rgb[i * 3 + 1] * a * 255 + 0.5f),
                         int(rgb[i * 3 + 2] * a * 255 + 0.5f), A);
        }
    }
}

} // namespace motion
