#include "galerie.h"

#include "document.h"
#include "dossiers.h"
#include "effets.h"
#include "particules.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollBar>
#include <QSettings>
#include <QTimer>
#include <QVBoxLayout>

#include <cmath>

using namespace motion;

namespace {

constexpr int VL = 176, VH = 99, IMAGES = 12;       // vignette (pixels), images de l'animation
constexpr int ROLE = Qt::UserRole + 1;

QString trm(const char *s) { return QCoreApplication::translate("motion", s); }

QString simple(const QString &x)                    // sans accents ni majuscules
{
    QString r;
    for (const QChar c : x.normalized(QString::NormalizationForm_D))
        if (c.category() != QChar::Mark_NonSpacing)
            r += c.toLower();
    return r;
}

// petits paysages dessinés ici : aucune image à livrer
QImage paysage(bool nuit)
{
    QImage im(480, 270, QImage::Format_ARGB32_Premultiplied);
    QPainter p(&im);
    p.setRenderHint(QPainter::Antialiasing);
    QLinearGradient ciel(0, 0, 0, 190);
    ciel.setColorAt(0, nuit ? QColor(18, 60, 74) : QColor(50, 90, 170));
    ciel.setColorAt(1, nuit ? QColor(120, 200, 170) : QColor(255, 190, 130));
    p.fillRect(im.rect(), ciel);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 246, 215));
    p.drawEllipse(QPointF(nuit ? 120 : 345, 80), 23, 23);
    const QColor monts[2][3] = {{QColor(92, 96, 140), QColor(60, 74, 104), QColor(34, 66, 60)},
                                {QColor(70, 130, 120), QColor(150, 96, 60), QColor(92, 52, 40)}};
    for (int k = 0; k < 3; ++k) {
        QPainterPath m;
        m.moveTo(0, 270);
        for (int x = 0; x <= 480; x += 30)
            m.lineTo(x, 150 + k * 31 + 24 * std::sin(x * 0.022 * (k + 1) + k * 2 + (nuit ? 2 : 0)) + 10 * std::sin(x * 0.1 + k));
        m.lineTo(480, 270);
        p.setBrush(monts[nuit][k]);
        p.drawPath(m);
    }
    if (!nuit) {
        p.setBrush(QColor(215, 40, 45));
        p.drawRoundedRect(QRectF(95, 186, 65, 42), 3, 3);
        p.setBrush(QColor(120, 30, 34));
        p.drawPolygon(QPolygonF{QPointF(87, 188), QPointF(127, 159), QPointF(168, 188)});
        p.setBrush(QColor(255, 226, 120));
        p.drawRect(QRectF(107, 199, 13, 13));
        p.drawRect(QRectF(134, 199, 13, 13));
    }
    return im;
}

QImage titre()
{
    QImage im(480, 270, QImage::Format_ARGB32_Premultiplied);
    im.fill(Qt::transparent);
    QPainter p(&im);
    p.setRenderHint(QPainter::Antialiasing);
    QFont f(QStringLiteral("Segoe UI"));
    f.setWeight(QFont::Black);
    f.setPixelSize(112);
    p.setFont(f);
    p.setPen(QColor(250, 250, 255));
    p.drawText(im.rect(), Qt::AlignCenter, QStringLiteral("Pixane"));
    return im;
}

QString enPlace(const QImage &im, const QString &nom)
{
    const QString f = dossiers::travail(QStringLiteral("galerie")) + QLatin1Char('/') + nom;
    im.save(f);
    return f;
}

} // namespace

QString Galerie::dossierPersonnel()
{
    const QString essai = qEnvironmentVariable("PIXANE_PREREGLAGES");     // essais : un dossier à part
    if (!essai.isEmpty())
        return essai;
    return QFileInfo(dossiers::defaut(dossiers::Genre::Sauvegardes)).path() + QStringLiteral("/prereglages");
}

