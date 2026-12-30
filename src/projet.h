// Modèle d'un projet Pixane Motion (.pixmot) : compositions, calques, propriétés animées par des images clés.
// Tout est en valeurs (copiables) : l'historique Annuler garde des copies du projet entier.
#pragma once

#include <algorithm>
#include <cmath>
#include <QColor>
#include <QJsonArray>
#include <QJsonObject>
#include <QPair>
#include <QPainterPath>
#include <QPointF>
#include <QSizeF>
#include <QString>
#include <QStringList>
#include <QVector>

// N_("…") : texte à traduire plus tard (tr() au moment de l'afficher) ; trouvé par outils/essai_langues.py
#define N_(x) x

namespace motion {

// ------------------------------------------------------------------ images clés
enum class Interpolation { Lineaire, Courbe, Maintien };

// Une image clé : un temps (secondes, dans la composition), une valeur (1 à 4 nombres) et la façon d'aller à la
// suivante. La vitesse est une courbe de Bézier du temps (comme les « easing » du CSS) : sortie (x1, y1) de cette
// clé, entrée (x2, y2) de la suivante, entre 0 et 1. Linéaire = (1/3, 1/3) et (2/3, 2/3).
struct ImageCle {
    double temps = 0;
    QVector<double> valeur;
    Interpolation interp = Interpolation::Lineaire;
    QPointF sortie{1.0 / 3, 1.0 / 3};   // poignée de départ vers la clé suivante
    QPointF entree{2.0 / 3, 2.0 / 3};   // poignée d'arrivée depuis la clé précédente
    // trajectoire (valeurs à 2 nombres : position) : poignées dans l'espace, relatives à la valeur de la clé ;
    // (0, 0) : trait droit. Le chemin entre deux clés est alors une courbe de Bézier, parcourue à vitesse régulière.
    QPointF tan_entree, tan_sortie;
    bool tangentes() const { return !tan_entree.isNull() || !tan_sortie.isNull(); }
};

// Préréglages de vitesse (menu « Vitesse » d'une image clé)
enum class Vitesse { Lineaire, Douce, Entree, Sortie, Rebond, Elastique, Maintien };

// Modulateur : un mouvement ajouté à une valeur sans images clés (comportements, modulateurs). Il s'ajoute à la valeur
// donnée par les clés : osciller (aller-retour régulier), trembler (bruit doux, au hasard), vitesse constante
// (avance de « force » par seconde), accélération (gravité : « force » par seconde au carré).
enum class GenreModulateur { Osciller, Trembler, Vitesse, Acceleration, Rythme };
enum class FormeOnde { Sinus, Triangle, Carre, DentDeScie };

struct Modulateur {
    QString nom;                        // nom du comportement (« Flotter »…), vide : nom du genre
    GenreModulateur genre = GenreModulateur::Osciller;
    QVector<double> force;              // par composante : amplitude, ou unités par seconde (par seconde²)
    double frequence = 1;               // allers-retours par seconde (osciller, trembler)
    double phase = 0;                   // degrés (osciller)
    FormeOnde forme = FormeOnde::Sinus;
    int graine = 1;                     // trembler : un autre tirage
    double debut = 0, fin = -1;         // secondes de la composition (fin < 0 : jusqu'au bout)
    double montee = 0;                  // secondes : la force arrive (et repart) en douceur (osciller, trembler)
    // au rythme de la musique : un coup à chaque temps (copie des temps de la composition), qui retombe
    QVector<double> temps_rythme;
    double impulsion = 0.3;             // secondes pour retomber
    int chaque = 1;                     // un temps sur « chaque »
    bool actif = true;
    double ajout(double t, int composante) const;   // ce qui s'ajoute à la valeur au temps t
};

struct Propriete {
    QString id;                         // « position », « echelle »…
    QVector<double> valeur;             // valeur sans animation
    QVector<ImageCle> cles;             // triées par temps
    QString expression;                 // plus tard : expressions (vide = aucune)
    QVector<Modulateur> modulateurs;    // comportements ajoutés à la valeur

