// Fenêtre principale : placer (aligner, répartir, ajuster, réinitialiser), renommer, étiquettes, remplacer un fichier,
// fermer le projet, dispositions des panneaux, fichiers glissés dans la fenêtre.
#include "fenetre.h"
#include "dialogue_contours.h"

#include "agencement.h"
#include "barre_options.h"
#include "document.h"
#include "icones.h"
#include "langue.h"
#include "ligne_temps.h"
#include "media.h"
#include "modele3d.h"
#include "panneau_projet.h"
#include "visionneuse.h"

#include <QComboBox>
#include <QScreen>
#include <QGuiApplication>
#include <QDockWidget>
#include <QAction>
#include <QActionGroup>
#include <QColorDialog>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QImageReader>
#include <QInputDialog>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QLocale>
#include <QMimeData>
#include <QPainter>
#include <QSettings>
#include <QStatusBar>
#include <QTimer>
#include <QToolButton>
#include <QUrl>

using namespace motion;

bool Fenetre::assurerComposition()
{
    if (m_doc->comp())
        return true;
    Composition c;
    c.id = nouvelId("comp");
    c.nom = tr("Composition 1");
    m_doc->modifier(tr("Nouvelle composition"), [&](Projet &p) {
        p.compositions.append(c);
        p.active = c.id;
    });
    return m_doc->comp();
}

bool Fenetre::lireMedia(const QString &f, Media &m, Genre &genre, QString *erreur)
{
    m = {};
    m.id = nouvelId("m");
    m.fichier = f;
    m.nom = QFileInfo(f).fileName();
    if (estObjet3D(f)) {
        struct Sablier {                 // une scène en taches se lit en quelques secondes
            Sablier() { QGuiApplication::setOverrideCursor(Qt::WaitCursor); }
            ~Sablier() { QGuiApplication::restoreOverrideCursor(); }
        } sablier;
        const auto mo = chargerModele(f);
        if (!mo->ok()) {
            if (erreur)
                *erreur = tr("Impossible de lire « %1 » : %2").arg(m.nom, mo->erreur);
            return false;
        }
        genre = Genre::Modele;
        return true;
    }
    // image fixe (lue par Qt), sinon vidéo ou son (lus par FFmpeg)
    QImageReader r(f);
    r.setAutoTransform(true);
    if (r.canRead() && r.imageCount() <= 1) {
        const QSize s = r.size().isValid() ? r.size() : r.read().size();
        if (s.isValid()) {
            m.largeur = s.width();
            m.hauteur = s.height();
            genre = Genre::Image;
            return true;
        }
    }
    const InfoMedia i = lireInfos(f);
    if (!i.ok || (i.video && (i.largeur <= 0 || i.hauteur <= 0))) {
        if (erreur)
            *erreur = tr("Impossible de lire « %1 ».").arg(m.nom);
        return false;
    }
    genre = i.video ? (i.fixe ? Genre::Image : Genre::Video) : Genre::Son;
    if (i.video) {
        m.largeur = i.largeur;
        m.hauteur = i.hauteur;
    }
    m.duree = i.duree;
    m.ips = i.ips;
    m.audio = i.audio;
    return true;
}

