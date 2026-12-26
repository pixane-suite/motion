// Fenêtre « Exporter » : format (tous les formats du catalogue, par famille), fichier, durée, taille, qualité,
// transparence. Le calcul se fait ensuite dans la file d'exportation (programme à part).
#pragma once

#include "exportation.h"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QSlider;
class QSpinBox;

class DialogueExport : public QDialog
{
    Q_OBJECT
public:
    DialogueExport(const motion::Projet &p, const motion::Composition &c, const QString &cheminProjet,
                   QWidget *parent = nullptr);
    motion::ReglagesExport reglages() const;
    void charger(const motion::ReglagesExport &r);   // « Modifier » une exportation de la file

private:
    void formatChange();
    void majInfos();
    void parcourir();

    const motion::Composition m_comp;
    motion::ReglagesExport m_base;     // ce que la fenêtre ne montre pas (valeurs publiées…)
    QComboBox *m_format;
    QLabel *m_description;
    QLineEdit *m_fichier;
    QComboBox *m_plage;
    QDoubleSpinBox *m_debut, *m_fin;
    QSpinBox *m_taille;
    QLabel *m_dimensions;
    QSlider *m_qualite;
    QLabel *m_qualiteTexte;
    QCheckBox *m_alpha;
    QCheckBox *m_son;
    bool m_aDuSon = false;
};
