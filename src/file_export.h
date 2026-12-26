// Panneau FILE D'EXPORTATION (même fonctionnement que celui de Pixane Video) : une ligne par exportation, avec sa
// barre, le temps écoulé et restant ; Démarrer, pause, arrêter, refaire, modifier, ouvrir le dossier ; file gardée après
// une coupure, enregistrée dans un fichier ou rouverte ; extinction de l'ordinateur à la fin.
// Le calcul est fait par pixane-motion-export.exe (programme à part : la fenêtre reste libre).
#pragma once

#include "exportation.h"

#include <QElapsedTimer>
#include <QHash>
#include <QJsonArray>
#include <QWidget>

#include <memory>

class QCheckBox;
class QLabel;
class QLockFile;
class QProcess;
class QProgressBar;
class QToolButton;
class QVBoxLayout;

class FileExport : public QWidget
{
    Q_OBJECT
public:
    enum class Etat { Attente, EnCours, Finie, Echec, Arretee, EnPause };
    struct Tache {
        int id = 0;
        motion::ReglagesExport reglages;
        QString projet;                 // copie du projet au moment de la demande
        Etat etat = Etat::Attente;
        int fait = 0, total = 0;
        QString message, encodeur;
        bool commencee = false;         // en pause après avoir commencé (programme suspendu)
        qint64 debutMs = 0, dureeMs = 0, pauseMs = 0, pauseDebut = 0;
        bool remettre = false;          // arrêtée avec la file, ou modifiée : repart de zéro
    };

    explicit FileExport(QWidget *parent = nullptr);
    ~FileExport() override;

    // copie du projet au moment de la demande (on peut continuer à travailler pendant le calcul) ; la file attend
    // « Démarrer », sauf si elle calcule déjà
    int ajouter(const motion::Projet &p, const motion::ReglagesExport &r);
    void demarrer(int premiere = 0);
    void essayer(const QString &dossier, const motion::Projet &p);   // essais (PIXANE_ESSAI_FILE) ; ferme à la fin
    bool modifier(int id, const motion::ReglagesExport &r);
    const Tache *tache(int id) const;
    motion::Projet projetDe(int id) const;
    QStringList fichiersEnFile(int sauf = 0) const;    // exportations pas finies
    bool occupe() const;                // une exportation est en cours, en attente ou en pause
    bool calcule() const;
    QJsonArray etat() const;            // pour l'assistant IA
    void toutArreter();                 // et oublier la liste
    void garderPourPlusTard();          // fermeture : la liste sera proposée au prochain démarrage
    // exportations pas finies d'une session coupée : nombre, puis reprise (ou oubli)
    static int interrompues();
    int reprendreInterrompues(bool reprendre);
    bool enregistrerFile(const QString &fichier, QString *erreur) const;
    int ouvrirFile(const QString &fichier, QString *erreur);

signals:
    void finie(const QString &fichier, bool ok);
    void fileFinie(int reussies, int echecs);          // plus rien à faire
    void eteindreDemande();
    void modifierDemande(int id);

private:
    struct Ligne {
        QWidget *cadre;
        QLabel *nom, *etat;
        QProgressBar *barre;
        QToolButton *pause, *refaire, *modifier, *ouvrir, *fermer;
        QString couleur;
    };
    Tache *trouver(int id);
    int remettreDansLaFile(const motion::ReglagesExport &r, const QByteArray &projet, int total);
    void creerLigne(const Tache &t);
    void suivante(int premiere = 0);
    void terminee(int code, bool normale);
    void lireSortie();
    void maj(int id);
    void toutMaj();
    void pauser(int id, bool pause);
    void arreterCourante();
    void retirer(int id);
    void demanderPause(int id);         // 0 : toute la file
    void demanderArret(int id);
    void demanderArretFile();
    void demanderRefaire(int id);
    bool attendDemarrage() const;
    bool enPause() const;
    int enAttente() const;
    qint64 ecouleMs(const Tache &t) const;
    QString reste(const Tache &t) const;
    void enregistrerListe();

    QVector<std::shared_ptr<Tache>> m_taches;
    QHash<int, Ligne> m_lignes;
    QProcess *m_processus = nullptr;
    int m_courante = 0, m_prochain = 1;
    bool m_demarree = false, m_fermeture = false;
    int m_reussies = 0, m_echecs = 0;
    QByteArray m_tampon;
    QElapsedTimer m_horloge;
    std::unique_ptr<QLockFile> m_verrou;
    QString m_liste;

    QVBoxLayout *m_boite;
    QLabel *m_vide;
    QToolButton *m_toutPause, *m_arreter, *m_enregistrer, *m_ouvrir;
    QCheckBox *m_eteindre;
};
