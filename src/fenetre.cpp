#include "fenetre.h"

#include "installation_polices.h"
#include "polices_chaud.h"
#include "occupation.h"
#include "rapport.h"
#include "ofx_hote.h"
#include "agencement.h"
#include "aide.h"
#include "dossiers.h"
#include "editeur_courbes.h"
#include "fenetres_travail.h"
#include "preferences.h"
#include "journal_bord.h"
#include "journal_bord_qt.h"

#include "dialogue_export.h"
#include "dialogue_suivi.h"
#include "suivi_camera.h"
#include "modele3d.h"
#include "vue_schema.h"
#include "lottie.h"
#include "import_lottie.h"
#include "import_svg.h"
#include "psd.h"
#include "animations_pretes.h"
#include "galerie.h"
#include "auto_anim.h"
#include "scripts.h"
#include "page_web.h"
#include "particules.h"
#include "modeles.h"
#include "cles.h"
#include "dialogue_detourage.h"
#include "langue.h"
#include "dossiers.h"
#include "rythme.h"
#include "document.h"
#include "file_export.h"
#include "icones.h"
#include "langue.h"
#include "lecture_son.h"
#include "media.h"
#include "ligne_temps.h"
#include "panneau_projet.h"
#include "pilote_assistant.h"
#include "panneau_proprietes.h"
#include "temps_affiche.h"
#include "theme.h"
#include "visionneuse.h"

#define N_(x) x
#include <QAction>
#include <QProgressDialog>
#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QColorDialog>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include "integres.h"
#include <QBuffer>
#include <QDir>
#include <QDockWidget>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QCheckBox>
#include <QDirIterator>
#include <QUrl>
#include <QStandardPaths>
#include <QDesktopServices>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QImageReader>
#include <QImageWriter>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenuBar>
#include <QRegularExpression>
#include <QInputDialog>
#include <QProgressDialog>
#include <QMessageBox>
#include <QPainter>
#include <QProcess>
#include <QPushButton>
#include <QSettings>
#include <cstdio>
#include <QToolBar>
#include "barre_options.h"
#include "barre_perso.h"
#include <QFile>
#include <QSignalBlocker>
#include <QLocale>
#include <QDateTime>
#include <QJsonObject>
#include <QJsonDocument>
#include <QSaveFile>
#include <QSpinBox>
#include <QStatusBar>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

using namespace motion;

namespace {

QStringList extensionsImages()
{
    QStringList l;
    for (const QByteArray &f : QImageReader::supportedImageFormats())
        l << QStringLiteral("*.") + QString::fromLatin1(f);
    return l;
}

const QStringList EXT_VIDEOS = {"*.mp4", "*.mov", "*.mkv", "*.webm", "*.avi", "*.m4v", "*.mxf", "*.mts", "*.m2ts", "*.ts",
                                "*.mpg", "*.mpeg", "*.vob", "*.wmv", "*.flv", "*.3gp", "*.ogv", "*.gif", "*.apng"};
const QStringList EXT_SONS = {"*.wav", "*.mp3", "*.m4a", "*.aac", "*.flac", "*.ogg", "*.opus", "*.wma", "*.aif",
                              "*.aiff", "*.ac3", "*.eac3", "*.mka", "*.caf", "*.w64"};

} // namespace

Fenetre::Fenetre()
{
    m_doc = new Document(this);
    setWindowIcon(QIcon(QStringLiteral(":/pixane-motion.svg")));
    setDockNestingEnabled(true);
    // occupation du PC au milieu de la barre du bas (masquable dans Affichage)
    m_occupation = new Occupation(this);
    statusBar()->addWidget(m_occupation, 1);
    m_occupation->montrer(occupation::affichee());

    // centre : visionneuse et sa barre de lecture
    auto *centre = new QWidget;
    auto *v = new QVBoxLayout(centre);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    m_vue = new Visionneuse(m_doc);
    v->addWidget(m_vue, 1);
    auto *barre = new QWidget;
    barre->setObjectName("barre_lecture");
    auto *h = new QHBoxLayout(barre);
    h->setContentsMargins(8, 4, 8, 4);
    auto bouton = [&](const QString &icone, const QString &aide, auto f) {
        auto *b = new QToolButton;
        b->setIcon(icones::icone(icone));
        b->setToolTip(aide);
        b->setAutoRaise(true);
        connect(b, &QToolButton::clicked, this, f);
        h->addWidget(b);
        return b;
    };
    bouton("debut", tr("Début (Origine)"), [this] { m_doc->allerA(0); });
    bouton("image_prec", tr("Image précédente (Page précédente)"), [this] { m_doc->imageSuivante(-1); });
    m_lecture = bouton("lecture", tr("Lire / Pause (Espace)"), [this] { lireOuPause(); });
    bouton("image_suiv", tr("Image suivante (Page suivante)"), [this] { m_doc->imageSuivante(1); });
    bouton("fin", tr("Fin (Fin)"), [this] { if (auto *c = m_doc->comp()) m_doc->allerA(c->duree); });
    m_temps = new QLabel;
    m_temps->setObjectName("code_temps");
    h->addSpacing(8);
    h->addWidget(m_temps);
    h->addStretch();
    // vues de travail : seulement quand la composition a de la 3D
    m_choixVue3d = new QComboBox;
    m_choixVue3d->setObjectName(QStringLiteral("vue3d"));
    m_choixVue3d->setToolTip(tr("Regarder la scène 3D d'un autre côté pour travailler ; l'exportation montre toujours la vue Caméra"));
    for (const auto &[v, n] : Visionneuse::vues3D())
        m_choixVue3d->addItem(tr("Vue : %1").arg(QCoreApplication::translate("motion", n)), int(v));
    connect(m_choixVue3d, &QComboBox::activated, this, [this](int i) { m_vue->setVue3D(Visionneuse::Vue3D(m_choixVue3d->itemData(i).toInt())); });
    connect(m_vue, &Visionneuse::vue3DChange, this, &Fenetre::suivreVue3D);
    connect(m_doc, &Document::change, this, &Fenetre::suivreVue3D);
    connect(m_doc, &Document::compositionChange, this, &Fenetre::suivreVue3D);
    h->addWidget(m_choixVue3d);
    suivreVue3D();
    h->addWidget(new QLabel(tr("Aperçu")));
    m_qualite = new QComboBox;
    m_qualite->addItem(tr("Pleine qualité"), 1.0);
    m_qualite->addItem(tr("Moitié"), 0.5);
    m_qualite->addItem(tr("Quart"), 0.25);
    m_qualite->setCurrentIndex(std::max(0, m_qualite->findData(QSettings().value("apercu/qualite", 0.5).toDouble())));
    m_vue->setQualite(m_qualite->currentData().toDouble());
    connect(m_qualite, &QComboBox::currentIndexChanged, this, [this] {
        m_vue->setQualite(m_qualite->currentData().toDouble());
        QSettings().setValue("apercu/qualite", m_qualite->currentData().toDouble());
    });
    h->addWidget(m_qualite);
    m_apercuPret = bouton("apercu_pret", tr("Calculer l'aperçu d'avance : la zone de travail se lit ensuite sans saccade (Maj+Espace)"),
                          [this] { basculerApercuPret(); });
    bouton("ajuster", tr("Toute la composition dans la fenêtre"), [this] { m_vue->ajuster(); });
    v->addWidget(barre);
    setCentralWidget(centre);

    m_son = new LectureSon(this);
    m_minuterie = new QTimer(this);
    m_minuterie->setTimerType(Qt::PreciseTimer);
    connect(m_minuterie, &QTimer::timeout, this, [this] {
        const Composition *c = m_doc->comp();
        if (!c)
            return;
        double t = m_tempsDepart + m_horloge.elapsed() / 1000.0;
        if (t >= c->finZone()) {             // en boucle (dans la zone de travail)
            m_tempsDepart = c->debutZone();
            m_horloge.restart();
            t = m_tempsDepart;
            m_son->demarrer(m_doc->projet, m_doc->projet.active, t);
        }
        m_doc->allerA(t);
    });

    creerPanneaux();
    m_assistant = new PiloteAssistant(this);     // décoché par défaut (Préférences > Intelligence artificielle)
    creerMenus();
    creerBarre();
    connect(m_doc, &Document::change, this, [this] { majTitre(); majProjet(); majTemps(); });
    connect(m_doc, &Document::compositionChange, this, [this] { majProjet(); majTemps(); });
    connect(m_doc, &Document::tempsChange, this, &Fenetre::majTemps);
    connect(&m_doc->historique, &QUndoStack::cleanChanged, this, &Fenetre::majTitre);
    majTitre();
    majProjet();
    majTemps();
    resize(1500, 920);
    if (const QByteArray g = QSettings().value("fenetre/geometrie").toByteArray(); !g.isEmpty())
        restoreGeometry(g);
    if (const QByteArray s = QSettings().value("fenetre/panneaux").toByteArray(); !s.isEmpty())
        restoreState(s);
    m_options->seuleSurSaLigne();
    surveillerPanneaux();
    suivreApercuPret();
}

Fenetre::~Fenetre()
{
    // le fil de lecture d'avance se sert du projet : arrêté avant que la fenêtre ne détruise quoi que ce soit
    m_minuterie->stop();
    m_vue->lecture(false);
    // aperçu calculé d'avance : arrêté ici, sans prévenir une ligne de temps déjà détruite
    m_vue->pret().disconnect(this);
    m_vue->pret().arreter();
}

void Fenetre::creerPanneaux()
{
    auto dock = [this](const QString &titre, const QString &nom, QWidget *w, Qt::DockWidgetArea zone) {
        auto *d = new QDockWidget(titre, this);
        d->setObjectName(nom);
        d->setWidget(w);
        d->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable |
                       QDockWidget::DockWidgetClosable);
        addDockWidget(zone, d);
        return d;
    };
    m_projet = new PanneauProjet(m_doc);
    ArbreProjet *arbre = m_projet->arbre();
    connect(arbre, &ArbreProjet::compositionDemandee, this, [this](const QString &id) {
        m_doc->projet.active = id;
        m_doc->choisir({});
        emit m_doc->compositionChange();
        emit m_doc->change();
    });
    connect(arbre, &ArbreProjet::mediaDemande, this, [this](const QString &f) { importerFichiers({f}); });
    connect(arbre, &ArbreProjet::compositionPosee, this, [this](const QString &id) { imbriquer(id); });
    connect(arbre, &ArbreProjet::remplacementDemande, this, [this](const QString &f) { remplacerMedia(f); });
    connect(arbre, &ArbreProjet::nouvelleComposition, this, [this] { reglagesComposition(true); });
    connect(arbre, &ArbreProjet::extraitDemande, this, &Fenetre::choisirExtrait);
    connect(arbre, &ArbreProjet::compositionDepuis, this, &Fenetre::compositionDepuis);
    connect(arbre, &ArbreProjet::importation, this, [this] { importer(); });
    connect(arbre, &ArbreProjet::fichiersRecus, this, [this](const QStringList &l, const QString &dossier) {
        for (const QString &f : l)
            f.endsWith(QLatin1String(".pixmot"), Qt::CaseInsensitive) ? ouvrirDemande({f}) : importerFichiers({f}, false, dossier);
    });
    setAcceptDrops(true);
    dock(tr("PROJET"), "projet", m_projet, Qt::LeftDockWidgetArea);
    m_props = new PanneauProprietes(m_doc);
    connect(m_props, &PanneauProprietes::detourageDemande, this, [this](const QString &id) { detourer(id); });
    connect(m_props, &PanneauProprietes::alignementDemande, this, &Fenetre::aligner);
    connect(m_props, &PanneauProprietes::repartitionDemandee, this, &Fenetre::repartir);
    connect(m_props, &PanneauProprietes::reinitialisationDemandee, this, &Fenetre::reinitialiser);
    connect(m_props, &PanneauProprietes::effacementDemande, this, [this](const QString &id) { detourer(id, true); });
    m_props->setMinimumWidth(fontMetrics().horizontalAdvance(QLatin1Char('M')) * 30);
    m_dockProps = dock(tr("PROPRIÉTÉS"), "proprietes", m_props, Qt::RightDockWidgetArea);
    m_ligne = new LigneTemps(m_doc);
    connect(m_ligne, &LigneTemps::affichageTempsChange, this, &Fenetre::majTemps);
    m_ligne->setMinimumHeight(fontMetrics().height() * 12);
    QDockWidget *dLigne = dock(tr("LIGNE DE TEMPS"), "ligne_temps", m_ligne, Qt::BottomDockWidgetArea);
    // courbes : un onglet à côté de la ligne de temps ; suit la valeur choisie dans la ligne de temps
    auto *courbes = new EditeurCourbes(m_doc);
    QDockWidget *dCourbes = dock(tr("COURBES"), "courbes", courbes, Qt::BottomDockWidgetArea);
    tabifyDockWidget(dLigne, dCourbes);
    dLigne->raise();
    connect(m_ligne, &LigneTemps::proprieteChoisie, courbes, &EditeurCourbes::montrer);
    connect(m_ligne, &LigneTemps::menuCalqueDemande, this, &Fenetre::menuCalque);
    m_file = new FileExport;
    m_vue->occupe = [this] { return m_file->occupe(); };
    m_dockFile = dock(tr("FILE D'EXPORTATION"), "file_export", m_file, Qt::RightDockWidgetArea);
    tabifyDockWidget(m_dockProps, m_dockFile);     // en onglet : toute la hauteur pour les lignes et leurs barres
    m_dockFile->hide();
    m_dockProps->raise();
    connect(m_file, &FileExport::finie, this, [this](const QString &fichier, bool ok) {
        statusBar()->showMessage(ok ? tr("Exportation finie : %1").arg(QDir::toNativeSeparators(fichier))
                                    : tr("Exportation non terminée : %1").arg(QFileInfo(fichier).fileName()), 8000);
    });
    connect(m_file, &FileExport::fileFinie, this, [this](int, int) { QApplication::alert(this); });   // clignote dans la barre des tâches
    connect(m_file, &FileExport::modifierDemande, this, &Fenetre::modifierExport);
    connect(m_file, &FileExport::eteindreDemande, this, &Fenetre::eteindreOrdinateur, Qt::QueuedConnection);
}

void Fenetre::modifierExport(int id)
{
    const FileExport::Tache *t = m_file->tache(id);
    if (!t)
        return;
    const motion::Projet p = m_file->projetDe(id);  // tel qu'il était au moment de l'ajout
    const motion::Composition *c = p.composition(t->reglages.composition.isEmpty() ? p.active : t->reglages.composition);
    if (!c)
        return;
    DialogueExport d(p, *c, m_doc->chemin, this);
    d.setFichiersEnFile(m_file->fichiersEnFile(id));
    d.charger(t->reglages);
    if (d.exec() == QDialog::Accepted)
        m_file->modifier(id, d.reglages());
}

void Fenetre::eteindreOrdinateur()
{
    const bool essai = qEnvironmentVariableIsSet("PIXANE_ESSAI_EXTINCTION");   // essais : plus court, rien n'est éteint
    int reste = essai ? 3 : 60;
    QMessageBox b(QMessageBox::Information, QStringLiteral("Pixane Motion"), QString(), QMessageBox::NoButton, this);
    auto *annuler = b.addButton(tr("Ne pas éteindre"), QMessageBox::RejectRole);
    b.addButton(tr("Éteindre maintenant"), QMessageBox::AcceptRole);
    auto texte = [&] { b.setText(tr("Toutes les exportations sont finies.\nL'ordinateur s'éteint dans %1 s.").arg(reste)); };
    texte();
    QTimer horloge;
    connect(&horloge, &QTimer::timeout, &b, [&] {
        if (--reste <= 0)
            b.done(QMessageBox::Accepted);
        else
            texte();
    });
    horloge.start(1000);
    if (isMinimized())
        showNormal();
    raise();
    activateWindow();
    b.exec();
    if (b.clickedButton() == annuler)
        return;
    m_extinction = true;                            // pas de question : le projet non enregistré reste dans la sauvegarde automatique
    if (!close()) {
        m_extinction = false;
        return;
    }
    if (!essai)
        QProcess::startDetached(QStringLiteral("shutdown.exe"), {QStringLiteral("/s"), QStringLiteral("/t"), QStringLiteral("0")});
}

void Fenetre::exporter()
{
    const motion::Composition *c = m_doc->comp();
    if (!c)
        return;
    DialogueExport d(m_doc->projet, *c, m_doc->chemin, this);
    d.setFichiersEnFile(m_file->fichiersEnFile());
    if (d.exec() != QDialog::Accepted)
        return;
    m_file->ajouter(m_doc->projet, d.reglages());
    montrerFile();
}

void Fenetre::montrerFile()
{
    // disposition retenue avant la nouvelle file : une seule fois, mise en onglet à côté des propriétés
    QSettings r;
    if (!r.value("export/file_en_onglet").toBool()) {
        r.setValue("export/file_en_onglet", true);
        if (!m_dockFile->isFloating() && !tabifiedDockWidgets(m_dockFile).contains(m_dockProps))
            tabifyDockWidget(m_dockProps, m_dockFile);
    }
    m_dockFile->show();
    m_dockFile->raise();
}

