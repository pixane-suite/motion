// Scènes 3D en taches et nuages de points. Voir nuage3d.h.
#include "nuage3d.h"
#include "modele3d.h"

#include <QCoreApplication>
#include <QHash>
#include <QList>
#include <QPainter>
#include <QQuaternion>
#include <QtEndian>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <execution>
#include <numeric>

#include <zlib.h>

#define N_(x) x

namespace motion {

namespace {

constexpr qint64 LIMITE = 25'000'000;    // taches (1 Go en mémoire)
constexpr float SH_C0 = 0.28209479177387814f;

QString tr(const char *s) { return QCoreApplication::translate("motion", s); }

const char *TROP = N_("Cette scène a trop de points (25 millions au plus).");
const char *ABIME = N_("Fichier 3D abîmé ou incomplet.");

uint8_t octet(float x) { return uint8_t(std::clamp(x * 255.f + 0.5f, 0.f, 255.f)); }

// une tache du fichier : écarts types le long de ses axes et rotation (w, x, y, z) ; « retourner » : Y vers le bas et Z vers
// le fond dans le fichier
Tache tache(float x, float y, float z, float sx, float sy, float sz, float w, float a, float b, float c, QRgb couleur, bool retourner)
{
    Tache t;
    const float n = std::sqrt(w * w + a * a + b * b + c * c);
    if (n > 1e-9f) {
        w /= n; a /= n; b /= n; c /= n;
    } else {
        w = 1; a = b = c = 0;
    }
    const float r[3][3] = {{1 - 2 * (b * b + c * c), 2 * (a * b - w * c), 2 * (a * c + w * b)},
                           {2 * (a * b + w * c), 1 - 2 * (a * a + c * c), 2 * (b * c - w * a)},
                           {2 * (a * c - w * b), 2 * (b * c + w * a), 1 - 2 * (a * a + b * b)}};
    const float s[3] = {sx * sx, sy * sy, sz * sz};
    auto cov = [&](int i, int j) { return r[i][0] * r[j][0] * s[0] + r[i][1] * r[j][1] * s[1] + r[i][2] * r[j][2] * s[2]; };
    const float q = retourner ? -1.f : 1.f;
    t.p[0] = x; t.p[1] = q * y; t.p[2] = q * z;
    t.c[0] = cov(0, 0); t.c[1] = q * cov(0, 1); t.c[2] = q * cov(0, 2);
    t.c[3] = cov(1, 1); t.c[4] = cov(1, 2); t.c[5] = cov(2, 2);
    t.couleur = couleur;
    return t;
}

bool bonne(const Tache &t)
{
    for (const float x : t.p)
        if (!std::isfinite(x))
            return false;
    for (const float x : t.c)
        if (!std::isfinite(x))
            return false;
    return qAlpha(t.couleur) > 0;
}

// taches illisibles retirées, puis l'encombrement : le sujet, là où les taches sont les plus serrées. Une scène filmée a
// toujours un décor très étendu et peu détaillé autour ; il est dessiné, mais ne compte pas dans la taille.
void finir(Modele3D *m, bool taches = true)
{
    auto &v = m->taches;
    v.erase(std::remove_if(std::execution::par, v.begin(), v.end(), [](const Tache &t) { return !bonne(t); }), v.end());
    v.shrink_to_fit();
    if (v.empty()) {
        m->erreur = tr(N_("Aucun point à dessiner dans ce fichier."));
        return;
    }
    const size_t pas = std::max<size_t>(1, v.size() / 200000);
    const float part = taches && v.size() > 1000 ? 0.12f : 0.f;
    float bas[3], haut[3];
    for (int a = 0; a < 3; ++a) {
        std::vector<float> x;
        x.reserve(v.size() / pas + 1);
        for (size_t i = 0; i < v.size(); i += pas)
            x.push_back(v[i].p[a]);
        std::sort(x.begin(), x.end());
        bas[a] = x[size_t(part * float(x.size() - 1))];
        haut[a] = x[size_t((1 - part) * float(x.size() - 1))];
    }
    m->min = {bas[0], bas[1], bas[2]};
    m->max = {haut[0], haut[1], haut[2]};
}

QByteArray degzipper(const QByteArray &z)
{
    QByteArray r;
    z_stream s{};
    if (inflateInit2(&s, 15 + 32) != Z_OK)
        return {};
    const qint64 maxi = 4LL << 30;
    qint64 lu = 0, ecrit = 0;
    int e = Z_OK;
    while (e == Z_OK && ecrit < maxi) {
        if (s.avail_in == 0 && lu < z.size()) {
            const qint64 n = std::min<qint64>(z.size() - lu, 1 << 30);
            s.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(z.constData() + lu));
            s.avail_in = uInt(n);
            lu += n;
        }
        if (r.size() - ecrit < (1 << 20))
            r.resize(std::max<qint64>(z.size() * 2 + (1 << 22), r.size() + r.size() / 2));
        const qint64 place = std::min<qint64>(r.size() - ecrit, 1 << 30);
        s.next_out = reinterpret_cast<Bytef *>(r.data() + ecrit);
        s.avail_out = uInt(place);
        e = inflate(&s, Z_NO_FLUSH);
        ecrit += place - s.avail_out;
    }
    inflateEnd(&s);
    if (e != Z_STREAM_END)
        return {};
    r.resize(ecrit);
    return r;
}

float demi(quint16 h)
{
    const int s = h >> 15, e = (h >> 10) & 31, f = h & 1023;
    const float v = e == 0 ? std::ldexp(float(f), -24) : e == 31 ? NAN : std::ldexp(float(f + 1024), e - 25);
    return s ? -v : v;
}

template <class F> void enParallele(size_t n, F f)   // f(début, fin) par paquets
{
    const size_t paquet = 16384, nb = (n + paquet - 1) / paquet;
    std::vector<size_t> l(nb);
    std::iota(l.begin(), l.end(), size_t(0));
    std::for_each(std::execution::par, l.begin(), l.end(), [&](size_t k) { f(k * paquet, std::min(n, (k + 1) * paquet)); });
}

// ---------- .ply ----------

struct ColonnePly {
    QByteArray nom;
    int type = 0;                        // 0 i8, 1 u8, 2 i16, 3 u16, 4 i32, 5 u32, 6 f32, 7 f64
    int typeNombre = -1;                 // liste : type du nombre d'éléments
    int decalage = 0;
};
struct ElementPly {
    QByteArray nom;
    qint64 nb = 0;
    QList<ColonnePly> colonnes;
    int pas = 0;                         // octets par ligne (sans liste)
    bool liste = false;
    int rang(const char *n) const
    {
        for (int i = 0; i < colonnes.size(); ++i)
            if (colonnes[i].nom == n)
                return i;
        return -1;
    }
};
constexpr int TAILLES[8] = {1, 1, 2, 2, 4, 4, 4, 8};

double valeurPly(const uchar *d, int type, bool gros)
{
    switch (type) {
    case 0: return qint8(*d);
    case 1: return *d;
    case 2: return gros ? qFromBigEndian<qint16>(d) : qFromLittleEndian<qint16>(d);
    case 3: return gros ? qFromBigEndian<quint16>(d) : qFromLittleEndian<quint16>(d);
    case 4: return gros ? qFromBigEndian<qint32>(d) : qFromLittleEndian<qint32>(d);
    case 5: return gros ? qFromBigEndian<quint32>(d) : qFromLittleEndian<quint32>(d);
    case 6: return gros ? qFromBigEndian<float>(d) : qFromLittleEndian<float>(d);
    default: return gros ? qFromBigEndian<double>(d) : qFromLittleEndian<double>(d);
    }
}

int typePly(const QByteArray &t)
{
    static const QHash<QByteArray, int> l = {{"char", 0}, {"int8", 0}, {"uchar", 1}, {"uint8", 1}, {"short", 2}, {"int16", 2},
                                             {"ushort", 3}, {"uint16", 3}, {"int", 4}, {"int32", 4}, {"uint", 5}, {"uint32", 5},
                                             {"float", 6}, {"float32", 6}, {"double", 7}, {"float64", 7}};
    return l.value(t, -1);
}

} // namespace

