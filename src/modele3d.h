// Objets 3D (glTF 2.0 : .gltf et .glb) : lecture des maillages, couleurs et textures, puis dessin en perspective par
// la caméra de la composition (tampon de profondeur, éclairage par les lumières 3D de la scène ou lumière de studio).
// Écrit par nous (pas de bibliothèque externe). Pas encore : animations et squelettes du fichier, compression Draco.
#pragma once

#include <QImage>
#include <QMatrix4x4>
#include <QString>
#include <QVector2D>
#include <QVector3D>
#include <QVector4D>
#include <QVector>
#include <memory>

namespace motion {

struct Scene3D;

struct MatiereModele {
    QVector4D couleur{1, 1, 1, 1};       // couleur de base (sRGB 0..1) et opacité
    QImage texture;                      // couleur de base (ARGB32, non prémultipliée), vide si aucune
    QVector3D emission;                  // lumière propre (0..1)
};

struct SommetModele {
    QVector3D p, n;                      // n nul : normale calculée par triangle
    QVector2D uv;
};

struct PrimitiveModele {
    QVector<SommetModele> sommets;
    QVector<quint32> indices;            // 3 par triangle
    int matiere = -1;
};

struct Modele3D {
    QVector<PrimitiveModele> primitives;
    QVector<MatiereModele> matieres;
    QVector3D min, max;                  // boîte englobante (unités du fichier)
    int triangles = 0;
    QString erreur;                      // vide si tout va bien
    bool ok() const { return erreur.isEmpty() && triangles > 0; }
};

// Lit un fichier .gltf / .glb (gardé en mémoire tant que le fichier ne change pas).
std::shared_ptr<const Modele3D> chargerModele(const QString &fichier);

struct VueModele {
    QMatrix4x4 placement;                // unités du fichier → espace (monde)
    QMatrix4x4 camera;                   // espace → repère de la caméra
    double zoom = 1000, largeur = 1920, hauteur = 1080, echelle = 1;
    const Scene3D *scene = nullptr;      // lumières (nul : lumière de studio)
    QString id;
    bool recoitOmbres = true;
    double brillance = 0;
};

// Dessine l'objet dans img (taille de la composition × echelle), par-dessus ce qui s'y trouve.
void dessinerModele(QImage &img, const Modele3D &m, const VueModele &v);

} // namespace motion
