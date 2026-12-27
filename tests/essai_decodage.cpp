// Essai du décodage vidéo : carte graphique contre processeur sur la même vidéo. Les images doivent être les mêmes
// (écart moyen faible), en avançant et en reculant ; affiche la vitesse de chacun.
// Usage : essai_decodage.exe <vidéo> [secondes à lire, 4 par défaut]
#include "media.h"

#include <QDir>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QImage>

#include <cmath>
#include <cstdio>

using namespace motion;

static double ecart(const QImage &a, const QImage &b)
{
    if (a.isNull() || b.isNull() || a.size() != b.size())
        return 999;
    double s = 0;
    int n = 0;
    for (int y = 0; y < a.height(); y += 3) {
        const QRgb *la = reinterpret_cast<const QRgb *>(a.constScanLine(y));
        const QRgb *lb = reinterpret_cast<const QRgb *>(b.constScanLine(y));
        for (int x = 0; x < a.width(); x += 3, ++n)
            s += std::abs(qRed(la[x]) - qRed(lb[x])) + std::abs(qGreen(la[x]) - qGreen(lb[x])) +
                 std::abs(qBlue(la[x]) - qBlue(lb[x]));
    }
    return s / (3.0 * n);
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    if (argc < 2) {
        std::printf("usage : essai_decodage <vidéo> [secondes]\n");
        return 2;
    }
    const QString video = QString::fromLocal8Bit(argv[1]);
    const double duree = argc > 2 ? std::atof(argv[2]) : 4.0;
    const InfoMedia info = lireInfos(video);
    std::printf("vidéo : %dx%d, %.2f i/s, %.1f s\n", info.largeur, info.hauteur, info.ips, info.duree);
    if (!info.video)
        return 1;
    const double debut = std::min(30.0, info.duree / 3);
    const int images = int(duree * info.ips);

    // le mode est choisi à l'ouverture du fichier (première image) : chaque lecteur ouvert avec son réglage
    Videos gpu, cpu;
    Videos::utiliserMateriel(true);
    gpu.image(video, debut);
    Videos::utiliserMateriel(false);
    cpu.image(video, debut);
    Videos::utiliserMateriel(true);

    // vitesse : lecture de suite
    auto lire = [&](Videos &v, const char *nom) {
        v.image(video, debut);
        QElapsedTimer t;
        t.start();
        for (int i = 1; i <= images; ++i)
            v.image(video, debut + i / info.ips);
        const double ms = t.elapsed();
        std::printf("%-10s (%s) : %d images en %.0f ms, %.1f images/s\n", nom, qPrintable(v.decodage(video)), images, ms,
                    images * 1000.0 / std::max(1.0, ms));
    };
    lire(gpu, "carte");
    lire(cpu, "processeur");

    // mêmes images, aussi en sautant et en reculant
    int erreurs = 0;
    for (double t : {debut + 0.5, debut + 2.0, debut + 1.0, std::max(0.0, debut - 5.0), debut + 0.04}) {
        const QImage a = gpu.image(video, t), b = cpu.image(video, t);
        const double e = ecart(a, b);
        const bool ok = e < 2.5;
        std::printf("%s t=%.2f s : écart moyen %.2f\n", ok ? "ok   " : "ÉCHEC", t, e);
        if (!ok)
            ++erreurs;
    }
    // conversion en plusieurs fils = ancienne conversion (un fil), et vitesse des deux
    {
        Videos ancien;
        qputenv("PIXANE_SWS_ANCIEN", "1");
        Videos::utiliserMateriel(false);
        ancien.image(video, debut);
        Videos::utiliserMateriel(true);
        lire(ancien, "processeur, conversion 1 fil");
        for (double t : {debut + 0.5, debut + 2.0}) {
            const QImage a = ancien.image(video, t);
            qunsetenv("PIXANE_SWS_ANCIEN");
            const QImage b = cpu.image(video, t);
            qputenv("PIXANE_SWS_ANCIEN", "1");
            const double e = ecart(a, b);
            const bool ok = e < 1.0;
            std::printf("%s conversion en fils = 1 fil, t=%.2f s : écart moyen %.2f\n", ok ? "ok   " : "ÉCHEC", t, e);
            if (!ok)
                ++erreurs;
        }
        qunsetenv("PIXANE_SWS_ANCIEN");
    }
    gpu.image(video, debut + 1.0).scaled(640, 360, Qt::KeepAspectRatio, Qt::SmoothTransformation).save(QDir::temp().filePath(QStringLiteral("decodage_carte.png"))); // hors du dépôt (image d'une vidéo)
    std::printf("%s ; ERREURS : %s\n", qPrintable(gpu.decodage(video)), erreurs ? "oui" : "aucune");
    return erreurs ? 1 : 0;
}