    bool animee() const { return !cles.isEmpty(); }
    QVector<double> a(double t) const;  // valeur au temps t (images clés et modulateurs)
    QVector<double> brut(double t) const; // valeur des images clés seules (pour la modifier)
    double a1(double t) const { const auto v = a(t); return v.isEmpty() ? 0 : v[0]; }
    // Pose une valeur au temps t : nouvelle clé (ou clé remplacée) si la propriété est animée, sinon valeur.
    void poser(double t, const QVector<double> &v);
    void ajouterCle(double t, const QVector<double> &v);
    int cleA(double t, double tolerance = 1e-6) const;  // indice de la clé à ce temps, ou -1
    void trier();
};

// Applique un préréglage de vitesse entre la clé i et la suivante.
void appliquerVitesse(Propriete &p, int i, Vitesse v);
// Mouvement enregistré (une clé par image) entre t0 et t1 : garde les clés utiles (écart toléré, en unités de la
// valeur), puis trajectoire courbe et douce pour une position (poignées calculées).
void simplifierCles(Propriete &p, double t0, double t1, double tolerance);
// Lisse les valeurs des clés d'indices donnés (moyenne avec les voisines, la première et la dernière restent).
void lisserCles(Propriete &p, const QVector<int> &indices, int passes = 2);
// Temps de la musique le plus proche de t (t lui-même s'il n'y en a pas)
double tempsRythmeProche(const QVector<double> &temps, double t);
// Fichier CSV (séparateur ; , ou tabulation trouvé tout seul, guillemets, UTF-8 ou Windows-1252) : la première ligne
// donne les noms des colonnes. Rend faux si le fichier est illisible ou vide.
bool lireCsv(const QString &chemin, QStringList &colonnes, QVector<QStringList> &lignes, QString *erreur = nullptr);
struct Composition;
// Les comportements « au rythme » de la composition reprennent ses temps (après une nouvelle analyse)
void majRythme(Composition &c);
// Courbe de Bézier du temps : x de 0 à 1 -> progression (peut dépasser 0..1 pour un rebond).
double courbe(double x, QPointF p1, QPointF p2);
// Point d'une trajectoire courbe de a (poignée ta) à b (poignée tb), à la part s de sa longueur (0..1).
QPointF pointTrajet(QPointF a, QPointF ta, QPointF tb, QPointF b, double s);

// Marqueur : un repère nommé dans le temps (composition : secondes de la composition ; calque : secondes depuis le
// début de sa source, il suit le calque quand on le déplace). Durée > 0 : une plage (chapitre, refrain…).
struct Marqueur {
    double temps = 0;
    double duree = 0;
    QString nom;
    QColor couleur{255, 196, 0};
};
QJsonArray marqueursVersJson(QVector<Marqueur> m);
struct Calque;
struct Composition;
// Décale dans le temps un calque (source, partie visible, images clés, modulateurs) ou toute une composition (ses
// calques, marqueurs et temps de la musique) de dt secondes
void decalerCalque(Calque &k, double dt);
void decalerComposition(Composition &c, double dt);
QVector<Marqueur> marqueursDepuisJson(const QJsonArray &a);

// ------------------------------------------------------------------ calques
enum class Genre { Couleur, Image, Video, Son, Texte, Forme, Nul, Ajustement, Composition, Camera, Dessin, Lumiere, Modele };
enum class GenreLumiere { Ponctuelle, Projecteur, Parallele, Ambiante };
enum class Fusion { Normal, Produit, Ecran, Incrustation, Addition, Difference, Eclaircir, Assombrir, Lumiere };
enum class Cache { Aucun, Alpha, AlphaInverse, Luminance, LuminanceInverse };  // cache par le calque du dessus

enum class GenreForme { Rectangle, Ellipse, Polygone, Etoile, Trace };

// calque de dessin : un trait à main levée (coordonnées du calque) ; gomme : efface le dessin sous le trait
struct Trait {
    QVector<QPointF> points;
    QColor couleur = Qt::white;
    double epaisseur = 8;
    bool gomme = false;
    double douceur = 0;                 // bord adouci (0 : net ; 1 : tout le rayon)
    // tampon de clonage : recopie l'image d'origine prise à « decalage » (source − destination, coordonnées du calque)
    // et « decalage_temps » secondes plus loin (vidéo)
    bool clone = false;
    QPointF decalage;
    double decalage_temps = 0;
};
// un dessin, affiché de son temps (secondes depuis le début du calque) jusqu'au dessin suivant
struct ImageDessin {
    double temps = 0;
    QVector<Trait> traits;
};

// marionnette : une épingle plantée dans le calque (place de repos) ; sa position (animable, coordonnées du calque)
// déforme l'image autour d'elle
struct Epingle {
    QPointF repos;
    Propriete position;                 // id « epingle1 », « epingle2 »…
    QString parent;                     // squelette : id de l'épingle à laquelle elle est attachée (un os entre les deux)
};

struct Masque {
    QString nom;
    QVector<QPointF> points;            // anciens projets : polygone (repris dans « chemin » à l'ouverture)
    Propriete chemin{QStringLiteral("chemin"), {}};   // tracé de Bézier animable (voir trace.h), coordonnées du calque
    bool inverse = false;
    Propriete contour;                  // adoucissement en pixels
    Propriete opacite;                  // 0..100
    Propriete expansion;                // pixels (+ agrandit)
    enum class Mode { Ajouter, Soustraire, Intersection } mode = Mode::Ajouter;
    QPainterPath cheminA(double t) const;   // tracé fermé au temps t
};

struct Effet {
    QString type;                       // « flou », « ombre », « lueur », « couleurs », « teinte »…
    bool actif = true;
    QVector<Propriete> params;          // animables
    QString fichier;                    // fichier utilisé par l'effet (LUT .cube)
    Propriete *param(const QString &id);
    const Propriete *param(const QString &id) const;
};

// Animation du texte (calque de texte) : une sélection (début / fin / décalage, en % des unités) choisit des lettres,
// des mots ou des lignes ; les valeurs (position, échelle, rotation, opacité, flou, couleur) s'y appliquent pleinement,
// à moitié sur les bords de la sélection. Plusieurs animations s'additionnent.
enum class UniteTexte { Lettre, Mot, Ligne };
enum class FormeSelection { Carre, Montee, Descente, Triangle, Rond, Vague };   // Vague : répétée (longueur = fin − début)
enum class OrdreTexte { Normal, Inverse, Centre, Aleatoire };

struct AnimTexte {
    QString nom;
    bool actif = true;
    UniteTexte unite = UniteTexte::Lettre;
    FormeSelection forme = FormeSelection::Carre;
    OrdreTexte ordre = OrdreTexte::Normal;
    int graine = 1;                     // ordre au hasard : toujours le même pour une graine
    bool doux = true;                   // mouvement adouci de chaque unité (départ et arrivée en douceur)
    bool entier = false;                // une unité est prise entièrement ou pas du tout (machine à écrire)
    // expression par unité (JavaScript, en %) : textIndex, textTotal, selectorValue (la forme), time… ; vide : la forme
    QString expression;
    Propriete debut{QStringLiteral("debut"), {0}};          // %
    Propriete fin{QStringLiteral("fin"), {100}};            // %
    Propriete decalage{QStringLiteral("decalage"), {0}};    // %
    Propriete position{QStringLiteral("position"), {0, 0}};
    Propriete echelle{QStringLiteral("echelle"), {100, 100}};
    Propriete rotation{QStringLiteral("rotation"), {0}};
    Propriete opacite{QStringLiteral("opacite"), {100}};
    Propriete flou{QStringLiteral("flou"), {0}};
    Propriete couleur{QStringLiteral("couleur"), {255, 255, 255}};
    Propriete force_couleur{QStringLiteral("force_couleur"), {0}};  // %
    Propriete opacite_remplir{QStringLiteral("opacite_remplir"), {100}};   // % : remplissage seul (contour gardé)
    Propriete opacite_contour{QStringLiteral("opacite_contour"), {100}};   // % : contour seul
    // élan de chaque unité, de -100 (vif) à 100 (doux) : du côté où l'effet est plein, et du côté où le texte est normal
    Propriete douceur_plein{QStringLiteral("douceur_plein"), {0}};
    Propriete douceur_normal{QStringLiteral("douceur_normal"), {0}};
    Propriete graisse{QStringLiteral("graisse"), {0}};                     // ajoutée (police variable)

