// Objets 3D dessinés par la carte graphique (Direct3D 11, fourni par Windows). Même calcul que dessinerModele, qui reste
// utilisé si la carte manque, si elle refuse, ou si le réglage est décoché (Préférences > Aperçu).
#pragma once

#include <QImage>
#include <QString>
#include <memory>

namespace motion {

struct Modele3D;
struct Environnement;
struct ProfondeurObjets;
struct VueModele;

namespace carte3d {

// ce que la carte a retenu d'un objet ; une copie de l'objet (animation) recommence à zéro
struct Memoire {
    mutable std::shared_ptr<void> p;
    Memoire() = default;
    Memoire(const Memoire &) {}
    Memoire(Memoire &&) noexcept {}
    Memoire &operator=(const Memoire &) { p.reset(); return *this; }
    Memoire &operator=(Memoire &&) noexcept { p.reset(); return *this; }
};

// déjà choisi par dessinerModele : environnement (nul : pas de matière réaliste) et sa lumière
struct Reglage {
    const Environnement *env = nullptr;
    bool envEclaire = true;
    float force = 1, ca = 1, sa = 0;
};

void activer(bool oui);
bool active();                           // réglage coché
QString nom();                           // carte utilisée, vide si aucune
QString erreur();                        // pourquoi la carte ne sert pas (journal, essais)
// Faux : rien n'est dessiné, le processeur doit le faire.
bool dessiner(QImage &img, const Modele3D &m, const VueModele &v, const Reglage &r);
// Profondeur gardée par la carte → mémoire du processeur (objet que la carte a refusé).
void rapatrier(ProfondeurObjets &z);

} // namespace carte3d
} // namespace motion
