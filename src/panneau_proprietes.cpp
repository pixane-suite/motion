#include "panneau_proprietes.h"
#include "galerie.h"

#include "glisseur.h"
#include "installation_polices.h"

#include "agencement.h"
#include "animations_pretes.h"
#include "document.h"
#include "effets.h"
#include "modele3d.h"
#include "armature3d.h"
#include "scene3d.h"
#include "trace.h"
#include "expressions.h"
#include <QDialogButtonBox>
#include <QFontDatabase>
#include <QPlainTextEdit>
#include <QLocale>
#include "rendu.h"
#include "particules.h"
#include "etalonnage.h"
#include "carte_proprietes.h"
#include "icones.h"
#include "theme.h"

#include <QCheckBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QColorDialog>
#include <QComboBox>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QFontComboBox>
#include <QCursor>
#include <QPointer>
#include <QToolButton>
#include <QToolTip>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHash>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLineEdit>
#include <QLabel>
#include <QFileDialog>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QMouseEvent>
#include <QScrollBar>
#include <QSettings>
#include <QSignalBlocker>
#include <QTimer>
#include <QWidgetAction>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>
#include <cmath>

using namespace motion;

namespace {

QString trm(const char *s)
{
    return QCoreApplication::translate("motion", s);
}

// modifie le calque « id » de la composition active
void surCalque(Document *d, const QString &titre, const QString &id, const std::function<void(Calque &)> &f,
               const QString &fusion = {})
{
    d->modifier(titre, [&](Projet &p) {
        Composition *c = p.composition(p.active);
        const int i = c ? c->indice(id) : -1;
        if (i >= 0)
            f(c->calques[i]);
    }, fusion);
}

void teinter(QPushButton *b, const QColor &c)
{
    const QString style = QStringLiteral("QPushButton { background: %1; border: 1px solid #888; border-radius: 4px; "
                                         "padding: 0; min-height: 0; }").arg(c.name());
    if (b->styleSheet() != style)
        b->setStyleSheet(style);
}

QPushButton *boutonCouleur(const QColor &c)
{
    auto *b = new QPushButton;
    const int h = b->fontMetrics().height();
    b->setFixedSize(h * 2 + 8, h + 4);                     // plus basse qu'un champ : elle reste dans sa ligne
    b->setCursor(Qt::PointingHandCursor);
    b->setToolTip(PanneauProprietes::tr("Choisir la couleur"));
    teinter(b, c);
    return b;
}

// Rangée « nom, case de couleur » : le nom et la case au milieu de la même ligne, dans la colonne des autres réglages.
QWidget *rangCouleur(QPushButton *b)
{
    auto *w = new QWidget;
    auto *h = new QHBoxLayout(w);
    h->setContentsMargins(0, 0, 0, 0);
    h->addWidget(b);
    h->addStretch();
    w->setProperty("rang_couleur", true);                  // les captures des tutoriels visent la case
    return w;
}

// Ce que règle chaque nombre d'une même ligne : jamais deux champs sans nom
QStringList nomsChamps(const QString &idProp, int dims)
{
    if (dims < 2)
        return {};
    const QString p = idProp.section(QLatin1Char('/'), -1);
    if (p == QLatin1String("echelle") || p == QLatin1String("taille_forme"))
        return {PanneauProprietes::tr("Largeur"), PanneauProprietes::tr("Hauteur")};
    return QStringList{PanneauProprietes::tr("Horizontal"), PanneauProprietes::tr("Vertical"), PanneauProprietes::tr("Profondeur")}.mid(0, dims);
}

QLabel *nomChamp(const QString &nom)
{
    auto *l = new QLabel(nom);
    l->setObjectName("discret");
    QFont f = l->font();
    f.setPointSizeF(f.pointSizeF() * 0.9);
    l->setFont(f);
    return l;
}

// Ligne d'un réglage ; deux valeurs : toujours sous leur nom, animées ou non (les lignes restent alignées)
class LigneValeur : public QWidget
{
public:
    explicit LigneValeur(bool deux) : m_deux(deux) {}
    QSize minimumSizeHint() const override
    {
        QSize t = QWidget::minimumSizeHint();
        if (m_deux)
            t.setWidth(std::max(t.width(), fontMetrics().horizontalAdvance(QLatin1Char('M')) * 23));
        return t;
    }

private:
    bool m_deux;
};

// Case de nombre assez large pour « exemple » à côté des petites flèches (« compact » dans theme.cpp). La largeur se mesure avec
// la police du thème, appliquée d'abord : sinon le dernier chiffre était rogné (1500,0).
void largeurNombre(QDoubleSpinBox *s, const QString &exemple)
{
    s->setProperty("compact", true);
    s->ensurePolished();
    s->setMinimumWidth(s->fontMetrics().horizontalAdvance(exemple) + 28);
}

} // namespace

PanneauProprietes::PanneauProprietes(Document *doc, QWidget *parent) : QScrollArea(parent), m_doc(doc)
{
    setWidgetResizable(true);
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_ouverte = QSettings().value("proprietes/carte", QStringLiteral("transfo")).toString();
    connect(verticalScrollBar(), &QScrollBar::rangeChanged, this, [this] {
        if (m_aRemettre > 0)
            verticalScrollBar()->setValue(m_aRemettre);
    });
    noterNouveaux();
    connect(doc, &Document::change, this, &PanneauProprietes::noterNouveaux);     // avant de se remplir
    connect(doc, &Document::compositionChange, this, &PanneauProprietes::noterNouveaux);
    connect(doc, &Document::selectionChange, this, &PanneauProprietes::reconstruire);
    connect(doc, &Document::compositionChange, this, &PanneauProprietes::reconstruire);
    connect(doc, &Document::change, this, [this] {
        if (signature() != m_signature)
            reconstruire();
        else
            actualiser();
    });
    connect(doc, &Document::tempsChange, this, &PanneauProprietes::actualiser);
    reconstruire();
}

QString PanneauProprietes::signature() const
{
    Document *d = m_doc;
    const Calque *k = d->calqueChoisi();
    if (!k)
        return {};
    QString s = QString::number(std::min<int>(3, int(d->choisis().size()))) + k->id + QString::number(int(k->genre)) + QString::number(int(k->forme)) + QLatin1Char('|');
    for (const Effet &e : k->effets) {
        s += e.type + QString::number(e.actif) + QLatin1Char(',');
        if (const DescriptionEffet *de = descriptionEffet(e.type))   // choix dans une liste (annuler les remet)
            for (const DescriptionParam &dp : de->params)
                if (!dp.choix.isEmpty())
                    if (const Propriete *pr = e.param(dp.id))
                        s += QString::number(pr->valeur.value(0)) + QLatin1Char(';');
        if (const DescriptionEffet *de = descriptionEffet(e.type))   // couleurs : leur case se redessine
            for (const DescriptionParam &dp : de->params)
                if (dp.couleur)
                    if (const Propriete *pr = e.param(dp.id))
                        for (double v : pr->valeur)
                            s += QString::number(v) + QLatin1Char(',');
    }
    s += QString::number(k->masques.size());
    s += QStringLiteral("|d%1%2").arg(k->copies.actif).arg(int(k->copies.disposition));
    s += QStringLiteral("|f%1%2%3").arg(k->degrade_remplir).arg(k->degrade_contour).arg(k->contour_ext);
    for (const QColor &c : {k->couleur2, k->couleur_contour, k->couleur_contour2, k->couleur_ext, k->couleur_relief})
        s += c.name(QColor::HexArgb);
    // réglages qui apparaissent seulement quand la première valeur n'est plus à zéro
    s += QStringLiteral("|n%1%2%3").arg(k->nombre_actif).arg(k->nombre_format).arg(k->remappage);
    s += QStringLiteral("|z%1%2").arg(k->tirets.animee() || k->tirets.valeur.value(0) > 0).arg(k->zigzag.animee() || std::abs(k->zigzag.valeur.value(0)) > 1e-9);
    s += QStringLiteral("|tt%1%2").arg(k->trace_texte).arg(k->trace_inverse);
    s += QStringLiteral("|3%1%2%3%4").arg(k->trois_d).arg(k->profondeur_champ).arg(k->police_variable).arg(k->couleur_relief.isValid());
    s += QStringLiteral("|ia%1%2%3").arg(k->masque_ia).arg(k->masque_ia_inverse).arg(k->retouche_ia);
    s += QStringLiteral("|l%1%2%3%4%5").arg(int(k->lumiere)).arg(k->ombres).arg(k->recoit_lumiere).arg(k->projette_ombres).arg(k->recoit_ombres);
    if (k->genre == Genre::Lumiere)
        s += k->couleur.name();
    s += QStringLiteral("|lm%1").arg(k->largeur_max);
    if (k->genre == Genre::Modele)
        s += k->fichier + QStringLiteral("|pt%1%2|%3").arg(k->nuage).arg(k->points_sens).arg(k->points_vitesse) + k->points_couleur.name() +
             QStringLiteral("|an%1%2").arg(k->anim3d).arg(k->anim3d_boucle) + QStringLiteral("|mt%1%2").arg(k->matiere3d).arg(k->vise);
    s += QStringLiteral("|d%1|%2").arg(k->colonnes.join('|')).arg(k->donnees.size());
    for (const Epingle &e : k->epingles)
        s += QLatin1Char('|') + e.position.id + QLatin1Char('>') + e.parent;
    s += QStringLiteral("|p%1%2%3|%4|%5%6").arg(k->gomme).arg(k->pelures).arg(k->dessins.size()).arg(k->couleur.name(QColor::HexArgb))
             .arg(k->tampon).arg(k->peindre);
    if (k->genre == Genre::Composition) {     // valeurs publiées de la composition et réglages choisis
        if (const Composition *ci = d->projet.composition(k->fichier))
            for (const Publiee &p : ci->publiees)
                s += QStringLiteral("|p") + p.nom + p.chemin;
        s += QString::fromUtf8(QJsonDocument(k->reglages).toJson(QJsonDocument::Compact));
    }
    for (const ValeurNommee &v : valeursNommees(const_cast<Calque &>(*k)))   // comportements (annuler les remet)
        for (const Modulateur &m : v.propriete->modulateurs)
            s += QStringLiteral("|m") + v.chemin + QString::number(int(m.genre)) + QString::number(int(m.forme)) +
                 QString::number(m.actif) + QString::number(m.force.size());
    for (const AnimTexte &a : k->animations_texte)   // réglages de chaque animation du texte (annuler les remet)
        s += QStringLiteral("|a%1%2%3%4%5%6%7").arg(a.actif).arg(int(a.unite)).arg(int(a.forme)).arg(int(a.ordre))
                 .arg(a.graine).arg(a.doux).arg(a.entier) + a.nom;
    if (const Composition *c = d->comp())
        for (const Calque &x : c->calques)
            if (x.id != k->id)              // liste des parents possibles (pas son propre nom : on le tape)
                s += x.id + x.nom;
    return s;
}

// ---- cartes : toujours dans le même ordre, quel que soit celui où elles sont remplies
void PanneauProprietes::carte(const QString &id, const QString &titre, const QString &icone, const QString &resume)
{
    static const QStringList ORDRE = {"contenu", "transfo", "3d", "matiere", "effets", "masques", "animations", "copies", "marionnette",
                                      "peinture", "detourage", "son", "temps", "calque"};
    m_carte = m_cartes.value(id);
    if (m_carte)
        return;
    m_carte = new CarteProp(id, titre, icone, resume);
    m_carte->clic = [this, id] { ouvrirCarte(m_cartes.value(id) && m_cartes[id]->ouverte() ? QString() : id, true); };
    int place = 0;
    for (; place < m_pile->count(); ++place)
        if (auto *c = dynamic_cast<CarteProp *>(m_pile->itemAt(place)->widget()); c && ORDRE.indexOf(c->id) > ORDRE.indexOf(id))
            break;
    m_pile->insertWidget(place, m_carte);
    m_cartes.insert(id, m_carte);
}

void PanneauProprietes::ouvrirCarte(const QString &id, bool retenir)
{
    for (CarteProp *c : std::as_const(m_cartes))
        c->ouvrir(c->id == id);
    if (retenir) {
        m_ouverte = id;
        QSettings().setValue("proprietes/carte", id);
        if (m_cartes.contains(id))
            QTimer::singleShot(0, this, [this, id] {
                if (CarteProp *c = m_cartes.value(id))
                    ensureWidgetVisible(c, 0, 0);
            });
    }
}

// une ligne (effet, masque, animation) de la carte : une seule ouverte à la fois
void PanneauProprietes::ouvrirLigne(const QString &carte, int rang)
{
    m_lignes[carte] = rang;
    CarteProp *c = m_cartes.value(carte);
    int i = 0;
    for (int n = 0; c && n < c->pile()->count(); ++n)
        if (auto *l = dynamic_cast<LigneProp *>(c->pile()->itemAt(n)->widget()))
            l->ouvrir(i++ == rang);
}

// ouvre ce qu'il faut pour que ce réglage se voie
void PanneauProprietes::devoiler(QWidget *w)
{
    for (QWidget *p = w; p && p != m_contenu; p = p->parentWidget())
        if (auto *c = dynamic_cast<CarteProp *>(p)) {
            int i = 0;
            for (int n = 0; n < c->pile()->count(); ++n)
                if (auto *l = dynamic_cast<LigneProp *>(c->pile()->itemAt(n)->widget())) {
                    if (l->isAncestorOf(w))
                        ouvrirLigne(c->id, i);
                    ++i;
                }
            if (!c->ouverte())
                ouvrirCarte(c->id, true);
        }
    m_contenu->layout()->activate();
}

QWidget *PanneauProprietes::groupe(const QString &titre, QFormLayout **form)
{
    auto *g = new QGroupBox(titre);
    g->setProperty("titre", titre);
    *form = new QFormLayout(g);
    (*form)->setContentsMargins(3, 2, 2, 2);
    (*form)->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    (*form)->setRowWrapPolicy(QFormLayout::WrapLongRows);
    m_carte->pile()->addWidget(g);
    return g;
}

LigneProp *PanneauProprietes::ligne(const QString &titre, QFormLayout **form)
{
    auto *l = new LigneProp(titre);
    *form = l->form();
    (*form)->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    (*form)->setRowWrapPolicy(QFormLayout::WrapLongRows);
    const QString c = m_carte->id;
    const int rang = m_comptes[c]++;
    l->clic = [this, c, rang, l] { ouvrirLigne(c, l->ouverte() ? -1 : rang); };
    m_carte->pile()->addWidget(l);
    return l;
}

// « Chercher un réglage… » : seules les cartes et les lignes qui contiennent ces lettres restent, toutes ouvertes
void PanneauProprietes::filtrer(const QString &texte)
{
    auto simple = [](const QString &x) {     // sans accents ni majuscules
        QString r;
        for (const QChar c : x.normalized(QString::NormalizationForm_D))
            if (c.category() != QChar::Mark_NonSpacing)
                r += c.toLower();
        return r;
    };
    m_filtre = texte;
    const QString q = simple(texte.trimmed());
    for (CarteProp *c : std::as_const(m_cartes)) {
        bool carteVue = false;
        const bool tout = q.isEmpty() || simple(c->titre()).contains(q);
        for (int n = 0; n < c->pile()->count(); ++n) {
            auto *g = qobject_cast<QGroupBox *>(c->pile()->itemAt(n)->widget());
            if (!g)
                continue;
            auto *l = dynamic_cast<LigneProp *>(g);
            auto *f = l ? l->form() : qobject_cast<QFormLayout *>(g->layout());
            const bool nom = tout || simple(g->property("titre").toString()).contains(q);
            bool vu = nom;
            for (int r = 0; f && r < f->rowCount(); ++r) {
                QString t;
                for (auto role : {QFormLayout::LabelRole, QFormLayout::FieldRole, QFormLayout::SpanningRole})
                    if (QLayoutItem *it = f->itemAt(r, role); it && it->widget()) {
                        QList<QWidget *> tous = it->widget()->findChildren<QWidget *>();
                        tous << it->widget();
                        for (QWidget *w : std::as_const(tous)) {
                            if (auto *e = qobject_cast<QLabel *>(w))
                                t += e->text() + QLatin1Char(' ');
                            else if (auto *b = qobject_cast<QAbstractButton *>(w))
                                t += b->text() + QLatin1Char(' ');
                        }
                    }
                const bool oui = nom || simple(t).contains(q);
                if (f->isRowVisible(r) != oui)
                    f->setRowVisible(r, oui);
                vu = vu || oui;
            }
            g->setVisible(vu);
            if (l)
                l->ouvrir(q.isEmpty() ? false : vu);
            carteVue = carteVue || vu;
        }
        c->setVisible(q.isEmpty() || tout || carteVue);
        if (!q.isEmpty())
            c->ouvrir(true);
    }
    if (q.isEmpty()) {
        for (auto it = m_lignes.cbegin(); it != m_lignes.cend(); ++it) {
            const int rang = it.value();
            const QString c = it.key();
            QTimer::singleShot(0, this, [this, c, rang] { if (m_filtre.isEmpty()) ouvrirLigne(c, rang); });
        }
        ouvrirCarte(m_cartes.contains(m_ouverte) || m_ouverte.isEmpty() ? m_ouverte : QStringLiteral("transfo"), false);
    }
}

void PanneauProprietes::editerExpression(const QString &idCalque, const QString &idProp, const QString &modele)
{
    Document *doc = m_doc;
    Calque *k = doc->calqueChoisi();
    const Composition *c = doc->comp();
    const Propriete *p = k && k->id == idCalque ? trouverPropriete(*k, idProp) : nullptr;
    if (!p || !c)
        return;
    QDialog dl(this);
    dl.setWindowTitle(tr("Expression : %1").arg(nomPropriete(idProp.section('/', -1))));
    auto *v = new QVBoxLayout(&dl);
    auto *aide = new QLabel(tr("Une formule en JavaScript, calculée à chaque image. Raccourcis : time (temps), value "
                               "(valeur sans l'expression), wiggle(fréquence, taille), loopOut(\"cycle\" / \"pingpong\" / "
                               "\"offset\" / \"continue\"), rebond(), linear(), ease(), random(), "
                               "comp.calque(\"Nom\").position, .valeur(\"rotation\")…"));
    aide->setWordWrap(true);
    v->addWidget(aide);
    auto *texte = new QPlainTextEdit(modele.isEmpty() ? p->expression : modele);
    texte->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    texte->setMinimumSize(texte->fontMetrics().averageCharWidth() * 70, texte->fontMetrics().lineSpacing() * 8);
    v->addWidget(texte);
    auto *resultat = new QLabel;
    resultat->setWordWrap(true);
    v->addWidget(resultat);
    const int ic = c->indice(idCalque);
    auto essayer = [doc, c, ic, idProp, texte, resultat]() {
        QString err;
        const QVector<double> r = evaluerExpression(doc->projet, *c, ic, idProp, texte->toPlainText(), doc->temps(), &err);
        if (!err.isEmpty()) {
            resultat->setText(tr("Erreur : %1").arg(err));
            return false;
        }
        QStringList l;
        for (double x : r)
            l << QLocale().toString(x, 'f', 2);
        resultat->setText(tr("Valeur ici : %1").arg(l.join(QStringLiteral(" ; "))));
        return true;
    };
    connect(texte, &QPlainTextEdit::textChanged, &dl, [essayer] { essayer(); });
    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    v->addWidget(boutons);
    connect(boutons, &QDialogButtonBox::rejected, &dl, &QDialog::reject);
    connect(boutons, &QDialogButtonBox::accepted, &dl, [&dl, essayer, texte] {
        if (texte->toPlainText().trimmed().isEmpty() || essayer())
            dl.accept();
    });
    essayer();
    if (dl.exec() != QDialog::Accepted)
        return;
    const QString code = texte->toPlainText().trimmed();
    surCalque(doc, tr("Expression"), idCalque, [&](Calque &x) {
        if (Propriete *q = trouverPropriete(x, idProp))
            q->expression = code;
    });
}

void PanneauProprietes::montrer(const QString &idProp)
{
    if (auto *w = findChild<QWidget *>(QStringLiteral("valeur_") + idProp)) {
        devoiler(w);
        QTimer::singleShot(0, this, [this, w = QPointer<QWidget>(w)] {
            if (w)
                ensureWidgetVisible(w, 0, 40);
            horizontalScrollBar()->setValue(0);
        });
    }
}

// réglage en secondes (« Durée des fissures (s) », « Durée de vie (secondes) ») : les flèches avancent de 0,1
static bool enSecondes(const char *nom)
{
    const QString n = QString::fromUtf8(nom);
    return n.contains(QLatin1String("(s)")) || n.contains(QLatin1String("(secondes)")) || n.startsWith(QStringLiteral("Durée d"));
}

