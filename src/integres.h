// Fichiers rangés dans le projet : un modèle (.pixmot) emporte ses images, vidéos et sons, et se donne donc en un seul
// fichier. À la lecture, ils sont déposés dans le dossier des modèles de la Suite (un fichier par contenu).
#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace motion {

constexpr qint64 INTEGRES_MAX = 100ll << 20;        // place totale permise dans un modèle (100 Mo)

// Dossier où les fichiers d'un modèle sont déposés à l'ouverture
QString dossierIntegres();
// Projet (en JSON) avec ses fichiers dedans ; « restes » : ceux qui n'ont pas pu y entrer (absents, trop gros, calculs IA)
QJsonObject integrerFichiers(QJsonObject projet, QStringList *restes = nullptr);
// L'inverse : fichiers déposés, chemins remis. Projet sans fichier rangé : rendu tel quel.
QJsonObject deposerFichiers(const QJsonObject &projet);
// Contenu d'une image écrite directement dans une valeur (« data:image/png;base64,… ») ; vide sinon
QByteArray imageDirecte(const QString &valeur);

} // namespace motion