    QVector<Propriete *> proprietes();
    QVector<const Propriete *> proprietes() const;
    Propriete *propriete(const QString &id);
};

// Duplicateur : le calque dessiné plusieurs fois (en ligne, en grille, en cercle), avec un décalage d'une copie à la
// suivante (rotation, échelle, opacité) et un retard (cascade : chaque copie refait l'animation un peu plus tard).
enum class DispositionCopies { Ligne, Grille, Cercle };

struct Duplicateur {
    bool actif = false;
    DispositionCopies disposition = DispositionCopies::Ligne;
    int nombre = 5;                     // ligne, cercle
    int colonnes = 4, lignes = 3;       // grille
    bool orienter = true;               // cercle : chaque copie tournée selon sa place
    bool premiere_dessus = true;        // la première copie par-dessus les autres
    Propriete espacement{QStringLiteral("copies_espacement"), {150, 0}};  // ligne : pas ; grille : écart (x, y)
    Propriete rayon{QStringLiteral("copies_rayon"), {300}};
    Propriete angle{QStringLiteral("copies_angle"), {-90}};             // cercle : place de la première copie
    Propriete rotation{QStringLiteral("copies_rotation"), {0}};         // degrés en plus à chaque copie
    Propriete echelle{QStringLiteral("copies_echelle"), {0}};           // % en plus à chaque copie
    Propriete opacite{QStringLiteral("copies_opacite"), {0}};           // % en plus (négatif : de plus en plus pâle)
    Propriete delai{QStringLiteral("copies_delai"), {0}};               // secondes de retard à chaque copie

