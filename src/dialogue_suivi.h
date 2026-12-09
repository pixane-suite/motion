// Fenêtre « Suivre un mouvement de la vidéo » : un ou deux points posés sur l'image, suivis jusqu'à la fin choisie,
// puis appliqués à un nouvel objet nul, à un autre calque, ou à la vidéo elle-même (stabilisation).
#pragma once

#include "suivi.h"

#include <QDialog>

class Document;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QSpinBox;
class ImageAPointer;

class DialogueSuivi : public QDialog
{
    Q_OBJECT
public:
    DialogueSuivi(Document *doc, const QString &idVideo, QWidget *parent = nullptr);

private:
    void lancer();
    void majPistes();

    Document *m_doc;
    QString m_video;
    QImage m_image;                  // image de la vidéo au temps courant
    ImageAPointer *m_vue = nullptr;
    QComboBox *m_genre = nullptr, *m_cible = nullptr;
    QSpinBox *m_motif = nullptr, *m_zone = nullptr;
    QDoubleSpinBox *m_fin = nullptr;
    QLabel *m_aide = nullptr;
};
