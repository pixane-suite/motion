// Outils de la souris (choisir, main, zoom, point d'ancrage), une seule propriété montrée dans la ligne de temps, et choix
// d'un extrait d'une vidéo avant de la poser dans la composition.
#include "agencement.h"
#include "document.h"
#include "fenetre.h"
#include "ligne_temps.h"
#include "media.h"
#include "panneau_proprietes.h"
#include "theme.h"
#include "visionneuse.h"

#include <QActionGroup>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

#include <cmath>
#include <functional>

using namespace motion;

namespace {

QString duree(double t)
{
    const int c = int(std::lround(std::max(0.0, t) * 100));
    return QStringLiteral("%1:%2,%3").arg(c / 6000).arg(c / 100 % 60, 2, 10, QLatin1Char('0')).arg(c % 100, 2, 10, QLatin1Char('0'));
}

// Image de la vidéo, gardée à ses proportions
class Ecran : public QWidget
{
public:
    QImage image;
    QSize sizeHint() const override { return {720, 405}; }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(rect(), QColor(theme::courantes().canevas));
        if (image.isNull())
            return;
        QRect r(QPoint(), image.size().scaled(size(), Qt::KeepAspectRatio));
        r.moveCenter(rect().center());
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(r, image);
    }
};

// Toute la durée de la vidéo : l'extrait en couleur (ses deux bords se tirent), le trait du moment affiché
class BarreExtrait : public QWidget
{
public:
    double total = 1, debut = 0, fin = 1, temps = 0;
    std::function<void()> bouge;        // moment affiché changé
    BarreExtrait()
    {
        setFixedHeight(fontMetrics().height() * 2);
        setMouseTracking(true);
    }

protected:
    double x(double t) const { return 8 + (width() - 16) * t / total; }
    double t(double px) const { return std::clamp((px - 8) / (width() - 16) * total, 0.0, total); }
    int bord(double px) const { return std::abs(px - x(debut)) < 7 ? 1 : std::abs(px - x(fin)) < 7 ? 2 : 0; }
    void paintEvent(QPaintEvent *) override
    {
        const auto &c = theme::courantes();
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r(x(0), height() * 0.3, x(total) - x(0), height() * 0.4);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(c.bordure));
        p.drawRoundedRect(r, 4, 4);
        p.setBrush(QColor(c.accent));
        p.drawRoundedRect(QRectF(x(debut), r.y(), std::max(2.0, x(fin) - x(debut)), r.height()), 4, 4);
        for (double b : {debut, fin})
            p.drawRoundedRect(QRectF(x(b) - 3, 2, 6, height() - 4), 3, 3);
        p.setPen(QPen(QColor(c.texte), 2));
        p.drawLine(QPointF(x(temps), 0), QPointF(x(temps), height()));
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        m_bord = bord(e->position().x());
        m_tenu = true;
        mouseMoveEvent(e);
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        const double px = e->position().x();
        if (!m_tenu) {
            setCursor(bord(px) ? Qt::SizeHorCursor : Qt::PointingHandCursor);
            return;
        }
        temps = t(px);
        if (m_bord == 1)
            temps = debut = std::min(temps, fin - 0.04);
        else if (m_bord == 2)
            temps = fin = std::max(temps, debut + 0.04);
        if (bouge)
            bouge();
        update();
    }
    void mouseReleaseEvent(QMouseEvent *) override { m_tenu = false; }

private:
    int m_bord = 0;
    bool m_tenu = false;
};

} // namespace

void Fenetre::unSeulOutil(const QString &chemin, bool oui)
{
    if (oui)
        for (const char *c : {"Animation/Plume : tracés libres et masques", "Animation/Marionnette : planter et tirer des épingles",
                              "Animation/Enregistrer un mouvement à la souris (position)"})
            if (QAction *b = commande(QString::fromUtf8(c)); b && QString::fromUtf8(c) != chemin)
                b->setChecked(false);
    if (oui)
        m_vue->setOutil(Visionneuse::Outil::Choisir);
    if (QAction *f = commande(QStringLiteral("Affichage/Outils de la souris/Choisir et déplacer")))
        f->setChecked(!oui && m_vue->outil() == Visionneuse::Outil::Choisir);
}

