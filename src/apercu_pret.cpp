#include "apercu_pret.h"

#include "calcul_images.h"
#include "changements.h"
#include "journal_bord.h"
#include "media.h"
#include "rendu.h"

#include <QCryptographicHash>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

#include <windows.h>

#include <algorithm>

using namespace motion;

namespace {

qint64 memoireLibre()
{
    MEMORYSTATUSEX m{};
    m.dwLength = sizeof m;
    return GlobalMemoryStatusEx(&m) ? qint64(m.ullAvailPhys) : 0;
}

constexpr qint64 RESERVE = qint64(1) << 30;     // toujours laissé libre à l'ordinateur

} // namespace

ApercuPret::ApercuPret(QObject *parent) : QObject(parent)
{
    m_suivi.setInterval(120);
    connect(&m_suivi, &QTimer::timeout, this, [this] {
        ramasser(false);
        if (!m_enCours) {
            if (m_anciens.empty())
                m_suivi.stop();
            return;
        }
        const bool termine = m_calcul->termine;
        if (termine) {
            m_enCours = false;
            m_calcul->fil.join();
        }
        emit change();
        if (termine)
            emit fini(!m_calcul->plein);
    });
}

ApercuPret::~ApercuPret()
{
    blockSignals(true);
    arreter();
    ramasser(true);
}

void ApercuPret::ramasser(bool tout)
{
    for (auto i = m_anciens.begin(); i != m_anciens.end();) {
        if (tout || (*i)->termine) {
            (*i)->fil.join();
            i = m_anciens.erase(i);
        } else {
            ++i;
        }
    }
}

// Tout ce qui peut changer une image : le projet entier, sans ce qui ne sert qu'à travailler
QByteArray ApercuPret::signature(const Projet &p)
{
    QJsonObject o = p.versJson();
    for (const char *cle : {"active", "dossiers"})
        o.remove(QLatin1String(cle));
    QJsonArray comps = o["compositions"].toArray();
    for (int i = 0; i < comps.size(); ++i) {
        QJsonObject c = comps[i].toObject();
        for (const char *cle : {"zone", "dossier", "reperes_v", "reperes_h"})
            c.remove(QLatin1String(cle));
        comps[i] = c;
    }
    o["compositions"] = comps;
    return QCryptographicHash::hash(QJsonDocument(o).toJson(QJsonDocument::Compact), QCryptographicHash::Sha1);
}

void ApercuPret::verifier(const Projet &p)
{
    if (m_signature.isEmpty())
        return;
    if (const QByteArray s = signature(p); s != m_signature)
        passerA(p, s, m_comp, m_echelle);
}

void ApercuPret::compter()
{
    QSet<qint64> vues;                  // une image gardée dans plusieurs états ne compte qu'une fois
    m_octets = 0;
    const auto ajoute = [&](const QHash<qint64, QImage> &l) {
        for (const QImage &i : l)
            if (const qint64 c = i.cacheKey(); !vues.contains(c)) {
                vues.insert(c);
                m_octets += i.sizeInBytes();
            }
    };
    ajoute(m_images);
    for (const Etat &e : m_avant)
        ajoute(e.images);
}

// Le projet, la composition ou la qualité a changé : garde ce qui reste juste, ou retrouve un état déjà vu
void ApercuPret::passerA(const Projet &p, const QByteArray &s, const QString &idComp, double echelle)
{
    arreter();
    Changements ch;
    const bool suite = idComp == m_comp && echelle == m_echelle && !m_signature.isEmpty();
    ch.tout = true;
    if (suite && !m_images.isEmpty())
        ch = changements(m_projet, p, idComp);
    const Composition *c = p.composition(idComp);
    {
        std::lock_guard v(m_verrou);
        QHash<qint64, QImage> nouvelles;
        const auto deja = std::find_if(m_avant.begin(), m_avant.end(),
                                       [&](const Etat &e) { return e.signature == s && e.comp == idComp && e.echelle == echelle; });
        if (deja != m_avant.end()) {
            nouvelles = deja->images;
            m_avant.erase(deja);
        }
        if (!ch.tout && c)
            for (auto i = m_images.constBegin(); i != m_images.constEnd(); ++i)
                if (!nouvelles.contains(i.key()) && !ch.touche(double(i.key()) / c->ips))
                    nouvelles.insert(i.key(), i.value());
        if (!m_images.isEmpty()) {
            m_avant.insert(m_avant.begin(), Etat{m_signature, m_comp, m_echelle, m_images});
            if (m_avant.size() > 6)
                m_avant.pop_back();
        }
        m_images = nouvelles;
        compter();
    }
    m_projet = p;
    m_signature = s;
    m_comp = idComp;
    m_echelle = echelle;
    emit change();
}

