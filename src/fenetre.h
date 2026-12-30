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
class PanneauProjet;
namespace motion { struct Media; enum class Genre; }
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
    // calque : posé dans la composition ouverte ; sinon seulement ajouté à PROJET (dans ce dossier)
    void importerFichiers(const QStringList &fichiers, bool calque = true, const QString &dossier = {});
    // placement et rangement (fenetre_placement.cpp)
    void aligner(int bord);
    void repartir(bool horizontal);
    void ajusterCalque(int comment);
    void reinitialiser(const QStringList &props);
    void remplacerMedia(const QString &ancien, const QString &idCalque = {});
    bool remplacerPar(const QString &ancien, const QString &nouveau, const QString &idCalque = {});
    void imbriquer(const QString &idComposition);
    void fermerProjet();
    void compositionDepuis(const QString &fichier);
    void creerMenuOutils(QMenu *affichage, QMenu *calque);   // fenetre_outils.cpp
    void choisirExtrait(const QString &fichier);
    void poserExtrait(const QString &fichier, double a, double b, bool pousser = false);
    void toutChoisir(bool memeEtiquette);
    void amenerCalque(bool fin); // le calque choisi se déplace (avec ses images clés) : son début, ou sa fin, à la tête de lecture
    void borner(bool fin);       // le calque choisi commence, ou finit, à la tête de lecture
    void menuCalque(const QPoint &p);
    PanneauProjet *panneauProjet() const { return m_projet; }
    LigneTemps *ligneTemps() const { return m_ligne; }
    void lireOuPause();
    void exporter();
    void exporterImage();
    FileExport *fileExport() const { return m_file; }

protected:
    void closeEvent(QCloseEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dropEvent(QDropEvent *e) override;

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

    class PiloteAssistant *assistant() const { return m_assistant; }

private:
    friend class PiloteAssistant;
    class PiloteAssistant *m_assistant = nullptr;
    QDialog *m_schema = nullptr;
    void creerMenus();
    void creerMenuPlacement(QMenu *calque);
    void creerMenu3D();
    void mouvementCamera(int n);
    void environnement3D(const QString &id);
    void reglerEnvironnement3D();
    QString choisirPanorama(QWidget *parent);
    void creerMenuDispositions(QMenu *affichage);
    QAction *commande(const QString &chemin) const;
    bool assurerComposition();
    static bool lireMedia(const QString &fichier, motion::Media &m, motion::Genre &genre, QString *erreur);
    void dire(const QString &t, int ms = 5000);
    QByteArray m_dispositionDefaut;
    // barre d'outils personnalisable (barre_perso.h, comme dans Pixane Video)
    class QToolBar *m_barre = nullptr;
    QAction *m_montrerOptions = nullptr;
    class BarreOptions *m_options = nullptr;   // réglages de l'outil ou du calque choisi (barre_options.h)
    QStringList m_barreDefaut;
    void creerBarre();
    void remplirBarre();
    void personnaliserBarre();
public:
    void unSeulOutil(const QString &chemin, bool oui);   // plume, marionnette ou enregistrement : les autres outils se rangent
    void retenirInterface();        // place de la fenêtre et des panneaux
    void poserDisposition(const QByteArray &etat);
    void ramenerPanneaux();         // panneau détaché hors de tout écran
    void surveillerPanneaux();
    int essaiApercu(const QString &projet, const QString &image);
    int essaiPlacement(const QString &dossier);   // essais (essai_placement.cpp)
    void essaiTextes(const QString &fichier);
    int essaiGalerie(const QString &dossier); // essais (PIXANE_ESSAI_GALERIE)
    int essaiOptions(const QString &dossier); // essais (PIXANE_ESSAI_OPTIONS)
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
    void supprimerClesOuCalques();
    void dupliquerCalque();
    void scinderCalque();
    void precomposer();
    void ajouterCleIci();
    void aPropos();
    void preferences();
    QString fichierAuto() const;
    void reglerSauvegardeAuto();
    void sauvegardeAuto();
    void montrerFile();                 // panneau FILE D'EXPORTATION devant
    void modifierExport(int id);        // « Modifier » une exportation de la file
    void eteindreOrdinateur();          // fin de la file, case cochée : une minute pour changer d'avis
    bool m_extinction = false;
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
    void coller(bool aLaTete = false);
    void allerCle(int sens);

    void detourer(const QString &idCalque, bool enlever = false);
    void suivreCamera3D();          // suivi de caméra 3D du calque vidéo choisi
    PanneauProprietes *m_props;
    PanneauProjet *m_projet;
    FileExport *m_file;
    class QDockWidget *m_dockFile, *m_dockProps = nullptr;
    QLabel *m_temps;
    void suivreApercuPret();
    void basculerApercuPret();      // calculer la zone de travail d'avance, ou arrêter ce calcul
    QToolButton *m_apercuPret;
    QToolButton *m_lecture;
    QComboBox *m_qualite;
    QComboBox *m_choixVue3d = nullptr;
    void suivreVue3D();
    QTimer *m_minuterie;
    LectureSon *m_son;
    QElapsedTimer m_horloge;
    double m_tempsDepart = 0;
};