void Fenetre::creerMenuPlacement(QMenu *calque)
{
    calque->addSeparator();
    QAction *r = calque->addAction(tr("Renommer"), this, [this] {
        m_projet->arbre()->hasFocus() ? m_projet->arbre()->renommer() : m_ligne->renommer();
    });
    r->setShortcut(QKeySequence(Qt::Key_F2));
    QMenu *et = calque->addMenu(tr("Couleur d'étiquette"));
    const QList<QPair<QString, QColor>> couleurs = {
        {tr("Orange"), {240, 106, 42}}, {tr("Bleu"), {79, 124, 255}}, {tr("Violet"), {167, 139, 250}}, {tr("Vert"), {31, 181, 122}},
        {tr("Jaune"), {255, 201, 74}}, {tr("Rose"), {232, 54, 111}}, {tr("Turquoise"), {62, 224, 232}}, {tr("Gris"), {140, 146, 160}}};
    auto etiqueter = [this](const QColor &c) {
        const QStringList ids = m_doc->choisis();
        if (ids.isEmpty())
            return dire(tr("Choisissez d'abord un ou plusieurs calques."));
        m_doc->modifier(tr("Couleur d'étiquette"), [&](Projet &p) {
            for (Calque &k : p.composition(p.active)->calques)
                if (ids.contains(k.id))
                    k.etiquette = c;
        });
    };
    for (const auto &[nom, c] : couleurs) {
        QPixmap pm(16, 16);
        pm.fill(c);
        et->addAction(QIcon(pm), nom, this, [etiqueter, c = c] { etiqueter(c); });
    }
    et->addSeparator();
    et->addAction(tr("Autre couleur…"), this, [this, etiqueter] {
        const Calque *k = m_doc->calqueChoisi();
        const QColor c = QColorDialog::getColor(k ? k->etiquette : QColor(Qt::white), this, tr("Couleur d'étiquette"));
        if (c.isValid())
            etiqueter(c);
    });
    calque->addAction(tr("Remplacer le fichier du calque…"), this, [this] {
        const Calque *k = m_doc->calqueChoisi();
        if (!k || k->fichier.isEmpty() || k->genre == Genre::Composition)
            return dire(tr("Choisissez d'abord un calque image, vidéo, son ou objet 3D."));
        remplacerMedia(k->fichier, k->id);
    });
    calque->addSeparator();

    // aligner : sur la composition (d'office), ou les calques choisis entre eux
    QMenu *al = calque->addMenu(tr("Aligner"));
    const QList<QPair<QString, Bord>> bords = {{tr("À gauche"), Bord::Gauche}, {tr("Au milieu (en largeur)"), Bord::MilieuH},
                                               {tr("À droite"), Bord::Droite}, {tr("En haut"), Bord::Haut},
                                               {tr("Au milieu (en hauteur)"), Bord::MilieuV}, {tr("En bas"), Bord::Bas}};
    for (const auto &[nom, b] : bords) {
        if (b == Bord::Haut)
            al->addSeparator();
        al->addAction(nom, this, [this, b = b] { aligner(int(b)); });
    }
    al->addSeparator();
    QAction *centre = al->addAction(tr("Au centre exact"), this, [this] {
        aligner(int(Bord::MilieuH));
        aligner(int(Bord::MilieuV));
    });
    centre->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+E")));
    al->addSeparator();
    auto *g = new QActionGroup(al);
    const bool entre = QSettings().value("aligner/entre_calques", false).toBool();
    for (int i = 0; i < 2; ++i) {
        QAction *a = al->addAction(i ? tr("Les calques choisis entre eux") : tr("Par rapport à la composition"), this,
                                   [this, i] {
                                       QSettings().setValue("aligner/entre_calques", i == 1);
                                       for (auto *l : findChildren<QComboBox *>(QStringLiteral("aligner_sur")))
                                           l->setCurrentIndex(i);
                                   });
        a->setCheckable(true);
        a->setChecked(entre == (i == 1));
        g->addAction(a);
        connect(al, &QMenu::aboutToShow, a, [a, i] { a->setChecked(QSettings().value("aligner/entre_calques", false).toBool() == (i == 1)); });
    }
    QMenu *re = calque->addMenu(tr("Répartir"));
    re->addAction(tr("En largeur (même espace entre les calques)"), this, [this] { repartir(true); });
    re->addAction(tr("En hauteur (même espace entre les calques)"), this, [this] { repartir(false); });
    QMenu *aj = calque->addMenu(tr("Ajuster à la composition"));
    aj->addAction(tr("En entier (bandes possibles)"), this, [this] { ajusterCalque(0); });
    aj->addAction(tr("Remplir (les bords dépassent)"), this, [this] { ajusterCalque(1); });
    aj->addAction(tr("À la largeur"), this, [this] { ajusterCalque(3); });
    aj->addAction(tr("À la hauteur"), this, [this] { ajusterCalque(4); });
    aj->addAction(tr("Étirer (déforme)"), this, [this] { ajusterCalque(2); });
    QMenu *ri = calque->addMenu(tr("Réinitialiser"));
    ri->addAction(tr("Toute la transformation"), this, [this] {
        reinitialiser({"ancrage", "position", "position_z", "echelle", "rotation", "rotation_x", "rotation_y", "opacite"});
    });
    ri->addSeparator();
    for (const char *x : {"ancrage", "position", "echelle", "rotation", "opacite"})
        ri->addAction(nomPropriete(x), this, [this, x] { reinitialiser({QString::fromLatin1(x)}); });
    calque->addSeparator();
    for (int fin = 0; fin < 2; ++fin) {
        QAction *a = calque->addAction(fin ? tr("Aller à la fin du calque") : tr("Aller au début du calque"), this, [this, fin] {
            const Calque *k = m_doc->calqueChoisi();
            const Composition *c = m_doc->comp();
            if (!k || !c)
                return dire(tr("Choisissez d'abord un ou plusieurs calques."));
            m_doc->allerA(fin ? k->sortie - 1.0 / c->ips : k->entree); // la dernière image visible
        });
        a->setShortcut(QKeySequence(fin ? Qt::Key_O : Qt::Key_I));
    }
    calque->addAction(tr("Commencer le calque ici"), this, [this] { borner(false); })->setShortcut(QKeySequence(QStringLiteral("Shift+I")));
    calque->addAction(tr("Finir le calque ici"), this, [this] { borner(true); })->setShortcut(QKeySequence(QStringLiteral("Shift+O")));
    calque->addAction(tr("Amener le début du calque ici"), this, [this] { amenerCalque(false); })->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+I")));
    calque->addAction(tr("Amener la fin du calque ici"), this, [this] { amenerCalque(true); })->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+O")));
    calque->addSeparator();
    calque->addAction(tr("Tracer les contours…"), this, [this] {
        const Calque *k = m_doc->calqueChoisi();
        if (!k || k->genre == Genre::Son || k->genre == Genre::Nul || k->genre == Genre::Camera || k->genre == Genre::Lumiere ||
            k->genre == Genre::Ajustement || k->genre == Genre::Modele)
            return dire(tr("Choisissez d'abord un calque qui montre une image : dessin, logo, texte, photo ou vidéo."));
        DialogueContours(m_doc, k->id, this).exec();
    });
}

