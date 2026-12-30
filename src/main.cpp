#include "rapport.h"
#include <cstdlib>
#include <cstdio>
// Pixane Motion — logiciel d'animation et d'effets de la Suite Pixane (Licence Pixane 1.3).
#include "carte3d.h"
#include "journal_bord.h"
#include <windows.h>
#include "journal_bord_qt.h"
#include "media.h"
#include "document.h"
#include "dialogue_export.h"
#include "fenetre.h"
#include "fenetres_travail.h"
#include "puissance.h"
#include "ligne_temps.h"
#include "effets.h"
#include "dialogue_detourage.h"
#include "visionneuse.h"
#include "dialogue_suivi.h"
#include "vue_schema.h"
#include "aide.h"
#include "assistant.h"
#include "pilote_assistant.h"
#include <QScreen>
#include <QDir>
#include "preferences.h"
#include "file_export.h"
#include "instance_unique.h"
#include "langue.h"
#include "temps_affiche.h"
#include "theme.h"
#include "tutos_captures.h"

#include <QApplication>
#include <QMessageBox>
#include <QToolButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QFileInfo>
#include <QSettings>
#include <QTabWidget>
#include <QComboBox>
#include <QPushButton>
#include <QDockWidget>
#include <QEventLoop>
#include <QKeyEvent>
#include <QTimer>
#include <QThread>
#include <QMouseEvent>
#include <QWheelEvent>

