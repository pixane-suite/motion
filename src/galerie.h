// Galerie des effets et des préréglages : vignettes animées, familles, recherche, favoris, préréglages de l'utilisateur.
#pragma once

#include "prereglages.h"
#include "rendu.h"

#include <QDialog>
#include <QElapsedTimer>
#include <QHash>
#include <QIcon>

class Document;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QPushButton;
class QTimer;

class Galerie : public QDialog
{
    Q_OBJECT
public:
    explicit Galerie(Document *doc, QWidget *parent = nullptr);

    // Pose l'entrée choisie dans la composition ouverte ; dit pourquoi si ce n'est pas possible (« raison »).
    bool poser(const QString &id, QString *raison = nullptr);
    static QString dossierPersonnel();      // créé au premier préréglage gardé
    // Garde les effets du calque choisi sous un nom (fichier .pixpre)
    static bool garder(QWidget *parent, Document *doc);

    int nombreMontre() const;
    int vignettesPretes() const;            // (essais)
    void chercher(const QString &t);
    QString plusLente() const { return m_pire + QStringLiteral(" %1 ms").arg(m_pireMs); } // (essais)

private:
    struct Entree {
        QString id, nom, famille;
        motion::PosePrereglage pose;
        QString fichier;                    // préréglage de l'utilisateur
        QVector<QPixmap> images;
        int faites = 0;
        bool ratee = false;
        motion::Projet demo;
        double t0 = 0, pas = 0;
    };
    void remplir();                         // familles et entrées
    void filtrer();
    void preparer(Entree &e);               // petit projet de démonstration
    void dessiner();                        // quelques vignettes à la fois, les visibles d'abord
    void animer();
    void majBoutons();
    void majFavori();
    void supprimer();
    QString choisie() const;

    Document *m_doc;
    motion::Rendu m_rendu;
    QVector<Entree> m_entrees;
    QHash<QString, int> m_place;
    QStringList m_favoris;
    QString m_photo, m_photo2, m_titre;     // images de démonstration
    QLineEdit *m_chercher = nullptr;
    QListWidget *m_familles = nullptr, *m_liste = nullptr;
    QPushButton *m_poser = nullptr, *m_favori = nullptr, *m_supprimer = nullptr;
    QLabel *m_aide = nullptr;
    QTimer *m_calcul = nullptr, *m_anime = nullptr;
    int m_image = 0;
    qint64 m_pireMs = 0;
    QString m_pire;
};
