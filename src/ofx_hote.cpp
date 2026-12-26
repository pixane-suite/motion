// Hôte OpenFX de Pixane Motion (voir ofx_hote.h).
#include "ofx_hote.h"

#include "ofxCore.h"
#include "ofxImageEffect.h"
#include "ofxMemory.h"
#include "ofxMessage.h"
#include "ofxMultiThread.h"
#include "ofxParam.h"
#include "ofxProperty.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QHash>
#include <QMutex>
#include <QSet>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>


// texte montré à l'utilisateur, dans sa langue
static QString trm(const char *s) { return QCoreApplication::translate("motion", s); }

#ifdef _WIN32
#include <windows.h>

#endif

#ifndef N_
#define N_(x) x
#endif

namespace motion::ofx {
namespace {

// ------------------------------------------------------------------ ensembles de propriétés
struct Valeur {
    std::string s;
    double d = 0;
    int i = 0;
    void *p = nullptr;
};

struct Proprietes {
    std::map<std::string, std::vector<Valeur>> m;
    void chaine(const char *nom, std::initializer_list<const char *> v)
    {
        auto &x = m[nom];
        x.clear();
        for (const char *s : v) {
            Valeur a;
            a.s = s;
            x.push_back(a);
        }
    }
    void entier(const char *nom, std::initializer_list<int> v)
    {
        auto &x = m[nom];
        x.clear();
        for (int n : v) {
            Valeur a;
            a.i = n;
            a.d = n;
            x.push_back(a);
        }
    }
    void reel(const char *nom, std::initializer_list<double> v)
    {
        auto &x = m[nom];
        x.clear();
        for (double n : v) {
            Valeur a;
            a.d = n;
            a.i = int(n);
            x.push_back(a);
        }
    }
    void pointeur(const char *nom, void *p)
    {
        auto &x = m[nom];
        x.assign(1, Valeur{});
        x[0].p = p;
    }
    std::string texte(const char *nom, int i = 0) const
    {
        const auto it = m.find(nom);
        return it != m.end() && i < int(it->second.size()) ? it->second[size_t(i)].s : std::string();
    }
    std::vector<std::string> textes(const char *nom) const
    {
        std::vector<std::string> r;
        if (const auto it = m.find(nom); it != m.end())
            for (const Valeur &v : it->second)
                r.push_back(v.s);
        return r;
    }
    std::vector<double> reels(const char *nom) const
    {
        std::vector<double> r;
        if (const auto it = m.find(nom); it != m.end())
            for (const Valeur &v : it->second)
                r.push_back(v.d);
        return r;
    }
    bool existe(const char *nom) const { return m.count(nom) > 0; }
};

Proprietes *P(OfxPropertySetHandle h) { return reinterpret_cast<Proprietes *>(h); }
OfxPropertySetHandle H(Proprietes *p) { return reinterpret_cast<OfxPropertySetHandle>(p); }

// une valeur lue : la propriété doit exister ; l'indice, être dans la dimension
Valeur *lire(OfxPropertySetHandle h, const char *nom, int i, OfxStatus &st)
{
    if (!h || !nom) {
        st = kOfxStatErrBadHandle;
        return nullptr;
    }
    auto it = P(h)->m.find(nom);
    if (it == P(h)->m.end()) {
        st = kOfxStatErrUnknown;
        return nullptr;
    }
    if (i < 0 || i >= int(it->second.size())) {
        st = kOfxStatErrBadIndex;
        return nullptr;
    }
    st = kOfxStatOK;
    return &it->second[size_t(i)];
}

Valeur *ecrire(OfxPropertySetHandle h, const char *nom, int i)
{
    if (!h || !nom || i < 0)
        return nullptr;
    auto &x = P(h)->m[nom];
    if (int(x.size()) <= i)
        x.resize(size_t(i) + 1);
    return &x[size_t(i)];
}

OfxStatus setPointer(OfxPropertySetHandle h, const char *n, int i, void *v)
{
    Valeur *x = ecrire(h, n, i);
    return x ? (x->p = v, kOfxStatOK) : kOfxStatErrBadHandle;
}
OfxStatus setString(OfxPropertySetHandle h, const char *n, int i, const char *v)
{
    Valeur *x = ecrire(h, n, i);
    return x ? (x->s = v ? v : "", kOfxStatOK) : kOfxStatErrBadHandle;
}
OfxStatus setDouble(OfxPropertySetHandle h, const char *n, int i, double v)
{
    Valeur *x = ecrire(h, n, i);
    return x ? (x->d = v, x->i = int(v), kOfxStatOK) : kOfxStatErrBadHandle;
}
OfxStatus setInt(OfxPropertySetHandle h, const char *n, int i, int v)
{
    Valeur *x = ecrire(h, n, i);
    return x ? (x->i = v, x->d = v, kOfxStatOK) : kOfxStatErrBadHandle;
}
OfxStatus setPointerN(OfxPropertySetHandle h, const char *n, int c, void *const *v)
{
    if (!h || !n)
        return kOfxStatErrBadHandle;
    P(h)->m[n].resize(size_t(std::max(0, c)));
    for (int i = 0; i < c; ++i)
        setPointer(h, n, i, v[i]);
    return kOfxStatOK;
}
OfxStatus setStringN(OfxPropertySetHandle h, const char *n, int c, const char *const *v)
{
    if (!h || !n)
        return kOfxStatErrBadHandle;
    P(h)->m[n].resize(size_t(std::max(0, c)));
    for (int i = 0; i < c; ++i)
        setString(h, n, i, v[i]);
    return kOfxStatOK;
}
OfxStatus setDoubleN(OfxPropertySetHandle h, const char *n, int c, const double *v)
{
    if (!h || !n)
        return kOfxStatErrBadHandle;
    P(h)->m[n].resize(size_t(std::max(0, c)));
    for (int i = 0; i < c; ++i)
        setDouble(h, n, i, v[i]);
    return kOfxStatOK;
}
OfxStatus setIntN(OfxPropertySetHandle h, const char *n, int c, const int *v)
{
    if (!h || !n)
        return kOfxStatErrBadHandle;
    P(h)->m[n].resize(size_t(std::max(0, c)));
    for (int i = 0; i < c; ++i)
        setInt(h, n, i, v[i]);
    return kOfxStatOK;
}
OfxStatus getPointer(OfxPropertySetHandle h, const char *n, int i, void **v)
{
    OfxStatus st;
    if (Valeur *x = lire(h, n, i, st))
        *v = x->p;
    return st;
}
OfxStatus getString(OfxPropertySetHandle h, const char *n, int i, char **v)
{
    OfxStatus st;
    if (Valeur *x = lire(h, n, i, st))
        *v = const_cast<char *>(x->s.c_str());
    return st;
}
OfxStatus getDouble(OfxPropertySetHandle h, const char *n, int i, double *v)
{
    OfxStatus st;
    if (Valeur *x = lire(h, n, i, st))
        *v = x->d;
    return st;
}
OfxStatus getInt(OfxPropertySetHandle h, const char *n, int i, int *v)
{
    OfxStatus st;
    if (Valeur *x = lire(h, n, i, st))
        *v = x->i;
    return st;
}
OfxStatus getPointerN(OfxPropertySetHandle h, const char *n, int c, void **v)
{
    for (int i = 0; i < c; ++i)
        if (const OfxStatus st = getPointer(h, n, i, v + i); st != kOfxStatOK)
            return st;
    return kOfxStatOK;
}
OfxStatus getStringN(OfxPropertySetHandle h, const char *n, int c, char **v)
{
    for (int i = 0; i < c; ++i)
        if (const OfxStatus st = getString(h, n, i, v + i); st != kOfxStatOK)
            return st;
    return kOfxStatOK;
}
OfxStatus getDoubleN(OfxPropertySetHandle h, const char *n, int c, double *v)
{
    for (int i = 0; i < c; ++i)
        if (const OfxStatus st = getDouble(h, n, i, v + i); st != kOfxStatOK)
            return st;
    return kOfxStatOK;
}
OfxStatus getIntN(OfxPropertySetHandle h, const char *n, int c, int *v)
{
    for (int i = 0; i < c; ++i)
        if (const OfxStatus st = getInt(h, n, i, v + i); st != kOfxStatOK)
            return st;
    return kOfxStatOK;
}
OfxStatus reset(OfxPropertySetHandle h, const char *n)
{
    if (!h || !n)
        return kOfxStatErrBadHandle;
    return P(h)->m.count(n) ? kOfxStatOK : kOfxStatErrUnknown;
}
OfxStatus dimension(OfxPropertySetHandle h, const char *n, int *c)
{
    if (!h || !n)
        return kOfxStatErrBadHandle;
    const auto it = P(h)->m.find(n);
    if (it == P(h)->m.end())
        return kOfxStatErrUnknown;
    *c = int(it->second.size());
    return kOfxStatOK;
}

OfxPropertySuiteV1 suiteProprietes = {setPointer,  setString,  setDouble,  setInt,     setPointerN, setStringN, setDoubleN,
                                      setIntN,     getPointer, getString,  getDouble,  getInt,      getPointerN, getStringN,
                                      getDoubleN,  getIntN,    reset,      dimension};

// ------------------------------------------------------------------ réglages, plans (clips), effets
struct Param {
    std::string type, nom;
    Proprietes props;
    std::vector<double> v;      // valeur courante (nombres, cases, listes, couleurs 0..1)
    std::string s;              // texte
};

struct Params {
    Proprietes props;
    std::vector<std::unique_ptr<Param>> liste;
    Param *trouver(const char *nom)
    {
        for (auto &p : liste)
            if (p->nom == nom)
                return p.get();
        return nullptr;
    }
};

struct Plan {                   // « clip » : l'image d'entrée (Source) ou de sortie (Output)
    std::string nom;
    Proprietes props;
    std::vector<float> f;       // pixels RGBA flottants, de bas en haut
    std::vector<uchar> o;       // ou 8 bits
    int l = 0, h = 0;
};

struct EffetOfx {
    Proprietes props;
    Params params;
    std::map<std::string, std::unique_ptr<Plan>> plans;
};

EffetOfx *E(OfxImageEffectHandle h) { return reinterpret_cast<EffetOfx *>(h); }
Plan *C(OfxImageClipHandle h) { return reinterpret_cast<Plan *>(h); }
Param *R(OfxParamHandle h) { return reinterpret_cast<Param *>(h); }
Params *RS(OfxParamSetHandle h) { return reinterpret_cast<Params *>(h); }

QMutex verrouImages;
QSet<Proprietes *> images;     // images données au module (à rendre par clipReleaseImage)

OfxStatus getPropertySet(OfxImageEffectHandle e, OfxPropertySetHandle *p)
{
    if (!e)
        return kOfxStatErrBadHandle;
    *p = H(&E(e)->props);
    return kOfxStatOK;
}
OfxStatus getParamSet(OfxImageEffectHandle e, OfxParamSetHandle *p)
{
    if (!e)
        return kOfxStatErrBadHandle;
    *p = reinterpret_cast<OfxParamSetHandle>(&E(e)->params);
    return kOfxStatOK;
}
OfxStatus clipDefine(OfxImageEffectHandle e, const char *nom, OfxPropertySetHandle *p)
{
    if (!e || !nom)
        return kOfxStatErrBadHandle;
    auto &c = E(e)->plans[nom];
    if (!c) {
        c = std::make_unique<Plan>();
        c->nom = nom;
        c->props.chaine(kOfxPropName, {nom});
        c->props.entier(kOfxImageClipPropOptional, {0});
        c->props.entier(kOfxImageClipPropIsMask, {0});
    }
    *p = H(&c->props);
    return kOfxStatOK;
}
OfxStatus clipGetHandle(OfxImageEffectHandle e, const char *nom, OfxImageClipHandle *c, OfxPropertySetHandle *p)
{
    if (!e || !nom)
        return kOfxStatErrBadHandle;
    const auto it = E(e)->plans.find(nom);
    if (it == E(e)->plans.end())
        return kOfxStatErrUnknown;
    *c = reinterpret_cast<OfxImageClipHandle>(it->second.get());
    if (p)
        *p = H(&it->second->props);
    return kOfxStatOK;
}
OfxStatus clipGetPropertySet(OfxImageClipHandle c, OfxPropertySetHandle *p)
{
    if (!c)
        return kOfxStatErrBadHandle;
    *p = H(&C(c)->props);
    return kOfxStatOK;
}
OfxStatus clipGetImage(OfxImageClipHandle ch, OfxTime, const OfxRectD *, OfxPropertySetHandle *imageHandle)
{
    if (!ch)
        return kOfxStatErrBadHandle;
    Plan *c = C(ch);
    if (c->l <= 0 || c->h <= 0)
        return kOfxStatFailed;
    auto *im = new Proprietes;
    const bool flottant = !c->f.empty();
    im->pointeur(kOfxImagePropData, flottant ? static_cast<void *>(c->f.data()) : static_cast<void *>(c->o.data()));
    im->entier(kOfxImagePropBounds, {0, 0, c->l, c->h});
    im->entier(kOfxImagePropRegionOfDefinition, {0, 0, c->l, c->h});
    im->entier(kOfxImagePropRowBytes, {c->l * 4 * (flottant ? 4 : 1)});
    im->chaine(kOfxImageEffectPropComponents, {kOfxImageComponentRGBA});
    im->chaine(kOfxImageEffectPropPixelDepth, {flottant ? kOfxBitDepthFloat : kOfxBitDepthByte});
    im->chaine(kOfxImageEffectPropPreMultiplication, {kOfxImagePreMultiplied});
    im->reel(kOfxImagePropPixelAspectRatio, {1.0});
    const std::vector<double> rs = c->props.reels(kOfxImageEffectPropRenderScale);
    im->reel(kOfxImageEffectPropRenderScale, {rs.size() > 0 ? rs[0] : 1.0, rs.size() > 1 ? rs[1] : 1.0});
    im->chaine(kOfxImagePropField, {kOfxImageFieldNone});
    im->chaine(kOfxImagePropUniqueIdentifier, {c->nom.c_str()});
    {
        QMutexLocker v(&verrouImages);
        images.insert(im);
    }
    *imageHandle = H(im);
    return kOfxStatOK;
}
OfxStatus clipReleaseImage(OfxPropertySetHandle h)
{
    QMutexLocker v(&verrouImages);
    if (!images.remove(P(h)))
        return kOfxStatErrBadHandle;
    delete P(h);
    return kOfxStatOK;
}
OfxStatus clipGetRegionOfDefinition(OfxImageClipHandle ch, OfxTime, OfxRectD *b)
{
    if (!ch)
        return kOfxStatErrBadHandle;
    const std::vector<double> rs = C(ch)->props.reels(kOfxImageEffectPropRenderScale);
    const double sx = rs.size() > 0 && rs[0] > 0 ? rs[0] : 1, sy = rs.size() > 1 && rs[1] > 0 ? rs[1] : 1;
    *b = {0, 0, C(ch)->l / sx, C(ch)->h / sy};
    return kOfxStatOK;
}
int abandon(OfxImageEffectHandle) { return 0; }

struct MemoireImage {
    std::vector<uchar> octets;
};
OfxStatus imageMemoryAlloc(OfxImageEffectHandle, size_t n, OfxImageMemoryHandle *m)
{
    auto *x = new (std::nothrow) MemoireImage;
    if (!x)
        return kOfxStatErrMemory;
    try {
        x->octets.resize(n);
    } catch (...) {
        delete x;
        return kOfxStatErrMemory;
    }
    *m = reinterpret_cast<OfxImageMemoryHandle>(x);
    return kOfxStatOK;
}
OfxStatus imageMemoryFree(OfxImageMemoryHandle m)
{
    delete reinterpret_cast<MemoireImage *>(m);
    return kOfxStatOK;
}
OfxStatus imageMemoryLock(OfxImageMemoryHandle m, void **p)
{
    if (!m)
        return kOfxStatErrBadHandle;
    *p = reinterpret_cast<MemoireImage *>(m)->octets.data();
    return kOfxStatOK;
}
OfxStatus imageMemoryUnlock(OfxImageMemoryHandle) { return kOfxStatOK; }

OfxImageEffectSuiteV1 suiteEffet = {getPropertySet,   getParamSet,      clipDefine,       clipGetHandle,
                                    clipGetPropertySet, clipGetImage,   clipReleaseImage, clipGetRegionOfDefinition,
                                    abandon,          imageMemoryAlloc, imageMemoryFree,  imageMemoryLock,
                                    imageMemoryUnlock};

// nombre de valeurs d'un réglage selon son type (0 : pas une valeur numérique)
int dimensions(const std::string &t)
{
    if (t == kOfxParamTypeInteger || t == kOfxParamTypeDouble || t == kOfxParamTypeBoolean || t == kOfxParamTypeChoice)
        return 1;
    if (t == kOfxParamTypeDouble2D || t == kOfxParamTypeInteger2D)
        return 2;
    if (t == kOfxParamTypeDouble3D || t == kOfxParamTypeInteger3D || t == kOfxParamTypeRGB)
        return 3;
    if (t == kOfxParamTypeRGBA)
        return 4;
    return 0;
}
bool entiers(const std::string &t)
{
    return t == kOfxParamTypeInteger || t == kOfxParamTypeInteger2D || t == kOfxParamTypeInteger3D || t == kOfxParamTypeBoolean ||
           t == kOfxParamTypeChoice;
}

OfxStatus paramDefine(OfxParamSetHandle s, const char *type, const char *nom, OfxPropertySetHandle *p)
{
    if (!s || !type || !nom)
        return kOfxStatErrBadHandle;
    if (RS(s)->trouver(nom))
        return kOfxStatErrExists;
    auto x = std::make_unique<Param>();
    x->type = type;
    x->nom = nom;
    x->props.chaine(kOfxParamPropType, {type});
    x->props.chaine(kOfxPropName, {nom});
    x->props.chaine(kOfxPropLabel, {nom});
    x->props.entier(kOfxParamPropAnimates, {1});
    x->props.entier(kOfxParamPropEnabled, {1});
    x->props.entier(kOfxParamPropSecret, {0});
    x->props.chaine(kOfxParamPropParent, {""});
    x->props.chaine(kOfxParamPropHint, {""});
    if (const int n = dimensions(type); n > 0) {
        auto &d = x->props.m[kOfxParamPropDefault];
        d.assign(size_t(n), Valeur{});
        if (std::string(type) == kOfxParamTypeRGB || std::string(type) == kOfxParamTypeRGBA)
            for (auto &v : d)
                v.d = 1;
    }
    if (std::string(type) == kOfxParamTypeString)
        x->props.chaine(kOfxParamPropDefault, {""});
    if (p)
        *p = H(&x->props);
    RS(s)->liste.push_back(std::move(x));
    return kOfxStatOK;
}
OfxStatus paramGetHandle(OfxParamSetHandle s, const char *nom, OfxParamHandle *h, OfxPropertySetHandle *p)
{
    if (!s || !nom)
        return kOfxStatErrBadHandle;
    Param *x = RS(s)->trouver(nom);
    if (!x)
        return kOfxStatErrUnknown;
    *h = reinterpret_cast<OfxParamHandle>(x);
    if (p)
        *p = H(&x->props);
    return kOfxStatOK;
}
OfxStatus paramSetGetPropertySet(OfxParamSetHandle s, OfxPropertySetHandle *p)
{
    if (!s)
        return kOfxStatErrBadHandle;
    *p = H(&RS(s)->props);
    return kOfxStatOK;
}
OfxStatus paramGetPropertySet(OfxParamHandle h, OfxPropertySetHandle *p)
{
    if (!h)
        return kOfxStatErrBadHandle;
    *p = H(&R(h)->props);
    return kOfxStatOK;
}

// valeur d'un réglage vers les pointeurs donnés par le module
OfxStatus donner(Param *x, va_list a)
{
    const int n = dimensions(x->type);
    if (x->type == kOfxParamTypeString || x->type == kOfxParamTypeCustom) {
        *va_arg(a, char **) = const_cast<char *>(x->s.c_str());
        return kOfxStatOK;
    }
    if (n == 0)
        return kOfxStatErrUnsupported;
    for (int i = 0; i < n; ++i) {
        const double v = i < int(x->v.size()) ? x->v[size_t(i)] : 0;
        if (entiers(x->type))
            *va_arg(a, int *) = int(std::lround(v));
        else
            *va_arg(a, double *) = v;
    }
    return kOfxStatOK;
}
OfxStatus prendre(Param *x, va_list a)
{
    const int n = dimensions(x->type);
    if (x->type == kOfxParamTypeString || x->type == kOfxParamTypeCustom) {
        const char *s = va_arg(a, const char *);
        x->s = s ? s : "";
        return kOfxStatOK;
    }
    if (n == 0)
        return kOfxStatErrUnsupported;
    x->v.resize(size_t(n));
    for (int i = 0; i < n; ++i)
        x->v[size_t(i)] = entiers(x->type) ? va_arg(a, int) : va_arg(a, double);
    return kOfxStatOK;
}
OfxStatus paramGetValue(OfxParamHandle h, ...)
{
    if (!h)
        return kOfxStatErrBadHandle;
    va_list a;
    va_start(a, h);
    const OfxStatus st = donner(R(h), a);
    va_end(a);
    return st;
}
OfxStatus paramGetValueAtTime(OfxParamHandle h, OfxTime t, ...)
{
    if (!h)
        return kOfxStatErrBadHandle;
    va_list a;
    va_start(a, t);
    const OfxStatus st = donner(R(h), a);   // valeur du temps rendu (les réglages sont posés pour chaque image)
    va_end(a);
    return st;
}
OfxStatus paramGetDerivative(OfxParamHandle h, OfxTime t, ...)
{
    if (!h)
        return kOfxStatErrBadHandle;
    va_list a;
    va_start(a, t);
    const int n = dimensions(R(h)->type);
    for (int i = 0; i < n; ++i)
        *va_arg(a, double *) = 0;
    va_end(a);
    return n ? kOfxStatOK : kOfxStatErrUnsupported;
}
OfxStatus paramGetIntegral(OfxParamHandle h, OfxTime t1, OfxTime t2, ...)
{
    if (!h)
        return kOfxStatErrBadHandle;
    va_list a;
    va_start(a, t2);
    const int n = dimensions(R(h)->type);
    for (int i = 0; i < n; ++i)
        *va_arg(a, double *) = (i < int(R(h)->v.size()) ? R(h)->v[size_t(i)] : 0) * (t2 - t1);
    va_end(a);
    return n ? kOfxStatOK : kOfxStatErrUnsupported;
}
OfxStatus paramSetValue(OfxParamHandle h, ...)
{
    if (!h)
        return kOfxStatErrBadHandle;
    va_list a;
    va_start(a, h);
    const OfxStatus st = prendre(R(h), a);
    va_end(a);
    return st;
}
OfxStatus paramSetValueAtTime(OfxParamHandle h, OfxTime t, ...)
{
    if (!h)
        return kOfxStatErrBadHandle;
    va_list a;
    va_start(a, t);
    const OfxStatus st = prendre(R(h), a);
    va_end(a);
    return st;
}
OfxStatus paramGetNumKeys(OfxParamHandle h, unsigned int *n)
{
    if (!h)
        return kOfxStatErrBadHandle;
    *n = 0;
    return kOfxStatOK;
}
OfxStatus paramGetKeyTime(OfxParamHandle, unsigned int, OfxTime *) { return kOfxStatErrBadIndex; }
OfxStatus paramGetKeyIndex(OfxParamHandle, OfxTime, int, int *) { return kOfxStatFailed; }
OfxStatus paramDeleteKey(OfxParamHandle, OfxTime) { return kOfxStatErrBadIndex; }
OfxStatus paramDeleteAllKeys(OfxParamHandle) { return kOfxStatOK; }
OfxStatus paramCopy(OfxParamHandle, OfxParamHandle, OfxTime, const OfxRangeD *) { return kOfxStatOK; }
OfxStatus paramEditBegin(OfxParamSetHandle, const char *) { return kOfxStatOK; }
OfxStatus paramEditEnd(OfxParamSetHandle) { return kOfxStatOK; }

OfxParameterSuiteV1 suiteParams = {paramDefine,         paramGetHandle,     paramSetGetPropertySet, paramGetPropertySet,
                                   paramGetValue,       paramGetValueAtTime, paramGetDerivative,    paramGetIntegral,
                                   paramSetValue,       paramSetValueAtTime, paramGetNumKeys,       paramGetKeyTime,
                                   paramGetKeyIndex,    paramDeleteKey,     paramDeleteAllKeys,     paramCopy,
                                   paramEditBegin,      paramEditEnd};

// ------------------------------------------------------------------ mémoire, fils, messages
OfxStatus memoryAlloc(void *, size_t n, void **p)
{
    *p = std::malloc(std::max<size_t>(1, n));
    return *p ? kOfxStatOK : kOfxStatErrMemory;
}
OfxStatus memoryFree(void *p)
{
    std::free(p);
    return kOfxStatOK;
}
OfxMemorySuiteV1 suiteMemoire = {memoryAlloc, memoryFree};

thread_local unsigned int indiceFil = 0;
thread_local bool filLance = false;
OfxStatus multiThread(OfxThreadFunctionV1 func, unsigned int n, void *arg)
{
    if (!func)
        return kOfxStatErrBadHandle;
    if (n == 0)
        n = std::max(1u, std::thread::hardware_concurrency());
    if (n == 1) {
        func(0, 1, arg);
        return kOfxStatOK;
    }
    std::vector<std::thread> fils;
    for (unsigned int i = 0; i < n; ++i)
        fils.emplace_back([=] {
            indiceFil = i;
            filLance = true;
            func(i, n, arg);
        });
    for (auto &f : fils)
        f.join();
    return kOfxStatOK;
}
OfxStatus multiThreadNumCPUs(unsigned int *n)
{
    *n = std::max(1u, std::thread::hardware_concurrency());
    return kOfxStatOK;
}
OfxStatus multiThreadIndex(unsigned int *i)
{
    *i = indiceFil;
    return kOfxStatOK;
}
int multiThreadIsSpawnedThread() { return filLance ? 1 : 0; }
OfxStatus mutexCreate(OfxMutexHandle *m, int compte)
{
    auto *x = new std::recursive_mutex;
    for (int i = 0; i < compte; ++i)
        x->lock();
    *m = reinterpret_cast<OfxMutexHandle>(x);
    return kOfxStatOK;
}
OfxStatus mutexDestroy(const OfxMutexHandle m)
{
    delete reinterpret_cast<std::recursive_mutex *>(m);
    return kOfxStatOK;
}
OfxStatus mutexLock(const OfxMutexHandle m)
{
    reinterpret_cast<std::recursive_mutex *>(m)->lock();
    return kOfxStatOK;
}
OfxStatus mutexUnLock(const OfxMutexHandle m)
{
    reinterpret_cast<std::recursive_mutex *>(m)->unlock();
    return kOfxStatOK;
}
OfxStatus mutexTryLock(const OfxMutexHandle m)
{
    return reinterpret_cast<std::recursive_mutex *>(m)->try_lock() ? kOfxStatOK : kOfxStatFailed;
}
OfxMultiThreadSuiteV1 suiteFils = {multiThread, multiThreadNumCPUs, multiThreadIndex, multiThreadIsSpawnedThread,
                                   mutexCreate, mutexDestroy,       mutexLock,        mutexUnLock, mutexTryLock};

OfxStatus message(void *, const char *type, const char *, const char *format, ...)
{
    char tampon[2048];
    va_list a;
    va_start(a, format);
    std::vsnprintf(tampon, sizeof tampon, format ? format : "", a);
    va_end(a);
    std::fprintf(stderr, "OFX (%s) : %s\n", type ? type : "?", tampon);
    return type && std::string(type) == kOfxMessageQuestion ? kOfxStatReplyDefault : kOfxStatOK;
}
OfxStatus messagePersistant(void *, const char *type, const char *, const char *format, ...)
{
    char tampon[2048];
    va_list a;
    va_start(a, format);
    std::vsnprintf(tampon, sizeof tampon, format ? format : "", a);
    va_end(a);
    std::fprintf(stderr, "OFX (%s) : %s\n", type ? type : "?", tampon);
    return kOfxStatOK;
}
OfxStatus effacerMessage(void *) { return kOfxStatOK; }
OfxMessageSuiteV1 suiteMessage1 = {message};
OfxMessageSuiteV2 suiteMessage2 = {message, messagePersistant, effacerMessage};

// ------------------------------------------------------------------ l'hôte
Proprietes proprietesHote;

const void *fetchSuite(OfxPropertySetHandle, const char *nom, int version)
{
    const std::string n = nom ? nom : "";
    if (n == kOfxPropertySuite && version == 1)
        return &suiteProprietes;
    if (n == kOfxImageEffectSuite && version == 1)
        return &suiteEffet;
    if (n == kOfxParameterSuite && version == 1)
        return &suiteParams;
    if (n == kOfxMemorySuite && version == 1)
        return &suiteMemoire;
    if (n == kOfxMultiThreadSuite && version == 1)
        return &suiteFils;
    if (n == kOfxMessageSuite && version == 1)
        return &suiteMessage1;
    if (n == kOfxMessageSuite && version == 2)
        return &suiteMessage2;
    return nullptr;
}

OfxHost hote = {nullptr, fetchSuite};

void preparerHote()
{
    Proprietes &h = proprietesHote;
    h.chaine(kOfxPropName, {"fr.pixane.motion"});
    h.chaine(kOfxPropLabel, {"Pixane Motion"});
    h.entier(kOfxPropAPIVersion, {1, 4});
    h.entier(kOfxPropVersion, {1, 0, 0});
    h.chaine(kOfxPropVersionLabel, {"1.0"});
    h.entier(kOfxImageEffectHostPropIsBackground, {0});
    h.entier(kOfxImageEffectPropSupportsOverlays, {0});
    h.entier(kOfxImageEffectPropSupportsMultiResolution, {1});
    h.entier(kOfxImageEffectPropSupportsTiles, {0});
    h.entier(kOfxImageEffectPropTemporalClipAccess, {0});
    h.chaine(kOfxImageEffectPropSupportedComponents, {kOfxImageComponentRGBA});
    h.chaine(kOfxImageEffectPropSupportedContexts, {kOfxImageEffectContextFilter, kOfxImageEffectContextGeneral});
    h.chaine(kOfxImageEffectPropSupportedPixelDepths, {kOfxBitDepthByte, kOfxBitDepthFloat});
    h.entier(kOfxImageEffectPropSupportsMultipleClipDepths, {0});
    h.entier(kOfxImageEffectPropSupportsMultipleClipPARs, {0});
    h.entier(kOfxImageEffectPropSetableFrameRate, {0});
    h.entier(kOfxImageEffectPropSetableFielding, {0});
    h.entier(kOfxImageEffectInstancePropSequentialRender, {0});
    h.entier(kOfxParamHostPropSupportsCustomInteract, {0});
    h.entier(kOfxParamHostPropSupportsStringAnimation, {0});
    h.entier(kOfxParamHostPropSupportsChoiceAnimation, {0});
    h.entier(kOfxParamHostPropSupportsBooleanAnimation, {0});
    h.entier(kOfxParamHostPropSupportsCustomAnimation, {0});
    h.entier(kOfxParamHostPropMaxParameters, {-1});
    h.entier(kOfxParamHostPropMaxPages, {0});
    h.entier(kOfxParamHostPropPageRowColumnCount, {0, 0});
    h.chaine("OfxImageEffectPropOpenGLRenderSupported", {"false"});   // (ofxGPURender.h)
    h.entier(kOfxImageEffectPropRenderQualityDraft, {0});
    h.chaine(kOfxImageEffectHostPropNativeOrigin, {kOfxHostNativeOriginBottomLeft});
    hote.host = H(&h);
}

// Appel protégé : un module qui plante ne fait pas tomber Pixane Motion
using EntreePrincipale = OfxStatus (*)(const char *, const void *, OfxPropertySetHandle, OfxPropertySetHandle);
OfxStatus appelBrut(EntreePrincipale f, const char *action, const void *h, OfxPropertySetHandle in, OfxPropertySetHandle out)
{
#ifdef _MSC_VER
    __try {
        return f(action, h, in, out);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return kOfxStatErrFatal;
    }
#else
    return f(action, h, in, out);
#endif
}

struct Module {
    OfxPlugin *plugin = nullptr;
    QString fichier, identifiant;
    std::string contexte;
    bool flottant = false;           // rendu en flottant (sinon 8 bits)
    std::unique_ptr<EffetOfx> descripteur;
    std::unique_ptr<EffetOfx> instance; // créée au premier rendu
    bool enPanne = false;
    std::mutex verrou;
};

std::deque<QByteArray> textes;      // noms gardés en mémoire (DescriptionEffet / DescriptionParam : const char *)
const char *garder(const std::string &s)
{
    textes.push_back(QByteArray::fromStdString(s));
    return textes.back().constData();
}

struct Catalogue {
    QVector<DescriptionEffet> descriptions;
    std::map<QString, std::unique_ptr<Module>> modules;
    QStringList rapport;
};

OfxStatus appeler(Module &m, const char *action, const void *h, Proprietes *in = nullptr, Proprietes *out = nullptr)
{
    const OfxStatus st = appelBrut(m.plugin->mainEntry, action, h, in ? H(in) : nullptr, out ? H(out) : nullptr);
    if (st == kOfxStatErrFatal)
        m.enPanne = true;
    return st;
}

double premier(const std::vector<double> &v) { return v.empty() ? 0 : v[0]; }

// réglages du module → réglages de l'effet dans le panneau
QVector<DescriptionParam> versDescriptions(const Params &ps)
{
    QVector<DescriptionParam> r;
    for (const auto &p : ps.liste) {
        const int n = dimensions(p->type);
        if (n == 0 || premier(p->props.reels(kOfxParamPropSecret)) != 0)
            continue;
        DescriptionParam d;
        d.id = QString::fromStdString(p->nom);
        std::string label = p->props.texte(kOfxPropLabel);
        d.nom = garder(label.empty() ? p->nom : label);
        const std::vector<double> def = p->props.reels(kOfxParamPropDefault);
        const bool couleur = p->type == kOfxParamTypeRGB || p->type == kOfxParamTypeRGBA;
        d.couleur = couleur;
        for (int i = 0; i < (couleur ? 3 : n); ++i)
            d.defaut << (i < int(def.size()) ? def[size_t(i)] : 0) * (couleur ? 255 : 1);
        if (p->type == kOfxParamTypeBoolean) {
            d.min = 0;
            d.max = 1;
            d.choix = {N_("Non"), N_("Oui")};
        } else if (p->type == kOfxParamTypeChoice) {
            for (const std::string &o : p->props.textes(kOfxParamPropChoiceOption))
                d.choix << garder(o);
            d.min = 0;
            d.max = std::max(0, int(d.choix.size()) - 1);
            if (d.choix.isEmpty())
                continue;
        } else if (couleur) {
            d.min = 0;
            d.max = 255;
        } else {
            // plage montrée : celle de l'affichage, sinon les bornes, sinon autour de la valeur par défaut
            std::vector<double> mi = p->props.reels(kOfxParamPropDisplayMin), ma = p->props.reels(kOfxParamPropDisplayMax);
            if (mi.empty() || ma.empty() || std::abs(mi[0]) > 1e7 || std::abs(ma[0]) > 1e7) {
                mi = p->props.reels(kOfxParamPropMin);
                ma = p->props.reels(kOfxParamPropMax);
            }
            double a = mi.empty() ? -1e9 : mi[0], b = ma.empty() ? 1e9 : ma[0];
            if (std::abs(a) > 1e7)
                a = std::min(0.0, d.defaut.value(0) - 100);
            if (std::abs(b) > 1e7)
                b = std::max(100.0, d.defaut.value(0) + 100);
            d.min = a;
            d.max = std::max(a, b);
        }
        r << d;
    }
    return r;
}

void chargerFichier(Catalogue &cat, const QString &fichier)
{
#ifdef _WIN32
    HMODULE lib = LoadLibraryExW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(fichier).utf16()), nullptr,
                                 LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!lib) {
        cat.rapport << trm("%1 : impossible à charger (erreur %2)").arg(fichier).arg(GetLastError());
        return;
    }
    using FNombre = int (*)();
    using FPlugin = OfxPlugin *(*)(int);
    auto nombre = reinterpret_cast<FNombre>(GetProcAddress(lib, "OfxGetNumberOfPlugins"));
    auto plugin = reinterpret_cast<FPlugin>(GetProcAddress(lib, "OfxGetPlugin"));
    if (!nombre || !plugin) {
        cat.rapport << trm("%1 : pas un module OpenFX").arg(fichier);
        return;
    }
    if (auto setHost = reinterpret_cast<OfxStatus (*)(const OfxHost *)>(GetProcAddress(lib, "OfxSetHost")))
        setHost(&hote);
    const int n = nombre();
    for (int i = 0; i < n; ++i) {
        OfxPlugin *pl = plugin(i);
        if (!pl || !pl->pluginApi || std::string(pl->pluginApi) != kOfxImageEffectPluginApi || pl->apiVersion != 1 || !pl->mainEntry)
            continue;
        auto m = std::make_unique<Module>();
        m->plugin = pl;
        m->fichier = fichier;
        m->identifiant = QString::fromUtf8(pl->pluginIdentifier);
        if (cat.modules.count(m->identifiant))
            continue;
        if (pl->setHost)
            pl->setHost(&hote);
        if (appeler(*m, kOfxActionLoad, nullptr) != kOfxStatOK && !m->enPanne) {
            // « pas de réponse » est permis ; une erreur, non
        }
        if (m->enPanne) {
            cat.rapport << trm("%1 (%2) : erreur au chargement").arg(m->identifiant, fichier);
            continue;
        }
        auto base = std::make_unique<EffetOfx>();
        base->props.chaine(kOfxImageEffectPropSupportedContexts, {});
        base->props.chaine(kOfxImageEffectPropSupportedPixelDepths, {});
        base->props.chaine(kOfxPropLabel, {pl->pluginIdentifier});
        base->props.chaine(kOfxImageEffectPluginPropGrouping, {""});
        base->props.entier(kOfxImageEffectPropSupportsMultiResolution, {1});
        base->props.entier(kOfxImageEffectPropSupportsTiles, {1});
        const OfxStatus st = appeler(*m, kOfxActionDescribe, base.get());
        if (st != kOfxStatOK && st != kOfxStatReplyDefault) {
            cat.rapport << trm("%1 : description refusée (%2)").arg(m->identifiant).arg(st);
            continue;
        }
        const std::vector<std::string> ctx = base->props.textes(kOfxImageEffectPropSupportedContexts);
        auto a = [&](const char *c) { return std::find(ctx.begin(), ctx.end(), std::string(c)) != ctx.end(); };
        m->contexte = a(kOfxImageEffectContextFilter) ? kOfxImageEffectContextFilter : a(kOfxImageEffectContextGeneral) ? kOfxImageEffectContextGeneral : "";
        if (m->contexte.empty()) {
            cat.rapport << trm("%1 : pas un filtre (générateur, transition…) : non pris").arg(m->identifiant);
            continue;
        }
        const std::vector<std::string> prof = base->props.textes(kOfxImageEffectPropSupportedPixelDepths);
        m->flottant = std::find(prof.begin(), prof.end(), std::string(kOfxBitDepthFloat)) != prof.end();
        if (!m->flottant && std::find(prof.begin(), prof.end(), std::string(kOfxBitDepthByte)) == prof.end() && !prof.empty()) {
            cat.rapport << trm("%1 : ni 8 bits ni flottant (16 bits seulement) : non pris").arg(m->identifiant);
            continue;
        }
        // description dans le contexte : plans (clips) et réglages
        m->descripteur = std::make_unique<EffetOfx>();
        m->descripteur->props = base->props;
        Proprietes in;
        in.chaine(kOfxImageEffectPropContext, {m->contexte.c_str()});
        const OfxStatus st2 = appeler(*m, kOfxImageEffectActionDescribeInContext, m->descripteur.get(), &in);
        if (st2 != kOfxStatOK && st2 != kOfxStatReplyDefault) {
            cat.rapport << trm("%1 : description du contexte refusée (%2)").arg(m->identifiant).arg(st2);
            continue;
        }
        if (!m->descripteur->plans.count(kOfxImageEffectSimpleSourceClipName) || !m->descripteur->plans.count(kOfxImageEffectOutputClipName)) {
            cat.rapport << trm("%1 : sans image d'entrée ou de sortie : non pris").arg(m->identifiant);
            continue;
        }
        bool autres = false;   // contexte général : d'autres entrées obligatoires ne sont pas gérées
        for (const auto &[nom, plan] : m->descripteur->plans)
            if (nom != kOfxImageEffectSimpleSourceClipName && nom != kOfxImageEffectOutputClipName &&
                premier(plan->props.reels(kOfxImageClipPropOptional)) == 0)
                autres = true;
        if (autres) {
            cat.rapport << trm("%1 : demande plusieurs images d'entrée : non pris").arg(m->identifiant);
            continue;
        }
        DescriptionEffet de;
        de.type = QStringLiteral("ofx:") + m->identifiant;
        const std::string label = m->descripteur->props.texte(kOfxPropLabel);
        de.nom = garder(label.empty() ? std::string(pl->pluginIdentifier) : label);
        const std::string groupe = m->descripteur->props.texte(kOfxImageEffectPluginPropGrouping);
        de.famille = garder(groupe.empty() ? std::string("OpenFX") : "OpenFX : " + groupe);
        de.params = versDescriptions(m->descripteur->params);
        cat.descriptions << de;
        cat.rapport << QStringLiteral("%1 : « %2 » (%3)").arg(QFileInfo(fichier).fileName(), QString::fromStdString(label),
                                                            m->flottant ? QStringLiteral("flottant") : QStringLiteral("8 bits"));
        cat.modules[m->identifiant] = std::move(m);
    }
#else
    cat.rapport << trm("%1 : modules OpenFX gérés sous Windows seulement").arg(fichier);
#endif
}

