#include "carte3d.h"
#include "carte_ia.h"
#include "environnement3d.h"
#include "lumieres.h"
#include "modele3d.h"

#include <QElapsedTimer>
#include <QHash>
#include <QMutex>
#include <QPainter>
#include <QStringList>

#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d3dcompiler.lib")

using Microsoft::WRL::ComPtr;

namespace motion::carte3d {

namespace {

// ---------- programmes de la carte (mêmes formules que modele3d.cpp, lumieres.cpp, ombres3d.cpp, environnement3d.cpp) ----------

const char COMMUN[] = R"(
cbuffer Objet : register(b0) {
    row_major float4x4 placement, camPlacement;
    float4 nm0, nm1, nm2;            // normales : objet -> espace
    float4 nc0, nc1, nc2;            // normales : espace -> caméra
    float4 ecran;                    // x = ecran.x * X + ecran.y * Z, y = ecran.z * Y + ecran.w * Z
    float4 oeil;                     // w : brillance
    float4 teinte;                   // w : reliefs
    float4 envr;                     // force, cos, sin, éclaire
    float4 matiereCalque;            // imposée, métal, rugosité, w : réaliste
    int4 nombres;                    // lumières, plans d'ombre, maillages d'ombre, numéro du calque
    int4 zone;                       // coin (échantillons), pas dans la profondeur commune, profondeur commune ?
    int4 divers;                     // reçoit les ombres, scène éclairée, couleurs par sommet, -
};
cbuffer Matiere : register(b1) {
    float4 couleur;
    float4 emission;                 // w : force du relief
    float4 metalRug;                 // métal, rugosité, matière ?, -
    int4 images;                     // couleur, métal, relief, lumière
    int4 depart;                     // premier indice
};
struct Sommet { float3 p; float3 n; float2 uv; uint c; };
StructuredBuffer<Sommet> sommets : register(t0);
StructuredBuffer<uint> indices : register(t1);
)";

const char DESSIN[] = R"(
struct Lum { float3 pos; int genre; float3 dir; float cosExt; float3 coul; float cosInt; float portee; int ombres; float obsc; float r; };
struct Plan { float3 o; int id; float3 ex; int debut; float3 ey; float ech; float2 coin; int w; int h; };
struct Maille { float3 oeil; int id; float3 ax; int lumiere; float3 ay; int persp; float3 az; float demi; float rayon; int nf; int ng; int fine; int grosse; int plein; int2 r; };
struct Niveau { int debut; int w; int h; int r; };
StructuredBuffer<Lum> lums : register(t2);
StructuredBuffer<Plan> plans : register(t3);
StructuredBuffer<Maille> mailles : register(t4);
StructuredBuffer<float> cartes : register(t5);
Buffer<float> alphas : register(t6);
StructuredBuffer<float3> envPx : register(t7);
StructuredBuffer<Niveau> niveaux : register(t8);     // 6 niveaux de reflet, puis le diffus
Texture2D<float> commune : register(t9);
Texture2D imCouleur : register(t10);
Texture2D imMetal : register(t11);
Texture2D imRelief : register(t12);
Texture2D imLumiere : register(t13);
SamplerState doux : register(s0);

struct Point {
    precise float4 pos : SV_Position;
    float3 p : P;
    float3 n : N;
    float2 uv : UV;
    float3 c : C;
    nointerpolation uint tri : T;
    nointerpolation uint lisse : L;
};

float3 normer(float3 v) { float l = dot(v, v); return l > 1e-24 ? v / sqrt(l) : float3(0, 0, 0); }
float3 enEspace(float3 p) { return mul(placement, float4(p, 1)).xyz; }
float3 normale(float3 n) {
    float3 r = float3(dot(nm0.xyz, n), dot(nm1.xyz, n), dot(nm2.xyz, n));
    float l = dot(r, r);
    return l > 1e-12 ? r / sqrt(l) : float3(0, 0, 0);
}

Point VS(uint id : SV_VertexID)
{
    Point o = (Point)0;
    uint t = id / 3, k = id % 3;
    Sommet s[3];
    float3 n[3];
    bool bon = true, lisse = true;
    precise float3 cam = 0;
    [unroll] for (uint i = 0; i < 3; ++i) {
        s[i] = sommets[indices[depart.x + t * 3 + i]];
        n[i] = normale(s[i].n);
        lisse = lisse && any(n[i] != 0);
        precise float3 q = mul(camPlacement, float4(s[i].p, 1)).xyz;
        bon = bon && q.z >= 1;                       // plus près que ça : le triangle n'est pas dessiné
        if (i == k) cam = q;
    }
    float3 a = enEspace(s[0].p), nf = cross(enEspace(s[1].p) - a, enEspace(s[2].p) - a);
    if (!bon || dot(nf, nf) < 1e-20) {
        o.pos = float4(0, 0, -1, 1);
        return o;
    }
    o.pos = float4(ecran.x * cam.x + ecran.y * cam.z, ecran.z * cam.y + ecran.w * cam.z, 1, cam.z);   // profondeur : 1 / z
    o.p = enEspace(s[k].p);
    o.n = n[k];
    o.uv = s[k].uv;
    o.c = float3((s[k].c >> 16) & 255, (s[k].c >> 8) & 255, s[k].c & 255) / 255.0;
    o.tri = t;
    o.lisse = lisse;
    return o;
}

float versLin1(float x) { return x <= 0.04045 ? x / 12.92 : pow(max(0, (x + 0.055) / 1.055), 2.4); }
float3 versLin(float3 c) { return float3(versLin1(c.x), versLin1(c.y), versLin1(c.z)); }
float versEcran1(float x)
{
    x = max(0, x);
    if (x > 0.7) x = 0.7 + 0.3 * (1 - exp(-(x - 0.7) / 0.3));
    return x <= 0.0031308 ? 12.92 * x : 1.055 * pow(x, 1 / 2.4) - 0.055;
}
float3 tourner(float3 d) { return float3(d.x * envr.y + d.z * envr.z, d.y, d.z * envr.y - d.x * envr.z); }

float3 panorama(int i, float3 d)
{
    const float PI = 3.14159265358979;
    Niveau n = niveaux[i];
    float u = ((d.x == 0 && d.z == 0) ? 0 : atan2(d.x, d.z)) / (2 * PI) + 0.5, v = acos(clamp(-d.y, -1, 1)) / PI;
    float x = u * n.w - 0.5, y = clamp(v * n.h - 0.5, 0, n.h - 1.0);
    int x0 = (int)floor(x), y0 = (int)y, y1 = min(n.h - 1, y0 + 1);
    float fx = x - x0, fy = y - y0;
    int a = ((x0 % n.w) + n.w) % n.w, b = (a + 1) % n.w;
    return lerp(lerp(envPx[n.debut + y0 * n.w + a], envPx[n.debut + y0 * n.w + b], fx),
                lerp(envPx[n.debut + y1 * n.w + a], envPx[n.debut + y1 * n.w + b], fx), fy);
}

float3 reflet(float3 d, float r)
{
    static const float R[6] = {0, 0.15, 0.3, 0.5, 0.75, 1};
    r = saturate(r);
    int i = 0;
    [unroll] for (int k = 1; k < 5; ++k) if (r > R[k]) i = k;
    float t = (r - R[i]) / (R[i + 1] - R[i]);
    float3 a = panorama(i, d);
    if (t >= 0.01) a = lerp(a, panorama(i + 1, d), t);
    return a;
}

float alphaA(Plan o, float u, float v)
{
    float x = (u - o.coin.x) * o.ech - 0.5, y = (v - o.coin.y) * o.ech - 0.5;
    if (x < -1 || y < -1 || x > o.w || y > o.h) return 0;
    int x0 = (int)floor(x), y0 = (int)floor(y);
    float fx = x - x0, fy = y - y0, r = 0;
    [unroll] for (int j = 0; j < 2; ++j) [unroll] for (int i = 0; i < 2; ++i) {
        int xx = x0 + i, yy = y0 + j;
        if (xx >= 0 && yy >= 0 && xx < o.w && yy < o.h)
            r += alphas[o.debut + yy * o.w + xx] * (i ? fx : 1 - fx) * (j ? fy : 1 - fy);
    }
    return r;
}

float4 poids(float t)
{
    float t2 = t * t, t3 = t2 * t;
    return float4(1 - 3 * t + 3 * t2 - t3, 4 - 6 * t2 + 3 * t3, 1 + 3 * t + 3 * t2 - 3 * t3, t3) / 6;
}

float couvert(int debut, int plein, int n, float2 uv, float z, float adouci)
{
    float2 q = uv * n - 0.5;
    int2 b = (int2)floor(q);
    float4 wx = poids(q.x - b.x), wy = poids(q.y - b.y);
    float r = 0;
    [loop] for (int j = 0; j < 4; ++j) {
        int yy = b.y - 1 + j;
        if (yy < 0 || yy >= n) continue;
        [loop] for (int i = 0; i < 4; ++i) {
            int xx = b.x - 1 + i;
            if (xx < 0 || xx >= n) continue;
            float p = cartes[debut + yy * n + xx];
            if (p > 3e38) continue;
            float devant = saturate((z - p) / adouci);
            if (devant > 0) r += wx[i] * wy[j] * devant * (plein >= 0 ? cartes[plein + yy * n + xx] : 1);
        }
    }
    return r;
}

float ombreMaillage(Maille o, float3 p, float3 n, bool lui)
{
    float pas = 2 * o.rayon / o.nf;
    float3 d = (lui ? p + n * (pas * 2.5) : p) - o.oeil;
    float z = dot(d, o.az), k = o.persp ? z * o.demi : o.demi;
    if (k <= 1e-6) return 0;
    float2 uv = 0.5 + 0.5 * float2(dot(d, o.ax), dot(d, o.ay)) / k;
    if (any(uv <= -0.1) || any(uv >= 1.1)) return 0;
    if (lui) return couvert(o.fine, -1, o.nf, uv, z - pas * 1.5, pas * 1.5);
    return couvert(o.grosse, o.plein, o.ng, uv, z - o.rayon * 0.002, o.rayon * 0.006);
}

float ombre(int li, Lum l, float3 p, float3 n)
{
    float3 d = l.genre == 2 ? -l.dir * 1e7 : l.pos - p;
    float passe = 1, proche = l.genre == 2 ? 1e-8 : 1e-4;
    [loop] for (int i = 0; i < nombres.y; ++i) {
        Plan o = plans[i];
        if (o.id == nombres.w) continue;
        float3 no = cross(o.ex, o.ey);
        float den = dot(d, no);
        if (abs(den) < 1e-12) continue;
        float t = dot(o.o - p, no) / den;
        if (t <= proche || t >= 1) continue;
        float3 r = p + d * t - o.o;
        float a = dot(o.ex, o.ex), b = dot(o.ex, o.ey), c = dot(o.ey, o.ey), r1 = dot(r, o.ex), r2 = dot(r, o.ey), det = a * c - b * b;
        if (abs(det) < 1e-12) continue;
        passe *= 1 - saturate(alphaA(o, (r1 * c - r2 * b) / det, (r2 * a - r1 * b) / det));
        if (passe < 1e-3) break;
    }
    [loop] for (int j = 0; j < nombres.z; ++j) {
        if (passe < 1e-3) break;
        if (mailles[j].lumiere == li) passe *= 1 - saturate(ombreMaillage(mailles[j], p, n, mailles[j].id == nombres.w));
    }
    return (1 - passe) * l.obsc;
}

// une lumière au point p : direction vers elle et couleur reçue de face ; faux : elle n'arrive pas
bool recue(int i, Lum l, float3 p, float3 n, out float3 vl, out float3 c, out float ndl)
{
    vl = -l.dir; c = 0; ndl = 0;
    if (l.genre == 3) return false;
    float att = 1;
    if (l.genre != 2) {
        float3 dl = l.pos - p;
        float dist = length(dl);
        if (dist < 1e-6) return false;
        vl = dl / dist;
        if (l.portee > 0) { float q = saturate(1 - dist / l.portee); att *= q * q; }
        if (l.genre == 1) {
            float x = dot(-vl, l.dir);
            if (l.cosInt <= l.cosExt) att *= x >= l.cosInt ? 1 : 0;
            else { float t = saturate((x - l.cosExt) / (l.cosInt - l.cosExt)); att *= t * t * (3 - 2 * t); }
        }
    }
    ndl = dot(n, vl);
    if (ndl <= 0 || att <= 0) return false;
    if (divers.x && l.ombres) att *= 1 - ombre(i, l, p, n);
    c = l.coul * att;
    return true;
}

float3 reelle(float3 p, float3 n, float3 vue, float3 base, float metal, float rug)
{
    rug = clamp(rug, 0.03, 1);
    float3 f0 = 0.04 * (1 - metal) + base * metal, mat = base * (1 - metal), c = 0;
    float nv = clamp(dot(n, vue), 1e-3, 1);
    float rx = 1 - rug, ry = 0.0425 - 0.0275 * rug, rz = 1.04 - 0.572 * rug, rw = 0.022 * rug - 0.04;
    float a = min(rx * rx, exp2(-9.28 * nv)) * rx + ry, A = -1.04 * a + rz, B = 1.04 * a + rw;
    c += reflet(tourner(normer(n * (2 * nv) - vue)), rug) * (f0 * A + B) * envr.x;
    if (envr.w > 0) c += mat * panorama(6, tourner(n)) * envr.x;
    float a2 = rug * rug * rug * rug;
    [loop] for (int i = 0; i < nombres.x; ++i) {
        Lum l = lums[i];
        if (l.genre == 3) { c += (mat + f0 * 0.5) * versLin(l.coul); continue; }
        float3 vl, lum; float nl;
        if (!recue(i, l, p, n, vl, lum, nl)) continue;
        float3 h = normer(vl + vue);
        float nh = max(0, dot(n, h)), vh = max(0, dot(vue, h));
        float d = nh * nh * (a2 - 1) + 1, D = a2 / max(1e-7, d * d);
        float V = 0.5 / max(1e-4, nl * sqrt(nv * nv * (1 - a2) + a2) + nv * sqrt(nl * nl * (1 - a2) + a2));
        float f = 1 - vh; f = f * f * f * f * f;
        float3 F = f0 + (1 - f0) * f;
        c += (mat + F * min(12, D * V)) * versLin(lum) * nl;
    }
    return c;
}

[earlydepthstencil]
float4 PS(Point e) : SV_Target
{
    if (zone.w) {                                    // un objet déjà dessiné est devant
        if (commune.Load(int3((int2(e.pos.xy) + zone.xy) * zone.z, 0)) > e.pos.z * 1.0001) discard;
    }
    float3 a = enEspace(sommets[indices[depart.x + e.tri * 3]].p);
    Sommet s0 = sommets[indices[depart.x + e.tri * 3]], s1 = sommets[indices[depart.x + e.tri * 3 + 1]], s2 = sommets[indices[depart.x + e.tri * 3 + 2]];
    float3 e1 = enEspace(s1.p) - a, e2 = enEspace(s2.p) - a, nf = normer(cross(e1, e2));
    float3 p = e.p, n = e.lisse ? normer(e.n) : nf, vue = normer(oeil.xyz - p);
    if (dot(e.lisse && teinte.w > 0 ? (dot(nf, n) < 0 ? -nf : nf) : n, vue) < 0) n = -n;
    if (images.z) {
        float2 d1 = s1.uv - s0.uv, d2 = s2.uv - s0.uv;
        float det = d1.x * d2.y - d2.x * d1.y;
        if (abs(det) >= 1e-12) {
            float3 TU = (e1 * d2.y - e2 * d1.y) / det, TV = (e2 * d1.x - e1 * d2.x) / det;
            float3 r = imRelief.SampleLevel(doux, e.uv, 0).xyz;
            float3 tu = normer(TU - n * dot(n, TU)), tv = cross(n, tu);
            if (dot(tv, TV) > 0) tv = -tv;           // le vert de l'image monte, la texture descend
            float3 nn = normer(tu * ((r.x * 2 - 1) * emission.w) + tv * ((r.y * 2 - 1) * emission.w) + n * max(0.05, r.z * 2 - 1));
            if (any(nn != 0)) n = nn;
        }
    }
    float metal = metalRug.x, rug = metalRug.y;
    float4 base = couleur;
    float3 em = emission.xyz;
    if (images.x) base *= imCouleur.SampleLevel(doux, e.uv, 0);
    if (images.w) em *= imLumiere.SampleLevel(doux, e.uv, 0).xyz;
    if (images.y) { float4 r = imMetal.SampleLevel(doux, e.uv, 0); rug *= r.y; metal *= r.z; }
    base.xyz *= teinte.xyz;
    if (divers.z) base.xyz *= e.c;
    float3 col;
    if (matiereCalque.w > 0) {
        if (matiereCalque.x > 0) { metal = matiereCalque.y; rug = matiereCalque.z; }
        col = reelle(p, n, vue, versLin(base.xyz), metal, rug) + versLin(em);
        col = float3(versEcran1(col.x), versEcran1(col.y), versEcran1(col.z));
    } else if (divers.y) {
        float3 d = 0, r = 0;
        [loop] for (int i = 0; i < nombres.x; ++i) {
            Lum l = lums[i];
            if (l.genre == 3) { d += l.coul; continue; }
            float3 vl, c; float ndl;
            if (!recue(i, l, p, n, vl, c, ndl)) continue;
            d += c * ndl;
            if (oeil.w > 0) r += c * (pow(max(0, dot(n, normer(vl + vue))), 48) * oeil.w);
        }
        col = base.xyz * d + r + em;
    } else {
        const float3 studio = normalize(float3(-0.35, -0.75, -0.55));
        float3 nc = normer(float3(dot(nc0.xyz, n), dot(nc1.xyz, n), dot(nc2.xyz, n)));
        float sp = (0.12 + 0.5 * oeil.w) * pow(max(0, dot(nc, normalize(studio + float3(0, 0, -1)))), 40);
        col = base.xyz * (0.30 + 0.70 * max(0, dot(nc, studio))) + sp + em;
    }
    float al = saturate(base.w);
    return float4(saturate(col) * al, al);
}
)";

