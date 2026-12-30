#include "avance_rendu.h"

#include "journal_bord.h"

#include <windows.h>

#include <chrono>
#include <cmath>

using namespace motion;

AvanceRendu::~AvanceRendu()
{
    arreter();
}

void AvanceRendu::demarrer(const Projet &p, const QString &idComp, qint64 premiere, double echelle, SourceVideo video,
                           std::function<QImage(qint64)> prete)
{
    arreter();
    m_projet = p;
    m_comp = idComp;
    m_echelle = echelle;
    const Composition *c = m_projet.composition(m_comp);
    if (!c)
        return;
    m_total = std::max<qint64>(1, qint64(std::ceil(c->duree * c->ips - 1e-6)));
    m_ips = c->ips;
    // un rendu à part, gardé d'une lecture à l'autre (lecteurs de vidéo déjà ouverts : reprise plus rapide)
    if (!m_rendu)
        m_rendu = std::make_unique<Rendu>();
    m_rendu->allege = true;
    m_rendu->oublierImages();           // images fixes : peut-être modifiées sur le disque
    m_rendu->video = std::move(video);
    m_prete = std::move(prete);
    m_pretes.clear();
    m_dureeRendu = 0;
    m_courante = m_suivante = ((premiere % m_total) + m_total) % m_total;
    m_stop = false;
    m_fil = std::thread([this] { travailler(); });
}

void AvanceRendu::arreter()
{
    if (!m_fil.joinable())
        return;
    {
        std::lock_guard v(m_verrou);
        m_stop = true;
    }
    m_signal.notify_all();
    m_fil.join();
    m_pretes.clear();
}

bool AvanceRendu::prendre(qint64 n, QImage &image, qint64 *numero)
{
    n = ((n % m_total) + m_total) % m_total;
    auto derriere = [&](qint64 k) { return ((n - k) % m_total + m_total) % m_total; };   // 0 = l'image n
    std::lock_guard v(m_verrou);
    // la plus récente image prête jusqu'à n (moins d'une demi-composition derrière) ; les plus anciennes sont oubliées
    qint64 meilleure = -1;
    for (auto i = m_pretes.cbegin(); i != m_pretes.cend(); ++i)
        if (derriere(i.key()) <= m_total / 2 && (meilleure < 0 || derriere(i.key()) < derriere(meilleure)))
            meilleure = i.key();
    for (auto i = m_pretes.begin(); i != m_pretes.end();) {
        if (meilleure >= 0 && i.key() != meilleure && derriere(i.key()) <= m_total / 2 && derriere(i.key()) > derriere(meilleure))
            i = m_pretes.erase(i);
        else
            ++i;
    }
    if (m_courante != n) {
        m_courante = n;
        // calcul en retard : il vise l'image où sera la lecture quand il aura fini (inutile de calculer celles qui
        // seront déjà passées)
        const qint64 retard = ((m_courante - m_suivante) % m_total + m_total) % m_total;
        if (retard > 0 && retard < m_total / 2) {
            const qint64 devant = qint64(std::ceil(m_dureeRendu / 1000.0 * m_ips)) + 1;
            m_suivante = (m_courante + std::min<qint64>(devant, std::max<qint64>(1, m_total / 2) - 1)) % m_total;
        }
        m_signal.notify_all();
    }
    if (meilleure < 0)
        return false;
    image = m_pretes.value(meilleure);
    if (numero)
        *numero = meilleure;
    return true;
}

void AvanceRendu::travailler()
{
    SetThreadDescription(GetCurrentThread(), L"lecture : images d'avance");
    const Composition *c = m_projet.composition(m_comp);
    if (!c)
        return;
    for (;;) {
        qint64 n;
        {
            std::unique_lock v(m_verrou);
            // au plus AVANCE images devant la lecture (moins si la composition est plus courte) ; celles déjà prêtes
            // (lecture en boucle) sont sautées
            // (plus loin quand le calcul est lent : il vise devant la lecture)
            const qint64 devant = qint64(std::ceil(m_dureeRendu / 1000.0 * m_ips)) + 1;
            const qint64 limite = std::max<qint64>(1, std::min<qint64>(AVANCE + devant, m_total));
            auto aFaire = [&] {
                for (qint64 k = 0; k < limite; ++k) {
                    if (((m_suivante - m_courante) % m_total + m_total) % m_total >= limite)
                        return false;
                    if (!m_pretes.contains(m_suivante))
                        return true;
                    m_suivante = (m_suivante + 1) % m_total;
                }
                return false;
            };
            m_signal.wait(v, [&] { return m_stop || aFaire(); });
            if (m_stop)
                return;
            n = m_suivante;
        }
        const auto debut = std::chrono::steady_clock::now();
        QImage img = m_prete ? m_prete(n) : QImage();
        if (img.isNull())
            img = m_rendu->image(m_projet, *c, double(n) / c->ips, m_echelle);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - debut).count();
        std::lock_guard v(m_verrou);
        m_dureeRendu = m_dureeRendu <= 0 ? ms : m_dureeRendu * 0.7 + ms * 0.3;
        if (m_stop)
            return;
        m_pretes.insert(n, img);
        if (m_suivante == n)            // sinon : déplacé pendant le calcul (lecture en avance sur lui)
            m_suivante = (n + 1) % m_total;
    }
}
