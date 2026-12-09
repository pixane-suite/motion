// Vue « schéma » : les compositions en colonnes, leurs calques en boîtes, et les liens entre eux (parent, cache par
// le calque du dessus, composition imbriquée, valeurs publiées). Double-clic : ouvrir la composition / choisir le
// calque. Roulette : zoom ; glisser : déplacer la vue.
#pragma once

#include <QHash>
#include <QPointF>
#include <QRectF>
#include <QVector>
#include <QWidget>

class Document;

class VueSchema : public QWidget
{
    Q_OBJECT
public:
    explicit VueSchema(Document *doc, QWidget *parent = nullptr);
    QSize sizeHint() const override { return {900, 560}; }

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;

private:
    struct Boite {
        QRectF r;                        // coordonnées du schéma
        QString comp, calque;            // calque vide : titre de la composition
    };
    QVector<Boite> disposer() const;
    const Boite *boiteSous(QPointF ecran) const;
    QTransform vue() const;

    Document *m_doc;
    double m_zoom = 1;
    QPointF m_decalage{20, 20};
    QPointF m_depart, m_decalageDepart;
    QVector<Boite> m_boites;
};
