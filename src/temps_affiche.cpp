#include "temps_affiche.h"
#include "icones.h"

#include <QCommandLinkButton>
#include <QCoreApplication>
#include <QDialog>
#include <QLabel>
#include <QLocale>
#include <QSettings>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace temps_affiche {
namespace {
QString tr(const char *texte) { return QCoreApplication::translate("TempsAffiche", texte); }

int &choix()
{
    static int c = std::clamp(QSettings().value("affichage/temps", int(Facon::Secondes)).toInt(), 0, 2);
    return c;
}
}

Facon facon() { return Facon(choix()); }

void regler(Facon f)
{
    choix() = int(f);
    QSettings().setValue("affichage/temps", int(f));
}

void demander(QWidget *parent, const QString &image)
{
    if (QSettings().contains("affichage/temps"))
        return;
    QDialog d(parent);
    d.setWindowTitle(QStringLiteral("Pixane Motion"));
    auto *lay = new QVBoxLayout(&d);
    const int e = d.fontMetrics().height();
    lay->setContentsMargins(e * 3 / 2, e * 3 / 2, e * 3 / 2, e * 3 / 2);
    lay->setSpacing(e * 2 / 3);
    auto *titre = new QLabel(tr("Comment voulez-vous voir le temps ?"));
    QFont f = titre->font();
    f.setPointSizeF(f.pointSizeF() * 1.35);
    f.setBold(true);
    titre->setFont(f);
    lay->addWidget(titre);
    Facon choisie = Facon::Secondes;
    auto bouton = [&](Facon quoi, const char *icone, const QString &texte, const QString &aide) {
        auto *b = new QCommandLinkButton(texte, aide);
        b->setIcon(icones::icone(icone, 22));
        b->setAutoDefault(false);   // les deux à égalité : rien n'est poussé
        b->setMinimumWidth(d.fontMetrics().horizontalAdvance(QLatin1Char('M')) * 34);
        QObject::connect(b, &QPushButton::clicked, &d, [&d, &choisie, quoi] {
            choisie = quoi;
            d.accept();
        });
        lay->addWidget(b);
    };
    bouton(Facon::Secondes, "chrono", tr("En secondes : %1").arg(seconde(5.5, 2) + QStringLiteral(" s")), tr("Le plus simple pour débuter."));
    bouton(Facon::Images, "cle", tr("En secondes et images : %1").arg(secondeImages(5, 15)), tr("5 secondes et 15 images : pour couper à l'image près."));
    auto *note = new QLabel(tr("Pour changer plus tard : clic droit sur la règle du temps, ou Préférences > Affichage."));
    note->setObjectName("discret");
    note->setWordWrap(true);
    lay->addWidget(note);
    d.setFocus();
    if (!image.isEmpty())
        QTimer::singleShot(600, &d, [&d, image] {
            d.grab().save(image);
            d.accept();
        });
    d.exec();
    regler(choisie);   // fenêtre fermée par la croix : secondes, sans redemander
}

QString nom(Facon f)
{
    switch (f) {
    case Facon::Secondes:
        return tr("Secondes (%1)").arg(seconde(2.5, 2) + QStringLiteral(" s"));
    case Facon::Numero:
        return tr("Numéro d'image (60)");
    default:
        return tr("Secondes et images (2 s 12 i)");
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
    return secondeImages(s, int(n % i));   // 5 s 15 i : « 0:00:05:15 » se lisait comme des centièmes
}
}
