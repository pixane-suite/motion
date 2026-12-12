// Expressions (JavaScript, moteur QJSEngine de Qt). Voir expressions.h.
#include "expressions.h"
#include "effets.h"

#include <QCoreApplication>
#include <QHash>
#include <QJSEngine>
#include <QObject>
#include <QVariantList>

#include <cmath>
#include <memory>

#define N_(x) x

namespace motion {

namespace {

QString tr(const char *s) { return QCoreApplication::translate("motion", s); }

// bruit doux reproductible (-1..1)
double hacher(qint64 n)
{
    n = (n << 13) ^ n;
    return 1.0 - double((n * (n * n * 15731 + 789221) + 1376312589) & 0x7fffffff) / 1073741824.0;
}

double bruit1(double graine, double x)
{
    const double i = std::floor(x), f = x - i;
    const qint64 g = qint64(graine) * 7919;
    const double a = hacher(qint64(i) + g), b = hacher(qint64(i) + 1 + g);
    // pentes aux deux bouts : une courbe douce, sans arrêt à chaque entier
    const double pa = hacher(qint64(i) * 31 + g + 17), pb = hacher((qint64(i) + 1) * 31 + g + 17);
    const double u = f * f * (3 - 2 * f);
    const double v = a + pa * f * 0.5, w = b - pb * (1 - f) * 0.5;
    return std::clamp(v + (w - v) * u, -1.0, 1.0);
}

Propriete *trouver(const Composition &c, int i, const QString &chemin)
{
    if (i < 0 || i >= c.calques.size())
        return nullptr;
    return proprieteParChemin(const_cast<Calque &>(c.calques[i]), chemin);
}

class PontExpr : public QObject
{
    Q_OBJECT
public:
    const Projet *p = nullptr;
    const Composition *c = nullptr;

