// Vitesse de la 3D : temps d'une image pour quelques scènes, et part de chaque élément (essai, pas livré).
// Usage : essai_carte [dossier des images] [objet .glb]
#include "projet.h"
#include "rendu.h"
#include "scene3d.h"

#include <QElapsedTimer>
#include <QGuiApplication>

#include <algorithm>
#include <cstdio>
#include <functional>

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
        QElapsedTimer m;
        m.start();
        r.scene3D(p, c, 1.5);
        const double scene = m.nsecsElapsed() / 1e6;
        std::sort(t.begin(), t.end());
        std::printf("%-34s %4.0f %%  %7.1f ms   (ombres : %.1f ms)\n", nom, echelle * 100, t[2], scene);
        if (!sortie.isEmpty())
            img.save(sortie + "/carte-" + QString::fromLatin1(nom).replace(' ', '-') + (echelle < 1 ? "-moitie" : "") + ".png");
    };
    auto genre = [](Composition &c, std::function<bool(const Calque &)> f) { c.calques.removeIf([&](const Calque &k) { return f(k); }); };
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
