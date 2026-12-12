#include "integres.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

#include <functional>

namespace motion {

namespace {

const QString PREFIXE = QStringLiteral("integre:");

// Passe sur toutes les valeurs « fichier » (médias, calques, effets) du projet
QJsonValue parcourir(const QJsonValue &v, const std::function<QString(const QString &)> &changer)
{
    if (v.isArray()) {
        QJsonArray a;
        for (const QJsonValue &x : v.toArray())
            a.append(parcourir(x, changer));
        return a;
    }
    if (!v.isObject())
        return v;
    QJsonObject o = v.toObject();
    if (o["chemin"].toString() == QLatin1String("image") && o["valeur"].isString())   // image publiée : sa valeur aussi
        o["valeur"] = changer(o["valeur"].toString());
    for (auto it = o.begin(); it != o.end(); ++it) {
        if (it.key() == QLatin1String("fichier") && it.value().isString())
            it.value() = changer(it.value().toString());
        else if (it.value().isObject() || it.value().isArray())
            it.value() = parcourir(it.value(), changer);
    }
    return o;
}

} // namespace

QString dossierIntegres()
{
    const QString essai = qEnvironmentVariable("PIXANE_MODELES_TITRES");
    return (essai.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/Pixane/modeles-titres")
                            : essai)
           + QStringLiteral("/fichiers");
}

QJsonObject integrerFichiers(QJsonObject projet, QStringList *restes)
{
    QJsonObject integres;
    QHash<QString, QString> faits;
    qint64 place = 0;
    projet = parcourir(projet, [&](const QString &f) {
        if (!QFileInfo(f).isAbsolute())             // identifiant de composition, image écrite directement…
            return f;
        if (faits.contains(f))
            return faits.value(f);
        QFile q(f);
        const qint64 taille = QFileInfo(f).size();
        if (!QFileInfo(f).isFile() || place + taille > INTEGRES_MAX || !q.open(QIODevice::ReadOnly)) {
            if (restes && !restes->contains(f))
                restes->append(f);
            return faits[f] = f;
        }
        const QByteArray o = q.readAll();
        static const QRegularExpression autres(QStringLiteral("[^a-z0-9]"));
        const QString nom = QString::fromLatin1(QCryptographicHash::hash(o, QCryptographicHash::Sha1).toHex()) + QLatin1Char('.')
                            + QFileInfo(f).suffix().toLower().remove(autres).left(8);
        integres[nom] = QString::fromLatin1(o.toBase64());
        place += taille;
        return faits[f] = PREFIXE + nom;
    }).toObject();
    if (!integres.isEmpty())
        projet["integres"] = integres;
    return projet;
}

QJsonObject deposerFichiers(const QJsonObject &projet)
{
    const QJsonObject integres = projet["integres"].toObject();
    if (integres.isEmpty())
        return projet;
    const QDir dossier(dossierIntegres());
    QDir().mkpath(dossier.path());
    QHash<QString, QString> faits;
    QJsonObject r = parcourir(projet, [&](const QString &f) {
        if (!f.startsWith(PREFIXE))
            return f;
        const QString nom = f.mid(PREFIXE.size());
        if (faits.contains(nom))
            return faits.value(nom);
        // le nom vient du fichier ouvert : seulement une empreinte et une extension simple, jamais un chemin
        static const QRegularExpression permis(QStringLiteral("^[0-9a-f]{40}\\.[a-z0-9]{0,8}$"));
        if (!permis.match(nom).hasMatch() || !integres.contains(nom))
            return f;
        const QString cible = dossier.filePath(nom);
        const QByteArray o = QByteArray::fromBase64(integres[nom].toString().toLatin1());
        if (QFileInfo(cible).size() != o.size() || !QFileInfo::exists(cible)) {
            QSaveFile s(cible);
            if (!s.open(QIODevice::WriteOnly) || s.write(o) != o.size() || !s.commit())
                return f;
        }
        return faits[nom] = cible;
    }).toObject();
    r.remove(QStringLiteral("integres"));
    return r;
}

QByteArray imageDirecte(const QString &valeur)
{
    if (!valeur.startsWith(QLatin1String("data:image/")))
        return {};
    const qsizetype i = valeur.indexOf(QLatin1String(";base64,"));
    return i < 0 ? QByteArray() : QByteArray::fromBase64(QStringView(valeur).mid(i + 8).toLatin1());
}

} // namespace motion
