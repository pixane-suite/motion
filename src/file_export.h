// Panneau FILE D'EXPORTATION : les exportations demandées, calculées l'une après l'autre par
// pixane-motion-export.exe (programme à part : la fenêtre reste libre). Arrêter, ouvrir le dossier, retirer.
#pragma once

#include "exportation.h"

#include <QJsonArray>
#include <QWidget>

class QListWidget;
class QListWidgetItem;
class QProcess;
class QPushButton;

class FileExport : public QWidget
{
    Q_OBJECT
public:
    explicit FileExport(QWidget *parent = nullptr);
    ~FileExport() override;

    // copie du projet au moment de la demande (on peut continuer à travailler pendant le calcul)
    void ajouter(const motion::Projet &p, const motion::ReglagesExport &r);
    bool occupe() const;
    QJsonArray etat() const;            // pour l'assistant IA
    void toutArreter();

signals:
    void finie(const QString &fichier, bool ok);

private:
    struct Travail {
        motion::ReglagesExport reglages;
        QString projet, fichierReglages;    // fichiers temporaires
        int fait = 0, total = 0;
        enum { Attente, EnCours, Finie, Echec, Arretee } etat = Attente;
        QString message, encodeur;
        QListWidgetItem *ligne = nullptr;
    };
    void suivant();
    void lireSortie();
    void majLigne(Travail &t);
    void majBoutons();
    Travail *choisi();

    QVector<Travail *> m_travaux;
    Travail *m_courant = nullptr;
    QProcess *m_processus = nullptr;
    QListWidget *m_liste;
    QPushButton *m_arreter, *m_dossier, *m_retirer;
    QByteArray m_tampon;
};
