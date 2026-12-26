// Panneau PROJET : compositions et médias, rangés dans des dossiers. Glisser un fichier de l'Explorateur dessus l'ajoute
// au projet ; glisser un élément dans un dossier le range ; le glisser dans l'image ou la ligne de temps en fait un calque.
#pragma once

#include <QTreeWidget>
#include <QWidget>

class Document;

class ArbreProjet : public QTreeWidget
{
    Q_OBJECT
public:
    explicit ArbreProjet(Document *doc, QWidget *parent = nullptr);

    static inline const QString MIME = QStringLiteral("application/x-pixane-motion-element");
    enum Genre { Dossier = 1, Composition, Media };
    enum { RoleId = Qt::UserRole, RoleGenre, RoleInfo, RoleManquant };

    void refaire();
    QTreeWidgetItem *element(const QString &nom) const; // par son nom affiché (essais, tutoriels)
    QString dossierChoisi() const;
    void nouveauDossier();
    void renommer();
    void supprimer();
    bool nommer(const QString &id, int genre, const QString &nom);
    void ranger(const QStringList &ids, const QString &dossier);

signals:
    void compositionDemandee(const QString &id);
    void compositionPosee(const QString &id);              // comme un calque de la composition ouverte
    void mediaDemande(const QString &fichier);             // un calque de plus dans la composition ouverte
    void fichiersRecus(const QStringList &fichiers, const QString &dossier);
    void remplacementDemande(const QString &fichier);
    void nouvelleComposition();
    void extraitDemande(const QString &fichier);           // choisir un morceau avant de le poser
    void compositionDepuis(const QString &fichier);        // à la taille, à la vitesse et à la durée du fichier
    void importation();

protected:
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dragMoveEvent(QDragMoveEvent *e) override;
    void dropEvent(QDropEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;
    QMimeData *mimeData(const QList<QTreeWidgetItem *> &items) const override;
    QStringList mimeTypes() const override;

private:
    QString dossierSous(const QPoint &p) const;
    void ouvrirElement(QTreeWidgetItem *it);
    Document *m_doc;
    bool m_refait = false;
    QByteArray m_signature;
};

class PanneauProjet : public QWidget
{
    Q_OBJECT
public:
    explicit PanneauProjet(Document *doc, QWidget *parent = nullptr);
    ArbreProjet *arbre() const { return m_arbre; }

private:
    ArbreProjet *m_arbre;
};
