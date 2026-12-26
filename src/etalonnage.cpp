#include "etalonnage.h"

#include <QColor>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QMutex>
#include <QRegularExpression>

#include <algorithm>
#include <cmath>
#include <execution>
#include <numeric>
#include <QCoreApplication>

// texte montré à l'utilisateur, dans sa langue
static QString trm(const char *s) { return QCoreApplication::translate("motion", s); }


namespace motion {

QVector<DescriptionEffet> effetsEtalonnage()
{
    return {
        {"roues", N_("Roues de couleur (ombres, tons moyens, hautes lumières)"), N_("Couleurs"),
         {{"ombres_teinte", N_("Ombres : teinte (degrés)"), {220}, 0, 360},
          {"ombres_force", N_("Ombres : force de la teinte"), {0}, 0, 100},
          {"ombres_lum", N_("Ombres : luminosité"), {0}, -100, 100},
          {"moyens_teinte", N_("Tons moyens : teinte (degrés)"), {40}, 0, 360},
          {"moyens_force", N_("Tons moyens : force de la teinte"), {0}, 0, 100},
          {"moyens_lum", N_("Tons moyens : luminosité"), {0}, -100, 100},
          {"hautes_teinte", N_("Hautes lumières : teinte (degrés)"), {40}, 0, 360},
          {"hautes_force", N_("Hautes lumières : force de la teinte"), {0}, 0, 100},
          {"hautes_lum", N_("Hautes lumières : luminosité"), {0}, -100, 100},
          {"saturation", N_("Saturation"), {0}, -100, 100}}},
        {"teinte_saturation", N_("Teinte, saturation, luminosité"), N_("Couleurs"),
         {{"gamme", N_("Couleurs touchées"), {0}, 0, 6, false,
           {N_("Toutes"), N_("Rouges"), N_("Jaunes"), N_("Verts"), N_("Cyans"), N_("Bleus"), N_("Magentas")}},
          {"teinte", N_("Teinte (degrés)"), {0}, -180, 180}, {"saturation", N_("Saturation"), {0}, -100, 100},
          {"luminosite", N_("Luminosité"), {0}, -100, 100},
          {"coloriser", N_("Coloriser (une seule teinte)"), {0}, 0, 1, false, {N_("Non"), N_("Oui")}}}},
        {"balance_blancs", N_("Balance des blancs"), N_("Couleurs"),
         {{"neutre", N_("Couleur qui devrait être blanche ou grise"), {255, 235, 210}, 0, 255, true},
          {"force", N_("Force"), {100}, 0, 100}}},
        {"lut", N_("LUT (fichier .cube)"), N_("Couleurs"), {{"force", N_("Force"), {100}, 0, 100}}},
        {"colorama", N_("Colorama (couleurs selon la lumière)"), N_("Couleurs"),
         {{"couleur1", N_("Couleur des ombres"), {30, 10, 90}, 0, 255, true},
          {"couleur2", N_("Couleur des tons moyens"), {230, 60, 120}, 0, 255, true},
          {"couleur3", N_("Couleur des lumières"), {255, 220, 120}, 0, 255, true},
          {"cycles", N_("Répétitions"), {1}, 0.1, 20}, {"decalage", N_("Décalage (à animer pour faire tourner)"), {0}, -100000, 100000},
          {"force", N_("Force"), {100}, 0, 100}}},
    };
}

bool estEtalonnage(const QString &type)
{
    static const QStringList t = {"roues", "teinte_saturation", "balance_blancs", "lut", "colorama"};
    return t.contains(type);
}

// ------------------------------------------------------------------ LUT .cube

void Lut::appliquer(double &r, double &g, double &b) const
{
    double c[3] = {r, g, b};
    for (int k = 0; k < 3; ++k)
        c[k] = std::clamp((c[k] - mini[k]) / std::max(1e-9, maxi[k] - mini[k]), 0.0, 1.0);
    if (taille > 1) {                                       // 3D : trilinéaire
        const int n = taille;
        double x = c[0] * (n - 1), y = c[1] * (n - 1), z = c[2] * (n - 1);
        const int x0 = std::min(int(x), n - 2), y0 = std::min(int(y), n - 2), z0 = std::min(int(z), n - 2);
        const double fx = x - x0, fy = y - y0, fz = z - z0;
        auto P = [&](int i, int j, int k, int ch) { return double(v[(size_t(k) * n * n + size_t(j) * n + i) * 3 + ch]); };
        for (int ch = 0; ch < 3; ++ch) {
            const double c00 = P(x0, y0, z0, ch) * (1 - fx) + P(x0 + 1, y0, z0, ch) * fx;
            const double c10 = P(x0, y0 + 1, z0, ch) * (1 - fx) + P(x0 + 1, y0 + 1, z0, ch) * fx;
            const double c01 = P(x0, y0, z0 + 1, ch) * (1 - fx) + P(x0 + 1, y0, z0 + 1, ch) * fx;
            const double c11 = P(x0, y0 + 1, z0 + 1, ch) * (1 - fx) + P(x0 + 1, y0 + 1, z0 + 1, ch) * fx;
            c[ch] = (c00 * (1 - fy) + c10 * fy) * (1 - fz) + (c01 * (1 - fy) + c11 * fy) * fz;
        }
    } else {                                                // 1D : une courbe par canal
        const int n = taille1d;
        for (int ch = 0; ch < 3; ++ch) {
            const double x = c[ch] * (n - 1);
            const int i = std::min(int(x), n - 2);
            const double f = x - i;
            c[ch] = v[size_t(i) * 3 + ch] * (1 - f) + v[size_t(i + 1) * 3 + ch] * f;
        }
    }
    r = c[0], g = c[1], b = c[2];
}

Lut lireLut(const QString &fichier)
{
    static QMutex verrou;
    static QHash<QString, QPair<QDateTime, Lut>> cache;
    const QFileInfo fi(fichier);
    {
        QMutexLocker l(&verrou);
        const auto it = cache.constFind(fichier);
        if (it != cache.constEnd() && it->first == fi.lastModified())
            return it->second;
    }
    Lut L;
    QFile f(fichier);
    if (fichier.isEmpty() || !f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        L.erreur = trm("fichier illisible");
        return L;
    }
    int attendu = 0;
    while (!f.atEnd()) {
        const QString l = QString::fromUtf8(f.readLine()).trimmed();
        if (l.isEmpty() || l.startsWith('#'))
            continue;
        const QStringList m = l.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        const QString cle = m[0].toUpper();
        if (cle == QLatin1String("TITLE"))
            continue;
        if (cle == QLatin1String("LUT_3D_SIZE") && m.size() > 1) {
            L.taille = m[1].toInt();
            attendu = L.taille * L.taille * L.taille;
        } else if (cle == QLatin1String("LUT_1D_SIZE") && m.size() > 1) {
            L.taille1d = m[1].toInt();
            attendu = L.taille1d;
        } else if (cle == QLatin1String("DOMAIN_MIN") && m.size() > 3) {
            for (int k = 0; k < 3; ++k)
                L.mini[k] = m[k + 1].toDouble();
        } else if (cle == QLatin1String("DOMAIN_MAX") && m.size() > 3) {
            for (int k = 0; k < 3; ++k)
                L.maxi[k] = m[k + 1].toDouble();
        } else if (m.size() >= 3) {
            bool ok[3];
            const float a = m[0].toFloat(&ok[0]), b = m[1].toFloat(&ok[1]), c = m[2].toFloat(&ok[2]);
            if (ok[0] && ok[1] && ok[2])
                L.v.insert(L.v.end(), {a, b, c});
        }
    }
    if (attendu < 2 || int(L.v.size()) != attendu * 3 || L.taille > 256 || L.taille1d > 65536)
        L.erreur = trm("fichier .cube incomplet (%1 valeurs sur %2)").arg(L.v.size() / 3).arg(attendu);
    QMutexLocker l(&verrou);
    cache.insert(fichier, {fi.lastModified(), L});
    return L;
}

// ------------------------------------------------------------------ effets

namespace {
double v(const Effet &e, const char *id, double t, double d = 0)
{
    const Propriete *p = e.param(QString::fromLatin1(id));
    return p ? p->a1(t) : d;
}
QColor coul(const Effet &e, const char *id, double t)
{
    const Propriete *p = e.param(QString::fromLatin1(id));
    if (!p)
        return Qt::white;
    const auto x = p->a(t);
    return QColor(std::clamp(int(x.value(0)), 0, 255), std::clamp(int(x.value(1)), 0, 255), std::clamp(int(x.value(2)), 0, 255));
}
// couleur d'une teinte (0..360) de luminance nulle : un décalage qui colore sans éclaircir
void decalageTeinte(double deg, double force, double out[3])
{
    const QColor c = QColor::fromHsvF(float(std::fmod(deg / 360 + 1, 1.0)), 1, 1);
    const double r = c.redF(), g = c.greenF(), b = c.blueF(), y = 0.2126 * r + 0.7152 * g + 0.0722 * b;
    out[0] = (r - y) * force, out[1] = (g - y) * force, out[2] = (b - y) * force;
}
template<typename F> void pixelsRvb(QImage &img, F f)
{
    std::vector<int> lignes(static_cast<size_t>(std::max(0, img.height())));
    std::iota(lignes.begin(), lignes.end(), 0);
    (void)img.bits();
    std::for_each(std::execution::par, lignes.begin(), lignes.end(), [&](int y) {
        QRgb *l = reinterpret_cast<QRgb *>(img.scanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            const int a = qAlpha(l[x]);
            if (!a)
                continue;
            double r = qRed(l[x]) / double(a), g = qGreen(l[x]) / double(a), b = qBlue(l[x]) / double(a);
            f(r, g, b);
            auto c8 = [a](double x) { return int(std::clamp(x, 0.0, 1.0) * a + 0.5); };
            l[x] = qRgba(c8(r), c8(g), c8(b), a);
        }
    });
}
// poids d'une teinte (0..1) dans une gamme : centre ± 30°, bords adoucis sur 30°
double poidsGamme(double h, int gamme)
{
    if (gamme <= 0)
        return 1;
    const double centre = (gamme - 1) * 60.0;
    double d = std::abs(h * 360 - centre);
    d = std::min(d, 360 - d);
    return std::clamp((60 - d) / 30, 0.0, 1.0);
}
} // namespace

void etalonner(QImage &img, const Effet &e, double t)
{
    const QString &ty = e.type;
    if (ty == QLatin1String("roues")) {
        double ol[3], ml[3], hl[3];
        decalageTeinte(v(e, "ombres_teinte", t, 220), v(e, "ombres_force", t) / 100 * 0.25, ol);
        decalageTeinte(v(e, "moyens_teinte", t, 40), v(e, "moyens_force", t) / 100 * 0.35, ml);
        decalageTeinte(v(e, "hautes_teinte", t, 40), v(e, "hautes_force", t) / 100 * 0.35, hl);
        const double lift = v(e, "ombres_lum", t) / 100 * 0.25, gam = v(e, "moyens_lum", t) / 100, gain = v(e, "hautes_lum", t) / 100;
        const double sat = 1 + v(e, "saturation", t) / 100;
        double L[3], G[3], Gm[3];
        for (int c = 0; c < 3; ++c) {
            L[c] = lift + ol[c];
            G[c] = std::max(0.0, 1 + gain * 0.6 + hl[c]);
            Gm[c] = std::clamp(1 + gam * 0.8 + ml[c] * 2, 0.1, 5.0);
        }
        pixelsRvb(img, [&](double &r, double &g, double &b) {
            double p[3] = {r, g, b};
            for (int c = 0; c < 3; ++c) {
                // lever, gamma, gain : les ombres bougent sans toucher le blanc, le gain sans toucher le noir
                double x = p[c] * G[c] + L[c] * (1 - p[c]);
                x = std::pow(std::max(0.0, x), 1 / Gm[c]);
                p[c] = x;
            }
            const double y = 0.2126 * p[0] + 0.7152 * p[1] + 0.0722 * p[2];
            r = y + (p[0] - y) * sat, g = y + (p[1] - y) * sat, b = y + (p[2] - y) * sat;
        });
    } else if (ty == QLatin1String("teinte_saturation")) {
        const int gamme = int(std::round(v(e, "gamme", t)));
        const double dh = v(e, "teinte", t) / 360, ds = v(e, "saturation", t) / 100, dl = v(e, "luminosite", t) / 100;
        const bool coloriser = v(e, "coloriser", t) >= 0.5;
        pixelsRvb(img, [&](double &r, double &g, double &b) {
            QColor c = QColor::fromRgbF(float(std::clamp(r, 0.0, 1.0)), float(std::clamp(g, 0.0, 1.0)), float(std::clamp(b, 0.0, 1.0)));
            float h, s, l, a;
            c.getHslF(&h, &s, &l, &a);
            if (h < 0)
                h = 0;
            const double w = coloriser ? 1 : poidsGamme(h, gamme) * std::min(1.0, s * 4.0);
            if (w <= 0)
                return;
            double H = coloriser ? std::fmod(dh + 1.0, 1.0) : std::fmod(h + dh * w + 2.0, 1.0);
            double S = coloriser ? std::clamp(0.25 + ds * 0.75, 0.0, 1.0) : std::clamp(s * (1 + ds * w), 0.0, 1.0);
            double Lm = l;
            if (dl > 0)
                Lm = l + (1 - l) * dl * w;
            else
                Lm = l * (1 + dl * w);
            const QColor n = QColor::fromHslF(float(H), float(S), float(std::clamp(Lm, 0.0, 1.0)));
            r = n.redF(), g = n.greenF(), b = n.blueF();
        });
    } else if (ty == QLatin1String("balance_blancs")) {
        const QColor n = coul(e, "neutre", t);
        const double f = v(e, "force", t, 100) / 100;
        const double nr = std::max(0.02, double(n.redF())), ng = std::max(0.02, double(n.greenF())), nb = std::max(0.02, double(n.blueF()));
        const double y = 0.2126 * nr + 0.7152 * ng + 0.0722 * nb;
        // chaque canal multiplié pour que la couleur choisie devienne grise, à luminosité égale
        const double kr = 1 + (y / nr - 1) * f, kg = 1 + (y / ng - 1) * f, kb = 1 + (y / nb - 1) * f;
        pixelsRvb(img, [&](double &r, double &g, double &b) { r *= kr, g *= kg, b *= kb; });
    } else if (ty == QLatin1String("lut")) {
        const Lut L = lireLut(e.fichier);
        if (!L.valide())
            return;
        const double f = v(e, "force", t, 100) / 100;
        pixelsRvb(img, [&](double &r, double &g, double &b) {
            double x = r, y = g, z = b;
            L.appliquer(x, y, z);
            r += (x - r) * f, g += (y - g) * f, b += (z - b) * f;
        });
    } else if (ty == QLatin1String("colorama")) {
        const QColor c1 = coul(e, "couleur1", t), c2 = coul(e, "couleur2", t), c3 = coul(e, "couleur3", t);
        const double cyc = v(e, "cycles", t, 1), dec = v(e, "decalage", t) / 100, f = v(e, "force", t, 100) / 100;
        pixelsRvb(img, [&](double &r, double &g, double &b) {
            const double y = 0.2126 * r + 0.7152 * g + 0.0722 * b;
            double u = y * cyc + dec;
            u -= std::floor(u);
            // ombres → tons moyens → lumières → retour aux ombres (boucle sans saut quand on fait tourner)
            const double s = u * 3;
            const QColor *a, *bb;
            double k;
            if (s < 1) a = &c1, bb = &c2, k = s;
            else if (s < 2) a = &c2, bb = &c3, k = s - 1;
            else a = &c3, bb = &c1, k = s - 2;
            const double R = a->redF() + (bb->redF() - a->redF()) * k, G = a->greenF() + (bb->greenF() - a->greenF()) * k,
                         B = a->blueF() + (bb->blueF() - a->blueF()) * k;
            r += (R - r) * f, g += (G - g) * f, b += (B - b) * f;
        });
    }
}

} // namespace motion
