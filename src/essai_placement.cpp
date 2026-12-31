// Essais (jamais lancés sans leur variable) : PROJET, placement, repères, dispositions, fermeture, assistant IA
// (PIXANE_ESSAI_PLACEMENT=<dossier>) ; tous les textes affichés, pour contrôler la langue (PIXANE_ESSAI_TEXTES=<fichier>).
#include "agencement.h"
#include "assistant.h"
#include "dossiers.h"
#include "document.h"
#include "effets.h"
#include "fenetre.h"
#include "ligne_temps.h"
#include "panneau_projet.h"
#include "panneau_proprietes.h"
#include "pilote_assistant.h"
#include "preferences.h"
#include "visionneuse.h"

#include <QAbstractButton>
#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QElapsedTimer>
#include <QDockWidget>
#include <QDoubleSpinBox>
#include <QDropEvent>
#include <QWheelEvent>
#include <QLineEdit>
#include <QFile>
#include "carte_proprietes.h"
#include <QGroupBox>
#include <QImage>
#include <QJsonDocument>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMimeData>
#include <QMouseEvent>
#include <QScrollBar>
#include <QPushButton>
#include <QStatusBar>
#include <QTabWidget>
#include <QThread>
#include <QTimer>
#include <QToolButton>
#include <QAbstractSpinBox>
#include <QMainWindow>
#include <QUrl>

#include <cstdio>

using namespace motion;

// PIXANE_ESSAI_APERCU=<projet>|<image png> : lecture avant et après le calcul d'avance, images montrées par seconde
int Fenetre::essaiApercu(const QString &projet, const QString &image)
{
    auto attendre = [](int ms) {
        QElapsedTimer c;
        c.start();
        while (c.elapsed() < ms)
            QApplication::processEvents(QEventLoop::AllEvents, 5);
    };
    if (!ouvrirFichier(projet))
        return 1;
    m_qualite->setCurrentIndex(0);
    attendre(500);
    auto lire = [&](const char *quoi) {
        m_doc->allerA(m_doc->comp()->debutZone());
        lireOuPause();
        attendre(4000);
        const int n = m_vue->imagesMontrees();
        lireOuPause();
        std::printf("%s : %.1f images par seconde (voulu : %.0f)\n", quoi, n / 4.0, m_doc->comp()->ips);
        std::fflush(stdout);
    };
    lire("avant");
    QElapsedTimer c;
    c.start();
    basculerApercuPret();
    attendre(1500);
    grab().save(QString(image).replace(".png", "-calcul.png"));
    while (m_vue->pret().enCours())
        attendre(50);
    std::printf("calcul : %d images en %.1f s\n", m_vue->pret().faites(), c.elapsed() / 1000.0);
    lire("apres");
    grab().save(image);
    return 0;
}

