// Scènes 3D en taches (« Gaussian Splatting ») et nuages de points : des centaines de milliers de petites taches de couleur,
// rangées par profondeur et fondues l'une sur l'autre. Écrit par nous (pas de bibliothèque externe, sauf zlib pour .spz).
#pragma once

#include <QByteArray>
#include <QColor>
#include <QImage>
#include <QString>
#include <QVector3D>

#include <vector>

namespace motion {

struct Modele3D;
struct VueModele;

// Une tache : centre, étendue (matrice symétrique : xx, xy, xz, yy, yz, zz) et couleur. Y vers le haut, Z vers l'avant.
struct Tache {
    float p[3];
    float c[6];
    QRgb couleur;                        // non prémultipliée, opacité dans l'alpha
};

// L'état « points » des taches pas encore révélées, et la part déjà révélée (l'image complète).
struct ReglagesPoints {
    double revele = 1;                   // 0 : points partout, 1 : image complète
    double doux = 0.25;                  // largeur du passage de l'un à l'autre
    int sens = 1;                        // 0 partout à la fois, 1 du centre, 2 de bas en haut, 3 de gauche à droite
    double visibles = 1;                 // part des points montrés
    double taille = 0.12;                // des points, par rapport à la vraie tache
    double dispersion = 0;               // déplacement au hasard (unités du fichier)
    double finesse = 1;                  // du mouvement : plus grand = plus petits tourbillons
    double phase = 0;                    // temps × vitesse du mouvement
    double teinte = 0;                   // 0 couleur d'origine, 1 couleur choisie
    QColor couleur = Qt::white;
    double proche = 0;                   // rien de plus près que ça de la caméra (pixels de la composition)
    bool allege = false;                 // aperçu : une très grande scène perd une partie de ses taches
};

// Lecture des formats ; m->erreur dit ce qui ne va pas. .ply : taches, nuage de points ou maillage.
void lireSplat(const QByteArray &tout, Modele3D *m);
void lireSpz(const QByteArray &tout, Modele3D *m);
void lirePly(const QByteArray &tout, Modele3D *m);

void dessinerNuage(QImage &img, const Modele3D &m, const VueModele &v);

} // namespace motion