    Q_INVOKABLE QVariantList valeur(int i, const QString &chemin, double t) const
    {
        QVariantList r;
        if (const Propriete *pr = trouver(*c, i, chemin))
            for (const double x : pr->a(t))
                r << x;
        else
            r << 0.0;
        return r;
    }
    Q_INVOKABLE QVariantList cles(int i, const QString &chemin) const
    {
        QVariantList r;
        if (const Propriete *pr = trouver(*c, i, chemin))
            for (const ImageCle &k : pr->cles)
                r << k.temps;
        return r;
    }
    Q_INVOKABLE bool existe(int i, const QString &chemin) const { return trouver(*c, i, chemin) != nullptr; }
    Q_INVOKABLE int calqueParNom(const QString &nom) const
    {
        for (int i = 0; i < c->calques.size(); ++i)
            if (c->calques[i].nom == nom)
                return i;
        return -1;
    }
    Q_INVOKABLE QString nomCalque(int i) const { return i >= 0 && i < c->calques.size() ? c->calques[i].nom : QString(); }
    Q_INVOKABLE bool visible(int i) const { return i >= 0 && i < c->calques.size() && c->calques[i].visible; }
    Q_INVOKABLE double entree(int i) const { return i >= 0 && i < c->calques.size() ? c->calques[i].entree : 0; }
    Q_INVOKABLE double sortie(int i) const { return i >= 0 && i < c->calques.size() ? c->calques[i].sortie : 0; }
    Q_INVOKABLE QString cheminEffet(int i, const QString &nom, const QString &param) const
    {
        if (i < 0 || i >= c->calques.size())
            return {};
        const auto &ef = c->calques[i].effets;
        for (int e = 0; e < ef.size(); ++e)
            if (const DescriptionEffet *de = descriptionEffet(ef[e].type);
                ef[e].type == nom || (de && (tr(de->nom) == nom || QString::fromUtf8(de->nom) == nom)))
                return QStringLiteral("effet%1/%2").arg(e).arg(param);
        bool ok = false;
        const int e = nom.toInt(&ok);
        return ok ? QStringLiteral("effet%1/%2").arg(e - 1).arg(param) : QString();
    }
    Q_INVOKABLE double largeur() const { return c ? c->largeur : 0; }
    Q_INVOKABLE double hauteur() const { return c ? c->hauteur : 0; }
    Q_INVOKABLE double duree() const { return c->duree; }
    Q_INVOKABLE double ips() const { return c->ips; }
    Q_INVOKABLE int nombreCalques() const { return c->calques.size(); }
    Q_INVOKABLE double bruit(double graine, double x) const { return bruit1(graine, x); }
    Q_INVOKABLE double hasard(double graine, double n) const
    {
        return (hacher(qint64(graine) * 104729 + qint64(n) * 1299709 + 7) + 1) / 2;   // 0..1
    }
};

// Le moteur et ses aides (un par fil de calcul : les rendus se font en parallèle)
const char *PRELUDE = R"JS(
var time = 0, temps = 0, value = 0, valeur = 0, index = 0, __i = 0, __chemin = '', __graine = 0, __n = 0;
var thisLayer, calque;
function __v(a) { return a.length == 1 ? a[0] : a; }
function __arr(x) { return Array.isArray(x) ? x : [x]; }
function Calque(i) { this.__i = i; this.index = i + 1; }
Calque.prototype.valeur = function (ch, t) {
    if (!__p.existe(this.__i, ch)) throw new Error('valeur inconnue : ' + ch);
    return __v(__p.valeur(this.__i, ch, t === undefined ? time : t));
};
Calque.prototype.valueAtTime = function (ch, t) { return this.valeur(ch, t); };
Calque.prototype.valeurA = Calque.prototype.valueAtTime;
Calque.prototype.effet = function (nom, param, t) {
    var ch = __p.cheminEffet(this.__i, String(nom), String(param));
    if (!ch) throw new Error('effet introuvable : ' + nom);
    return this.valeur(ch, t);
};
Calque.prototype.effect = function (nom) { var c = this; return function (param) { return c.effet(nom, param); }; };
(function () {
    var n = { position: 'position', echelle: 'echelle', scale: 'echelle', rotation: 'rotation', opacite: 'opacite',
              opacity: 'opacite', ancrage: 'ancrage', anchorPoint: 'ancrage', position_z: 'position_z',
              rotation_x: 'rotation_x', xRotation: 'rotation_x', rotation_y: 'rotation_y', yRotation: 'rotation_y',
              volume: 'volume' };
    for (var k in n) (function (k, ch) {
        Object.defineProperty(Calque.prototype, k, { get: function () { return this.valeur(ch); } });
    })(k, n[k]);
    Object.defineProperty(Calque.prototype, 'nom', { get: function () { return __p.nomCalque(this.__i); } });
    Object.defineProperty(Calque.prototype, 'name', { get: function () { return __p.nomCalque(this.__i); } });
    Object.defineProperty(Calque.prototype, 'visible', { get: function () { return __p.visible(this.__i); } });
    Object.defineProperty(Calque.prototype, 'inPoint', { get: function () { return __p.entree(this.__i); } });
    Object.defineProperty(Calque.prototype, 'outPoint', { get: function () { return __p.sortie(this.__i); } });
})();
var thisComp = {
    layer: function (x) {
        var i = typeof x === 'number' ? x - 1 : __p.calqueParNom(String(x));
        if (i < 0 || i >= __p.nombreCalques()) throw new Error('calque introuvable : ' + x);
        return new Calque(i);
    },
    get width() { return __p.largeur(); }, get height() { return __p.hauteur(); },
    get duration() { return __p.duree(); }, get frameDuration() { return 1 / __p.ips(); },
    get numLayers() { return __p.nombreCalques(); }
};
thisComp.calque = thisComp.layer;
Object.defineProperty(thisComp, 'largeur', { get: function () { return __p.largeur(); } });
Object.defineProperty(thisComp, 'hauteur', { get: function () { return __p.hauteur(); } });
var comp = thisComp;
function __map(a, b, f) {
    var x = __arr(a), y = __arr(b), r = [];
    for (var d = 0; d < Math.max(x.length, y.length); d++)
        r.push(f(x[d] === undefined ? x[0] : x[d], y[d] === undefined ? y[0] : y[d]));
    return __v(r);
}
function add(a, b) { return __map(a, b, function (x, y) { return x + y; }); }
function sub(a, b) { return __map(a, b, function (x, y) { return x - y; }); }
function mul(a, k) { return __map(a, k, function (x, y) { return x * y; }); }
function div(a, k) { return __map(a, k, function (x, y) { return x / y; }); }
function length(a, b) { var v = b === undefined ? __arr(a) : __arr(sub(a, b)), s = 0;
    for (var d = 0; d < v.length; d++) s += v[d] * v[d]; return Math.sqrt(s); }
function clamp(x, a, b) { return __map(x, 0, function (v) { return Math.min(Math.max(v, a), b); }); }
function degreesToRadians(d) { return d * Math.PI / 180; }
function radiansToDegrees(r) { return r * 180 / Math.PI; }
function __interp(t, t0, t1, v0, v1, f) {
    if (v0 === undefined) { v0 = t0; v1 = t1; t0 = 0; t1 = 1; }
    var u = t1 == t0 ? 1 : Math.min(Math.max((t - t0) / (t1 - t0), 0), 1);
    u = f(u);
    return __map(v0, v1, function (a, b) { return a + (b - a) * u; });
}
function linear(t, t0, t1, v0, v1) { return __interp(t, t0, t1, v0, v1, function (u) { return u; }); }
function ease(t, t0, t1, v0, v1) { return __interp(t, t0, t1, v0, v1, function (u) { return u * u * (3 - 2 * u); }); }
function easeIn(t, t0, t1, v0, v1) { return __interp(t, t0, t1, v0, v1, function (u) { return u * u; }); }
function easeOut(t, t0, t1, v0, v1) { return __interp(t, t0, t1, v0, v1, function (u) { return 1 - (1 - u) * (1 - u); }); }
var lineaire = linear, doux = ease;
var __hg = null;
function seedRandom(n) { __hg = n; __n = 0; }
function random(a, b) {
    var u = __p.hasard(__hg === null ? __graine : __hg + 31337, __n++);
    if (a === undefined) return u;
    if (b === undefined) { b = a; a = 0; }
    return __map(a, b, function (x, y) { return x + (y - x) * u; });
}
var hasard = random, graine = seedRandom;
function noise(x) { return __p.bruit(__graine + 5, __arr(x)[0]); }
var bruit = noise;
function wiggle(f, a, oct, mult, t) {
    oct = oct || 1; mult = mult === undefined ? 0.5 : mult; t = t === undefined ? time : t;
    var v = __arr(value), r = [];
    for (var d = 0; d < v.length; d++) {
        var s = 0, am = a, fr = f;
        for (var o = 0; o < oct; o++) { s += am * __p.bruit(__graine + d * 101 + o * 7919, t * fr); am *= mult; fr *= 2; }
        r.push(v[d] + s);
    }
    return __v(r);
}
var trembler = wiggle;
function __V(t) { return __p.valeur(__i, __chemin, t); }
function __boucle(apres, type, n) {
    var c = __p.cles(__i, __chemin);
    if (c.length < 2) return value;
    type = type || 'cycle';
    var t0 = c[0], t1 = c[c.length - 1];
    if (n > 0) { if (apres) t0 = c[Math.max(0, c.length - 1 - n)]; else t1 = c[Math.min(c.length - 1, n)]; }
    var d = t1 - t0;
    if (d <= 0 || (apres && time <= t1) || (!apres && time >= t0)) return value;
    if (type == 'continue' || type == 'continuer') {
        var h = 0.001, a = __V(apres ? t1 : t0), b = __V(apres ? t1 - h : t0 + h), suite = [];
        for (var j = 0; j < a.length; j++) suite.push(a[j] + (a[j] - b[j]) / h * Math.abs(time - (apres ? t1 : t0)));
        return __v(suite);
    }
    var k = Math.floor((time - t0) / d), u = (time - t0) - k * d;
    if ((type == 'pingpong' || type == 'allerRetour') && Math.abs(k) % 2 == 1) u = d - u;
    var r = __V(t0 + u);
    if (type == 'offset' || type == 'decaler') {
        var a0 = __V(t0), a1 = __V(t1);
        for (var m = 0; m < r.length; m++) r[m] += (a1[m] - a0[m]) * k;
    }
    return __v(r);
}
function loopOut(type, n) { return __boucle(true, type, n); }
function loopIn(type, n) { return __boucle(false, type, n); }
var boucle = loopOut, boucleAvant = loopIn;
// rebond après chaque image clé (élan gardé puis amorti)
function rebond(amplitude, frequence, amortissement) {
    amplitude = amplitude === undefined ? 0.05 : amplitude;
    frequence = frequence === undefined ? 2.5 : frequence;
    amortissement = amortissement === undefined ? 6 : amortissement;
    var c = __p.cles(__i, __chemin), tk = -1;
    for (var j = 0; j < c.length; j++) if (c[j] <= time) tk = c[j];
    if (tk < 0 || tk == time) return value;
    var h = 0.01, a = __V(tk), b = __V(tk - h), dt = time - tk, v = __arr(value), r = [];
    var f = Math.sin(frequence * dt * 2 * Math.PI) / Math.exp(amortissement * dt) / (frequence * 2 * Math.PI);
    for (var j = 0; j < v.length; j++) r.push(v[j] + (a[j] - b[j]) / h * amplitude * f * 20);
    return __v(r);
}
var inertialBounce = rebond;
var textIndex = 1, textTotal = 1, selectorValue = 0, indexTexte = 1, totalTexte = 1;
function __selecteur(__code, __ix, __tot, __t, __sv) {
    time = temps = __t; textIndex = indexTexte = __ix; textTotal = totalTexte = __tot; selectorValue = __sv;
    value = valeur = __sv; __graine = __ix * 13; __n = 0; __hg = null; __i = -1; __chemin = '';
    return eval(__code);
}
function __evaluer(__code, __t, __val, __ic, __ch, __g) {
    time = temps = __t; value = valeur = __v(__val); __i = __ic; __chemin = __ch; __graine = __g; __n = 0; __hg = null;
    thisLayer = calque = new Calque(__ic); index = __ic + 1;
    return eval(__code);
}
)JS";

struct Moteur {
    QJSEngine js;
    PontExpr pont;
    QJSValue evaluer, selecteur;
    Moteur()
    {
        QJSEngine::setObjectOwnership(&pont, QJSEngine::CppOwnership);
        js.globalObject().setProperty(QStringLiteral("__p"), js.newQObject(&pont));
        js.evaluate(QString::fromUtf8(PRELUDE));
        evaluer = js.globalObject().property(QStringLiteral("__evaluer"));
        selecteur = js.globalObject().property(QStringLiteral("__selecteur"));
    }
};

Moteur &moteur()
{
    thread_local std::unique_ptr<Moteur> m;
    if (!m)
        m = std::make_unique<Moteur>();
    return *m;
}

double graineDe(const Calque &k, const QString &chemin)
{
    return double(qHash(k.id + QLatin1Char('/') + chemin) % 100000);
}

QVector<double> calculer(const Projet &p, const Composition &c, int i, const QString &chemin, const QString &code,
                         double t, const QVector<double> &base, QString *erreur)
{
    Moteur &m = moteur();
    m.pont.p = &p;
    m.pont.c = &c;
    QJSValue val = m.js.newArray(uint(base.size()));
    for (int d = 0; d < base.size(); ++d)
        val.setProperty(quint32(d), base[d]);
    const QJSValue r = m.evaluer.call({QJSValue(code), QJSValue(t), val, QJSValue(i), QJSValue(chemin),
                                       QJSValue(graineDe(c.calques[i], chemin))});
    auto echec = [&](const QString &e) {
        if (erreur)
            *erreur = e;
        return base;
    };
    if (r.isError())
        return echec(r.property(QStringLiteral("message")).toString());
    QVector<double> v;
    if (r.isNumber() || r.isBool()) {
        v.fill(r.toNumber(), std::max<qsizetype>(1, base.size()));
    } else if (r.isArray()) {
        const int n = r.property(QStringLiteral("length")).toInt();
        for (int d = 0; d < n; ++d)
            v << r.property(quint32(d)).toNumber();
        while (v.size() < base.size())
            v << base[v.size()];
    } else {
        return echec(tr(N_("Le résultat n'est pas un nombre (ni une liste de nombres).")));
    }
    for (double &x : v)
        if (!std::isfinite(x))
            return echec(tr(N_("Le résultat n'est pas un nombre fini.")));
    if (erreur)
        erreur->clear();
    return v;
}

} // namespace

