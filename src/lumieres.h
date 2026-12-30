// Lumières 3D : éclairage des calques 3D (lumière ponctuelle, projecteur, parallèle, ambiante), reflets et ombres
// portées d'un calque 3D sur un autre. Les calques sont plats : leur normale est la même partout ; l'éclairage est
// calculé sur une grille fine puis lissé, les ombres en lançant un rayon vers la lumière à travers les calques qui
// projettent une ombre (leur transparence, adoucie, fait l'ombre).
#pragma once

#include <QImage>
#include <QMatrix4x4>
#include <QRectF>
#include <QString>
#include <QTransform>
#include <QVector3D>
#include <QVector>
#include <functional>
#include <memory>
#include <vector>

namespace motion {

struct LumiereScene {
    int genre = 0;                       // 0 ponctuelle, 1 projecteur, 2 parallèle, 3 ambiante
    QVector3D position, direction;       // direction : de la lumière vers le point visé (normée)
    QVector3D couleur;                   // couleur × intensité (1 = 100 %)
    double cosExterieur = -1, cosInterieur = -1;   // projecteur : bord du cône, début de l'adoucissement
    double portee = 0;                   // > 0 : la lumière s'éteint à cette distance
    bool ombres = false;
    double obscurite = 0.65;             // 0..1
};

struct ProjecteurOmbre {
    QString id;
    QVector3D origine, ex, ey;           // plan du calque : origine + u ex + v ey (u, v : coordonnées du calque)
    QImage alpha;                        // contenu du calque (coordonnées du calque, réduit), adouci
    QRectF rect;                         // rectangle du contenu (coordonnées du calque)
    double echelle = 1;                  // pixels de « alpha » par unité du calque
};

// Ombre d'un objet 3D : l'objet vu depuis une lumière (voir ombres3d.cpp)
struct OmbreMaillage {
    QString id;
    int lumiere = 0;                     // numéro dans Scene3D::lumieres
    bool perspective = false;
    QVector3D oeil, ax, ay, az;          // repère de la carte
    float demi = 1, rayon = 1;           // demi-ouverture (tangente) ou demi-largeur ; taille de l'objet
    int nf = 0, ng = 0;
    std::vector<float> fine, grosse, plein;   // distances (n × n), part remplie des cases de la grosse
};

struct Environnement;

struct Scene3D {
    QVector<LumiereScene> lumieres;
    QVector<ProjecteurOmbre> ombres;
    QVector<OmbreMaillage> maillages;
    QVector3D camera;
    std::shared_ptr<const Environnement> environnement;   // nul : aucun
    double env_rotation = 0, env_force = 1;
    quint64 numero = 0;                  // un par scène préparée (carte graphique) ; 0 : inconnue
    bool active() const { return !lumieres.isEmpty(); }
};

// Éclaire l'image d'un calque 3D (déjà projetée dans la composition). monde : calque → espace ; versImage :
// calque → pixels de l'image ; brillance 0..1 (reflets).
void eclairer(QImage &img, const Scene3D &s, const QMatrix4x4 &monde, const QTransform &versImage, const QString &id,
              bool recoitOmbres, double brillance);

// Lumière reçue au point p de normale n (normée, du côté de la caméra) ; vue : du point vers la caméra (normée).
// diffus : à multiplier par la couleur ; reflet : à ajouter (0..1 par canal).
void lumiereEn(const Scene3D &s, const QVector3D &p, const QVector3D &n, const QVector3D &vue, const QString &id,
               bool recoitOmbres, double brillance, QVector3D *diffus, QVector3D *reflet);

// Part de lumière arrêtée (0..1) par les calques qui font de l'ombre, entre le point P et la lumière L.
// n : normale au point (ombre d'un objet 3D sur lui-même) ; nulle : pas d'ombre sur lui-même.
double ombreEn(const Scene3D &s, const LumiereScene &l, const QVector3D &p, const QString &id, const QVector3D &n = {});

// Part (0..1) de la lumière cachée au point p par cet objet ; lui : le point est sur l'objet lui-même.
double ombreMaillage(const OmbreMaillage &o, const QVector3D &p, const QVector3D &n, bool lui);
struct Modele3D;
// placement : unités du fichier → espace ; douceurs : une par lumière (pixels) ; finesse : côté de la carte (cases)
void ajouterOmbreModele(Scene3D &s, const Modele3D &m, const QMatrix4x4 &placement, const QString &id, const QVector<double> &douceurs,
                        int finesse = 1024);

// Lumière qui arrive au point p : pour chaque lumière (sauf ambiante), f(direction vers elle, couleur reçue de face, n·l).
void chaqueLumiere(const Scene3D &s, const QVector3D &p, const QVector3D &n, const QString &id, bool recoitOmbres,
                   const std::function<void(const QVector3D &, const QVector3D &, double)> &f);

} // namespace motion