    int total() const { return disposition == DispositionCopies::Grille ? std::max(1, colonnes) * std::max(1, lignes)
                                                                         : std::max(1, nombre); }
    QVector<Propriete *> proprietes();
};

struct Calque {
    QString id;
    QString nom;
    Genre genre = Genre::Couleur;
    QString parent;                     // id du calque parent (vide : aucun)
    double debut = 0;                   // où commence la source dans la composition (secondes)
    double entree = 0, sortie = 10;     // partie visible (temps de la composition)
    bool visible = true, son = true, solo = false, verrou = false, ouvert = false;
    bool flou_mouvement = false;
    bool orienter_trajet = false;       // tourné dans le sens de la trajectoire (en plus de sa rotation)
    QJsonObject reglages;               // composition imbriquée : valeurs choisies pour ses valeurs publiées (par nom)
    Fusion fusion = Fusion::Normal;
    Cache cache = Cache::Aucun;
    QColor etiquette;                   // couleur dans la ligne de temps

    // transformation (2D ; 3D plus tard)
    Propriete ancrage{QStringLiteral("ancrage"), {0, 0}};
    Propriete position{QStringLiteral("position"), {0, 0}};
    Propriete echelle{QStringLiteral("echelle"), {100, 100}};
    Propriete rotation{QStringLiteral("rotation"), {0}};
    Propriete opacite{QStringLiteral("opacite"), {100}};
    // 3D : calque placé dans l'espace (profondeur, rotations X et Y), vu par la caméra de la composition
    bool trois_d = false;
    Propriete position_z{QStringLiteral("position_z"), {0}};   // vers le fond : positif
    Propriete rotation_x{QStringLiteral("rotation_x"), {0}};
    Propriete rotation_y{QStringLiteral("rotation_y"), {0}};
    // caméra : zoom (distance à laquelle un calque garde sa taille), profondeur de champ
    Propriete zoom{QStringLiteral("zoom"), {2666.7}};
    bool vise = false;                  // caméra tournée vers « cible » (le point visé), où qu'elle soit
    bool profondeur_champ = false;
    Propriete mise_au_point{QStringLiteral("mise_au_point"), {2666.7}};   // distance nette (pixels)
    Propriete ouverture{QStringLiteral("ouverture"), {25}};                // flou (pixels) à deux fois la distance
    // lumière (calque « Lumière », couleur = couleur du calque) : éclaire les calques 3D
    GenreLumiere lumiere = GenreLumiere::Projecteur;
    Propriete intensite{QStringLiteral("intensite"), {100}};               // %
    Propriete cible{QStringLiteral("cible"), {960, 540, 0}};               // point visé (projecteur, parallèle)
    Propriete cone{QStringLiteral("cone"), {70}};                          // angle du cône (degrés)
    Propriete cone_doux{QStringLiteral("cone_doux"), {50}};                // bord du cône adouci (%)
    Propriete portee{QStringLiteral("portee"), {0}};                       // 0 : éclaire à toute distance
    bool ombres = true;                                                     // fait des ombres
    Propriete ombre_obscurite{QStringLiteral("ombre_obscurite"), {65}};    // %
    Propriete ombre_douceur{QStringLiteral("ombre_douceur"), {12}};        // pixels
    // matériau d'un calque 3D, avec des lumières
    bool recoit_lumiere = true, projette_ombres = false, recoit_ombres = true;
    Propriete brillance{QStringLiteral("brillance"), {0}};                 // reflets (%)
    // relief en volume (calque 3D) : épaisseur vers l'arrière ; couleur des côtés (invalide : celles du bord du calque)
    Propriete relief{QStringLiteral("relief"), {0}};
    // scène 3D en taches (Gaussian Splatting) ou nuage de points : apparition en points
    bool nuage = false;
    // objet 3D animé (animation contenue dans le fichier) : son numéro, -1 : immobile
    int anim3d = -1;
    bool anim3d_boucle = true;
    double anim3d_vitesse = 100;        // % (négatif : à l'envers)
    double anim3d_decalage = 0;         // secondes : l'animation commence plus loin
    // matière choisie pour l'objet 3D (sinon celle du fichier) : 0 plastique, 100 métal ; 0 miroir, 100 mat
    bool matiere3d = false;
    Propriete metal{QStringLiteral("metal"), {0}}, rugosite{QStringLiteral("rugosite"), {40}};
    Propriete points_revele{QStringLiteral("points_revele"), {100}};       // image complète (%)
    Propriete points_doux{QStringLiteral("points_doux"), {25}};            // passage des points à l'image (%)
    Propriete points_visibles{QStringLiteral("points_visibles"), {100}};   // part des points montrés (%)
    Propriete points_taille{QStringLiteral("points_taille"), {15}};        // par rapport à la vraie tache (%)
    Propriete points_dispersion{QStringLiteral("points_dispersion"), {8}}; // % de la taille de la scène
    Propriete points_finesse{QStringLiteral("points_finesse"), {100}};     // petits ou grands mouvements (%)
    Propriete points_teinte{QStringLiteral("points_teinte"), {0}};         // couleur choisie (%)
    Propriete points_proche{QStringLiteral("points_proche"), {0}};         // rien de plus près de la caméra (pixels)
    int points_sens = 1;                // 0 partout, 1 du centre, 2 de bas en haut, 3 de gauche à droite
    double points_vitesse = 20;         // mouvement des points (% de la vitesse normale)
    QColor points_couleur{120, 200, 255};
    QVector<Propriete *> reglagesPoints();
    QVector<const Propriete *> reglagesPoints() const;
    QColor couleur_relief;
    // détourage par l'IA (calque vidéo) : fichier .masques du moteur IA, réglages du bord
    QString masque_ia;
    QString retouche_ia;                // élément enlevé par l'IA : fichier .texte (morceaux refaits)
    bool masque_ia_inverse = false;
    Propriete masque_ia_marge{QStringLiteral("masque_ia_marge"), {0}};     // élargir (+) / resserrer (−), pixels
    Propriete masque_ia_doux{QStringLiteral("masque_ia_doux"), {1.5}};     // bord adouci, pixels

