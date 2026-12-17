// Fenêtre principale de Pixane Motion : visionneuse au centre, PROJET à gauche, PROPRIÉTÉS à droite, LIGNE DE
// TEMPS en bas ; menus Fichier, Édition, Composition, Calque, Animation, Affichage, Aide.
#pragma once

#include "cles.h"

#include <QElapsedTimer>
#include <QMainWindow>
#include <QPointer>

class Document;
class FileExport;
class LectureSon;
class LigneTemps;
class PanneauProprietes;
class Visionneuse;
class QComboBox;
class QLabel;
class QListWidget;
class QTimer;
class QMenu;
class QToolButton;

namespace aide { class FenetreGuide; class MisesAJour; }

class QDialog;

class Fenetre : public QMainWindow
{
    Q_OBJECT
public:
    Fenetre();
    ~Fenetre() override;

    void demarrerAvec(const QStringList &fichiers);
    void ouvrirDemande(const QStringList &fichiers);
    Document *document() const { return m_doc; }
    Visionneuse *visionneuse() const { return m_vue; }
    void chercherMiseAJour(bool silencieux);

    // actions (aussi pour les essais automatiques)
    void nouveauCalque(int genre);
    void animationPrete(int n);
    void ajouterMarqueur(bool surCalque);
    void allerMarqueur(int sens);
    void zoneTravail(int quoi);   // 0 : début ici ; 1 : fin ici ; 2 : toute la composition ; 3 : raccourcir
    void nouvellesParticules(const QString &type);
    void nouveauModele(int n);
    void trouverRythme();
    void graphiqueDonnees();
    bool ouvrirFichier(const QString &chemin);
    bool enregistrerSous(const QString &chemin);
    void importerFichiers(const QStringList &fichiers);
    void lireOuPause();
    void exporter();
    void exporterImage();
    FileExport *fileExport() const { return m_file; }

protected:
    void closeEvent(QCloseEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;

public:
    void vueSchema();
    void exporterLottie();
    void exporterPage();
    void importerPsd(const QString &fichier);
    bool importerSvg(const QString &fichier);
    void enregistrerModeleTitre();
    void importerLottie(const QString &fichier);
    void poserCompositions(const QVector<motion::Composition> &comps, const QStringList &medias, const QString &action,
                           const QStringList &avertissements);
    void animerAuto();
    void lancerScript(const QString &fichier);

private:
    QDialog *m_schema = nullptr;
    void creerMenus();
    // barre d'outils personnalisable (barre_perso.h, comme dans Pixane Video)
    class QToolBar *m_barre = nullptr;
    QStringList m_barreDefaut;
    void creerBarre();
    void remplirBarre();
    void personnaliserBarre();
public:
    int essaiBarre(const QString &image); // essais (PIXANE_ESSAI_BARRE) : nombre d'erreurs
private:
    void creerPanneaux();
    void majTitre();
    void majProjet();
    void majTemps();
    bool confirmerFermeture();
    void enregistrer();
    void ouvrir();
    void importer();
    void reglagesComposition(bool nouvelle);
    void supprimerSelection();
    void dupliquerCalque();
    void scinderCalque();
    void precomposer();
    void ajouterCleIci();
    void aPropos();
    void preferences();
    QString fichierAuto() const;
    void reglerSauvegardeAuto();
    void sauvegardeAuto();
    bool recuperer(const QString &fichier);
    void ajouterRecent(const QString &chemin);
    void majRecents();
    void guide(const QString &chapitre = QString());
    void changerTheme(const QString &mode);

    Document *m_doc;
    class Occupation *m_occupation = nullptr; // jauges CPU / GPU / mémoire (au milieu, en bas)
    Visionneuse *m_vue;
    QPointer<aide::FenetreGuide> m_guide;
    aide::MisesAJour *m_misesAJour = nullptr;
    QMenu *m_recents = nullptr;
    QTimer *m_autoSauvegarde = nullptr;
    LigneTemps *m_ligne;
    QVector<motion::CleCopiee> m_clesCopiees;
    QVector<motion::Calque> m_calquesCopies;
    void copier();
    void coller();
    void allerCle(int sens);

    void detourer(const QString &idCalque, bool enlever = false);
    void suivreCamera3D();          // suivi de caméra 3D du calque vidéo choisi
    PanneauProprietes *m_props;
    QListWidget *m_liste;
    FileExport *m_file;
    class QDockWidget *m_dockFile;
    QLabel *m_temps;
    QToolButton *m_lecture;
    QComboBox *m_qualite;
    QTimer *m_minuterie;
    LectureSon *m_son;
    QElapsedTimer m_horloge;
    double m_tempsDepart = 0;
};