bool aDesExpressions(const Composition &c)
{
    for (const Calque &k : c.calques)
        for (const Propriete *pr : const_cast<Calque &>(k).toutesProprietes())
            if (!pr->expression.isEmpty())
                return true;
    return false;
}

Composition avecExpressions(const Projet &p, const Composition &c, double t)
{
    Composition r = c;
    for (int i = 0; i < c.calques.size(); ++i) {
        Calque &kc = const_cast<Calque &>(c.calques[i]);
        const QVector<Propriete *> src = kc.toutesProprietes();
        const QVector<Propriete *> dst = r.calques[i].toutesProprietes();
        for (int j = 0; j < src.size() && j < dst.size(); ++j) {
            if (src[j]->expression.isEmpty())
                continue;
            // le chemin de la valeur, pour les boucles et le hasard
            QString chemin = src[j]->id;
            for (int e = 0; e < kc.effets.size(); ++e)
                for (const Propriete &q : kc.effets[e].params)
                    if (&q == src[j])
                        chemin = QStringLiteral("effet%1/%2").arg(e).arg(q.id);
            for (int m = 0; m < kc.masques.size(); ++m)
                for (const Propriete *q : {&kc.masques[m].chemin, &kc.masques[m].contour, &kc.masques[m].opacite, &kc.masques[m].expansion})
                    if (q == src[j])
                        chemin = QStringLiteral("masque%1/%2").arg(m).arg(q->id);
            for (int a = 0; a < kc.animations_texte.size(); ++a)
                for (const Propriete *q : kc.animations_texte[a].proprietes())
                    if (q == src[j])
                        chemin = QStringLiteral("anim%1/%2").arg(a).arg(q->id);
            const QVector<double> v = calculer(p, c, i, chemin, src[j]->expression, t, src[j]->a(t), nullptr);
            dst[j]->cles.clear();
            dst[j]->modulateurs.clear();
            dst[j]->valeur = v;
            dst[j]->expression.clear();
        }
    }
    return r;
}

