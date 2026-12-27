// Préréglages : effets déjà réglés et animés, posés d'un clic (galerie). Entrées, sorties, transitions, ambiances de
// couleur, styles de titre et fonds animés ; plus ceux que l'utilisateur garde. Tout reste modifiable ensuite.
#pragma once

#include "projet.h"

#include <QStringList>

#include <functional>

namespace motion {

enum class PosePrereglage {
    Entree,         // au début du calque choisi
    Sortie,         // à sa fin
    Transition,     // un calque d'effets, au milieu : la tête de lecture
    Couleurs,       // sur le calque choisi (rien de choisi : un calque d'effets sur toute la composition)
    Titre,          // sur le calque choisi
    Fond,           // un nouveau calque, sous les autres
    Effet,          // un effet du catalogue, réglages de base
    Personnel       // gardé par l'utilisateur
};

struct Prereglage {
    QString id;
    const char *nom;                    // texte français (traduit à l'affichage)
    const char *famille;
    PosePrereglage pose;
    double duree;                       // secondes (entrée, sortie, transition)
    std::function<void(Calque &k, const Composition &c, double a, double b)> regler;
};

const QVector<Prereglage> &prereglages();
const Prereglage *prereglage(const QString &id);

// Calque qui peut recevoir des effets (pas un son, une caméra, une lumière ni un objet nul)
bool accepteEffets(const Calque &k);
// Pose un préréglage dans la composition. « ids » : calques choisis ; « t » : tête de lecture. Rend le nombre de
// calques touchés ; « nouveau » reçoit l'id du calque créé (transition, fond), s'il y en a un.
int poserPrereglage(Composition &c, const QStringList &ids, const Prereglage &p, double t, QString *nouveau = nullptr);

// ---- préréglages gardés par l'utilisateur : un fichier par préréglage (un petit projet avec un seul calque)
bool enregistrerPrereglage(const QString &fichier, const Calque &k, const Composition &c, QString *erreur = nullptr);
// Effets du fichier posés sur le calque, clés ramenées au début du calque. Rend faux si le fichier est illisible.
bool lirePrereglage(const QString &fichier, Calque &modele);
void poserEffetsDe(const Calque &modele, Calque &k);

} // namespace motion