// moyenne des échantillons par pixel, puis profondeur de l'objet ajoutée à celle des autres
const char FINIR[] = R"(
cbuffer Fin : register(b0) { int4 t; int4 z; };      // largeur, hauteur, ss, ligne ; coin (échantillons), pas, -
Texture2D<float4> img : register(t0);
Texture2D<float> prof : register(t1);
RWStructuredBuffer<uint> sortie : register(u0);
RWTexture2D<float> commune : register(u1);
[numthreads(8, 8, 1)]
void Moyenne(uint3 q : SV_DispatchThreadID)
{
    if (q.x >= (uint)t.x || q.y >= (uint)t.y) return;
    float4 a = 0;
    for (int j = 0; j < t.z; ++j) for (int i = 0; i < t.z; ++i) a += img.Load(int3(q.xy * t.z + uint2(i, j), 0));
    uint4 c = uint4(a / (t.z * t.z) * 255 + 0.5);
    sortie[q.y * t.x + q.x] = c.a << 24 | c.r << 16 | c.g << 8 | c.b;
}
[numthreads(8, 8, 1)]
void Ajouter(uint3 q : SV_DispatchThreadID)
{
    if (q.x >= (uint)(t.x * t.z) || q.y >= (uint)(t.y * t.z)) return;
    float p = prof.Load(int3(q.xy, 0));
    if (p <= 0) return;
    for (int j = 0; j < z.z; ++j) for (int i = 0; i < z.z; ++i) {
        uint2 o = (q.xy + z.xy) * z.z + uint2(i, j);
        commune[o] = max(commune[o], p);
    }
}
)";

