// Objets 3D (glTF 2.0 : .gltf et .glb ; .obj, .stl et .ply) et scènes en taches (« Gaussian Splatting » : .ply, .splat,
// .spz ; voir nuage3d.h) : lecture des maillages, couleurs et textures, puis dessin en perspective par
// la caméra de la composition (tampon de profondeur, éclairage par les lumières 3D de la scène ou lumière de studio).
// Écrit par nous (pas de bibliothèque externe). Animations du fichier : armature3d.h. Pas encore : compression Draco.
#pragma once

#include "carte3d.h"
#include "nuage3d.h"

#include <QImage>
#include <QMatrix4x4>
#include <QString>
#include <QVector2D>
#include <QVector3D>
#include <QVector4D>
#include <QVector>
#include <memory>
#include <vector>

namespace motion {

struct Scene3D;

struct MatiereModele {
    QVector4D couleur{1, 1, 1, 1};       // couleur de base (sRGB 0..1) et opacité
    QImage texture;                      // couleur de base (ARGB32, non prémultipliée), vide si aucune
    QVector3D emission;                  // lumière propre (0..1)
    float metal = 0, rugosite = 0.5f;    // matière : 0 plastique, 1 métal ; 0 miroir, 1 mat
    QImage textureMetal, textureNormale, textureEmission;   // vert : rugosité, bleu : métal ; petits reliefs ; lumière propre
    float forceNormale = 1;
};

struct SommetModele {
    QVector3D p, n;                      // n nul : normale calculée par triangle
    QVector2D uv;
};

struct PrimitiveModele {
    QVector<SommetModele> sommets;
    QVector<quint32> indices;            // 3 par triangle
    int matiere = -1;
    QVector<QRgb> couleurs;              // par sommet (vide : aucune)
};

struct Armature3D;

struct Modele3D {
    QVector<PrimitiveModele> primitives;
    QVector<MatiereModele> matieres;
    std::shared_ptr<const Armature3D> armature;   // animations du fichier (voir armature3d.h), nul sinon
    std::vector<Tache> taches;           // scène en taches ou nuage de points (alors pas de maillage)
    QVector3D min, max;                  // boîte englobante (unités du fichier)
    int triangles = 0;
    carte3d::Memoire carte;              // ce que la carte graphique en a gardé
    QString erreur;                      // vide si tout va bien
    bool ok() const { return erreur.isEmpty() && (triangles > 0 || !taches.empty()); }
};

const QStringList &extensionsObjets3D();              // « *.gltf », « *.glb »…
bool estObjet3D(const QString &fichier);
void lireObj(const QByteArray &tout, const QString &dossier, Modele3D *m);
void lireStl(const QByteArray &tout, Modele3D *m);

// Lit un fichier (gardé en mémoire tant qu'il ne change pas).
std::shared_ptr<const Modele3D> chargerModele(const QString &fichier);

struct Environnement;

// Profondeur des objets 3D déjà dessinés (deux cases par pixel, dans chaque sens) : des objets qui se croisent s'entrecoupent.
struct ProfondeurObjets {
    int w = 0, h = 0;
    std::vector<float> inverse;          // 1 / distance (0 : rien) ; vide : rien encore, ou gardé par la carte graphique
    std::shared_ptr<void> carte;
};

struct VueModele {
    QMatrix4x4 placement;                // unités du fichier → espace (monde)
    QMatrix4x4 camera;                   // espace → repère de la caméra
    double zoom = 1000, largeur = 1920, hauteur = 1080, echelle = 1;
    const Scene3D *scene = nullptr;      // lumières (nul : lumière de studio)
    QString id;
    bool recoitOmbres = true;
    double brillance = 0;
    QVector3D teinte{1, 1, 1};           // couleur d'une forme prête (multiplie celle de l'objet)
    const Environnement *environnement = nullptr;   // reflets et lumière de ce qui entoure la scène
    double envRotation = 0, envForce = 1;
    bool matiere = false;                // métal et rugosité du calque (sinon ceux du fichier)
    double metal = 0, rugosite = 0.5;
    ProfondeurObjets *profondeur = nullptr;
    bool ecrireProfondeur = true;        // faux : objet transparent, il ne cache pas les suivants
    ReglagesPoints points;               // scène en taches : apparition en points
};

// Dessine l'objet dans img (taille de la composition × echelle), par-dessus ce qui s'y trouve.
void dessinerModele(QImage &img, const Modele3D &m, const VueModele &v);

} // namespace motion