Galerie::Galerie(Document *doc, QWidget *parent) : QDialog(parent), m_doc(doc)
{
    setWindowTitle(tr("Effets et préréglages"));
    setObjectName(QStringLiteral("galerie"));
    m_favoris = QSettings().value(QStringLiteral("galerie/favoris")).toStringList();
    m_photo = enPlace(paysage(false), QStringLiteral("photo1.png"));
    m_photo2 = enPlace(paysage(true), QStringLiteral("photo2.png"));
    m_titre = enPlace(titre(), QStringLiteral("titre.png"));

    m_chercher = new QLineEdit;
    m_chercher->setPlaceholderText(tr("Chercher un effet ou un préréglage…"));
    m_chercher->setClearButtonEnabled(true);
    m_familles = new QListWidget;
    m_familles->setMaximumWidth(QFontMetrics(font()).averageCharWidth() * 34);
    m_liste = new QListWidget;
    m_liste->setViewMode(QListView::IconMode);
    m_liste->setIconSize(QSize(VL, VH));
    m_liste->setGridSize(QSize(VL + 16, VH + 14 + QFontMetrics(font()).height() * 2 + 6));
    m_liste->setResizeMode(QListView::Adjust);
    m_liste->setMovement(QListView::Static);
    m_liste->setWordWrap(true);
    m_liste->setUniformItemSizes(true);
    m_liste->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_aide = new QLabel;
    m_aide->setWordWrap(true);
    m_aide->setMinimumHeight(QFontMetrics(font()).height() * 2 + 4);
    m_poser = new QPushButton(tr("Poser"));
    m_poser->setDefault(true);
    m_favori = new QPushButton(tr("Ajouter aux favoris"));
    m_supprimer = new QPushButton(tr("Supprimer ce préréglage…"));
    auto *garde = new QPushButton(tr("Garder les effets du calque choisi…"));
    garde->setToolTip(tr("Enregistre les effets du calque choisi (réglages et images clés) comme préréglage à vous"));
    auto *fermer = new QPushButton(tr("Fermer"));
    for (QPushButton *b : {m_favori, m_supprimer, garde, fermer})
        b->setAutoDefault(false);

    auto *milieu = new QHBoxLayout;
    milieu->addWidget(m_familles);
    milieu->addWidget(m_liste, 1);
    auto *bas = new QHBoxLayout;
    bas->addWidget(garde);
    bas->addWidget(m_favori);
    bas->addWidget(m_supprimer);
    bas->addStretch(1);
    bas->addWidget(m_poser);
    bas->addWidget(fermer);
    auto *v = new QVBoxLayout(this);
    v->addWidget(m_chercher);
    v->addLayout(milieu, 1);
    v->addWidget(m_aide);
    v->addLayout(bas);
    resize(QSettings().value(QStringLiteral("galerie/taille"), QSize(1120, 720)).toSize().expandedTo(QSize(640, 420)));

    connect(m_chercher, &QLineEdit::textChanged, this, &Galerie::filtrer);
    connect(m_familles, &QListWidget::currentRowChanged, this, [this] { filtrer(); });
    connect(m_liste, &QListWidget::currentItemChanged, this, &Galerie::majBoutons);
    auto pose = [this] {
        QString raison;
        if (poser(choisie(), &raison))
            accept();
        else if (!raison.isEmpty())
            QMessageBox::information(this, windowTitle(), raison);
    };
    connect(m_liste, &QListWidget::itemDoubleClicked, this, pose);
    connect(m_poser, &QPushButton::clicked, this, pose);
    connect(m_favori, &QPushButton::clicked, this, &Galerie::majFavori);
    connect(m_supprimer, &QPushButton::clicked, this, &Galerie::supprimer);
    connect(garde, &QPushButton::clicked, this, [this] {
        if (garder(this, m_doc)) {
            remplir();
            for (int i = 0; i < m_familles->count(); ++i)
                if (m_familles->item(i)->data(ROLE).toString() == QLatin1String("mes"))
                    m_familles->setCurrentRow(i);
        }
    });
    connect(fermer, &QPushButton::clicked, this, &QDialog::reject);
    connect(this, &QDialog::finished, this, [this] {
        m_calcul->stop();
        m_anime->stop();
        QSettings().setValue(QStringLiteral("galerie/taille"), size());
        if (m_familles->currentItem())
            QSettings().setValue(QStringLiteral("galerie/famille"), m_familles->currentItem()->data(ROLE).toString());
    });
    m_calcul = new QTimer(this);
    m_calcul->setInterval(0);
    connect(m_calcul, &QTimer::timeout, this, &Galerie::dessiner);
    m_anime = new QTimer(this);
    m_anime->setInterval(110);
    connect(m_anime, &QTimer::timeout, this, &Galerie::animer);
    connect(m_liste->verticalScrollBar(), &QScrollBar::valueChanged, this, [this] { m_calcul->start(); });
    remplir();
    m_calcul->start();
    m_anime->start();
    m_chercher->setFocus();
}

