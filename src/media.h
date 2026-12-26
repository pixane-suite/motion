// Vidéos et sons par FFmpeg : informations d'un fichier, image d'une vidéo à un temps donné (rotation des vidéos de
// téléphone, transparence ProRes 4444 / WebM), son décodé en 48 kHz stéréo et mélange du son d'une composition.
#pragma once

#include "projet.h"

#include <QHash>
#include <QImage>
#include <QMutex>
#include <QString>

#include <memory>
#include <vector>

namespace motion {

struct InfoMedia {
    bool ok = false;
    bool video = false, audio = false, fixe = false;   // fixe : une seule image (photo lue par FFmpeg)
    int largeur = 0, hauteur = 0;                      // rotation comprise
    double duree = 0, ips = 0;
    bool alpha = false;
};

InfoMedia lireInfos(const QString &fichier);

class LecteurVideo;

// Images des vidéos d'un projet (un lecteur par fichier). Sûr entre fils.
class Videos
{
public:
    Videos();
    ~Videos();
    // image (ARGB32 prémultiplié) de la source au temps donné (secondes dans la source) ; nulle hors de la vidéo
    QImage image(const QString &fichier, double temps);
    void oublier();
    // décodage par la carte graphique (D3D11VA, sinon NVDEC ; repli sur le processeur). Oui par défaut.
    static void utiliserMateriel(bool oui);
    static bool materiel();
    // comment le fichier est décodé : « d3d11va », « cuda » ou « processeur » (vide : pas encore ouvert)
    QString decodage(const QString &fichier);

private:
    QMutex m_verrou;
    QHash<QString, std::shared_ptr<LecteurVideo>> m_lecteurs;
};

// Images des vidéos pour un calcul à plusieurs fils (exportation) : demandées à peu près dans l'ordre, décodées une fois.
class VideosPartagees
{
public:
    explicit VideosPartagees(int images);   // images brutes gardées au moins par lecteur
    ~VideosPartagees();
    QImage image(const QString &fichier, double temps);

private:
    struct Suite;
    const int m_images;
    QMutex m_verrou;
    QHash<QString, std::vector<std::shared_ptr<Suite>>> m_suites;
    quint64 m_usage = 0;
};

constexpr int FREQUENCE_SON = 48000;   // tout le son est mélangé en 48 kHz stéréo, nombres à virgule entrelacés

// Son entier d'un fichier, décodé une fois (gardé en mémoire) ; vide si le fichier n'a pas de son.
// attendre = faux : rend un son vide s'il n'est pas encore décodé (et lance le décodage) ; pour la lecture.
std::shared_ptr<const QVector<float>> sonDe(const QString &fichier, bool attendre = true);
// Son déjà décodé ? (pour dessiner les formes d'onde sans attendre)
bool sonPret(const QString &fichier);
// Crêtes du son par centième de seconde (0..1, gauche et droite mélangées) ; vide si pas prêt ou sans son.
std::shared_ptr<const QVector<float>> cretesSon(const QString &fichier);
// Décode le son en arrière-plan (à l'import, pour que la lecture démarre sans attendre).
void prechaufferSon(const QString &fichier);

// La composition (ou une composition imbriquée) a-t-elle du son ?
bool aDuSon(const Projet &p, const Composition &c, int profondeur = 0);
// Mélange le son de la composition de t0 (secondes) pendant n échantillons : sortie[2 * n] (gauche, droite).
void mixerSon(const Projet &p, const Composition &c, double t0, int n, float *sortie, int profondeur = 0,
              bool attendre = true);

// Erreurs de FFmpeg (décodage, encodage) écrites dans le journal de bord (journal_bord.h).
void journalFFmpeg();

} // namespace motion
