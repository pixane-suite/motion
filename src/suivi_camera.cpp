#include "suivi_camera.h"
#include "rendu.h"

#include <QCoreApplication>
#include <QTransform>

#include <algorithm>
#include <cstdio>
#include <cmath>
#include <execution>
#include <limits>
#include <numeric>
#include <random>
#include <vector>

namespace motion {

namespace {

// ---------------------------------------------------------------- petite algèbre (double précision)

struct V3 {
    double x = 0, y = 0, z = 0;
};
V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V3 operator*(V3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double scal(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 vect(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double norme(V3 a) { return std::sqrt(scal(a, a)); }

using M3 = std::array<double, 9>;   // lignes
M3 identite() { return {1, 0, 0, 0, 1, 0, 0, 0, 1}; }
M3 operator*(const M3 &a, const M3 &b)
{
    M3 r{};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            r[i * 3 + j] = a[i * 3] * b[j] + a[i * 3 + 1] * b[3 + j] + a[i * 3 + 2] * b[6 + j];
    return r;
}
V3 operator*(const M3 &a, V3 v)
{
    return {a[0] * v.x + a[1] * v.y + a[2] * v.z, a[3] * v.x + a[4] * v.y + a[5] * v.z, a[6] * v.x + a[7] * v.y + a[8] * v.z};
}
M3 transposee(const M3 &a) { return {a[0], a[3], a[6], a[1], a[4], a[7], a[2], a[5], a[8]}; }
double det(const M3 &a)
{
    return a[0] * (a[4] * a[8] - a[5] * a[7]) - a[1] * (a[3] * a[8] - a[5] * a[6]) + a[2] * (a[3] * a[7] - a[4] * a[6]);
}
M3 rodrigues(V3 w)
{
    const double th = norme(w);
    const M3 K{0, -w.z, w.y, w.z, 0, -w.x, -w.y, w.x, 0};
    M3 r = identite();
    if (th < 1e-12)
        return r;
    const double a = std::sin(th) / th, b = (1 - std::cos(th)) / (th * th);
    const M3 K2 = K * K;
    for (int i = 0; i < 9; ++i)
        r[i] += a * K[i] + b * K2[i];
    return r;
}

// valeurs et vecteurs propres d'une matrice symétrique n × n (Jacobi) ; vecteur k : vec[i * n + k]
void jacobi(std::vector<double> A, int n, std::vector<double> &val, std::vector<double> &vec)
{
    vec.assign(size_t(n) * n, 0);
    for (int i = 0; i < n; ++i)
        vec[size_t(i) * n + i] = 1;
    for (int balayage = 0; balayage < 60; ++balayage) {
        double hors = 0;
        for (int p = 0; p < n; ++p)
            for (int q = p + 1; q < n; ++q)
                hors += A[size_t(p) * n + q] * A[size_t(p) * n + q];
        if (hors < 1e-30)
            break;
        for (int p = 0; p < n; ++p)
            for (int q = p + 1; q < n; ++q) {
                const double apq = A[size_t(p) * n + q];
                if (std::abs(apq) < 1e-300)
                    continue;
                const double app = A[size_t(p) * n + p], aqq = A[size_t(q) * n + q];
                const double th = (aqq - app) / (2 * apq);
                const double t = (th >= 0 ? 1 : -1) / (std::abs(th) + std::sqrt(th * th + 1));
                const double c = 1 / std::sqrt(t * t + 1), s = t * c;
                for (int k = 0; k < n; ++k) {
                    const double akp = A[size_t(k) * n + p], akq = A[size_t(k) * n + q];
                    A[size_t(k) * n + p] = c * akp - s * akq;
                    A[size_t(k) * n + q] = s * akp + c * akq;
                }
                for (int k = 0; k < n; ++k) {
                    const double apk = A[size_t(p) * n + k], aqk = A[size_t(q) * n + k];
                    A[size_t(p) * n + k] = c * apk - s * aqk;
                    A[size_t(q) * n + k] = s * apk + c * aqk;
                }
                for (int k = 0; k < n; ++k) {
                    const double vkp = vec[size_t(k) * n + p], vkq = vec[size_t(k) * n + q];
                    vec[size_t(k) * n + p] = c * vkp - s * vkq;
                    vec[size_t(k) * n + q] = s * vkp + c * vkq;
                }
            }
    }
    val.resize(size_t(n));
    for (int i = 0; i < n; ++i)
        val[size_t(i)] = A[size_t(i) * n + i];
}

// vecteur propre de la plus petite valeur propre
std::vector<double> noyau(const std::vector<double> &AtA, int n)
{
    std::vector<double> val, vec;
    jacobi(AtA, n, val, vec);
    int k = 0;
    for (int i = 1; i < n; ++i)
        if (val[size_t(i)] < val[size_t(k)])
            k = i;
    std::vector<double> r(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i)
        r[size_t(i)] = vec[size_t(i) * n + k];
    return r;
}

// décomposition en valeurs singulières 3 × 3 : A = U diag(s) Vᵀ, s décroissantes, U et V de déterminant +1
void svd3(const M3 &A, M3 &U, V3 &s, M3 &V)
{
    const M3 AtA = transposee(A) * A;
    std::vector<double> val, vec;
    jacobi(std::vector<double>(AtA.begin(), AtA.end()), 3, val, vec);
    int o[3] = {0, 1, 2};
    std::sort(o, o + 3, [&](int a, int b) { return val[size_t(a)] > val[size_t(b)]; });
    V3 v[3], u[3];
    double sv[3];
    for (int k = 0; k < 3; ++k) {
        v[k] = {vec[size_t(0) * 3 + o[k]], vec[size_t(1) * 3 + o[k]], vec[size_t(2) * 3 + o[k]]};
        sv[k] = std::sqrt(std::max(0.0, val[size_t(o[k])]));
    }
    if (scal(vect(v[0], v[1]), v[2]) < 0)
        v[2] = v[2] * -1;
    for (int k = 0; k < 2; ++k) {
        const V3 av = A * v[k];
        const double l = norme(av);
        u[k] = l > 1e-300 ? av * (1 / l) : V3{double(k == 0), double(k == 1), 0};
    }
    u[2] = vect(u[0], u[1]);
    if (const V3 a2 = A * v[2]; scal(a2, u[2]) < 0)
        sv[2] = -sv[2];                           // (déterminant négatif : signe porté par la dernière valeur)
    U = {u[0].x, u[1].x, u[2].x, u[0].y, u[1].y, u[2].y, u[0].z, u[1].z, u[2].z};
    V = {v[0].x, v[1].x, v[2].x, v[0].y, v[1].y, v[2].y, v[0].z, v[1].z, v[2].z};
    s = {sv[0], sv[1], sv[2]};
}

// Cholesky dense (en place), puis résolution ; faux si la matrice n'est pas définie positive
bool resoudreCholesky(std::vector<double> &A, int n, std::vector<double> &b)
{
    for (int j = 0; j < n; ++j) {
        double d = A[size_t(j) * n + j];
        for (int k = 0; k < j; ++k)
            d -= A[size_t(j) * n + k] * A[size_t(j) * n + k];
        if (d <= 1e-300)
            return false;
        d = std::sqrt(d);
        A[size_t(j) * n + j] = d;
        for (int i = j + 1; i < n; ++i) {
            double v = A[size_t(i) * n + j];
            for (int k = 0; k < j; ++k)
                v -= A[size_t(i) * n + k] * A[size_t(j) * n + k];
            A[size_t(i) * n + j] = v / d;
        }
    }
    for (int i = 0; i < n; ++i) {
        double v = b[size_t(i)];
        for (int k = 0; k < i; ++k)
            v -= A[size_t(i) * n + k] * b[size_t(k)];
        b[size_t(i)] = v / A[size_t(i) * n + i];
    }
    for (int i = n - 1; i >= 0; --i) {
        double v = b[size_t(i)];
        for (int k = i + 1; k < n; ++k)
            v -= A[size_t(k) * n + i] * b[size_t(k)];
        b[size_t(i)] = v / A[size_t(i) * n + i];
    }
    return true;
}

bool inverse3(const M3 &a, M3 &r)
{
    const double d = det(a);
    if (std::abs(d) < 1e-300)
        return false;
    r = {(a[4] * a[8] - a[5] * a[7]) / d, (a[2] * a[7] - a[1] * a[8]) / d, (a[1] * a[5] - a[2] * a[4]) / d,
         (a[5] * a[6] - a[3] * a[8]) / d, (a[0] * a[8] - a[2] * a[6]) / d, (a[2] * a[3] - a[0] * a[5]) / d,
         (a[3] * a[7] - a[4] * a[6]) / d, (a[1] * a[6] - a[0] * a[7]) / d, (a[0] * a[4] - a[1] * a[3]) / d};
    return true;
}

// ---------------------------------------------------------------- suivi des points (Lucas-Kanade pyramidal)

constexpr int NIV = 4, RW = 7;   // niveaux de la pyramide, demi-fenêtre

struct Niveau {
    int w = 0, h = 0;
    std::vector<float> I, gx, gy;
    float at(const std::vector<float> &v, float x, float y) const
    {
        x = std::clamp(x, 0.f, float(w - 1) - 1e-3f);
        y = std::clamp(y, 0.f, float(h - 1) - 1e-3f);
        const int x0 = int(x), y0 = int(y);
        const float fx = x - x0, fy = y - y0;
        const float *p = v.data() + size_t(y0) * w + x0;
        return (p[0] * (1 - fx) + p[1] * fx) * (1 - fy) + (p[w] * (1 - fx) + p[w + 1] * fx) * fy;
    }
};
using Pyr = std::vector<Niveau>;

void gradients(Niveau &n)
{
    n.gx.assign(n.I.size(), 0);
    n.gy.assign(n.I.size(), 0);
    for (int y = 1; y < n.h - 1; ++y)
        for (int x = 1; x < n.w - 1; ++x) {
            const float *p = n.I.data() + size_t(y) * n.w + x;
            // Scharr
            n.gx[size_t(y) * n.w + x] = (3 * (p[-n.w + 1] - p[-n.w - 1]) + 10 * (p[1] - p[-1]) + 3 * (p[n.w + 1] - p[n.w - 1])) / 32.f;
            n.gy[size_t(y) * n.w + x] = (3 * (p[n.w - 1] - p[-n.w - 1]) + 10 * (p[n.w] - p[-n.w]) + 3 * (p[n.w + 1] - p[-n.w + 1])) / 32.f;
        }
}

Pyr pyramide(const QImage &source, double reduction)
{
    const QImage g = (reduction < 0.999 ? source.scaled(std::max(16, int(source.width() * reduction)), std::max(16, int(source.height() * reduction)),
                                                         Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                                        : source)
                         .convertToFormat(QImage::Format_Grayscale8);
    Pyr p(NIV);
    p[0].w = g.width();
    p[0].h = g.height();
    p[0].I.resize(size_t(p[0].w) * p[0].h);
    for (int y = 0; y < p[0].h; ++y) {
        const uchar *l = g.constScanLine(y);
        for (int x = 0; x < p[0].w; ++x)
            p[0].I[size_t(y) * p[0].w + x] = l[x];
    }
    for (int k = 1; k < NIV; ++k) {
        const Niveau &a = p[k - 1];
        Niveau &b = p[k];
        b.w = std::max(1, a.w / 2);
        b.h = std::max(1, a.h / 2);
        b.I.resize(size_t(b.w) * b.h);
        for (int y = 0; y < b.h; ++y)
            for (int x = 0; x < b.w; ++x) {
                const int x2 = std::min(2 * x + 1, a.w - 1), y2 = std::min(2 * y + 1, a.h - 1);
                b.I[size_t(y) * b.w + x] = (a.I[size_t(2 * y) * a.w + 2 * x] + a.I[size_t(2 * y) * a.w + x2] +
                                            a.I[size_t(y2) * a.w + 2 * x] + a.I[size_t(y2) * a.w + x2]) / 4;
            }
    }
    for (Niveau &n : p)
        gradients(n);
    return p;
}

// suit le point « a » (image A) dans l'image B ; « b » : départ, puis résultat
bool lk(const Pyr &A, const Pyr &B, float ax, float ay, float &bx, float &by)
{
    float gx = bx, gy = by;   // estimation au niveau 0
    for (int L = NIV - 1; L >= 0; --L) {
        const Niveau &na = A[size_t(L)], &nb = B[size_t(L)];
        const float s = 1.f / float(1 << L);
        const float px = ax * s, py = ay * s;
        float qx = gx * s, qy = gy * s;
        if (px < RW + 1 || py < RW + 1 || px > na.w - RW - 2 || py > na.h - RW - 2) {
            if (L == 0)
                return false;
            continue;
        }
        constexpr int N = (2 * RW + 1) * (2 * RW + 1);
        float Ia[N], Gx[N], Gy[N];
        double g11 = 0, g12 = 0, g22 = 0;
        int k = 0;
        for (int dy = -RW; dy <= RW; ++dy)
            for (int dx = -RW; dx <= RW; ++dx, ++k) {
                Ia[k] = na.at(na.I, px + dx, py + dy);
                Gx[k] = na.at(na.gx, px + dx, py + dy);
                Gy[k] = na.at(na.gy, px + dx, py + dy);
                g11 += Gx[k] * Gx[k];
                g12 += Gx[k] * Gy[k];
                g22 += Gy[k] * Gy[k];
            }
        const double d = g11 * g22 - g12 * g12;
        if (d < 1e-3 * N) {
            if (L == 0)
                return false;
            continue;
        }
        bool dehors = false;
        for (int it = 0; it < 20; ++it) {
            if (qx < RW + 1 || qy < RW + 1 || qx > nb.w - RW - 2 || qy > nb.h - RW - 2) {
                dehors = true;               // près du bord : niveau grossier sauté ; à pleine taille, point perdu
                break;
            }
            double b1 = 0, b2 = 0;
            k = 0;
            for (int dy = -RW; dy <= RW; ++dy)
                for (int dx = -RW; dx <= RW; ++dx, ++k) {
                    const float e = Ia[k] - nb.at(nb.I, qx + dx, qy + dy);
                    b1 += e * Gx[k];
                    b2 += e * Gy[k];
                }
            const double ux = (g22 * b1 - g12 * b2) / d, uy = (g11 * b2 - g12 * b1) / d;
            qx += float(ux);
            qy += float(uy);
            if (ux * ux + uy * uy < 1e-4)
                break;
        }
        if (dehors) {
            if (L == 0)
                return false;
            continue;
        }
        gx = qx / s;
        gy = qy / s;
    }
    bx = gx;
    by = gy;
    return std::isfinite(bx) && std::isfinite(by);
}

// coins bien marqués (plus petite valeur propre du tenseur de structure), répartis sur une grille ; pas trop près
// des points déjà suivis
std::vector<QPointF> coins(const Niveau &n, int combien, const std::vector<QPointF> &deja)
{
    const int w = n.w, h = n.h;
    std::vector<float> score(size_t(w) * h, 0);
    const int r = 2;
    float maxi = 0;
    for (int y = r + 8; y < h - r - 8; ++y)
        for (int x = r + 8; x < w - r - 8; ++x) {
            double a = 0, b = 0, c = 0;
            for (int dy = -r; dy <= r; ++dy)
                for (int dx = -r; dx <= r; ++dx) {
                    const size_t i = size_t(y + dy) * w + x + dx;
                    a += n.gx[i] * n.gx[i];
                    b += n.gx[i] * n.gy[i];
                    c += n.gy[i] * n.gy[i];
                }
            const float m = float((a + c) / 2 - std::sqrt((a - c) * (a - c) / 4 + b * b));
            score[size_t(y) * w + x] = m;
            maxi = std::max(maxi, m);
        }
    if (maxi <= 0)
        return {};
    const int cote = std::max(8, int(std::sqrt(double(w) * h / std::max(1, combien))));
    const int gw = (w + cote - 1) / cote, gh = (h + cote - 1) / cote;
    std::vector<char> pris(size_t(gw) * gh, 0);
    for (const QPointF &p : deja) {
        const int i = std::clamp(int(p.x()) / cote, 0, gw - 1), j = std::clamp(int(p.y()) / cote, 0, gh - 1);
        pris[size_t(j) * gw + i] = 1;
    }
    struct Cand {
        float s;
        int x, y;
    };
    std::vector<Cand> cand;
    for (int j = 0; j < gh; ++j)
        for (int i = 0; i < gw; ++i) {
            if (pris[size_t(j) * gw + i])
                continue;
            Cand best{0, 0, 0};
            for (int y = j * cote; y < std::min(h, (j + 1) * cote); ++y)
                for (int x = i * cote; x < std::min(w, (i + 1) * cote); ++x)
                    if (score[size_t(y) * w + x] > best.s)
                        best = {score[size_t(y) * w + x], x, y};
            if (best.s > maxi * 0.004f && best.s > 20)
                cand.push_back(best);
        }
    std::sort(cand.begin(), cand.end(), [](const Cand &a, const Cand &b) { return a.s > b.s; });
    std::vector<QPointF> res;
    for (const Cand &c : cand) {
        if (int(res.size()) >= combien)
            break;
        res.emplace_back(c.x, c.y);
    }
    return res;
}

// ---------------------------------------------------------------- reconstruction

struct Pistes {
    int images = 0;
    std::vector<std::vector<float>> x, y;   // [piste][image], NaN : absent (pixels de la vidéo, centre retiré)
    bool a(int p, int i) const { return !std::isnan(x[size_t(p)][size_t(i)]); }
};

struct Vue {         // pose monde → caméra : Xc = R X + t
    M3 R = identite();
    V3 t;
    bool ok = false;
};

struct Obs {
    int cam, pt;
    double u, v;     // pixels, centre retiré
};

V3 versCamera(const Vue &v, V3 X) { return v.R * X + v.t; }

bool projeter(const Vue &v, double f, V3 X, double &u, double &w)
{
    const V3 c = versCamera(v, X);
    if (c.z < 1e-9)
        return false;
    u = f * c.x / c.z;
    w = f * c.y / c.z;
    return true;
}

// triangulation (méthode linéaire) d'après plusieurs vues ; faux si le point est derrière une caméra
bool trianguler(const std::vector<const Vue *> &vues, const std::vector<std::pair<double, double>> &obs, double f, V3 &X)
{
    std::vector<double> AtA(16, 0);
    for (size_t k = 0; k < vues.size(); ++k) {
        const Vue &v = *vues[k];
        const double x = obs[k].first / f, y = obs[k].second / f;
        const double r1[4] = {x * v.R[6] - v.R[0], x * v.R[7] - v.R[1], x * v.R[8] - v.R[2], x * v.t.z - v.t.x};
        const double r2[4] = {y * v.R[6] - v.R[3], y * v.R[7] - v.R[4], y * v.R[8] - v.R[5], y * v.t.z - v.t.y};
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 4; ++j)
                AtA[size_t(i) * 4 + j] += r1[i] * r1[j] + r2[i] * r2[j];
    }
    const std::vector<double> h = noyau(AtA, 4);
    if (std::abs(h[3]) < 1e-12)
        return false;
    X = {h[0] / h[3], h[1] / h[3], h[2] / h[3]};
    for (const Vue *v : vues)
        if (versCamera(*v, X).z <= 0)
            return false;
    return true;
}

double angleRayons(const std::vector<const Vue *> &vues, V3 X)
{
    double maxi = 0;
    std::vector<V3> d;
    for (const Vue *v : vues) {
        const V3 C = transposee(v->R) * (v->t * -1);
        const V3 r = X - C;
        d.push_back(r * (1 / std::max(1e-300, norme(r))));
    }
    for (size_t i = 0; i < d.size(); ++i)
        for (size_t j = i + 1; j < d.size(); ++j)
            maxi = std::max(maxi, std::acos(std::clamp(scal(d[i], d[j]), -1.0, 1.0)));
    return maxi * 180 / M_PI;
}

// Ajustement de faisceaux (Levenberg-Marquardt, complément de Schur sur les points, perte de Huber).
struct Probleme {
    std::vector<Vue> vues;
    std::vector<V3> X;
    std::vector<char> pointActif;
    std::vector<Obs> obs;
    double f = 1000;
    std::vector<char> vueFixe;
    bool focaleLibre = false;
};

double huber(double e, double d) { return e <= d ? e * e / 2 : d * (e - d / 2); }

double cout(const Probleme &P, double delta)
{
    double c = 0;
    for (const Obs &o : P.obs) {
        if (!P.pointActif[size_t(o.pt)] || !P.vues[size_t(o.cam)].ok)
            continue;
        double u, v;
        if (!projeter(P.vues[size_t(o.cam)], P.f, P.X[size_t(o.pt)], u, v)) {
            c += huber(1e4, delta);
            continue;
        }
        c += huber(std::hypot(u - o.u, v - o.v), delta);
    }
    return c;
}

void ajuster(Probleme &P, int iterations, double delta = 2.0)
{
    const int nv = int(P.vues.size()), np = int(P.X.size());
    std::vector<int> iv(size_t(nv), -1);
    int kv = 0;
    for (int j = 0; j < nv; ++j)
        if (P.vues[size_t(j)].ok && !P.vueFixe[size_t(j)])
            iv[size_t(j)] = kv++;
    const int nc = 6 * kv + (P.focaleLibre ? 1 : 0);
    const int jf = 6 * kv;   // colonne de la focale
    // observations par point
    std::vector<std::vector<int>> parPoint(static_cast<size_t>(np));
    for (int k = 0; k < int(P.obs.size()); ++k) {
        const Obs &o = P.obs[size_t(k)];
        if (P.pointActif[size_t(o.pt)] && P.vues[size_t(o.cam)].ok)
            parPoint[size_t(o.pt)].push_back(k);
    }
    double lambda = 1e-3;
    double c0 = cout(P, delta);
    for (int it = 0; it < iterations; ++it) {
        std::vector<double> S(size_t(nc) * nc, 0), b(size_t(nc), 0), diagU(size_t(nc), 0);
        struct Bloc {
            int ligne;         // première ligne (caméra : 6 lignes ; focale : 1)
            int n;
            double W[18];      // n × 3
        };
        struct PointCalc {
            M3 Vinv;
            V3 g;
            std::vector<Bloc> blocs;
            bool ok = false;
        };
        std::vector<PointCalc> pc(static_cast<size_t>(np));
        for (int p = 0; p < np; ++p) {
            if (!P.pointActif[size_t(p)] || parPoint[size_t(p)].size() < 2)
                continue;
            PointCalc &q = pc[size_t(p)];
            M3 V{};
            V3 g;
            double Wf[3] = {0, 0, 0};
            for (const int k : parPoint[size_t(p)]) {
                const Obs &o = P.obs[size_t(k)];
                const Vue &vu = P.vues[size_t(o.cam)];
                const V3 RX = vu.R * P.X[size_t(p)];
                const V3 c = RX + vu.t;
                if (c.z < 1e-9)
                    continue;
                const double iz = 1 / c.z;
                const double u = P.f * c.x * iz, v = P.f * c.y * iz;
                const double r[2] = {u - o.u, v - o.v};
                const double e = std::hypot(r[0], r[1]);
                const double w = e <= delta ? 1 : delta / e;
                // d(u,v)/dXc
                const double Jp_[2][3] = {{P.f * iz, 0, -P.f * c.x * iz * iz}, {0, P.f * iz, -P.f * c.y * iz * iz}};
                // d/dX = Jp_ · R ; d/dω = Jp_ · (−[RX]×) ; d/dt = Jp_
                double JX[2][3], Jc[2][6], Jf[2] = {c.x * iz, c.y * iz};
                const double Ax[3][3] = {{0, RX.z, -RX.y}, {-RX.z, 0, RX.x}, {RX.y, -RX.x, 0}};   // −[RX]×
                for (int a = 0; a < 2; ++a)
                    for (int j = 0; j < 3; ++j) {
                        JX[a][j] = Jp_[a][0] * vu.R[j] + Jp_[a][1] * vu.R[3 + j] + Jp_[a][2] * vu.R[6 + j];
                        Jc[a][j] = Jp_[a][0] * Ax[0][j] + Jp_[a][1] * Ax[1][j] + Jp_[a][2] * Ax[2][j];
                        Jc[a][3 + j] = Jp_[a][j];
                    }
                for (int i = 0; i < 3; ++i) {
                    for (int j = 0; j < 3; ++j)
                        V[size_t(i) * 3 + j] += w * (JX[0][i] * JX[0][j] + JX[1][i] * JX[1][j]);
                }
                g.x += w * (JX[0][0] * r[0] + JX[1][0] * r[1]);
                g.y += w * (JX[0][1] * r[0] + JX[1][1] * r[1]);
                g.z += w * (JX[0][2] * r[0] + JX[1][2] * r[1]);
                const int cv = iv[size_t(o.cam)];
                if (cv >= 0) {
                    const int l0 = 6 * cv;
                    for (int i = 0; i < 6; ++i) {
                        for (int j = 0; j < 6; ++j)
                            S[size_t(l0 + i) * nc + l0 + j] += w * (Jc[0][i] * Jc[0][j] + Jc[1][i] * Jc[1][j]);
                        b[size_t(l0 + i)] += w * (Jc[0][i] * r[0] + Jc[1][i] * r[1]);
                        diagU[size_t(l0 + i)] += w * (Jc[0][i] * Jc[0][i] + Jc[1][i] * Jc[1][i]);
                    }
                    if (P.focaleLibre)
                        for (int i = 0; i < 6; ++i) {
                            const double x = w * (Jc[0][i] * Jf[0] + Jc[1][i] * Jf[1]);
                            S[size_t(l0 + i) * nc + jf] += x;
                            S[size_t(jf) * nc + l0 + i] += x;
                        }
                    Bloc bl{l0, 6, {}};
                    for (int i = 0; i < 6; ++i)
                        for (int j = 0; j < 3; ++j)
                            bl.W[i * 3 + j] = w * (Jc[0][i] * JX[0][j] + Jc[1][i] * JX[1][j]);
                    // une seule observation par caméra et par point : un bloc par observation
                    q.blocs.push_back(bl);
                }
                if (P.focaleLibre) {
                    S[size_t(jf) * nc + jf] += w * (Jf[0] * Jf[0] + Jf[1] * Jf[1]);
                    diagU[size_t(jf)] += w * (Jf[0] * Jf[0] + Jf[1] * Jf[1]);
                    b[size_t(jf)] += w * (Jf[0] * r[0] + Jf[1] * r[1]);
                    for (int j = 0; j < 3; ++j)
                        Wf[j] += w * (Jf[0] * JX[0][j] + Jf[1] * JX[1][j]);
                }
            }
            if (P.focaleLibre)
                q.blocs.push_back(Bloc{jf, 1, {Wf[0], Wf[1], Wf[2]}});
            for (int i = 0; i < 3; ++i)
                V[size_t(i) * 4] *= 1 + lambda;
            if (!inverse3(V, q.Vinv))
                continue;
            q.g = g;
            q.ok = true;
            // S −= W V⁻¹ Wᵀ ; b −= W V⁻¹ g
            std::vector<std::array<double, 18>> WV(q.blocs.size());
            for (size_t a = 0; a < q.blocs.size(); ++a)
                for (int i = 0; i < q.blocs[a].n; ++i)
                    for (int j = 0; j < 3; ++j)
                        WV[a][size_t(i) * 3 + j] = q.blocs[a].W[i * 3] * q.Vinv[j] + q.blocs[a].W[i * 3 + 1] * q.Vinv[3 + j] +
                                                   q.blocs[a].W[i * 3 + 2] * q.Vinv[6 + j];
            for (size_t a = 0; a < q.blocs.size(); ++a) {
                const Bloc &A = q.blocs[a];
                for (int i = 0; i < A.n; ++i)
                    b[size_t(A.ligne + i)] -= WV[a][size_t(i) * 3] * g.x + WV[a][size_t(i) * 3 + 1] * g.y + WV[a][size_t(i) * 3 + 2] * g.z;
                for (size_t c2 = 0; c2 < q.blocs.size(); ++c2) {
                    const Bloc &B = q.blocs[c2];
                    for (int i = 0; i < A.n; ++i)
                        for (int j = 0; j < B.n; ++j)
                            S[size_t(A.ligne + i) * nc + B.ligne + j] -= WV[a][size_t(i) * 3] * B.W[j * 3] +
                                                                          WV[a][size_t(i) * 3 + 1] * B.W[j * 3 + 1] +
                                                                          WV[a][size_t(i) * 3 + 2] * B.W[j * 3 + 2];
                }
            }
        }
        for (int i = 0; i < nc; ++i)
            S[size_t(i) * nc + i] += lambda * std::max(diagU[size_t(i)], 1e-9);
        std::vector<double> dc(static_cast<size_t>(nc));
        for (int i = 0; i < nc; ++i)
            dc[size_t(i)] = -b[size_t(i)];
        bool resolu = nc == 0 || resoudreCholesky(S, nc, dc);
        if (!resolu) {
            lambda *= 10;
            if (lambda > 1e8)
                break;
            continue;
        }
        // essai du pas
        Probleme essai = P;
        for (int j = 0; j < nv; ++j)
            if (const int cv = iv[size_t(j)]; cv >= 0) {
                const double *d = dc.data() + 6 * cv;
                essai.vues[size_t(j)].R = rodrigues({d[0], d[1], d[2]}) * P.vues[size_t(j)].R;
                essai.vues[size_t(j)].t = P.vues[size_t(j)].t + V3{d[3], d[4], d[5]};
            }
        if (P.focaleLibre)
            essai.f = std::max(10.0, P.f + dc[size_t(jf)]);
        for (int p = 0; p < np; ++p) {
            const PointCalc &q = pc[size_t(p)];
            if (!q.ok)
                continue;
            V3 r = q.g;
            for (const Bloc &B : q.blocs)
                for (int i = 0; i < B.n; ++i) {
                    r.x += B.W[i * 3] * dc[size_t(B.ligne + i)];
                    r.y += B.W[i * 3 + 1] * dc[size_t(B.ligne + i)];
                    r.z += B.W[i * 3 + 2] * dc[size_t(B.ligne + i)];
                }
            const V3 dp = q.Vinv * r;
            essai.X[size_t(p)] = P.X[size_t(p)] - dp;
        }
        const double c1 = cout(essai, delta);
        if (c1 < c0) {
            const bool fini = (c0 - c1) < 1e-7 * c0;
            P = std::move(essai);
            c0 = c1;
            lambda = std::max(1e-9, lambda / 4);
            if (fini)
                break;
        } else {
            lambda *= 6;
            if (lambda > 1e8)
                break;
        }
    }
}

// place une caméra d'après des points connus (points fixes) ; rend le nombre de points bien placés
int placer(Vue &v, double f, const std::vector<V3> &X, const std::vector<std::pair<double, double>> &uv, double seuil = 4)
{
    std::vector<char> garde(X.size(), 1);
    int bons = 0;
    for (int tour = 0; tour < 3; ++tour) {
        double lambda = 1e-3;
        auto coutPose = [&](const Vue &w) {
            double c = 0;
            for (size_t k = 0; k < X.size(); ++k) {
                if (!garde[k])
                    continue;
                double u, vv;
                c += projeter(w, f, X[k], u, vv) ? huber(std::hypot(u - uv[k].first, vv - uv[k].second), 2) : huber(1e4, 2);
            }
            return c;
        };
        double c0 = coutPose(v);
        for (int it = 0; it < 30; ++it) {
            double H[36] = {}, g[6] = {};
            for (size_t k = 0; k < X.size(); ++k) {
                if (!garde[k])
                    continue;
                const V3 RX = v.R * X[k], c = RX + v.t;
                if (c.z < 1e-9)
                    continue;
                const double iz = 1 / c.z;
                const double r[2] = {f * c.x * iz - uv[k].first, f * c.y * iz - uv[k].second};
                const double e = std::hypot(r[0], r[1]), w = e <= 2 ? 1 : 2 / e;
                const double Jp_[2][3] = {{f * iz, 0, -f * c.x * iz * iz}, {0, f * iz, -f * c.y * iz * iz}};
                const double Ax[3][3] = {{0, RX.z, -RX.y}, {-RX.z, 0, RX.x}, {RX.y, -RX.x, 0}};
                double J[2][6];
                for (int a = 0; a < 2; ++a)
                    for (int j = 0; j < 3; ++j) {
                        J[a][j] = Jp_[a][0] * Ax[0][j] + Jp_[a][1] * Ax[1][j] + Jp_[a][2] * Ax[2][j];
                        J[a][3 + j] = Jp_[a][j];
                    }
                for (int i = 0; i < 6; ++i) {
                    for (int j = 0; j < 6; ++j)
                        H[i * 6 + j] += w * (J[0][i] * J[0][j] + J[1][i] * J[1][j]);
                    g[i] += w * (J[0][i] * r[0] + J[1][i] * r[1]);
                }
            }
            std::vector<double> A(H, H + 36), d(6);
            for (int i = 0; i < 6; ++i) {
                A[size_t(i) * 7] += lambda * std::max(H[i * 7], 1e-9);
                d[size_t(i)] = -g[i];
            }
            if (!resoudreCholesky(A, 6, d)) {
                lambda *= 10;
                continue;
            }
            Vue w2 = v;
            w2.R = rodrigues({d[0], d[1], d[2]}) * v.R;
            w2.t = v.t + V3{d[3], d[4], d[5]};
            const double c1 = coutPose(w2);
            if (c1 < c0) {
                const bool fini = c0 - c1 < 1e-9 * c0;
                v = w2;
                c0 = c1;
                lambda = std::max(1e-9, lambda / 4);
                if (fini)
                    break;
            } else {
                lambda *= 6;
                if (lambda > 1e8)
                    break;
            }
        }
        bons = 0;
        for (size_t k = 0; k < X.size(); ++k) {
            double u, vv;
            garde[k] = projeter(v, f, X[k], u, vv) && std::hypot(u - uv[k].first, vv - uv[k].second) < seuil * (tour == 0 ? 3 : 1);
            bons += garde[k];
        }
    }
    return bons;
}

// matrice essentielle (8 points, RANSAC) entre deux images ; points en coordonnées normalisées
bool essentielle(const std::vector<std::pair<V3, V3>> &c, double seuil, M3 &E, std::vector<char> &internes)
{
    const int n = int(c.size());
    if (n < 12)
        return false;
    auto ajuste = [&](const std::vector<int> &idx, M3 &e) {
        std::vector<double> AtA(81, 0);
        for (const int i : idx) {
            const V3 &a = c[size_t(i)].first, &b = c[size_t(i)].second;
            const double r[9] = {b.x * a.x, b.x * a.y, b.x, b.y * a.x, b.y * a.y, b.y, a.x, a.y, 1};
            for (int p = 0; p < 9; ++p)
                for (int q = 0; q < 9; ++q)
                    AtA[size_t(p) * 9 + q] += r[p] * r[q];
        }
        const std::vector<double> h = noyau(AtA, 9);
        const M3 e0{h[0], h[1], h[2], h[3], h[4], h[5], h[6], h[7], h[8]};
        M3 U, V;
        V3 s;
        svd3(e0, U, s, V);
        const M3 D{1, 0, 0, 0, 1, 0, 0, 0, 0};
        e = U * D * transposee(V);
    };
    auto sampson = [&](const M3 &e, int i) {
        const V3 &a = c[size_t(i)].first, &b = c[size_t(i)].second;
        const V3 Ea = e * a, Etb = transposee(e) * b;
        const double num = scal(b, Ea);
        const double den = Ea.x * Ea.x + Ea.y * Ea.y + Etb.x * Etb.x + Etb.y * Etb.y;
        return den > 1e-300 ? num * num / den : 1e300;
    };
    std::mt19937 rng(12345);
    int meilleur = -1;
    M3 eb{};
    const double s2 = seuil * seuil;
    for (int it = 0; it < 400; ++it) {
        std::vector<int> idx;
        while (idx.size() < 8) {
            const int k = int(rng() % uint32_t(n));
            if (std::find(idx.begin(), idx.end(), k) == idx.end())
                idx.push_back(k);
        }
        M3 e;
        ajuste(idx, e);
        int nb = 0;
        for (int i = 0; i < n; ++i)
            nb += sampson(e, i) < s2;
        if (nb > meilleur) {
            meilleur = nb;
            eb = e;
        }
    }
    for (int tour = 0; tour < 2; ++tour) {
        std::vector<int> idx;
        for (int i = 0; i < n; ++i)
            if (sampson(eb, i) < s2)
                idx.push_back(i);
        if (idx.size() < 8)
            return false;
        ajuste(idx, eb);
    }
    E = eb;
    internes.assign(size_t(n), 0);
    int nb = 0;
    for (int i = 0; i < n; ++i)
        nb += internes[size_t(i)] = sampson(E, i) < s2;
    return nb >= 12;
}

struct Reconstruction {
    std::vector<Vue> vues;       // par image clé
    std::vector<V3> X;           // par piste
    std::vector<char> actif;
    double f = 0;
    double erreur = 1e9;
    int resolues = 0;
    bool ok = false;
};

double erreurMoyenne(const Probleme &P)
{
    double s = 0;
    int n = 0;
    for (const Obs &o : P.obs) {
        if (!P.pointActif[size_t(o.pt)] || !P.vues[size_t(o.cam)].ok)
            continue;
        double u, v;
        if (projeter(P.vues[size_t(o.cam)], P.f, P.X[size_t(o.pt)], u, v)) {
            s += std::hypot(u - o.u, v - o.v);
            ++n;
        }
    }
    return n ? s / n : 1e9;
}

// enlève les observations trop loin de leur point ; les points vus moins de deux fois sont oubliés
void nettoyer(Probleme &P, double seuil)
{
    std::vector<Obs> garde;
    std::vector<int> vues(P.X.size(), 0);
    for (const Obs &o : P.obs) {
        if (!P.pointActif[size_t(o.pt)]) {
            garde.push_back(o);                  // point pas encore placé : ses observations serviront plus tard
            continue;
        }
        double u, v;
        if (P.vues[size_t(o.cam)].ok && projeter(P.vues[size_t(o.cam)], P.f, P.X[size_t(o.pt)], u, v) &&
            std::hypot(u - o.u, v - o.v) < seuil) {
            garde.push_back(o);
            ++vues[size_t(o.pt)];
        } else if (!P.vues[size_t(o.cam)].ok) {
            garde.push_back(o);
        }
    }
    P.obs = std::move(garde);
    for (size_t p = 0; p < P.X.size(); ++p)
        if (vues[p] < 2)
            P.pointActif[p] = 0;
}

Reconstruction reconstruire(const Pistes &ps, const std::vector<int> &cles, double f, bool focaleLibre)
{
    Reconstruction R;
    const int nk = int(cles.size()), np = int(ps.x.size());
    Probleme P;
    P.f = f;
    P.vues.assign(size_t(nk), Vue{});
    P.vueFixe.assign(size_t(nk), 0);
    P.X.assign(size_t(np), V3{});
    P.pointActif.assign(size_t(np), 0);
    for (int p = 0; p < np; ++p)
        for (int k = 0; k < nk; ++k)
            if (ps.a(p, cles[size_t(k)]))
                P.obs.push_back({k, p, ps.x[size_t(p)][size_t(cles[size_t(k)])], ps.y[size_t(p)][size_t(cles[size_t(k)])]});
    auto obsDe = [&](int p, int k, double &u, double &v) {
        if (!ps.a(p, cles[size_t(k)]))
            return false;
        u = ps.x[size_t(p)][size_t(cles[size_t(k)])];
        v = ps.y[size_t(p)][size_t(cles[size_t(k)])];
        return true;
    };
    // paire de départ : la première image clé et une suivante assez éloignée (angle entre les rayons)
    int j0 = -1;
    Vue v1;
    std::vector<V3> X1(static_cast<size_t>(np));
    std::vector<char> a1(size_t(np), 0);
    int meilleurs = 0;
    for (int j = 1; j < std::min(nk, 14); ++j) {
        std::vector<std::pair<V3, V3>> c;
        std::vector<int> qui;
        for (int p = 0; p < np; ++p) {
            double u0, w0, u1, w1;
            if (obsDe(p, 0, u0, w0) && obsDe(p, j, u1, w1)) {
                c.push_back({{u0 / f, w0 / f, 1}, {u1 / f, w1 / f, 1}});
                qui.push_back(p);
            }
        }
        M3 E;
        std::vector<char> in;
        if (!essentielle(c, 1.5 / f, E, in))
            continue;
        M3 U, V;
        V3 s;
        svd3(E, U, s, V);
        const M3 W{0, -1, 0, 1, 0, 0, 0, 0, 1};
        const M3 Ra = U * W * transposee(V), Rb = U * transposee(W) * transposee(V);
        const V3 u3{U[2], U[5], U[8]};
        Vue cand[4];
        cand[0].R = Ra; cand[0].t = u3;
        cand[1].R = Ra; cand[1].t = u3 * -1;
        cand[2].R = Rb; cand[2].t = u3;
        cand[3].R = Rb; cand[3].t = u3 * -1;
        Vue v0;
        v0.ok = true;
        int best = -1, bestN = -1;
        for (int q = 0; q < 4; ++q) {
            cand[q].ok = true;
            int n = 0;
            for (size_t i = 0; i < c.size(); ++i) {
                if (!in[i])
                    continue;
                V3 X;
                const std::vector<const Vue *> vv{&v0, &cand[q]};
                if (trianguler(vv, {{c[i].first.x * f, c[i].first.y * f}, {c[i].second.x * f, c[i].second.y * f}}, f, X))
                    ++n;
            }
            if (n > bestN) {
                bestN = n;
                best = q;
            }
        }
        if (best < 0)
            continue;
        // points triangulés avec un angle suffisant
        std::vector<V3> Xj(static_cast<size_t>(np));
        std::vector<char> aj(size_t(np), 0);
        std::vector<double> angles;
        int bons = 0;
        for (size_t i = 0; i < c.size(); ++i) {
            if (!in[i])
                continue;
            V3 X;
            const std::vector<const Vue *> vv{&v0, &cand[best]};
            if (!trianguler(vv, {{c[i].first.x * f, c[i].first.y * f}, {c[i].second.x * f, c[i].second.y * f}}, f, X))
                continue;
            const double an = angleRayons(vv, X);
            angles.push_back(an);
            double u, w;
            if (an > 1.0 && projeter(cand[best], f, X, u, w) && std::hypot(u - c[i].second.x * f, w - c[i].second.y * f) < 2.5) {
                Xj[size_t(qui[i])] = X;
                aj[size_t(qui[i])] = 1;
                ++bons;
            }
        }
        if (angles.empty())
            continue;
        std::nth_element(angles.begin(), angles.begin() + angles.size() / 2, angles.end());
        const double med = angles[angles.size() / 2];
        if (bons >= 30 && (bons > meilleurs || med >= 4)) {
            meilleurs = bons;
            j0 = j;
            v1 = cand[best];
            X1 = Xj;
            a1 = aj;
            if (med >= 4 && bons >= 60)
                break;
        }
    }
    if (j0 < 0)
        return R;
    P.vues[0].ok = true;
    P.vueFixe[0] = 1;
    P.vues[size_t(j0)] = v1;
    P.X = X1;
    P.pointActif = a1;
    ajuster(P, 15);
    nettoyer(P, 4);

    // les autres images clés, de proche en proche
    std::vector<int> ordre;
    for (int k = 1; k < j0; ++k)
        ordre.push_back(k);
    for (int k = j0 + 1; k < nk; ++k)
        ordre.push_back(k);
    int depuisAjustement = 0;
    for (const int k : ordre) {
        // départ : l'image clé résolue la plus proche
        int voisin = -1;
        for (int d = 1; d < nk && voisin < 0; ++d) {
            if (k - d >= 0 && P.vues[size_t(k - d)].ok)
                voisin = k - d;
            else if (k + d < nk && P.vues[size_t(k + d)].ok)
                voisin = k + d;
        }
        Vue v = P.vues[size_t(voisin)];
        std::vector<V3> Xs;
        std::vector<std::pair<double, double>> uv;
        for (int p = 0; p < np; ++p) {
            double u, w;
            if (P.pointActif[size_t(p)] && obsDe(p, k, u, w)) {
                Xs.push_back(P.X[size_t(p)]);
                uv.push_back({u, w});
            }
        }
        const bool dbg = qEnvironmentVariableIsSet("PIXANE_DEBUG_CAMERA");
        if (dbg) {
            int n = 0;
            for (const char a : P.pointActif)
                n += a;
            std::fprintf(stderr, "    cle %d (image %d) : %d points vus sur %d actifs\n", k, cles[size_t(k)], int(Xs.size()), n);
        }
        if (Xs.size() < 12)
            break;                               // chaîne coupée : la suite ne peut pas être placée
        const int bons = placer(v, P.f, Xs, uv);
        if (dbg)
            std::fprintf(stderr, "      placee : %d bons\n", bons);
        if (bons < 10)
            break;
        v.ok = true;
        P.vues[size_t(k)] = v;
        // nouveaux points : pistes vues dans au moins deux images clés résolues
        for (int p = 0; p < np; ++p) {
            if (P.pointActif[size_t(p)])
                continue;
            std::vector<const Vue *> vv;
            std::vector<std::pair<double, double>> o;
            for (int q = 0; q < nk; ++q) {
                double u, w;
                if (P.vues[size_t(q)].ok && obsDe(p, q, u, w)) {
                    vv.push_back(&P.vues[size_t(q)]);
                    o.push_back({u, w});
                }
            }
            if (vv.size() < 2)
                continue;
            V3 X;
            if (!trianguler(vv, o, P.f, X) || angleRayons(vv, X) < 1.5)
                continue;
            bool bien = true;
            for (size_t i = 0; i < vv.size() && bien; ++i) {
                double u, w;
                bien = projeter(*vv[i], P.f, X, u, w) && std::hypot(u - o[i].first, w - o[i].second) < 3;
            }
            if (bien) {
                P.X[size_t(p)] = X;
                P.pointActif[size_t(p)] = 1;
            }
        }
        if (++depuisAjustement >= 3) {
            ajuster(P, 8);
            nettoyer(P, 4);
            depuisAjustement = 0;
        }
    }
    P.focaleLibre = false;
    ajuster(P, 20);
    nettoyer(P, 3);
    if (focaleLibre) {
        P.focaleLibre = true;
        const double f0 = P.f;
        ajuster(P, 25);
        if (P.f < f0 * 0.4 || P.f > f0 * 2.5) {   // focale partie trop loin : mal déterminée
            P.f = f0;
            P.focaleLibre = false;
            ajuster(P, 10);
        }
        nettoyer(P, 2.5);
        ajuster(P, 10);
    }
    if (qEnvironmentVariableIsSet("PIXANE_DEBUG_CAMERA")) {
        int n = 0, r = 0;
        for (const char a : P.pointActif)
            n += a;
        for (const Vue &v : P.vues)
            r += v.ok;
        std::fprintf(stderr, "  [camera] f essai %.0f -> %.0f ; cles %d, resolues %d, depart 0-%d ; points %d ; erreur %.3f\n", f, P.f, nk, r,
                     j0, n, erreurMoyenne(P));
    }
    R.vues = P.vues;
    R.X = P.X;
    R.actif = P.pointActif;
    R.f = P.f;
    R.erreur = erreurMoyenne(P);
    for (const Vue &v : P.vues)
        R.resolues += v.ok;
    R.ok = R.resolues >= std::min(nk, 2);
    return R;
}

// caméra qui tourne sur place : rotation de chaque image (Kabsch sur les directions des points), focale essayée
struct Rotations {
    std::vector<M3> R;   // monde → caméra, par image
    double erreur = 1e9;
};

M3 kabsch(const std::vector<std::pair<V3, V3>> &c, const std::vector<char> &garde)
{
    // R tel que b ≈ R a
    M3 H{};
    for (size_t i = 0; i < c.size(); ++i) {
        if (!garde[i])
            continue;
        const V3 &a = c[i].first, &b = c[i].second;
        const double av[3] = {a.x, a.y, a.z}, bv[3] = {b.x, b.y, b.z};
        for (int p = 0; p < 3; ++p)
            for (int q = 0; q < 3; ++q)
                H[size_t(p) * 3 + q] += bv[p] * av[q];
    }
    M3 U, V;
    V3 s;
    svd3(H, U, s, V);
    M3 Rr = U * transposee(V);
    if (det(Rr) < 0) {
        const M3 D{1, 0, 0, 0, 1, 0, 0, 0, -1};
        Rr = U * D * transposee(V);
    }
    return Rr;
}

V3 direction(double u, double v, double f)
{
    const V3 d{u / f, v / f, 1};
    return d * (1 / norme(d));
}

Rotations rotations(const Pistes &ps, double f)
{
    Rotations r;
    r.R.assign(size_t(ps.images), identite());
    double somme = 0;
    int n = 0;
    for (int i = 1; i < ps.images; ++i) {
        std::vector<std::pair<V3, V3>> c;
        for (size_t p = 0; p < ps.x.size(); ++p)
            if (ps.a(int(p), i - 1) && ps.a(int(p), i))
                c.push_back({direction(ps.x[p][size_t(i - 1)], ps.y[p][size_t(i - 1)], f), direction(ps.x[p][size_t(i)], ps.y[p][size_t(i)], f)});
        if (c.size() < 6) {
            r.R[size_t(i)] = r.R[size_t(i - 1)];
            continue;
        }
        std::vector<char> garde(c.size(), 1);
        M3 rel = identite();
        for (int tour = 0; tour < 3; ++tour) {
            rel = kabsch(c, garde);
            for (size_t k = 0; k < c.size(); ++k) {
                const V3 q = rel * c[k].first;
                garde[k] = std::hypot(f * (q.x / q.z - c[k].second.x / c[k].second.z), f * (q.y / q.z - c[k].second.y / c[k].second.z)) < (tour ? 2.0 : 6.0);
            }
        }
        for (size_t k = 0; k < c.size(); ++k)
            if (garde[k]) {
                const V3 q = rel * c[k].first;
                somme += std::hypot(f * (q.x / q.z - c[k].second.x / c[k].second.z), f * (q.y / q.z - c[k].second.y / c[k].second.z));
                ++n;
            }
        r.R[size_t(i)] = rel * r.R[size_t(i - 1)];
    }
    r.erreur = n ? somme / n : 1e9;
    return r;
}

} // namespace

// ---------------------------------------------------------------- interface

bool projeterPose(const PoseCamera &pose, double focale, QSize taille, const QVector3D &p, QPointF *ecran)
{
    const M3 R = pose.R;
    const V3 d{p.x() - pose.C[0], p.y() - pose.C[1], p.z() - pose.C[2]};
    const V3 c = transposee(R) * d;
    if (c.z <= 1e-9)
        return false;
    *ecran = QPointF(taille.width() / 2.0 + focale * c.x / c.z, taille.height() / 2.0 + focale * c.y / c.z);
    return true;
}

void anglesDepuis(const std::array<double, 9> &R, double *x, double *y, double *z)
{
    // R = Rz(a) Ry(b) Rx(c) : R20 = −sin b, R21 = cos b sin c, R22 = cos b cos c, R10 = cos b sin a, R00 = cos b cos a
    const double sb = std::clamp(-R[6], -1.0, 1.0);
    const double b = std::asin(sb);
    double a, c;
    if (std::abs(sb) < 0.99999) {
        c = std::atan2(R[7], R[8]);
        a = std::atan2(R[3], R[0]);
    } else {   // blocage de cardan : tout sur a
        c = 0;
        a = std::atan2(-R[1], R[4]);
    }
    *x = c * 180 / M_PI;
    *y = b * 180 / M_PI;
    *z = a * 180 / M_PI;
}

CameraSuivie suivreCamera(const ImageSuivie &image, double t0, double t1, double pas, const ReglagesSuiviCamera &reg,
                          const AvanceSuivi &avance)
{
    CameraSuivie cs;
    if (pas <= 0 || t1 <= t0) {
        cs.probleme = QCoreApplication::translate("motion", N_("Durée trop courte."));
        return cs;
    }
    const int F = int(std::floor((t1 - t0) / pas + 1e-6)) + 1;
    if (F < 6) {
        cs.probleme = QCoreApplication::translate("motion", N_("Il faut au moins 6 images."));
        return cs;
    }
    const int total = F + F / 3 + 10;
    // ---- 1. suivi des points
    QImage im0 = image(t0);
    if (im0.isNull()) {
        cs.probleme = QCoreApplication::translate("motion", N_("Image de la vidéo illisible."));
        return cs;
    }
    cs.taille = im0.size();
    const double reduction = std::min(1.0, 960.0 / std::max(im0.width(), im0.height() * 16 / 9));
    const double cx = im0.width() / 2.0, cy = im0.height() / 2.0;
    Pistes ps;
    ps.images = F;
    std::vector<int> actives;
    std::vector<float> ax, ay;     // positions dans l'image réduite des pistes actives
    Pyr avant = pyramide(im0, reduction);
    auto nouvelles = [&](const Pyr &p, int i) {
        std::vector<QPointF> deja;
        for (size_t k = 0; k < actives.size(); ++k)
            deja.emplace_back(ax[k], ay[k]);
        const int manque = reg.points - int(actives.size());
        if (manque < reg.points / 4)
            return;
        for (const QPointF &q : coins(p[0], manque, deja)) {
            ps.x.emplace_back(size_t(F), std::numeric_limits<float>::quiet_NaN());
            ps.y.emplace_back(size_t(F), std::numeric_limits<float>::quiet_NaN());
            const int id = int(ps.x.size()) - 1;
            ps.x.back()[size_t(i)] = float(q.x() / reduction - cx);
            ps.y.back()[size_t(i)] = float(q.y() / reduction - cy);
            actives.push_back(id);
            ax.push_back(float(q.x()));
            ay.push_back(float(q.y()));
        }
    };
    nouvelles(avant, 0);
    for (int i = 1; i < F; ++i) {
        if (avance && !avance(i, total)) {
            cs.interrompu = true;
            return cs;
        }
        const QImage im = image(t0 + i * pas);
        if (im.isNull() || im.size() != cs.taille) {
            ps.images = i;
            break;
        }
        const Pyr apres = pyramide(im, reduction);
        std::vector<char> garde(actives.size(), 0);
        std::vector<float> nx(actives.size()), ny(actives.size());
        std::vector<int> idx(actives.size());
        std::iota(idx.begin(), idx.end(), 0);
        std::for_each(std::execution::par, idx.begin(), idx.end(), [&](int k) {
            float bx = ax[size_t(k)], by = ay[size_t(k)];
            if (!lk(avant, apres, ax[size_t(k)], ay[size_t(k)], bx, by))
                return;
            float rx = ax[size_t(k)], ry = ay[size_t(k)];   // retour : doit revenir au départ
            if (!lk(apres, avant, bx, by, rx, ry) || std::hypot(rx - ax[size_t(k)], ry - ay[size_t(k)]) > 1.0f)
                return;
            nx[size_t(k)] = bx;
            ny[size_t(k)] = by;
            garde[size_t(k)] = 1;
        });
        std::vector<int> a2;
        std::vector<float> x2, y2;
        for (size_t k = 0; k < actives.size(); ++k)
            if (garde[k]) {
                a2.push_back(actives[k]);
                x2.push_back(nx[k]);
                y2.push_back(ny[k]);
                ps.x[size_t(actives[k])][size_t(i)] = float(nx[k] / reduction - cx);
                ps.y[size_t(actives[k])][size_t(i)] = float(ny[k] / reduction - cy);
            }
        actives = a2;
        ax = x2;
        ay = y2;
        nouvelles(apres, i);
        avant = apres;
    }
    const int nf = ps.images;
    cs.pistes = int(ps.x.size());
    if (qEnvironmentVariableIsSet("PIXANE_DEBUG_CAMERA")) {
        std::vector<int> l;
        for (size_t p = 0; p < ps.x.size(); ++p) {
            int n = 0;
            for (int i = 0; i < nf; ++i)
                n += ps.a(int(p), i);
            l.push_back(n);
        }
        std::sort(l.begin(), l.end());
        std::fprintf(stderr, "  [camera] %d images, %d pistes, longueur médiane %d, 90 %% : %d\n", nf, int(l.size()), l[l.size() / 2],
                     l[l.size() * 9 / 10]);
    }
    // pistes trop courtes : oubliées
    {
        Pistes q;
        q.images = nf;
        for (size_t p = 0; p < ps.x.size(); ++p) {
            int n = 0;
            for (int i = 0; i < nf; ++i)
                n += ps.a(int(p), i);
            if (n >= 4) {
                q.x.push_back(ps.x[p]);
                q.y.push_back(ps.y[p]);
            }
        }
        ps = std::move(q);
    }
    if (ps.x.size() < 20) {
        cs.probleme = QCoreApplication::translate("motion", N_("Pas assez de détails à suivre dans la vidéo."));
        return cs;
    }
    // ---- 2. images clés : quand les points ont assez bougé, ou que beaucoup ont disparu
    std::vector<int> cles{0};
    const double W = cs.taille.width();
    {
        int der = 0;
        for (int i = 1; i < nf; ++i) {
            std::vector<double> dep;
            int communs = 0, avantN = 0;
            for (size_t p = 0; p < ps.x.size(); ++p) {
                avantN += ps.a(int(p), der);
                if (ps.a(int(p), der) && ps.a(int(p), i)) {
                    ++communs;
                    dep.push_back(std::hypot(ps.x[p][size_t(i)] - ps.x[p][size_t(der)], ps.y[p][size_t(i)] - ps.y[p][size_t(der)]));
                }
            }
            double med = 0;
            if (!dep.empty()) {
                std::nth_element(dep.begin(), dep.begin() + dep.size() / 2, dep.end());
                med = dep[dep.size() / 2];
            }
            if (med > W * 0.035 || communs < avantN * 0.6 || i - der >= 10) {
                cles.push_back(i);
                der = i;
            }
        }
        if (cles.back() != nf - 1)
            cles.push_back(nf - 1);
    }
    if (avance && !avance(nf + 2, total)) {
        cs.interrompu = true;
        return cs;
    }
    // ---- 3. reconstruction, focale essayée (ou choisie)
    std::vector<double> focales;
    if (reg.champ > 1)
        focales.push_back(W / 2 / std::tan(reg.champ * M_PI / 360));
    else
        for (const double champ : {30.0, 42.0, 55.0, 68.0, 85.0})
            focales.push_back(W / 2 / std::tan(champ * M_PI / 360));
    Reconstruction meilleure;
    int fait = 0;
    for (const double f : focales) {
        Reconstruction r = reconstruire(ps, cles, f, false);
        if (avance && !avance(nf + 3 + (++fait) * (F / 3) / int(focales.size() + 1), total)) {
            cs.interrompu = true;
            return cs;
        }
        // d'abord le plus d'images clés résolues, puis le plus petit écart
        if (r.ok && (r.resolues > meilleure.resolues || (r.resolues == meilleure.resolues && r.erreur < meilleure.erreur)))
            meilleure = r;
    }
    const bool libre = reg.champ <= 1;
    if (meilleure.ok && libre) {
        Reconstruction r = reconstruire(ps, cles, meilleure.f, true);
        if (r.ok && r.resolues >= meilleure.resolues && r.erreur <= meilleure.erreur * 1.05)
            meilleure = r;
    }
    // panoramique : comparer avec une caméra qui ne fait que tourner
    Rotations rot;
    double frot = focales.front();
    for (const double f : focales) {
        Rotations r = rotations(ps, f);
        if (r.erreur < rot.erreur) {
            rot = r;
            frot = f;
        }
    }
    const bool complet = meilleure.ok && meilleure.resolues >= int(cles.size()) * 0.8 &&
                         !(rot.erreur < 0.6 && rot.erreur < meilleure.erreur * 0.8);
    cs.temps.resize(nf);
    cs.poses.resize(nf);
    for (int i = 0; i < nf; ++i)
        cs.temps[i] = t0 + i * pas;
    std::vector<V3> Xmonde(ps.x.size());
    std::vector<char> Xactif(ps.x.size(), 0);
    std::vector<Vue> vues(static_cast<size_t>(nf));
    double f = 0;
    if (complet) {
        f = meilleure.f;
        for (size_t k = 0; k < cles.size(); ++k)
            vues[size_t(cles[k])] = meilleure.vues[k];
        Xmonde = meilleure.X;
        Xactif = meilleure.actif;
        // chaque image (pas seulement les images clés) : placée d'après les points, en partant de la voisine
        for (int sens : {1, -1})
            for (int i = sens > 0 ? 1 : nf - 2; sens > 0 ? i < nf : i >= 0; i += sens) {
                if (vues[size_t(i)].ok)
                    continue;
                const int voisin = i - sens;
                if (voisin < 0 || voisin >= nf || !vues[size_t(voisin)].ok)
                    continue;
                Vue v = vues[size_t(voisin)];
                std::vector<V3> Xs;
                std::vector<std::pair<double, double>> uv;
                for (size_t p = 0; p < ps.x.size(); ++p)
                    if (Xactif[p] && ps.a(int(p), i)) {
                        Xs.push_back(Xmonde[p]);
                        uv.push_back({ps.x[p][size_t(i)], ps.y[p][size_t(i)]});
                    }
                if (Xs.size() >= 8 && placer(v, f, Xs, uv) >= 6) {
                    v.ok = true;
                    vues[size_t(i)] = v;
                }
            }
    } else {
        cs.rotationSeule = true;
        f = frot;
        for (int i = 0; i < nf; ++i) {
            vues[size_t(i)].R = rot.R[size_t(i)];
            vues[size_t(i)].ok = true;
        }
        // points : à distance 1 dans la direction où on les voit la première fois
        for (size_t p = 0; p < ps.x.size(); ++p)
            for (int i = 0; i < nf; ++i)
                if (ps.a(int(p), i)) {
                    Xmonde[p] = transposee(vues[size_t(i)].R) * direction(ps.x[p][size_t(i)], ps.y[p][size_t(i)], f);
                    Xactif[p] = 1;
                    break;
                }
    }
    if (avance && !avance(total - 1, total)) {
        cs.interrompu = true;
        return cs;
    }
    cs.focale = f;
    int resolues = 0;
    for (int i = 0; i < nf; ++i) {
        const Vue &v = vues[size_t(i)];
        PoseCamera &pc = cs.poses[i];
        pc.ok = v.ok;
        if (!v.ok)
            continue;
        ++resolues;
        pc.R = transposee(v.R);
        const V3 C = transposee(v.R) * (v.t * -1);
        pc.C = {C.x, C.y, C.z};
    }
    // trous (images non placées) : pose de la voisine
    for (int i = 0; i < nf; ++i)
        if (!cs.poses[i].ok)
            for (int d = 1; d < nf; ++d) {
                if (i - d >= 0 && cs.poses[i - d].ok && vues[size_t(i - d)].ok) {
                    cs.poses[i] = cs.poses[i - d];
                    cs.poses[i].ok = false;
                    break;
                }
                if (i + d < nf && cs.poses[i + d].ok && vues[size_t(i + d)].ok) {
                    cs.poses[i] = cs.poses[i + d];
                    cs.poses[i].ok = false;
                    break;
                }
            }
    // points de la scène et écart moyen
    double somme = 0;
    int n = 0;
    for (size_t p = 0; p < ps.x.size(); ++p) {
        if (!Xactif[p])
            continue;
        PointScene sp;
        sp.p = QVector3D(float(Xmonde[p].x), float(Xmonde[p].y), float(Xmonde[p].z));
        double s = 0;
        for (int i = 0; i < nf; ++i) {
            double u, v;
            if (ps.a(int(p), i) && vues[size_t(i)].ok && projeter(vues[size_t(i)], f, Xmonde[p], u, v)) {
                s += std::hypot(u - ps.x[p][size_t(i)], v - ps.y[p][size_t(i)]);
                ++sp.vues;
            }
        }
        if (sp.vues < 2)
            continue;
        sp.erreur = s / sp.vues;
        somme += s;
        n += sp.vues;
        cs.points << sp;
    }
    cs.erreur = n ? somme / n : 0;
    if (resolues < nf * 0.7)
        cs.probleme = QCoreApplication::translate("motion", N_("La caméra n'a pu être retrouvée que sur une partie de la vidéo (%1 images sur %2).")).arg(resolues).arg(nf);
    return cs;
}

QString appliquerCamera(Composition &c, const QString &idVideo, const CameraSuivie &cs, int nuls)
{
    const Calque *video = c.calque(idVideo);
    if (!video || cs.poses.isEmpty() || cs.focale <= 0)
        return {};
    const Calque v = *video;
    // vidéo → composition (calque 2D : échelle et place)
    const QTransform m = Rendu::matrice(c, v, cs.temps.first());
    const double s = std::sqrt(std::abs(m.m11() * m.m22() - m.m12() * m.m21()));
    const double fc = cs.focale * s;
    // échelle du monde : les points à la distance médiane (vus de la première image) tombent à la profondeur 0
    std::vector<double> prof;
    {
        const PoseCamera &p0 = cs.poses.first();
        for (const PointScene &p : cs.points) {
            const V3 d{p.p.x() - p0.C[0], p.p.y() - p0.C[1], p.p.z() - p0.C[2]};
            const V3 q = transposee(p0.R) * d;
            if (q.z > 0)
                prof.push_back(q.z);
        }
    }
    double med = 1;
    if (!prof.empty()) {
        std::nth_element(prof.begin(), prof.begin() + prof.size() / 2, prof.end());
        med = std::max(1e-9, prof[prof.size() / 2]);
    }
    const double sw = fc / med;
    // la première caméra est à la place de la caméra par défaut (centrée, à « zoom » devant le plan 0)
    const M3 R0 = cs.poses.first().R;
    const V3 C0{cs.poses.first().C[0], cs.poses.first().C[1], cs.poses.first().C[2]};
    const V3 o{c.largeur / 2.0, c.hauteur / 2.0, -fc};
    auto versMotion = [&](V3 X) { return o + (transposee(R0) * (X - C0)) * sw; };
    auto rotMotion = [&](const M3 &R) { return transposee(R0) * R; };

    Calque cam = nouveauCalque(Genre::Camera, c);
    cam.nom = QCoreApplication::translate("motion", N_("Caméra suivie"));
    cam.zoom.valeur = {fc};
    cam.entree = v.entree;
    cam.sortie = v.sortie;
    double px = 0, py = 0, pz = 0;
    for (int i = 0; i < cs.poses.size(); ++i) {
        const double t = cs.temps[i];
        const V3 P = versMotion({cs.poses[i].C[0], cs.poses[i].C[1], cs.poses[i].C[2]});
        double ax, ay, az;
        anglesDepuis(rotMotion(cs.poses[i].R), &ax, &ay, &az);
        if (i > 0) {   // angles continus d'une image à l'autre
            auto suite = [](double a, double avant) {
                while (a - avant > 180)
                    a -= 360;
                while (a - avant < -180)
                    a += 360;
                return a;
            };
            ax = suite(ax, px);
            ay = suite(ay, py);
            az = suite(az, pz);
        }
        px = ax;
        py = ay;
        pz = az;
        cam.position.ajouterCle(t, {P.x, P.y});
        cam.position_z.ajouterCle(t, {P.z});
        cam.rotation_x.ajouterCle(t, {ax});
        cam.rotation_y.ajouterCle(t, {ay});
        cam.rotation.ajouterCle(t, {az});
    }
    QVector<Calque> nouveaux;
    nouveaux << cam;
    // points de la scène (Motion), les plus sûrs et bien répartis
    QVector<QPair<double, V3>> pts;
    for (const PointScene &p : cs.points)
        if (p.erreur < std::max(1.5, cs.erreur * 1.5))
            pts << qMakePair(p.vues - p.erreur * 3, versMotion({p.p.x(), p.p.y(), p.p.z()}));
    std::sort(pts.begin(), pts.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    if (!cs.rotationSeule && pts.size() >= 12) {
        // sol : plan qui passe par le plus de points (RANSAC), affiné (plus petite direction de la dispersion)
        V3 centre;
        for (const auto &q : pts)
            centre = centre + q.second;
        centre = centre * (1.0 / pts.size());
        std::vector<double> dist;
        for (const auto &q : pts)
            dist.push_back(norme(q.second - centre));
        std::nth_element(dist.begin(), dist.begin() + dist.size() / 2, dist.end());
        const double seuil = std::max(1e-6, dist[dist.size() / 2] * 0.04);
        std::mt19937 rng(7);
        int meilleur = 0;
        V3 nb, pb;
        for (int it = 0; it < 300; ++it) {
            const V3 a = pts[int(rng() % pts.size())].second, b = pts[int(rng() % pts.size())].second, cc = pts[int(rng() % pts.size())].second;
            V3 nn = vect(b - a, cc - a);
            if (norme(nn) < 1e-12)
                continue;
            nn = nn * (1 / norme(nn));
            int k = 0;
            for (const auto &q : pts)
                k += std::abs(scal(q.second - a, nn)) < seuil;
            if (k > meilleur) {
                meilleur = k;
                nb = nn;
                pb = a;
            }
        }
        if (meilleur >= std::max(10, int(pts.size()) / 5)) {
            std::vector<V3> in;
            V3 g;
            for (const auto &q : pts)
                if (std::abs(scal(q.second - pb, nb)) < seuil) {
                    in.push_back(q.second);
                    g = g + q.second;
                }
            g = g * (1.0 / in.size());
            std::vector<double> cov(9, 0);
            for (const V3 &q : in) {
                const double d[3] = {q.x - g.x, q.y - g.y, q.z - g.z};
                for (int i = 0; i < 3; ++i)
                    for (int j = 0; j < 3; ++j)
                        cov[size_t(i) * 3 + j] += d[i] * d[j];
            }
            const std::vector<double> nn = noyau(cov, 3);
            V3 z{nn[0], nn[1], nn[2]};
            // face avant (−z du calque) tournée vers la première caméra
            const V3 cam0 = versMotion(C0);
            if (scal(z * -1, cam0 - g) < 0)
                z = z * -1;
            V3 x = V3{1, 0, 0} - z * scal(V3{1, 0, 0}, z);
            if (norme(x) < 0.2)
                x = V3{0, 0, 1} - z * scal(V3{0, 0, 1}, z);
            x = x * (1 / norme(x));
            const V3 y = vect(z, x);
            const M3 Rs{x.x, y.x, z.x, x.y, y.y, z.y, x.z, y.z, z.z};
            double ax, ay, az;
            anglesDepuis(Rs, &ax, &ay, &az);
            Calque sol = nouveauCalque(Genre::Nul, c);
            sol.nom = QCoreApplication::translate("motion", N_("Sol (plan de la scène)"));
            sol.trois_d = true;
            sol.ancrage.valeur = {0, 0};
            sol.position.valeur = {g.x, g.y};
            sol.position_z.valeur = {g.z};
            sol.rotation_x.valeur = {ax};
            sol.rotation_y.valeur = {ay};
            sol.rotation.valeur = {az};
            sol.entree = v.entree;
            sol.sortie = v.sortie;
            nouveaux << sol;
        }
    }
    // nuls sur des points bien répartis
    std::vector<V3> choisis;
    double etendue = 0;
    for (const auto &q : pts)
        etendue = std::max(etendue, norme(q.second - pts.first().second));
    for (double ecart = 0.25; ecart > 0.01 && int(choisis.size()) < nuls; ecart /= 2)
        for (const auto &q : pts) {
            if (int(choisis.size()) >= nuls)
                break;
            bool loin = true;
            for (const V3 &c2 : choisis)
                loin &= norme(c2 - q.second) > etendue * ecart;
            if (loin)
                choisis.push_back(q.second);
        }
    int no = 0;
    for (const V3 &p : choisis) {
        Calque nl = nouveauCalque(Genre::Nul, c);
        nl.nom = QCoreApplication::translate("motion", N_("Point suivi %1")).arg(++no);
        nl.trois_d = true;
        nl.ancrage.valeur = {0, 0};
        nl.position.valeur = {p.x, p.y};
        nl.position_z.valeur = {p.z};
        nl.entree = v.entree;
        nl.sortie = v.sortie;
        nouveaux << nl;
    }
    // au-dessus de la vidéo
    const int iv = c.indice(idVideo);
    for (int k = nouveaux.size() - 1; k >= 0; --k)
        c.calques.insert(std::max(0, iv), nouveaux[k]);
    return cam.id;
}

} // namespace motion
