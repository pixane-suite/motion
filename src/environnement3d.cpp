// Environnement 3D. Voir environnement3d.h.
#include "environnement3d.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QMutex>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <execution>
#include <numeric>

namespace motion {

namespace {

#define N_(x) QT_TRANSLATE_NOOP("motion", x)
QString tr(const char *s) { return QCoreApplication::translate("motion", s); }

const float RUGOSITES[] = {0.f, 0.15f, 0.3f, 0.5f, 0.75f, 1.f};
const float PI = 3.14159265f;

template<class F> void paralleleLignes(int n, F f)
{
    std::vector<int> l(static_cast<size_t>(std::max(0, n)));
    std::iota(l.begin(), l.end(), 0);
    std::for_each(std::execution::par, l.begin(), l.end(), f);
}

QVector3D direction(float u, float v)
{
    const float a = (u - 0.5f) * 2 * PI, b = v * PI, s = std::sin(b);
    return {s * std::sin(a), -std::cos(b), s * std::cos(a)};
}

float lum(const QVector3D &c) { return 0.2126f * c.x() + 0.7152f * c.y() + 0.0722f * c.z(); }

PanoramaEnv reduire(const PanoramaEnv &s, int w, int h)
{
    PanoramaEnv r;
    r.w = w;
    r.h = h;
    r.px.resize(size_t(w) * h);
    paralleleLignes(h, [&](int y) {
        const int y0 = int(qint64(y) * s.h / h), y1 = std::max(y0 + 1, int(qint64(y + 1) * s.h / h));
        for (int x = 0; x < w; ++x) {
            const int x0 = int(qint64(x) * s.w / w), x1 = std::max(x0 + 1, int(qint64(x + 1) * s.w / w));
            QVector3D c;
            for (int j = y0; j < y1; ++j)
                for (int i = x0; i < x1; ++i)
                    c += s.px[size_t(j) * s.w + i];
            r.px[size_t(y) * w + x] = c / float((x1 - x0) * (y1 - y0));
        }
    });
    return r;
}

// moyenne autour de chaque direction, avec le poids (cos angle)^puissance
PanoramaEnv etaler(const PanoramaEnv &s, int w, int h, float puissance)
{
    std::vector<QVector3D> dirs(s.px.size());
    std::vector<float> aire(size_t(s.h));
    for (int y = 0; y < s.h; ++y) {
        aire[size_t(y)] = std::sin((y + 0.5f) / s.h * PI);
        for (int x = 0; x < s.w; ++x)
            dirs[size_t(y) * s.w + x] = direction((x + 0.5f) / s.w, (y + 0.5f) / s.h);
    }
    const float seuil = std::pow(1e-3f, 1 / puissance);          // au-delà : poids négligeable
    const int marge = int(std::ceil(std::acos(std::clamp(seuil, 0.f, 1.f)) / PI * s.h)) + 1;
    PanoramaEnv r;
    r.w = w;
    r.h = h;
    r.px.resize(size_t(w) * h);
    paralleleLignes(h, [&](int y) {
        const int c = int((y + 0.5f) / h * s.h), y0 = std::max(0, c - marge), y1 = std::min(s.h, c + marge + 1);
        for (int x = 0; x < w; ++x) {
            const QVector3D d = direction((x + 0.5f) / w, (y + 0.5f) / h);
            QVector3D acc;
            float tot = 0;
            for (int j = y0; j < y1; ++j) {
                const QVector3D *dd = dirs.data() + size_t(j) * s.w, *pp = s.px.data() + size_t(j) * s.w;
                for (int i = 0; i < s.w; ++i) {
                    const float k = QVector3D::dotProduct(d, dd[i]);
                    if (k <= seuil)
                        continue;
                    const float p = (puissance == 1 ? k : std::pow(k, puissance)) * aire[size_t(j)];
                    acc += pp[i] * p;
                    tot += p;
                }
            }
            r.px[size_t(y) * w + x] = tot > 0 ? acc / tot : s.en(d);
        }
    });
    return r;
}

float marche(float a, float b, float x)
{
    const float t = std::clamp((x - a) / (b - a), 0.f, 1.f);
    return t * t * (3 - 2 * t);
}

// panneau lumineux rectangulaire, face au centre
float panneau(const QVector3D &d, const QVector3D &vers, float l, float h)
{
    const QVector3D z = vers.normalized(), x = QVector3D::crossProduct(QVector3D(0, 1, 0), z).normalized(), y = QVector3D::crossProduct(z, x);
    const float k = QVector3D::dotProduct(d, z);
    if (k <= 0.05f)
        return 0;
    const float a = std::abs(QVector3D::dotProduct(d, x) / k), b = std::abs(QVector3D::dotProduct(d, y) / k);
    return (1 - marche(l * 0.92f, l * 1.08f, a)) * (1 - marche(h * 0.92f, h * 1.08f, b));
}

QVector3D duLogiciel(const QString &id, const QVector3D &d)
{
    const float haut = -d.y();
    if (id == QLatin1String("ciel")) {
        const QVector3D soleil = QVector3D(-0.45f, -0.62f, -0.6f).normalized();
        const float s = std::max(0.f, QVector3D::dotProduct(d, soleil));
        const float e = std::pow(1 - std::clamp(haut, 0.f, 1.f), 3.f);
        const QVector3D ciel = QVector3D(0.16f, 0.34f, 0.78f) * (1 - e) + QVector3D(0.78f, 0.88f, 1.0f) * e;
        const QVector3D sol = QVector3D(0.30f, 0.27f, 0.22f) * (0.65f + 0.35f * std::clamp(1 + haut * 2, 0.f, 1.f));
        const float m = marche(-0.02f, 0.02f, haut);
        return sol * (1 - m) + (ciel + QVector3D(1, 0.92f, 0.75f) * (0.5f * std::pow(s, 24.f) + 45 * marche(0.9985f, 0.9993f, s))) * m;
    }
    if (id == QLatin1String("soir")) {
        const QVector3D soleil = QVector3D(-0.75f, -0.10f, -0.55f).normalized();
        const float s = std::max(0.f, QVector3D::dotProduct(d, soleil));
        const float e = std::exp(-4.5f * std::max(0.f, haut));
        const QVector3D ciel = QVector3D(0.07f, 0.07f, 0.24f) * (1 - e) + QVector3D(0.95f, 0.36f, 0.16f) * e;
        const float m = marche(-0.015f, 0.015f, haut);
        return QVector3D(0.05f, 0.04f, 0.06f) * (1 - m) +
               (ciel + QVector3D(1, 0.55f, 0.2f) * (0.9f * std::pow(s, 12.f) + 30 * marche(0.996f, 0.998f, s))) * m;
    }
    if (id == QLatin1String("neons")) {
        QVector3D c = QVector3D(0.03f, 0.03f, 0.06f) * (1 + 0.8f * haut);
        c += QVector3D(1.0f, 0.08f, 0.55f) * (7 * panneau(d, {-1, -0.15f, -0.45f}, 0.16f, 0.9f));
        c += QVector3D(0.05f, 0.75f, 1.0f) * (7 * panneau(d, {1, -0.15f, -0.4f}, 0.16f, 0.9f));
        c += QVector3D(0.45f, 0.15f, 1.0f) * (5 * panneau(d, {0, -1, 0.35f}, 1.1f, 0.10f));
        c += QVector3D(1.0f, 0.45f, 0.10f) * (3 * panneau(d, {0.1f, -0.32f, 1}, 0.7f, 0.012f));
        return c;
    }
    // studio : pièce grise, grands panneaux blancs
    QVector3D c = QVector3D(1, 1, 1) * (0.16f + 0.16f * marche(-0.7f, 0.9f, haut));
    c += QVector3D(1.0f, 0.97f, 0.93f) * (4.5f * panneau(d, {-0.75f, -0.65f, -0.7f}, 0.55f, 0.4f));
    c += QVector3D(0.90f, 0.95f, 1.0f) * (2.6f * panneau(d, {1, -0.2f, -0.35f}, 0.22f, 0.85f));
    c += QVector3D(1, 1, 1) * (1.8f * panneau(d, {0.05f, -1, 0.15f}, 0.7f, 0.45f));
    c += QVector3D(1, 1, 1) * (1.6f * panneau(d, {0.7f, -0.35f, 0.9f}, 0.35f, 0.5f));
    return c;
}

// Radiance .hdr (RGBE), lignes compressées ou non
bool lireHdr(const QByteArray &o, PanoramaEnv *r)
{
    if (!o.startsWith("#?"))
        return false;
    qsizetype pos = o.indexOf("\n\n");
    if (pos < 0)
        return false;
    pos += 2;
    const qsizetype fin = o.indexOf('\n', pos);
    if (fin < 0 || fin - pos > 200)
        return false;
    const QList<QByteArray> t = o.mid(pos, fin - pos).simplified().split(' ');
    if (t.size() != 4 || t[0] != "-Y" || t[2] != "+X")
        return false;
    const int h = t[1].toInt(), w = t[3].toInt();
    if (w < 2 || h < 1 || w > 32768 || h > 16384 || qint64(w) * h > 134'217'728)
        return false;
    pos = fin + 1;
    const uchar *d = reinterpret_cast<const uchar *>(o.constData());
    const qsizetype n = o.size();
    if ((n - pos) * 64 < qint64(w) * h)
        return false;                                            // trop court pour cette taille
    // grande image : réduite ligne par ligne (2048 points de large suffisent)
    const int k = std::max(1, w / 2048), rw = w / k, rh = std::max(1, h / k);
    r->w = rw;
    r->h = rh;
    r->px.assign(size_t(rw) * rh, {});
    std::vector<uchar> l(size_t(w) * 4);
    for (int y = 0; y < h; ++y) {
        if (pos + 4 > n)
            return false;
        if (w >= 8 && w < 32768 && d[pos] == 2 && d[pos + 1] == 2 && ((d[pos + 2] << 8) | d[pos + 3]) == w) {
            pos += 4;
            for (int c = 0; c < 4; ++c)
                for (int x = 0; x < w;) {
                    if (pos + 2 > n)
                        return false;
                    int q = d[pos++];
                    if (q > 128) {
                        q -= 128;
                        if (x + q > w)
                            return false;
                        for (const uchar v = d[pos++]; q > 0; --q)
                            l[size_t(x++) * 4 + c] = v;
                    } else {
                        if (q == 0 || x + q > w || pos + q > n)
                            return false;
                        for (; q > 0; --q)
                            l[size_t(x++) * 4 + c] = d[pos++];
                    }
                }
        } else {
            if (pos + qint64(w) * 4 > n)
                return false;
            std::copy_n(d + pos, size_t(w) * 4, l.begin());
            pos += qsizetype(w) * 4;
        }
        const int ry = y / k;
        if (ry >= rh)
            continue;
        for (int x = 0; x < rw * k; ++x) {
            const uchar *p = l.data() + size_t(x) * 4;
            if (p[3])
                r->px[size_t(ry) * rw + x / k] += QVector3D(p[0], p[1], p[2]) * (std::ldexp(1.f, int(p[3]) - 136) / float(k * k));
        }
    }
    return true;
}

std::shared_ptr<const Environnement> preparer(const QString &id)
{
    auto e = std::make_shared<Environnement>();
    PanoramaEnv net;
    const bool connu = std::any_of(environnements3D().begin(), environnements3D().end(), [&](const Info3D &x) { return id == QLatin1String(x.id); });
    if (connu) {
        net.w = 1024;
        net.h = 512;
        net.px.resize(size_t(net.w) * net.h);
        paralleleLignes(net.h, [&](int y) {
            for (int x = 0; x < net.w; ++x)
                net.px[size_t(y) * net.w + x] = duLogiciel(id, direction((x + 0.5f) / net.w, (y + 0.5f) / net.h));
        });
    } else {
        QFile f(id);
        if (!f.open(QIODevice::ReadOnly)) {
            e->erreur = tr(N_("Image d'environnement introuvable."));
            return e;
        }
        const QByteArray o = f.read(600'000'000);
        if (!lireHdr(o, &net)) {
            QImage i = o.startsWith("#?") ? QImage() : QImage::fromData(o);
            if (i.isNull()) {
                e->erreur = tr(N_("Ce n'est pas une image d'environnement lisible (.hdr, .jpg ou .png)."));
                return e;
            }
            if (i.width() > 2048)
                i = i.scaledToWidth(2048, Qt::SmoothTransformation);
            i = i.convertToFormat(QImage::Format_RGB32);
            e->hdr = false;
            net.w = i.width();
            net.h = i.height();
            net.px.resize(size_t(net.w) * net.h);
            for (int y = 0; y < net.h; ++y)
                for (int x = 0; x < net.w; ++x) {
                    const QRgb c = reinterpret_cast<const QRgb *>(i.constScanLine(y))[x];
                    net.px[size_t(y) * net.w + x] = versLineaire(QVector3D(qRed(c), qGreen(c), qBlue(c)) / 255.f);
                }
        }
    }
    for (QVector3D &c : net.px)                                  // fichier abîmé : rien d'infini
        for (int k = 0; k < 3; ++k)
            c[k] = std::isfinite(c[k]) ? std::clamp(c[k], 0.f, 20000.f) : 0.f;
    // même clarté moyenne pour toutes les images : 100 % convient d'habitude ; soir et néons restent plus sombres
    const float clarte = id == QLatin1String("soir") ? 0.26f : id == QLatin1String("neons") ? 0.32f : id == QLatin1String("ciel") ? 0.5f : 0.62f;
    e->diffus = etaler(reduire(net, std::min(net.w, 64), std::min(net.h, 32)), 32, 16, 1);
    float somme = 0, poids = 0;
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 32; ++x) {
            const float a = std::sin((y + 0.5f) / 16 * PI);
            somme += lum(e->diffus.px[size_t(y) * 32 + x]) * a;
            poids += a;
        }
    const float f = clarte / std::max(1e-4f, somme / poids);
    for (QVector3D &c : net.px)
        c *= f;
    for (QVector3D &c : e->diffus.px)
        c *= f;
    e->fond = e->hdr ? 1.f : 1 / f;
    e->niveaux.push_back(net);
    static std::atomic<quint64> suivant{0};
    e->numero = ++suivant;
    const int tailles[] = {0, 256, 128, 64, 64, 64};
    for (int i = 1; i < 6; ++i) {
        const float a = RUGOSITES[i] * RUGOSITES[i];
        const int w = std::min(net.w, tailles[i]), h = std::max(1, std::min(net.h, tailles[i] / 2));
        e->niveaux.push_back(etaler(reduire(net, w, h), w, h, std::max(1.f, 0.5f / (a * a))));
    }
    return e;
}

} // namespace