void Fenetre::creerMenuOutils(QMenu *affichage, QMenu *calque)
{
    // --- souris dans l'image
    QMenu *m = affichage->addMenu(tr("Outils de la souris"));
    auto *g = new QActionGroup(m);
    g->setExclusionPolicy(QActionGroup::ExclusionPolicy::ExclusiveOptional);   // aucun allumé pendant la plume
    const struct { Visionneuse::Outil o; QString nom, aide; const char *touche; } l[] = {
        {Visionneuse::Outil::Choisir, tr("Choisir et déplacer"), {}, "V"},
        {Visionneuse::Outil::Main, tr("Main : déplacer la vue"), tr("Main : tirez l'image pour voir une autre partie. V pour revenir."), "H"},
        {Visionneuse::Outil::Zoom, tr("Zoom : agrandir une partie de l'image"),
         tr("Zoom : entourez ce que vous voulez voir de près. Un clic : plus près ; Alt + clic : plus loin. V pour revenir."), "Z"},
        {Visionneuse::Outil::Rotation, tr("Rotation : tourner le calque choisi"),
         tr("Rotation : tirez n'importe où, le calque choisi tourne autour de son point d'ancrage (Maj : par 15°). V pour revenir."), "W"},
        {Visionneuse::Outil::Rectangle, tr("Rectangle : masque, ou nouvelle forme"),
         tr("Rectangle : tirez dans l'image. Calque choisi : un masque ; aucun calque choisi : une forme. Maj : un carré. V pour revenir."), "Q"},
        {Visionneuse::Outil::Ellipse, tr("Ellipse : masque, ou nouvelle forme"),
         tr("Ellipse : tirez dans l'image. Calque choisi : un masque ; aucun calque choisi : une forme. Maj : un cercle. V pour revenir."), "Shift+Q"},
        {Visionneuse::Outil::Ancrage, tr("Point d'ancrage : le déplacer dans l'image"),
         tr("Point d'ancrage : tirez-le où vous voulez, le calque ne bouge pas. Il se colle au milieu et aux coins (Ctrl : libre). V pour revenir."), "Y"}};
    for (const auto &x : l) {
        QAction *a = m->addAction(x.nom);
        a->setCheckable(true);
        a->setShortcut(QKeySequence(QString::fromLatin1(x.touche)));
        a->setChecked(x.o == Visionneuse::Outil::Choisir);
        g->addAction(a);
        connect(a, &QAction::triggered, this, [this, a, o = x.o, aide = x.aide] {
            if (o != Visionneuse::Outil::Choisir)      // un seul outil à la fois
                for (const char *c : {"Animation/Plume : tracés libres et masques", "Animation/Marionnette : planter et tirer des épingles",
                                      "Animation/Enregistrer un mouvement à la souris (position)"})
                    if (QAction *b = commande(QString::fromUtf8(c)))
                        b->setChecked(false);
            m_vue->setOutil(o);
            a->setChecked(true);
            dire(aide, aide.isEmpty() ? 1 : 12000);
        });
        connect(m_vue, &Visionneuse::outilChange, a, [this, a, o = x.o] { a->setChecked(m_vue->outil() == o); });
    }
    connect(m_vue, &Visionneuse::message, this, [this](const QString &t) { dire(t, 6000); });

    // --- une seule propriété dans la ligne de temps
    QMenu *s = calque->addMenu(tr("Montrer seulement dans la ligne de temps"));
    const QPair<const char *, const char *> props[] = {{"position", "P"}, {"echelle", "S"}, {"rotation", "R"}, {"opacite", "T"}, {"ancrage", "A"}};
    for (const auto &[prop, touche] : props)
        s->addAction(nomPropriete(prop), this, [this, prop] {
            if (m_doc->choisis().isEmpty())
                return dire(tr("Choisissez d'abord un ou plusieurs calques."), 5000);
            m_ligne->montrerSeulement(QString::fromLatin1(prop));
            m_props->montrer(QString::fromLatin1(prop));
        })->setShortcut(QKeySequence(QString::fromLatin1(touche)));

    calque->addAction(tr("Point d'ancrage au milieu du calque"), this, [this] {
        const QStringList ids = m_doc->choisis();
        const double t = m_doc->temps();
        if (ids.isEmpty() || !m_doc->comp())
            return dire(tr("Choisissez d'abord un ou plusieurs calques."), 5000);
        m_doc->modifier(tr("Point d'ancrage au milieu du calque"), [&](Projet &p) {
            Composition *c = p.composition(p.active);
            for (Calque &k : c->calques)
                if (ids.contains(k.id) && !k.verrou)
                    if (const QRectF r = m_doc->rendu.contenu(p, k, t); !r.isEmpty())
                        deplacerAncrage(*c, k, t, r.center());
        });
        m_doc->finGeste();
    })->setShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+Home")));
}

