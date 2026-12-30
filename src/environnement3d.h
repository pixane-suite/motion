// Environnement 3D : ce qui entoure la scène et se reflète dans les objets (studio, ciel, soir, néons, ou une image
// panoramique .hdr, .jpg, .png). Il éclaire aussi les objets. Écrit par nous ; calculs en lumière linéaire.
#pragma once

#include "scene3d.h"

#include <QImage>
#include <QMatrix4x4>
#include <QVector3D>
#include <cmath>
#include <memory>
#include <vector>

namespace motion {

struct PanoramaEnv {
    int w = 0, h = 0;
    std::vector<QVector3D> px;           // lumière linéaire
    QVector3D en(const QVector3D &dir) const;     // dir normée (Y vers le bas, Z vers le fond)
};

struct Environnement {
    std::vector<PanoramaEnv> niveaux;    // de plus en plus flous : reflets d'une matière de plus en plus rugueuse
    PanoramaEnv diffus;                  // lumière reçue de tout l'environnement, selon la direction de la surface
    float fond = 1;                      // image de fond : à multiplier par cette valeur
    bool hdr = true;
    quint64 numero = 0;                  // un par environnement chargé (carte graphique)
    QString erreur;
    bool ok() const { return !niveaux.empty(); }
    QVector3D reflet(const QVector3D &dir, float rugosite) const;
};

const QVector<Info3D> &environnements3D();        // ceux du logiciel : « studio »…
// id d'un environnement du logiciel, ou fichier (gardé en mémoire tant qu'il ne change pas).
std::shared_ptr<const Environnement> chargerEnvironnement(const QString &id);
QImage dessinerFond(const Environnement &e, const QMatrix4x4 &camera, double zoom, double largeur, double hauteur, const QSize &taille,
                    double rotation, double force);

inline float versLineaire(float x)
{
    return x <= 0.04045f ? x / 12.92f : std::pow((x + 0.055f) / 1.055f, 2.4f);
}
inline QVector3D versLineaire(const QVector3D &c) { return {versLineaire(c.x()), versLineaire(c.y()), versLineaire(c.z())}; }
// lumière → couleur d'écran ; ce qui dépasse le blanc s'arrondit au lieu de s'écraser
QVector3D versEcran(const QVector3D &c);
QVector3D tournerY(const QVector3D &d, float cosinus, float sinus);

} // namespace motion
