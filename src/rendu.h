// Rendu d'une composition à un temps donné (aperçu et exportation) : parents, masques, effets, modes de fusion,
// caches (le calque du dessus sert de cache), compositions imbriquées, flou de mouvement.
#pragma once

#include "media.h"
#include "lumieres.h"
#include "projet.h"

#include <QHash>
#include <QImage>
#include <QMutex>
#include <QPainterPath>
#include <QTransform>

#include <functional>

namespace motion {

// traits d'un dessin (coordonnées du calque) ; teinte : tous de cette couleur et gommes ignorées (pelures d'oignon)
void dessinerTraits(QPainter &p, const QVector<Trait> &traits, const QColor *teinte = nullptr);
// Peint les traits sur une image (calque de dessin, ou image / vidéo du calque) : pinceau (bord adouci), gomme, tampon
// de clonage. f : pixels de l'image par unité du calque ; source(decalage_temps) : image d'origine pour le tampon, à
// la taille de « img » (le tampon recopie l'origine, pas ce qui est déjà peint).
void peindreTraits(QImage &img, double f, const QVector<Trait> &traits, const std::function<QImage(double)> &source);

// Fournit l'image d'une vidéo au temps donné (secondes dans la source) ; image nulle si inconnue.
using SourceVideo = std::function<QImage(const QString &fichier, double temps)>;

class Rendu
{
public:
    // « echelle » : 1 = pleine taille, 0.5 = moitié (aperçu plus rapide).
    QImage image(const Projet &p, const Composition &c, double t, double echelle = 1.0);

    // La composition donne-t-elle exactement la même image à ces deux instants ? Dans le doute : non.
    static bool memeImage(const Projet &p, const Composition &c, double t0, double t1);

    // Matrice du calque (coordonnées du calque -> composition), parents compris.
    static QTransform matrice(const Composition &c, const Calque &k, double t);
    // Rectangle du contenu en coordonnées du calque (pour le cadre de sélection) ; vide pour un objet nul.
    QRectF contenu(const Projet &p, const Calque &k, double t);

    void oublierImages() { QMutexLocker v(&m_verrou); m_images.clear(); }
    // Image d'une vidéo par les lecteurs de ce rendu (ou « video ») : un autre rendu peut s'en servir (lecture).
    QImage imageVideo(const QString &fichier, double temps) { return video ? video(fichier, temps) : m_videos.image(fichier, temps); }
    SourceVideo video;
    bool allege = false;                 // aperçu réduit : les très grandes scènes 3D sont allégées

private:
    // zone : seule cette partie de l'image (pixels) est calculée, l'image rendue a sa taille
    QImage calque(const Projet &p, const Composition &c, const Calque &k, double t, double echelle, int profondeur,
                  const QRect *zone = nullptr);
    QRectF zoneCalque(const Projet &p, const Composition &c, const Calque &k, double t, double echelle);
    void dessinerCopies(QPainter &pt, const Projet &p, const Composition &c, const Calque &k, double t, double echelle,
                        int profondeur);
    void dessinerTexteAnime(QPainter &pt, const Calque &k, double t);
    void dessinerContenu(QPainter &pt, const Projet &p, const Calque &k, double t, double echelle, int profondeur);
    QImage source(const QString &fichier);
    // relief en volume d'un calque 3D (côtés et dos ajoutés à son image)
    void ajouterModele(QImage &img, const Composition &c, const Calque &k, double t, double echelle, const Scene3D &scene,
                       struct ProfondeurObjets *profondeurs = nullptr, bool cacheLesSuivants = true);
    void ajouterVolume(QImage &img, const Projet &p, const Composition &c, const Calque &k, double t, double echelle,
                       const Scene3D &scene, int profondeur);
public:
    Scene3D scene3D(const Projet &p, const Composition &c, double t);
private:

    QMutex m_verrou;
    QHash<QString, QImage> m_images;
    Videos m_videos;                    // si « video » n'est pas donné
};

QPainterPath cheminForme(const Calque &k, double t);
QPainterPath cheminTexte(const Calque &k, double t);
// Texte animé : chaque lettre / mot / ligne avec sa forme placée, son opacité, son flou et sa couleur.
struct MorceauTexte {
    QPainterPath chemin;
    double opacite = 1;
    double opacite_remplir = 1, opacite_contour = 1;
    double flou = 0;                    // pixels du calque
    QColor couleur;
};
QVector<MorceauTexte> morceauxTexte(const Calque &k, double t);
bool texteAnime(const Calque &k);
bool texteSurTrace(const Calque &k);   // texte posé le long d'un masque du calque
// Part de la sélection (0..1) pour l'unité de rang r sur n (r tient compte de l'ordre).
double partSelection(const AnimTexte &a, double r, int n, double t);
// Partie d'un tracé entre deux pourcentages (trait qui se dessine).
QPainterPath partieChemin(const QPainterPath &c, double debut, double fin);
// Police d'un calque texte au temps t (graisse et largeur d'une police variable ; graisse ajoutée par lettre)
QFont policeTexte(const Calque &k, double t, double graisseEnPlus = 0);
// Caméra qui filme la composition au temps t (la plus haute, visible ; aucune : caméra par défaut)
const Calque *cameraActive(const Composition &c, double t);
// Distance d'un calque 3D à la caméra (pixels, le long de son axe) ; trier et flouter
double profondeur3D(const Composition &c, const Calque &k, double t);
// Point de l'espace vu par la caméra (coordonnées de la composition) ; faux s'il est derrière elle
// Point d'ancrage d'un calque 3D, dans l'espace (parents compris).
QVector3D placeCalque3D(const Composition &c, const Calque &k, double t);
bool projeter3D(const Composition &c, const QVector3D &monde, double t, QPointF *ecran);
// Place d'un calque (lumière, caméra…) dans l'espace
QVector3D positionMonde(const Composition &c, const Calque &k, double t);
// Calque -> espace, parents compris ; espace -> caméra qui filme (et son zoom)
QMatrix4x4 matriceMonde(const Composition &c, const Calque &k, double t);
QMatrix4x4 matriceVue(const Composition &c, double t, double *zoom);
// Huit coins de la boîte d'un objet 3D dans l'espace (vide : fichier illisible)
QVector<QVector3D> coinsModele(const Composition &c, const Calque &k, double t);

} // namespace motion
