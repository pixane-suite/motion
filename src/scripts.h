// Scripts (JavaScript, moteur de Qt) : un script reçoit l'objet « motion » pour lire et changer le projet (calques,
// valeurs, images clés, comportements…). Il travaille sur une copie : le projet n'est remplacé que si le script se
// termine sans erreur (une seule étape d'Annuler). Arrêté au bout de « limite » secondes (boucle sans fin).
#pragma once

#include "projet.h"

#include <QStringList>

namespace motion {

struct ResultatScript {
    bool ok = false;
    QString erreur;                     // message et ligne
    QStringList messages;               // motion.ecrire(…)
    QStringList choisis;                // calques à choisir après le script (motion.choisir)
};

ResultatScript lancerScript(Projet &p, const QString &code, double temps, const QStringList &choisis, double limite = 20);

} // namespace motion
