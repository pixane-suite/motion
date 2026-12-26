// Le projet ouvert, partagé par tous les panneaux : temps courant, calque choisi, image clé choisie, Annuler.
// Chaque modification passe par modifier() : une copie du projet avant / après dans l'historique.
#pragma once

#include "cles.h"
#include "projet.h"
#include "rendu.h"

#include <QObject>
#include <QUndoStack>

#include <functional>

class Document : public QObject
{
    Q_OBJECT
public:
    explicit Document(QObject *parent = nullptr);

    motion::Projet projet;
    QString chemin;                     // fichier .pixmot (vide : jamais enregistré)
    QUndoStack historique;
    QString prefixe;                    // mis devant le titre des étapes d'Annuler (« Assistant : »)
    motion::Rendu rendu;

    motion::Composition *comp();
    const motion::Composition *comp() const;
    motion::Calque *calqueChoisi();
    QString choisi() const { return m_choisi; }
    QStringList choisis() const { return m_choisis; }
    void choisir(const QString &idCalque, bool ajouter = false);
    void choisirListe(const QStringList &ids);   // le premier reste le point de départ de Maj + clic, le dernier est « le » choisi

    double temps() const { return m_temps; }
    void allerA(double t);              // arrondi à l'image la plus proche
    void imageSuivante(int n = 1);

    // Modifie le projet (titre = texte de l'Annuler). « fusion » : des modifications de suite avec la même clé
    // (glisser un curseur) ne font qu'une étape.
    void modifier(const QString &titre, const std::function<void(motion::Projet &)> &f, const QString &fusion = {});
    // Pose une valeur de propriété du calque choisi au temps courant (image clé si la propriété est animée).
    void poserPropriete(const QString &idCalque, const QString &idProp, const QVector<double> &v,
                        const QString &fusion = {});
    void basculerAnimation(const QString &idCalque, const QString &idProp);   // chronomètre

    void nouveauProjet();
    void fermerProjet();                // plus rien d'ouvert : aucune composition
    bool ouvrir(const QString &fichier, QString *erreur);
    bool enregistrer(const QString &fichier, QString *erreur);
    bool modifie() const { return !historique.isClean(); }
    // Fin d'un geste (souris relâchée) : la modification suivante fera une nouvelle étape d'Annuler.
    void finGeste() { ++m_geste; }

    // image clé choisie : (calque, propriété, indice)
    using CleChoisie = motion::RefCle;
    QVector<CleChoisie> clesChoisies;

signals:
    void change();                      // le projet a changé (redessiner)
    void tempsChange(double t);
    void selectionChange();
    void compositionChange();

private:
    void remettre(const motion::Projet &p);  // un autre projet : historique, temps et choix repartis de zéro
    friend class CommandeProjet;
    void remplacer(const motion::Projet &p);

    double m_temps = 0;
    int m_geste = 0;
    QString m_choisi;
    QStringList m_choisis;
};

motion::Propriete *trouverPropriete(motion::Calque &k, const QString &id);
// Toutes les valeurs animables d'un calque, avec leur chemin (« position », « effet0/force »…) et leur nom affiché
struct ValeurNommee {
    QString chemin, nom;
    motion::Propriete *propriete = nullptr;
};
QVector<ValeurNommee> valeursNommees(motion::Calque &k);