void lireSplat(const QByteArray &tout, Modele3D *m)
{
    // 32 octets par tache : centre (3 f32), écarts types (3 f32), couleur RVBA, rotation (4 octets, w d'abord)
    const qint64 n = tout.size() / 32;
    if (n <= 0 || tout.size() % 32) {
        m->erreur = tr(ABIME);
        return;
    }
    if (n > LIMITE) {
        m->erreur = tr(TROP);
        return;
    }
    m->taches.resize(size_t(n));
    const uchar *d = reinterpret_cast<const uchar *>(tout.constData());
    enParallele(size_t(n), [&](size_t a, size_t b) {
        for (size_t i = a; i < b; ++i) {
            const uchar *o = d + i * 32;
            float f[6];
            std::memcpy(f, o, 24);
            auto q = [&](int k) { return (float(o[28 + k]) - 128.f) / 128.f; };
            m->taches[i] = tache(f[0], f[1], f[2], f[3], f[4], f[5], q(0), q(1), q(2), q(3), qRgba(o[24], o[25], o[26], o[27]), true);
        }
    });
    finir(m);
}

void lireSpz(const QByteArray &fichier, Modele3D *m)
{
    if (fichier.startsWith("NGSP")) {    // version 4 : flux zstd
        m->erreur = tr(N_("Ce fichier .spz est d'une version trop récente (4). Enregistrez la scène en .ply ou en .splat."));
        return;
    }
    const QByteArray t = degzipper(fichier);
    const uchar *d = reinterpret_cast<const uchar *>(t.constData());
    if (t.size() < 16 || !t.startsWith("NGSP")) {
        m->erreur = tr(ABIME);
        return;
    }
    const quint32 version = qFromLittleEndian<quint32>(d + 4);
    const qint64 n = qFromLittleEndian<quint32>(d + 8);
    const int fraction = d[13];
    if (version < 1 || version > 3 || fraction > 23) {
        m->erreur = tr(N_("Version de fichier .spz inconnue. Enregistrez la scène en .ply ou en .splat."));
        return;
    }
    if (n > LIMITE) {
        m->erreur = tr(TROP);
        return;
    }
    const int op = version == 1 ? 6 : 9, or_ = version == 3 ? 4 : 3;
    if (n <= 0 || t.size() < 16 + n * (op + 1 + 3 + 3 + or_)) {
        m->erreur = tr(ABIME);
        return;
    }
    const uchar *pos = d + 16, *alpha = pos + n * op, *coul = alpha + n, *ech = coul + n * 3, *rot = ech + n * 3;
    const float unite = 1.f / float(1 << fraction);
    m->taches.resize(size_t(n));
    enParallele(size_t(n), [&](size_t a, size_t b) {
        for (size_t i = a; i < b; ++i) {
            float p[3], s[3], c[3];
            for (int k = 0; k < 3; ++k) {
                if (version == 1) {
                    p[k] = demi(qFromLittleEndian<quint16>(pos + i * 6 + k * 2));
                } else {
                    const uchar *o = pos + i * 9 + k * 3;
                    const qint32 v = qint32((quint32(o[0]) << 8) | (quint32(o[1]) << 16) | (quint32(o[2]) << 24)) >> 8;
                    p[k] = float(v) * unite;
                }
                s[k] = std::exp(ech[i * 3 + k] / 16.f - 10.f);
                c[k] = 0.5f + SH_C0 * ((coul[i * 3 + k] / 255.f - 0.5f) / 0.15f);
            }
            float q[4];                  // x, y, z, w
            if (version == 3) {          // les trois plus petites, 10 bits chacune ; la plus grande se déduit
                quint32 v = qFromLittleEndian<quint32>(rot + i * 4);
                const int grand = int(v >> 30);
                float somme = 0;
                for (int k = 3; k >= 0; --k) {
                    if (k == grand)
                        continue;
                    const float x = 0.70710678f * float(v & 511) / 511.f;
                    q[k] = (v >> 9) & 1 ? -x : x;
                    somme += x * x;
                    v >>= 10;
                }
                q[grand] = std::sqrt(std::max(0.f, 1 - somme));
            } else {
                float somme = 0;
                for (int k = 0; k < 3; ++k) {
                    q[k] = rot[i * 3 + k] / 127.5f - 1;
                    somme += q[k] * q[k];
                }
                q[3] = std::sqrt(std::max(0.f, 1 - somme));
            }
            m->taches[i] = tache(p[0], p[1], p[2], s[0], s[1], s[2], q[3], q[0], q[1], q[2],
                                 qRgba(octet(c[0]), octet(c[1]), octet(c[2]), alpha[i]), false);   // déjà Y vers le haut
        }
    });
    finir(m);
}

