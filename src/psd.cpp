#include "psd.h"

#include <QFile>
#include <QHash>
#include <QtEndian>

#include <algorithm>
#include <cstring>
#include <QCoreApplication>

// texte montré à l'utilisateur, dans sa langue
static QString trm(const char *s) { return QCoreApplication::translate("motion", s); }


namespace motion {
namespace {

class Lecteur
{
public:
    explicit Lecteur(const QByteArray &d) : m_d(d) {}
    bool ok() const { return m_ok; }
    qint64 pos() const { return m_p; }
    void aller(qint64 p)
    {
        if (p < 0 || p > m_d.size())
            m_ok = false;
        else
            m_p = p;
    }
    void sauter(qint64 n) { aller(m_p + n); }
    QByteArray octets(qint64 n)
    {
        if (n < 0 || m_p + n > m_d.size()) {
            m_ok = false;
            return {};
        }
        const QByteArray r = m_d.mid(m_p, n);
        m_p += n;
        return r;
    }
    quint8 u8() { const QByteArray b = octets(1); return b.isEmpty() ? 0 : quint8(b[0]); }
    quint16 u16() { const QByteArray b = octets(2); return b.size() < 2 ? 0 : qFromBigEndian<quint16>(b.constData()); }
    qint16 i16() { return qint16(u16()); }
    quint32 u32() { const QByteArray b = octets(4); return b.size() < 4 ? 0 : qFromBigEndian<quint32>(b.constData()); }
    qint32 i32() { return qint32(u32()); }

private:
    const QByteArray &m_d;
    qint64 m_p = 0;
    bool m_ok = true;
};

// une couche (un plan de w × h octets) d'après sa compression
bool lireCouche(const QByteArray &donnees, int w, int h, QByteArray *plan)
{
    if (donnees.size() < 2)
        return false;
    const int compression = qFromBigEndian<quint16>(donnees.constData());
    const QByteArray d = donnees.mid(2);
    const qsizetype n = qsizetype(w) * h;
    if (compression == 0) {
        if (d.size() < n)
            return false;
        *plan = d.left(n);
        return true;
    }
    if (compression == 1) {                     // RLE (PackBits), longueurs des lignes d'abord
        plan->resize(n);
        qsizetype p = qsizetype(h) * 2, o = 0;
        for (int y = 0; y < h; ++y) {
            if (2 * y + 1 >= d.size())
                return false;
            const int lg = qFromBigEndian<quint16>(d.constData() + 2 * y);
            const qsizetype fin = p + lg;
            qsizetype x = 0;
            while (p < fin && p < d.size() && x < w) {
                const int c = qint8(d[p++]);
                if (c >= 0) {
                    for (int i = 0; i <= c && p < d.size() && x < w; ++i)
                        (*plan)[o + x++] = d[p++];
                } else if (c != -128) {
                    const char v = p < d.size() ? d[p++] : 0;
                    for (int i = 0; i < 1 - c && x < w; ++i)
                        (*plan)[o + x++] = v;
                }
            }
            p = fin;
            o += w;
        }
        return true;
    }
    if (compression == 2 || compression == 3) { // zip (zlib), avec ou sans prédiction
        QByteArray z(4, 0);
        qToBigEndian<quint32>(quint32(n), z.data());
        *plan = qUncompress(z + d);
        if (plan->size() < n)
            return false;
        if (compression == 3)
            for (int y = 0; y < h; ++y)
                for (int x = 1; x < w; ++x)
                    (*plan)[qsizetype(y) * w + x] = char(quint8((*plan)[qsizetype(y) * w + x]) + quint8((*plan)[qsizetype(y) * w + x - 1]));
        return true;
    }
    return false;
}

} // namespace

bool lirePsd(const QString &chemin, QSize *taille, QVector<CalquePsd> *calques, QString *erreur)
{
    auto echec = [&](const QString &e) {
        if (erreur)
            *erreur = e;
        return false;
    };
    QFile f(chemin);
    if (!f.open(QIODevice::ReadOnly))
        return echec(f.errorString());
    const QByteArray tout = f.readAll();
    Lecteur l(tout);
    if (l.octets(4) != "8BPS")
        return echec(trm("pas un fichier Photoshop"));
    if (l.u16() != 1)
        return echec(trm("format PSB (très grands documents) non lu"));
    l.sauter(6);
    l.u16();                                    // couches de l'image aplatie
    const int H = int(l.u32()), W = int(l.u32());
    const int profondeur = l.u16(), mode = l.u16();
    if (profondeur != 8)
        return echec(trm("seuls les documents en 8 bits sont lus (celui-ci : %1 bits)").arg(profondeur));
    if (mode != 3 && mode != 1)
        return echec(trm("seuls les documents RVB et niveaux de gris sont lus"));
    if (taille)
        *taille = QSize(W, H);
    l.sauter(l.u32());                          // palette
    l.sauter(l.u32());                          // ressources
    const quint32 lgMasques = l.u32();
    const qint64 finMasques = l.pos() + lgMasques;
    if (lgMasques == 0 || !l.ok())
        return echec(trm("document sans calques"));
    const quint32 lgCalques = l.u32();
    const qint64 finCalques = l.pos() + lgCalques;
    if (lgCalques == 0)
        return echec(trm("document sans calques"));
    const int nb = std::abs(int(l.i16()));

    struct Enreg {
        QRect r;
        QVector<QPair<int, quint32>> couches;
        QByteArray fusion;
        int opacite = 255;
        bool cache = false;
        QString nom;
        int section = 0;
    };
    QVector<Enreg> enr(nb);
    for (Enreg &e : enr) {
        const int top = l.i32(), left = l.i32(), bottom = l.i32(), right = l.i32();
        e.r = QRect(QPoint(left, top), QPoint(right - 1, bottom - 1));
        const int nc = l.u16();
        for (int c = 0; c < nc; ++c) {
            const int id = l.i16();
            e.couches.append({id, l.u32()});
        }
        l.sauter(4);                            // « 8BIM »
        e.fusion = l.octets(4);
        e.opacite = l.u8();
        l.u8();                                 // détourage
        e.cache = l.u8() & 0x02;
        l.u8();
        const quint32 lgExtra = l.u32();
        const qint64 finExtra = l.pos() + lgExtra;
        l.sauter(l.u32());                      // masque
        l.sauter(l.u32());                      // plages de fusion
        const int lgNom = l.u8();
        e.nom = QString::fromLatin1(l.octets(lgNom));
        l.sauter((4 - (1 + lgNom) % 4) % 4);
        while (l.ok() && l.pos() + 12 <= finExtra) {   // informations en plus
            const QByteArray sig = l.octets(4), cle = l.octets(4);
            if (sig != "8BIM" && sig != "8B64")
                break;
            const quint32 lg = l.u32();
            const qint64 fin = l.pos() + lg;
            if (cle == "luni") {
                const quint32 n = l.u32();
                const QByteArray u = l.octets(qint64(n) * 2);
                QString s;
                for (int i = 0; i + 1 < u.size(); i += 2)
                    s += QChar(char16_t((quint8(u[i]) << 8) | quint8(u[i + 1])));
                if (!s.isEmpty())
                    e.nom = s;
            } else if (cle == "lsct" || cle == "lsdk") {
                e.section = int(l.u32());
            }
            l.aller(fin);
        }
        l.aller(finExtra);
        if (!l.ok())
            return echec(trm("calques illisibles"));
    }
    // images des calques
    QVector<CalquePsd> res;
    QVector<int> pileGroupes;                   // indices de début (dans res) des groupes ouverts
    for (const Enreg &e : enr) {
        QHash<int, QByteArray> plans;
        for (const auto &c : e.couches) {
            const QByteArray d = l.octets(c.second);
            if (!l.ok())
                return echec(trm("images des calques illisibles"));
            QByteArray plan;
            const int w = e.r.width(), h = e.r.height();
            if (c.first >= -1 && w > 0 && h > 0 && lireCouche(d, w, h, &plan))
                plans.insert(c.first, plan);
        }
        if (e.section == 3) {                   // bas d'un groupe
            pileGroupes.append(int(res.size()));
            continue;
        }
        if (e.section == 1 || e.section == 2) { // haut d'un groupe (le dossier) : caché -> son contenu aussi
            const int debut = pileGroupes.isEmpty() ? 0 : pileGroupes.takeLast();
            for (int i = debut; i < res.size(); ++i) {
                if (e.cache)
                    res[i].visible = false;
                res[i].opacite *= e.opacite / 255.0;
            }
            continue;
        }
        if (e.r.width() <= 0 || e.r.height() <= 0 || plans.isEmpty())
            continue;                           // calque vide ou de réglage
        const int w = e.r.width(), h = e.r.height();
        QImage img(w, h, QImage::Format_ARGB32);
        const bool gris = mode == 1;
        for (int y = 0; y < h; ++y) {
            QRgb *ligne = reinterpret_cast<QRgb *>(img.scanLine(y));
            for (int x = 0; x < w; ++x) {
                const qsizetype i = qsizetype(y) * w + x;
                auto v = [&](int id, int defaut) { return plans.contains(id) ? int(quint8(plans[id][i])) : defaut; };
                const int r = v(0, 0), g = gris ? r : v(1, 0), b = gris ? r : v(2, 0), a = v(-1, 255);
                ligne[x] = qRgba(r, g, b, a);
            }
        }
        CalquePsd c;
        c.nom = e.nom;
        c.image = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        c.position = e.r.topLeft();
        c.opacite = e.opacite / 2.55;
        c.visible = !e.cache;
        c.fusion = e.fusion;
        res.append(c);
    }
    Q_UNUSED(finCalques);
    Q_UNUSED(finMasques);
    if (res.isEmpty())
        return echec(trm("aucun calque d'image"));
    if (calques)
        *calques = res;
    return true;
}

} // namespace motion