void ApercuPret::vider()
{
    arreter();
    m_signature.clear();
    {
        std::lock_guard v(m_verrou);
        m_images.clear();
        m_avant.clear();
        m_octets = 0;
    }
    emit change();
}

void ApercuPret::arreter()
{
    if (!m_enCours)
        return;
    {
        std::lock_guard v(m_verrou);    // après ceci, plus aucune image ne s'ajoute
        m_calcul->stop = true;
    }
    m_enCours = false;
    m_anciens.push_back(m_calcul);
    emit change();
}

void ApercuPret::demarrer(const Projet &p, const QString &idComp, qint64 premiere, qint64 fin, double echelle, qint64 depart,
                          bool automatique)
{
    arreter();
    const Composition *c = p.composition(idComp);
    if (!c || fin <= premiere)
        return;
    const QByteArray s = signature(p);
    if (s != m_signature || idComp != m_comp || echelle != m_echelle)
        passerA(p, s, idComp, echelle);
    m_automatique = automatique;
    if (depart < premiere || depart >= fin)
        depart = premiere;
    QVector<qint64> aFaire;
    qint64 permis;
    {
        std::lock_guard v(m_verrou);
        const auto lister = [&] {       // de la tête de lecture à la fin, puis le début
            aFaire.clear();
            for (qint64 i = 0; i < fin - premiere; ++i)
                if (const qint64 n = premiere + (depart - premiere + i) % (fin - premiere); !m_images.contains(n))
                    aFaire << n;
        };
        lister();
        // un autre passage calculé avant est lâché s'il prend la place de celui-ci
        const qint64 une = qint64(double(c->largeur) * c->hauteur * echelle * echelle * 4);
        // au plus 70 % de la mémoire encore libre ; sans qu'on le demande, 40 % en comptant ce qui est déjà gardé
        const auto permise = [&] {
            const qint64 libre = std::max<qint64>(0, memoireLibre() - RESERVE);
            return limite > 0 ? limite : automatique ? std::max(m_octets, (libre + m_octets) * 4 / 10) : m_octets + libre * 7 / 10;
        };
        permis = permise();
        if (m_octets + une * aFaire.size() > permis && !m_avant.empty()) {
            const qint64 avant = m_octets;
            m_avant.clear();
            compter();
            permis = limite > 0 || automatique ? permis : permis - (avant - m_octets) * 3 / 10;
        }
        if (m_octets + une * aFaire.size() > permis) {
            // trop long pour la mémoire : en automatique, seulement ce qui suit la tête de lecture
            const qint64 debut = automatique ? depart : premiere;
            const qint64 bout = automatique ? std::min(fin, depart + std::max<qint64>(1, permis / std::max<qint64>(1, une))) : fin;
            for (auto i = m_images.begin(); i != m_images.end();)
                i = i.key() < debut || i.key() >= bout ? m_images.erase(i) : std::next(i);
            compter();
            if (automatique) {
                premiere = debut;
                fin = bout;
                lister();
            }
        }
    }
    m_total = int(aFaire.size());
    m_calcul = std::make_shared<Calcul>();
    m_enCours = true;
    Calcul *k = m_calcul.get();
    // copies à lui, faites avant de le lancer
    auto copie = std::make_shared<CopieAPart>(p, *c);
    k->fil = std::thread([this, k, copie, aFaire, echelle, permis, automatique] {
        SetThreadDescription(GetCurrentThread(), L"aperçu calculé d'avance");
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
        try {
            calculer(k, copie->projet, copie->comp, aFaire, echelle, permis, automatique);
        } catch (const std::bad_alloc &) {
            k->plein = true;
        }
        k->termine = true;
    });
    m_suivi.start();
    emit change();
}