// ---------- côté programme ----------

struct Mat { float couleur[4], emission[4], metalRug[4]; int images[4], depart[4]; };
struct Obj {
    float placement[16], camPlacement[16], nm[12], nc[12], ecran[4], oeil[4], teinte[4], envr[4], matiere[4];
    int nombres[4], zone[4], divers[4];
};
struct Lum { float pos[3]; int genre; float dir[3], cosExt, coul[3], cosInt, portee; int ombres; float obsc, r; };
struct Plan { float o[3]; int id; float ex[3]; int debut; float ey[3], ech, coin[2]; int w, h; };
struct Maille { float oeil[3]; int id; float ax[3]; int lumiere; float ay[3]; int persp; float az[3], demi, rayon; int nf, ng, fine, grosse, plein, r[2]; };
struct Niveau { int debut, w, h, r; };
struct Sommet { float p[3], n[3], uv[2]; quint32 c; };
static_assert(sizeof(Lum) == 64 && sizeof(Plan) == 64 && sizeof(Maille) == 96 && sizeof(Sommet) == 36);

void trois(float *d, const QVector3D &v) { d[0] = v.x(); d[1] = v.y(); d[2] = v.z(); }

struct Vue {
    ComPtr<ID3D11Buffer> b;
    ComPtr<ID3D11ShaderResourceView> v;
};

