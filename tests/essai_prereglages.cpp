// Essais des 25 effets de src/effets_plus et des préréglages : extrêmes, images d'un pixel, valeurs impossibles, durée,
// mêmes images à chaque calcul, entrées / sorties / transitions qui ne laissent rien derrière elles, fichiers abîmés.
// Usage : essai_prereglages <dossier de sortie> [passes au hasard]
#include "effets.h"
#include "effets_plus.h"
#include "particules.h"
#include "prereglages.h"
#include "rendu.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QPainter>
#include <QPainterPath>
#include <QRandomGenerator>

#include <cmath>
#include <cstdio>
#include <limits>

using namespace motion;

static int erreurs = 0;
static void verifier(bool ok, const QString &quoi)
{
    if (!ok) {
        ++erreurs;
        std::printf("ÉCHEC %s\n", qUtf8Printable(quoi));
        std::fflush(stdout);
    }
}

static QImage paysage(int w, int h)
{
    QImage im(w, h, QImage::Format_ARGB32_Premultiplied);
    QPainter p(&im);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(w / 960.0, h / 540.0);
    QLinearGradient ciel(0, 0, 0, 380);
    ciel.setColorAt(0, QColor(50, 90, 170));
    ciel.setColorAt(1, QColor(255, 190, 130));
    p.fillRect(QRectF(0, 0, 960, 540), ciel);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 246, 215));
    p.drawEllipse(QPointF(690, 170), 46, 46);
    const QColor monts[] = {QColor(92, 96, 140), QColor(60, 74, 104), QColor(34, 66, 60)};
    for (int k = 0; k < 3; ++k) {
        QPainterPath m;
        m.moveTo(0, 540);
        for (int x = 0; x <= 960; x += 60)
            m.lineTo(x, 300 + k * 62 + 48 * std::sin(x * 0.011 * (k + 1) + k * 2) + 20 * std::sin(x * 0.05 + k));
        m.lineTo(960, 540);
        p.setBrush(monts[k]);
        p.drawPath(m);
    }
    p.setBrush(QColor(215, 40, 45));
    p.drawRoundedRect(QRectF(190, 372, 130, 84), 6, 6);
    p.setBrush(QColor(120, 30, 34));
    p.drawPolygon(QPolygonF{QPointF(175, 376), QPointF(255, 318), QPointF(335, 376)});
    p.setBrush(QColor(255, 226, 120));
    p.drawRect(QRectF(215, 398, 26, 26));
    p.drawRect(QRectF(268, 398, 26, 26));
    return im;
}
static QImage titre(int w, int h)
{
    QImage im(w, h, QImage::Format_ARGB32_Premultiplied);
    im.fill(Qt::transparent);
    QPainter p(&im);
    p.setRenderHint(QPainter::Antialiasing);
    QFont f(QStringLiteral("Segoe UI"));
    f.setBold(true);
    f.setPixelSize(std::max(2, h / 3));
    p.setFont(f);
    p.setPen(QColor(250, 250, 255));
    p.drawText(im.rect(), Qt::AlignCenter, QStringLiteral("Pixane"));
    return im;
}
static bool juste(const QImage &im)                 // prémultiplié : aucune couleur au-dessus de l'alpha
{
    if (im.format() != QImage::Format_ARGB32_Premultiplied)
        return false;
    for (int y = 0; y < im.height(); ++y) {
        const QRgb *l = reinterpret_cast<const QRgb *>(im.constScanLine(y));
        for (int x = 0; x < im.width(); ++x)
            if (std::max({qRed(l[x]), qGreen(l[x]), qBlue(l[x])}) > qAlpha(l[x]))
                return false;
    }
    return true;
}
static double ecart(const QImage &a, const QImage &b)   // moyenne des écarts, 0..255
{
    if (a.size() != b.size())
        return 999;
    const QImage x = a.convertToFormat(QImage::Format_ARGB32_Premultiplied), y = b.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    double s = 0;
    for (int j = 0; j < x.height(); ++j) {
        const uchar *p = x.constScanLine(j), *q = y.constScanLine(j);
        for (int i = 0; i < x.width() * 4; ++i)
            s += std::abs(p[i] - q[i]);
    }
    return s / (x.width() * 4.0 * x.height());
}
static QImage surNoir(const QImage &i, const QColor &fond = QColor(22, 24, 34))
{
    QImage r(i.size(), QImage::Format_RGB32);
    r.fill(fond);
    QPainter p(&r);
    p.drawImage(0, 0, i);
    return r;
}

