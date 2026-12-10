#include "dossiers.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>

namespace dossiers {

namespace {

QString donnees()
{
    // %LOCALAPPDATA%\Pixane\Pixane Motion (dossier commun de la Suite)
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/Pixane/Pixane Motion");
}

QString cle(Genre g)
{
    switch (g) {
    case Genre::Projets: return QStringLiteral("dossiers/projets");
    case Genre::Exportations: return QStringLiteral("dossiers/exportations");
    case Genre::Sauvegardes: return QStringLiteral("dossiers/sauvegardes");
    case Genre::Travail: return QStringLiteral("dossiers/travail");
    }
    return {};
}

QString cree(const QString &d)
{
    QDir().mkpath(d);
    return d;
}

} // namespace

QString defaut(Genre g)
{
    switch (g) {
    case Genre::Projets:
        return QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + QStringLiteral("/Pixane Motion");
    case Genre::Exportations:
        return QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
    case Genre::Sauvegardes:
        // essais : jamais la sauvegarde automatique du vrai logiciel
        if (const QString essai = qEnvironmentVariable("PIXANE_REGLAGES"); !essai.isEmpty())
            return donnees() + QStringLiteral("/sauvegardes-essais/") + essai;
        return donnees() + QStringLiteral("/sauvegardes");
    case Genre::Travail:
        return donnees() + QStringLiteral("/travail");
    }
    return {};
}

QString dossier(Genre g)
{
    QSettings r;
    QString d = r.value(cle(g)).toString();
    if (d.isEmpty() && g == Genre::Exportations)
        d = r.value("export/dossier").toString();      // le dernier dossier choisi pour une exportation
    if (d.isEmpty() && g == Genre::Projets)
        d = r.value("dossier_projets").toString();     // le dernier dossier d'un projet
    return QDir::fromNativeSeparators(d.isEmpty() ? defaut(g) : d);
}

void regler(Genre g, const QString &chemin)
{
    QSettings r;
    const QString propre = QDir::fromNativeSeparators(QDir::cleanPath(chemin.trimmed()));
    if (propre.isEmpty() || propre == QDir::cleanPath(defaut(g)))
        r.remove(cle(g));
    else
        r.setValue(cle(g), propre);
    if (g == Genre::Exportations)
        r.remove("export/dossier");
    if (g == Genre::Projets)
        r.remove("dossier_projets");
}

QString projets()
{
    return dossier(Genre::Projets);
}

QString exportations()
{
    return dossier(Genre::Exportations);
}

QString sauvegardes()
{
    return cree(dossier(Genre::Sauvegardes));
}

QString travail(const QString &sous)
{
    const QString d = dossier(Genre::Travail);
    return cree(sous.isEmpty() ? d : d + QLatin1Char('/') + sous);
}

QString modelesTitres()
{
    const QString essai = qEnvironmentVariable("PIXANE_MODELES_TITRES");
    if (!essai.isEmpty())
        return essai;
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/Pixane/modeles-titres");
}

qint64 taille(const QString &chemin)
{
    qint64 t = 0;
    QDirIterator it(chemin, QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        t += it.fileInfo().size();
    }
    return t;
}

bool vider(const QString &chemin)
{
    QDir d(chemin);
    if (!d.exists())
        return true;
    bool ok = true;
    for (const QFileInfo &f : d.entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot))
        ok = (f.isDir() ? QDir(f.absoluteFilePath()).removeRecursively() : QFile::remove(f.absoluteFilePath())) && ok;
    return ok;
}

} // namespace dossiers
