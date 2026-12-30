#include "rendu.h"
#include "scene3d.h"
#include "armature3d.h"
#include "environnement3d.h"
#include "integres.h"

#include <map>
#include <vector>
#include <QBuffer>
#include "detourage_ia.h"
#include "marionnette.h"

#include "effets.h"
#include "relief.h"
#include "modele3d.h"
#include "trace.h"
#include "expressions.h"

#include <QFont>
#include <QFontMetricsF>
#include <QImageReader>
#include <QMatrix4x4>
#include <QPainter>
#include <QtMath>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>

namespace motion {

namespace {

QPainter::CompositionMode modeQt(Fusion f)
{
    switch (f) {
    case Fusion::Normal: return QPainter::CompositionMode_SourceOver;
    case Fusion::Produit: return QPainter::CompositionMode_Multiply;
    case Fusion::Ecran: return QPainter::CompositionMode_Screen;
    case Fusion::Incrustation: return QPainter::CompositionMode_Overlay;
    case Fusion::Addition: return QPainter::CompositionMode_Plus;
    case Fusion::Difference: return QPainter::CompositionMode_Difference;
    case Fusion::Eclaircir: return QPainter::CompositionMode_Lighten;
    case Fusion::Assombrir: return QPainter::CompositionMode_Darken;
    case Fusion::Lumiere: return QPainter::CompositionMode_SoftLight;
    }
    return QPainter::CompositionMode_SourceOver;
}

// format des images de travail de la composition en cours (8, 16 bits ou 32 bits flottant ; voir Rendu::image)
thread_local QImage::Format formatTravail = QImage::Format_ARGB32_Premultiplied;

QImage::Format formatProfondeur(int profondeur)
{
    return profondeur >= 32 ? QImage::Format_RGBA32FPx4_Premultiplied
           : profondeur >= 16 ? QImage::Format_RGBA64_Premultiplied
                              : QImage::Format_ARGB32_Premultiplied;
}

QImage vide(const QSize &s)
{
    QImage i(s, formatTravail);
    i.fill(Qt::transparent);
    return i;
}

// multiplie l'alpha de img par le masque (0..255 dans l'alpha de m)
void multiplierAlpha(QImage &img, const QImage &m0, bool luminance, bool inverse)
{
    const QImage m = m0.format() == QImage::Format_ARGB32_Premultiplied ? m0 : m0.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    auto part = [&](QRgb k) {
        int a = qAlpha(k);
        if (luminance && a > 0)
            a = std::min(255, (qRed(k) * 54 + qGreen(k) * 183 + qBlue(k) * 19) >> 8);
        return inverse ? 255 - a : a;
    };
    if (img.format() == QImage::Format_RGBA32FPx4_Premultiplied || img.format() == QImage::Format_RGBA64_Premultiplied) {
        const bool flottant = img.format() == QImage::Format_RGBA32FPx4_Premultiplied;
        for (int y = 0; y < img.height(); ++y) {
            const QRgb *k = reinterpret_cast<const QRgb *>(m.constScanLine(y));
            for (int x = 0; x < img.width(); ++x) {
                const int a = part(k[x]);
                if (a == 255)
                    continue;
                if (flottant) {
                    float *p = reinterpret_cast<float *>(img.scanLine(y)) + 4 * x;
                    for (int c = 0; c < 4; ++c)
                        p[c] *= a / 255.f;
                } else {
                    QRgba64 &p = reinterpret_cast<QRgba64 *>(img.scanLine(y))[x];
                    p = qRgba64(quint16(p.red() * a / 255), quint16(p.green() * a / 255), quint16(p.blue() * a / 255),
                                quint16(p.alpha() * a / 255));
                }
            }
        }
        return;
    }
    if (img.format() != QImage::Format_ARGB32_Premultiplied)
        img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < img.height(); ++y) {
        QRgb *l = reinterpret_cast<QRgb *>(img.scanLine(y));
        const QRgb *k = reinterpret_cast<const QRgb *>(m.constScanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            int a = qAlpha(k[x]);
            if (luminance && a > 0)    // luminance (prémultipliée : la luminance tient déjà compte de l'alpha)
                a = std::min(255, (qRed(k[x]) * 54 + qGreen(k[x]) * 183 + qBlue(k[x]) * 19) >> 8);
            if (inverse)
                a = 255 - a;
            if (a == 255)
                continue;
            const QRgb p = l[x];
            l[x] = qRgba(qRed(p) * a / 255, qGreen(p) * a / 255, qBlue(p) * a / 255, qAlpha(p) * a / 255);
        }
    }
}

QPainterPath etoile(double w, double h, int n, double creux)
{
    QPainterPath c;
    n = std::max(3, n);
    for (int i = 0; i < 2 * n; ++i) {
        const double a = -M_PI / 2 + i * M_PI / n;
        const double r = (i % 2) ? (1 - creux) : 1.0;
        const QPointF p(std::cos(a) * w / 2 * r, std::sin(a) * h / 2 * r);
        i ? c.lineTo(p) : c.moveTo(p);
    }
    c.closeSubpath();
    return c;
}

} // namespace

QPainterPath cheminForme(const Calque &k, double t)
{
    const auto s = k.taille_forme.a(t);
    const double w = s.value(0), h = s.value(1);
    QPainterPath c;
    switch (k.forme) {
    case GenreForme::Rectangle: {
        const double r = std::min(k.arrondi.a1(t), std::min(w, h) / 2);
        c.addRoundedRect(QRectF(-w / 2, -h / 2, w, h), r, r);
        break;
    }
    case GenreForme::Ellipse:
        c.addEllipse(QRectF(-w / 2, -h / 2, w, h));
        break;
    case GenreForme::Polygone:
        for (int i = 0; i < std::max(3, k.cotes); ++i) {
            const double a = -M_PI / 2 + i * 2 * M_PI / std::max(3, k.cotes);
            const QPointF p(std::cos(a) * w / 2, std::sin(a) * h / 2);
            i ? c.lineTo(p) : c.moveTo(p);
        }
        c.closeSubpath();
        break;
    case GenreForme::Etoile:
        c = etoile(w, h, k.cotes, std::clamp(k.creux.a1(t) / 100, 0.0, 0.95));
        break;
    case GenreForme::Trace:
        if (!k.chemin.valeur.isEmpty() || k.chemin.animee())
            c = cheminTrace(decoderTrace(k.chemin.a(t)));
        else
            for (int i = 0; i < k.trace.size(); ++i)
                i ? c.lineTo(k.trace[i]) : c.moveTo(k.trace[i]);
        break;
    }
    ModificateursForme m;
    m.arrondi = k.forme == GenreForme::Rectangle || k.forme == GenreForme::Ellipse ? 0 : k.arrondi.a1(t);
    m.zigzag = k.zigzag.a1(t);
    m.cretes = std::clamp(int(std::lround(k.cretes.a1(t))), 1, 500);
    m.zigzagLisse = k.zigzag_lisse;
    m.tourbillon = k.tourbillon.a1(t);
    m.gonfler = k.gonfler.a1(t);
    m.fusion = FusionTraces(std::clamp(k.fusion_traces, 0, 4));
    return appliquerModificateurs(c, m);
}

QFont policeTexte(const Calque &k, double t, double graisseEnPlus)
{
    QFont f(k.police);
    f.setPixelSize(std::max(1, int(k.taille_texte.a1(t) + 0.5)));
    f.setItalic(k.italique);
    f.setLetterSpacing(QFont::AbsoluteSpacing, k.interlettre.a1(t));
    if (k.police_variable || std::abs(graisseEnPlus) > 1e-6) {
        const double g = std::clamp((k.police_variable ? k.graisse.a1(t) : (k.gras ? 700.0 : 400.0)) + graisseEnPlus, 1.0, 1000.0);
        f.setWeight(QFont::Weight(std::clamp(int(std::lround(g / 100.0) * 100), 100, 900)));
        f.setVariableAxis(QFont::Tag("wght"), float(g));
        if (k.police_variable)
            f.setVariableAxis(QFont::Tag("wdth"), float(std::clamp(k.largeur_police.a1(t), 1.0, 1000.0)));
    } else {
        f.setBold(k.gras);
    }
    if (k.largeur_max > 0 && !texteSurTrace(k)) {   // texte trop long : réduit pour tenir dans la largeur
        const QFontMetricsF fm(f);
        double large = 0;
        for (const QString &l : k.texteA(t).split('\n'))
            large = std::max(large, fm.horizontalAdvance(l));
        if (large > k.largeur_max) {
            const double q = k.largeur_max / large;
            f.setPixelSize(std::max(1, int(f.pixelSize() * q)));
            f.setLetterSpacing(QFont::AbsoluteSpacing, k.interlettre.a1(t) * q);
        }
    }
    return f;
}

QPainterPath cheminTexte(const Calque &k, double t)
{
    if (texteAnime(k) || texteSurTrace(k) || k.texte_vertical) {
        QPainterPath c;
        c.setFillRule(Qt::WindingFill);
        for (const MorceauTexte &m : morceauxTexte(k, t))
            if (m.opacite > 0)
                c.addPath(m.chemin);
        return c;
    }
    const QFont f = policeTexte(k, t);
    const QFontMetricsF fm(f);
    const QStringList lignes = k.texteA(t).split('\n');
    QPainterPath c;
    const double haut = fm.lineSpacing() * lignes.size();
    double y = -haut / 2 + fm.ascent();
    for (const QString &l : lignes) {
        const double w = fm.horizontalAdvance(l);
        const double x = k.alignement == 0 ? 0 : k.alignement == 1 ? -w / 2 : -w;
        c.addText(x, y, f, l);
        y += fm.lineSpacing();
    }
    if (k.police_variable)               // contours qui se chevauchent (polices variables) : réunis
        c = c.simplified();
    return c;
}

bool texteSurTrace(const Calque &k)
{
    return k.genre == Genre::Texte && k.trace_texte > 0 && k.trace_texte <= k.masques.size();
}

bool texteAnime(const Calque &k)
{
    for (const AnimTexte &a : k.animations_texte)
        if (a.actif)
            return true;
    return false;
}

// Élan d'une unité : v de 0 (texte normal) à 1 (effet plein), chaque bout doux (> 0) ou vif (< 0), en %.
static double elanSelection(double v, double plein, double normal)
{
    if (v <= 0 || v >= 1)
        return v;
    const double h = std::clamp(plein / 100, -1.0, 1.0), b = std::clamp(normal / 100, -1.0, 1.0);
    const double x1 = std::max(0.0, b), y1 = std::max(0.0, -b), x2 = 1 - std::max(0.0, h), y2 = 1 - std::max(0.0, -h);
    double s0 = 0, s1 = 1;              // courbe de Bézier (0,0) (x1,y1) (x2,y2) (1,1), toujours croissante en x
    for (int i = 0; i < 40; ++i) {
        const double s = (s0 + s1) / 2, q = 1 - s;
        (3 * q * q * s * x1 + 3 * q * s * s * x2 + s * s * s < v ? s0 : s1) = s;
    }
    const double s = (s0 + s1) / 2, q = 1 - s;
    return 3 * q * q * s * y1 + 3 * q * s * s * y2 + s * s * s;
}