void lirePly(const QByteArray &tout, Modele3D *m)
{
    // en-tête
    QList<ElementPly> elements;
    int genre = -1;                      // 0 texte, 1 petit-boutiste, 2 gros-boutiste
    qint64 pos = 0;
    bool fini = false;
    m->erreur = tr(ABIME);
    for (int l = 0; l < 2000 && !fini; ++l) {
        const qint64 f = tout.indexOf('\n', pos);
        if (f < 0)
            return;
        const QByteArray ligne = tout.mid(pos, f - pos).simplified();
        pos = f + 1;
        const QList<QByteArray> mots = ligne.split(' ');
        if (l == 0 && ligne != "ply")
            return;
        if (mots[0] == "format" && mots.size() > 1)
            genre = mots[1] == "ascii" ? 0 : mots[1] == "binary_little_endian" ? 1 : mots[1] == "binary_big_endian" ? 2 : -1;
        else if (mots[0] == "element" && mots.size() > 2) {
            ElementPly e;
            e.nom = mots[1];
            e.nb = mots[2].toLongLong();
            if (e.nb < 0 || e.nb > (1LL << 31))
                return;
            elements << e;
        } else if (mots[0] == "property" && !elements.isEmpty()) {
            ElementPly &e = elements.last();
            ColonnePly c;
            if (mots.value(1) == "list") {
                c.typeNombre = typePly(mots.value(2));
                c.type = typePly(mots.value(3));
                c.nom = mots.value(4);
                e.liste = true;
                if (c.typeNombre < 0)
                    return;
            } else {
                c.type = typePly(mots.value(1));
                c.nom = mots.value(2);
            }
            if (c.type < 0)
                return;
            c.decalage = e.pas;
            e.pas += TAILLES[c.type];
            e.colonnes << c;
        } else if (mots[0] == "end_header") {
            fini = true;
        }
    }
    if (!fini || genre < 0)
        return;

    // données : chaque élément sans liste devient des octets lisibles (le texte est traduit en f64)
    const uchar *d = reinterpret_cast<const uchar *>(tout.constData());
    QHash<QByteArray, QByteArray> convertis;
    QHash<QByteArray, const uchar *> debuts;
    QHash<QByteArray, int> rangs;
    QVector<quint32> triangles;
    const char *c = tout.constData() + pos, *finTexte = tout.constData() + tout.size();
    auto nombre = [&](double *v) {
        while (c < finTexte && (*c == ' ' || *c == '\n' || *c == '\r' || *c == '\t'))
            ++c;
        const char *a = c;
        while (c < finTexte && *c != ' ' && *c != '\n' && *c != '\r' && *c != '\t')
            ++c;
        bool ok = false;
        *v = QByteArray::fromRawData(a, c - a).toDouble(&ok);
        return ok || (c > a && (*a == 'n' || *a == 'i' || *a == '-'));
    };
    for (int r = 0; r < elements.size(); ++r) {
        ElementPly &e = elements[r];
        rangs[e.nom] = r;
        if (e.liste) {
            const bool faces = e.nom == "face" || e.nom == "tristrips";
            QVector<quint32> ind;
            for (qint64 i = 0; i < e.nb; ++i)
                for (const ColonnePly &k : std::as_const(e.colonnes)) {
                    double nb = 1;
                    if (k.typeNombre >= 0) {
                        if (genre == 0) {
                            if (!nombre(&nb))
                                return;
                        } else {
                            if (pos + TAILLES[k.typeNombre] > tout.size())
                                return;
                            nb = valeurPly(d + pos, k.typeNombre, genre == 2);
                            pos += TAILLES[k.typeNombre];
                        }
                    }
                    if (nb < 0 || nb > 1e7)
                        return;
                    const bool prendre = faces && k.typeNombre >= 0 && (k.nom == "vertex_indices" || k.nom == "vertex_index");
                    ind.clear();
                    for (int j = 0; j < int(nb); ++j) {
                        double v;
                        if (genre == 0) {
                            if (!nombre(&v))
                                return;
                        } else {
                            if (pos + TAILLES[k.type] > tout.size())
                                return;
                            v = valeurPly(d + pos, k.type, genre == 2);
                            pos += TAILLES[k.type];
                        }
                        if (prendre)
                            ind << quint32(std::max(0.0, v));
                    }
                    for (int j = 2; prendre && j < ind.size(); ++j)
                        triangles << ind[0] << ind[j - 1] << ind[j];
                }
            continue;
        }
        if (genre == 0) {
            const int nc = int(e.colonnes.size());
            if (e.nb * nc > (1LL << 28))
                return;
            QByteArray &b = convertis[e.nom];
            b.resize(e.nb * nc * 8);
            double *v = reinterpret_cast<double *>(b.data());
            for (qint64 i = 0; i < e.nb * nc; ++i)
                if (!nombre(v + i))
                    return;
            for (int k = 0; k < nc; ++k) {
                e.colonnes[k].type = 7;
                e.colonnes[k].decalage = k * 8;
            }
            e.pas = nc * 8;
            debuts[e.nom] = reinterpret_cast<const uchar *>(b.constData());
        } else {
            if (e.pas > 0 && e.nb > (tout.size() - pos) / e.pas)
                return;
            debuts[e.nom] = d + pos;
            pos += e.nb * e.pas;
        }
    }
    if (!rangs.contains("vertex"))
        return;
    const ElementPly &s = elements[rangs["vertex"]];
    const uchar *ds = debuts.value("vertex");
    if (!ds || s.nb <= 0)
        return;
    const bool gros = genre == 2;
    auto lire = [&](qint64 i, int col) { return float(valeurPly(ds + i * s.pas + s.colonnes[col].decalage, s.colonnes[col].type, gros)); };

    // .ply compressé (paquets de 256 taches)
    if (s.rang("packed_position") >= 0 && rangs.contains("chunk")) {
        const ElementPly &e = elements[rangs["chunk"]];
        const uchar *de = debuts.value("chunk");
        const char *noms[18] = {"min_x", "min_y", "min_z", "max_x", "max_y", "max_z", "min_scale_x", "min_scale_y", "min_scale_z",
                                "max_scale_x", "max_scale_y", "max_scale_z", "min_r", "min_g", "min_b", "max_r", "max_g", "max_b"};
        int col[18];
        for (int k = 0; k < 18; ++k)
            col[k] = e.rang(noms[k]);
        const int cp = s.rang("packed_position"), cr = s.rang("packed_rotation"), ce = s.rang("packed_scale"), cc = s.rang("packed_color");
        if (!de || cr < 0 || ce < 0 || cc < 0 || std::any_of(col, col + 12, [](int x) { return x < 0; }) || (s.nb + 255) / 256 > e.nb ||
            s.nb > LIMITE)
            return;
        const bool couleurs = std::all_of(col + 12, col + 18, [](int x) { return x >= 0; });
        m->taches.resize(size_t(s.nb));
        enParallele(size_t(s.nb), [&](size_t a, size_t b) {
            for (size_t i = a; i < b; ++i) {
                float k[18] = {};
                for (int j = 0; j < (couleurs ? 18 : 12); ++j)
                    k[j] = float(valeurPly(de + (i / 256) * e.pas + e.colonnes[col[j]].decalage, e.colonnes[col[j]].type, gros));
                auto entier = [&](int c2) {
                    return quint32(valeurPly(ds + i * s.pas + s.colonnes[c2].decalage, s.colonnes[c2].type, gros));
                };
                auto part = [](quint32 v, int bits) { const quint32 t = (1u << bits) - 1; return float(v & t) / float(t); };
                auto entre = [](float x, float y, float t) { return x + (y - x) * t; };
                const quint32 p = entier(cp), q = entier(cr), ec = entier(ce), co = entier(cc);
                const float t[3] = {part(p >> 21, 11), part(p >> 11, 10), part(p, 11)};
                const float u[3] = {part(ec >> 21, 11), part(ec >> 11, 10), part(ec, 11)};
                float x[3], sg[3], rvb[3];
                for (int j = 0; j < 3; ++j) {
                    x[j] = entre(k[j], k[3 + j], t[j]);
                    sg[j] = std::exp(entre(k[6 + j], k[9 + j], u[j]));
                    rvb[j] = part(co >> (24 - 8 * j), 8);
                    if (couleurs)
                        rvb[j] = entre(k[12 + j], k[15 + j], rvb[j]);
                }
                const float r[3] = {(part(q >> 20, 10) - 0.5f) * 1.41421356f, (part(q >> 10, 10) - 0.5f) * 1.41421356f,
                                    (part(q, 10) - 0.5f) * 1.41421356f};
                const float grand = std::sqrt(std::max(0.f, 1 - r[0] * r[0] - r[1] * r[1] - r[2] * r[2]));
                float rot[4];
                for (int j = 0, n = 0; j < 4; ++j)
                    rot[j] = j == int(q >> 30) ? grand : r[n++];
                m->taches[i] = tache(x[0], x[1], x[2], sg[0], sg[1], sg[2], rot[0], rot[1], rot[2], rot[3],
                                     qRgba(octet(rvb[0]), octet(rvb[1]), octet(rvb[2]), int(co & 255)), true);
            }
        });
        m->erreur.clear();
        finir(m);
        return;
    }

    const int x = s.rang("x"), y = s.rang("y"), z = s.rang("z");
    if (x < 0 || y < 0 || z < 0)
        return;

    // taches
    const int f0 = s.rang("f_dc_0"), o = s.rang("opacity"), e0 = s.rang("scale_0"), r0 = s.rang("rot_0");
    if (f0 >= 0 && o >= 0 && e0 >= 0 && r0 >= 0) {
        const int f1 = s.rang("f_dc_1"), f2 = s.rang("f_dc_2"), e1 = s.rang("scale_1"), e2 = s.rang("scale_2"), r1 = s.rang("rot_1"),
                  r2 = s.rang("rot_2"), r3 = s.rang("rot_3");
        if (f1 < 0 || f2 < 0 || e1 < 0 || r1 < 0 || r2 < 0 || r3 < 0)
            return;
        if (s.nb > LIMITE) {
            m->erreur = tr(TROP);
            return;
        }
        m->taches.resize(size_t(s.nb));
        enParallele(size_t(s.nb), [&](size_t a, size_t b) {
            for (qint64 i = qint64(a); i < qint64(b); ++i) {
                const float op = 1 / (1 + std::exp(-lire(i, o)));
                m->taches[size_t(i)] = tache(lire(i, x), lire(i, y), lire(i, z), std::exp(lire(i, e0)), std::exp(lire(i, e1)),
                                             e2 >= 0 ? std::exp(lire(i, e2)) : 0.f, lire(i, r0), lire(i, r1), lire(i, r2), lire(i, r3),
                                             qRgba(octet(0.5f + SH_C0 * lire(i, f0)), octet(0.5f + SH_C0 * lire(i, f1)),
                                                   octet(0.5f + SH_C0 * lire(i, f2)), octet(op)), true);
            }
        });
        m->erreur.clear();
        finir(m);
        return;
    }

    // couleurs par sommet
    int rouge = s.rang("red"), vert = s.rang("green"), bleu = s.rang("blue");
    if (rouge < 0) { rouge = s.rang("diffuse_red"); vert = s.rang("diffuse_green"); bleu = s.rang("diffuse_blue"); }
    if (rouge < 0) { rouge = s.rang("r"); vert = s.rang("g"); bleu = s.rang("b"); }
    const bool coul = rouge >= 0 && vert >= 0 && bleu >= 0;
    float diviseur = 1;                  // 0 à 1 ou 0 à 255 (les fichiers en texte perdent le type : la plus grande valeur le dit)
    if (coul)
        for (qint64 i = 0; i < s.nb; ++i)
            if (lire(i, rouge) > 1.001f || lire(i, vert) > 1.001f || lire(i, bleu) > 1.001f) {
                diviseur = 255;
                break;
            }
    auto teinte = [&](qint64 i) {
        return coul ? qRgb(octet(lire(i, rouge) / diviseur), octet(lire(i, vert) / diviseur), octet(lire(i, bleu) / diviseur))
                    : qRgb(230, 230, 230);
    };

    if (!triangles.isEmpty()) {          // maillage
        PrimitiveModele pr;
        const int nx = s.rang("nx"), ny = s.rang("ny"), nz = s.rang("nz");
        int u = s.rang("s"), v = s.rang("t");
        if (u < 0) { u = s.rang("u"); v = s.rang("v"); }
        pr.sommets.resize(s.nb);
        if (coul)
            pr.couleurs.resize(s.nb);
        for (qint64 i = 0; i < s.nb; ++i) {
            SommetModele &q = pr.sommets[i];
            q.p = {lire(i, x), lire(i, y), lire(i, z)};
            if (nx >= 0 && ny >= 0 && nz >= 0)
                q.n = {lire(i, nx), lire(i, ny), lire(i, nz)};
            if (u >= 0 && v >= 0)
                q.uv = {lire(i, u), 1 - lire(i, v)};
            if (coul)
                pr.couleurs[i] = teinte(i);
        }
        for (qsizetype k = 0; k + 2 < triangles.size(); k += 3)
            if (triangles[k] < s.nb && triangles[k + 1] < s.nb && triangles[k + 2] < s.nb)
                pr.indices << triangles[k] << triangles[k + 1] << triangles[k + 2];
        m->primitives << pr;
        m->erreur.clear();
        return;                          // (encombrement : voir modele3d.cpp)
    }

    // nuage de points : des petites boules, d'une taille qui les fait se toucher à peu près
    if (s.nb > LIMITE) {
        m->erreur = tr(TROP);
        return;
    }
    m->taches.resize(size_t(s.nb));
    enParallele(size_t(s.nb), [&](size_t a, size_t b) {
        for (qint64 i = qint64(a); i < qint64(b); ++i)
            m->taches[size_t(i)] = tache(lire(i, x), lire(i, y), lire(i, z), 1, 1, 1, 1, 0, 0, 0, teinte(i) | 0xff000000u, false);
    });
    m->erreur.clear();
    finir(m, false);
    if (!m->erreur.isEmpty())
        return;
    const float cote = (m->max - m->min).length();
    const float r = std::max(1e-9f, 0.55f * cote / std::sqrt(float(m->taches.size())));
    for (Tache &t : m->taches) {
        t.c[0] = t.c[3] = t.c[5] = r * r;
        t.c[1] = t.c[2] = t.c[4] = 0;
    }
}

