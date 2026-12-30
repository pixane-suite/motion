// Menu « 3D » : tout ce qui sert à faire de la 3D au même endroit (objets, scènes, formes, texte en relief, caméra, lumières).
#include "agencement.h"
#include "document.h"
#include "fenetre.h"
#include "modele3d.h"
#include "rendu.h"
#include "scene3d.h"

#include <QActionGroup>
#include <QCoreApplication>
#include <QFileDialog>
#include <QFileInfo>
#include <QLocale>
#include <QMenu>
#include <QMenuBar>
#include <QSettings>

#include <cmath>

using namespace motion;

void Fenetre::creerMenu3D()
{
    auto nom = [](const char *s) { return QCoreApplication::translate("motion", s); };
    QMenu *m = menuBar()->addMenu(tr("&3D"));
    m->addAction(tr("Scène 3D pour commencer"), this, [this] {
        if (!assurerComposition())
            return;
        m_doc->modifier(tr("Scène 3D pour commencer"), [](Projet &p) { poserSceneDepart(*p.composition(p.active)); });
        dire(tr("Sol, formes, texte, lumières et caméra sont des calques : changez-les, supprimez-les, ajoutez les vôtres."), 10000);
    });
    m->addSeparator();
    m->addAction(tr("Importer un objet ou une scène 3D…"), this, [this] {
        const QStringList f = QFileDialog::getOpenFileNames(this, tr("Importer un objet ou une scène 3D"),
                                                            QSettings().value("dossier_import").toString(),
                                                            tr("Objets 3D (%1)").arg(extensionsObjets3D().join(' ')));
        if (f.isEmpty())
            return;
        QSettings().setValue("dossier_import", QFileInfo(f.first()).absolutePath());
        importerFichiers(f);
    });
    QMenu *formes = m->addMenu(tr("Ajouter une forme 3D"));
    for (const Info3D &x : formes3D())
        formes->addAction(nom(x.nom), this, [this, id = QString::fromLatin1(x.id)] {
            if (!assurerComposition())
                return;
            const Calque k = calqueForme3D(id, *m_doc->comp());
            m_doc->modifier(tr("Nouveau calque : %1").arg(k.nom), [&](Projet &p) {
                QVector<Calque> &l = p.composition(p.active)->calques;
                id == QLatin1String("sol") ? l.append(k) : l.prepend(k);   // le sol, derrière tout
            });
            m_doc->choisir(k.id);
        });
    m->addAction(tr("Ajouter un texte en relief"), this, [this] {
        if (!assurerComposition())
            return;
        Calque k = motion::nouveauCalque(Genre::Texte, *m_doc->comp());
        k.trois_d = true;
        k.taille_texte.valeur = {std::round(m_doc->comp()->hauteur * 0.2)};
        k.relief.valeur = {std::round(m_doc->comp()->hauteur * 0.05)};
        k.rotation_y.valeur = {-25};
        m_doc->modifier(tr("Ajouter un texte en relief"), [&](Projet &p) { p.composition(p.active)->calques.prepend(k); });
        m_doc->choisir(k.id);
    });
    m->addAction(tr("Mettre les calques choisis en relief"), this, [this] {
        const QStringList ids = m_doc->choisis();
        auto possible = [](const Calque &k) {
            return k.genre != Genre::Son && k.genre != Genre::Nul && k.genre != Genre::Ajustement && k.genre != Genre::Camera &&
                   k.genre != Genre::Lumiere && k.genre != Genre::Modele && !k.verrou;
        };
        const Composition *c = m_doc->comp();
        if (!c || std::none_of(c->calques.begin(), c->calques.end(), [&](const Calque &k) { return ids.contains(k.id) && possible(k); }))
            return dire(tr("Choisissez d'abord un texte, une forme, un logo ou une image."));
        m_doc->modifier(tr("Mettre les calques choisis en relief"), [&](Projet &p) {
            Composition *cc = p.composition(p.active);
            for (Calque &k : cc->calques)
                if (ids.contains(k.id) && possible(k)) {
                    k.trois_d = true;
                    if (!k.relief.animee() && k.relief.valeur.value(0) <= 0)
                        k.relief.valeur = {std::round(cc->hauteur * 0.04)};
                    if (!k.rotation_y.animee() && k.rotation_y.valeur.value(0) == 0)
                        k.rotation_y.valeur = {-25};     // de biais : l'épaisseur se voit
                }
        });
    });
    m->addSeparator();

    QMenu *mouv = m->addMenu(tr("Mouvement de caméra"));
    for (int i = 0; i < mouvementsCamera().size(); ++i)
        mouv->addAction(nom(mouvementsCamera()[i].nom), this, [this, i] { mouvementCamera(i); });
    mouv->addSeparator();
    QMenu *durees = mouv->addMenu(tr("Durée"));
    auto *groupe = new QActionGroup(durees);
    const double actuelle = QSettings().value("camera/duree", 5.0).toDouble();
    for (const double d : {2.0, 3.0, 5.0, 8.0, 12.0, 20.0}) {
        QAction *a = durees->addAction(tr("%1 s").arg(QLocale().toString(d, 'g', 3)));
        a->setCheckable(true);
        a->setChecked(std::abs(d - actuelle) < 1e-6);
        groupe->addAction(a);
        connect(a, &QAction::triggered, this, [d] { QSettings().setValue("camera/duree", d); });
    }
    m->addAction(tr("Ajouter une caméra"), this, [this] { nouveauCalque(int(Genre::Camera)); });
    m->addSeparator();
    QMenu *lum = m->addMenu(tr("Éclairage prêt"));
    for (int i = 0; i < eclairages3D().size(); ++i)
        lum->addAction(nom(eclairages3D()[i].nom), this, [this, i] {
            if (!assurerComposition())
                return;
            const bool deja = std::any_of(m_doc->comp()->calques.begin(), m_doc->comp()->calques.end(),
                                          [](const Calque &k) { return k.genre == Genre::Lumiere && k.visible; });
            m_doc->modifier(tr("Éclairage prêt"), [&](Projet &p) { poserEclairage(*p.composition(p.active), i); });
            if (deja)
                dire(tr("Ces lumières s'ajoutent à celles qui étaient là : supprimez les anciennes si l'image est trop claire."), 9000);
        });
    m->addAction(tr("Ajouter une lumière"), this, [this] { nouveauCalque(int(Genre::Lumiere)); });
}

