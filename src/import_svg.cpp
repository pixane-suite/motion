// Import d'un dessin SVG. Voir import_svg.h.
#include "import_svg.h"
#include "trace.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QPainterPath>
#include <QRegularExpression>
#include <QSet>
#include <QTransform>
#include <QXmlStreamReader>

#include <cmath>

namespace motion {

namespace {

QString tr(const char *s) { return QCoreApplication::translate("motion", s); }

struct Degrade {
    bool radial = false;
    QColor c1, c2;
    double x1 = 0, y1 = 0, x2 = 1, y2 = 0;
    QString href;
};

struct StyleSvg {
    QString fill = QStringLiteral("#000000"), stroke = QStringLiteral("none");
    double fillOpacity = 1, strokeOpacity = 1, opacity = 1, strokeWidth = 1;
    QString fontFamily = QStringLiteral("Segoe UI");
    double fontSize = 16;
    bool gras = false, italique = false;
    QString ancre = QStringLiteral("start");
    bool visible = true;
};

// --------------------------------------------------------------- nombres et transformations
QVector<double> lireNombres(const QString &s)
{
    static const QRegularExpression re(QStringLiteral("[-+]?(?:\\d+\\.?\\d*|\\.\\d+)(?:[eE][-+]?\\d+)?"));
    QVector<double> r;
    for (auto it = re.globalMatch(s); it.hasNext();)
        r << it.next().captured().toDouble();
    return r;
}

double longueur(const QString &s, double ref = 0)
{
    const QString t = s.trimmed();
    const QVector<double> n = lireNombres(t);
    if (n.isEmpty())
        return 0;
    double v = n[0];
    if (t.endsWith(QLatin1Char('%')))
        v = v / 100 * ref;
    else if (t.endsWith(QLatin1String("mm")))
        v *= 96 / 25.4;
    else if (t.endsWith(QLatin1String("cm")))
        v *= 96 / 2.54;
    else if (t.endsWith(QLatin1String("in")))
        v *= 96;
    else if (t.endsWith(QLatin1String("pt")))
        v *= 96.0 / 72;
    return v;
}

QTransform lireTransformation(const QString &s)
{
    QTransform t;
    static const QRegularExpression re(QStringLiteral("(matrix|translate|scale|rotate|skewX|skewY)\\s*\\(([^)]*)\\)"));
    for (auto it = re.globalMatch(s); it.hasNext();) {
        const auto m = it.next();
        const QString f = m.captured(1);
        const QVector<double> v = lireNombres(m.captured(2));
        QTransform u;
        if (f == QLatin1String("matrix") && v.size() >= 6)
            u = QTransform(v[0], v[1], v[2], v[3], v[4], v[5]);
        else if (f == QLatin1String("translate") && !v.isEmpty())
            u.translate(v[0], v.value(1));
        else if (f == QLatin1String("scale") && !v.isEmpty())
            u.scale(v[0], v.size() > 1 ? v[1] : v[0]);
        else if (f == QLatin1String("rotate") && !v.isEmpty()) {
            if (v.size() >= 3)
                u.translate(v[1], v[2]).rotate(v[0]).translate(-v[1], -v[2]);
            else
                u.rotate(v[0]);
        } else if (f == QLatin1String("skewX") && !v.isEmpty())
            u.shear(std::tan(v[0] * M_PI / 180), 0);
        else if (f == QLatin1String("skewY") && !v.isEmpty())
            u.shear(0, std::tan(v[0] * M_PI / 180));
        t = u * t;   // la transformation écrite la première s'applique en dernier
    }
    return t;
}

QColor lireCouleur(const QString &s, double *alpha = nullptr)
{
    const QString t = s.trimmed();
    if (t.startsWith(QLatin1String("rgb"))) {
        const QVector<double> v = lireNombres(t);
        const bool pct = t.contains(QLatin1Char('%'));
        auto c8 = [&](double x) { return std::clamp(int(std::lround(pct ? x * 2.55 : x)), 0, 255); };
        if (alpha && v.size() >= 4)
            *alpha = v[3];
        return QColor(c8(v.value(0)), c8(v.value(1)), c8(v.value(2)));
    }
    QColor c(t);
    if (c.isValid() && alpha && c.alphaF() < 1)
        *alpha = c.alphaF();
    return c.isValid() ? QColor(c.red(), c.green(), c.blue()) : QColor();
}

// --------------------------------------------------------------- données « d » d'un chemin
void arcSvg(QPainterPath &p, QPointF a, double rx, double ry, double phi, bool grand, bool sens, QPointF b)
{
    if (rx == 0 || ry == 0) {
        p.lineTo(b);
        return;
    }
    rx = std::abs(rx);
    ry = std::abs(ry);
    const double cp = std::cos(phi * M_PI / 180), sp = std::sin(phi * M_PI / 180);
    const double dx = (a.x() - b.x()) / 2, dy = (a.y() - b.y()) / 2;
    const double x1 = cp * dx + sp * dy, y1 = -sp * dx + cp * dy;
    const double l = x1 * x1 / (rx * rx) + y1 * y1 / (ry * ry);
    if (l > 1) {
        rx *= std::sqrt(l);
        ry *= std::sqrt(l);
    }
    double num = rx * rx * ry * ry - rx * rx * y1 * y1 - ry * ry * x1 * x1;
    const double den = rx * rx * y1 * y1 + ry * ry * x1 * x1;
    double co = den > 0 ? std::sqrt(std::max(0.0, num / den)) : 0;
    if (grand == sens)
        co = -co;
    const double cxp = co * rx * y1 / ry, cyp = -co * ry * x1 / rx;
    const double cx = cp * cxp - sp * cyp + (a.x() + b.x()) / 2, cy = sp * cxp + cp * cyp + (a.y() + b.y()) / 2;
    auto angle = [](double ux, double uy, double vx, double vy) {
        return std::atan2(ux * vy - uy * vx, ux * vx + uy * vy);
    };
    const double t1 = angle(1, 0, (x1 - cxp) / rx, (y1 - cyp) / ry);
    double dt = angle((x1 - cxp) / rx, (y1 - cyp) / ry, (-x1 - cxp) / rx, (-y1 - cyp) / ry);
    if (!sens && dt > 0)
        dt -= 2 * M_PI;
    else if (sens && dt < 0)
        dt += 2 * M_PI;
    const int n = std::max(1, int(std::ceil(std::abs(dt) / (M_PI / 2) - 1e-9)));
    const double h = dt / n, k = 4.0 / 3 * std::tan(h / 4);
    auto pt = [&](double t) { return QPointF(cx + rx * std::cos(t) * cp - ry * std::sin(t) * sp, cy + rx * std::cos(t) * sp + ry * std::sin(t) * cp); };
    auto der = [&](double t) { return QPointF(-rx * std::sin(t) * cp - ry * std::cos(t) * sp, -rx * std::sin(t) * sp + ry * std::cos(t) * cp); };
    for (int i = 0; i < n; ++i) {
        const double u0 = t1 + i * h, u1 = u0 + h;
        p.cubicTo(pt(u0) + k * der(u0), pt(u1) - k * der(u1), i == n - 1 ? b : pt(u1));
    }
}

QPainterPath lireChemin(const QString &d)
{
    QPainterPath p;
    QVector<QChar> cmds;
    QVector<QVector<double>> args;
    // découpe : lettres de commande et nombres ; les drapeaux des arcs (4e et 5e nombres) font un seul chiffre
    for (int i = 0; i < d.size();) {
        const QChar ch = d[i];
        if (QStringLiteral("MmLlHhVvCcSsQqTtAaZz").contains(ch)) {
            cmds << ch;
            args.append(QVector<double>());
            ++i;
            continue;
        }
        if (ch.isSpace() || ch == QLatin1Char(',')) {
            ++i;
            continue;
        }
        if (args.isEmpty()) {
            ++i;
            continue;
        }
        const bool arc = cmds.last().toUpper() == QLatin1Char('A');
        const int rang = int(args.last().size() % 7);
        if (arc && (rang == 3 || rang == 4) && (ch == QLatin1Char('0') || ch == QLatin1Char('1'))) {
            args.last() << (ch == QLatin1Char('1') ? 1 : 0);
            ++i;
            continue;
        }
        int j = i;
        if (j < d.size() && (d[j] == QLatin1Char('-') || d[j] == QLatin1Char('+')))
            ++j;
        bool point = false, chiffres = false;
        while (j < d.size() && (d[j].isDigit() || (d[j] == QLatin1Char('.') && !point))) {
            point = point || d[j] == QLatin1Char('.');
            chiffres = chiffres || d[j].isDigit();
            ++j;
        }
        if (chiffres && j < d.size() && (d[j] == QLatin1Char('e') || d[j] == QLatin1Char('E'))) {
            int k = j + 1;
            if (k < d.size() && (d[k] == QLatin1Char('-') || d[k] == QLatin1Char('+')))
                ++k;
            if (k < d.size() && d[k].isDigit()) {
                j = k;
                while (j < d.size() && d[j].isDigit())
                    ++j;
            }
        }
        if (!chiffres) {
            ++i;
            continue;
        }
        args.last() << d.mid(i, j - i).toDouble();
        i = j;
    }
    QPointF cur, debut, ctrl;
    QChar prec;
    for (int i = 0; i < cmds.size(); ++i) {
        const QChar c = cmds[i];
        const bool rel = c.isLower();
        const QVector<double> &a = args[i];
        const QChar C = c.toUpper();
        auto P = [&](double x, double y) { return rel ? cur + QPointF(x, y) : QPointF(x, y); };
        if (C == QLatin1Char('Z')) {
            p.closeSubpath();
            cur = debut;
            prec = C;
            continue;
        }
        int n = 2;
        switch (C.unicode()) {
        case 'H': case 'V': n = 1; break;
        case 'C': n = 6; break;
        case 'S': case 'Q': n = 4; break;
        case 'A': n = 7; break;
        default: n = 2;
        }
        for (int j = 0; j + n <= a.size(); j += n) {
            switch (C.unicode()) {
            case 'M':
                if (j == 0) {
                    cur = P(a[j], a[j + 1]);
                    p.moveTo(cur);
                    debut = cur;
                } else {
                    cur = P(a[j], a[j + 1]);
                    p.lineTo(cur);
                }
                break;
            case 'L': cur = P(a[j], a[j + 1]); p.lineTo(cur); break;
            case 'H': cur = QPointF(rel ? cur.x() + a[j] : a[j], cur.y()); p.lineTo(cur); break;
            case 'V': cur = QPointF(cur.x(), rel ? cur.y() + a[j] : a[j]); p.lineTo(cur); break;
            case 'C': {
                const QPointF c1 = P(a[j], a[j + 1]), c2 = P(a[j + 2], a[j + 3]), e = P(a[j + 4], a[j + 5]);
                p.cubicTo(c1, c2, e);
                ctrl = c2;
                cur = e;
                prec = QLatin1Char('C');
                continue;
            }
            case 'S': {
                const QPointF c1 = (prec == QLatin1Char('C') || prec == QLatin1Char('S')) ? 2 * cur - ctrl : cur;
                const QPointF c2 = P(a[j], a[j + 1]), e = P(a[j + 2], a[j + 3]);
                p.cubicTo(c1, c2, e);
                ctrl = c2;
                cur = e;
                prec = QLatin1Char('S');
                continue;
            }
            case 'Q': {
                const QPointF q = P(a[j], a[j + 1]), e = P(a[j + 2], a[j + 3]);
                p.quadTo(q, e);
                ctrl = q;
                cur = e;
                prec = QLatin1Char('Q');
                continue;
            }
            case 'T': {
                const QPointF q = (prec == QLatin1Char('Q') || prec == QLatin1Char('T')) ? 2 * cur - ctrl : cur;
                const QPointF e = P(a[j], a[j + 1]);
                p.quadTo(q, e);
                ctrl = q;
                cur = e;
                prec = QLatin1Char('T');
                continue;
            }
            case 'A': {
                const QPointF e = P(a[j + 5], a[j + 6]);
                arcSvg(p, cur, a[j], a[j + 1], a[j + 2], a[j + 3] != 0, a[j + 4] != 0, e);
                cur = e;
                break;
            }
            }
            prec = C;
        }
        if (a.isEmpty())
            prec = C;
    }
    return p;
}

// --------------------------------------------------------------- lecteur
struct Lecteur {
    ImportSvg *res = nullptr;
    QHash<QString, Degrade> degrades;
    QHash<QString, QString> classes;   // .classe -> déclarations
    QSet<QString> avertis;
    QTransform vue;                    // viewBox -> pixels
    double largeur = 0, hauteur = 0;
    int compte = 0;