void Galerie::remplir()
{
    m_entrees.clear();
    m_place.clear();
    auto ajouter = [this](Entree e) {
        m_place.insert(e.id, int(m_entrees.size()));
        m_entrees.append(std::move(e));
    };
    for (const Prereglage &p : prereglages())
        ajouter({p.id, trm(p.nom), trm(p.famille), p.pose, {}, {}, 0, false, {}, 0, 0});
    const QDir d(dossierPersonnel());
    for (const QFileInfo &f : d.entryInfoList({QStringLiteral("*.pixpre")}, QDir::Files, QDir::Name))
        ajouter({QStringLiteral("mes/") + f.completeBaseName(), f.completeBaseName(), tr("Mes préréglages"), PosePrereglage::Personnel,
                 f.filePath(), {}, 0, false, {}, 0, 0});
    for (const DescriptionEffet &e : catalogueEffets())
        ajouter({QStringLiteral("effet/") + e.type, trm(e.nom), tr("Effets : %1").arg(trm(e.famille)), PosePrereglage::Effet, {}, {}, 0,
                 false, {}, 0, 0});
    const QString avant = m_familles->currentItem() ? m_familles->currentItem()->data(ROLE).toString()
                                                    : QSettings().value(QStringLiteral("galerie/famille")).toString();
    QSignalBlocker b(m_familles);
    m_familles->clear();
    auto famille = [&](const QString &nom, const QString &cle) {
        auto *i = new QListWidgetItem(nom, m_familles);
        i->setData(ROLE, cle);
        if (cle == avant)
            m_familles->setCurrentItem(i);
    };
    famille(tr("Tous"), QStringLiteral("tous"));
    famille(tr("Favoris"), QStringLiteral("favoris"));
    famille(tr("Mes préréglages"), QStringLiteral("mes"));
    QStringList vues;
    for (const Entree &e : std::as_const(m_entrees))
        if (e.pose != PosePrereglage::Personnel && !vues.contains(e.famille)) {
            vues << e.famille;
            famille(e.famille, e.famille);
        }
    if (!m_familles->currentItem())
        m_familles->setCurrentRow(0);
    b.unblock();
    filtrer();
}

void Galerie::filtrer()
{
    const QString q = simple(m_chercher->text().trimmed());
    const QString f = m_familles->currentItem() ? m_familles->currentItem()->data(ROLE).toString() : QStringLiteral("tous");
    const QString avant = choisie();
    m_liste->clear();
    for (const Entree &e : std::as_const(m_entrees)) {
        // une recherche regarde partout, quelle que soit la famille ouverte
        const bool ici = !q.isEmpty() ? simple(e.nom + QLatin1Char(' ') + e.famille).contains(q)
                         : f == QLatin1String("tous") || (f == QLatin1String("favoris") && m_favoris.contains(e.id)) ||
                               (f == QLatin1String("mes") && e.pose == PosePrereglage::Personnel) || f == e.famille;
        if (!ici)
            continue;
        auto *i = new QListWidgetItem((m_favoris.contains(e.id) ? QStringLiteral("★ ") : QString()) + e.nom, m_liste);
        i->setData(ROLE, e.id);
        i->setTextAlignment(Qt::AlignHCenter | Qt::AlignTop);
        i->setToolTip(e.nom + QLatin1Char('\n') + e.famille);
        if (!e.images.isEmpty())
            i->setIcon(QIcon(e.images.first()));
        else {
            QPixmap vide(VL, VH);
            vide.fill(QColor(22, 24, 34));
            i->setIcon(QIcon(vide));
        }
        if (e.id == avant)
            m_liste->setCurrentItem(i);
    }
    if (!m_liste->currentItem() && m_liste->count())
        m_liste->setCurrentRow(0);
    majBoutons();
    if (m_calcul)
        m_calcul->start();
}

QString Galerie::choisie() const { return m_liste->currentItem() ? m_liste->currentItem()->data(ROLE).toString() : QString(); }
int Galerie::nombreMontre() const { return m_liste->count(); }
void Galerie::chercher(const QString &t) { m_chercher->setText(t); }