int Fenetre::essaiPlacement(const QString &dossier)
{
    int erreurs = 0;
    auto verifier = [&](bool ok, const char *quoi) {
        std::printf("%s  %s\n", ok ? "OK    " : "ERREUR", quoi);
        std::fflush(stdout);
        erreurs += !ok;
    };
    auto attendre = [](int ms = 60) {
        for (int i = 0; i < ms; i += 10) {
            QApplication::processEvents();
            QThread::msleep(10);
        }
    };
    auto place = [this](const QString &id) { return placeCalque(m_doc->rendu, m_doc->projet, *m_doc->comp(), *std::as_const(*m_doc->comp()).calque(id), m_doc->temps()); };
    auto presque = [](double a, double b, double e = 1.0) { return std::abs(a - b) <= e; };
    QDir().mkpath(dossier + "/autre");
    const QString rouge = dossier + "/rouge.png", bleu = dossier + "/bleu.png";
    QImage i(200, 100, QImage::Format_RGB32);
    i.fill(Qt::red);
    i.save(rouge);
    i.fill(Qt::blue);
    i.save(bleu);

    // --- fichiers glissés dans PROJET (vrai dépôt)
    ArbreProjet *arbre = m_projet->arbre();
    const int avant = int(m_doc->comp()->calques.size());
    QMimeData mime;
    mime.setUrls({QUrl::fromLocalFile(rouge), QUrl::fromLocalFile(bleu)});
    auto deposer = [](QWidget *w, QMimeData *m) {
        const QPointF c(w->width() / 2.0, w->height() - 6.0);
        QDragEnterEvent en(c.toPoint(), Qt::CopyAction, m, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(w, &en);
        QDropEvent dr(c, Qt::CopyAction, m, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(w, &dr);
        return en.isAccepted() && dr.isAccepted();
    };
    verifier(deposer(arbre->viewport(), &mime), "dépôt accepté par PROJET");
    attendre();
    verifier(m_doc->projet.medias.size() == 2 && m_doc->comp()->calques.size() == avant, "deux fichiers dans PROJET, aucun calque");
    verifier(arbre->element("rouge.png") && arbre->element("bleu.png"), "affichés dans PROJET");
    arbre->nouveauDossier();
    attendre();
    verifier(m_doc->projet.dossiers.size() == 1, "nouveau dossier");
    if (auto *champ = arbre->findChild<QLineEdit *>()) { // le nom attend d'être écrit : Échap
        QKeyEvent k(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QApplication::sendEvent(champ, &k);
        attendre();
    }
    if (!m_doc->projet.dossiers.isEmpty()) {
        const QString id = m_doc->projet.dossiers[0].id;
        arbre->nommer(id, ArbreProjet::Dossier, "Images");
        arbre->ranger({rouge}, id);
        verifier(m_doc->projet.media(rouge)->dossier == id && m_doc->projet.dossiers[0].nom == "Images", "fichier rangé, dossier renommé");
        const Projet relu = Projet::depuisJson(m_doc->projet.versJson());
        verifier(relu.dossiers.size() == 1 && relu.media(rouge)->dossier == id, "dossiers gardés dans le fichier");
    }
    arbre->nommer(rouge, ArbreProjet::Media, "Carton rouge");
    verifier(m_doc->projet.media(rouge)->nom == "Carton rouge" && QFile::exists(rouge), "fichier renommé dans PROJET seulement");
    if (auto *it = arbre->element("Carton rouge"))
        emit arbre->itemDoubleClicked(it, 0);
    attendre();
    verifier(m_doc->comp()->calques.size() == avant + 1 && m_doc->calqueChoisi() && m_doc->calqueChoisi()->nom == "Carton rouge", "double-clic : calque posé");
    const QString a = m_doc->choisi();
    verifier(deposer(this, &mime), "dépôt accepté par la fenêtre");
    attendre();
    verifier(m_doc->comp()->calques.size() == avant + 3, "fichiers déposés dans la fenêtre : calques");

    // --- aligner, ajuster, répartir, réinitialiser
    const Composition *c = m_doc->comp();
    const double L = c->largeur, H = c->hauteur;
    m_doc->choisir(a);
    aligner(int(Bord::Gauche));
    aligner(int(Bord::Haut));
    verifier(presque(place(a).left(), 0) && presque(place(a).top(), 0), "aligné en haut à gauche");
    aligner(int(Bord::Droite));
    aligner(int(Bord::Bas));
    verifier(presque(place(a).right(), L) && presque(place(a).bottom(), H), "aligné en bas à droite");
    m_doc->historique.undo();
    verifier(presque(place(a).top(), 0), "un seul Ctrl+Z par alignement");
    m_doc->poserPropriete(a, "rotation", {30});
    aligner(int(Bord::MilieuH));
    aligner(int(Bord::MilieuV));
    verifier(presque(place(a).center().x(), L / 2) && presque(place(a).center().y(), H / 2), "centré, calque tourné");
    ajusterCalque(int(Ajustement::Remplir));
    verifier(place(a).width() >= L - 1 && place(a).height() >= H - 1, "remplir");
    reinitialiser({"position", "echelle", "rotation", "opacite", "ancrage"});
    verifier(presque(place(a).width(), 200) && presque(place(a).center().x(), L / 2), "réinitialisé");
    ajusterCalque(int(Ajustement::Entier));
    verifier(presque(place(a).width(), std::min(L, 2 * H)), "ajusté en entier");
    ajusterCalque(int(Ajustement::Etirer));
    verifier(presque(place(a).width(), L) && presque(place(a).height(), H), "étiré");
    reinitialiser({"position", "echelle"});
    QStringList trois;
    for (int n = 0; n < 3; ++n)
        trois << m_doc->comp()->calques[n].id;
    const double xs[] = {200, 400, 1500};
    for (int n = 0; n < 3; ++n)
        m_doc->poserPropriete(trois[n], "position", {xs[n], 300});
    m_doc->choisir({});
    for (const QString &x : trois)
        m_doc->choisir(x, true);
    repartir(true);
    {
        QVector<QRectF> r{place(trois[0]), place(trois[1]), place(trois[2])};
        std::sort(r.begin(), r.end(), [](const QRectF &x, const QRectF &y) { return x.left() < y.left(); });
        verifier(presque(r[1].left() - r[0].right(), r[2].left() - r[1].right()), "répartis : mêmes espaces");
    }

    // --- glisser dans l'image : accrochage, repères, plusieurs calques
    m_vue->setAide(Visionneuse::Accrochage, true);
    m_vue->setAide(Visionneuse::Regles, true);
    attendre();
    auto souris = [&](QEvent::Type t, QPointF p, Qt::MouseButton b = Qt::LeftButton) {
        QMouseEvent e(t, p, m_vue->mapToGlobal(p), b, t == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(m_vue, &e);
    };
    const QRectF cadre = m_vue->cadreComposition();
    const double z = cadre.width() / L;
    auto ecran = [&](double x, double y) { return QPointF(cadre.left() + x * z, cadre.top() + y * z); };
    auto tirer = [&](QPointF p, QPointF q) {
        souris(QEvent::MouseButtonPress, p);
        souris(QEvent::MouseMove, (p + q) / 2);
        souris(QEvent::MouseMove, q);
        souris(QEvent::MouseButtonRelease, q);
    };
    tirer({5, cadre.center().y()}, ecran(560, 500));
    verifier(m_doc->comp()->reperes_v.size() == 1 && presque(m_doc->comp()->reperes_v[0], 560, 2 / z), "repère vertical tiré de la règle");
    if (m_doc->comp()->reperes_v.size() != 1 || !presque(m_doc->comp()->reperes_v[0], 560, 2 / z))
        std::printf("  %d repères, x = %.2f, zoom %.3f, vue %dx%d\n", int(m_doc->comp()->reperes_v.size()), m_doc->comp()->reperes_v.value(0), z, m_vue->width(), m_vue->height());
    tirer({cadre.center().x(), 5}, ecran(500, 200));
    verifier(m_doc->comp()->reperes_h.size() == 1, "repère horizontal tiré de la règle");
    for (const Calque &k : std::as_const(m_doc->comp()->calques))
        if (!trois.contains(k.id))
            m_doc->choisir(k.id);
    m_doc->choisir(a);
    m_doc->poserPropriete(a, "position", {1300, 700});
    attendre();
    const double repere = m_doc->comp()->reperes_v.value(0);
    tirer(ecran(1300 - 40, 700 - 20), ecran(repere + 100 - 40 + 3 / z, 760 - 20)); // bord gauche à 3 pixels du repère
    verifier(presque(place(a).left(), repere, 0.01), "le bord s'accroche au repère");
    tirer(ecran(repere, 900), QPointF(4, cadre.center().y()));
    verifier(m_doc->comp()->reperes_v.isEmpty(), "repère ramené sur la règle : enlevé");

    // --- chemin de la position : calque encore posé sur la clé d'un autre moment
    {
        const double t0 = m_doc->temps();
        const auto clesDe = [&]() -> QVector<ImageCle> { return m_doc->comp()->calque(a)->position.cles; };
        const auto garde = m_doc->comp()->calque(a)->position;
        m_vue->setAide(Visionneuse::Accrochage, false);
        m_doc->allerA(0);
        m_doc->modifier("essai", [&](Projet &p) {
            ImageCle c;
            c.temps = 0;
            c.valeur = {500, 500};
            Composition *comp = p.composition(p.active);
            for (Calque &k : comp->calques)
                if (k.id == a)
                    k.position.cles = {c};
        });
        m_doc->allerA(1);
        attendre();
        tirer(ecran(500, 500), ecran(800, 500));
        verifier(clesDe().size() == 2 && presque(clesDe()[0].valeur[0], 500) && presque(clesDe()[1].valeur[0], 800, 3 / z), "calque tiré sur une ancienne clé : nouvelle image clé");
        tirer(ecran(500, 500), ecran(500, 700));
        verifier(clesDe().size() == 2 && presque(clesDe()[0].valeur[1], 700, 3 / z), "carré du chemin tiré, calque ailleurs : la clé bouge");
        // deux images clés entourées depuis l'espace vide sous les calques
        m_doc->modifier("essai", [&](Projet &p) {
            for (Calque &k : p.composition(p.active)->calques)
                k.ouvert = k.id == a;
        });
        attendre();
        QWidget *v = m_ligne->viewport();
        const QRectF rc = m_ligne->rectCalque(a, "position");
        const double bas = v->height() - 3, x1 = m_ligne->xTemps(1) + 12, x2 = m_ligne->xTemps(0) - 6;
        auto ligne = [&](QEvent::Type ty, QPointF p) {
            QMouseEvent e(ty, p, v->mapToGlobal(p), ty == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, ty == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(v, &e);
        };
        m_ligne->setMinimumHeight(700); // de la place sous les lignes
        attendre();
        ligne(QEvent::MouseButtonPress, {x1, double(v->height() - 3)});
        ligne(QEvent::MouseMove, {(x1 + x2) / 2, bas - 5});
        ligne(QEvent::MouseMove, {x2, rc.top() + 1});
        ligne(QEvent::MouseButtonRelease, {x2, rc.top() + 1});
        int prises = 0;
        for (const auto &r : m_doc->clesChoisies)
            prises += r.calque == a && r.prop == QLatin1String("position");
        verifier(prises == 2 && m_doc->choisi() == a, "images clés entourées depuis l'espace vide");
        const QPointF surCle(m_ligne->xTemps(1), m_ligne->rectCalque(a, "position").center().y());
        ligne(QEvent::MouseButtonPress, surCle);
        ligne(QEvent::MouseButtonRelease, surCle);
        verifier(m_doc->clesChoisies.size() == 1 && m_doc->clesChoisies[0].indice == 1, "clic sur une des images clés choisies : elle seule");
        ligne(QEvent::MouseButtonPress, {x1, double(v->height() - 3)});
        ligne(QEvent::MouseButtonRelease, {x1, double(v->height() - 3)});
        verifier(m_doc->choisi().isEmpty() && m_doc->clesChoisies.isEmpty(), "clic dans l'espace vide : plus rien de choisi");
        m_doc->choisir(a);
        m_ligne->setMinimumHeight(0);
        m_doc->modifier("essai", [&](Projet &p) {
            for (Calque &k : p.composition(p.active)->calques)
                k.ouvert = false;
        });
        attendre();
        // Ctrl : deux poignées de même longueur
        auto avecCtrl = [&](QEvent::Type t, QPointF p) {
            QMouseEvent e(t, p, m_vue->mapToGlobal(p), t == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, t == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::ControlModifier);
            QApplication::sendEvent(m_vue, &e);
        };
        const QRectF cadreIci = m_vue->cadreComposition();   // la vue a changé de hauteur
        const double zi = cadreIci.width() / L;
        auto ici = [&](double x, double y) { return QPointF(cadreIci.left() + x * zi, cadreIci.top() + y * zi); };
        avecCtrl(QEvent::MouseButtonPress, ici(500, 700));
        for (int x = 505; x <= 600; x += 5)
            avecCtrl(QEvent::MouseMove, ici(x, 700));
        avecCtrl(QEvent::MouseButtonRelease, ici(600, 700));
        verifier(presque(clesDe()[0].tan_sortie.x(), 100, 4 / zi) && presque(clesDe()[0].tan_entree.x(), -100, 4 / zi), "Ctrl + carré du chemin : deux poignées de même longueur");
        m_doc->modifier("essai", [&](Projet &p) { for (Calque &k : p.composition(p.active)->calques) if (k.id == a) k.position = garde; });
        m_vue->setAide(Visionneuse::Accrochage, true);
        m_doc->allerA(t0);
        attendre();
    }

    // --- outils de la souris, une seule propriété, plusieurs calques à la fois
    {
        m_doc->choisir(a);
        auto image = [&] { return m_doc->rendu.image(m_doc->projet, *m_doc->comp(), m_doc->temps(), 0.25); };
        m_doc->poserPropriete(a, "rotation", {30});
        m_doc->poserPropriete(a, "echelle", {80, 80});
        const QImage avant = image();
        Projet copie = m_doc->projet;
        Composition *cc = copie.composition(copie.active);
        deplacerAncrage(*cc, cc->calques[cc->indice(a)], m_doc->temps(), {3, 5});
        const QImage apres = m_doc->rendu.image(copie, *cc, m_doc->temps(), 0.25);
        int ecart = 0;
        for (int y = 0; y < avant.height(); ++y)
            for (int x = 0; x < avant.width(); ++x)
                ecart = std::max(ecart, std::abs(qRed(avant.pixel(x, y)) - qRed(apres.pixel(x, y))));
        verifier(ecart <= 8 && cc->calque(a)->ancrage.valeur == QVector<double>({3, 5}), "point d'ancrage déplacé : l'image ne bouge pas");
        m_doc->historique.undo();
        m_doc->historique.undo();

        auto souris = [&](QEvent::Type ty, QPointF p, Qt::KeyboardModifiers m = {}) {
            QMouseEvent e(ty, p, m_vue->mapToGlobal(p), ty == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, ty == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, m);
            QCoreApplication::sendEvent(m_vue, &e);
        };
        const QRectF avantZoom = m_vue->cadreComposition();
        m_vue->setOutil(Visionneuse::Outil::Zoom);
        const QPointF z0(m_vue->width() * 0.4, m_vue->height() * 0.4), z1(m_vue->width() * 0.6, m_vue->height() * 0.6);
        souris(QEvent::MouseButtonPress, z0);
        souris(QEvent::MouseMove, z1);
        souris(QEvent::MouseButtonRelease, z1);
        verifier(presque(m_vue->cadreComposition().width() / avantZoom.width(), 5, 0.1), "outil zoom : la zone remplit la vue");
        m_vue->setOutil(Visionneuse::Outil::Main);
        const QRectF pres = m_vue->cadreComposition();
        souris(QEvent::MouseButtonPress, z1);
        souris(QEvent::MouseMove, z0);
        souris(QEvent::MouseButtonRelease, z0);
        verifier(presque(m_vue->cadreComposition().x() - pres.x(), z0.x() - z1.x(), 0.5), "outil main");
        m_vue->ajuster();
        m_vue->setOutil(Visionneuse::Outil::Ancrage);
        const auto posAvant = m_doc->comp()->calque(a)->position.valeur;
        const QRectF ici = m_vue->cadreComposition(), pl = place(a);
        const double z = ici.width() / m_doc->comp()->largeur;
        const QPointF coin = ici.topLeft() + pl.topLeft() * z + QPointF(3, 3);
        souris(QEvent::MouseButtonPress, coin);
        souris(QEvent::MouseButtonRelease, coin);
        verifier(presque(place(a).x(), pl.x(), 0.6) && m_doc->comp()->calque(a)->position.valeur != posAvant, "outil point d'ancrage : collé au coin, calque immobile");
        m_doc->historique.undo();
        m_vue->setOutil(Visionneuse::Outil::Choisir);

        // rotation, rectangle et ellipse dans l'image
        m_vue->setOutil(Visionneuse::Outil::Rotation);
        const double rot = m_doc->comp()->calque(a)->rotation.valeur[0];
        const QPointF centre = ici.topLeft() + pl.center() * z;
        souris(QEvent::MouseButtonPress, centre + QPointF(60, 0));
        souris(QEvent::MouseMove, centre + QPointF(0, 60));
        souris(QEvent::MouseButtonRelease, centre + QPointF(0, 60));
        verifier(presque(m_doc->comp()->calque(a)->rotation.valeur[0] - rot, 90, 1), "outil rotation : quart de tour");
        m_doc->historique.undo();
        auto tirer = [&](Visionneuse::Outil o, QPointF p, QPointF q, Qt::KeyboardModifiers m = {}) {
            m_vue->setOutil(o);
            souris(QEvent::MouseButtonPress, p, m);
            souris(QEvent::MouseMove, q, m);
            souris(QEvent::MouseButtonRelease, q, m);
        };
        const QRectF ecranA(ici.topLeft() + pl.topLeft() * z, pl.size() * z);
        tirer(Visionneuse::Outil::Rectangle, ecranA.topLeft(), ecranA.center());
        verifier(m_doc->comp()->calque(a)->masques.size() == 1, "outil rectangle : masque sur le calque choisi");
        if (!m_doc->comp()->calque(a)->masques.isEmpty()) {
            const Calque &ka = *m_doc->comp()->calque(a);
            const QRectF rm = Rendu::matrice(*m_doc->comp(), ka, 0).map(ka.masques[0].cheminA(0)).boundingRect();
            verifier(presque(rm.x(), pl.x(), 1) && presque(rm.width(), pl.width() / 2, 1), "masque à la place tirée");
        }
        m_doc->historique.undo();
        m_doc->choisir({});
        const int combien = m_doc->comp()->calques.size();
        tirer(Visionneuse::Outil::Ellipse, ici.topLeft() + QPointF(20, 20), ici.topLeft() + QPointF(120, 70), Qt::ShiftModifier);
        const Calque *forme = m_doc->calqueChoisi();
        verifier(m_doc->comp()->calques.size() == combien + 1 && forme && forme->forme == GenreForme::Ellipse && presque(forme->taille_forme.valeur[0], 100 / z, 1) &&
                     presque(forme->taille_forme.valeur[1], 100 / z, 1), "outil ellipse, Maj : cercle, nouvelle forme");
        m_doc->historique.undo();
        m_vue->setOutil(Visionneuse::Outil::Choisir);
        m_doc->choisir(a);

        // couper, coller à la tête de lecture, tout choisir
        m_doc->allerA(3);
        const double longueur = m_doc->comp()->calque(a)->sortie - m_doc->comp()->calque(a)->entree;
        if (QAction *x = commande(QStringLiteral("Édition/Couper (images clés ou calques)")))
            x->trigger();
        verifier(m_doc->comp()->calques.size() == combien - 1, "Ctrl+X : calque coupé");
        coller(true);
        verifier(m_doc->calqueChoisi() && presque(m_doc->calqueChoisi()->entree, 3, 1e-6) && presque(m_doc->calqueChoisi()->sortie - 3, longueur, 1e-6), "coller à la tête de lecture");
        m_doc->historique.undo();
        m_doc->historique.undo();
        m_doc->allerA(0);
        toutChoisir(false);
        verifier(m_doc->choisis().size() == std::count_if(m_doc->comp()->calques.cbegin(), m_doc->comp()->calques.cend(), [](const Calque &k) { return !k.verrou; }), "Ctrl+A : tout choisir");
        m_doc->choisir(a);
        ajusterCalque(3);
        verifier(presque(place(a).width(), m_doc->comp()->largeur, 0.6), "ajuster à la largeur");
        m_doc->historique.undo();
        ajusterCalque(4);
        verifier(presque(place(a).height(), m_doc->comp()->hauteur, 0.6), "ajuster à la hauteur");
        m_doc->historique.undo();

        // valeur tirée à la souris
        attendre();
        if (auto *w = m_props->findChild<QWidget *>("valeur_rotation")) {
            auto *l = w->findChild<QLineEdit *>();
            auto bouger = [&](QEvent::Type ty, double x, Qt::KeyboardModifiers m = {}) {
                QMouseEvent e(ty, {5, 5}, {100 + x, 5}, ty == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, Qt::LeftButton, m);
                QCoreApplication::sendEvent(l, &e);
            };
            const double r0 = m_doc->comp()->calque(a)->rotation.valeur[0];
            bouger(QEvent::MouseButtonPress, 0);
            bouger(QEvent::MouseMove, 20);
            bouger(QEvent::MouseMove, 22, Qt::ShiftModifier);
            bouger(QEvent::MouseButtonRelease, 22);
            verifier(presque(m_doc->comp()->calque(a)->rotation.valeur[0] - r0, 40, 0.1), "valeur tirée à la souris (Maj : dix fois)");
            m_doc->historique.undo();
        }

        // extrait posé en poussant la suite ; calque à cheval coupé ; annulé d'un coup
        {
            Media film;
            film.fichier = "essai-film.mp4";
            film.nom = "essai-film";
            film.largeur = 1920;
            film.hauteur = 1080;
            film.duree = 10;
            film.ips = 25;
            m_doc->modifier("essai", [&](Projet &p) { p.medias << film; });
            m_doc->allerA(2);
            const Calque avant = *m_doc->comp()->calque(a);
            const int nb = m_doc->comp()->calques.size();
            poserExtrait(film.fichier, 4, 5.5, true);
            const Calque *x = m_doc->calqueChoisi();
            verifier(x && presque(x->entree, 2, 1e-6) && presque(x->sortie, 3.5, 1e-6) && presque(x->debut, -2, 1e-6), "extrait : bon morceau à la tête de lecture");
            const Calque *un = m_doc->comp()->calque(a);
            const Calque *deux = nullptr;
            for (const Calque &k : m_doc->comp()->calques)
                if (k.nom == avant.nom && k.id != a)
                    deux = &k;
            verifier(avant.entree < 2 && avant.sortie > 2 && un && presque(un->sortie, 2, 1e-6) && deux && presque(deux->entree, 3.5, 1e-6) && presque(deux->sortie, avant.sortie + 1.5, 1e-6),
                     "extrait : la suite est poussée");
            m_doc->historique.undo();
            verifier(m_doc->comp()->calques.size() == nb && presque(m_doc->comp()->calque(a)->sortie, avant.sortie, 1e-6), "extrait : annulé d'un coup");
            m_doc->historique.undo();
            m_doc->allerA(0);
            m_doc->choisir(a);
        }

        // coin tiré avec Ctrl : largeur seule ; roulette avec Maj : pinceau
        {
            const QRectF p0 = place(a), e0(ici.topLeft() + p0.topLeft() * z, p0.size() * z);
            const QPointF bout = e0.bottomRight();
            souris(QEvent::MouseButtonPress, bout, Qt::ControlModifier);
            souris(QEvent::MouseMove, bout + QPointF(e0.width() / 4, 0), Qt::ControlModifier);
            souris(QEvent::MouseButtonRelease, bout + QPointF(e0.width() / 4, 0), Qt::ControlModifier);
            verifier(presque(place(a).width() / p0.width(), 1.5, 0.05) && presque(place(a).height() / p0.height(), 1, 0.05), "coin tiré avec Ctrl : largeur seule");
            m_doc->historique.undo();
            const Calque dessin = motion::nouveauCalque(Genre::Dessin, *m_doc->comp());
            m_doc->modifier("essai", [&](Projet &p) { p.composition(p.active)->calques.prepend(dessin); });
            m_doc->choisir(dessin.id);
            const double taille = dessin.epaisseur_pinceau;
            const QPointF la = m_vue->rect().center();
            QWheelEvent molette(la, m_vue->mapToGlobal(la), {}, QPoint(0, 120), Qt::NoButton, Qt::ShiftModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(m_vue, &molette);
            verifier(m_doc->calqueChoisi() && m_doc->calqueChoisi()->epaisseur_pinceau > taille, "Maj + roulette : pinceau plus gros");
            m_doc->historique.undo();
            m_doc->historique.undo();
            m_doc->choisir(a);
        }

        // plume prise juste après l'ellipse : un seul outil allumé, et elle dessine
        {
            QAction *plume = commande(QStringLiteral("Animation/Plume : tracés libres et masques"));
            QAction *ellipse = commande(QStringLiteral("Affichage/Outils de la souris/Ellipse : masque, ou nouvelle forme"));
            QAction *fleche = commande(QStringLiteral("Affichage/Outils de la souris/Choisir et déplacer"));
            verifier(plume && ellipse && fleche, "outils trouvés dans les menus");
            if (plume && ellipse && fleche) {
                ellipse->trigger();
                plume->trigger();
                verifier(plume->isChecked() && !ellipse->isChecked() && !fleche->isChecked() && m_vue->outil() == Visionneuse::Outil::Choisir,
                         "plume après l'ellipse : un seul outil allumé");
                ellipse->trigger();
                verifier(!plume->isChecked() && ellipse->isChecked() && !fleche->isChecked(), "ellipse après la plume : un seul outil allumé");
                fleche->trigger();
                plume->trigger();
                plume->trigger();
                verifier(!plume->isChecked() && fleche->isChecked(), "plume rangée : la flèche revient");
            }
        }

        // durée changée dans les réglages : le compteur sous l'image suit
        {
            const double avant = m_doc->comp()->duree;
            const QString texte = m_temps->text();
            m_doc->modifier("essai", [&](Projet &p) { p.composition(p.active)->duree = avant + 7; });
            attendre();
            const QString apres = m_temps->text();
            m_doc->historique.undo();
            attendre();
            verifier(apres != texte && m_temps->text() == texte, "durée changée : compteur sous l'image à jour");
        }

        // couleur changée : PROPRIÉTÉS garde sa hauteur ; autre calque : en haut
        {
            m_doc->choisir(a);
            attendre();
            m_props->montrer("position");
            m_props->widget()->setMinimumHeight(m_props->height() * 2);   // la carte ouverte peut tenir dans le panneau
            attendre();
            auto *barre = m_props->verticalScrollBar();
            barre->setValue(60);
            const int y = barre->value();
            m_doc->modifier("essai", [&](Projet &p) {
                Composition *c = p.composition(p.active);
                c->calques[c->indice(a)].couleur = QColor(12, 34, 56);
            });
            attendre();
            verifier(y > 0 && std::abs(barre->value() - y) < 3, "PROPRIÉTÉS garde sa place après un changement de couleur");
            m_doc->historique.undo();
            attendre();
        }

        // texte vertical : plus haut que large, gardé dans le fichier
        {
            Calque tv = motion::nouveauCalque(Genre::Texte, *m_doc->comp());
            tv.texte = "ABCD";
            const QRectF h0 = m_doc->rendu.contenu(m_doc->projet, tv, 0);
            tv.texte_vertical = true;
            const QRectF v0 = m_doc->rendu.contenu(m_doc->projet, tv, 0);
            verifier(h0.width() > h0.height() && v0.height() > v0.width() * 2, "texte vertical");
        }
        m_ligne->montrerSeulement("echelle");
        verifier(!m_ligne->rectCalque(a, "echelle").isEmpty() && m_ligne->rectCalque(a, "position").isEmpty(), "touche S : seulement l'échelle");
        m_ligne->montrerSeulement("echelle");
        verifier(m_ligne->rectCalque(a, "echelle").isEmpty(), "touche S : replié");

        QString autre;
        for (const Calque &k : m_doc->comp()->calques)
            if (k.id != a && !k.verrou && autre.isEmpty())
                autre = k.id;
        if (!autre.isEmpty()) {
            m_doc->choisir(autre);
            m_doc->choisir(a, true);
            attendre();
            if (auto *w = m_props->findChild<QWidget *>("valeur_opacite"))
                w->findChildren<QDoubleSpinBox *>()[0]->setValue(40);
            verifier(presque(m_doc->comp()->calque(a)->opacite.valeur[0], 40) && presque(m_doc->comp()->calque(autre)->opacite.valeur[0], 40), "opacité de deux calques à la fois");
            m_doc->historique.undo();
        }
        m_doc->choisir(a);
        c = m_doc->comp();
    }
    // --- noms et bords du calque
    m_doc->choisir(a);
    m_doc->allerA(2);
    borner(false);
    m_doc->allerA(5);
    borner(true);
    verifier(presque(m_doc->comp()->calque(a)->entree, 2, 1e-6) && presque(m_doc->comp()->calque(a)->sortie, 5 + 1.0 / c->ips, 1e-6), "commencer et finir le calque ici");
    m_doc->historique.undo();
    m_doc->historique.undo();
    {
        // cartes de PROPRIÉTÉS : un effet ajouté s'ouvre, une seule carte ouverte, ordre, recherche, annuler
        {
            const int r0 = m_doc->historique.index();
            const QString choisi0 = m_doc->choisi();
            nouveauCalque(int(Genre::Forme));
            const QString q = m_doc->choisi();
            auto cartes = [&] {
                QStringList l;
                for (auto *w : m_props->widget()->findChildren<QFrame *>("carte_prop"))
                    if (auto *x = dynamic_cast<CarteProp *>(w); x && x->ouverte() && x->isVisible())
                        l << x->id;
                return l;
            };
            auto lignes = [&](bool ouvertes) {
                QStringList l;
                for (auto *w : m_props->widget()->findChildren<QGroupBox *>("ligne_prop"))
                    if (auto *x = dynamic_cast<LigneProp *>(w); x && (!ouvertes || x->ouverte()))
                        l << x->property("titre").toString();
                return l;
            };
            auto ajouter = [&](const char *t) {
                m_doc->modifier(QStringLiteral("essai"), [&](Projet &p) {
                    Composition *cc = p.composition(m_doc->comp()->id);
                    cc->calques[cc->indice(q)].effets << nouvelEffet(QString::fromLatin1(t));
                });
                attendre();
            };
            // calque ajouté : sa carte principale s'ouvre ; copie, coupe et choix d'un autre calque ne changent rien
            attendre();
            verifier(cartes() == QStringList{"contenu"}, "cartes : une forme ajoutée ouvre « Forme »");
            for (const auto &[g, id] : QVector<QPair<Genre, QString>>{{Genre::Texte, "contenu"}, {Genre::Lumiere, "contenu"}, {Genre::Camera, "contenu"},
                                                                      {Genre::Ajustement, "effets"}, {Genre::Nul, "transfo"}, {Genre::Forme, "contenu"}}) {
                nouveauCalque(int(g));
                attendre();
                verifier(cartes() == QStringList{id}, qPrintable(QStringLiteral("cartes : calque ajouté, « %1 » ouvre %2 (%3)").arg(nomGenre(g), id, cartes().join(','))));
            }
            for (auto *w : m_props->widget()->findChildren<QFrame *>("carte_prop"))
                if (auto *x = dynamic_cast<CarteProp *>(w); x && x->id == QLatin1String("calque"))
                    x->clic();
            attendre();
            dupliquerCalque();
            attendre();
            verifier(cartes() == QStringList{"calque"}, "cartes : dupliquer garde la carte ouverte");
            m_doc->choisir(q);
            attendre();
            verifier(cartes() == QStringList{"calque"}, "cartes : choisir un autre calque garde la carte ouverte");
            ajouter("lueur");
            const QString un = lignes(true).value(0);
            verifier(cartes() == QStringList{"effets"} && lignes(true).size() == 1, "cartes : l'effet ajouté est ouvert, seul");
            ajouter("flou");
            verifier(lignes(false).size() == 2 && lignes(true).size() == 1 && lignes(true).value(0) != un, "cartes : le deuxième effet s'ouvre, le premier se replie");
            m_doc->historique.undo();
            attendre();
            verifier(lignes(false) == QStringList{un}, "cartes : ajout annulé");
            auto *cherche = m_props->widget()->findChild<QLineEdit *>("chercher_reglage");
            cherche->setText(QStringLiteral("opacite"));
            attendre();
            const QStringList vus = cartes();
            verifier(vus.contains("transfo") && !vus.contains("calque"), "cartes : la recherche garde Position et taille, cache Calque");
            m_props->widget()->findChild<QLineEdit *>("chercher_reglage")->clear();
            attendre();
            verifier(cartes().size() == 1, "cartes : recherche effacée, une seule carte ouverte");
            m_doc->historique.setIndex(r0);
            m_doc->choisir(choisi0);
            attendre();
        }

        // « Tirets : écart » se montre dès que la longueur n'est plus à zéro
        const QString avant = m_doc->choisi();
        const int rang = m_doc->historique.index();
        nouveauCalque(int(Genre::Forme));
        const QString forme = m_doc->choisi();
        m_doc->modifier(QStringLiteral("essai"), [&](Projet &p) {
            for (Calque &k : p.composition(m_doc->comp()->id)->calques)
                if (k.id == forme)
                    k.contourner = true;
        });
        attendre();
        auto montre = [&] {
            for (auto *l : m_props->findChildren<QLabel *>())
                if (l->text() == tr("Tirets : écart")) {
                    m_props->devoiler(l);          // carte « Forme »
                    return l->isVisible();
                }
            return false;
        };
        const bool cache = !montre();
        m_doc->modifier(QStringLiteral("essai"), [&](Projet &p) {
            for (Calque &k : p.composition(m_doc->comp()->id)->calques)
                if (k.id == forme)
                    k.tirets.valeur = QVector<double>{5};
        });
        attendre();
        verifier(cache && montre(), "tirets : l'écart apparaît avec la longueur");
        m_doc->historique.setIndex(rang);
        // « Nombre animé » : ses réglages apparaissent dès que la case est cochée
        nouveauCalque(int(Genre::Texte));
        const QString nombre = m_doc->choisi();
        attendre();
        auto ecriture = [&] {
            for (auto *l : m_props->findChildren<QLabel *>())
                if (l->text() == tr("Écriture")) {
                    m_props->devoiler(l);          // carte « Texte »
                    return l->isVisible();
                }
            return false;
        };
        const bool sans = !ecriture();
        m_doc->modifier(QStringLiteral("essai"), [&](Projet &p) {
            for (Calque &k : p.composition(m_doc->comp()->id)->calques)
                if (k.id == nombre)
                    k.nombre_actif = true;
        });
        attendre();
        verifier(sans && ecriture(), "nombre animé : ses réglages apparaissent");
        // couleur d'un effet : son chronomètre, ses images clés, et la case qui suit le temps
        m_doc->modifier(QStringLiteral("essai"), [&](Projet &p) {
            for (Calque &k : p.composition(m_doc->comp()->id)->calques)
                if (k.id == nombre)
                    k.effets.append(nouvelEffet(QStringLiteral("teinte")));
        });
        attendre();
        const QString chemin = QStringLiteral("effet0/couleur");
        auto ligne = [&] { return m_props->findChild<QWidget *>(QStringLiteral("valeur_") + chemin); };
        auto couleur = [&] {
            auto *b = ligne() ? ligne()->findChild<QPushButton *>() : nullptr;
            return b ? b->styleSheet() : QString();
        };
        m_doc->allerA(0);
        m_doc->poserPropriete(nombre, chemin, {255, 0, 0});
        attendre();
        if (auto *b = ligne() ? ligne()->findChild<QToolButton *>() : nullptr)
            b->click();
        m_doc->allerA(1);
        m_doc->poserPropriete(nombre, chemin, {0, 0, 255});
        attendre();
        const bool bleu = couleur().contains(QLatin1String("#0000ff"));
        m_doc->allerA(0);
        attendre();
        verifier(bleu && couleur().contains(QLatin1String("#ff0000")), "couleur d'un effet : images clés, la case suit le temps");
        m_doc->historique.setIndex(rang);
        m_doc->choisir(avant);
        attendre();
    }
    m_doc->allerA(0);
    {
        // largeur et hauteur liées
        attendre();
        QToolButton *lien = nullptr;
        for (auto *b : m_props->findChildren<QToolButton *>())
            if (b->toolTip() == tr("Largeur et hauteur liées : l'image garde ses proportions"))
                lien = b;
        verifier(lien && lien->isChecked(), "bouton des proportions");
        if (lien) {
            const auto champs = lien->parentWidget()->findChildren<QDoubleSpinBox *>();
            champs[0]->setValue(50);
            verifier(m_doc->comp()->calque(a)->echelle.valeur == QVector<double>({50, 50}), "échelle : hauteur suit la largeur");
            m_doc->historique.undo();
        }
    }
    {
        const QString active = m_doc->projet.active;
        const Projet garde = m_doc->projet;
        compositionDepuis(bleu);
        verifier(m_doc->comp()->largeur == 200 && m_doc->comp()->hauteur == 100 && m_doc->comp()->calques.size() == 1 && presque(place(m_doc->choisi()).width(), 200), "composition à partir d'un fichier");
        m_doc->historique.undo();
        verifier(m_doc->projet.active == active && m_doc->comp()->id == garde.active, "composition à partir d'un fichier : annulé");
        c = m_doc->comp();
    }
    m_ligne->renommer(a);
    if (auto *champ = m_ligne->findChild<QLineEdit *>("nom_calque")) {
        champ->setText("Mon titre");
        emit champ->editingFinished();
    }
    attendre();
    verifier(m_doc->comp()->calque(a)->nom == "Mon titre", "calque renommé sur sa ligne");

    // --- remplacer un fichier, le retrouver
    m_doc->poserPropriete(a, "opacite", {50});
    verifier(remplacerPar(rouge, bleu, a) && m_doc->comp()->calque(a)->fichier == bleu && m_doc->comp()->calque(a)->opacite.a(0)[0] == 50, "fichier du calque remplacé, réglages gardés");
    QFile::remove(dossier + "/autre/rouge.png");
    QFile::rename(rouge, dossier + "/autre/rouge.png");
    verifier(fichiersManquants(m_doc->projet) == QStringList{rouge}, "fichier déplacé : manquant");
    verifier(remplacerPar(rouge, dossier + "/autre/rouge.png") && fichiersManquants(m_doc->projet).isEmpty(), "fichier retrouvé");

    // --- assistant IA (outils, sans réseau)
    auto outil = [this](const char *n, const QJsonObject &o = {}) { return m_assistant->executer(QLatin1String(n), o); };
    const int calques0 = int(m_doc->comp()->calques.size());
    verifier(outil("undo").erreur, "assistant : ne défait pas le travail de l'utilisateur");
    assistant::Reponse r = outil("add_layer", {{"type", "text"}, {"text", "Bon\"jour 'é"}, {"color", "#ff8800"}, {"position", QJsonArray{300, 200}}});
    verifier(!r.erreur && m_doc->comp()->calques.size() == calques0 + 1 && m_doc->comp()->calques[0].texte == "Bon\"jour 'é", "assistant : texte ajouté");
    const QString t = m_doc->comp()->calques[0].id;
    verifier(!outil("add_keyframe", {{"layer", t}, {"property", "position"}, {"time", 0}, {"value", QJsonArray{0, 0}}}).erreur
                 && !outil("add_keyframe", {{"layer", t}, {"property", "position"}, {"time", 1}, {"value", QJsonArray{500, 0}}, {"easing", "douce"}}).erreur
                 && m_doc->comp()->calque(t)->position.cles.size() == 2, "assistant : images clés");
    verifier(!outil("add_effect", {{"layer", t}, {"effect", "flou"}}).erreur && m_doc->comp()->calque(t)->effets.size() == 1, "assistant : effet");
    verifier(!outil("align_layers", {{"layers", QJsonArray{a}}, {"edge", "center_x"}}).erreur && presque(place(a).center().x(), L / 2), "assistant : aligner");
    verifier(!outil("apply_animation", {{"layer", a}, {"animation", "Apparaître en fondu"}, {"time", 0}}).erreur, "assistant : animation prête");
    verifier(!outil("view_frame", {{"time", 0.5}}).png.isEmpty(), "assistant : voit une image");
    verifier(!QJsonDocument::fromJson(outil("read_project").texte.toUtf8()).object()["layers"].toArray().isEmpty(), "assistant : lit le projet");
    verifier(!QJsonDocument::fromJson(outil("read_layer", {{"layer", t}}).texte.toUtf8()).object()["properties"].toArray().isEmpty(), "assistant : lit un calque");
    verifier(outil("list_effects").texte.size() > 1000 && !outil("list_effects", {{"search", "blur"}}).texte.startsWith("No effect"), "assistant : catalogue des effets");
    const int etapes = m_doc->historique.index();
    verifier(outil("run_script", {{"title", "faux"}, {"code", "motion.nouveauCalque('nul'); motion.rate();"}}).erreur && m_doc->historique.index() == etapes, "assistant : script faux, rien de changé");
    verifier(outil("delete_layer", {{"layer", "absent"}}).erreur, "assistant : calque inconnu refusé");
    verifier(!outil("undo").erreur && !outil("redo").erreur, "assistant : défait et refait le sien");
    verifier(m_assistant->dock()->isVisibleTo(this), "assistant : panneau des changements montré");
    verifier(outil("open_project", {{"file", bleu}}).erreur, "assistant : ouverture refusée, projet pas enregistré");
    if (const QString im = qEnvironmentVariable("PIXANE_CAPTURE"); !im.isEmpty()) {
        attendre(200);
        grab().save(im);
    }
    for (auto *b : m_assistant->dock()->findChildren<QAbstractButton *>())
        if (b->text() == tr("Tout refuser"))
            b->click();
    verifier(m_doc->comp()->calques.size() == calques0 && m_doc->comp()->calque(a)->position.cles.isEmpty(), "assistant : tout refuser remet le projet");

    // --- dispositions : un panneau détaché puis remis ne revient pas vide
    {
        auto *p = findChild<QDockWidget *>("proprietes");
        auto rien = [this] {                             // un groupe d'onglets dont aucun n'est montré
            for (QDockWidget *d : findChildren<QDockWidget *>()) {
                if (d->isHidden() || d->isFloating())
                    continue;
                bool vu = !d->visibleRegion().isEmpty();
                for (QDockWidget *x : tabifiedDockWidgets(d))
                    vu |= !x->visibleRegion().isEmpty();
                if (!vu) {
                    std::printf("vide : %s %d,%d %dx%d parent %s visible %d fenetre %d onglets %d min %d contenu %d\n", qPrintable(d->objectName()), d->x(), d->y(), d->width(), d->height(),
                                d->parentWidget() ? d->parentWidget()->metaObject()->className() : "-", d->isVisible(), d->isWindow(), int(tabifiedDockWidgets(d).size()), d->minimumSizeHint().height(), d->widget()->isVisible());
                    return true;
                }
            }
            return false;
        };
        const QByteArray un = saveState();
        if (rien()) {
            std::printf("deja vide avant\n");
            grab().save(dossier + QStringLiteral("/vide0.png"));
        }
        p->setFloating(true);
        attendre(200);
        const QByteArray deux = saveState();
        bool vide = false;
        for (int n = 0; n < 4; ++n) {
            poserDisposition(un);
            attendre(200);
            if (p->isFloating())
                std::printf("reste detache %d\n", n);
            vide |= rien() || p->isFloating();
            if (n == 0)
                grab().save(dossier + QStringLiteral("/vide1.png"));
            poserDisposition(deux);
            attendre(200);
            if (!p->isFloating())
                std::printf("pas detache %d\n", n);
            vide |= !p->isFloating();
        }
        poserDisposition(un);
        attendre(200);
        verifier(!vide && !rien(), "dispositions changées plusieurs fois : aucun panneau vide");
    }

    // --- aperçu calculé d'avance
    {
        ApercuPret &pret = m_vue->pret();
        const QString id = m_doc->projet.active;
        const double q = m_vue->qualite();
        auto finir = [&] { for (int n = 0; n < 200 && pret.enCours(); ++n) attendre(50); return !pret.enCours(); };
        m_doc->modifier("zone", [](Projet &p) { p.composition(p.active)->zone_debut = 1; p.composition(p.active)->zone_fin = 2; });
        const int ips = int(std::round(m_doc->comp()->ips));
        QAction *aCalculer = commande(QStringLiteral("Composition/Calculer l'aperçu d'avance"));
        verifier(aCalculer, "aperçu d'avance : dans le menu");
        if (aCalculer)
            aCalculer->trigger();
        verifier(pret.enCours() && finir(), "aperçu d'avance : calculé");
        const auto pl = m_vue->plagesPretes();
        verifier(pl.size() == 1 && pl[0] == qMakePair(qint64(ips), qint64(2 * ips)), "aperçu d'avance : toute la zone, rien d'autre");
        Rendu seul;
        verifier(pret.image(id, q, ips + 3) == seul.image(m_doc->projet, *m_doc->comp(), (ips + 3.0) / ips, q), "aperçu d'avance : même image que le calcul normal");
        m_doc->allerA(1.2);
        attendre(200);
        const QImage regle = m_ligne->viewport()->grab().toImage();
        int verts = 0;
        for (int x = 0; x < regle.width(); ++x)
            verts += regle.pixelColor(x, int((m_ligne->basRegle() - 3) * regle.devicePixelRatio())) == QColor(0x2e, 0xb8, 0x5c);
        verifier(verts > 10, "aperçu d'avance : barre verte sur la règle");
        lireOuPause();
        attendre(600);
        lireOuPause();
        verifier(m_vue->plagesPretes().size() == 1, "aperçu d'avance : lu, toujours prêt");
        m_doc->modifier("zone", [](Projet &p) { p.composition(p.active)->zone_fin = 3; });
        verifier(m_vue->plagesPretes().size() == 1, "aperçu d'avance : changer la zone ne l'efface pas");
        m_vue->calculerDAvance();
        verifier(pret.total() == ips && finir() && m_vue->plagesPretes().value(0).second == 3 * ips, "aperçu d'avance : complété, sans tout refaire");
        m_vue->setQualite(q / 2);
        verifier(m_vue->plagesPretes().isEmpty(), "aperçu d'avance : pas servi pour une autre qualité");
        m_vue->setQualite(q);
        verifier(!m_vue->plagesPretes().isEmpty(), "aperçu d'avance : retrouvé à sa qualité");
        m_doc->modifier("opacité", [&](Projet &p) { p.composition(p.active)->fond = QColor(1, 2, 3); });
        verifier(m_vue->plagesPretes().isEmpty(), "aperçu d'avance : oublié dès que l'image change");
        // une image par vingtième de seconde bouge : la mémoire permise n'en tient que cinq
        m_doc->modifier("bouge", [&](Projet &p) {
            Calque *k = nullptr;
            for (Calque &x : p.composition(p.active)->calques)
                if (x.id == a)
                    k = &x;
            k->rotation.cles = {ImageCle{0, {0}}, ImageCle{4, {300}}};
        });
        pret.limite = qint64(5.5 * seul.image(m_doc->projet, *m_doc->comp(), 1, q).sizeInBytes());
        m_vue->calculerDAvance();
        verifier(finir() && pret.memoirePleine() && pret.faites() == 5, "aperçu d'avance : s'arrête avant de remplir la mémoire");
        pret.limite = 0;
        m_vue->calculerDAvance();
        pret.arreter();
        m_vue->calculerDAvance();
        verifier(!pret.enCours() || finir(), "aperçu d'avance : arrêté puis repris");
        verifier(m_vue->plagesPretes().value(0).second == 3 * ips, "aperçu d'avance : complet après la reprise");
        // une modification courte n'enlève que son passage ; annulée, tout revient
        const int prets = 2 * ips;
        const auto combien = [&] { qint64 n = 0; for (const auto &x : m_vue->plagesPretes()) n += x.second - x.first; return n; };
        verifier(combien() == prets, "aperçu d'avance : toute la zone avant la modification");
        m_doc->modifier("court", [&](Projet &p) {
            Calque k = p.composition(p.active)->calques[0];
            k.id = "court";
            k.parent.clear();
            k.entree = 1.5;
            k.sortie = 1.8;
            p.composition(p.active)->calques.prepend(k);
        });
        verifier(combien() > prets / 2 && combien() < prets, "aperçu d'avance : le reste est gardé");
        m_doc->historique.undo();
        verifier(combien() == prets, "aperçu d'avance : annulé, tout est retrouvé");
        // automatique : part tout seul après une pause, s'arrête dès qu'on travaille
        m_doc->modifier("bouge", [&](Projet &p) { p.composition(p.active)->fond = QColor(9, 9, 9); });
        m_doc->allerA(2);
        m_vue->setAutomatique(true);
        attendre(700);
        verifier(!pret.enCours(), "aperçu automatique : pas pendant le travail");
        for (int n = 0; n < 60 && !pret.enCours() && combien() == 0; ++n)
            attendre(50);
        verifier(pret.automatique() && (pret.enCours() || combien() > 0), "aperçu automatique : parti tout seul");
        verifier(finir() && combien() == prets, "aperçu automatique : toute la zone");
        m_vue->setAutomatique(false);
        pret.vider();
        while (m_doc->historique.canUndo() && m_doc->historique.undoText() != QString() && QStringList{"zone", "opacité", "bouge"}.contains(m_doc->historique.undoText()))
            m_doc->historique.undo();
    }

    // --- composition dans une autre, fermer
    const QString premiere = m_doc->projet.active;
    verifier(!outil("new_composition", {{"name", "Deux"}, {"width", 1080}, {"height", 1080}}).erreur && m_doc->comp()->largeur == 1080, "assistant : nouvelle composition");
    imbriquer(premiere);
    verifier(m_doc->comp()->calques.size() == 1 && m_doc->comp()->calques[0].genre == Genre::Composition, "composition posée dans une autre");
    const QString f = dossier + "/essai.pixmot";
    {   // dossier de Claude Code : au départ celui des projets, puis celui choisi
        const QString depart = assistant::dossierClaudeCode();
        assistant::setDossierClaudeCode(dossier + "/claude");
        const QString choisi = assistant::dossierClaudeCode();
        assistant::setDossierClaudeCode({});
        verifier(depart == dossiers::dossier(dossiers::Genre::Projets) && choisi == QDir::cleanPath(dossier + "/claude") && assistant::dossierClaudeCode() == depart,
                 "dossier de Claude Code réglable");
    }
    QFile::remove(f);
    verifier(enregistrerSous(f), "enregistré");
    fermerProjet();
    attendre();
    verifier(!m_doc->comp() && m_doc->chemin.isEmpty() && arbre->topLevelItemCount() == 0, "projet fermé");
    // rien ne plante sans projet
    for (const char *s : {"position", "opacite"})
        reinitialiser({QString::fromLatin1(s)});
    aligner(0);
    repartir(true);
    ajusterCalque(0);
    m_ligne->renommer();
    m_ligne->toutVoir();
    lireOuPause();
    lireOuPause();
    copier();
    coller();
    supprimerSelection();
    dupliquerCalque();
    scinderCalque();
    precomposer();
    ajouterCleIci();
    animerAuto();
    zoneTravail(0);
    zoneTravail(2);
    allerMarqueur(1);
    allerCle(1);
    m_vue->ajuster();
    m_vue->setZoom(1);
    tirer({100, 100}, {200, 150});
    grab();
    attendre();
    verifier(!m_doc->comp(), "actions sans projet : rien ne se passe, pas de plantage");
    nouveauCalque(int(Genre::Texte));
    verifier(m_doc->comp() && m_doc->comp()->calques.size() == 1, "nouveau calque sans projet : composition créée");
    m_doc->historique.setClean();
    verifier(ouvrirFichier(f) && m_doc->projet.compositions.size() == 2 && m_doc->projet.dossiers.size() == 1, "projet rouvert");
    m_vue->setAide(Visionneuse::Regles, false);
    std::printf("%d erreur(s)\n", erreurs);
    std::fflush(stdout);
    return erreurs;
}

// un texte par ligne : <endroit>\t<texte>
static void relever(QWidget *w, const QString &ou, QStringList &l)
{
    auto noter = [&](QString t) {
        t = t.simplified();
        if (!t.isEmpty() && !l.contains(ou + QLatin1Char('\t') + t))
            l << ou + QLatin1Char('\t') + t;
    };
    std::function<void(QMenu *)> menu = [&](QMenu *m) {
        emit m->aboutToShow();
        noter(m->title().remove(QLatin1Char('&')));
        for (QAction *a : m->actions()) {
            noter(a->text().remove(QLatin1Char('&')));
            if (a->toolTip() != a->text())
                noter(a->toolTip());
            if (a->menu())
                menu(a->menu());
        }
    };
    if (auto *mf = qobject_cast<QMainWindow *>(w))
        for (QAction *a : mf->menuBar()->actions())
            if (a->menu())
                menu(a->menu());
    QList<QWidget *> tous = w->findChildren<QWidget *>();
    tous.prepend(w);
    for (QWidget *x : tous) {
        noter(x->toolTip());
        noter(x->windowTitle());
        if (auto *q = qobject_cast<QLabel *>(x))
            noter(q->text());
        else if (auto *b = qobject_cast<QAbstractButton *>(x)) {
            noter(b->text().remove(QLatin1Char('&')));
            if (auto *tb = qobject_cast<QToolButton *>(x); tb && tb->menu())
                menu(tb->menu());
            if (auto *pb = qobject_cast<QPushButton *>(x); pb && pb->menu())
                menu(pb->menu());
        } else if (auto *g = qobject_cast<QGroupBox *>(x))
            noter(g->title());
        else if (auto *le = qobject_cast<QLineEdit *>(x)) {
            noter(le->placeholderText());
        } else if (auto *cb = qobject_cast<QComboBox *>(x)) {
            if (!cb->inherits("QFontComboBox") && cb->count() < 60)
                for (int i = 0; i < cb->count(); ++i)
                    noter(cb->itemText(i));
        } else if (auto *tw = qobject_cast<QTabWidget *>(x)) {
            for (int i = 0; i < tw->count(); ++i)
                noter(tw->tabText(i));
        } else if (auto *s = qobject_cast<QAbstractSpinBox *>(x)) {
            noter(s->specialValueText());
            noter(s->property("suffix").toString());
        }
    }
}

void Fenetre::essaiTextes(const QString &fichier)
{
    QStringList l;
    relever(this, "fenetre", l);
    const QVector<Genre> genres = {Genre::Texte, Genre::Forme, Genre::Couleur, Genre::Nul, Genre::Ajustement, Genre::Camera, Genre::Lumiere, Genre::Dessin};
    for (Genre g : genres) {
        nouveauCalque(int(g));
        l << "titre\t" + m_doc->historique.undoText();
        l << "nom\t" + m_doc->calqueChoisi()->nom;
        QApplication::processEvents();
        relever(this, "calque " + QString::number(int(g)), l);
        if (g == Genre::Forme) { // tous les effets : leurs réglages
            for (const DescriptionEffet &d : catalogueEffets()) {
                m_doc->modifier("x", [&](Projet &p) {
                    for (Calque &k : p.composition(p.active)->calques)
                        if (k.id == m_doc->choisi())
                            k.effets = {nouvelEffet(d.type)};
                });
                QApplication::processEvents();
                relever(findChild<QDockWidget *>("proprietes"), "effet " + d.type, l);
            }
        }
    }
    DialoguePreferences d;
    relever(&d, "preferences", l);
    // les autres fenêtres : ouvertes l'une après l'autre par leur commande, relevées puis fermées
    for (const char *ch : {"Fichier/Exporter…", "Composition/Nouvelle composition…", "Composition/Réglages de la composition…", "Fichier/Exporter en page web interactive…",
                           "Aide/Modules OpenFX…", "Aide/À propos de Pixane Motion", "Fichier/Importer…", "Calque/Couleur d'étiquette/Autre couleur…"}) {
        QAction *a = commande(QString::fromUtf8(ch));
        if (!a) {
            l << QStringLiteral("absent\t") + QString::fromUtf8(ch);
            continue;
        }
        QTimer t;
        connect(&t, &QTimer::timeout, this, [&] {
            if (QWidget *w = QApplication::activeModalWidget()) {
                relever(w, QString::fromUtf8(ch), l);
                w->close();
            }
        });
        t.start(400);
        a->trigger();
    }
    QFile f(fichier);
    if (f.open(QIODevice::WriteOnly))
        f.write(l.join(QLatin1Char('\n')).toUtf8());
}
