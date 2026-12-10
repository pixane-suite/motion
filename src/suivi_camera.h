// Suivi de caméra 3D : des centaines de points suivis dans la vidéo (flux optique de Lucas-Kanade, pyramide, contrôle
// aller-retour), puis la caméra et les points de la scène retrouvés en 3D (matrice essentielle, triangulation,
// placement de chaque image, ajustement de faisceaux). Si la caméra ne fait que tourner sur place (panoramique), seules
// ses rotations sont retrouvées. Le résultat devient une caméra Pixane Motion animée, des objets nuls posés sur des
// points de la scène et un « sol » (plan principal) où poser un titre.
#pragma once

#include "suivi.h"

#include <QSize>
#include <QString>
#include <QVector3D>
#include <QVector>

#include <array>

namespace motion {

struct PoseCamera {
    std::array<double, 9> R{1, 0, 0, 0, 1, 0, 0, 0, 1};   // caméra → monde (lignes), axes : x droite, y bas, z devant
    std::array<double, 3> C{0, 0, 0};                      // place de la caméra dans le monde
    bool ok = false;
};

struct PointScene {
    QVector3D p;          // monde
    int vues = 0;         // images où il est suivi
    double erreur = 0;    // écart moyen (pixels de la vidéo) entre le point projeté et le point suivi
};

struct CameraSuivie {
    QVector<double> temps;              // temps de la composition
    QVector<PoseCamera> poses;          // une par temps
    double focale = 0;                  // pixels de la vidéo
    QSize taille;                       // taille de l'image de la vidéo
    QVector<PointScene> points;
    double erreur = 0;                  // écart moyen (pixels de la vidéo)
    bool rotationSeule = false;         // panoramique : la caméra tourne sans se déplacer
    bool interrompu = false;
    QString probleme;                   // vide : réussi
    int pistes = 0;                     // points suivis dans la vidéo (en tout)
};

struct ReglagesSuiviCamera {
    int points = 500;                   // points suivis à la fois
    double champ = 0;                   // angle de vue horizontal (degrés) ; 0 : le trouver
};

CameraSuivie suivreCamera(const ImageSuivie &image, double t0, double t1, double pas, const ReglagesSuiviCamera &r = {},
                          const AvanceSuivi &avance = {});

// Projette un point du monde dans l'image de la vidéo (faux s'il est derrière la caméra).
bool projeterPose(const PoseCamera &pose, double focale, QSize taille, const QVector3D &p, QPointF *ecran);

// Angles (degrés) tels que R = Rz(z) · Ry(y) · Rx(x) (ordre des rotations d'un calque 3D de Pixane Motion).
void anglesDepuis(const std::array<double, 9> &R, double *x, double *y, double *z);

// Crée dans la composition une caméra animée qui reproduit celle de la vidéo, des objets nuls 3D sur des points de la
// scène (nombre choisi) et un nul « sol » couché sur le plan principal de la scène. Rend l'id de la caméra (vide : rien).
QString appliquerCamera(Composition &c, const QString &idVideo, const CameraSuivie &cs, int nuls = 8);

} // namespace motion
