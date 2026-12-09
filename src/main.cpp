// Pixane Motion — logiciel d'animation et d'effets de la Suite Pixane (Licence Pixane 1.3).
#include "document.h"
#include "fenetre.h"
#include "instance_unique.h"
#include "langue.h"
#include "theme.h"

#include <QApplication>
#include <QMessageBox>
#include <QSettings>
#include <QTimer>

#include <clocale>
#include <memory>

namespace {

// Réglages : HKCU\Software\Pixane\Pixane Motion ; pour les essais, PIXANE_REGLAGES=<autre nom> (comme Pixane Photo
// et Pixane Video) : les essais ne touchent jamais aux réglages de la vraie installation.
QString nomReglages()
{
    const QString essai = qEnvironmentVariable("PIXANE_REGLAGES");
    return essai.isEmpty() ? QStringLiteral("Pixane Motion") : essai;
}

// Taille de l'interface (Affichage > Taille de l'interface), comme dans la Suite : QT_SCALE_FACTOR avant QApplication.
void echelleInterface()
{
    const QByteArray heritee = qgetenv("QT_SCALE_FACTOR");
    if (!heritee.isEmpty() && heritee == qgetenv("PIXANE_ECHELLE"))
        qunsetenv("QT_SCALE_FACTOR");
    qunsetenv("PIXANE_ECHELLE");
    if (!qgetenv("QT_SCALE_FACTOR").isEmpty())
        return;
    bool ok = false;
    const int pc = QSettings(QSettings::NativeFormat, QSettings::UserScope, QStringLiteral("Pixane"), nomReglages())
                       .value("echelle_interface", 100)
                       .toInt(&ok);
    if (ok && pc != 100 && pc >= 50 && pc <= 300) {
        const QByteArray facteur = QByteArray::number(pc / 100.0, 'g', 4);
        qputenv("QT_SCALE_FACTOR", facteur);
        qputenv("PIXANE_ECHELLE", facteur);
    }
}

} // namespace

int main(int argc, char *argv[])
{
    echelleInterface();
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("Pixane"));
    QApplication::setApplicationName(nomReglages());
    QApplication::setApplicationDisplayName(QStringLiteral("Pixane Motion"));
    QApplication::setApplicationVersion(QStringLiteral(PIXANE_VERSION));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/pixane-motion.svg")));
    QSettings::setDefaultFormat(QSettings::NativeFormat);
    std::setlocale(LC_NUMERIC, "C");
    langue::installer(app, QSettings().value("langue", langue::AUTO).toString());
    theme::appliquer(app, theme::modeDepuisNom(QSettings().value("affichage/theme", "auto").toString()));

    InstanceUnique unique;
    QStringList demandes = QApplication::arguments().mid(1);
    const bool relance = demandes.removeAll(QStringLiteral("/relance")) > 0;
    if (qEnvironmentVariableIsEmpty("PIXANE_REGLAGES")) {
        if (!unique.prendre(relance ? 20000 : 0)) {
            if (!unique.transmettre(demandes))
                QMessageBox::information(nullptr, QStringLiteral("Pixane Motion"),
                                         QObject::tr("Pixane Motion est déjà ouvert, mais il ne répond pas pour le "
                                                     "moment.\nAttendez la fin de son travail, ou fermez-le, puis "
                                                     "recommencez."));
            return 0;
        }
    }
    auto fenetre = std::make_unique<Fenetre>();
    fenetre->show();
    QObject::connect(&unique, &InstanceUnique::demande, fenetre.get(), &Fenetre::ouvrirDemande, Qt::QueuedConnection);
    fenetre->demarrerAvec(demandes);
    // essais : PIXANE_CAPTURE=<png> : image de la fenêtre (calque « carre » choisi, temps 1 s), puis fermeture
    if (const QString capture = qEnvironmentVariable("PIXANE_CAPTURE"); !capture.isEmpty()) {
        QTimer::singleShot(600, fenetre.get(), [f = fenetre.get()] {
            f->document()->choisir(QStringLiteral("carre"));
            f->document()->allerA(1.0);
        });
        QTimer::singleShot(2000, fenetre.get(), [f = fenetre.get(), capture] {
            f->grab().save(capture);
            f->document()->historique.setClean();
            f->close();
        });
    }
    return app.exec();
}
