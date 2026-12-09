// Feuille d'exposition : opérations sur des groupes d'images clés (copier / coller, étirer, inverser, répartir, aller
// à la clé suivante). Sans interface : utilisé par la ligne de temps et la fenêtre, et essayé par essai_coeur.
#pragma once

#include "projet.h"

namespace motion {

struct RefCle {
    QString calque, prop;
    int indice = -1;
};

struct CleCopiee {
    QString calque, prop;
    double decalage = 0;      // temps depuis la première clé copiée
    ImageCle cle;
};

// tous les chemins animables d'un calque (propriétés, masques, animations de texte, effets)
QStringList cheminsAnimables(const Calque &k);
// les clés d'un calque à ce temps (toutes ses propriétés)
QVector<RefCle> clesAuTemps(const Calque &k, double t, double tolerance);
// temps de toutes les clés des calques donnés (tous si la liste est vide), triés, sans doublon
QVector<double> tempsDesCles(const Composition &c, const QStringList &calques);

QVector<CleCopiee> copierCles(const Composition &c, const QVector<RefCle> &refs);
// colle au temps t ; si toutes les clés viennent d'un seul calque et que « cible » est donné, elles vont sur la cible
QVector<RefCle> collerCles(Composition &c, const QVector<CleCopiee> &copie, double t, const QString &cible = {});
// t' = pivot + (t - pivot) × facteur
QVector<RefCle> etirerCles(Composition &c, const QVector<RefCle> &refs, double pivot, double facteur);
// le mouvement joué à l'envers entre la première et la dernière clé choisie (vitesses comprises)
QVector<RefCle> inverserCles(Composition &c, const QVector<RefCle> &refs);
// pour chaque propriété : clés choisies espacées régulièrement entre la première et la dernière
QVector<RefCle> repartirCles(Composition &c, const QVector<RefCle> &refs);
// temps de la première et de la dernière clé choisie
bool bornesCles(const Composition &c, const QVector<RefCle> &refs, double &debut, double &fin);

} // namespace motion