struct Objet {                                       // un Modele3D sur la carte
    quint64 session = 0;
    Vue sommets, indices;
    std::vector<int> departs, nombres;
    bool couleurs = false;
};

struct Profondeur {
    quint64 session = 0;
    int w = 0, h = 0;
    ComPtr<ID3D11Texture2D> t;
    ComPtr<ID3D11ShaderResourceView> lire;
    ComPtr<ID3D11UnorderedAccessView> ecrire;
};

struct Image {
    ComPtr<ID3D11ShaderResourceView> v;
    qint64 octets = 0;
};

struct SceneCarte {
    quint64 numero = 0;
    QStringList ids;
    Vue lums, plans, mailles, cartes, alphas;
};

struct Moteur {
    bool essaye = false, bon = false;
    quint64 session = 1;
    QString nom, erreur;
    ComPtr<ID3D11Device> d;
    ComPtr<ID3D11DeviceContext> c;
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11ComputeShader> moyenne, ajouter;
    ComPtr<ID3D11Buffer> cObjet, cMatiere, cFin;
    ComPtr<ID3D11SamplerState> doux;
    ComPtr<ID3D11RasterizerState> raster;
    ComPtr<ID3D11DepthStencilState> devant, egal;
    // cibles, agrandies au besoin
    int tw = 0, th = 0;
    ComPtr<ID3D11Texture2D> couleur, prof;
    ComPtr<ID3D11RenderTargetView> versCouleur;
    ComPtr<ID3D11DepthStencilView> versProf;
    ComPtr<ID3D11ShaderResourceView> lireCouleur, lireProf;
    int points = 0;
    ComPtr<ID3D11Buffer> sortie, relecture;
    ComPtr<ID3D11UnorderedAccessView> versSortie;
    // scène et environnement en cours
    std::vector<std::shared_ptr<SceneCarte>> scenes; // les dernières : une par image calculée en même temps
    std::shared_ptr<SceneCarte> sc;
    quint64 envMarque = 0;
    Vue envPx, niveaux;
    QHash<qint64, Image> images;
    qint64 octetsImages = 0, limiteImages = 512ll << 20;
    int parts = 4;                                   // bandes : une carte lente ne doit pas bloquer Windows

    bool rate(const char *quoi, HRESULT r)
    {
        erreur = QStringLiteral("%1 (0x%2)").arg(QString::fromUtf8(quoi)).arg(quint32(r), 8, 16, QLatin1Char('0'));
        return false;
    }

    ComPtr<ID3DBlob> traduire(const std::string &texte, const char *entree, const char *profil)
    {
        ComPtr<ID3DBlob> code, message;
        const HRESULT r = D3DCompile(texte.data(), texte.size(), "carte3d", nullptr, nullptr, entree, profil, D3DCOMPILE_OPTIMIZATION_LEVEL2, 0, &code, &message);
        if (FAILED(r)) {
            rate(entree, r);
            if (message)
                erreur += QLatin1Char(' ') + QString::fromUtf8(static_cast<const char *>(message->GetBufferPointer()));
            return nullptr;
        }
        return code;
    }

    bool constantes(UINT taille, ComPtr<ID3D11Buffer> &b)
    {
        const D3D11_BUFFER_DESC x{(taille + 15) / 16 * 16, D3D11_USAGE_DYNAMIC, D3D11_BIND_CONSTANT_BUFFER, D3D11_CPU_ACCESS_WRITE, 0, 0};
        return SUCCEEDED(d->CreateBuffer(&x, nullptr, &b));
    }

    template<class T> bool remplir(ID3D11Buffer *b, const T &v)
    {
        D3D11_MAPPED_SUBRESOURCE m;
        if (FAILED(c->Map(b, 0, D3D11_MAP_WRITE_DISCARD, 0, &m)))
            return false;
        std::memcpy(m.pData, &v, sizeof v);
        c->Unmap(b, 0);
        return true;
    }

    // tableau lu par la carte ; vide : un élément nul
    bool tableau(Vue &v, const void *donnees, size_t nombre, UINT pas)
    {
        v = {};
        const std::vector<char> rien(pas, 0);
        if (!nombre) {
            donnees = rien.data();
            nombre = 1;
        }
        if (nombre * pas > (size_t(1) << 31) - 1)
            return rate("tableau", E_OUTOFMEMORY);
        const D3D11_BUFFER_DESC x{UINT(nombre * pas), D3D11_USAGE_IMMUTABLE, D3D11_BIND_SHADER_RESOURCE, 0, D3D11_RESOURCE_MISC_BUFFER_STRUCTURED, pas};
        const D3D11_SUBRESOURCE_DATA s{donnees, 0, 0};
        HRESULT r = d->CreateBuffer(&x, &s, &v.b);
        if (SUCCEEDED(r))
            r = d->CreateShaderResourceView(v.b.Get(), nullptr, &v.v);
        return SUCCEEDED(r) || rate("tableau", r);
    }