void Fenetre::poserExtrait(const QString &fichier, double a, double b, bool pousser)
{
    const Media *md = m_doc->projet.media(fichier);
    const Composition *c = m_doc->comp();
    if (!md || !c || b <= a)
        return;
    const double t = m_doc->temps() < c->duree - 1.5 / c->ips ? m_doc->temps() : 0;
    Calque k = motion::nouveauCalque(Genre::Video, *c);
    k.fichier = md->fichier;
    k.nom = md->nom;
    k.debut = t - a;                                   // le début de l'extrait à la tête de lecture
    k.entree = t;
    k.sortie = std::min(c->duree, t + b - a);
    k.largeur = md->largeur;
    k.hauteur = md->hauteur;
    k.ancrage.valeur = {md->largeur / 2.0, md->hauteur / 2.0};
    const double f = std::min(1.0, std::min(double(c->largeur) / md->largeur, double(c->hauteur) / md->hauteur));
    k.echelle.valeur = {f * 100, f * 100};
    m_doc->modifier(tr("Poser un extrait"), [&](Projet &p) {
        QVector<Calque> &l = p.composition(p.active)->calques;
        for (int i = 0; pousser && i < l.size(); ++i) {       // la suite commence après l'extrait ; un calque à cheval est coupé
            if (l[i].verrou || l[i].sortie <= t + 1e-6)
                continue;
            if (l[i].entree < t - 1e-6) {
                Calque suite = l[i];
                suite.id = nouvelId("c");
                suite.entree = t;
                l[i].sortie = t;
                l.insert(i++, suite);
                decalerCalque(l[i - 1], b - a);
            } else {
                decalerCalque(l[i], b - a);
            }
        }
        l.prepend(k);
    });
    m_doc->finGeste();
    m_doc->choisir(k.id);
}

void Fenetre::choisirExtrait(const QString &fichier)
{
    const Media *md = m_doc->projet.media(fichier);
    if (!md || md->duree <= 0 || md->largeur <= 0)
        return;
    const double total = md->duree, image = 1.0 / std::max(1.0, md->ips);
    assurerComposition();
    QDialog d(this);
    d.setWindowTitle(tr("Choisir un extrait : %1").arg(md->nom));
    auto *v = new QVBoxLayout(&d);
    auto *ecran = new Ecran;
    ecran->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    ecran->setMinimumSize(320, 180);
    v->addWidget(ecran, 1);
    auto *barre = new BarreExtrait;
    barre->setObjectName("barre_extrait");
    ecran->setObjectName("ecran_extrait");
    barre->total = barre->fin = total;
    v->addWidget(barre);
    auto *h = new QHBoxLayout;
    auto bouton = [&](const QString &nom, const QString &aide, const char *touche) {
        auto *b = new QPushButton(nom);
        b->setToolTip(aide);
        b->setAutoDefault(false);
        b->setShortcut(QKeySequence(QString::fromLatin1(touche)));
        h->addWidget(b);
        return b;
    };
    auto *lire = bouton(tr("Lire"), tr("Lire ou arrêter (Espace)"), "Space");
    auto *debut = bouton(tr("Début ici"), tr("L'extrait commence au moment affiché (I)"), "I");
    auto *fin = bouton(tr("Fin ici"), tr("L'extrait finit au moment affiché (O)"), "O");
    h->addStretch();
    auto *info = new QLabel;
    h->addWidget(info);
    v->addLayout(h);
    auto *pousser = new QCheckBox(tr("Pousser la suite (les autres calques commencent après l'extrait)"));
    v->addWidget(pousser);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    bb->button(QDialogButtonBox::Ok)->setText(tr("Poser dans la composition"));
    connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    v->addWidget(bb);

    Videos videos;
    auto montrer = [&] {
        if (const QImage i = videos.image(fichier, std::min(barre->temps, total - image)); !i.isNull())
            ecran->image = i;
        ecran->update();
        barre->update();
        info->setText(tr("%1   (extrait : %2 à %3, soit %4 s)").arg(duree(barre->temps), duree(barre->debut), duree(barre->fin),
                                                                       locale().toString(barre->fin - barre->debut, 'f', 1)));
    };
    barre->bouge = montrer;
    QTimer tic;
    QElapsedTimer horloge;
    double depart = 0;
    auto arreter = [&] {
        tic.stop();
        lire->setText(tr("Lire"));
    };
    connect(&tic, &QTimer::timeout, &d, [&] {
        barre->temps = std::min(total, depart + horloge.elapsed() / 1000.0);
        if (barre->temps >= total)
            arreter();
        montrer();
    });
    connect(lire, &QPushButton::clicked, &d, [&] {
        if (tic.isActive())
            return arreter();
        depart = barre->temps >= total - image ? barre->debut : barre->temps;
        horloge.start();
        tic.start(std::max(15, int(image * 1000)));
        lire->setText(tr("Arrêter"));
    });
    connect(debut, &QPushButton::clicked, &d, [&] {
        barre->debut = std::min(barre->temps, total - image);
        if (barre->fin <= barre->debut)
            barre->fin = total;
        montrer();
    });
    connect(fin, &QPushButton::clicked, &d, [&] {
        barre->fin = std::max(barre->temps, image);
        if (barre->debut >= barre->fin)
            barre->debut = 0;
        montrer();
    });
    montrer();
    d.resize(800, 600);
    if (d.exec() == QDialog::Accepted)
        poserExtrait(fichier, barre->debut, barre->fin, pousser->isChecked());
}