    void avertir(const QString &m)
    {
        if (!avertis.contains(m)) {
            avertis.insert(m);
            res->avertissements << m;
        }
    }

    void declaration(StyleSvg &s, const QString &cle, const QString &v0)
    {
        const QString v = v0.trimmed();
        if (cle == QLatin1String("fill")) s.fill = v;
        else if (cle == QLatin1String("stroke")) s.stroke = v;
        else if (cle == QLatin1String("fill-opacity")) s.fillOpacity = v.toDouble();
        else if (cle == QLatin1String("stroke-opacity")) s.strokeOpacity = v.toDouble();
        else if (cle == QLatin1String("opacity")) s.opacity *= v.toDouble();
        else if (cle == QLatin1String("stroke-width")) s.strokeWidth = longueur(v, 1);
        else if (cle == QLatin1String("font-family")) s.fontFamily = v.split(QLatin1Char(',')).first().remove(QLatin1Char('\'')).remove(QLatin1Char('"')).trimmed();
        else if (cle == QLatin1String("font-size")) s.fontSize = longueur(v, s.fontSize);
        else if (cle == QLatin1String("font-weight")) s.gras = v == QLatin1String("bold") || v.toInt() >= 600;
        else if (cle == QLatin1String("font-style")) s.italique = v == QLatin1String("italic") || v == QLatin1String("oblique");
        else if (cle == QLatin1String("text-anchor")) s.ancre = v;
        else if (cle == QLatin1String("display") && v == QLatin1String("none")) s.visible = false;
        else if (cle == QLatin1String("visibility") && v == QLatin1String("hidden")) s.visible = false;
    }

