#include "barre_options.h"

#include "agencement.h"
#include "document.h"
#include "glisseur.h"
#include "icones.h"
#include "rendu.h"
#include "theme.h"
#include "trace.h"
#include "visionneuse.h"

#include <QColorDialog>
#include <QComboBox>
#include <QFontComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMainWindow>
#include <QPainter>
#include <QScopedValueRollback>
#include <QSettings>
#include <QSignalBlocker>
#include <QToolButton>

using namespace motion;

namespace {

// Les neuf places du point d'ancrage (coins, milieux des bords, milieu)
class NeufPoints : public QWidget
{
public:
    std::function<void(int, int)> choisi;   // colonne et ligne, 0 à 2
    NeufPoints()
    {
        const int c = fontMetrics().height() + 6;
        setFixedSize(c, c);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::NoFocus);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        const auto &c = theme::courantes();
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const double u = width() / 3.0;
        p.setPen(QPen(QColor(c.bordure), 1));
        p.drawRect(QRectF(u / 2, u / 2, 2 * u, 2 * u));
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(c.texte));
        for (int i = 0; i < 9; ++i)
            p.drawRect(QRectF((i % 3 + 0.5) * u - 2, (i / 3 + 0.5) * u - 2, 4, 4));
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() == Qt::LeftButton && choisi)
            choisi(std::clamp(int(e->position().x() * 3 / width()), 0, 2), std::clamp(int(e->position().y() * 3 / height()), 0, 2));
    }
};

} // namespace

BarreOptions::BarreOptions(Document *doc, Visionneuse *vue, QMainWindow *fenetre)
    : QToolBar(tr("Barre d'options"), fenetre), m_doc(doc), m_vue(vue), m_fenetre(fenetre)
{
    setObjectName("barre_options");
    setMovable(false);
    // fenêtre étroite : la suite derrière cette flèche (celle de Qt est noire sur fond sombre)
    if (auto *suite = findChild<QToolButton *>(QStringLiteral("qt_toolbar_ext_button"))) {
        suite->setProperty("icone", "cle_suiv");
        suite->setIcon(icones::icone("cle_suiv", 20));
        suite->setStyleSheet(QStringLiteral("QToolButton { padding: 0; }"));
        suite->setToolTip(tr("La suite des réglages"));
    }
    remplir();
    int h = 0;
    for (const Element &e : m_elements)
        h = std::max(h, widgetForAction(e.action)->sizeHint().height());
    setMinimumHeight(h + 8);             // toujours la même hauteur : l'image ne saute pas d'un outil à l'autre
    connect(doc, &Document::change, this, &BarreOptions::actualiser);
    connect(doc, &Document::selectionChange, this, &BarreOptions::actualiser);
    connect(doc, &Document::compositionChange, this, &BarreOptions::actualiser);
    connect(doc, &Document::tempsChange, this, &BarreOptions::actualiser);
    connect(vue, &Visionneuse::outilChange, this, &BarreOptions::actualiser);
    connect(vue, &Visionneuse::plumeChange, this, &BarreOptions::actualiser);
    connect(vue, &Visionneuse::zoomChange, this, &BarreOptions::actualiser);
}

void BarreOptions::seuleSurSaLigne()
{
    if (!m_fenetre->toolBarBreak(this))
        m_fenetre->insertToolBarBreak(this);
}

void BarreOptions::showEvent(QShowEvent *e)
{
    QToolBar::showEvent(e);
    actualiser();
}

void BarreOptions::changeEvent(QEvent *e)
{
    QToolBar::changeEvent(e);
    if (e->type() == QEvent::StyleChange)    // thème clair / sombre
        for (auto *b : findChildren<QToolButton *>())
            if (const QString n = b->property("icone").toString(); !n.isEmpty())
                b->setIcon(icones::icone(n, 20));
}

BarreOptions::Sujet BarreOptions::sujet() const
{
    if (!m_doc->comp())
        return Rien;
    if (m_vue->plume())
        return Plume;
    const Calque *k = m_doc->calqueChoisi();
    switch (m_vue->outil()) {
    case Visionneuse::Outil::Main:
    case Visionneuse::Outil::Zoom: return Vue;
    case Visionneuse::Outil::Rectangle:
    case Visionneuse::Outil::Ellipse: return Dessiner;
    case Visionneuse::Outil::Rotation: return k ? Rotation : Rien;
    case Visionneuse::Outil::Ancrage: return k ? Ancrage : Rien;
    default: break;
    }
    if (!k)
        return Rien;
    if (k->genre == Genre::Dessin || k->peindre)
        return Dessin;
    return k->genre == Genre::Texte ? Texte : k->genre == Genre::Forme ? Forme : Autre;
}

