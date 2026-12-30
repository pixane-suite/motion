// Panneau PROPRIÉTÉS : tout ce qui se règle sur le calque choisi. Chaque valeur animable a son chronomètre
// (animer / arrêter), un bouton ◆ (image clé ici) et ◀ ▶ (aller à la clé précédente / suivante).
#pragma once

#include "projet.h"

#include <QScrollArea>
#include <QVector>

#include <functional>

class Document;
class QVBoxLayout;
class QFormLayout;
class QWidget;

class PanneauProprietes : public QScrollArea
{
    Q_OBJECT
public:
    explicit PanneauProprietes(Document *doc, QWidget *parent = nullptr);
    void montrer(const QString &idProp);          // défiler jusqu'à cette valeur

signals:
    void detourageDemande(const QString &idCalque);
    void effacementDemande(const QString &idCalque);
    void alignementDemande(int bord);             // motion::Bord
    void repartitionDemandee(bool horizontal);
    void reinitialisationDemandee(const QStringList &proprietes);

private:
    void reconstruire();
    void remplir();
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
    void groupePoints(const motion::Calque &k);

    Document *m_doc;
    QWidget *m_contenu = nullptr;
    QVBoxLayout *m_pile = nullptr;
    QString m_signature;
    QVector<std::function<void()>> m_maj;
};