    bool demarrer()
    {
        if (essaye)
            return bon;
        essaye = true;
        if (qEnvironmentVariableIsSet("PIXANE_SANS_CARTE3D")) {
            erreur = QStringLiteral("PIXANE_SANS_CARTE3D");
            return false;
        }
        const carteia::Carte choisie = carteia::utilisee();
        ComPtr<IDXGIFactory1> usine;
        ComPtr<IDXGIAdapter1> a;
        if (choisie.nom.empty() || FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&usine))) || FAILED(usine->EnumAdapters1(UINT(choisie.index), &a))) {
            erreur = QStringLiteral("aucune carte");
            return false;
        }
        const D3D_FEATURE_LEVEL niveau = D3D_FEATURE_LEVEL_11_0;
        HRESULT r = D3D11CreateDevice(a.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0, &niveau, 1, D3D11_SDK_VERSION, &d, nullptr, &c);
        if (FAILED(r))
            return rate("D3D11CreateDevice", r);
        limiteImages = std::clamp(qint64(choisie.memoire / 4), 256ll << 20, 4096ll << 20);
        const std::string dessin = std::string(COMMUN) + DESSIN;
        const auto v = traduire(dessin, "VS", "vs_5_0"), p = traduire(dessin, "PS", "ps_5_0"), m = traduire(FINIR, "Moyenne", "cs_5_0"),
                   j = traduire(FINIR, "Ajouter", "cs_5_0");
        if (!v || !p || !m || !j)
            return false;
        D3D11_SAMPLER_DESC s{};
        s.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
        s.AddressU = s.AddressV = s.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
        s.MaxLOD = D3D11_FLOAT32_MAX;
        s.ComparisonFunc = D3D11_COMPARISON_NEVER;
        D3D11_RASTERIZER_DESC ra{};
        ra.FillMode = D3D11_FILL_SOLID;
        ra.CullMode = D3D11_CULL_NONE;               // les deux faces sont dessinées
        ra.DepthClipEnable = TRUE;
        ra.ScissorEnable = TRUE;
        D3D11_DEPTH_STENCIL_DESC z{};
        z.DepthEnable = TRUE;
        z.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
        z.DepthFunc = D3D11_COMPARISON_GREATER;
        r = d->CreateDepthStencilState(&z, &devant);
        z.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
        z.DepthFunc = D3D11_COMPARISON_EQUAL;
        z.StencilEnable = TRUE;                      // deux triangles à la même place : le premier gagne, comme au processeur
        z.StencilReadMask = z.StencilWriteMask = 255;
        z.FrontFace = {D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_INCR_SAT, D3D11_COMPARISON_EQUAL};
        z.BackFace = z.FrontFace;
        if (SUCCEEDED(r)) r = d->CreateDepthStencilState(&z, &egal);
        if (SUCCEEDED(r)) r = d->CreateRasterizerState(&ra, &raster);
        if (SUCCEEDED(r)) r = d->CreateSamplerState(&s, &doux);
        if (SUCCEEDED(r)) r = d->CreateVertexShader(v->GetBufferPointer(), v->GetBufferSize(), nullptr, &vs);
        if (SUCCEEDED(r)) r = d->CreatePixelShader(p->GetBufferPointer(), p->GetBufferSize(), nullptr, &ps);
        if (SUCCEEDED(r)) r = d->CreateComputeShader(m->GetBufferPointer(), m->GetBufferSize(), nullptr, &moyenne);
        if (SUCCEEDED(r)) r = d->CreateComputeShader(j->GetBufferPointer(), j->GetBufferSize(), nullptr, &ajouter);
        if (FAILED(r) || !constantes(sizeof(Obj), cObjet) || !constantes(sizeof(Mat), cMatiere) || !constantes(32, cFin))
            return rate("préparation", r);
        nom = QString::fromStdWString(choisie.nom);
        return bon = true;
    }

    // carte retirée ou pilote relancé : le processeur prend la suite jusqu'à la fermeture
    void perdue(const char *quoi, HRESULT r)
    {
        rate(quoi, r);
        bon = false;
        ++session;
        images.clear();
        scenes.clear();
        nom.clear();
    }

    bool cibles(int w, int h, int pixels)
    {
        if (w > tw || h > th) {
            tw = std::max(tw, (w + 63) / 64 * 64);
            th = std::max(th, (h + 63) / 64 * 64);
            couleur.Reset(); prof.Reset(); versCouleur.Reset(); versProf.Reset(); lireCouleur.Reset(); lireProf.Reset();
            D3D11_TEXTURE2D_DESC x{UINT(tw), UINT(th), 1, 1, DXGI_FORMAT_R16G16B16A16_FLOAT, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE, 0, 0};
            HRESULT r = d->CreateTexture2D(&x, nullptr, &couleur);
            if (SUCCEEDED(r)) r = d->CreateRenderTargetView(couleur.Get(), nullptr, &versCouleur);
            if (SUCCEEDED(r)) r = d->CreateShaderResourceView(couleur.Get(), nullptr, &lireCouleur);
            x.Format = DXGI_FORMAT_R32G8X24_TYPELESS;
            x.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
            if (SUCCEEDED(r)) r = d->CreateTexture2D(&x, nullptr, &prof);
            D3D11_DEPTH_STENCIL_VIEW_DESC dv{};
            dv.Format = DXGI_FORMAT_D32_FLOAT_S8X24_UINT;
            dv.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
            if (SUCCEEDED(r)) r = d->CreateDepthStencilView(prof.Get(), &dv, &versProf);
            D3D11_SHADER_RESOURCE_VIEW_DESC sv{};
            sv.Format = DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS;
            sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
            sv.Texture2D.MipLevels = 1;
            if (SUCCEEDED(r)) r = d->CreateShaderResourceView(prof.Get(), &sv, &lireProf);
            if (FAILED(r)) {
                tw = th = 0;
                return rate("image", r);
            }
        }
        if (pixels > points) {
            sortie.Reset(); relecture.Reset(); versSortie.Reset();
            points = 0;
            D3D11_BUFFER_DESC x{UINT(pixels) * 4, D3D11_USAGE_DEFAULT, D3D11_BIND_UNORDERED_ACCESS, 0, D3D11_RESOURCE_MISC_BUFFER_STRUCTURED, 4};
            HRESULT r = d->CreateBuffer(&x, nullptr, &sortie);
            if (SUCCEEDED(r)) r = d->CreateUnorderedAccessView(sortie.Get(), nullptr, &versSortie);
            x.Usage = D3D11_USAGE_STAGING;
            x.BindFlags = 0;
            x.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            if (SUCCEEDED(r)) r = d->CreateBuffer(&x, nullptr, &relecture);
            if (FAILED(r))
                return rate("relecture", r);
            points = pixels;
        }
        return true;
    }

    std::shared_ptr<Objet> objet(const Modele3D &m)
    {
        if (const auto o = std::static_pointer_cast<Objet>(m.carte.p); o && o->session == session)
            return o;
        auto o = std::make_shared<Objet>();
        o->session = session;
        std::vector<Sommet> s;
        std::vector<quint32> ix;
        for (const PrimitiveModele &pr : m.primitives)
            o->couleurs = o->couleurs || !pr.couleurs.isEmpty();
        for (const PrimitiveModele &pr : m.primitives) {
            const quint32 base = quint32(s.size());
            for (qsizetype i = 0; i < pr.sommets.size(); ++i) {
                const SommetModele &x = pr.sommets[i];
                s.push_back({{x.p.x(), x.p.y(), x.p.z()}, {x.n.x(), x.n.y(), x.n.z()}, {x.uv.x(), x.uv.y()}, i < pr.couleurs.size() ? pr.couleurs[i] : 0xffffffffu});
            }
            o->departs.push_back(int(ix.size()));
            for (qsizetype k = 0; k + 2 < pr.indices.size(); k += 3)
                for (int i = 0; i < 3; ++i)
                    ix.push_back(base + pr.indices[k + i]);
            o->nombres.push_back(int(ix.size()) - o->departs.back());
        }
        if (!tableau(o->sommets, s.data(), s.size(), sizeof(Sommet)) || !tableau(o->indices, ix.data(), ix.size(), 4))
            return nullptr;
        m.carte.p = o;
        return o;
    }

    bool image(const QImage &q, ID3D11ShaderResourceView **v)
    {
        *v = nullptr;
        if (q.isNull())
            return true;
        auto it = images.constFind(q.cacheKey());
        if (it == images.constEnd()) {
            if (q.width() > 16384 || q.height() > 16384 || q.format() != QImage::Format_ARGB32)
                return rate("texture", E_INVALIDARG);
            Image i;
            i.octets = q.sizeInBytes();
            if (octetsImages + i.octets > limiteImages) {
                c->ClearState();
                images.clear();
                octetsImages = 0;
            }
            const D3D11_TEXTURE2D_DESC x{UINT(q.width()), UINT(q.height()), 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, {1, 0}, D3D11_USAGE_IMMUTABLE, D3D11_BIND_SHADER_RESOURCE, 0, 0};
            const D3D11_SUBRESOURCE_DATA s{q.constBits(), UINT(q.bytesPerLine()), 0};
            ComPtr<ID3D11Texture2D> t;
            HRESULT r = d->CreateTexture2D(&x, &s, &t);
            if (SUCCEEDED(r)) r = d->CreateShaderResourceView(t.Get(), nullptr, &i.v);
            if (FAILED(r))
                return rate("texture", r);
            octetsImages += i.octets;
            it = images.insert(q.cacheKey(), i);
        }
        *v = it->v.Get();
        return true;
    }

    bool preparerScene(const Scene3D *s)
    {
        for (size_t i = 0; i < scenes.size(); ++i)
            if (scenes[i]->numero == (s ? s->numero : 0) && (!s || s->numero)) {
                sc = scenes[i];
                std::rotate(scenes.begin(), scenes.begin() + qsizetype(i), scenes.begin() + qsizetype(i) + 1);
                return true;
            }
        auto nouvelle = std::make_shared<SceneCarte>();
        QStringList &ids = nouvelle->ids;
        auto &[numero, ids2, lums, plans, mailles, cartes, alphas] = *nouvelle;
        auto numeroDe = [&](const QString &id) {
            const int i = int(ids.indexOf(id));
            if (i >= 0)
                return i;
            ids << id;
            return int(ids.size()) - 1;
        };
        std::vector<Lum> l;
        std::vector<Plan> p;
        std::vector<Maille> m;
        std::vector<float> ca;
        std::vector<uchar> al;
        if (s) {
            for (const LumiereScene &x : s->lumieres) {
                Lum y{};
                trois(y.pos, x.position);
                trois(y.dir, x.direction);
                trois(y.coul, x.couleur);
                y.genre = x.genre;
                y.cosExt = float(x.cosExterieur);
                y.cosInt = float(x.cosInterieur);
                y.portee = float(x.portee);
                y.ombres = x.ombres;
                y.obsc = float(x.obscurite);
                l.push_back(y);
            }
            for (const ProjecteurOmbre &x : s->ombres) {
                Plan y{};
                trois(y.o, x.origine);
                trois(y.ex, x.ex);
                trois(y.ey, x.ey);
                y.id = numeroDe(x.id);
                y.debut = int(al.size());
                y.ech = float(x.echelle);
                y.coin[0] = float(x.rect.x());
                y.coin[1] = float(x.rect.y());
                y.w = x.alpha.width();
                y.h = x.alpha.height();
                for (int j = 0; j < y.h; ++j) {
                    const QRgb *li = reinterpret_cast<const QRgb *>(x.alpha.constScanLine(j));
                    for (int i = 0; i < y.w; ++i)
                        al.push_back(uchar(qAlpha(li[i])));
                }
                p.push_back(y);
            }
            size_t total = 0;
            for (const OmbreMaillage &x : s->maillages)
                total += x.fine.size() + x.grosse.size() * 2;
            ca.reserve(total);
            auto ajoute = [&](const std::vector<float> &v) {
                const int o = int(ca.size());
                ca.insert(ca.end(), v.begin(), v.end());
                return o;
            };
            for (const OmbreMaillage &x : s->maillages) {
                Maille y{};
                trois(y.oeil, x.oeil);
                trois(y.ax, x.ax);
                trois(y.ay, x.ay);
                trois(y.az, x.az);
                y.id = numeroDe(x.id);
                y.lumiere = x.lumiere;
                y.persp = x.perspective;
                y.demi = x.demi;
                y.rayon = x.rayon;
                y.nf = x.nf;
                y.ng = x.ng;
                y.fine = ajoute(x.fine);
                y.grosse = ajoute(x.grosse);
                y.plein = ajoute(x.plein);
                m.push_back(y);
            }
        }
        if (!tableau(lums, l.data(), l.size(), sizeof(Lum)) || !tableau(plans, p.data(), p.size(), sizeof(Plan)) ||
            !tableau(mailles, m.data(), m.size(), sizeof(Maille)) || !tableau(cartes, ca.data(), ca.size(), 4))
            return false;
        alphas = {};
        if (al.empty())
            al.push_back(0);
        const D3D11_BUFFER_DESC x{UINT(al.size()), D3D11_USAGE_IMMUTABLE, D3D11_BIND_SHADER_RESOURCE, 0, 0, 0};
        const D3D11_SUBRESOURCE_DATA su{al.data(), 0, 0};
        D3D11_SHADER_RESOURCE_VIEW_DESC sv{};
        sv.Format = DXGI_FORMAT_R8_UNORM;
        sv.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
        sv.Buffer.NumElements = UINT(al.size());
        HRESULT r = d->CreateBuffer(&x, &su, &alphas.b);
        if (SUCCEEDED(r)) r = d->CreateShaderResourceView(alphas.b.Get(), &sv, &alphas.v);
        if (FAILED(r))
            return rate("ombres", r);
        nouvelle->numero = s ? s->numero : 0;
        sc = nouvelle;
        if (!s || s->numero) {
            scenes.insert(scenes.begin(), sc);
            if (scenes.size() > 8)
                scenes.pop_back();
        }
        return true;
    }

    bool preparerEnvironnement(const Environnement *e)
    {
        const quint64 marque = e ? e->numero : 0;
        if (marque == envMarque && envPx.v)
            return true;
        envMarque = 0;
        std::vector<Niveau> n;
        std::vector<QVector3D> px;
        auto ajoute = [&](const PanoramaEnv &p) {
            n.push_back({int(px.size()), p.w, p.h, 0});
            px.insert(px.end(), p.px.begin(), p.px.end());
        };
        if (e) {
            for (const PanoramaEnv &p : e->niveaux)
                ajoute(p);
            ajoute(e->diffus);
        }
        if (e && n.size() != 7)
            return rate("environnement", E_INVALIDARG);
        if (!tableau(niveaux, n.data(), n.size(), sizeof(Niveau)) || !tableau(envPx, px.data(), px.size(), 12))
            return false;
        envMarque = marque;
        return true;
    }

    // profondeur commune des objets de l'image, sur la carte
    std::shared_ptr<Profondeur> commune(ProfondeurObjets &z)
    {
        if (const auto p = std::static_pointer_cast<Profondeur>(z.carte); p && p->session == session)
            return p;
        auto p = std::make_shared<Profondeur>();
        p->session = session;
        p->w = z.w;
        p->h = z.h;
        if (z.w > 16384 || z.h > 16384)
            return nullptr;
        const D3D11_TEXTURE2D_DESC x{UINT(z.w), UINT(z.h), 1, 1, DXGI_FORMAT_R32_FLOAT, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS, 0, 0};
        const D3D11_SUBRESOURCE_DATA s{z.inverse.data(), UINT(z.w) * 4, 0};
        HRESULT r = d->CreateTexture2D(&x, z.inverse.empty() ? nullptr : &s, &p->t);
        if (SUCCEEDED(r)) r = d->CreateShaderResourceView(p->t.Get(), nullptr, &p->lire);
        if (SUCCEEDED(r)) r = d->CreateUnorderedAccessView(p->t.Get(), nullptr, &p->ecrire);
        if (FAILED(r)) {
            rate("profondeur", r);
            return nullptr;
        }
        if (z.inverse.empty()) {
            const float zero[4] = {};
            c->ClearUnorderedAccessViewFloat(p->ecrire.Get(), zero);
        }
        z.inverse.clear();                           // la carte tient maintenant la seule bonne copie
        z.carte = p;
        return p;
    }

    bool dessiner(QImage &img, const Modele3D &m, const VueModele &v, const Reglage &g);
};

