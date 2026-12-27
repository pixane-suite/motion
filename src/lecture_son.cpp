#include "lecture_son.h"

#include "media.h"

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSink>
#include <QIODevice>
#include <QMediaDevices>
#include <QTimer>

#include <algorithm>
#include <cmath>

using namespace motion;

class FluxSon : public QIODevice
{
public:
    FluxSon(const Projet &p, const QString &idComp, double t, bool entiers)
        : m_projet(p), m_comp(idComp), m_pos(qint64(std::llround(t * FREQUENCE_SON))), m_entiers(entiers)
    {
        if (const Composition *c = m_projet.composition(m_comp))
            m_fin = qint64(c->duree * FREQUENCE_SON);
    }

    bool isSequential() const override { return true; }
    qint64 bytesAvailable() const override { return 1 << 16; }

protected:
    qint64 readData(char *data, qint64 maxlen) override
    {
        const int taille = m_entiers ? 4 : 8;      // stéréo : 2 × 16 bits ou 2 × 32 bits à virgule
        const int n = int(std::min<qint64>(maxlen / taille, FREQUENCE_SON / 10));
        if (n <= 0)
            return 0;
        m_tampon.resize(2 * qsizetype(n));
        const Composition *c = m_projet.composition(m_comp);
        if (c && m_pos < m_fin)
            mixerSon(m_projet, *c, double(m_pos) / FREQUENCE_SON, n, m_tampon.data(), 0, false);
        else
            std::fill(m_tampon.begin(), m_tampon.end(), 0.f);
        m_pos += n;
        if (m_entiers) {
            auto *s = reinterpret_cast<qint16 *>(data);
            for (qsizetype i = 0; i < m_tampon.size(); ++i)
                s[i] = qint16(std::lround(std::clamp(m_tampon[i], -1.f, 1.f) * 32767.f));
        } else {
            std::copy(m_tampon.begin(), m_tampon.end(), reinterpret_cast<float *>(data));
        }
        return qint64(n) * taille;
    }
    qint64 writeData(const char *, qint64) override { return -1; }

private:
    const Projet m_projet;
    const QString m_comp;
    qint64 m_pos = 0, m_fin = 0;
    bool m_entiers;
    QVector<float> m_tampon;
};

LectureSon::LectureSon(QObject *parent) : QObject(parent)
{
    QTimer::singleShot(300, this, &LectureSon::preparer);
}

LectureSon::~LectureSon()
{
    arreter();
}

void LectureSon::preparer()
{
    if (m_sortie)
        return;
    const QAudioDevice sortie = QMediaDevices::defaultAudioOutput();
    if (sortie.isNull())
        return;
    QAudioFormat f;
    f.setSampleRate(FREQUENCE_SON);
    f.setChannelCount(2);
    f.setSampleFormat(QAudioFormat::Float);
    m_entiers = false;
    if (!sortie.isFormatSupported(f)) {
        f.setSampleFormat(QAudioFormat::Int16);
        m_entiers = true;
    }
    m_sortie = std::make_unique<QAudioSink>(sortie, f);
    m_sortie->setBufferSize(FREQUENCE_SON * (m_entiers ? 4 : 8) / 10);   // 0,1 s : son en phase avec l'image
    if (qEnvironmentVariableIsSet("PIXANE_ESSAI_SINGE"))   // crash test : muet
        m_sortie->setVolume(0);
}

void LectureSon::demarrer(const Projet &p, const QString &idComp, double t)
{
    arreter();
    const Composition *c = p.composition(idComp);
    if (!c || !aDuSon(p, *c))
        return;
    preparer();
    if (!m_sortie)
        return;
    m_flux = std::make_unique<FluxSon>(p, idComp, t, m_entiers);
    m_flux->open(QIODevice::ReadOnly);
    m_sortie->start(m_flux.get());
}

void LectureSon::arreter()
{
    if (m_sortie)
        m_sortie->stop();
    m_flux.reset();
}