void Fenetre::dire(const QString &t, int ms) { statusBar()->showMessage(t, ms); }

void Fenetre::aligner(int bord)
{
    const QStringList ids = m_doc->choisis();
    if (ids.isEmpty())
        return dire(tr("Choisissez d'abord un ou plusieurs calques."));
    const bool entre = QSettings().value("aligner/entre_calques", false).toBool() && ids.size() > 1;
    m_doc->modifier(tr("Aligner"), [&](Projet &p) { alignerCalques(m_doc->rendu, p, ids, Bord(bord), entre, m_doc->temps()); });
    m_doc->finGeste();
}

void Fenetre::repartir(bool horizontal)
{
    const QStringList ids = m_doc->choisis();
    if (ids.size() < 3)
        return dire(tr("Choisissez au moins trois calques (Ctrl + clic)."));
    m_doc->modifier(tr("Répartir"), [&](Projet &p) { repartirCalques(m_doc->rendu, p, ids, horizontal, m_doc->temps()); });
    m_doc->finGeste();
}

void Fenetre::ajusterCalque(int comment)
{
    const QStringList ids = m_doc->choisis();
    if (ids.isEmpty())
        return dire(tr("Choisissez d'abord un ou plusieurs calques."));
    m_doc->modifier(tr("Ajuster à la composition"), [&](Projet &p) { ajusterCalques(m_doc->rendu, p, ids, Ajustement(comment), m_doc->temps()); });
    m_doc->finGeste();
}

