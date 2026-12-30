// Édition > Préférences (Ctrl+,) : affichage, aperçu, dossiers, sauvegarde, mises à jour, comme dans Pixane Video.
// Les choix sont écrits dans le registre à « OK » ; la fenêtre principale applique ensuite ce qui change tout de suite.
#pragma once

#include <QDialog>

class QComboBox;
class QCheckBox;
class QLineEdit;
class QLabel;

class DialoguePreferences : public QDialog
{
    Q_OBJECT
public:
    explicit DialoguePreferences(QWidget *parent = nullptr);
    // Langue ou taille de l'interface changées : à voir au prochain démarrage.
    bool redemarrage() const { return m_redemarrage; }

private:
    void enregistrer();
    void remplirLangues(const QString &choix);
    bool m_traductionChargee = false; // traduction en essai chargée ou retirée
    QComboBox *m_theme, *m_langue, *m_echelle, *m_qualite, *m_sauvegarde, *m_puissance, *m_temps;
    QCheckBox *m_materiel, *m_carte3d, *m_majAuto, *m_assistant;
    QLineEdit *m_dossierClaude;
    QLineEdit *m_dossiers[4];
    QLabel *m_tailleTravail;
    class QFontComboBox *m_police = nullptr;
    class QSpinBox *m_tailleTexte = nullptr;
    bool m_redemarrage = false;
};