double partSelection(const AnimTexte &a, double r, int n, double t)
{
    const double dec = a.decalage.a1(t);
    double s = (a.debut.a1(t) + dec) / 100.0 * n, e = (a.fin.a1(t) + dec) / 100.0 * n;
    if (e < s)
        std::swap(s, e);
    double v = 0;
    if (a.forme == FormeSelection::Carre) {
        v = a.entier ? (r + 0.5 >= s && r + 0.5 < e ? 1 : 0)   // le milieu de l'unité dans la sélection
                     : std::clamp(std::min(e, r + 1) - std::max(s, r), 0.0, 1.0);
    } else {
        const double u = e - s > 1e-9 ? (r + 0.5 - s) / (e - s) : (r + 0.5 < s ? -1 : 2);
        switch (a.forme) {
        case FormeSelection::Montee: v = std::clamp(u, 0.0, 1.0); break;
        case FormeSelection::Descente: v = 1 - std::clamp(u, 0.0, 1.0); break;
        case FormeSelection::Triangle: v = u < 0 || u > 1 ? 0 : 1 - std::abs(2 * u - 1); break;
        case FormeSelection::Rond: v = u < 0 || u > 1 ? 0 : std::sqrt(std::max(0.0, 1 - (2 * u - 1) * (2 * u - 1))); break;
        case FormeSelection::Vague: v = 0.5 - 0.5 * std::cos(2 * M_PI * u); break;   // répétée sur tout le texte
        default: break;
        }
        if (a.entier)
            v = v >= 0.5 ? 1 : 0;
    }
    // les deux douceurs, si elles servent, remplacent « Mouvement doux »
    const double plein = a.douceur_plein.a1(t), normal = a.douceur_normal.a1(t);
    if (plein != 0 || normal != 0 || !a.douceur_plein.cles.isEmpty() || !a.douceur_normal.cles.isEmpty())
        return elanSelection(v, plein, normal);
    if (a.doux)
        v = v * v * (3 - 2 * v);
    return v;
}

namespace {
// Rang de chaque unité selon l'ordre choisi (0 = sélectionnée la première).
QVector<double> rangs(const AnimTexte &a, int n)
{
    QVector<double> r(n);
    for (int i = 0; i < n; ++i)
        r[i] = i;
    switch (a.ordre) {
    case OrdreTexte::Inverse:
        for (int i = 0; i < n; ++i)
            r[i] = n - 1 - i;
        break;
    case OrdreTexte::Centre:            // du milieu vers les bords
        for (int i = 0; i < n; ++i)
            r[i] = n > 1 ? std::abs(i - (n - 1) / 2.0) / ((n - 1) / 2.0) * (n - 1) : 0;
        break;
    case OrdreTexte::Aleatoire: {
        QVector<int> p(n);
        for (int i = 0; i < n; ++i)
            p[i] = i;
        uint32_t x = uint32_t(a.graine) * 2654435761u + 12345u;   // toujours le même mélange pour une graine
        for (int i = n - 1; i > 0; --i) {
            x ^= x << 13;
            x ^= x >> 17;
            x ^= x << 5;
            std::swap(p[i], p[int(x % uint32_t(i + 1))]);
        }
        for (int i = 0; i < n; ++i)
            r[p[i]] = i;
        break;
    }
    default:
        break;
    }
    return r;
}
} // namespace

QVector<MorceauTexte> morceauxTexte(const Calque &k, double t)
{
    const QFont f = policeTexte(k, t);
    const QFontMetricsF fm(f);
    const QStringList lignes = k.texteA(t).split('\n');
    // lettres placées une à une, avec leur mot et leur ligne
    struct Lettre { QPainterPath chemin; QRectF case_; int mot, ligne; QString car; double x, y; };
    QVector<Lettre> lettres;
    int mot = 0;
    const double haut = fm.lineSpacing() * lignes.size();
    double y = -haut / 2 + fm.ascent();
    for (int li = 0; li < lignes.size(); ++li) {
        const QString &l = lignes[li];
        const double w = fm.horizontalAdvance(l);
        const double x0 = k.alignement == 0 ? 0 : k.alignement == 1 ? -w / 2 : -w;
        bool dansMot = false;
        for (int j = 0; j < l.size();) {
            const int n = l[j].isHighSurrogate() && j + 1 < l.size() ? 2 : 1;
            const QString ch = l.mid(j, n);
            if (ch.at(0).isSpace()) {
                if (dansMot)
                    ++mot;
                dansMot = false;
                j += n;
                continue;
            }
            dansMot = true;
            // le début se mesure depuis la fin : « a » se rapproche de « T » (crénage), et l'espace qui suit reste juste
            const double xb = x0 + fm.horizontalAdvance(l.left(j + n)), xa = xb - fm.horizontalAdvance(ch);
            Lettre le;
            le.chemin.addText(xa, y, f, ch);
            if (k.police_variable)       // contours qui se chevauchent (polices variables) : réunis
                le.chemin = le.chemin.simplified();
            le.case_ = QRectF(xa, y - fm.ascent(), std::max(1.0, xb - xa), fm.ascent() + fm.descent());
            le.mot = mot;
            le.ligne = li;
            le.car = ch;
            le.x = xa;
            le.y = y;
            lettres.append(le);
            j += n;
        }
        if (dansMot)
            ++mot;
        y += fm.lineSpacing();
    }
    if (k.texte_vertical && !texteSurTrace(k)) {   // colonnes de droite à gauche, chaque lettre au milieu de la sienne
        const double pas = fm.ascent() + fm.descent() + k.interlettre.a1(t), colonne = fm.lineSpacing() * 1.1;
        QVector<int> rang(lignes.size(), 0), nombre(lignes.size(), 0);
        for (const Lettre &le : std::as_const(lettres))
            ++nombre[le.ligne];
        for (Lettre &le : lettres) {
            const double total = pas * nombre[le.ligne];
            const double hautCol = k.alignement == 0 ? 0 : k.alignement == 1 ? -total / 2 : -total;
            const QPointF d((lignes.size() - 1) * colonne / 2 - le.ligne * colonne - le.case_.center().x(),
                            hautCol + pas * rang[le.ligne]++ + fm.ascent() - le.y);
            le.chemin.translate(d);
            le.case_.translate(d);
            le.x += d.x();
            le.y += d.y();
        }
    }
    // texte sur un tracé : chaque lettre posée sur le tracé à sa distance, tournée selon la pente ; les lignes
    // suivantes restent parallèles (en dessous du tracé)
    QVector<QTransform> placement(lettres.size());
    if (texteSurTrace(k) && !lettres.isEmpty()) {
        const Masque &mq = k.masques[k.trace_texte - 1];
        QPainterPath ch;
        if (!mq.chemin.valeur.isEmpty() || mq.chemin.animee())
            ch = cheminTrace(decoderTrace(mq.chemin.a(t)));   // ouvert s'il a été laissé ouvert
        else
            ch = mq.cheminA(t);
        if (k.trace_inverse)
            ch = ch.toReversed();
        const double L = ch.length();
        if (L > 1e-6) {
            const double y0 = -haut / 2 + fm.ascent();
            const double s0 = k.marge_trace.a1(t) / 100.0 * L;
            const bool ferme = ch.elementCount() > 1 && QPointF(ch.elementAt(0)) == ch.currentPosition();
            QVector<double> debutLigne(lignes.size()), largeurLigne(lignes.size());
            for (int li = 0; li < lignes.size(); ++li) {
                largeurLigne[li] = fm.horizontalAdvance(lignes[li]);
                debutLigne[li] = k.alignement == 0 ? 0 : k.alignement == 1 ? -largeurLigne[li] / 2 : -largeurLigne[li];
            }
            for (int i = 0; i < lettres.size(); ++i) {
                Lettre &le = lettres[i];
                const double xc = le.case_.center().x();
                const double w = largeurLigne[le.ligne];
                double s = s0 + (xc - debutLigne[le.ligne]);
                if (k.alignement == 1)
                    s += L / 2 - w / 2;
                else if (k.alignement == 2)
                    s += L - w;
                QPointF P;
                double ang;
                if (ferme) {
                    s = std::fmod(s, L);
                    if (s < 0)
                        s += L;
                }
                if (s < 0 || s > L) {            // au-delà d'un bout : dans le prolongement du tracé
                    const double bout = s < 0 ? 0 : 1;
                    ang = ch.angleAtPercent(bout);
                    const double a = -ang * M_PI / 180, d = s < 0 ? s : s - L;
                    P = ch.pointAtPercent(bout) + QPointF(std::cos(a), std::sin(a)) * d;
                } else {
                    const double pc = ch.percentAtLength(s);
                    P = ch.pointAtPercent(pc);
                    ang = ch.angleAtPercent(pc);
                }
                QTransform m;
                m.translate(P.x(), P.y());
                m.rotate(-ang);
                m.translate(-xc, -y0);
                placement[i] = m;
                le.chemin = m.map(le.chemin);
                le.case_ = m.mapRect(le.case_);
            }
        }
    }
    // par lettre : décalage, échelle, rotation, opacité, flou, couleur (toutes les animations additionnées)
    struct Effet1 { QPointF dp; double sx = 1, sy = 1, rot = 0, op = 1, flou = 0; QColor couleur; double force = 0;
                    double opr = 1, opc = 1, graisse = 0; };
    QVector<Effet1> ef(lettres.size());
    for (const AnimTexte &a : k.animations_texte) {
        if (!a.actif)
            continue;
        // unités : lettres, mots ou lignes, avec leur case (centre des rotations et des agrandissements)
        auto uniteDe = [&](const Lettre &le) { return a.unite == UniteTexte::Lettre ? -1 : a.unite == UniteTexte::Mot ? le.mot : le.ligne; };
        int n = 0;
        QVector<int> numero(lettres.size());
        QHash<int, int> vus;
        for (int i = 0; i < lettres.size(); ++i) {
            const int u = uniteDe(lettres[i]);
            if (u < 0)
                numero[i] = n++;
            else {
                auto it = vus.find(u);
                if (it == vus.end())
                    it = vus.insert(u, n++);
                numero[i] = it.value();
            }
        }
        if (n == 0)
            continue;
        QVector<QRectF> cases(n);
        for (int i = 0; i < lettres.size(); ++i)
            cases[numero[i]] = cases[numero[i]].isNull() ? lettres[i].case_ : cases[numero[i]].united(lettres[i].case_);
        const QVector<double> rg = rangs(a, n);
        const auto p = a.position.a(t), e = a.echelle.a(t), c = a.couleur.a(t);
        const double rot = a.rotation.a1(t), op = a.opacite.a1(t) / 100.0, fl = a.flou.a1(t), fc = a.force_couleur.a1(t) / 100.0;
        const double opr = a.opacite_remplir.a1(t) / 100.0, opc = a.opacite_contour.a1(t) / 100.0;
        const double gr = a.graisse.a1(t);
        const QColor coul(std::clamp(int(c.value(0)), 0, 255), std::clamp(int(c.value(1)), 0, 255), std::clamp(int(c.value(2)), 0, 255));
        QVector<double> parts(n);
        for (int u = 0; u < n; ++u)
            parts[u] = partSelection(a, rg[u], n, t);
        if (!a.expression.isEmpty())             // sélection par expression : une valeur (%) par unité
            for (int u = 0; u < n; ++u)
                parts[u] = std::clamp(evaluerSelecteurTexte(a.expression, u + 1, n, t, parts[u] * 100) / 100.0, -1.0, 2.0);
        for (int i = 0; i < lettres.size(); ++i) {
            const double v = parts[numero[i]];
            if (v <= 0)
                continue;
            Effet1 &x = ef[i];
            const QPointF centre = cases[numero[i]].center();
            // l'agrandissement et la rotation d'un mot ou d'une ligne se font autour de son centre : la lettre
            // se déplace en plus vers sa place dans le mot agrandi / tourné
            const double sx = 1 + v * (e.value(0) / 100.0 - 1), sy = 1 + v * (e.value(1) / 100.0 - 1);
            QTransform m;
            m.translate(centre.x(), centre.y());
            m.rotate(rot * v);
            m.scale(sx, sy);
            m.translate(-centre.x(), -centre.y());
            const QPointF c0 = lettres[i].case_.center();
            x.dp += m.map(c0) - c0 + QPointF(p.value(0), p.value(1)) * v;
            x.sx *= sx;
            x.sy *= sy;
            x.rot += rot * v;
            x.op *= 1 + v * (op - 1);
            x.opr *= 1 + v * (opr - 1);
            x.opc *= 1 + v * (opc - 1);
            x.flou += fl * v;
            x.graisse += gr * v;
            if (fc * v > 0) {
                x.couleur = coul;
                x.force = std::clamp(fc * v, 0.0, 1.0);
            }
        }
    }
    // graisse changée lettre par lettre (police variable) : la lettre est redessinée, centrée sur sa place
    for (int i = 0; i < lettres.size(); ++i)
        if (std::abs(ef[i].graisse) > 0.5) {
            const QFont f2 = policeTexte(k, t, ef[i].graisse);
            const QFontMetricsF fm2(f2);
            const double dx = (lettres[i].case_.width() - fm2.horizontalAdvance(lettres[i].car)) / 2;
            QPainterPath ch;
            ch.addText(lettres[i].x + dx, lettres[i].y, f2, lettres[i].car);
            lettres[i].chemin = placement[i].map(ch.simplified());
        }
    QVector<MorceauTexte> r;
    r.reserve(lettres.size());
    for (int i = 0; i < lettres.size(); ++i) {
        const Effet1 &x = ef[i];
        const QPointF c0 = lettres[i].case_.center();
        QTransform m;
        m.translate(c0.x() + x.dp.x(), c0.y() + x.dp.y());
        m.rotate(x.rot);
        m.scale(x.sx, x.sy);
        m.translate(-c0.x(), -c0.y());
        MorceauTexte mo;
        mo.chemin = m.map(lettres[i].chemin);
        mo.opacite = std::clamp(x.op, 0.0, 1.0);
        mo.opacite_remplir = std::clamp(x.opr, 0.0, 1.0);
        mo.opacite_contour = std::clamp(x.opc, 0.0, 1.0);
        mo.flou = std::max(0.0, x.flou);
        mo.couleur = k.couleur;
        if (x.force > 0)
            mo.couleur = QColor::fromRgbF(k.couleur.redF() + (x.couleur.redF() - k.couleur.redF()) * x.force,
                                          k.couleur.greenF() + (x.couleur.greenF() - k.couleur.greenF()) * x.force,
                                          k.couleur.blueF() + (x.couleur.blueF() - k.couleur.blueF()) * x.force,
                                          k.couleur.alphaF());
        r.append(mo);
    }
    return r;
}

