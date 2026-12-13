#include "relief.h"

#include <QHash>
#include <QLinearGradient>
#include <QPainter>
#include <QTransform>

#include <algorithm>
#include <cmath>

namespace motion {

namespace {

struct Noeud {
    QPointF p;
    qint64 voisins[2] = {-1, -1};
};

void relier(QHash<qint64, Noeud> &n, qint64 a, const QPointF &pa, qint64 b, const QPointF &pb)
{
    auto ajouter = [&](qint64 k, const QPointF &p, qint64 v) {
        Noeud &x = n[k];
        x.p = p;
        if (x.voisins[0] < 0)
            x.voisins[0] = v;
        else
            x.voisins[1] = v;
    };
    ajouter(a, pa, b);
    ajouter(b, pb, a);
}

double distanceSegment(const QPointF &p, const QPointF &a, const QPointF &b)
{
    const QPointF d = b - a;
    const double l2 = d.x() * d.x() + d.y() * d.y();
    if (l2 < 1e-12)
        return std::hypot(p.x() - a.x(), p.y() - a.y());
    const double u = std::clamp(((p.x() - a.x()) * d.x() + (p.y() - a.y()) * d.y()) / l2, 0.0, 1.0);
    return std::hypot(p.x() - a.x() - u * d.x(), p.y() - a.y() - u * d.y());
}

// Douglas-Peucker sur les points [i0, i1] (garde i0 et i1)
void simplifier(const QPolygonF &c, int i0, int i1, double tol, QVector<bool> &garde)
{
    if (i1 <= i0 + 1)
        return;
    double dmax = -1;
    int im = -1;
    for (int i = i0 + 1; i < i1; ++i)
        if (const double d = distanceSegment(c[i], c[i0], c[i1]); d > dmax) {
            dmax = d;
            im = i;
        }
    if (dmax > tol) {
        garde[im] = true;
        simplifier(c, i0, im, tol, garde);
        simplifier(c, im, i1, tol, garde);
    }
}

double aireSignee(const QPolygonF &c)
{
    double a = 0;
    for (int i = 0; i < c.size(); ++i) {
        const QPointF &p = c[i], &q = c[(i + 1) % c.size()];
        a += p.x() * q.y() - q.x() * p.y();
    }
    return a / 2;
}

// alpha (0..1) au point, interpolé
double alphaEn(const QImage &img, double x, double y)
{
    x -= 0.5;
    y -= 0.5;
    const int x0 = int(std::floor(x)), y0 = int(std::floor(y));
    const double fx = x - x0, fy = y - y0;
    auto a = [&](int i, int j) {
        if (i < 0 || j < 0 || i >= img.width() || j >= img.height())
            return 0.0;
        return qAlpha(reinterpret_cast<const QRgb *>(img.constScanLine(j))[i]) / 255.0;
    };
    return (a(x0, y0) * (1 - fx) + a(x0 + 1, y0) * fx) * (1 - fy) + (a(x0, y0 + 1) * (1 - fx) + a(x0 + 1, y0 + 1) * fx) * fy;
}

QColor couleurEn(const QImage &img, double x, double y)
{
    const int i = std::clamp(int(x), 0, img.width() - 1), j = std::clamp(int(y), 0, img.height() - 1);
    const QRgb c = reinterpret_cast<const QRgb *>(img.constScanLine(j))[i];
    const int a = qAlpha(c);
    if (a < 24)
        return {};
    return QColor(std::min(255, qRed(c) * 255 / a), std::min(255, qGreen(c) * 255 / a), std::min(255, qBlue(c) * 255 / a));
}

QColor fois(const QColor &c, const QVector3D &d, const QVector3D &r = {})
{
    auto v = [](double x) { return std::clamp(int(x * 255 + 0.5), 0, 255); };
    return QColor(v(c.redF() * d.x() + r.x()), v(c.greenF() * d.y() + r.y()), v(c.blueF() * d.z() + r.z()));
}

} // namespace

QVector<QPolygonF> contoursAlpha(const QImage &source, double tolerance)
{
    const QImage img = source.format() == QImage::Format_ARGB32_Premultiplied || source.format() == QImage::Format_ARGB32
                           ? source
                           : source.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const int w = img.width(), h = img.height();
    const double seuil = 127.5;
    auto v = [&](int x, int y) -> double {
        if (x < 0 || y < 0 || x >= w || y >= h)
            return 0;
        return qAlpha(reinterpret_cast<const QRgb *>(img.constScanLine(y))[x]);
    };
    const qint64 L = w + 2;
    // points sur les arêtes de la grille des centres de pixels (bord compris : un pixel vide tout autour)
    auto cleH = [&](int x, int y) { return ((qint64(y) + 1) * L + (x + 1)) * 2; };          // (x,y)-(x+1,y)
    auto cleV = [&](int x, int y) { return ((qint64(y) + 1) * L + (x + 1)) * 2 + 1; };      // (x,y)-(x,y+1)
    auto ptH = [&](int x, int y) {
        const double a = v(x, y), b = v(x + 1, y);
        const double u = std::abs(b - a) < 1e-9 ? 0.5 : std::clamp((seuil - a) / (b - a), 0.0, 1.0);
        return QPointF(x + 0.5 + u, y + 0.5);
    };
    auto ptV = [&](int x, int y) {
        const double a = v(x, y), b = v(x, y + 1);
        const double u = std::abs(b - a) < 1e-9 ? 0.5 : std::clamp((seuil - a) / (b - a), 0.0, 1.0);
        return QPointF(x + 0.5, y + 0.5 + u);
    };
    QHash<qint64, Noeud> noeuds;
    for (int y = -1; y < h; ++y)
        for (int x = -1; x < w; ++x) {
            const double tl = v(x, y), tr = v(x + 1, y), br = v(x + 1, y + 1), bl = v(x, y + 1);
            const int cas = (tl >= seuil ? 8 : 0) | (tr >= seuil ? 4 : 0) | (br >= seuil ? 2 : 0) | (bl >= seuil ? 1 : 0);
            if (cas == 0 || cas == 15)
                continue;
            const qint64 T = cleH(x, y), B = cleH(x, y + 1), G = cleV(x, y), D = cleV(x + 1, y);
            auto P = [&](qint64 k) {
                if (k == T) return ptH(x, y);
                if (k == B) return ptH(x, y + 1);
                if (k == G) return ptV(x, y);
                return ptV(x + 1, y);
            };
            auto seg = [&](qint64 a, qint64 b) { relier(noeuds, a, P(a), b, P(b)); };
            const bool centre = (tl + tr + br + bl) / 4 >= seuil;
            switch (cas) {
            case 1: case 14: seg(G, B); break;
            case 2: case 13: seg(B, D); break;
            case 3: case 12: seg(G, D); break;
            case 4: case 11: seg(T, D); break;
            case 6: case 9: seg(T, B); break;
            case 7: case 8: seg(T, G); break;
            case 5:          // haut droit et bas gauche
                if (centre) { seg(T, G); seg(B, D); } else { seg(T, D); seg(G, B); }
                break;
            case 10:         // haut gauche et bas droit
                if (centre) { seg(T, D); seg(G, B); } else { seg(T, G); seg(B, D); }
                break;
            default: break;
            }
        }
    QVector<QPolygonF> res;
    QSet<qint64> vus;
    // toujours dans le même ordre (celui d'un QHash change à chaque lancement) : la même image à chaque calcul
    QVector<qint64> cles(noeuds.keyBegin(), noeuds.keyEnd());
    std::sort(cles.begin(), cles.end());
    for (const qint64 cle : std::as_const(cles)) {
        if (vus.contains(cle))
            continue;
        QPolygonF c;
        qint64 avant = -1, k = cle;
        while (k >= 0 && !vus.contains(k)) {
            vus.insert(k);
            const Noeud &n = noeuds[k];
            c << n.p;
            const qint64 suivant = n.voisins[0] != avant ? n.voisins[0] : n.voisins[1];
            avant = k;
            k = suivant;
        }
        if (c.size() < 3)
            continue;
        // simplification (contour fermé : coupé au point 0 et au point le plus loin de lui)
        int loin = 0;
        double dl = -1;
        for (int i = 1; i < c.size(); ++i)
            if (const double d = std::hypot(c[i].x() - c[0].x(), c[i].y() - c[0].y()); d > dl) {
                dl = d;
                loin = i;
            }
        QPolygonF ferme = c;
        ferme << c[0];
        QVector<bool> garde(ferme.size(), false);
        garde[0] = garde[loin] = garde[ferme.size() - 1] = true;
        simplifier(ferme, 0, loin, tolerance, garde);
        simplifier(ferme, loin, ferme.size() - 1, tolerance, garde);
        QPolygonF s;
        for (int i = 0; i < ferme.size() - 1; ++i)
            if (garde[i])
                s << ferme[i];
        if (s.size() < 3 || std::abs(aireSignee(s)) < 2)
            continue;
        // orientation : l'intérieur du côté (-dy, dx) de chaque arête (vote sur quelques arêtes)
        int pour = 0, contre = 0;
        const int pas = std::max(1, int(s.size()) / 9);
        for (int i = 0; i < s.size(); i += pas) {
            const QPointF a = s[i], b = s[(i + 1) % s.size()];
            const double dx = b.x() - a.x(), dy = b.y() - a.y(), l = std::hypot(dx, dy);
            if (l < 1e-6)
                continue;
            const QPointF m = (a + b) / 2;
            const double g = alphaEn(img, m.x() - dy / l * 0.8, m.y() + dx / l * 0.8);
            const double d = alphaEn(img, m.x() + dy / l * 0.8, m.y() - dx / l * 0.8);
            (g > d ? pour : contre)++;
        }
        if (contre > pour)
            std::reverse(s.begin(), s.end());
        res << s;
    }
    return res;
}

void ajouterRelief(QImage &face, const Relief &r)
{
    if (r.profondeur <= 0 || r.contenu.isNull() || r.rect.isEmpty() || face.isNull())
        return;
    const QImage src = r.contenu.format() == QImage::Format_ARGB32_Premultiplied
                           ? r.contenu
                           : r.contenu.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const double fx = src.width() / r.rect.width(), fy = src.height() / r.rect.height();   // pixels par unité
    auto versCalque = [&](const QPointF &q) { return QPointF(r.rect.x() + q.x() / fx, r.rect.y() + q.y() / fy); };
    const QVector<QPolygonF> contours = contoursAlpha(src, 0.4);
    if (contours.isEmpty())
        return;
    auto projeter = [&](const QVector3D &l, QPointF *e) {
        const QVector3D c = r.vue.map(l);
        if (c.z() < 2)
            return false;
        *e = QPointF((r.largeur / 2 + r.zoom * c.x() / c.z()) * r.echelle, (r.hauteur / 2 + r.zoom * c.y() / c.z()) * r.echelle);
        return true;
    };
    const QVector3D tx = r.vue.mapVector(QVector3D(1, 0, 0)), ty = r.vue.mapVector(QVector3D(0, 1, 0)),
                    tz = r.vue.mapVector(QVector3D(0, 0, 1));
    const QVector3D wx = r.monde.mapVector(QVector3D(1, 0, 0)), wy = r.monde.mapVector(QVector3D(0, 1, 0)),
                    wz = r.monde.mapVector(QVector3D(0, 0, 1));
    QVector3D nAvant = QVector3D::crossProduct(tx, ty);
    if (QVector3D::dotProduct(nAvant, tz) > 0)
        nAvant = -nAvant;
    const QPointF ce = r.rect.center();
    const bool avantVisible = QVector3D::dotProduct(nAvant, r.vue.map(QVector3D(float(ce.x()), float(ce.y()), 0))) < 0;
    const bool lumieres = r.scene && r.scene->active();
    const QVector3D studio = QVector3D(-0.35f, -0.75f, -0.55f).normalized();   // vers la lumière (repère de la caméra)
    const QColor gris(150, 150, 150);
    const float D = float(r.profondeur);

    struct Cote {
        QPolygonF poly;
        QPointF a, b;            // milieu de l'arête avant, de l'arête arrière (écran)
        QColor ca, cb;
        double z;
    };
    QVector<Cote> cotes;
    for (const QPolygonF &c : contours)
        for (int i = 0; i < c.size(); ++i) {
            const QPointF p1 = c[i], p2 = c[(i + 1) % c.size()];
            const QPointF l1 = versCalque(p1), l2 = versCalque(p2);
            const double dxl = l2.x() - l1.x(), dyl = l2.y() - l1.y();
            if (std::hypot(dxl, dyl) < 1e-9)
                continue;
            // vers l'extérieur : (dy, -dx) (l'intérieur est de l'autre côté)
            QVector3D n = QVector3D::crossProduct(tx * float(dxl) + ty * float(dyl), tz);
            if (QVector3D::dotProduct(n, tx * float(dyl) - ty * float(dxl)) < 0)
                n = -n;
            n.normalize();
            const QPointF lm = (l1 + l2) / 2;
            const QVector3D m3(float(lm.x()), float(lm.y()), D / 2);
            const QVector3D mc = r.vue.map(m3);
            if (QVector3D::dotProduct(n, mc) >= 0)
                continue;                                   // côté tourné vers l'arrière
            Cote k;
            QPointF e[4];
            if (!projeter(QVector3D(float(l1.x()), float(l1.y()), 0), &e[0]) || !projeter(QVector3D(float(l2.x()), float(l2.y()), 0), &e[1]) ||
                !projeter(QVector3D(float(l2.x()), float(l2.y()), D), &e[2]) || !projeter(QVector3D(float(l1.x()), float(l1.y()), D), &e[3]))
                continue;
            k.poly << e[0] << e[1] << e[2] << e[3];
            k.a = (e[0] + e[1]) / 2;
            k.b = (e[2] + e[3]) / 2;
            k.z = mc.z();
            // couleur : choisie, ou celle du calque juste à l'intérieur du bord
            QColor base = r.couleur;
            if (!base.isValid()) {
                const QPointF m = (p1 + p2) / 2;
                const double dx = p2.x() - p1.x(), dy = p2.y() - p1.y(), l = std::hypot(dx, dy);
                for (const double ent : {1.5, 3.0, 6.0}) {
                    base = couleurEn(src, m.x() - dy / l * ent, m.y() + dx / l * ent);
                    if (base.isValid())
                        break;
                }
                if (!base.isValid())
                    base = gris;
            }
            if (lumieres) {
                QVector3D nw = QVector3D::crossProduct(wx * float(dxl) + wy * float(dyl), wz);
                if (QVector3D::dotProduct(nw, wx * float(dyl) - wy * float(dxl)) < 0)
                    nw = -nw;
                nw.normalize();
                const QVector3D pw = r.monde.map(m3);
                const QVector3D vue = (r.scene->camera - pw).normalized();
                QVector3D d, rf;
                lumiereEn(*r.scene, pw, nw, vue, r.id, r.recoitOmbres, r.brillance, &d, &rf);
                k.ca = fois(base, d, rf);
                k.cb = fois(base, d * 0.6f, rf * 0.4f);
            } else {
                const float s = 0.30f + 0.70f * std::max(0.f, QVector3D::dotProduct(n, studio));
                k.ca = fois(base, QVector3D(s, s, s));
                k.cb = fois(base, QVector3D(s, s, s) * 0.55f);
            }
            cotes << k;
        }
    std::sort(cotes.begin(), cotes.end(), [](const Cote &a, const Cote &b) { return a.z > b.z; });

    // dos : le calque posé au fond, assombri
    QImage dos;
    QTransform versDos;
    {
        const QRectF &q = r.rect;
        QPolygonF de, vers;
        bool ok = true;
        for (const QPointF &p : {q.topLeft(), q.topRight(), q.bottomRight(), q.bottomLeft()}) {
            QPointF e;
            ok &= projeter(QVector3D(float(p.x()), float(p.y()), D), &e);
            vers << e;
        }
        de << QPointF(0, 0) << QPointF(src.width(), 0) << QPointF(src.width(), src.height()) << QPointF(0, src.height());
        if (ok && QTransform::quadToQuad(de, vers, versDos)) {
            dos = src.copy();
            QPainter q2(&dos);
            q2.setCompositionMode(QPainter::CompositionMode_SourceAtop);
            q2.fillRect(dos.rect(), QColor(0, 0, 0, avantVisible ? 150 : 70));
        }
    }

    QImage res(face.size(), face.format());
    res.fill(Qt::transparent);
    QPainter q(&res);
    q.setRenderHint(QPainter::Antialiasing);
    q.setRenderHint(QPainter::SmoothPixmapTransform);
    auto dessinerDos = [&]() {
        if (dos.isNull())
            return;
        q.save();
        q.setTransform(versDos);
        q.drawImage(0, 0, dos);
        q.restore();
    };
    if (avantVisible)
        dessinerDos();
    else
        q.drawImage(0, 0, face);
    for (const Cote &k : cotes) {
        QBrush b(k.ca);
        if (std::hypot(k.a.x() - k.b.x(), k.a.y() - k.b.y()) > 0.5) {
            QLinearGradient g(k.a, k.b);
            g.setColorAt(0, k.ca);
            g.setColorAt(1, k.cb);
            b = QBrush(g);
        }
        q.setPen(QPen(b, 0.9));                  // trait fin : pas de fente entre deux côtés voisins
        q.setBrush(b);
        q.drawPolygon(k.poly);
    }
    if (avantVisible)
        q.drawImage(0, 0, face);
    else
        dessinerDos();
    q.end();
    face = res;
}

} // namespace motion