void BarreOptions::actualiser()
{
    if (m_occupe || !isVisible())
        return;
    QScopedValueRollback<bool> garde(m_occupe, true);
    const Sujet s = sujet();
    for (const Element &e : std::as_const(m_elements)) {
        const bool vu = (e.sujets & s) && (!e.quand || e.quand());
        if (vu && e.maj)
            e.maj();
        if (e.action->isVisible() != vu)
            e.action->setVisible(vu);
    }
}

void BarreOptions::rendreClavier() { m_vue->setFocus(); }

void BarreOptions::surCalques(const QString &titre, const std::function<void(Calque &)> &f, const QString &fusion)
{
    const Calque *k = m_doc->calqueChoisi();
    if (!k)
        return;
    const QString id = k->id;
    const Genre g = k->genre;
    const QStringList ids = m_doc->choisis();
    m_doc->modifier(titre, [&](Projet &p) {
        for (Calque &x : p.composition(p.active)->calques)
            if (x.id == id || (ids.contains(x.id) && x.genre == g && !x.verrou))
                f(x);
    }, fusion);
}

void BarreOptions::poser(QWidget *w, int sujets, std::function<bool()> quand, std::function<void()> maj)
{
    QAction *a = addWidget(w);
    a->setVisible(false);
    m_elements.append({a, sujets, std::move(quand), std::move(maj)});
}

void BarreOptions::titre(const QString &t, int sujets, std::function<bool()> quand)
{
    auto *l = new QLabel(t);
    l->setObjectName("discret");
    l->setContentsMargins(6, 0, 0, 0);
    poser(l, sujets, std::move(quand));
}

QToolButton *BarreOptions::bouton(const QString &icone, const QString &texte, const QString &aide, const std::function<void()> &f)
{
    auto *b = new QToolButton;
    if (icone.isEmpty()) {
        b->setText(texte);
        b->setProperty("cadre", true);       // un mot seul ne ressemble pas à un bouton
    }
    b->setProperty("icone", icone);
    if (!icone.isEmpty())
        b->setIcon(icones::icone(icone, 20));
    b->setToolTip(aide);
    b->setAutoRaise(true);
    b->setFocusPolicy(Qt::NoFocus);
    if (f)
        connect(b, &QToolButton::clicked, this, f);
    return b;
}

QToolButton *BarreOptions::bascule(const QString &icone, const QString &texte, const QString &aide, int sujets, std::function<bool()> lire,
                                   std::function<void(bool)> ecrire, std::function<bool()> quand)
{
    auto *b = bouton(icone, texte, aide, {});
    b->setCheckable(true);
    connect(b, &QToolButton::clicked, this, [this, ecrire](bool oui) {
        ecrire(oui);
        m_doc->finGeste();
        actualiser();
    });
    poser(b, sujets, std::move(quand), [b, lire] { b->setChecked(lire()); });
    return b;
}

QDoubleSpinBox *BarreOptions::nombre(const QString &nom, const QString &aide, int sujets, double min, double max, double pas, const QString &unite,
                                     std::function<double()> lire, std::function<void(double)> ecrire, std::function<bool()> quand)
{
    auto *s = new QDoubleSpinBox;
    s->setRange(min, max);
    s->setSingleStep(pas);
    s->setDecimals(1);
    s->setSuffix(unite);
    s->setKeyboardTracking(false);
    s->setButtonSymbols(QAbstractSpinBox::NoButtons);
    s->setToolTip(aide);
    s->setFixedWidth(s->fontMetrics().horizontalAdvance(QStringLiteral("-0000,0") + unite) + s->fontMetrics().averageCharWidth() * 2 + 10);
    new Glisseur(s, m_doc);
    connect(s, &QDoubleSpinBox::valueChanged, this, [this, ecrire](double v) {
        ecrire(v);
        actualiser();
    });
    connect(s, &QDoubleSpinBox::editingFinished, m_doc, &Document::finGeste);
    if (auto *l = s->findChild<QLineEdit *>())
        connect(l, &QLineEdit::returnPressed, this, &BarreOptions::rendreClavier, Qt::QueuedConnection);
    QWidget *w = s;
    if (!nom.isEmpty()) {                   // le nom et son champ passent ensemble derrière la flèche
        w = new QWidget;
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(6, 0, 0, 0);
        h->setSpacing(4);
        auto *l = new QLabel(nom);
        l->setObjectName("discret");
        h->addWidget(l);
        h->addWidget(s);
    }
    poser(w, sujets, std::move(quand), [s, lire] {
        QSignalBlocker b(s);
        s->setValue(lire());
    });
    return s;
}

