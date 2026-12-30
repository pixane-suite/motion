// pixane-motion-export.exe : exporte une composition, sans fenêtre (lancé par la file d'exportation).
// Usage : pixane-motion-export <projet.pixmot> <reglages.json>
// Écrit sur la sortie : « ENCODEUR <nom> », « PROGRES <fait> <total> », puis « FINI <images> » ou « ERREUR <texte> ».
// Pour arrêter : créer le fichier <reglages.json>.stop (lu entre deux images).
// Rendu en ligne de commande (scripts, rendus en série) : pixane-motion-export <projet.pixmot> -o <sortie> [options] ;
// --aide pour la liste (voir ligne_commande.h).
#include "exportation.h"
#include "carte3d.h"
#include "ligne_commande.h"
#include "journal_bord.h"
#include "media.h"
#include "langue.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QSettings>

#include <cstdio>

#include <windows.h>

using namespace motion;

static QString trm(const char *s)
{
    return QCoreApplication::translate("motion", s);
}

static void ecrire(const QString &s, FILE *f = stdout)
{
    std::fputs(s.toUtf8().constData(), f);
    std::fflush(f);
}

static int rendreEnLigneDeCommande(const QStringList &args)
{
    SetConsoleOutputCP(CP_UTF8);
    const OptionsRendu o = lireOptions(args);
    if (o.action == OptionsRendu::Action::Aide || args.isEmpty()) {
        ecrire(texteAide());
        return args.isEmpty() ? 2 : 0;
    }
    if (o.action == OptionsRendu::Action::Formats) {
        ecrire(texteFormats());
        return 0;
    }
    if (!o.erreur.isEmpty()) {
        ecrire(o.erreur + QLatin1Char('\n'), stderr);
        return 2;
    }
    QFile fp(o.projet);
    QJsonParseError pe;
    const QJsonDocument j = fp.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(fp.readAll(), &pe) : QJsonDocument();
    const Projet p = Projet::depuisJson(j.object());
    if (!j.isObject() || p.compositions.isEmpty()) {
        ecrire(trm("Projet illisible : %1").arg(o.projet) + QLatin1Char('\n'), stderr);
        return 2;
    }
    if (o.action == OptionsRendu::Action::Compositions) {
        ecrire(texteCompositions(p));
        return 0;
    }
    QString erreur;
    const QVector<ReglagesExport> rendus = preparerRendus(o, p, &erreur);
    if (rendus.isEmpty()) {
        ecrire(erreur + QLatin1Char('\n'), stderr);
        return 2;
    }
    int echecs = 0;
    for (int n = 0; n < rendus.size(); ++n) {
        const ReglagesExport &r = rendus[n];
        QDir().mkpath(QFileInfo(r.fichier).path());
        if (!o.silencieux)
            ecrire(QStringLiteral("[%1/%2] %3\n").arg(n + 1).arg(rendus.size()).arg(QDir::toNativeSeparators(r.fichier)));
        JB_INFO("rendu en ligne de commande : .%s (format %s)", qUtf8Printable(QFileInfo(r.fichier).suffix().toLower()), qUtf8Printable(r.format));
        int dernier = -1;
        const ResultatExport res = exporter(p, r, [&](int fait, int total) {
            const int pc = total > 0 ? fait * 100 / total : 0;
            if (!o.silencieux && pc != dernier) {
                dernier = pc;
                ecrire(QStringLiteral("\r  %1 %  (%2 / %3)").arg(pc, 3).arg(fait).arg(total));
            }
            return true;
        });
        if (!o.silencieux)
            ecrire(QStringLiteral("\n"));
        if (res.ok) {
            if (!o.silencieux)
                ecrire(trm("  fini : %1 images (%2)").arg(res.images).arg(res.encodeur) + QLatin1Char('\n'));
        } else {
            ++echecs;
            ecrire(trm("  échec : %1").arg(res.erreur) + QLatin1Char('\n'), stderr);
        }
    }
    return echecs ? 1 : 0;
}

int main(int argc, char **argv)
{
    jb::demarrer(L"pixane-motion-export", PIXANE_VERSION, jb::Partie::Exportation);
    QGuiApplication app(argc, argv);
    motion::journalFFmpeg();
    QGuiApplication::setOrganizationName(QStringLiteral("Pixane"));
    const QString essai = qEnvironmentVariable("PIXANE_REGLAGES");
    QGuiApplication::setApplicationName(essai.isEmpty() ? QStringLiteral("Pixane Motion") : essai);
    QSettings::setDefaultFormat(QSettings::NativeFormat);
    langue::installer(app, QSettings().value("langue", langue::AUTO).toString());
    motion::Videos::utiliserMateriel(QSettings().value("decodage_materiel", false).toBool());
    motion::carte3d::activer(QSettings().value("carte_3d", true).toBool());
    const QStringList args = app.arguments();
    // file d'exportation : <projet> <reglages.json> ; sinon, la ligne de commande lisible
    const bool file = args.size() == 3 && args[2].endsWith(QLatin1String(".json"), Qt::CaseInsensitive) && !args[1].startsWith(QLatin1Char('-'));
    if (!file)
        return rendreEnLigneDeCommande(args.mid(1));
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
    JB_INFO("exportation : .%s (format %s)", qUtf8Printable(QFileInfo(r.fichier).suffix().toLower()), qUtf8Printable(r.format));
    jb::Chrono chrono("exportation", 0);
    const QString stop = args[2] + QStringLiteral(".stop");
    const ResultatExport res = exporter(p, r, [&](int fait, int total) {
        std::printf("PROGRES %d %d\n", fait, total);
        std::fflush(stdout);
        return !QFile::exists(stop);
    });
    if (!res.encodeur.isEmpty())
        std::printf("ENCODEUR %s\n", res.encodeur.toUtf8().constData());
    if (res.ok)
        JB_INFO("exportation finie : %d images, encodeur %s", res.images, qUtf8Printable(res.encodeur));
    else
        JB_ERREUR("exportation en échec : %s", qUtf8Printable(res.erreur));
    if (res.ok)
        std::printf("FINI %d\n", res.images);
    else
        std::printf("ERREUR %s\n", QString(res.erreur).replace('\n', QStringLiteral(" | ")).toUtf8().constData());
    std::fflush(stdout);
    return res.ok ? 0 : 1;
}
