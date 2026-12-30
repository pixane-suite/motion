// Animations des objets 3D (glTF) : déplacement des morceaux, squelettes (peau qui suit les os) et déformations.
#pragma once

#include "modele3d.h"

#include <QQuaternion>
#include <array>

namespace motion {

struct NoeudModele {
    int parent = -1;
    bool matrice = false;                // place donnée par une matrice (jamais animée)
    QMatrix4x4 m;
    QVector3D t, s{1, 1, 1};
    QQuaternion r;
    std::vector<float> poids;            // des déformations
};

struct CanalModele {
    enum Cible { Place, Rotation, Echelle, Poids } cible = Place;
    enum Passage { Lineaire, Palier, Courbe } passage = Lineaire;
    int noeud = 0, comp = 3;             // nombres par clé
    std::vector<float> temps, valeurs;   // courbe : arrivée, valeur, départ pour chaque clé
};

struct AnimationModele {
    QString nom;
    double duree = 0;
    std::vector<CanalModele> canaux;
};

struct PeauModele {
    std::vector<int> os;
    std::vector<QMatrix4x4> inverses;
};

// Une primitive telle qu'elle est dans le fichier, avant d'être placée
struct SourceModele {
    int noeud = 0, peau = -1;
    QVector<SommetModele> sommets;
    std::vector<std::array<quint16, 4>> os;
    std::vector<std::array<float, 4>> poids;
    struct Deformation { std::vector<QVector3D> p, n; };
    std::vector<Deformation> deformations;
};

struct Armature3D {
    std::vector<NoeudModele> noeuds;
    std::vector<int> ordre;              // les parents avant leurs enfants
    std::vector<PeauModele> peaux;
    std::vector<AnimationModele> animations;
    std::vector<SourceModele> sources;   // une par primitive de Modele3D
};

// Place les sommets de m (animation < 0 : pose de repos).
void poserArmature(Modele3D &m, const Armature3D &a, int animation, double temps);

// L'objet à cet instant de son animation (l'objet lui-même s'il n'en a pas).
std::shared_ptr<const Modele3D> modeleAnime(const std::shared_ptr<const Modele3D> &m, int animation, double temps);

// Temps dans l'animation : vitesse (1 = normale, négative : à l'envers), répétée ou arrêtée au bout.
double tempsAnimation(double secondes, double vitesse, double decalage, double duree, bool boucle);

} // namespace motion