void Fenetre::reinitialiser(const QStringList &props)
{
    const QStringList ids = m_doc->choisis();
    if (ids.isEmpty())
        return dire(tr("Choisissez d'abord un ou plusieurs calques."));
    m_doc->modifier(tr("Réinitialiser"), [&](Projet &p) {
        Composition *c = p.composition(p.active);
        for (Calque &k : c->calques)
            if (ids.contains(k.id))
                for (const QString &id : props)
                    if (const QVector<double> v = valeurOrigine(*c, k, id); !v.isEmpty())
                        if (Propriete *pr = trouverPropriete(k, id); pr && pr->brut(m_doc->temps()) != v)
                            pr->poser(m_doc->temps(), v);
    });
    m_doc->finGeste();
}

// --- fichiers

void Fenetre::remplacerMedia(const QString &ancien, const QString &idCalque)
{
    const bool perdu = !QFileInfo::exists(ancien);
    const QString f = QFileDialog::getOpenFileName(this, perdu ? tr("Retrouver « %1 »").arg(QFileInfo(ancien).fileName())
                                                               : tr("Remplacer « %1 »").arg(QFileInfo(ancien).fileName()),
                                                   perdu ? QSettings().value("dossier_import").toString() : QFileInfo(ancien).absolutePath());
    if (!f.isEmpty())
        remplacerPar(ancien, f, idCalque);
}

bool Fenetre::remplacerPar(const QString &ancien, const QString &nouveau, const QString &idCalque)
{
    Media m;
    Genre g = Genre::Image;
    QString erreur;
    if (!lireMedia(nouveau, m, g, &erreur)) {
        QMessageBox::warning(this, tr("Remplacer un fichier"), erreur);
        return false;
    }
    // même sorte de fichier : une image ou une vidéo l'une pour l'autre, un son pour un son…
    auto sorte = [](Genre x) { return x == Genre::Son ? 1 : x == Genre::Modele ? 2 : 0; };
    int utilises = 0;
    for (const Composition &c : std::as_const(m_doc->projet.compositions))
        for (const Calque &k : c.calques)
            if (k.genre != Genre::Composition && (idCalque.isEmpty() ? k.fichier == ancien : k.id == idCalque)) {
                ++utilises;
                if (sorte(k.genre) != sorte(g)) {
                    QMessageBox::warning(this, tr("Remplacer un fichier"),
                                         tr("« %1 » n'est pas de la même sorte (image ou vidéo, son, objet 3D) que « %2 ».").arg(m.nom, QFileInfo(ancien).fileName()));
                    return false;
                }
            }
    int retrouves = 0;
    m_doc->modifier(tr("Remplacer un fichier"), [&](Projet &p) {
        remplacerFichier(p, ancien, m, idCalque);
        auto genres = [&](const QString &fichier, Genre gg) { // une vidéo devenue image fixe, ou l'inverse
            for (Composition &c : p.compositions)
                for (Calque &k : c.calques)
                    if (k.fichier == fichier && (k.genre == Genre::Image || k.genre == Genre::Video) && (idCalque.isEmpty() || k.id == idCalque))
                        k.genre = gg;
        };
        if (g == Genre::Image || g == Genre::Video)
            genres(m.fichier, g);
        // fichiers perdus rangés dans le même dossier : retrouvés en même temps
        if (idCalque.isEmpty())
            for (const QString &x : fichiersManquants(p)) {
                const QString la = QFileInfo(nouveau).absoluteDir().filePath(QFileInfo(x).fileName());
                Media mx;
                Genre gx;
                if (x != ancien && QFileInfo::exists(la) && lireMedia(la, mx, gx, nullptr)) {
                    remplacerFichier(p, x, mx);
                    ++retrouves;
                }
            }
    });
    if (m.audio)
        prechaufferSon(m.fichier);
    m_doc->rendu.oublierImages();
    m_vue->oublier();
    m_vue->update();
    dire(retrouves ? tr("Fichier remplacé ; %n autre(s) fichier(s) retrouvé(s) dans le même dossier.", nullptr, retrouves)
                   : tr("Fichier remplacé (%n calque(s)).", nullptr, utilises));
    return true;
}

