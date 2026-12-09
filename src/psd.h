// Lecture des calques d'un fichier Photoshop (.psd, 8 bits, RVB ou niveaux de gris) : image, place, opacité,
// visibilité (groupes cachés compris), mode de fusion. Pas de bibliothèque : lu d'après la description du format.
#pragma once

#include <QImage>
#include <QPoint>
#include <QSize>
#include <QString>
#include <QVector>

namespace motion {

struct CalquePsd {
    QString nom;
    QImage image;                       // ARGB32 prémultipliée
    QPoint position;                    // coin haut gauche dans le document
    double opacite = 100;               // 0..100
    bool visible = true;
    QByteArray fusion;                  // code à 4 lettres (« norm », « mul », « scrn »…)
};

// Calques du bas vers le haut ; faux (et « erreur ») si le fichier n'est pas lisible.
bool lirePsd(const QString &chemin, QSize *taille, QVector<CalquePsd> *calques, QString *erreur = nullptr);

} // namespace motion