int Galerie::vignettesPretes() const
{
    int n = 0;
    for (const Entree &e : m_entrees)
        n += e.faites >= IMAGES || e.ratee;
    return n;
}

void Galerie::preparer(Entree &e)
{
    Composition c;
    c.id = QStringLiteral("demo");
    c.largeur = 480;
    c.hauteur = 270;
    c.ips = 25;
    c.duree = 3;
    c.fond = QColor(22, 24, 34);
    auto image = [&](const QString &f, double a, double b) {
        Calque k = nouveauCalque(Genre::Image, c);
        k.fichier = f;
        k.largeur = 480;
        k.hauteur = 270;
        k.ancrage.valeur = {240, 135};
        k.entree = a;
        k.sortie = b;
        return k;
    };
    const QString id = e.id.mid(e.id.indexOf(QLatin1Char('/')) + 1);
    const DescriptionEffet *de = e.pose == PosePrereglage::Effet ? descriptionEffet(id) : nullptr;
    const QByteArray fam = de ? QByteArray(de->famille) : QByteArray();
    const bool surTitre = e.pose == PosePrereglage::Titre || fam == "Styles de calque" || fam == "Particules" || fam == "Perspective" || id == "neon" || id == "lueur" || id == "hologramme";
    double t0 = 0, duree = 2.4;
    if (e.pose == PosePrereglage::Transition) {
        c.calques = {image(m_photo, 0, 1.5), image(m_photo2, 1.5, 3)};
        const Prereglage *p = prereglage(e.id);
        poserPrereglage(c, {}, *p, 1.5);
        duree = p->duree * 1.3;
        t0 = 1.5 - duree / 2;
    } else {
        Calque k = image(surTitre ? m_titre : m_photo, 0, 3);
        if (e.pose == PosePrereglage::Effet) {
            k.effets = nouveauxEffets(id);
            for (Effet &x : k.effets)
                if (Propriete *q = x.param(QStringLiteral("progression")); q && (fam == "Transitions" || id == "onde_choc")) {
                    q->ajouterCle(0.2, {0});
                    q->ajouterCle(2.2, {100});
                }
            c.calques = {k};
        } else if (e.pose == PosePrereglage::Personnel) {
            Calque modele;
            if (!lirePrereglage(e.fichier, modele)) {
                e.ratee = true;
                return;
            }
            poserEffetsDe(modele, k);
            c.calques = {k};
        } else if (const Prereglage *p = prereglage(e.id)) {
            if (p->pose != PosePrereglage::Fond)
                c.calques = {k};
            poserPrereglage(c, {k.id}, *p, 0);
            if (p->pose == PosePrereglage::Entree || p->pose == PosePrereglage::Sortie) {
                duree = p->duree * 1.5;
                t0 = p->pose == PosePrereglage::Entree ? 0 : 3 - duree;
            }
        }
    }
    e.demo.compositions = {c};
    e.demo.active = c.id;
    e.t0 = t0;
    e.pas = duree / IMAGES;
}

// Une vignette incomplète et visible reçoit ses images ; jamais plus de 25 ms de suite : la fenêtre reste fluide.
void Galerie::dessiner()
{
    QElapsedTimer ch;
    ch.start();
    const QRect vue = m_liste->viewport()->rect();
    do {
        int choix = -1;
        QListWidgetItem *article = nullptr;
        // d'abord une image pour chaque vignette visible, puis leur animation
        for (int i = 0; i < m_liste->count(); ++i) {
            QListWidgetItem *it = m_liste->item(i);
            const QRect r = m_liste->visualItemRect(it);
            if (!r.intersects(vue)) {
                if (r.top() > vue.bottom())
                    break;
                continue;
            }
            const int n = m_place.value(it->data(ROLE).toString(), -1);
            if (n < 0 || m_entrees[n].ratee || m_entrees[n].faites >= IMAGES)
                continue;
            if (choix < 0 || m_entrees[n].faites < m_entrees[choix].faites) {
                choix = n;
                article = it;
            }
        }
        if (choix < 0) {
            m_calcul->stop();
            return;
        }
        Entree &e = m_entrees[choix];
        if (e.faites == 0) {
            preparer(e);
            if (e.ratee) {
                article->setToolTip(tr("Ce fichier de préréglage est illisible."));
                continue;
            }
        }
        const qreal ecran = devicePixelRatioF();
        const Composition &c = e.demo.compositions.first();
        // la première image montrée est prise au milieu : elle dit mieux ce que fait l'effet
        const int rang = (e.faites + IMAGES / 2) % IMAGES;
        QElapsedTimer un;
        un.start();
        QImage im = m_rendu.image(e.demo, c, std::min(c.duree - 0.01, e.t0 + rang * e.pas), VL * ecran / c.largeur);
        if (un.elapsed() > m_pireMs) {
            m_pireMs = un.elapsed();
            m_pire = e.id;
        }
        im = im.convertToFormat(QImage::Format_RGB32);
        QPixmap px = QPixmap::fromImage(im);
        px.setDevicePixelRatio(ecran);
        e.images.append(px);
        if (++e.faites == 1)
            article->setIcon(QIcon(px));
        if (e.faites >= IMAGES)
            e.demo = Projet();              // plus besoin du petit projet
    } while (ch.elapsed() < 25);
}

