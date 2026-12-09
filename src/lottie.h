// Export Lottie (JSON lu par les sites, les applications mobiles et de nombreux logiciels) : calques de couleur,
// images (incorporées), formes, textes (changés en tracés), dessins, objets nuls et compositions imbriquées ;
// position, ancrage, échelle, rotation, opacité avec leurs images clés et leurs vitesses ; parents, caches,
// fusions, masques. Ce que Lottie ne sait pas faire (effets, vidéos, 3D…) est signalé dans « avertissements ».
#pragma once

#include "projet.h"

#include <QJsonObject>
#include <QStringList>

namespace motion {

// avecFond = false : sans le calque du fond de la composition (fond transparent)
QJsonObject versLottie(const Projet &p, const Composition &c, QStringList *avertissements = nullptr, bool avecFond = true);

} // namespace motion