void BarreOptions::valeur(const QString &prop, int rang, const QString &nom, int sujets, double min, double max, double pas, const QString &unite,
                          std::function<bool()> quand)
{
    auto *s = nombre(nom, nomPropriete(prop), sujets, min, max, pas, unite, [this, prop, rang] {
        Calque *k = m_doc->calqueChoisi();
        const Propriete *p = k ? trouverPropriete(*k, prop) : nullptr;
        return p ? p->brut(m_doc->temps()).value(rang) : 0.0;
    }, [this, prop, rang](double v) {
        const double t = m_doc->temps();
        const bool liee = prop == QLatin1String("echelle");      // un seul champ : l'image garde ses proportions
        surCalques(tr("Changer : %1").arg(nomPropriete(prop)), [&](Calque &x) {
            Propriete *p = trouverPropriete(x, prop);
            if (!p)
                return;
            auto w = p->brut(t);
            if (rang >= w.size())
                return;
            if (liee && w.size() > 1)
                w[1] = std::abs(w[0]) > 1e-6 && std::abs(w[1]) > 1e-6 ? w[1] * v / w[0] : v;
            w[rang] = v;
            p->poser(t, w);
        }, QStringLiteral("champ-") + prop);
    }, std::move(quand));
    s->setObjectName(QStringLiteral("option_%1_%2").arg(prop).arg(rang));
}

void BarreOptions::couleur(const QString &nom, const QString &aide, int sujets, std::function<QColor()> lire, std::function<void(QColor)> ecrire,
                           std::function<bool()> quand)
{
    if (!nom.isEmpty())
        titre(nom, sujets, quand);
    auto *b = bouton({}, {}, aide, [this, aide, lire, ecrire] {
        const QColor c = QColorDialog::getColor(lire(), m_fenetre, aide, QColorDialog::ShowAlphaChannel);
        if (!c.isValid())
            return;
        ecrire(c);
        m_doc->finGeste();
        actualiser();
    });
    const int h = b->fontMetrics().height();
    b->setFixedSize(h * 2 + 6, h + 6);
    poser(b, sujets, std::move(quand), [b, lire] {
        const QString n = lire().name();
        if (b->property("c").toString() == n)
            return;
        b->setProperty("c", n);
        b->setStyleSheet(QStringLiteral("QToolButton { background: %1; border: 1px solid #888; border-radius: 4px; }").arg(n));
    });
}

