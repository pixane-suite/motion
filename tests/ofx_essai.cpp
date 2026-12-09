// Module OpenFX d'essai de Pixane Motion (écrit avec la seule API C d'OpenFX, sans la bibliothèque d'aide) :
//   « fr.pixane.essai.Gain » (flottant) : gain, inverser (case), teinte (couleur) ; les lignes en plusieurs fils ;
//   « fr.pixane.essai.Canaux » (8 bits) : échange le rouge et le bleu.
// Construit dans build/ofx-essai/PixaneEssai.ofx.bundle/Contents/Win64/PixaneEssai.ofx (pas livré).
#include "ofxCore.h"
#include "ofxImageEffect.h"
#include "ofxMultiThread.h"
#include "ofxParam.h"
#include "ofxProperty.h"

#include <algorithm>
#include <cstring>

namespace {

OfxHost *hote = nullptr;
OfxPropertySuiteV1 *prop = nullptr;
OfxImageEffectSuiteV1 *eff = nullptr;
OfxParameterSuiteV1 *par = nullptr;
OfxMultiThreadSuiteV1 *fils = nullptr;

OfxStatus charger()
{
    if (!hote)
        return kOfxStatErrMissingHostFeature;
    prop = (OfxPropertySuiteV1 *)hote->fetchSuite(hote->host, kOfxPropertySuite, 1);
    eff = (OfxImageEffectSuiteV1 *)hote->fetchSuite(hote->host, kOfxImageEffectSuite, 1);
    par = (OfxParameterSuiteV1 *)hote->fetchSuite(hote->host, kOfxParameterSuite, 1);
    fils = (OfxMultiThreadSuiteV1 *)hote->fetchSuite(hote->host, kOfxMultiThreadSuite, 1);
    return prop && eff && par && fils ? kOfxStatOK : kOfxStatErrMissingHostFeature;
}

OfxStatus decrire(OfxImageEffectHandle e, const char *label, bool flottant)
{
    OfxPropertySetHandle p;
    eff->getPropertySet(e, &p);
    prop->propSetString(p, kOfxPropLabel, 0, label);
    prop->propSetString(p, kOfxImageEffectPluginPropGrouping, 0, "Pixane essais");
    prop->propSetString(p, kOfxImageEffectPropSupportedContexts, 0, kOfxImageEffectContextFilter);
    prop->propSetString(p, kOfxImageEffectPropSupportedPixelDepths, 0, flottant ? kOfxBitDepthFloat : kOfxBitDepthByte);
    return kOfxStatOK;
}

OfxStatus decrireContexte(OfxImageEffectHandle e, bool reglages)
{
    OfxPropertySetHandle c;
    eff->clipDefine(e, kOfxImageEffectSimpleSourceClipName, &c);
    prop->propSetString(c, kOfxImageEffectPropSupportedComponents, 0, kOfxImageComponentRGBA);
    eff->clipDefine(e, kOfxImageEffectOutputClipName, &c);
    prop->propSetString(c, kOfxImageEffectPropSupportedComponents, 0, kOfxImageComponentRGBA);
    if (!reglages)
        return kOfxStatOK;
    OfxParamSetHandle ps;
    eff->getParamSet(e, &ps);
    OfxPropertySetHandle p;
    par->paramDefine(ps, kOfxParamTypeDouble, "gain", &p);
    prop->propSetString(p, kOfxPropLabel, 0, "Gain");
    prop->propSetDouble(p, kOfxParamPropDefault, 0, 1.0);
    prop->propSetDouble(p, kOfxParamPropMin, 0, 0.0);
    prop->propSetDouble(p, kOfxParamPropMax, 0, 4.0);
    prop->propSetDouble(p, kOfxParamPropDisplayMin, 0, 0.0);
    prop->propSetDouble(p, kOfxParamPropDisplayMax, 0, 4.0);
    par->paramDefine(ps, kOfxParamTypeBoolean, "inverser", &p);
    prop->propSetString(p, kOfxPropLabel, 0, "Inverser");
    prop->propSetInt(p, kOfxParamPropDefault, 0, 0);
    par->paramDefine(ps, kOfxParamTypeRGB, "teinte", &p);
    prop->propSetString(p, kOfxPropLabel, 0, "Teinte");
    const double blanc[3] = {1, 1, 1};
    prop->propSetDoubleN(p, kOfxParamPropDefault, 3, blanc);
    return kOfxStatOK;
}

struct Travail {
    const char *src;
    char *dst;
    int l, h, ligneSrc, ligneDst;
    double gain, teinte[3];
    int inverser;
    bool flottant;
};

void lignes(unsigned int i, unsigned int n, void *arg)
{
    const Travail &w = *static_cast<Travail *>(arg);
    for (int y = int(i); y < w.h; y += int(n)) {
        if (w.flottant) {
            const float *s = reinterpret_cast<const float *>(w.src + std::ptrdiff_t(y) * w.ligneSrc);
            float *d = reinterpret_cast<float *>(w.dst + std::ptrdiff_t(y) * w.ligneDst);
            for (int x = 0; x < w.l; ++x) {
                const float a = s[4 * x + 3];
                for (int k = 0; k < 3; ++k) {
                    float v = s[4 * x + k];
                    if (w.inverser)
                        v = a - v;   // prémultiplié : inverser sous l'alpha
                    d[4 * x + k] = std::min(a, float(v * w.gain * w.teinte[k]));
                }
                d[4 * x + 3] = a;
            }
        } else {
            const unsigned char *s = reinterpret_cast<const unsigned char *>(w.src + std::ptrdiff_t(y) * w.ligneSrc);
            unsigned char *d = reinterpret_cast<unsigned char *>(w.dst + std::ptrdiff_t(y) * w.ligneDst);
            for (int x = 0; x < w.l; ++x) {
                d[4 * x + 0] = s[4 * x + 2];
                d[4 * x + 1] = s[4 * x + 1];
                d[4 * x + 2] = s[4 * x + 0];
                d[4 * x + 3] = s[4 * x + 3];
            }
        }
    }
}

OfxStatus rendre(OfxImageEffectHandle e, OfxPropertySetHandle in, bool flottant)
{
    double t = 0;
    prop->propGetDouble(in, kOfxPropTime, 0, &t);
    OfxImageClipHandle cs, cd;
    eff->clipGetHandle(e, kOfxImageEffectSimpleSourceClipName, &cs, nullptr);
    eff->clipGetHandle(e, kOfxImageEffectOutputClipName, &cd, nullptr);
    OfxPropertySetHandle is = nullptr, id = nullptr;
    if (eff->clipGetImage(cs, t, nullptr, &is) != kOfxStatOK)
        return kOfxStatFailed;
    if (eff->clipGetImage(cd, t, nullptr, &id) != kOfxStatOK) {
        eff->clipReleaseImage(is);
        return kOfxStatFailed;
    }
    Travail w{};
    w.flottant = flottant;
    void *ps = nullptr, *pd = nullptr;
    prop->propGetPointer(is, kOfxImagePropData, 0, &ps);
    prop->propGetPointer(id, kOfxImagePropData, 0, &pd);
    prop->propGetInt(is, kOfxImagePropRowBytes, 0, &w.ligneSrc);
    prop->propGetInt(id, kOfxImagePropRowBytes, 0, &w.ligneDst);
    int b[4] = {0, 0, 0, 0};
    prop->propGetIntN(id, kOfxImagePropBounds, 4, b);
    char *profondeur = nullptr;
    prop->propGetString(is, kOfxImageEffectPropPixelDepth, 0, &profondeur);
    const bool profondeurJuste = profondeur && std::strcmp(profondeur, flottant ? kOfxBitDepthFloat : kOfxBitDepthByte) == 0;
    w.src = static_cast<const char *>(ps);
    w.dst = static_cast<char *>(pd);
    w.l = b[2] - b[0];
    w.h = b[3] - b[1];
    w.gain = 1;
    w.teinte[0] = w.teinte[1] = w.teinte[2] = 1;
    if (flottant) {
        OfxParamSetHandle pset;
        eff->getParamSet(e, &pset);
        OfxParamHandle hg, hi, ht;
        par->paramGetHandle(pset, "gain", &hg, nullptr);
        par->paramGetHandle(pset, "inverser", &hi, nullptr);
        par->paramGetHandle(pset, "teinte", &ht, nullptr);
        par->paramGetValueAtTime(hg, t, &w.gain);
        par->paramGetValueAtTime(hi, t, &w.inverser);
        par->paramGetValueAtTime(ht, t, &w.teinte[0], &w.teinte[1], &w.teinte[2]);
    }
    OfxStatus st = kOfxStatFailed;
    if (ps && pd && profondeurJuste && w.l > 0 && w.h > 0) {
        fils->multiThread(lignes, 0, &w);
        st = kOfxStatOK;
    }
    eff->clipReleaseImage(is);
    eff->clipReleaseImage(id);
    return st;
}

OfxStatus entreeGain(const char *action, const void *h, OfxPropertySetHandle in, OfxPropertySetHandle)
{
    auto e = (OfxImageEffectHandle)const_cast<void *>(h);
    if (!std::strcmp(action, kOfxActionLoad))
        return charger();
    if (!std::strcmp(action, kOfxActionDescribe))
        return decrire(e, "Gain (essai)", true);
    if (!std::strcmp(action, kOfxImageEffectActionDescribeInContext))
        return decrireContexte(e, true);
    if (!std::strcmp(action, kOfxImageEffectActionRender))
        return rendre(e, in, true);
    return kOfxStatReplyDefault;
}

OfxStatus entreeCanaux(const char *action, const void *h, OfxPropertySetHandle in, OfxPropertySetHandle)
{
    auto e = (OfxImageEffectHandle)const_cast<void *>(h);
    if (!std::strcmp(action, kOfxActionLoad))
        return charger();
    if (!std::strcmp(action, kOfxActionDescribe))
        return decrire(e, "Rouge et bleu échangés (essai)", false);
    if (!std::strcmp(action, kOfxImageEffectActionDescribeInContext))
        return decrireContexte(e, false);
    if (!std::strcmp(action, kOfxImageEffectActionRender))
        return rendre(e, in, false);
    return kOfxStatReplyDefault;
}

void poserHote(OfxHost *h) { hote = h; }

OfxPlugin gain = {kOfxImageEffectPluginApi, 1, "fr.pixane.essai.Gain", 1, 0, poserHote, entreeGain};
OfxPlugin canaux = {kOfxImageEffectPluginApi, 1, "fr.pixane.essai.Canaux", 1, 0, poserHote, entreeCanaux};

} // namespace

extern "C" __declspec(dllexport) int OfxGetNumberOfPlugins() { return 2; }
extern "C" __declspec(dllexport) OfxPlugin *OfxGetPlugin(int i) { return i == 0 ? &gain : i == 1 ? &canaux : nullptr; }
