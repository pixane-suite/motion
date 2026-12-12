// Exportation de Pixane Motion : catalogue de tous les formats que notre FFmpeg (LGPL) sait écrire, et encodage
// image par image d'une composition. Utilisé par le programme à part pixane-motion-export.exe (file d'exportation),
// pour que la fenêtre reste libre pendant le calcul.
#pragma once

#include "projet.h"

#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

#include <functional>

namespace motion {

enum class GenreExport { Video, Animation, Images, Son };

struct FormatExport {
    QString id;
    const char *nom;               // N_() : traduit à l'affichage
    const char *famille;
    const char *description;
    GenreExport genre;
    QString extension;             // sans le point
    QString conteneur;             // muxer FFmpeg (vide : d'après l'extension)
    QStringList encodeurs;         // essayés dans l'ordre (carte graphique d'abord)
    QStringList formatsPixels;     // préférés, dans l'ordre (le premier que l'encodeur accepte)
    QStringList formatsAlpha;      // avec transparence (vide : pas de transparence possible)
    bool qualite = true;           // curseur de qualité utile
    QString encodeurSon;           // vide : pas de son dans ce format
    QVector<QPair<QString, QString>> options;   // options de l'encodeur
    bool pair = true;              // largeur et hauteur paires obligatoires
};

const QVector<FormatExport> &formatsExport();
const FormatExport *formatExport(const QString &id);

struct ReglagesExport {
    QString format = QStringLiteral("mp4_h264");
    QString fichier;               // pour une suite d'images : le nom du 1er fichier (nom_00000.png)
    QString composition;           // id (vide : la composition active)
    double debut = 0, fin = -1;    // secondes (fin < 0 : jusqu'au bout)
    double echelle = 1.0;          // taille de sortie (1 = taille de la composition)
    int qualite = 80;              // 0..100
    bool alpha = true;             // garder la transparence si le format le permet
    bool son = true;
    QJsonObject reglages;          // valeurs publiées choisies (par nom)
    bool rapide = false;           // aperçu : dessiné directement à la taille de sortie (plus vite, un peu moins fin)
    double duree = 0;              // > 0 : durée voulue (début et fin protégés gardés, le milieu s'étire)

    QJsonObject versJson() const;
    static ReglagesExport depuisJson(const QJsonObject &o);
};

// Appelé après chaque image ; renvoyer faux arrête l'exportation (fichier incomplet effacé).
using SuiviExport = std::function<bool(int fait, int total)>;

struct ResultatExport {
    bool ok = false;
    QString erreur;
    QString encodeur;              // encodeur réellement utilisé (ex. h264_nvenc)
    int images = 0;
};

ResultatExport exporter(const Projet &p, const ReglagesExport &r, const SuiviExport &suivi);

// Nom de fichier proposé : <dossier>/<nom de la composition>.<ext> (suite : <nom>_00000.<ext>)
QString nomPropose(const QString &dossier, const QString &nomComp, const FormatExport &f);
// Images d'une exportation (pour la barre d'avancement)
int nombreImages(const Composition &c, const ReglagesExport &r);

} // namespace motion