Moteur &moteur()
{
    static Moteur *m = new Moteur;                   // jamais détruit : le pilote peut être déjà déchargé à la fermeture
    return *m;
}
QMutex &verrou()
{
    static QMutex v;
    return v;
}
bool s_actif = true;

bool Moteur::dessiner(QImage &img, const Modele3D &m, const VueModele &v, const Reglage &g)
{
    const int Wi = img.width(), Hi = img.height();
    const QMatrix4x4 pc = v.camera * v.placement;
    // place à l'écran : les 8 coins de la boîte ; un coin derrière la caméra : toute l'image
    double x0 = 1e18, y0 = 1e18, x1 = -1e18, y1 = -1e18;
    bool dedans = true, unDevant = false;
    for (int k = 0; k < 8; ++k) {
        const QVector3D q = pc.map(QVector3D(k & 1 ? m.max.x() : m.min.x(), k & 2 ? m.max.y() : m.min.y(), k & 4 ? m.max.z() : m.min.z()));
        unDevant = unDevant || q.z() >= 1;
        dedans = dedans && q.z() >= 1;
        if (q.z() < 1)
            continue;
        const double x = (v.largeur / 2 + v.zoom * q.x() / q.z()) * v.echelle, y = (v.hauteur / 2 + v.zoom * q.y() / q.z()) * v.echelle;
        x0 = std::min(x0, x); x1 = std::max(x1, x);
        y0 = std::min(y0, y); y1 = std::max(y1, y);
    }
    if (!unDevant)
        return true;                                 // tout est derrière la caméra
    if (!dedans)
        x0 = y0 = 0, x1 = Wi, y1 = Hi;
    auto borne = [](double x, int max) { return int(std::clamp(x, 0.0, double(max))); };
    const int bx0 = borne(std::floor(x0) - 1, Wi), by0 = borne(std::floor(y0) - 1, Hi), bx1 = borne(std::ceil(x1) + 1, Wi), by1 = borne(std::ceil(y1) + 1, Hi);
    if (bx1 <= bx0 || by1 <= by0)
        return true;
    const int bw = bx1 - bx0, bh = by1 - by0, ss = qint64(bw) * bh <= 4000000 ? 2 : 1, gw = bw * ss, gh = bh * ss;
    if (Wi * ss > 32000 || Hi * ss > 32000 || gw > 16384 || gh > 16384)
        return rate("taille", E_INVALIDARG);
    QElapsedTimer montre;
    montre.start();
    const auto ob = objet(m);
    if (!ob || !cibles(gw, gh, bw * bh) || !preparerScene(v.scene) || !preparerEnvironnement(g.env))
        return false;
    ProfondeurObjets *z = v.profondeur && v.profondeur->w == Wi * 2 && v.profondeur->h == Hi * 2 ? v.profondeur : nullptr;
    const auto cm = z ? commune(*z) : nullptr;
    if (z && !cm)
        return false;
    // images des matières (avant de brancher quoi que ce soit)
    const size_t np = ob->departs.size();
    std::vector<std::array<ID3D11ShaderResourceView *, 4>> ims(np);
    qint64 besoin = 0;
    for (const MatiereModele &x : m.matieres)
        besoin += x.texture.sizeInBytes() + x.textureMetal.sizeInBytes() + x.textureNormale.sizeInBytes() + x.textureEmission.sizeInBytes();
    if (besoin > limiteImages)
        return rate("textures", E_OUTOFMEMORY);
    if (octetsImages + besoin > limiteImages) {      // place faite une fois pour toutes : rien ne part pendant ce dessin
        images.clear();
        octetsImages = 0;
    }
    bool reliefs = false;
    for (const MatiereModele &x : m.matieres)
        reliefs = reliefs || !x.textureNormale.isNull();
    for (size_t i = 0; i < np; ++i) {
        const int k = m.primitives[qsizetype(i)].matiere;
        ims[i] = {};
        if (k < 0 || k >= m.matieres.size())
            continue;
        const MatiereModele &x = m.matieres[k];
        if (!image(x.texture, &ims[i][0]) || (g.env && !image(x.textureMetal, &ims[i][1])) || !image(x.textureNormale, &ims[i][2]) ||
            !image(x.textureEmission, &ims[i][3]))
            return false;
    }

    Obj o{};
    std::memcpy(o.placement, v.placement.transposed().constData(), 64);
    std::memcpy(o.camPlacement, pc.transposed().constData(), 64);
    const QMatrix3x3 nm = v.placement.normalMatrix(), nc = v.camera.normalMatrix();
    for (int l = 0; l < 3; ++l)
        for (int k = 0; k < 3; ++k) {
            o.nm[l * 4 + k] = nm(l, k);
            o.nc[l * 4 + k] = nc(l, k);
        }
    o.ecran[0] = float(2 * v.zoom * v.echelle / Wi);
    o.ecran[1] = float(v.largeur * v.echelle / Wi - 1);
    o.ecran[2] = float(-2 * v.zoom * v.echelle / Hi);
    o.ecran[3] = float(1 - v.hauteur * v.echelle / Hi);
    trois(o.oeil, v.camera.inverted().map(QVector3D(0, 0, 0)));
    o.oeil[3] = float(v.brillance);
    trois(o.teinte, v.teinte);
    o.teinte[3] = reliefs;
    o.envr[0] = g.force; o.envr[1] = g.ca; o.envr[2] = g.sa; o.envr[3] = g.envEclaire;
    o.matiere[0] = v.matiere; o.matiere[1] = float(v.metal); o.matiere[2] = float(v.rugosite); o.matiere[3] = g.env != nullptr;
    const bool scene = v.scene && v.scene->active();
    o.nombres[0] = scene ? int(v.scene->lumieres.size()) : 0;
    o.nombres[1] = scene ? int(v.scene->ombres.size()) : 0;
    o.nombres[2] = scene ? int(v.scene->maillages.size()) : 0;
    o.nombres[3] = scene ? int(sc->ids.indexOf(v.id)) : -1;
    if (o.nombres[3] < 0)
        o.nombres[3] = -2;
    o.zone[0] = bx0 * ss; o.zone[1] = by0 * ss; o.zone[2] = 2 / ss; o.zone[3] = z != nullptr;
    o.divers[0] = v.recoitOmbres; o.divers[1] = scene; o.divers[2] = ob->couleurs;

    c->ClearState();
    if (!remplir(cObjet.Get(), o))
        return rate("constantes", E_FAIL);
    const float rien[4] = {};
    c->ClearRenderTargetView(versCouleur.Get(), rien);
    c->ClearDepthStencilView(versProf.Get(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 0, 0);
    ID3D11Buffer *cb[] = {cObjet.Get(), cMatiere.Get()};
    ID3D11ShaderResourceView *lus[] = {ob->sommets.v.Get(), ob->indices.v.Get(), sc->lums.v.Get(), sc->plans.v.Get(), sc->mailles.v.Get(),
                                       sc->cartes.v.Get(), sc->alphas.v.Get(), envPx.v.Get(), niveaux.v.Get(), cm ? cm->lire.Get() : nullptr};
    const D3D11_VIEWPORT vp{float(-bx0 * ss), float(-by0 * ss), float(Wi * ss), float(Hi * ss), 0, 1};
    c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    c->VSSetShader(vs.Get(), nullptr, 0);
    c->VSSetConstantBuffers(0, 2, cb);
    c->PSSetConstantBuffers(0, 2, cb);
    c->VSSetShaderResources(0, 2, lus);
    c->PSSetShaderResources(0, 10, lus);
    c->PSSetSamplers(0, 1, doux.GetAddressOf());
    c->RSSetState(raster.Get());
    c->RSSetViewports(1, &vp);
    ID3D11RenderTargetView *rt = versCouleur.Get();
    for (int passe = 0; passe < 2; ++passe) {        // 1 : quel triangle est devant ; 2 : sa couleur
        c->OMSetRenderTargets(passe, passe ? &rt : nullptr, versProf.Get());
        c->OMSetDepthStencilState(passe ? egal.Get() : devant.Get(), 0);
        c->PSSetShader(passe ? ps.Get() : nullptr, nullptr, 0);
        const int bandes = passe ? std::min(parts, gh) : 1;
        for (int b = 0; b < bandes; ++b) {
            const D3D11_RECT coupe{0, LONG(qint64(gh) * b / bandes), gw, LONG(qint64(gh) * (b + 1) / bandes)};
            c->RSSetScissorRects(1, &coupe);
            for (size_t i = 0; i < np; ++i) {
                if (!ob->nombres[i])
                    continue;
                Mat x{};
                const int k = m.primitives[qsizetype(i)].matiere;
                x.couleur[0] = x.couleur[1] = x.couleur[2] = x.couleur[3] = 1;
                x.metalRug[1] = 0.5f;
                if (k >= 0 && k < m.matieres.size()) {
                    const MatiereModele &q = m.matieres[k];
                    trois(x.couleur, q.couleur.toVector3D());
                    x.couleur[3] = q.couleur.w();
                    trois(x.emission, q.emission);
                    x.emission[3] = q.forceNormale;
                    x.metalRug[0] = q.metal;
                    x.metalRug[1] = q.rugosite;
                }
                for (int j = 0; j < 4; ++j)
                    x.images[j] = ims[i][size_t(j)] != nullptr;
                x.depart[0] = ob->departs[i];
                if (!remplir(cMatiere.Get(), x))
                    return rate("constantes", E_FAIL);
                c->PSSetShaderResources(10, 4, ims[i].data());
                c->Draw(UINT(ob->nombres[i]), 0);
            }
            if (passe)
                c->Flush();
        }
    }
    // moyenne par pixel, profondeur commune, relecture
    c->ClearState();
    const int fin[8] = {bw, bh, ss, 0, bx0 * ss, by0 * ss, 2 / ss, 0};
    if (!remplir(cFin.Get(), fin))
        return rate("constantes", E_FAIL);
    ID3D11ShaderResourceView *lu[] = {lireCouleur.Get(), lireProf.Get()};
    c->CSSetConstantBuffers(0, 1, cFin.GetAddressOf());
    c->CSSetShaderResources(0, 2, lu);
    c->CSSetUnorderedAccessViews(0, 1, versSortie.GetAddressOf(), nullptr);
    c->CSSetShader(moyenne.Get(), nullptr, 0);
    c->Dispatch(UINT(bw + 7) / 8, UINT(bh + 7) / 8, 1);
    if (cm && v.ecrireProfondeur) {
        c->CSSetUnorderedAccessViews(1, 1, cm->ecrire.GetAddressOf(), nullptr);
        c->CSSetShader(ajouter.Get(), nullptr, 0);
        c->Dispatch(UINT(gw + 7) / 8, UINT(gh + 7) / 8, 1);
    }
    c->ClearState();
    const D3D11_BOX part{0, 0, 0, UINT(bw) * UINT(bh) * 4, 1, 1};
    c->CopySubresourceRegion(relecture.Get(), 0, 0, 0, 0, sortie.Get(), 0, &part);
    D3D11_MAPPED_SUBRESOURCE lue;
    if (const HRESULT r = c->Map(relecture.Get(), 0, D3D11_MAP_READ, 0, &lue); FAILED(r)) {
        perdue("relecture", d->GetDeviceRemovedReason() != S_OK ? d->GetDeviceRemovedReason() : r);
        return false;
    }
    if (d->GetDeviceRemovedReason() != S_OK) {
        c->Unmap(relecture.Get(), 0);
        perdue("carte perdue", d->GetDeviceRemovedReason());
        return false;
    }
    {
        const QImage dessin(static_cast<const uchar *>(lue.pData), bw, bh, bw * 4, QImage::Format_ARGB32_Premultiplied);
        QPainter pt(&img);
        pt.drawImage(bx0, by0, dessin);
    }
    c->Unmap(relecture.Get(), 0);
    const qint64 ms = montre.elapsed();
    parts = std::clamp(int(ms / 60), 4, 64);         // chaque bande reste courte
    return true;
}

} // namespace

