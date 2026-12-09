// Rendu en ligne de commande (pixane-motion-export avec des options lisibles), pour les scripts et les rendus en
// série : un projet, une composition, un fichier de sortie, des valeurs publiées, ou un tableau CSV (une ligne = un
// rendu). Sans interface : lu par pixane_motion_export.cpp et essayé par essai_coeur.
#pragma once

#include "exportation.h"

#include <QPair>
#include <QStringList>

namespace motion {

struct OptionsRendu {
    enum class Action { Rendre, Aide, Formats, Compositions } action = Action::Rendre;
    QString projet, sortie, format, composition, tableau;
    double debut = 0, fin = -1, echelle = 1, duree = 0;
    int qualite = 80;
    bool son = true, alpha = true, silencieux = false;
    QVector<QPair<QString, QString>> valeurs;   // --valeur "Nom=texte"
    QString erreur;
};

// arguments sans le nom du programme
OptionsRendu lireOptions(const QStringList &args);
// les rendus à faire (un par ligne du tableau, sinon un seul)
QVector<ReglagesExport> preparerRendus(const OptionsRendu &o, const Projet &p, QString *erreur);
// format d'après l'extension du fichier (mp4 → mp4_h264, png → suite PNG…) ; vide si inconnu
QString formatDepuisExtension(const QString &fichier);

QString texteAide();
QString texteFormats();
QString texteCompositions(const Projet &p);

} // namespace motion
