// Import d'une animation Lottie (.json, Bodymovin) : chaque calque Lottie devient des calques de Pixane Motion
// modifiables (formes en tracés de Bézier, couleurs unies, images, textes, objets nuls, compositions imbriquées), avec
// leurs images clés (vitesses comprises), parents, masques et caches. Ce qui n'a pas d'équivalent est signalé.
#pragma once

#include "projet.h"

#include <QStringList>

namespace motion {

struct ImportLottie {
    QVector<Composition> compositions;   // la première : l'animation elle-même ; ensuite ses compositions imbriquées
    QStringList images;                  // fichiers d'images utilisés (à ajouter aux médias du projet)
    QStringList avertissements;
    QString erreur;                      // non vide : rien n'a pu être lu
    bool ok() const { return erreur.isEmpty() && !compositions.isEmpty(); }
};

// dossierImages : où écrire les images incluses dans le fichier (base64)
ImportLottie importerLottie(const QString &fichier, const QString &dossierImages);
ImportLottie importerLottieJson(const QJsonObject &racine, const QString &dossierJson, const QString &dossierImages,
                                const QString &nom);
bool estLottie(const QString &fichier);  // .json qui ressemble à une animation Lottie (ou .lottie non zippé)

} // namespace motion