Catalogue &catalogue()
{
    static Catalogue c = [] {
        Catalogue cat;
        preparerHote();
        QStringList vus;
        for (const QString &d : dossiers()) {
            QDirIterator it(d, {QStringLiteral("*.ofx")}, QDir::Files, QDirIterator::Subdirectories | QDirIterator::FollowSymlinks);
            while (it.hasNext()) {
                const QString f = QFileInfo(it.next()).canonicalFilePath();
                // un module Windows 64 bits : …/X.ofx.bundle/Contents/Win64/X.ofx
                if (vus.contains(f) || !f.contains(QStringLiteral("/Contents/Win64/"), Qt::CaseInsensitive))
                    continue;
                vus << f;
                chargerFichier(cat, f);
            }
        }
        return cat;
    }();
    return c;
}

// instance d'un module (créée au premier rendu), plans à la taille de l'image
EffetOfx *instance(Module &m)
{
    if (m.instance || m.enPanne)
        return m.instance.get();
    auto e = std::make_unique<EffetOfx>();
    e->props = m.descripteur->props;
    e->props.chaine(kOfxImageEffectPropContext, {m.contexte.c_str()});
    e->props.entier(kOfxPropIsInteractive, {0});
    e->props.pointeur(kOfxPropInstanceData, nullptr);
    e->props.reel(kOfxImageEffectPropProjectSize, {1920, 1080});
    e->props.reel(kOfxImageEffectPropProjectOffset, {0, 0});
    e->props.reel(kOfxImageEffectPropProjectExtent, {1920, 1080});
    e->props.reel(kOfxImageEffectPropProjectPixelAspectRatio, {1.0});
    e->props.reel(kOfxImageEffectInstancePropEffectDuration, {1e6});
    e->props.reel(kOfxImageEffectPropFrameRate, {25});
    for (const auto &[nom, plan] : m.descripteur->plans) {
        auto c = std::make_unique<Plan>();
        c->nom = nom;
        c->props = plan->props;
        const char *prof = m.flottant ? kOfxBitDepthFloat : kOfxBitDepthByte;
        c->props.chaine(kOfxImageEffectPropComponents, {kOfxImageComponentRGBA});
        c->props.chaine(kOfxImageClipPropUnmappedComponents, {kOfxImageComponentRGBA});
        c->props.chaine(kOfxImageEffectPropPixelDepth, {prof});
        c->props.chaine(kOfxImageClipPropUnmappedPixelDepth, {prof});
        c->props.chaine(kOfxImageEffectPropPreMultiplication, {kOfxImagePreMultiplied});
        c->props.reel(kOfxImagePropPixelAspectRatio, {1.0});
        c->props.entier(kOfxImageClipPropConnected, {nom == kOfxImageEffectOutputClipName || nom == kOfxImageEffectSimpleSourceClipName ? 1 : 0});
        c->props.reel(kOfxImageEffectPropFrameRate, {25});
        c->props.reel(kOfxImageEffectPropUnmappedFrameRate, {25});
        c->props.reel(kOfxImageEffectPropFrameRange, {0, 1e6});
        c->props.reel(kOfxImageEffectPropUnmappedFrameRange, {0, 1e6});
        c->props.chaine(kOfxImageClipPropFieldOrder, {kOfxImageFieldNone});
        c->props.entier(kOfxImageClipPropContinuousSamples, {0});
        c->props.reel(kOfxImageEffectPropRenderScale, {1, 1});
        e->plans[nom] = std::move(c);
    }
    for (const auto &p : m.descripteur->params.liste) {
        auto x = std::make_unique<Param>();
        x->type = p->type;
        x->nom = p->nom;
        x->props = p->props;
        x->v = p->props.reels(kOfxParamPropDefault);
        x->s = p->props.texte(kOfxParamPropDefault);
        e->params.liste.push_back(std::move(x));
    }
    EffetOfx *brut = e.get();
    m.instance = std::move(e);
    const OfxStatus st = appeler(m, kOfxActionCreateInstance, brut);
    if (m.enPanne || (st != kOfxStatOK && st != kOfxStatReplyDefault)) {
        m.enPanne = true;
        m.instance.reset();
        return nullptr;
    }
    return brut;
}

} // namespace

