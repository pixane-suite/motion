// Expressions : une petite formule (JavaScript) qui calcule une valeur animable à chaque image, au lieu des images
// clés. Noms reconnus (et leurs équivalents français) : time / temps, value / valeur, wiggle / trembler,
// loopOut / boucle, loopIn / boucleAvant, linear / lineaire, ease / doux, random / hasard, noise / bruit, rebond,
// thisLayer / calque, thisComp / comp (comp.calque("Nom").position, .valeur("effet0/force"), .valueAtTime…).
// Les valeurs lues sur les calques le sont sans leur propre expression (pas de boucle sans fin).
#pragma once

#include "projet.h"

#include <QString>
#include <QVector>

namespace motion {

bool aDesExpressions(const Composition &c);
// Copie de la composition où chaque valeur à expression prend sa valeur calculée au temps t (sans images clés)
Composition avecExpressions(const Projet &p, const Composition &c, double t);
// Calcule une expression du calque d'indice i (valeur « chemin ») ; erreur : message (valeur sans expression rendue)
QVector<double> evaluerExpression(const Projet &p, const Composition &c, int calque, const QString &chemin,
                                  const QString &code, double t, QString *erreur = nullptr);

// Sélection du texte par expression : valeur en % pour l'unité textIndex (1..textTotal) ; selectorValue : la forme
double evaluerSelecteurTexte(const QString &code, int index, int total, double t, double valeurForme,
                             QString *erreur = nullptr);

struct ExempleExpression {
    QString nom, code;
};
QVector<ExempleExpression> exemplesExpressions();

} // namespace motion