void Fenetre::importerPsd(const QString &fichier)
{
    const motion::Composition *c = m_doc->comp();
    if (!c)
        return;
    QSize taille;
    QVector<motion::CalquePsd> cps;
    QString err;
    if (!motion::lirePsd(fichier, &taille, &cps, &err)) {
        QMessageBox::warning(this, tr("Importer un PSD en calques"), tr("Impossible de lire les calques : %1").arg(err));
        return;
    }
    // images des calques : dans le dossier de travail
    const QString base = QFileInfo(fichier).completeBaseName();
    const QString dossier = dossiers::travail(QStringLiteral("psd/%1_%2").arg(base).arg(QDateTime::currentMSecsSinceEpoch()));
    QDir().mkpath(dossier);
    Composition nouvelle;
    nouvelle.id = motion::nouvelId("comp");
    nouvelle.nom = base;
    nouvelle.largeur = taille.width();
    nouvelle.hauteur = taille.height();
    nouvelle.ips = c->ips;
    nouvelle.duree = c->duree;
    nouvelle.fond = Qt::transparent;
    static const QHash<QByteArray, motion::Fusion> fusions = {
        {"mul ", motion::Fusion::Produit}, {"scrn", motion::Fusion::Ecran}, {"over", motion::Fusion::Incrustation},
        {"lddg", motion::Fusion::Addition}, {"diff", motion::Fusion::Difference}, {"lite", motion::Fusion::Eclaircir},
        {"dark", motion::Fusion::Assombrir}, {"sLit", motion::Fusion::Lumiere}};
    QStringList nonGardees;
    for (int i = 0; i < cps.size(); ++i) {
        const motion::CalquePsd &cp = cps[i];
        const QString png = QDir(dossier).filePath(QStringLiteral("%1.png").arg(i + 1, 3, 10, QLatin1Char('0')));
        if (!cp.image.save(png))
            continue;
        Calque k = motion::nouveauCalque(Genre::Image, nouvelle);
        k.fichier = png;
        k.nom = cp.nom;
        k.largeur = cp.image.width();
        k.hauteur = cp.image.height();
        k.ancrage.valeur = {k.largeur / 2.0, k.hauteur / 2.0};
        k.position.valeur = {cp.position.x() + k.largeur / 2.0, cp.position.y() + k.hauteur / 2.0};
        k.opacite.valeur = {std::round(cp.opacite * 10) / 10};
        k.visible = cp.visible;
        if (cp.fusion != "norm" && cp.fusion != "pass") {
            if (fusions.contains(cp.fusion))
                k.fusion = fusions.value(cp.fusion);
            else if (!nonGardees.contains(QString::fromLatin1(cp.fusion)))
                nonGardees << QString::fromLatin1(cp.fusion);
        }
        nouvelle.calques.prepend(k);             // le premier de la liste est en haut
    }
    Calque lien = motion::nouveauCalque(Genre::Composition, *c);
    lien.fichier = nouvelle.id;
    lien.nom = nouvelle.nom;
    lien.largeur = nouvelle.largeur;
    lien.hauteur = nouvelle.hauteur;
    lien.ancrage.valeur = {nouvelle.largeur / 2.0, nouvelle.hauteur / 2.0};
    const double f = std::min(1.0, std::min(double(c->largeur) / nouvelle.largeur, double(c->hauteur) / nouvelle.hauteur));
    lien.echelle.valeur = {f * 100, f * 100};
    m_doc->modifier(tr("Importer un PSD en calques"), [&](Projet &p) {
        p.compositions.append(nouvelle);
        if (Composition *cc = p.composition(p.active))
            cc->calques.prepend(lien);
    });
    m_doc->choisir(lien.id);
    QString message = tr("%n calque(s) importé(s) dans la composition « %1 » (double-clic dans PROJET pour l'ouvrir).", nullptr,
                         int(nouvelle.calques.size())).arg(base);
    if (!nonGardees.isEmpty())
        message += QLatin1Char(' ') + tr("Modes de fusion remplacés par Normal : %1.").arg(nonGardees.join(QStringLiteral(", ")));
    statusBar()->showMessage(message, 12000);
}

// Composition(s) importée(s) (SVG, Lottie) : ajoutées au projet, posées en calque dans la composition active
void Fenetre::poserCompositions(const QVector<Composition> &comps, const QStringList &medias, const QString &action,
                                const QStringList &avertissements)
{
    const Composition *c = m_doc->comp();
    if (!c || comps.isEmpty())
        return;
    const Composition &tete = comps.first();
    Calque lien = motion::nouveauCalque(Genre::Composition, *c);
    lien.fichier = tete.id;
    lien.nom = tete.nom;
    lien.largeur = tete.largeur;
    lien.hauteur = tete.hauteur;
    lien.sortie = std::min(c->duree, tete.duree);
    lien.ancrage.valeur = {tete.largeur / 2.0, tete.hauteur / 2.0};
    const double f = std::min(1.0, std::min(double(c->largeur) / tete.largeur, double(c->hauteur) / tete.hauteur));
    lien.echelle.valeur = {f * 100, f * 100};
    m_doc->modifier(action, [&](Projet &p) {
        for (const Composition &x : comps)
            p.compositions.append(x);
        for (const QString &m : medias)
            if (!p.media(m)) {
                const QSize s = QImageReader(m).size();
                p.medias.append({nouvelId("m"), m, QFileInfo(m).fileName(), s.width(), s.height(), 0, 0, false});
            }
        if (Composition *cc = p.composition(p.active))
            cc->calques.prepend(lien);
    });
    m_doc->choisir(lien.id);
    int n = 0;
    for (const Composition &x : comps)
        n += int(x.calques.size());
    QString message = tr("%n calque(s) importé(s) dans la composition « %1 » (double-clic dans PROJET pour l'ouvrir).", nullptr, n)
                          .arg(tete.nom);
    if (!avertissements.isEmpty()) {
        QMessageBox::information(this, action, message + QStringLiteral("\n\n") + tr("À savoir :") + QStringLiteral("\n• ") +
                                                    avertissements.join(QStringLiteral("\n• ")));
    } else {
        statusBar()->showMessage(message, 12000);
    }
}

bool Fenetre::importerSvg(const QString &fichier)
{
    const Composition *c = m_doc->comp();
    if (!c)
        return false;
    const motion::ImportSvg r = motion::importerSvg(fichier, c->ips, c->duree);
    if (!r.ok()) {
        QMessageBox::warning(this, tr("Importer un dessin SVG"), tr("Impossible d'importer « %1 » : %2").arg(QFileInfo(fichier).fileName(), r.erreur));
        return false;
    }
    poserCompositions({r.composition}, {}, tr("Importer un dessin SVG"), r.avertissements);
    return true;
}

void Fenetre::importerLottie(const QString &fichier)
{
    const motion::ImportLottie r = motion::importerLottie(fichier, dossiers::travail(QStringLiteral("lottie")));
    if (!r.ok()) {
        QMessageBox::warning(this, tr("Importer une animation Lottie"), tr("Impossible d'importer « %1 » : %2").arg(QFileInfo(fichier).fileName(), r.erreur));
        return;
    }
    poserCompositions(r.compositions, r.images, tr("Importer une animation Lottie"), r.avertissements);
}

namespace {
QString dossierScripts()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)).filePath(QStringLiteral("Pixane Motion/Scripts"));
}
// nom d'un script : sa première ligne « // Nom français | English name » (sinon le nom du fichier)
QString nomScript(const QString &fichier)
{
    QFile f(fichier);
    QString l;
    if (f.open(QIODevice::ReadOnly))
        l = QString::fromUtf8(f.readLine()).trimmed();
    if (!l.startsWith(QLatin1String("//")))
        return QFileInfo(fichier).completeBaseName();
    l = l.mid(2).trimmed();
    const QStringList p = l.split(QStringLiteral(" | "));
    return (langue::actuelle().startsWith(QLatin1String("en")) && p.size() > 1 ? p[1] : p[0]).trimmed();
}
} // namespace

void Fenetre::lancerScript(const QString &fichier)
{
    QFile f(fichier);
    if (!f.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, tr("Scripts"), tr("Impossible de lire « %1 ».").arg(fichier));
        return;
    }
    const QString code = QString::fromUtf8(f.readAll());
    const QString nom = nomScript(fichier);
    JB_INFO("script : %s", jb::pseudonyme("script", fichier.toLower().toStdString()).c_str());
    motion::Projet copie = m_doc->projet;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const motion::ResultatScript r = motion::lancerScript(copie, code, m_doc->temps(), m_doc->choisis());
    QApplication::restoreOverrideCursor();
    if (!r.ok) {
        QString t = tr("Le script « %1 » s'est arrêté : %2").arg(nom, r.erreur);
        if (!r.messages.isEmpty())
            t += QStringLiteral("\n\n") + r.messages.join(QLatin1Char('\n'));
        QMessageBox::warning(this, tr("Scripts"), t + QStringLiteral("\n\n") + tr("Le projet n'a pas été changé."));
        return;
    }
    m_doc->modifier(tr("Script : %1").arg(nom), [&](motion::Projet &p) { p = copie; });
    if (!r.choisis.isEmpty())
        m_doc->choisir(r.choisis.first());
    statusBar()->showMessage(r.messages.isEmpty() ? tr("Script « %1 » fini (Ctrl+Z pour revenir).").arg(nom)
                                                  : r.messages.join(QStringLiteral(" · ")), 10000);
}

void Fenetre::animerAuto()
{
    const Composition *c = m_doc->comp();
    if (!c)
        return;
    motion::ReglageAuto r;
    r.debut = m_doc->temps() < c->duree - 1 ? m_doc->temps() : 0;
    const QStringList ids = m_doc->choisis().size() > 1 ? m_doc->choisis() : QStringList{};
    int n = 0;
    m_doc->modifier(tr("Animer automatiquement"), [&](Projet &p) {
        if (Composition *cc = p.composition(p.active))
            n = motion::animerAutomatiquement(p, *cc, ids, r, m_doc->rendu);
    });
    statusBar()->showMessage(n ? tr("%n élément(s) animé(s) à partir de la tête de lecture. Ctrl+Z pour revenir.", nullptr, n)
                               : tr("Rien à animer : les éléments sont déjà animés (ou cachés)."), 8000);
}

void Fenetre::exporterLottie()
{
    const motion::Composition *c = m_doc->comp();
    if (!c)
        return;
    QSettings reg;
    QString dossier = reg.value("export/dossier").toString();
    if (dossier.isEmpty())
        dossier = m_doc->chemin.isEmpty() ? QDir::homePath() : QFileInfo(m_doc->chemin).absolutePath();
    const QString f = QFileDialog::getSaveFileName(this, tr("Exporter en Lottie"), QDir(dossier).filePath(c->nom + QStringLiteral(".json")),
                                                   tr("Lottie (*.json)"));
    if (f.isEmpty())
        return;
    QStringList av;
    const QJsonObject o = motion::versLottie(m_doc->projet, *c, &av);
    QFile fi(f);
    if (!fi.open(QIODevice::WriteOnly) || fi.write(QJsonDocument(o).toJson(QJsonDocument::Compact)) < 0) {
        QMessageBox::warning(this, tr("Exporter en Lottie"), tr("Impossible d'écrire le fichier : %1").arg(fi.errorString()));
        return;
    }
    fi.close();
    const QString taille = QLocale().formattedDataSize(QFileInfo(f).size());
    if (av.isEmpty())
        statusBar()->showMessage(tr("Lottie enregistré (%1) : %2").arg(taille, QDir::toNativeSeparators(f)), 8000);
    else
        QMessageBox::information(this, tr("Exporter en Lottie"),
                                 tr("Lottie enregistré (%1). Ce que Lottie ne sait pas faire :").arg(taille) +
                                     QStringLiteral("\n\n• ") + av.join(QStringLiteral("\n• ")));
}

