// Placer les calques sans calcul : aligner, répartir, ajuster à la composition, remettre une valeur d'origine ;
// et les fichiers du projet : remplacer un média, retrouver un fichier déplacé.
#pragma once

#include "projet.h"
#include "rendu.h"

#include <QRectF>
#include <QStringList>

namespace motion {

enum class Bord { Gauche, MilieuH, Droite, Haut, MilieuV, Bas };
enum class Ajustement { Entier, Remplir, Etirer, Largeur, Hauteur };

// place d'un calque dans la composition au temps t (rectangle droit autour de lui) ; vide : rien à voir
QRectF placeCalque(Rendu &r, const Projet &p, const Composition &c, const Calque &k, double t);
// déplace un calque de d (pixels de la composition), parent compris ; image clé si sa position est animée
void pousserCalque(const Composition &c, Calque &k, double t, QPointF d);
// point d'ancrage en q (repère du calque) ; la position suit : l'image ne bouge pas (calques 2D)
void deplacerAncrage(const Composition &c, Calque &k, double t, QPointF q);
// un autre parent (vide : aucun) : le calque garde sa place à l'écran au temps t (calques 2D) ; refusé (faux) si ce parent
// est le calque lui-même ou l'un de ses enfants
bool changerParent(const Composition &c, Calque &k, const QString &parent, double t);
bool descendDe(const Composition &c, const QString &id, const QString &ancetre);   // vrai aussi pour id = ancetre
// aligne les calques sur la composition, ou entre eux (surChoix : sur le rectangle qui les entoure tous)
int alignerCalques(Rendu &r, Projet &p, const QStringList &ids, Bord b, bool surChoix, double t);
// même espace entre les calques ; les deux du bord ne bougent pas (au moins trois calques)
int repartirCalques(Rendu &r, Projet &p, const QStringList &ids, bool horizontal, double t);
int ajusterCalques(Rendu &r, Projet &p, const QStringList &ids, Ajustement a, double t);
// valeur d'origine d'une propriété de la transformation (vide : pas de valeur d'origine connue)
QVector<double> valeurOrigine(const Composition &c, const Calque &k, const QString &prop);

// un autre fichier à la place de « ancien » : dans tout le projet, ou dans un seul calque. Le calque garde sa taille à
// l'écran. largeur / hauteur : celles du nouveau (0 : son)
int remplacerFichier(Projet &p, const QString &ancien, const Media &nouveau, const QString &idCalque = {});
// fichiers du projet introuvables sur le disque
QStringList fichiersManquants(const Projet &p);

} // namespace motion