struct Planche {
    int l, h, col, n = 0;
    QImage im;
    Planche(int nb, int colonnes, int l_, int h_) : l(l_), h(h_), col(colonnes), im(colonnes * l_, ((nb + colonnes - 1) / colonnes) * (h_ + 18), QImage::Format_RGB32) { im.fill(Qt::black); }
    void poser(const QImage &i, const QString &nom)
    {
        QPainter p(&im);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const int x = n % col * l, y = n / col * (h + 18);
        p.drawImage(QRect(x + 1, y, l - 2, h), surNoir(i));
        QFont f(QStringLiteral("Segoe UI"));
        f.setPixelSize(12);
        p.setFont(f);
        p.setPen(Qt::white);
        p.drawText(QRect(x + 4, y + h, l - 8, 18), Qt::AlignVCenter, nom);
        ++n;
    }
};

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("QT_QPA_FONTDIR", "C:/Windows/Fonts");
    QGuiApplication app(argc, argv);
    if (argc < 2)
        return 2;
    qInstallMessageHandler([](QtMsgType, const QMessageLogContext &, const QString &m) {
        if (m.startsWith(QLatin1String("prereglage")))
            verifier(false, m);
    });
    const QDir sortie(QString::fromLocal8Bit(argv[1]));
    QDir().mkpath(sortie.path());
    const int passes = argc > 2 ? atoi(argv[2]) : 60;
    const QVector<DescriptionEffet> plus = effetsPlus();
    const QImage photo = paysage(960, 540), mots = titre(960, 540);
    verifier(plus.size() == 27, QStringLiteral("27 effets (%1)").arg(plus.size()));
    verifier(prereglages().size() == 75, QStringLiteral("75 préréglages (%1)").arg(prereglages().size()));
    // aucun doublon : types d'effets, noms, identifiants
    {
        QSet<QString> types, noms, ids;
        for (const DescriptionEffet &d : catalogueEffets()) {
            verifier(!types.contains(d.type), "effet en double : " + d.type);
            types.insert(d.type);
            if (!d.type.startsWith("ofx:")) {
                verifier(!noms.contains(QString::fromUtf8(d.nom)), "nom d'effet en double : " + QString::fromUtf8(d.nom));
                noms.insert(QString::fromUtf8(d.nom));
            }
        }
        for (const Prereglage &p : prereglages()) {
            verifier(!ids.contains(p.id), "préréglage en double : " + p.id);
            ids.insert(p.id);
        }
    }
    // ---- les effets : planche, durée, même image à chaque calcul, aperçu semblable à la pleine taille
    Planche pl(int(plus.size()) * 2, 6, 320, 180);
    for (const DescriptionEffet &d : plus) {
        Effet e = nouvelEffet(d.type);
        if (Propriete *q = e.param("progression"); q && d.famille == QByteArray("Transitions"))
            q->valeur = {45};
        for (const QImage &src : {photo, mots}) {
            QImage a = src, b = src;
            appliquerEffet(a, e, 1.3, 0.5);
            appliquerEffet(b, e, 1.3, 0.5);
            verifier(juste(a), d.type + " : couleurs au-dessus de la transparence");
            verifier(a == b, d.type + " : deux calculs, deux images");
            pl.poser(a, d.type);
        }
        QImage plein = paysage(1920, 1080);
        QElapsedTimer ch;
        ch.start();
        appliquerEffet(plein, e, 1.3, 1);
        const qint64 ms = ch.elapsed();
        const QImage petit = plein.scaled(480, 270, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        QImage ap = paysage(1920, 1080).scaled(480, 270, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        appliquerEffet(ap, e, 1.3, 0.25);
        std::printf("%-16s %5lld ms en 1080p ; aperçu au quart : écart %.1f\n", qPrintable(d.type), ms, ecart(petit, ap));
        verifier(ms < 1500, d.type + " : trop lent");
    }
    pl.im.save(sortie.filePath("effets.png"));
    // ---- extrêmes : toutes les tailles, valeurs au bord, au hasard, impossibles
    QRandomGenerator al(12345);
    const double faux[] = {std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity(), 1e300, -1e300};
    int nb = 0;
    for (const DescriptionEffet &d : plus)
        for (const QSize &t : {QSize(1, 1), QSize(2, 1), QSize(1, 3), QSize(1, 300), QSize(300, 1), QSize(97, 53)}) {
            const int tours = t.width() == 97 ? passes : 12;
            for (int n = 0; n < tours; ++n) {
                Effet e = nouvelEffet(d.type);
                for (int i = 0; i < d.params.size(); ++i)
                    for (double &v : e.params[i].valeur) {
                        const DescriptionParam &p = d.params[i];
                        const int g = n < 2 ? n : 2 + al.bounded(4);
                        v = g == 0 ? p.min : g == 1 ? p.max : g == 2 ? p.min + (p.max - p.min) * al.generateDouble() : g == 3 ? faux[al.bounded(5)] : g == 4 ? v : p.min + (p.max - p.min) * std::pow(al.generateDouble(), 5);
                    }
                if (n == 5)
                    e.params.clear();               // projet abîmé : réglages absents
                if (n == 6)
                    for (Propriete &p : e.params)
                        p.valeur.clear();
                const double temps[] = {0, -5, 1.3, 1e7, faux[0]}, ech[] = {1, 0.05, 0.5, 3};
                QImage im = n % 3 == 0 ? titre(t.width(), t.height()) : n % 3 == 1 ? paysage(t.width(), t.height()) : QImage(t, QImage::Format_ARGB32_Premultiplied);
                if (n % 3 == 2)
                    im.fill(Qt::transparent);
                appliquerEffet(im, e, temps[n % 5], ech[n % 4]);
                verifier(im.size() == t && juste(im), QStringLiteral("%1 : image fausse (%2 × %3, tour %4)").arg(d.type).arg(t.width()).arg(t.height()).arg(n));
                ++nb;
            }
        }
    std::printf("%d essais aux extrêmes\n", nb);
    // ---- les préréglages
    const QString f1 = sortie.filePath("photo.png"), f2 = sortie.filePath("titre.png");
    paysage(960, 540).save(f1);
    titre(960, 540).save(f2);
    Planche pp(int(prereglages().size()) * 3, 9, 240, 135);
    Rendu r;
    for (const Prereglage &p : prereglages()) {
        for (const auto &[W, H] : {std::pair(960, 540), std::pair(540, 960)}) {
            Projet pr;
            Composition c;
            c.id = "c";
            c.largeur = W;
            c.hauteur = H;
            c.ips = 25;
            c.duree = 4;
            c.fond = QColor(20, 22, 30);
            Calque k = nouveauCalque(Genre::Image, c);
            k.fichier = p.pose == PosePrereglage::Titre ? f2 : f1;
            k.largeur = 960;
            k.hauteur = 540;
            k.ancrage.valeur = {480, 270};
            k.entree = 0.4;
            k.sortie = 3.6;
            k.opacite.valeur = {80};
            c.calques = {k};
            pr.compositions = {c};
            pr.active = "c";
            const Projet avant = pr;
            QString nouveau;
            const int n = poserPrereglage(pr.compositions[0], {k.id}, p, 2.0, &nouveau);
            verifier(n == 1, p.id + " : rien n'a été posé");
            const bool ajoute = p.pose == PosePrereglage::Transition || p.pose == PosePrereglage::Fond;
            verifier(ajoute == !nouveau.isEmpty(), p.id + " : calque créé ou non");
            const Composition &x = pr.compositions[0];
            auto image = [&](const Projet &q, double t) { return r.image(q, q.compositions[0], t); };
            const double fin = p.duree;
            if (p.pose == PosePrereglage::Entree) {
                verifier(ecart(image(pr, 0.42), image(avant, 0.42)) > 0.8, p.id + " : l'entrée ne se voit pas");
                for (double t : {0.4 + fin + 0.02, 2.5})
                    verifier(ecart(image(pr, t), image(avant, t)) == 0, QStringLiteral("%1 : après l'entrée, l'image n'est plus celle d'origine (%2)").arg(p.id).arg(ecart(image(pr, t), image(avant, t))));
            }
            if (p.pose == PosePrereglage::Sortie) {
                for (double t : {1.0, 3.6 - fin - 0.02})
                    verifier(ecart(image(pr, t), image(avant, t)) == 0, QStringLiteral("%1 : avant la sortie, l'image change (%2)").arg(p.id).arg(ecart(image(pr, t), image(avant, t))));
                const double reste = ecart(image(pr, 3.5999), image(pr, 3.9));
                verifier(reste < 1.5, QStringLiteral("%1 : il reste quelque chose à la fin (%2)").arg(p.id).arg(reste));
            }
            if (p.pose == PosePrereglage::Transition) {
                const double a = x.calques[0].entree, b = x.calques[0].sortie;
                verifier(std::abs((a + b) / 2 - 2) < 0.021, p.id + " : pas centrée sur la tête de lecture");
                for (double t : {a, b - 1e-4})
                    verifier(ecart(image(pr, t), image(avant, t)) < 1.0, QStringLiteral("%1 : saute au bord (%2)").arg(p.id).arg(ecart(image(pr, t), image(avant, t))));
                verifier(ecart(image(pr, 1.98), image(avant, 1.98)) > 2, p.id + " : la transition ne se voit pas");
            }
            if (p.pose == PosePrereglage::Couleurs || p.pose == PosePrereglage::Titre)
                verifier(ecart(image(pr, 1), image(avant, 1)) > 0.3, p.id + " : ne change rien");
            if (p.pose == PosePrereglage::Fond) {
                verifier(x.calques.last().id == nouveau, p.id + " : le fond n'est pas tout en dessous");
                verifier(ecart(image(pr, 3.8), image(pr, 3.2)) > 0.05, p.id + " : le fond ne bouge pas");
            }
            // enregistré, relu : même image
            const Projet relu = Projet::depuisJson(QJsonDocument::fromJson(QJsonDocument(pr.versJson()).toJson()).object());
            for (double t : {0.6, 2.0, 3.3})
                verifier(ecart(image(relu, t), image(pr, t)) == 0, p.id + " : change une fois enregistré et relu");
            if (W == 960) {
                if (p.pose == PosePrereglage::Fond)       // sans la photo, pour voir le fond
                    pr.compositions[0].calques[0].visible = false;
                const double t0 = p.pose == PosePrereglage::Entree ? 0.4 : p.pose == PosePrereglage::Sortie ? 3.6 - fin : 2 - fin / 2;
                for (double u : {0.2, 0.5, 0.75})
                    pp.poser(image(pr, fin > 0 ? t0 + u * fin : u * 4), u == 0.2 ? QString::fromUtf8(p.nom) : QString());
            }
        }
        // calque plus court que la durée du préréglage, une seule image, composition d'une image, calque verrouillé, aucun choix
        for (int cas = 0; cas < 5; ++cas) {
            Projet pr;
            Composition c;
            c.id = "c";
            c.largeur = cas == 2 ? 1 : 64;
            c.hauteur = cas == 2 ? 1 : 36;
            c.duree = cas == 1 ? 1 / 30.0 : 2;
            Calque k = nouveauCalque(Genre::Texte, c);
            k.texte = cas == 0 ? QString() : QStringLiteral("a");
            k.entree = 0.5;
            k.sortie = cas == 3 ? 0.5 : 0.55;
            k.verrou = cas == 4;
            c.calques = {k};
            pr.compositions = {c};
            pr.active = "c";
            const int n = poserPrereglage(pr.compositions[0], cas == 4 ? QStringList{k.id, "absent"} : QStringList{k.id}, p, cas == 3 ? 99 : 0);
            if (cas == 4 && p.pose != PosePrereglage::Transition && p.pose != PosePrereglage::Fond)
                verifier(n == 0, p.id + " : posé sur un calque verrouillé");
            for (double t : {0.0, 0.5, 0.53, 1.9})
                r.image(pr, pr.compositions[0], t);
        }
        // deux fois de suite, et tous les autres par-dessus : rien ne casse
        {
            Projet pr;
            Composition c;
            c.id = "c";
            c.largeur = 160;
            c.hauteur = 90;
            c.duree = 3;
            Calque k = nouveauCalque(Genre::Texte, c);
            k.texte = "ab";
            c.calques = {k};
            pr.compositions = {c};
            pr.active = "c";
            for (int i = 0; i < 2; ++i)
                poserPrereglage(pr.compositions[0], {k.id}, p, 1);
            for (int i = 0; i < 2; ++i)
                poserPrereglage(pr.compositions[0], {k.id}, prereglages()[al.bounded(int(prereglages().size()))], 1);
            for (double t : {0.1, 1.0, 2.9})
                r.image(pr, pr.compositions[0], t);
        }
    }
    pp.im.save(sortie.filePath("prereglages.png"));
    // ---- préréglage gardé par l'utilisateur : posé sur un calque qui commence ailleurs, clés décalées d'autant
    {
        Composition c;
        c.largeur = 320;
        c.hauteur = 180;
        c.duree = 10;
        Calque k = nouveauCalque(Genre::Texte, c), autre = k, lu;
        k.texte = "Texte personnel";
        k.entree = 1;
        k.sortie = 4;
        c.calques = {k};
        poserPrereglage(c, {k.id}, *prereglage("entree_flou"), 0);
        const QString f = sortie.filePath("mien é 漢.pixpre");
        verifier(enregistrerPrereglage(f, c.calques[0], c), "enregistrer un préréglage");
        verifier(lirePrereglage(f, lu), "relire un préréglage");
        QFile q(f);
        (void)q.open(QIODevice::ReadOnly);
        const QByteArray contenu = q.readAll();
        q.close();
        verifier(!contenu.contains("Texte personnel"), "le texte du projet ne doit pas partir dans le préréglage");
        autre.entree = 5;
        poserEffetsDe(lu, autre);
        verifier(autre.effets.size() == 1 && std::abs(autre.effets[0].params[0].cles[0].temps - 5) < 1e-9, "clés ramenées au début du calque");
        for (int n = 0; n < 60; ++n) {                  // fichier abîmé : refusé ou lu, jamais de plantage
            QByteArray b = contenu;
            if (n < 20)
                b.truncate(int(b.size() * n / 20));
            else
                for (int j = 0; j < 6; ++j)
                    b[al.bounded(int(b.size()))] = char(al.bounded(256));
            QFile w(sortie.filePath("abime.pixpre"));
            (void)w.open(QIODevice::WriteOnly);
            w.write(b);
            w.close();
            Calque x;
            if (lirePrereglage(w.fileName(), x)) {
                Projet pr;
                Composition cc = c;
                cc.id = "c";
                poserEffetsDe(x, cc.calques[0]);
                pr.compositions = {cc};
                pr.active = "c";
                r.image(pr, cc, 1.2);
            }
        }
    }
    std::printf("%s (%d erreurs)\n", erreurs ? "ERREURS" : "TOUT EST JUSTE", erreurs);
    return erreurs ? 1 : 0;
}
