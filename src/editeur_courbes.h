// Éditeur de courbes : la valeur (ou la vitesse) d'une propriété animée dans le temps, ses images clés et leurs
// poignées de Bézier, modifiables à la souris.
//  - « Valeur » : chaque composante (x, y…) en fonction du temps ; on déplace une clé (temps et valeur) ou une
//    poignée (forme de la courbe entre deux clés).
//  - « Vitesse » : la progression d'une clé à la suivante (0 à 100 %) ; les poignées règlent l'accélération (même
//    réglage pour toutes les composantes) ; au-delà de 100 % : la valeur dépasse puis revient (rebond).
#pragma once

#include <QString>
#include <QWidget>

class Document;
class QComboBox;
class QLabel;

namespace motion {
struct Propriete;
}

class CanevasCourbes : public QWidget
{
    Q_OBJECT
public:
    explicit CanevasCourbes(Document *doc, QWidget *parent = nullptr);
    void montrer(const QString &idCalque, const QString &idProp);
    void setVitesse(bool v);
    void ajuster();                                  // tout voir (temps et valeurs)
    QString calque() const { return m_calque; }
    QString prop() const { return m_prop; }

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;

private:
    struct Point {
        int genre = 0;          // 0 clé, 1 poignée de sortie (clé i), 2 poignée d'entrée (clé i)
        int cle = -1;
        int composante = 0;
        QPointF ecran;
    };
    const motion::Propriete *propriete() const;
    QVector<Point> points() const;
    void cadre();                                    // calcule les bornes (temps, valeurs) si pas figées
    double xDe(double t) const;
    double tDe(double x) const;
    double yDe(double v) const;
    double vDe(double y) const;
    QRectF zone() const;
    void modifierCle(const std::function<void(motion::Propriete &)> &f, const QString &titre);

    Document *m_doc;
    QString m_calque, m_prop;
    bool m_vitesse = false;
    double m_t0 = 0, m_t1 = 1, m_v0 = 0, m_v1 = 1;
    bool m_fige = false;                             // bornes gardées pendant un geste ou après un zoom
    Point m_tire;                                    // point tiré (genre -1 : aucun)
    int m_choisie = -1;                              // clé choisie
};

class EditeurCourbes : public QWidget
{
    Q_OBJECT
public:
    explicit EditeurCourbes(Document *doc, QWidget *parent = nullptr);
    void montrer(const QString &idCalque, const QString &idProp);

private:
    void suivreSelection();
    Document *m_doc;
    CanevasCourbes *m_canevas;
    QLabel *m_nom;
    QComboBox *m_mode;
};
