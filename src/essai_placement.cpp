// Essais (jamais lancés sans leur variable) : PROJET, placement, repères, dispositions, fermeture, assistant IA
// (PIXANE_ESSAI_PLACEMENT=<dossier>) ; tous les textes affichés, pour contrôler la langue (PIXANE_ESSAI_TEXTES=<fichier>).
#include "agencement.h"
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
#include <QDockWidget>
#include <QDoubleSpinBox>
#include <QDropEvent>
#include <QFile>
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

    // --- composition dans une autre, fermer
    const QString premiere = m_doc->projet.active;
    verifier(!outil("new_composition", {{"name", "Deux"}, {"width", 1080}, {"height", 1080}}).erreur && m_doc->comp()->largeur == 1080, "assistant : nouvelle composition");
    imbriquer(premiere);
    verifier(m_doc->comp()->calques.size() == 1 && m_doc->comp()->calques[0].genre == Genre::Composition, "composition posée dans une autre");
    const QString f = dossier + "/essai.pixmot";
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
