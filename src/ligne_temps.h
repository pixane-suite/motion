// Ligne de temps de Pixane Motion : une ligne par calque (œil, solo, cadenas, nom ; barre de durée), dépliable
// pour voir ses propriétés et leurs images clés (losanges). Règle du temps et tête de lecture en haut.
// Souris : clic sur la règle = aller au temps ; glisser une barre = déplacer le calque dans le temps ; glisser un
// bout = rogner ; clic sur un losange = le choisir (Ctrl : plusieurs), le glisser = changer son temps ;
// clic droit sur un losange = vitesse ; glisser un nom = changer l'ordre ; Ctrl+roulette = zoom du temps.
#pragma once

#include <functional>

#include <QAbstractScrollArea>
#include <QVector>

class QPainter;
namespace motion {
struct Calque;
}

class Document;

namespace motion { struct Marqueur; }
// Fenêtre de réglage d'un marqueur (nom, durée, couleur) ; « supprimer » vrai si l'on a choisi de l'enlever.
bool editerMarqueur(QWidget *parent, motion::Marqueur &m, bool &supprimer);

class LigneTemps : public QAbstractScrollArea
{
    Q_OBJECT
public:
    struct Graduation { double temps; int rang; QString nombre; };   // rang : 0 grand trait, 1 moyen, 2 petit
    static QVector<Graduation> graduations(double pxSeconde, double ips, double debut, double fin, int chiffre);
    explicit LigneTemps(Document *doc, QWidget *parent = nullptr);

    void zoomer(double facteur, double ancreX = -1); // ancreX : position (pixels) qui reste en place ; sinon la tête
    void toutVoir();
    void setSeulementAnimees(bool oui);
    bool seulementAnimees() const { return m_seulementAnimees; }
    // seulement cette propriété, pour les calques choisis (une deuxième fois : tout replier)
    void montrerSeulement(const QString &prop);
    void setNomsSource(bool oui);            // nom du fichier d'origine à la place de celui du calque
    // places à l'image (captures des tutoriels) : ligne d'un calque, abscisse d'un temps
    QRectF rectCalque(const QString &id, const QString &prop = {}) const; // prop : la ligne d'une de ses valeurs
    double xTemps(double t) const { return xDe(t); }
    int basRegle() const { return hauteurRegle(); }
    // images de l'aperçu calculées d'avance : suites [début, fin[, en vert au bas de la règle
    std::function<QVector<QPair<qint64, qint64>>()> plagesPretes;

    void renommer(const QString &id = {});    // écrire le nom sur la ligne (vide : le calque choisi)

signals:
    void affichageTempsChange();             // clic droit sur la règle : secondes et images, secondes, numéro d'image
    void menuCalqueDemande(const QPoint &p);
    void proprieteChoisie(const QString &idCalque, const QString &idProp);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void resizeEvent(QResizeEvent *) override;
    void contextMenuEvent(QContextMenuEvent *e) override;

private:
    void dessinerOnde(QPainter &p, const motion::Calque &k, const QRectF &barre, int ln, int W, QColor couleur);
    bool m_attenteOndes = false;
    struct Ligne {
        QString calque;
        QString prop;              // vide : la ligne du calque
        QString nom;
        int niveau = 0;
    };
    void construire();
    void commencerGlisserCles(bool etirer);
    int hauteurLigne() const;
    int largeurNoms() const;
    int hauteurRegle() const;
    double xDe(double t) const;
    double tDe(double x) const;
    int ligneA(int y) const;       // indice de ligne sous y (viewport), -1 sinon
    QVector<QPair<int, int>> clesA(QPointF p) const;   // (ligne, indice de clé) sous p
    int marqueurA(QPointF p) const;                      // marqueur de composition sous p (règle), -1 sinon
    QPair<QString, int> marqueurCalqueA(QPointF p) const; // (calque, indice) du marqueur de calque sous p
    void editerMarqueurCompo(int i);
    void editerMarqueurCalque(const QString &idCalque, int i);
    int m_indiceGeste = -1;

    Document *m_doc;
    QVector<Ligne> m_lignes;
    double m_pxSeconde = 80;      // zoom du temps
    double m_debutVue = 0;        // temps au bord gauche

    enum class Geste { Aucun, Temps, Barre, BordDebut, BordFin, Cles, Ordre, Rectangle, Etirer, Marqueur, ZoneDebut, ZoneFin } m_geste = Geste::Aucun;
    QPointF m_depart;
    QString m_calqueGeste;
    double m_ecart = 0;
    double m_entreeDepart = 0, m_sortieDepart = 0;     // barre tirée : ses bords au départ
    double aimant(double total, const QVector<double> &bords) const; // écart qui colle un bord à ce qui est proche
    int m_ordreCible = -1;
    QRectF m_rectangle;
    int m_cleSeule = -1;                // clic sur une clé déjà choisie : au relâchement sans glisser, elle seule
    bool m_seulementAnimees = false;
    QString m_seule;                     // montrerSeulement : la propriété et ses calques
    QStringList m_calquesSeule;
    bool m_nomsSource = false;
    double coller(double t, bool maj) const; // Maj : le temps se colle aux images clés, bords, marqueurs proches
    double m_pivot = 0, m_etendue = 0, m_etendueDepart = 0;   // Alt + glisser des clés : étirer
};