QVector3D PanoramaEnv::en(const QVector3D &d) const
{
    const float u = std::atan2(d.x(), d.z()) / (2 * PI) + 0.5f, v = std::acos(std::clamp(-d.y(), -1.f, 1.f)) / PI;
    const float x = u * w - 0.5f, y = std::clamp(v * h - 0.5f, 0.f, float(h - 1));
    const int x0 = int(std::floor(x)), y0 = int(y), y1 = std::min(h - 1, y0 + 1);
    const float fx = x - x0, fy = y - y0;
    const int a = ((x0 % w) + w) % w, b = (a + 1) % w;
    return (px[size_t(y0) * w + a] * (1 - fx) + px[size_t(y0) * w + b] * fx) * (1 - fy) +
           (px[size_t(y1) * w + a] * (1 - fx) + px[size_t(y1) * w + b] * fx) * fy;
}

QVector3D Environnement::reflet(const QVector3D &d, float r) const
{
    r = std::clamp(r, 0.f, 1.f);
    int i = 0;
    while (i < 4 && r > RUGOSITES[i + 1])
        ++i;
    const float t = (r - RUGOSITES[i]) / (RUGOSITES[i + 1] - RUGOSITES[i]);
    if (t < 0.01f)
        return niveaux[size_t(i)].en(d);
    return niveaux[size_t(i)].en(d) * (1 - t) + niveaux[size_t(i) + 1].en(d) * t;
}

