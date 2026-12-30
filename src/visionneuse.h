// Visionneuse de la composition : image au temps courant, cadre du calque choisi (déplacer, agrandir, tourner à la
// souris), trajectoire de la position animée, zoom à la roulette, déplacement de la vue avec le bouton du milieu.
#pragma once

#include "apercu_pret.h"
#include "avance_rendu.h"
#include <QElapsedTimer>
#include <QTimer>
#include <QHash>
#include <QImage>
#include <QPointF>
#include <QVector3D>
#include <QWidget>
#include <functional>
#include "trace.h"

class Document;

class Visionneuse : public QWidget
{
    Q_OBJECT
public:
    explicit Visionneuse(Document *doc, QWidget *parent = nullptr);

    // qualité de l'aperçu : 1 = pleine, 0.5 = moitié, 0.25 = quart
    void setQualite(double q);
    double qualite() const { return m_qualite; }
    void ajuster();                      // la composition entière dans la fenêtre
    void setZoom(double z);
    void zoomer(double facteur);         // autour de la souris si elle est dessus, sinon du milieu
    double zoom() const { return m_zoom; }
    double ecartZoom(QPointF souris);    // essais : déplacement du point sous la souris après « zoomer »
    QRectF cadreComposition() const;     // place de la composition dans la vue (captures des tutoriels)
    void oublier();                      // vider le cache des images (projet changé)
    void lecture(bool oui);              // lecture : images calculées d'avance dans un fil à part
    QImage imageCourante();
    int imagesMontrees() const { return m_montrees; }   // depuis le début de la lecture
    ApercuPret &pret() { return m_pret; }
    // images calculées d'avance de la composition affichée, à la qualité affichée : suites [début, fin[
    QVector<QPair<qint64, qint64>> plagesPretes() const;
    void calculerDAvance();              // la zone de travail, à la qualité affichée
    // aperçu toujours calculé d'avance : dès une pause dans le travail, à partir de la tête de lecture
    void setAutomatique(bool oui);
    bool automatique() const { return m_automatique; }
    std::function<bool()> occupe;        // l'ordinateur a mieux à faire (exportation)
    // mode « enregistrer un mouvement » : appuyer sur un calque lance le temps, la position suit la souris
    void setEnregistrement(bool oui);
    bool enregistrement() const { return m_modeEnreg; }
    // marionnette : un clic sur le calque choisi plante une épingle ; tirer une épingle la déplace
    void setEpingles(bool oui);
    bool epingles() const { return m_modeEpingles; }
    // plume : tracés de Bézier des formes libres et des masques (visionneuse_plume.cpp)
    void setPlume(bool oui);
    // pendant un calcul : la souris ne fait que déplacer la vue (voir fenetres_travail.*)
    void setConsultation(bool oui);
    // aides au placement, seulement dans l'aperçu : règles et repères, accrochage, tiers, zones de sécurité
    enum Aide { Regles = 1, Accrochage = 2, Tiers = 4, Securite = 8, ReperesFixes = 16 };
    bool aide(Aide a) const { return m_aides & a; }
    void setAide(Aide a, bool oui);
    bool plume() const { return m_modePlume; }
    // vue de travail en 3D (visionneuse_3d.cpp) : Caméra = l'image exportée ; les autres ne servent qu'à travailler
    enum class Vue3D { Camera, Dessus, Face, Gauche, Droite, Arriere, Libre };
    static const QVector<QPair<Vue3D, const char *>> &vues3D();
    void setVue3D(Vue3D v);
    Vue3D vue3D() const { return m_vue3d; }
    // flèche (déplacer) ou anneau (tourner) du calque 3D choisi, selon l'axe X, Y ou Z ; cible : du point visé
    struct Poignee3D { bool anneau = false, cible = false; int axeNumero = 0; QVector3D origine, axe; };
    QVector<Poignee3D> poignees3D() const;
    QPolygonF tracePoignee(const Poignee3D &g) const;   // à l'écran
    bool ecran3D(const QVector3D &p, QPointF *e) const;
    // ce que fait le bouton gauche de la souris dans l'image
    enum class Outil { Choisir, Main, Zoom, Rotation, Ancrage, Rectangle, Ellipse };
    void setOutil(Outil o);
    Outil outil() const { return m_outil; }
    // rectangle et ellipse : ce qu'on dessine (d'office un masque s'il y a un calque choisi), et l'allure d'une nouvelle forme
    enum class Dessiner { Auto, Masque, Forme };
    Dessiner dessiner = Dessiner::Auto;
    bool dessineMasque() const;          // ce que ferait l'outil maintenant
    motion::Calque styleForme;           // remplir, contour, couleurs, épaisseur, arrondi de la prochaine forme
    // plume : ce que la barre d'options peut proposer, et ses commandes
    struct EtatPlume { QString prop; bool enCours = false, point = false, ferme = false; };
    EtatPlume etatPlume() const;         // prop : « chemin » ou « masqueN/chemin » (vide : une nouvelle forme)
    enum class CommandePlume { Fermer, Finir, Lisse, Enlever };
    void commanderPlume(CommandePlume c);

signals:
    void zoomChange(double z);
    void outilChange();
    void vue3DChange();
    void plumeChange();                  // plume prise ou rangée, point choisi
    void message(const QString &t);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void leaveEvent(QEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    bool event(QEvent *e) override;
    void resizeEvent(QResizeEvent *) override;

private:
    QTransform vue() const;              // composition -> écran
    QString calqueSous(QPointF ecran);
    enum class Prise { Aucune, Deplacer, Coin, Rotation, Vue, CleTrajet, Tangente, Repere, Zone, Ancrage, Tourner3D, Glisser3D, Deplacer3D };
    Prise priseSous(QPointF ecran, int *coin, bool courber = false);

    Document *m_doc;
    double m_qualite = 0.5;
    double m_zoom = 0;                   // 0 : ajusté à la fenêtre
    void zoomerEn(double facteur, QPointF ecran);
    void zoomerSur(const QRectF &ecran); // cette partie de la vue occupe toute la fenêtre
    void tirerAncrage(QPointF ecran, bool libre);
    void dessinerDansImage(const QRectF &ecran, bool ellipse); // masque du calque choisi, sinon nouvelle forme
    QPointF coinZone(QPointF souris, Qt::KeyboardModifiers m) const; // Maj : carré, cercle
    Outil m_outil = Outil::Choisir;
    QPointF m_coinZone;                  // outil zoom : la souris pendant le geste
    QPointF m_souris = {-1, -1};         // souris au-dessus de la vue, sinon négatif
    QPointF m_decalage;                  // décalage de la vue (pixels écran)
    QHash<qint64, QImage> m_cache;       // image n° -> rendu
    ApercuPret m_pret;                   // passage calculé d'avance (avant m_avance, qui s'en sert)
    AvanceRendu m_avance;                // pendant la lecture
    bool m_automatique = false;
    QTimer m_pause;                      // rien n'a bougé depuis un moment
    void prevoirCalcul();
    void calculerSeul();
    QImage m_derniere;                   // dernière image montrée pendant la lecture
    QElapsedTimer m_horlogeLecture;
    int m_montrees = 0;
    bool m_joue = false;
    qint64 m_numeroMontre = -1;
    Prise m_prise = Prise::Aucune;
    int m_coin = 0;
    int m_aides = Accrochage;
    static constexpr int REGLE = 18;     // épaisseur des règles (pixels)
    void dessinerAides(QPainter &p, const QTransform &v, const QRectF &cadre);
    void dessinerRegles(QPainter &p, const QTransform &v);
    int repereSous(QPointF ecran, bool *vertical) const; // repère à moins de 4 pixels, -1 sinon
    QPointF accrocher(QRectF r, bool x, bool y);         // décalage (composition) qui colle r à ce qui est proche
    bool m_repereVertical = false;       // repère tiré : sorte, numéro (-1 : nouveau) et place
    int m_repere = -1;
    double m_placeRepere = 0;
    QVector<double> m_colleX, m_colleY;  // lignes auxquelles le calque tiré vient de se coller
    QRectF m_rectDepart;                 // place des calques tirés au départ (composition)
    QVector<QPair<QString, QVector<double>>> m_departs; // calques tirés ensemble : position au départ
    QPointF m_depart;                    // souris au départ (écran)
    QVector<double> m_valeurDepart;      // position / échelle / rotation au départ
    double m_angleDepart = 0;
    QPointF m_decalageDepart;
    bool m_consultation = false;
    bool m_poigneesNeuves = false;       // Ctrl : les deux poignées sortent ensemble, même longueur
    int m_cleTrajet = -1, m_sens = 0;    // clé de la trajectoire tirée ; poignée : 1 sortie, -1 entrée
    QTransform repereTrajet() const;     // repère de la position du calque choisi -> écran
    // vues de travail et poignées 3D
    Vue3D m_vue3d = Vue3D::Camera;
    motion::Projet m_projetVue;          // le projet filmé par la vue de travail
    QVector3D m_centre3d, m_centreDepart;  // milieu de la vue, dans l'espace
    double m_haut3d = 0;                 // hauteur d'espace montrée au milieu
    double m_lacet = 35, m_tangage = -25, m_lacetDepart = 0, m_tangageDepart = 0;
    double m_zoomAvant = 0;
    QPointF m_decalageAvant;
    int m_prise3d = -1, m_bouge3d = 0;
    Poignee3D m_poignee;
    double m_angleFait = 0;
    void changer3D();
    void refaireVue3D();
    void cadrer3D();
    const motion::Projet &projetVu() const;
    const motion::Composition *compVue() const;
    QVector<QVector3D> boite3D(const motion::Calque &k) const;
    double pixelsParUnite(const QVector3D &p) const;
    int poigneeSous(QPointF p) const;
    bool angleAnneau(const Poignee3D &g, QPointF p, double *angle) const;
    QString calqueSous3D(QPointF p) const;
    bool appui3D(QMouseEvent *e);
    bool glisse3D(QMouseEvent *e);
    bool relache3D();
    void roulette3D(double f, QPointF p);
    void dessinerPoignees3D(QPainter &p);
    void dessinerVue3D(QPainter &p, const QRectF &cadre);
    // enregistrement d'un mouvement à la souris
    void commencerEnregistrement(QPointF ecran);
    void imageEnregistree();
    void finirEnregistrement();
    bool m_modeEnreg = false, m_enreg = false;
    QTimer m_tickEnreg;
    QElapsedTimer m_horlogeEnreg;
    double m_enregT0 = 0, m_enregFin = 0;
    QPointF m_sourisEnreg;
    QTransform m_inverseEnreg;           // écran -> repère du parent
    QString m_idEnreg;
    // calque de dessin : trait en cours (coordonnées du calque)
    QVector<QPointF> m_trait;
    QPointF m_sourceTampon;              // tampon : point source choisi par Alt + clic (coordonnées du calque)
    bool m_sourceNouvelle = false;        // le prochain trait part de ce point source
    bool m_dessine = false;
    QString m_idDessin;
    bool calqueDessinChoisi(Qt::KeyboardModifiers m) const;
    bool m_modeEpingles = false;
    int m_epingle = -1;                  // épingle tirée
    QString m_derniereEpingle;          // Maj + clic : la nouvelle épingle s'attache à celle-ci
    int epingleSous(QPointF ecran) const;
    // plume
    struct CiblePlume {
        QString calque, prop;            // « chemin » (forme libre) ou « masqueN/chemin »
        bool ok() const { return !calque.isEmpty(); }
    };
    CiblePlume ciblePlume() const;
    motion::Trace tracePlume(const CiblePlume &c) const;
    int masqueEnTrace() const;           // masque en train d'être dessiné, pas encore fermé (-1 : aucun)
    QTransform reperePlume(const CiblePlume &c) const;   // calque -> écran
    void ecrirePlume(const QString &nom, const std::function<void(motion::Trace &)> &f, bool structure,
                     const QString &fusion = {});
    bool plumeAppui(QMouseEvent *e);
    bool plumeGlisse(QMouseEvent *e);
    bool plumeRelache();
    bool plumeTouche(QKeyEvent *e);
    void dessinerPlume(QPainter &p);
    bool m_modePlume = false, m_dessinePlume = false;
    QImage m_sansMasque;                 // l'image sans ce masque, montrée pendant qu'on le dessine
    qint64 m_sansMasqueNumero = -1;
    QString m_calquePlume;
    int m_masquePlume = -1, m_sousPlume = -1, m_pointPlume = -1;
    enum class PrisePlume { Aucune, Point, Entree, Sortie, Nouveau } m_prisePlume = PrisePlume::Aucune;
};