// ---------- dessin ----------

namespace {

quint32 melanger(quint32 h)
{
    h ^= h >> 16; h *= 0x85ebca6bu; h ^= h >> 13; h *= 0xc2b2ae35u; h ^= h >> 16;
    return h;
}

// bruit doux à trois composantes (-1 à 1 environ)
void bruit(float x, float y, float z, float *r)
{
    const float fx0 = std::floor(x), fy0 = std::floor(y), fz0 = std::floor(z);
    const int X = int(fx0), Y = int(fy0), Z = int(fz0);
    auto d = [](float t) { return t * t * (3 - 2 * t); };
    const float fx = d(x - fx0), fy = d(y - fy0), fz = d(z - fz0);
    r[0] = r[1] = r[2] = 0;
    for (int k = 0; k < 8; ++k) {
        const int a = k & 1, b = (k >> 1) & 1, c = k >> 2;
        const quint32 h = melanger(quint32(X + a) * 73856093u ^ quint32(Y + b) * 19349663u ^ quint32(Z + c) * 83492791u);
        const float p = (a ? fx : 1 - fx) * (b ? fy : 1 - fy) * (c ? fz : 1 - fz);
        r[0] += p * (float(h & 1023) / 511.5f - 1);
        r[1] += p * (float((h >> 10) & 1023) / 511.5f - 1);
        r[2] += p * (float((h >> 20) & 1023) / 511.5f - 1);
    }
}

struct Projetee {
    float x, y, z;                       // à l'écran, profondeur
    float a, b, c;                       // inverse de l'étendue à l'écran
    float rx, ry;                        // demi-boîte
    float cr, cv, cb, op;
};

constexpr int CARREAU = 64;
constexpr float COUPE = 9.f;             // arrêt à 3 écarts types

const std::vector<float> &tableExp()
{
    static const std::vector<float> t = [] {
        std::vector<float> v(2050);
        const float bord = std::exp(-0.5f * COUPE);
        for (size_t i = 0; i < v.size(); ++i) // ramenée à 0 au bord : pas de marche
            v[i] = std::max(0.f, (std::exp(-0.5f * COUPE * float(i) / 2048.f) - bord) / (1 - bord));
        return v;
    }();
    return t;
}

} // namespace