void activer(bool oui)
{
    QMutexLocker l(&verrou());
    s_actif = oui;
}

bool active()
{
    QMutexLocker l(&verrou());
    return s_actif;
}

QString nom()
{
    QMutexLocker l(&verrou());
    return moteur().demarrer() ? moteur().nom : QString();
}

QString erreur()
{
    QMutexLocker l(&verrou());
    return moteur().erreur;
}

bool dessiner(QImage &img, const Modele3D &m, const VueModele &v, const Reglage &g)
{
    QMutexLocker l(&verrou());
    return s_actif && moteur().demarrer() && moteur().dessiner(img, m, v, g);
}

void rapatrier(ProfondeurObjets &z)
{
    if (z.inverse.empty())
        z.inverse.assign(size_t(z.w) * z.h, 0.f);
    if (!z.carte)
        return;
    QMutexLocker l(&verrou());
    Moteur &m = moteur();
    const auto p = std::static_pointer_cast<Profondeur>(z.carte);
    z.carte.reset();
    if (p->session != m.session)
        return;
    D3D11_TEXTURE2D_DESC x;
    p->t->GetDesc(&x);
    x.Usage = D3D11_USAGE_STAGING;
    x.BindFlags = 0;
    x.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> t;
    if (FAILED(m.d->CreateTexture2D(&x, nullptr, &t)))
        return;
    m.c->CopyResource(t.Get(), p->t.Get());
    D3D11_MAPPED_SUBRESOURCE lue;
    if (FAILED(m.c->Map(t.Get(), 0, D3D11_MAP_READ, 0, &lue)))
        return;
    for (int y = 0; y < z.h; ++y)
        std::memcpy(z.inverse.data() + size_t(y) * z.w, static_cast<const char *>(lue.pData) + size_t(y) * lue.RowPitch, size_t(z.w) * 4);
    m.c->Unmap(t.Get(), 0);
}

} // namespace motion::carte3d