    void styleDe(StyleSvg &s, const QXmlStreamAttributes &at)
    {
        static const char *cles[] = {"fill", "stroke", "fill-opacity", "stroke-opacity", "stroke-width", "font-family", "font-size",
                                     "font-weight", "font-style", "text-anchor", "display", "visibility"};
        // « opacity » ne s'hérite pas : appliquée à part (multipliée)
        for (const char *c : cles)
            if (at.hasAttribute(QLatin1String(c)))
                declaration(s, QLatin1String(c), at.value(QLatin1String(c)).toString());
        auto bloc = [&](const QString &txt) {
            for (const QString &d : txt.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
                const int i = d.indexOf(QLatin1Char(':'));
                if (i > 0)
                    declaration(s, d.left(i).trimmed(), d.mid(i + 1));
            }
        };
        for (const QString &c : at.value(QLatin1String("class")).toString().split(QLatin1Char(' '), Qt::SkipEmptyParts))
            bloc(classes.value(c));
        bloc(at.value(QLatin1String("style")).toString());
    }

    void ajouterForme(const QPainterPath &chemin0, const StyleSvg &s, const QTransform &m, const QString &nom)
    {
        if (!s.visible || chemin0.isEmpty())
            return;
        const QPainterPath chemin = (m * vue).map(chemin0);
        const QRectF boite = chemin.boundingRect();
        Calque k = nouveauCalque(Genre::Forme, res->composition);
        k.nom = nom.isEmpty() ? tr("Forme %1").arg(++compte) : nom;
        k.forme = GenreForme::Trace;
        k.ancrage.valeur = {0, 0};
        k.position.valeur = {boite.center().x(), boite.center().y()};
        k.chemin.valeur = encoderTrace(traceDepuisChemin(chemin.translated(-boite.center())));
        const double echelleTrait = std::sqrt(std::abs((m * vue).determinant()));
        auto peinture = [&](const QString &v, QColor &c1, int &genre, QColor &c2) -> bool {
            if (v.isEmpty() || v == QLatin1String("none") || v == QLatin1String("transparent"))
                return false;
            if (v.startsWith(QLatin1String("url("))) {
                const QString id = v.mid(4).section(QLatin1Char(')'), 0, 0).remove(QLatin1Char('#')).remove(QLatin1Char('\'')).remove(QLatin1Char('"'));
                Degrade d = degrades.value(id);
                for (int i = 0; i < 5 && !d.href.isEmpty() && !d.c1.isValid(); ++i) {
                    const Degrade e = degrades.value(d.href);
                    d.c1 = e.c1;
                    d.c2 = e.c2;
                    d.href = e.href;
                }
                if (!d.c1.isValid()) {
                    avertir(tr("Motif ou dégradé introuvable : gris uni"));
                    c1 = Qt::gray;
                    return true;
                }
                c1 = d.c1;
                c2 = d.c2.isValid() ? d.c2 : d.c1;
                genre = d.radial ? 2 : 1;
                if (!d.radial)
                    k.angle_degrade.valeur = {std::atan2(d.y2 - d.y1, d.x2 - d.x1) * 180 / M_PI};
                return true;
            }
            if (v == QLatin1String("currentColor")) {
                c1 = Qt::black;
                return true;
            }
            const QColor c = lireCouleur(v);
            if (!c.isValid())
                return false;
            c1 = c;
            return true;
        };
        k.remplir = peinture(s.fill, k.couleur, k.degrade_remplir, k.couleur2);
        k.contourner = peinture(s.stroke, k.couleur_contour, k.degrade_contour, k.couleur_contour2) && s.strokeWidth > 0;
        if (!k.remplir && !k.contourner)
            return;
        k.epaisseur.valeur = {s.strokeWidth * echelleTrait};
        if (k.remplir && k.contourner && std::abs(s.fillOpacity - s.strokeOpacity) > 0.01)
            avertir(tr("Opacités différentes du remplissage et du contour : celle du remplissage gardée"));
        k.opacite.valeur = {std::round(1000 * s.opacity * (k.remplir ? s.fillOpacity : s.strokeOpacity)) / 10};
        res->composition.calques.prepend(k);   // le premier de la liste est en haut
    }

