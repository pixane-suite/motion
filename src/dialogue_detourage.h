// Fenêtre « Détourer un élément de la vidéo (IA) » : un cadre tracé autour de l'élément sur l'image courante, puis le
// moteur IA de la Suite le suit sur toute la durée du calque ; le résultat devient la transparence du calque vidéo.
#pragma once

#include "modeles_ia.h"

#include <QDialog>
#include <QImage>

class Document;
class QLabel;
class QProcess;
class QProgressBar;
class QPushButton;
class QCheckBox;
class CadreSurImage;

// Modèles d'IA déjà là, sinon téléchargés maintenant si l'utilisateur le veut bien (une fois pour toute la Suite) ; false :
// refusé, annulé ou en échec.
bool telechargerModeles(QWidget *parent, const QVector<modelesia::Modele> &modeles, const QString &nom, const QString &licence);

class DialogueDetourage : public QDialog
{
    Q_OBJECT
public:
    // enlever : l'élément est effacé (le décor refait par l'IA) au lieu d'être gardé seul
    DialogueDetourage(Document *doc, const QString &idVideo, bool enlever, QWidget *parent = nullptr);
    ~DialogueDetourage() override;

private:
    void lancer();
    void demarrer(const QString &programme, const QStringList &args);
    void fini(int code);

    Document *m_doc;
    QString m_calque, m_fichier, m_sortie;
    double m_seconde = 0, m_debut = 0, m_fin = 0;
    CadreSurImage *m_vue = nullptr;
    QCheckBox *m_inverse = nullptr;
    bool m_enlever = false;
    QLabel *m_etat = nullptr;
    QProgressBar *m_barre = nullptr;
    QPushButton *m_bouton = nullptr;
    QProcess *m_processus = nullptr;
    QStringList m_plaque;  // options de l'image unique (grand élément, plan fixe)
    QStringList m_secours; // mêmes demandes sans elles
};
