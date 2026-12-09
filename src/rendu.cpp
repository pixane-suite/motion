#include "rendu.h"

#include "effets.h"

#include <QFont>
#include <QFontMetricsF>
#include <QImageReader>
#include <QPainter>
#include <QtMath>

#include <algorithm>
#include <cmath>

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

QImage vide(const QSize &s)
{
    QImage i(s, QImage::Format_ARGB32_Premultiplied);
    i.fill(Qt::transparent);
    return i;
}

// multiplie l'alpha de img par le masque (0..255 dans l'alpha de m)
void multiplierAlpha(QImage &img, const QImage &m, bool luminance, bool inverse)
{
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
        for (int i = 0; i < k.trace.size(); ++i)
            i ? c.lineTo(k.trace[i]) : c.moveTo(k.trace[i]);
        break;
    }
    return c;
}

QPainterPath cheminTexte(const Calque &k, double t)
{
    QFont f(k.police);
    f.setPixelSize(std::max(1, int(k.taille_texte.a1(t) + 0.5)));
    f.setBold(k.gras);
    f.setItalic(k.italique);
    f.setLetterSpacing(QFont::AbsoluteSpacing, k.interlettre.a1(t));
    const QFontMetricsF fm(f);
    const QStringList lignes = k.texte.split('\n');
    QPainterPath c;
    const double haut = fm.lineSpacing() * lignes.size();
    double y = -haut / 2 + fm.ascent();
    for (const QString &l : lignes) {
        const double w = fm.horizontalAdvance(l);
        const double x = k.alignement == 0 ? 0 : k.alignement == 1 ? -w / 2 : -w;
        c.addText(x, y, f, l);
        y += fm.lineSpacing();
    }
    return c;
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
        i ? r.lineTo(p) : r.moveTo(p);
    }
    return r;
}

QTransform Rendu::matrice(const Composition &c, const Calque &k, double t)
{
    QTransform m;
    const auto a = k.ancrage.a(t), p = k.position.a(t), s = k.echelle.a(t);
    m.translate(p.value(0), p.value(1));
    m.rotate(k.rotation.a1(t));
    m.scale(s.value(0) / 100, s.value(1) / 100);
    m.translate(-a.value(0), -a.value(1));
    if (!k.parent.isEmpty()) {
        int garde = 0;
        if (const Calque *pa = c.calque(k.parent); pa && pa != &k && ++garde < 64)
            return m * matrice(c, *pa, t);
    }
    return m;
}

QImage Rendu::source(const QString &fichier)
{
    QMutexLocker v(&m_verrou);
    auto i = m_images.constFind(fichier);
    if (i != m_images.constEnd())
        return i.value();
    QImageReader r(fichier);
    r.setAutoTransform(true);
    QImage img = r.read().convertToFormat(QImage::Format_ARGB32_Premultiplied);
    m_images.insert(fichier, img);
    return img;
}

QRectF Rendu::contenu(const Projet &p, const Calque &k, double t)
{
    switch (k.genre) {
    case Genre::Couleur:
        return QRectF(0, 0, k.largeur, k.hauteur);
    case Genre::Image: {
        const QImage s = source(k.fichier);
        return QRectF(0, 0, s.width(), s.height());
    }
    case Genre::Video:
        return QRectF(0, 0, k.largeur, k.hauteur);
    case Genre::Composition:
        if (const Composition *c = p.composition(k.fichier))
            return QRectF(0, 0, c->largeur, c->hauteur);
        return {};
    case Genre::Texte:
        return cheminTexte(k, t).boundingRect();
    case Genre::Forme: {
        const double e = k.contourner ? k.epaisseur.a1(t) / 2 : 0;
        return cheminForme(k, t).boundingRect().adjusted(-e, -e, e, e);
    }
    default:
        return {};
    }
}