QVector<double> evaluerExpression(const Projet &p, const Composition &c, int calque, const QString &chemin,
                                  const QString &code, double t, QString *erreur)
{
    if (calque < 0 || calque >= c.calques.size()) {
        if (erreur)
            *erreur = tr(N_("Calque introuvable."));
        return {};
    }
    const Propriete *pr = trouver(c, calque, chemin);
    const QVector<double> base = pr ? pr->a(t) : QVector<double>{0};
    return calculer(p, c, calque, chemin, code, t, base, erreur);
}

double evaluerSelecteurTexte(const QString &code, int index, int total, double t, double valeurForme, QString *erreur)
{
    Moteur &m = moteur();
    const QJSValue r = m.selecteur.call({QJSValue(code), QJSValue(index), QJSValue(total), QJSValue(t), QJSValue(valeurForme)});
    if (r.isError() || !(r.isNumber() || r.isBool()) || !std::isfinite(r.toNumber())) {
        if (erreur)
            *erreur = r.isError() ? r.property(QStringLiteral("message")).toString()
                                  : tr(N_("Le résultat n'est pas un nombre (ni une liste de nombres)."));
        return valeurForme;
    }
    if (erreur)
        erreur->clear();
    return r.toNumber();
}

QVector<ExempleExpression> exemplesExpressions()
{
    return {
        {tr(N_("Trembler (2 fois par seconde, de 30)")), QStringLiteral("wiggle(2, 30)")},
        {tr(N_("Boucler l'animation sans fin")), QStringLiteral("loopOut(\"cycle\")")},
        {tr(N_("Aller-retour sans fin")), QStringLiteral("loopOut(\"pingpong\")")},
        {tr(N_("Continuer sur sa lancée après la dernière clé")), QStringLiteral("loopOut(\"continue\")")},
        {tr(N_("Rebond à chaque image clé")), QStringLiteral("rebond(0.05, 2.5, 6)")},
        {tr(N_("Tourner sans fin (90° par seconde)")), QStringLiteral("value + time * 90")},
        {tr(N_("Clignoter (une fois par seconde)")), QStringLiteral("Math.floor(time * 2) % 2 ? 0 : 100")},
        {tr(N_("Battre comme un cœur")), QStringLiteral("var s = 1 + 0.08 * Math.pow(Math.max(0, Math.sin(time * 2 * Math.PI * 1.2)), 8);\nmul(value, s)")},
        {tr(N_("Suivre le calque 1 avec 0,3 s de retard")), QStringLiteral("comp.calque(1).valueAtTime(\"position\", time - 0.3)")},
        {tr(N_("Nouvelle valeur au hasard chaque seconde (0 à 100)")), QStringLiteral("seedRandom(Math.floor(time));\nrandom(0, 100)")},
        {tr(N_("Monter de 0 à 100 entre 1 s et 3 s, en douceur")), QStringLiteral("ease(time, 1, 3, 0, 100)")},
    };
}

} // namespace motion

#include "expressions.moc"