void ApercuPret::calculer(Calcul *k, const Projet &p, const Composition &comp, const QVector<qint64> &aFaire,
                          double echelle, qint64 permis, bool doucement)
{
    QElapsedTimer chrono;
    chrono.start();
    const int total = int(aFaire.size());
    const bool simple = parallelisable(p, comp);
    const int tous = simple ? filsDeRendu(comp, std::max(1, total)) : 1;
    const int fils = doucement ? std::max(1, tous / 2) : tous;      // la fenêtre reste vive
    Rendu rendu;
    std::unique_ptr<VideosPartagees> videos;
    if (fils > 1) {
        videos = std::make_unique<VideosPartagees>(2 * fils + 8);
        rendu.video = [v = videos.get()](const QString &f, double t) { return v->image(f, t); };
    }
    std::vector<std::unique_ptr<CopieAPart>> copies;
    for (int i = 0; i <= (fils > 1 ? fils : 0); ++i)
        copies.push_back(std::make_unique<CopieAPart>(p, comp));
    qint64 derniere = 0;                // mémoire de la dernière image gardée (les images pareilles se la partagent)
    {
        ImagesDAvance images(total, fils, [&](int fil, int i) -> ImagesDAvance::Faite {
            if (k->stop)
                return {QImage(1, 1, QImage::Format_ARGB32_Premultiplied), false};
            const CopieAPart &m = *copies[size_t(fil)];
            const double t = double(aFaire[i]) / m.comp.ips;
            if (simple && i > 0 && aFaire[i - 1] == aFaire[i] - 1 &&
                Rendu::memeImage(m.projet, m.comp, t, double(aFaire[i - 1]) / m.comp.ips))
                return {{}, true};
            const QImage img = rendu.image(m.projet, m.comp, t, echelle);
            // couleurs profondes : l'écran n'en montre que 8 bits, deux à quatre fois moins de mémoire
            return {img.depth() > 32 ? img.convertToFormat(QImage::Format_ARGB32_Premultiplied) : img, false};
        });
        for (int i = 0; i < total && !k->stop; ++i) {
            bool pareille = false;
            const QImage img = images.image(i, &pareille);
            if (img.isNull()) {
                k->plein = true;
                break;
            }
            std::lock_guard v(m_verrou);
            if (k->stop)
                break;
            if (!pareille) {
                derniere = img.sizeInBytes();
                m_octets += derniere;
            }
            m_images.insert(aFaire[i], img);
            ++k->faites;
            if (i + 1 < total && (m_octets + derniere > permis || (limite <= 0 && memoireLibre() < RESERVE))) {
                k->plein = true;
                break;
            }
        }
        k->stop = k->stop || k->plein;  // les autres fils n'en commencent plus
    }
    JB_INFO("aperçu d'avance : %d images sur %d en %.1f s, %d à la fois, %.0f %%, %dx%d%s", int(k->faites), total,
            chrono.elapsed() / 1000.0, fils, echelle * 100, comp.largeur, comp.hauteur, k->plein ? ", mémoire" : "");
}

QImage ApercuPret::image(const QString &idComp, double echelle, qint64 n) const
{
    std::lock_guard v(m_verrou);
    return m_images.isEmpty() || idComp != m_comp || echelle != m_echelle ? QImage() : m_images.value(n);
}

QVector<QPair<qint64, qint64>> ApercuPret::plages(const QString &idComp, double echelle) const
{
    QVector<qint64> l;
    {
        std::lock_guard v(m_verrou);
        if (idComp != m_comp || echelle != m_echelle)
            return {};
        l = QVector<qint64>(m_images.keyBegin(), m_images.keyEnd());
    }
    std::sort(l.begin(), l.end());
    QVector<QPair<qint64, qint64>> r;
    for (const qint64 n : l)
        if (!r.isEmpty() && r.last().second == n)
            ++r.last().second;
        else
            r.append({n, n + 1});
    return r;
}