// une composition du projet, posée comme un calque dans la composition ouverte
void Fenetre::imbriquer(const QString &id)
{
    const Composition *c = m_doc->comp(), *x = m_doc->projet.composition(id);
    if (!c || !x)
        return;
    // jamais dans elle-même, même à travers une autre
    std::function<bool(const Composition *, int)> contient = [&](const Composition *q, int n) {
        if (!q || n > 50)
            return false;
        if (q->id == c->id)
            return true;
        return std::any_of(q->calques.cbegin(), q->calques.cend(), [&](const Calque &k) {
            return k.genre == Genre::Composition && contient(std::as_const(m_doc->projet).composition(k.fichier), n + 1);
        });
    };
    if (contient(x, 0)) {
        QMessageBox::information(this, tr("Poser une composition"), tr("Une composition ne peut pas se contenir elle-même."));
        return;
    }
    Calque k = motion::nouveauCalque(Genre::Composition, *c);
    k.fichier = id;
    k.nom = x->nom;
    k.largeur = x->largeur;
    k.hauteur = x->hauteur;
    k.ancrage.valeur = {x->largeur / 2.0, x->hauteur / 2.0};
    k.sortie = std::min(c->duree, x->duree);
    m_doc->modifier(tr("Poser une composition"), [&](Projet &p) { p.composition(p.active)->calques.prepend(k); });
    m_doc->choisir(k.id);
}

void Fenetre::compositionDepuis(const QString &fichier)
{
    const Media *trouve = m_doc->projet.media(fichier);
    if (!trouve || trouve->largeur <= 0)
        return;
    const Media m = *trouve;
    Composition c;
    c.id = nouvelId("comp");
    c.nom = QFileInfo(m.nom).completeBaseName();
    c.largeur = m.largeur + m.largeur % 2;                 // paires : exportation possible dans tous les formats
    c.hauteur = m.hauteur + m.hauteur % 2;
    if (m.ips >= 1)
        c.ips = std::min(m.ips, 240.0);
    if (m.duree > 0)
        c.duree = m.duree;
    Calque k = motion::nouveauCalque(m.duree > 0 ? Genre::Video : Genre::Image, c);
    k.fichier = m.fichier;
    k.nom = m.nom;
    k.debut = 0;
    k.largeur = m.largeur;
    k.hauteur = m.hauteur;
    k.ancrage.valeur = {m.largeur / 2.0, m.hauteur / 2.0};
    c.calques << k;
    m_doc->modifier(tr("Composition à partir d'un fichier"), [&](Projet &p) {
        p.compositions << c;
        p.active = c.id;
    });
    m_doc->allerA(0);
    m_doc->choisir(k.id);
    emit m_doc->compositionChange();
    m_ligne->toutVoir();
    dire(tr("Composition « %1 » : %2 × %3, %4 i/s.").arg(c.nom).arg(c.largeur).arg(c.hauteur).arg(QLocale().toString(c.ips, 'g', 5)));
}

void Fenetre::amenerCalque(bool fin)
{
    const QStringList ids = m_doc->choisis();
    const Composition *c = m_doc->comp();
    if (ids.isEmpty() || !c)
        return dire(tr("Choisissez d'abord un ou plusieurs calques."));
    const double t = m_doc->temps(), image = 1.0 / c->ips;
    m_doc->modifier(fin ? tr("Amener la fin du calque ici") : tr("Amener le début du calque ici"), [&](Projet &p) {
        for (Calque &k : p.composition(p.active)->calques)
            if (ids.contains(k.id) && !k.verrou)
                decalerCalque(k, fin ? t + image - k.sortie : t - k.entree);   // fin : l'image affichée est la dernière
    });
    m_doc->finGeste();
}

