// Moteur IA de la Suite Pixane (ComfyUI, installé avec Pixane Photo) : Pixane Motion s'en sert pour finir « Enlever un
// élément » (ce que LaMa invente, redessiné par l'IA vidéo Wan VACE ou par Flux Fill), comme Pixane Video.
//
// ComfyUI Desktop ouvert (port 8188) : réutilisé. Sinon le moteur commun de la Suite (port 8189), tenu par le gardien
// (ressources/gardien_moteur.py, le même que celui de Pixane Photo et de Pixane Video) : il le démarre au besoin et ne
// l'arrête que lorsque plus aucun logiciel Pixane ne s'en sert. Rien n'est installé ni téléchargé ici.
#pragma once

#include <QObject>
#include <QPointer>
#include <QString>

#include <functional>

namespace moteuria {

// réglage « ia/affiner_flux » (Préférences > Intelligence artificielle), vrai par défaut
bool affinageVoulu();
void setAffinageVoulu(bool oui);

// dossier de ComfyUI (celui de main.py), vide s'il n'est pas installé (recherche sur le disque seulement)
QString dossierComfyUi();
QString pythonComfyUi(); // le Python de ce ComfyUI
// ComfyUI installé avec tout ce que demande Flux Fill (modèle, encodeurs T5 et CLIP-L, VAE, extension GGUF au besoin),
// vu sur le disque seulement (sans démarrer le moteur)
bool fluxFillSurDisque();

// affinage voulu et ComfyUI installé : sert aussi à la clé des résultats (un autre calcul)
bool affinagePossible();

// Finition de l'effacement par l'IA vidéo (Wan VACE, voir ia_video.inc) : réglage « ia/finition_video » (vrai par
// défaut), modèles vus sur le disque ; possible = voulue et modèles là (sert aussi à la clé des résultats).
bool finitionVoulue();
void setFinitionVoulue(bool oui);
bool finitionSurDisque();
// mode rapide (accélérateur CausVid) : « ia/finition_rapide », faux par défaut (il invente parfois des objets)
bool finitionRapide();
void setFinitionRapide(bool oui);
bool finitionPossible();

class Moteur : public QObject
{
    Q_OBJECT
public:
    static Moteur &instance();
    ~Moteur() override;

    // Prépare le moteur (le démarre au besoin, jusqu'à 4 min) puis appelle suite avec le texte à passer à pixane-ia
    // (« affiner=… »), vide si l'affinage n'est pas possible. Toujours appelé, plus tard, dans le fil principal.
    void preparer(QObject *contexte, const std::function<void(const QString &argument)> &suite);
    // Pareil pour la finition vidéo : suite(« port|vace|texte|vae|accélérateur » à passer en « video=… »), vide si
    // elle n'est pas possible (moteur absent, modèles pas vus par le moteur).
    void preparerVideo(QObject *contexte, const std::function<void(const QString &argument)> &suite);
    // Un moteur qui répond (déjà ouvert, sinon le nôtre démarré caché, avec ou sans Flux Fill) : suite(port), -1 si aucun.
    void joindre(QObject *contexte, const std::function<void(int port)> &suite);
    // ne se sert plus du moteur commun (le gardien l'arrête si plus personne ne s'en sert)
    void arreter();
    static QByteArray lire(int port, const QString &chemin, int delai); // réponse d'une adresse du moteur (vide : erreur)
    static bool repond(int port);

signals:
    void etat(const QString &texte); // « démarrage du moteur IA… », vide quand c'est fini

private:
    Moteur() = default;
    QString chercher(int port); // « port|modèle|complet ou gguf » si ce port répond et a Flux Fill, sinon vide
    QString chercherVideo(int port); // « port|vace|texte|vae|accélérateur » si ce port a les modèles vidéo

    QString m_argument;
    bool m_sansModele = false;
    bool m_inscrit = false; // inscrit auprès du gardien du moteur commun
    void inscrire();
    void desinscrire();
    bool lancerGardien(const QString &dossierComfy);
    bool m_demarrage = false;
};

} // namespace moteuria