void BarreOptions::remplir()
{
    const QString px = QStringLiteral(" px"), pc = QStringLiteral(" %"), dg = QStringLiteral(" °");
    auto calque = [this] { return m_doc->calqueChoisi(); };

    // ---- rien de choisi
    {
        auto *l = new QLabel;
        l->setObjectName("discret");
        l->setContentsMargins(6, 0, 6, 0);
        poser(l, Rien, {}, [this, l] {
            const Composition *c = m_doc->comp();
            l->setText(!c ? tr("Importez un fichier ou créez une composition.")
                          : tr("%1 : %2 × %3, %4 images/s. Cliquez sur un calque : ses réglages s'affichent ici.")
                                .arg(c->nom).arg(c->largeur).arg(c->hauteur).arg(locale().toString(c->ips, 'g', 4)));
        });
        poser(bouton({}, tr("Réglages de la composition…"), tr("Taille, durée, images par seconde"), [this] { emit reglagesCompositionDemandes(); }),
              Rien, [this] { return m_doc->comp() != nullptr; });
    }

    // ---- main, zoom
    poser(bouton("ajuster", {}, tr("Toute la composition dans la fenêtre"), [this] { m_vue->ajuster(); }), Vue);
    poser(bouton("zoom_moins", {}, tr("Plus loin"), [this] { m_vue->zoomer(1 / 1.25); }), Vue);
    {
        auto *l = new QLabel;
        l->setAlignment(Qt::AlignCenter);
        l->setFixedWidth(l->fontMetrics().horizontalAdvance(QStringLiteral("0000 %")) + 12);
        poser(l, Vue, {}, [this, l] {
            const double z = m_vue->zoom();
            l->setText(QStringLiteral("%1 %").arg(std::lround((z > 0 ? z : m_vue->cadreComposition().width() / std::max(1, m_doc->comp()->largeur)) * 100)));
        });
    }
    poser(bouton("zoom_plus", {}, tr("Plus près"), [this] { m_vue->zoomer(1.25); }), Vue);
    for (int z : {50, 100, 200})
        poser(bouton({}, QStringLiteral("%1 %").arg(z), tr("Zoom de l'aperçu"), [this, z] { m_vue->setZoom(z / 100.0); }), Vue);

    // ---- rectangle, ellipse : ce qu'on dessine, et l'allure de la prochaine forme
    {
        titre(tr("Dessiner"), Dessiner);
        auto *c = new QComboBox;
        c->setObjectName("option_dessiner");
        c->addItems({tr("Masque ou forme (d'office)"), tr("Un masque sur le calque choisi"), tr("Une nouvelle forme")});
        c->setToolTip(tr("D'office : un masque si un calque est choisi, sinon une nouvelle forme"));
        c->setFocusPolicy(Qt::NoFocus);
        connect(c, &QComboBox::activated, this, [this](int i) {
            m_vue->dessiner = Visionneuse::Dessiner(i);
            actualiser();
        });
        poser(c, Dessiner, {}, [this, c] { c->setCurrentIndex(int(m_vue->dessiner)); });
        auto *l = new QLabel;
        l->setObjectName("discret");
        l->setContentsMargins(6, 0, 0, 0);
        poser(l, Dessiner, {}, [this, l] {
            const Calque *k = m_doc->calqueChoisi();
            l->setText(m_vue->dessineMasque() ? tr("Masque sur « %1 »").arg(k->nom.left(24))
                       : m_vue->dessiner == Visionneuse::Dessiner::Masque ? tr("Choisissez d'abord un calque") : tr("Nouvelle forme :"));
        });
    }
    // une nouvelle forme garde les derniers réglages ; ils changent aussi la forme choisie
    auto forme = [this] { return !m_vue->dessineMasque() && m_vue->dessiner != Visionneuse::Dessiner::Masque; };
    const int D = Dessiner, F = Forme, T = Texte;
    auto parOutil = [this] { return sujet() == Dessiner; };
    auto lireF = [this, parOutil]() -> const Calque & { const Calque *k = m_doc->calqueChoisi(); return parOutil() || !k ? m_vue->styleForme : *k; };
    auto ecrireF = [this, parOutil](const QString &titre, const std::function<void(Calque &)> &f, const QString &fusion = {}) {
        const Calque *k = m_doc->calqueChoisi();
        if (parOutil())
            f(m_vue->styleForme);
        if (k && (!parOutil() || k->genre == Genre::Forme))
            surCalques(titre, f, fusion);
    };

    // ---- texte
    {
        auto *p = new QFontComboBox;
        p->setObjectName("option_police");
        p->setToolTip(tr("Police"));
        p->setMaximumWidth(p->fontMetrics().averageCharWidth() * 26);
        p->setFocusPolicy(Qt::ClickFocus);
        connect(p, &QFontComboBox::currentFontChanged, this, [this](const QFont &x) {
            surCalques(tr("Police"), [&](Calque &k) { k.police = x.family(); });
            m_doc->finGeste();
        });
        connect(p, &QComboBox::activated, this, &BarreOptions::rendreClavier);
        poser(p, T, {}, [p, calque] {
            if (p->currentFont().family() == calque()->police || p->hasFocus())
                return;
            QSignalBlocker b(p);
            p->setCurrentFont(QFont(calque()->police));
        });
    }
    valeur("taille_texte", 0, tr("Taille"), T, 1, 2000, 1, px);
    auto *gras = bascule({}, tr("G", "bouton gras"), tr("Gras"), T, [calque] { return calque()->gras; },
                         [this](bool v) { surCalques(tr("Gras"), [v](Calque &k) { k.gras = v; }); });
    auto *ital = bascule({}, tr("I", "bouton italique"), tr("Italique"), T, [calque] { return calque()->italique; },
                         [this](bool v) { surCalques(tr("Italique"), [v](Calque &k) { k.italique = v; }); });
    QFont fg = gras->font(), fi = ital->font();
    fg.setBold(true);
    fi.setItalic(true);
    gras->setFont(fg);
    ital->setFont(fi);
    const QPair<const char *, QString> al[] = {{"txt_gauche", tr("Texte à gauche")}, {"txt_centre", tr("Texte centré")}, {"txt_droite", tr("Texte à droite")}};
    for (int i = 0; i < 3; ++i)
        bascule(QString::fromLatin1(al[i].first), {}, al[i].second, T, [calque, i] { return calque()->alignement == i; },
                [this, i](bool) { surCalques(tr("Alignement"), [i](Calque &k) { k.alignement = i; }); });
    valeur("interlettre", 0, tr("Espacement"), T, -200, 500, 0.5, px);

    // ---- forme
    valeur("taille_forme", 0, tr("Largeur"), F, 0, 20000, 1, px, [calque] { return calque()->forme != GenreForme::Trace; });
    valeur("taille_forme", 1, tr("Hauteur"), F, 0, 20000, 1, px, [calque] { return calque()->forme != GenreForme::Trace; });
    auto formeOuCalque = [parOutil, forme] { return !parOutil() || forme(); };

    // ---- remplissage et contour (texte, forme, prochaine forme, tracé à la plume)
    auto plumeForme = [this, calque, parOutil, forme] {
        return parOutil() ? forme() : sujet() != Plume || (calque() && m_vue->etatPlume().prop == QLatin1String("chemin"));
    };
    bascule({}, tr("Remplir"), tr("Remplir la forme de sa couleur"), F | D | Plume, [lireF] { return lireF().remplir; },
            [ecrireF](bool v) { ecrireF(tr("Remplir"), [v](Calque &k) { k.remplir = v; }); }, plumeForme);
    couleur({}, tr("Couleur"), T | F | D | Plume, [lireF] { return lireF().couleur; },
            [ecrireF](QColor c) { ecrireF(tr("Couleur"), [c](Calque &k) { k.couleur = c; }); }, plumeForme);
    bascule({}, tr("Contour"), tr("Dessiner un contour"), T | F | D | Plume, [lireF] { return lireF().contourner; },
            [ecrireF](bool v) { ecrireF(tr("Contour"), [v](Calque &k) { k.contourner = v; }); }, plumeForme);
    auto contour = [plumeForme, lireF] { return plumeForme() && lireF().contourner; };
    couleur({}, tr("Couleur du contour"), T | F | D | Plume, [lireF] { return lireF().couleur_contour; },
            [ecrireF](QColor c) { ecrireF(tr("Couleur du contour"), [c](Calque &k) { k.couleur_contour = c; }); }, contour);
    nombre({}, nomPropriete("epaisseur"), T | F | D | Plume, 0, 500, 0.5, px,
           [this, lireF] { return lireF().epaisseur.brut(m_doc->temps()).value(0); },
           [this, ecrireF](double v) {
               const double t = m_doc->temps();
               ecrireF(tr("Changer : %1").arg(nomPropriete("epaisseur")), [v, t](Calque &k) { k.epaisseur.poser(t, {v}); }, QStringLiteral("champ-epaisseur"));
           }, contour)->setObjectName("option_epaisseur");
    nombre(tr("Coins"), tr("Coins arrondis"), F | D, 0, 5000, 1, px,
           [this, lireF] { return lireF().arrondi.brut(m_doc->temps()).value(0); },
           [this, ecrireF](double v) {
               const double t = m_doc->temps();
               ecrireF(tr("Changer : %1").arg(nomPropriete("arrondi")), [v, t](Calque &k) { k.arrondi.poser(t, {v}); }, QStringLiteral("champ-arrondi"));
           }, [this, formeOuCalque, parOutil, calque] {
               return formeOuCalque() && (parOutil() ? m_vue->outil() == Visionneuse::Outil::Rectangle : calque()->forme != GenreForme::Ellipse);
           })->setObjectName("option_arrondi");

    // ---- plume
    {
        auto *l = new QLabel;
        l->setObjectName("discret");
        l->setContentsMargins(6, 0, 0, 0);
        poser(l, Plume, {}, [this, l, calque] {
            const QString p = m_vue->etatPlume().prop;
            const Calque *k = calque();
            l->setText(p == QLatin1String("chemin") ? QString() : k && m_doc->choisis().size() == 1 ? tr("Masque sur « %1 »").arg(k->nom.left(24)) : tr("Nouvelle forme"));
        });
        using C = Visionneuse::CommandePlume;
        auto cmd = [this](C c) { return [this, c] { m_vue->commanderPlume(c); }; };
        poser(bouton({}, tr("Fermer le tracé"), tr("Relier le dernier point au premier, ou rouvrir un tracé fermé"), cmd(C::Fermer)), Plume,
              [this] { return m_vue->etatPlume().prop == QLatin1String("chemin") || m_vue->etatPlume().enCours; });
        poser(bouton({}, tr("Terminer"), tr("Laisser le tracé ouvert (Entrée)"), cmd(C::Finir)), Plume, [this] { return m_vue->etatPlume().enCours; });
        poser(bouton({}, tr("Lisse / angle vif"), tr("Changer le point choisi (Alt + clic sur un point)"), cmd(C::Lisse)), Plume,
              [this] { return m_vue->etatPlume().point; });
        poser(bouton({}, tr("Enlever le point"), tr("Enlever le point choisi (Suppr)"), cmd(C::Enlever)), Plume, [this] { return m_vue->etatPlume().point; });
        poser(bouton({}, tr("Nouvelle forme à part"), tr("Ne plus choisir de calque : le prochain tracé sera une nouvelle forme"),
                     [this] { m_vue->commanderPlume(C::Finir); m_doc->choisirListe({}); }),
              Plume, [calque] { return calque() != nullptr; });
        // le masque en cours : inverser, bord adouci
        auto masque = [this, calque]() -> int {
            const QString p = m_vue->etatPlume().prop;
            const Calque *k = calque();
            const int i = p.startsWith(QLatin1String("masque")) ? p.section('/', 0, 0).mid(6).toInt() : -1;
            return k && i < k->masques.size() ? i : -1;
        };
        auto surMasque = [this, masque](const QString &titre, const std::function<void(Masque &)> &f, const QString &fusion = {}) {
            const int i = masque();
            const Calque *k = m_doc->calqueChoisi();
            if (i < 0 || !k)
                return;
            m_doc->modifier(titre, [&, id = k->id](Projet &p) {
                Composition *c = p.composition(p.active);
                f(c->calques[c->indice(id)].masques[i]);
            }, fusion);
        };
        bascule({}, tr("Inverser"), tr("Garder l'extérieur du masque"), Plume, [masque, calque] { return calque()->masques[masque()].inverse; },
                [surMasque](bool v) { surMasque(tr("Inverser le masque"), [v](Masque &m) { m.inverse = v; }); }, [masque] { return masque() >= 0; });
        nombre(tr("Bord adouci"), tr("Bord adouci du masque"), Plume, 0, 2000, 1, px,
               [this, masque, calque] { return calque()->masques[masque()].contour.brut(m_doc->temps()).value(0); },
               [this, surMasque](double v) {
                   const double t = m_doc->temps();
                   surMasque(tr("Bord adouci du masque"), [v, t](Masque &m) { m.contour.poser(t, {v}); }, QStringLiteral("champ-masque-doux"));
               }, [masque] { return masque() >= 0; });
    }

    // ---- pinceau (calque de dessin, ou vidéo sur laquelle on peint)
    nombre(tr("Pinceau"), tr("Épaisseur du pinceau"), Dessin, 0.5, 2000, 1, px, [calque] { return calque()->epaisseur_pinceau; },
           [this](double v) { surCalques(tr("Épaisseur du pinceau"), [v](Calque &k) { k.epaisseur_pinceau = v; }, QStringLiteral("pinceau")); });
    nombre(tr("Douceur"), tr("Bord du trait : 0 net, 100 très doux"), Dessin, 0, 100, 1, pc, [calque] { return calque()->douceur_pinceau * 100; },
           [this](double v) { surCalques(tr("Douceur du pinceau"), [v](Calque &k) { k.douceur_pinceau = v / 100; }, QStringLiteral("douceur")); });
    couleur({}, tr("Couleur du pinceau"), Dessin, [calque] { return calque()->couleur; },
            [this](QColor c) { surCalques(tr("Couleur"), [c](Calque &k) { k.couleur = c; }); });
    bascule({}, tr("Gomme"), tr("Effacer le dessin sous le trait"), Dessin, [calque] { return calque()->gomme; },
            [this](bool v) { surCalques(tr("Gomme"), [v](Calque &k) { k.gomme = v; if (v) k.tampon = false; }); });

    // ---- rotation
    auto rotation = [calque] { return calque()->genre != Genre::Son; };
    valeur("rotation", 0, tr("Angle"), Rotation, -100000, 100000, 1, dg, rotation);
    for (int a : {-90, -15, 15, 90})
        poser(bouton({}, QStringLiteral("%1%2°").arg(a > 0 ? "+" : "−").arg(std::abs(a)), tr("Tourner de cet angle"), [this, a] {
            const double t = m_doc->temps();
            surCalques(tr("Tourner"), [a, t](Calque &k) { k.rotation.poser(t, {k.rotation.brut(t).value(0) + a}); });
            m_doc->finGeste();
        }), Rotation, rotation);
    poser(bouton({}, tr("Remettre droit"), tr("Angle à 0"), [this] {
        const double t = m_doc->temps();
        surCalques(tr("Remettre droit"), [t](Calque &k) { k.rotation.poser(t, {0}); });
        m_doc->finGeste();
    }), Rotation, rotation);

    // ---- point d'ancrage
    valeur("ancrage", 0, tr("Point d'ancrage : horizontal"), Ancrage, -100000, 100000, 1, px);
    valeur("ancrage", 1, tr("vertical"), Ancrage, -100000, 100000, 1, px);
    {
        auto *n = new NeufPoints;
        n->setObjectName("option_neuf_points");
        n->setToolTip(tr("Poser le point d'ancrage dans un coin, au milieu d'un bord ou au milieu : le calque ne bouge pas"));
        n->choisi = [this](int x, int y) {
            const double t = m_doc->temps();
            const QStringList ids = m_doc->choisis();
            m_doc->modifier(tr("Déplacer le point d'ancrage"), [&](Projet &p) {
                Composition *c = p.composition(p.active);
                for (Calque &k : c->calques)
                    if (ids.contains(k.id) && !k.verrou)
                        if (const QRectF r = m_doc->rendu.contenu(p, k, t); !r.isEmpty())
                            deplacerAncrage(*c, k, t, {r.left() + r.width() * x / 2, r.top() + r.height() * y / 2});
            });
            m_doc->finGeste();
        };
        poser(n, Ancrage);
    }

    // ---- place du calque (tout ce qui se voit)
    auto place = [calque] { return calque()->genre != Genre::Son && calque()->genre != Genre::Camera && calque()->genre != Genre::Lumiere; };
    const int P = T | F | Autre;
    valeur("position", 0, tr("Position : horizontal"), P, -100000, 100000, 1, px, place);
    valeur("position", 1, tr("vertical"), P, -100000, 100000, 1, px, place);
    valeur("echelle", 0, tr("Échelle"), P, -100000, 100000, 1, pc, place);
    valeur("rotation", 0, tr("Angle"), P, -100000, 100000, 1, dg, place);
    valeur("opacite", 0, tr("Opacité"), P, 0, 100, 1, pc, place);
    const char *bords[] = {"al_gauche", "al_milieu_h", "al_droite", "al_haut", "al_milieu_v", "al_bas"};
    const QString noms[] = {tr("Aligner à gauche"), tr("Centrer en largeur"), tr("Aligner à droite"), tr("Aligner en haut"), tr("Centrer en hauteur"), tr("Aligner en bas")};
    for (int i = 0; i < 6; ++i)
        poser(bouton(QString::fromLatin1(bords[i]), {}, noms[i], [this, i] { emit alignementDemande(i); }), P, place);
    {
        auto *sur = new QComboBox;
        sur->setObjectName("aligner_sur");       // suit aussi le menu Calque > Aligner
        sur->addItems({tr("Par rapport à la composition"), tr("Les calques choisis entre eux")});
        sur->setFocusPolicy(Qt::NoFocus);
        connect(sur, &QComboBox::activated, this, [](int i) { QSettings().setValue("aligner/entre_calques", i == 1); });
        poser(sur, P, [this, place] { return m_doc->choisis().size() > 1 && place(); },
              [sur] { sur->setCurrentIndex(QSettings().value("aligner/entre_calques", false).toBool() ? 1 : 0); });
    }
    {
        auto *l = new QLabel(tr("Les réglages de ce calque sont dans PROPRIÉTÉS."));
        l->setObjectName("discret");
        l->setContentsMargins(6, 0, 0, 0);
        poser(l, Autre, [place] { return !place(); });
    }
}
