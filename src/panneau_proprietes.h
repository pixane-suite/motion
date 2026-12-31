// Panneau PROPRIÉTÉS : tout ce qui se règle sur le calque choisi. Chaque valeur animable a son chronomètre
// (animer / arrêter), un bouton ◆ (image clé ici) et ◀ ▶ (aller à la clé précédente / suivante).
#pragma once

#include "projet.h"

#include <QHash>
#include <QScrollArea>
#include <QSet>
#include <QVector>

#include <functional>

class Document;
class QVBoxLayout;
class QFormLayout;
class QWidget;
class CarteProp;
class LigneProp;

class PanneauProprietes : public QScrollArea
{
    Q_OBJECT
public:
    explicit PanneauProprietes(Document *doc, QWidget *parent = nullptr);
    void montrer(const QString &idProp);          // défiler jusqu'à cette valeur
    void oublierNouveaux() { m_nouveaux.clear(); } // copies, morceaux coupés : la carte ouverte ne change pas
    void devoiler(QWidget *w);                    // ouvre la carte (et la ligne) qui contient ce réglage

signals:
    void detourageDemande(const QString &idCalque);
    void effacementDemande(const QString &idCalque);
    void alignementDemande(int bord);             // motion::Bord
    void repartitionDemandee(bool horizontal);
    void reinitialisationDemandee(const QStringList &proprietes);

private:
    void reconstruire();
    void remplir();
    void noterNouveaux();
    QString carteDuCalque(const motion::Calque &k) const;   // carte principale : Forme, Texte, Lumière, Effets…
    QString m_montre;       // calque montré
    int m_aRemettre = -1;   // hauteur à retrouver après une reconstruction
    void groupeModulateur(const QString &id, const QString &chemin, const QString &nomValeur, int i,
                          const motion::Modulateur &m);
    void actualiser();
    QString signature() const;
    void editerExpression(const QString &idCalque, const QString &idProp, const QString &modele);
    QWidget *ligneValeur(const QString &idCalque, const QString &idProp, const QString &nom, int dims,
                         double min, double max, double pas, const QString &unite);
    QWidget *groupe(const QString &titre, QFormLayout **form);
    // cartes (voir carte_proprietes.h) : « carte » choisit celle où vont les groupes et les lignes suivants
    void carte(const QString &id, const QString &titre, const QString &icone, const QString &resume);
    LigneProp *ligne(const QString &titre, QFormLayout **form);
    void ouvrirCarte(const QString &id, bool retenir);
    void ouvrirLigne(const QString &carte, int rang);
    void filtrer(const QString &texte);
    QHash<QString, CarteProp *> m_cartes;
    CarteProp *m_carte = nullptr;
    QString m_ouverte;                  // carte ouverte (retenue d'une fois à l'autre)
    QString m_filtre;                   // « Chercher un réglage… »
    QString m_compConnue;               // composition dont les calques sont connus
    QSet<QString> m_connus, m_nouveaux; // calque ajouté : sa carte principale s'ouvre
    QString m_calqueCartes;             // calque montré par les cartes
    QHash<QString, int> m_lignes;       // ligne ouverte de chaque carte à liste
    QHash<QString, int> m_comptes;      // nombre de lignes de chaque carte : un ajout s'ouvre tout seul
    void groupePoints(const motion::Calque &k);

    Document *m_doc;
    QWidget *m_contenu = nullptr;
    QVBoxLayout *m_pile = nullptr;
    QString m_signature;
    QVector<std::function<void()>> m_maj;
};