    void ajouterTexte(const QString &texte, double x, double y, const StyleSvg &s, const QTransform &m)
    {
        if (!s.visible || texte.trimmed().isEmpty())
            return;
        const QTransform mv = m * vue;
        const double f = std::sqrt(std::abs(mv.determinant()));
        Calque k = nouveauCalque(Genre::Texte, res->composition);
        k.texte = texte.simplified();
        k.nom = k.texte.left(30);
        k.police = s.fontFamily;
        k.gras = s.gras;
        k.italique = s.italique;
        k.taille_texte.valeur = {s.fontSize * f};
        QColor c = lireCouleur(s.fill);
        k.couleur = c.isValid() ? c : QColor(Qt::black);
        k.alignement = s.ancre == QLatin1String("middle") ? 1 : s.ancre == QLatin1String("end") ? 2 : 0;
        // ligne de base en y : le texte de Motion est centré en hauteur (environ 0,35 de la taille au-dessus)
        const QPointF p = mv.map(QPointF(x, y - s.fontSize * 0.35));
        k.position.valeur = {p.x(), p.y()};
        k.ancrage.valeur = {0, 0};
        if (k.alignement == 0)
            avertir(tr("Texte aligné à gauche : sa place peut être à revoir"));
        k.opacite.valeur = {std::round(1000 * s.opacity * s.fillOpacity) / 10};
        res->composition.calques.prepend(k);
    }