// scène 3D en taches : elle apparaît en points qui s'assemblent, ou s'en va de la même façon
void PanneauProprietes::groupePoints(const Calque &k)
{
    Document *d = m_doc;
    const QString id = k.id;
    QFormLayout *f = nullptr;
    carte("3d", tr("3D"), "cube", tr("Objet, relief, profondeur"));
    groupe(tr("Apparition en points"), &f);
    auto *ligne = new QWidget;
    auto *h = new QHBoxLayout(ligne);
    h->setContentsMargins(0, 0, 0, 0);
    for (const bool entree : {true, false}) {
        auto *b = new QPushButton(entree ? tr("Apparaître") : tr("Disparaître"));
        b->setObjectName(entree ? QStringLiteral("points_apparaitre") : QStringLiteral("points_disparaitre"));
        b->setToolTip(entree ? tr("Pose les images clés : la scène arrive en points, puis devient l'image complète en 4 secondes, à partir de la tête de lecture")
                             : tr("Pose les images clés : la scène se défait en points puis s'efface en 4 secondes, à partir de la tête de lecture"));
        connect(b, &QPushButton::clicked, this, [d, id, entree] {
            const double t = d->temps();
            surCalque(d, entree ? tr("Apparition en points") : tr("Disparition en points"), id,
                      [&](Calque &x) { apparitionEnPoints(x, t, 4, entree); });
        });
        h->addWidget(b);
    }
    f->addRow(ligne);
    f->addRow(nomPropriete("points_revele"), ligneValeur(id, "points_revele", {}, 1, 0, 100, 1, QStringLiteral(" %")));
    auto *sens = new QComboBox;
    sens->addItems({tr("Partout à la fois"), tr("Du centre vers les bords"), tr("De bas en haut"), tr("De gauche à droite")});
    sens->setCurrentIndex(std::clamp(k.points_sens, 0, 3));
    connect(sens, &QComboBox::currentIndexChanged, this, [d, id](int i) {
        surCalque(d, tr("Sens de l'apparition"), id, [&](Calque &x) { x.points_sens = i; });
    });
    f->addRow(tr("Sens"), sens);
    f->addRow(nomPropriete("points_doux"), ligneValeur(id, "points_doux", {}, 1, 1, 100, 1, QStringLiteral(" %")));
    f->addRow(nomPropriete("points_visibles"), ligneValeur(id, "points_visibles", {}, 1, 0, 100, 1, QStringLiteral(" %")));
    f->addRow(nomPropriete("points_taille"), ligneValeur(id, "points_taille", {}, 1, 0, 1000, 1, QStringLiteral(" %")));
    f->addRow(nomPropriete("points_dispersion"), ligneValeur(id, "points_dispersion", {}, 1, 0, 1000, 1, QStringLiteral(" %")));
    f->addRow(nomPropriete("points_finesse"), ligneValeur(id, "points_finesse", {}, 1, 1, 1000, 5, QStringLiteral(" %")));
    auto *v = new QDoubleSpinBox;
    v->setRange(0, 1000);
    v->setDecimals(0);
    v->setSuffix(QStringLiteral(" %"));
    v->setValue(k.points_vitesse);
    v->setToolTip(tr("Vitesse à laquelle les points dispersés flottent (0 : immobiles)"));
    connect(v, &QDoubleSpinBox::editingFinished, this, [d, id, v] {
        const Calque *x = d->calqueChoisi();
        if (x && x->id == id && std::abs(x->points_vitesse - v->value()) > 1e-9)
            surCalque(d, tr("Vitesse du mouvement"), id, [&](Calque &y) { y.points_vitesse = v->value(); });
    });
    f->addRow(tr("Vitesse du mouvement"), v);
    f->addRow(nomPropriete("points_teinte"), ligneValeur(id, "points_teinte", {}, 1, 0, 100, 1, QStringLiteral(" %")));
    auto *c = boutonCouleur(k.points_couleur);
    connect(c, &QPushButton::clicked, this, [this, d, id, avant = k.points_couleur] {
        const QColor n = QColorDialog::getColor(avant, this, tr("Couleur des points"));
        if (n.isValid())
            surCalque(d, tr("Couleur des points"), id, [&](Calque &x) { x.points_couleur = n; });
    });
    f->addRow(tr("Couleur des points"), rangCouleur(c));
}

QWidget *PanneauProprietes::ligneValeur(const QString &idCalque, const QString &idProp, const QString &nom, int dims,
                                        double min, double max, double pas, const QString &unite)
{
    Q_UNUSED(nom);
    auto *w = new LigneValeur(dims >= 2);
    w->setObjectName(QStringLiteral("valeur_") + idProp);
    auto *h = new QGridLayout(w);                          // en haut : ce que règle chaque nombre ; dessous : la ligne
    h->setContentsMargins(0, 0, 0, 0);
    h->setHorizontalSpacing(2);
    h->setVerticalSpacing(1);
    int colonne = 0;
    auto poserBouton = [h, &colonne](QWidget *b) { h->addWidget(b, 1, colonne++, Qt::AlignVCenter); };
    auto *chrono = new QToolButton;
    chrono->setIcon(icones::icone("chrono", 18));
    chrono->setAutoRaise(true);
    chrono->setCheckable(true);
    chrono->setToolTip(tr("Animer cette valeur (images clés) ; cliquer à nouveau arrête l'animation"));
    poserBouton(chrono);
    // expression : une formule calcule la valeur (au lieu des images clés)
    auto *expr = new QToolButton;
    expr->setText(QStringLiteral("="));
    expr->setAutoRaise(true);
    expr->setCheckable(true);
    expr->setPopupMode(QToolButton::InstantPopup);
    expr->setToolTip(tr("Expression : une formule calcule cette valeur (trembler, boucler, lier à une autre valeur…)"));
    {
        auto *menu = new QMenu(expr);
        Document *doc = m_doc;
        connect(menu, &QMenu::aboutToShow, this, [this, menu, doc, idCalque, idProp] {
            menu->clear();
            menu->addAction(tr("Écrire une expression…"), this, [this, idCalque, idProp] { editerExpression(idCalque, idProp, {}); });
            auto *ex = menu->addMenu(tr("Exemples"));
            for (const ExempleExpression &e : exemplesExpressions())
                ex->addAction(e.nom, this, [this, idCalque, idProp, code = e.code] { editerExpression(idCalque, idProp, code); });
            auto *lier = menu->addMenu(tr("Lier à une autre valeur"));
            if (const Composition *c = doc->comp()) {
                for (int i = 0; i < c->calques.size(); ++i) {
                    Calque k = c->calques[i];
                    bool doublon = false;
                    for (int j = 0; j < c->calques.size(); ++j)
                        doublon = doublon || (j != i && c->calques[j].nom == k.nom);
                    const QString ref = doublon ? QStringLiteral("comp.calque(%1)").arg(i + 1)
                                                : QStringLiteral("comp.calque(\"%1\")").arg(QString(k.nom).replace('"', QStringLiteral("\\\"")));
                    auto *sm = lier->addMenu(k.nom);
                    for (const ValeurNommee &v : valeursNommees(k)) {
                        if (k.id == idCalque && v.chemin == idProp)
                            continue;
                        const QString code = QStringLiteral("%1.valeur(\"%2\")").arg(ref, v.chemin);
                        sm->addAction(v.nom, this, [doc, idCalque, idProp, code] {
                            surCalque(doc, tr("Lier à une autre valeur"), idCalque, [&](Calque &x) {
                                if (Propriete *q = trouverPropriete(x, idProp))
                                    q->expression = code;
                            });
                        });
                    }
                }
            }
            Calque *k = doc->calqueChoisi();
            const Propriete *p = k && k->id == idCalque ? trouverPropriete(*k, idProp) : nullptr;
            QAction *enl = menu->addAction(tr("Enlever l'expression"), this, [doc, idCalque, idProp] {
                surCalque(doc, tr("Enlever l'expression"), idCalque, [&](Calque &x) {
                    if (Propriete *q = trouverPropriete(x, idProp))
                        q->expression.clear();
                });
            });
            enl->setEnabled(p && !p->expression.isEmpty());
        });
        expr->setMenu(menu);
    }
    poserBouton(expr);
    const QStringList noms = nomsChamps(idProp, dims);
    const int premiere = colonne;
    QVector<QDoubleSpinBox *> champs;
    for (int d = 0; d < dims; ++d) {
        auto *s = new QDoubleSpinBox;
        s->setRange(min, max);
        s->setSingleStep(pas);
        s->setDecimals(pas < 1 ? 2 : 1);
        s->setSuffix(unite);
        s->setKeyboardTracking(false);
        {   // assez large pour « -0000,00 % » (selon les décimales et l'unité), cadre et marges du champ compris
            const QString exemple = (idProp == QLatin1String("echelle") ? QStringLiteral("0000,") : QStringLiteral("-0000,")) + QString(s->decimals(), QLatin1Char('0')) + unite;
            largeurNombre(s, exemple);
        }
        s->setAccelerated(true);
        new Glisseur(s, m_doc);
        if (d < noms.size()) {
            h->addWidget(nomChamp(noms[d]), d > 1 ? 2 : 0, d > 1 ? premiere : colonne);
            s->setAccessibleName(noms[d]);
        }
        if (idProp == QLatin1String("rotation_x"))
            s->setToolTip(tr("Bascule vers l'avant ou vers l'arrière"));
        else if (idProp == QLatin1String("rotation_y"))
            s->setToolTip(tr("Tourne vers la gauche ou vers la droite, comme une porte"));
        else if (idProp == QLatin1String("rotation"))
            s->setToolTip(tr("Tourne à plat, comme les aiguilles d'une montre"));
        if (d > 1) {                                        // la profondeur dessous : trois nombres ne tiennent pas côte à côte
            h->addWidget(s, 3, premiere);
        } else {
            h->setColumnStretch(colonne, 1);
            h->addWidget(s, 1, colonne++);
        }
        champs.append(s);
    }
    QPushButton *couleur = nullptr;                         // « dims » 0 : une couleur (rouge, vert, bleu) au lieu de nombres
    if (dims == 0) {
        couleur = boutonCouleur(Qt::black);
        poserBouton(couleur);
        h->setColumnStretch(colonne++, 1);
    }
    const int colonneLien = colonne++;
    auto *prec = new QToolButton, *cle = new QToolButton, *suiv = new QToolButton;
    prec->setIcon(icones::icone("cle_prec", 16));
    cle->setIcon(icones::icone("cle", 16));
    cle->setCheckable(true);
    suiv->setIcon(icones::icone("cle_suiv", 16));
    prec->setToolTip(tr("Image clé précédente"));
    cle->setToolTip(tr("Image clé ici (ou l'enlever si elle existe)"));
    suiv->setToolTip(tr("Image clé suivante"));
    for (auto *b : {chrono, expr, prec, cle, suiv})
        b->setProperty("mini", true);
    for (auto *b : {prec, cle, suiv}) {
        b->setAutoRaise(true);
        poserBouton(b);
    }
    Document *doc = m_doc;
    auto lire = [doc, idCalque, idProp]() -> const Propriete * {
        Calque *k = doc->calqueChoisi();
        return k && k->id == idCalque ? trouverPropriete(*k, idProp) : nullptr;
    };
    QToolButton *lien = nullptr;
    if (idProp == QLatin1String("echelle") && dims == 2) {   // largeur et hauteur changées ensemble (au choix)
        lien = new QToolButton;
        lien->setIcon(icones::icone("lien", 16));
        lien->setProperty("mini", true);
        lien->setAutoRaise(true);
        lien->setCheckable(true);
        lien->setChecked(QSettings().value("proprietes/echelle_liee", true).toBool());
        lien->setToolTip(tr("Largeur et hauteur liées : l'image garde ses proportions"));
        connect(lien, &QToolButton::toggled, this, [](bool oui) { QSettings().setValue("proprietes/echelle_liee", oui); });
        h->addWidget(lien, 1, colonneLien, Qt::AlignVCenter);
    }
    for (int rang = 0; rang < champs.size(); ++rang)
        connect(champs[rang], &QDoubleSpinBox::valueChanged, this, [doc, idCalque, idProp, champs, lien, lire, rang] {
            if (lien && lien->isChecked()) {
                const Propriete *p = lire();
                const auto avant = p ? p->brut(doc->temps()) : QVector<double>();
                const double a = avant.value(rang), b = avant.value(1 - rang), n = champs[rang]->value();
                QSignalBlocker bloque(champs[1 - rang]);
                champs[1 - rang]->setValue(std::abs(a) > 1e-6 && std::abs(b) > 1e-6 ? b * n / a : n);
            }
            QVector<double> v;
            for (auto *x : champs)
                v.append(x->value());
            static const QStringList communes{"ancrage", "position", "position_z", "echelle", "rotation", "rotation_x", "rotation_y", "opacite"};
            if (const QStringList ids = doc->choisis(); ids.size() > 1 && ids.contains(idCalque) && communes.contains(idProp)) {
                // plusieurs calques choisis : la valeur changée pour tous (position : seulement en X, ou en Y)
                const double t = doc->temps();
                const bool ensemble = lien && lien->isChecked();
                doc->modifier(tr("Changer : %1").arg(nomPropriete(idProp)), [&](Projet &p) {
                    for (Calque &x : p.composition(p.active)->calques) {
                        if (!ids.contains(x.id) || (x.verrou && x.id != idCalque))
                            continue;
                        if (Propriete *q = trouverPropriete(x, idProp)) {
                            auto w = q->brut(t);
                            if (w.size() != v.size())
                                continue;
                            if (ensemble && std::abs(w[rang]) > 1e-6)
                                w[1 - rang] *= v[rang] / w[rang];
                            w[rang] = v[rang];
                            q->poser(t, x.id == idCalque ? v : w);
                        }
                    }
                }, QStringLiteral("champ-") + idProp);
                return;
            }
            doc->poserPropriete(idCalque, idProp, v, QStringLiteral("champ-") + idProp);
        });
    for (auto *s : champs)
        connect(s, &QDoubleSpinBox::editingFinished, doc, &Document::finGeste);
    auto enCouleur = [](const QVector<double> &v) {          // un rebond peut dépasser 0 ou 255
        auto c = [&v](int i) { return int(std::clamp(v.value(i), 0.0, 255.0) + 0.5); };
        return QColor(c(0), c(1), c(2));
    };
    if (couleur)
        connect(couleur, &QPushButton::clicked, this, [this, doc, idCalque, idProp, lire, enCouleur] {
            const Propriete *p = lire();
            if (!p)
                return;
            const QColor n = QColorDialog::getColor(enCouleur(p->brut(doc->temps())), this, tr("Couleur"));
            if (n.isValid())
                doc->poserPropriete(idCalque, idProp, {double(n.red()), double(n.green()), double(n.blue())});
        });
    connect(chrono, &QToolButton::clicked, this, [doc, idCalque, idProp] { doc->basculerAnimation(idCalque, idProp); });
    connect(cle, &QToolButton::clicked, this, [doc, idCalque, idProp, lire] {
        const Propriete *p = lire();
        if (!p)
            return;
        const double t = doc->temps();
        const int i = p->cleA(t, 0.5 / std::max(1.0, doc->comp()->ips));
        surCalque(doc, i >= 0 ? tr("Supprimer une image clé") : tr("Ajouter une image clé"), idCalque, [&](Calque &k) {
            Propriete *q = trouverPropriete(k, idProp);
            if (!q)
                return;
            if (i >= 0) {
                if (q->cles.size() == 1)
                    q->valeur = q->cles[0].valeur;
                q->cles.removeAt(i);
            } else {
                q->ajouterCle(t, q->brut(t));
            }
        });
    });
    // clic droit sur la ligne : copier, coller, réinitialiser la valeur, effacer ses images clés
    auto menuLigne = [this, doc, idCalque, idProp, lire](QWidget *w, const QPoint &pos) {
        static QVector<double> copiee;                      // gardée d'un calque à l'autre
        const Propriete *p = lire();
        const Composition *c = doc->comp();
        const Calque *k = doc->calqueChoisi();
        if (!p || !c || !k)
            return;
        const auto valeur = p->brut(doc->temps());
        const auto origine = valeurOrigine(*c, *k, idProp);
        QMenu m(w);
        m.addAction(tr("Copier la valeur"), this, [valeur] { copiee = valeur; });
        QAction *coller = m.addAction(tr("Coller la valeur"), this, [doc, idCalque, idProp] {
            doc->finGeste();
            doc->poserPropriete(idCalque, idProp, copiee);
        });
        coller->setEnabled(!copiee.isEmpty() && copiee.size() == valeur.size());
        QAction *ri = m.addAction(tr("Réinitialiser"), this, [doc, idCalque, idProp, origine] {
            doc->finGeste();
            doc->poserPropriete(idCalque, idProp, origine);
        });
        ri->setEnabled(!origine.isEmpty() && origine != valeur);
        m.addSeparator();
        QAction *eff = m.addAction(tr("Effacer toutes les images clés"), this, [doc, idCalque, idProp] {
            if (const Calque *x = doc->calqueChoisi(); x && x->id == idCalque)
                doc->basculerAnimation(idCalque, idProp);    // la valeur affichée est gardée
        });
        eff->setEnabled(p->animee());
        m.exec(pos);
    };
    for (QWidget *x : QList<QWidget *>{w} + QList<QWidget *>(champs.cbegin(), champs.cend()) +
                      (couleur ? QList<QWidget *>{couleur} : QList<QWidget *>{})) {
        x->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(x, &QWidget::customContextMenuRequested, this, [menuLigne, x](const QPoint &p) { menuLigne(x, x->mapToGlobal(p)); });
    }
    auto aller = [doc, lire](int sens) {
        const Propriete *p = lire();
        if (!p)
            return;
        const double t = doc->temps(), e = 0.5 / doc->comp()->ips;
        double cible = -1;
        for (const ImageCle &k : p->cles)
            if (sens < 0 ? k.temps < t - e : k.temps > t + e)
                if (cible < 0 || (sens < 0 ? k.temps > cible : k.temps < cible))
                    cible = k.temps;
        if (cible >= 0)
            doc->allerA(cible);
    };
    connect(prec, &QToolButton::clicked, this, [aller] { aller(-1); });
    connect(suiv, &QToolButton::clicked, this, [aller] { aller(1); });
    m_maj.append([doc, lire, champs, couleur, enCouleur, chrono, cle, prec, suiv, expr] {
        const Propriete *p = lire();
        if (!p)
            return;
        expr->setChecked(!p->expression.isEmpty());
        expr->setToolTip(p->expression.isEmpty()
                             ? tr("Expression : une formule calcule cette valeur (trembler, boucler, lier à une autre valeur…)")
                             : tr("Expression : %1").arg(p->expression));
        const auto v = p->brut(doc->temps());
        for (int d = 0; d < champs.size(); ++d) {
            if (champs[d]->hasFocus())
                continue;
            QSignalBlocker b(champs[d]);
            champs[d]->setValue(v.value(d));
        }
        if (couleur)
            teinter(couleur, enCouleur(v));
        chrono->setChecked(p->animee());
        const bool ici = p->cleA(doc->temps(), 0.5 / std::max(1.0, doc->comp()->ips)) >= 0;
        cle->setChecked(ici);
        cle->setEnabled(p->animee());
        prec->setEnabled(p->animee());
        suiv->setEnabled(p->animee());
        for (QToolButton *b : {prec, cle, suiv})     // seulement quand la valeur est animée : la ligne reste courte
            b->setVisible(p->animee());
    });
    return w;
}

