#include "temps_affiche.h"

#include <QCoreApplication>
#include <QLocale>
#include <QSettings>

#include <algorithm>
#include <cmath>

namespace temps_affiche {
namespace {
QString tr(const char *texte) { return QCoreApplication::translate("TempsAffiche", texte); }

int &choix()
{
    static int c = std::clamp(QSettings().value("affichage/temps", 0).toInt(), 0, 2);
    return c;
}
}

Facon facon() { return Facon(choix()); }

void regler(Facon f)
{
    choix() = int(f);
    QSettings().setValue("affichage/temps", int(f));
}

QString nom(Facon f)
{
    switch (f) {
    case Facon::Secondes:
        return tr("Secondes (%1)").arg(seconde(2.5, 2) + QStringLiteral(" s"));
    case Facon::Numero:
        return tr("Numéro d'image (60)");
    default:
        return tr("Secondes et images (0:00:02:12)");
    }
}

QString seconde(double s, int decimales)
{
    qint64 parts = 1;
    for (int i = 0; i < decimales; ++i)
        parts *= 10;
    const qint64 n = std::max<qint64>(0, std::llround(s * double(parts)));
    const qint64 entier = n / parts, minutes = entier / 60;
    QString t = minutes ? QStringLiteral("%1:%2").arg(minutes).arg(entier % 60, 2, 10, QLatin1Char('0')) : QString::number(entier);
    if (decimales)
        t += QLocale().decimalPoint() + QStringLiteral("%1").arg(n % parts, decimales, 10, QLatin1Char('0'));
    return t;
}

QString secondeImages(qint64 s, int images)
{
    const QString i = images ? tr("%1 i").arg(images) : QString();
    if (images && !s)
        return i;
    const QString t = tr("%1 s").arg(seconde(double(s), 0));
    return images ? t + QLatin1Char(' ') + i : t;
}

QString compteur(double t, double ips)
{
    const qint64 n = qint64(std::floor(t * ips + 0.5));
    if (facon() == Facon::Numero)
        return QString::number(n);
    if (facon() == Facon::Secondes)
        return seconde(double(n) / ips, ips > 100 ? 3 : 2) + QStringLiteral(" s");
    const int i = std::max(1, int(std::round(ips)));
    const qint64 s = n / i;
    return QStringLiteral("%1:%2:%3:%4")
        .arg(s / 3600)
        .arg((s / 60) % 60, 2, 10, QLatin1Char('0'))
        .arg(s % 60, 2, 10, QLatin1Char('0'))
        .arg(n % i, 2, 10, QLatin1Char('0'));
}
}
