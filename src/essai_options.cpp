// Essais (jamais lancés sans leur variable) : barre d'options (PIXANE_ESSAI_OPTIONS=<dossier des images>).
#include "barre_options.h"
#include "document.h"
#include "effets.h"
#include "temps_affiche.h"
#include "fenetre.h"
#include "ligne_temps.h"
#include "trace.h"
#include "visionneuse.h"
#include "scene3d.h"
#include "rendu.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QFontComboBox>
#include <QLabel>
#include <QMap>
#include <QMouseEvent>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QThread>
#include <QToolButton>

#include <cstdio>

using namespace motion;

int Fenetre::essaiOptions(const QString &dossier)
{
    int erreurs = 0;
    auto verifier = [&](bool ok, const QString &quoi) {
        std::printf("%s %s\n", ok ? "OK     " : "ÉCHEC  ", quoi.toUtf8().constData());
        std::fflush(stdout);
        erreurs += !ok;
    };
    auto calme = [] {
        for (int i = 0; i < 6; ++i) {
            QApplication::processEvents();
            QThread::msleep(15);
        }
    };
    QDir().mkpath(dossier);
    auto photo = [&](const QString &nom) {
        calme();
        m_options->grab().save(dossier + QLatin1Char('/') + nom + QStringLiteral(".png"));
        if (nom == QLatin1String("texte") || nom == QLatin1String("plume-masque"))
            grab().save(dossier + QStringLiteral("/fenetre-") + nom + QStringLiteral(".png"));
    };
    auto champ = [&](const char *nom) -> QDoubleSpinBox * {
        for (auto *s : m_options->findChildren<QDoubleSpinBox *>(QString::fromLatin1(nom)))
            if (s->isVisibleTo(m_options))
                return s;
        return nullptr;
    };
    auto bouton = [&](const QString &texte) -> QToolButton * {
        for (auto *b : m_options->findChildren<QToolButton *>())
            if (b->isVisibleTo(m_options) && (b->text() == texte || b->toolTip() == texte))
                return b;
        return nullptr;
    };
    auto souris = [&](QEvent::Type t, QPointF p, Qt::MouseButtons b) {
        QMouseEvent e(t, p, m_vue->mapToGlobal(p), t == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, b, Qt::NoModifier);
        QApplication::sendEvent(m_vue, &e);
    };
    auto tirer = [&](double x0, double y0, double x1, double y1) {   // parts de la composition
        const QRectF c = m_vue->cadreComposition();
        const QPointF a(c.x() + c.width() * x0, c.y() + c.height() * y0), b(c.x() + c.width() * x1, c.y() + c.height() * y1);
        souris(QEvent::MouseMove, a, Qt::NoButton);
        souris(QEvent::MouseButtonPress, a, Qt::LeftButton);
        souris(QEvent::MouseMove, (a + b) / 2, Qt::LeftButton);
        souris(QEvent::MouseMove, b, Qt::LeftButton);
        souris(QEvent::MouseButtonRelease, b, Qt::NoButton);
        calme();
    };
    auto k = [&] { return m_doc->calqueChoisi(); };
    auto outil = [&](const char *nom) { commande(QStringLiteral("Affichage/Outils de la souris/") + QString::fromUtf8(nom))->trigger(); calme(); };

    if (!m_doc->comp()) {
        m_doc->nouveauProjet();
        assurerComposition();
    }
    resize(1500, 920);
    calme();
    if (QGuiApplication::screens().size() > 1)
        verifier(screen() != QGuiApplication::primaryScreen(), "fenêtre d'essai sur l'écran 2");
    m_doc->choisirListe({});
    photo("rien");
    const int hauteur = m_options->height(), y = m_vue->mapTo(this, QPoint()).y();
    verifier(m_options->isVisible() && m_options->y() > m_barre->y(), "sous la barre d'outils, sur sa ligne");

    nouveauCalque(int(Genre::Texte));
    calme();
    photo("texte");
    {   // PROPRIÉTÉS : un nombre de quatre chiffres se lit en entier à côté des flèches
        int vus = 0, coupes = 0;
        for (auto *s : findChildren<QDoubleSpinBox *>())
            if (s->property("compact").toBool() && s->isVisible()) {
                ++vus;
                auto *l = s->findChild<QLineEdit *>();
                const QString long_ = QStringLiteral("-1500,") + QString(s->decimals(), QLatin1Char('0')) + s->suffix();
                const int place = l->contentsRect().width() - 4, faut = l->fontMetrics().horizontalAdvance(long_);
                coupes += place < faut;
                if (place < faut)
                    std::printf("        %s : %d pour %d, case %d (minimum %d)\n", long_.toUtf8().constData(), place, faut, s->width(), s->minimumWidth());
            }
        verifier(vus > 5 && !coupes, qPrintable(QStringLiteral("nombres entiers dans PROPRIÉTÉS (%1 cases, %2 coupées)").arg(vus).arg(coupes)));
    }
    verifier(champ("option_taille_texte_0") && champ("option_taille_texte_0")->value() == k()->taille_texte.a1(0), "texte choisi : sa taille est affichée");
    champ("option_taille_texte_0")->setValue(80);
    verifier(k()->taille_texte.a1(0) == 80, "taille changée depuis la barre");
    auto *police = m_options->findChild<QFontComboBox *>("option_police");
    police->setCurrentFont(QFont("Georgia"));
    verifier(k()->police == QLatin1String("Georgia"), "police changée");
    const bool gras = k()->gras;
    bouton(BarreOptions::tr("Gras"))->click();
    verifier(k()->gras != gras, "gras");
    {   // Ctrl+Maj+I / O : le calque se déplace jusqu'à la tête de lecture, avec ses images clés et sans changer de durée
        const double avant = m_doc->temps(), image = 1.0 / m_doc->comp()->ips;
        m_doc->modifier(QStringLiteral("essai"), [&](Projet &p) {
            Composition *cc = p.composition(p.active);
            Calque *q = &cc->calques[cc->indice(k()->id)];
            q->rotation.ajouterCle(q->entree + 0.2, {5});
        });
        const double entree = k()->entree, longueur = k()->sortie - k()->entree;
        m_doc->allerA(1);
        const double t = m_doc->temps();
        amenerCalque(false);
        verifier(std::abs(k()->entree - t) < 1e-6 && std::abs(k()->sortie - t - longueur) < 1e-6 && std::abs(k()->rotation.cles[0].temps - t - 0.2) < 1e-6 &&
                     std::abs(k()->debut - (t - entree)) < 1e-6, "Ctrl+Maj+I : le calque commence ici, déplacé avec ses images clés");
        amenerCalque(true);
        verifier(std::abs(k()->sortie - t - image) < 1e-6 && std::abs(k()->sortie - k()->entree - longueur) < 1e-6, "Ctrl+Maj+O : le calque finit ici");
        for (int i = 0; i < 3; ++i)
            m_doc->historique.undo();
        verifier(std::abs(k()->entree - entree) < 1e-6 && k()->rotation.cles.isEmpty(), "annulé en trois fois");
        m_doc->allerA(avant);
    }
    bouton(BarreOptions::tr("Texte à droite"))->click();
    verifier(k()->alignement == 2, "texte à droite");
    const int etapes = m_doc->historique.index();
    bouton(BarreOptions::tr("Contour"))->click();
    calme();
    verifier(k()->contourner && champ("option_epaisseur"), "contour : son épaisseur apparaît");
    m_doc->historique.undo();
    calme();
    verifier(!k()->contourner && !champ("option_epaisseur") && m_doc->historique.index() == etapes, "annuler : la barre suit");
    // valeur animée : une image clé au temps courant
    m_doc->basculerAnimation(k()->id, "rotation");
    m_doc->allerA(1);
    calme();
    champ("option_rotation_0")->setValue(45);
    m_doc->allerA(0);
    calme();
    verifier(k()->rotation.cles.size() == 2 && std::abs(champ("option_rotation_0")->value()) < 0.01, "valeur animée : image clé posée, la barre suit le temps");
    m_doc->allerA(1);
    calme();
    verifier(std::abs(champ("option_rotation_0")->value() - 45) < 0.01, "valeur au temps 1 s : 45°");
    m_doc->allerA(0);
    // deux calques choisis
    const QString un = k()->id;
    nouveauCalque(int(Genre::Texte));
    const QString deux = k()->id;
    m_doc->choisirListe({un, deux});
    calme();
    champ("option_taille_texte_0")->setValue(64);
    verifier(m_doc->comp()->calque(un)->taille_texte.a1(0) == 64 && m_doc->comp()->calque(deux)->taille_texte.a1(0) == 64, "deux textes choisis : réglés ensemble");
    photo("deux-textes");

    // rectangle : masque d'office, nouvelle forme au choix, avec l'allure réglée
    m_doc->choisir(deux);
    outil("Rectangle : masque, ou nouvelle forme");
    photo("rectangle-masque");
    int n = int(m_doc->comp()->calques.size());
    tirer(0.2, 0.2, 0.5, 0.6);
    verifier(m_doc->comp()->calque(deux)->masques.size() == 1 && m_doc->comp()->calques.size() == n, "rectangle d'office : un masque sur le calque choisi");
    auto *quoi = m_options->findChild<QComboBox *>("option_dessiner");
    quoi->setCurrentIndex(2);
    emit quoi->activated(2);
    calme();
    bouton(BarreOptions::tr("Contour"))->click();
    calme();
    champ("option_epaisseur")->setValue(9);
    champ("option_arrondi")->setValue(30);
    photo("rectangle-forme");
    tirer(0.5, 0.3, 0.8, 0.7);
    verifier(m_doc->comp()->calques.size() == n + 1 && k()->genre == Genre::Forme && k()->contourner && k()->epaisseur.a1(0) == 9 && k()->arrondi.a1(0) == 30,
             "« Une nouvelle forme » : une forme, avec l'allure réglée");
    tirer(0.1, 0.1, 0.3, 0.3);
    verifier(m_doc->comp()->calques.size() == n + 2 && k()->masques.isEmpty(), "une deuxième forme de suite (pas un masque)");
    quoi->setCurrentIndex(1);
    emit quoi->activated(1);
    m_doc->choisirListe({});
    calme();
    tirer(0.6, 0.1, 0.8, 0.3);
    verifier(m_doc->comp()->calques.size() == n + 2, "« Un masque » sans calque choisi : rien n'est créé");
    photo("rectangle-sans-calque");
    m_vue->dessiner = Visionneuse::Dessiner::Auto;

    outil("Choisir et déplacer");
    m_doc->choisir(m_doc->comp()->calques.first().id);
    photo("forme");
    outil("Zoom : agrandir une partie de l'image");
    photo("zoom");
    bouton(QStringLiteral("100 %"))->click();
    verifier(std::abs(m_vue->zoom() - 1) < 1e-9, "zoom 100 %");
    bouton(BarreOptions::tr("Toute la composition dans la fenêtre"))->click();
    outil("Rotation : tourner le calque choisi");
    photo("rotation");
    bouton(QStringLiteral("+90°"))->click();
    verifier(std::abs(k()->rotation.a1(0) - 90) < 0.01, "+90°");
    bouton(BarreOptions::tr("Remettre droit"))->click();
    verifier(std::abs(k()->rotation.a1(0)) < 0.01, "remettre droit");
    outil("Point d'ancrage : le déplacer dans l'image");
    photo("ancrage");
    auto *neuf = m_options->findChild<QWidget *>("option_neuf_points");
    const QRectF avant = m_doc->rendu.contenu(m_doc->projet, *k(), 0);
    const QPointF coin = Rendu::matrice(*m_doc->comp(), *k(), 0).map(avant.topLeft());
    QMouseEvent clic(QEvent::MouseButtonPress, QPointF(2, 2), neuf->mapToGlobal(QPointF(2, 2)), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(neuf, &clic);
    verifier(std::abs(k()->ancrage.valeur[0] - avant.left()) < 0.5 && std::abs(k()->ancrage.valeur[1] - avant.top()) < 0.5
                 && QLineF(Rendu::matrice(*m_doc->comp(), *k(), 0).map(avant.topLeft()), coin).length() < 0.5,
             "ancrage dans le coin, le calque ne bouge pas");
    outil("Choisir et déplacer");

    // plume : trois points, fermer, point lisse, enlever
    QAction *plume = commande(QStringLiteral("Animation/Plume : tracés libres et masques"));
    m_doc->choisirListe({});
    plume->trigger();
    calme();
    photo("plume-rien");
    n = int(m_doc->comp()->calques.size());
    for (const QPointF &p : {QPointF(0.2, 0.8), QPointF(0.4, 0.55), QPointF(0.6, 0.8)})
        tirer(p.x(), p.y(), p.x(), p.y());
    verifier(m_doc->comp()->calques.size() == n + 1 && m_vue->etatPlume().enCours, "plume : tracé commencé");
    photo("plume-trace");
    bouton(BarreOptions::tr("Fermer le tracé"))->click();
    calme();
    verifier(decoderTrace(k()->chemin.valeur).value(0).ferme && !m_vue->etatPlume().enCours, "Fermer le tracé");
    bouton(BarreOptions::tr("Lisse / angle vif"))->click();
    calme();
    verifier(!decoderTrace(k()->chemin.valeur)[0].points.last().sortie.isNull(), "point lisse");
    bouton(BarreOptions::tr("Enlever le point"))->click();
    calme();
    verifier(decoderTrace(k()->chemin.valeur)[0].points.size() == 2 && !bouton(BarreOptions::tr("Enlever le point")), "point enlevé, le bouton s'en va");
    m_doc->choisir(deux);
    calme();
    photo("plume-masque");
    bouton(BarreOptions::tr("Inverser"))->click();
    verifier(m_doc->comp()->calque(deux)->masques[0].inverse, "masque inversé");
    {   // un masque pas encore fermé ne cache rien ; fermé, il découpe
        nouveauCalque(int(Genre::Couleur));
        calme();
        const QString fond = k()->id;
        const QImage avant = m_vue->imageCourante();
        for (const QPointF &p : {QPointF(0.2, 0.8), QPointF(0.4, 0.3), QPointF(0.6, 0.8)})
            tirer(p.x(), p.y(), p.x(), p.y());
        verifier(k()->masques.size() == 1 && m_vue->etatPlume().enCours && m_vue->imageCourante() == avant, "masque en cours de tracé : le calque reste entier");
        bouton(BarreOptions::tr("Fermer le tracé"))->click();
        calme();
        verifier(m_vue->imageCourante() != avant, "masque fermé : le calque est découpé");
        m_doc->modifier(QStringLiteral("essai"), [&](Projet &pj) {
            Composition *cc = pj.composition(pj.active);
            cc->calques.removeAt(cc->indice(fond));
        });
        m_doc->choisir(deux);
        calme();
    }
    bouton(BarreOptions::tr("Nouvelle forme à part"))->click();
    calme();
    verifier(!k(), "nouvelle forme à part : plus de calque choisi");
    plume->trigger();

    nouveauCalque(int(Genre::Dessin));
    calme();
    photo("dessin");
    bouton(BarreOptions::tr("Gomme"))->click();
    verifier(k()->gomme, "gomme");
    nouveauCalque(int(Genre::Camera));
    photo("camera");
    nouveauCalque(int(Genre::Couleur));
    photo("autre");
    verifier(m_options->height() == hauteur && m_vue->mapTo(this, QPoint()).y() == y, "même hauteur pour tous les outils : l'image ne bouge pas");
    champ("option_opacite_0")->setValue(40);
    verifier(k()->opacite.a1(0) == 40, "opacité");
    bouton(BarreOptions::tr("Aligner à gauche"))->click();
    calme();
    resize(900, 700);
    calme();
    m_doc->choisir(un);
    calme();
    auto *suite = m_options->findChild<QToolButton *>("qt_toolbar_ext_button");
    verifier(suite && suite->isVisible(), "fenêtre étroite, texte choisi : la flèche de la suite se voit");
    grab().save(dossier + QStringLiteral("/fenetre-etroite.png"));
    if (suite)
        suite->click();
    for (int i = 0; i < 6; ++i)
        calme();
    grab().save(dossier + QStringLiteral("/fenetre-etroite-suite.png"));
    verifier(champ("option_opacite_0") && champ("option_opacite_0")->isVisible(), "la flèche montre la suite");
    if (suite)
        suite->click();
    for (int i = 0; i < 6; ++i)
        calme();
    const int avec = minimumSizeHint().width();
    m_options->hide();
    calme();
    verifier(minimumSizeHint().width() == avec, QStringLiteral("la barre n'élargit pas la fenêtre (%1 ; sans elle %2)").arg(avec).arg(minimumSizeHint().width()));
    m_options->show();
    photo("etroite");
    // disposition d'avant la barre : elle garde sa ligne
    resize(1500, 920);
    m_options->hide();
    removeToolBar(m_options);
    const QByteArray ancien = saveState();
    addToolBar(Qt::TopToolBarArea, m_options);
    m_options->show();
    poserDisposition(ancien);
    calme();
    verifier(m_options->isVisible() && m_options->y() > m_barre->y(), "disposition enregistrée avant cette barre : elle reste, sur sa ligne");
    m_montrerOptions->setChecked(false);
    calme();
    verifier(!m_options->isVisible(), "menu Affichage : barre cachée");
    m_montrerOptions->setChecked(true);
    calme();
    verifier(m_options->isVisible(), "menu Affichage : barre remontrée");
    const auto facon0 = temps_affiche::facon();
    temps_affiche::regler(temps_affiche::Facon::Images);
    // règle du temps : de base, secondes numérotées et demi-secondes en trait ; plus près, les images ; plus loin, moins de nombres
    for (const double ips : {24.0, 25.0, 30.0, 29.97, 50.0, 60.0}) {
        auto regle = [&](double px) { return LigneTemps::graduations(px, ips, 0, 60, 7); };
        int nombres = 0, demis = 0, autres = 0;
        for (const auto &g : regle(80)) {
            const double f = g.temps - std::floor(g.temps);
            f < 1e-9 && !g.nombre.isEmpty() ? ++nombres : std::abs(f - 0.5) < 0.02 && g.nombre.isEmpty() ? ++demis : ++autres;
        }
        bool juste = nombres >= 60 && demis >= 60 && !autres;
        int avant = 0;
        QString pourquoi;
        for (double px = 2; px <= 4000; px *= 1.1) {
            const auto l = regle(px);
            QMap<double, bool> places;
            for (const auto &g : l)
                places[g.temps] = places.value(g.temps) || !g.nombre.isEmpty();
            double precedent = -1, dernier = -1;
            for (auto it = places.cbegin(); it != places.cend(); ++it) {
                if (precedent >= 0 && (it.key() - precedent) * px < 2.4)
                    pourquoi = QStringLiteral("traits collés à %1 px/s").arg(px);
                precedent = it.key();
                if (it.value()) {
                    if (dernier >= 0 && (it.key() - dernier) * px < 40)
                        pourquoi = QStringLiteral("nombres serrés à %1 px/s").arg(px);
                    dernier = it.key();
                }
            }
            if (places.size() != l.size())
                pourquoi = QStringLiteral("graduation en double à %1 px/s").arg(px);
            if (places.size() < avant)
                pourquoi = QStringLiteral("moins de détails en agrandissant à %1 px/s").arg(px);
            avant = int(places.size());
        }
        verifier(juste && pourquoi.isEmpty() && avant >= 60 * std::floor(ips), QStringLiteral("règle du temps à %1 images/s %2").arg(ips).arg(pourquoi));
    }
    {
        QStringList noms;
        for (const auto &g : LigneTemps::graduations(4000, 30, 4, 5, 7))
            noms << g.nombre;
        verifier(noms.contains(temps_affiche::secondeImages(4, 20)) && noms.contains(temps_affiche::secondeImages(4, 0)) && !noms.join(' ').contains(':'),
                 "de près : 4 s 20 i");
        verifier(temps_affiche::secondeImages(0, 12).startsWith("12 ") && temps_affiche::secondeImages(75, 0) == QLatin1String("1:15 s")
                     && temps_affiche::secondeImages(0, 0) == QLatin1String("0 s"), "règle : 12 i, 1:15 s, 0 s");
    }
    {   // les deux autres façons d'écrire le temps
        const auto avantFacon = temps_affiche::facon();
        verifier(facon0 == temps_affiche::Facon::Secondes, "au départ : temps en secondes");
        const auto noms = [](double px) {
            QStringList l;
            for (const auto &g : LigneTemps::graduations(px, 24, 0, 80, 7))
                if (!g.nombre.isEmpty())
                    l << g.nombre;
            return l;
        };
        const QString v = QLocale().decimalPoint();
        temps_affiche::regler(temps_affiche::Facon::Secondes);
        verifier(noms(80).mid(0, 3) == QStringList({"0", "1", "2"}) && noms(80).contains(QStringLiteral("1:15"))
                     && noms(130).mid(0, 4) == QStringList({"0", "0" + v + "50", "1", "1" + v + "50"})
                     && noms(700).mid(0, 5) == QStringList({"0", "0" + v + "25", "0" + v + "50", "0" + v + "75", "1"})
                     && temps_affiche::compteur(2.5, 24) == "2" + v + "50 s" && temps_affiche::compteur(75.5, 24) == "1:15" + v + "50 s",
                 "temps en secondes : 1, 1,50, 2");
        bool serre = false;
        for (double px = 2; px <= 4000; px *= 1.1) {
            double dernier = -1, trait = -1;
            for (const auto &g : LigneTemps::graduations(px, 24, 0, 80, 7)) {
                serre |= trait >= 0 && (g.temps - trait) * px < 2.4;
                trait = g.temps;
                if (!g.nombre.isEmpty()) {
                    serre |= dernier >= 0 && (g.temps - dernier) * px < g.nombre.size() * 7;
                    dernier = g.temps;
                }
            }
        }
        verifier(!serre, "temps en secondes : nombres et traits jamais collés");
        // chaque trait et chaque nombre de la règle : la tête de lecture s'y arrête, et le compteur dit le même temps
        for (const double ips : {12.0, 15.0, 23.976, 24.0, 25.0, 29.97, 30.0, 48.0, 50.0, 60.0, 120.0}) {
            QString faux;
            int avant = 0;
            for (double px = 60; px <= 9000; px *= 1.1) {
                const auto l = LigneTemps::graduations(px, ips, 0, 12, 7);
                if (int(l.size()) < avant)
                    faux = QStringLiteral("moins de détails à %1 px/s").arg(px);
                avant = int(l.size());
                for (const auto &g : l) {
                    if (std::abs(g.temps * ips - std::round(g.temps * ips)) > 1e-6)
                        faux = QStringLiteral("%1 s : entre deux images").arg(g.temps);
                    if (g.nombre.contains(v) && temps_affiche::compteur(g.temps, ips) != g.nombre + (ips > 100 && g.nombre.size() - g.nombre.indexOf(v) == 3 ? "0 s" : " s"))
                        faux = g.nombre + " / " + temps_affiche::compteur(g.temps, ips);
                }
            }
            verifier(faux.isEmpty() && avant >= 12 * std::floor(ips), QStringLiteral("règle en secondes à %1 images/s : que des images %2").arg(ips).arg(faux));
        }
        const auto debutRegle = [](double ips, double px) {
            QStringList l;
            for (const auto &g : LigneTemps::graduations(px, ips, 0, 1, 7))
                if (!g.nombre.isEmpty())
                    l << g.nombre;
            return l.mid(0, 4).join(' ');
        };
        verifier(debutRegle(25, 700) == QStringLiteral("0 0%120 0%140 0%160").replace("%1", v) && debutRegle(30, 700) == QStringLiteral("0 0%110 0%120 0%130").replace("%1", v)
                     && debutRegle(24, 1500) == QStringLiteral("0 0%104 0%108 0%113").replace("%1", v),
                 "règle : 0,20 à 25 images/s, 0,10 à 30, chaque image de près");
        temps_affiche::regler(temps_affiche::Facon::Numero);
        verifier(noms(80).mid(0, 3) == QStringList({"0", "24", "48"}) && temps_affiche::compteur(2.5, 24) == QLatin1String("60"), "temps en numéros d'image");
        temps_affiche::regler(temps_affiche::Facon::Images);
        verifier(temps_affiche::compteur(2.5, 24) == temps_affiche::secondeImages(2, 12), "temps en secondes et images");
        m_doc->comp()->ips = 24;
        for (int k = 0; k < 3; ++k) {
            temps_affiche::regler(temps_affiche::Facon(k));
            emit m_ligne->affichageTempsChange();
            m_ligne->toutVoir();
            m_ligne->zoomer(2.2, m_ligne->xTemps(0));
            calme();
            grab().save(dossier + QStringLiteral("/temps%1.png").arg(k));
        }
        temps_affiche::regler(avantFacon);
        emit m_ligne->affichageTempsChange();
    }
    m_doc->comp()->ips = 30;
    for (int i = 0; i < 6; ++i) {
        m_ligne->toutVoir();
        m_ligne->zoomer(std::pow(2.2, i - 1), m_ligne->xTemps(0));
        calme();
        m_ligne->viewport()->grab(QRect(0, 0, m_ligne->viewport()->width(), 60)).save(dossier + QStringLiteral("/regle%1.png").arg(i));
    }
    {   // Ctrl+Alt+A prend aussi les images clés des effets, puis « Douce » les change
        nouveauCalque(int(Genre::Ajustement));
        calme();
        const QString id = k()->id;
        m_doc->modifier(QStringLiteral("essai"), [&](Projet &pj) {
            Composition *cc = pj.composition(pj.active);
            Calque &q = cc->calques[cc->indice(id)];
            q.effets << nouvelEffet(QStringLiteral("flou_direction"));
            Propriete *r = q.effets.last().param(QStringLiteral("rayon"));
            for (const double t : {0.0, 1.0}) {
                ImageCle cle;
                cle.temps = t;
                cle.valeur = {100 * (1 - t)};
                r->cles << cle;
            }
        });
        auto lance = [&](const QString &texte) {
            for (QAction *a : findChildren<QAction *>())
                if (a->text() == texte)
                    return a->trigger(), true;
            return false;
        };
        const bool pris = lance(tr("Choisir toutes les images clés des calques choisis")) && m_doc->clesChoisies.size() == 2;
        const bool fait = lance(tr("Douce (entrée et sortie)")) && k()->effets.last().param(QStringLiteral("rayon"))->cles[0].interp != ImageCle().interp;
        verifier(pris && fait, "Ctrl+Alt+A : images clés d'un effet choisies, puis passées en vitesse douce");
    }
    // menu 3D : chaque commande, dans la vraie fenêtre
    {
        auto lancer = [&](const QString &chemin) {
            QAction *a = commande(chemin);
            if (a)
                a->trigger();
            calme();
            return a != nullptr;
        };
        auto combien = [&] { return m_doc->comp() ? int(m_doc->comp()->calques.size()) : 0; };
        m_doc->allerA(0);
        int n = combien();
        verifier(lancer(QStringLiteral("3D/Scène 3D pour commencer")) && combien() == n + 10, "menu 3D : scène pour commencer (10 calques)");
        grab().save(dossier + QStringLiteral("/fenetre-3d.png"));
        n = combien();
        verifier(lancer(QStringLiteral("3D/Ajouter une forme 3D/Sphère")) && combien() == n + 1 && k()->genre == Genre::Modele, "menu 3D : une forme");
        if (auto *l = findChild<QComboBox *>(QStringLiteral("forme3d")))
            l->setCurrentIndex(0);
        calme();
        verifier(k()->fichier == QLatin1String("forme3d:cube"), "menu 3D : changer de forme dans PROPRIÉTÉS");
        n = combien();
        verifier(lancer(QStringLiteral("3D/Mouvement de caméra/Tour complet")) && combien() == n + 2 && k()->genre == Genre::Camera, "menu 3D : mouvement de caméra");
        n = combien();
        verifier(lancer(QStringLiteral("3D/Éclairage prêt/Soleil")) && combien() == n + 2, "menu 3D : éclairage");
        verifier(lancer(QStringLiteral("3D/Environnement (reflets)/Studio photo")) && m_doc->comp()->env3d == QLatin1String("studio"), "menu 3D : environnement");
        reglerEnvironnement3D();
        calme();
        if (auto *x = findChild<QDialog *>(QStringLiteral("reglages_environnement"))) {
            x->findChild<QDoubleSpinBox *>(QStringLiteral("env_intensite"))->setValue(70);
            x->findChild<QDoubleSpinBox *>(QStringLiteral("env_rotation"))->setValue(40);
            x->findChild<QCheckBox *>(QStringLiteral("env_fond"))->setChecked(true);
            calme();
            x->grab().save(dossier + QStringLiteral("/reglages-environnement.png"));
            x->close();
        }
        calme();
        verifier(m_doc->comp()->env3d_intensite == 70 && m_doc->comp()->env3d_rotation == 40 && m_doc->comp()->env3d_fond, "menu 3D : environnement réglé");
        for (const Calque &x : m_doc->comp()->calques)
            if (x.fichier == QLatin1String("forme3d:cube")) {
                m_doc->choisir(x.id);
                break;
            }
        calme();
        if (auto *l = findChild<QComboBox *>(QStringLiteral("matiere3d"))) {
            l->setCurrentIndex(5);
            emit l->activated(5);
        }
        calme();
        verifier(k()->matiere3d && k()->metal.valeur.value(0) == 100 && k()->rugosite.valeur.value(0) == 15, "matière choisie dans PROPRIÉTÉS");
        if (auto *w = findChild<QComboBox *>(QStringLiteral("matiere3d")))
            for (QWidget *z = w; z; z = z->parentWidget())
                if (auto *q = qobject_cast<QScrollArea *>(z))
                    q->ensureWidgetVisible(w, 0, 200);
        calme();
        grab().save(dossier + QStringLiteral("/fenetre-realiste.png"));
        verifier(lancer(QStringLiteral("3D/Ajouter un texte en relief")) && k()->trois_d && k()->relief.valeur.value(0) > 0, "menu 3D : texte en relief");
        nouveauCalque(int(Genre::Forme));
        calme();
        verifier(lancer(QStringLiteral("3D/Mettre les calques choisis en relief")) && k()->trois_d && k()->relief.valeur.value(0) > 0, "menu 3D : calque mis en relief");
        for (int i = 0; i < 13; ++i)
            m_doc->historique.undo();
        calme();
    }
    // vues de travail et poignées 3D, à la souris
    {
        auto bouton = [&](QEvent::Type t, QPointF p, Qt::MouseButton b, Qt::KeyboardModifiers m = Qt::NoModifier) {
            QMouseEvent e(t, p, m_vue->mapToGlobal(p), t == QEvent::MouseMove ? Qt::NoButton : b, t == QEvent::MouseButtonRelease ? Qt::NoButton : b, m);
            QCoreApplication::sendEvent(m_vue, &e);
        };
        auto tirer = [&](QPointF a, QPointF b, Qt::MouseButton q = Qt::LeftButton) {
            bouton(QEvent::MouseButtonPress, a, q);
            for (int i = 1; i <= 6; ++i)
                bouton(QEvent::MouseMove, a + (b - a) * i / 6.0, q);
            bouton(QEvent::MouseButtonRelease, b, q);
            calme();
        };
        const Projet avant = m_doc->projet;
        m_doc->allerA(0);
        m_doc->modifier(QStringLiteral("essai"), [](Projet &p) {
            Composition *c = p.composition(p.active);
            c->calques.clear();
            c->env3d.clear();
            poserSceneDepart(*c);
        });
        calme();
        using V = Visionneuse::Vue3D;
        verifier(m_choixVue3d->isVisible() && m_choixVue3d->count() == 7, "vues de travail : la liste est là");
        const QImage camera = m_vue->imageCourante();
        QString cube;
        for (const Calque &x : m_doc->comp()->calques)
            if (x.fichier == QLatin1String("forme3d:cube"))
                cube = x.id;
        for (const auto &[v, n] : Visionneuse::vues3D()) {
            m_vue->setVue3D(v);
            m_doc->choisir(cube);
            calme();
            m_vue->grab().save(dossier + QStringLiteral("/vue3d-%1.png").arg(int(v)));
        }
        m_vue->setVue3D(V::Camera);
        calme();
        verifier(m_vue->imageCourante() == camera, "vues de travail : la vue Caméra n'a pas changé");
        // chaque flèche ne bouge que son axe, et le calque suit la souris
        bool axes = true, suit = true;
        for (const V v : {V::Camera, V::Dessus, V::Face, V::Droite, V::Libre}) {
            m_vue->setVue3D(v);
            for (int i = 0; i < 3; ++i) {
                m_doc->choisir(cube);
                calme();
                const auto l = m_vue->poignees3D();
                if (l.size() != 3) {
                    axes = false;
                    break;
                }
                const QPolygonF tr = m_vue->tracePoignee(l[i]);
                if (tr.size() != 2)
                    continue;                                  // vue par le bout
                auto place = [&] { return QVector3D(float(k()->position.a(0).value(0)), float(k()->position.a(0).value(1)), float(k()->position_z.a1(0))); };
                const QVector3D p0 = place();
                const QPointF prise = tr[0] + (tr[1] - tr[0]) * 0.8, pas = (tr[1] - tr[0]) * 0.5;
                tirer(prise, prise + pas);
                const QVector3D d = place() - p0;
                for (int j = 0; j < 3; ++j)
                    axes = axes && (j == i ? d[j] > 5 : std::abs(d[j]) < 1e-3);
                const auto apres = m_vue->tracePoignee(m_vue->poignees3D()[i]);
                const double ecart = apres.isEmpty() ? 99 : QLineF(apres[0], tr[0] + pas).length();
                if (ecart > 6)
                    std::printf("        (vue %d, axe %d : écart %.1f px)\n", int(v), i, ecart);
                suit = suit && ecart < 6;
                m_doc->historique.undo();
                calme();
            }
        }
        verifier(axes, "poignées 3D : chaque flèche ne bouge que son axe, annulé en une fois");
        verifier(suit, "poignées 3D : le calque suit la souris");
        // anneaux
        m_vue->setOutil(Visionneuse::Outil::Rotation);
        bool tourne = true;
        for (const V v : {V::Camera, V::Dessus, V::Face, V::Libre}) {
            m_vue->setVue3D(v);
            m_doc->choisir(cube);
            calme();
            const auto l = m_vue->poignees3D();
            for (int i = 0; i < l.size(); ++i) {
                const QPolygonF tr = m_vue->tracePoignee(l[i]);
                if (tr.size() < 60)
                    continue;
                auto angles = [&] { return QVector3D(float(k()->rotation_x.a1(0)), float(k()->rotation_y.a1(0)), float(k()->rotation.a1(0))); };
                const QVector3D a0 = angles();
                const QRectF b = tr.boundingRect();
                double aire = 0;
                for (int j = 0; j + 1 < tr.size(); ++j)
                    aire += tr[j].x() * tr[j + 1].y() - tr[j + 1].x() * tr[j].y();
                if (std::min(b.width(), b.height()) < 60 || std::abs(aire) / 2 < 5000)
                    continue;                                  // trop de biais pour un essai exact
                bouton(QEvent::MouseButtonPress, tr[8], Qt::LeftButton);
                for (int j = 9; j <= 14; ++j)
                    bouton(QEvent::MouseMove, tr[j], Qt::LeftButton);
                bouton(QEvent::MouseButtonRelease, tr[14], Qt::LeftButton);
                calme();
                const QVector3D d = angles() - a0;
                int change = 0;
                for (int j = 0; j < 3; ++j)
                    change += std::abs(d[j]) > 0.5;
                if (change != 1 || std::abs(d.length() - 30) > 4) {
                    std::printf("        (vue %d, anneau %d : %.1f %.1f %.1f)\n", int(v), i, d.x(), d.y(), d.z());
                    tourne = false;
                }
                m_doc->historique.undo();
                calme();
            }
        }
        verifier(tourne, "poignées 3D : les anneaux tournent de l'angle montré");
        m_vue->setOutil(Visionneuse::Outil::Choisir);
        // choisir en cliquant, déplacer dans la vue de dessus : la hauteur ne change pas
        m_vue->setVue3D(V::Dessus);
        m_doc->choisir({});
        calme();
        QPointF e;
        const Calque *kc = m_doc->comp()->calque(cube);
        m_vue->ecran3D(placeCalque3D(*m_doc->comp(), *kc, 0), &e);
        const auto p0 = kc->position.a(0);
        const double z0 = kc->position_z.a1(0);
        tirer(e, e + QPointF(20, -15));
        verifier(m_doc->choisi() == cube, "vue de dessus : clic sur le cube");
        verifier(k()->position.a(0).value(0) > p0.value(0) + 5 && std::abs(k()->position.a(0).value(1) - p0.value(1)) < 1e-6 && k()->position_z.a1(0) > z0 + 5,
                 "vue de dessus : déplacé à droite et vers le fond, pas en hauteur");
        // vue libre : tourner, avancer ; rien n'est modifié dans le projet
        m_vue->setVue3D(V::Libre);
        calme();
        const Projet figer = m_doc->projet;
        const QImage i0 = m_vue->imageCourante();
        tirer(QPointF(m_vue->width() / 2.0, 60), QPointF(m_vue->width() / 2.0 + 120, 90), Qt::RightButton);
        const QImage i1 = m_vue->imageCourante();
        m_vue->zoomer(1.5);
        verifier(i0 != i1 && i1 != m_vue->imageCourante() && figer.versJson() == m_doc->projet.versJson(), "vue libre : tourne et avance sans toucher au projet");
        // caméra à point visé : déplacée, elle regarde toujours le point
        m_vue->setVue3D(V::Camera);
        verifier(commande(QStringLiteral("3D/Ajouter une caméra à point visé")) != nullptr, "caméra à point visé : commande");
        commande(QStringLiteral("3D/Ajouter une caméra à point visé"))->trigger();
        calme();
        bool regarde = k()->genre == Genre::Camera && k()->vise;
        for (const auto &x : {QVector3D(100, -400, -900), QVector3D(2500, 700, 300), QVector3D(960, -3000, 0)}) {
            m_doc->poserPropriete(k()->id, "position", {x.x(), x.y()});
            m_doc->poserPropriete(k()->id, "position_z", {x.z()});
            calme();
            QPointF q;
            const auto v = k()->cible.a(0);
            regarde = regarde && projeter3D(*m_doc->comp(), QVector3D(float(v[0]), float(v[1]), float(v[2])), 0, &q) &&
                      QLineF(q, QPointF(m_doc->comp()->largeur / 2.0, m_doc->comp()->hauteur / 2.0)).length() < 0.5;
        }
        verifier(regarde, "caméra à point visé : le point reste au milieu de l'image");
        const Projet relu = Projet::depuisJson(m_doc->projet.versJson());
        verifier(relu.composition(relu.active)->calque(k()->id)->vise, "caméra à point visé : enregistrée et relue");
        m_vue->setVue3D(V::Libre);
        calme();
        verifier(m_vue->poignees3D().size() == 6, "caméra à point visé : flèches de la caméra et du point");
        grab().save(dossier + QStringLiteral("/fenetre-vue-libre.png"));
        // plus de 3D : retour tout seul à la vue Caméra
        m_doc->modifier(QStringLiteral("essai"), [](Projet &p) { p.composition(p.active)->calques.clear(); });
        calme();
        verifier(m_vue->vue3D() == V::Camera && !m_choixVue3d->isVisible(), "vues de travail : cachées sans 3D");
        m_doc->modifier(QStringLiteral("essai"), [&](Projet &p) { p = avant; });
        calme();
    }
    // objet 3D animé : importé, choix de l'animation, vitesse, répétition
    if (const QString objet = qEnvironmentVariable("PIXANE_ESSAI_ANIME"); !objet.isEmpty()) {
        const int avant = m_doc->comp() ? int(m_doc->comp()->calques.size()) : 0;
        importerFichiers({objet});
        calme();
        verifier(k()->genre == Genre::Modele && k()->anim3d == 0, "objet animé : bouge dès l'importation");
        auto *l = findChild<QComboBox *>(QStringLiteral("animation3d"));
        verifier(l && l->count() >= 2, "objet animé : liste des animations");
        if (l)
            l->setCurrentIndex(l->count() - 1);
        calme();
        const int derniere = k()->anim3d;
        for (auto *v : findChildren<QDoubleSpinBox *>())
            if (v->toolTip().startsWith(QStringLiteral("100 % : normale")))
                v->setValue(50);
        calme();
        for (auto *b : findChildren<QCheckBox *>())
            if (b->text() == QStringLiteral("Répéter") && b->isVisible())
                b->click();
        calme();
        verifier(derniere >= 0 && k()->anim3d == derniere && k()->anim3d_vitesse == 50 && !k()->anim3d_boucle, "objet animé : animation, vitesse et répétition réglées");
        if (auto *w = findChild<QComboBox *>(QStringLiteral("animation3d")))
            for (QWidget *z = w; z; z = z->parentWidget())
                if (auto *q = qobject_cast<QScrollArea *>(z))
                    q->ensureWidgetVisible(w, 0, 200);
        calme();
        grab().save(dossier + QStringLiteral("/fenetre-anime.png"));
        for (int i = 0; i < 20 && m_doc->comp() && int(m_doc->comp()->calques.size()) > avant; ++i)
            m_doc->historique.undo();
        calme();
        verifier(m_doc->comp() && int(m_doc->comp()->calques.size()) == avant, "objet animé : annuler");
    }
    // scène 3D en taches : importée, « Apparaître », sens, tout annuler
    if (const QString scene = qEnvironmentVariable("PIXANE_ESSAI_SCENE"); !scene.isEmpty()) {
        importerFichiers({scene});
        calme();
        const QString id = k()->id;
        verifier(k()->genre == Genre::Modele && k()->nuage, "scène 3D : importée");
        m_doc->allerA(1);
        calme();
        auto trouver = [&](const char *nom) { return findChild<QPushButton *>(QString::fromLatin1(nom)); };
        if (auto *b = trouver("points_apparaitre")) {
            for (QWidget *w = b; w; w = w->parentWidget())
                if (auto *z = qobject_cast<QScrollArea *>(w))
                    z->ensureWidgetVisible(b, 0, 300);
            b->click();
        }
        calme();
        verifier(k()->points_revele.cles.size() == 2 && std::abs(k()->points_revele.cles[1].temps - 5) < 1e-6 && k()->points_visibles.cles.size() == 2,
                 "scène 3D : « Apparaître » pose les images clés à la tête de lecture");
        m_doc->allerA(3.6);
        calme();
        grab().save(dossier + QStringLiteral("/fenetre-scene.png"));
        bool choisi = false;
        for (auto *l : findChildren<QComboBox *>())
            if (l->isVisibleTo(this) && l->findText(tr("Du centre vers les bords")) >= 0) {
                l->setCurrentIndex(2);
                choisi = true;
                break;
            }
        calme();
        verifier(choisi && k()->id == id && k()->points_sens == 2, "scène 3D : sens de l'apparition");
        m_doc->historique.undo();
        m_doc->historique.undo();
        calme();
        verifier(k() && k()->points_sens == 1 && k()->points_revele.cles.isEmpty(), "scène 3D : annuler");
    }
    m_doc->fermerProjet();
    calme();
    verifier(m_options->isVisible(), "projet fermé : sans plantage");
    photo("ferme");
    m_doc->historique.setClean();
    std::printf("\n%s (%d erreur(s))\n", erreurs ? "ÉCHEC" : "TOUT EST JUSTE", erreurs);
    std::fflush(stdout);
    return erreurs;
}