    // contenu
    QString fichier;                    // image, vidéo, son, composition (id)
    QColor couleur{240, 106, 42};       // couleur unie, remplissage d'une forme, couleur du texte
    int largeur = 1920, hauteur = 1080; // couleur unie, taille de la source
    // image mise à la place d'une autre (valeur publiée) : ramenée, sans être déformée, dans la place de l'ancienne
    QSizeF place_image;
    // texte
    QString texte;
    QString police = QStringLiteral("Segoe UI");
    Propriete taille_texte{QStringLiteral("taille_texte"), {120}};
    bool gras = true, italique = false;
    int alignement = 1;                 // 0 gauche, 1 centre, 2 droite
    bool texte_vertical = false;        // lettres l'une sous l'autre ; une ligne = une colonne, de droite à gauche
    double largeur_max = 0;             // un texte plus long est réduit pour y tenir (pixels ; 0 : jamais)
    Propriete interlettre{QStringLiteral("interlettre"), {0}};
    // texte sur un tracé : masque n (1, 2…) du calque suivi par la ligne de base (0 : aucun) ; ce masque ne découpe
    // plus le calque. Position sur le tracé en % de sa longueur (animable : le texte avance le long du tracé).
    int trace_texte = 0;
    bool trace_inverse = false;
    Propriete marge_trace{QStringLiteral("marge_trace"), {0}};
    // données (fichier CSV) : {colonne} dans le texte est remplacé par la valeur de la ligne choisie ; entre deux
    // lignes (ligne animée), les nombres comptent de l'une à l'autre
    QStringList colonnes;
    QVector<QStringList> donnees;
    Propriete ligne_donnees{QStringLiteral("ligne_donnees"), {1}};
    QString texteA(double t) const;     // texte affiché (champs remplacés, nombre animé)
    // nombre animé : « # » dans le texte (ou tout le texte, sans « # ») est remplacé par la valeur du moment
    bool nombre_actif = false;
    Propriete nombre{QStringLiteral("nombre"), {0}};
    int nombre_format = 0;              // 0 nombre, 1 minutes:secondes, 2 heures:minutes:secondes
    int nombre_arrondi = 0;             // 0 au plus proche, 1 vers le haut (compte à rebours), 2 vers le bas (chronomètre)
    int nombre_decimales = 0, nombre_chiffres = 1;    // chiffres au moins : 2 donne 05
    QString nombre_virgule = QStringLiteral(",");
    QString nombreA(double t) const;
    // calque de dessin : dessins image par image ; réglages du pinceau
    QVector<ImageDessin> dessins;       // triés par temps
    double epaisseur_pinceau = 8;
    bool gomme = false;
    bool tampon = false;                // outil tampon de clonage (Alt + clic : point source)
    double douceur_pinceau = 0;         // 0 à 1
    QPointF tampon_decalage{40, 0};     // source − destination
    double tampon_temps = 0;            // secondes (vidéo : image prise plus tôt ou plus tard)
    bool peindre = false;               // calque vidéo / image : le pinceau peint directement sur lui
    bool pelures = true;                // pelures d'oignon : dessins d'avant (rouge) et d'après (vert) dans l'aperçu
    int dessinA(double t) const;        // dessin montré au temps t de la composition (-1 : aucun)
    ImageDessin &dessinIci(double t, double ips);   // dessin de l'image du temps t (créé vide s'il n'y en a pas)
    // police variable : graisse (100 fin … 900 très gras) et largeur (%), animables
    bool police_variable = false;
    Propriete graisse{QStringLiteral("graisse"), {400}};
    Propriete largeur_police{QStringLiteral("largeur_police"), {100}};
    // forme
    GenreForme forme = GenreForme::Rectangle;
    Propriete taille_forme{QStringLiteral("taille_forme"), {400, 400}};
    Propriete arrondi{QStringLiteral("arrondi"), {0}};
    int cotes = 5;
    Propriete creux{QStringLiteral("creux"), {50}};
    QVector<QPointF> trace;             // anciens projets : forme « Trace » en polygone (reprise dans « chemin »)
    Propriete chemin{QStringLiteral("chemin"), {}};   // forme « Trace » : tracés de Bézier animables (plume, trace.h)
    // modificateurs de forme (toutes les formes)
    Propriete zigzag{QStringLiteral("zigzag"), {0}};          // taille des crêtes (px)
    Propriete cretes{QStringLiteral("cretes"), {10}};         // nombre de crêtes par tracé
    bool zigzag_lisse = false;
    Propriete tourbillon{QStringLiteral("tourbillon"), {0}};  // degrés
    Propriete gonfler{QStringLiteral("gonfler"), {0}};        // % (+ gonfle, − pince)
    int fusion_traces = 0;              // 0 aucune, 1 union, 2 soustraire, 3 intersection, 4 exclusion
    bool remplir = true, contourner = false;
    QColor couleur_contour{255, 255, 255};
    Propriete epaisseur{QStringLiteral("epaisseur"), {6}};
    Propriete debut_trace{QStringLiteral("debut_trace"), {0}};   // trait qui se dessine (0..100)
    Propriete fin_trace{QStringLiteral("fin_trace"), {100}};
    // trait en tirets (pixels ; longueur 0 : trait plein) ; sur une forme fermée, ajustés pour tomber juste
    Propriete tirets{QStringLiteral("tirets"), {0}}, tirets_ecart{QStringLiteral("tirets_ecart"), {20}},
        tirets_decalage{QStringLiteral("tirets_decalage"), {0}};
    bool tirets_ronds = false;
    Propriete decalage_trace{QStringLiteral("decalage_trace"), {0}};   // % : la partie tracée fait le tour
    // dégradés (0 aucun, 1 linéaire, 2 radial, 3 conique) du remplissage et du contour, vers une 2e couleur
    int degrade_remplir = 0, degrade_contour = 0;
    QColor couleur2{79, 124, 255}, couleur_contour2{167, 139, 250};
    Propriete angle_degrade{QStringLiteral("angle_degrade"), {0}};     // degrés (conique : fait tourner le dégradé)
    // deuxième contour, autour du premier (bordure double)
    bool contour_ext = false;
    QColor couleur_ext{20, 20, 30};
    Propriete epaisseur_ext{QStringLiteral("epaisseur_ext"), {8}};

