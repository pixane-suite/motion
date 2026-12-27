// Calculer plusieurs images d'une composition à la fois (exportation, aperçu calculé d'avance).
#pragma once

#include "projet.h"

#include <QImage>
#include <QThread>

#include <condition_variable>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <new>
#include <vector>

namespace motion {

// Les images de cette composition peuvent-elles être calculées dans le désordre et plusieurs à la fois ?
bool parallelisable(const Projet &p, const Composition &c, int niveau = 0);
// Nombre d'images calculées à la fois : selon le processeur et la mémoire libre de l'ordinateur.
int filsDeRendu(const Composition &c, int total);

// Un projet et sa composition à soi : calculer les expressions détache des listes partagées (toutesProprietes), ce que
// deux fils ne peuvent pas faire sur le même objet.
struct CopieAPart {
    Projet projet;
    Composition comp;
    CopieAPart(const Projet &p, const Composition &c) : projet(p), comp(c)
    {
        comp.calques.detach();
        projet.compositions.detach();
        for (Composition &x : projet.compositions)
            x.calques.detach();
    }
};

// Calcule les images d'avance sur plusieurs fils et les rend dans l'ordre.
class ImagesDAvance
{
public:
    struct Faite {
        QImage image;
        bool pareille = false;                    // la même que celle d'avant
    };
    ImagesDAvance(int total, int fils, std::function<Faite(int, int)> faire) : m_total(total), m_avance(fils + 2), m_faire(std::move(faire))
    {
        for (int i = 0; i < fils && fils > 1; ++i) {
            QThread *f = QThread::create([this, i] { travailler(i + 1); });
            f->setStackSize(8 * 1024 * 1024);     // expressions (JavaScript) et compositions imbriquées
            f->start(QThread::LowPriority);       // l'ordinateur reste utilisable
            m_fils.emplace_back(f);
        }
    }
    ~ImagesDAvance()
    {
        {
            std::lock_guard v(m_verrou);
            m_fin = true;
        }
        m_signal.notify_all();
        for (auto &f : m_fils)
            (void)f->wait();
    }
    // n : 0, 1, 2… dans l'ordre ; pareille : l'image n'a pas changé depuis la précédente
    QImage image(int n, bool *pareille = nullptr)
    {
        if (m_fils.empty())
            return rendre(m_faire(0, n), pareille);
        Faite img;
        {
            std::unique_lock v(m_verrou);
            m_demandee = n;
            m_signal.notify_all();
            m_signal.wait(v, [&] { return m_pretes.count(n) > 0; });
            img = m_pretes[n];
            m_pretes.erase(n);
        }
        return rendre(img.image.isNull() && !img.pareille ? m_faire(0, n) : img, pareille);   // mémoire trop juste pour plusieurs à la fois : refaite ici
    }

private:
    QImage rendre(const Faite &f, bool *pareille)
    {
        if (!f.pareille)
            m_derniere = f.image;
        if (pareille)
            *pareille = f.pareille;
        return m_derniere;
    }
    void travailler(int fil)
    {
        for (;;) {
            int n;
            {
                std::unique_lock v(m_verrou);
                m_signal.wait(v, [&] { return m_fin || m_suivante >= m_total || m_suivante < m_demandee + m_avance; });
                if (m_fin || m_suivante >= m_total)
                    return;
                n = m_suivante++;
            }
            Faite img;
            try {
                img = m_faire(fil, n);
            } catch (const std::bad_alloc &) {
                img = {};
            }
            {
                std::lock_guard v(m_verrou);
                m_pretes[n] = img;
            }
            m_signal.notify_all();
        }
    }
    const int m_total, m_avance;
    QImage m_derniere;
    std::function<Faite(int, int)> m_faire;   // (fil, image) ; fil 0 : celui qui demande
    std::mutex m_verrou;
    std::condition_variable m_signal;
    std::map<int, Faite> m_pretes;
    int m_suivante = 0, m_demandee = 0;
    bool m_fin = false;
    std::vector<std::unique_ptr<QThread>> m_fils;
};

} // namespace motion