void PanneauProprietes::groupeModulateur(const QString &id, const QString &chemin, const QString &nomValeur, int i,
                                         const Modulateur &m0)
{
    Document *d = m_doc;
    QFormLayout *f = nullptr;
    LigneProp *lp = ligne((m0.nom.isEmpty() ? nomGenreModulateur(m0.genre)
                             : QStringLiteral("%1 (%2)").arg(m0.nom, nomGenreModulateur(m0.genre).toLower())) +
               QStringLiteral(" · ") + nomValeur, &f);
    // modifie le modulateur i de la valeur « chemin » (gestes du même champ fusionnés dans Annuler)
    auto modifier = [d, id, chemin, i](const QString &champ, const std::function<void(Modulateur &)> &fn) {
        surCalque(d, tr("Régler un comportement"), id, [&](Calque &k) {
            if (Propriete *p = trouverPropriete(k, chemin); p && i < p->modulateurs.size())
                fn(p->modulateurs[i]);
        }, QStringLiteral("mod-%1-%2-%3").arg(chemin).arg(i).arg(champ));
    };
    auto lire = [d, id, chemin, i]() -> const Modulateur * {
        Calque *k = d->calqueChoisi();
        const Propriete *p = k && k->id == id ? trouverPropriete(*k, chemin) : nullptr;
        return p && i < p->modulateurs.size() ? &p->modulateurs[i] : nullptr;
    };
    auto nombre = [this, lire](double min, double max, int decimales, const QString &suffixe,
                               const std::function<double(const Modulateur &)> &valeur) {
        auto *s = new QDoubleSpinBox;
        s->setRange(min, max);
        s->setDecimals(decimales);
        s->setSingleStep(decimales >= 2 ? 0.1 : 1); // secondes et fréquence : 0,5 possible sans taper le nombre
        s->setSuffix(suffixe);
        s->setKeyboardTracking(false);
        s->setAccelerated(true);
        largeurNombre(s, QStringLiteral("-00000,0") + suffixe);
        m_maj.append([s, lire, valeur] {
            if (const Modulateur *m = lire(); m && !s->hasFocus()) {
                QSignalBlocker b(s);
                s->setValue(valeur(*m));
            }
        });
        return s;
    };

    auto *actif = new OeilProp;
    actif->setAccessibleName(tr("Actif"));
    actif->setChecked(m0.actif);
    connect(actif, &QCheckBox::toggled, this, [modifier](bool v) { modifier("actif", [v](Modulateur &m) { m.actif = v; }); });
    auto *retirer = new QToolButton;
    retirer->setText(QStringLiteral("✕"));
    retirer->setAutoRaise(true);
    retirer->setToolTip(tr("Retirer un comportement"));
    connect(retirer, &QToolButton::clicked, this, [d, id, chemin, i] {
        surCalque(d, tr("Retirer un comportement"), id, [&](Calque &k) {
            if (Propriete *p = trouverPropriete(k, chemin); p && i < p->modulateurs.size())
                p->modulateurs.removeAt(i);
        });
    });
    lp->ajouterBouton(actif);
    lp->ajouterBouton(retirer);

    const bool mouvement = m0.genre == GenreModulateur::Vitesse || m0.genre == GenreModulateur::Acceleration;
    {
        auto *w = new QWidget;
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        for (int c = 0; c < std::max(1, int(m0.force.size())); ++c) {
            auto *s = nombre(-100000, 100000, 1, {}, [c](const Modulateur &m) { return m.force.value(c); });
            connect(s, &QDoubleSpinBox::valueChanged, this, [modifier, c](double v) {
                modifier(QStringLiteral("force%1").arg(c), [c, v](Modulateur &m) {
                    if (m.force.size() <= c)
                        m.force.resize(c + 1);
                    m.force[c] = v;
                });
            });
            h->addWidget(s, 1);
        }
        f->addRow(m0.genre == GenreModulateur::Vitesse ? tr("Par seconde")
                  : m0.genre == GenreModulateur::Acceleration ? tr("Accélération") : tr("Amplitude"), w);
    }
    if (!mouvement && m0.genre != GenreModulateur::Rythme) {
        auto *fr = nombre(0, 100, 2, tr(" /s"), [](const Modulateur &m) { return m.frequence; });
        fr->setToolTip(tr("Nombre d'allers-retours par seconde"));
        connect(fr, &QDoubleSpinBox::valueChanged, this, [modifier](double v) { modifier("freq", [v](Modulateur &m) { m.frequence = v; }); });
        f->addRow(tr("Fréquence"), fr);
    }
    if (m0.genre == GenreModulateur::Osciller) {
        auto *forme = new QComboBox;
        forme->addItems({tr("Sinus (doux)"), tr("Triangle"), tr("Carré (saut)"), tr("Dent de scie")});
        forme->setCurrentIndex(int(m0.forme));
        connect(forme, &QComboBox::currentIndexChanged, this, [modifier](int v) {
            modifier("forme", [v](Modulateur &m) { m.forme = FormeOnde(v); });
        });
        f->addRow(tr("Forme"), forme);
        auto *ph = nombre(-360, 360, 0, QStringLiteral(" °"), [](const Modulateur &m) { return m.phase; });
        ph->setToolTip(tr("Décale le départ dans le cycle (180 ° : commence dans l'autre sens)"));
        connect(ph, &QDoubleSpinBox::valueChanged, this, [modifier](double v) { modifier("phase", [v](Modulateur &m) { m.phase = v; }); });
        f->addRow(tr("Phase"), ph);
    }
    if (m0.genre == GenreModulateur::Rythme) {
        auto *im = nombre(0.02, 10, 2, QStringLiteral(" s"), [](const Modulateur &m) { return m.impulsion; });
        im->setToolTip(tr("Temps pour revenir après chaque coup"));
        connect(im, &QDoubleSpinBox::valueChanged, this, [modifier](double v) { modifier("impulsion", [v](Modulateur &m) { m.impulsion = v; }); });
        f->addRow(tr("Retombée"), im);
        auto *ch = nombre(1, 16, 0, {}, [](const Modulateur &m) { return m.chaque; });
        ch->setToolTip(tr("1 : chaque temps ; 2 : un temps sur deux ; 4 : une fois par mesure"));
        connect(ch, &QDoubleSpinBox::valueChanged, this, [modifier](double v) { modifier("chaque", [v](Modulateur &m) { m.chaque = int(v); }); });
        f->addRow(tr("Un temps sur"), ch);
    }
    if (m0.genre == GenreModulateur::Trembler) {
        auto *g = nombre(1, 9999, 0, {}, [](const Modulateur &m) { return m.graine; });
        g->setToolTip(tr("Un autre nombre donne un autre tremblement"));
        connect(g, &QDoubleSpinBox::valueChanged, this, [modifier](double v) { modifier("graine", [v](Modulateur &m) { m.graine = int(v); }); });
        f->addRow(tr("Tirage"), g);
    }
    auto *de = nombre(-3600, 36000, 2, QStringLiteral(" s"), [](const Modulateur &m) { return m.debut; });
    connect(de, &QDoubleSpinBox::valueChanged, this, [modifier](double v) { modifier("debut", [v](Modulateur &m) { m.debut = v; }); });
    f->addRow(tr("Début"), de);
    auto *fi = nombre(-0.1, 36000, 2, QStringLiteral(" s"), [](const Modulateur &m) { return m.fin < 0 ? -0.1 : m.fin; }); // juste sous 0 : « jusqu'au bout »
    fi->setSpecialValueText(tr("jusqu'au bout"));
    connect(fi, &QDoubleSpinBox::valueChanged, this, [modifier](double v) { modifier("fin", [v](Modulateur &m) { m.fin = v < 0 ? -1 : v; }); });
    f->addRow(tr("Fin"), fi);
    if (!mouvement && m0.genre != GenreModulateur::Rythme) {
        auto *mo = nombre(0, 60, 2, QStringLiteral(" s"), [](const Modulateur &m) { return m.montee; });
        mo->setToolTip(tr("Le mouvement arrive (et repart avant la fin) en douceur"));
        connect(mo, &QDoubleSpinBox::valueChanged, this, [modifier](double v) { modifier("montee", [v](Modulateur &m) { m.montee = v; }); });
        f->addRow(tr("Arrivée douce"), mo);
    }
}

// même calque : le panneau refait reste à la même hauteur (couleur changée, case cochée, calque repris…)
// Retient les calques qui viennent d'arriver dans la composition ouverte (pas ceux d'un projet ou d'une composition qu'on ouvre)
void PanneauProprietes::noterNouveaux()
{
    const Composition *c = m_doc->comp();
    if (!c)
        return;
    const bool autre = c->id != m_compConnue;
    if (autre) {
        m_compConnue = c->id;
        m_connus.clear();
        m_nouveaux.clear();
    }
    for (const Calque &k : c->calques)
        if (!m_connus.contains(k.id)) {
            m_connus.insert(k.id);
            if (!autre)
                m_nouveaux.insert(k.id);
        }
}

QString PanneauProprietes::carteDuCalque(const Calque &k) const
{
    const char *id = "contenu";                 // Forme, Texte, Couleur, Lumière, Caméra, Dessin, valeurs publiées
    if (!m_cartes.contains(QLatin1String(id)))
        id = k.genre == Genre::Modele ? "3d" : k.genre == Genre::Son ? "son" : k.genre == Genre::Ajustement ? "effets" : "transfo";
    return m_cartes.contains(QLatin1String(id)) ? QLatin1String(id) : m_cartes.contains("transfo") ? QStringLiteral("transfo") : m_cartes.keys().value(0);
}

void PanneauProprietes::reconstruire()
{
    const QString id = m_doc->choisi();
    const int y = id.isEmpty() || id != m_montre ? 0 : std::max(m_aRemettre, verticalScrollBar()->value());
    m_montre = id;
    m_aRemettre = -1;                       // remis quand la hauteur du nouveau contenu est connue (rangeChanged)
    remplir();
    if (y > 0) {
        m_aRemettre = y;
        QTimer::singleShot(150, this, [this] { m_aRemettre = -1; });
    }
}