#include "ecran_essais.h"
#include "singe.h"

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
    // journal de bord : %LOCALAPPDATA%\Pixane\logs (plantages, fenêtre figée, actions ; rien n'est envoyé)
    jb::demarrer(L"Pixane Motion", PIXANE_VERSION);
    jb::detail(false);   // le mode dépannage repart éteint à chaque démarrage (et après une relance)
    echelleInterface();
    Singe::isoler();
    QApplication app(argc, argv);
    jb::installerQt();
    motion::journalFFmpeg();
    QApplication::setOrganizationName(QStringLiteral("Pixane"));
    QApplication::setApplicationName(nomReglages());
    QApplication::setApplicationDisplayName(QStringLiteral("Pixane Motion"));
    QApplication::setApplicationVersion(QStringLiteral(PIXANE_VERSION));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/pixane-motion.svg")));
    QSettings::setDefaultFormat(QSettings::NativeFormat);
    std::setlocale(LC_NUMERIC, "C");
    langue::installer(app, QSettings().value("langue", langue::AUTO).toString());
    // essais : PIXANE_ESSAI_RAPPORT=<fichier.zip> écrit le rapport pour l'auteur (Aide) sans fenêtre, puis s'arrête
    if (const QString zip = qEnvironmentVariable("PIXANE_ESSAI_RAPPORT"); !zip.isEmpty()) {
        const QString erreur = rapport::fabriquer(zip, QStringLiteral("Pixane Motion"), QStringLiteral(PIXANE_VERSION), QStringLiteral("essai"));
        std::fprintf(stderr, "rapport : %s\n", erreur.isEmpty() ? "ok" : erreur.toUtf8().constData());
        return erreur.isEmpty() ? 0 : 1;
    }
    // essais : PIXANE_ESSAI_BRANCHER=code|desktop|codex|gemini|lmstudio|ouvrir (avec PIXANE_ESSAI_CLAUDE,
    // PIXANE_ESSAI_CLAUDE_DESKTOP, PIXANE_ESSAI_MAISON), sans fenêtre
    if (const QString b = qEnvironmentVariable("PIXANE_ESSAI_BRANCHER"); !b.isEmpty()) {
        qint64 pid = 0;
        const assistant::Branchement r = b == QLatin1String("code")      ? assistant::brancherClaudeCode()
                                         : b == QLatin1String("ouvrir") ? assistant::ouvrirClaudeCode(QDir::tempPath(), &pid)
                                         : b == QLatin1String("codex")    ? assistant::brancherCodex()
                                         : b == QLatin1String("gemini")   ? assistant::brancherGemini()
                                         : b == QLatin1String("lmstudio") ? assistant::brancherLmStudio()
                                                                         : assistant::brancherClaudeDesktop();
        if (pid)
            std::fprintf(stderr, "pid %lld\n", static_cast<long long>(pid));
        std::fprintf(stderr, "branchement %s : %s\n%s\n", qPrintable(b), r.ok ? "ok" : "échec", r.message.toUtf8().constData());
        return r.ok ? 0 : 1;
    }
    // installateur, case « Brancher aux assistants IA » : sans fenêtre, puis s'arrête
    if (QApplication::arguments().contains(QStringLiteral("/brancher-assistants"))) {
        const int n = assistant::brancherInstallation();
        std::fprintf(stderr, "assistants branchés : %d\n", n);
        return 0;
    }

    motion::Videos::utiliserMateriel(QSettings().value("decodage_materiel", false).toBool());
    motion::carte3d::activer(QSettings().value("carte_3d", true).toBool());
    theme::appliquer(app, theme::modeDepuisNom(QSettings().value("affichage/theme", "auto").toString()));

    // essais : PIXANE_CAPTURE_PREFERENCES=<png> : une image par rubrique des Préférences (<png>-0.png…), la rubrique
    // Affichage avec « Traduire… » déplié (-deplie.png), puis arrêt immédiat, sans fenêtre principale ni question
    if (const QString cp = qEnvironmentVariable("PIXANE_CAPTURE_PREFERENCES"); !cp.isEmpty()) {
        puissance::demarrer();
        DialoguePreferences d;
        d.show();
        QCoreApplication::processEvents();
        if (auto *pages = d.findChild<QTabWidget *>()) {
            for (int i = 0; i < pages->count(); ++i) {
                pages->setCurrentIndex(i);
                for (int n = 0; n < 5; ++n) {   // laisser la page prendre sa place avant la photo
                    QCoreApplication::processEvents();
                    QThread::msleep(30);
                }
                d.grab().save(QString(cp).replace(QStringLiteral(".png"), QStringLiteral("-%1.png").arg(i)));
            }
            pages->setCurrentIndex(0);
            for (auto *b : d.findChildren<QToolButton *>(QStringLiteral("depliable")))
                b->setChecked(true);
            for (int n = 0; n < 5; ++n) {
                QCoreApplication::processEvents();
                QThread::msleep(30);
            }
            d.grab().save(QString(cp).replace(QStringLiteral(".png"), QStringLiteral("-deplie.png")));
        }
        std::fflush(nullptr);
        std::_Exit(0);
    }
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
    FenetresTravail::installer();
    puissance::demarrer(); // niveau choisi dans les Préférences, pour pixane-ia
    auto fenetre = std::make_unique<Fenetre>();
    surEcranEssais(fenetre.get());
    if (tutoscaptures::demande())   // fabrication des tutoriels : sur l'écran 2, se photographie puis se ferme
        tutoscaptures::preparer(fenetre.get());
    fenetre->show();
    if (tutoscaptures::demande())
        tutoscaptures::jouer(fenetre.get());
    jb::suivreActions(fenetre.get());
    jb::chienDeGarde(10);
    // essais du journal : PIXANE_ESSAI_JOURNAL=fige (fenêtre bloquée 13 s) ou plante (accès interdit)
    if (const QString e = qEnvironmentVariable("PIXANE_ESSAI_JOURNAL"); !e.isEmpty())
        QTimer::singleShot(1500, [e] {
            if (e == QLatin1String("fige"))
                Sleep(13000);
            else if (e == QLatin1String("plante"))
                *static_cast<volatile int *>(nullptr) = 1;
        });
    QObject::connect(&unique, &InstanceUnique::demande, fenetre.get(), &Fenetre::ouvrirDemande, Qt::QueuedConnection);
    fenetre->demarrerAvec(demandes);
    // jamais pendant un essai ou un tutoriel (PIXANE_REGLAGES) ; PIXANE_ESSAI_QUESTION=<image> : la question seule, puis quitte
    if (const QString e = qEnvironmentVariable("PIXANE_ESSAI_QUESTION"); !e.isEmpty()) {
        temps_affiche::demander(fenetre.get(), e);
        const bool juste = QSettings().value("affichage/temps").toInt() == int(temps_affiche::Facon::Secondes) && QSettings().contains("affichage/temps");
        temps_affiche::demander(fenetre.get(), QStringLiteral("inutile.png"));   // ne doit plus rien demander
        std::printf("question %s, redemandée %s\n", juste ? "OK" : "ERREUR", QFileInfo::exists("inutile.png") ? "ERREUR" : "jamais");
        std::fflush(stdout);
        std::_Exit(juste ? 0 : 1);
    } else if (qEnvironmentVariableIsEmpty("PIXANE_REGLAGES")) {
        temps_affiche::demander(fenetre.get());
    }
    if (Singe::demande()) {   // crash test (singe.h)
        Document *d = fenetre->document();
        auto etat = [](const motion::Projet &x) { return QJsonDocument(x.versJson()).toJson(QJsonDocument::Compact); };
        Singe::Prises p;
        p.etat = [d] {      // la composition ouverte n'est pas une modification : Rétablir rouvre celle où il se passe quelque chose
            QJsonObject o = d->projet.versJson();
            o.remove("active");
            return QJsonDocument(o).toJson(QJsonDocument::Compact);
        };
        p.annuler = [d] { const bool x = d->historique.canUndo(); d->historique.undo(); return x; };
        p.refaire = [d] { const bool x = d->historique.canRedo(); d->historique.redo(); return x; };
        p.controle = [d, etat]() -> QString {
            const QByteArray j = etat(d->projet);
            const qsizetype i = j.indexOf("null");   // un nombre impossible (nan, infini) s'enregistre « null »
            return i > 0 && !j.first(i).endsWith("\"valeur\":") && QByteArray("[,:").contains(j[i - 1]) ? QStringLiteral("nombre impossible : ") + QString::fromUtf8(j.mid(std::max<qsizetype>(0, i - 90), 120)) : QString();
        };
        p.relire = [](const QByteArray &j) -> QString {
            QString err;
            QJsonObject relu = motion::Projet::depuisJson(QJsonDocument::fromJson(j).object(), &err).versJson();
            relu.remove("active");
            const QByteArray k = QJsonDocument(relu).toJson(QJsonDocument::Compact);
            return k == j ? QString() : err + Singe::ecart(j, k);
        };
        p.vue = fenetre->visionneuse();
        p.ligne = fenetre->ligneTemps();
        new Singe(fenetre.get(), p);
    }
    // essais : PIXANE_ESSAI_FENETRES=<fichier> : attente consultable, boutons des fenêtres, puis quitte
    if (const QString e = qEnvironmentVariable("PIXANE_ESSAI_FENETRES"); !e.isEmpty())
        QTimer::singleShot(2500, fenetre.get(), [f = fenetre.get(), e] { FenetresTravail::essayer(f, e); });
    // essais : PIXANE_ESSAI_PLACEMENT=<dossier> (PROJET, placement, fermeture, assistant IA) ; PIXANE_ESSAI_TEXTES=<fichier>
    // (tous les textes affichés, pour le contrôle de la langue), puis quitte
    if (const QString e = qEnvironmentVariable("PIXANE_ESSAI_PLACEMENT"); !e.isEmpty()) {
        QApplication::processEvents();
        std::_Exit(fenetre->essaiPlacement(e) ? 1 : 0);
    }
    // essais : PIXANE_ESSAI_APERCU=<projet>|<image png> : lecture mesurée avant et après le calcul d'avance
    if (const QStringList e = qEnvironmentVariable("PIXANE_ESSAI_APERCU").split(QLatin1Char('|')); e.size() == 2)
        std::_Exit(fenetre->essaiApercu(e[0], e[1]));
    // essais : PIXANE_ESSAI_ECRANS=x,y,l,h (PROJET détaché là, puis fermé), « brutal:x,y,l,h » (arrêt sans fermer) ou « lire »
    if (const QString e = qEnvironmentVariable("PIXANE_ESSAI_ECRANS"); !e.isEmpty()) {
        auto *d = fenetre->findChild<QDockWidget *>("projet");
        auto attendre = [](int ms) { QEventLoop b; QTimer::singleShot(ms, &b, &QEventLoop::quit); b.exec(); };
        attendre(800);
        if (e != QLatin1String("lire")) {
            const QStringList v = e.section(QLatin1Char(':'), -1).split(QLatin1Char(','));
            d->setFloating(true);
            d->setGeometry(v[0].toInt(), v[1].toInt(), v[2].toInt(), v[3].toInt());
            attendre(1500);
        }
        const QRect g = d->geometry();
        std::printf("%s : detache %d, visible %d, place %d,%d %dx%d, ecran %s\n", qPrintable(e), d->isFloating(), d->isVisible(), g.x(), g.y(), g.width(),
                    g.height(), qPrintable(QGuiApplication::screenAt(g.topLeft() + QPoint(40, 10)) ? QGuiApplication::screenAt(g.topLeft() + QPoint(40, 10))->name() : QStringLiteral("AUCUN")));
        std::fflush(stdout);
        if (!e.startsWith(QLatin1String("brutal")))
            fenetre->close();
        QSettings().sync();
        std::_Exit(0);
    }
    if (const QString e = qEnvironmentVariable("PIXANE_ESSAI_TEXTES"); !e.isEmpty()) {
        QApplication::processEvents();
        fenetre->essaiTextes(e);
        std::_Exit(0);
    }
    if (const QString e = qEnvironmentVariable("PIXANE_ESSAI_GALERIE"); !e.isEmpty())   // galerie : tout poser, tout annuler
        std::_Exit(fenetre->essaiGalerie(e) ? 1 : 0);
    if (const QString e = qEnvironmentVariable("PIXANE_ESSAI_OPTIONS"); !e.isEmpty()) {   // barre d'options
        QApplication::processEvents();
        std::_Exit(fenetre->essaiOptions(e) ? 1 : 0);
    }
    // essais : PIXANE_ESSAI_BARRE=<png> : barre d'outils personnalisable, puis quitte
    if (qEnvironmentVariableIsSet("PIXANE_ESSAI_BARRE")) {
        QApplication::processEvents();
        const int e = fenetre->essaiBarre(qEnvironmentVariable("PIXANE_ESSAI_BARRE"));
        std::printf("\n%s (%d erreur(s))\n", e ? "ÉCHEC" : "TOUT EST JUSTE", e);
        std::fflush(stdout);
        std::_Exit(e ? 1 : 0);
    }
    // essais : PIXANE_ESSAI_ZOOM=1 (avec un projet) : Ctrl + roulette, le temps sous la souris ne bouge pas, puis quitte
    if (qEnvironmentVariableIsSet("PIXANE_ESSAI_ZOOM")) {
        QApplication::processEvents();
        int e = 1;
        if (auto *l = fenetre->findChild<LigneTemps *>()) {
            e = 0;
            QWidget *v = l->viewport();
            auto temps = [l](double x) { return (x - l->xTemps(0)) / (l->xTemps(1) - l->xTemps(0)); };
            for (const double f : {0.5, 0.7, 0.9}) {
                l->toutVoir();
                const QPointF s(v->width() * f, v->height() / 2.0);
                const double t = temps(s.x());
                double ecart = 0;
                for (int k = 0; k < 20; ++k) { // 10 crans pour agrandir, 10 pour revenir
                    QWheelEvent w(s, v->mapToGlobal(s), {}, {0, k < 10 ? 120 : -120}, Qt::NoButton, Qt::ControlModifier,
                                  Qt::NoScrollPhase, false);
                    QApplication::sendEvent(v, &w);
                    ecart = std::max(ecart, std::abs(l->xTemps(t) - s.x()));
                }
                const bool bon = ecart < 1 && v->width() > 300;
                e += bon ? 0 : 1;
                std::printf("%s  souris à %.0f %% (%.2f s) : écart %.3f pixel\n", bon ? "ok    " : "ERREUR", f * 100, t, ecart);
            }
            if (auto *vis = fenetre->findChild<Visionneuse *>()) { // Ctrl+= / Ctrl+- : le dessin sous la souris reste en place
                vis->ajuster();
                const QPointF s(vis->width() * 0.3, vis->height() * 0.35);
                QMouseEvent m(QEvent::MouseMove, s, vis->mapToGlobal(s), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
                QApplication::sendEvent(vis, &m);
                const double ecart = vis->ecartZoom(s);
                e += ecart < 0.01 ? 0 : 1;
                std::printf("%s  composition, Ctrl+= : écart %.4f pixel\n", ecart < 0.01 ? "ok    " : "ERREUR", ecart);
            }
        }
        std::printf("\n%s (%d erreur(s))\n", e ? "ÉCHEC" : "TOUT EST JUSTE", e);
        std::fflush(stdout);
        std::_Exit(e ? 1 : 0);
    }
    // essais : PIXANE_ESSAI_FILE=<dossier> : la file d'exportation dans tous ses états
    if (const QString df = qEnvironmentVariable("PIXANE_ESSAI_FILE"); !df.isEmpty())
        QTimer::singleShot(1500, fenetre.get(), [f = fenetre.get(), df] {
            if (auto *dk = f->findChild<QDockWidget *>(QStringLiteral("file_export"))) {
                dk->show();
                dk->raise();
            }
            f->fileExport()->essayer(df, f->document()->projet);
        });
    // essais : PIXANE_CAPTURE=<png> : image de la fenêtre (calque « carre » choisi, temps 1 s), puis fermeture
    if (const QString capture = qEnvironmentVariable("PIXANE_CAPTURE"); !capture.isEmpty()) {
        // PIXANE_IMPORTER=<fichier> : importé (calque choisi) ; PIXANE_LIRE=1 : lecture (avec le son) pendant 1 s
        QTimer::singleShot(600, fenetre.get(), [f = fenetre.get()] {
            f->document()->choisir(qEnvironmentVariable("PIXANE_CHOISIR", QStringLiteral("carre")));   // PIXANE_CHOISIR : un autre calque
            f->document()->allerA(qEnvironmentVariable("PIXANE_TEMPS", QStringLiteral("1")).toDouble()); // PIXANE_TEMPS : autre moment
            if (qEnvironmentVariableIntValue("PIXANE_CAMERA") > 0) {    // PIXANE_CAMERA=1 : « carre » en 3D, caméra choisie
                f->document()->modifier(QStringLiteral("3D"), [](motion::Projet &p) {
                    if (motion::Composition *c = p.composition(p.active))
                        for (motion::Calque &k : c->calques)
                            if (k.id == QLatin1String("carre")) {
                                k.trois_d = true;
                                k.rotation_y.valeur = {35.0};
                            }
                });
                f->nouveauCalque(int(motion::Genre::Camera));
            }
            if (qEnvironmentVariableIntValue("PIXANE_EXPOSITION") > 0)   // feuille d'exposition : propriétés animées seules
                if (auto *lt = f->findChild<LigneTemps *>())
                    lt->setSeulementAnimees(true);
            if (const QString imp = qEnvironmentVariable("PIXANE_IMPORTER"); !imp.isEmpty())
                f->importerFichiers({imp});
            if (const QString ef = qEnvironmentVariable("PIXANE_EFFET"); !ef.isEmpty())   // effet ajouté au calque choisi (images)
                f->document()->modifier(QStringLiteral("essai"), [d = f->document(), ef](motion::Projet &pj) {
                    motion::Composition *cc = pj.composition(pj.active);
                    if (const int i = cc ? cc->indice(d->choisi()) : -1; i >= 0)
                        cc->calques[i].effets << motion::nouvelEffet(ef);
                });
            if (qEnvironmentVariableIsSet("PIXANE_PEINDRE"))   // peinture au tampon sur le calque choisi (images)
                f->document()->modifier(QStringLiteral("essai"), [d = f->document()](motion::Projet &pj) {
                    motion::Composition *cc = pj.composition(pj.active);
                    if (const int i = cc ? cc->indice(d->choisi()) : -1; i >= 0) {
                        cc->calques[i].peindre = true;
                        cc->calques[i].tampon = true;
                        cc->calques[i].douceur_pinceau = 0.3;
                    }
                });
            if (const QString dt = qEnvironmentVariable("PIXANE_DETOURER"); !dt.isEmpty()) {   // fenêtre du détourage (image)
                auto *dd = new DialogueDetourage(f->document(), f->document()->choisi(), dt.endsWith(QLatin1String("enlever.png")), f);
                dd->show();
                QTimer::singleShot(800, dd, [dd, dt] { dd->grab().save(dt); });
            }
            if (const int s = qEnvironmentVariableIntValue("PIXANE_LIRE"); s > 0) {   // lecture pendant s secondes
                f->lireOuPause();
                QTimer::singleShot(1000 * s, f, [f] { f->lireOuPause(); });
            }
        });
        // PIXANE_EXPORT=<fichier> [PIXANE_EXPORT_FORMAT=<id>] : image de la fenêtre « Exporter » (<capture>_export.png),
        // exportation par la file, puis image de la fenêtre quand elle est finie
        const QString exp = qEnvironmentVariable("PIXANE_EXPORT");
        if (!exp.isEmpty()) {
            QTimer::singleShot(1200, fenetre.get(), [f = fenetre.get(), capture, exp] {
                const motion::Composition *c = f->document()->comp();
                DialogueExport d(f->document()->projet, *c, QString(), f);
                d.show();
                QCoreApplication::processEvents();
                d.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("_export.png")));
                motion::ReglagesExport r = d.reglages();
                r.fichier = exp;
                r.format = qEnvironmentVariable("PIXANE_EXPORT_FORMAT", QStringLiteral("mp4_h264"));
                d.close();
                f->fileExport()->demarrer(f->fileExport()->ajouter(f->document()->projet, r));
                f->findChild<QDockWidget *>(QStringLiteral("file_export"))->show();
                auto *attente = new QTimer(f);
                QObject::connect(attente, &QTimer::timeout, f, [f, capture, attente] {
                    if (f->fileExport()->occupe())
                        return;
                    attente->stop();
                    f->grab().save(capture);
                    f->document()->historique.setClean();
                    f->close();
                });
                attente->start(300);
            });
        } else {
            QTimer::singleShot(2000 + 1000 * qEnvironmentVariableIntValue("PIXANE_LIRE"), fenetre.get(), [f = fenetre.get(), capture] {
                if (const QString cb = qEnvironmentVariable("PIXANE_COURBES"); !cb.isEmpty()) {   // onglet COURBES
                    for (QDockWidget *dk : f->findChildren<QDockWidget *>())
                        if (dk->objectName() == QLatin1String("courbes"))
                            dk->raise();
                    f->document()->clesChoisies = {{QStringLiteral("carre"), QStringLiteral("position"), 1}};
                    emit f->document()->selectionChange();
                    if (cb == QLatin1String("vitesse"))
                        for (QComboBox *cbx : f->findChildren<QComboBox *>())
                            if (cbx->count() == 2 && cbx->parent() && cbx->parent()->inherits("EditeurCourbes"))
                                cbx->setCurrentIndex(1);
                    QCoreApplication::processEvents();
                }
                if (qEnvironmentVariableIntValue("PIXANE_DEFILER") > 0)   // PROPRIÉTÉS défilé jusqu'en bas
                    for (QScrollArea *z : f->findChildren<QScrollArea *>())
                        if (z->inherits("PanneauProprietes"))
                            z->verticalScrollBar()->setValue(z->verticalScrollBar()->maximum());
                QCoreApplication::processEvents();
                if (qEnvironmentVariableIntValue("PIXANE_ENREGISTRER") > 0) {   // geste de souris en cercle, enregistré
                    Visionneuse *v = f->visionneuse();
                    v->setEnregistrement(true);
                    const QPointF c(v->width() / 2.0, v->height() / 2.0);
                    auto souris = [v](QEvent::Type ty, QPointF q) {
                        QMouseEvent e(ty, q, v->mapToGlobal(q), Qt::LeftButton,
                                      ty == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
                        QCoreApplication::sendEvent(v, &e);
                    };
                    souris(QEvent::MouseButtonPress, c);
                    for (int i = 1; i <= 60; ++i) {
                        const double a = i / 60.0 * 2 * M_PI;
                        QThread::msleep(20);
                        QCoreApplication::processEvents();
                        souris(QEvent::MouseMove, c + QPointF(120 * std::sin(a), 60 * (1 - std::cos(a))));
                    }
                    souris(QEvent::MouseButtonRelease, c);
                    v->setEnregistrement(false);
                    QCoreApplication::processEvents();
                }
                if (const QString mo = qEnvironmentVariable("PIXANE_MODELE"); !mo.isEmpty()) {   // un modèle prêt à l'emploi
                    f->nouveauModele(mo.toInt());
                    f->document()->allerA(qEnvironmentVariable("PIXANE_TEMPS", QStringLiteral("2")).toDouble());
                    QCoreApplication::processEvents();
                }
                if (const QString pt = qEnvironmentVariable("PIXANE_PARTICULES"); !pt.isEmpty()) {   // un modèle de particules
                    f->nouvellesParticules(pt);
                    f->document()->allerA(qEnvironmentVariable("PIXANE_TEMPS", QStringLiteral("2")).toDouble());
                    QCoreApplication::processEvents();
                }
                if (const QString psd = qEnvironmentVariable("PIXANE_PSD"); !psd.isEmpty()) {   // PSD en calques, ouvert, animé
                    f->importerPsd(psd);
                    Document *d = f->document();
                    d->projet.active = d->projet.compositions.last().id;
                    d->choisir({});
                    emit d->compositionChange();
                    emit d->change();
                    d->allerA(0);
                    f->animerAuto();
                    d->allerA(qEnvironmentVariable("PIXANE_TEMPS", QStringLiteral("0.5")).toDouble());
                    QCoreApplication::processEvents();
                }
                if (qEnvironmentVariableIntValue("PIXANE_MARIONNETTE") > 0) {   // forme, 3 épingles plantées, la 3e tirée
                    f->nouveauCalque(int(motion::Genre::Forme));
                    f->document()->modifier(QStringLiteral("essai"), [](motion::Projet &pj) {
                        motion::Calque &k = pj.composition(pj.active)->calques[0];
                        k.taille_forme.valeur = {900, 140};
                    });
                    Visionneuse *v = f->visionneuse();
                    v->setEpingles(true);
                    const QPointF c(v->width() / 2.0, v->height() / 2.0);
                    const double l = v->width() * 0.2;
                    auto souris = [v](QEvent::Type ty, QPointF q) {
                        QMouseEvent e(ty, q, v->mapToGlobal(q), Qt::LeftButton,
                                      ty == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
                        QCoreApplication::sendEvent(v, &e);
                    };
                    const bool chaine = qEnvironmentVariableIntValue("PIXANE_MARIONNETTE") == 2;   // 2 : squelette (Maj + clic)
                    for (double dx : {-l, 0.0, l}) {
                        if (chaine && dx > -l) {
                            QMouseEvent e(QEvent::MouseButtonPress, c + QPointF(dx, 0), v->mapToGlobal(c + QPointF(dx, 0)), Qt::LeftButton,
                                          Qt::LeftButton, Qt::ShiftModifier);
                            QCoreApplication::sendEvent(v, &e);
                            souris(QEvent::MouseButtonRelease, c + QPointF(dx, 0));
                            continue;
                        }
                        souris(QEvent::MouseButtonPress, c + QPointF(dx, 0));
                        souris(QEvent::MouseButtonRelease, c + QPointF(dx, 0));
                    }
                    souris(QEvent::MouseButtonPress, c + QPointF(l, 0));
                    for (int i = 1; i <= 10; ++i)
                        souris(QEvent::MouseMove, c + QPointF(l - i * 4, -i * 12));
                    souris(QEvent::MouseButtonRelease, c + QPointF(l - 40, -120));
                    QCoreApplication::processEvents();
                }
                if (qEnvironmentVariableIntValue("PIXANE_PLUME") > 0) {   // plume : une forme courbe fermée, puis un tracé ouvert (2 : un masque)
                    Visionneuse *v = f->visionneuse();
                    Document *d = f->document();
                    const QPointF c(v->width() / 2.0, v->height() / 2.0);
                    const double u = v->width() / 1000.0;
                    auto souris = [v](QEvent::Type ty, QPointF q) {
                        QMouseEvent e(ty, q, v->mapToGlobal(q), Qt::LeftButton,
                                      ty == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
                        QCoreApplication::sendEvent(v, &e);
                    };
                    auto clic = [&](QPointF q, QPointF tire = {}) {
                        souris(QEvent::MouseButtonPress, c + q * u);
                        if (!tire.isNull())
                            for (int i = 1; i <= 5; ++i)
                                souris(QEvent::MouseMove, c + (q + tire * (i / 5.0)) * u);
                        souris(QEvent::MouseButtonRelease, c + (q + tire) * u);
                    };
                    d->choisir(QString());
                    v->setPlume(true);
                    clic({-260, -40});
                    clic({-60, -200}, {120, 0});
                    clic({200, -60});
                    clic({60, 160}, {-120, 0});
                    clic({-260, -40});                    // premier point : fermé
                    const QString forme = d->choisis().value(0);
                    if (qEnvironmentVariableIntValue("PIXANE_PLUME") == 2) {   // 2 : masque à la plume sur un calque de couleur
                        f->nouveauCalque(int(motion::Genre::Couleur));
                        clic({120, -180});
                        clic({420, -60}, {0, 80});
                        clic({300, 200});
                        clic({120, -180});
                    } else {                                // tracé laissé ouvert (Entrée)
                        d->choisir(QString());
                        clic({260, -40});
                        clic({420, 60});
                        clic({300, 200}, {-60, 40});
                        QKeyEvent entree(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
                        QCoreApplication::sendEvent(v, &entree);
                    }
                    d->choisir(forme);
                    clic({-60, -200});                    // point courbe choisi : ses poignées
                    QCoreApplication::processEvents();
                }
                if (qEnvironmentVariableIntValue("PIXANE_MARQUEURS") > 0) {   // marqueurs, zone de travail, animation prête
                    Document *d = f->document();
                    f->nouveauCalque(int(motion::Genre::Texte));
                    f->animationPrete(6);                 // surgir avec un rebond
                    f->animationPrete(11);                // glisser vers la gauche
                    for (const double t : {1.0, 3.5}) {
                        d->allerA(t);
                        f->ajouterMarqueur(false);
                    }
                    d->modifier(QStringLiteral("essai"), [](motion::Projet &p) {
                        motion::Composition *c = p.composition(p.active);
                        c->marqueurs[0].nom = QStringLiteral("Couplet");
                        c->marqueurs[1].nom = QStringLiteral("Refrain");
                        c->marqueurs[1].duree = 2;
                        c->marqueurs[1].couleur = QColor(230, 80, 120);
                    });
                    d->allerA(2);
                    f->ajouterMarqueur(true);
                    d->allerA(0.5);
                    f->zoneTravail(0);
                    d->allerA(6);
                    f->zoneTravail(1);
                    d->allerA(1.2);
                    QCoreApplication::processEvents();
                }
                if (qEnvironmentVariableIntValue("PIXANE_DESSIN") > 0) {   // calque de dessin : un trait à 0 s, un autre 2 images plus loin
                    f->nouveauCalque(int(motion::Genre::Dessin));
                    Visionneuse *v = f->visionneuse();
                    const QPointF c(v->width() / 2.0, v->height() / 2.0);
                    auto souris = [v](QEvent::Type ty, QPointF q) {
                        QMouseEvent e(ty, q, v->mapToGlobal(q), Qt::LeftButton,
                                      ty == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
                        QCoreApplication::sendEvent(v, &e);
                    };
                    auto trait = [&](double dx) {
                        souris(QEvent::MouseButtonPress, c + QPointF(dx - 80, 40));
                        for (int i = 1; i <= 30; ++i)
                            souris(QEvent::MouseMove, c + QPointF(dx - 80 + i * 5.3, 40 - 60 * std::sin(i / 30.0 * M_PI)));
                        souris(QEvent::MouseButtonRelease, c + QPointF(dx + 80, 40));
                    };
                    const double t0 = f->document()->temps(), ips = f->document()->comp()->ips;
                    trait(0);
                    f->document()->allerA(t0 + 2 / ips);
                    trait(40);
                    f->document()->allerA(t0 + 4 / ips);
                    trait(80);
                    f->document()->allerA(t0 + 2 / ips);
                    QCoreApplication::processEvents();
                }
                if (qEnvironmentVariableIntValue("PIXANE_SUIVI") > 0) {   // fenêtre du suivi (<capture>_suivi.png), puis suivi
                    if (const motion::Calque *k = f->document()->calqueChoisi(); k && k->genre == motion::Genre::Video) {
                        DialogueSuivi ds(f->document(), k->id, f);
                        if (auto *g = ds.findChild<QComboBox *>())
                            g->setCurrentIndex(qEnvironmentVariableIntValue("PIXANE_SUIVI") - 1);
                        ds.show();
                        QCoreApplication::processEvents();
                        ds.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("_suivi.png")));
                        for (QPushButton *b : ds.findChildren<QPushButton *>())
                            if (b->text() == DialogueSuivi::tr("Suivre"))
                                b->click();
                        f->document()->allerA(f->document()->temps() + qEnvironmentVariable("PIXANE_SUIVI_APRES", QStringLiteral("2")).toDouble());
                        QCoreApplication::processEvents();
                    }
                }
                {   // laisser les panneaux finir leur mise en page (sinon PROPRIÉTÉS paraît écrasé sur l'image)
                    QEventLoop attente;
                    QTimer::singleShot(400, &attente, &QEventLoop::quit);
                    attente.exec();
                }
                f->grab().save(capture);
                if (qEnvironmentVariableIntValue("PIXANE_SCHEMA") > 0) {   // schéma des liens : <capture>_schema.png
                    VueSchema s(f->document());
                    s.resize(1100, 520);
                    s.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("_schema.png")));
                }
                if (qEnvironmentVariableIntValue("PIXANE_AIDE") > 0) {   // aussi : guide (<capture>_guide.png), À propos
                    aide::FenetreGuide g(f);
                    g.ouvrir(qEnvironmentVariable("PIXANE_CHAPITRE", QStringLiteral("Animer le texte")));
                    QCoreApplication::processEvents();
                    g.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("_guide.png")));
                    g.close();
                    aide::APropos ap(f);
                    ap.show();
                    QCoreApplication::processEvents();
                    ap.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("_apropos.png")));
                    ap.close();
                    aide::FenetreTiers ti(f);
                    ti.show();
                    QCoreApplication::processEvents();
                    ti.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("_tiers.png")));
                    ti.close();
                    DialoguePreferences pr(f);              // chaque onglet des Préférences : <capture>_pref<n>.png
                    pr.show();
                    if (auto *o = pr.findChild<QTabWidget *>())
                        for (int i = 0; i < o->count(); ++i) {
                            o->setCurrentIndex(i);
                            QCoreApplication::processEvents();
                            pr.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("_pref%1.png").arg(i)));
                        }
                    pr.close();
                }
                f->document()->historique.setClean();
                f->close();
            });
        }
    }
    // recherche d'une nouvelle version au démarrage (si cochée dans Aide), sans rien montrer si tout est à jour
    if (QSettings().value("maj_auto", false).toBool() && qEnvironmentVariableIsEmpty("PIXANE_CAPTURE"))
        QTimer::singleShot(8000, fenetre.get(), [f = fenetre.get()] { f->chercherMiseAJour(true); });
    const int code = app.exec();
    fenetre.reset();
    jb::arreter();
    aide::MisesAJour::installerSiPrete();   // mise à jour téléchargée et vérifiée : installée après la fermeture
    return code;
}
