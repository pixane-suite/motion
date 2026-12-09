// Suivi de mouvement dans une vidéo : un ou deux points suivis d'image en image (corrélation normalisée, pyramide
// d'images, précision sous le pixel), puis appliqués à un calque (il suit le mouvement) ou à la vidéo elle-même
// (stabilisation).
#pragma once
#include "projet.h"
#include <QImage>
#include <QPointF>
#include <QVector>
#include <functional>

namespace motion {

struct PisteSuivi {
    QPointF depart;           // dans l'image de la vidéo (pixels)
    int motif = 16;           // demi-côté du carré suivi
    int zone = 48;            // demi-côté de la zone où il est cherché d'une image à l'autre
};

struct ResultatSuivi {
    QVector<double> temps;              // temps de la composition
    QVector<QVector<QPointF>> points;   // [image][piste], dans l'image de la vidéo
    QVector<double> confiance;          // ressemblance la plus faible des pistes (1 : identique)
    QSize taille;                       // taille de l'image de la vidéo
    bool interrompu = false;
    // premier temps où le suivi semble perdu (confiance faible) ; négatif : aucun
    double perdu(double seuil = 0.5) const;
};

// image de la vidéo au temps t de la composition
using ImageSuivie = std::function<QImage(double t)>;
// avance(fait, total) ; faux : arrêter
using AvanceSuivi = std::function<bool(int, int)>;

ResultatSuivi suivre(const ImageSuivie &image, double t0, double t1, double pas, const QVector<PisteSuivi> &pistes,
                     const AvanceSuivi &avance = {});

enum class ApplicationSuivi { Position, PositionRotationEchelle, Coins };

// Coins : quatre points (haut gauche, haut droit, bas droit, bas gauche) ; la cible remplit la composition et
// reçoit l'effet « Épingler les coins » animé (suivi planaire : une image collée sur un écran, un panneau).
// Le calque « cible » suit le mouvement (images clés de position, et rotation / échelle avec deux points) ;
// cible = la vidéo elle-même : stabilisation (le point suivi reste immobile à l'écran).
// Rend faux si un calque manque.
bool appliquerSuivi(Composition &c, const QString &idVideo, const QString &idCible, const ResultatSuivi &r,
                    ApplicationSuivi a);

} // namespace motion
