// Façon d'écrire le temps (règle de la ligne de temps, compteur sous l'image) : secondes (2,50 s, au départ :
// le plus clair pour un débutant), secondes et images (2 s 12 i) ou numéro d'image (60). Seulement l'affichage : le projet et les images clés ne changent pas.
#pragma once

#include <QString>

class QWidget;

namespace temps_affiche {
enum class Facon { Images, Secondes, Numero };
Facon facon();                 // choix de l'utilisateur (« affichage/temps »)
void regler(Facon f);
// première ouverture : secondes ou secondes et images, au choix (rien n'est imposé) ; plus jamais ensuite.
// image : la fenêtre photographiée là, pour les essais, puis « secondes » est choisi
void demander(QWidget *parent, const QString &image = {});
QString nom(Facon f);          // texte du choix, avec un exemple
QString compteur(double t, double ips);                 // sous l'image
QString secondeImages(qint64 s, int images);             // sur la règle : 1 s ; 12 i ; 1 s 12 i (jamais 0:00:01, pris pour 1 seconde)
QString seconde(double s, int decimales);               // sur la règle : 1 ; 1,50 ; 1:15,50
}
