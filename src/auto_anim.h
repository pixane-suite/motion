// « Animer automatiquement » : une entrée pour chaque élément d'une affiche, choisie d'après ce qu'il est et sa
// place (fond : lent zoom ; texte : lettres qui montent ; petit élément : rebond ; grand : glisse depuis le bord le
// plus proche), dans l'ordre de lecture (haut -> bas, gauche -> droite), décalées les unes des autres.
#pragma once

#include "projet.h"

namespace motion {

class Rendu;

struct ReglageAuto {
    double debut = 0;                   // secondes
    double ecart = 0.18;                // entre deux éléments
    double duree = 0.8;                 // d'une entrée
    bool zoomFond = true;
};

// ids vides : tous les calques visibles. Les propriétés déjà animées ne sont pas touchées. Rend le nombre de
// calques animés.
int animerAutomatiquement(const Projet &p, Composition &c, const QStringList &ids, const ReglageAuto &r, Rendu &rendu);

} // namespace motion