const QVector<Info3D> &environnements3D()
{
    static const QVector<Info3D> l = {{"studio", N_("Studio photo")}, {"ciel", N_("Ciel et soleil")},
                                      {"soir", N_("Coucher de soleil")}, {"neons", N_("Néons")}};
    return l;
}

std::shared_ptr<const Environnement> chargerEnvironnement(const QString &id)
{
    static QMutex verrou;
    static QHash<QString, QPair<QDateTime, std::shared_ptr<const Environnement>>> memoire;
    if (id.isEmpty())
        return nullptr;
    const QDateTime date = QFileInfo(id).lastModified();
    QMutexLocker l(&verrou);                                     // un seul calcul à la fois
    const auto it = memoire.constFind(id);
    if (it != memoire.constEnd() && it->first == date)
        return it->second;
    const auto e = preparer(id);
    if (memoire.size() > 12)
        memoire.clear();
    memoire[id] = {date, e};
    return e;
}

QVector3D tournerY(const QVector3D &d, float c, float s)
{
    return {d.x() * c + d.z() * s, d.y(), d.z() * c - d.x() * s};
}

QVector3D versEcran(const QVector3D &c)
{
    auto un = [](float x) {
        x = std::max(0.f, x);
        if (x > 0.7f)
            x = 0.7f + 0.3f * (1 - std::exp(-(x - 0.7f) / 0.3f));
        return x <= 0.0031308f ? 12.92f * x : 1.055f * std::pow(x, 1 / 2.4f) - 0.055f;
    };
    return {un(c.x()), un(c.y()), un(c.z())};
}