void Fenetre::borner(bool fin)
{
    const QStringList ids = m_doc->choisis();
    const Composition *c = m_doc->comp();
    if (ids.isEmpty() || !c)
        return dire(tr("Choisissez d'abord un ou plusieurs calques."));
    const double t = m_doc->temps(), image = 1.0 / c->ips;
    m_doc->modifier(fin ? tr("Finir le calque ici") : tr("Commencer le calque ici"), [&](Projet &p) {
        for (Calque &k : p.composition(p.active)->calques)
            if (ids.contains(k.id) && !k.verrou) {
                if (fin && t >= k.entree)                  // l'image affichée est la dernière
                    k.sortie = t + image;
                else if (!fin && t < k.sortie - image / 2)
                    k.entree = t;
            }
    });
    m_doc->finGeste();
}

void Fenetre::fermerProjet()
{
    if (!confirmerFermeture())
        return;
    if (m_minuterie->isActive())
        lireOuPause();
    m_doc->fermerProjet();
    dire(tr("Projet fermé."));
}

void Fenetre::dragEnterEvent(QDragEnterEvent *e)
{
    if (e->mimeData()->hasUrls() || e->mimeData()->hasFormat(ArbreProjet::MIME))
        e->acceptProposedAction();
}

void Fenetre::dropEvent(QDropEvent *e)
{
    QStringList fichiers, comps;
    if (e->mimeData()->hasFormat(ArbreProjet::MIME)) { // un élément de PROJET, lâché dans l'image ou la ligne de temps
        for (const QString &l : QString::fromUtf8(e->mimeData()->data(ArbreProjet::MIME)).split(QLatin1Char('\n'))) {
            const int g = l.section(QLatin1Char('\t'), 0, 0).toInt();
            const QString id = l.section(QLatin1Char('\t'), 1);
            if (g == ArbreProjet::Media)
                fichiers << id;
            else if (g == ArbreProjet::Composition)
                comps << id;
        }
        e->setDropAction(Qt::CopyAction);
        e->accept();
    } else {
        for (const QUrl &u : e->mimeData()->urls())
            if (u.isLocalFile() && QFileInfo(u.toLocalFile()).isFile())
                fichiers << u.toLocalFile();
        e->acceptProposedAction();
    }
    QMetaObject::invokeMethod(this, [this, fichiers, comps] {
        ouvrirDemande(fichiers);
        for (const QString &id : comps)
            imbriquer(id);
    }, Qt::QueuedConnection);
}

// --- aperçu calculé d'avance

void Fenetre::basculerApercuPret()
{
    ApercuPret &p = m_vue->pret();
    if (p.enCours() && !p.automatique()) {      // celui parti tout seul est remplacé par un calcul entier
        p.arreter();
        dire(tr("Calcul arrêté : les images déjà prêtes sont gardées."), 6000);
        return;
    }
    if (!m_doc->comp())
        return;
    m_vue->calculerDAvance();
    if (p.enCours() && p.total() == 0)
        dire(tr("Aperçu déjà prêt : Espace pour le lire."), 6000);
}

void Fenetre::suivreApercuPret()
{
    ApercuPret *p = &m_vue->pret();
    m_ligne->plagesPretes = [this] { return m_vue->plagesPretes(); };
    connect(p, &ApercuPret::change, this, [this, p] {
        if ((p->enCours() && !p->automatique()) != m_apercuPret->property("en_cours").toBool()) {
            const bool oui = p->enCours() && !p->automatique();
            m_apercuPret->setProperty("en_cours", oui);
            m_apercuPret->setIcon(icones::icone(oui ? "arret" : "apercu_pret"));
        }
        if (p->enCours() && p->total() > 0 && !p->automatique())
            dire(tr("Aperçu calculé d'avance : %1 images sur %2 (Maj+Espace pour arrêter)").arg(p->faites()).arg(p->total()), 2000);
        m_ligne->viewport()->update();
    });
    connect(p, &ApercuPret::fini, this, [this, p](bool complet) {
        if (p->automatique())                   // sans bruit : la barre verte suffit
            return;
        if (complet)
            dire(tr("Aperçu prêt : Espace pour le lire sans saccade."), 8000);
        else
            dire(tr("Mémoire presque pleine : %1 images prêtes sur %2. Choisissez une qualité d'aperçu plus basse ou une zone de travail plus courte.")
                     .arg(p->faites()).arg(p->total()), 15000);
    });
    connect(m_qualite, &QComboBox::currentIndexChanged, m_ligne->viewport(), qOverload<>(&QWidget::update));
}

