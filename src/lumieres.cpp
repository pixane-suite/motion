#include "lumieres.h"

#include <algorithm>
#include <cmath>
#include <execution>
#include <numeric>

namespace motion {

namespace {

double lisse(double a, double b, double x)
{
    if (b <= a)
        return x >= b ? 1 : 0;
    const double t = std::clamp((x - a) / (b - a), 0.0, 1.0);
    return t * t * (3 - 2 * t);
}

double alphaA(const ProjecteurOmbre &o, double u, double v)
{
    const double x = (u - o.rect.x()) * o.echelle - 0.5, y = (v - o.rect.y()) * o.echelle - 0.5;
    const int W = o.alpha.width(), H = o.alpha.height();
    if (x < -1 || y < -1 || x > W || y > H)
        return 0;
    const int x0 = int(std::floor(x)), y0 = int(std::floor(y));
    const double fx = x - x0, fy = y - y0;
    auto a = [&](int xx, int yy) -> double {
        if (xx < 0 || yy < 0 || xx >= W || yy >= H)
            return 0;
        return qAlpha(reinterpret_cast<const QRgb *>(o.alpha.constScanLine(yy))[xx]) / 255.0;
    };
    return (a(x0, y0) * (1 - fx) + a(x0 + 1, y0) * fx) * (1 - fy) + (a(x0, y0 + 1) * (1 - fx) + a(x0 + 1, y0 + 1) * fx) * fy;
}

} // namespace

double ombreEn(const Scene3D &s, const LumiereScene &l, const QVector3D &p, const QString &id, const QVector3D &normale)
{
    if (!l.ombres || l.genre == 3)
        return 0;
    const QVector3D d = l.genre == 2 ? -l.direction * 1e7f : l.position - p;   // du point vers la lumière
    const double proche = l.genre == 2 ? 1e-8 : 1e-4;       // un calque collé au point ne lui fait pas d'ombre (0,1 pixel)
    double passe = 1;
    for (const ProjecteurOmbre &o : s.ombres) {
        if (o.id == id)
            continue;
        const QVector3D n = QVector3D::crossProduct(o.ex, o.ey);
        const double den = QVector3D::dotProduct(d, n);
        if (std::abs(den) < 1e-12)
            continue;
        const double t = QVector3D::dotProduct(o.origine - p, n) / den;
        if (t <= proche || t >= 1)
            continue;
        const QVector3D r = p + d * float(t) - o.origine;
        // r = u ex + v ey (le calque peut être penché ou étiré : petit système 2 × 2)
        const double a = QVector3D::dotProduct(o.ex, o.ex), b = QVector3D::dotProduct(o.ex, o.ey), c = QVector3D::dotProduct(o.ey, o.ey);
        const double r1 = QVector3D::dotProduct(r, o.ex), r2 = QVector3D::dotProduct(r, o.ey);
        const double det = a * c - b * b;
        if (std::abs(det) < 1e-12)
            continue;
        const double u = (r1 * c - r2 * b) / det, v = (r2 * a - r1 * b) / det;
        passe *= 1 - std::clamp(alphaA(o, u, v), 0.0, 1.0);
        if (passe < 1e-3)
            break;
    }
    const int numero = int(&l - s.lumieres.constData());
    for (const OmbreMaillage &o : s.maillages) {
        const bool lui = o.id == id;
        if (passe < 1e-3)
            break;
        if (o.lumiere == numero && (!lui || !normale.isNull()))
            passe *= 1 - std::clamp(ombreMaillage(o, p, normale, lui), 0.0, 1.0);
    }
    return (1 - passe) * l.obscurite;
}

void chaqueLumiere(const Scene3D &s, const QVector3D &p, const QVector3D &n, const QString &id, bool recoitOmbres,
                   const std::function<void(const QVector3D &, const QVector3D &, double)> &f)
{
    for (const LumiereScene &l : s.lumieres) {
        if (l.genre == 3)
            continue;
        QVector3D vl;
        double att = 1;
        if (l.genre == 2) {
            vl = -l.direction;
        } else {
            const QVector3D dl = l.position - p;
            const double dist = dl.length();
            if (dist < 1e-6)
                continue;
            vl = dl / float(dist);
            if (l.portee > 0) {
                const double q = std::clamp(1 - dist / l.portee, 0.0, 1.0);
                att *= q * q;
            }
            if (l.genre == 1)
                att *= lisse(l.cosExterieur, l.cosInterieur, QVector3D::dotProduct(-vl, l.direction));
        }
        const double ndl = QVector3D::dotProduct(n, vl);
        if (ndl <= 0 || att <= 0)
            continue;
        if (recoitOmbres && l.ombres)
            att *= 1 - ombreEn(s, l, p, id, n);
        f(vl, l.couleur * float(att), ndl);
    }
}

void lumiereEn(const Scene3D &s, const QVector3D &p, const QVector3D &n, const QVector3D &vue, const QString &id,
               bool recoitOmbres, double brillance, QVector3D *diffus, QVector3D *reflet)
{
    QVector3D d, r;
    for (const LumiereScene &l : s.lumieres)
        if (l.genre == 3)
            d += l.couleur;
    chaqueLumiere(s, p, n, id, recoitOmbres, [&](const QVector3D &vl, const QVector3D &c, double ndl) {
        d += c * float(ndl);
        if (brillance > 0) {
            const QVector3D h = (vl + vue).normalized();
            r += c * float(std::pow(std::max(0.0, double(QVector3D::dotProduct(n, h))), 48.0) * brillance);
        }
    });
    *diffus = d;
    *reflet = r;
}

void eclairer(QImage &img, const Scene3D &s, const QMatrix4x4 &monde, const QTransform &versImage, const QString &id,
              bool recoitOmbres, double brillance)
{
    if (!s.active() || img.isNull())
        return;
    bool ok = false;
    const QTransform inv = versImage.inverted(&ok);
    if (!ok)
        return;
    if (img.format() != QImage::Format_ARGB32_Premultiplied)
        img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const int W = img.width(), H = img.height();
    // partie visible du calque
    int x0 = W, y0 = H, x1 = -1, y1 = -1;
    for (int y = 0; y < H; ++y) {
        const QRgb *l = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = 0; x < W; ++x)
            if (qAlpha(l[x])) {
                x0 = std::min(x0, x);
                x1 = std::max(x1, x);
                y0 = std::min(y0, y);
                y1 = std::max(y1, y);
            }
    }
    if (x1 < 0)
        return;
    const QVector3D o = monde.map(QVector3D(0, 0, 0)), ex = monde.map(QVector3D(1, 0, 0)) - o, ey = monde.map(QVector3D(0, 1, 0)) - o;
    const QVector3D avant = -QVector3D::crossProduct(ex, ey).normalized();     // face tournée vers la caméra de départ
    // grille : éclairage diffus et reflets, lissés ensuite entre les nœuds
    const int g = 3;
    const int nx = (x1 - x0) / g + 2, ny = (y1 - y0) / g + 2;
    QVector<QVector3D> diff(nx * ny), refl(nx * ny);
    QVector3D *pd = diff.data(), *pr = refl.data();
    std::vector<int> rangs(static_cast<size_t>(ny));
    std::iota(rangs.begin(), rangs.end(), 0);
    std::for_each(std::execution::par, rangs.begin(), rangs.end(), [&](int j) {
        for (int i = 0; i < nx; ++i) {
            const QPointF uv = inv.map(QPointF(x0 + i * g + 0.5, y0 + j * g + 0.5));
            const QVector3D p = o + ex * float(uv.x()) + ey * float(uv.y());
            const QVector3D vue = (s.camera - p).normalized();
            const QVector3D n = QVector3D::dotProduct(avant, vue) < 0 ? -avant : avant;    // les deux faces
            QVector3D d, r;
            lumiereEn(s, p, n, vue, id, recoitOmbres, brillance, &d, &r);
            pd[j * nx + i] = d;
            pr[j * nx + i] = r;
        }
    });
    for (int y = y0; y <= y1; ++y) {
        QRgb *l = reinterpret_cast<QRgb *>(img.scanLine(y));
        const double fy = double(y - y0) / g;
        const int j = std::min(ny - 2, int(fy));
        const float ty = float(fy - j);
        for (int x = x0; x <= x1; ++x) {
            const int a = qAlpha(l[x]);
            if (!a)
                continue;
            const double fx = double(x - x0) / g;
            const int i = std::min(nx - 2, int(fx));
            const float tx = float(fx - i);
            auto mel = [&](const QVector<QVector3D> &v) {
                return (v[j * nx + i] * (1 - tx) + v[j * nx + i + 1] * tx) * (1 - ty) +
                       (v[(j + 1) * nx + i] * (1 - tx) + v[(j + 1) * nx + i + 1] * tx) * ty;
            };
            const QVector3D dd = mel(diff), rr = mel(refl) * float(a);
            const int R = std::clamp(int(qRed(l[x]) * dd.x() + rr.x() + 0.5f), 0, a);
            const int G = std::clamp(int(qGreen(l[x]) * dd.y() + rr.y() + 0.5f), 0, a);
            const int B = std::clamp(int(qBlue(l[x]) * dd.z() + rr.z() + 0.5f), 0, a);
            l[x] = qRgba(R, G, B, a);
        }
    }
}

} // namespace motion