void dessinerNuage(QImage &img, const Modele3D &m, const VueModele &v)
{
    if (m.taches.empty() || img.isNull())
        return;
    const int W = img.width(), H = img.height();
    const QMatrix4x4 pc = v.camera * v.placement;
    float M[3][4];
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 4; ++j)
            M[i][j] = pc(i, j);
    const float f = float(v.zoom * v.echelle), cx = float(v.largeur / 2 * v.echelle), cy = float(v.hauteur / 2 * v.echelle);
    const float unite = std::sqrt(M[0][0] * M[0][0] + M[1][0] * M[1][0] + M[2][0] * M[2][0]); // pixels par unité du fichier
    const QVector3D etendue = m.max - m.min, centre = (m.min + m.max) / 2;
    const float grand = std::max({etendue.x(), etendue.y(), etendue.z(), 1e-9f});
    const float pres = std::max(1.f, 0.004f * grand * unite); // plus près que ça de la caméra : pas dessinée

    const ReglagesPoints &g = v.points;
    const bool points = g.revele < 0.9999;
    const float doux = float(std::clamp(g.doux, 0.01, 1.0)), front = float(std::clamp(g.revele, 0.0, 1.0)) * (1 + doux);
    const float tp = float(std::clamp(g.taille, 0.0, 100.0)), disp = float(g.dispersion), freq = float(4 * std::max(0.01, g.finesse)) / grand;
    const float visibles = float(std::clamp(g.visibles, 0.0, 1.0)) * 1.05f, mel = float(std::clamp(g.teinte, 0.0, 1.0));
    const float tr_ = g.couleur.redF(), tv = g.couleur.greenF(), tb = g.couleur.blueF();
    const float demiDiag = etendue.length() / 2;
    const float phase = float(g.phase);
    const float proche = float(g.proche);
    // aperçu d'une très grande scène : une tache sur 2, 3 ou 4, un peu plus grande
    const size_t un_sur = g.allege ? std::clamp<size_t>((m.taches.size() + 1'499'999) / 1'500'000, 1, 4) : 1;
    const float gros = std::sqrt(float(un_sur));

    // 1. chaque tache à l'écran
    const size_t n = m.taches.size();
    std::vector<Projetee> P(n);
    std::vector<uint8_t> vue(n, 0);
    enParallele(n, [&](size_t a0, size_t b0) {
        for (size_t i = a0; i < b0; ++i) {
            if (un_sur > 1 && i % un_sur)
                continue;
            const Tache &t = m.taches[i];
            float p[3] = {t.p[0], t.p[1], t.p[2]};
            float maxPoint = 1e9f;       // rayon le plus grand, en pixels
            float taille = 1, op = float(qAlpha(t.couleur)) / 255.f;
            float cr = float(qRed(t.couleur)) / 255.f, cv = float(qGreen(t.couleur)) / 255.f, cb = float(qBlue(t.couleur)) / 255.f;
            if (points) {
                float e;                 // 0 : point, 1 : image complète
                if (g.sens == 0) {
                    e = float(g.revele);
                } else {
                    float d = g.sens == 1 ? QVector3D(p[0] - centre.x(), p[1] - centre.y(), p[2] - centre.z()).length() / std::max(demiDiag, 1e-9f)
                              : g.sens == 2 ? (p[1] - m.min.y()) / std::max(etendue.y(), 1e-9f)
                                            : (p[0] - m.min.x()) / std::max(etendue.x(), 1e-9f);
                    d = std::clamp(d, 0.f, 1.f);
                    e = std::clamp((front - d) / doux, 0.f, 1.f);
                }
                e = e * e * (3 - 2 * e);
                if (e < 1) {
                    const float h = float(melanger(quint32(i) * 2654435761u + 17u) & 0xffff) / 65536.f;
                    const float montre = std::clamp((visibles - h) / 0.05f, 0.f, 1.f);
                    op *= montre + (1 - montre) * e;
                    if (op < 0.004f)
                        continue;
                    taille = tp + (1 - tp) * e;
                    // les immenses taches du décor deviennent aussi de petits points
                    maxPoint = (1 + 12 * tp) * std::max(f / 2667.f, 0.2f) / std::max(1e-6f, (1 - e) * (1 - e)) + 1e4f * e * e * e;
                    if (disp > 0) {
                        float b[3];
                        bruit(p[0] * freq + phase, p[1] * freq - phase * 0.7f, p[2] * freq + phase * 0.4f, b);
                        const quint32 au = melanger(quint32(i) * 40503u + 91u);   // chacun s'écarte aussi un peu de ses voisins
                        for (int k = 0; k < 3; ++k)
                            p[k] += (b[k] + 0.35f * (float((au >> (10 * k)) & 1023) / 511.5f - 1)) * disp * (1 - e);
                    }
                    const float q = mel * (1 - e);
                    cr += (tr_ - cr) * q; cv += (tv - cv) * q; cb += (tb - cb) * q;
                }
            }
            if (op < 0.004f)
                continue;
            float c[3];
            for (int k = 0; k < 3; ++k)
                c[k] = M[k][0] * p[0] + M[k][1] * p[1] + M[k][2] * p[2] + M[k][3];
            if (c[2] < pres)
                continue;
            if (c[2] < proche * 1.2f) {  // s'efface en douceur
                op *= std::clamp((c[2] / proche - 1) / 0.2f, 0.f, 1.f);
                if (op < 0.004f)
                    continue;
            }
            taille *= gros;
            const float iz = 1 / c[2], sx = cx + f * c[0] * iz, sy = cy + f * c[1] * iz;
            // étendue à l'écran : lignes de (projection × matrice), puis J·S·Jt
            float j[2][3];
            const float ax = std::clamp(c[0] * iz, -4.f, 4.f), ay = std::clamp(c[1] * iz, -4.f, 4.f);
            for (int k = 0; k < 3; ++k) {
                j[0][k] = f * iz * (M[0][k] - ax * M[2][k]) * taille;
                j[1][k] = f * iz * (M[1][k] - ay * M[2][k]) * taille;
            }
            float s[2][3];
            for (int k = 0; k < 2; ++k) {
                s[k][0] = j[k][0] * t.c[0] + j[k][1] * t.c[1] + j[k][2] * t.c[2];
                s[k][1] = j[k][0] * t.c[1] + j[k][1] * t.c[3] + j[k][2] * t.c[4];
                s[k][2] = j[k][0] * t.c[2] + j[k][1] * t.c[4] + j[k][2] * t.c[5];
            }
            const float flou = 0.2f;     // jamais plus fine qu'un pixel : pas de scintillement
            float xx = s[0][0] * j[0][0] + s[0][1] * j[0][1] + s[0][2] * j[0][2] + flou;
            float xy = s[0][0] * j[1][0] + s[0][1] * j[1][1] + s[0][2] * j[1][2];
            float yy = s[1][0] * j[1][0] + s[1][1] * j[1][1] + s[1][2] * j[1][2] + flou;
            const float maxi = std::min(maxPoint, 0.5f * float(std::max(W, H)));   // tache énorme tout près de la caméra : bornée
            if (const float q = std::max(xx, yy); q > maxi * maxi) {
                const float k = maxi * maxi / q;
                xx *= k; xy *= k; yy *= k;
            }
            const float det = xx * yy - xy * xy;
            if (!(det > 1e-12f))
                continue;
            Projetee &o = P[i];
            o.rx = 3 * std::sqrt(xx);
            o.ry = 3 * std::sqrt(yy);
            if (sx + o.rx < 0 || sx - o.rx > float(W) || sy + o.ry < 0 || sy - o.ry > float(H))
                continue;
            o.x = sx; o.y = sy; o.z = c[2];
            o.a = yy / det; o.b = -xy / det; o.c = xx / det;
            o.cr = cr; o.cv = cv; o.cb = cb; o.op = op;
            vue[i] = 1;
        }
    });

    // 2. de la plus proche à la plus lointaine
    std::vector<std::pair<float, quint32>> ordre;
    ordre.reserve(n);
    for (size_t i = 0; i < n; ++i)
        if (vue[i])
            ordre.push_back({P[i].z, quint32(i)});
    if (ordre.empty())
        return;
    std::sort(std::execution::par, ordre.begin(), ordre.end());

    // 3. par carreaux de l'image
    const int nx = (W + CARREAU - 1) / CARREAU, ny = (H + CARREAU - 1) / CARREAU;
    std::vector<size_t> debut(size_t(nx) * ny + 1, 0);
    auto carreaux = [&](const Projetee &q, auto fn) {
        const int x0 = std::max(0, int((q.x - q.rx) / CARREAU)), x1 = std::min(nx - 1, int((q.x + q.rx) / CARREAU));
        const int y0 = std::max(0, int((q.y - q.ry) / CARREAU)), y1 = std::min(ny - 1, int((q.y + q.ry) / CARREAU));
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
                fn(size_t(y) * nx + x);
    };
    for (const auto &q : ordre)
        carreaux(P[q.second], [&](size_t k) { ++debut[k + 1]; });
    std::partial_sum(debut.begin(), debut.end(), debut.begin());
    std::vector<quint32> liste(debut.back());
    {
        std::vector<size_t> ou(debut.begin(), debut.end() - 1);
        for (const auto &q : ordre)
            carreaux(P[q.second], [&](size_t k) { liste[ou[k]++] = q.second; });
    }

    // 4. chaque carreau : les taches de devant d'abord, jusqu'à ce que tout soit couvert
    QImage sortie(W, H, QImage::Format_ARGB32_Premultiplied);
    sortie.fill(0);
    uchar *bits = sortie.bits();
    const qsizetype ligne = sortie.bytesPerLine();
    const float *table = tableExp().data();
    std::vector<int> tous(size_t(nx) * ny);
    std::iota(tous.begin(), tous.end(), 0);
    std::for_each(std::execution::par, tous.begin(), tous.end(), [&](int k) {
        const size_t a = debut[size_t(k)], b = debut[size_t(k) + 1];
        if (a == b)
            return;
        const int X0 = (k % nx) * CARREAU, Y0 = (k / nx) * CARREAU, X1 = std::min(W, X0 + CARREAU), Y1 = std::min(H, Y0 + CARREAU);
        struct Point { float r, v, b, reste; };
        std::array<Point, CARREAU * CARREAU> z;
        z.fill({0, 0, 0, 1});
        int ouverts = (X1 - X0) * (Y1 - Y0);
        for (size_t i = a; i < b && ouverts > 0; ++i) {
            const Projetee &q = P[liste[i]];
            const int y0 = std::max(Y0, int(std::ceil(q.y - q.ry - 0.5f))), y1 = std::min(Y1 - 1, int(std::floor(q.y + q.ry - 0.5f)));
            const float ia = 1 / q.a;
            for (int y = y0; y <= y1; ++y) {
                // les x où a·dx² + 2·b·dx·dy + c·dy² < COUPE
                const float dy = float(y) + 0.5f - q.y, bb = q.b * dy, cc = q.c * dy * dy - COUPE, delta = bb * bb - q.a * cc;
                if (delta <= 0)
                    continue;
                const float rac = std::sqrt(delta), c0 = q.x - bb * ia;
                const int x0 = std::max(X0, int(std::ceil(c0 - rac * ia - 0.5f))), x1 = std::min(X1 - 1, int(std::floor(c0 + rac * ia - 0.5f)));
                Point *o = z.data() + (y - Y0) * CARREAU - X0;
                for (int x = x0; x <= x1; ++x) {
                    Point &e = o[x];
                    if (e.reste < 0.004f)
                        continue;
                    const float dx = float(x) + 0.5f - q.x;
                    const float d = (q.a * dx + 2 * bb) * dx + cc + COUPE;
                    const float p = q.op * table[std::clamp(int(d * (2048.f / COUPE)), 0, 2048)] * e.reste;
                    e.r += p * q.cr;
                    e.v += p * q.cv;
                    e.b += p * q.cb;
                    e.reste -= p;
                    if (e.reste < 0.004f)
                        --ouverts;
                }
            }
        }
        for (int y = Y0; y < Y1; ++y) {
            QRgb *out = reinterpret_cast<QRgb *>(bits + y * ligne);
            const Point *o = z.data() + (y - Y0) * CARREAU - X0;
            for (int x = X0; x < X1; ++x) {
                const Point &e = o[x];
                if (e.reste >= 0.998f)
                    continue;
                const float plein = e.reste < 0.004f ? 1 / (1 - e.reste) : 1;   // tout à fait couvert : opaque
                out[x] = qRgba(octet(e.r * plein), octet(e.v * plein), octet(e.b * plein), octet((1 - e.reste) * plein));
            }
        }
    });
    QPainter pt(&img);
    pt.drawImage(0, 0, sortie);
}

} // namespace motion