void Rendu::dessinerContenu(QPainter &pt, const Projet &p, const Calque &k, double t, double echelle, int profondeur)
{
    switch (k.genre) {
    case Genre::Couleur:
        pt.fillRect(QRectF(0, 0, k.largeur, k.hauteur), k.couleur);
        break;
    case Genre::Image:
        pt.drawImage(0, 0, source(k.fichier));
        break;
    case Genre::Video:
        {
            const QImage f = video ? video(k.fichier, k.tempsSource(t)) : m_videos.image(k.fichier, k.tempsSource(t));
            if (!f.isNull())
                pt.drawImage(QRectF(0, 0, k.largeur, k.hauteur), f);
        }
        break;
    case Genre::Composition:
        if (const Composition *c = p.composition(k.fichier); c && profondeur < 16) {
            QImage img;
            img = image(p, *c, k.tempsSource(t), echelle);
            pt.drawImage(QRectF(0, 0, c->largeur, c->hauteur), img);
        }
        break;
    case Genre::Texte: {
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
        const double d = k.debut_trace.a1(t) / 100, f = k.fin_trace.a1(t) / 100;
        if (k.remplir && d <= 0 && f >= 1)
            pt.fillPath(c, k.couleur);
        if (k.contourner && k.epaisseur.a1(t) > 0)
            pt.strokePath(partieChemin(c, d, f),
                          QPen(k.couleur_contour, k.epaisseur.a1(t), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        else if (k.remplir && (d > 0 || f < 1))   // sans contour : le remplissage se révèle le long du tracé
            pt.fillPath(partieChemin(c, d, f), k.couleur);
        break;
    }
    default:
        break;
    }
}

QImage Rendu::calque(const Projet &p, const Composition &c, const Calque &k, double t, double echelle, int profondeur)
{
    const QSize taille(std::max(1, int(std::ceil(c.largeur * echelle))), std::max(1, int(std::ceil(c.hauteur * echelle))));
    QImage img = vide(taille);
    const QTransform m = matrice(c, k, t) * QTransform::fromScale(echelle, echelle);
    {
        QPainter pt(&img);
        pt.setRenderHint(QPainter::SmoothPixmapTransform);
        pt.setRenderHint(QPainter::Antialiasing);
        pt.setTransform(m);
        dessinerContenu(pt, p, k, t, echelle, profondeur);
    }
    // masques (en coordonnées du calque)
    if (!k.masques.isEmpty()) {
        QImage masque = vide(taille);
        bool premier = true;
        for (const Masque &mq : k.masques) {
            if (mq.points.size() < 3)
                continue;
            QPainterPath ch;
            ch.addPolygon(QPolygonF(mq.points));
            ch.closeSubpath();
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
        if (!premier)
            multiplierAlpha(img, masque, false, false);
    }
    for (const Effet &e : k.effets)
        appliquerEffet(img, e, t, echelle);
    return img;
}

QImage Rendu::image(const Projet &p, const Composition &c, double t, double echelle)
{
    const QSize taille(std::max(1, int(std::ceil(c.largeur * echelle))), std::max(1, int(std::ceil(c.hauteur * echelle))));
    QImage res(taille, QImage::Format_ARGB32_Premultiplied);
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
    for (int i = c.calques.size() - 1; i >= 0; --i) {
        const Calque &k = c.calques[i];
        if (estCache[i] || !k.visible || (solo && !k.solo) || !k.actifA(t) || k.genre == Genre::Son ||
            k.genre == Genre::Nul)
            continue;
        const double op = std::clamp(k.opacite.a1(t) / 100, 0.0, 1.0);
        if (op <= 0)
            continue;
        if (k.genre == Genre::Ajustement) {        // calque d'effets : ses effets s'appliquent à tout ce qui est dessous
            QImage dessous = res;
            for (const Effet &e : k.effets)
                appliquerEffet(dessous, e, t, echelle);
            QPainter q(&res);
            q.setOpacity(op);
            q.drawImage(0, 0, dessous);
            continue;
        }
        QImage img;
        if (k.flou_mouvement) {                    // flou de mouvement : 8 instants sur une demi-image
            const int n = 8;
            QImage somme = vide(taille);
            QPainter q(&somme);
            for (int s = 0; s < n; ++s) {
                q.setOpacity(1.0 / (s + 1));
                q.drawImage(0, 0, calque(p, c, k, t - 0.5 / c.ips * s / n, echelle, profondeur));
            }
            q.end();
            img = somme;
        } else {
            img = calque(p, c, k, t, echelle, profondeur);
        }
        if (k.cache != Cache::Aucun && i > 0) {
            const QImage m = calque(p, c, c.calques[i - 1], t, echelle, profondeur);
            const bool lum = k.cache == Cache::Luminance || k.cache == Cache::LuminanceInverse;
            const bool inv = k.cache == Cache::AlphaInverse || k.cache == Cache::LuminanceInverse;
            multiplierAlpha(img, m, lum, inv);
        }
        QPainter q(&res);
        q.setCompositionMode(modeQt(k.fusion));
        q.setOpacity(op);
        q.drawImage(0, 0, img);
    }
    --profondeur;
    return res;
}

} // namespace motion