// --- dispositions des panneaux

// place de la fenêtre et des panneaux, détachés compris : retrouvée au prochain lancement
void Fenetre::retenirInterface()
{
    QSettings().setValue("fenetre/geometrie", saveGeometry());
    QSettings().setValue("fenetre/panneaux", saveState());
}

// Panneau détaché dont le titre n'est plus sur aucun écran (deuxième écran débranché, éteint, changé de place) : ramené
// sur l'écran de la fenêtre, sinon il serait ouvert mais introuvable
void Fenetre::ramenerPanneaux()
{
    QTimer::singleShot(0, this, [this] {
        int n = 0;
        for (QDockWidget *d : findChildren<QDockWidget *>()) {
            if (!d->isFloating() || d->isHidden())
                continue;
            const QRect f = d->frameGeometry(), titre(f.x(), f.y(), f.width(), 40);
            bool visible = false;
            for (const QScreen *s : QGuiApplication::screens()) {
                const QRect v = s->availableGeometry() & titre;
                visible |= v.width() >= 80 && v.height() >= 15;
            }
            if (visible)
                continue;
            const QRect e = screen()->availableGeometry();
            d->resize(d->size().boundedTo(e.size() * 0.8));
            d->move(e.center() - QPoint(d->width() / 2, d->height() / 2) + QPoint(30, 30) * n++);
        }
        if (n)
            dire(tr("Un panneau détaché était sur un écran absent : il est revenu sur celui-ci."), 8000);
    });
}

void Fenetre::surveillerPanneaux()
{
    ramenerPanneaux();
    connect(qApp, &QGuiApplication::screenRemoved, this, [this] { QTimer::singleShot(800, this, &Fenetre::ramenerPanneaux); });
    // enregistré aussi en cours de travail : un arrêt brutal ne fait pas perdre la disposition
    auto *t = new QTimer(this);
    connect(t, &QTimer::timeout, this, [this, avant = QByteArray()]() mutable {
        if (isMinimized() || !isVisible())
            return;
        const QByteArray e = saveState() + saveGeometry();
        if (e != avant)
            retenirInterface();
        avant = e;
    });
    t->start(qEnvironmentVariableIsSet("PIXANE_ESSAI_ECRANS") ? 500 : 10000);
}

void Fenetre::poserDisposition(const QByteArray &etat)
{
    // un panneau détaché est d'abord remis : sinon Qt peut le laisser vide quand il revient en onglet
    for (QDockWidget *d : findChildren<QDockWidget *>())
        if (d->isFloating()) {
            d->setFloating(false);
            removeDockWidget(d);       // restoreState le remet : sans cela il pouvait garder sa place d'avant, hors de la fenêtre
        }
    restoreState(etat);
    m_options->seuleSurSaLigne();
    ramenerPanneaux();
}

