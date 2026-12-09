// Page web interactive : un seul fichier .html avec l'animation (Lottie) et son lecteur (lottie-web, MIT), qui se
// joue au chargement, quand elle apparaît, au survol, au clic (aller-retour ou par étapes), en suivant le défilement
// de la page ou la souris. Rien à installer sur le site : le fichier se suffit à lui-même.
#pragma once

#include <QJsonObject>
#include <QString>
#include <QVector>

namespace motion {

enum class Declencheur { Chargement, Visible, Survol, Clic, Defilement, Souris };

struct ReglagePage {
    Declencheur declencheur = Declencheur::Chargement;
    bool boucle = false;                // Chargement, Visible
    bool uneFois = false;               // Visible : ne rejoue pas en revenant
    QVector<double> etapes;             // Clic : arrêts (secondes) ; vide = aller-retour
    QString titre;                      // titre de la page et texte pour les lecteurs d'écran
    QString essai;                      // script ajouté à la fin (essais seulement)
};

// lecteurJs : le texte de lottie.min.js
QString pageInteractive(const QJsonObject &lottie, const ReglagePage &r, const QString &lecteurJs);

} // namespace motion