QPainterPath partieChemin(const QPainterPath &c, double debut, double fin)
{
    debut = std::clamp(debut, 0.0, 1.0);
    fin = std::clamp(fin, 0.0, 1.0);
    if (debut <= 0 && fin >= 1)
        return c;
    QPainterPath r;
    if (fin <= debut)
        return r;
    const double L = c.length();
    const int n = std::max(8, int(L * (fin - debut) / 2));
    for (int i = 0; i <= n; ++i) {
        const double pc = c.percentAtLength(L * (debut + (fin - debut) * i / n));
        const QPointF p = c.pointAtPercent(std::clamp(pc, 0.0, 1.0));
        if (!i)
            r.moveTo(p);
        else if (QLineF(r.currentPosition(), p).length() > 0.01)   // deux fois le même point : un gros rond avec des tirets
            r.lineTo(p);
    }
    return r;
}

// partie du tracé avec un décalage (0..1, fait le tour : la partie peut passer par le point de départ)
QPainterPath partieDecalee(const QPainterPath &c, double debut, double fin, double decalage)
{
    if ((debut <= 0 && fin >= 1) || std::abs(decalage) < 1e-9)
        return partieChemin(c, debut, fin);
    debut = std::clamp(debut, 0.0, 1.0) + decalage;
    fin = std::clamp(fin, 0.0, 1.0) + decalage;
    const double tours = std::floor(debut);
    debut -= tours;
    fin -= tours;
    if (fin <= 1)
        return partieChemin(c, debut, fin);
    QPainterPath r = partieChemin(c, debut, 1);
    r.addPath(partieChemin(c, 0, std::min(1.0, fin - 1)));
    return r;
}

// pinceau d'un dégradé (1 linéaire, 2 radial, 3 conique) de a vers b sur la boîte
QBrush pinceauDegrade(int genre, const QColor &a, const QColor &b, double angle, const QRectF &boite)
{
    const QPointF c = boite.center();
    const double an = angle * M_PI / 180;
    if (genre == 1) {
        const QPointF u(std::cos(an), std::sin(an));
        const double demi = std::max(1.0, (std::abs(boite.width() * u.x()) + std::abs(boite.height() * u.y())) / 2);
        QLinearGradient g(c - u * demi, c + u * demi);
        g.setColorAt(0, a);
        g.setColorAt(1, b);
        return g;
    }
    if (genre == 2) {
        QRadialGradient g(c, std::max(1.0, std::hypot(boite.width(), boite.height()) / 2));
        g.setColorAt(0, a);
        g.setColorAt(1, b);
        return g;
    }
    QConicalGradient g(c, -angle);                  // tour complet : a, b, puis a (sans couture)
    if (genre == 4) {                               // arc-en-ciel : toutes les teintes, sans couture
        for (int i = 0; i <= 12; ++i)
            g.setColorAt(i / 12.0, QColor::fromHsvF(std::fmod(i / 12.0, 1.0), 0.85, 1.0));
        return g;
    }
    g.setColorAt(0, a);
    g.setColorAt(0.5, b);
    g.setColorAt(1, a);
    return g;
}

namespace {

// rotation (Z) du calque, avec l'orientation le long de la trajectoire
double rotationZ(const Calque &k, double t);

// place du calque dans l'espace (4 × 4), parents compris ; un calque 2D est à la profondeur 0
QMatrix4x4 monde3D(const Composition &c, const Calque &k, double t, int garde = 0)
{
    QMatrix4x4 m;
    const auto a = k.ancrage.a(t), p = k.position.a(t), s = k.echelle.a(t);
    if (k.genre == Genre::Camera && k.vise) {          // tournée vers le point visé ; ses rotations s'ajoutent
        QVector3D o(float(p.value(0)), float(p.value(1)), float(k.position_z.a1(t)));
        if (!k.parent.isEmpty() && garde < 64)
            if (const Calque *pa = c.calque(k.parent); pa && pa != &k)
                o = monde3D(c, *pa, t, garde + 1).map(o);
        const auto v = k.cible.a(t);
        const QVector3D d = QVector3D(float(v.value(0)), float(v.value(1)), float(v.value(2))) - o;
        m.translate(o);
        if (d.length() > 1e-3f) {
            m.rotate(float(std::atan2(d.x(), d.z()) * 180 / M_PI), 0, 1, 0);
            m.rotate(float(std::atan2(-d.y(), std::hypot(d.x(), d.z())) * 180 / M_PI), 1, 0, 0);
        }
        m.rotate(float(k.rotation.a1(t)), 0, 0, 1);
        m.rotate(float(k.rotation_y.a1(t)), 0, 1, 0);
        m.rotate(float(k.rotation_x.a1(t)), 1, 0, 0);
        return m;
    }
    const bool td = k.trois_d || k.genre == Genre::Camera || k.genre == Genre::Lumiere;
    m.translate(float(p.value(0)), float(p.value(1)), td ? float(k.position_z.a1(t)) : 0.f);
    m.rotate(float(rotationZ(k, t)), 0, 0, 1);
    if (td) {
        m.rotate(float(k.rotation_y.a1(t)), 0, 1, 0);
        m.rotate(float(k.rotation_x.a1(t)), 1, 0, 0);
    }
    if (k.genre != Genre::Camera && k.genre != Genre::Lumiere) {
        m.scale(float(s.value(0) / 100), float(s.value(1) / 100), 1.f);
        m.translate(-float(a.value(0)), -float(a.value(1)), 0.f);
    }
    if (!k.parent.isEmpty() && garde < 64)
        if (const Calque *pa = c.calque(k.parent); pa && pa != &k)
            return monde3D(c, *pa, t, garde + 1) * m;
    return m;
}

// monde -> repère de la caméra ; zoom de la caméra
QMatrix4x4 vueCamera(const Composition &c, double t, double *zoom)
{
    if (const Calque *cam = cameraActive(c, t)) {
        *zoom = std::max(1.0, cam->zoom.a1(t));
        return monde3D(c, *cam, t).inverted();
    }
    *zoom = c.largeur * 1.38889;               // caméra par défaut : centrée, un calque à Z = 0 garde sa taille
    QMatrix4x4 v;
    v.translate(-float(c.largeur / 2.0), -float(c.hauteur / 2.0), float(*zoom));
    return v;
}

} // namespace

// objet 3D du calque à cet instant (animation comprise)
static std::shared_ptr<const Modele3D> modeleDe(const Calque &k, double t)
{
    auto m = chargerModele(k.fichier);
    if (m && m->ok() && m->armature && k.anim3d >= 0 && k.anim3d < int(m->armature->animations.size()))
        m = modeleAnime(m, k.anim3d, tempsAnimation(t - k.debut, k.anim3d_vitesse / 100, k.anim3d_decalage,
                                                    m->armature->animations[size_t(k.anim3d)].duree, k.anim3d_boucle));
    return m;
}

// L'objet tient dans le carré du calque (largeur), centré ; Y vers le haut et Z vers l'avant dans le fichier
static QMatrix4x4 placementModele(const Composition &c, const Calque &k, double t, const Modele3D &m)
{
    const QVector3D centre = (m.min + m.max) / 2, d = m.max - m.min;
    const double u = k.largeur / std::max({double(d.x()), double(d.y()), double(d.z()), 1e-9});
    const double sz = k.echelle.a(t).value(0) / 100;      // la profondeur suit l'échelle horizontale
    QMatrix4x4 local;
    local.translate(float(k.largeur / 2.0), float(k.hauteur / 2.0), 0.f);
    local.scale(float(u), float(-u), float(-u * sz));
    local.translate(-centre);
    return monde3D(c, k, t) * local;
}

// lumières, position de la caméra et calques qui font de l'ombre, pour cet instant
Scene3D Rendu::scene3D(const Projet &p, const Composition &c, double t)
{
    Scene3D s;
    if (!c.env3d.isEmpty() && std::any_of(c.calques.begin(), c.calques.end(), [](const Calque &k) { return k.genre == Genre::Modele; })) {
        s.environnement = chargerEnvironnement(c.env3d);
        s.env_rotation = c.env3d_rotation;
        s.env_force = c.env3d_intensite / 100;
    }
    QVector<double> douceurs;
    for (const Calque &k : c.calques) {
        if (k.genre != Genre::Lumiere || !k.visible || !k.actifA(t))
            continue;
        LumiereScene l;
        l.genre = int(k.lumiere);
        l.position = monde3D(c, k, t).map(QVector3D(0, 0, 0));
        const auto ci = k.cible.a(t);
        const QVector3D cible(float(ci.value(0)), float(ci.value(1)), float(ci.value(2)));
        l.direction = (cible - l.position).length() > 1e-3 ? (cible - l.position).normalized() : QVector3D(0, 0, 1);
        const double in = std::max(0.0, k.intensite.a1(t)) / 100;
        l.couleur = QVector3D(float(k.couleur.redF() * in), float(k.couleur.greenF() * in), float(k.couleur.blueF() * in));
        const double demi = std::clamp(k.cone.a1(t), 1.0, 179.0) / 2 * M_PI / 180;
        const double doux = std::clamp(k.cone_doux.a1(t), 0.0, 100.0) / 100;
        l.cosExterieur = std::cos(demi);
        l.cosInterieur = std::cos(demi * (1 - doux));
        l.portee = std::max(0.0, k.portee.a1(t));
        l.ombres = k.ombres && k.lumiere != GenreLumiere::Ambiante;
        l.obscurite = std::clamp(k.ombre_obscurite.a1(t) / 100, 0.0, 1.0);
        s.lumieres.append(l);
        douceurs << (k.ombre_douceur.a1(t));
    }
    if (s.lumieres.isEmpty())
        return s;
    double zoom = 1;
    s.camera = vueCamera(c, t, &zoom).inverted().map(QVector3D(0, 0, 0));
    double douceur = 0;
    for (const Calque &k : c.calques)
        if (k.genre == Genre::Lumiere && k.visible && k.actifA(t) && k.ombres)
            douceur = std::max(douceur, k.ombre_douceur.a1(t));
    for (const Calque &k : c.calques) {
        if (!k.trois_d || !k.projette_ombres || !k.visible || !k.actifA(t) || k.genre == Genre::Camera ||
            k.genre == Genre::Lumiere || k.genre == Genre::Son || k.genre == Genre::Nul)
            continue;
        if (k.genre == Genre::Modele) {                  // objet 3D : vraie forme, vue de chaque lumière
            if (k.opacite.a1(t) > 0)
                if (const auto m3 = modeleDe(k, t); m3 && m3->ok())
                    ajouterOmbreModele(s, *m3, placementModele(c, k, t, *m3), k.id, douceurs, allege ? 512 : 1024);
            continue;
        }
        ProjecteurOmbre o;
        o.id = k.id;
        const QMatrix4x4 m = monde3D(c, k, t);
        o.origine = m.map(QVector3D(0, 0, 0));
        o.ex = m.map(QVector3D(1, 0, 0)) - o.origine;
        o.ey = m.map(QVector3D(0, 1, 0)) - o.origine;
        o.rect = contenu(p, k, t);
        if (o.rect.isEmpty())
            continue;
        o.echelle = std::min(1.0, 640.0 / std::max(o.rect.width(), o.rect.height()));
        // marge pour l'ombre adoucie
        const double marge = douceur * 2;
        o.rect.adjust(-marge, -marge, marge, marge);
        o.alpha = vide(QSize(std::max(1, int(std::ceil(o.rect.width() * o.echelle))), std::max(1, int(std::ceil(o.rect.height() * o.echelle)))));
        {
            QPainter q(&o.alpha);
            q.setRenderHint(QPainter::Antialiasing);
            q.setRenderHint(QPainter::SmoothPixmapTransform);
            q.scale(o.echelle, o.echelle);
            q.translate(-o.rect.x(), -o.rect.y());
            dessinerContenu(q, p, k, t, o.echelle, 1);
        }
        if (douceur * o.echelle > 0.3)
            flouter(o.alpha, douceur * o.echelle, douceur * o.echelle);
        s.ombres.append(o);
    }
    static std::atomic<quint64> suivante{0};
    s.numero = ++suivante;
    return s;
}