void Fenetre::exporterPage()
{
    const motion::Composition *c = m_doc->comp();
    if (!c)
        return;
    QSettings reg;
    QDialog d(this);
    d.setWindowTitle(tr("Page web interactive"));
    auto *f = new QFormLayout(&d);
    auto *quand = new QComboBox;
    quand->addItems({tr("Au chargement de la page"), tr("Quand elle apparaît à l'écran"), tr("Au survol de la souris (retour en la quittant)"),
                     tr("Au clic (aller-retour, ou d'étape en étape)"), tr("Suit le défilement de la page"),
                     tr("Suit la souris (de gauche à droite)")});
    quand->setCurrentIndex(reg.value("page/declencheur", 0).toInt());
    auto *boucle = new QCheckBox(tr("En boucle"));
    boucle->setChecked(reg.value("page/boucle", false).toBool());
    auto *uneFois = new QCheckBox(tr("Une seule fois (ne rejoue pas en revenant)"));
    uneFois->setChecked(reg.value("page/une_fois", true).toBool());
    auto *etapes = new QLineEdit;
    etapes->setPlaceholderText(tr("ex. : 1 ; 2,5 (vide : aller-retour)"));
    auto *transparent = new QCheckBox(tr("Fond transparent (sans le fond de la composition)"));
    transparent->setChecked(reg.value("page/transparent", true).toBool());
    auto *aide = new QLabel(tr("Un seul fichier .html, à ouvrir dans un navigateur ou à mettre sur un site : l'animation "
                               "(Lottie) et son lecteur sont dedans."));
    aide->setWordWrap(true);
    f->addRow(tr("Se joue :"), quand);
    f->addRow(QString(), boucle);
    f->addRow(QString(), uneFois);
    f->addRow(tr("Arrêts à chaque clic (secondes) :"), etapes);
    f->addRow(QString(), transparent);
    f->addRow(aide);
    auto maj = [=] {
        const int i = quand->currentIndex();
        boucle->setEnabled(i <= 1);
        uneFois->setEnabled(i == 1);
        etapes->setEnabled(i == 3);
    };
    connect(quand, &QComboBox::currentIndexChanged, &d, maj);
    maj();
    auto *b = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    f->addRow(b);
    connect(b, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(b, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    if (d.exec() != QDialog::Accepted)
        return;
    reg.setValue("page/declencheur", quand->currentIndex());
    reg.setValue("page/boucle", boucle->isChecked());
    reg.setValue("page/une_fois", uneFois->isChecked());
    reg.setValue("page/transparent", transparent->isChecked());

    motion::ReglagePage rp;
    rp.declencheur = motion::Declencheur(quand->currentIndex());
    rp.boucle = boucle->isChecked();
    rp.uneFois = uneFois->isChecked();
    rp.titre = c->nom;
    for (QString x : etapes->text().split(QRegularExpression(QStringLiteral("[;\\s]+")), Qt::SkipEmptyParts)) {
        bool ok = false;
        const double t = x.replace(QLatin1Char(','), QLatin1Char('.')).toDouble(&ok);
        if (ok && std::isfinite(t))
            rp.etapes << t;
    }

    QString dossier = reg.value("export/dossier").toString();
    if (dossier.isEmpty())
        dossier = m_doc->chemin.isEmpty() ? QDir::homePath() : QFileInfo(m_doc->chemin).absolutePath();
    const QString fichier = QFileDialog::getSaveFileName(this, tr("Page web interactive"), QDir(dossier).filePath(c->nom + QStringLiteral(".html")),
                                                         tr("Page web (*.html)"));
    if (fichier.isEmpty())
        return;
    QStringList av;
    const QJsonObject o = motion::versLottie(m_doc->projet, *c, &av, !transparent->isChecked());
    QFile js(QStringLiteral(":/web/lottie.min.js"));
    js.open(QIODevice::ReadOnly);
    const QString page = motion::pageInteractive(o, rp, QString::fromUtf8(js.readAll()));
    QFile fi(fichier);
    if (!fi.open(QIODevice::WriteOnly) || fi.write(page.toUtf8()) < 0) {
        QMessageBox::warning(this, tr("Page web interactive"), tr("Impossible d'écrire le fichier : %1").arg(fi.errorString()));
        return;
    }
    fi.close();
    QMessageBox m(this);
    m.setWindowTitle(tr("Page web interactive"));
    m.setIcon(QMessageBox::Information);
    QString t = tr("Page enregistrée (%1) : %2").arg(QLocale().formattedDataSize(QFileInfo(fichier).size()), QDir::toNativeSeparators(fichier));
    if (!av.isEmpty())
        t += QStringLiteral("\n\n") + tr("Ce que Lottie ne sait pas faire :") + QStringLiteral("\n• ") + av.join(QStringLiteral("\n• "));
    m.setText(t);
    QPushButton *ouvrir = m.addButton(tr("Ouvrir dans le navigateur"), QMessageBox::AcceptRole);
    m.addButton(QMessageBox::Close);
    m.exec();
    if (m.clickedButton() == ouvrir)
        QDesktopServices::openUrl(QUrl::fromLocalFile(fichier));
}

void Fenetre::exporterImage()
{
    const motion::Composition *c = m_doc->comp();
    if (!c)
        return;
    QSettings reg;
    QString dossier = reg.value("export/dossier").toString();
    if (dossier.isEmpty())
        dossier = m_doc->chemin.isEmpty() ? QDir::homePath() : QFileInfo(m_doc->chemin).absolutePath();
    const int n = int(std::lround(m_doc->temps() * c->ips));
    const QString propose = QDir(dossier).filePath(QStringLiteral("%1_%2.png").arg(c->nom).arg(n, 5, 10, QLatin1Char('0')));
    QString filtre;
    const QString f = QFileDialog::getSaveFileName(this, tr("Exporter l'image affichée"), propose,
                                                   tr("PNG (*.png);;JPEG (*.jpg);;TIFF (*.tif);;WebP (*.webp);;BMP (*.bmp)"), &filtre);
    if (f.isEmpty())
        return;
    QImage img = m_doc->rendu.image(m_doc->projet, *c, m_doc->temps(), 1.0);
    const QString ext = QFileInfo(f).suffix().toLower();
    if (ext == "jpg" || ext == "jpeg" || ext == "bmp") {        // sans transparence : posé sur du noir
        QImage plein(img.size(), QImage::Format_RGB32);
        plein.fill(Qt::black);
        QPainter pt(&plein);
        pt.drawImage(0, 0, img);
        pt.end();
        img = plein;
    }
    QImageWriter w(f);
    w.setQuality(95);
    if (!w.write(img.convertToFormat(img.hasAlphaChannel() ? QImage::Format_ARGB32 : QImage::Format_RGB32)))
        QMessageBox::warning(this, tr("Exporter l'image affichée"), tr("Impossible d'écrire l'image : %1").arg(w.errorString()));
    else
        statusBar()->showMessage(tr("Image enregistrée : %1").arg(QDir::toNativeSeparators(f)), 6000);
}

// Modèle de titre partagé : le projet (composition active) et une vignette, dans le dossier commun de la Suite ; Pixane
// Video les montre dans « Montage > Titres de Pixane Motion ». Les valeurs publiées deviennent ses réglages.
void Fenetre::enregistrerModeleTitre()
{
    const motion::Composition *c = m_doc->comp();
    if (!c)
        return;
    bool ok = false;
    QString nom = QInputDialog::getText(this, tr("Modèle de titre pour Pixane Video"),
                                        tr("Nom du modèle (montré dans Pixane Video, Montage > Titres de Pixane Motion) :"),
                                        QLineEdit::Normal, c->nom, &ok).trimmed();
    if (!ok || nom.isEmpty())
        return;
    static const QRegularExpression interdits(QStringLiteral("[\\\\/:*?\"<>|]"));
    nom.replace(interdits, QStringLiteral("-"));
    const QDir dossier(dossiers::modelesTitres());
    QDir().mkpath(dossier.path());
    const QString f = dossier.filePath(nom + QStringLiteral(".pixmot"));
    if (QFileInfo::exists(f) &&
        QMessageBox::question(this, tr("Modèle de titre pour Pixane Video"), tr("Le modèle « %1 » existe déjà. Le remplacer ?").arg(nom)) !=
            QMessageBox::Yes)
        return;
    motion::Projet p = m_doc->projet;
    p.active = c->id;
    // vignette : l'image du milieu de la composition (ou de sa zone de travail), sur un damier
    const double t = c->aZone() ? (c->debutZone() + c->finZone()) / 2 : c->duree / 2;
    const QImage img = m_doc->rendu.image(m_doc->projet, *c, t, std::min(1.0, 480.0 / std::max(1, c->largeur)));
    QImage v(img.size(), QImage::Format_RGB32);
    {
        QPainter pt(&v);
        const int k = 12;
        for (int y = 0; y < v.height(); y += k)
            for (int x = 0; x < v.width(); x += k)
                pt.fillRect(x, y, k, k, ((x / k + y / k) % 2) ? QColor(70, 70, 78) : QColor(50, 50, 58));
        pt.drawImage(0, 0, img);
    }
    v.save(dossier.filePath(nom + QStringLiteral(".png")));
    // un seul fichier à donner : les images, vidéos et sons du projet et la vignette sont dedans
    QStringList restes;
    QJsonObject o = motion::integrerFichiers(p.versJson(), &restes);
    {
        QBuffer b;
        b.open(QIODevice::WriteOnly);
        v.save(&b, "PNG");
        o["vignette"] = QString::fromLatin1(b.data().toBase64());
    }
    QSaveFile sf(f);
    if (!sf.open(QIODevice::WriteOnly) || sf.write(QJsonDocument(o).toJson(QJsonDocument::Indented)) < 0 || !sf.commit()) {
        QMessageBox::warning(this, tr("Modèle de titre pour Pixane Video"), tr("Impossible d'écrire « %1 ».").arg(QDir::toNativeSeparators(f)));
        return;
    }
    if (!restes.isEmpty())
        QMessageBox::information(this, tr("Modèle de titre pour Pixane Video"),
                                 tr("Le modèle est enregistré, mais ces fichiers sont absents ou trop gros pour être rangés dedans "
                                    "(100 Mo en tout) : le modèle ne marchera que sur cet ordinateur.")
                                     + QStringLiteral("\n\n• ") + restes.mid(0, 8).join(QStringLiteral("\n• ")));
    int publiees = 0;
    for (const motion::Composition &x : p.compositions)
        if (x.id == c->id)
            publiees = int(x.publiees.size());
    statusBar()->showMessage(publiees ? tr("Modèle « %1 » enregistré (%n valeur(s) réglable(s) dans Pixane Video).", nullptr, publiees).arg(nom)
                                      : tr("Modèle « %1 » enregistré. Astuce : publiez le texte ou les couleurs pour les régler dans Pixane Video.").arg(nom),
                             10000);
}

void Fenetre::creerBarre()
{
    m_barre = new QToolBar(tr("Barre d'outils"), this);
    m_barre->setObjectName("barre_principale");
    m_barre->setMovable(false);
    m_barre->setToolButtonStyle(Qt::ToolButtonIconOnly); // icônes seules, le nom dans la bulle
    DialogueBarre::nommer(menuBar(), langue::francais);
    icones::poserSurCommandes(this); // une icône par commande (src/icones_commandes.inc)
    const QString sep = DialogueBarre::SEPARATEUR;
    m_barreDefaut = QStringList{QStringLiteral("Fichier/Ouvrir…"),     QStringLiteral("Fichier/Enregistrer"), sep,
                                QStringLiteral("Édition/Annuler"),     QStringLiteral("Édition/Rétablir"),    sep,
                                QStringLiteral("Fichier/Importer…"),   QStringLiteral("Fichier/Exporter…"),   sep,
                                QStringLiteral("Affichage/Outils de la souris/Choisir et déplacer"),
                                QStringLiteral("Affichage/Outils de la souris/Main : déplacer la vue"),
                                QStringLiteral("Affichage/Outils de la souris/Zoom : agrandir une partie de l'image"),
                                QStringLiteral("Affichage/Outils de la souris/Rotation : tourner le calque choisi"),
                                QStringLiteral("Affichage/Outils de la souris/Point d'ancrage : le déplacer dans l'image"),
                                QStringLiteral("Affichage/Outils de la souris/Rectangle : masque, ou nouvelle forme"),
                                QStringLiteral("Affichage/Outils de la souris/Ellipse : masque, ou nouvelle forme"),
                                QStringLiteral("Animation/Plume : tracés libres et masques"), sep,
                                QStringLiteral("Calque/Nouveau/Texte"), QStringLiteral("Calque/Nouveau/Forme")};
    m_barre->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_barre, &QToolBar::customContextMenuRequested, this, [this](const QPoint &p) {
        QMenu menu(this);
        menu.addAction(tr("Personnaliser la barre d'outils…"), this, [this] { personnaliserBarre(); });
        menu.exec(m_barre->mapToGlobal(p));
    });
    addToolBar(Qt::TopToolBarArea, m_barre);
    remplirBarre();
    m_options = new BarreOptions(m_doc, m_vue, this);
    addToolBarBreak(Qt::TopToolBarArea);
    addToolBar(Qt::TopToolBarArea, m_options);
    connect(m_montrerOptions, &QAction::toggled, m_options, &QWidget::setVisible);
    connect(m_options->toggleViewAction(), &QAction::toggled, m_montrerOptions, &QAction::setChecked);
    connect(m_options, &BarreOptions::alignementDemande, this, &Fenetre::aligner);
    connect(m_options, &BarreOptions::reglagesCompositionDemandes, this, [this] { reglagesComposition(false); });
}

void Fenetre::remplirBarre()
{
    DialogueBarre::remplir(m_barre, menuBar(), QSettings().value("barre/commandes", m_barreDefaut).toStringList());
}

void Fenetre::personnaliserBarre()
{
    DialogueBarre::nommer(menuBar(), langue::francais);
    icones::poserSurCommandes(this);
    QSettings r;
    DialogueBarre d(menuBar(), r.value("barre/commandes", m_barreDefaut).toStringList(), m_barreDefaut, this);
    if (d.exec() != QDialog::Accepted)
        return;
    if (d.choisis() == m_barreDefaut)
        r.remove("barre/commandes");
    else
        r.setValue("barre/commandes", d.choisis());
    remplirBarre();
}

int Fenetre::essaiBarre(const QString &image)
{
    int erreurs = 0;
    auto verifier = [&](bool ok, const QString &quoi) {
        std::printf("%s  %s\n", ok ? "OK    " : "ERREUR", qUtf8Printable(quoi));
        erreurs += !ok;
    };
    if (qEnvironmentVariableIsSet("PIXANE_LISTE_IDS")) // toutes les commandes des menus, avec ou sans icône
        for (QAction *a : findChildren<QAction *>())
            if (!a->objectName().isEmpty() && !a->menu() && !a->property("pixane_copie").toBool())
                std::printf("ID %s\t%s\n", a->icon().isNull() ? "sans" : "avec", qUtf8Printable(a->objectName()));
    QStringList sansIcone; // chaque commande des menus a son icône (Christophe, 10/12/2026)
    for (QAction *a : findChildren<QAction *>())
        if (!a->objectName().isEmpty() && !a->objectName().startsWith(QLatin1String("_q_")) && !a->menu()
            && !a->property("pixane_copie").toBool() && a->icon().isNull())
            sansIcone << a->objectName();
    verifier(sansIcone.isEmpty(), QStringLiteral("commandes sans icône : %1 %2").arg(sansIcone.size())
                                      .arg(sansIcone.join(QStringLiteral(" ; "))));
    if (const QString planche = qEnvironmentVariable("PIXANE_PLANCHE"); !planche.isEmpty()) {
        // planche de toutes les icônes des commandes, pour les vérifier à l'œil
        QList<QAction *> l;
        for (QAction *a : findChildren<QAction *>())
            if (a->property("pixane_icone_cmd").toBool())
                l << a;
        const int col = 4, lw = 330, lh = 40;
        QImage img(col * lw, (int(l.size()) + col - 1) / col * lh, QImage::Format_RGB32);
        img.fill(palette().color(QPalette::Window));
        QPainter p(&img);
        p.setPen(palette().color(QPalette::WindowText));
        for (int i = 0; i < l.size(); ++i) {
            const int x = i % col * lw, y = i / col * lh;
            p.drawPixmap(x + 4, y + 4, l[i]->icon().pixmap(32, 32));
            p.drawText(QRect(x + 42, y, lw - 44, lh), Qt::AlignVCenter | Qt::TextWordWrap,
                       l[i]->objectName().section(QLatin1Char('/'), -1));
        }
        p.end();
        img.save(planche);
    }
    int trouves = 0, attendus = 0;
    for (const QString &id : std::as_const(m_barreDefaut))
        if (id != DialogueBarre::SEPARATEUR) {
            ++attendus;
            trouves += DialogueBarre::trouver(menuBar(), id) != nullptr;
            if (!DialogueBarre::trouver(menuBar(), id))
                std::printf("        introuvable : %s\n", qUtf8Printable(id));
        }
    verifier(trouves == attendus && attendus == 16,
             QStringLiteral("barre par défaut : %1 commandes sur %2 retrouvées").arg(trouves).arg(attendus));
    const QStringList l{QStringLiteral("Composition/Nouvelle composition…"), DialogueBarre::SEPARATEUR,
                        QStringLiteral("Fichier/Exporter…")};
    QSettings().setValue("barre/commandes", l);
    remplirBarre();
    verifier(m_barre->actions().size() == 3, QStringLiteral("barre personnalisée : %1 actions").arg(m_barre->actions().size()));
    if (!image.isEmpty()) {
        QSettings().remove("barre/commandes");
        remplirBarre();
        for (int i = 0; i < 20; ++i)
            QApplication::processEvents();
        grab().save(QString(image).replace(QStringLiteral(".png"), QStringLiteral("-fenetre.png")));
        DialogueBarre d(menuBar(), l, m_barreDefaut, this);
        d.show();
        QApplication::processEvents();
        d.grab().save(image);
    }
    QSettings().remove("barre/commandes");
    remplirBarre();
    verifier(m_barre->actions().size() >= 10, "retour à la barre par défaut");
    return erreurs;
}

void Fenetre::creerMenus()
{
    auto action = [this](QMenu *m, const QString &texte, const QKeySequence &touche, auto f) {
        QAction *a = m->addAction(texte, this, f);
        if (!touche.isEmpty())
            a->setShortcut(touche);
        return a;
    };
    QMenu *fichier = menuBar()->addMenu(tr("&Fichier"));
    action(fichier, tr("Nouveau projet"), QKeySequence::New, [this] {
        if (confirmerFermeture())
            m_doc->nouveauProjet();
    });
    action(fichier, tr("Ouvrir…"), QKeySequence::Open, [this] { ouvrir(); });
    m_recents = fichier->addMenu(tr("Projets récents"));
    connect(m_recents, &QMenu::aboutToShow, this, &Fenetre::majRecents);
    action(fichier, tr("Enregistrer"), QKeySequence::Save, [this] { enregistrer(); });
    action(fichier, tr("Enregistrer sous…"), QKeySequence(QStringLiteral("Ctrl+Shift+S")), [this] {
        const QString f = QFileDialog::getSaveFileName(this, tr("Enregistrer le projet"),
                                                       m_doc->chemin.isEmpty() ? dossiers::projets() : m_doc->chemin,
                                                       tr("Projet Pixane Motion (*.pixmot)"));
        if (!f.isEmpty())
            enregistrerSous(f);
    });
    action(fichier, tr("Fermer le projet"), QKeySequence(QStringLiteral("Ctrl+W")), [this] { fermerProjet(); });
    fichier->addSeparator();
    action(fichier, tr("Importer…"), QKeySequence(QStringLiteral("Ctrl+I")), [this] { importer(); });
    fichier->addSeparator();
    action(fichier, tr("Exporter…"), QKeySequence(QStringLiteral("Ctrl+M")), [this] { exporter(); });
    action(fichier, tr("Exporter l'image affichée…"), QKeySequence(QStringLiteral("Ctrl+Alt+S")), [this] { exporterImage(); });
    action(fichier, tr("Exporter en Lottie (sites, applications)…"), {}, [this] { exporterLottie(); });
    action(fichier, tr("Exporter en page web interactive…"), {}, [this] { exporterPage(); });
    action(fichier, tr("Enregistrer comme modèle de titre pour Pixane Video…"), {}, [this] { enregistrerModeleTitre(); });
    action(fichier, tr("Importer un PSD en calques…"), {}, [this] {
        const QString f = QFileDialog::getOpenFileName(this, tr("Importer un PSD en calques"), {}, tr("Photoshop (*.psd)"));
        if (!f.isEmpty())
            importerPsd(f);
    });
    action(fichier, tr("Ajouter une police…"), {}, [this] {
        if (const QString t = installpolices::demander(this); !t.isEmpty())
            statusBar()->showMessage(t, 12000);
    });
    // polices installées pendant que Pixane Motion tourne : chargées tout de suite (listes « Police »)
    connect(new SurveillancePolices(this), &SurveillancePolices::nouvelles, this, [this](const QStringList &f) {
        statusBar()->showMessage(tr("Nouvelle police disponible : %1").arg(f.join(QStringLiteral(", "))), 8000);
    });
    fichier->addSeparator();
    action(fichier, tr("Quitter"), QKeySequence::Quit, [this] { close(); });

    QMenu *edition = menuBar()->addMenu(tr("&Édition"));
    QAction *annuler = m_doc->historique.createUndoAction(this, tr("Annuler"));
    annuler->setShortcut(QKeySequence::Undo);
    QAction *retablir = m_doc->historique.createRedoAction(this, tr("Rétablir"));
    retablir->setShortcuts({QKeySequence(QStringLiteral("Ctrl+Y")), QKeySequence(QStringLiteral("Ctrl+Shift+Z"))});
    edition->addAction(annuler);
    edition->addAction(retablir);
    edition->addSeparator();
    action(edition, tr("Couper (images clés ou calques)"), QKeySequence::Cut, [this] {
        copier();
        if (!m_doc->clesChoisies.isEmpty() || !m_doc->choisis().isEmpty())
            supprimerClesOuCalques();                // jamais un fichier de PROJET
    });
    action(edition, tr("Copier (images clés ou calques)"), QKeySequence::Copy, [this] { copier(); });
    action(edition, tr("Coller (images clés ou calques)"), QKeySequence::Paste, [this] { coller(); });
    action(edition, tr("Coller les calques à la tête de lecture"), QKeySequence(QStringLiteral("Ctrl+Shift+V")), [this] { coller(true); });
    action(edition, tr("Tout choisir"), QKeySequence::SelectAll, [this] { toutChoisir(false); });
    action(edition, tr("Choisir les calques de la même étiquette"), {}, [this] { toutChoisir(true); });
    action(edition, tr("Dupliquer"), QKeySequence(QStringLiteral("Ctrl+D")), [this] { dupliquerCalque(); });
    action(edition, tr("Couper le calque ici"), QKeySequence(QStringLiteral("Ctrl+Shift+D")), [this] { scinderCalque(); });
    action(edition, tr("Supprimer"), QKeySequence::Delete, [this] { supprimerSelection(); });
    edition->addSeparator();
    action(edition, tr("Préférences…"), QKeySequence(QStringLiteral("Ctrl+,")), [this] { preferences(); });

    QMenu *comp = menuBar()->addMenu(tr("&Composition"));
    action(comp, tr("Nouvelle composition…"), QKeySequence(QStringLiteral("Ctrl+Shift+N")), [this] { reglagesComposition(true); });
    action(comp, tr("Réglages de la composition…"), QKeySequence(QStringLiteral("Ctrl+K")), [this] { reglagesComposition(false); });
    action(comp, tr("Précomposer les calques choisis"), QKeySequence(QStringLiteral("Ctrl+Shift+C")), [this] { precomposer(); });
    action(comp, tr("Trouver le rythme de la musique (calque choisi)"), {}, [this] { trouverRythme(); });
    comp->addSeparator();
    action(comp, tr("Ajouter un marqueur de composition"), QKeySequence(QStringLiteral("M")), [this] { ajouterMarqueur(false); });
    action(comp, tr("Ajouter un marqueur sur le calque choisi"), QKeySequence(QStringLiteral("Shift+M")), [this] { ajouterMarqueur(true); });
    action(comp, tr("Marqueur précédent"), QKeySequence(QStringLiteral("Ctrl+Alt+Left")), [this] { allerMarqueur(-1); });
    action(comp, tr("Marqueur suivant"), QKeySequence(QStringLiteral("Ctrl+Alt+Right")), [this] { allerMarqueur(1); });
    action(comp, tr("Début de la zone de travail ici"), QKeySequence(QStringLiteral("B")), [this] { zoneTravail(0); });
    action(comp, tr("Fin de la zone de travail ici"), QKeySequence(QStringLiteral("N")), [this] { zoneTravail(1); });
    action(comp, tr("Zone de travail : toute la composition"), {}, [this] { zoneTravail(2); });
    action(comp, tr("Raccourcir la composition à la zone de travail"), {}, [this] { zoneTravail(3); });
    comp->addSeparator();
    action(comp, tr("Calculer l'aperçu d'avance"), QKeySequence(QStringLiteral("Shift+Space")), [this] { basculerApercuPret(); });
    QAction *toujours = action(comp, tr("Toujours calculer l'aperçu d'avance"), {}, [] {});
    toujours->setCheckable(true);
    connect(comp, &QMenu::aboutToShow, toujours, [this, toujours] { toujours->setChecked(m_vue->automatique()); });
    connect(toujours, &QAction::triggered, this, [this](bool oui) {
        m_vue->setAutomatique(oui);
        QSettings().setValue("apercu/automatique", oui);
        dire(oui ? tr("Dès que vous faites une pause, la zone de travail se calcule toute seule (barre verte sur la règle).")
                 : tr("L'aperçu ne se calcule plus tout seul : Maj+Espace pour le demander."), 8000);
    });
    action(comp, tr("Effacer l'aperçu calculé"), {}, [this] { m_vue->pret().vider(); });

    QMenu *calque = menuBar()->addMenu(tr("C&alque"));
    QMenu *nouveau = calque->addMenu(tr("Nouveau"));
    action(nouveau, tr("Texte"), QKeySequence(QStringLiteral("Ctrl+T")), [this] { nouveauCalque(int(Genre::Texte)); });
    action(nouveau, tr("Forme"), QKeySequence(QStringLiteral("Ctrl+Shift+F")), [this] { nouveauCalque(int(Genre::Forme)); });
    action(nouveau, tr("Couleur unie"), QKeySequence(QStringLiteral("Ctrl+Y, U")), [this] { nouveauCalque(int(Genre::Couleur)); });
    action(nouveau, tr("Objet nul (pour guider d'autres calques)"), {}, [this] { nouveauCalque(int(Genre::Nul)); });
    action(nouveau, tr("Calque d'effets (agit sur tout ce qui est dessous)"), {}, [this] { nouveauCalque(int(Genre::Ajustement)); });
    action(nouveau, tr("Caméra (pour les calques 3D)"), {}, [this] { nouveauCalque(int(Genre::Camera)); });
    action(nouveau, tr("Lumière (éclaire les calques 3D, ombres)"), {}, [this] { nouveauCalque(int(Genre::Lumiere)); });
    action(nouveau, tr("Dessin (image par image)"), QKeySequence(QStringLiteral("Ctrl+Shift+B")), [this] {
        nouveauCalque(int(Genre::Dessin));
        statusBar()->showMessage(tr("Dessinez dans l'image avec le bouton gauche ; avancez d'une image (Page suivante) et "
                                    "dessinez la suivante. Ctrl + clic : choisir un autre calque."), 10000);
    });
    action(nouveau, tr("Graphique à barres (données CSV)…"), {}, [this] { graphiqueDonnees(); });
    QMenu *mods = nouveau->addMenu(tr("Modèle (bandeau, titre, logo, transition)"));
    {
        QString famille;
        for (int i = 0; i < modeles().size(); ++i) {
            const InfoModele &m = modeles()[i];
            if (famille != QLatin1String(m.famille)) {
                famille = QLatin1String(m.famille);
                mods->addSection(QCoreApplication::translate("motion", m.famille));
            }
            mods->addAction(QCoreApplication::translate("motion", m.nom), this, [this, i] { nouveauModele(i); });
        }
    }
    QMenu *part = nouveau->addMenu(tr("Particules"));
    for (const DescriptionEffet &de : effetsParticules()) {
        const QString type = de.type;
        part->addAction(QCoreApplication::translate("motion", de.nom), this, [this, type] { nouvellesParticules(type); });
    }

    creerMenuPlacement(calque);

    QMenu *anim = menuBar()->addMenu(tr("A&nimation"));
    action(anim, tr("Image clé ici (propriétés animées du calque)"), QKeySequence(QStringLiteral("K")), [this] { ajouterCleIci(); });
    action(anim, tr("Détourer un élément de la vidéo (IA)…"), {}, [this] { detourer(m_doc->choisi()); });
    action(anim, tr("Enlever un élément de la vidéo (IA)…"), {}, [this] { detourer(m_doc->choisi(), true); });
    action(anim, tr("Suivre un mouvement de la vidéo…"), {}, [this] {
        const Calque *k = m_doc->calqueChoisi();
        if (!k || k->genre != Genre::Video) {
            QMessageBox::information(this, tr("Suivre un mouvement de la vidéo"),
                                     tr("Choisissez d'abord un calque vidéo, et placez la tête de lecture là où le suivi doit commencer."));
            return;
        }
        DialogueSuivi(m_doc, k->id, this).exec();
    });
    action(anim, tr("Suivre la caméra 3D de la vidéo…"), {}, [this] { suivreCamera3D(); });
    action(anim, tr("Caler les images clés choisies sur les temps de la musique"), {}, [this] {
        const auto choisies = m_doc->clesChoisies;
        const Composition *c = m_doc->comp();
        if (!c || c->temps_rythme.isEmpty() || choisies.isEmpty()) {
            statusBar()->showMessage(tr("Trouvez d'abord le rythme (menu Composition) et choisissez des images clés."), 6000);
            return;
        }
        m_doc->modifier(tr("Caler sur les temps"), [&](Projet &p) {
            Composition *cc = p.composition(p.active);
            // nouveaux temps calculés avant de bouger (les indices changent au tri)
            QMap<QPair<QString, QString>, QVector<QPair<int, double>>> aBouger;
            for (const auto &ch : choisies)
                if (const int i = cc->indice(ch.calque); i >= 0)
                    if (Propriete *pr = trouverPropriete(cc->calques[i], ch.prop); pr && ch.indice < pr->cles.size())
                        aBouger[qMakePair(ch.calque, ch.prop)] << qMakePair(ch.indice, tempsRythmeProche(cc->temps_rythme, pr->cles[ch.indice].temps));
            for (auto it = aBouger.cbegin(); it != aBouger.cend(); ++it)
                if (Propriete *pr = trouverPropriete(cc->calques[cc->indice(it.key().first)], it.key().second)) {
                    for (const auto &[i, tn] : it.value())
                        pr->cles[i].temps = tn;
                    pr->trier();
                    // deux clés au même temps : une seule gardée
                    for (int j = pr->cles.size() - 1; j > 0; --j)
                        if (std::abs(pr->cles[j].temps - pr->cles[j - 1].temps) < 1e-6)
                            pr->cles.removeAt(j);
                }
        });
        m_doc->clesChoisies.clear();
        emit m_doc->selectionChange();
    });
    action(anim, tr("Effets et préréglages (galerie)…"), QKeySequence(QStringLiteral("Ctrl+G")), [this] { Galerie(m_doc, this).exec(); });
    action(anim, tr("Garder les effets du calque comme préréglage…"), {}, [this] {
        if (Galerie::garder(this, m_doc))
            statusBar()->showMessage(tr("Préréglage gardé : il est dans la galerie, famille « Mes préréglages »."), 6000);
    });
    action(anim, tr("Animer automatiquement (affiche, PSD)"), {}, [this] { animerAuto(); });
    {
        QMenu *pretes = anim->addMenu(tr("Animations prêtes à l'emploi"));
        const char *familles[] = {N_("Entrées (au début du calque)"), N_("Sorties (à la fin du calque)"),
                                  N_("Accents (à la tête de lecture)")};
        int famille = -1;
        for (int i = 0; i < animationsPretes().size(); ++i) {
            const InfoAnimPrete &a = animationsPretes()[i];
            if (int(a.famille) != famille) {
                famille = int(a.famille);
                pretes->addSection(tr(familles[famille]));
            }
            pretes->addAction(QCoreApplication::translate("motion", a.nom), this, [this, i] { animationPrete(i); });
        }
        pretes->addSeparator();
        QMenu *durees = pretes->addMenu(tr("Durée"));
        auto *groupe = new QActionGroup(durees);
        const double actuelle = QSettings().value("animations/duree", 0.6).toDouble();
        for (const double d : {0.3, 0.6, 1.0, 1.5, 2.0, 3.0}) {
            QAction *a = durees->addAction(tr("%1 s").arg(QLocale().toString(d, 'g', 3)));
            a->setCheckable(true);
            a->setChecked(std::abs(d - actuelle) < 1e-6);
            groupe->addAction(a);
            connect(a, &QAction::triggered, this, [d] { QSettings().setValue("animations/duree", d); });
        }
    }
    anim->addSeparator();
    action(anim, tr("Image clé précédente"), QKeySequence(QStringLiteral("Alt+Left")), [this] { allerCle(-1); });
    action(anim, tr("Reculer d'une image"), QKeySequence(QStringLiteral("Ctrl+Left")), [this] { m_doc->imageSuivante(-1); });
    action(anim, tr("Avancer d'une image"), QKeySequence(QStringLiteral("Ctrl+Right")), [this] { m_doc->imageSuivante(1); });
    action(anim, tr("Image clé suivante"), QKeySequence(QStringLiteral("Alt+Right")), [this] { allerCle(1); });
    auto surCles = [this](const QString &nom, int minimum, const std::function<QVector<RefCle>(Composition &, const QVector<RefCle> &)> &f) {
        auto choisies = m_doc->clesChoisies;
        if (choisies.size() < minimum) {
            statusBar()->showMessage(tr("Choisissez d'abord au moins %1 images clés (losanges) dans la ligne de temps.").arg(minimum), 6000);
            return;
        }
        m_doc->modifier(nom, [&](Projet &p) { choisies = f(*p.composition(p.active), choisies); });
        m_doc->clesChoisies = choisies;
        emit m_doc->selectionChange();
    };
    action(anim, tr("Inverser le temps des images clés choisies"), {}, [this, surCles] {
        surCles(tr("Inverser les images clés"), 2, [](Composition &c, const QVector<RefCle> &r) { return inverserCles(c, r); });
    });
    action(anim, tr("Répartir régulièrement les images clés choisies"), {}, [this, surCles] {
        surCles(tr("Répartir les images clés"), 3, [](Composition &c, const QVector<RefCle> &r) { return repartirCles(c, r); });
    });
    action(anim, tr("Étirer ou resserrer les images clés choisies…"), {}, [this, surCles] {
        bool ok = false;
        const double pc = QInputDialog::getDouble(this, tr("Étirer les images clés"),
                                                  tr("Durée en % (200 : deux fois plus lent, 50 : deux fois plus vite) :"),
                                                  100, 1, 10000, 0, &ok);
        if (!ok)
            return;
        double a = 0, b = 0;
        if (m_doc->comp())
            bornesCles(*m_doc->comp(), m_doc->clesChoisies, a, b);
        surCles(tr("Étirer des images clés"), 2, [a, pc](Composition &c, const QVector<RefCle> &r) { return etirerCles(c, r, a, pc / 100); });
    });
    anim->addSeparator();
    QAction *plume = anim->addAction(tr("Plume : tracés libres et masques"));
    plume->setCheckable(true);
    plume->setShortcut(QKeySequence(QStringLiteral("G")));
    connect(plume, &QAction::toggled, this, [this](bool oui) {
        unSeulOutil(QStringLiteral("Animation/Plume : tracés libres et masques"), oui);
        m_vue->setPlume(oui);
        if (oui)
            statusBar()->showMessage(tr("Plume : cliquez pour poser des points (cliquer-glisser : une courbe), cliquez sur le "
                                        "premier point pour fermer, Entrée pour laisser ouvert. Sans calque choisi : une "
                                        "nouvelle forme ; sur un calque choisi : un masque."), 15000);
    });
    QAction *epingles = anim->addAction(tr("Marionnette : planter et tirer des épingles"));
    epingles->setCheckable(true);
    epingles->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+P")));
    connect(epingles, &QAction::toggled, this, [this](bool oui) {
        unSeulOutil(QStringLiteral("Animation/Marionnette : planter et tirer des épingles"), oui);
        m_vue->setEpingles(oui);
        if (oui)
            statusBar()->showMessage(tr("Cliquez sur le calque choisi pour planter des épingles (articulations, bouts), puis "
                                        "tirez-les : l'image se plie autour. Ctrl + clic : choisir un autre calque."), 12000);
    });
    QAction *enreg = anim->addAction(tr("Enregistrer un mouvement à la souris (position)"));
    enreg->setCheckable(true);
    connect(enreg, &QAction::toggled, this, [this](bool oui) {
        unSeulOutil(QStringLiteral("Animation/Enregistrer un mouvement à la souris (position)"), oui);
        m_vue->setEnregistrement(oui);
        if (oui)
            statusBar()->showMessage(tr("Appuyez sur un calque dans l'image et bougez : le temps avance, la position suit la souris. "
                                        "Relâchez pour arrêter."), 10000);
    });
    action(anim, tr("Lisser les images clés choisies"), {}, [this] {
        auto choisies = m_doc->clesChoisies;
        if (choisies.size() < 3) {
            statusBar()->showMessage(tr("Choisissez au moins trois images clés d'une même propriété (losanges)."), 5000);
            return;
        }
        m_doc->modifier(tr("Lisser les images clés"), [&](Projet &p) {
            Composition *cc = p.composition(p.active);
            QMap<QPair<QString, QString>, QVector<int>> groupes;
            for (const auto &ch : choisies)
                groupes[qMakePair(ch.calque, ch.prop)] << ch.indice;
            for (auto it = groupes.cbegin(); it != groupes.cend(); ++it)
                if (const int i = cc->indice(it.key().first); i >= 0)
                    if (Propriete *pr = trouverPropriete(cc->calques[i], it.key().second))
                        lisserCles(*pr, it.value());
        });
        m_doc->clesChoisies = choisies;
    });
    action(anim, tr("Choisir toutes les images clés des calques choisis"), QKeySequence(QStringLiteral("Ctrl+Alt+A")), [this] {
        const Composition *c = m_doc->comp();
        m_doc->clesChoisies.clear();
        for (const QString &id : m_doc->choisis()) {
            const Calque *k = c ? c->calque(id) : nullptr;
            if (!k)
                continue;
            Calque copie = *k;                      // (la liste des propriétés demande un calque modifiable)
            for (const ValeurNommee &v : valeursNommees(copie))   // chemin complet : « position », « effet0/rayon », « masque1/contour »…
                for (int i = 0; v.propriete && i < v.propriete->cles.size(); ++i)
                    m_doc->clesChoisies << RefCle{id, v.chemin, i};
        }
        if (auto *l = findChild<LigneTemps *>())
            l->viewport()->update();
        const int n = int(m_doc->clesChoisies.size());
        statusBar()->showMessage(n ? tr("%1 images clés choisies").arg(n) : tr("Aucune image clé dans les calques choisis."), 5000);
    });
    QMenu *vitesse = anim->addMenu(tr("Vitesse des images clés choisies"));
    const QList<QPair<QString, Vitesse>> vitesses = {
        {tr("Linéaire"), Vitesse::Lineaire}, {tr("Douce (entrée et sortie)"), Vitesse::Douce},
        {tr("Démarrage doux"), Vitesse::Entree}, {tr("Arrivée douce"), Vitesse::Sortie},
        {tr("Rebond"), Vitesse::Rebond}, {tr("Élastique"), Vitesse::Elastique}, {tr("Maintien (saut)"), Vitesse::Maintien}};
    for (const auto &[nom, vt] : vitesses)
        vitesse->addAction(nom, this, [this, vt = vt] {
            auto choisies = m_doc->clesChoisies;
            if (choisies.isEmpty()) {
                statusBar()->showMessage(tr("Choisissez d'abord des images clés (losanges) dans la ligne de temps."), 5000);
                return;
            }
            m_doc->modifier(tr("Vitesse des images clés"), [&](Projet &p) {
                Composition *cc = p.composition(p.active);
                for (const auto &ch : choisies)
                    if (const int i = cc->indice(ch.calque); i >= 0)
                        if (Propriete *pr = trouverPropriete(cc->calques[i], ch.prop))
                            appliquerVitesse(*pr, ch.indice, vt);
            });
            m_doc->clesChoisies = choisies;
        });
    vitesse->actions().at(1)->setShortcut(QKeySequence(QStringLiteral("F9")));

    creerMenu3D();

    QMenu *affichage = menuBar()->addMenu(tr("A&ffichage"));
    affichage->addAction(tr("Personnaliser la barre d'outils…"), this, [this] { personnaliserBarre(); })
        ->setToolTip(tr("Choisir les commandes de la barre du haut (aussi par clic droit sur la barre)"));
    m_montrerOptions = affichage->addAction(tr("Barre d'options (réglages de l'outil ou du calque choisi)"));
    m_montrerOptions->setCheckable(true);
    m_montrerOptions->setChecked(true);
    affichage->addSeparator();
    {
        QAction *seul = affichage->addAction(tr("Feuille d'exposition : seulement les propriétés animées"));
        seul->setCheckable(true);
        seul->setShortcut(QKeySequence(QStringLiteral("U")));
        connect(seul, &QAction::toggled, this, [this](bool oui) { m_ligne->setSeulementAnimees(oui); });
    }
    {
        QAction *a = affichage->addAction(tr("Ligne de temps : noms des fichiers d'origine"));
        a->setCheckable(true);
        connect(a, &QAction::toggled, this, [this](bool oui) { m_ligne->setNomsSource(oui); });
    }
    action(affichage, tr("Zoom avant"), QKeySequence(QStringLiteral("Ctrl+=")), [this] {
        m_vue->zoomer(1.25);
    });
    action(affichage, tr("Zoom arrière"), QKeySequence(QStringLiteral("Ctrl+-")), [this] {
        m_vue->zoomer(1 / 1.25);
    });
    action(affichage, tr("Toute la composition"), QKeySequence(QStringLiteral("Ctrl+0")), [this] { m_vue->ajuster(); });
    creerMenuOutils(affichage, calque);
    {
        affichage->addSeparator();
        QAction *a = affichage->addAction(tr("Décoder les vidéos par la carte graphique"));
        connect(affichage, &QMenu::aboutToShow, a, [a] {
            const QSignalBlocker b(a);
            a->setChecked(motion::Videos::materiel());
        });
        a->setCheckable(true);
        a->setChecked(motion::Videos::materiel());
        a->setToolTip(tr("Soulage le processeur (utile s'il est peu puissant). Sur un processeur récent, le décodage "
                         "par le processeur est souvent plus rapide. Pour les vidéos ouvertes ensuite."));
        connect(a, &QAction::toggled, this, [](bool oui) {
            motion::Videos::utiliserMateriel(oui);
            QSettings().setValue("decodage_materiel", oui);
        });
        QAction *aOccupation = affichage->addAction(tr("Afficher l'occupation du PC"));
        aOccupation->setCheckable(true);
        aOccupation->setChecked(occupation::affichee());
        aOccupation->setToolTip(tr("Jauges du processeur, de la carte graphique et de la mémoire, en bas de la fenêtre"));
        connect(aOccupation, &QAction::toggled, this, [this](bool oui) {
            occupation::setAffichee(oui);
            m_occupation->montrer(oui);
        });
        affichage->setToolTipsVisible(true);
        affichage->addSeparator();
    }
    {   // aides au placement, dans l'image (jamais exportées)
        const QList<std::tuple<QString, QString, int>> aides = {{tr("Règles et repères"), QStringLiteral("Ctrl+R"), Visionneuse::Regles},
                                                                {tr("Accrochage (aimant)"), QStringLiteral("Ctrl+Shift+A"), Visionneuse::Accrochage},
                                                                {tr("Grille des tiers"), {}, Visionneuse::Tiers},
                                                                {tr("Zones de sécurité des titres"), {}, Visionneuse::Securite},
                                                                {tr("Verrouiller les repères"), {}, Visionneuse::ReperesFixes}};
        for (const auto &[nom, touche, quoi] : aides) {
            QAction *a = affichage->addAction(nom);
            a->setCheckable(true);
            a->setChecked(m_vue->aide(Visionneuse::Aide(quoi)));
            if (!touche.isEmpty())
                a->setShortcut(QKeySequence(touche));
            connect(a, &QAction::toggled, this, [this, quoi = quoi](bool oui) { m_vue->setAide(Visionneuse::Aide(quoi), oui); });
        }
        action(affichage, tr("Enlever tous les repères"), {}, [this] {
            if (const Composition *c = m_doc->comp(); c && (!c->reperes_h.isEmpty() || !c->reperes_v.isEmpty()))
                m_doc->modifier(tr("Enlever tous les repères"), [](Projet &p) {
                    p.composition(p.active)->reperes_h.clear();
                    p.composition(p.active)->reperes_v.clear();
                });
        });
        affichage->addSeparator();
    }
    action(affichage, tr("Taille réelle (100 %)"), QKeySequence(QStringLiteral("Ctrl+1")), [this] { m_vue->setZoom(1); });
    action(affichage, tr("Schéma des liens (parents, caches, compositions)"), QKeySequence(QStringLiteral("F4")), [this] { vueSchema(); });
    for (QAction *x : affichage->actions())  // permis aussi pendant un calcul : zoom avant, arrière, ajuster, 100 %
        if (const QString t = x->shortcut().toString(QKeySequence::PortableText);
            t == QLatin1String("Ctrl+=") || t == QLatin1String("Ctrl+-") || t == QLatin1String("Ctrl+0") || t == QLatin1String("Ctrl+1"))
            x->setProperty(FenetresTravail::LIBRE, true);
    affichage->addSeparator();
    action(affichage, tr("Ligne de temps : tout voir"), QKeySequence(QStringLiteral("Shift+Z")), [this] { m_ligne->toutVoir(); });
    affichage->addSeparator();
    QMenu *themes = affichage->addMenu(tr("Thème"));
    auto *gt = new QActionGroup(this);
    const QString courant = QSettings().value("affichage/theme", "auto").toString();
    for (const auto &[cle, nom] : QList<QPair<QString, QString>>{{"auto", tr("Comme Windows")}, {"clair", tr("Clair")},
                                                               {"sombre", tr("Sombre")}}) {
        QAction *a = themes->addAction(nom, this, [this, cle = cle] { changerTheme(cle); });
        connect(themes, &QMenu::aboutToShow, a, [a, cle = cle] { a->setChecked(QSettings().value("affichage/theme", "auto").toString() == cle); });
        a->setCheckable(true);
        a->setChecked(cle == courant);
        gt->addAction(a);
    }
    QMenu *langues = affichage->addMenu(tr("Langue"));
    auto *gl = new QActionGroup(this);
    const QString lc = QSettings().value("langue", langue::AUTO).toString();
    QStringList codes = {langue::AUTO};
    QHash<QString, QString> libelles;
    for (const langue::Info &info : langue::disponibles()) {
        codes << info.code;
        libelles.insert(info.code, langue::libelle(info));
    }
    for (const QString &code : codes) {
        QAction *a = langues->addAction(code == langue::AUTO ? tr("Comme Windows") : libelles.value(code), this, [this, code] {
            QSettings().setValue("langue", code);
            QMessageBox::information(this, QStringLiteral("Pixane Motion"),
                                     tr("La nouvelle langue sera utilisée au prochain démarrage de Pixane Motion."));
        });
        a->setCheckable(true);
        a->setChecked(code == lc);
        gl->addAction(a);
    }
    QMenu *fenetres = affichage->addMenu(tr("Panneaux"));
    for (QDockWidget *d : findChildren<QDockWidget *>())
        fenetres->addAction(d->toggleViewAction());
    creerMenuDispositions(affichage);

    QMenu *scripts = menuBar()->addMenu(tr("&Scripts"));
    connect(scripts, &QMenu::aboutToShow, this, [this, scripts] {
        scripts->clear();
        scripts->addAction(tr("Lancer un script…"), this, [this] {
            const QString f = QFileDialog::getOpenFileName(this, tr("Lancer un script"), dossierScripts(), tr("Scripts (*.js)"));
            if (!f.isEmpty())
                lancerScript(f);
        });
        scripts->addSeparator();
        auto liste = [&](const QString &dossier) {
            QStringList fichiers;
            for (QDirIterator it(dossier, {QStringLiteral("*.js")}, QDir::Files); it.hasNext();)
                fichiers << it.next();
            std::sort(fichiers.begin(), fichiers.end(), [](const QString &a, const QString &b) {
                return nomScript(a).localeAwareCompare(nomScript(b)) < 0;
            });
            for (const QString &f : fichiers)
                scripts->addAction(nomScript(f), this, [this, f] { lancerScript(f); });
            return !fichiers.isEmpty();
        };
        scripts->addAction(tr("Ouvrir Claude Code (assistant IA)"), this, [this] { m_assistant->ouvrirClaudeCode(); });
        scripts->addSection(tr("Exemples"));
        liste(QStringLiteral(":/scripts"));
        scripts->addSection(tr("Mes scripts"));
        if (!liste(dossierScripts()))
            scripts->addAction(tr("(aucun : mettez des fichiers .js dans le dossier des scripts)"))->setEnabled(false);
        scripts->addSeparator();
        scripts->addAction(tr("Ouvrir le dossier des scripts"), this, [] {
            QDir().mkpath(dossierScripts());
            // les exemples y sont recopiés (à modifier librement)
            for (QDirIterator it(QStringLiteral(":/scripts"), {QStringLiteral("*.js")}, QDir::Files); it.hasNext();) {
                const QString src = it.next();
                const QString dst = QDir(dossierScripts()).filePath(QStringLiteral("exemple_") + QFileInfo(src).fileName());
                if (!QFile::exists(dst) && QFile::copy(src, dst))
                    QFile::setPermissions(dst, QFile::ReadOwner | QFile::WriteOwner);
            }
            QDesktopServices::openUrl(QUrl::fromLocalFile(dossierScripts()));
        });
    });
    scripts->addAction(QString());               // le menu s'affiche (rempli à l'ouverture)
    QMenu *aide = menuBar()->addMenu(tr("A&ide"));
    action(aide, tr("Guide de Pixane Motion"), {}, [this] { guide(); });
    action(aide, tr("Raccourcis"), QKeySequence(Qt::Key_F1), [this] { guide(tr("Raccourcis")); });
    action(aide, tr("Modules OpenFX…"), {}, [this] {
        // effets d'autres éditeurs (norme OpenFX) : où ils sont cherchés, ceux qui ont été pris
        QStringList d = ofx::dossiers();
        for (QString &x : d)
            x = QDir::toNativeSeparators(x);
        QStringList r = ofx::rapport();
        QString texte = tr("Les modules OpenFX (fichiers *.ofx.bundle) sont cherchés dans : %1. Ajoutez d'autres dossiers "
                           "dans la variable d'environnement OFX_PLUGIN_PATH. Leurs effets sont dans « Ajouter un effet », "
                           "familles « OpenFX ».")
                            .arg(d.isEmpty() ? tr("(aucun dossier)") : d.join(QStringLiteral(" ; ")));
        texte += QStringLiteral("\n\n") + (r.isEmpty() ? tr("Aucun module trouvé.") : r.join(QLatin1Char('\n')));
        QMessageBox::information(this, tr("Modules OpenFX"), texte);
    });
    aide->addSeparator();
    m_misesAJour = new aide::MisesAJour(this);
    action(aide, tr("Rechercher une mise à jour…"), {}, [this] { m_misesAJour->chercher(false); });
    {
        QAction *a = aide->addAction(tr("Vérifier les mises à jour au démarrage"));
        connect(aide, &QMenu::aboutToShow, a, [a] {
            const QSignalBlocker b(a);
            a->setChecked(QSettings().value("maj_auto", false).toBool());
        });
        a->setCheckable(true);
        a->setChecked(QSettings().value("maj_auto", false).toBool());
        connect(a, &QAction::toggled, this, [](bool v) { QSettings().setValue("maj_auto", v); });
    }
    aide->addSeparator();
    QAction *journaux = action(aide, tr("&Journal de fonctionnement…"), {}, [this] {
        jb::Logiciel lg;
        lg.nom = QStringLiteral("Pixane Motion");
        lg.version = QStringLiteral(PIXANE_VERSION);
        lg.depot = QStringLiteral("pixane-suite/motion");
        lg.fichiers = {QStringLiteral("Pixane Motion"), QStringLiteral("pixane-motion-export")};
        lg.environnement = [] {
            QList<QPair<QString, QString>> e;
            e.append({tr("Langue"), QLocale().name()});
            e.append({tr("Taille de l'interface"), QStringLiteral("%1 %").arg(QSettings().value("echelle_interface", 100).toInt())});
            return e;
        };
        lg.reglages = [] { return jb::reglagesSimples(); };
        jb::ouvrirFenetre(this, lg);
    });
    journaux->setToolTip(tr("Ce que fait le logiciel, ses erreurs et ses plantages, jour par jour (gardé 60 jours, rien de personnel, rien n'est envoyé) ; mode dépannage et « Signaler un bug »."));
    QAction *aRapport = action(aide, tr("Préparer un rapport pour l'auteur…"), {},
                               [this] { rapport::preparer(this, QStringLiteral("Pixane Motion"), QStringLiteral(PIXANE_VERSION)); });
    aRapport->setToolTip(tr("Un fichier .zip sur le Bureau, avec votre avis, la description du PC et les journaux : à envoyer vous-même si vous le voulez (rien n'est envoyé tout seul)."));
    aide->setToolTipsVisible(true);
    action(aide, tr("À propos de Pixane Motion"), {}, [this] { aPropos(); });
}

void Fenetre::changerTheme(const QString &mode)
{
    QSettings().setValue("affichage/theme", mode);
    theme::appliquer(*qApp, theme::modeDepuisNom(mode));
    icones::poserSurCommandes(this); // icônes des commandes dans les couleurs du thème
    m_vue->update();
    m_ligne->viewport()->update();
}

void Fenetre::majTitre()
{
    if (!m_doc->comp())
        return setWindowTitle(QStringLiteral("Pixane Motion"));
    const QString nom = m_doc->chemin.isEmpty() ? tr("Sans titre") : QFileInfo(m_doc->chemin).completeBaseName();
    setWindowTitle(QStringLiteral("%1%2 — Pixane Motion").arg(nom, m_doc->modifie() ? QStringLiteral(" *") : QString()));
}

void Fenetre::majProjet()
{
    m_projet->arbre()->refaire();
}

void Fenetre::majTemps()
{
    const Composition *c = m_doc->comp();
    if (!c)
        return m_temps->clear();
    m_temps->setText(temps_affiche::compteur(m_doc->temps(), c->ips) + QStringLiteral("  /  ") + temps_affiche::compteur(c->duree, c->ips));
}

void Fenetre::lireOuPause()
{
    if (m_minuterie->isActive()) {
        m_minuterie->stop();
        m_son->arreter();
        m_vue->lecture(false);
        m_lecture->setIcon(icones::icone("lecture"));
        return;
    }
    const Composition *c = m_doc->comp();
    if (!c)
        return;
    m_tempsDepart = m_doc->temps() >= c->finZone() - 1.5 / c->ips || m_doc->temps() < c->debutZone() - 1e-6
                        ? c->debutZone() : m_doc->temps();
    if (m_tempsDepart != m_doc->temps())
        m_doc->allerA(m_tempsDepart);
    m_vue->lecture(true);
    m_son->demarrer(m_doc->projet, m_doc->projet.active, m_tempsDepart);
    m_horloge.restart();
    m_minuterie->start(int(std::max(5.0, 1000.0 / c->ips / 2)));
    m_lecture->setIcon(icones::icone("pause"));
}

void Fenetre::nouveauCalque(int genre)
{
    if (!assurerComposition())
        return;
    const Composition *c = m_doc->comp();
    Calque k = motion::nouveauCalque(Genre(genre), *c);
    k.entree = 0;
    const QString id = k.id;
    m_doc->modifier(tr("Nouveau calque : %1").arg(nomGenre(k.genre)), [&](Projet &p) {
        Composition *cc = p.composition(p.active);
        // nom unique
        int n = 1;
        QString nom = k.nom;
        auto pris = [&](const QString &x) {
            return std::any_of(cc->calques.begin(), cc->calques.end(), [&](const Calque &y) { return y.nom == x; });
        };
        while (pris(nom))
            nom = QStringLiteral("%1 %2").arg(k.nom).arg(++n);
        k.nom = nom;
        cc->calques.prepend(k);
    });
    m_doc->choisir(id);
}

// un modèle prêt à l'emploi : sa composition, posée à la tête de lecture
void Fenetre::nouveauModele(int n)
{
    const Composition *c = m_doc->comp();
    if (!c)
        return;
    const Composition m = creerModele(n, *c);
    Calque lien = motion::nouveauCalque(Genre::Composition, *c);
    lien.fichier = m.id;
    lien.nom = m.nom;
    lien.ancrage.valeur = {c->largeur / 2.0, c->hauteur / 2.0};
    const double t = std::clamp(m_doc->temps(), 0.0, std::max(0.0, c->duree - 0.1));
    lien.debut = t;
    lien.entree = t;
    lien.sortie = std::min(c->duree, t + m.duree);
    const QString id = lien.id;
    m_doc->modifier(tr("Modèle : %1").arg(m.nom), [&](Projet &p) {
        p.compositions.append(m);
        p.composition(p.active)->calques.prepend(lien);
    });
    m_doc->choisir(id);
    statusBar()->showMessage(tr("Textes et couleurs dans PROPRIÉTÉS (valeurs publiées) ; double-clic dans PROJET pour tout modifier."), 10000);
}

// un calque transparent avec un modèle de particules (la désintégration va sur le calque choisi)
void Fenetre::nouvellesParticules(const QString &type)
{
    const Composition *c = m_doc->comp();
    if (!c)
        return;
    QString nom;
    for (const DescriptionEffet &de : effetsParticules())
        if (de.type == type)
            nom = QCoreApplication::translate("motion", de.nom);
    if (type == QLatin1String("particules_desintegration")) {
        const Calque *k = m_doc->calqueChoisi();
        if (!k) {
            QMessageBox::information(this, nom, tr("Choisissez d'abord le calque à désintégrer (un texte, un logo…)."));
            return;
        }
        const QString id = k->id;
        const double t = m_doc->temps();
        m_doc->modifier(nom, [&](Projet &p) {
            Composition *cc = p.composition(p.active);
            if (const int i = cc->indice(id); i >= 0)
                for (Effet e : nouveauxEffets(type)) {
                    if (Propriete *d = e.param(QStringLiteral("debut")))
                        d->valeur = {t};
                    cc->calques[i].effets.append(e);
                }
        });
        statusBar()->showMessage(tr("Le calque part en poussière à partir de la tête de lecture."), 8000);
        return;
    }
    Calque k = motion::nouveauCalque(Genre::Couleur, *c);
    k.couleur = Qt::transparent;
    k.entree = 0;
    k.sortie = c->duree;
    k.nom = nom;
    // les rafales (explosion, confettis) partent de la tête de lecture
    const double t = m_doc->temps();
    for (Effet e : nouveauxEffets(type)) {
        if (Propriete *em = e.param(QStringLiteral("emission")); em && em->valeur.value(0) >= 0.5)
            if (Propriete *d = e.param(QStringLiteral("debut")))
                d->valeur = {t + d->valeur.value(0) - 0.5};
        k.effets.append(e);
    }
    const QString id = k.id;
    m_doc->modifier(tr("Nouveau calque : %1").arg(nom), [&](Projet &p) { p.composition(p.active)->calques.prepend(k); });
    m_doc->choisir(id);
}

void Fenetre::importer()
{
    const QStringList objets = extensionsObjets3D();
    const QStringList vecteurs = {QStringLiteral("*.svg"), QStringLiteral("*.json"), QStringLiteral("*.lottie")};
    QStringList tout = extensionsImages() + EXT_VIDEOS + EXT_SONS + objets;
    for (const QString &v : vecteurs)
        if (!tout.contains(v))
            tout << v;
    const QString filtre = tr("Tous les médias (%1)").arg(tout.join(' ')) + QStringLiteral(";;") +
                           tr("Images (%1)").arg(extensionsImages().join(' ')) + QStringLiteral(";;") +
                           tr("Vidéos (%1)").arg(EXT_VIDEOS.join(' ')) + QStringLiteral(";;") +
                           tr("Sons (%1)").arg(EXT_SONS.join(' ')) + QStringLiteral(";;") +
                           tr("Objets 3D (%1)").arg(objets.join(' ')) + QStringLiteral(";;") +
                           tr("Dessins SVG et animations Lottie (%1)").arg(vecteurs.join(' ')) + QStringLiteral(";;") +
                           tr("Tous les fichiers (*)");
    const QStringList f = QFileDialog::getOpenFileNames(this, tr("Importer"), QSettings().value("dossier_import").toString(),
                                                        filtre);
    if (f.isEmpty())
        return;
    QSettings().setValue("dossier_import", QFileInfo(f.first()).absolutePath());
    importerFichiers(f);
}

void Fenetre::importerFichiers(const QStringList &fichiers, bool calque, const QString &dossier)
{
    jb::ecrire(jb::Partie::Projet, jb::Niveau::Info, "importer %d fichier(s)", int(fichiers.size()));
    if (jb::detail())
        for (const QString &c : fichiers) // détail : la sorte et la taille, jamais le nom
            JB_DETAIL("fichier importé : .%s, %.1f Mo", QFileInfo(c).suffix().toLower().toUtf8().constData(), QFileInfo(c).size() / 1048576.0);
    QString dernier;
    for (const QString &f : fichiers) {
        if (!assurerComposition())
            return;
        const Composition *c = m_doc->comp();
        if (motion::estLottie(f)) {
            importerLottie(f);
            continue;
        }
        if (f.endsWith(QLatin1String(".svg"), Qt::CaseInsensitive) || f.endsWith(QLatin1String(".svgz"), Qt::CaseInsensitive)) {
            QMessageBox q(QMessageBox::Question, tr("Importer"), tr("« %1 » : importer le dessin en formes modifiables, ou en image ?")
                                                                        .arg(QFileInfo(f).fileName()));
            QPushButton *enFormes = q.addButton(tr("Formes modifiables"), QMessageBox::AcceptRole);
            q.addButton(tr("Image"), QMessageBox::RejectRole);
            q.exec();
            if (q.clickedButton() == enFormes && importerSvg(f))
                continue;
        }
        if (f.endsWith(QLatin1String(".psd"), Qt::CaseInsensitive)) {
            QMessageBox q(QMessageBox::Question, tr("Importer"), tr("« %1 » : importer chaque calque, ou l'image aplatie ?")
                                                                        .arg(QFileInfo(f).fileName()));
            QPushButton *enCalques = q.addButton(tr("Chaque calque"), QMessageBox::AcceptRole);
            q.addButton(tr("Image aplatie"), QMessageBox::RejectRole);
            q.exec();
            if (q.clickedButton() == enCalques) {
                importerPsd(f);
                continue;
            }
        }
        Media m;
        Genre g = Genre::Image;
        QString erreur;
        if (!lireMedia(f, m, g, &erreur) || (g == Genre::Image && !QImageReader(f).canRead())) {
            QMessageBox::warning(this, tr("Importer"), erreur.isEmpty() ? tr("Impossible de lire « %1 ».").arg(QFileInfo(f).fileName()) : erreur);
            continue;
        }
        m.dossier = dossier;
        if (m.audio)
            motion::prechaufferSon(f);
        if (!calque) {                      // seulement dans PROJET (glissé dessus) : le calque viendra au double-clic
            if (m_doc->projet.media(f)) {
                statusBar()->showMessage(tr("« %1 » est déjà dans le projet.").arg(m.nom), 5000);
                continue;
            }
            m_doc->modifier(tr("Importer « %1 »").arg(m.nom), [&](Projet &p) { p.medias.append(m); });
            statusBar()->showMessage(tr("« %1 » ajouté au projet. Double-clic pour le poser dans la composition.").arg(m.nom), 6000);
            continue;
        }
        Calque k = motion::nouveauCalque(g, *c);
        k.fichier = f;
        k.nom = m.nom;
        k.debut = 0;
        k.projette_ombres = g == Genre::Modele;
        if (g == Genre::Modele && chargerModele(f)->armature) {          // animé : il bouge tout de suite
            k.anim3d = 0;
            dire(tr("Cet objet contient une animation : elle se règle dans PROPRIÉTÉS, groupe Objet 3D."), 9000);
        }
        if (g == Genre::Modele && !chargerModele(f)->taches.empty()) { // le sujet d'une scène remplit l'image ; un objet en prend 60 %
            k.nuage = true;
            k.largeur = k.hauteur = std::max(1, int(std::lround(c->largeur * 0.7)));
            k.ancrage.valeur = {k.largeur / 2.0, k.hauteur / 2.0};
        }
        if (const Media *deja = m_doc->projet.media(f)) // renommé dans PROJET : le calque prend ce nom
            k.nom = deja->nom;
        if (g == Genre::Video || g == Genre::Son)    // pas plus long que la source
            k.sortie = std::min(c->duree, m.duree > 0 ? m.duree : c->duree);
        if (m.largeur > 0) {
            k.largeur = m.largeur;
            k.hauteur = m.hauteur;
            k.ancrage.valeur = {m.largeur / 2.0, m.hauteur / 2.0};
            // trop grande : ramenée à la taille de la composition
            const double f0 = std::min(1.0, std::min(double(c->largeur) / m.largeur, double(c->hauteur) / m.hauteur));
            k.echelle.valeur = {f0 * 100, f0 * 100};
        }
        dernier = k.id;
        m_doc->modifier(tr("Importer « %1 »").arg(k.nom), [&](Projet &p) {
            if (!p.media(f))
                p.medias.append(m);
            p.composition(p.active)->calques.prepend(k);
        });
    }
    if (!dernier.isEmpty())
        m_doc->choisir(dernier);
}

void Fenetre::reglagesComposition(bool nouvelle)
{
    nouvelle = nouvelle || !m_doc->comp(); // projet fermé : on commence par en créer une
    Composition base = nouvelle || !m_doc->comp() ? Composition() : *m_doc->comp();
    if (nouvelle) {
        base.id = nouvelId("comp");
        base.nom = tr("Composition %1").arg(m_doc->projet.compositions.size() + 1);
        if (const Composition *c = m_doc->comp()) {
            base.largeur = c->largeur;
            base.hauteur = c->hauteur;
            base.ips = c->ips;
        }
        if (QSettings().value("composition/transparente", false).toBool())   // comme la dernière fois
            base.fond = Qt::transparent;
    }
    QDialog d(this);
    d.setWindowTitle(nouvelle ? tr("Nouvelle composition") : tr("Réglages de la composition"));
    auto *f = new QFormLayout(&d);
    auto *nom = new QLineEdit(base.nom);
    auto *modele = new QComboBox;
    struct Mod { QString nom; int w, h; };
    const QList<Mod> modeles = {{tr("Personnalisée"), 0, 0},
                                {tr("HD 1080p (1920 × 1080)"), 1920, 1080},
                                {tr("4K UHD (3840 × 2160)"), 3840, 2160},
                                {tr("HD 720p (1280 × 720)"), 1280, 720},
                                {tr("Vertical réseaux sociaux (1080 × 1920)"), 1080, 1920},
                                {tr("Carré (1080 × 1080)"), 1080, 1080},
                                {tr("Portrait 4:5 (1080 × 1350)"), 1080, 1350}};
    for (const Mod &m : modeles)
        modele->addItem(m.nom);
    auto *largeur = new QSpinBox, *hauteur = new QSpinBox;
    for (auto *s : {largeur, hauteur}) {
        s->setRange(16, 16384);
        s->setSuffix(QStringLiteral(" px"));
    }
    largeur->setValue(base.largeur);
    hauteur->setValue(base.hauteur);
    for (int i = 1; i < modeles.size(); ++i)
        if (modeles[i].w == base.largeur && modeles[i].h == base.hauteur)
            modele->setCurrentIndex(i);
    connect(modele, &QComboBox::currentIndexChanged, &d, [=](int i) {
        if (i > 0) {
            largeur->setValue(modeles[i].w);
            hauteur->setValue(modeles[i].h);
        }
    });
    auto *ips = new QComboBox;
    ips->setEditable(true);
    for (const QString &x : {"23.976", "24", "25", "29.97", "30", "50", "59.94", "60"})
        ips->addItem(x);
    ips->setCurrentText(QString::number(base.ips));
    auto *duree = new QDoubleSpinBox;
    duree->setRange(0.1, 36000);
    duree->setSingleStep(0.1); // flèches et molette : 0,5 s possible sans taper le nombre
    duree->setAccelerated(true);
    duree->setSuffix(tr(" s"));
    duree->setValue(base.duree);
    auto *transparente = new QCheckBox(tr("Fond transparent"));
    transparente->setObjectName(QStringLiteral("fond_transparent"));
    transparente->setChecked(base.fond.alpha() == 0);
    transparente->setToolTip(tr("Un damier montre ce qui est vide. Posée dans une autre composition ou exportée dans un format "
                                "qui garde la transparence, on voit ce qu'il y a derrière ; dans les autres formats, le fond devient noir."));
    QColor fond = transparente->isChecked() ? QColor(Qt::black) : base.fond;
    auto *bFond = new QPushButton(fond.name());
    connect(bFond, &QPushButton::clicked, &d, [&] {
        const QColor c = QColorDialog::getColor(fond, &d, tr("Couleur de fond"));
        if (c.isValid()) {
            fond = c;
            bFond->setText(c.name());
        }
    });
    f->addRow(tr("Nom"), nom);
    f->addRow(tr("Format"), modele);
    f->addRow(tr("Largeur"), largeur);
    f->addRow(tr("Hauteur"), hauteur);
    f->addRow(tr("Images par seconde"), ips);
    f->addRow(tr("Durée"), duree);
    f->addRow(tr("Fond"), bFond);
    f->addRow(QString(), transparente);
    bFond->setEnabled(!transparente->isChecked());
    connect(transparente, &QCheckBox::toggled, bFond, &QWidget::setDisabled);
    auto *prof = new QComboBox;
    prof->addItem(tr("8 bits"), 8);
    prof->addItem(tr("16 bits (dégradés sans marches)"), 16);
    prof->addItem(tr("32 bits flottant (lumières au-delà du blanc, OpenEXR)"), 32);
    prof->setCurrentIndex(base.profondeur >= 32 ? 2 : base.profondeur >= 16 ? 1 : 0);
    prof->setToolTip(tr("Précision des couleurs pour dessiner et mélanger les calques. Plus de bits : plus juste, mais "
                        "plus lent et plus de mémoire. Les effets travaillent toujours en 8 bits."));
    f->addRow(tr("Couleurs"), prof);
    auto *protDebut = new QDoubleSpinBox, *protFin = new QDoubleSpinBox;
    for (auto *s : {protDebut, protFin}) {
        s->setRange(0, 36000);
        s->setDecimals(2);
        s->setSingleStep(0.1);
        s->setAccelerated(true);
        s->setSuffix(tr(" s"));
        s->setToolTip(tr("Quand la composition est posée plus longue ou plus courte (dans une autre composition ou "
                         "dans Pixane Video), le début et la fin gardent leur vitesse : seul le milieu s'étire"));
    }
    protDebut->setValue(base.protege_debut);
    protFin->setValue(base.protege_fin);
    f->addRow(tr("Début protégé"), protDebut);
    f->addRow(tr("Fin protégée"), protFin);
    auto *publiees = new QListWidget;
    for (const Publiee &p : base.publiees) {
        const Calque *k = base.calque(p.calque);
        auto *it = new QListWidgetItem(p.nom + (k ? QStringLiteral("  (") + k->nom + QLatin1Char(')') : QString()));
        it->setFlags(it->flags() | Qt::ItemIsEditable);
        it->setData(Qt::UserRole, p.nom);
        publiees->addItem(it);
    }
    publiees->setMaximumHeight(publiees->fontMetrics().height() * 7);
    publiees->setToolTip(tr("Double-clic : renommer. Pour en ajouter : bouton « Publier une valeur » d'un calque"));
    auto *retirer = new QPushButton(tr("Retirer"));
    connect(retirer, &QPushButton::clicked, &d, [publiees] { delete publiees->currentItem(); });
    if (!nouvelle) {
        f->addRow(tr("Valeurs publiées"), publiees);
        f->addRow(QString(), retirer);
    }
    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    f->addRow(boutons);
    connect(boutons, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(boutons, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    if (d.exec() != QDialog::Accepted)
        return;
    base.nom = nom->text().trimmed().isEmpty() ? base.nom : nom->text().trimmed();
    base.largeur = largeur->value();
    base.hauteur = hauteur->value();
    if (const double v = ips->currentText().replace(',', '.').toDouble(); std::isfinite(v) && v > 0)   // « nan » se lit comme un nombre
        base.ips = std::clamp(v, 1.0, 240.0);
    base.duree = duree->value();
    base.fond = transparente->isChecked() ? QColor(Qt::transparent) : fond;
    if (nouvelle)
        QSettings().setValue("composition/transparente", transparente->isChecked());
    base.profondeur = prof->currentData().toInt();
    base.protege_debut = protDebut->value();
    base.protege_fin = protFin->value();
    if (!nouvelle) {
        // valeurs publiées gardées (renommées) ; les calques qui les règlent suivent le nouveau nom
        QVector<Publiee> gardees;
        QHash<QString, QString> renomme;
        for (int i = 0; i < publiees->count(); ++i) {
            const QString ancien = publiees->item(i)->data(Qt::UserRole).toString();
            QString nouveau = publiees->item(i)->text().trimmed();
            nouveau = nouveau.section(QStringLiteral("  ("), 0, 0).trimmed();
            for (const Publiee &p : base.publiees)
                if (p.nom == ancien) {
                    Publiee q = p;
                    if (!nouveau.isEmpty())
                        q.nom = nouveau;
                    renomme.insert(ancien, q.nom);
                    gardees.append(q);
                }
        }
        base.publiees = gardees;
        m_doc->modifier(tr("Réglages de la composition"), [&](Projet &p) {
            for (Composition &c : p.compositions)
                for (Calque &k : c.calques)
                    if (k.genre == Genre::Composition && k.fichier == base.id && !k.reglages.isEmpty()) {
                        QJsonObject r;
                        for (auto it = k.reglages.begin(); it != k.reglages.end(); ++it)
                            if (renomme.contains(it.key()))
                                r[renomme[it.key()]] = it.value();
                        k.reglages = r;
                    }
            if (Composition *c = p.composition(base.id))
                *c = base;
        });
        m_doc->allerA(std::min(m_doc->temps(), base.duree));
        return;
    }
    m_doc->modifier(nouvelle ? tr("Nouvelle composition") : tr("Réglages de la composition"), [&](Projet &p) {
        if (nouvelle) {
            p.compositions.append(base);
            p.active = base.id;
        } else if (Composition *c = p.composition(base.id)) {
            *c = base;
        }
    });
    m_doc->allerA(std::min(m_doc->temps(), base.duree));
}

void Fenetre::supprimerSelection()
{
    if (m_projet->arbre()->hasFocus())
        return m_projet->arbre()->supprimer();
    supprimerClesOuCalques();
}

void Fenetre::supprimerClesOuCalques()
{
    if (!m_doc->clesChoisies.isEmpty()) {
        auto choisies = m_doc->clesChoisies;
        m_doc->clesChoisies.clear();
        m_doc->modifier(tr("Supprimer des images clés"), [&](Projet &p) {
            Composition *cc = p.composition(p.active);
            std::sort(choisies.begin(), choisies.end(), [](const auto &a, const auto &b) { return a.indice > b.indice; });
            for (const auto &ch : choisies)
                if (const int i = cc->indice(ch.calque); i >= 0)
                    if (Propriete *pr = trouverPropriete(cc->calques[i], ch.prop); pr && ch.indice < pr->cles.size()) {
                        if (pr->cles.size() == 1)
                            pr->valeur = pr->cles[0].valeur;
                        pr->cles.removeAt(ch.indice);
                    }
        });
        return;
    }
    const QStringList ids = m_doc->choisis();
    if (ids.isEmpty())
        return;
    m_doc->modifier(ids.size() > 1 ? tr("Supprimer les calques") : tr("Supprimer le calque"), [&](Projet &p) {
        Composition *cc = p.composition(p.active);
        cc->calques.erase(std::remove_if(cc->calques.begin(), cc->calques.end(),
                                         [&](const Calque &k) { return ids.contains(k.id); }),
                          cc->calques.end());
        for (Calque &k : cc->calques)
            if (ids.contains(k.parent))
                k.parent.clear();
    });
    m_doc->choisir({});
}

// Ctrl+C : les images clés choisies, sinon les calques choisis
void Fenetre::copier()
{
    const Composition *c = m_doc->comp();
    if (!c)
        return;
    if (!m_doc->clesChoisies.isEmpty()) {
        m_clesCopiees = copierCles(*c, m_doc->clesChoisies);
        m_calquesCopies.clear();
        statusBar()->showMessage(tr("%n image(s) clé(s) copiée(s).", nullptr, int(m_clesCopiees.size())), 4000);
        return;
    }
    m_calquesCopies.clear();
    for (const Calque &k : c->calques)
        if (m_doc->choisis().contains(k.id))
            m_calquesCopies.append(k);
    if (!m_calquesCopies.isEmpty())
        m_clesCopiees.clear();
    statusBar()->showMessage(tr("%n calque(s) copié(s).", nullptr, int(m_calquesCopies.size())), 4000);
}

// Ctrl+V : les clés à la tête de lecture (sur le calque choisi si elles venaient d'un seul calque), ou les calques
void Fenetre::coller(bool aLaTete)
{
    if (!m_doc->comp())
        return;
    const double t = m_doc->temps();
    if (!m_clesCopiees.isEmpty()) {
        const QString cible = m_doc->choisi();
        QVector<RefCle> poses;
        m_doc->modifier(tr("Coller des images clés"), [&](Projet &p) {
            poses = collerCles(*p.composition(p.active), m_clesCopiees, t, cible);
        });
        m_doc->clesChoisies = poses;
        emit m_doc->selectionChange();
        if (poses.isEmpty())
            statusBar()->showMessage(tr("Rien à coller ici : ce calque n'a pas ces propriétés."), 6000);
        return;
    }
    if (m_calquesCopies.isEmpty())
        return;
    QStringList nouveaux;
    m_doc->modifier(tr("Coller des calques"), [&](Projet &p) {
        Composition *cc = p.composition(p.active);
        int ou = 0;
        if (const int i = cc->indice(m_doc->choisi()); i >= 0)
            ou = i;
        double tot = 1e18;                               // à la tête de lecture : le premier y commence
        for (const Calque &k : std::as_const(m_calquesCopies))
            tot = std::min(tot, k.entree);
        // nouveaux identifiants ; les parents copiés ensemble restent liés entre eux
        QMap<QString, QString> ids;
        for (const Calque &k : m_calquesCopies)
            ids[k.id] = nouvelId("c");
        for (int n = m_calquesCopies.size() - 1; n >= 0; --n) {
            Calque k = m_calquesCopies[n];
            if (aLaTete)
                decalerCalque(k, t - tot);
            k.id = ids[k.id];
            if (ids.contains(k.parent))
                k.parent = ids[k.parent];
            else if (!k.parent.isEmpty() && cc->indice(k.parent) < 0)
                k.parent.clear();
            cc->calques.insert(ou, k);
            nouveaux.prepend(k.id);
        }
    });
    m_props->oublierNouveaux();
    if (!nouveaux.isEmpty())
        m_doc->choisir(nouveaux.first());
}

// Alt+← / Alt+→ : tête de lecture sur la clé précédente / suivante (des calques choisis, sinon de tous)
void Fenetre::animationPrete(int n)
{
    const QStringList ids = m_doc->choisis();
    if (ids.isEmpty()) {
        statusBar()->showMessage(tr("Choisissez d'abord un ou plusieurs calques."), 5000);
        return;
    }
    const double duree = QSettings().value("animations/duree", 0.6).toDouble();
    const double t = m_doc->temps();
    int nb = 0;
    m_doc->modifier(QCoreApplication::translate("motion", animationsPretes()[n].nom), [&](Projet &p) {
        Composition *c = p.composition(p.active);
        for (const QString &id : ids)
            if (const int i = c->indice(id); i >= 0)
                nb += appliquerAnimationPrete(c->calques[i], *c, n, duree, t);
    });
    m_doc->finGeste();
    statusBar()->showMessage(nb ? tr("Animation posée sur %n calque(s) : images clés modifiables dans la ligne de temps.", nullptr, nb)
                                : tr("Ces calques ne s'animent pas ainsi (son, caméra, lumière)."), 6000);
}

void Fenetre::ajouterMarqueur(bool surCalque)
{
    const Composition *c = m_doc->comp();
    if (!c)
        return;
    const double t = c->image(m_doc->temps()) / c->ips;
    const double e = 0.5 / c->ips;
    if (surCalque) {
        const Calque *k = m_doc->calqueChoisi();
        if (!k) {
            statusBar()->showMessage(tr("Choisissez d'abord un calque."), 5000);
            return;
        }
        const QString id = k->id;
        for (int i = 0; i < k->marqueurs.size(); ++i)
            if (std::abs(k->debut + k->marqueurs[i].temps - t) < e) {   // déjà un marqueur ici : le régler
                Marqueur mq = k->marqueurs[i];
                bool supprimer = false;
                if (editerMarqueur(this, mq, supprimer))
                    m_doc->modifier(tr("Modifier un marqueur"), [&](Projet &p) {
                        Composition *cc = p.composition(p.active);
                        Calque &q = cc->calques[cc->indice(id)];
                        if (supprimer)
                            q.marqueurs.removeAt(i);
                        else
                            q.marqueurs[i] = mq;
                    });
                m_doc->finGeste();
                return;
            }
        m_doc->modifier(tr("Ajouter un marqueur"), [&](Projet &p) {
            Composition *cc = p.composition(p.active);
            Calque &q = cc->calques[cc->indice(id)];
            Marqueur mq;
            mq.temps = t - q.debut;
            mq.couleur = QColor(80, 200, 255);
            q.marqueurs.append(mq);
        });
    } else {
        for (int i = 0; i < c->marqueurs.size(); ++i)
            if (std::abs(c->marqueurs[i].temps - t) < e) {
                Marqueur mq = c->marqueurs[i];
                bool supprimer = false;
                if (editerMarqueur(this, mq, supprimer))
                    m_doc->modifier(tr("Modifier un marqueur"), [&](Projet &p) {
                        if (supprimer)
                            p.composition(p.active)->marqueurs.removeAt(i);
                        else
                            p.composition(p.active)->marqueurs[i] = mq;
                    });
                m_doc->finGeste();
                return;
            }
        m_doc->modifier(tr("Ajouter un marqueur"), [&](Projet &p) {
            Marqueur mq;
            mq.temps = t;
            p.composition(p.active)->marqueurs.append(mq);
        });
    }
    m_doc->finGeste();
    statusBar()->showMessage(tr("Marqueur ajouté (double-clic dessus : nom, durée, couleur)."), 5000);
}

void Fenetre::allerMarqueur(int sens)
{
    const Composition *c = m_doc->comp();
    if (!c)
        return;
    const double t = m_doc->temps(), e = 0.5 / c->ips;
    QVector<double> temps;
    for (const Marqueur &m : c->marqueurs)
        temps << m.temps;
    for (const QString &id : m_doc->choisis())
        if (const Calque *k = c->calque(id))
            for (const Marqueur &m : k->marqueurs)
                temps << k->debut + m.temps;
    double cible = -1;
    for (const double x : temps)
        if (sens < 0 ? x < t - e : x > t + e)
            if (cible < 0 || (sens < 0 ? x > cible : x < cible))
                cible = x;
    if (cible >= 0)
        m_doc->allerA(cible);
}

void Fenetre::zoneTravail(int quoi)
{
    const Composition *c = m_doc->comp();
    if (!c)
        return;
    const double t = std::clamp(c->image(m_doc->temps()) / c->ips, 0.0, c->duree);
    if (quoi == 3) {
        if (!c->aZone()) {
            statusBar()->showMessage(tr("Posez d'abord une zone de travail (touches B et N)."), 5000);
            return;
        }
        const double a = c->debutZone(), b = c->finZone();
        m_doc->modifier(tr("Raccourcir la composition à la zone de travail"), [&](Projet &p) {
            Composition *cc = p.composition(p.active);
            decalerComposition(*cc, -a);
            cc->duree = b - a;
            cc->zone_debut = cc->zone_fin = 0;
        });
        m_doc->finGeste();
        m_doc->allerA(std::max(0.0, m_doc->temps() - a));
        return;
    }
    m_doc->modifier(tr("Zone de travail"), [&](Projet &p) {
        Composition *cc = p.composition(p.active);
        const double a = cc->debutZone(), b = cc->finZone();
        if (quoi == 0) {
            cc->zone_debut = std::min(t, b - 1.0 / cc->ips);
            cc->zone_fin = b;
        } else if (quoi == 1) {
            cc->zone_debut = a;
            cc->zone_fin = std::max(t, a + 1.0 / cc->ips);
        } else {
            cc->zone_debut = cc->zone_fin = 0;
        }
    });
    m_doc->finGeste();
}

void Fenetre::allerCle(int sens)
{
    const Composition *c = m_doc->comp();
    if (!c)
        return;
    const QVector<double> l = tempsDesCles(*c, m_doc->choisis());
    const double t = m_doc->temps(), eps = 0.5 / c->ips;
    if (sens > 0) {
        for (double x : l)
            if (x > t + eps)
                return m_doc->allerA(x);
    } else {
        for (int i = l.size() - 1; i >= 0; --i)
            if (l[i] < t - eps)
                return m_doc->allerA(l[i]);
    }
}

// détourage par l'IA d'un calque vidéo
void Fenetre::detourer(const QString &idCalque, bool enlever)
{
    const Composition *c = m_doc->comp();
    const Calque *k = c ? c->calque(idCalque) : nullptr;
    if (!k || k->genre != Genre::Video) {
        QMessageBox::information(this, enlever ? tr("Enlever un élément de la vidéo (IA)") : tr("Détourer un élément de la vidéo (IA)"),
                                 tr("Choisissez d'abord un calque vidéo, et placez la tête de lecture sur une image où l'élément se voit bien."));
        return;
    }
    DialogueDetourage(m_doc, idCalque, enlever, this).exec();
}

void Fenetre::dupliquerCalque()
{
    const QStringList ids = m_doc->choisis();
    if (ids.isEmpty())
        return;
    QStringList nouveaux;
    m_doc->modifier(tr("Dupliquer"), [&](Projet &p) {
        Composition *cc = p.composition(p.active);
        for (int i = cc->calques.size() - 1; i >= 0; --i)
            if (ids.contains(cc->calques[i].id)) {
                Calque k = cc->calques[i];
                k.id = nouvelId("c");
                k.nom += tr(" (copie)");
                cc->calques.insert(i, k);
                nouveaux << k.id;
            }
    });
    m_props->oublierNouveaux();
    if (!nouveaux.isEmpty())
        m_doc->choisir(nouveaux.first());
}

void Fenetre::scinderCalque()
{
    const QString id = m_doc->choisi();
    const double t = m_doc->temps();
    const Calque *k = m_doc->calqueChoisi();
    if (!k || t <= k->entree || t >= k->sortie)
        return;
    m_doc->modifier(tr("Couper le calque"), [&](Projet &p) {
        Composition *cc = p.composition(p.active);
        const int i = cc->indice(id);
        Calque deux = cc->calques[i];
        deux.id = nouvelId("c");
        deux.entree = t;
        cc->calques[i].sortie = t;
        cc->calques.insert(i, deux);
    });
    m_props->oublierNouveaux();
}

void Fenetre::precomposer()
{
    const QStringList ids = m_doc->choisis();
    const Composition *c = m_doc->comp();
    if (ids.isEmpty() || !c)
        return;
    Composition nouvelle;
    nouvelle.id = nouvelId("comp");
    nouvelle.nom = tr("Précomposition %1").arg(m_doc->projet.compositions.size());
    nouvelle.largeur = c->largeur;
    nouvelle.hauteur = c->hauteur;
    nouvelle.ips = c->ips;
    nouvelle.duree = c->duree;
    nouvelle.fond = Qt::transparent;
    Calque lien = motion::nouveauCalque(Genre::Composition, *c);
    lien.fichier = nouvelle.id;
    lien.nom = nouvelle.nom;
    lien.ancrage.valeur = {c->largeur / 2.0, c->hauteur / 2.0};
    m_doc->modifier(tr("Précomposer"), [&](Projet &p) {
        Composition *cc = p.composition(p.active);
        int place = -1;
        for (int i = 0; i < cc->calques.size();)
            if (ids.contains(cc->calques[i].id)) {
                if (place < 0)
                    place = i;
                nouvelle.calques.append(cc->calques.takeAt(i));
            } else {
                ++i;
            }
        cc->calques.insert(std::max(0, place), lien);
        p.compositions.append(nouvelle);
    });
    m_doc->choisir(lien.id);
}

void Fenetre::vueSchema()
{
    if (!m_schema) {
        m_schema = new QDialog(this);
        m_schema->setWindowTitle(tr("Schéma des liens"));
        auto *l = new QVBoxLayout(m_schema);
        l->setContentsMargins(0, 0, 0, 0);
        l->addWidget(new VueSchema(m_doc, m_schema));
    }
    m_schema->show();
    m_schema->raise();
    m_schema->activateWindow();
}

void Fenetre::graphiqueDonnees()
{
    const Composition *c = m_doc->comp();
    if (!c)
        return;
    const QString fic = QFileDialog::getOpenFileName(this, tr("Graphique à barres"), {}, tr("Tableaux CSV (*.csv *.txt *.tsv)"));
    if (fic.isEmpty())
        return;
    QStringList cols;
    QVector<QStringList> lignes;
    if (!lireCsv(fic, cols, lignes) || cols.size() < 2 || lignes.isEmpty()) {
        QMessageBox::warning(this, tr("Graphique à barres"),
                             tr("Il faut un tableau CSV avec au moins deux colonnes : les noms, puis les valeurs."));
        return;
    }
    bool ok = false;
    const QString cNom = QInputDialog::getItem(this, tr("Graphique à barres"), tr("Colonne des noms"), cols, 0, false, &ok);
    if (!ok)
        return;
    const QString cVal = QInputDialog::getItem(this, tr("Graphique à barres"), tr("Colonne des valeurs"), cols,
                                               std::min(1, int(cols.size()) - 1), false, &ok);
    if (!ok)
        return;
    const int in = int(cols.indexOf(cNom)), iv = int(cols.indexOf(cVal));
    QStringList noms;
    QVector<double> valeurs;
    for (const QStringList &l : lignes.mid(0, 60)) {
        QString v = l.value(iv).trimmed();
        v.remove(QRegularExpression(QStringLiteral(R"([^\d,.\-])")));
        if (v.count(',') == 1 && !v.contains('.'))
            v.replace(',', '.');
        else
            v.remove(',');
        bool nb = false;
        const double x = v.toDouble(&nb);
        if (!nb)
            continue;
        noms << l.value(in).trimmed();
        valeurs << x;
    }
    if (noms.isEmpty()) {
        QMessageBox::warning(this, tr("Graphique à barres"), tr("Pas de nombres dans la colonne « %1 ».").arg(cVal));
        return;
    }
    const double tl = m_doc->temps();
    Composition g = graphiqueBarres(*c, noms, valeurs, tl < c->duree ? tl : 0);
    g.nom = tr("Graphique : %1").arg(QFileInfo(fic).completeBaseName());
    Calque lien = motion::nouveauCalque(Genre::Composition, *c);
    lien.fichier = g.id;
    lien.nom = g.nom;
    lien.ancrage.valeur = {c->largeur / 2.0, c->hauteur / 2.0};
    m_doc->modifier(tr("Graphique à barres"), [&](Projet &p) {
        p.compositions.append(g);
        if (Composition *cc = p.composition(p.active))
            cc->calques.prepend(lien);
    });
    m_doc->choisir(lien.id);
}

void Fenetre::trouverRythme()
{
    const Calque *k = m_doc->calqueChoisi();
    if (!k || k->fichier.isEmpty() || (k->genre != Genre::Son && k->genre != Genre::Video)) {
        QMessageBox::information(this, tr("Trouver le rythme de la musique"),
                                 tr("Choisissez d'abord le calque de la musique (un son ou une vidéo avec du son)."));
        return;
    }
    const Calque musique = *k;
    QProgressDialog avance(tr("Écoute de la musique…"), tr("Arrêter"), 0, 100, this);
    avance.setWindowModality(Qt::WindowModal);
    avance.setMinimumDuration(300);
    const rythme::Resultat r = rythme::analyser(musique.fichier, 0, 0, [&](int v) {
        avance.setValue(v);
        QCoreApplication::processEvents();
        return !avance.wasCanceled();
    });
    avance.close();
    if (!r.valide) {
        QMessageBox::information(this, tr("Trouver le rythme de la musique"), tr("Pas de rythme trouvé dans ce son."));
        return;
    }
    // temps du fichier -> temps de la composition (vitesse du calque comprise), dans la partie visible
    QVector<double> temps;
    const double v = std::max(1e-6, musique.vitesse / 100.0);
    for (double ts : r.temps) {
        const double t = musique.debut + ts / v;
        if (t >= musique.entree - 1e-6 && t < musique.sortie)
            temps << t;
    }
    m_doc->modifier(tr("Trouver le rythme"), [&](Projet &p) {
        if (Composition *cc = p.composition(p.active)) {
            cc->temps_rythme = temps;
            cc->bpm = r.bpm;
            majRythme(*cc);
        }
    });
    statusBar()->showMessage(tr("%1 temps trouvés, %2 battements par minute. Animation > Caler les images clés choisies "
                                "sur les temps ; Comportements > Battre au rythme de la musique.")
                                 .arg(temps.size()).arg(r.bpm, 0, 'f', 1), 12000);
}

void Fenetre::ajouterCleIci()
{
    const QString id = m_doc->choisi();
    if (id.isEmpty())
        return;
    const double t = m_doc->temps();
    m_doc->modifier(tr("Ajouter une image clé"), [&](Projet &p) {
        Composition *cc = p.composition(p.active);
        Calque &k = cc->calques[cc->indice(id)];
        bool une = false;
        for (Propriete *pr : k.proprietes())
            if (pr->animee()) {
                pr->ajouterCle(t, pr->brut(t));
                une = true;
            }
        if (!une)                            // rien d'animé : on commence par la position
            k.position.ajouterCle(t, k.position.valeur);
    });
}

bool Fenetre::confirmerFermeture()
{
    if (!m_doc->modifie())
        return true;
    const auto r = QMessageBox::question(this, QStringLiteral("Pixane Motion"),
                                         tr("Le projet a été modifié. L'enregistrer avant de continuer ?"),
                                         QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    if (r == QMessageBox::Cancel)
        return false;
    if (r == QMessageBox::Save) {
        enregistrer();
        return !m_doc->modifie();
    }
    return true;
}

void Fenetre::enregistrer()
{
    if (m_doc->chemin.isEmpty()) {
        const QString f = QFileDialog::getSaveFileName(this, tr("Enregistrer le projet"),
                                                       dossiers::projets(),
                                                       tr("Projet Pixane Motion (*.pixmot)"));
        if (!f.isEmpty())
            enregistrerSous(f);
        return;
    }
    enregistrerSous(m_doc->chemin);
}

bool Fenetre::enregistrerSous(const QString &chemin)
{
    jb::ecrire(jb::Partie::Projet, jb::Niveau::Info, "enregistrer le %s", jb::pseudonyme("projet", chemin.toLower().toStdString()).c_str());
    QString erreur;
    if (!m_doc->enregistrer(chemin, &erreur)) {
        QMessageBox::warning(this, QStringLiteral("Pixane Motion"), erreur);
        return false;
    }
    QSettings().setValue("dossier_projets", QFileInfo(chemin).absolutePath());
    QFile::remove(fichierAuto());       // tout est enregistré
    ajouterRecent(chemin);
    majTitre();
    statusBar()->showMessage(tr("Projet enregistré : %1").arg(QFileInfo(chemin).fileName()), 4000);
    return true;
}

void Fenetre::ouvrir()
{
    if (!confirmerFermeture())
        return;
    const QString f = QFileDialog::getOpenFileName(this, tr("Ouvrir un projet"),
                                                   dossiers::projets(),
                                                   tr("Projet Pixane Motion (*.pixmot)"));
    if (!f.isEmpty())
        ouvrirFichier(f);
}

bool Fenetre::ouvrirFichier(const QString &chemin)
{
    jb::ecrire(jb::Partie::Projet, jb::Niveau::Info, "ouvrir le %s", jb::pseudonyme("projet", chemin.toLower().toStdString()).c_str());
    QString erreur;
    if (!m_doc->ouvrir(chemin, &erreur)) {
        QMessageBox::warning(this, QStringLiteral("Pixane Motion"), erreur);
        return false;
    }
    if (!erreur.isEmpty())
        QMessageBox::information(this, QStringLiteral("Pixane Motion"), erreur);
    for (const motion::Media &m : m_doc->projet.medias)    // son prêt avant la première lecture
        if (m.audio)
            motion::prechaufferSon(m.fichier);
    m_vue->ajuster();
    m_ligne->toutVoir();
    ajouterRecent(chemin);
    if (const int n = int(fichiersManquants(m_doc->projet).size()); n && qEnvironmentVariableIsEmpty("PIXANE_CAPTURE") && qEnvironmentVariableIsEmpty("PIXANE_TUTO"))
        QMessageBox::information(this, QStringLiteral("Pixane Motion"),
                                 tr("%n fichier(s) de ce projet ne sont plus à leur place (en rouge dans PROJET).\nDouble-cliquez dessus pour montrer où ils "
                                    "sont : ceux du même dossier seront retrouvés en même temps.", nullptr, n));
    majTitre();
    return true;
}

void Fenetre::demarrerAvec(const QStringList &fichiers)
{
    // sauvegarde automatique toutes les 1, 2, 5 ou 10 minutes (Préférences), si le projet a changé
    m_autoSauvegarde = new QTimer(this);
    connect(m_autoSauvegarde, &QTimer::timeout, this, &Fenetre::sauvegardeAuto);
    reglerSauvegardeAuto();
    // exportations pas finies de la dernière fois (coupure, ou « les finir plus tard »)
    const bool essaiFile = qEnvironmentVariableIntValue("PIXANE_ESSAI_REPRENDRE") > 0;
    if (qEnvironmentVariableIsEmpty("PIXANE_CAPTURE") || essaiFile)
        QTimer::singleShot(600, this, [this, essaiFile] {
            const int n = FileExport::interrompues();
            if (!n)
                return;
            const bool oui = essaiFile || QMessageBox::question(this, QStringLiteral("Pixane Motion"),
                                 tr("Exportations pas finies la dernière fois : %1.\nLes remettre dans la file ?").arg(n),
                                 QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes) == QMessageBox::Yes;
            m_file->reprendreInterrompues(oui);
            if (oui)
                montrerFile();
        });
    // Pixane Motion ne s'est pas fermé normalement : proposer la sauvegarde automatique
    const QString autoSauve = fichierAuto();
    if (qEnvironmentVariableIsSet("PIXANE_TUTO"))   // tutoriel rejoué après un arrêt forcé : ne rien proposer
        QFile::remove(autoSauve);
    const bool essaiOui = qEnvironmentVariableIntValue("PIXANE_ESSAI_RECUPERER") > 0;   // essais : « Oui » d'office
    if (QFileInfo::exists(autoSauve) && (qEnvironmentVariableIsEmpty("PIXANE_CAPTURE") || essaiOui)) {
        const QString quand = QLocale().toString(QFileInfo(autoSauve).lastModified(), QLocale::ShortFormat);
        const auto r = essaiOui ? QMessageBox::Yes : QMessageBox::question(this, QStringLiteral("Pixane Motion"),
                                             tr("Pixane Motion ne s'est pas fermé normalement.\n"
                                                "Récupérer le projet sauvegardé automatiquement (%1) ?").arg(quand),
                                             QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
        if (r == QMessageBox::Yes && recuperer(autoSauve)) {
            QStringList autres;                 // le projet récupéré passe avant un projet donné au lancement
            for (const QString &f : fichiers)
                if (!f.endsWith(QLatin1String(".pixmot"), Qt::CaseInsensitive))
                    autres << f;
            ouvrirDemande(autres);
            return;
        }
        if (r == QMessageBox::No)
            QFile::remove(autoSauve);
    }
    ouvrirDemande(fichiers);
}

QString Fenetre::fichierAuto() const
{
    return dossiers::sauvegardes() + QStringLiteral("/sauvegarde-auto.pixmot");
}

void Fenetre::reglerSauvegardeAuto()
{
    const int minutes = QSettings().value("projets/sauvegarde_minutes", 1).toInt();
    if (const int s = qEnvironmentVariableIntValue("PIXANE_ESSAI_SAUVEGARDE"); s > 0)   // essais : toutes les s secondes
        m_autoSauvegarde->start(s * 1000);
    else if (minutes > 0)
        m_autoSauvegarde->start(minutes * 60 * 1000);
    else
        m_autoSauvegarde->stop();
}

void Fenetre::sauvegardeAuto()
{
    if (!m_doc->modifie())
        return;
    QJsonObject o = m_doc->projet.versJson();
    o.insert("projet_origine", QDir::fromNativeSeparators(m_doc->chemin));   // le vrai fichier du projet
    o.insert("date", QDateTime::currentDateTime().toString(Qt::ISODate));
    QSaveFile f(fichierAuto());
    if (f.open(QIODevice::WriteOnly) && f.write(QJsonDocument(o).toJson(QJsonDocument::Compact)) > 0 && f.commit()) {
        jb::ecrire(jb::Partie::Projet, jb::Niveau::Info, "sauvegarde automatique");
        statusBar()->showMessage(tr("Sauvegarde automatique faite."), 2000);
    }
}

bool Fenetre::recuperer(const QString &fichier)
{
    QString origine;
    {
        QFile f(fichier);
        if (f.open(QIODevice::ReadOnly))
            origine = QJsonDocument::fromJson(f.readAll()).object().value("projet_origine").toString();
    }
    jb::ecrire(jb::Partie::Projet, jb::Niveau::Info, "récupérer la sauvegarde automatique (%s)", jb::pseudonyme("projet", origine.toLower().toStdString()).c_str());
    QString erreur;
    if (!m_doc->ouvrir(fichier, &erreur)) {
        QMessageBox::warning(this, QStringLiteral("Pixane Motion"), erreur);
        return false;
    }
    m_doc->chemin = QDir::toNativeSeparators(origine);   // à enregistrer : la sauvegarde n'est pas le projet
    m_doc->historique.resetClean();
    for (const motion::Media &m : m_doc->projet.medias)
        if (m.audio)
            motion::prechaufferSon(m.fichier);
    m_vue->ajuster();
    m_ligne->toutVoir();
    majTitre();
    return true;
}

void Fenetre::ajouterRecent(const QString &chemin)
{
    QSettings r;
    QStringList l = r.value("projets/recents").toStringList();
    const QString propre = QDir::fromNativeSeparators(QFileInfo(chemin).absoluteFilePath());
    l.removeAll(propre);
    l.prepend(propre);
    r.setValue("projets/recents", l.mid(0, 12));
}

void Fenetre::majRecents()
{
    m_recents->clear();
    const QStringList l = QSettings().value("projets/recents").toStringList();
    for (const QString &c : l) {
        QAction *a = m_recents->addAction(QFileInfo(c).fileName(), this, [this, c] {
            if (confirmerFermeture())
                ouvrirFichier(c);
        });
        a->setToolTip(QDir::toNativeSeparators(c));
        a->setStatusTip(QDir::toNativeSeparators(c));
        a->setEnabled(QFileInfo::exists(c));
    }
    if (l.isEmpty()) {
        m_recents->addAction(tr("(aucun)"))->setEnabled(false);
    } else {
        m_recents->addSeparator();
        m_recents->addAction(tr("Vider la liste"), this, [] { QSettings().remove("projets/recents"); });
    }
    m_recents->setToolTipsVisible(true);
}

void Fenetre::preferences()
{
    DialoguePreferences d(this);
    if (d.exec() != QDialog::Accepted)
        return;
    changerTheme(QSettings().value("affichage/theme", "auto").toString());
    const int i = m_qualite->findData(QSettings().value("apercu/qualite", 0.5).toDouble());
    if (i >= 0)
        m_qualite->setCurrentIndex(i);
    majTemps();
    m_ligne->viewport()->update();
    reglerSauvegardeAuto();
    m_assistant->majAssistant();
    if (d.redemarrage())
        QMessageBox::information(this, QStringLiteral("Pixane Motion"),
                                 tr("La langue et la taille de l'interface changeront au prochain démarrage de Pixane "
                                    "Motion."));
}

void Fenetre::ouvrirDemande(const QStringList &fichiers)
{
    for (const QString &f : fichiers)
        if (f.endsWith(QLatin1String(".pixmot"), Qt::CaseInsensitive)) {
            if (confirmerFermeture())
                ouvrirFichier(f);
        } else if (QFileInfo::exists(f)) {
            importerFichiers({f});
        }
    if (isMinimized())
        showNormal();
    raise();
    activateWindow();
}

void Fenetre::aPropos()
{
    aide::APropos d(this);
    connect(&d, &aide::APropos::guideDemande, this, [this] { guide(); });
    d.exec();
}

void Fenetre::chercherMiseAJour(bool silencieux)
{
    if (m_misesAJour)
        m_misesAJour->chercher(silencieux);
}

void Fenetre::guide(const QString &chapitre)
{
    // refaite si le thème a changé depuis (couleurs de la page)
    if (m_guide && m_guide->sombre() != theme::courantes().sombre) {
        m_guide->deleteLater();
        m_guide = nullptr;
    }
    if (!m_guide) {
        m_guide = new aide::FenetreGuide(this);
        m_guide->setAttribute(Qt::WA_DeleteOnClose);
    }
    m_guide->ouvrir(chapitre);
}

void Fenetre::keyPressEvent(QKeyEvent *e)
{
    switch (e->key()) {
    case Qt::Key_Space:
        lireOuPause();
        return;
    case Qt::Key_PageDown:
        m_doc->imageSuivante(e->modifiers() & Qt::ShiftModifier ? 10 : 1);
        return;
    case Qt::Key_PageUp:
        m_doc->imageSuivante(e->modifiers() & Qt::ShiftModifier ? -10 : -1);
        return;
    case Qt::Key_Home:
        m_doc->allerA(0);
        return;
    case Qt::Key_End:
        if (const Composition *c = m_doc->comp())
            m_doc->allerA(c->duree);
        return;
    default:
        break;
    }
    QMainWindow::keyPressEvent(e);
}

void Fenetre::closeEvent(QCloseEvent *e)
{
    if (m_extinction) {
        sauvegardeAuto();
    } else if (!confirmerFermeture()) {
        e->ignore();
        return;
    }
    if (m_file->occupe() && !m_extinction) {
        QMessageBox b(QMessageBox::Question, tr("Quitter"), tr("Des exportations ne sont pas finies."), QMessageBox::NoButton, this);
        b.setInformativeText(tr("Plus tard : elles seront proposées au prochain démarrage ; celle en cours repartira de zéro."));
        auto *garder = b.addButton(tr("Quitter, les finir plus tard"), QMessageBox::AcceptRole);
        auto *oublier = b.addButton(tr("Quitter et les abandonner"), QMessageBox::DestructiveRole);
        b.addButton(QMessageBox::Cancel);
        b.setDefaultButton(garder);
        b.exec();
        if (b.clickedButton() == garder) {
            m_file->garderPourPlusTard();
        } else if (b.clickedButton() == oublier) {
            m_file->toutArreter();
        } else {
            e->ignore();
            return;
        }
    } else {
        m_file->toutArreter();
    }
    m_minuterie->stop();
    if (m_autoSauvegarde)
        m_autoSauvegarde->stop();
    if (!m_extinction)
        QFile::remove(fichierAuto());   // fermé normalement (projet enregistré, ou abandonné à la question)
    m_son->arreter();
    retenirInterface();
    e->accept();
}

// Suivi de caméra 3D : caméra animée, points de la scène et sol, d'après le calque vidéo choisi (sur toute sa durée)
void Fenetre::suivreCamera3D()
{
    const Calque *k = m_doc->calqueChoisi();
    const Composition *c = m_doc->comp();
    if (!c || !k || k->genre != Genre::Video) {
        QMessageBox::information(this, tr("Suivre la caméra 3D"), tr("Choisissez d'abord un calque vidéo."));
        return;
    }
    const Calque video = *k;
    const double pas = 1.0 / std::max(1.0, c->ips);
    const double t0 = std::max(0.0, video.entree), t1 = std::min(video.sortie, c->duree) - pas;
    if (t1 - t0 < 6 * pas) {
        QMessageBox::information(this, tr("Suivre la caméra 3D"), tr("La vidéo est trop courte dans la composition."));
        return;
    }
    QProgressDialog avance(tr("Suivi de la caméra : points suivis dans la vidéo, puis caméra retrouvée en 3D…"), tr("Arrêter"), 0, 100, this);
    avance.setWindowModality(Qt::WindowModal);
    avance.setMinimumDuration(200);
    Rendu &rendu = m_doc->rendu;
    const CameraSuivie cs = motion::suivreCamera(
        [&](double t) { return rendu.imageVideo(video.fichier, video.tempsSource(t)); }, t0, t1, pas, {},
        [&](int fait, int total) {
            avance.setMaximum(total);
            avance.setValue(fait);
            QCoreApplication::processEvents(); // la composition reste consultable
            return !avance.wasCanceled();
        });
    avance.close();
    if (cs.interrompu)
        return;
    if (cs.poses.isEmpty()) {
        QMessageBox::warning(this, tr("Suivre la caméra 3D"), tr("La caméra n'a pas pu être retrouvée : %1").arg(cs.probleme));
        return;
    }
    QString idCam;
    m_doc->modifier(tr("Suivre la caméra 3D"), [&](Projet &p) {
        if (Composition *cc = p.composition(p.active))
            idCam = appliquerCamera(*cc, video.id, cs, 8);
    });
    const double champ = 2 * std::atan(cs.taille.width() / 2.0 / std::max(1.0, cs.focale)) * 180 / M_PI;
    QString texte = tr("Caméra retrouvée sur %1 images : écart moyen %2 pixel(s), %3 points de la scène, angle de vue %4°.")
                        .arg(cs.poses.size())
                        .arg(cs.erreur, 0, 'f', 2)
                        .arg(cs.points.size())
                        .arg(champ, 0, 'f', 1);
    if (cs.rotationSeule)
        texte += QLatin1Char('\n') + tr("La caméra ne fait que tourner sur place : les points sont posés à la même distance.");
    if (!cs.probleme.isEmpty())
        texte += QLatin1Char('\n') + cs.probleme;
    texte += QLatin1Char('\n') + tr("Pour poser un titre sur la scène : faites-en un calque 3D et choisissez comme parent "
                                    "« Sol (plan de la scène) » ou un « Point suivi ».");
    QMessageBox::information(this, tr("Suivre la caméra 3D"), texte);
}
