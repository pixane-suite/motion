// Vitesse de la 3D : temps d'une image pour quelques scènes, et part de chaque élément (essai, pas livré).
// Usage : essai_carte [dossier des images] [objet .glb]
#include "carte3d.h"
#include "modele3d.h"
#include "projet.h"
#include "rendu.h"
#include "scene3d.h"

#include <QElapsedTimer>
#include <QGuiApplication>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <functional>
#include <thread>

using namespace motion;

int main(int argc, char **argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    QGuiApplication app(argc, argv);
    const QString sortie = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QString();
    auto mesurer = [&](const char *nom, double echelle, const std::function<void(Composition &)> &f) {
        Composition s;
        s.id = "c";
        poserSceneDepart(s);
        f(s);
        Projet p;
        p.compositions = {s};
        QImage deux[2];
        double temps[2] = {};
        for (int carte = 0; carte < 2; ++carte) {
        carte3d::activer(carte);
        Rendu r;
        r.allege = echelle < 1;
        const Composition &c = p.compositions[0];
        r.image(p, c, 0.9, echelle);                 // lecture des fichiers : pas comptée
        QVector<double> t;
        QImage img;
        for (int i = 0; i < 5; ++i) {
            QElapsedTimer m;
            m.start();
            img = r.image(p, c, 1 + i * 0.1, echelle);
            t << m.nsecsElapsed() / 1e6;
        }
        std::sort(t.begin(), t.end());
        temps[carte] = t[2];
        deux[carte] = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        if (!sortie.isEmpty())
            img.save(sortie + "/carte-" + QString::fromLatin1(nom).replace(' ', '-') + (echelle < 1 ? "-moitie" : echelle > 1 ? "-4k" : "") + (carte ? "-carte" : "") + ".png");
        }
        qint64 somme = 0, loin = 0;
        int pire = 0;
        for (int y = 0; y < deux[0].height(); ++y) {
            const uchar *a = deux[0].constScanLine(y), *b = deux[1].constScanLine(y);
            for (int x = 0; x < deux[0].width() * 4; ++x) {
                const int d = std::abs(a[x] - b[x]);
                somme += d;
                loin += d > 8;
                pire = std::max(pire, d);
            }
        }
        const double n = double(deux[0].width()) * deux[0].height() * 4;
        std::printf("%-28s %4.0f %%  processeur %7.1f ms   carte %6.1f ms   ecart moyen %.3f  pire %3d  plus de 8 : %.3f %%\n", nom, echelle * 100,
                    temps[0], temps[1], somme / n, pire, 100 * loin / n);
    };
    auto genre = [](Composition &c, std::function<bool(const Calque &)> f) { c.calques.removeIf([&](const Calque &k) { return f(k); }); };
    QElapsedTimer depart;
    depart.start();
    std::printf("carte : %s (%s) prete en %lld ms\n", qPrintable(carte3d::nom()), qPrintable(carte3d::erreur()), depart.elapsed());
    // objets de fichiers : <objet>…, posés dans la scène de départ
    for (int i = 2; i < argc; ++i) {
        const QString f = QString::fromLocal8Bit(argv[i]);
        const QByteArray nom = f.section('/', -1).section('.', 0, 0).toUtf8();
        auto poser = [&](Composition &c, double opacite) {
            for (Calque &k : c.calques)
                if (k.genre == Genre::Modele && k.fichier != QLatin1String("forme3d:sol")) {
                    k.fichier = f;
                    k.opacite.valeur = {opacite};
                }
        };
        mesurer(nom.constData(), 1, [&](Composition &c) { poser(c, 100); });
        mesurer((nom + " studio").constData(), 1, [&](Composition &c) { poser(c, 100); c.env3d = "studio"; });
        mesurer((nom + " transparent").constData(), 1, [&](Composition &c) { poser(c, 50); c.env3d = "neons"; });
    }
    // comme à l'exportation : plusieurs images à la fois
    {
        Composition s;
        s.id = "c";
        poserSceneDepart(s);
        s.env3d = "studio";
        Projet p;
        p.compositions = {s};
        for (int carte = 0; carte < 2; ++carte) {
            carte3d::activer(carte);
            QElapsedTimer m;
            m.start();
            std::vector<std::thread> fils;
            std::vector<QImage> res(24);
            std::atomic<int> suivante{0};
            for (int f = 0; f < 6; ++f)
                fils.emplace_back([&, q = p] {
                    Rendu r;
                    for (int i; (i = suivante++) < int(res.size());)
                        res[size_t(i)] = r.image(q, q.compositions[0], (i % 4) * 0.5, 1);
                });
            for (std::thread &f : fils)
                f.join();
            int faux = 0;
            for (size_t i = 4; i < res.size(); ++i)
                faux += res[i] != res[i % 4];
            std::printf("%s, 6 fils : %.0f ms par image, images differentes : %d\n", carte ? "carte" : "processeur", m.elapsed() / 24.0, faux);
        }
    }
    mesurer("scene de depart 4K", 2, [](Composition &c) { c.env3d = "ciel"; });
    // un objet refusé par la carte au milieu des autres : la profondeur repasse au processeur, puis revient
    {
        const auto boule = chargerModele("forme3d:sphere"), cube = chargerModele("forme3d:cube");
        QImage res[2];
        for (int carte = 0; carte < 2; ++carte) {
            res[carte] = QImage(1280, 720, QImage::Format_ARGB32_Premultiplied);
            res[carte].fill(0);
            ProfondeurObjets z;
            z.w = 2560;
            z.h = 1440;
            for (int i = 0; i < 4; ++i) {
                const auto &m = i % 2 ? *cube : *boule;
                VueModele v;
                v.largeur = 1280;
                v.hauteur = 720;
                v.placement.translate(-150.f + 100 * i, 10.f * i, 1200);
                v.placement.rotate(30.f * i, 1, 1, 0);
                v.placement.scale(300 / (m.max - m.min).length());
                v.placement.translate(-(m.min + m.max) / 2);
                v.teinte = QVector3D(1, i / 4.f, 0.3f);
                v.profondeur = &z;
                v.id = QString::number(i);
                carte3d::activer(carte && i != 1);
                dessinerModele(res[carte], m, v);
            }
        }
        int pire = 0;
        qint64 loin = 0;
        for (int y = 0; y < 720; ++y)
            for (int x = 0; x < 1280 * 4; ++x) {
                const int d = std::abs(res[0].constScanLine(y)[x] - res[1].constScanLine(y)[x]);
                pire = std::max(pire, d);
                loin += d > 8;
            }
        std::printf("carte et processeur meles : pire %d, plus de 8 : %lld\n", pire, loin);
        if (!sortie.isEmpty())
            res[1].save(sortie + "/meles.png");
    }
    for (const double e : {1.0, 0.5}) {
        mesurer("scene de depart", e, [](Composition &) {});
        mesurer("avec environnement", e, [](Composition &c) { c.env3d = "studio"; });
        mesurer("sans texte", e, [&](Composition &c) { genre(c, [](const Calque &k) { return k.genre == Genre::Texte; }); });
        mesurer("sans objets", e, [&](Composition &c) { genre(c, [](const Calque &k) { return k.genre == Genre::Modele; }); });
        mesurer("sans sol", e, [&](Composition &c) { genre(c, [](const Calque &k) { return k.fichier == QLatin1String("forme3d:sol"); }); });
        mesurer("sans ombres", e, [](Composition &c) { for (Calque &k : c.calques) k.ombres = false; });
        mesurer("sans lumieres", e, [&](Composition &c) { genre(c, [](const Calque &k) { return k.genre == Genre::Lumiere; }); });
    }
}
