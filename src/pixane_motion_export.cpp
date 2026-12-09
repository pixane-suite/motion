// pixane-motion-export.exe : exporte une composition, sans fenêtre (lancé par la file d'exportation).
// Usage : pixane-motion-export <projet.pixmot> <reglages.json>
// Écrit sur la sortie : « ENCODEUR <nom> », « PROGRES <fait> <total> », puis « FINI <images> » ou « ERREUR <texte> ».
// Pour arrêter : créer le fichier <reglages.json>.stop (lu entre deux images).
#include "exportation.h"
#include "langue.h"

#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QSettings>

#include <cstdio>

using namespace motion;

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QGuiApplication::setOrganizationName(QStringLiteral("Pixane"));
    const QString essai = qEnvironmentVariable("PIXANE_REGLAGES");
    QGuiApplication::setApplicationName(essai.isEmpty() ? QStringLiteral("Pixane Motion") : essai);
    QSettings::setDefaultFormat(QSettings::NativeFormat);
    langue::installer(app, QSettings().value("langue", langue::AUTO).toString());
    const QStringList args = app.arguments();
    if (args.size() < 3) {
        std::printf("ERREUR usage : pixane-motion-export <projet.pixmot> <reglages.json>\n");
        return 2;
    }
    auto lire = [](const QString &chemin) {
        QFile f(chemin);
        return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
    };
    const Projet p = Projet::depuisJson(lire(args[1]));
    const ReglagesExport r = ReglagesExport::depuisJson(lire(args[2]));
    const QString stop = args[2] + QStringLiteral(".stop");
    const ResultatExport res = exporter(p, r, [&](int fait, int total) {
        std::printf("PROGRES %d %d\n", fait, total);
        std::fflush(stdout);
        return !QFile::exists(stop);
    });
    if (!res.encodeur.isEmpty())
        std::printf("ENCODEUR %s\n", res.encodeur.toUtf8().constData());
    if (res.ok)
        std::printf("FINI %d\n", res.images);
    else
        std::printf("ERREUR %s\n", QString(res.erreur).replace('\n', QStringLiteral(" | ")).toUtf8().constData());
    std::fflush(stdout);
    return res.ok ? 0 : 1;
}