    // son (vidéo, son, composition imbriquée)
    Propriete volume{QStringLiteral("volume"), {0}};            // dB (0 = tel quel, -60 = muet)
    // temps (vidéo, son, composition imbriquée) : vitesse, lecture inversée, ou remappage (temps de la source animé)
    double vitesse = 100;               // % (50 = ralenti de moitié, 200 = deux fois plus vite)
    bool inverse = false;               // la partie visible lue à l'envers
    bool remappage = false;             // « temps » donne directement le temps de la source (secondes)
    Propriete temps{QStringLiteral("temps"), {0}};

    QVector<Masque> masques;
    QVector<Epingle> epingles;          // marionnette
    QVector<Marqueur> marqueurs;        // repères du calque (temps depuis « debut »)
    QVector<Effet> effets;
    QVector<AnimTexte> animations_texte;   // calque de texte
    Duplicateur copies;

    // toutes les propriétés animables du calque (transformation, puis contenu)
    QVector<Propriete *> proprietes();
    QVector<const Propriete *> proprietes() const;
    Propriete *propriete(const QString &id);
    bool actifA(double t) const { return t >= entree && t < sortie; }
    // Temps dans la source (vidéo, son, composition imbriquée) au temps t de la composition : vitesse, lecture
    // inversée ou remappage compris. Sans réglage : t - debut.
    double tempsSource(double t) const;
    // Toutes les valeurs animables : calque, masques, effets, animations du texte (pour décaler les clés…)
    QVector<Propriete *> toutesProprietes();
    bool tempsModifie() const { return remappage || inverse || std::abs(vitesse - 100) > 1e-9; }
};

// ------------------------------------------------------------------ compositions et projet
// Valeur publiée d'une composition : réglable depuis la composition parente (ou depuis Pixane Video) sans l'ouvrir
struct Publiee {
    QString nom;                        // nom montré (unique dans la composition)
    QString calque;                     // id du calque
    // « texte », « champ:Nom » (le champ {Nom} d'un texte), « couleur », « couleur2 », « couleur_contour », « police », « image », ou une valeur animable
    // (« position », « effet0/force »…)
    QString chemin;
};

struct Composition {
    QString id;
    QString nom;
    int largeur = 1920, hauteur = 1080;
    double ips = 30;                    // images par seconde
    double duree = 10;                  // secondes
    QColor fond{0, 0, 0};
    // couleurs de travail : 8 bits, 16 bits ou 32 bits flottant (dessin et mélange des calques ; les effets restent en
    // 8 bits) ; 32 bits garde les lumières au-delà du blanc (mode Addition) jusqu'à l'OpenEXR
    int profondeur = 8;
    QVector<Calque> calques;            // le premier est en haut (dessiné en dernier)
    // environnement 3D (voir environnement3d.h) : « studio »…, ou une image panoramique ; vide : aucun
    QString env3d;
    double env3d_rotation = 0, env3d_intensite = 100;   // degrés, %
    bool env3d_fond = false;            // montré derrière la scène
    QVector<Publiee> publiees;          // valeurs réglables de l'extérieur
    // début et fin protégés (secondes) : si la composition est posée plus longue ou plus courte que sa durée, ces
    // parties gardent leur vitesse (animations d'entrée et de sortie intactes) ; seul le milieu s'étire
    double protege_debut = 0, protege_fin = 0;
    // rythme de la musique (Composition > Trouver le rythme) : temps en secondes de la composition
    QVector<double> temps_rythme;
    double bpm = 0;
    QVector<Marqueur> marqueurs;        // repères de la composition, triés par temps
    // zone de travail (lecture en boucle, exportation de la zone) ; zone_fin <= zone_debut : toute la composition
    double zone_debut = 0, zone_fin = 0;
    QVector<double> reperes_v, reperes_h; // repères de placement : x des verticaux, y des horizontaux (jamais exportés)
    QString dossier;                    // dossier du panneau PROJET (vide : à la racine)
    bool aZone() const { return zone_fin > zone_debut + 1e-6 && (zone_debut > 1e-6 || zone_fin < duree - 1e-6); }
    double debutZone() const { return aZone() ? std::clamp(zone_debut, 0.0, duree) : 0.0; }
    double finZone() const { return aZone() ? std::clamp(zone_fin, 0.0, duree) : duree; }