    void lire(QXmlStreamReader &x, StyleSvg herite, QTransform m, int niveau)
    {
        StyleSvg s = herite;
        s.opacity = 1;
        styleDe(s, x.attributes());
        s.opacity = herite.opacity * (x.attributes().hasAttribute(QLatin1String("opacity")) ? x.attributes().value(QLatin1String("opacity")).toDouble() : 1);
        for (const QString &d : x.attributes().value(QLatin1String("style")).toString().split(QLatin1Char(';'), Qt::SkipEmptyParts))
            if (d.section(QLatin1Char(':'), 0, 0).trimmed() == QLatin1String("opacity"))
                s.opacity = herite.opacity * d.section(QLatin1Char(':'), 1).toDouble();
        if (x.attributes().hasAttribute(QLatin1String("transform")))
            m = lireTransformation(x.attributes().value(QLatin1String("transform")).toString()) * m;
        const QString nom = x.name().toString();
        const QXmlStreamAttributes at = x.attributes();
        const QString id = at.value(QLatin1String("id")).toString();
        auto n = [&](const char *c, double d = 0) { return at.hasAttribute(QLatin1String(c)) ? longueur(at.value(QLatin1String(c)).toString(), 0) : d; };
        if (nom == QLatin1String("defs") || nom == QLatin1String("clipPath") || nom == QLatin1String("mask") ||
            nom == QLatin1String("symbol") || nom == QLatin1String("pattern") || nom == QLatin1String("marker")) {
            if (nom != QLatin1String("defs") && nom != QLatin1String("symbol"))
                avertir(tr("Découpes, masques, motifs et marqueurs SVG : non repris"));
            lireDefs(x);
            return;
        }
        if (nom == QLatin1String("linearGradient") || nom == QLatin1String("radialGradient")) {
            lireDegrade(x);
            return;
        }
        if (nom == QLatin1String("style")) {
            lireStyle(x.readElementText());
            return;
        }
        if (nom == QLatin1String("text")) {
            QString t;
            while (!x.atEnd()) {
                x.readNext();
                if (x.isCharacters())
                    t += x.text();
                else if (x.isEndElement() && x.name() == QLatin1String("text"))
                    break;
            }
            const QVector<double> xs = lireNombres(at.value(QLatin1String("x")).toString()), ys = lireNombres(at.value(QLatin1String("y")).toString());
            ajouterTexte(t, xs.value(0), ys.value(0), s, m);
            return;
        }
        if (nom == QLatin1String("image"))
            avertir(tr("Images incluses dans le SVG : non reprises"));
        if (nom == QLatin1String("use"))
            avertir(tr("Éléments réutilisés (use) : non repris"));
        QPainterPath p;
        if (nom == QLatin1String("path")) {
            p = lireChemin(at.value(QLatin1String("d")).toString());
            if (at.value(QLatin1String("fill-rule")) == QLatin1String("evenodd") || at.value(QLatin1String("style")).contains(QLatin1String("evenodd")))
                p.setFillRule(Qt::OddEvenFill);
        } else if (nom == QLatin1String("rect")) {
            const double w = n("width"), h = n("height");
            double rx = n("rx", -1), ry = n("ry", -1);
            if (rx < 0) rx = std::max(0.0, ry);
            if (ry < 0) ry = rx;
            if (w > 0 && h > 0)
                p.addRoundedRect(QRectF(n("x"), n("y"), w, h), std::min(rx, w / 2), std::min(ry, h / 2));
        } else if (nom == QLatin1String("circle")) {
            const double r = n("r");
            p.addEllipse(QPointF(n("cx"), n("cy")), r, r);
        } else if (nom == QLatin1String("ellipse")) {
            p.addEllipse(QPointF(n("cx"), n("cy")), n("rx"), n("ry"));
        } else if (nom == QLatin1String("line")) {
            p.moveTo(n("x1"), n("y1"));
            p.lineTo(n("x2"), n("y2"));
            s.fill = QStringLiteral("none");
        } else if (nom == QLatin1String("polyline") || nom == QLatin1String("polygon")) {
            const QVector<double> v = lireNombres(at.value(QLatin1String("points")).toString());
            for (int i = 0; i + 1 < v.size(); i += 2)
                i ? p.lineTo(v[i], v[i + 1]) : p.moveTo(v[i], v[i + 1]);
            if (nom == QLatin1String("polygon"))
                p.closeSubpath();
        }
        if (!p.isEmpty())
            ajouterForme(p, s, m, id);
        while (!x.atEnd()) {
            x.readNext();
            if (x.isStartElement())
                lire(x, s, m, niveau + 1);
            else if (x.isEndElement())
                return;
        }
    }

