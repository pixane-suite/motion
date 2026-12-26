// Pilotage de Pixane Motion par un assistant IA (protocole MCP, voir assistant.h) : les outils que l'assistant peut
// appeler (lire le projet, voir une image, ajouter des calques, des images clés, des effets, des animations, lancer un
// script, exporter…), le panneau « Changements de l'assistant » (Garder / Tout refuser) et la pastille de la barre d'état.
// Chaque changement passe par Document::modifier : une étape d'Annuler (Ctrl+Z).
#pragma once

#include "assistant.h"
#include "projet.h"

#include <QObject>
#include <QPointer>
#include <QTime>

class Fenetre;
class QDockWidget;
class QLabel;
class QListWidget;
class QPushButton;

class PiloteAssistant : public QObject
{
    Q_OBJECT
public:
    explicit PiloteAssistant(Fenetre *f);

    void majAssistant();                      // case des Préférences cochée ou non : serveur démarré ou arrêté
    void ouvrirClaudeCode();                  // menu Scripts > Ouvrir Claude Code
    assistant::Reponse executer(const QString &nom, const QJsonObject &args);
    // essais : erreur (vide : réussi)
    QString jouer(const QString &nom, const QJsonObject &args);
    const QVector<assistant::Outil> &outils() const { return m_outils; }
    QDockWidget *dock() const { return m_dock; }

private:
    assistant::Reponse outil(const QString &nom, const QJsonObject &a);
    assistant::Reponse script(const QString &titre, const QString &code);
    QString lireProjet(double t) const;
    void creerOutils();
    void majPastille();
    void finirSession();

    Fenetre *m_f;
    QVector<assistant::Outil> m_outils;
    QPointer<assistant::Serveur> m_serveur;
    QLabel *m_pastille = nullptr;
    QString m_probleme, m_client;
    QTime m_connexion, m_action, m_attente;

    // panneau des changements
    QDockWidget *m_dock = nullptr;
    QLabel *m_etat = nullptr;
    QListWidget *m_liste = nullptr;
    QPushButton *m_garder = nullptr, *m_refuser = nullptr;
    bool m_session = false;
    motion::Projet m_point;                   // projet avant le premier changement de la série
};