void Galerie::animer()
{
    ++m_image;
    const QRect vue = m_liste->viewport()->rect();
    for (int i = 0; i < m_liste->count(); ++i) {
        QListWidgetItem *it = m_liste->item(i);
        const QRect r = m_liste->visualItemRect(it);
        if (r.top() > vue.bottom())
            break;
        if (!r.intersects(vue))
            continue;
        const int n = m_place.value(it->data(ROLE).toString(), -1);
        if (n >= 0 && m_entrees[n].faites >= IMAGES)
            it->setIcon(QIcon(m_entrees[n].images[m_image % IMAGES]));
    }
}

void Galerie::majBoutons()
{
    const int n = m_place.value(choisie(), -1);
    m_poser->setEnabled(n >= 0);
    m_favori->setEnabled(n >= 0);
    m_supprimer->setVisible(n >= 0 && m_entrees[n].pose == PosePrereglage::Personnel);
    m_favori->setText(n >= 0 && m_favoris.contains(m_entrees[n].id) ? tr("Enlever des favoris") : tr("Ajouter aux favoris"));
    if (n < 0) {
        m_aide->setText(!m_chercher->text().isEmpty() ? tr("Rien ne porte ce nom.")
                                                      : tr("Rien ici pour l'instant : choisissez une autre famille à gauche."));
        return;
    }
    switch (m_entrees[n].pose) {
    case PosePrereglage::Entree: m_aide->setText(tr("Se pose au début des calques choisis.")); break;
    case PosePrereglage::Sortie: m_aide->setText(tr("Se pose à la fin des calques choisis.")); break;
    case PosePrereglage::Transition:
        m_aide->setText(tr("Mettez la tête de lecture sur la coupe entre deux plans : un calque d'effets est créé au-dessus, centré sur elle."));
        break;
    case PosePrereglage::Couleurs:
        m_aide->setText(tr("Se pose sur les calques choisis ; si aucun n'est choisi, un calque d'effets colore toute la composition."));
        break;
    case PosePrereglage::Titre: m_aide->setText(tr("Se pose sur les calques choisis : texte, logo ou forme.")); break;
    case PosePrereglage::Fond: m_aide->setText(tr("Crée un nouveau calque, tout en dessous des autres.")); break;
    case PosePrereglage::Personnel: m_aide->setText(tr("Votre préréglage : ses effets s'ajoutent aux calques choisis, les images clés partent du début du calque.")); break;
    default: m_aide->setText(tr("L'effet s'ajoute aux calques choisis, avec ses réglages de base.")); break;
    }
    m_aide->setText(m_aide->text() + QLatin1Char(' ') + tr("Tout reste modifiable ensuite dans PROPRIÉTÉS."));
}