    int indice(const QString &idCalque) const;
    // temps dans la composition quand elle est jouée sur une longueur donnée (début et fin protégés)
    double tempsAjuste(double s, double longueur) const;
    const Calque *calque(const QString &idCalque) const;
    double image(double t) const;       // temps -> numéro d'image (arrondi au plus proche)
    double temps(qint64 image) const { return image / ips; }
};

struct Media {
    QString id;
    QString fichier;
    QString nom;
    int largeur = 0, hauteur = 0;
    double duree = 0;                   // 0 : image fixe
    double ips = 0;
    bool audio = false;
    QString dossier;                    // dossier du panneau PROJET (vide : à la racine)
};

// Dossier du panneau PROJET : pour ranger seulement (rien ne bouge sur le disque)
struct Dossier {
    QString id, nom;
    QString parent;                     // un dossier dans un dossier
    bool ouvert = true;
};

struct Projet {
    QVector<Dossier> dossiers;
    QVector<Composition> compositions;
    QVector<Media> medias;
    QString active;                     // id de la composition ouverte

    Composition *composition(const QString &id);
    const Composition *composition(const QString &id) const;
    const Media *media(const QString &fichier) const;

    QJsonObject versJson() const;
    static Projet depuisJson(const QJsonObject &o, QString *erreur = nullptr);
};

QString nouvelId(const QString &prefixe);
// Graphique à barres : une composition (taille, durée, images par seconde du modèle) avec une barre, sa valeur qui
// compte et son nom par ligne ; les barres montent l'une après l'autre à partir de t0.
Composition graphiqueBarres(const Composition &modele, const QStringList &noms, const QVector<double> &valeurs, double t0);
// Valeur animable d'un calque par son chemin (« position », « effet0/force », « masque1/opacite », « anim0/debut »)
Propriete *proprieteParChemin(Calque &k, const QString &chemin);
// Valeurs publiées qui ne sont pas des nombres : couleurs, texte, police, image (le fichier, ou une image écrite
// directement ; vide : pas d'image)
bool publieeCouleur(const QString &chemin);
bool publieeTexte(const QString &chemin);   // texte, police, image ou couleur : une chaîne, pas un tableau de nombres
// Valeur actuelle d'une valeur publiée : texte, couleur « #rrggbb » ou tableau de nombres (1re image clé si animée)
QJsonValue valeurPubliee(const Composition &c, const Publiee &p);
// La composition avec les valeurs choisies (par nom) : une valeur animée garde son animation, décalée
Composition avecReglages(const Composition &c, const QJsonObject &reglages);
QString nomGenre(Genre g);
QString nomPropriete(const QString &id);
int dimensions(const QString &idPropriete);
// Nom affiché d'une valeur d'animation du texte (« debut », « flou »…)
QString nomParamTexte(const QString &id);
// Préréglages d'animation du texte : n de 0 à nombrePreregTexte() - 1 ; entrée (apparition) ou sortie.
int nombrePreregTexte();
// Comportements (menu « Comportements ») : n de 0 à nombreComportements() - 1, appliqués à partir du temps t0.
// Chacun donne un ou plusieurs modulateurs, chacun pour une propriété du calque (« position », « rotation »…).
int nombreComportements();
QString nomComportement(int n);
QString aideComportement(int n);
QVector<QPair<QString, Modulateur>> comportement(int n, double t0);
QString nomGenreModulateur(GenreModulateur g);
QString nomPreregTexte(int n);
// t0 : début de l'animation ; duree en secondes ; taille : taille du texte (pour les distances)
AnimTexte preregTexte(int n, bool entree, double t0, double duree, double taille);

// Nouveau calque prêt à l'emploi, centré dans la composition.
Calque nouveauCalque(Genre g, const Composition &c);

inline constexpr int VERSION_FORMAT = 1;

} // namespace motion