QStringList dossiers()
{
    QStringList r;
    for (const QString &d : qEnvironmentVariable("OFX_PLUGIN_PATH").split(QDir::listSeparator(), Qt::SkipEmptyParts))
        r << QDir::fromNativeSeparators(d);
    const QString communs = qEnvironmentVariable("CommonProgramFiles");
    if (!communs.isEmpty() && qEnvironmentVariable("PIXANE_OFX_COMMUNS") != QLatin1String("0"))   // 0 : essais, sans les modules installés
        r << QDir::fromNativeSeparators(communs) + QStringLiteral("/OFX/Plugins");
    r.removeDuplicates();
    QStringList existants;
    for (const QString &d : r)
        if (QFileInfo(d).isDir())
            existants << d;
    return existants;
}

const QVector<DescriptionEffet> &descriptions() { return catalogue().descriptions; }

QStringList rapport() { return catalogue().rapport; }

bool appliquer(QImage &img, const Effet &ef, double t, double echelle)
{
    if (!ef.type.startsWith(QLatin1String("ofx:")) || img.isNull())
        return false;
    Catalogue &cat = catalogue();
    const auto it = cat.modules.find(ef.type.mid(4));
    if (it == cat.modules.end())
        return false;
    Module &m = *it->second;
    std::lock_guard<std::mutex> verrou(m.verrou);   // un rendu à la fois par module
    EffetOfx *e = instance(m);
    if (!e)
        return false;
    const int L = img.width(), Hh = img.height();
    const double rs = echelle > 0 ? echelle : 1;
    Plan *src = e->plans[kOfxImageEffectSimpleSourceClipName].get();
    Plan *dst = e->plans[kOfxImageEffectOutputClipName].get();
    for (Plan *c : {src, dst}) {
        c->l = L;
        c->h = Hh;
        c->props.reel(kOfxImageEffectPropRenderScale, {rs, rs});
        if (m.flottant) {
            c->f.assign(size_t(L) * Hh * 4, 0.f);
            c->o.clear();
        } else {
            c->o.assign(size_t(L) * Hh * 4, 0);
            c->f.clear();
        }
    }
    e->props.reel(kOfxImageEffectPropProjectSize, {L / rs, Hh / rs});
    e->props.reel(kOfxImageEffectPropProjectExtent, {L / rs, Hh / rs});
    // image d'entrée : ARGB32 prémultipliée (de haut en bas) → RGBA (de bas en haut)
    if (img.format() != QImage::Format_ARGB32_Premultiplied)
        img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < Hh; ++y) {
        const QRgb *l = reinterpret_cast<const QRgb *>(img.constScanLine(Hh - 1 - y));
        const size_t base = size_t(y) * L * 4;
        for (int x = 0; x < L; ++x) {
            const QRgb p = l[x];
            if (m.flottant) {
                float *d = src->f.data() + base + size_t(x) * 4;
                d[0] = qRed(p) / 255.f;
                d[1] = qGreen(p) / 255.f;
                d[2] = qBlue(p) / 255.f;
                d[3] = qAlpha(p) / 255.f;
            } else {
                uchar *d = src->o.data() + base + size_t(x) * 4;
                d[0] = uchar(qRed(p));
                d[1] = uchar(qGreen(p));
                d[2] = uchar(qBlue(p));
                d[3] = uchar(qAlpha(p));
            }
        }
    }
    // réglages au temps t (couleurs 0..255 → 0..1)
    const DescriptionEffet *de = nullptr;
    for (const DescriptionEffet &d : cat.descriptions)
        if (d.type == ef.type)
            de = &d;
    for (auto &p : e->params.liste) {
        const Propriete *pr = ef.param(QString::fromStdString(p->nom));
        if (!pr)
            continue;
        const QVector<double> v = pr->a(t);
        const bool couleur = p->type == kOfxParamTypeRGB || p->type == kOfxParamTypeRGBA;
        const int n = dimensions(p->type);
        p->v.resize(size_t(n));
        for (int i = 0; i < n && i < v.size(); ++i)
            p->v[size_t(i)] = couleur ? v[i] / 255.0 : v[i];
        if (p->type == kOfxParamTypeRGBA && v.size() < 4)
            p->v[3] = 1;
    }
    (void)de;
    const double temps = t * 25;   // temps OFX en images (25 par seconde)
    Proprietes seq;
    seq.reel(kOfxImageEffectPropFrameRange, {temps, temps});
    seq.reel(kOfxImageEffectPropFrameStep, {1});
    seq.entier(kOfxPropIsInteractive, {0});
    seq.reel(kOfxImageEffectPropRenderScale, {rs, rs});
    seq.entier(kOfxImageEffectPropSequentialRenderStatus, {0});
    seq.entier(kOfxImageEffectPropInteractiveRenderStatus, {0});
    appeler(m, kOfxImageEffectActionBeginSequenceRender, e, &seq);
    Proprietes in;
    in.reel(kOfxPropTime, {temps});
    in.chaine(kOfxImageEffectPropFieldToRender, {kOfxImageFieldNone});
    in.entier(kOfxImageEffectPropRenderWindow, {0, 0, L, Hh});
    in.reel(kOfxImageEffectPropRenderScale, {rs, rs});
    in.entier(kOfxImageEffectPropSequentialRenderStatus, {0});
    in.entier(kOfxImageEffectPropInteractiveRenderStatus, {0});
    in.entier(kOfxImageEffectPropRenderQualityDraft, {0});
    const OfxStatus st = appeler(m, kOfxImageEffectActionRender, e, &in);
    appeler(m, kOfxImageEffectActionEndSequenceRender, e, &seq);
    if (st != kOfxStatOK || m.enPanne)
        return false;
    // sortie → image (prémultipliée : chaque couleur ramenée sous l'alpha)
    for (int y = 0; y < Hh; ++y) {
        QRgb *l = reinterpret_cast<QRgb *>(img.scanLine(Hh - 1 - y));
        const size_t base = size_t(y) * L * 4;
        for (int x = 0; x < L; ++x) {
            int r, g, b, a;
            if (m.flottant) {
                const float *s = dst->f.data() + base + size_t(x) * 4;
                auto c8 = [](float v) { return std::isfinite(v) ? std::clamp(int(std::lround(v * 255.f)), 0, 255) : 0; };
                r = c8(s[0]);
                g = c8(s[1]);
                b = c8(s[2]);
                a = c8(s[3]);
            } else {
                const uchar *s = dst->o.data() + base + size_t(x) * 4;
                r = s[0];
                g = s[1];
                b = s[2];
                a = s[3];
            }
            l[x] = qRgba(std::min(r, a), std::min(g, a), std::min(b, a), a);
        }
    }
    return true;
}

} // namespace motion::ofx