QImage dessinerFond(const Environnement &e, const QMatrix4x4 &camera, double zoom, double largeur, double hauteur, const QSize &taille,
                    double rotation, double force)
{
    QImage r(taille, QImage::Format_RGB32);
    if (!e.ok()) {
        r.fill(Qt::black);
        return r;
    }
    const QMatrix4x4 inv = camera.inverted();
    const float a = float(rotation * PI / 180), ca = std::cos(a), sa = std::sin(a), k = float(force) * e.fond;
    paralleleLignes(taille.height(), [&](int y) {
        QRgb *l = reinterpret_cast<QRgb *>(r.scanLine(y));
        for (int x = 0; x < taille.width(); ++x) {
            const QVector3D d = inv.mapVector(QVector3D(float(((x + 0.5) / taille.width() - 0.5) * largeur / zoom),
                                                        float(((y + 0.5) / taille.height() - 0.5) * hauteur / zoom), 1)).normalized();
            QVector3D c = e.niveaux[0].en(tournerY(d, ca, sa)) * k;
            if (e.hdr) {
                c = versEcran(c);
            } else {                                             // photo : ses couleurs, sans arrondir les blancs
                for (int i = 0; i < 3; ++i)
                    c[i] = c[i] <= 0.0031308f ? 12.92f * c[i] : 1.055f * std::pow(std::min(1.f, c[i]), 1 / 2.4f) - 0.055f;
            }
            l[x] = qRgb(int(c.x() * 255 + 0.5f), int(c.y() * 255 + 0.5f), int(c.z() * 255 + 0.5f));
        }
    });
    return r;
}

} // namespace motion