void PanneauProprietes::remplir()
{
    m_signature = signature();
    m_maj.clear();
    m_cartes.clear();
    m_carte = nullptr;
    const QHash<QString, int> avant = m_comptes;
    m_comptes.clear();
    // l'ancien panneau est détruit plus tard : on est peut-être dans le signal d'une de ses listes ou de ses cases
    // (la détruire tout de suite pouvait fermer le logiciel : « Ordre » d'une animation du texte, 14/12/2026)
    if (QWidget *ancien = takeWidget()) {
        for (QObject *o : ancien->findChildren<QObject *>())
            o->blockSignals(true);
        ancien->hide();
        ancien->deleteLater();
    }
    m_contenu = new QWidget;
    m_pile = new QVBoxLayout(m_contenu);
    m_pile->setContentsMargins(4, 6, 4, 6);
    m_pile->setSpacing(8);
    setWidget(m_contenu);
    Document *d = m_doc;
    Calque *kc = d->calqueChoisi();
    const Composition *comp = d->comp();
    if (!kc || !comp) {
        auto *l = new QLabel(tr("Choisissez un calque (dans la ligne de temps ou dans l'image) pour régler ses "
                                "propriétés. Calque > Nouveau pour en créer un."));
        l->setWordWrap(true);
        l->setObjectName("discret");
        m_pile->addWidget(l);
        m_pile->addStretch();
        return;
    }
    const Calque k = *kc;
    const QString id = k.id;
    QFormLayout *f = nullptr;

    auto *nomCalque = new QLabel(k.nom);
    nomCalque->setObjectName("carte_nom");
    nomCalque->setTextFormat(Qt::PlainText);
    nomCalque->setWordWrap(true);
    m_pile->addWidget(nomCalque);
    auto *recherche = new QLineEdit(m_filtre);
    recherche->setPlaceholderText(tr("Chercher un réglage…"));
    recherche->setClearButtonEnabled(true);
    recherche->setObjectName("chercher_reglage");
    connect(recherche, &QLineEdit::textChanged, this, &PanneauProprietes::filtrer);
    m_pile->addWidget(recherche);

    // ---- calque
    carte("calque", tr("Calque"), "calque", tr("Parent, fusion, cache"));
    groupe(nomGenre(k.genre), &f);
    {
        auto *parent = new QComboBox;
        parent->addItem(tr("(aucun)"), QString());
        for (const Calque &x : comp->calques)
            if (!descendDe(*comp, x.id, id))        // ni lui-même, ni ses enfants
                parent->addItem(x.nom, x.id);
        parent->setCurrentIndex(std::max(0, parent->findData(k.parent)));
        parent->setToolTip(tr("Le calque suit les mouvements, l'échelle et la rotation de son parent"));
        connect(parent, &QComboBox::currentIndexChanged, this, [d, id, parent] {
            const QString p = parent->currentData().toString();
            const double t = d->temps();
            d->modifier(tr("Choisir le parent"), [&](Projet &pj) {
                Composition *c = pj.composition(pj.active);
                if (const int i = c ? c->indice(id) : -1; i >= 0)
                    changerParent(*c, c->calques[i], p, t);   // il garde sa place à l'écran
            });
        });
        f->addRow(tr("Parent"), parent);
        auto *fusion = new QComboBox;
        const QStringList modes = {tr("Normal"), tr("Produit"), tr("Écran"), tr("Incrustation"), tr("Addition"),
                                   tr("Différence"), tr("Éclaircir"), tr("Assombrir"), tr("Lumière douce")};
        fusion->addItems(modes);
        fusion->setCurrentIndex(int(k.fusion));
        connect(fusion, &QComboBox::currentIndexChanged, this, [d, id](int i) {
            surCalque(d, tr("Mode de fusion"), id, [&](Calque &k) { k.fusion = Fusion(i); });
        });
        if (k.genre != Genre::Camera && k.genre != Genre::Lumiere)
            f->addRow(tr("Fusion"), fusion);
        else
            fusion->deleteLater();
        auto *cache = new QComboBox;
        cache->addItems({tr("Aucun"), tr("Transparence du calque du dessus"), tr("Transparence inversée"),
                         tr("Luminosité du calque du dessus"), tr("Luminosité inversée")});
        cache->setCurrentIndex(int(k.cache));
        cache->setToolTip(tr("Le calque n'est visible qu'à travers le calque juste au-dessus (qui, lui, est caché)"));
        connect(cache, &QComboBox::currentIndexChanged, this, [d, id](int i) {
            surCalque(d, tr("Cache"), id, [&](Calque &k) { k.cache = Cache(i); });
        });
        if (k.genre != Genre::Camera && k.genre != Genre::Lumiere)
            f->addRow(tr("Cache"), cache);
        else
            cache->deleteLater();
        auto *flou = new QCheckBox(tr("Flou de mouvement"));
        flou->setChecked(k.flou_mouvement);
        connect(flou, &QCheckBox::toggled, this, [d, id](bool v) {
            surCalque(d, tr("Flou de mouvement"), id, [&](Calque &k) { k.flou_mouvement = v; });
        });
        if (k.genre != Genre::Camera && k.genre != Genre::Lumiere)
            f->addRow(QString(), flou);
        else
            flou->deleteLater();
        auto *orienter = new QCheckBox(tr("S'orienter le long de la trajectoire"));
        orienter->setChecked(k.orienter_trajet);
        orienter->setToolTip(tr("Le calque tourne dans le sens de son mouvement (une voiture, une flèche, un avion)"));
        connect(orienter, &QCheckBox::toggled, this, [d, id](bool v) {
            surCalque(d, tr("S'orienter le long de la trajectoire"), id, [&](Calque &k) { k.orienter_trajet = v; });
        });
        f->addRow(QString(), orienter);
    }

    // ---- calque de dessin ; peinture sur un calque vidéo / image (pinceau, gomme, tampon de clonage)
    if (k.genre == Genre::Dessin || k.genre == Genre::Image || k.genre == Genre::Video) {
        const bool dessin = k.genre == Genre::Dessin;
        if (dessin)
            carte("contenu", tr("Dessin"), "pinceau_prop", tr("Pinceau, gomme, couleur"));
        else
            carte("peinture", tr("Peinture"), "pinceau_prop", tr("Pinceau, tampon, gomme"));
        groupe(dessin ? tr("Dessin") : tr("Peinture (pinceau, tampon, gomme)"), &f);
        if (!dessin) {
            auto *pe = new QCheckBox(tr("Peindre sur ce calque"));
            pe->setToolTip(tr("Le pinceau, la gomme et le tampon de clonage agissent directement sur l'image du calque, "
                              "image par image"));
            pe->setChecked(k.peindre);
            connect(pe, &QCheckBox::toggled, this, [d, id](bool v) { surCalque(d, tr("Peindre sur ce calque"), id, [&](Calque &x) { x.peindre = v; }); });
            f->addRow(pe);
        }
    }
    if (k.genre == Genre::Dessin || ((k.genre == Genre::Image || k.genre == Genre::Video) && k.peindre)) {
        auto *aide = new QLabel(k.genre == Genre::Dessin
                                    ? tr("Dessinez dans l'image avec le bouton gauche (Ctrl : choisir ou déplacer un calque). "
                                         "Chaque image dessinée reste affichée jusqu'au dessin suivant.")
                                    : tr("Peignez dans l'image avec le bouton gauche (Ctrl : choisir ou déplacer le calque). "
                                         "Chaque image peinte reste jusqu'à la suivante : « Image vide ici » pour repartir "
                                         "de l'image d'origine."));
        aide->setWordWrap(true);
        aide->setObjectName("discret");
        f->addRow(aide);
        auto *coul = boutonCouleur(k.couleur);
        connect(coul, &QPushButton::clicked, this, [this, d, id, c = k.couleur] {
            const QColor n = QColorDialog::getColor(c, this, tr("Couleur"), QColorDialog::ShowAlphaChannel);
            if (n.isValid())
                surCalque(d, tr("Couleur du pinceau"), id, [&](Calque &x) { x.couleur = n; });
        });
        f->addRow(tr("Couleur"), rangCouleur(coul));
        auto *ep = new QDoubleSpinBox;
        ep->setRange(0.5, 500);
        ep->setDecimals(1);
        ep->setSuffix(QStringLiteral(" px"));
        ep->setValue(k.epaisseur_pinceau);
        connect(ep, &QDoubleSpinBox::valueChanged, this, [d, id](double v) {
            surCalque(d, tr("Épaisseur du pinceau"), id, [&](Calque &x) { x.epaisseur_pinceau = v; }, QStringLiteral("pinceau"));
        });
        f->addRow(tr("Épaisseur"), ep);
        auto *outil = new QComboBox;
        outil->addItems({tr("Pinceau"), tr("Gomme"), tr("Tampon de clonage")});
        outil->setCurrentIndex(k.tampon ? 2 : k.gomme ? 1 : 0);
        connect(outil, &QComboBox::currentIndexChanged, this, [d, id](int i) {
            surCalque(d, tr("Outil"), id, [&](Calque &x) {
                x.gomme = i == 1;
                x.tampon = i == 2;
            });
        });
        f->addRow(tr("Outil"), outil);
        auto *dou = new QSpinBox;
        dou->setRange(0, 100);
        dou->setSuffix(QStringLiteral(" %"));
        dou->setValue(int(std::lround(k.douceur_pinceau * 100)));
        dou->setToolTip(tr("Bord du pinceau adouci (0 % : net)"));
        connect(dou, &QSpinBox::valueChanged, this, [d, id](int v) {
            surCalque(d, tr("Douceur du pinceau"), id, [&](Calque &x) { x.douceur_pinceau = v / 100.0; }, QStringLiteral("douceur"));
        });
        f->addRow(tr("Douceur"), dou);
        if (k.tampon) {
            auto *aideT = new QLabel(tr("Alt + clic : point source, puis peignez : l'image y est recopiée. Le décalage reste "
                                        "le même pour les traits suivants."));
            aideT->setWordWrap(true);
            aideT->setObjectName("discret");
            f->addRow(aideT);
            for (int axe = 0; axe < 2; ++axe) {
                auto *sp = new QDoubleSpinBox;
                sp->setRange(-10000, 10000);
                sp->setDecimals(0);
                sp->setSuffix(QStringLiteral(" px"));
                sp->setValue(axe ? k.tampon_decalage.y() : k.tampon_decalage.x());
                connect(sp, &QDoubleSpinBox::valueChanged, this, [d, id, axe](double v) {
                    surCalque(d, tr("Décalage du tampon"), id, [&](Calque &x) {
                        (axe ? x.tampon_decalage.ry() : x.tampon_decalage.rx()) = v;
                    }, QStringLiteral("tampon%1").arg(axe));
                });
                f->addRow(axe ? tr("Source : décalage vertical") : tr("Source : décalage horizontal"), sp);
            }
            if (k.genre == Genre::Video) {
                auto *tps = new QDoubleSpinBox;
                tps->setRange(-3600, 3600);
                tps->setDecimals(2);
                tps->setSingleStep(1.0 / std::max(1.0, d->comp() ? d->comp()->ips : 25.0));
                tps->setSuffix(QStringLiteral(" s"));
                tps->setValue(k.tampon_temps);
                tps->setToolTip(tr("Prendre la source dans une autre image de la vidéo (par exemple −0,5 s : quand "
                                   "l'élément à cacher n'était pas encore là)"));
                connect(tps, &QDoubleSpinBox::valueChanged, this, [d, id](double v) {
                    surCalque(d, tr("Temps de la source"), id, [&](Calque &x) { x.tampon_temps = v; }, QStringLiteral("tampont"));
                });
                f->addRow(tr("Source : temps"), tps);
            }
        }
        auto *pel = new QCheckBox(tr("Pelures d'oignon (dessin d'avant en rouge, d'après en vert)"));
        pel->setChecked(k.pelures);
        connect(pel, &QCheckBox::toggled, this, [d, id](bool v) { surCalque(d, tr("Pelures d'oignon"), id, [&](Calque &x) { x.pelures = v; }); });
        f->addRow(QString(), pel);
        auto *lb = new QWidget;
        auto *hb = new QHBoxLayout(lb);
        hb->setContentsMargins(0, 0, 0, 0);
        auto *vide = new QPushButton(tr("Image vide ici"));
        vide->setToolTip(tr("Nouveau dessin vide à l'image de la tête de lecture"));
        connect(vide, &QPushButton::clicked, this, [d, id] {
            const double t = d->temps();
            surCalque(d, tr("Image vide ici"), id, [&](Calque &x) {
                x.dessinIci(t, d->comp() ? d->comp()->ips : 25).traits.clear();
            });
        });
        auto *copier = new QPushButton(tr("Copier le dessin ici"));
        copier->setToolTip(tr("Recopie le dessin montré à l'image de la tête de lecture, pour le modifier un peu"));
        connect(copier, &QPushButton::clicked, this, [d, id] {
            const double t = d->temps();
            surCalque(d, tr("Copier le dessin ici"), id, [&](Calque &x) {
                const int i = x.dessinA(t);
                const QVector<Trait> traits = i >= 0 ? x.dessins[i].traits : QVector<Trait>{};
                x.dessinIci(t, d->comp() ? d->comp()->ips : 25).traits = traits;
            });
        });
        auto *effacer = new QPushButton(tr("Enlever ce dessin"));
        connect(effacer, &QPushButton::clicked, this, [d, id] {
            const double t = d->temps();
            surCalque(d, tr("Enlever ce dessin"), id, [&](Calque &x) {
                if (const int i = x.dessinA(t); i >= 0)
                    x.dessins.removeAt(i);
            });
        });
        for (auto *b : {vide, copier, effacer})
            hb->addWidget(b);
        f->addRow(lb);
        auto *nb = new QLabel(tr("%n dessin(s)", nullptr, int(k.dessins.size())));
        nb->setObjectName("discret");
        f->addRow(nb);
    }

    // ---- contenu
    if (k.genre == Genre::Couleur || k.genre == Genre::Texte || k.genre == Genre::Forme) {
        if (k.genre == Genre::Texte)
            carte("contenu", tr("Texte"), "texte", tr("Mots, police, couleur, contour"));
        else if (k.genre == Genre::Forme)
            carte("contenu", tr("Forme"), "forme_prop", tr("Forme, couleur, contour"));
        else
            carte("contenu", tr("Couleur"), "forme_prop", tr("Couleur, taille"));
        groupe(k.genre == Genre::Texte ? tr("Texte") : k.genre == Genre::Forme ? tr("Forme") : tr("Couleur"), &f);
        if (k.genre == Genre::Texte) {
            auto *texte = new QPlainTextEdit(k.texte);
            texte->setFixedHeight(texte->fontMetrics().lineSpacing() * 4 + 12);
            connect(texte, &QPlainTextEdit::textChanged, this, [d, id, texte] {
                const QString t = texte->toPlainText();
                surCalque(d, tr("Modifier le texte"), id, [&](Calque &k) {
                    if (k.nom == k.texte || k.nom.isEmpty())
                        k.nom = t.section('\n', 0, 0).left(40);
                    k.texte = t;
                }, QStringLiteral("texte"));
            });
            f->addRow(texte);
            {   // données (CSV) : champs {colonne} dans le texte
                auto *ld = new QWidget;
                auto *hd = new QHBoxLayout(ld);
                hd->setContentsMargins(0, 0, 0, 0);
                QPushButton *retirerDonnees = nullptr;
                auto *charger = new QPushButton(k.colonnes.isEmpty() ? tr("Données (CSV)…") : tr("Autres données…"));
                charger->setToolTip(tr("Un tableau enregistré en CSV (Excel : Enregistrer sous > CSV) : écrivez {nom de "
                                       "colonne} dans le texte ; la ligne choisie s'affiche, les nombres comptent d'une "
                                       "ligne à l'autre"));
                connect(charger, &QPushButton::clicked, this, [this, d, id] {
                    const QString fic = QFileDialog::getOpenFileName(this, tr("Données (CSV)"), {},
                                                                     tr("Tableaux CSV (*.csv *.txt *.tsv)"));
                    if (fic.isEmpty())
                        return;
                    QStringList cols;
                    QVector<QStringList> lignes;
                    if (!lireCsv(fic, cols, lignes)) {
                        QMessageBox::warning(this, tr("Données (CSV)"), tr("Ce fichier ne peut pas être lu comme un tableau."));
                        return;
                    }
                    surCalque(d, tr("Données du texte"), id, [&](Calque &k) {
                        k.colonnes = cols;
                        k.donnees = lignes;
                        if (!k.texte.contains('{') && !cols.isEmpty())
                            k.texte = QLatin1Char('{') + cols.first() + QLatin1Char('}');
                    });
                });
                hd->addWidget(charger, 1);
                if (!k.colonnes.isEmpty()) {
                    auto *champ = new QPushButton(tr("Insérer un champ"));
                    auto *mch = new QMenu(champ);
                    for (const QString &c : k.colonnes)
                        mch->addAction(c, this, [d, id, c] {
                            surCalque(d, tr("Insérer un champ"), id, [&](Calque &k) { k.texte += QLatin1Char('{') + c + QLatin1Char('}'); });
                        });
                    champ->setMenu(mch);
                    hd->addWidget(champ, 1);
                    auto *retirer = new QPushButton(tr("Retirer"));
                    charger->setObjectName("etroit");
                    champ->setObjectName("etroit");
                    retirer->setObjectName("etroit");
                    retirerDonnees = retirer;
                    connect(retirer, &QPushButton::clicked, this, [d, id] {
                        surCalque(d, tr("Retirer les données"), id, [&](Calque &k) {
                            k.colonnes.clear();
                            k.donnees.clear();
                        });
                    });
                }
                f->addRow(ld);
                if (!k.colonnes.isEmpty()) {
                    auto *info = new QLabel(tr("%n ligne(s) : %1", nullptr, int(k.donnees.size())).arg(k.colonnes.join(QStringLiteral(", "))));
                    info->setWordWrap(true);
                    info->setObjectName("discret");
                    auto *li = new QWidget;
                    auto *hi = new QHBoxLayout(li);
                    hi->setContentsMargins(0, 0, 0, 0);
                    hi->addWidget(info, 1);
                    hi->addWidget(retirerDonnees);
                    f->addRow(li);
                    f->addRow(nomPropriete("ligne_donnees"), ligneValeur(id, "ligne_donnees", {}, 1, 1, std::max<double>(1, k.donnees.size()), 1, {}));
                }
            }
            auto *police = new QFontComboBox;
            police->setCurrentFont(QFont(k.police));
            connect(police, &QFontComboBox::currentFontChanged, this, [d, id](const QFont &p) {
                surCalque(d, tr("Police"), id, [&](Calque &k) { k.police = p.family(); });
            });
            auto *lignePolice = new QHBoxLayout;
            auto *ajouterPolice = new QToolButton;
            ajouterPolice->setText(QStringLiteral("+"));
            ajouterPolice->setToolTip(tr("Ajouter une police…"));
            lignePolice->addWidget(police, 1);
            lignePolice->addWidget(ajouterPolice);
            connect(ajouterPolice, &QToolButton::clicked, this, [this, police = QPointer<QFontComboBox>(police)] {
                QStringList familles;
                const QString t = installpolices::demander(this, &familles);
                if (police && !familles.isEmpty())
                    police->setCurrentFont(QFont(familles.first()));
                if (!t.isEmpty())
                    QToolTip::showText(QCursor::pos(), t, this, {}, 8000);
            });
            f->addRow(tr("Police"), lignePolice);
            auto *ligne = new QWidget;
            auto *h = new QHBoxLayout(ligne);
            h->setContentsMargins(0, 0, 0, 0);
            auto *gras = new QCheckBox(tr("Gras"));
            gras->setChecked(k.gras);
            auto *ital = new QCheckBox(tr("Italique"));
            ital->setChecked(k.italique);
            auto *align = new QComboBox;
            align->addItems({tr("À gauche"), tr("Centré"), tr("À droite")});
            align->setCurrentIndex(k.alignement);
            h->addWidget(gras);
            h->addWidget(ital);
            h->addWidget(align, 1);
            connect(gras, &QCheckBox::toggled, this, [d, id](bool v) { surCalque(d, tr("Gras"), id, [&](Calque &k) { k.gras = v; }); });
            connect(ital, &QCheckBox::toggled, this, [d, id](bool v) { surCalque(d, tr("Italique"), id, [&](Calque &k) { k.italique = v; }); });
            connect(align, &QComboBox::currentIndexChanged, this, [d, id](int v) {
                surCalque(d, tr("Alignement"), id, [&](Calque &k) { k.alignement = v; });
            });
            f->addRow(ligne);
            auto *vertical = new QCheckBox(tr("Texte vertical"));
            vertical->setToolTip(tr("Les lettres l'une sous l'autre ; chaque ligne devient une colonne, de droite à gauche"));
            vertical->setChecked(k.texte_vertical);
            connect(vertical, &QCheckBox::toggled, this, [d, id](bool v) { surCalque(d, tr("Texte vertical"), id, [&](Calque &k) { k.texte_vertical = v; }); });
            f->addRow(vertical);
            auto *compte = new QCheckBox(tr("Nombre animé (compteur)"));
            compte->setToolTip(tr("Le signe # du texte devient un nombre que vous animez (« Plus que # jours ») ; sans #, tout le texte est le nombre"));
            compte->setChecked(k.nombre_actif);
            connect(compte, &QCheckBox::toggled, this, [d, id](bool v) {
                surCalque(d, tr("Nombre animé (compteur)"), id, [&](Calque &k) {
                    k.nombre_actif = v;
                    k.nombre_virgule = tr(",", "séparateur des décimales");
                });
            });
            f->addRow(compte);
            if (k.nombre_actif) {
                f->addRow(nomPropriete("nombre"), ligneValeur(id, "nombre", {}, 1, -1e9, 1e9, 1, {}));
                auto liste = [&](const QString &titre, const QStringList &choix, int Calque::*champ) {
                    auto *b = new QComboBox;
                    b->addItems(choix);
                    b->setCurrentIndex(k.*champ);
                    connect(b, &QComboBox::currentIndexChanged, this, [d, id, champ, titre](int v) {
                        surCalque(d, titre, id, [&](Calque &k) { k.*champ = v; });
                    });
                    f->addRow(titre, b);
                };
                liste(tr("Écriture"), {tr("Nombre"), tr("Minutes : secondes"), tr("Heures : minutes : secondes")}, &Calque::nombre_format);
                liste(tr("Arrondi"), {tr("Au plus proche"), tr("Vers le haut (compte à rebours)"), tr("Vers le bas (chronomètre)")}, &Calque::nombre_arrondi);
                auto entier = [&](const QString &titre, int mini, int maxi, int Calque::*champ) {
                    auto *b = new QSpinBox;
                    b->setRange(mini, maxi);
                    b->setValue(k.*champ);
                    connect(b, &QSpinBox::valueChanged, this, [d, id, champ, titre](int v) {
                        surCalque(d, titre, id, [&](Calque &k) { k.*champ = v; }, titre);
                    });
                    f->addRow(titre, b);
                };
                if (k.nombre_format == 0)
                    entier(tr("Décimales"), 0, 6, &Calque::nombre_decimales);
                entier(tr("Chiffres au moins"), 1, 12, &Calque::nombre_chiffres);
            }
            f->addRow(nomPropriete("taille_texte"), ligneValeur(id, "taille_texte", {}, 1, 1, 2000, 1, QStringLiteral(" px")));
            {
                auto *large = new QSpinBox;
                large->setRange(0, 100000);
                large->setSingleStep(10);
                large->setSuffix(QStringLiteral(" px"));
                large->setSpecialValueText(tr("libre"));
                large->setKeyboardTracking(false);
                large->setValue(int(std::lround(k.largeur_max)));
                large->setToolTip(tr("Un texte plus long est réduit pour tenir dans cette largeur : utile pour un modèle dont le "
                                     "texte change (0 : libre)"));
                connect(large, &QSpinBox::valueChanged, this, [d, id](int v) {
                    surCalque(d, tr("Largeur maximale"), id, [&](Calque &k) { k.largeur_max = v; }, QStringLiteral("largeur_max"));
                });
                f->addRow(tr("Largeur maximale"), large);
            }
            f->addRow(nomPropriete("interlettre"), ligneValeur(id, "interlettre", {}, 1, -200, 500, 0.5, QStringLiteral(" px")));
            {   // texte sur un tracé : un masque du calque (dessiné à la plume)
                auto *trace = new QComboBox;
                trace->addItem(tr("Aucun (texte droit)"));
                for (int m = 0; m < k.masques.size(); ++m)
                    trace->addItem(k.masques[m].nom.isEmpty() ? tr("Masque %1").arg(m + 1) : k.masques[m].nom);
                trace->setCurrentIndex(std::clamp(k.trace_texte, 0, int(k.masques.size())));
                trace->setToolTip(tr("Le texte suit un masque du calque (dessinez-le à la plume, touche G, le calque de "
                                     "texte choisi) ; ce masque ne découpe plus le texte"));
                connect(trace, &QComboBox::currentIndexChanged, this, [d, id](int v) {
                    surCalque(d, tr("Texte sur un tracé"), id, [&](Calque &k) { k.trace_texte = v; });
                });
                f->addRow(tr("Sur un tracé"), trace);
                if (k.trace_texte > 0 && k.trace_texte <= k.masques.size()) {
                    f->addRow(nomPropriete("marge_trace"), ligneValeur(id, "marge_trace", {}, 1, -1000, 1000, 0.5, QStringLiteral(" %")));
                    auto *inv = new QCheckBox(tr("Dans l'autre sens (de l'autre côté du tracé)"));
                    inv->setChecked(k.trace_inverse);
                    connect(inv, &QCheckBox::toggled, this, [d, id](bool v) { surCalque(d, tr("Texte sur un tracé"), id, [&](Calque &k) { k.trace_inverse = v; }); });
                    f->addRow(inv);
                }
            }
            auto *var = new QCheckBox(tr("Police variable (graisse et largeur animables)"));
            var->setChecked(k.police_variable);
            var->setToolTip(tr("Pour les polices variables (Bahnschrift, Segoe UI Variable…) : la graisse et la largeur "
                               "changent en douceur ; les autres polices passent d'une graisse à l'autre"));
            connect(var, &QCheckBox::toggled, this, [d, id](bool v) {
                surCalque(d, tr("Police variable"), id, [&](Calque &k) {
                    k.police_variable = v;
                    if (v && !k.graisse.animee())
                        k.graisse.valeur = {k.gras ? 700.0 : 400.0};
                });
            });
            f->addRow(var);
            if (k.police_variable) {
                f->addRow(nomPropriete("graisse"), ligneValeur(id, "graisse", {}, 1, 1, 1000, 10, {}));
                f->addRow(nomPropriete("largeur_police"), ligneValeur(id, "largeur_police", {}, 1, 25, 200, 1, QStringLiteral(" %")));
            }
        }
        if (k.genre == Genre::Forme) {
            auto *genre = new QComboBox;
            genre->addItems({tr("Rectangle"), tr("Ellipse"), tr("Polygone"), tr("Étoile"), tr("Tracé libre (plume)")});
            genre->setCurrentIndex(int(k.forme));
            connect(genre, &QComboBox::currentIndexChanged, this, [d, id](int i) {
                surCalque(d, tr("Genre de forme"), id, [&](Calque &k) {
                    // vers le tracé libre : la forme actuelle devient un tracé modifiable à la plume
                    if (GenreForme(i) == GenreForme::Trace && k.forme != GenreForme::Trace && k.chemin.valeur.isEmpty() &&
                        !k.chemin.animee()) {
                        Calque sans = k;
                        sans.zigzag.valeur = {0};
                        sans.zigzag.cles.clear();
                        sans.tourbillon.valeur = {0};
                        sans.tourbillon.cles.clear();
                        sans.gonfler.valeur = {0};
                        sans.gonfler.cles.clear();
                        sans.fusion_traces = 0;
                        const double t = d->temps();
                        k.chemin.valeur = encoderTrace(traceDepuisChemin(cheminForme(sans, t)));
                        if (k.forme == GenreForme::Rectangle)
                            k.arrondi.valeur = {0};
                    }
                    k.forme = GenreForme(i);
                });
            });
            f->addRow(tr("Genre"), genre);
            if (k.forme != GenreForme::Trace)
                f->addRow(nomPropriete("taille_forme"), ligneValeur(id, "taille_forme", {}, 2, 0, 20000, 1, QStringLiteral(" px")));
            else {
                auto *aide = new QLabel(tr("Dessinez et modifiez le tracé à la plume (Animation > Plume, touche G)"));
                aide->setWordWrap(true);
                f->addRow(aide);
            }
            if (k.forme != GenreForme::Ellipse)
                f->addRow(nomPropriete("arrondi"), ligneValeur(id, "arrondi", {}, 1, 0, 5000, 1, QStringLiteral(" px")));
            if (k.forme == GenreForme::Polygone || k.forme == GenreForme::Etoile) {
                auto *cotes = new QSpinBox;
                cotes->setRange(3, 64);
                cotes->setValue(k.cotes);
                connect(cotes, &QSpinBox::valueChanged, this, [d, id](int v) {
                    surCalque(d, tr("Nombre de côtés"), id, [&](Calque &k) { k.cotes = v; }, QStringLiteral("cotes"));
                });
                f->addRow(k.forme == GenreForme::Etoile ? tr("Branches") : tr("Côtés"), cotes);
            }
            if (k.forme == GenreForme::Etoile)
                f->addRow(nomPropriete("creux"), ligneValeur(id, "creux", {}, 1, 0, 95, 1, QStringLiteral(" %")));
            // modificateurs de forme
            f->addRow(nomPropriete("zigzag"), ligneValeur(id, "zigzag", {}, 1, -2000, 2000, 1, QStringLiteral(" px")));
            if (k.zigzag.animee() || std::abs(k.zigzag.valeur.value(0)) > 1e-9) {
                f->addRow(nomPropriete("cretes"), ligneValeur(id, "cretes", {}, 1, 1, 500, 1, {}));
                auto *lisse = new QCheckBox(tr("Zigzag arrondi (vagues)"));
                lisse->setChecked(k.zigzag_lisse);
                connect(lisse, &QCheckBox::toggled, this, [d, id](bool v) {
                    surCalque(d, tr("Zigzag arrondi"), id, [&](Calque &k) { k.zigzag_lisse = v; });
                });
                f->addRow(lisse);
            }
            f->addRow(nomPropriete("tourbillon"), ligneValeur(id, "tourbillon", {}, 1, -100000, 100000, 1, QStringLiteral(" °")));
            f->addRow(nomPropriete("gonfler"), ligneValeur(id, "gonfler", {}, 1, -200, 200, 1, QStringLiteral(" %")));
            if (k.forme == GenreForme::Trace) {
                auto *fu = new QComboBox;
                fu->addItems({tr("Aucune (les tracés se superposent)"), tr("Union"), tr("Soustraire"), tr("Intersection"),
                              tr("Exclusion")});
                fu->setCurrentIndex(k.fusion_traces);
                fu->setToolTip(tr("Plusieurs tracés dans la forme : les réunir, retirer les suivants du premier, garder "
                                  "ce qu'ils ont en commun, ou ce qu'ils n'ont pas en commun"));
                connect(fu, &QComboBox::currentIndexChanged, this, [d, id](int v) {
                    surCalque(d, tr("Fusion des tracés"), id, [&](Calque &k) { k.fusion_traces = v; });
                });
                f->addRow(tr("Fusion des tracés"), fu);
            }
            auto *remplir = new QCheckBox(tr("Remplir"));
            remplir->setChecked(k.remplir);
            connect(remplir, &QCheckBox::toggled, this, [d, id](bool v) { surCalque(d, tr("Remplir"), id, [&](Calque &k) { k.remplir = v; }); });
            f->addRow(remplir);
        }
        auto *coul = boutonCouleur(k.couleur);
        connect(coul, &QPushButton::clicked, this, [this, d, id, k] {
            const QColor c = QColorDialog::getColor(k.couleur, this, tr("Couleur"), QColorDialog::ShowAlphaChannel);
            if (c.isValid())
                surCalque(d, tr("Couleur"), id, [&](Calque &x) { x.couleur = c; });
        });
        f->addRow(tr("Couleur"), rangCouleur(coul));
        if (k.genre == Genre::Texte || k.genre == Genre::Forme) {
            auto *contour = new QCheckBox(tr("Contour"));
            contour->setChecked(k.contourner);
            connect(contour, &QCheckBox::toggled, this, [d, id](bool v) { surCalque(d, tr("Contour"), id, [&](Calque &k) { k.contourner = v; }); });
            auto *cc = boutonCouleur(k.couleur_contour);
            connect(cc, &QPushButton::clicked, this, [this, d, id, k] {
                const QColor c = QColorDialog::getColor(k.couleur_contour, this, tr("Couleur du contour"), QColorDialog::ShowAlphaChannel);
                if (c.isValid())
                    surCalque(d, tr("Couleur du contour"), id, [&](Calque &x) { x.couleur_contour = c; });
            });
            f->addRow(contour, rangCouleur(cc));
            f->addRow(nomPropriete("epaisseur"), ligneValeur(id, "epaisseur", {}, 1, 0, 500, 0.5, QStringLiteral(" px")));
            if (k.genre == Genre::Forme) {
                f->addRow(nomPropriete("debut_trace"), ligneValeur(id, "debut_trace", {}, 1, 0, 100, 1, QStringLiteral(" %")));
                f->addRow(nomPropriete("fin_trace"), ligneValeur(id, "fin_trace", {}, 1, 0, 100, 1, QStringLiteral(" %")));
                f->addRow(nomPropriete("decalage_trace"), ligneValeur(id, "decalage_trace", {}, 1, -100000, 100000, 1, QStringLiteral(" %")));
                f->addRow(nomPropriete("tirets"), ligneValeur(id, "tirets", {}, 1, 0, 10000, 1, QStringLiteral(" px")));
                if (k.tirets.animee() || k.tirets.valeur.value(0) > 0) {
                    f->addRow(nomPropriete("tirets_ecart"), ligneValeur(id, "tirets_ecart", {}, 1, 0.5, 10000, 1, QStringLiteral(" px")));
                    f->addRow(nomPropriete("tirets_decalage"), ligneValeur(id, "tirets_decalage", {}, 1, -1e6, 1e6, 1, QStringLiteral(" px")));
                    auto *ronds = new QCheckBox(tr("Bouts ronds (points)"));
                    ronds->setChecked(k.tirets_ronds);
                    connect(ronds, &QCheckBox::toggled, this, [d, id](bool v) { surCalque(d, tr("Bouts ronds (points)"), id, [&](Calque &k) { k.tirets_ronds = v; }); });
                    f->addRow(ronds);
                }
                // dégradés du remplissage et du contour
                auto ligneDegrade = [this, d, id, &f](const QString &titre, int genre, const QColor &c2, bool contour) {
                    auto *w = new QWidget;
                    auto *h = new QHBoxLayout(w);
                    h->setContentsMargins(0, 0, 0, 0);
                    auto *g = new QComboBox;
                    g->addItems({tr("Aucun"), tr("Linéaire"), tr("Radial"), tr("Conique"), tr("Arc-en-ciel")});
                    g->setCurrentIndex(genre);
                    connect(g, &QComboBox::currentIndexChanged, this, [d, id, contour](int v) {
                        surCalque(d, tr("Dégradé"), id, [&](Calque &k) { (contour ? k.degrade_contour : k.degrade_remplir) = v; });
                    });
                    h->addWidget(g, 1);
                    if (genre && genre != 4) {
                        auto *b = boutonCouleur(c2);
                        b->setToolTip(tr("Deuxième couleur du dégradé"));
                        connect(b, &QPushButton::clicked, this, [this, d, id, c2, contour] {
                            const QColor c = QColorDialog::getColor(c2, this, tr("Deuxième couleur du dégradé"), QColorDialog::ShowAlphaChannel);
                            if (c.isValid())
                                surCalque(d, tr("Dégradé"), id, [&](Calque &x) { (contour ? x.couleur_contour2 : x.couleur2) = c; });
                        });
                        h->addWidget(b);
                    }
                    f->addRow(titre, w);
                };
                ligneDegrade(tr("Dégradé du remplissage"), k.degrade_remplir, k.couleur2, false);
                ligneDegrade(tr("Dégradé du contour"), k.degrade_contour, k.couleur_contour2, true);
                if (k.degrade_remplir || k.degrade_contour)
                    f->addRow(nomPropriete("angle_degrade"), ligneValeur(id, "angle_degrade", {}, 1, -100000, 100000, 1, QStringLiteral(" °")));
                auto *ext = new QCheckBox(tr("Deuxième contour"));
                ext->setChecked(k.contour_ext);
                ext->setToolTip(tr("Une bordure de plus, autour du contour (bordure double, ombre de bord)"));
                connect(ext, &QCheckBox::toggled, this, [d, id](bool v) {
                    surCalque(d, tr("Deuxième contour"), id, [&](Calque &k) { k.contour_ext = v; });
                });
                auto *ce = boutonCouleur(k.couleur_ext);
                connect(ce, &QPushButton::clicked, this, [this, d, id, k] {
                    const QColor c = QColorDialog::getColor(k.couleur_ext, this, tr("Couleur du 2e contour"), QColorDialog::ShowAlphaChannel);
                    if (c.isValid())
                        surCalque(d, tr("Couleur du 2e contour"), id, [&](Calque &x) { x.couleur_ext = c; });
                });
                f->addRow(ext, rangCouleur(ce));
                if (k.contour_ext)
                    f->addRow(nomPropriete("epaisseur_ext"), ligneValeur(id, "epaisseur_ext", {}, 1, 0, 500, 0.5, QStringLiteral(" px")));
            }
        }
        if (k.genre == Genre::Couleur) {
            auto *taille = new QWidget;
            auto *h = new QHBoxLayout(taille);
            h->setContentsMargins(0, 0, 0, 0);
            auto *lw = new QSpinBox, *lh = new QSpinBox;
            for (auto *s : {lw, lh}) {
                s->setRange(1, 16384);
                s->setSuffix(QStringLiteral(" px"));
                h->addWidget(s);
            }
            lw->setValue(k.largeur);
            lh->setValue(k.hauteur);
            connect(lw, &QSpinBox::valueChanged, this, [d, id](int v) { surCalque(d, tr("Taille"), id, [&](Calque &k) { k.largeur = v; }, QStringLiteral("l")); });
            connect(lh, &QSpinBox::valueChanged, this, [d, id](int v) { surCalque(d, tr("Taille"), id, [&](Calque &k) { k.hauteur = v; }, QStringLiteral("h")); });
            f->addRow(tr("Taille"), taille);
        }
    }

    // ---- transformation
    int rangOpacite = -1;     // avant « Calque 3D » et « Réinitialiser »
    if (k.genre != Genre::Son && k.genre != Genre::Ajustement) {
        carte("transfo", tr("Position et taille"), "place_prop",
              k.genre == Genre::Camera || k.genre == Genre::Lumiere ? tr("Place, rotation") : tr("Place, échelle, rotation, opacité"));
        QWidget *aligner = nullptr;
        if (k.genre != Genre::Camera && k.genre != Genre::Lumiere) {   // aligner et répartir, en un clic
            aligner = groupe(tr("Aligner"), &f);
            auto *w = new QWidget;
            auto *h = new QHBoxLayout(w);
            h->setContentsMargins(0, 0, 0, 0);
            h->setSpacing(2);
            const QList<QPair<QString, QString>> l = {
                {"al_gauche", tr("Aligner à gauche")}, {"al_milieu_h", tr("Centrer en largeur")}, {"al_droite", tr("Aligner à droite")},
                {"al_haut", tr("Aligner en haut")}, {"al_milieu_v", tr("Centrer en hauteur")}, {"al_bas", tr("Aligner en bas")},
                {"rep_h", tr("Répartir en largeur (trois calques choisis ou plus)")}, {"rep_v", tr("Répartir en hauteur (trois calques choisis ou plus)")}};
            for (int i = 0; i < l.size(); ++i) {
                auto *b = new QToolButton;
                b->setIcon(icones::icone(l[i].first, 20));
                b->setToolTip(l[i].second);
                b->setAutoRaise(true);
                if (i >= 6)
                    b->setEnabled(d->choisis().size() >= 3);
                connect(b, &QToolButton::clicked, this, [this, i] { i < 6 ? emit alignementDemande(i) : emit repartitionDemandee(i == 6); });
                h->addWidget(b);
            }
            h->addStretch();
            f->addRow(w);
            if (d->choisis().size() > 1) {
                auto *sur = new QComboBox;
                sur->setObjectName(QStringLiteral("aligner_sur"));   // suit aussi le menu Calque > Aligner
                sur->addItems({tr("Par rapport à la composition"), tr("Les calques choisis entre eux")});
                sur->setCurrentIndex(QSettings().value("aligner/entre_calques", false).toBool() ? 1 : 0);
                connect(sur, &QComboBox::currentIndexChanged, this, [](int i) { QSettings().setValue("aligner/entre_calques", i == 1); });
                f->addRow(sur);
            }
        }
        groupe(tr("Transformation"), &f);
        if (aligner)
            m_carte->pile()->addWidget(aligner);     // sous la transformation
        const bool cam = k.genre == Genre::Camera || k.genre == Genre::Lumiere;
        const bool lum = k.genre == Genre::Lumiere;
        if (!cam)
            f->addRow(nomPropriete("ancrage"), ligneValeur(id, "ancrage", {}, 2, -100000, 100000, 1, {}));
        f->addRow(nomPropriete("position"), ligneValeur(id, "position", {}, 2, -100000, 100000, 1, {}));
        if (k.trois_d || cam)
            f->addRow(nomPropriete("position_z"), ligneValeur(id, "position_z", {}, 1, -1000000, 1000000, 1, {}));
        if (!cam)
            f->addRow(nomPropriete("echelle"), ligneValeur(id, "echelle", {}, 2, -100000, 100000, 1, QStringLiteral(" %")));
        if ((k.trois_d || cam) && !lum) {
            f->addRow(nomPropriete("rotation_x"), ligneValeur(id, "rotation_x", {}, 1, -100000, 100000, 1, QStringLiteral("°")));
            f->addRow(nomPropriete("rotation_y"), ligneValeur(id, "rotation_y", {}, 1, -100000, 100000, 1, QStringLiteral("°")));
        }
        if (!lum)
            f->addRow(nomPropriete("rotation"), ligneValeur(id, "rotation", {}, 1, -100000, 100000, 1, QStringLiteral("°")));
        rangOpacite = f->rowCount();
        if (!cam && k.genre != Genre::Nul) {
            auto *td = new QCheckBox(tr("Calque 3D"));
            td->setChecked(k.trois_d);
            td->setToolTip(tr("Le calque prend une profondeur (Z) et des rotations X et Y ; la caméra de la composition "
                              "le voit en perspective"));
            connect(td, &QCheckBox::toggled, this, [d, id](bool v) {
                surCalque(d, tr("Calque 3D"), id, [&](Calque &k) { k.trois_d = v; });
            });
            f->addRow(td);
        }
        if (!cam) {   // valeurs d'origine
            auto *re = new QPushButton(tr("Réinitialiser"));
            re->setToolTip(tr("Remet les valeurs d'origine (au milieu, 100 %, sans rotation)"));
            auto *mr = new QMenu(re);
            mr->addAction(tr("Toute la transformation"), this, [this] {
                emit reinitialisationDemandee({"ancrage", "position", "position_z", "echelle", "rotation", "rotation_x", "rotation_y", "opacite"});
            });
            mr->addSeparator();
            for (const char *x : {"ancrage", "position", "echelle", "rotation", "opacite"})
                mr->addAction(nomPropriete(x), this, [this, x] { emit reinitialisationDemandee({QString::fromLatin1(x)}); });
            re->setMenu(mr);
            f->addRow(re);
        }
    }
    // (juste après la transformation : le relief et les lumières 3D ont leurs propres cadres)
    if (k.genre != Genre::Son && k.genre != Genre::Camera && k.genre != Genre::Lumiere) {
        if (k.genre == Genre::Ajustement)
        {
            carte("calque", tr("Calque"), "calque", {});
            groupe(tr("Calque"), &f);
        }
        f->insertRow(rangOpacite, nomPropriete("opacite"), ligneValeur(id, "opacite", {}, 1, 0, 100, 1, QStringLiteral(" %")));
    }
    if (k.genre == Genre::Modele) {
        carte("3d", tr("3D"), "cube", tr("Objet, relief, profondeur"));
        groupe(tr("Objet 3D"), &f);
        const auto m = chargerModele(k.fichier);
        auto *info = new QLabel(m && m->ok() && !m->taches.empty() ? tr("Scène en taches : %1 points").arg(QLocale().toString(qint64(m->taches.size())))
                                : m && m->ok() ? tr("%1 triangles, %2 matières").arg(m->triangles).arg(m->matieres.size())
                                             : (m ? m->erreur : QString()));
        info->setWordWrap(true);
        if (m && m->armature) {
            auto *an = new QComboBox;
            an->setObjectName(QStringLiteral("animation3d"));
            an->addItem(tr("(immobile)"));
            for (size_t i = 0; i < m->armature->animations.size(); ++i) {
                const AnimationModele &x = m->armature->animations[i];
                an->addItem(tr("%1 (%2 s)").arg(x.nom.isEmpty() ? tr("Animation %1").arg(i + 1) : x.nom, QLocale().toString(x.duree, 'f', 1)));
            }
            an->setCurrentIndex(std::clamp(k.anim3d + 1, 0, an->count() - 1));
            connect(an, &QComboBox::currentIndexChanged, this, [d, id](int i) {
                surCalque(d, tr("Animation de l'objet"), id, [&](Calque &x) { x.anim3d = i - 1; });
            });
            f->addRow(tr("Animation"), an);
            if (k.anim3d >= 0) {
                auto champ = [&](const QString &nom, double Calque::*quoi, double mini, double maxi, double pas, int decimales, const QString &unite, const QString &aide) {
                    auto *v = new QDoubleSpinBox;
                    v->setRange(mini, maxi);
                    v->setSingleStep(pas);
                    v->setDecimals(decimales);
                    v->setSuffix(unite);
                    v->setValue(k.*quoi);
                    v->setKeyboardTracking(false);
                    v->setToolTip(aide);
                    connect(v, &QDoubleSpinBox::valueChanged, this, [d, id, nom, quoi](double x) {
                        surCalque(d, nom, id, [&](Calque &y) { y.*quoi = x; });
                    });
                    f->addRow(nom, v);
                };
                champ(tr("Vitesse de l'animation"), &Calque::anim3d_vitesse, -1000, 1000, 10, 0, QStringLiteral(" %"), tr("100 % : normale ; négative : à l'envers ; 0 : arrêtée"));
                champ(tr("Commencer plus loin"), &Calque::anim3d_decalage, -100000, 100000, 0.1, 2, QStringLiteral(" s"), tr("Moment de l'animation montré au début du calque"));
                auto *b = new QCheckBox(tr("Répéter"));
                b->setChecked(k.anim3d_boucle);
                connect(b, &QCheckBox::toggled, this, [d, id](bool v) { surCalque(d, tr("Répéter l'animation"), id, [&](Calque &x) { x.anim3d_boucle = v; }); });
                f->addRow(b);
            }
        }
        if (m && m->ok() && m->taches.empty()) {
            struct Pret { QString nom; double metal, rugosite; };
            const QVector<Pret> prets = {{estForme3D(k.fichier) ? tr("Simple") : tr("Celle du fichier"), -1, -1}, {tr("Mate"), 0, 90},
                                         {tr("Satinée"), 0, 45}, {tr("Laquée"), 0, 8}, {tr("Métal brossé"), 100, 40}, {tr("Métal poli"), 100, 15},
                                         {tr("Miroir"), 100, 0}};
            auto *mat = new QComboBox;
            mat->setObjectName(QStringLiteral("matiere3d"));
            int actuel = k.matiere3d ? int(prets.size()) : 0;
            for (int i = 0; i < prets.size(); ++i) {
                mat->addItem(prets[i].nom);
                if (k.matiere3d && !k.metal.animee() && !k.rugosite.animee() && k.metal.valeur.value(0) == prets[i].metal && k.rugosite.valeur.value(0) == prets[i].rugosite)
                    actuel = i;
            }
            if (actuel == prets.size())
                mat->addItem(tr("Personnelle"));
            mat->setCurrentIndex(actuel);
            mat->setToolTip(tr("Les reflets viennent de l'environnement (menu 3D) ; sans environnement, d'un studio photo"));
            connect(mat, &QComboBox::activated, this, [d, id, prets](int i) {
                if (i >= prets.size())
                    return;
                surCalque(d, tr("Matière"), id, [&](Calque &x) {
                    x.matiere3d = i > 0;
                    if (i > 0) {
                        x.metal = Propriete(QStringLiteral("metal"), {prets[i].metal});
                        x.rugosite = Propriete(QStringLiteral("rugosite"), {prets[i].rugosite});
                    }
                });
            });
            f->addRow(tr("Matière"), mat);
            if (k.matiere3d) {
                f->addRow(nomPropriete("metal"), ligneValeur(id, "metal", {}, 1, 0, 100, 5, QStringLiteral(" %")));
                f->addRow(nomPropriete("rugosite"), ligneValeur(id, "rugosite", {}, 1, 0, 100, 5, QStringLiteral(" %")));
            }
        }
        if (estForme3D(k.fichier)) {
            auto *forme = new QComboBox;
            forme->setObjectName(QStringLiteral("forme3d"));
            for (const Info3D &x : formes3D()) {
                forme->addItem(QCoreApplication::translate("motion", x.nom), QStringLiteral("forme3d:") + QLatin1String(x.id));
                if (k.fichier == forme->itemData(forme->count() - 1).toString())
                    forme->setCurrentIndex(forme->count() - 1);
            }
            connect(forme, &QComboBox::currentIndexChanged, this, [d, id, forme](int i) {
                surCalque(d, tr("Changer de forme"), id, [&](Calque &x) { x.fichier = forme->itemData(i).toString(); });
            });
            f->addRow(tr("Forme"), forme);
            auto *coul = boutonCouleur(k.couleur);
            connect(coul, &QPushButton::clicked, this, [this, d, id, avant = k.couleur] {
                const QColor n = QColorDialog::getColor(avant, this, tr("Couleur"));
                if (n.isValid())
                    surCalque(d, tr("Couleur"), id, [&](Calque &x) { x.couleur = n; });
            });
            f->addRow(tr("Couleur"), rangCouleur(coul));
        }
        f->addRow(info);
        if (k.nuage)
            f->addRow(nomPropriete("points_proche"), ligneValeur(id, "points_proche", {}, 1, 0, 1000000, 10, QStringLiteral(" px")));
        if (k.nuage)
            groupePoints(k);
    }
    if (k.trois_d && k.genre != Genre::Camera && k.genre != Genre::Lumiere && k.genre != Genre::Nul &&
        k.genre != Genre::Son && k.genre != Genre::Ajustement && k.genre != Genre::Modele) {
        carte("3d", tr("3D"), "cube", tr("Objet, relief, profondeur"));
        groupe(tr("Relief en volume"), &f);
        f->addRow(nomPropriete("relief"), ligneValeur(id, "relief", {}, 1, 0, 100000, 1, QStringLiteral(" px")));
        auto *cr = new QComboBox;
        cr->addItems({tr("Couleurs du bord du calque"), tr("Une couleur")});
        cr->setCurrentIndex(k.couleur_relief.isValid() ? 1 : 0);
        cr->setToolTip(tr("Couleur des côtés : celles du calque près de son bord, ou une couleur choisie"));
        connect(cr, &QComboBox::currentIndexChanged, this, [d, id](int i) {
            surCalque(d, tr("Couleur du relief"), id, [&](Calque &x) { x.couleur_relief = i ? QColor(90, 90, 100) : QColor(); });
        });
        f->addRow(tr("Côtés"), cr);
        if (k.couleur_relief.isValid()) {
            auto *b = boutonCouleur(k.couleur_relief);
            connect(b, &QPushButton::clicked, this, [this, d, id, k] {
                const QColor c = QColorDialog::getColor(k.couleur_relief, this, tr("Couleur des côtés"));
                if (c.isValid())
                    surCalque(d, tr("Couleur du relief"), id, [&](Calque &x) { x.couleur_relief = c; });
            });
            f->addRow(tr("Couleur des côtés"), rangCouleur(b));
        }
    }
    if (k.genre == Genre::Lumiere) {
        carte("contenu", tr("Lumière"), "soleil", tr("Genre, couleur, force, ombres"));
        groupe(tr("Lumière"), &f);
        auto *genre = new QComboBox;
        genre->addItems({tr("Ponctuelle (ampoule)"), tr("Projecteur (cône)"), tr("Parallèle (soleil)"), tr("Ambiante (partout)")});
        genre->setCurrentIndex(int(k.lumiere));
        connect(genre, &QComboBox::currentIndexChanged, this, [d, id](int i) {
            surCalque(d, tr("Genre de lumière"), id, [&](Calque &x) { x.lumiere = GenreLumiere(i); });
        });
        f->addRow(tr("Genre"), genre);
        auto *coul = boutonCouleur(k.couleur);
        connect(coul, &QPushButton::clicked, this, [this, d, id, c = k.couleur] {
            const QColor n = QColorDialog::getColor(c, this, tr("Couleur de la lumière"));
            if (n.isValid())
                surCalque(d, tr("Couleur de la lumière"), id, [&](Calque &x) { x.couleur = n; });
        });
        f->addRow(tr("Couleur"), rangCouleur(coul));
        f->addRow(nomPropriete("intensite"), ligneValeur(id, "intensite", {}, 1, 0, 10000, 5, QStringLiteral(" %")));
        if (k.lumiere != GenreLumiere::Ambiante)
            f->addRow(nomPropriete("cible"), ligneValeur(id, "cible", {}, 3, -1000000, 1000000, 1, {}));
        if (k.lumiere == GenreLumiere::Projecteur) {
            f->addRow(nomPropriete("cone"), ligneValeur(id, "cone", {}, 1, 1, 179, 1, QStringLiteral("°")));
            f->addRow(nomPropriete("cone_doux"), ligneValeur(id, "cone_doux", {}, 1, 0, 100, 1, QStringLiteral(" %")));
        }
        if (k.lumiere == GenreLumiere::Ponctuelle || k.lumiere == GenreLumiere::Projecteur) {
            auto *po = ligneValeur(id, "portee", {}, 1, 0, 1000000, 10, QStringLiteral(" px"));
            po->setToolTip(tr("Distance où la lumière s'éteint (0 : elle éclaire à toute distance)"));
            f->addRow(nomPropriete("portee"), po);
        }
        if (k.lumiere != GenreLumiere::Ambiante) {
            auto *om = new QCheckBox(tr("Fait des ombres"));
            om->setChecked(k.ombres);
            om->setToolTip(tr("Les calques 3D réglés sur « Projette une ombre » font de l'ombre aux autres"));
            connect(om, &QCheckBox::toggled, this, [d, id](bool v) { surCalque(d, tr("Ombres"), id, [&](Calque &x) { x.ombres = v; }); });
            f->addRow(om);
            if (k.ombres) {
                f->addRow(nomPropriete("ombre_obscurite"), ligneValeur(id, "ombre_obscurite", {}, 1, 0, 100, 1, QStringLiteral(" %")));
                f->addRow(nomPropriete("ombre_douceur"), ligneValeur(id, "ombre_douceur", {}, 1, 0, 500, 1, QStringLiteral(" px")));
            }
        }
    }
    if (k.trois_d && k.genre != Genre::Camera && k.genre != Genre::Lumiere &&
        std::any_of(d->comp()->calques.begin(), d->comp()->calques.end(), [](const Calque &x) { return x.genre == Genre::Lumiere; })) {
        carte("matiere", tr("Matière"), "matiere_prop", tr("Brillance, reflets, ombres"));
        groupe(tr("Matériau (lumières 3D)"), &f);
        auto *rl = new QCheckBox(tr("Reçoit la lumière"));
        rl->setChecked(k.recoit_lumiere);
        connect(rl, &QCheckBox::toggled, this, [d, id](bool v) { surCalque(d, tr("Reçoit la lumière"), id, [&](Calque &x) { x.recoit_lumiere = v; }); });
        f->addRow(rl);
        auto *po = new QCheckBox(tr("Projette une ombre"));
        po->setChecked(k.projette_ombres);
        connect(po, &QCheckBox::toggled, this, [d, id](bool v) { surCalque(d, tr("Projette une ombre"), id, [&](Calque &x) { x.projette_ombres = v; }); });
        f->addRow(po);
        auto *ro = new QCheckBox(tr("Reçoit les ombres"));
        ro->setChecked(k.recoit_ombres);
        connect(ro, &QCheckBox::toggled, this, [d, id](bool v) { surCalque(d, tr("Reçoit les ombres"), id, [&](Calque &x) { x.recoit_ombres = v; }); });
        f->addRow(ro);
        f->addRow(nomPropriete("brillance"), ligneValeur(id, "brillance", {}, 1, 0, 400, 5, QStringLiteral(" %")));
    }
    if (k.genre == Genre::Camera) {
        carte("contenu", tr("Caméra"), "film", tr("Zoom, profondeur de champ"));
        groupe(tr("Caméra"), &f);
        f->addRow(nomPropriete("zoom"), ligneValeur(id, "zoom", {}, 1, 1, 1000000, 1, QStringLiteral(" px")));
        auto *vi = new QCheckBox(tr("Viser un point"));
        vi->setObjectName(QStringLiteral("camera_vise"));
        vi->setChecked(k.vise);
        vi->setToolTip(tr("La caméra reste tournée vers ce point quand elle se déplace"));
        connect(vi, &QCheckBox::toggled, this, [d, id](bool v) {
            const Composition *c = d->comp();
            const Calque *x = c ? c->calque(id) : nullptr;
            if (!x)
                return;
            // le point au milieu de l'image : elle ne change pas
            const QVector3D q = matriceMonde(*c, *x, d->temps()).map(QVector3D(0, 0, float(x->zoom.a1(d->temps()))));
            surCalque(d, tr("Viser un point"), id, [&](Calque &y) {
                y.vise = v;
                if (v) {
                    y.cible = Propriete{QStringLiteral("cible"), {std::round(q.x() * 10) / 10, std::round(q.y() * 10) / 10, std::round(q.z() * 10) / 10}};
                    for (Propriete *r : {&y.rotation_x, &y.rotation_y})
                        if (!r->animee())
                            r->valeur = {0};
                }
            });
        });
        f->addRow(vi);
        if (k.vise)
            f->addRow(nomPropriete("cible"), ligneValeur(id, "cible", {}, 3, -1000000, 1000000, 1, {}));
        auto *pc = new QCheckBox(tr("Profondeur de champ"));
        pc->setChecked(k.profondeur_champ);
        pc->setToolTip(tr("Les calques 3D loin de la distance nette deviennent flous"));
        connect(pc, &QCheckBox::toggled, this, [d, id](bool v) {
            surCalque(d, tr("Profondeur de champ"), id, [&](Calque &k) { k.profondeur_champ = v; });
        });
        f->addRow(pc);
        if (k.profondeur_champ) {
            f->addRow(nomPropriete("mise_au_point"), ligneValeur(id, "mise_au_point", {}, 1, 1, 1000000, 1, QStringLiteral(" px")));
            f->addRow(nomPropriete("ouverture"), ligneValeur(id, "ouverture", {}, 1, 0, 1000, 0.5, QStringLiteral(" px")));
        }
    }
    // ---- détourage par l'IA (vidéo)
    if (k.genre == Genre::Video) {
        carte("detourage", tr("Détourage (IA)"), "masque_prop", tr("Garder ou effacer un élément"));
        groupe(tr("Détourage (IA)"), &f);
        if (k.masque_ia.isEmpty()) {
            auto *b = new QPushButton(tr("Détourer un élément…"));
            b->setToolTip(tr("Tracez un cadre autour d'une personne ou d'un objet : l'IA le suit dans toute la vidéo et le reste devient transparent"));
            connect(b, &QPushButton::clicked, this, [this, id] { emit detourageDemande(id); });
            f->addRow(b);
        } else {
            auto *inv = new QCheckBox(tr("Enlever l'élément (garder le reste)"));
            inv->setChecked(k.masque_ia_inverse);
            connect(inv, &QCheckBox::toggled, this, [d, id](bool v) { surCalque(d, tr("Inverser le détourage"), id, [&](Calque &x) { x.masque_ia_inverse = v; }); });
            f->addRow(inv);
            f->addRow(nomPropriete("masque_ia_marge"), ligneValeur(id, "masque_ia_marge", {}, 1, -100, 100, 0.5, QStringLiteral(" px")));
            f->addRow(nomPropriete("masque_ia_doux"), ligneValeur(id, "masque_ia_doux", {}, 1, 0, 100, 0.5, QStringLiteral(" px")));
            auto *ligne = new QWidget;
            auto *h = new QHBoxLayout(ligne);
            h->setContentsMargins(0, 0, 0, 0);
            auto *refaire = new QPushButton(tr("Refaire…"));
            connect(refaire, &QPushButton::clicked, this, [this, id] { emit detourageDemande(id); });
            auto *retirer = new QPushButton(tr("Retirer"));
            connect(retirer, &QPushButton::clicked, this, [d, id] { surCalque(d, tr("Retirer le détourage"), id, [&](Calque &x) { x.masque_ia.clear(); }); });
            h->addWidget(refaire);
            h->addWidget(retirer);
            f->addRow(ligne);
        }
        if (k.retouche_ia.isEmpty()) {
            auto *b = new QPushButton(tr("Enlever un élément…"));
            b->setToolTip(tr("Tracez un cadre autour d'un élément : l'IA l'efface dans toute la vidéo et refait le décor derrière lui"));
            connect(b, &QPushButton::clicked, this, [this, id] { emit effacementDemande(id); });
            f->addRow(b);
        } else {
            auto *ligne = new QWidget;
            auto *h = new QHBoxLayout(ligne);
            h->setContentsMargins(0, 0, 0, 0);
            h->addWidget(new QLabel(tr("Élément enlevé")), 1);
            auto *refaire = new QPushButton(tr("Refaire…"));
            connect(refaire, &QPushButton::clicked, this, [this, id] { emit effacementDemande(id); });
            auto *retirer = new QPushButton(tr("Retirer"));
            connect(retirer, &QPushButton::clicked, this, [d, id] { surCalque(d, tr("Remettre l'élément"), id, [&](Calque &x) { x.retouche_ia.clear(); }); });
            h->addWidget(refaire);
            h->addWidget(retirer);
            f->addRow(ligne);
        }
    }

    // ---- son
    if (k.genre == Genre::Video || k.genre == Genre::Son || k.genre == Genre::Composition) {
        carte("son", tr("Son"), "son", tr("Volume"));
        groupe(tr("Son"), &f);
        auto *actif = new QCheckBox(tr("Son actif"));
        actif->setChecked(k.son);
        connect(actif, &QCheckBox::toggled, this, [d, id](bool v) {
            surCalque(d, v ? tr("Rendre le son") : tr("Couper le son"), id, [&](Calque &k) { k.son = v; });
        });
        f->addRow(actif);
        f->addRow(nomPropriete("volume"), ligneValeur(id, "volume", {}, 1, -60, 24, 0.5, QStringLiteral(" dB")));
    }

    // ---- temps : vitesse, lecture inversée, remappage, image figée
    if (k.genre == Genre::Video || k.genre == Genre::Son || k.genre == Genre::Composition) {
        carte("temps", tr("Temps"), "chrono", tr("Vitesse, remappage"));
        groupe(tr("Temps"), &f);
        auto *vitesse = new QDoubleSpinBox;
        vitesse->setRange(1, 10000);
        vitesse->setDecimals(1);
        vitesse->setSuffix(QStringLiteral(" %"));
        vitesse->setValue(k.vitesse);
        vitesse->setKeyboardTracking(false);
        vitesse->setEnabled(!k.remappage);
        vitesse->setToolTip(tr("100 % : vitesse normale ; 50 % : ralenti de moitié ; 200 % : deux fois plus vite. La "
                               "durée du calque s'adapte (son compris, plus aigu ou plus grave)."));
        connect(vitesse, &QDoubleSpinBox::valueChanged, this, [d, id](double v) {
            surCalque(d, tr("Changer la vitesse"), id, [&](Calque &k) {
                // le début de la partie visible garde la même image ; la durée s'adapte à la nouvelle vitesse
                const double source = (k.entree - k.debut) * k.vitesse / 100.0;
                const double duree = (k.sortie - k.entree) * k.vitesse / v;
                k.vitesse = v;
                k.debut = k.entree - source * 100.0 / v;
                k.sortie = k.entree + duree;
            });
        });
        f->addRow(tr("Vitesse"), vitesse);
        auto *inverse = new QCheckBox(tr("Lecture inversée"));
        inverse->setChecked(k.inverse);
        inverse->setEnabled(!k.remappage);
        connect(inverse, &QCheckBox::toggled, this, [d, id](bool v) {
            surCalque(d, tr("Lecture inversée"), id, [&](Calque &k) { k.inverse = v; });
        });
        f->addRow(inverse);
        auto *remap = new QCheckBox(tr("Remappage du temps"));
        remap->setChecked(k.remappage);
        remap->setToolTip(tr("Le moment de la source montré à chaque instant devient une valeur animable (images clés) : "
                             "ralentis progressifs, retours en arrière, arrêts sur image."));
        connect(remap, &QCheckBox::toggled, this, [d, id](bool v) {
            surCalque(d, v ? tr("Remappage du temps") : tr("Enlever le remappage du temps"), id, [&](Calque &k) {
                if (v) {                        // départ : le même mouvement qu'avant, en deux images clés
                    const double a = k.tempsSource(k.entree), b = k.tempsSource(k.sortie);
                    k.temps = Propriete{QStringLiteral("temps"), {a}};
                    k.temps.ajouterCle(k.entree, {a});
                    k.temps.ajouterCle(k.sortie, {b});
                }
                k.remappage = v;
            });
        });
        f->addRow(remap);
        if (k.remappage)
            f->addRow(nomPropriete("temps"), ligneValeur(id, "temps", {}, 1, -100000, 100000, 0.04, QStringLiteral(" s")));
        auto *figer = new QPushButton(tr("Figer l'image ici"));
        figer->setToolTip(tr("Le calque montre l'image de la tête de lecture pendant toute sa durée (remappage du "
                             "temps sans animation)."));
        connect(figer, &QPushButton::clicked, this, [d, id] {
            const double t = d->temps();
            surCalque(d, tr("Figer l'image"), id, [&](Calque &k) {
                const double s = k.tempsSource(t);
                k.temps = Propriete{QStringLiteral("temps"), {s}};
                k.remappage = true;
            });
        });
        f->addRow(figer);
    }

    // ---- animations du texte
    for (int i = 0; i < k.animations_texte.size(); ++i) {
        const AnimTexte &a = k.animations_texte[i];
        carte("animations", tr("Animations"), "anim_prop", {});
        LigneProp *lp = ligne(a.nom, &f);
        const QString pre = QStringLiteral("anim%1/").arg(i);
        auto *actif = new OeilProp;
        actif->setAccessibleName(tr("Active"));
        actif->setChecked(a.actif);
        connect(actif, &QCheckBox::toggled, this, [d, id, i](bool v) {
            surCalque(d, tr("Activer l'animation du texte"), id, [&](Calque &k) { if (i < k.animations_texte.size()) k.animations_texte[i].actif = v; });
        });
        auto *suppr = new QToolButton;
        suppr->setText(QStringLiteral("✕"));
        suppr->setAutoRaise(true);
        suppr->setToolTip(tr("Supprimer l'animation du texte"));
        connect(suppr, &QToolButton::clicked, this, [d, id, i] {
            surCalque(d, tr("Supprimer l'animation du texte"), id, [&](Calque &k) { if (i < k.animations_texte.size()) k.animations_texte.removeAt(i); });
        });
        lp->ajouterBouton(actif);
        lp->ajouterBouton(suppr);
        auto choix = [&](const QString &nom, const QStringList &noms, int actuel, const QString &titre,
                         std::function<void(AnimTexte &, int)> poser) {
            auto *c = new QComboBox;
            c->addItems(noms);
            c->setCurrentIndex(actuel);
            connect(c, &QComboBox::currentIndexChanged, this, [d, id, i, titre, poser](int v) {
                surCalque(d, titre, id, [&](Calque &k) { if (i < k.animations_texte.size()) poser(k.animations_texte[i], v); });
            });
            f->addRow(nom, c);
        };
        choix(tr("Par"), {tr("Lettre"), tr("Mot"), tr("Ligne")}, int(a.unite), tr("Unité de l'animation du texte"),
              [](AnimTexte &x, int v) { x.unite = UniteTexte(v); });
        choix(tr("Forme"), {tr("Nette"), tr("Rampe montante"), tr("Rampe descendante"), tr("Triangle"), tr("Arrondie"), tr("Vague (répétée)")},
              int(a.forme), tr("Forme de la sélection"), [](AnimTexte &x, int v) { x.forme = FormeSelection(v); });
        choix(tr("Ordre"), {tr("Du début à la fin"), tr("De la fin au début"), tr("Du milieu vers les bords"), tr("Au hasard")},
              int(a.ordre), tr("Ordre de l'animation du texte"), [](AnimTexte &x, int v) { x.ordre = OrdreTexte(v); });
        if (a.ordre == OrdreTexte::Aleatoire) {
            auto *graine = new QSpinBox;
            graine->setRange(1, 99999);
            graine->setValue(a.graine);
            graine->setToolTip(tr("Change le tirage au hasard"));
            connect(graine, &QSpinBox::valueChanged, this, [d, id, i](int v) {
                surCalque(d, tr("Tirage au hasard"), id, [&](Calque &k) { if (i < k.animations_texte.size()) k.animations_texte[i].graine = v; }, QStringLiteral("graine"));
            });
            f->addRow(tr("Tirage"), graine);
        }
        auto *doux = new QCheckBox(tr("Mouvement doux"));
        doux->setChecked(a.doux);
        auto *entier = new QCheckBox(tr("Unités entières"));
        entier->setChecked(a.entier);
        entier->setToolTip(tr("Chaque lettre (ou mot) est prise entièrement ou pas du tout : effet machine à écrire."));
        connect(doux, &QCheckBox::toggled, this, [d, id, i](bool v) {
            surCalque(d, tr("Mouvement doux"), id, [&](Calque &k) { if (i < k.animations_texte.size()) k.animations_texte[i].doux = v; });
        });
        connect(entier, &QCheckBox::toggled, this, [d, id, i](bool v) {
            surCalque(d, tr("Unités entières"), id, [&](Calque &k) { if (i < k.animations_texte.size()) k.animations_texte[i].entier = v; });
        });
        auto *cases = new QWidget;
        auto *hc = new QHBoxLayout(cases);
        hc->setContentsMargins(0, 0, 0, 0);
        hc->addWidget(doux);
        hc->addWidget(entier);
        hc->addStretch();
        f->addRow(cases);
        {
            auto *ex = new QLineEdit(a.expression);
            ex->setPlaceholderText(tr("aucune (la forme choisie)"));
            ex->setToolTip(tr("Expression : la part (en %) de chaque lettre, mot ou ligne. textIndex : son numéro (1, 2…), "
                              "textTotal : leur nombre, selectorValue : la valeur de la forme, time : le temps.") +
                           QLatin1Char('\n') + tr("Exemple, une vague qui court : %1").arg(QStringLiteral("50 + 50 * Math.sin(time * 4 - textIndex * 0.6)")));
            ex->setClearButtonEnabled(true);
            connect(ex, &QLineEdit::editingFinished, this, [d, id, i, ex] {
                const QString v = ex->text().trimmed();
                const Calque *kc = d->calqueChoisi();
                if (!kc || kc->id != id || i >= kc->animations_texte.size() || kc->animations_texte[i].expression == v)
                    return;
                QString err;
                if (!v.isEmpty())
                    evaluerSelecteurTexte(v, 1, 3, d->temps(), 100, &err);
                ex->setStyleSheet(err.isEmpty() ? QString() : QStringLiteral("color:#e05555"));
                ex->setToolTip(err.isEmpty() ? ex->toolTip() : tr("Erreur : %1").arg(err));
                surCalque(d, tr("Expression de la sélection"), id, [&](Calque &k) {
                    if (i < k.animations_texte.size())
                        k.animations_texte[i].expression = v;
                });
            });
            f->addRow(tr("Expression"), ex);
        }
        f->addRow(nomParamTexte("debut"), ligneValeur(id, pre + "debut", {}, 1, -1000, 1000, 1, QStringLiteral(" %")));
        f->addRow(nomParamTexte("fin"), ligneValeur(id, pre + "fin", {}, 1, -1000, 1000, 1, QStringLiteral(" %")));
        f->addRow(nomParamTexte("decalage"), ligneValeur(id, pre + "decalage", {}, 1, -1000, 1000, 1, QStringLiteral(" %")));
        for (const char *p : {"douceur_plein", "douceur_normal"}) {
            QWidget *l = ligneValeur(id, pre + QLatin1String(p), {}, 1, -100, 100, 1, QStringLiteral(" %"));
            l->setToolTip(tr("L'élan de chaque lettre, mot ou ligne : 100 = très doux, 0 = régulier, -100 = vif. « Effet plein » : le côté "
                             "où le texte est caché ou déplacé ; « texte normal » : le côté où il est à sa place. Remplacent « Mouvement doux »."));
            f->addRow(nomParamTexte(QLatin1String(p)), l);
        }
        f->addRow(nomParamTexte("position"), ligneValeur(id, pre + "position", {}, 2, -100000, 100000, 1, {}));
        f->addRow(nomParamTexte("echelle"), ligneValeur(id, pre + "echelle", {}, 2, -100000, 100000, 1, QStringLiteral(" %")));
        f->addRow(nomParamTexte("rotation"), ligneValeur(id, pre + "rotation", {}, 1, -100000, 100000, 1, QStringLiteral("°")));
        f->addRow(nomParamTexte("opacite"), ligneValeur(id, pre + "opacite", {}, 1, 0, 100, 1, QStringLiteral(" %")));
        f->addRow(nomParamTexte("opacite_remplir"), ligneValeur(id, pre + "opacite_remplir", {}, 1, 0, 100, 1, QStringLiteral(" %")));
        f->addRow(nomParamTexte("opacite_contour"), ligneValeur(id, pre + "opacite_contour", {}, 1, 0, 100, 1, QStringLiteral(" %")));
        f->addRow(nomParamTexte("flou"), ligneValeur(id, pre + "flou", {}, 1, 0, 1000, 1, QStringLiteral(" px")));
        f->addRow(nomParamTexte("graisse"), ligneValeur(id, pre + "graisse", {}, 1, -900, 900, 10, {}));
        {
            const auto v = a.couleur.valeur;
            const QColor c(int(v.value(0)), int(v.value(1)), int(v.value(2)));
            auto *b = boutonCouleur(c);
            const QString pid = pre + "couleur";
            connect(b, &QPushButton::clicked, this, [this, d, id, pid, c] {
                const QColor n = QColorDialog::getColor(c, this, tr("Couleur"));
                if (n.isValid())
                    d->poserPropriete(id, pid, {double(n.red()), double(n.green()), double(n.blue())});
            });
            f->addRow(nomParamTexte("couleur"), rangCouleur(b));
        }
        f->addRow(nomParamTexte("force_couleur"), ligneValeur(id, pre + "force_couleur", {}, 1, 0, 100, 1, QStringLiteral(" %")));
    }

    // ---- marionnette
    if (!k.epingles.isEmpty()) {
        carte("marionnette", tr("Marionnette"), "marionnette_prop", tr("%1 épingles").arg(k.epingles.size()));
        groupe(tr("Marionnette"), &f);
        auto *aide = new QLabel(tr("Animation > Marionnette (Ctrl+Maj+P) : cliquez pour planter, tirez pour plier ; "
                                   "Maj + clic : nouvelle épingle attachée à la précédente (squelette). Chronomètre d'une "
                                   "épingle (ligne de temps) : son mouvement s'anime."));
        aide->setWordWrap(true);
        aide->setObjectName("discret");
        f->addRow(aide);
        for (int i = 0; i < k.epingles.size(); ++i) {
            const QString pid = k.epingles[i].position.id;
            auto *ligne = new QWidget;
            auto *h = new QHBoxLayout(ligne);
            h->setContentsMargins(0, 0, 0, 0);
            h->addWidget(ligneValeur(id, pid, {}, 2, -100000, 100000, 1, {}), 1);
            auto *suppr = new QToolButton;
            suppr->setText(QStringLiteral("✕"));
            suppr->setToolTip(tr("Enlever l'épingle"));
            connect(suppr, &QToolButton::clicked, this, [d, id, pid] {
                surCalque(d, tr("Enlever l'épingle"), id, [&](Calque &x) {
                    x.epingles.erase(std::remove_if(x.epingles.begin(), x.epingles.end(),
                                                    [&](const Epingle &e) { return e.position.id == pid; }),
                                     x.epingles.end());
                });
            });
            h->addWidget(suppr);
            f->addRow(nomPropriete(pid), ligne);
            if (k.epingles.size() > 1) {             // squelette : épingle attachée à une autre (un os)
                auto *pa = new QComboBox;
                pa->addItem(tr("(libre)"), QString());
                for (const Epingle &x : k.epingles)
                    if (x.position.id != pid)
                        pa->addItem(nomPropriete(x.position.id), x.position.id);
                pa->setCurrentIndex(std::max(0, pa->findData(k.epingles[i].parent)));
                pa->setToolTip(tr("Squelette : un os relie les deux épingles ; tirer le bout d'une chaîne fait suivre les "
                                  "articulations en gardant la longueur des os"));
                connect(pa, &QComboBox::currentIndexChanged, this, [d, id, pid, pa] {
                    const QString v = pa->currentData().toString();
                    surCalque(d, tr("Attacher l'épingle"), id, [&](Calque &x) {
                        for (Epingle &e : x.epingles)
                            if (e.position.id == pid)
                                e.parent = v;
                        // pas de boucle : si v remonte à pid, on n'attache pas
                        for (int s = 0, j = 0; s < x.epingles.size(); ++s) {
                            QString cur = v;
                            for (j = 0; j < x.epingles.size() && !cur.isEmpty(); ++j) {
                                if (cur == pid) {
                                    for (Epingle &e : x.epingles)
                                        if (e.position.id == pid)
                                            e.parent.clear();
                                    return;
                                }
                                QString suiv;
                                for (const Epingle &e : x.epingles)
                                    if (e.position.id == cur)
                                        suiv = e.parent;
                                cur = suiv;
                            }
                            break;
                        }
                    });
                });
                f->addRow(tr("Attachée à"), pa);
            }
        }
        auto *tout = new QPushButton(tr("Enlever toutes les épingles"));
        connect(tout, &QPushButton::clicked, this, [d, id] {
            surCalque(d, tr("Enlever toutes les épingles"), id, [&](Calque &x) { x.epingles.clear(); });
        });
        f->addRow(tout);
    }

    // ---- masques
    if (!k.masques.isEmpty()) {
        carte("masques", tr("Masques"), "masque_prop", {});
        for (int i = 0; i < k.masques.size(); ++i) {
            LigneProp *lp = ligne(k.masques[i].nom, &f);
            const QString pre = QStringLiteral("masque%1/").arg(i);
            auto *inv = new QCheckBox(tr("Inverser"));
            inv->setChecked(k.masques[i].inverse);
            connect(inv, &QCheckBox::toggled, this, [d, id, i](bool v) {
                surCalque(d, tr("Inverser le masque"), id, [&](Calque &k) { if (i < k.masques.size()) k.masques[i].inverse = v; });
            });
            auto *mode = new QComboBox;
            mode->addItems({tr("Ajouter"), tr("Soustraire"), tr("Intersection")});
            mode->setCurrentIndex(int(k.masques[i].mode));
            connect(mode, &QComboBox::currentIndexChanged, this, [d, id, i](int v) {
                surCalque(d, tr("Mode du masque"), id, [&](Calque &k) { if (i < k.masques.size()) k.masques[i].mode = Masque::Mode(v); });
            });
            auto *suppr = new QToolButton;
            suppr->setText(QStringLiteral("✕"));
            suppr->setToolTip(tr("Supprimer le masque"));
            connect(suppr, &QToolButton::clicked, this, [d, id, i] {
                surCalque(d, tr("Supprimer le masque"), id, [&](Calque &k) { if (i < k.masques.size()) k.masques.removeAt(i); });
            });
            auto *ligne = new QWidget;
            auto *h = new QHBoxLayout(ligne);
            h->setContentsMargins(0, 0, 0, 0);
            h->addWidget(inv);
            h->addWidget(mode, 1);
            suppr->setAutoRaise(true);
            lp->ajouterBouton(suppr);
            f->addRow(ligne);
            f->addRow(tr("Adoucir"), ligneValeur(id, pre + "contour", {}, 1, 0, 1000, 1, QStringLiteral(" px")));
            f->addRow(tr("Opacité"), ligneValeur(id, pre + "opacite", {}, 1, 0, 100, 1, QStringLiteral(" %")));
            f->addRow(tr("Agrandir"), ligneValeur(id, pre + "expansion", {}, 1, -1000, 1000, 1, QStringLiteral(" px")));
        }
    }

    // ---- effets
    const bool effetsPossibles = k.genre != Genre::Camera && k.genre != Genre::Lumiere && k.genre != Genre::Son;
    if (effetsPossibles || !k.effets.isEmpty())
        carte("effets", tr("Effets"), "effets_prop", {});
    for (int i = 0; i < k.effets.size(); ++i) {
        const Effet &e = k.effets[i];
        const DescriptionEffet *de = descriptionEffet(e.type);
        LigneProp *lp = ligne(de ? trm(de->nom) : e.type, &f);
        auto *actif = new OeilProp;
        actif->setAccessibleName(tr("Actif"));
        actif->setChecked(e.actif);
        connect(actif, &QCheckBox::toggled, this, [d, id, i](bool v) {
            surCalque(d, tr("Activer l'effet"), id, [&](Calque &k) { if (i < k.effets.size()) k.effets[i].actif = v; });
        });
        auto *suppr = new QToolButton;
        suppr->setText(QStringLiteral("✕"));
        suppr->setAutoRaise(true);
        suppr->setToolTip(tr("Supprimer l'effet"));
        connect(suppr, &QToolButton::clicked, this, [d, id, i] {
            surCalque(d, tr("Supprimer l'effet"), id, [&](Calque &k) { if (i < k.effets.size()) k.effets.removeAt(i); });
        });
        if (k.effets.size() > 1)
            lp->permettreOrdre([this, d, id, i](int ou) {
                m_lignes["effets"] = ou;             // l'effet déplacé reste ouvert
                surCalque(d, tr("Ordre des effets"), id, [&](Calque &k) {
                    if (i < k.effets.size() && ou >= 0 && ou < k.effets.size())
                        k.effets.move(i, ou);
                });
            });
        lp->ajouterBouton(actif);
        lp->ajouterBouton(suppr);
        if (e.type == QLatin1String("lut")) {          // fichier .cube
            const Lut L = lireLut(e.fichier);
            auto *b = new QPushButton(e.fichier.isEmpty() ? tr("Choisir un fichier .cube…") : QFileInfo(e.fichier).fileName());
            b->setToolTip(e.fichier.isEmpty() ? QString() : QDir::toNativeSeparators(e.fichier));
            connect(b, &QPushButton::clicked, this, [this, d, id, i, ancien = e.fichier] {
                const QString f = QFileDialog::getOpenFileName(this, tr("LUT (fichier .cube)"), QFileInfo(ancien).absolutePath(),
                                                               tr("LUT (*.cube)"));
                if (f.isEmpty())
                    return;
                const Lut x = lireLut(f);
                if (!x.valide()) {
                    QMessageBox::warning(this, tr("LUT (fichier .cube)"), tr("Fichier illisible : %1").arg(x.erreur));
                    return;
                }
                surCalque(d, tr("Fichier LUT"), id, [&](Calque &k) { if (i < k.effets.size()) k.effets[i].fichier = f; });
            });
            f->addRow(tr("Fichier"), b);
            if (!e.fichier.isEmpty() && !L.valide())
                f->addRow(new QLabel(tr("Fichier introuvable ou illisible.")));
        }
        if (de)
            for (const DescriptionParam &p : de->params) {
                const QString pid = QStringLiteral("effet%1/%2").arg(i).arg(p.id);
                if (p.couleur) {
                    f->addRow(trm(p.nom), ligneValeur(id, pid, {}, 0, 0, 255, 1, {}));   // une couleur, animable
                } else if (!p.choix.isEmpty()) {
                    auto *c = new QComboBox;
                    for (const char *x : p.choix)
                        c->addItem(trm(x));
                    const Propriete *pr = e.param(p.id);
                    c->setCurrentIndex(std::clamp(int((pr ? pr->a1(d->temps()) : p.defaut.value(0)) + 0.5), 0, int(p.choix.size()) - 1));
                    connect(c, &QComboBox::currentIndexChanged, this, [d, id, pid](int v) { d->poserPropriete(id, pid, {double(v)}); });
                    f->addRow(trm(p.nom), c);
                } else {
                    f->addRow(trm(p.nom), ligneValeur(id, pid, {}, std::max(1, int(p.defaut.size())), p.min, p.max,
                                                      p.max - p.min > 50 && !enSecondes(p.nom) ? 1 : 0.1, {}));
                }
            }
    }

    // ---- composition imbriquée : ses valeurs publiées
    if (k.genre == Genre::Composition)
        if (const Composition *ci = d->projet.composition(k.fichier); ci && !ci->publiees.isEmpty()) {
            carte("contenu", tr("Réglages de la composition"), "reglages", tr("Valeurs publiées"));
            groupe(tr("Réglages de la composition"), &f);
            for (const Publiee &pu : ci->publiees) {
                const QString nom = pu.nom;
                const QJsonValue v = k.reglages.contains(nom) ? k.reglages[nom] : valeurPubliee(*ci, pu);
                auto poser = [d, id, nom](const QJsonValue &nv) {
                    surCalque(d, tr("Réglage de la composition"), id, [&](Calque &kk) { kk.reglages[nom] = nv; });
                };
                if (pu.chemin == QLatin1String("texte") || pu.chemin.startsWith(QLatin1String("champ:"))) {
                    auto *e = new QLineEdit(v.toString());
                    const QString avant = v.toString();
                    connect(e, &QLineEdit::editingFinished, this, [e, poser, avant] {
                        if (e->text() != avant)
                            poser(e->text());
                    });
                    f->addRow(nom, e);
                } else if (pu.chemin == QLatin1String("police")) {
                    auto *e = new QFontComboBox;
                    e->setCurrentFont(QFont(v.toString()));
                    e->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
                    connect(e, &QComboBox::activated, this, [e, poser] { poser(e->currentFont().family()); });
                    f->addRow(nom, e);
                } else if (pu.chemin == QLatin1String("image")) {
                    auto *w = new QWidget;
                    auto *h = new QHBoxLayout(w);
                    h->setContentsMargins(0, 0, 0, 0);
                    auto *choisir = new QPushButton(tr("Choisir une image…"));
                    auto *enlever = new QPushButton(tr("Enlever"));
                    const QString actuel = v.toString();
                    choisir->setToolTip(actuel.startsWith(QLatin1String("data:")) ? QString() : QDir::toNativeSeparators(actuel));
                    enlever->setEnabled(!actuel.isEmpty());
                    h->addWidget(choisir, 1);
                    h->addWidget(enlever);
                    connect(choisir, &QPushButton::clicked, this, [this, poser, actuel] {
                        const QString f = QFileDialog::getOpenFileName(
                            this, tr("Choisir une image"), QFileInfo::exists(actuel) ? actuel : QString(),
                            tr("Images (*.png *.jpg *.jpeg *.webp *.svg *.bmp *.gif *.tif *.tiff)"));
                        if (!f.isEmpty())
                            poser(f);
                    });
                    connect(enlever, &QPushButton::clicked, this, [poser] { poser(QString()); });
                    f->addRow(nom, w);
                } else if (motion::publieeCouleur(pu.chemin)) {
                    const QColor c0(v.toString());
                    auto *b = boutonCouleur(c0);
                    connect(b, &QPushButton::clicked, this, [this, c0, poser] {
                        const QColor c = QColorDialog::getColor(c0, this, tr("Couleur"));
                        if (c.isValid())
                            poser(c.name());
                    });
                    f->addRow(nom, rangCouleur(b));
                } else {
                    const QJsonArray a = v.toArray();
                    auto *w = new QWidget;
                    auto *h = new QGridLayout(w);
                    h->setContentsMargins(0, 0, 0, 0);
                    h->setSpacing(2);
                    const QStringList noms = nomsChamps(pu.chemin, int(a.size()));
                    QVector<QDoubleSpinBox *> champs;
                    for (int j = 0; j < a.size(); ++j) {
                        auto *s = new QDoubleSpinBox;
                        s->setRange(-1e7, 1e7);
                        s->setDecimals(2);
                        largeurNombre(s, QStringLiteral("-00000.00"));
                        s->setValue(a[j].toDouble());
                        s->setKeyboardTracking(false);
                        champs.append(s);
                        if (j < noms.size())
                            h->addWidget(nomChamp(noms[j]), 0, j);
                        h->addWidget(s, 1, j);
                    }
                    for (QDoubleSpinBox *s : champs)
                        connect(s, &QDoubleSpinBox::valueChanged, this, [champs, poser] {
                            QJsonArray nv;
                            for (QDoubleSpinBox *x : champs)
                                nv.append(x->value());
                            poser(nv);
                        });
                    f->addRow(nom, w);
                }
            }
            auto *orig = new QPushButton(tr("Valeurs d'origine"));
            orig->setEnabled(!k.reglages.isEmpty());
            orig->setToolTip(tr("Reprend les valeurs choisies dans la composition elle-même"));
            connect(orig, &QPushButton::clicked, this, [d, id] {
                surCalque(d, tr("Valeurs d'origine"), id, [&](Calque &kk) { kk.reglages = {}; });
            });
            f->addRow(orig);
        }

    // ---- duplicateur
    if (k.genre != Genre::Son && k.genre != Genre::Nul && k.genre != Genre::Ajustement && k.genre != Genre::Camera && k.genre != Genre::Lumiere) {
        if (k.copies.actif)          // sa propre carte seulement quand le calque s'en sert
            carte("copies", tr("Copies (duplicateur)"), "copies_prop", tr("En ligne, en grille, en cercle"));
        else
            carte("calque", tr("Calque"), "calque", {});
        groupe(tr("Copies (duplicateur)"), &f);
        auto *actif = new QCheckBox(tr("Dupliquer le calque"));
        actif->setChecked(k.copies.actif);
        actif->setToolTip(tr("Dessine le calque plusieurs fois : en ligne, en grille ou en cercle, avec un décalage et un "
                             "retard d'une copie à la suivante"));
        connect(actif, &QCheckBox::toggled, this, [d, id](bool v) {
            surCalque(d, v ? tr("Dupliquer le calque") : tr("Enlever les copies"), id, [&](Calque &k) { k.copies.actif = v; });
        });
        f->addRow(actif);
        if (k.copies.actif) {
            const Duplicateur &du = k.copies;
            auto *dispo = new QComboBox;
            dispo->addItems({tr("En ligne"), tr("En grille"), tr("En cercle")});
            dispo->setCurrentIndex(int(du.disposition));
            connect(dispo, &QComboBox::currentIndexChanged, this, [d, id](int v) {
                surCalque(d, tr("Disposition des copies"), id, [&](Calque &k) { k.copies.disposition = DispositionCopies(v); });
            });
            f->addRow(tr("Disposition"), dispo);
            auto entier = [this, d, id, &f](const QString &nom, int min, int max, int valeur, int Duplicateur::*champ) {
                auto *s = new QSpinBox;
                s->setRange(min, max);
                s->setValue(valeur);
                s->setKeyboardTracking(false);
                connect(s, &QSpinBox::valueChanged, this, [d, id, champ, nom](int v) {
                    surCalque(d, tr("Nombre de copies"), id, [&](Calque &k) { k.copies.*champ = v; },
                              QStringLiteral("copies-") + nom);
                });
                f->addRow(nom, s);
            };
            if (du.disposition == DispositionCopies::Grille) {
                entier(tr("Colonnes"), 1, 100, du.colonnes, &Duplicateur::colonnes);
                entier(tr("Lignes"), 1, 100, du.lignes, &Duplicateur::lignes);
            } else {
                entier(tr("Copies"), 1, 1000, du.nombre, &Duplicateur::nombre);
            }
            if (du.disposition == DispositionCopies::Cercle) {
                auto *orienter = new QCheckBox(tr("Tourner chaque copie selon sa place"));
                orienter->setChecked(du.orienter);
                connect(orienter, &QCheckBox::toggled, this, [d, id](bool v) {
                    surCalque(d, tr("Orienter les copies"), id, [&](Calque &k) { k.copies.orienter = v; });
                });
                f->addRow(orienter);
                f->addRow(nomPropriete("copies_rayon"), ligneValeur(id, "copies_rayon", {}, 1, 0, 100000, 1, QStringLiteral(" px")));
                f->addRow(nomPropriete("copies_angle"), ligneValeur(id, "copies_angle", {}, 1, -100000, 100000, 1, QStringLiteral(" °")));
            } else {
                f->addRow(nomPropriete("copies_espacement"),
                          ligneValeur(id, "copies_espacement", {}, 2, -100000, 100000, 1, QStringLiteral(" px")));
            }
            f->addRow(nomPropriete("copies_rotation"), ligneValeur(id, "copies_rotation", {}, 1, -100000, 100000, 1, QStringLiteral(" °")));
            f->addRow(nomPropriete("copies_echelle"), ligneValeur(id, "copies_echelle", {}, 1, -100, 1000, 1, QStringLiteral(" %")));
            f->addRow(nomPropriete("copies_opacite"), ligneValeur(id, "copies_opacite", {}, 1, -100, 0, 1, QStringLiteral(" %")));
            f->addRow(nomPropriete("copies_delai"), ligneValeur(id, "copies_delai", {}, 1, -60, 60, 0.01, QStringLiteral(" s")));
            auto *dessus = new QCheckBox(tr("La première copie par-dessus"));
            dessus->setChecked(du.premiere_dessus);
            connect(dessus, &QCheckBox::toggled, this, [d, id](bool v) {
                surCalque(d, tr("Ordre des copies"), id, [&](Calque &k) { k.copies.premiere_dessus = v; });
            });
            f->addRow(dessus);
        }
    }

    // ---- comportements : un groupe par modulateur
    {
        Calque copie = k;
        for (const ValeurNommee &v : valeursNommees(copie))
            for (int i = 0; i < v.propriete->modulateurs.size(); ++i) {
                carte("animations", tr("Animations"), "anim_prop", {});
                groupeModulateur(id, v.chemin, v.nom, i, v.propriete->modulateurs[i]);
            }
    }

    // ---- ajouter
    auto *ajouts = new QWidget;
    auto *h = new QHBoxLayout(ajouts);
    h->setContentsMargins(0, 0, 0, 0);
    auto *bEffet = new QPushButton(tr("Ajouter un effet"));
    auto *menu = new QMenu(bEffet);
    QHash<QString, QMenu *> familles;
    // chercher un effet par son nom : les familles laissent la place aux effets trouvés
    auto *chercher = new QLineEdit;
    chercher->setPlaceholderText(tr("Chercher un effet…"));
    chercher->setClearButtonEnabled(true);
    auto *zone = new QWidgetAction(menu);
    zone->setDefaultWidget(chercher);
    menu->addAction(zone);
    QList<QAction *> trouvables;
    for (const DescriptionEffet &de : catalogueEffets()) {
        const QString fam = trm(de.famille);
        if (!familles.contains(fam))
            familles.insert(fam, menu->addMenu(fam));
        const QString type = de.type;
        familles[fam]->addAction(trm(de.nom), this, [d, id, type] {
            surCalque(d, tr("Ajouter un effet"), id, [&](Calque &k) { k.effets += nouveauxEffets(type); });
        });
        QAction *tr1 = new QAction(trm(de.nom) + QStringLiteral("  (") + fam + QLatin1Char(')'), menu);
        connect(tr1, &QAction::triggered, this, [d, id, type] {
            surCalque(d, tr("Ajouter un effet"), id, [&](Calque &k) { k.effets += nouveauxEffets(type); });
        });
        tr1->setVisible(false);
        trouvables << tr1;
    }
    menu->addActions(trouvables);
    connect(chercher, &QLineEdit::textChanged, menu, [menu, trouvables, zone](const QString &t) {
        auto simple = [](const QString &x) { // sans accents ni majuscules
            QString r;
            for (const QChar c : x.normalized(QString::NormalizationForm_D))
                if (c.category() != QChar::Mark_NonSpacing)
                    r += c.toLower();
            return r;
        };
        const QString q = simple(t.trimmed());
        for (QAction *a : menu->actions())
            if (a != zone)
                a->setVisible(trouvables.contains(a) ? !q.isEmpty() && simple(a->text()).contains(q) : q.isEmpty());
    });
    connect(menu, &QMenu::aboutToShow, chercher, [chercher] {
        chercher->clear();
        QTimer::singleShot(0, chercher, [chercher] { chercher->setFocus(); });
    });
    bEffet->setMenu(menu);
    auto *bGalerie = new QPushButton(tr("Galerie…"));
    bGalerie->setToolTip(tr("Tous les effets et préréglages, avec des vignettes animées (Ctrl+G)"));
    connect(bGalerie, &QPushButton::clicked, this, [this, d] {
        // après ce clic : poser un effet refait ce panneau, et ce bouton avec lui
        QTimer::singleShot(0, this, [this, d] { Galerie(d, window()).exec(); });
    });
    auto *bMasque = new QPushButton(tr("Ajouter un masque"));
    auto *mm = new QMenu(bMasque);
    auto ajouterMasque = [this, d, id](bool ellipse) {
        Calque *kk = d->calqueChoisi();
        if (!kk)
            return;
        QRectF r = d->rendu.contenu(d->projet, *kk, d->temps());
        if (r.isEmpty())
            r = QRectF(0, 0, kk->largeur, kk->hauteur);
        r = QRectF(r.center() - QPointF(r.width() / 4, r.height() / 4), r.size() / 2);
        const QVector<double> trace = encoderTrace(ellipse ? traceEllipse(r) : traceRectangle(r));
        surCalque(d, tr("Ajouter un masque"), id, [&](Calque &k) {
            Masque m;
            m.nom = tr("Masque %1").arg(k.masques.size() + 1);
            m.chemin.valeur = trace;
            m.contour = {QStringLiteral("contour"), {0}};
            m.opacite = {QStringLiteral("opacite"), {100}};
            m.expansion = {QStringLiteral("expansion"), {0}};
            k.masques.append(m);
        });
    };
    mm->addAction(tr("Rectangle"), this, [ajouterMasque] { ajouterMasque(false); });
    mm->addAction(tr("Ellipse"), this, [ajouterMasque] { ajouterMasque(true); });
    bMasque->setMenu(mm);
    h->addWidget(bEffet);
    h->addWidget(bGalerie);
    if (effetsPossibles) {
        carte("effets", tr("Effets"), "effets_prop", {});
        m_carte->pile()->insertWidget(0, ajouts);
        carte("masques", tr("Masques"), "masque_prop", {});
        m_carte->pile()->insertWidget(0, bMasque);
    } else {
        ajouts->deleteLater();
        bMasque->deleteLater();
    }
    {
        // comportements : mouvements sans images clés (tout prêts), ou un modulateur sur n'importe quelle valeur
        auto *bComp = new QPushButton(tr("Comportements"));
        auto *mc = new QMenu(bComp);
        mc->setToolTipsVisible(true);
        for (int n = 0; n < nombreComportements(); ++n) {
            QAction *a = mc->addAction(nomComportement(n), this, [d, id, n] {
                const Calque *kk = d->calqueChoisi();
                if (!kk)
                    return;
                const double tl = d->temps();
                const double t0 = tl >= kk->entree && tl < kk->sortie ? tl : kk->entree;
                surCalque(d, tr("Ajouter un comportement"), id, [&](Calque &k) {
                    for (const auto &[chemin, m] : comportement(n, t0))
                        if (Propriete *p = trouverPropriete(k, chemin))
                            p->modulateurs.append(m);
                });
            });
            a->setToolTip(aideComportement(n));
        }
        {
            QAction *a = mc->addAction(tr("Battre au rythme de la musique"), this, [this, d, id] {
                const Calque *kk = d->calqueChoisi();
                const Composition *cc = d->comp();
                if (!kk || !cc)
                    return;
                if (cc->temps_rythme.isEmpty()) {
                    QMessageBox::information(this, tr("Battre au rythme de la musique"),
                                             tr("Trouvez d'abord le rythme : choisissez le calque de la musique, puis "
                                                "Composition > Trouver le rythme de la musique."));
                    return;
                }
                const QVector<double> temps = cc->temps_rythme;
                surCalque(d, tr("Ajouter un comportement"), id, [&](Calque &k) {
                    Modulateur m;
                    m.nom = tr("Battre au rythme");
                    m.genre = GenreModulateur::Rythme;
                    m.force = {12, 12};
                    m.temps_rythme = temps;
                    m.debut = k.entree;
                    k.echelle.modulateurs.append(m);
                });
            });
            a->setToolTip(tr("Le calque grossit d'un coup à chaque temps de la musique, puis revient"));
        }
        mc->addSeparator();
        QMenu *sur = mc->addMenu(tr("Modulateur sur une valeur"));
        Calque copie = k;
        for (const ValeurNommee &v : valeursNommees(copie)) {
            QMenu *mv = sur->addMenu(v.nom);
            const QString chemin = v.chemin;
            const int dims = std::max(1, int(v.propriete->valeur.size()));
            for (GenreModulateur g : {GenreModulateur::Osciller, GenreModulateur::Trembler, GenreModulateur::Vitesse,
                                      GenreModulateur::Acceleration, GenreModulateur::Rythme})
                mv->addAction(nomGenreModulateur(g), this, [d, id, chemin, dims, g] {
                    const Calque *kk = d->calqueChoisi();
                    if (!kk)
                        return;
                    const double tl = d->temps();
                    surCalque(d, tr("Ajouter un modulateur"), id, [&](Calque &k) {
                        Modulateur m;
                        m.genre = g;
                        m.force = QVector<double>(dims, 10);
                        if (g == GenreModulateur::Rythme)
                            if (const Composition *cc = d->comp())
                                m.temps_rythme = cc->temps_rythme;
                        m.debut = tl >= k.entree && tl < k.sortie ? tl : k.entree;
                        if (Propriete *p = trouverPropriete(k, chemin))
                            p->modulateurs.append(m);
                    });
                });
        }
        bComp->setMenu(mc);
        bComp->setToolTip(tr("Fait bouger le calque sans images clés : osciller, flotter, trembler, tourner, tomber…"));
        carte("animations", tr("Animations"), "anim_prop", {});
        m_carte->pile()->insertWidget(0, bComp);
    }
    {
        // publier une valeur : réglable depuis la composition parente et depuis Pixane Video
        auto *bPub = new QPushButton(tr("Publier une valeur"));
        auto *mp = new QMenu(bPub);
        const QString idComp = comp->id;
        auto publier = [this, d, id, idComp](const QString &chemin, const QString &nomValeur) {
            const Calque *kk = d->calqueChoisi();
            if (!kk)
                return;
            bool ok = false;
            const bool champ = nomValeur.startsWith(QLatin1Char('\n'));   // champ d'un texte : son nom suffit
            const QString nom = QInputDialog::getText(this, tr("Publier une valeur"),
                                                      tr("Nom montré dans la composition parente et dans Pixane Video :"),
                                                      QLineEdit::Normal,
                                                      champ ? nomValeur.mid(1) : kk->nom + QStringLiteral(" · ") + nomValeur, &ok)
                                    .trimmed();
            if (!ok || nom.isEmpty())
                return;
            d->modifier(tr("Publier une valeur"), [&](Projet &p) {
                Composition *c = p.composition(idComp);
                if (!c)
                    return;
                QString n = nom;
                for (int i = 2; std::any_of(c->publiees.begin(), c->publiees.end(), [&](const Publiee &x) { return x.nom == n; }); ++i)
                    n = nom + QStringLiteral(" %1").arg(i);
                if (Calque *cible = c->indice(id) >= 0 ? &c->calques[c->indice(id)] : nullptr;
                    cible && chemin.startsWith(QLatin1String("champ:")) && !cible->colonnes.contains(chemin.mid(6))) {
                    cible->colonnes << chemin.mid(6);       // champ sans données : sa valeur de départ est son nom
                    if (cible->donnees.isEmpty())
                        cible->donnees.append(QStringList());
                    while (cible->donnees[0].size() < cible->colonnes.size() - 1)
                        cible->donnees[0].append(QString());
                    cible->donnees[0].append(chemin.mid(6));
                }
                c->publiees.append({n, id, chemin});
            });
        };
        if (k.genre == Genre::Texte)
            mp->addAction(tr("Texte"), this, [publier] { publier(QStringLiteral("texte"), tr("Texte")); });
        if (k.genre == Genre::Texte) {      // champs {Nom} du texte : chacun réglable à part
            static const QRegularExpression champ(QStringLiteral("\\{([^{}\\n]{1,60})\\}"));
            QStringList noms;
            for (auto it = champ.globalMatch(k.texte); it.hasNext();)
                if (const QString n = it.next().captured(1).trimmed(); !n.isEmpty() && !noms.contains(n))
                    noms << n;
            for (const QString &n : std::as_const(noms))
                mp->addAction(tr("Champ « %1 »").arg(n), this, [publier, n, d, id] {
                    publier(QStringLiteral("champ:") + n, QStringLiteral("\n") + n);
                });
        }
        if (k.genre == Genre::Texte || k.genre == Genre::Couleur || k.genre == Genre::Forme)
            mp->addAction(tr("Couleur"), this, [publier] { publier(QStringLiteral("couleur"), tr("Couleur")); });
        if (k.genre == Genre::Forme && k.degrade_remplir)
            mp->addAction(tr("Deuxième couleur"), this, [publier] { publier(QStringLiteral("couleur2"), tr("Deuxième couleur")); });
        if ((k.genre == Genre::Texte || k.genre == Genre::Forme) && k.contourner)
            mp->addAction(tr("Couleur du contour"), this, [publier] { publier(QStringLiteral("couleur_contour"), tr("Couleur du contour")); });
        if (k.genre == Genre::Texte)
            mp->addAction(tr("Police"), this, [publier] { publier(QStringLiteral("police"), tr("Police")); });
        if (k.genre == Genre::Image)
            mp->addAction(tr("Image (logo, photo)"), this, [publier] { publier(QStringLiteral("image"), tr("Logo")); });
        mp->addSeparator();
        Calque copie = k;
        for (const ValeurNommee &v : valeursNommees(copie)) {
            const QString chemin = v.chemin, nomV = v.nom;
            mp->addAction(nomV, this, [publier, chemin, nomV] { publier(chemin, nomV); });
        }
        bPub->setMenu(mp);
        bPub->setToolTip(tr("Rend cette valeur réglable sans ouvrir la composition : depuis la composition où elle est "
                            "posée, ou depuis Pixane Video (titre, couleur, logo…)"));
        carte("calque", tr("Calque"), "calque", {});
        m_carte->pile()->addWidget(bPub);
    }
    if (k.genre == Genre::Texte) {
        // animations du texte : préréglages d'entrée et de sortie, ou une animation vide à régler
        auto *bTexte = new QPushButton(tr("Animer le texte"));
        auto *mt = new QMenu(bTexte);
        auto ajouter = [d, id](int n, bool entree) {
            const Calque *kk = d->calqueChoisi();
            if (!kk)
                return;
            const double duree = std::min(1.5, std::max(0.2, (kk->sortie - kk->entree) / 2));
            // entrée : à la tête de lecture si elle est sur le calque, sinon à son début ; sortie : finie à sa fin
            const double tl = d->temps();
            const double t0 = entree ? (tl >= kk->entree && tl < kk->sortie - duree ? tl : kk->entree) : kk->sortie - duree;
            const double taille = kk->taille_texte.a1(t0);
            surCalque(d, tr("Animer le texte"), id, [&](Calque &k) {
                AnimTexte a = n < 0 ? AnimTexte{} : preregTexte(n, entree, t0, duree, taille);
                if (n == -2) {                  // contour seul, puis chaque lettre se remplit
                    a.nom = tr("Contour puis remplissage");
                    a.forme = FormeSelection::Montee;
                    a.opacite_remplir.valeur = {0};
                    a.decalage.ajouterCle(t0, {-100});
                    a.decalage.ajouterCle(t0 + duree * 1.5, {100});
                    k.contourner = true;
                    if (k.epaisseur.a1(t0) <= 0)
                        k.epaisseur.valeur = {3};
                    k.animations_texte.append(a);
                    return;
                }
                if (n < 0)
                    a.nom = tr("Animation %1").arg(k.animations_texte.size() + 1);
                else
                    a.nom = (entree ? tr("Entrée : %1") : tr("Sortie : %1")).arg(a.nom);
                k.animations_texte.append(a);
            });
        };
        QMenu *me = mt->addMenu(tr("Entrée"));
        QMenu *ms = mt->addMenu(tr("Sortie"));
        for (int n = 0; n < nombrePreregTexte(); ++n) {
            me->addAction(nomPreregTexte(n), this, [ajouter, n] { ajouter(n, true); });
            ms->addAction(nomPreregTexte(n), this, [ajouter, n] { ajouter(n, false); });
        }
        mt->addAction(tr("Contour puis remplissage"), this, [ajouter] { ajouter(-2, true); })
            ->setToolTip(tr("Le texte apparaît d'abord en contour seul, puis chaque lettre se remplit"));
        mt->setToolTipsVisible(true);
        mt->addSeparator();
        mt->addAction(tr("Animation vide (à régler)"), this, [ajouter] { ajouter(-1, true); });
        bTexte->setMenu(mt);
        bTexte->setToolTip(tr("Fait bouger les lettres, les mots ou les lignes l'un après l'autre"));
        carte("animations", tr("Animations"), "anim_prop", {});
        m_carte->pile()->insertWidget(0, bTexte);
    }
    m_pile->addStretch();

    // ---- résumés, points de couleur, carte et ligne ouvertes
    auto noms = [this](const char *c, const QString &vide) {
        CarteProp *x = m_cartes.value(QLatin1String(c));
        if (!x)
            return;
        QStringList l;
        for (int n = 0; n < x->pile()->count(); ++n)
            if (auto *li = dynamic_cast<LigneProp *>(x->pile()->itemAt(n)->widget()))
                l << li->property("titre").toString();
        x->setResume(l.isEmpty() ? vide : l.join(QStringLiteral(", ")));
        x->setModifiee(!l.isEmpty());
    };
    noms("effets", tr("Aucun effet"));
    noms("masques", tr("Aucun masque"));
    noms("animations", tr("Aucune animation"));
    for (CarteProp *c : std::as_const(m_cartes)) {   // un seul sujet : son titre est déjà celui de la carte
        QList<QGroupBox *> l;
        for (int n = 0; n < c->pile()->count(); ++n)
            if (auto *g = qobject_cast<QGroupBox *>(c->pile()->itemAt(n)->widget()); g && !dynamic_cast<LigneProp *>(g))
                l << g;
        for (QGroupBox *g : std::as_const(l)) {
            g->setObjectName("groupe_prop");
            if (g == l.first() && (l.size() == 1 || c->id == QLatin1String("calque") || c->id == QLatin1String("transfo"))) {
                g->setTitle({});
                g->setProperty("seul", true);
            }
        }
    }
    m_maj << [this, d, id] {
        const Calque *x = d->calqueChoisi();
        if (!x || x->id != id)
            return;
        auto autre = [x](const char *prop, double normal) {
            const Propriete *p = trouverPropriete(*const_cast<Calque *>(x), QString::fromLatin1(prop));
            if (!p)
                return false;
            if (p->animee() || !p->expression.isEmpty())
                return true;
            for (double v : p->valeur)
                if (std::abs(v - normal) > 1e-6)
                    return true;
            return false;
        };
        const Propriete *pos = trouverPropriete(*const_cast<Calque *>(x), QStringLiteral("position"));
        if (CarteProp *c = m_cartes.value("transfo"))
            c->setModifiee(autre("echelle", 100) || autre("rotation", 0) || autre("opacite", 100) || autre("rotation_x", 0) ||
                           autre("rotation_y", 0) || autre("position_z", 0) || (pos && pos->animee()));
        if (CarteProp *c = m_cartes.value("calque"))
            c->setModifiee(!x->parent.isEmpty() || int(x->fusion) || int(x->cache) || x->flou_mouvement || x->orienter_trajet);
        for (const char *t : {"copies", "marionnette"})
            if (CarteProp *c = m_cartes.value(QLatin1String(t)))
                c->setModifiee(true);
    };
    for (QComboBox *c : m_contenu->findChildren<QComboBox *>()) {   // un nom long ne pousse plus le panneau hors de l'écran
        c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        c->setMinimumContentsLength(6);
    }
    const bool memeCalque = id == m_calqueCartes;
    m_calqueCartes = id;
    m_comptes["copies"] = k.copies.actif;
    m_comptes["marionnette"] = !k.epingles.isEmpty();
    if (!memeCalque)
        m_lignes.clear();
    else
        for (const char *t : {"animations", "masques", "effets", "copies", "marionnette"}) {   // ajouté : sa carte et sa ligne s'ouvrent
            const QString c = QLatin1String(t);
            if (m_comptes.value(c) > avant.value(c)) {
                m_ouverte = c;
                m_lignes[c] = avant.value(c);
            }
        }
    if (m_nouveaux.contains(id)) {                  // calque ajouté : on règle d'abord ce qu'il est
        m_nouveaux.clear();
        m_ouverte = carteDuCalque(k);
    }
    for (const char *t : {"animations", "masques", "effets"})
        ouvrirLigne(QLatin1String(t), m_lignes.value(QLatin1String(t), 0));
    const QString defaut = m_cartes.contains("transfo") ? QStringLiteral("transfo") : m_cartes.keys().value(0);
    ouvrirCarte(m_ouverte.isEmpty() || m_cartes.contains(m_ouverte) ? m_ouverte : defaut, false);
    if (!m_filtre.isEmpty())
        filtrer(m_filtre);
    if (const QString ou = qEnvironmentVariable("PIXANE_ESSAI_CARTES"); !ou.isEmpty())   // essai : largeur de chaque carte
        QTimer::singleShot(900, this, [this, ou, genre = nomGenre(k.genre)] {
            QFile essai(ou);
            if (!essai.open(QIODevice::Append))
                return;
            const QString o = m_ouverte;
            for (const QString &c : m_cartes.keys()) {
                ouvrirCarte(c, false);
                for (int i = 0; i < 4; ++i)
                    QCoreApplication::processEvents();
                const int trop = m_contenu->width() - viewport()->width();
                m_contenu->grab().save(QString(ou).replace(QStringLiteral(".txt"), QStringLiteral("-%1.png").arg(c)));
                essai.write(QStringLiteral("%1 %2 : %3\n").arg(genre, c, trop > 0 ? QStringLiteral("DEPASSE de %1").arg(trop) : QStringLiteral("ok")).toUtf8());
                if (trop > 0)
                    for (QWidget *w : m_cartes[c]->findChildren<QWidget *>())
                        if (w->isVisible() && w->minimumSizeHint().width() > viewport()->width() - 40 && !w->findChild<QFormLayout *>())
                            essai.write(QStringLiteral("    %1 %2 %3 px\n").arg(QString::fromLatin1(w->metaObject()->className()), w->objectName()).arg(w->minimumSizeHint().width()).toUtf8());
            }
            ouvrirCarte(o, false);
        });
    actualiser();
}

void PanneauProprietes::actualiser()
{
    for (const auto &f : m_maj)
        f();
}
