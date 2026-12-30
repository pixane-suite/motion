#include "projet.h"
#include "integres.h"
#include "effets.h"

#include <QImageReader>
#include "trace.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QUuid>

#include <algorithm>
#include <QFile>
#include <QStringDecoder>
#include <QRegularExpression>
#include <functional>
#include <cmath>

namespace motion {

static QString tr(const char *s)
{
    return QCoreApplication::translate("motion", s);
}

// ================================================================== images clés
double courbe(double x, QPointF p1, QPointF p2)
{
    // Bézier cubique (0,0) p1 p2 (1,1) : on cherche u tel que X(u) = x (Newton puis dichotomie), puis Y(u).
    if (x <= 0)
        return 0;
    if (x >= 1)
        return 1;
    auto X = [&](double u) {
        const double v = 1 - u;
        return 3 * v * v * u * p1.x() + 3 * v * u * u * p2.x() + u * u * u;
    };
    auto dX = [&](double u) {
        const double v = 1 - u;
        return 3 * v * v * p1.x() + 6 * v * u * (p2.x() - p1.x()) + 3 * u * u * (1 - p2.x());
    };
    double u = x;
    for (int k = 0; k < 8; ++k) {
        const double d = dX(u);
        if (std::abs(d) < 1e-7)
            break;
        u -= (X(u) - x) / d;
        u = std::clamp(u, 0.0, 1.0);
    }
    if (std::abs(X(u) - x) > 1e-5) {          // dichotomie si Newton n'a pas suffi
        double a = 0, b = 1;
        u = x;
        for (int k = 0; k < 40; ++k) {
            if (X(u) < x)
                a = u;
            else
                b = u;
            u = (a + b) / 2;
        }
    }
    const double v = 1 - u;
    return 3 * v * v * u * p1.y() + 3 * v * u * u * p2.y() + u * u * u;
}

namespace {

// nombre au hasard dans [-1, 1], toujours le même pour (graine, composante, i)
double hasard(int graine, int composante, qint64 i)
{
    quint64 x = quint64(i) * 0x9E3779B97F4A7C15ULL ^ (quint64(graine) << 32) ^ quint64(composante * 7919 + 17);
    x ^= x >> 30;
    x *= 0xBF58476D1CE4E5B9ULL;
    x ^= x >> 27;
    x *= 0x94D049BB133111EBULL;
    x ^= x >> 31;
    return double(x >> 11) / double(1ULL << 53) * 2.0 - 1.0;
}

// bruit doux : valeurs au hasard à chaque entier, reliées par une courbe douce
double bruitDoux(int graine, int composante, double x)
{
    const double i = std::floor(x), f = x - i;
    const double u = f * f * (3 - 2 * f);
    const double a = hasard(graine, composante, qint64(i)), b = hasard(graine, composante, qint64(i) + 1);
    return a + (b - a) * u;
}

} // namespace

double Modulateur::ajout(double t, int composante) const
{
    if (!actif || t < debut)
        return 0;
    const double f = force.value(composante, force.isEmpty() ? 0 : force.last());
    if (f == 0)
        return 0;
    if (genre == GenreModulateur::Rythme) {
        if (fin >= 0 && t > fin)
            return 0;
        // dernier temps passé (un sur « chaque ») : coup franc, puis retombée
        const auto it = std::upper_bound(temps_rythme.cbegin(), temps_rythme.cend(), t);
        int i = int(it - temps_rythme.cbegin()) - 1;
        const int n = std::max(1, chaque);
        while (i >= 0 && i % n != 0)
            --i;
        if (i < 0 || temps_rythme[i] < debut)
            return 0;
        const double dt = t - temps_rythme[i];
        return f * std::exp(-3 * dt / std::max(0.02, impulsion));
    }
    if (genre == GenreModulateur::Vitesse || genre == GenreModulateur::Acceleration) {
        // le mouvement s'arrête à la fin (la valeur atteinte reste)
        const double dt = (fin >= 0 ? std::min(t, fin) : t) - debut;
        return genre == GenreModulateur::Vitesse ? f * dt : 0.5 * f * dt * dt;
    }
    if (fin >= 0 && t > fin)
        return 0;
    double m = 1;                                   // montée et descente en douceur
    if (montee > 0) {
        double x = std::clamp((t - debut) / montee, 0.0, 1.0);
        if (fin >= 0)
            x = std::min(x, std::clamp((fin - t) / montee, 0.0, 1.0));
        m = x * x * (3 - 2 * x);
    }
    const double x = (t - debut) * std::max(0.0, frequence);
    double v = 0;
    if (genre == GenreModulateur::Trembler) {
        v = bruitDoux(graine, composante, x) * 0.75 + bruitDoux(graine + 101, composante, x * 2.3) * 0.25;
    } else {
        const double ph = x + phase / 360.0;
        const double fr = ph - std::floor(ph);
        switch (forme) {
        case FormeOnde::Sinus: v = std::sin(2 * M_PI * ph); break;
        case FormeOnde::Triangle: {
            const double q = ph - 0.25 - std::floor(ph - 0.25);
            v = 2 * std::abs(2 * q - 1) - 1;
            break;
        }
        case FormeOnde::Carre: v = fr < 0.5 ? 1 : -1; break;
        case FormeOnde::DentDeScie: {
            const double q = ph + 0.5 - std::floor(ph + 0.5);
            v = 2 * q - 1;
            break;
        }
        }
    }
    return f * v * m;
}

QVector<double> Propriete::a(double t) const
{
    QVector<double> v = brut(t);
    for (const Modulateur &m : modulateurs)
        for (int d = 0; d < v.size(); ++d)
            v[d] += m.ajout(t, d);
    return v;
}

QPointF pointTrajet(QPointF a, QPointF ta, QPointF tb, QPointF b, double s)
{
    const QPointF c1 = a + ta, c2 = b + tb;
    auto bez = [&](double u) {
        const double v = 1 - u;
        return a * (v * v * v) + c1 * (3 * v * v * u) + c2 * (3 * v * u * u) + b * (u * u * u);
    };
    // vitesse régulière le long de la courbe : s (part de la longueur) -> paramètre u
    constexpr int N = 48;
    double L[N + 1];
    L[0] = 0;
    QPointF prec = a;
    for (int i = 1; i <= N; ++i) {
        const QPointF q = bez(double(i) / N);
        L[i] = L[i - 1] + std::hypot(q.x() - prec.x(), q.y() - prec.y());
        prec = q;
    }
    if (L[N] <= 1e-9 || s <= 0 || s >= 1)          // hors de 0..1 (rebond) : prolongé avec le paramètre
        return bez(s);
    const double cible = s * L[N];
    int i = 1;
    while (i < N && L[i] < cible)
        ++i;
    const double u = (i - 1 + (cible - L[i - 1]) / std::max(1e-12, L[i] - L[i - 1])) / N;
    return bez(u);
}

QVector<double> Propriete::brut(double t) const
{
    if (cles.isEmpty())
        return valeur;
    if (t <= cles.first().temps)
        return cles.first().valeur;
    if (t >= cles.last().temps)
        return cles.last().valeur;
    int i = 0;
    while (i + 1 < cles.size() && cles[i + 1].temps <= t)
        ++i;
    const ImageCle &k0 = cles[i];
    const ImageCle &k1 = cles[i + 1];
    if (k0.interp == Interpolation::Maintien)
        return k0.valeur;
    const double x = (t - k0.temps) / std::max(1e-9, k1.temps - k0.temps);
    const double y = k0.interp == Interpolation::Lineaire ? x : courbe(x, k0.sortie, k1.entree);
    QVector<double> r(std::max(k0.valeur.size(), k1.valeur.size()));
    for (int d = 0; d < r.size(); ++d) {
        const double a = d < k0.valeur.size() ? k0.valeur[d] : 0;
        const double b = d < k1.valeur.size() ? k1.valeur[d] : a;
        r[d] = a + (b - a) * y;
    }
    if (r.size() >= 2 && k0.valeur.size() >= 2 && k1.valeur.size() >= 2 && (!k0.tan_sortie.isNull() || !k1.tan_entree.isNull())) {
        const QPointF p = pointTrajet(QPointF(k0.valeur[0], k0.valeur[1]), k0.tan_sortie, k1.tan_entree,
                                      QPointF(k1.valeur[0], k1.valeur[1]), y);
        r[0] = p.x();
        r[1] = p.y();
    }
    return r;
}

int Propriete::cleA(double t, double tolerance) const
{
    for (int i = 0; i < cles.size(); ++i)
        if (std::abs(cles[i].temps - t) <= tolerance)
            return i;
    return -1;
}

void Propriete::trier()
{
    std::stable_sort(cles.begin(), cles.end(), [](const ImageCle &a, const ImageCle &b) { return a.temps < b.temps; });
}

void Propriete::ajouterCle(double t, const QVector<double> &v)
{
    const int i = cleA(t);
    if (i >= 0) {
        cles[i].valeur = v;
        return;
    }
    ImageCle k;
    k.temps = t;
    k.valeur = v;
    // la nouvelle clé reprend la façon d'aller de sa voisine
    for (const ImageCle &c : cles)
        if (c.temps < t)
            k.interp = c.interp;
    cles.append(k);
    trier();
}

void Propriete::poser(double t, const QVector<double> &v)
{
    if (animee())
        ajouterCle(t, v);
    else
        valeur = v;
}

void simplifierCles(Propriete &p, double t0, double t1, double tolerance)
{
    QVector<int> dedans;
    for (int i = 0; i < p.cles.size(); ++i)
        if (p.cles[i].temps >= t0 - 1e-9 && p.cles[i].temps <= t1 + 1e-9)
            dedans << i;
    if (dedans.size() < 3)
        return;
    // Douglas-Peucker sur le temps : une clé est gardée si la valeur, tirée en ligne droite entre les clés gardées
    // autour d'elle, s'en écarte de plus que la tolérance
    QVector<bool> garde(dedans.size(), false);
    garde.first() = garde.last() = true;
    std::function<void(int, int)> couper = [&](int a, int b) {
        if (b - a < 2)
            return;
        const ImageCle &ka = p.cles[dedans[a]], &kb = p.cles[dedans[b]];
        double pire = -1;
        int ou = -1;
        for (int i = a + 1; i < b; ++i) {
            const ImageCle &k = p.cles[dedans[i]];
            const double u = (k.temps - ka.temps) / std::max(1e-9, kb.temps - ka.temps);
            double d2 = 0;
            for (int c = 0; c < k.valeur.size(); ++c) {
                const double v = ka.valeur.value(c) + (kb.valeur.value(c) - ka.valeur.value(c)) * u - k.valeur[c];
                d2 += v * v;
            }
            if (d2 > pire) {
                pire = d2;
                ou = i;
            }
        }
        if (pire > tolerance * tolerance) {
            garde[ou] = true;
            couper(a, ou);
            couper(ou, b);
        }
    };
    couper(0, dedans.size() - 1);
    for (int i = dedans.size() - 1; i >= 0; --i)
        if (!garde[i])
            p.cles.removeAt(dedans[i]);
    // trajectoire douce (Catmull-Rom) pour une position : poignées d'un sixième de la corde des voisines
    QVector<int> restes;
    for (int i = 0; i < p.cles.size(); ++i)
        if (p.cles[i].temps >= t0 - 1e-9 && p.cles[i].temps <= t1 + 1e-9)
            restes << i;
    for (int j = 0; j < restes.size(); ++j) {
        ImageCle &k = p.cles[restes[j]];
        k.interp = Interpolation::Lineaire;
        if (k.valeur.size() != 2 || restes.size() < 3)
            continue;
        const ImageCle &av = p.cles[restes[std::max(0, j - 1)]], &ap = p.cles[restes[std::min(int(restes.size()) - 1, j + 1)]];
        const QPointF d = QPointF(ap.valeur[0] - av.valeur[0], ap.valeur[1] - av.valeur[1]) / 6.0;
        k.tan_sortie = j + 1 < restes.size() ? d : QPointF();
        k.tan_entree = j > 0 ? -d : QPointF();
    }
}

namespace {
// nombre écrit dans une case (espaces, virgule décimale, signe % ou € acceptés) ; décimales et virgule retenues
bool nombreCase(QString s, double &v, int &decimales, bool &virgule, QString &avant, QString &apres)
{
    s = s.trimmed();
    static const QRegularExpression re(QStringLiteral(R"(^([^\d\-+]*)([\-+]?[\d\s\x{00A0}\x{202F}.']*\d(?:[.,]\d+)?)(.*)$)"));
    const auto m = re.match(s);
    if (!m.hasMatch())
        return false;
    avant = m.captured(1);
    apres = m.captured(3);
    QString n = m.captured(2);
    n.remove(QRegularExpression(QStringLiteral(R"([\s\x{00A0}\x{202F}'])")));
    virgule = false;
    const int pc = n.lastIndexOf(','), pp = n.lastIndexOf('.');
    if (pc > pp) {                       // 1.234,5 ou 3,14
        n.remove('.');
        n.replace(',', '.');
        virgule = true;
    } else if (pc >= 0) {                // 1,234.5
        n.remove(',');
    } else if (pp >= 0 && n.count('.') > 1) {
        n.remove('.');
    }
    bool ok = false;
    v = n.toDouble(&ok);
    const int d = n.indexOf('.');
    decimales = d < 0 ? 0 : int(n.size()) - d - 1;
    return ok;
}
} // namespace

int Calque::dessinA(double t) const
{
    const double tl = t - debut + 1e-6;
    int r = -1;
    for (int i = 0; i < dessins.size(); ++i)
        if (dessins[i].temps <= tl)
            r = i;
    return r;
}

ImageDessin &Calque::dessinIci(double t, double ips)
{
    const double f = std::max(1.0, ips);
    const double tl = std::round((t - debut) * f) / f;
    int i = 0;
    while (i < dessins.size() && dessins[i].temps < tl - 1e-6)
        ++i;
    if (i < dessins.size() && std::abs(dessins[i].temps - tl) < 1e-6)
        return dessins[i];
    ImageDessin d;
    d.temps = tl;
    dessins.insert(i, d);
    return dessins[i];
}

// Un champ vide ne laisse pas de parenthèses vides, ni de tiret ou d'espace en trop au bord de la ligne
static QString sansChampVide(const QString &s)
{
    static const QRegularExpression vides(QStringLiteral("[ \\t]*(\\([ \\t]*\\)|\\[[ \\t]*\\])"));
    static const QRegularExpression bords(QStringLiteral("^[ \\t–—|·-]+|[ \\t–—|·-]+$"), QRegularExpression::MultilineOption);
    return QString(s).remove(vides).remove(bords);
}

QString Calque::nombreA(double t) const
{
    const double v = nombre.a1(t), a = std::abs(v);
    const double p = nombre_format ? 1 : std::pow(10.0, nombre_decimales);
    // (1e-7 : une valeur calculée comme 3,0000000001 reste 3)
    const double n = (nombre_arrondi == 1 ? (v < 0 ? std::floor(a * p + 1e-7) : std::ceil(a * p - 1e-7))
                      : nombre_arrondi == 2 ? (v < 0 ? std::ceil(a * p - 1e-7) : std::floor(a * p + 1e-7)) : std::round(a * p)) / p;
    const QString moins = v < 0 && n > 0 ? QStringLiteral("-") : QString();
    if (nombre_format) {
        const qint64 s = qint64(std::min(n, 1e12));
        auto deux = [](qint64 x) { return QStringLiteral("%1").arg(x, 2, 10, QLatin1Char('0')); };
        if (nombre_format == 2)
            return moins + QStringLiteral("%1:%2:%3").arg(s / 3600, nombre_chiffres, 10, QLatin1Char('0')).arg(deux(s / 60 % 60), deux(s % 60));
        return moins + QStringLiteral("%1:%2").arg(s / 60, nombre_chiffres, 10, QLatin1Char('0')).arg(deux(s % 60));
    }
    QString r = QString::number(n, 'f', nombre_decimales);
    const int point = int(r.indexOf(QLatin1Char('.')));
    const int entiers = point < 0 ? int(r.size()) : point;
    if (point >= 0)
        r.replace(point, 1, nombre_virgule);
    return moins + QString(std::max(0, nombre_chiffres - entiers), QLatin1Char('0')) + r;
}

QString Calque::texteA(double t) const
{
    if (nombre_actif) {
        Calque k = *this;
        k.nombre_actif = false;
        const QString s = k.texteA(t), n = nombreA(t);
        return s.contains(QLatin1Char('#')) ? QString(s).replace(QLatin1Char('#'), n) : n;
    }
    if (colonnes.isEmpty() || donnees.isEmpty() || !texte.contains('{'))
        return texte;
    const double l = std::clamp(ligne_donnees.a1(t), 1.0, double(donnees.size()));
    const int i0 = std::clamp(int(std::floor(l)) - 1, 0, int(donnees.size()) - 1);
    const int i1 = std::min(i0 + 1, int(donnees.size()) - 1);
    const double f = l - std::floor(l);
    QString r;
    bool vide = false;
    for (int i = 0; i < texte.size(); ++i) {
        if (texte[i] != '{') {
            r += texte[i];
            continue;
        }
        const int fin = texte.indexOf('}', i);
        if (fin < 0) {
            r += texte.mid(i);
            break;
        }
        const QString nom = texte.mid(i + 1, fin - i - 1).trimmed();
        int c = -1;
        for (int j = 0; j < colonnes.size(); ++j)
            if (colonnes[j].trimmed().compare(nom, Qt::CaseInsensitive) == 0)
                c = j;
        if (c < 0) {                     // champ inconnu : laissé tel quel
            r += texte.mid(i, fin - i + 1);
            i = fin;
            continue;
        }
        const QString a = donnees[i0].value(c), b = donnees[i1].value(c);
        double va, vb;
        int da, db;
        bool ca, cb;
        QString av, ap, av2, ap2;
        if (f > 1e-9 && nombreCase(a, va, da, ca, av, ap) && nombreCase(b, vb, db, cb, av2, ap2)) {
            // les nombres comptent d'une ligne à l'autre
            const int dec = std::max(da, db);
            QString n = QString::number(va + (vb - va) * f, 'f', dec);
            if (ca || cb)
                n.replace('.', ',');
            r += av + n + ap;
        } else {
            const QString &choisi = f < 0.5 || f <= 1e-9 ? a : b;
            vide = vide || choisi.isEmpty();
            r += choisi;
        }
        i = fin;
    }
    return vide ? sansChampVide(r) : r;
}

bool lireCsv(const QString &chemin, QStringList &colonnes, QVector<QStringList> &lignes, QString *erreur)
{
    QFile fi(chemin);
    if (!fi.open(QIODevice::ReadOnly)) {
        if (erreur)
            *erreur = fi.errorString();
        return false;
    }
    const QByteArray brut = fi.readAll();
    QStringDecoder utf8(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
    QString texte = utf8(brut);
    if (utf8.hasError())                 // pas de l'UTF-8 : Windows-1252 (Excel en français)
        texte = QString::fromLatin1(brut);
    if (texte.startsWith(QChar(0xFEFF)))
        texte.remove(0, 1);
    const QString premiere = texte.section('\n', 0, 0);
    QChar sep = ';';
    int meilleur = -1;
    for (QChar c : {QChar(';'), QChar(','), QChar('\t')})
        if (int(premiere.count(c)) > meilleur) {
            meilleur = int(premiere.count(c));
            sep = c;
        }
    QVector<QStringList> tout;
    QStringList ligne;
    QString cas;
    bool guillemets = false;
    for (int i = 0; i <= texte.size(); ++i) {
        const QChar c = i < texte.size() ? texte[i] : QChar('\n');
        if (guillemets) {
            if (c == '"' && i + 1 < texte.size() && texte[i + 1] == '"') {
                cas += '"';
                ++i;
            } else if (c == '"') {
                guillemets = false;
            } else {
                cas += c;
            }
        } else if (c == '"') {
            guillemets = true;
        } else if (c == sep) {
            ligne << cas;
            cas.clear();
        } else if (c == '\n') {
            ligne << cas;
            cas.clear();
            if (!(ligne.size() == 1 && ligne[0].trimmed().isEmpty()))
                tout << ligne;
            ligne.clear();
        } else if (c != '\r') {
            cas += c;
        }
    }
    if (tout.isEmpty()) {
        if (erreur)
            *erreur = QStringLiteral("vide");
        return false;
    }
    colonnes = tout.takeFirst();
    for (QString &c : colonnes)
        c = c.trimmed();
    lignes = tout;
    return true;
}

Composition graphiqueBarres(const Composition &modele, const QStringList &noms, const QVector<double> &valeurs, double t0)
{
    Composition g;
    g.id = nouvelId(QStringLiteral("comp"));
    g.largeur = modele.largeur;
    g.hauteur = modele.hauteur;
    g.ips = modele.ips;
    g.duree = modele.duree;
    g.fond = Qt::transparent;
    const int n = int(std::min(noms.size(), valeurs.size()));
    if (n == 0)
        return g;
    double vmax = 0;
    for (int i = 0; i < n; ++i)
        vmax = std::max(vmax, valeurs[i]);
    if (vmax <= 0)
        vmax = 1;
    const QColor teintes[] = {{167, 139, 250}, {79, 124, 255}, {31, 181, 122}, {255, 201, 74}, {232, 54, 111}, {62, 224, 232}};
    const double W = g.largeur, H = g.hauteur;
    const double marge = W * 0.08, place = (W - 2 * marge) / n, base = H * 0.82, hmax = H * 0.58;
    const double taille = std::clamp(place * 0.22, H * 0.018, H * 0.05);
    for (int i = 0; i < n; ++i) {
        const double x = marge + place * (i + 0.5);
        const double h = std::max(1.0, valeurs[i] / vmax * hmax);
        const double debut = t0 + i * 0.12, fin = debut + 0.8;
        Calque barre = nouveauCalque(Genre::Forme, g);
        barre.nom = noms[i];
        barre.forme = GenreForme::Rectangle;
        barre.taille_forme.valeur = {place * 0.62, h};
        barre.arrondi.valeur = {std::min(place * 0.62, h) * 0.08};
        barre.couleur = teintes[i % 6];
        barre.ancrage.valeur = {0, h / 2};           // pied de la barre : elle monte depuis le bas
        barre.position.valeur = {x, base};
        barre.echelle.ajouterCle(debut, {100, 0});
        barre.echelle.ajouterCle(fin, {100, 100});
        appliquerVitesse(barre.echelle, 0, Vitesse::Douce);
        // valeur qui compte de 0 à la valeur, au-dessus de la barre (champ de données sur deux lignes : 0, valeur)
        Calque val = nouveauCalque(Genre::Texte, g);
        val.nom = noms[i] + QStringLiteral(" (valeur)");
        val.texte = QStringLiteral("{valeur}");
        val.colonnes = {QStringLiteral("valeur")};
        const QString v = QString::number(valeurs[i], 'g', 12);
        val.donnees = {{v.contains('.') ? QStringLiteral("0.") + QString(v.size() - v.indexOf('.') - 1, '0') : QStringLiteral("0")}, {v}};
        val.ligne_donnees.ajouterCle(debut, {1});
        val.ligne_donnees.ajouterCle(fin, {2});
        appliquerVitesse(val.ligne_donnees, 0, Vitesse::Douce);
        val.taille_texte.valeur = {taille};
        val.couleur = Qt::white;
        val.position.ajouterCle(debut, {x, base - taille * 0.6});
        val.position.ajouterCle(fin, {x, base - h - taille * 0.6});
        appliquerVitesse(val.position, 0, Vitesse::Douce);
        val.opacite.ajouterCle(debut, {0});
        val.opacite.ajouterCle(debut + 0.25, {100});
        Calque nom = nouveauCalque(Genre::Texte, g);
        nom.nom = noms[i];
        nom.texte = noms[i];
        nom.gras = false;
        nom.taille_texte.valeur = {taille * 0.8};
        nom.couleur = QColor(220, 222, 235);
        nom.position.valeur = {x, base + taille * 1.1};
        nom.opacite.ajouterCle(debut, {0});
        nom.opacite.ajouterCle(debut + 0.4, {100});
        g.calques << val << nom << barre;
    }
    Calque axe = nouveauCalque(Genre::Forme, g);
    axe.nom = QStringLiteral("—");
    axe.forme = GenreForme::Rectangle;
    axe.taille_forme.valeur = {W - 2 * marge * 0.8, std::max(2.0, H * 0.003)};
    axe.couleur = QColor(220, 222, 235, 160);
    axe.position.valeur = {W / 2, base};
    g.calques << axe;
    return g;
}

double tempsRythmeProche(const QVector<double> &temps, double t)
{
    if (temps.isEmpty())
        return t;
    const auto it = std::lower_bound(temps.cbegin(), temps.cend(), t);
    if (it == temps.cbegin())
        return *it;
    if (it == temps.cend())
        return temps.last();
    return (*it - t) < (t - *(it - 1)) ? *it : *(it - 1);
}

void majRythme(Composition &c)
{
    for (Calque &k : c.calques)
        for (Propriete *p : k.proprietes())
            for (Modulateur &m : p->modulateurs)
                if (m.genre == GenreModulateur::Rythme)
                    m.temps_rythme = c.temps_rythme;
}

void lisserCles(Propriete &p, const QVector<int> &indices, int passes)
{
    QVector<int> ix;
    for (int i : indices)
        if (i >= 0 && i < p.cles.size())
            ix << i;
    std::sort(ix.begin(), ix.end());
    ix.erase(std::unique(ix.begin(), ix.end()), ix.end());
    if (ix.size() < 3)
        return;
    for (int n = 0; n < passes; ++n) {
        QVector<QVector<double>> v;
        for (int i : ix)
            v << p.cles[i].valeur;
        for (int j = 1; j + 1 < ix.size(); ++j)
            for (int c = 0; c < v[j].size(); ++c)
                p.cles[ix[j]].valeur[c] = 0.25 * v[j - 1].value(c) + 0.5 * v[j][c] + 0.25 * v[j + 1].value(c);
    }
}

void decalerCalque(Calque &k, double dt)
{
    k.entree += dt;
    k.sortie += dt;
    k.debut += dt;
    for (Propriete *pr : k.toutesProprietes()) {
        for (ImageCle &cle : pr->cles)
            cle.temps += dt;
        for (Modulateur &m : pr->modulateurs) {
            m.debut += dt;
            if (m.fin >= 0)
                m.fin += dt;
            for (double &x : m.temps_rythme)
                x += dt;
        }
    }
}

void decalerComposition(Composition &c, double dt)
{
    for (Calque &k : c.calques)
        decalerCalque(k, dt);
    for (int i = c.marqueurs.size() - 1; i >= 0; --i) {
        c.marqueurs[i].temps += dt;
        if (c.marqueurs[i].temps < -1e-9)
            c.marqueurs.removeAt(i);
    }
    for (double &x : c.temps_rythme)
        x += dt;
}

QJsonArray marqueursVersJson(QVector<Marqueur> m)
{
    // un marqueur déplacé garde sa place dans la liste : rangés par temps, comme à la lecture
    std::stable_sort(m.begin(), m.end(), [](const Marqueur &x, const Marqueur &y) { return x.temps < y.temps; });
    QJsonArray a;
    for (const Marqueur &x : m) {
        QJsonObject o{{"temps", x.temps}, {"nom", x.nom}, {"couleur", x.couleur.name()}};
        if (x.duree > 0)
            o["duree"] = x.duree;
        a.append(o);
    }
    return a;
}

QVector<Marqueur> marqueursDepuisJson(const QJsonArray &a)
{
    QVector<Marqueur> r;
    for (const QJsonValue &v : a) {
        const QJsonObject o = v.toObject();
        Marqueur x;
        x.temps = o["temps"].toDouble();
        x.duree = std::max(0.0, o["duree"].toDouble());
        x.nom = o["nom"].toString();
        if (const QColor c(o["couleur"].toString()); c.isValid())
            x.couleur = c;
        r.append(x);
    }
    std::stable_sort(r.begin(), r.end(), [](const Marqueur &a, const Marqueur &b) { return a.temps < b.temps; });
    return r;
}

void appliquerVitesse(Propriete &p, int i, Vitesse v)
{
    if (i < 0 || i >= p.cles.size())
        return;
    ImageCle &a = p.cles[i];
    ImageCle *b = i + 1 < p.cles.size() ? &p.cles[i + 1] : nullptr;
    a.interp = Interpolation::Courbe;
    QPointF s, e;
    switch (v) {
    case Vitesse::Lineaire: a.interp = Interpolation::Lineaire; s = {1.0 / 3, 1.0 / 3}; e = {2.0 / 3, 2.0 / 3}; break;
    case Vitesse::Douce: s = {0.42, 0}; e = {0.58, 1}; break;
    case Vitesse::Entree: s = {0.42, 0}; e = {1, 1}; break;       // part doucement
    case Vitesse::Sortie: s = {0, 0}; e = {0.58, 1}; break;       // arrive doucement
    case Vitesse::Rebond: s = {0.34, 1.56}; e = {0.64, 1}; break; // dépasse puis revient
    case Vitesse::Elastique: s = {0.68, -0.6}; e = {0.32, 1.6}; break;
    case Vitesse::Maintien: a.interp = Interpolation::Maintien; return;
    }
    a.sortie = s;
    if (b)
        b->entree = e;
    else
        a.entree = e;
}

// ================================================================== effets et calques
Propriete *Effet::param(const QString &id)
{
    for (Propriete &p : params)
        if (p.id == id)
            return &p;
    return nullptr;
}

const Propriete *Effet::param(const QString &id) const
{
    for (const Propriete &p : params)
        if (p.id == id)
            return &p;
    return nullptr;
}

QVector<Propriete *> Calque::reglagesPoints()
{
    return {&points_revele, &points_doux, &points_visibles, &points_taille, &points_dispersion, &points_finesse, &points_teinte, &points_proche};
}

QVector<const Propriete *> Calque::reglagesPoints() const
{
    return {&points_revele, &points_doux, &points_visibles, &points_taille, &points_dispersion, &points_finesse, &points_teinte, &points_proche};
}

QVector<Propriete *> Calque::proprietes()
{
    QVector<Propriete *> l = {&ancrage, &position, &echelle, &rotation, &opacite};
    if (trois_d || genre == Genre::Camera)
        l << &position_z << &rotation_x << &rotation_y;
    if (genre == Genre::Lumiere) {
        l << &position_z << &intensite;
        if (lumiere != GenreLumiere::Ambiante)
            l << &cible;
        if (lumiere == GenreLumiere::Projecteur)
            l << &cone << &cone_doux;
        if (lumiere == GenreLumiere::Ponctuelle || lumiere == GenreLumiere::Projecteur)
            l << &portee;
        if (ombres && lumiere != GenreLumiere::Ambiante)
            l << &ombre_obscurite << &ombre_douceur;
    }
    if (trois_d && genre != Genre::Camera && genre != Genre::Lumiere)
        l << &brillance << &relief;
    if (genre == Genre::Modele && matiere3d)
        l << &metal << &rugosite;
    if (genre == Genre::Modele && nuage)
        l << reglagesPoints();
    if (!masque_ia.isEmpty())
        l << &masque_ia_marge << &masque_ia_doux;
    if (genre == Genre::Camera) {
        l << &zoom;
        if (vise)
            l << &cible;
        if (profondeur_champ)
            l << &mise_au_point << &ouverture;
    }
    if (genre == Genre::Texte)
        l << &taille_texte << &interlettre;
    if (genre == Genre::Texte && nombre_actif)
        l << &nombre;
    if (genre == Genre::Texte && trace_texte > 0)
        l << &marge_trace;
    if (genre == Genre::Texte && police_variable)
        l << &graisse << &largeur_police;
    if (genre == Genre::Texte && !colonnes.isEmpty())
        l << &ligne_donnees;
    if (genre == Genre::Forme) {
        l << &taille_forme << &epaisseur;
        if (forme == GenreForme::Trace)
            l << &chemin;
        l << &arrondi;
        if (forme == GenreForme::Etoile)
            l << &creux;
        l << &zigzag << &cretes << &tourbillon << &gonfler;
        l << &debut_trace << &fin_trace << &decalage_trace << &tirets;
        if (tirets.animee() || tirets.valeur.value(0) > 0)
            l << &tirets_ecart << &tirets_decalage;
        if (degrade_remplir || degrade_contour)
            l << &angle_degrade;
        if (contour_ext)
            l << &epaisseur_ext;
    }
    if (genre == Genre::Video || genre == Genre::Son || genre == Genre::Composition) {
        l << &volume;
        if (remappage)
            l << &temps;
    }
    if (copies.actif)
        l << copies.proprietes();
    for (Epingle &e : epingles)
        l << &e.position;
    return l;
}

QVector<Propriete *> Duplicateur::proprietes()
{
    QVector<Propriete *> l;
    if (disposition == DispositionCopies::Cercle)
        l << &rayon << &angle;
    else
        l << &espacement;
    l << &rotation << &echelle << &opacite << &delai;
    return l;
}

QVector<Propriete *> AnimTexte::proprietes()
{
    return {&debut, &fin, &decalage, &position, &echelle, &rotation, &opacite, &flou, &couleur, &force_couleur,
            &opacite_remplir, &opacite_contour, &douceur_plein, &douceur_normal, &graisse};
}

QVector<const Propriete *> AnimTexte::proprietes() const
{
    QVector<const Propriete *> r;
    for (Propriete *p : const_cast<AnimTexte *>(this)->proprietes())
        r << p;
    return r;
}

Propriete *AnimTexte::propriete(const QString &id)
{
    for (Propriete *p : proprietes())
        if (p->id == id)
            return p;
    return nullptr;
}

QPainterPath Masque::cheminA(double t) const
{
    QPainterPath c;
    if (!chemin.valeur.isEmpty() || chemin.animee()) {
        Trace tr = decoderTrace(chemin.a(t));
        for (SousTrace &s : tr)
            s.ferme = true;                     // un masque est toujours fermé
        c = cheminTrace(tr);
    } else if (points.size() >= 3) {
        c.addPolygon(QPolygonF(points));
        c.closeSubpath();
    }
    return c;
}

QVector<Propriete *> Calque::toutesProprietes()
{
    QVector<Propriete *> l = proprietes();
    for (Masque &m : masques)
        l << &m.chemin << &m.contour << &m.opacite << &m.expansion;
    for (Effet &e : effets)
        for (Propriete &p : e.params)
            l << &p;
    for (AnimTexte &a : animations_texte)
        l << a.proprietes();
    return l;
}

double Composition::tempsAjuste(double s, double longueur) const
{
    const double a = std::max(0.0, protege_debut), b = std::max(0.0, protege_fin);
    if ((a <= 0 && b <= 0) || longueur <= 0 || std::abs(longueur - duree) < 1e-9)
        return s;
    if (s < a)
        return s;
    if (s >= longueur - b)                       // la fin protégée se termine à la fin du calque
        return duree - (longueur - s);
    const double milieuL = longueur - a - b, milieuD = duree - a - b;
    if (milieuL <= 1e-9)
        return a;
    return a + (s - a) * std::max(0.0, milieuD) / milieuL;
}

Propriete *proprieteParChemin(Calque &k, const QString &id)
{
    if (Propriete *p = k.propriete(id))
        return p;
    const int b = id.indexOf('/');
    if (b > 0) {
        const QString tete = id.left(b), param = id.mid(b + 1);
        if (tete.startsWith(QLatin1String("effet"))) {
            const int i = tete.mid(5).toInt();
            if (i >= 0 && i < k.effets.size())
                return k.effets[i].param(param);
        } else if (tete.startsWith(QLatin1String("anim"))) {
            const int i = tete.mid(4).toInt();
            if (i >= 0 && i < k.animations_texte.size())
                return k.animations_texte[i].propriete(param);
        } else if (tete.startsWith(QLatin1String("masque"))) {
            const int i = tete.mid(6).toInt();
            if (i >= 0 && i < k.masques.size()) {
                Masque &m = k.masques[i];
                if (param == "chemin") return &m.chemin;
                if (param == "contour") return &m.contour;
                if (param == "opacite") return &m.opacite;
                if (param == "expansion") return &m.expansion;
            }
        }
    }
    return nullptr;
}

static QColor *couleurPubliee(Calque &k, const QString &chemin)
{
    return chemin == QLatin1String("couleur")           ? &k.couleur
           : chemin == QLatin1String("couleur2")        ? &k.couleur2
           : chemin == QLatin1String("couleur_contour") ? &k.couleur_contour
                                                        : nullptr;
}

bool publieeCouleur(const QString &chemin)
{
    Calque k;
    return couleurPubliee(k, chemin) != nullptr;
}

bool publieeTexte(const QString &chemin)
{
    return publieeCouleur(chemin) || chemin == QLatin1String("texte") || chemin == QLatin1String("police")
           || chemin == QLatin1String("image") || chemin.startsWith(QLatin1String("champ:"));
}

QJsonValue valeurPubliee(const Composition &c, const Publiee &p)
{
    const Calque *k = c.calque(p.calque);
    if (!k)
        return {};
    if (p.chemin == QLatin1String("texte"))
        return k->texte;
    if (p.chemin == QLatin1String("police"))
        return k->police;
    if (p.chemin.startsWith(QLatin1String("champ:")))
        return k->donnees.value(0).value(k->colonnes.indexOf(p.chemin.mid(6)));
    if (p.chemin == QLatin1String("image"))
        return k->fichier;
    Calque copie = *k;
    if (const QColor *col = couleurPubliee(copie, p.chemin))
        return col->name();
    const Propriete *pr = proprieteParChemin(copie, p.chemin);
    if (!pr)
        return {};
    QJsonArray a;
    for (double v : pr->cles.isEmpty() ? pr->valeur : pr->cles.first().valeur)
        a.append(v);
    return a;
}

Composition avecReglages(const Composition &c, const QJsonObject &reglages)
{
    Composition r = c;
    if (reglages.isEmpty())
        return r;
    for (const Publiee &p : c.publiees) {
        if (!reglages.contains(p.nom))
            continue;
        const QJsonValue v = reglages[p.nom];
        const int i = r.indice(p.calque);
        if (i < 0)
            continue;
        Calque &k = r.calques[i];
        if (p.chemin == QLatin1String("texte")) {
            if (v.isString())
                k.texte = v.toString();
        } else if (p.chemin.startsWith(QLatin1String("champ:"))) {
            const int col = int(k.colonnes.indexOf(p.chemin.mid(6)));
            if (col >= 0 && v.isString()) {
                if (k.donnees.isEmpty())
                    k.donnees.append(QStringList());
                while (k.donnees[0].size() <= col)
                    k.donnees[0].append(QString());
                k.donnees[0][col] = v.toString();
            }
        } else if (p.chemin == QLatin1String("police")) {
            if (!v.toString().isEmpty())
                k.police = v.toString();
        } else if (p.chemin == QLatin1String("image")) {
            if (v.isString() && v.toString() != k.fichier) {
                if (k.place_image.isEmpty()) {
                    QImageReader lecteur(k.fichier);
                    QSize avant = lecteur.size();
                    if (lecteur.transformation() & QImageIOHandler::TransformationRotate90)
                        avant.transpose();
                    k.place_image = avant.isValid() ? avant : QSize(k.largeur, k.hauteur);
                }
                k.fichier = v.toString();
                k.dessins.clear();
                if (k.fichier.isEmpty())            // image retirée
                    k.visible = false;
            }
        } else if (QColor *cible = couleurPubliee(k, p.chemin)) {
            const QColor col(v.toString());
            if (col.isValid())
                *cible = col;
        } else if (Propriete *pr = proprieteParChemin(k, p.chemin); pr && v.isArray()) {
            const QJsonArray a = v.toArray();
            const QVector<double> ref = pr->cles.isEmpty() ? pr->valeur : pr->cles.first().valeur;
            QVector<double> nv(ref.size());
            for (int j = 0; j < ref.size(); ++j)
                nv[j] = j < a.size() ? a[j].toDouble(ref[j]) : ref[j];
            if (pr->cles.isEmpty()) {
                pr->valeur = nv;
            } else {                             // animation gardée : toutes les clés décalées d'autant
                for (ImageCle &cl : pr->cles)
                    for (int j = 0; j < std::min(cl.valeur.size(), nv.size()); ++j)
                        cl.valeur[j] += nv[j] - ref[j];
            }
        }
    }
    return r;
}

double Calque::tempsSource(double t) const
{
    if (remappage)
        return temps.a1(t);
    if (inverse)                        // la partie visible à l'envers : entrée <-> sortie
        // une demi-milliseconde de source avant la limite : l'image qui finit là, jamais une fois sur deux la suivante
        t = entree + sortie - t - 0.05 / std::max(vitesse, 1e-3);
    return (t - debut) * vitesse / 100.0;
}

QVector<const Propriete *> Calque::proprietes() const
{
    QVector<const Propriete *> r;
    for (Propriete *p : const_cast<Calque *>(this)->proprietes())
        r << p;
    return r;
}

Propriete *Calque::propriete(const QString &id)
{
    for (Propriete *p : proprietes())
        if (p->id == id)
            return p;
    return nullptr;
}

int Composition::indice(const QString &idCalque) const
{
    for (int i = 0; i < calques.size(); ++i)
        if (calques[i].id == idCalque)
            return i;
    return -1;
}

const Calque *Composition::calque(const QString &idCalque) const
{
    const int i = indice(idCalque);
    return i < 0 ? nullptr : &calques[i];
}

double Composition::image(double t) const
{
    return std::floor(t * ips + 0.5);
}

Composition *Projet::composition(const QString &id)
{
    for (Composition &c : compositions)
        if (c.id == id)
            return &c;
    return nullptr;
}

const Composition *Projet::composition(const QString &id) const
{
    return const_cast<Projet *>(this)->composition(id);
}

const Media *Projet::media(const QString &fichier) const
{
    for (const Media &m : medias)
        if (m.fichier == fichier)
            return &m;
    return nullptr;
}

QString nouvelId(const QString &prefixe)
{
    return prefixe + QUuid::createUuid().toString(QUuid::Id128).left(10);
}

QString nomGenre(Genre g)
{
    switch (g) {
    case Genre::Couleur: return tr("Couleur unie");
    case Genre::Image: return tr("Image");
    case Genre::Video: return tr("Vidéo");
    case Genre::Son: return tr("Son");
    case Genre::Texte: return tr("Texte");
    case Genre::Forme: return tr("Forme");
    case Genre::Nul: return tr("Objet nul");
    case Genre::Ajustement: return tr("Calque d'effets");
    case Genre::Composition: return tr("Composition");
    case Genre::Camera: return tr("Caméra");
    case Genre::Lumiere: return tr("Lumière");
    case Genre::Modele: return tr("Objet 3D");
    case Genre::Dessin: return tr("Dessin");
    }
    return {};
}

QString nomPropriete(const QString &id)
{
    static const QHash<QString, const char *> noms = {
        {"ancrage", N_("Point d'ancrage")}, {"position", N_("Position")}, {"echelle", N_("Échelle")},
        {"rotation", N_("Rotation")}, {"opacite", N_("Opacité")}, {"taille_texte", N_("Taille du texte")},
        {"interlettre", N_("Espace entre les lettres")}, {"marge_trace", N_("Position sur le tracé")}, {"graisse", N_("Graisse")}, {"ligne_donnees", N_("Ligne des données")}, {"largeur_police", N_("Largeur des lettres")}, {"taille_forme", N_("Taille")}, {"arrondi", N_("Coins arrondis")},
        {"creux", N_("Creux de l'étoile")}, {"epaisseur", N_("Épaisseur du contour")}, {"debut_trace", N_("Début du tracé")},
        {"decalage_trace", N_("Décalage du tracé")}, {"tirets", N_("Tirets : longueur")}, {"tirets_ecart", N_("Tirets : écart")},
        {"tirets_decalage", N_("Tirets : décalage")}, {"nombre", N_("Nombre")},
        {"position_z", N_("Profondeur (Z)")}, {"rotation_x", N_("Rotation X")}, {"rotation_y", N_("Rotation Y")},
        {"intensite", N_("Intensité")}, {"cible", N_("Point visé")}, {"cone", N_("Angle du cône")},
        {"cone_doux", N_("Bord du cône adouci")}, {"portee", N_("Portée")}, {"ombre_obscurite", N_("Obscurité de l'ombre")},
        {"ombre_douceur", N_("Douceur de l'ombre")}, {"brillance", N_("Brillance (reflets)")}, {"metal", N_("Métal")}, {"rugosite", N_("Rugosité")}, {"relief", N_("Épaisseur en volume")},
        {"points_revele", N_("Image révélée")}, {"points_doux", N_("Passage adouci")}, {"points_visibles", N_("Points montrés")},
        {"points_taille", N_("Taille des points")}, {"points_dispersion", N_("Dispersion")}, {"points_finesse", N_("Finesse du mouvement")},
        {"points_teinte", N_("Teinte des points")}, {"points_proche", N_("Cacher devant la caméra")},
        {"chemin", N_("Tracé")}, {"zigzag", N_("Zigzag : taille")}, {"cretes", N_("Zigzag : crêtes")},
        {"tourbillon", N_("Tourbillon")}, {"gonfler", N_("Gonfler / pincer")},
        {"masque_ia_marge", N_("Élargir (+) / resserrer (−) le détourage")}, {"masque_ia_doux", N_("Bord du détourage adouci")},
        {"zoom", N_("Zoom de la caméra")}, {"mise_au_point", N_("Distance nette")}, {"ouverture", N_("Flou hors de la distance nette")}, {"angle_degrade", N_("Angle du dégradé")},
        {"epaisseur_ext", N_("Épaisseur du 2e contour")},
        {"fin_trace", N_("Fin du tracé")}, {"volume", N_("Volume")}, {"temps", N_("Temps de la source")},
        {"copies_espacement", N_("Écart entre les copies")}, {"copies_rayon", N_("Rayon du cercle")},
        {"copies_angle", N_("Place de la première copie")}, {"copies_rotation", N_("Rotation à chaque copie")},
        {"copies_echelle", N_("Échelle à chaque copie")}, {"copies_opacite", N_("Opacité à chaque copie")},
        {"copies_delai", N_("Retard à chaque copie")},
    };
    if (id.startsWith(QLatin1String("epingle")))
        return tr("Épingle %1").arg(id.mid(7));
    const auto i = noms.constFind(id);
    return i == noms.constEnd() ? id : tr(i.value());
}

QString nomParamTexte(const QString &id)
{
    static const QHash<QString, const char *> noms = {
        {"debut", N_("Début de la sélection")}, {"fin", N_("Fin de la sélection")}, {"decalage", N_("Décalage")},
        {"position", N_("Position")}, {"echelle", N_("Échelle")}, {"rotation", N_("Rotation")},
        {"opacite", N_("Opacité")}, {"flou", N_("Flou")}, {"couleur", N_("Couleur")},
        {"force_couleur", N_("Force de la couleur")}, {"opacite_remplir", N_("Opacité du remplissage")},
        {"opacite_contour", N_("Opacité du contour")}, {"graisse", N_("Graisse")},
        {"douceur_plein", N_("Douceur, effet plein")}, {"douceur_normal", N_("Douceur, texte normal")},
    };
    const auto i = noms.constFind(id);
    return i == noms.constEnd() ? id : tr(i.value());
}

namespace {
struct Prereg {
    const char *nom;
    UniteTexte unite;
    OrdreTexte ordre;
    bool machine;                       // machine à écrire : lettre entière, sans adoucir
    double dx, dy, ech, rot, op, flou;  // distances en tailles de texte
    double plein = 0, normal = 0;       // douceur de chaque côté, en %
};
const Prereg PREREGS[] = {
    {N_("Fondu lettre par lettre"), UniteTexte::Lettre, OrdreTexte::Normal, false, 0, 0, 100, 0, 0, 0},
    {N_("Machine à écrire"), UniteTexte::Lettre, OrdreTexte::Normal, true, 0, 0, 100, 0, 0, 0},
    {N_("Lettres qui montent"), UniteTexte::Lettre, OrdreTexte::Normal, false, 0, 0.6, 100, 0, 0, 0},
    {N_("Lettres qui tombent"), UniteTexte::Lettre, OrdreTexte::Normal, false, 0, -0.9, 100, -40, 0, 0},
    {N_("Zoom des lettres"), UniteTexte::Lettre, OrdreTexte::Normal, false, 0, 0, 350, 0, 0, 0},
    {N_("Flou de cinéma"), UniteTexte::Lettre, OrdreTexte::Centre, false, 0, 0, 130, 0, 0, 0.25},
    {N_("Lettres qui tournent"), UniteTexte::Lettre, OrdreTexte::Normal, false, 0, 0, 0, 360, 0, 0},
    {N_("Lettres au hasard"), UniteTexte::Lettre, OrdreTexte::Aleatoire, false, 0, 0, 100, 0, 0, 0},
    {N_("Glissé depuis la gauche"), UniteTexte::Lettre, OrdreTexte::Normal, false, -1.5, 0, 100, 0, 0, 0.08},
    {N_("Mot par mot"), UniteTexte::Mot, OrdreTexte::Normal, false, 0, 0.4, 100, 0, 0, 0},
    {N_("Ligne par ligne"), UniteTexte::Ligne, OrdreTexte::Normal, false, 0, 0.5, 100, 0, 0, 0},
    {N_("Mot par mot, avec élan"), UniteTexte::Mot, OrdreTexte::Normal, false, 0, 1, 100, 0, 0, 0, -50, 100},
};
} // namespace

namespace {

struct ModPrereg {
    const char *propriete;
    GenreModulateur genre;
    double f0, f1;                      // force (1re et 2e composante)
    double frequence;
    FormeOnde forme;
    double phase;
};

struct Comportement {
    const char *nom;
    const char *aide;
    QVector<ModPrereg> mods;
};

const Comportement COMPORTEMENTS[] = {
    {N_("Osciller"), N_("Va et vient de gauche à droite"),
     {{"position", GenreModulateur::Osciller, 80, 0, 0.5, FormeOnde::Sinus, 0}}},
    {N_("Flotter"), N_("Monte et descend doucement, avec un léger tremblement"),
     {{"position", GenreModulateur::Osciller, 0, 20, 0.4, FormeOnde::Sinus, 0},
      {"position", GenreModulateur::Trembler, 6, 6, 0.5, FormeOnde::Sinus, 0}}},
    {N_("Balancer"), N_("Se balance comme un pendule"),
     {{"rotation", GenreModulateur::Osciller, 12, 0, 0.6, FormeOnde::Sinus, 0}}},
    {N_("Battre"), N_("Grossit et rapetisse comme un cœur qui bat"),
     {{"echelle", GenreModulateur::Osciller, 8, 8, 1.2, FormeOnde::Sinus, 0}}},
    {N_("Clignoter"), N_("Apparaît et disparaît à moitié, deux fois par seconde"),
     {{"opacite", GenreModulateur::Osciller, 50, 0, 2, FormeOnde::Carre, 0}}},
    {N_("Trembler"), N_("Bouge un peu au hasard"),
     {{"position", GenreModulateur::Trembler, 15, 15, 3, FormeOnde::Sinus, 0}}},
    {N_("Secousse"), N_("Tremblement fort, comme un choc ou un séisme"),
     {{"position", GenreModulateur::Trembler, 40, 40, 12, FormeOnde::Sinus, 0},
      {"rotation", GenreModulateur::Trembler, 3, 0, 10, FormeOnde::Sinus, 0}}},
    {N_("Tourner"), N_("Tourne sans s'arrêter (un quart de tour par seconde)"),
     {{"rotation", GenreModulateur::Vitesse, 90, 0, 1, FormeOnde::Sinus, 0}}},
    {N_("Dériver"), N_("Glisse lentement vers la droite"),
     {{"position", GenreModulateur::Vitesse, 120, 0, 1, FormeOnde::Sinus, 0}}},
    {N_("Grandir"), N_("Grossit lentement"),
     {{"echelle", GenreModulateur::Vitesse, 15, 15, 1, FormeOnde::Sinus, 0}}},
    {N_("Tomber"), N_("Tombe de plus en plus vite (gravité)"),
     {{"position", GenreModulateur::Acceleration, 0, 1500, 1, FormeOnde::Sinus, 0}}},
    {N_("Lancer"), N_("Part vers le haut et la droite, puis retombe"),
     {{"position", GenreModulateur::Vitesse, 400, -900, 1, FormeOnde::Sinus, 0},
      {"position", GenreModulateur::Acceleration, 0, 1800, 1, FormeOnde::Sinus, 0}}},
};

} // namespace

int nombreComportements()
{
    return int(std::size(COMPORTEMENTS));
}

QString nomComportement(int n)
{
    return tr(COMPORTEMENTS[std::clamp(n, 0, nombreComportements() - 1)].nom);
}

QString aideComportement(int n)
{
    return tr(COMPORTEMENTS[std::clamp(n, 0, nombreComportements() - 1)].aide);
}

QVector<QPair<QString, Modulateur>> comportement(int n, double t0)
{
    const Comportement &c = COMPORTEMENTS[std::clamp(n, 0, nombreComportements() - 1)];
    QVector<QPair<QString, Modulateur>> l;
    for (const ModPrereg &p : c.mods) {
        Modulateur m;
        m.nom = tr(c.nom);
        m.genre = p.genre;
        const QString id = QString::fromLatin1(p.propriete);
        m.force = dimensions(id) >= 2 ? QVector<double>{p.f0, p.f1} : QVector<double>{p.f0};
        m.frequence = p.frequence;
        m.forme = p.forme;
        m.phase = p.phase;
        m.debut = t0;
        l.append({id, m});
    }
    return l;
}

QString nomGenreModulateur(GenreModulateur g)
{
    switch (g) {
    case GenreModulateur::Osciller: return tr(N_("Osciller"));
    case GenreModulateur::Trembler: return tr(N_("Trembler"));
    case GenreModulateur::Vitesse: return tr(N_("Vitesse constante"));
    case GenreModulateur::Acceleration: return tr(N_("Accélération"));
    case GenreModulateur::Rythme: return tr(N_("Au rythme de la musique"));
    }
    return {};
}

int nombrePreregTexte()
{
    return int(std::size(PREREGS));
}

QString nomPreregTexte(int n)
{
    return tr(PREREGS[std::clamp(n, 0, nombrePreregTexte() - 1)].nom);
}

AnimTexte preregTexte(int n, bool entree, double t0, double duree, double taille)
{
    const Prereg &g = PREREGS[std::clamp(n, 0, nombrePreregTexte() - 1)];
    AnimTexte a;
    a.nom = nomPreregTexte(n);
    a.unite = g.unite;
    a.ordre = g.ordre;
    a.graine = 7;
    // l'état « caché » de chaque unité : invisible, décalé, agrandi…
    a.opacite.valeur = {g.op};
    a.position.valeur = {g.dx * taille, g.dy * taille};
    a.echelle.valeur = {g.ech, g.ech};
    a.rotation.valeur = {g.rot};
    a.flou.valeur = {g.flou * taille};
    a.douceur_plein.valeur = {g.plein};
    a.douceur_normal.valeur = {g.normal};
    if (g.machine) {                    // sélection nette qui avance : chaque lettre apparaît d'un coup
        a.forme = FormeSelection::Carre;
        a.entier = true;
        a.doux = false;
        Propriete &p = entree ? a.debut : a.fin;
        p.ajouterCle(t0, {0});
        p.ajouterCle(t0 + duree, {100});
        return a;
    }
    // une rampe de la largeur du texte glisse : les unités passent l'une après l'autre, en se chevauchant
    a.forme = entree ? FormeSelection::Montee : FormeSelection::Descente;
    a.decalage.ajouterCle(t0, {-100});
    a.decalage.ajouterCle(t0 + duree, {100});
    return a;
}

int dimensions(const QString &id)
{
    static const QStringList deux = {"ancrage", "position", "echelle", "taille_forme", "copies_espacement"};
    return deux.contains(id) || id.startsWith(QLatin1String("epingle")) ? 2 : 1;
}

Calque nouveauCalque(Genre g, const Composition &c)
{
    Calque k;
    k.id = nouvelId(QStringLiteral("c"));
    k.genre = g;
    k.nom = nomGenre(g);
    k.entree = 0;
    k.sortie = c.duree;
    k.position.valeur = {c.largeur / 2.0, c.hauteur / 2.0};
    k.largeur = c.largeur;
    k.hauteur = c.hauteur;
    static const QColor etiquettes[] = {{240, 106, 42}, {79, 124, 255}, {167, 139, 250}, {31, 181, 122},
                                        {255, 201, 74}, {232, 54, 111}, {62, 224, 232}};
    static int n = 0;
    k.etiquette = etiquettes[n++ % 7];
    switch (g) {
    case Genre::Couleur:
        k.ancrage.valeur = {c.largeur / 2.0, c.hauteur / 2.0};
        break;
    case Genre::Dessin:
        k.ancrage.valeur = {c.largeur / 2.0, c.hauteur / 2.0};
        k.couleur = QColor(232, 54, 111);
        k.epaisseur_pinceau = std::max(2.0, std::round(c.hauteur / 135.0));
        break;
    case Genre::Lumiere:
        // au-dessus à gauche, devant, tournée vers le centre
        k.couleur = QColor(255, 248, 236);
        k.position.valeur = {c.largeur * 0.3, c.hauteur * 0.15};
        k.position_z.valeur = {-c.largeur * 0.45};
        k.cible.valeur = {c.largeur / 2.0, c.hauteur / 2.0, 0};
        k.portee.valeur = {0};
        break;
    case Genre::Modele:
        // objet 3D : tient dans un carré de 60 % de la hauteur, au centre
        k.trois_d = true;
        k.largeur = k.hauteur = std::max(1, int(std::lround(c.hauteur * 0.6)));
        k.ancrage.valeur = {k.largeur / 2.0, k.hauteur / 2.0};
        break;
    case Genre::Camera: {
        // comme un objectif de 50 mm : un calque à la profondeur 0 garde sa taille
        const double z = c.largeur * 1.38889;
        k.zoom.valeur = {z};
        k.mise_au_point.valeur = {z};
        k.position_z.valeur = {-z};
        break;
    }
    case Genre::Texte:
        k.texte = tr("Votre texte");
        k.nom = k.texte;
        k.couleur = Qt::white;
        break;
    case Genre::Forme:
        k.couleur = QColor(255, 201, 74);
        break;
    default:
        break;
    }
    return k;
}

// ================================================================== JSON
namespace {

QJsonArray nombres(const QVector<double> &v)
{
    QJsonArray a;
    for (double x : v)
        a.append(x);
    return a;
}

QVector<double> nombres(const QJsonValue &j)
{
    QVector<double> v;
    if (j.isArray())
        for (const QJsonValue &x : j.toArray())
            v.append(x.toDouble());
    else if (j.isDouble())
        v.append(j.toDouble());
    return v;
}

QJsonArray points(const QVector<QPointF> &l)
{
    QJsonArray a;
    for (const QPointF &p : l)
        a.append(QJsonArray{p.x(), p.y()});
    return a;
}

QVector<QPointF> points(const QJsonValue &j)
{
    QVector<QPointF> l;
    for (const QJsonValue &p : j.toArray())
        l.append({p.toArray().at(0).toDouble(), p.toArray().at(1).toDouble()});
    return l;
}

const QStringList GENRES_MOD = {"osciller", "trembler", "vitesse", "acceleration", "rythme"};
const QStringList FORMES_ONDE = {"sinus", "triangle", "carre", "dent_de_scie"};

QJsonValue prop(const Propriete &p)
{
    if (!p.animee() && p.expression.isEmpty() && p.modulateurs.isEmpty())
        return nombres(p.valeur);
    QJsonObject o{{"valeur", nombres(p.valeur)}};
    if (!p.modulateurs.isEmpty()) {
        QJsonArray ms;
        for (const Modulateur &m : p.modulateurs) {
            QJsonObject j{{"genre", GENRES_MOD.value(int(m.genre))}, {"force", nombres(m.force)},
                          {"frequence", m.frequence}, {"debut", m.debut}, {"fin", m.fin}};
            if (!m.nom.isEmpty())
                j["nom"] = m.nom;
            if (m.phase != 0)
                j["phase"] = m.phase;
            if (m.forme != FormeOnde::Sinus)
                j["forme"] = FORMES_ONDE.value(int(m.forme));
            if (m.graine != 1)
                j["graine"] = m.graine;
            if (m.montee > 0)
                j["montee"] = m.montee;
            if (!m.actif)
                j["actif"] = false;
            if (m.genre == GenreModulateur::Rythme) {
                j["temps_rythme"] = nombres(m.temps_rythme);
                j["impulsion"] = m.impulsion;
                j["chaque"] = m.chaque;
            }
            ms.append(j);
        }
        o["modulateurs"] = ms;
    }
    QJsonArray cles;
    for (const ImageCle &k : p.cles) {
        QJsonObject c{{"t", k.temps}, {"v", nombres(k.valeur)}};
        if (k.interp != Interpolation::Lineaire)
            c["interp"] = k.interp == Interpolation::Courbe ? "courbe" : "maintien";
        // poignées gardées dès qu'elles ne sont pas celles du linéaire : l'arrivée d'une clé sert à la courbe qui
        // y mène, même si cette clé-ci n'est pas « courbe » (dernière clé d'un rebond)
        auto autre = [](QPointF a, double d) { return std::abs(a.x() - d) > 1e-9 || std::abs(a.y() - d) > 1e-9; };
        if (k.interp == Interpolation::Courbe || autre(k.sortie, 1.0 / 3))
            c["sortie"] = QJsonArray{k.sortie.x(), k.sortie.y()};
        if (k.interp == Interpolation::Courbe || autre(k.entree, 2.0 / 3))
            c["entree"] = QJsonArray{k.entree.x(), k.entree.y()};
        if (!k.tan_entree.isNull())
            c["te"] = QJsonArray{k.tan_entree.x(), k.tan_entree.y()};
        if (!k.tan_sortie.isNull())
            c["ts"] = QJsonArray{k.tan_sortie.x(), k.tan_sortie.y()};
        cles.append(c);
    }
    o["cles"] = cles;
    if (!p.expression.isEmpty())
        o["expression"] = p.expression;
    return o;
}

void prop(Propriete &p, const QJsonValue &j)
{
    if (j.isUndefined() || j.isNull())
        return;
    if (!j.isObject()) {
        const auto v = nombres(j);
        if (!v.isEmpty())
            p.valeur = v;
        return;
    }
    const QJsonObject o = j.toObject();
    if (o.contains("valeur"))
        p.valeur = nombres(o["valeur"]);
    p.expression = o["expression"].toString();
    p.modulateurs.clear();
    for (const QJsonValue &mv : o["modulateurs"].toArray()) {
        const QJsonObject j = mv.toObject();
        Modulateur m;
        m.nom = j["nom"].toString();
        m.genre = GenreModulateur(std::max(0, int(GENRES_MOD.indexOf(j["genre"].toString()))));
        m.force = nombres(j["force"]);
        m.frequence = j["frequence"].toDouble(1);
        m.phase = j["phase"].toDouble();
        m.forme = FormeOnde(std::max(0, int(FORMES_ONDE.indexOf(j["forme"].toString("sinus")))));
        m.graine = j["graine"].toInt(1);
        m.debut = j["debut"].toDouble();
        m.fin = j["fin"].toDouble(-1);
        m.montee = j["montee"].toDouble();
        m.actif = j["actif"].toBool(true);
        m.temps_rythme = nombres(j["temps_rythme"]);
        m.impulsion = j["impulsion"].toDouble(0.3);
        m.chaque = std::max(1, j["chaque"].toInt(1));
        p.modulateurs.append(m);
    }
    p.cles.clear();
    for (const QJsonValue &cv : o["cles"].toArray()) {
        const QJsonObject c = cv.toObject();
        ImageCle k;
        k.temps = c["t"].toDouble();
        k.valeur = nombres(c["v"]);
        const QString i = c["interp"].toString();
        k.interp = i == "courbe" ? Interpolation::Courbe : i == "maintien" ? Interpolation::Maintien
                                                                          : Interpolation::Lineaire;
        if (c.contains("sortie"))
            k.sortie = {c["sortie"].toArray().at(0).toDouble(), c["sortie"].toArray().at(1).toDouble()};
        if (c.contains("entree"))
            k.entree = {c["entree"].toArray().at(0).toDouble(), c["entree"].toArray().at(1).toDouble()};
        if (c.contains("te"))
            k.tan_entree = {c["te"].toArray().at(0).toDouble(), c["te"].toArray().at(1).toDouble()};
        if (c.contains("ts"))
            k.tan_sortie = {c["ts"].toArray().at(0).toDouble(), c["ts"].toArray().at(1).toDouble()};
        p.cles.append(k);
    }
    p.trier();
}

const QStringList GENRES = {"couleur", "image", "video", "son", "texte", "forme", "nul", "ajustement", "composition",
                            "camera", "dessin", "lumiere", "modele"};
const QStringList LUMIERES = {"ponctuelle", "projecteur", "parallele", "ambiante"};
const QStringList FUSIONS = {"normal", "produit", "ecran", "incrustation", "addition", "difference", "eclaircir",
                             "assombrir", "lumiere"};
const QStringList CACHES = {"aucun", "alpha", "alpha_inverse", "luminance", "luminance_inverse"};
const QStringList FORMES = {"rectangle", "ellipse", "polygone", "etoile", "trace"};

QString couleur(const QColor &c)
{
    return c.name(c.alpha() < 255 ? QColor::HexArgb : QColor::HexRgb);
}

// calque de dessin, ou peinture sur un calque vidéo / image
QJsonObject jsonDessin(const Calque &k)
{
    QJsonArray images;
    for (const ImageDessin &d : k.dessins) {
        QJsonArray traits;
        for (const Trait &tr : d.traits) {
            QJsonArray pts;
            for (const QPointF &q : tr.points)
                pts << std::round(q.x() * 10) / 10 << std::round(q.y() * 10) / 10;
            QJsonObject j{{"points", pts}, {"epaisseur", tr.epaisseur}};
            if (tr.douceur > 0)
                j["douceur"] = tr.douceur;
            if (tr.clone)
                j["clone"] = QJsonArray{tr.decalage.x(), tr.decalage.y(), tr.decalage_temps};
            else if (tr.gomme)
                j["gomme"] = true;
            else
                j["couleur"] = couleur(tr.couleur);
            traits << j;
        }
        images << QJsonObject{{"temps", d.temps}, {"traits", traits}};
    }
    QJsonObject x{{"images", images}, {"couleur", couleur(k.couleur)}, {"epaisseur", k.epaisseur_pinceau},
                  {"gomme", k.gomme}, {"pelures", k.pelures}};
    if (k.tampon)
        x["tampon"] = true;
    if (k.douceur_pinceau > 0)
        x["douceur"] = k.douceur_pinceau;
    x["source"] = QJsonArray{k.tampon_decalage.x(), k.tampon_decalage.y(), k.tampon_temps};
    if (k.peindre)
        x["peindre"] = true;
    return x;
}

QJsonObject calqueJson(const Calque &k)
{
    QJsonObject o{{"id", k.id}, {"nom", k.nom}, {"genre", GENRES[int(k.genre)]}, {"debut", k.debut},
                  {"entree", k.entree}, {"sortie", k.sortie}, {"etiquette", couleur(k.etiquette)}};
    if (!k.parent.isEmpty()) o["parent"] = k.parent;
    if (!k.reglages.isEmpty()) o["reglages"] = k.reglages;
    if (!k.visible) o["visible"] = false;
    if (!k.son) o["son"] = false;
    if (k.solo) o["solo"] = true;
    if (k.verrou) o["verrou"] = true;
    if (k.flou_mouvement) o["flou_mouvement"] = true;
    if (k.orienter_trajet) o["orienter_trajet"] = true;
    if (k.copies.actif) {
        Duplicateur &d = const_cast<Duplicateur &>(k.copies);
        QJsonObject x{{"disposition", QStringList{"ligne", "grille", "cercle"}.value(int(d.disposition))},
                      {"nombre", d.nombre}, {"colonnes", d.colonnes}, {"lignes", d.lignes}, {"orienter", d.orienter},
                      {"premiere_dessus", d.premiere_dessus}};
        for (Propriete *q : {&d.espacement, &d.rayon, &d.angle, &d.rotation, &d.echelle, &d.opacite, &d.delai})
            x[q->id.mid(7)] = prop(*q);
        o["copies"] = x;
    }
    if (k.fusion != Fusion::Normal) o["fusion"] = FUSIONS[int(k.fusion)];
    if (k.cache != Cache::Aucun) o["cache"] = CACHES[int(k.cache)];
    QJsonObject t;
    for (const Propriete *p : {&k.ancrage, &k.position, &k.echelle, &k.rotation, &k.opacite})
        t[p->id] = prop(*p);
    o["transformation"] = t;
    if (k.genre == Genre::Lumiere) {
        QJsonObject x{{"genre", LUMIERES[int(k.lumiere)]}, {"ombres", k.ombres}};
        for (const Propriete *p : {&k.intensite, &k.cible, &k.cone, &k.cone_doux, &k.portee, &k.ombre_obscurite, &k.ombre_douceur})
            x[p->id] = prop(*p);
        o["lumiere"] = x;
        o["couleur"] = couleur(k.couleur);
    }
    if (k.trois_d && (!k.recoit_lumiere || k.projette_ombres || !k.recoit_ombres || k.brillance.animee() || k.brillance.valeur.value(0) != 0))
        o["materiau"] = QJsonObject{{"recoit_lumiere", k.recoit_lumiere}, {"projette_ombres", k.projette_ombres},
                                    {"recoit_ombres", k.recoit_ombres}, {"brillance", prop(k.brillance)}};
    if (k.trois_d && (k.relief.animee() || k.relief.valeur.value(0) != 0 || k.couleur_relief.isValid())) {
        QJsonObject x{{"profondeur", prop(k.relief)}};
        if (k.couleur_relief.isValid())
            x["couleur"] = couleur(k.couleur_relief);
        o["relief"] = x;
    }
    if (k.genre == Genre::Modele && k.fichier.startsWith(QLatin1String("forme3d:")))
        o["couleur"] = couleur(k.couleur);
    if (k.genre == Genre::Modele && k.matiere3d)
        o["matiere3d"] = QJsonObject{{"metal", prop(k.metal)}, {"rugosite", prop(k.rugosite)}};
    if (k.genre == Genre::Modele && k.anim3d >= 0)
        o["animation3d"] = QJsonObject{{"numero", k.anim3d}, {"boucle", k.anim3d_boucle}, {"vitesse", k.anim3d_vitesse},
                                       {"decalage", k.anim3d_decalage}};
    if (k.genre == Genre::Modele && k.nuage) {
        QJsonObject x{{"sens", k.points_sens}, {"vitesse", k.points_vitesse}, {"couleur", couleur(k.points_couleur)}};
        for (const Propriete *p : k.reglagesPoints())
            x[p->id] = prop(*p);
        o["points"] = x;
    }
    if (!k.retouche_ia.isEmpty())
        o["efface_ia"] = k.retouche_ia;
    if (!k.masque_ia.isEmpty())
        o["detourage_ia"] = QJsonObject{{"fichier", k.masque_ia}, {"inverse", k.masque_ia_inverse},
                                        {"marge", prop(k.masque_ia_marge)}, {"doux", prop(k.masque_ia_doux)}};
    if (k.trois_d || k.genre == Genre::Camera || k.genre == Genre::Lumiere) {
        QJsonObject x{{"actif", k.trois_d}};
        for (const Propriete *p : {&k.position_z, &k.rotation_x, &k.rotation_y})
            x[p->id] = prop(*p);
        if (k.genre == Genre::Camera) {
            x["zoom"] = prop(k.zoom);
            x["profondeur_champ"] = k.profondeur_champ;
            if (k.vise)
                x["cible"] = prop(k.cible);
            x["mise_au_point"] = prop(k.mise_au_point);
            x["ouverture"] = prop(k.ouverture);
        }
        o["3d"] = x;
    }
    if (!k.fichier.isEmpty()) o["fichier"] = k.fichier;
    if (k.genre == Genre::Video || k.genre == Genre::Son || k.genre == Genre::Composition) {
        o["volume"] = prop(k.volume);
        if (std::abs(k.vitesse - 100) > 1e-9) o["vitesse"] = k.vitesse;
        if (k.inverse) o["inverse"] = true;
        if (k.remappage) {
            o["remappage"] = true;
            o["temps"] = prop(k.temps);
        }
    }
    if (k.genre == Genre::Video || k.genre == Genre::Image || k.genre == Genre::Modele) {
        o["largeur"] = k.largeur;
        o["hauteur"] = k.hauteur;
    }
    switch (k.genre) {
    case Genre::Couleur:
        o["couleur"] = couleur(k.couleur);
        o["largeur"] = k.largeur;
        o["hauteur"] = k.hauteur;
        break;
    case Genre::Texte:
        o["texte"] = QJsonObject{{"texte", k.texte}, {"police", k.police}, {"taille", prop(k.taille_texte)},
                                 {"gras", k.gras}, {"italique", k.italique}, {"alignement", k.alignement},
                                 {"interlettre", prop(k.interlettre)}, {"couleur", couleur(k.couleur)},
                                 {"contour", k.contourner}, {"couleur_contour", couleur(k.couleur_contour)},
                                 {"epaisseur", prop(k.epaisseur)}};
        if (k.nombre_actif) {
            QJsonObject x = o["texte"].toObject();
            x["nombre"] = QJsonObject{{"valeur", prop(k.nombre)}, {"format", k.nombre_format}, {"arrondi", k.nombre_arrondi},
                                      {"decimales", k.nombre_decimales}, {"chiffres", k.nombre_chiffres}, {"virgule", k.nombre_virgule}};
            o["texte"] = x;
        }
        if (k.largeur_max > 0) {
            QJsonObject x = o["texte"].toObject();
            x["largeur_max"] = k.largeur_max;
            o["texte"] = x;
        }
        if (k.texte_vertical) {
            QJsonObject x = o["texte"].toObject();
            x["vertical"] = true;
            o["texte"] = x;
        }
        if (k.trace_texte > 0) {
            QJsonObject x = o["texte"].toObject();
            x["trace"] = k.trace_texte;
            x["trace_inverse"] = k.trace_inverse;
            x["marge_trace"] = prop(k.marge_trace);
            o["texte"] = x;
        }
        if (!k.colonnes.isEmpty()) {
            QJsonObject x = o["texte"].toObject();
            QJsonArray lignes;
            for (const QStringList &l : k.donnees)
                lignes.append(QJsonArray::fromStringList(l));
            x["donnees"] = QJsonObject{{"colonnes", QJsonArray::fromStringList(k.colonnes)}, {"lignes", lignes}};
            x["ligne"] = prop(k.ligne_donnees);
            o["texte"] = x;
        }
        if (k.police_variable) {
            QJsonObject x = o["texte"].toObject();
            x["variable"] = true;
            x["graisse"] = prop(k.graisse);
            x["largeur"] = prop(k.largeur_police);
            o["texte"] = x;
        }
        break;
    case Genre::Dessin:
        o["dessin"] = jsonDessin(k);
        break;
    default:
        break;
    }
    if (k.genre != Genre::Dessin && (k.peindre || !k.dessins.isEmpty()))
        o["dessin"] = jsonDessin(k);
    switch (k.genre) {
    case Genre::Forme:
        o["forme"] = QJsonObject{{"genre", FORMES[int(k.forme)]}, {"taille", prop(k.taille_forme)},
                                 {"arrondi", prop(k.arrondi)}, {"cotes", k.cotes}, {"creux", prop(k.creux)},
                                 {"chemin", prop(k.chemin)}, {"remplir", k.remplir}, {"couleur", couleur(k.couleur)},
                                 {"zigzag", prop(k.zigzag)}, {"cretes", prop(k.cretes)}, {"zigzag_lisse", k.zigzag_lisse},
                                 {"tourbillon", prop(k.tourbillon)}, {"gonfler", prop(k.gonfler)}, {"fusion_traces", k.fusion_traces},
                                 {"contour", k.contourner}, {"couleur_contour", couleur(k.couleur_contour)},
                                 {"epaisseur", prop(k.epaisseur)}, {"debut_trace", prop(k.debut_trace)},
                                 {"fin_trace", prop(k.fin_trace)}, {"decalage_trace", prop(k.decalage_trace)},
                                 {"degrade_remplir", k.degrade_remplir}, {"degrade_contour", k.degrade_contour},
                                 {"couleur2", couleur(k.couleur2)}, {"couleur_contour2", couleur(k.couleur_contour2)},
                                 {"angle_degrade", prop(k.angle_degrade)}, {"contour_ext", k.contour_ext},
                                 {"couleur_ext", couleur(k.couleur_ext)}, {"epaisseur_ext", prop(k.epaisseur_ext)}};
        if (k.tirets.animee() || k.tirets.valeur.value(0) > 0) {
            QJsonObject x = o["forme"].toObject();
            x["tirets"] = QJsonObject{{"longueur", prop(k.tirets)}, {"ecart", prop(k.tirets_ecart)},
                                      {"decalage", prop(k.tirets_decalage)}, {"ronds", k.tirets_ronds}};
            o["forme"] = x;
        }
        break;
    default:
        break;
    }
    if (!k.masques.isEmpty()) {
        QJsonArray a;
        for (const Masque &m : k.masques)
            a.append(QJsonObject{{"nom", m.nom}, {"chemin", prop(m.chemin)}, {"inverse", m.inverse},
                                 {"mode", int(m.mode)}, {"contour", prop(m.contour)}, {"opacite", prop(m.opacite)},
                                 {"expansion", prop(m.expansion)}});
        o["masques"] = a;
    }
    if (!k.epingles.isEmpty()) {
        QJsonArray a;
        for (const Epingle &e : k.epingles)
            a.append(QJsonObject{{"repos", QJsonArray{e.repos.x(), e.repos.y()}}, {"position", prop(e.position)},
                                 {"id", e.position.id}, {"parent", e.parent}});
        o["epingles"] = a;
    }
    if (!k.marqueurs.isEmpty())
        o["marqueurs"] = marqueursVersJson(k.marqueurs);
    if (!k.animations_texte.isEmpty()) {
        QJsonArray a;
        for (const AnimTexte &x : k.animations_texte) {
            QJsonObject o2{{"nom", x.nom}, {"actif", x.actif}, {"unite", int(x.unite)}, {"forme", int(x.forme)},
                           {"ordre", int(x.ordre)}, {"graine", x.graine}, {"doux", x.doux}, {"entier", x.entier}};
            if (!x.expression.isEmpty())
                o2["expression"] = x.expression;
            for (const Propriete *p : x.proprietes())
                o2[p->id] = prop(*p);
            a.append(o2);
        }
        o["animations_texte"] = a;
    }
    if (!k.effets.isEmpty()) {
        QJsonArray a;
        for (const Effet &e : k.effets) {
            QJsonObject p;
            for (const Propriete &x : e.params)
                p[x.id] = prop(x);
            QJsonObject x{{"type", e.type}, {"actif", e.actif}, {"params", p}};
            if (!e.fichier.isEmpty())
                x["fichier"] = e.fichier;
            a.append(x);
        }
        o["effets"] = a;
    }
    return o;
}

Calque calqueDepuis(const QJsonObject &o)
{
    Calque k;
    k.id = o["id"].toString();
    k.nom = o["nom"].toString();
    k.genre = Genre(std::max(0, int(GENRES.indexOf(o["genre"].toString()))));
    k.parent = o["parent"].toString();
    k.reglages = o["reglages"].toObject();
    k.debut = o["debut"].toDouble();
    k.entree = o["entree"].toDouble();
    k.sortie = o["sortie"].toDouble(10);
    k.visible = o["visible"].toBool(true);
    k.son = o["son"].toBool(true);
    k.solo = o["solo"].toBool();
    k.verrou = o["verrou"].toBool();
    k.flou_mouvement = o["flou_mouvement"].toBool();
    k.orienter_trajet = o["orienter_trajet"].toBool();
    if (o.contains("3d")) {
        const QJsonObject x = o["3d"].toObject();
        k.trois_d = x["actif"].toBool();
        for (Propriete *p : {&k.position_z, &k.rotation_x, &k.rotation_y, &k.zoom, &k.mise_au_point, &k.ouverture})
            if (x.contains(p->id))
                prop(*p, x[p->id]);
        k.profondeur_champ = x["profondeur_champ"].toBool();
        if (x.contains("cible")) {
            k.vise = true;
            prop(k.cible, x["cible"]);
        }
    }
    if (o.contains("lumiere")) {
        const QJsonObject x = o["lumiere"].toObject();
        k.lumiere = GenreLumiere(std::max(0, int(LUMIERES.indexOf(x["genre"].toString()))));
        k.ombres = x["ombres"].toBool(true);
        for (Propriete *p : {&k.intensite, &k.cible, &k.cone, &k.cone_doux, &k.portee, &k.ombre_obscurite, &k.ombre_douceur})
            if (x.contains(p->id))
                prop(*p, x[p->id]);
    }
    k.retouche_ia = o["efface_ia"].toString();
    if (o.contains("detourage_ia")) {
        const QJsonObject x = o["detourage_ia"].toObject();
        k.masque_ia = x["fichier"].toString();
        k.masque_ia_inverse = x["inverse"].toBool();
        if (x.contains("marge"))
            prop(k.masque_ia_marge, x["marge"]);
        if (x.contains("doux"))
            prop(k.masque_ia_doux, x["doux"]);
    }
    if (o.contains("relief")) {
        const QJsonObject x = o["relief"].toObject();
        prop(k.relief, x["profondeur"]);
        if (x.contains("couleur"))
            k.couleur_relief = QColor(x["couleur"].toString());
    }
    if (o.contains("matiere3d")) {
        const QJsonObject x = o["matiere3d"].toObject();
        k.matiere3d = true;
        if (x.contains("metal"))
            prop(k.metal, x["metal"]);
        if (x.contains("rugosite"))
            prop(k.rugosite, x["rugosite"]);
    }
    if (o.contains("animation3d")) {
        const QJsonObject x = o["animation3d"].toObject();
        k.anim3d = std::max(-1, x["numero"].toInt(-1));
        k.anim3d_boucle = x["boucle"].toBool(true);
        k.anim3d_vitesse = std::clamp(x["vitesse"].toDouble(100), -1000.0, 1000.0);
        k.anim3d_decalage = std::clamp(x["decalage"].toDouble(0), -100000.0, 100000.0);
    }
    if (o.contains("points")) {
        const QJsonObject x = o["points"].toObject();
        k.nuage = true;
        k.points_sens = std::clamp(x["sens"].toInt(1), 0, 3);
        k.points_vitesse = std::clamp(x["vitesse"].toDouble(20), 0.0, 1000.0);
        k.points_couleur = QColor(x["couleur"].toString("#78c8ff"));
        for (Propriete *p : k.reglagesPoints())
            if (x.contains(p->id))
                prop(*p, x[p->id]);
    }
    if (o.contains("materiau")) {
        const QJsonObject x = o["materiau"].toObject();
        k.recoit_lumiere = x["recoit_lumiere"].toBool(true);
        k.projette_ombres = x["projette_ombres"].toBool();
        k.recoit_ombres = x["recoit_ombres"].toBool(true);
        if (x.contains("brillance"))
            prop(k.brillance, x["brillance"]);
    }
    if (o.contains("copies")) {
        const QJsonObject x = o["copies"].toObject();
        Duplicateur &d = k.copies;
        d.actif = true;
        d.disposition = DispositionCopies(std::max(0, int(QStringList{"ligne", "grille", "cercle"}.indexOf(x["disposition"].toString()))));
        d.nombre = std::clamp(x["nombre"].toInt(5), 1, 1000);
        d.colonnes = std::clamp(x["colonnes"].toInt(4), 1, 100);
        d.lignes = std::clamp(x["lignes"].toInt(3), 1, 100);
        d.orienter = x["orienter"].toBool(true);
        d.premiere_dessus = x["premiere_dessus"].toBool(true);
        for (Propriete *q : {&d.espacement, &d.rayon, &d.angle, &d.rotation, &d.echelle, &d.opacite, &d.delai})
            prop(*q, x[q->id.mid(7)]);
    }
    k.fusion = Fusion(std::max(0, int(FUSIONS.indexOf(o["fusion"].toString("normal")))));
    k.cache = Cache(std::max(0, int(CACHES.indexOf(o["cache"].toString("aucun")))));
    k.etiquette = QColor(o["etiquette"].toString("#f06a2a"));
    const QJsonObject t = o["transformation"].toObject();
    for (Propriete *p : {&k.ancrage, &k.position, &k.echelle, &k.rotation, &k.opacite})
        prop(*p, t[p->id]);
    k.fichier = o["fichier"].toString();
    if (o.contains("couleur")) k.couleur = QColor(o["couleur"].toString());
    k.largeur = o["largeur"].toInt(k.largeur);
    k.hauteur = o["hauteur"].toInt(k.hauteur);
    if (o.contains("volume"))
        prop(k.volume, o["volume"]);
    k.vitesse = std::clamp(o["vitesse"].toDouble(100), 1.0, 100000.0);
    k.inverse = o["inverse"].toBool();
    k.remappage = o["remappage"].toBool();
    if (o.contains("temps"))
        prop(k.temps, o["temps"]);
    if (o.contains("texte")) {
        const QJsonObject x = o["texte"].toObject();
        k.texte = x["texte"].toString();
        k.police = x["police"].toString(k.police);
        prop(k.taille_texte, x["taille"]);
        k.gras = x["gras"].toBool(true);
        k.italique = x["italique"].toBool();
        k.alignement = x["alignement"].toInt(1);
        k.texte_vertical = x["vertical"].toBool();
        k.largeur_max = std::max(0.0, x["largeur_max"].toDouble());
        if (const QJsonObject n = x["nombre"].toObject(); !n.isEmpty()) {
            k.nombre_actif = true;
            prop(k.nombre, n["valeur"]);
            k.nombre_format = std::clamp(n["format"].toInt(), 0, 2);
            k.nombre_arrondi = std::clamp(n["arrondi"].toInt(), 0, 2);
            k.nombre_decimales = std::clamp(n["decimales"].toInt(), 0, 6);
            k.nombre_chiffres = std::clamp(n["chiffres"].toInt(1), 1, 12);
            k.nombre_virgule = n["virgule"].toString(QStringLiteral(",")).left(1);
        }
        prop(k.interlettre, x["interlettre"]);
        k.trace_texte = std::max(0, x["trace"].toInt());
        k.trace_inverse = x["trace_inverse"].toBool();
        prop(k.marge_trace, x["marge_trace"]);
        k.police_variable = x["variable"].toBool();
        if (x.contains("donnees")) {
            const QJsonObject dn = x["donnees"].toObject();
            for (const QJsonValue &c : dn["colonnes"].toArray())
                k.colonnes << c.toString();
            for (const QJsonValue &l : dn["lignes"].toArray()) {
                QStringList ligne;
                for (const QJsonValue &c : l.toArray())
                    ligne << c.toString();
                k.donnees << ligne;
            }
            prop(k.ligne_donnees, x["ligne"]);
        }
        if (x.contains("graisse"))
            prop(k.graisse, x["graisse"]);
        if (x.contains("largeur"))
            prop(k.largeur_police, x["largeur"]);
        k.couleur = QColor(x["couleur"].toString("#ffffff"));
        k.contourner = x["contour"].toBool();
        k.couleur_contour = QColor(x["couleur_contour"].toString("#ffffff"));
        prop(k.epaisseur, x["epaisseur"]);
    }
    if (o.contains("dessin")) {
        const QJsonObject x = o["dessin"].toObject();
        k.couleur = QColor(x["couleur"].toString("#e8366f"));
        k.epaisseur_pinceau = x["epaisseur"].toDouble(8);
        k.gomme = x["gomme"].toBool();
        k.tampon = x["tampon"].toBool();
        k.douceur_pinceau = x["douceur"].toDouble();
        k.peindre = x["peindre"].toBool();
        if (const QJsonArray so = x["source"].toArray(); so.size() >= 3) {
            k.tampon_decalage = {so[0].toDouble(), so[1].toDouble()};
            k.tampon_temps = so[2].toDouble();
        }
        k.pelures = x["pelures"].toBool(true);
        for (const QJsonValue &vi : x["images"].toArray()) {
            ImageDessin d;
            d.temps = vi["temps"].toDouble();
            for (const QJsonValue &vt : vi["traits"].toArray()) {
                Trait tr;
                const QJsonArray pts = vt["points"].toArray();
                for (int i = 0; i + 1 < pts.size(); i += 2)
                    tr.points << QPointF(pts[i].toDouble(), pts[i + 1].toDouble());
                tr.epaisseur = vt["epaisseur"].toDouble(8);
                tr.gomme = vt["gomme"].toBool();
                tr.douceur = vt["douceur"].toDouble();
                if (const QJsonArray cl = vt["clone"].toArray(); cl.size() >= 3) {
                    tr.clone = true;
                    tr.decalage = {cl[0].toDouble(), cl[1].toDouble()};
                    tr.decalage_temps = cl[2].toDouble();
                }
                tr.couleur = QColor(vt["couleur"].toString("#ffffff"));
                d.traits << tr;
            }
            k.dessins << d;
        }
    }
    if (o.contains("forme")) {
        const QJsonObject x = o["forme"].toObject();
        k.forme = GenreForme(std::max(0, int(FORMES.indexOf(x["genre"].toString()))));
        prop(k.taille_forme, x["taille"]);
        prop(k.arrondi, x["arrondi"]);
        k.cotes = x["cotes"].toInt(5);
        prop(k.creux, x["creux"]);
        k.trace = points(x["trace"]);
        prop(k.chemin, x["chemin"]);
        if (k.chemin.valeur.isEmpty() && !k.chemin.animee() && k.trace.size() >= 2)   // ancienne forme « Trace »
            k.chemin.valeur = encoderTrace(traceDepuisPolygone(k.trace, false));
        k.trace.clear();
        prop(k.zigzag, x["zigzag"]);
        prop(k.cretes, x["cretes"]);
        k.zigzag_lisse = x["zigzag_lisse"].toBool();
        prop(k.tourbillon, x["tourbillon"]);
        prop(k.gonfler, x["gonfler"]);
        k.fusion_traces = std::clamp(x["fusion_traces"].toInt(), 0, 4);
        k.remplir = x["remplir"].toBool(true);
        k.couleur = QColor(x["couleur"].toString("#ffc94a"));
        k.contourner = x["contour"].toBool();
        k.couleur_contour = QColor(x["couleur_contour"].toString("#ffffff"));
        prop(k.epaisseur, x["epaisseur"]);
        prop(k.debut_trace, x["debut_trace"]);
        prop(k.fin_trace, x["fin_trace"]);
        prop(k.decalage_trace, x["decalage_trace"]);
        if (const QJsonObject y = x["tirets"].toObject(); !y.isEmpty()) {
            prop(k.tirets, y["longueur"]);
            prop(k.tirets_ecart, y["ecart"]);
            prop(k.tirets_decalage, y["decalage"]);
            k.tirets_ronds = y["ronds"].toBool();
        }
        k.degrade_remplir = x["degrade_remplir"].toInt();
        k.degrade_contour = x["degrade_contour"].toInt();
        k.couleur2 = QColor(x["couleur2"].toString("#4f7cff"));
        k.couleur_contour2 = QColor(x["couleur_contour2"].toString("#a78bfa"));
        prop(k.angle_degrade, x["angle_degrade"]);
        k.contour_ext = x["contour_ext"].toBool();
        k.couleur_ext = QColor(x["couleur_ext"].toString("#14141e"));
        prop(k.epaisseur_ext, x["epaisseur_ext"]);
    }
    for (const QJsonValue &mv : o["masques"].toArray()) {
        const QJsonObject m = mv.toObject();
        Masque x;
        x.nom = m["nom"].toString();
        x.points = points(m["points"]);
        prop(x.chemin, m["chemin"]);
        if (x.chemin.valeur.isEmpty() && !x.chemin.animee() && x.points.size() >= 3)   // ancien masque : polygone
            x.chemin.valeur = encoderTrace(traceDepuisPolygone(x.points, true));
        x.points.clear();
        x.inverse = m["inverse"].toBool();
        x.mode = Masque::Mode(m["mode"].toInt());
        x.contour = {QStringLiteral("contour"), {0}};
        x.opacite = {QStringLiteral("opacite"), {100}};
        x.expansion = {QStringLiteral("expansion"), {0}};
        prop(x.contour, m["contour"]);
        prop(x.opacite, m["opacite"]);
        prop(x.expansion, m["expansion"]);
        k.masques.append(x);
    }
    for (const QJsonValue &ev : o["epingles"].toArray()) {
        const QJsonObject e = ev.toObject();
        Epingle x;
        const QJsonArray rp = e["repos"].toArray();
        x.repos = QPointF(rp.at(0).toDouble(), rp.at(1).toDouble());
        x.position = {e["id"].toString(QStringLiteral("epingle%1").arg(k.epingles.size() + 1)), {x.repos.x(), x.repos.y()}};
        prop(x.position, e["position"]);
        x.parent = e["parent"].toString();
        k.epingles.append(x);
    }
    k.marqueurs = marqueursDepuisJson(o["marqueurs"].toArray());
    for (const QJsonValue &av : o["animations_texte"].toArray()) {
        const QJsonObject a = av.toObject();
        AnimTexte x;
        x.nom = a["nom"].toString();
        x.actif = a["actif"].toBool(true);
        x.unite = UniteTexte(std::clamp(a["unite"].toInt(), 0, 2));
        x.forme = FormeSelection(std::clamp(a["forme"].toInt(), 0, 5));
        x.expression = a["expression"].toString();
        x.ordre = OrdreTexte(std::clamp(a["ordre"].toInt(), 0, 3));
        x.graine = a["graine"].toInt(1);
        x.doux = a["doux"].toBool(true);
        x.entier = a["entier"].toBool();
        for (Propriete *p : x.proprietes())
            if (a.contains(p->id))
                prop(*p, a[p->id]);
        k.animations_texte.append(x);
    }
    for (const QJsonValue &ev : o["effets"].toArray()) {
        const QJsonObject e = ev.toObject();
        Effet x;
        x.type = e["type"].toString();
        x.actif = e["actif"].toBool(true);
        x.fichier = e["fichier"].toString();
        const QJsonObject p = e["params"].toObject();
        for (auto i = p.begin(); i != p.end(); ++i) {
            Propriete pr;
            pr.id = i.key();
            prop(pr, i.value());
            x.params.append(pr);
        }
        if (const DescriptionEffet *de = descriptionEffet(x.type)) {
            // le fichier range les réglages par ordre alphabétique : remettre l'ordre du catalogue
            QVector<Propriete> range;
            for (const DescriptionParam &dp : de->params) {
                if (const Propriete *q = x.param(dp.id))
                    range.append(*q);
                else if (dp.id == QLatin1String("bords") || dp.id == QLatin1String("inclinaison"))   // ajoutés après : comme avant
                    range.append({dp.id, dp.defaut});
            }
            for (const Propriete &q : std::as_const(x.params))
                if (std::none_of(range.cbegin(), range.cend(), [&](const Propriete &r) { return r.id == q.id; }))
                    range.append(q);
            x.params = range;
        }
        k.effets.append(x);
    }
    return k;
}

} // namespace

QJsonObject Projet::versJson() const
{
    QJsonArray comps;
    for (const Composition &c : compositions) {
        QJsonArray calques;
        for (const Calque &k : c.calques)
            calques.append(calqueJson(k));
        QJsonObject co{{"id", c.id}, {"nom", c.nom}, {"largeur", c.largeur}, {"hauteur", c.hauteur},
                       {"ips", c.ips}, {"duree", c.duree}, {"fond", couleur(c.fond)}, {"calques", calques}};
        if (c.profondeur != 8)
            co["profondeur"] = c.profondeur;
        if (!c.publiees.isEmpty()) {
            QJsonArray pub;
            for (const Publiee &p : c.publiees)   // la valeur actuelle est écrite aussi (lue par Pixane Video)
                pub.append(QJsonObject{{"nom", p.nom}, {"calque", p.calque}, {"chemin", p.chemin},
                                       {"valeur", valeurPubliee(c, p)}});
            co["publiees"] = pub;
        }
        if (c.protege_debut > 0) co["protege_debut"] = c.protege_debut;
        if (!c.env3d.isEmpty())
            co["environnement3d"] = QJsonObject{{"image", c.env3d}, {"rotation", c.env3d_rotation}, {"intensite", c.env3d_intensite}, {"fond", c.env3d_fond}};
        if (!c.temps_rythme.isEmpty()) co["rythme"] = QJsonObject{{"bpm", c.bpm}, {"temps", nombres(c.temps_rythme)}};
        if (c.protege_fin > 0) co["protege_fin"] = c.protege_fin;
        if (!c.marqueurs.isEmpty()) co["marqueurs"] = marqueursVersJson(c.marqueurs);
        if (!c.dossier.isEmpty()) co["dossier"] = c.dossier;
        if (!c.reperes_v.isEmpty()) co["reperes_v"] = nombres(c.reperes_v);
        if (!c.reperes_h.isEmpty()) co["reperes_h"] = nombres(c.reperes_h);
        if (c.aZone()) co["zone"] = QJsonArray{c.zone_debut, c.zone_fin};
        comps.append(co);
    }
    QJsonArray meds;
    for (const Media &m : medias) {
        QJsonObject mo{{"id", m.id}, {"fichier", m.fichier}, {"nom", m.nom}, {"largeur", m.largeur},
                       {"hauteur", m.hauteur}, {"duree", m.duree}, {"ips", m.ips}, {"audio", m.audio}};
        if (!m.dossier.isEmpty()) mo["dossier"] = m.dossier;
        meds.append(mo);
    }
    QJsonObject o{{"logiciel", "Pixane Motion"}, {"format", VERSION_FORMAT}, {"active", active},
                  {"compositions", comps}, {"medias", meds}};
    if (!dossiers.isEmpty()) {
        QJsonArray ds;
        for (const Dossier &d : dossiers)
            ds.append(QJsonObject{{"id", d.id}, {"nom", d.nom}, {"parent", d.parent}, {"ouvert", d.ouvert}});
        o["dossiers"] = ds;
    }
    return o;
}

Projet Projet::depuisJson(const QJsonObject &recu, QString *erreur)
{
    const QJsonObject o = deposerFichiers(recu);    // modèle : ses images, vidéos et sons sont dedans
    Projet p;
    if (o["format"].toInt() > VERSION_FORMAT && erreur)
        *erreur = tr("Ce projet vient d'une version plus récente de Pixane Motion : certaines parties peuvent "
                     "manquer.");
    for (const QJsonValue &cv : o["compositions"].toArray()) {
        const QJsonObject x = cv.toObject();
        Composition c;
        c.id = x["id"].toString();
        c.nom = x["nom"].toString();
        c.largeur = x["largeur"].toInt(1920);
        c.hauteur = x["hauteur"].toInt(1080);
        c.ips = std::clamp(x["ips"].toDouble(30), 1.0, 240.0);
        c.duree = x["duree"].toDouble(10);
        c.fond = QColor(x["fond"].toString("#000000"));
        c.profondeur = std::clamp(x["profondeur"].toInt(8), 8, 32) >= 32 ? 32 : x["profondeur"].toInt(8) >= 16 ? 16 : 8;
        for (const QJsonValue &pv : x["publiees"].toArray()) {
            const QJsonObject po = pv.toObject();
            c.publiees.append({po["nom"].toString(), po["calque"].toString(), po["chemin"].toString()});
        }
        c.protege_debut = x["protege_debut"].toDouble();
        if (const QJsonObject en = x["environnement3d"].toObject(); !en.isEmpty()) {
            c.env3d = en["image"].toString();
            c.env3d_rotation = std::clamp(en["rotation"].toDouble(), -36000.0, 36000.0);
            c.env3d_intensite = std::clamp(en["intensite"].toDouble(100), 0.0, 1000.0);
            c.env3d_fond = en["fond"].toBool();
        }
        c.temps_rythme = nombres(x["rythme"].toObject()["temps"]);
        c.bpm = x["rythme"].toObject()["bpm"].toDouble();
        c.protege_fin = x["protege_fin"].toDouble();
        c.marqueurs = marqueursDepuisJson(x["marqueurs"].toArray());
        c.zone_debut = x["zone"].toArray().at(0).toDouble();
        c.zone_fin = x["zone"].toArray().at(1).toDouble();
        c.dossier = x["dossier"].toString();
        c.reperes_v = nombres(x["reperes_v"]);
        c.reperes_h = nombres(x["reperes_h"]);
        for (const QJsonValue &kv : x["calques"].toArray())
            c.calques.append(calqueDepuis(kv.toObject()));
        p.compositions.append(c);
    }
    for (const QJsonValue &mv : o["medias"].toArray()) {
        const QJsonObject x = mv.toObject();
        p.medias.append({x["id"].toString(), x["fichier"].toString(), x["nom"].toString(), x["largeur"].toInt(),
                         x["hauteur"].toInt(), x["duree"].toDouble(), x["ips"].toDouble(), x["audio"].toBool(), x["dossier"].toString()});
    }
    for (const QJsonValue &dv : o["dossiers"].toArray()) {
        const QJsonObject x = dv.toObject();
        p.dossiers.append({x["id"].toString(), x["nom"].toString(), x["parent"].toString(), x["ouvert"].toBool(true)});
    }
    p.active = o["active"].toString();
    if (!p.composition(p.active) && !p.compositions.isEmpty())
        p.active = p.compositions.first().id;
    return p;
}

} // namespace motion
