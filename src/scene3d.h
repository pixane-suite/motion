// Menu 3D : formes prêtes (cube, sphère…), mouvements de caméra prêts et éclairages prêts. Les mouvements et les éclairages
// posent des calques et des images clés ordinaires, modifiables ensuite.
#pragma once

#include "projet.h"

namespace motion {

struct Modele3D;

struct Info3D {
    const char *id;                      // formes : « cube »… (fichier du calque : « forme3d:cube »)
    const char *nom;                     // texte français (traduit à l'affichage)
};

const QVector<Info3D> &formes3D();
bool estForme3D(const QString &fichier);
void construireForme(const QString &fichier, Modele3D *m);
Calque calqueForme3D(const QString &id, const Composition &c);

// Mouvement n : une nouvelle caméra et le point autour duquel elle se déplace (« centre »), de t à t + duree. L'image ne change
// pas avant t. Rend l'id de la caméra.
const QVector<Info3D> &mouvementsCamera();
QString poserMouvementCamera(Composition &c, int n, const QVector3D &centre, double t, double duree);

// Éclairage n : des calques Lumière, autour du centre de la composition. Rend leurs id.
const QVector<Info3D> &eclairages3D();
QStringList poserEclairage(Composition &c, int n);

// Une scène complète pour commencer : un sol, un texte en relief, deux formes, un éclairage, une caméra qui tourne.
void poserSceneDepart(Composition &c);

} // namespace motion