    void lireStyle(const QString &css)
    {
        static const QRegularExpression re(QStringLiteral("([^{}]+)\\{([^}]*)\\}"));
        for (auto it = re.globalMatch(css); it.hasNext();) {
            const auto m = it.next();
            for (QString sel : m.captured(1).split(QLatin1Char(','))) {
                sel = sel.trimmed();
                if (sel.startsWith(QLatin1Char('.')))
                    classes[sel.mid(1)] += m.captured(2) + QLatin1Char(';');
            }
        }
    }

    void lireDegrade(QXmlStreamReader &x)
    {
        Degrade d;
        const QXmlStreamAttributes at = x.attributes();
        d.radial = x.name() == QLatin1String("radialGradient");
        const QString id = at.value(QLatin1String("id")).toString();
        d.href = at.value(QLatin1String("href")).toString();
        if (d.href.isEmpty())
            d.href = at.value(QLatin1String("http://www.w3.org/1999/xlink"), QLatin1String("href")).toString();
        d.href.remove(QLatin1Char('#'));
        auto v = [&](const char *c, double def) { return at.hasAttribute(QLatin1String(c)) ? longueur(at.value(QLatin1String(c)).toString(), 1) : def; };
        d.x1 = v("x1", 0); d.y1 = v("y1", 0); d.x2 = v("x2", 1); d.y2 = v("y2", 0);
        QVector<QColor> arrets;
        while (!x.atEnd()) {
            x.readNext();
            if (x.isStartElement() && x.name() == QLatin1String("stop")) {
                StyleSvg s;
                QString couleur = x.attributes().value(QLatin1String("stop-color")).toString();
                for (const QString &dcl : x.attributes().value(QLatin1String("style")).toString().split(QLatin1Char(';'), Qt::SkipEmptyParts))
                    if (dcl.section(QLatin1Char(':'), 0, 0).trimmed() == QLatin1String("stop-color"))
                        couleur = dcl.section(QLatin1Char(':'), 1).trimmed();
                const QColor c = lireCouleur(couleur.isEmpty() ? QStringLiteral("black") : couleur);
                if (c.isValid())
                    arrets << c;
            } else if (x.isEndElement() && (x.name() == QLatin1String("linearGradient") || x.name() == QLatin1String("radialGradient"))) {
                break;
            }
        }
        if (!arrets.isEmpty()) {
            d.c1 = arrets.first();
            d.c2 = arrets.last();
            if (arrets.size() > 2)
                avertir(tr("Dégradé à plus de deux couleurs : la première et la dernière sont gardées"));
        }
        degrades.insert(id, d);
    }