const Calque *cameraActive(const Composition &c, double t)
{
    for (const Calque &k : c.calques)
        if (k.genre == Genre::Camera && k.visible && k.actifA(t))
            return &k;
    return nullptr;
}

bool projeter3D(const Composition &c, const QVector3D &monde, double t, QPointF *ecran)
{
    double zoom = 1;
    const QVector3D w = vueCamera(c, t, &zoom).map(monde);
    if (w.z() < 1)
        return false;
    *ecran = QPointF(c.largeur / 2.0 + zoom * w.x() / w.z(), c.hauteur / 2.0 + zoom * w.y() / w.z());
    return true;
}

QVector3D placeCalque3D(const Composition &c, const Calque &k, double t)
{
    const auto a = k.ancrage.a(t);
    return monde3D(c, k, t).map(QVector3D(float(a.value(0)), float(a.value(1)), 0));
}

QMatrix4x4 matriceMonde(const Composition &c, const Calque &k, double t) { return monde3D(c, k, t); }
QMatrix4x4 matriceVue(const Composition &c, double t, double *zoom) { return vueCamera(c, t, zoom); }

QVector<QVector3D> coinsModele(const Composition &c, const Calque &k, double t)
{
    const auto m = chargerModele(k.fichier);
    if (!m || !m->ok())
        return {};
    const QMatrix4x4 p = placementModele(c, k, t, *m);
    const QVector3D a = m->min, b = m->max;
    QVector<QVector3D> l;
    for (const float z : {a.z(), b.z()})
        l << p.map(QVector3D(a.x(), a.y(), z)) << p.map(QVector3D(b.x(), a.y(), z)) << p.map(QVector3D(b.x(), b.y(), z)) << p.map(QVector3D(a.x(), b.y(), z));
    return l;
}

QVector3D positionMonde(const Composition &c, const Calque &k, double t)
{
    return monde3D(c, k, t).map(QVector3D(0, 0, 0));
}

double profondeur3D(const Composition &c, const Calque &k, double t)
{
    double zoom = 1;
    const QMatrix4x4 v = vueCamera(c, t, &zoom);
    const auto a = k.ancrage.a(t);
    return (v * monde3D(c, k, t)).map(QVector3D(float(a.value(0)), float(a.value(1)), 0.f)).z();
}

// partie d'un calque 3D devant la caméra (coordonnées du calque) ; vide : tout est devant
QPolygonF partieDevantCamera(const Composition &c, const Calque &k, double t)
{
    if (!k.trois_d || k.genre == Genre::Camera)
        return {};
    double zoom = 1;
    const QMatrix4x4 pm = vueCamera(c, t, &zoom) * monde3D(c, k, t);
    // la profondeur vue de la caméra varie en ligne droite sur le plan du calque : z = c0 + a x + b y
    const double c0 = pm.map(QVector3D(0, 0, 0)).z();
    const double a = pm.map(QVector3D(1000, 0, 0)).z() / 1000 - c0 / 1000, b = pm.map(QVector3D(0, 1000, 0)).z() / 1000 - c0 / 1000;
    const double pres = 2;                          // plan de coupe, juste devant la caméra
    const QPolygonF tout = {{-1e6, -1e6}, {1e6, -1e6}, {1e6, 1e6}, {-1e6, 1e6}};
    auto z = [&](const QPointF &q) { return c0 + a * q.x() + b * q.y() - pres; };
    bool coupe = false;
    for (const QPointF &q : tout)
        coupe |= z(q) < 0;
    if (!coupe)
        return {};
    QPolygonF res;                                   // coupe d'un polygone par un demi-plan
    for (int i = 0; i < tout.size(); ++i) {
        const QPointF p1 = tout[i], p2 = tout[(i + 1) % tout.size()];
        const double z1 = z(p1), z2 = z(p2);
        if (z1 >= 0)
            res << p1;
        if ((z1 >= 0) != (z2 >= 0))
            res << p1 + (p2 - p1) * (z1 / (z1 - z2));
    }
    if (res.isEmpty())
        res << QPointF(0, 0) << QPointF(0, 0) << QPointF(0, 0);   // rien devant : tout est caché
    return res;
}

QTransform Rendu::matrice(const Composition &c, const Calque &k, double t)
{
    if (k.trois_d && k.genre != Genre::Camera) {
        // calque plat vu en perspective : 4 coins projetés, transformation plane (homographie)
        double zoom = 1;
        const QMatrix4x4 pm = vueCamera(c, t, &zoom) * monde3D(c, k, t);
        QPolygonF de, vers;
        // petit carré autour du point d'ancrage (un grand carré pourrait passer derrière la caméra une fois tourné)
        const auto an = k.ancrage.a(t);
        const double ax = an.value(0), ay = an.value(1);
        for (const QPointF q : {QPointF(ax - 20, ay - 20), QPointF(ax + 20, ay - 20), QPointF(ax + 20, ay + 20), QPointF(ax - 20, ay + 20)}) {
            const QVector3D w = pm.map(QVector3D(float(q.x()), float(q.y()), 0.f));
            if (std::abs(w.z()) < 1e-3)              // carré de référence dans le plan de la caméra
                return QTransform(0, 0, 0, 0, 0, 0, -1e7, -1e7, 1);
            de << q;
            vers << QPointF(c.largeur / 2.0 + zoom * w.x() / w.z(), c.hauteur / 2.0 + zoom * w.y() / w.z());
        }
        QTransform h;
        if (QTransform::quadToQuad(de, vers, h))
            return h;
        return QTransform(0, 0, 0, 0, 0, 0, -1e7, -1e7, 1);
    }
    QTransform m;
    const auto a = k.ancrage.a(t), p = k.position.a(t), s = k.echelle.a(t);
    m.translate(p.value(0), p.value(1));
    m.rotate(rotationZ(k, t));
    m.scale(s.value(0) / 100, s.value(1) / 100);
    m.translate(-a.value(0), -a.value(1));
    if (!k.parent.isEmpty()) {
        int garde = 0;
        if (const Calque *pa = c.calque(k.parent); pa && pa != &k && ++garde < 64)
            return m * matrice(c, *pa, t);
    }
    return m;
}

namespace {
double rotationZ(const Calque &k, double t)
{
    double rot = k.rotation.a1(t);
    if (k.orienter_trajet && k.position.animee()) {   // dans le sens du mouvement
        const double h = 1.0 / 120;
        const auto av = k.position.a(t - h), ap = k.position.a(t + h);
        const double dx = ap.value(0) - av.value(0), dy = ap.value(1) - av.value(1);
        if (std::hypot(dx, dy) > 1e-6)
            rot += std::atan2(dy, dx) * 180 / M_PI;
        else if (t <= k.position.cles.first().temps) {   // avant de partir : déjà tourné vers le départ
            const auto b = k.position.a(k.position.cles.first().temps + h);
            const auto a0 = k.position.cles.first().valeur;
            if (std::hypot(b.value(0) - a0.value(0), b.value(1) - a0.value(1)) > 1e-6)
                rot += std::atan2(b.value(1) - a0.value(1), b.value(0) - a0.value(0)) * 180 / M_PI;
        }
    }
    return rot;
}
} // namespace

QImage Rendu::source(const QString &fichier)
{
    QMutexLocker v(&m_verrou);
    auto i = m_images.constFind(fichier);
    if (i != m_images.constEnd())
        return i.value();
    QImageReader r(fichier);
    QBuffer direct;                                 // image écrite directement dans la valeur publiée
    if (const QByteArray o = imageDirecte(fichier); !o.isEmpty()) {
        direct.setData(o);
        direct.open(QIODevice::ReadOnly);
        r.setDevice(&direct);
    }
    r.setAutoTransform(true);
    QImage img = r.read().convertToFormat(QImage::Format_ARGB32_Premultiplied);
    m_images.insert(fichier, img);
    return img;
}

