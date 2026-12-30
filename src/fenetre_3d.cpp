// Menu « 3D » : tout ce qui sert à faire de la 3D au même endroit (objets, scènes, formes, texte en relief, caméra, lumières).
#include "agencement.h"
#include "environnement3d.h"
#include "document.h"
#include "fenetre.h"
#include "modele3d.h"
#include "rendu.h"
#include "scene3d.h"
#include "visionneuse.h"

#include <QActionGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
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
    m->addAction(tr("Ajouter une caméra à point visé"), this, [this] {
        if (!assurerComposition())
            return;
        const Composition &c = *m_doc->comp();
        Calque k = motion::nouveauCalque(Genre::Camera, c);
        const Calque *x = m_doc->calqueChoisi();
        const QVector3D v = x && x->trois_d ? placeCalque3D(c, *x, m_doc->temps()) : QVector3D(c.largeur / 2.f, c.hauteur / 2.f, 0);
        k.vise = true;
        k.cible.valeur = {v.x(), v.y(), v.z()};
        m_doc->modifier(tr("Ajouter une caméra à point visé"), [&](Projet &p) { p.composition(p.active)->calques.prepend(k); });
        m_doc->choisir(k.id);
        dire(tr("La caméra regarde toujours son point visé. Choisissez la vue Dessus ou Libre, sous l'aperçu, pour la déplacer à la souris."), 10000);
    });
    QMenu *vues = m->addMenu(tr("Vue de travail"));
    for (const auto &[v, n] : Visionneuse::vues3D())
        vues->addAction(QCoreApplication::translate("motion", n), this, [this, v = v] {
            if (m_doc->comp())
                m_vue->setVue3D(v);
        });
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
    m->addSeparator();
    QMenu *env = m->addMenu(tr("Environnement (reflets)"));
    env->addAction(tr("Aucun"), this, [this] { environnement3D(QString()); });
    for (const Info3D &x : environnements3D())
        env->addAction(nom(x.nom), this, [this, id = QString::fromLatin1(x.id)] { environnement3D(id); });
    env->addAction(tr("Image panoramique (HDR)…"), this, [this] {
        if (const QString f = choisirPanorama(this); !f.isEmpty())
            environnement3D(f);
    });
    env->addSeparator();
    env->addAction(tr("Régler l'environnement…"), this, &Fenetre::reglerEnvironnement3D);
}

// liste des vues, sous l'aperçu : montrée s'il y a de la 3D
void Fenetre::suivreVue3D()
{
    const Composition *c = m_doc->comp();
    const bool il_y_en_a = c && std::any_of(c->calques.begin(), c->calques.end(),
                                           [](const Calque &k) { return k.trois_d || k.genre == Genre::Camera || k.genre == Genre::Lumiere; });
    if (!il_y_en_a && m_vue->vue3D() != Visionneuse::Vue3D::Camera)
        return m_vue->setVue3D(Visionneuse::Vue3D::Camera);       // revient ici
    m_choixVue3d->setVisible(il_y_en_a);
    m_choixVue3d->setCurrentIndex(m_choixVue3d->findData(int(m_vue->vue3D())));
}

QString Fenetre::choisirPanorama(QWidget *parent)
{
    const QString f = QFileDialog::getOpenFileName(parent, tr("Image panoramique à 360°"), QSettings().value("dossier_import").toString(),
                                                   tr("Images panoramiques (*.hdr *.jpg *.jpeg *.png)"));
    if (!f.isEmpty())
        QSettings().setValue("dossier_import", QFileInfo(f).absolutePath());
    return f;
}

void Fenetre::environnement3D(const QString &id)
{
    if (!assurerComposition())
        return;
    if (const auto e = chargerEnvironnement(id); e && !e->ok())
        return dire(e->erreur, 9000);
    m_doc->modifier(tr("Environnement 3D"), [&](Projet &p) { p.composition(p.active)->env3d = id; });
    const auto &l = m_doc->comp()->calques;
    if (!id.isEmpty() && std::none_of(l.begin(), l.end(), [](const Calque &k) { return k.genre == Genre::Modele; }))
        dire(tr("L'environnement éclaire les objets et les formes 3D : ajoutez-en avec le menu 3D."), 9000);
}