bool Galerie::poser(const QString &id, QString *raison)
{
    auto non = [&](const QString &r) {
        if (raison)
            *raison = r;
        return false;
    };
    const int n = m_place.value(id, -1);
    if (n < 0)
        return non(tr("Choisissez d'abord une vignette."));
    if (!m_doc->comp())
        return non(tr("Créez d'abord une composition."));
    const Entree &e = m_entrees[n];
    const QStringList ids = m_doc->choisis();
    const bool sansCalque = e.pose == PosePrereglage::Transition || e.pose == PosePrereglage::Fond || (e.pose == PosePrereglage::Couleurs && ids.isEmpty());
    if (!sansCalque) {
        bool un = false;
        for (const QString &i : ids)
            if (const Calque *k = m_doc->comp()->calque(i); k && accepteEffets(*k))
                un = true;
        if (!un)
            return non(ids.isEmpty() ? tr("Choisissez d'abord un ou plusieurs calques.")
                                     : tr("Le calque choisi ne prend pas d'effets (son, caméra, lumière, objet nul ou calque verrouillé)."));
    }
    Calque modele;
    if (e.pose == PosePrereglage::Personnel && !lirePrereglage(e.fichier, modele))
        return non(tr("Ce fichier de préréglage est illisible."));
    QString nouveau;
    m_doc->modifier(e.nom, [&](Projet &p) {
        Composition *c = p.composition(p.active);
        if (!c)
            return;
        if (e.pose != PosePrereglage::Effet && e.pose != PosePrereglage::Personnel) {
            poserPrereglage(*c, ids, *prereglage(e.id), m_doc->temps(), &nouveau);
            return;
        }
        for (const QString &i : ids)
            if (const int k = c->indice(i); k >= 0 && accepteEffets(c->calques[k])) {
                if (e.pose == PosePrereglage::Effet)
                    c->calques[k].effets += nouveauxEffets(e.id.mid(6));
                else
                    poserEffetsDe(modele, c->calques[k]);
            }
    });
    m_doc->finGeste();
    if (!nouveau.isEmpty())
        m_doc->choisir(nouveau);
    return true;
}

bool Galerie::garder(QWidget *parent, Document *doc)
{
    const QString titre = tr("Garder comme préréglage");
    const Calque *k = doc->calqueChoisi();
    if (!k || !doc->comp() || k->effets.isEmpty()) {
        QMessageBox::information(parent, titre, tr("Choisissez d'abord un calque qui a des effets."));
        return false;
    }
    bool ok = false;
    QString nom = QInputDialog::getText(parent, titre, tr("Nom du préréglage :"), QLineEdit::Normal, k->nom, &ok).trimmed();
    static const QRegularExpression interdits(QStringLiteral("[\\\\/:*?\"<>|\\x00-\\x1f]"));
    nom.replace(interdits, QStringLiteral("-"));
    while (nom.endsWith(QLatin1Char('.')) || nom.endsWith(QLatin1Char(' ')))      // refusé par Windows
        nom.chop(1);
    nom = nom.left(100);
    if (!ok || nom.isEmpty())
        return false;
    // la fenêtre du nom a laissé la main : le calque a pu changer entre-temps
    k = doc->calqueChoisi();
    if (!k || !doc->comp() || k->effets.isEmpty())
        return false;
    QDir().mkpath(dossierPersonnel());
    const QString f = QDir(dossierPersonnel()).filePath(nom + QStringLiteral(".pixpre"));
    if (QFileInfo::exists(f) &&
        QMessageBox::question(parent, titre, tr("Le préréglage « %1 » existe déjà. Le remplacer ?").arg(nom)) != QMessageBox::Yes)
        return false;
    QString erreur;
    if (!enregistrerPrereglage(f, *k, *doc->comp(), &erreur)) {
        QMessageBox::warning(parent, titre, tr("Impossible d'écrire le préréglage : %1").arg(erreur));
        return false;
    }
    return true;
}

void Galerie::majFavori()
{
    const QString id = choisie();
    if (id.isEmpty())
        return;
    if (!m_favoris.removeOne(id))
        m_favoris << id;
    QSettings().setValue(QStringLiteral("galerie/favoris"), m_favoris);
    filtrer();
}

void Galerie::supprimer()
{
    const int n = m_place.value(choisie(), -1);
    if (n < 0 || m_entrees[n].pose != PosePrereglage::Personnel)
        return;
    const QString f = m_entrees[n].fichier, nom = m_entrees[n].nom, id = m_entrees[n].id;
    if (QMessageBox::question(this, windowTitle(), tr("Mettre le préréglage « %1 » à la corbeille ?").arg(nom)) != QMessageBox::Yes)
        return;
    if (!QFile::moveToTrash(f)) {
        QMessageBox::warning(this, windowTitle(), tr("Impossible de supprimer ce fichier."));
        return;
    }
    m_favoris.removeOne(id);
    QSettings().setValue(QStringLiteral("galerie/favoris"), m_favoris);
    remplir();
}