void Fenetre::mouvementCamera(int n)
{
    if (!assurerComposition())
        return;
    const Composition *c = m_doc->comp();
    double t = m_doc->temps();
    if (t > c->duree - 1.5 / c->ips)
        t = 0;
    // autour du calque 3D choisi, sinon du centre de l'image
    QVector3D centre(float(c->largeur / 2.0), float(c->hauteur / 2.0), 0);
    const Calque *k = m_doc->calqueChoisi();
    if (k && k->trois_d && k->genre != Genre::Camera && k->genre != Genre::Lumiere)
        centre = placeCalque3D(*c, *k, t);
    const double duree = std::min(QSettings().value("camera/duree", 5.0).toDouble(), c->duree - t);
    const bool plat = std::none_of(c->calques.begin(), c->calques.end(), [](const Calque &x) {
        return x.trois_d && x.genre != Genre::Nul && x.genre != Genre::Camera && x.genre != Genre::Lumiere; });
    QString id;
    m_doc->modifier(tr("Mouvement de caméra"), [&](Projet &p) { id = poserMouvementCamera(*p.composition(p.active), n, centre, t, duree); });
    m_doc->choisir(id);
    if (plat)
        dire(tr("La caméra bouge, mais aucun calque n'est en 3D : cochez « Calque 3D » dans PROPRIÉTÉS, ou ajoutez une forme avec le menu 3D."), 12000);
    else
        dire(tr("Caméra posée ; ses images clés se changent dans la ligne de temps (calques « Caméra » et « Centre de la caméra »)."), 8000);
}