void Fenetre::reglerEnvironnement3D()
{
    if (!assurerComposition())
        return;
    auto *d = new QDialog(this);
    d->setAttribute(Qt::WA_DeleteOnClose);
    d->setObjectName(QStringLiteral("reglages_environnement"));
    d->setWindowTitle(tr("Environnement 3D"));
    auto *f = new QFormLayout(d);
    auto *genre = new QComboBox;
    genre->setObjectName(QStringLiteral("env_genre"));
    genre->addItem(tr("Aucun"), QString());
    for (const Info3D &x : environnements3D())
        genre->addItem(QCoreApplication::translate("motion", x.nom), QString::fromLatin1(x.id));
    auto montrer = [genre](const QString &id) {                // une image choisie s'ajoute à la liste
        const QSignalBlocker b(genre);
        int i = genre->findData(id);
        if (i < 0) {
            genre->addItem(QFileInfo(id).fileName(), id);
            i = genre->count() - 1;
        }
        genre->setCurrentIndex(i);
    };
    const Composition c = *m_doc->comp();
    montrer(c.env3d);
    auto nombre = [&](const char *objet, double mini, double maxi, double pas, const QString &unite, double valeur) {
        auto *s = new QDoubleSpinBox;
        s->setObjectName(QString::fromLatin1(objet));
        s->setRange(mini, maxi);
        s->setSingleStep(pas);
        s->setDecimals(0);
        s->setSuffix(unite);
        s->setValue(valeur);
        return s;
    };
    auto *force = nombre("env_intensite", 0, 1000, 5, QStringLiteral(" %"), c.env3d_intensite);
    auto *tour = nombre("env_rotation", -360, 360, 5, QStringLiteral("°"), c.env3d_rotation);
    tour->setWrapping(true);
    auto *fond = new QCheckBox(tr("Montrer derrière la scène"));
    fond->setObjectName(QStringLiteral("env_fond"));
    fond->setChecked(c.env3d_fond);
    auto *image = new QPushButton(tr("Choisir une image…"));
    f->addRow(tr("Environnement"), genre);
    f->addRow(QString(), image);
    f->addRow(tr("Intensité"), force);
    f->addRow(tr("Tourner"), tour);
    f->addRow(fond);
    auto *aide = new QLabel(tr("Il éclaire les objets et les formes 3D et se reflète dedans. Une image panoramique à 360° (.hdr, .jpg ou .png) "
                               "donne les reflets d'un vrai lieu."));
    aide->setWordWrap(true);
    f->addRow(aide);
    auto *b = new QDialogButtonBox(QDialogButtonBox::Close);
    b->button(QDialogButtonBox::Close)->setText(tr("Fermer"));
    connect(b, &QDialogButtonBox::rejected, d, &QDialog::close);
    f->addRow(b);
    auto changer = [this](const QString &fusion, const std::function<void(Composition &)> &quoi) {
        if (m_doc->comp())
            m_doc->modifier(tr("Environnement 3D"), [&](Projet &p) { quoi(*p.composition(p.active)); }, fusion);
    };
    connect(genre, &QComboBox::currentIndexChanged, d, [this, genre](int i) { environnement3D(genre->itemData(i).toString()); });
    connect(image, &QPushButton::clicked, d, [this, d, montrer] {
        const QString x = choisirPanorama(d);
        if (x.isEmpty())
            return;
        environnement3D(x);
        if (m_doc->comp())
            montrer(m_doc->comp()->env3d);
    });
    connect(force, &QDoubleSpinBox::valueChanged, d, [changer](double v) { changer(QStringLiteral("env_i"), [v](Composition &x) { x.env3d_intensite = v; }); });
    connect(tour, &QDoubleSpinBox::valueChanged, d, [changer](double v) { changer(QStringLiteral("env_r"), [v](Composition &x) { x.env3d_rotation = v; }); });
    connect(fond, &QCheckBox::toggled, d, [changer](bool v) { changer(QString(), [v](Composition &x) { x.env3d_fond = v; }); });
    d->show();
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
