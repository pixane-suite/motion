// Dossiers de Pixane Motion, réglables dans Édition > Préférences (registre, clés « dossiers/… »), comme dans Pixane Video.
#pragma once

#include <QString>

namespace dossiers {

enum class Genre { Projets, Exportations, Sauvegardes, Travail };

QString defaut(Genre g);              // dossier proposé de base
QString dossier(Genre g);             // dossier réglé (ou celui de base), sans le créer
void regler(Genre g, const QString &chemin);  // vide : revenir au dossier de base

QString projets();                    // Documents\Pixane Motion
QString exportations();               // Vidéos (ou le dernier dossier choisi pour une exportation)
QString sauvegardes();                // %LOCALAPPDATA%\Pixane\Pixane Motion\sauvegardes (créé)
// Dossier de travail (%LOCALAPPDATA%\Pixane\Pixane Motion\travail) : fichiers des exportations en cours…
// « sous » : sous-dossier, créé au besoin.
QString travail(const QString &sous = QString());

// Modèles de titres partagés avec Pixane Video (%LOCALAPPDATA%\Pixane\modeles-titres : <nom>.pixmot + <nom>.png) ;
// PIXANE_MODELES_TITRES=<dossier> pour les essais.
QString modelesTitres();

qint64 taille(const QString &chemin); // place prise par un dossier (octets)
bool vider(const QString &chemin);    // efface le contenu d'un dossier (pas le dossier)

} // namespace dossiers