void Fenetre::creerMenuDispositions(QMenu *affichage)
{
    m_dispositionDefaut = saveState();
    QMenu *m = affichage->addMenu(tr("Dispositions des panneaux"));
    connect(m, &QMenu::aboutToShow, this, [this, m] {
        m->clear();
        m->addAction(tr("Disposition de départ"), this, [this] { poserDisposition(m_dispositionDefaut); });
        QSettings r;
        r.beginGroup("dispositions");
        const QStringList noms = r.childKeys();
        for (const QString &n : noms)
            m->addAction(n, this, [this, n] { poserDisposition(QSettings().value("dispositions/" + n).toByteArray()); });
        m->addSeparator();
        m->addAction(tr("Enregistrer la disposition…"), this, [this] {
            bool ok = false;
            QString n = QInputDialog::getText(this, tr("Enregistrer la disposition"), tr("Nom :"), QLineEdit::Normal, {}, &ok).trimmed();
            n.replace(QLatin1Char('/'), QLatin1Char('-')).replace(QLatin1Char('\\'), QLatin1Char('-'));
            if (ok && !n.isEmpty()) {
                QSettings().setValue("dispositions/" + n, saveState());
                dire(tr("Disposition « %1 » enregistrée : Affichage > Dispositions des panneaux.").arg(n));
            }
        });
        if (!noms.isEmpty()) {
            QMenu *s = m->addMenu(tr("Supprimer une disposition"));
            for (const QString &n : noms)
                s->addAction(n, this, [n] { QSettings().remove("dispositions/" + n); });
        }
    });
    m->addAction(tr("Disposition de départ")); // le menu s'affiche (rempli à l'ouverture)
}

// commande ou sous-menu d'après son chemin français (« Calque/Aligner »)
QAction *Fenetre::commande(const QString &chemin) const
{
    QList<QAction *> l = menuBar()->actions();
    QAction *a = nullptr;
    for (const QString &nom : chemin.split(QLatin1Char('/'))) {
        a = nullptr;
        for (QAction *x : std::as_const(l))
            if (langue::francais(QString(x->text()).remove(QLatin1Char('&'))) == nom)
                a = x;
        if (!a)
            return nullptr;
        l = a->menu() ? a->menu()->actions() : QList<QAction *>();
    }
    return a;
}

void Fenetre::toutChoisir(bool memeEtiquette)
{
    const Calque *k = m_doc->calqueChoisi();
    if (!m_doc->comp() || (memeEtiquette && !k))
        return dire(tr("Choisissez d'abord un ou plusieurs calques."));
    const QColor c = k ? k->etiquette : QColor();
    QStringList ids;
    for (const Calque &x : m_doc->comp()->calques)
        if (!x.verrou && (!memeEtiquette || x.etiquette == c))
            ids.prepend(x.id);
    m_doc->choisir({});
    for (const QString &id : std::as_const(ids))
        m_doc->choisir(id, true);
}

// clic droit sur un calque de la ligne de temps
void Fenetre::menuCalque(const QPoint &p)
{
    QMenu m(this);
    if (m_doc->choisis().isEmpty()) {        // dans le vide
        for (const QString &id : {QStringLiteral("Calque/Nouveau"), QStringLiteral("Édition/Coller (images clés ou calques)"),
                                  QStringLiteral("Édition/Coller les calques à la tête de lecture"), QStringLiteral("Édition/Tout choisir"),
                                  QStringLiteral("Composition/Nouvelle composition…"), QStringLiteral("Composition/Réglages de la composition…")})
            if (QAction *a = commande(id))
                m.addAction(a);
        m.exec(p);
        return;
    }
    for (const QString &id : {QStringLiteral("Calque/Renommer"), QStringLiteral("Calque/Couleur d'étiquette"), QStringLiteral("Édition/Choisir les calques de la même étiquette"), QStringLiteral("Calque/Remplacer le fichier du calque…"),
                              QString(), QStringLiteral("Calque/Aligner"), QStringLiteral("Calque/Répartir"), QStringLiteral("Calque/Ajuster à la composition"),
                              QStringLiteral("Calque/Réinitialiser"), QString(), QStringLiteral("Édition/Dupliquer"), QStringLiteral("Édition/Couper le calque ici"),
                              QStringLiteral("Composition/Précomposer les calques choisis"), QStringLiteral("Édition/Supprimer")})
        if (id.isEmpty())
            m.addSeparator();
        else if (QAction *a = commande(id))
            m.addAction(a);
    m.exec(p);
}
