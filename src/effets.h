// Effets d'image de Pixane Motion (sur des images ARGB32 prémultipliées, de la taille de la composition).
#pragma once

#include "projet.h"

#include <QImage>
#include <QString>
#include <QStringList>

namespace motion {

struct DescriptionParam {
    QString id;
    const char *nom;          // texte français (traduit à l'affichage)
    QVector<double> defaut;
    double min, max;
    bool couleur = false;     // 3 nombres 0..255
    QVector<const char *> choix;   // non vide : liste de choix (valeur = numéro du choix)
};

struct DescriptionEffet {
    QString type;
    const char *nom;
    const char *famille;
    QVector<DescriptionParam> params;
};

const QVector<DescriptionEffet> &catalogueEffets();
const DescriptionEffet *descriptionEffet(const QString &type);
Effet nouvelEffet(const QString &type);

// Flou gaussien (approché par 3 flous en boîte), rayon en pixels ; horizontal / vertical séparables.
void flouter(QImage &img, double rayonX, double rayonY);
// Carte de déplacement : chaque pixel est pris plus loin selon le canal (0 luminosité, 1 rouge, 2 vert, 3 bleu,
// 4 transparence) de la carte (gris moyen : ne bouge pas), jusqu'à « force » pixels
void deplacerPar(QImage &img, const QImage &carte, double forceH, double forceV, int canalH, int canalV);
// Applique un effet au temps t ; « echelle » : taille de l'aperçu (1 = pleine taille), pour les rayons.
// « ips » : images par seconde de la composition (durée de l'obturateur des effets qui ont leur flou de mouvement).
void appliquerEffet(QImage &img, const Effet &e, double t, double echelle, double ips = 25);

} // namespace motion
