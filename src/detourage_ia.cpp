#include "detourage_ia.h"
#include "effets.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QMutex>
#include <QSettings>
#include <QStandardPaths>
#include <QtEndian>

#include <QDateTime>

#include <algorithm>
#include <cstring>
#include <cmath>
#include <memory>

namespace motion {

bool FichierMasques::ouvrir(const QString &chemin)
{
    QFile f(chemin);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QByteArray b = f.readAll();
    if (b.size() < 32 || !b.startsWith("PXMASQ01"))
        return false;
    const char *p = b.constData() + 8;
    const quint32 l = qFromLittleEndian<quint32>(p), h = qFromLittleEndian<quint32>(p + 4);
    double i;
    std::memcpy(&i, p + 8, 8);
    const qint32 prem = qFromLittleEndian<qint32>(p + 16);
    const quint32 n = qFromLittleEndian<quint32>(p + 20);
    if (l == 0 || h == 0 || l > 8192 || h > 8192 || n > 10000000)
        return false;
    largeur = int(l);
    hauteur = int(h);
    ips = i > 0 ? i : 25;
    premiere = prem;
    z.clear();
    qsizetype pos = 32;
    for (quint32 k = 0; k < n; ++k) {
        if (pos + 4 > b.size())
            return false;
        const quint32 t = qFromLittleEndian<quint32>(b.constData() + pos);
        pos += 4;
        if (pos + qsizetype(t) > b.size())
            return false;
        z.append(b.mid(pos, t));
        pos += t;
    }
    return true;
}

bool FichierMasques::ecrire(const QString &chemin) const
{
    QFile f(chemin);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    QByteArray b("PXMASQ01");
    auto u32 = [&](quint32 v) {
        char c[4];
        qToLittleEndian(v, c);
        b.append(c, 4);
    };
    u32(quint32(largeur));
    u32(quint32(hauteur));
    b.append(reinterpret_cast<const char *>(&ips), 8);
    u32(quint32(premiere));
    u32(quint32(z.size()));
    for (const QByteArray &x : z) {
        u32(quint32(x.size()));
        b.append(x);
    }
    return f.write(b) == b.size();
}

void FichierMasques::ajouter(const QImage &m0)
{
    const QImage m = m0.convertToFormat(QImage::Format_Grayscale8);
    QByteArray brut;
    bool rien = true;
    for (int y = 0; y < m.height(); ++y) {
        brut.append(reinterpret_cast<const char *>(m.constScanLine(y)), m.width());
        for (int x = 0; x < m.width() && rien; ++x)
            rien = m.constScanLine(y)[x] == 0;
    }
    largeur = m.width();
    hauteur = m.height();
    z.append(rien ? QByteArray() : qCompress(brut, 1).mid(4));   // zlib seul (sans la taille que Qt met devant)
}

QImage FichierMasques::masque(int numero) const
{
    QImage m(largeur, hauteur, QImage::Format_Grayscale8);
    m.fill(0);
    if (z.isEmpty())
        return m;
    const int i = std::clamp(numero - premiere, 0, int(z.size()) - 1);
    if (z[i].isEmpty())
        return m;
    char t[4];
    qToBigEndian(quint32(largeur * hauteur), t);
    const QByteArray brut = qUncompress(QByteArray(t, 4) + z[i]);
    if (brut.size() < largeur * hauteur)
        return m;
    for (int y = 0; y < hauteur; ++y)
        std::memcpy(m.scanLine(y), brut.constData() + qsizetype(y) * largeur, size_t(largeur));
    return m;
}

namespace {

struct Garde {
    QDateTime date;
    std::shared_ptr<FichierMasques> f;
};

} // namespace

QImage masqueIA(const QString &fichier, double tempsSource)
{
    static QMutex verrou;
    static QHash<QString, Garde> cache;
    std::shared_ptr<FichierMasques> f;
    {
        QMutexLocker v(&verrou);
        const QDateTime d = QFileInfo(fichier).lastModified();
        Garde &g = cache[fichier];
        if (!g.f || g.date != d) {
            auto n = std::make_shared<FichierMasques>();
            g.f = n->ouvrir(fichier) ? n : nullptr;
            g.date = d;
        }
        f = g.f;
    }
    if (!f)
        return {};
    return f->masque(int(std::floor(tempsSource * f->ips + 0.5)));
}

void appliquerDetourageIA(QImage &image, const Calque &k, double t, double tempsSource)
{
    if (k.masque_ia.isEmpty() || image.isNull())
        return;
    QImage m = masqueIA(k.masque_ia, tempsSource);
    if (m.isNull())
        return;
    if (m.size() != image.size())
        m = m.scaled(image.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    // élargir (+) / resserrer (−) : flou puis seuil ; adoucir : flou du bord
    const double echelle = double(image.width()) / std::max(1, k.largeur);
    const double marge = k.masque_ia_marge.a1(t) * echelle, doux = std::max(0.0, k.masque_ia_doux.a1(t)) * echelle;
    if (std::abs(marge) >= 0.5) {
        QImage a(m.size(), QImage::Format_ARGB32_Premultiplied);
        for (int y = 0; y < m.height(); ++y) {
            QRgb *l = reinterpret_cast<QRgb *>(a.scanLine(y));
            const uchar *s = m.constScanLine(y);
            for (int x = 0; x < m.width(); ++x)
                l[x] = qRgba(0, 0, 0, s[x]);
        }
        flouter(a, std::abs(marge), std::abs(marge));
        const int seuil = marge > 0 ? 8 : 247;
        for (int y = 0; y < m.height(); ++y) {
            const QRgb *l = reinterpret_cast<const QRgb *>(a.constScanLine(y));
            uchar *s = m.scanLine(y);
            for (int x = 0; x < m.width(); ++x)
                s[x] = qAlpha(l[x]) >= seuil ? 255 : 0;
        }
    }
    QImage alpha(m.size(), QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < m.height(); ++y) {
        QRgb *l = reinterpret_cast<QRgb *>(alpha.scanLine(y));
        const uchar *s = m.constScanLine(y);
        for (int x = 0; x < m.width(); ++x)
            l[x] = qRgba(0, 0, 0, k.masque_ia_inverse ? 255 - s[x] : s[x]);
    }
    if (doux >= 0.3)
        flouter(alpha, doux, doux);
    if (image.format() != QImage::Format_ARGB32_Premultiplied)
        image = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < image.height(); ++y) {
        QRgb *l = reinterpret_cast<QRgb *>(image.scanLine(y));
        const QRgb *a = reinterpret_cast<const QRgb *>(alpha.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            const int v = qAlpha(a[x]);
            if (v == 255)
                continue;
            const QRgb p = l[x];
            l[x] = qRgba(qRed(p) * v / 255, qGreen(p) * v / 255, qBlue(p) * v / 255, qAlpha(p) * v / 255);
        }
    }
}

QString programmeIA()
{
    QStringList essais;
    if (const QString e = qEnvironmentVariable("PIXANE_IA"); !e.isEmpty())
        essais << e;
    const QString ici = QCoreApplication::applicationDirPath();
    essais << ici + QStringLiteral("/pixane-ia.exe") << QDir(ici).absoluteFilePath(QStringLiteral("../Pixane Video/pixane-ia.exe"));
    // dossier d'installation de Pixane Video (inscrit par son installateur)
    const QString cle = QStringLiteral("Software/Microsoft/Windows/CurrentVersion/Uninstall/{D6D96532-2AA7-496C-BD94-E5C0C1F19C2D}_is1");
    for (const char *racine : {"HKEY_CURRENT_USER", "HKEY_LOCAL_MACHINE"}) {
        for (const auto format : {QSettings::Registry64Format, QSettings::Registry32Format}) {
            QSettings r(QLatin1String(racine) + QLatin1Char('\\') + QString(cle).replace(QLatin1Char('/'), QLatin1Char('\\')), format);
            if (const QString d = r.value(QStringLiteral("InstallLocation")).toString(); !d.isEmpty())
                essais << QDir(d).filePath(QStringLiteral("pixane-ia.exe"));
        }
    }
    for (const QString &e : essais)
        if (QFileInfo(e).isFile())
            return QDir::toNativeSeparators(QFileInfo(e).absoluteFilePath());
    return {};
}

QString dossierModelesIA()
{
    // %LOCALAPPDATA%\Pixane\modeles (commun à la Suite)
    QString base = qEnvironmentVariable("LOCALAPPDATA");
    if (base.isEmpty())
        base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    return QDir::toNativeSeparators(QDir(base).filePath(QStringLiteral("Pixane/modeles")));
}

QStringList modelesSuiviManquants()
{
    QStringList l;
    for (const char *n : {"suivi-vision.onnx", "suivi-decodeur.onnx", "suivi-attention.onnx", "suivi-memoire.onnx"})
        if (!QFileInfo::exists(QDir(dossierModelesIA()).filePath(QLatin1String(n))))
            l << QLatin1String(n);
    return l;
}

} // namespace motion
