// Lecture fluide : pendant la lecture, les images suivantes sont calculées d'avance dans un fil à part (avec une copie
// du projet et son propre rendu), quelques images devant celle qui est montrée. La fenêtre ne calcule plus rien : elle
// prend l'image prête, ou garde la précédente si le calcul est en retard (la lecture saute une image au lieu de se
// figer, et le son continue).
#pragma once

#include "projet.h"
#include "rendu.h"

#include <QHash>
#include <QImage>

#include <atomic>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>

class AvanceRendu
{
public:
    ~AvanceRendu();
    // Démarre (ou redémarre, projet modifié) le calcul à partir de l'image n° « premiere ».
    // « prete » : image déjà calculée d'avance (nulle : à calculer).
    // « video » : lecteurs de vidéo à partager (ceux de l'aperçu, déjà ouverts au bon endroit).
    void demarrer(const motion::Projet &p, const QString &idComp, qint64 premiere, double echelle,
                  motion::SourceVideo video = {}, std::function<QImage(qint64)> prete = {});
    void arreter();
    bool actif() const { return m_fil.joinable(); }
    // Image à montrer pour l'image n° n : elle-même si elle est prête, sinon la plus récente déjà prête avant elle
    // (calcul en retard) ; « numero » reçoit son numéro. Dit aussi au fil où en est la lecture.
    bool prendre(qint64 n, QImage &image, qint64 *numero = nullptr);

    static constexpr int AVANCE = 10;   // images calculées d'avance au plus

private:
    void travailler();

    motion::Projet m_projet;
    QString m_comp;
    double m_echelle = 0.5;
    qint64 m_total = 1;                 // images de la composition (la lecture boucle)
    std::unique_ptr<motion::Rendu> m_rendu;
    std::thread m_fil;
    std::mutex m_verrou;
    std::condition_variable m_signal;
    QHash<qint64, QImage> m_pretes;
    qint64 m_courante = 0, m_suivante = 0;
    double m_ips = 25;
    double m_dureeRendu = 0;            // ms par image (moyenne glissante) : où viser quand le calcul est en retard
    bool m_stop = false;
    std::function<QImage(qint64)> m_prete;
};
