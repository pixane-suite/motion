// Barre d'options (sous la barre d'outils) : les réglages courants de l'outil en main ou du calque choisi, comme dans
// Pixane Photo. Le panneau PROPRIÉTÉS garde tout le reste (images clés, effets…).
#pragma once

#include "projet.h"

#include <QToolBar>
#include <QVector>

#include <functional>

class Document;
class QDoubleSpinBox;
class QToolButton;
class Visionneuse;

class BarreOptions : public QToolBar
{
    Q_OBJECT
public:
    BarreOptions(Document *doc, Visionneuse *vue, QMainWindow *fenetre);
    void actualiser();
    void seuleSurSaLigne();              // après une disposition d'avant cette barre

signals:
    void alignementDemande(int bord);    // motion::Bord
    void reglagesCompositionDemandes();

protected:
    void showEvent(QShowEvent *e) override;
    void changeEvent(QEvent *e) override;

private:
    // de quoi la barre parle
    enum Sujet { Rien = 1, Vue = 2, Rotation = 4, Ancrage = 8, Dessiner = 16, Plume = 32, Texte = 64, Forme = 128, Dessin = 256, Autre = 512 };
    Sujet sujet() const;
    struct Element {
        QAction *action;
        int sujets;
        std::function<bool()> quand;     // vide : toujours
        std::function<void()> maj;       // valeur remise d'après le projet
    };
    void poser(QWidget *w, int sujets, std::function<bool()> quand = {}, std::function<void()> maj = {});
    void titre(const QString &t, int sujets, std::function<bool()> quand = {});
    QToolButton *bouton(const QString &icone, const QString &texte, const QString &aide, const std::function<void()> &f);
    // nombre réglé : lire rend la valeur au temps courant, ecrire la pose
    QDoubleSpinBox *nombre(const QString &nom, const QString &aide, int sujets, double min, double max, double pas, const QString &unite,
                           std::function<double()> lire, std::function<void(double)> ecrire, std::function<bool()> quand = {});
    void valeur(const QString &prop, int rang, const QString &nom, int sujets, double min, double max, double pas, const QString &unite,
                std::function<bool()> quand = {});
    void couleur(const QString &nom, const QString &aide, int sujets, std::function<QColor()> lire, std::function<void(QColor)> ecrire,
                 std::function<bool()> quand = {});
    QToolButton *bascule(const QString &icone, const QString &texte, const QString &aide, int sujets, std::function<bool()> lire,
                         std::function<void(bool)> ecrire, std::function<bool()> quand = {});
    // le calque choisi, et les autres calques choisis de la même sorte
    void surCalques(const QString &titre, const std::function<void(motion::Calque &)> &f, const QString &fusion = {});
    void remplir();
    void rendreClavier();                // les raccourcis d'une lettre remarchent

    Document *m_doc;
    Visionneuse *m_vue;
    QMainWindow *m_fenetre;
    QVector<Element> m_elements;
    bool m_occupe = false;
};