    void lireDefs(QXmlStreamReader &x)
    {
        int prof = 1;
        while (!x.atEnd() && prof > 0) {
            x.readNext();
            if (x.isStartElement()) {
                if (x.name() == QLatin1String("linearGradient") || x.name() == QLatin1String("radialGradient"))
                    lireDegrade(x);
                else if (x.name() == QLatin1String("style"))
                    lireStyle(x.readElementText());
                else
                    ++prof;
            } else if (x.isEndElement()) {
                --prof;
            }
        }
    }
};

} // namespace

ImportSvg importerSvgTexte(const QByteArray &svg, const QString &nom, double ips, double duree)
{
    ImportSvg r;
    QXmlStreamReader x(svg);
    while (!x.atEnd() && !(x.isStartElement() && x.name() == QLatin1String("svg")))
        x.readNext();
    if (!x.isStartElement() || x.name() != QLatin1String("svg")) {
        // en-tête abîmé (déclaration mal placée…) : relu depuis la balise <svg
        const qsizetype i = svg.indexOf("<svg");
        if (i > 0)
            return importerSvgTexte(svg.mid(i), nom, ips, duree);
    }
    if (!x.isStartElement() || x.name() != QLatin1String("svg")) {
        r.erreur = tr("Ce fichier n'est pas un dessin SVG.");
        return r;
    }
    const QXmlStreamAttributes at = x.attributes();
    const QVector<double> vb = lireNombres(at.value(QLatin1String("viewBox")).toString());
    double w = longueur(at.value(QLatin1String("width")).toString()), h = longueur(at.value(QLatin1String("height")).toString());
    if (at.value(QLatin1String("width")).endsWith(QLatin1Char('%')))
        w = 0;
    if (at.value(QLatin1String("height")).endsWith(QLatin1Char('%')))
        h = 0;
    Lecteur l;
    l.res = &r;
    if (vb.size() >= 4 && vb[2] > 0 && vb[3] > 0) {
        if (w <= 0 && h <= 0) { w = vb[2]; h = vb[3]; }
        else if (w <= 0) w = h * vb[2] / vb[3];
        else if (h <= 0) h = w * vb[3] / vb[2];
        const double f = std::min(w / vb[2], h / vb[3]);   // preserveAspectRatio par défaut : xMidYMid meet
        l.vue = QTransform::fromTranslate(-vb[0], -vb[1]) * QTransform::fromScale(f, f) *
                QTransform::fromTranslate((w - vb[2] * f) / 2, (h - vb[3] * f) / 2);
    }
    if (w <= 0) w = 512;
    if (h <= 0) h = 512;
    // petit dessin (icône) : agrandi pour garder des traits précis
    const double agrandir = std::max(w, h) < 512 ? 1024 / std::max(w, h) : 1;
    l.vue = l.vue * QTransform::fromScale(agrandir, agrandir);
    w *= agrandir;
    h *= agrandir;
    Composition &c = r.composition;
    c.id = nouvelId(QStringLiteral("comp"));
    c.nom = nom;
    c.largeur = std::max(1, int(std::lround(w)));
    c.hauteur = std::max(1, int(std::lround(h)));
    c.ips = ips;
    c.duree = duree;
    c.fond = Qt::transparent;
    StyleSvg s;
    l.styleDe(s, at);
    while (!x.atEnd()) {
        x.readNext();
        if (x.isStartElement())
            l.lire(x, s, QTransform(), 1);
    }
    if (x.hasError() && x.error() != QXmlStreamReader::PrematureEndOfDocumentError)
        r.avertissements << tr("Fichier SVG abîmé : lu jusqu'à l'erreur (%1)").arg(x.errorString());
    for (Calque &k : c.calques)
        k.sortie = duree;
    if (c.calques.isEmpty())
        r.erreur = tr("Rien de dessiné n'a été trouvé dans ce SVG.");
    return r;
}

ImportSvg importerSvg(const QString &fichier, double ips, double duree)
{
    QFile f(fichier);
    if (!f.open(QIODevice::ReadOnly)) {
        ImportSvg r;
        r.erreur = tr("Fichier illisible.");
        return r;
    }
    return importerSvgTexte(f.readAll(), QFileInfo(fichier).completeBaseName(), ips, duree);
}

} // namespace motion
