// Fenêtre principale de Pixane Motion : visionneuse au centre, PROJET à gauche, PROPRIÉTÉS à droite, LIGNE DE
// TEMPS en bas ; menus Fichier, Édition, Composition, Calque, Animation, Affichage, Aide.
#pragma once

#include <QElapsedTimer>
#include <QMainWindow>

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
class QToolButton;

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

    // actions (aussi pour les essais automatiques)
    void nouveauCalque(int genre);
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

private:
    void creerMenus();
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
    void changerTheme(const QString &mode);

    Document *m_doc;
    Visionneuse *m_vue;
    LigneTemps *m_ligne;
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
