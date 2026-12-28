// Calque > Tracer les contours : le dessin, le logo ou l'image du calque devient un tracé (une forme dont le trait
// s'anime, ou des masques), avec l'aperçu du tracé pendant le réglage.
#pragma once

#include <QDialog>
#include <QImage>
#include <QRectF>

class Document;
class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QSpinBox;
class QDoubleSpinBox;
class VueContours;

class DialogueContours : public QDialog
{
    Q_OBJECT
public:
    DialogueContours(Document *doc, const QString &idCalque, QWidget *parent = nullptr);

private:
    void calculer();
    void poser();

    Document *m_doc;
    QString m_calque;
    QImage m_image;
    QRectF m_place;
    VueContours *m_vue = nullptr;
    QComboBox *m_canal = nullptr, *m_resultat = nullptr;
    QSpinBox *m_seuil = nullptr, *m_petits = nullptr;
    QDoubleSpinBox *m_detail = nullptr;
    QCheckBox *m_inverser = nullptr;
    QLabel *m_etat = nullptr;
    QPushButton *m_ok = nullptr;
};