void dessinerTraits(QPainter &p, const QVector<Trait> &traits, const QColor *teinte)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    for (const Trait &tr : traits) {
        if (tr.points.isEmpty() || (teinte && tr.gomme))
            continue;
        p.setCompositionMode(tr.gomme ? QPainter::CompositionMode_DestinationOut : QPainter::CompositionMode_SourceOver);
        const QColor c = teinte ? *teinte : tr.gomme ? QColor(Qt::black) : tr.couleur;
        if (tr.points.size() == 1) {
            p.setPen(Qt::NoPen);
            p.setBrush(c);
            p.drawEllipse(tr.points[0], tr.epaisseur / 2, tr.epaisseur / 2);
            continue;
        }
        // tracé adouci : courbes passant par le milieu de chaque segment
        QPainterPath ch(tr.points[0]);
        for (int i = 1; i + 1 < tr.points.size(); ++i)
            ch.quadTo(tr.points[i], (tr.points[i] + tr.points[i + 1]) / 2);
        ch.lineTo(tr.points.last());
        p.strokePath(ch, QPen(c, tr.epaisseur, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    }
    p.restore();
}

void peindreTraits(QImage &img, double f, const QVector<Trait> &traits, const std::function<QImage(double)> &source)
{
    if (img.format() != QImage::Format_ARGB32_Premultiplied)
        img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    QHash<qint64, QImage> sources;   // une image d'origine par décalage de temps
    for (const Trait &tr : traits) {
        if (tr.points.isEmpty())
            continue;
        if (!tr.clone && tr.douceur <= 0.001) {   // trait net : comme avant
            QPainter q(&img);
            q.scale(f, f);
            dessinerTraits(q, {tr});
            continue;
        }
        // masque du trait (blanc), dessiné un peu plus fin puis flouté (écart type 0,2 × flou) : le bord adouci reste
        // centré sur le trait, le milieu reste plein
        const double flou = std::clamp(tr.douceur, 0.0, 1.0) * tr.epaisseur / 2;
        double x0 = tr.points[0].x(), x1 = x0, y0 = tr.points[0].y(), y1 = y0;   // (un QRectF nul est ignoré par « | »)
        for (const QPointF &q : tr.points) {
            x0 = std::min(x0, q.x());
            x1 = std::max(x1, q.x());
            y0 = std::min(y0, q.y());
            y1 = std::max(y1, q.y());
        }
        const QRectF zone(x0, y0, x1 - x0, y1 - y0);
        const double m = tr.epaisseur / 2 + flou * 2 + 2;
        const QRect z = QRectF(zone.left() * f - m * f, zone.top() * f - m * f, zone.width() * f + 2 * m * f, zone.height() * f + 2 * m * f)
                            .toAlignedRect() & img.rect();
        if (z.isEmpty())
            continue;
        QImage masque(z.size(), QImage::Format_ARGB32_Premultiplied);
        masque.fill(Qt::transparent);
        {
            QPainter q(&masque);
            q.translate(-z.topLeft());
            q.scale(f, f);
            Trait blanc = tr;
            blanc.gomme = false;
            blanc.couleur = Qt::white;
            blanc.epaisseur = std::max(0.5, tr.epaisseur - 0.8 * flou);
            dessinerTraits(q, {blanc});
        }
        if (flou * f > 0.3)
            flouter(masque, flou * f * 0.4, flou * f * 0.4);
        QPainter p(&img);
        if (tr.gomme && !tr.clone) {
            p.setCompositionMode(QPainter::CompositionMode_DestinationOut);
            p.drawImage(z.topLeft(), masque);
            continue;
        }
        QImage morceau(z.size(), QImage::Format_ARGB32_Premultiplied);
        if (tr.clone) {
            const qint64 cle = qint64(std::llround(tr.decalage_temps * 1000));
            if (!sources.contains(cle)) {
                QImage s = source ? source(tr.decalage_temps) : QImage();
                if (!s.isNull() && s.size() != img.size())
                    s = s.scaled(img.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
                sources.insert(cle, s);
            }
            const QImage &s = sources[cle];
            morceau.fill(Qt::transparent);
            QPainter q(&morceau);
            q.drawImage(QPointF(-z.x() - tr.decalage.x() * f, -z.y() - tr.decalage.y() * f), s);   // destination x ← source x + décalage
            q.setCompositionMode(QPainter::CompositionMode_DestinationIn);
            q.drawImage(0, 0, masque);
        } else {
            morceau.fill(tr.couleur);
            QPainter q(&morceau);
            q.setCompositionMode(QPainter::CompositionMode_DestinationIn);
            q.drawImage(0, 0, masque);
        }
        p.drawImage(z.topLeft(), morceau);
    }
}

QRectF Rendu::contenu(const Projet &p, const Calque &k, double t)
{
    switch (k.genre) {
    case Genre::Couleur:
    case Genre::Dessin:
        return QRectF(0, 0, k.largeur, k.hauteur);
    case Genre::Image: {
        if (!k.place_image.isEmpty())
            return QRectF(QPointF(0, 0), k.place_image);
        const QImage s = source(k.fichier);
        return QRectF(0, 0, s.width(), s.height());
    }
    case Genre::Video:
    case Genre::Modele:
        return QRectF(0, 0, k.largeur, k.hauteur);
    case Genre::Composition:
        if (const Composition *c = p.composition(k.fichier))
            return QRectF(0, 0, c->largeur, c->hauteur);
        return {};
    case Genre::Texte:
        return cheminTexte(k, t).boundingRect();
    case Genre::Forme: {
        const double e = (k.contourner ? k.epaisseur.a1(t) / 2 : 0) + (k.contour_ext ? k.epaisseur_ext.a1(t) : 0);
        return cheminForme(k, t).boundingRect().adjusted(-e, -e, e, e);
    }
    default:
        return {};
    }
}

// Pendant le calcul du flou de mouvement : l'instant de l'image filmée. La vidéo garde cette image-là (seul le calque bouge) :
// un peu avant, elle n'a peut-être pas commencé (image presque noire) ou montre déjà l'image précédente (dédoublée).
static thread_local const double *imageFilmee = nullptr;
struct ImageFilmee {
    const double *avant = imageFilmee;
    explicit ImageFilmee(const double *t) { imageFilmee = t; }
    ~ImageFilmee() { imageFilmee = avant; }
};

void Rendu::dessinerTexteAnime(QPainter &pt, const Calque &k, double t)
{
    pt.setRenderHint(QPainter::Antialiasing);
    const double ep = k.contourner ? k.epaisseur.a1(t) : 0;
    const QPen stylo(k.couleur_contour, ep, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    auto dessiner = [&](QPainter &q, const MorceauTexte &m) {
        const double o = q.opacity();
        if (ep > 0 && m.opacite_contour > 0.002) {
            q.setOpacity(o * m.opacite_contour);
            q.strokePath(m.chemin, stylo);
        }
        if (m.opacite_remplir > 0.002) {
            q.setOpacity(o * m.opacite_remplir);
            q.fillPath(m.chemin, m.couleur);
        }
        q.setOpacity(o);
    };
    const QTransform tr = pt.transform();
    const double ech = std::sqrt(std::abs(tr.determinant()));       // pixels de l'image par pixel du calque
    const QRect cadre(0, 0, pt.device()->width(), pt.device()->height());
    const double base = pt.opacity();
    for (const MorceauTexte &m : morceauxTexte(k, t)) {
        if (m.opacite <= 0.002)
            continue;
        pt.setOpacity(base * m.opacite);
        const double rf = m.flou * ech;
        if (rf < 0.3) {
            dessiner(pt, m);
            continue;
        }
        // lettre floue : dessinée à part, floutée, puis posée
        const QRect r = tr.map(m.chemin).boundingRect().adjusted(-rf * 2 - ep * ech, -rf * 2 - ep * ech,
                                                                 rf * 2 + ep * ech, rf * 2 + ep * ech).toAlignedRect() & cadre;
        if (r.isEmpty())
            continue;
        QImage img = vide(r.size());
        {
            QPainter q(&img);
            q.setRenderHint(QPainter::Antialiasing);
            q.setTransform(tr * QTransform::fromTranslate(-r.x(), -r.y()));
            dessiner(q, m);
        }
        flouter(img, rf, rf);
        pt.save();
        pt.resetTransform();
        pt.drawImage(r.topLeft(), img);
        pt.restore();
    }
    pt.setOpacity(base);
}

void Rendu::dessinerContenu(QPainter &pt, const Projet &p, const Calque &k, double t, double echelle, int profondeur)
{
    if (!k.epingles.isEmpty()) {
        // marionnette : le contenu dessiné à part, puis déformé par les épingles
        QRectF r = contenu(p, k, t);
        if (!r.isEmpty()) {
            r.adjust(-2, -2, 2, 2);
            const double f = std::clamp(std::sqrt(std::abs(pt.transform().determinant())), 0.05, 4.0);
            QImage src(std::max(1, int(std::ceil(r.width() * f))), std::max(1, int(std::ceil(r.height() * f))),
                       QImage::Format_ARGB32_Premultiplied);
            src.fill(Qt::transparent);
            {
                QPainter q(&src);
                q.setRenderHint(QPainter::Antialiasing);
                q.setRenderHint(QPainter::SmoothPixmapTransform);
                q.scale(double(src.width()) / r.width(), double(src.height()) / r.height());
                q.translate(-r.topLeft());
                Calque sans = k;
                sans.epingles.clear();
                dessinerContenu(q, p, sans, t, echelle, profondeur);
            }
            QVector<QPointF> repos, vers;
            for (const Epingle &e : k.epingles) {
                const auto v = e.position.a(t);
                repos << e.repos;
                vers << QPointF(v.value(0), v.value(1));
            }
            QRectF rs;
            const QImage img = deformerImage(src, r, double(src.width()) / r.width(), repos, vers, &rs);
            pt.drawImage(rs, img);
            return;
        }
    }
    switch (k.genre) {
    case Genre::Couleur:
        pt.fillRect(QRectF(0, 0, k.largeur, k.hauteur), k.couleur);
        break;
    case Genre::Dessin:
        if (const int i = k.dessinA(t); i >= 0 && !k.dessins[i].traits.isEmpty()) {
            // dessiné à part (la gomme n'efface que le dessin), à la finesse de l'image de sortie
            const QTransform m = pt.transform();
            const double f = std::clamp(std::sqrt(std::abs(m.determinant())), 0.05, 4.0);
            QImage img(std::max(1, int(std::ceil(k.largeur * f))), std::max(1, int(std::ceil(k.hauteur * f))),
                       QImage::Format_ARGB32_Premultiplied);
            img.fill(Qt::transparent);
            const QImage vide = img;
            QImage *cible = &img;
            // tampon : recopie le dessin tel qu'il est avant le trait
            peindreTraits(img, f, k.dessins[i].traits, [cible, &vide](double) { return cible->isNull() ? vide : cible->copy(); });
            pt.drawImage(QRectF(0, 0, k.largeur, k.hauteur), img);
        }
        break;
    case Genre::Image:
        if (!k.place_image.isEmpty()) {     // image mise à la place d'une autre : ramenée dans sa place, au milieu
            const QImage s = source(k.fichier);
            const QSizeF d = QSizeF(s.size()).scaled(k.place_image, Qt::KeepAspectRatio);
            if (!s.isNull()) {
                pt.setRenderHint(QPainter::SmoothPixmapTransform);
                pt.drawImage(QRectF(QPointF((k.place_image.width() - d.width()) / 2, (k.place_image.height() - d.height()) / 2), d), s);
            }
        } else if (const int i = k.dessinA(t); i >= 0 && !k.dessins[i].traits.isEmpty()) {   // peinture sur l'image
            const QImage s = source(k.fichier);
            QImage img = s;
            peindreTraits(img, 1, k.dessins[i].traits, [&s](double) { return s; });
            pt.drawImage(0, 0, img);
        } else {
            pt.drawImage(0, 0, source(k.fichier));
        }
        break;
    case Genre::Video:
        {
            const double ts = k.tempsSource(imageFilmee ? *imageFilmee : t);
            QImage f = video ? video(k.fichier, ts) : m_videos.image(k.fichier, ts);
            if (!f.isNull() && !k.retouche_ia.isEmpty())
                appliquerRetoucheIA(f, k.retouche_ia, ts);  // élément enlevé par l'IA
            if (const int di = k.dessinA(t); !f.isNull() && di >= 0 && !k.dessins[di].traits.isEmpty()) {
                // peinture sur la vidéo (pinceau, gomme, tampon pris dans une autre image du fichier)
                const double fx = double(f.width()) / std::max(1, k.largeur);
                peindreTraits(f, fx, k.dessins[di].traits, [&, origine = f](double dt) {
                    if (std::abs(dt) < 1e-6)
                        return origine;
                    const double ts2 = k.tempsSource(t + dt);   // l'image montrée dt secondes plus tard (vitesse, sens)
                    QImage o = video ? video(k.fichier, ts2) : m_videos.image(k.fichier, ts2);
                    if (!o.isNull() && !k.retouche_ia.isEmpty())
                        appliquerRetoucheIA(o, k.retouche_ia, ts2);
                    return o;
                });
            }
            if (!f.isNull() && !k.masque_ia.isEmpty())
                appliquerDetourageIA(f, k, t, ts);        // rotoscopie par l'IA : le reste devient transparent
            if (!f.isNull())
                pt.drawImage(QRectF(0, 0, k.largeur, k.hauteur), f);
        }
        break;
    case Genre::Composition:
        if (const Composition *c = p.composition(k.fichier); c && profondeur < 16) {
            QImage img;
            double ts = k.tempsSource(t);
            if (ts < 0 && imageFilmee && k.tempsSource(*imageFilmee) >= 0)   // flou de mouvement au tout début
                ts = 0;
            const ImageFilmee dedans(nullptr);
            if (!k.tempsModifie())             // début et fin protégés : seul le milieu s'étire
                ts = c->tempsAjuste(ts, k.sortie - k.debut);
            if (k.reglages.isEmpty() || c->publiees.isEmpty()) {
                img = image(p, *c, ts, echelle);
            } else {
                const Composition cr = avecReglages(*c, k.reglages);
                img = image(p, cr, ts, echelle);
            }
            pt.drawImage(QRectF(0, 0, c->largeur, c->hauteur), img);
        }
        break;
    case Genre::Texte: {
        if (texteAnime(k) || texteSurTrace(k)) {
            dessinerTexteAnime(pt, k, t);
            break;
        }
        const QPainterPath c = cheminTexte(k, t);
        pt.setRenderHint(QPainter::Antialiasing);
        if (k.contourner && k.epaisseur.a1(t) > 0)
            pt.strokePath(c, QPen(k.couleur_contour, k.epaisseur.a1(t), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        pt.fillPath(c, k.couleur);
        break;
    }
    case Genre::Forme: {
        const QPainterPath c = cheminForme(k, t);
        pt.setRenderHint(QPainter::Antialiasing);
        const double d = k.debut_trace.a1(t) / 100, f = k.fin_trace.a1(t) / 100, o = k.decalage_trace.a1(t) / 100;
        const QRectF boite = c.boundingRect();
        const double ang = k.angle_degrade.a1(t);
        const QBrush remp = k.degrade_remplir ? pinceauDegrade(k.degrade_remplir, k.couleur, k.couleur2, ang, boite)
                                              : QBrush(k.couleur);
        const QBrush trait = k.degrade_contour ? pinceauDegrade(k.degrade_contour, k.couleur_contour, k.couleur_contour2, ang, boite)
                                               : QBrush(k.couleur_contour);
        const bool entier = d <= 0 && f >= 1;
        const QPainterPath partie = entier ? c : partieDecalee(c, d, f, o);
        const double ep = k.contourner ? k.epaisseur.a1(t) : 0;
        if (k.contour_ext && k.epaisseur_ext.a1(t) > 0)   // deuxième contour : sous le premier, plus large
            pt.strokePath(k.contourner ? partie : c, QPen(k.couleur_ext, ep + 2 * k.epaisseur_ext.a1(t), Qt::SolidLine,
                                                          Qt::RoundCap, Qt::RoundJoin));
        if (k.remplir && entier)
            pt.fillPath(c, remp);
        if (ep > 0)
        {
            QPen plume(trait, ep, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            if (const double lt = k.tirets.a1(t); lt > 0) {
                double tir = lt, vide_ = std::max(0.5, k.tirets_ecart.a1(t));
                if (k.forme != GenreForme::Trace) {        // forme fermée : un nombre entier de tirets, sans raccord visible
                    const double tour = c.length(), nb = std::max(1.0, std::round(tour / (tir + vide_)));
                    const double juste = tour > 0 ? tour / nb / (tir + vide_) : 1;
                    tir *= juste;
                    vide_ *= juste;
                }
                if (k.tirets_ronds) {                      // les bouts ronds dépassent d'une demi-épaisseur de chaque côté
                    vide_ = tir + vide_;
                    tir = std::max(0.01, tir - ep);
                    vide_ = std::max(0.01, vide_ - tir);
                }
                plume.setDashPattern({tir / ep, vide_ / ep});       // (en épaisseurs de trait)
                plume.setDashOffset(-k.tirets_decalage.a1(t) / ep);
                plume.setCapStyle(k.tirets_ronds ? Qt::RoundCap : Qt::FlatCap);
                plume.setJoinStyle(k.tirets_ronds ? Qt::RoundJoin : Qt::BevelJoin);
            }
            pt.strokePath(partie, plume);
        }
        else if (k.remplir && !entier)            // sans contour : le remplissage se révèle le long du tracé
            pt.fillPath(partie, remp);
        break;
    }
    default:
        break;
    }
}

// Copies en cascade : l'opacité animée du calque se rejoue pour chaque copie, avec son retard, comme le reste de l'animation
static bool opaciteParCopie(const Calque &k, double t)
{
    return k.copies.actif && std::abs(k.copies.delai.a1(t)) > 1e-9;
}

void Rendu::dessinerCopies(QPainter &pt, const Projet &p, const Composition &c, const Calque &k, double t, double echelle,
                           int profondeur)
{
    const Duplicateur &d = k.copies;
    const int n = std::min(d.total(), 2000);
    const auto esp = d.espacement.a(t);
    const double rayon = d.rayon.a1(t), angle0 = d.angle.a1(t), rot = d.rotation.a1(t), ech = d.echelle.a1(t),
                 opa = d.opacite.a1(t), delai = d.delai.a1(t);
    const int col = std::max(1, d.colonnes), lig = std::max(1, d.lignes);
    for (int j = 0; j < n; ++j) {
        const int i = d.premiere_dessus ? n - 1 - j : j;    // la première copie dessinée en dernier (dessus)
        const double ti = t - i * delai;
        if (!k.actifA(ti) && i > 0)
            continue;                                       // cascade : la copie n'est pas encore arrivée
        const double op = std::clamp(1.0 + i * opa / 100.0, 0.0, 1.0) *
                          (std::abs(delai) > 1e-9 ? std::clamp(k.opacite.a1(ti) / 100, 0.0, 1.0) : 1.0);
        const double s = 1.0 + i * ech / 100.0;
        if (op <= 0 || s <= 0)
            continue;
        QPointF decalage;
        double r = i * rot;
        switch (d.disposition) {
        case DispositionCopies::Ligne:
            decalage = QPointF(esp.value(0), esp.value(1)) * i;
            break;
        case DispositionCopies::Grille:
            decalage = QPointF((i % col - (col - 1) / 2.0) * esp.value(0), (i / col - (lig - 1) / 2.0) * esp.value(1));
            break;
        case DispositionCopies::Cercle: {
            const double a = angle0 + 360.0 * i / n;
            decalage = QPointF(std::cos(a * M_PI / 180), std::sin(a * M_PI / 180)) * rayon;
            if (d.orienter)
                r += a + 90;
            break;
        }
        }
        const auto an = k.ancrage.a(ti);
        QTransform q;
        q.translate(an.value(0) + decalage.x(), an.value(1) + decalage.y());
        q.rotate(r);
        q.scale(s, s);
        q.translate(-an.value(0), -an.value(1));
        pt.save();
        pt.setOpacity(op);
        pt.setTransform(q * matrice(c, k, ti) * QTransform::fromScale(echelle, echelle));
        dessinerContenu(pt, p, k, ti, echelle, profondeur);
        pt.restore();
    }
}

// Calque dont on connaît d'avance la place dans l'image : à plat, sans masque ni déformation, au plus un contour
static bool zoneConnue(const Calque &k)
{
    if (k.genre != Genre::Texte && k.genre != Genre::Forme && k.genre != Genre::Image && k.genre != Genre::Couleur)
        return false;
    if (k.trois_d || k.copies.actif || !k.masques.isEmpty() || !k.dessins.isEmpty() || !k.epingles.isEmpty())
        return false;
    if (k.genre == Genre::Texte && (texteAnime(k) || texteSurTrace(k)))
        return false;
    for (const Effet &e : k.effets)
        if (e.actif && e.type != QLatin1String("contour"))
            return false;
    return true;
}

// Partie de l'image (pixels) qui contient tout ce que dessine un calque « zoneConnue », avec de la marge
QRectF Rendu::zoneCalque(const Projet &p, const Composition &c, const Calque &k, double t, double echelle)
{
    const QRectF r = contenu(p, k, t);
    if (r.isEmpty())
        return {};
    const double trait = 2 + (k.contourner ? k.epaisseur.a1(t) : 0) + (k.contour_ext ? 2 * k.epaisseur_ext.a1(t) : 0);
    double autour = 6;
    for (const Effet &e : k.effets)
        if (const Propriete *q = e.actif ? e.param(QStringLiteral("taille")) : nullptr)
            autour += q->a1(t) * echelle + 4;
    return (matrice(c, k, t) * QTransform::fromScale(echelle, echelle))
        .mapRect(r.adjusted(-trait, -trait, trait, trait)).adjusted(-autour, -autour, autour, autour);
}

// Les masques d'un calque réunis (blanc : gardé), en coordonnées du calque ; image nulle : aucun masque qui découpe
static QImage masquesReunis(const Calque &k, double t, const QSize &taille, const QTransform &m, double echelle)
{
    QImage masque = vide(taille);
    bool premier = true;
    for (int imq = 0; imq < k.masques.size(); ++imq) {
        const Masque &mq = k.masques[imq];
        if (texteSurTrace(k) && imq == k.trace_texte - 1)
            continue;                            // tracé du texte : ne découpe pas le calque
        const QPainterPath ch = mq.cheminA(t);
        if (ch.isEmpty())
            continue;
        QImage un = vide(taille);
        {
            QPainter q(&un);
            q.setRenderHint(QPainter::Antialiasing);
            q.setTransform(m);
            const double ex = mq.expansion.a1(t);
            QColor blanc(255, 255, 255, std::clamp(int(mq.opacite.a1(t) * 2.55), 0, 255));
            q.fillPath(ch, blanc);
            if (ex > 0)
                q.strokePath(ch, QPen(blanc, ex * 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            else if (ex < 0) {
                q.setCompositionMode(QPainter::CompositionMode_DestinationOut);
                q.strokePath(ch, QPen(Qt::white, -ex * 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            }
        }
        const double doux = mq.contour.a1(t) * echelle;
        if (doux > 0)
            flouter(un, doux, doux);
        if (mq.inverse) {
            QImage inv = vide(taille);
            inv.fill(Qt::white);
            QPainter q(&inv);
            q.setCompositionMode(QPainter::CompositionMode_DestinationOut);
            q.drawImage(0, 0, un);
            q.end();
            un = inv;
        }
        QPainter q(&masque);
        if (premier || mq.mode == Masque::Mode::Ajouter)
            q.setCompositionMode(QPainter::CompositionMode_SourceOver);
        else if (mq.mode == Masque::Mode::Soustraire)
            q.setCompositionMode(QPainter::CompositionMode_DestinationOut);
        else
            q.setCompositionMode(QPainter::CompositionMode_DestinationIn);
        q.drawImage(0, 0, un);
        premier = false;
    }
    return premier ? QImage() : masque;
}

QImage Rendu::calque(const Projet &p, const Composition &c, const Calque &k, double t, double echelle, int profondeur, const QRect *zone)
{
    const QSize taille = zone ? zone->size()
                              : QSize(std::max(1, int(std::ceil(c.largeur * echelle))), std::max(1, int(std::ceil(c.hauteur * echelle))));
    QImage img = vide(taille);
    QTransform m = matrice(c, k, t) * QTransform::fromScale(echelle, echelle);
    if (zone)
        m *= QTransform::fromTranslate(-zone->x(), -zone->y());
    {
        QPainter pt(&img);
        pt.setRenderHint(QPainter::SmoothPixmapTransform);
        pt.setRenderHint(QPainter::Antialiasing);
        if (k.copies.actif)
            dessinerCopies(pt, p, c, k, t, echelle, profondeur);
        else {
            pt.setTransform(m);
            if (const QPolygonF devant = partieDevantCamera(c, k, t); !devant.isEmpty()) {
                QPainterPath ch;
                ch.addPolygon(devant);
                pt.setClipPath(ch);                // calque 3D qui passe derrière la caméra : seule la partie devant
            }
            dessinerContenu(pt, p, k, t, echelle, profondeur);
        }
    }
    if (!k.masques.isEmpty())
        if (const QImage masque = masquesReunis(k, t, taille, m, echelle); !masque.isNull())
            multiplierAlpha(img, masque, false, false);
    for (int ie = 0; ie < k.effets.size(); ++ie) {
        const Effet &e = k.effets[ie];
        if (e.type == QLatin1String("deplacement")) {
            // carte de déplacement : un autre calque de la composition (numéro dans la liste, 1 en haut)
            if (!e.actif || profondeur > 8)
                continue;
            auto v = [&](const char *id, double d) { const Propriete *q = e.param(QString::fromLatin1(id)); return q ? q->a1(t) : d; };
            const int n = int(v("calque", 1) + 0.5) - 1;
            if (n < 0 || n >= c.calques.size())
                continue;
            const Calque &kc = c.calques[n];
            const QImage carte = kc.id == k.id ? img.copy() : calque(p, c, kc, t, echelle, profondeur + 1);
            deplacerPar(img, carte, v("force_h", 30) * echelle, v("force_v", 30) * echelle, int(v("canal_h", 0) + 0.5),
                        int(v("canal_v", 0) + 0.5));
            continue;
        }
        if (e.type == QLatin1String("echo")) {
            if (!e.actif || profondeur > 8)
                continue;
            // écho : le calque (avec les effets placés avant l'écho) aux instants précédents, de plus en plus pâle,
            // dessous ; l'image actuelle par-dessus
            const Propriete *pn = e.param(QStringLiteral("nombre")), *pd = e.param(QStringLiteral("delai")),
                            *pa = e.param(QStringLiteral("attenuation"));
            const int n = std::clamp(int((pn ? pn->a1(t) : 6) + 0.5), 1, 50);
            const double delai = pd ? pd->a1(t) : 0.04, att = std::clamp((pa ? pa->a1(t) : 70) / 100, 0.0, 1.0);
            Calque kk = k;
            kk.effets = k.effets.mid(0, ie);
            QImage res = vide(img.size());
            QPainter q(&res);
            for (int i = n; i >= 1; --i) {
                const double ti = t - i * delai, op = std::pow(att, i);
                if (op < 0.004 || !kk.actifA(ti))
                    continue;
                q.setOpacity(op);
                q.drawImage(0, 0, calque(p, c, kk, ti, echelle, profondeur + 1));
            }
            q.setOpacity(1);
            q.drawImage(0, 0, img);
            q.end();
            img = res;
            continue;
        }
        appliquerEffet(img, e, t, echelle, c.ips);
    }
    return img;
}

// Composition dont des valeurs viennent d'expressions : calculée à d'autres instants pour le flou de mouvement
struct Instants {
    const Composition *origine = nullptr, *rendue = nullptr;
    const Projet *projet = nullptr;
    Instants *avant = nullptr;
    std::map<double, Composition> faites;
    const Composition &a(double t)
    {
        auto it = faites.find(t);
        if (it == faites.end())
            it = faites.emplace(t, avecExpressions(*projet, *origine, t)).first;
        return it->second;
    }
};
static thread_local Instants *instants = nullptr;

// La composition en cours de rendu à un autre instant (elle-même si elle n'a pas d'expressions)
static const Composition &compositionA(const Composition &c, double t)
{
    return instants && instants->rendue == &c ? instants->a(t) : c;
}

// Toutes les valeurs d'un calque qui comptent pour son image
static QVector<const Propriete *> valeursDe(const Calque &k)
{
    QVector<const Propriete *> l = k.proprietes();
    for (const Masque &m : k.masques)
        l << &m.chemin << &m.contour << &m.opacite << &m.expansion;
    for (const Effet &e : k.effets)
        for (const Propriete &q : e.params)
            l << &q;
    return l;
}

// Flou de mouvement : combien d'instants superposer. 8 suffisent à un mouvement lent ; plus vite, les bords et les détails
// fins se verraient en double (stries) : un instant tous les 4 pixels parcourus, 48 au plus
static int instantsFlou(const Composition &c, const Calque &k, const Calque &avant, const Composition &cAvant, double t, double duree,
                        double echelle)
{
    bool ok = false;
    const QTransform m = Rendu::matrice(c, k, t).inverted(&ok) * Rendu::matrice(cAvant, avant, t - duree);
    if (!ok)
        return 8;
    double loin = 0;
    for (const double x : {0.0, 0.5, 1.0})       // déplacement de ce qu'on voit, en neuf points de l'image
        for (const double y : {0.0, 0.5, 1.0}) {
            const QPointF a(x * c.largeur, y * c.hauteur), d = m.map(a) - a;
            const double l = std::hypot(d.x(), d.y()) * echelle;
            if (std::isfinite(l))
                loin = std::max(loin, l);
        }
    return std::clamp(int(std::ceil(loin / 4)), 8, 48);
}

// Le calque donne-t-il la même image entre ces deux instants ? (le flou de mouvement est alors inutile) Dans le doute : non.
static bool immobile(const Composition &c, const Calque &k, double t0, double t1)
{
    const Composition &c1 = compositionA(c, t1);
    if (k.genre != Genre::Texte && k.genre != Genre::Forme && k.genre != Genre::Couleur && k.genre != Genre::Image &&
        k.genre != Genre::Lumiere)
        return false;
    if (k.copies.actif || !k.animations_texte.isEmpty() || !k.dessins.isEmpty() || !k.epingles.isEmpty() || !k.masque_ia.isEmpty())
        return false;
    for (const Effet &e : k.effets) // les autres peuvent changer avec le temps
        if (e.actif && e.type != QLatin1String("contour"))
            return false;
    auto fixe = [&](const Calque &x) {
        if (x.orienter_trajet)                 // tourné selon son mouvement juste avant et juste après
            return false;
        if (&c1 != &c) {                       // valeurs calculées par des expressions
            const int i = c.indice(x.id);
            if (i < 0 || i >= c1.calques.size())
                return false;
            const QVector<const Propriete *> l0 = valeursDe(x), l1 = valeursDe(c1.calques[i]);
            if (l0.size() != l1.size())
                return false;
            for (int j = 0; j < l0.size(); ++j)
                if (l0[j]->a(t0) != l1[j]->a(t1))
                    return false;
        }
        for (const Propriete *q : valeursDe(x))
            if (q->animee() || !q->modulateurs.isEmpty())
                for (const double f : {0.25, 0.5, 0.75, 1.0})
                    if (q->a(t0 + (t1 - t0) * f) != q->a(t0))
                        return false;
        return true;
    };
    if (!fixe(k))
        return false;
    QString parent = k.parent;
    for (int n = 0; !parent.isEmpty() && n < 64; ++n) {
        const Calque *x = c.calque(parent);
        if (!x)
            break;
        if (!fixe(*x))
            return false;
        parent = x->parent;
    }
    if (k.trois_d)
        for (const Calque &x : c.calques)
            if (x.genre == Genre::Camera && (!x.parent.isEmpty() || !fixe(x)))
                return false;
    return true;
}

bool Rendu::memeImage(const Projet &p, const Composition &c, double t0, double t1)
{
    if (aDesExpressions(c)) {
        const Composition ici = avecExpressions(p, c, t0);
        Instants n;
        n.origine = &c;
        n.projet = &p;
        n.rendue = &ici;
        n.avant = instants;
        instants = &n;
        struct Remettre {
            ~Remettre() { instants = instants->avant; }
        } remettre;
        return memeImage(p, ici, t0, t1);
    }
    const Composition &c1 = compositionA(c, t1);
    if (c1.calques.size() != c.calques.size())
        return false;
    for (int i = 0; i < c.calques.size(); ++i) {
        const Calque &k = c.calques[i];
        if (k.actifA(t0) != k.actifA(t1))
            return false;
        if (!k.visible || !k.actifA(t0) || k.genre == Genre::Son || k.genre == Genre::Nul || k.genre == Genre::Camera)
            continue;                        // objet nul, caméra : regardés avec les calques qui les suivent
        const bool cache = i + 1 < c.calques.size() && c.calques[i + 1].cache != Cache::Aucun;
        if (!cache && k.genre != Genre::Lumiere && k.opacite.a1(t0) <= 0 && c1.calques[i].opacite.a1(t1) <= 0)
            continue;                        // invisible aux deux instants
        if (!immobile(c, k, t0, t1))
            return false;
        if (k.flou_mouvement && (!immobile(c, k, t0, t0 - 0.5 / c.ips) || !immobile(c, k, t0, t1 - 0.5 / c.ips)))
            return false;
    }
    return true;
}

QImage Rendu::image(const Projet &p, const Composition &c, double t, double echelle)
{
    if (aDesExpressions(c)) {                // expressions : calculées sur une copie, puis rendu sans elles
        const Composition ici = avecExpressions(p, c, t);
        Instants n;
        n.origine = &c;
        n.projet = &p;
        n.rendue = &ici;
        n.avant = instants;
        instants = &n;                       // le flou de mouvement les recalcule aux instants d'avant
        struct Remettre {
            ~Remettre() { instants = instants->avant; }
        } remettre;
        return image(p, ici, t, echelle);
    }
    const QSize taille(std::max(1, int(std::ceil(c.largeur * echelle))), std::max(1, int(std::ceil(c.hauteur * echelle))));
    // profondeur des couleurs de cette composition (une composition imbriquée a la sienne)
    const QImage::Format formatAvant = formatTravail;
    formatTravail = formatProfondeur(c.profondeur);
    struct Remettre {
        QImage::Format f;
        ~Remettre() { formatTravail = f; }
    } remettre{formatAvant};
    QImage res(taille, formatTravail);
    res.fill(c.fond);
    static thread_local int profondeur = 0;
    if (profondeur > 16)
        return res;
    ++profondeur;
    const bool solo = std::any_of(c.calques.begin(), c.calques.end(), [](const Calque &k) { return k.solo; });
    // les calques servant de cache au calque du dessous ne sont pas dessinés eux-mêmes
    QVector<bool> estCache(c.calques.size(), false);
    for (int i = 1; i < c.calques.size(); ++i)
        if (c.calques[i].cache != Cache::Aucun)
            estCache[i - 1] = true;
    // ordre : du bas vers le haut ; des calques 3D qui se suivent sont dessinés du plus loin au plus proche
    QVector<int> ordre;
    for (int i = c.calques.size() - 1; i >= 0;) {
        if (!c.calques[i].trois_d) {
            ordre << i--;
            continue;
        }
        QVector<QPair<double, int>> groupe;
        while (i >= 0 && c.calques[i].trois_d) {
            const Calque &kg = c.calques[i];
            double loin = profondeur3D(c, kg, t);
            if (kg.fichier == QLatin1String("forme3d:sol")) {   // un sol vu d'en haut est sous tout le reste
                double z = 1;
                const QVector3D oeil = monde3D(c, kg, t).inverted().map(vueCamera(c, t, &z).inverted().map(QVector3D(0, 0, 0)));
                if (oeil.y() < kg.hauteur / 2.0)
                    loin = 1e18;
            }
            groupe << qMakePair(loin, i);
            --i;
        }
        std::stable_sort(groupe.begin(), groupe.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
        for (const auto &g : groupe)
            ordre << g.second;
    }
    const Calque *camera = cameraActive(c, t);
    const Scene3D scene = scene3D(p, c, t);
    if (c.env3d_fond && !c.env3d.isEmpty())
        if (const auto env = chargerEnvironnement(c.env3d); env && env->ok()) {
            double zoom = 1;
            const QMatrix4x4 vue = vueCamera(c, t, &zoom);
            QPainter q(&res);
            q.drawImage(0, 0, dessinerFond(*env, vue, zoom, c.largeur, c.hauteur, taille, c.env3d_rotation, c.env3d_intensite / 100));
        }
    ProfondeurObjets profondeurs;             // des objets 3D qui se suivent peuvent se croiser
    int rangObjets = -1;
    for (const int i : ordre) {
        const Calque &k = c.calques[i];
        if (estCache[i] || !k.visible || (solo && !k.solo) || !k.actifA(t) || k.genre == Genre::Son ||
            k.genre == Genre::Nul || k.genre == Genre::Camera || k.genre == Genre::Lumiere)
            continue;
        const double op = opaciteParCopie(k, t) ? 1.0 : std::clamp(k.opacite.a1(t) / 100, 0.0, 1.0);
        if (op <= 0)
            continue;
        if (k.genre == Genre::Ajustement) {        // calque d'effets : ses effets s'appliquent à tout ce qui est dessous
            QImage dessous = res;
            for (const Effet &e : k.effets)
                appliquerEffet(dessous, e, t, echelle, c.ips);   // (en 8 bits : la profondeur se perd sous ce calque)
            if (!k.masques.isEmpty()) {            // un masque : les effets n'agissent que dedans
                QImage masque = masquesReunis(k, t, res.size(), matrice(c, k, t) * QTransform::fromScale(echelle, echelle), echelle);
                if (!masque.isNull()) {
                    if (op < 1) {
                        QPainter q(&masque);
                        q.setCompositionMode(QPainter::CompositionMode_DestinationIn);
                        q.fillRect(masque.rect(), QColor(255, 255, 255, int(op * 255 + 0.5)));
                    }
                    {
                        QPainter q(&dessous);
                        q.setCompositionMode(QPainter::CompositionMode_DestinationIn);
                        q.drawImage(0, 0, masque);
                    }
                    QPainter q(&res);
                    q.setCompositionMode(QPainter::CompositionMode_DestinationOut);
                    q.drawImage(0, 0, masque);
                    q.setCompositionMode(QPainter::CompositionMode_Plus);
                    q.drawImage(0, 0, dessous);
                    continue;
                }
            }
            // remplacé, pas posé par-dessus : ce que l'effet rend transparent (écran bombé, éclats…) ne laisse pas voir l'original
            QPainter q(&res);
            if (op >= 1) {
                q.setCompositionMode(QPainter::CompositionMode_Source);
            } else {
                q.setCompositionMode(QPainter::CompositionMode_DestinationIn);
                q.fillRect(res.rect(), QColor(255, 255, 255, 255 - int(op * 255 + 0.5)));
                q.setCompositionMode(QPainter::CompositionMode_Plus);
                q.setOpacity(op);
            }
            q.drawImage(0, 0, dessous);
            continue;
        }
        QImage img;
        const bool flou = k.flou_mouvement && !immobile(c, k, t, t - 0.5 / c.ips);
        int n = 1;
        if (flou) {
            const Composition &ca = compositionA(c, t - 0.5 / c.ips);
            n = instantsFlou(c, k, ca.calques[i], ca, t, 0.5 / c.ips, echelle);
        }
        // un petit calque n'occupe qu'une partie de l'image : le reste n'est ni calculé ni posé
        QRect partie;
        const QRect *zone = nullptr;
        if (zoneConnue(k) && (k.cache == Cache::Aucun || i == 0 || zoneConnue(c.calques[i - 1]))) {
            QRectF z;
            for (int s = 0; s < n; ++s) {
                const double ts = t - 0.5 / c.ips * s / n;
                const Composition &cs = s ? compositionA(c, ts) : c;
                z |= zoneCalque(p, cs, cs.calques[i], ts, echelle);
            }
            partie = z.intersected(QRectF(QPointF(0, 0), QSizeF(taille))).toAlignedRect().intersected(QRect(QPoint(0, 0), taille));
            if (partie.isEmpty())
                continue;                    // rien à voir dans l'image
            zone = &partie;
        }
        if (flou) { // flou de mouvement : n instants sur une demi-image
            // vraie moyenne (les bords à demi transparents gardent leur épaisseur) : en 16 bits pour une image de 8 bits
            const ImageFilmee filmee(&t);
            std::vector<quint16> total;
            QImage somme;
            for (int s = 0; s < n; ++s) {
                const double ts = t - 0.5 / c.ips * s / n;
                const Composition &cs = s ? compositionA(c, ts) : c;
                const QImage un = calque(p, cs, cs.calques[i], ts, echelle, profondeur, zone);
                if (un.format() == QImage::Format_ARGB32_Premultiplied) {
                    const size_t l = size_t(un.width()) * 4;
                    total.resize(l * size_t(un.height()));
                    for (int y = 0; y < un.height(); ++y) {
                        const uchar *src = un.constScanLine(y);
                        quint16 *dst = total.data() + size_t(y) * l;
                        for (size_t x = 0; x < l; ++x)
                            dst[x] = quint16(dst[x] + src[x]);
                    }
                    if (s == n - 1) {
                        somme = QImage(un.size(), un.format());
                        for (int y = 0; y < un.height(); ++y) {
                            uchar *dst = somme.scanLine(y);
                            const quint16 *src = total.data() + size_t(y) * l;
                            for (size_t x = 0; x < l; ++x)
                                dst[x] = uchar((src[x] + n / 2) / n);
                        }
                    }
                } else { // couleurs sur 16 ou 32 bits
                    if (somme.isNull())
                        somme = vide(un.size());
                    QPainter q(&somme);
                    q.setCompositionMode(QPainter::CompositionMode_Plus);
                    q.setOpacity(1.0 / n);
                    q.drawImage(0, 0, un);
                }
            }
            img = somme;
        } else {
            img = calque(p, c, k, t, echelle, profondeur, zone);
        }
        if (k.genre == Genre::Modele)            // objet 3D : dessiné par la caméra, éclairé par la scène
        {
            // un calque plat entre deux objets les sépare : ils sont alors dessinés l'un après l'autre
            const auto voisin = [&](int j) { return j >= 0 && j < ordre.size() && c.calques[ordre[j]].genre == Genre::Modele; };
            const int rang = int(ordre.indexOf(i));
            const bool suite = voisin(rang - 1), avant = voisin(rang + 1);
            if (!suite || rangObjets < 0)
                profondeurs = {};
            rangObjets = rang;
            if ((suite || avant) && profondeurs.w == 0) {
                profondeurs.w = img.width() * 2;
                profondeurs.h = img.height() * 2;
            }
            ajouterModele(img, c, k, t, echelle, scene, profondeurs.w ? &profondeurs : nullptr,
                          op >= 1 && k.fusion == Fusion::Normal && k.effets.isEmpty() && k.cache == Cache::Aucun);
        }
        else if (k.trois_d && k.recoit_lumiere && scene.active())    // lumières 3D : éclairage, reflets, ombres portées
            eclairer(img, scene, monde3D(c, k, t), matrice(c, k, t) * QTransform::fromScale(echelle, echelle), k.id,
                     k.recoit_ombres, std::clamp(k.brillance.a1(t), 0.0, 400.0) / 100);
        if (k.trois_d && k.genre != Genre::Modele && !k.copies.actif && k.relief.a1(t) > 0.01)   // relief en volume : côtés et dos
            ajouterVolume(img, p, c, k, t, echelle, scene, profondeur);
        if (k.trois_d && camera && camera->profondeur_champ) {   // profondeur de champ : flou selon la distance
            const double net = std::max(1.0, camera->mise_au_point.a1(t));
            const double rf = camera->ouverture.a1(t) * std::abs(profondeur3D(c, k, t) - net) / net * echelle;
            if (rf > 0.3)
                flouter(img, rf, rf);
        }
        if (k.cache != Cache::Aucun && i > 0) {
            const QImage m = calque(p, c, c.calques[i - 1], t, echelle, profondeur, zone);
            const bool lum = k.cache == Cache::Luminance || k.cache == Cache::LuminanceInverse;
            const bool inv = k.cache == Cache::AlphaInverse || k.cache == Cache::LuminanceInverse;
            multiplierAlpha(img, m, lum, inv);
        }
        QPainter q(&res);
        q.setCompositionMode(modeQt(k.fusion));
        q.setOpacity(op);
        q.drawImage(partie.isEmpty() ? QPoint(0, 0) : partie.topLeft(), img);
    }
    --profondeur;
    // taille réduite qui ne tombe pas juste (787,5 lignes) : la dernière ligne ou colonne, couverte en partie, laissait voir
    // le fond (trait sombre au bord) ; elle reprend sa voisine
    if (taille.height() > 1 && taille.height() - c.hauteur * echelle > 1e-6)
        std::memcpy(res.scanLine(taille.height() - 1), res.constScanLine(taille.height() - 2), size_t(res.bytesPerLine()));
    if (taille.width() > 1 && taille.width() - c.largeur * echelle > 1e-6) {
        const size_t o = size_t(res.depth() / 8);
        for (int y = 0; y < taille.height(); ++y) {
            uchar *fin = res.scanLine(y) + o * size_t(taille.width() - 1);
            std::memcpy(fin, fin - o, o);
        }
    }
    return res;
}

} // namespace motion

namespace motion {

void Rendu::ajouterModele(QImage &img, const Composition &c, const Calque &k, double t, double echelle,
                          const Scene3D &scene, ProfondeurObjets *profondeurs, bool cacheLesSuivants)
{
    const auto m = modeleDe(k, t);
    if (!m || !m->ok())
        return;
    const QVector3D d = m->max - m->min;
    VueModele v;
    v.placement = placementModele(c, k, t, *m);
    v.profondeur = profondeurs;
    v.ecrireProfondeur = cacheLesSuivants;
    if (k.recoit_lumiere) {
        v.environnement = scene.environnement.get();
        v.envRotation = scene.env_rotation;
        v.envForce = scene.env_force;
    }
    v.matiere = k.matiere3d;
    v.metal = std::clamp(k.metal.a1(t) / 100, 0.0, 1.0);
    v.rugosite = std::clamp(k.rugosite.a1(t) / 100, 0.0, 1.0);
    v.camera = vueCamera(c, t, &v.zoom);
    v.largeur = c.largeur;
    v.hauteur = c.hauteur;
    v.echelle = echelle;
    v.scene = k.recoit_lumiere ? &scene : nullptr;
    v.id = k.id;
    if (estForme3D(k.fichier))
        v.teinte = QVector3D(k.couleur.redF(), k.couleur.greenF(), k.couleur.blueF());
    v.recoitOmbres = k.recoit_ombres;
    v.brillance = std::clamp(k.brillance.a1(t), 0.0, 400.0) / 100;
    if (!m->taches.empty()) {
        ReglagesPoints &g = v.points;
        g.revele = k.points_revele.a1(t) / 100;
        g.doux = k.points_doux.a1(t) / 100;
        g.sens = k.points_sens;
        g.visibles = k.points_visibles.a1(t) / 100;
        g.taille = k.points_taille.a1(t) / 100;
        g.dispersion = k.points_dispersion.a1(t) / 100 * std::max({double(d.x()), double(d.y()), double(d.z())});
        g.finesse = k.points_finesse.a1(t) / 100;
        g.phase = (t - k.entree) * k.points_vitesse / 100;
        g.teinte = k.points_teinte.a1(t) / 100;
        g.couleur = k.points_couleur;
        g.proche = k.points_proche.a1(t);
        g.allege = allege && echelle < 0.75;
    }
    dessinerModele(img, *m, v);
}

void Rendu::ajouterVolume(QImage &img, const Projet &p, const Composition &c, const Calque &k, double t, double echelle,
                          const Scene3D &scene, int profondeur)
{
    QRectF rect = contenu(p, k, t);
    if (rect.isEmpty())
        return;
    const double marge = 4 + (k.contourner ? k.epaisseur.a1(t) : 0) + (k.contour_ext ? k.epaisseur_ext.a1(t) : 0);
    rect.adjust(-marge, -marge, marge, marge);
    Relief r;
    r.profondeur = k.relief.a1(t);
    r.couleur = k.couleur_relief;
    r.monde = monde3D(c, k, t);
    r.vue = vueCamera(c, t, &r.zoom) * r.monde;
    r.largeur = c.largeur;
    r.hauteur = c.hauteur;
    r.echelle = echelle;
    r.scene = k.recoit_lumiere ? &scene : nullptr;
    r.id = k.id;
    r.recoitOmbres = k.recoit_ombres;
    r.brillance = std::clamp(k.brillance.a1(t), 0.0, 400.0) / 100;
    // finesse du contour : à peu près celle de l'image (pixels de l'image par unité du calque)
    double f = 1;
    {
        const auto an = k.ancrage.a(t);
        const QVector3D a = r.vue.map(QVector3D(float(an.value(0)), float(an.value(1)), 0.f));
        const QVector3D b = r.vue.map(QVector3D(float(an.value(0)) + 1.f, float(an.value(1)), 0.f));
        if (a.z() > 1 && b.z() > 1)
            f = std::hypot(b.x() / b.z() - a.x() / a.z(), b.y() / b.z() - a.y() / a.z()) * r.zoom * echelle;
    }
    f = std::clamp(f * 1.25, 0.15, 3.0);
    f = std::min(f, 2400.0 / std::max(rect.width(), rect.height()));
    r.rect = rect;
    r.contenu = vide(QSize(std::max(1, int(std::ceil(rect.width() * f))), std::max(1, int(std::ceil(rect.height() * f)))))
                    .convertToFormat(QImage::Format_ARGB32_Premultiplied);
    r.contenu.fill(Qt::transparent);
    {
        QPainter q(&r.contenu);
        q.setRenderHint(QPainter::Antialiasing);
        q.setRenderHint(QPainter::SmoothPixmapTransform);
        q.scale(r.contenu.width() / rect.width(), r.contenu.height() / rect.height());
        q.translate(-rect.x(), -rect.y());
        dessinerContenu(q, p, k, t, f, profondeur);
    }
    ajouterRelief(img, r);
}

} // namespace motion
