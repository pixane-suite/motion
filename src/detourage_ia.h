// Détourage par l'IA (rotoscopie) : un élément d'une vidéo, montré par un cadre sur une image, est suivi image par image
// par le moteur IA de la Suite Pixane (pixane-ia.exe, installé avec Pixane Video : SAM 2.1 « tiny » de Meta, licence
// Apache 2.0). Le résultat, un fichier .masques (un masque par image de la vidéo), devient la transparence du calque.
#pragma once

#include "projet.h"

#include <QByteArray>
#include <QImage>
#include <QPair>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QVector>

namespace motion {

// Fichier .masques : « PXMASQ01 », largeur, hauteur (u32), images par seconde (f64), première image (i32), nombre
// (u32), puis pour chaque image : taille (u32) et masque compressé (zlib, 0 / 255 par pixel ; taille 0 : rien).
struct FichierMasques {
    int largeur = 0, hauteur = 0, premiere = 0;
    double ips = 25;
    QVector<QByteArray> z;
    bool ouvrir(const QString &chemin);
    bool ecrire(const QString &chemin) const;
    // masque (Grayscale8) de l'image n° « numero » de la vidéo ; avant la première ou après la dernière : la plus proche
    QImage masque(int numero) const;
    void ajouter(const QImage &masque);   // pour les essais
};

// Fichier .texte du moteur IA (élément enlevé) : pour chaque image refaite, un rectangle de pixels RGBA à recoller
// (A = part refaite). « PXTEXT01 », largeur, hauteur (u32), ips (f64) ; morceaux : x, y, l, h (i32) + RGBA zlib ;
// table (u64 début, u32 taille) par image ; pour finir : position de la table (u64), première (i32), nombre (u32),
// « PXTEXT01 ».
struct FichierRetouches {
    QString chemin;
    int largeur = 0, hauteur = 0, premiere = 0;
    double ips = 25;
    QVector<QPair<quint64, quint32>> table;
    bool ouvrir(const QString &fichier);
    // morceau de l'image n° « numero » (rectangle en pixels du fichier) ; faux : rien à recoller
    bool lire(int numero, QRect &rect, QImage &rgba) const;
};
// Recolle sur l'image de la vidéo ce que l'IA a refait (élément enlevé)
void appliquerRetoucheIA(QImage &image, const QString &fichier, double tempsSource);

// Masque à ce temps de la vidéo (fichier gardé en mémoire tant qu'il ne change pas) ; nul si illisible
QImage masqueIA(const QString &fichier, double tempsSource);
// La transparence de l'image d'une vidéo suit le masque (inversé, élargi ou resserré, adouci selon le calque)
void appliquerDetourageIA(QImage &image, const Calque &k, double t, double tempsSource);

// Moteur IA de la Suite : pixane-ia.exe (variable PIXANE_IA, à côté de Pixane Motion, ou dans Pixane Video) ; vide :
// introuvable
QString programmeIA();
QString dossierModelesIA();           // %LOCALAPPDATA%\Pixane\modeles
QStringList modelesSuiviManquants();  // fichiers suivi-*.onnx absents
QStringList modelesEffacementManquants();  // pp-ocrv4-det.onnx, lama-pixane.onnx

} // namespace motion
