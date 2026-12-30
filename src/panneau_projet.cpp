#include "panneau_projet.h"

#include "agencement.h"
#include "document.h"
#include "icones.h"
#include "media.h"
#include "modele3d.h"
#include "theme.h"

#include <QAbstractItemDelegate>
#include <QAction>
#include <QContextMenuEvent>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QLabel>
#include <QPixmap>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QProcess>
#include <QSet>
#include <QStyledItemDelegate>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

using namespace motion;

namespace {

// le nom, puis (s'il reste de la place) la taille et la durée en discret ; seul le nom se modifie
class Dessin : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &i) const override
    {
        QStyledItemDelegate::paint(p, o, i);
        const QString info = i.data(ArbreProjet::RoleInfo).toString();
        if (info.isEmpty())
            return;
        QStyleOptionViewItem s = o;
        initStyleOption(&s, i);
        const int x = o.rect.left() + s.decorationSize.width() + 14 + QFontMetrics(s.font).horizontalAdvance(s.text);
        const QRect r(x, o.rect.top(), o.rect.right() - x - 4, o.rect.height());
        if (r.width() < 40)
            return;
        p->save();
        p->setPen(QColor(theme::courantes().discret));
        p->setFont(o.font);
        p->drawText(r, Qt::AlignVCenter | Qt::AlignLeft, o.fontMetrics.elidedText(info, Qt::ElideRight, r.width()));
        p->restore();
    }
};

QStringList fichiersDe(const QMimeData *m)
{
    QStringList l;
    for (const QUrl &u : m->urls())
        if (u.isLocalFile() && QFileInfo(u.toLocalFile()).isFile())
            l << u.toLocalFile();
    return l;
}

} // namespace

ArbreProjet::ArbreProjet(Document *doc, QWidget *parent) : QTreeWidget(parent), m_doc(doc)
{
    setHeaderHidden(true);
    setColumnCount(1);
    header()->setStretchLastSection(true);
    setSelectionMode(QAbstractItemView::ExtendedSelection);
    setEditTriggers(QAbstractItemView::NoEditTriggers); // F2 ou clic droit > Renommer
    setItemDelegate(new Dessin(this));
    setIndentation(14);
    setDragEnabled(true);
    setAcceptDrops(true);
    setDropIndicatorShown(true);
    setDragDropMode(QAbstractItemView::DragDrop);
    setExpandsOnDoubleClick(false);
    setToolTip(tr("Glissez ici un fichier de l'Explorateur pour l'ajouter au projet.\nDouble-clic : ouvrir une composition, ou poser un "
                  "média dans la composition ouverte. Clic droit : renommer, ranger, remplacer…"));
    connect(this, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *it) { ouvrirElement(it); });
    connect(this, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem *it) {
        if (m_refait)
            return;
        const QString id = it->data(0, RoleId).toString(), nom = it->text(0).trimmed();
        const int genre = it->data(0, RoleGenre).toInt();
        // après la fin de l'écriture : la liste va être refaite
        QMetaObject::invokeMethod(this, [this, id, genre, nom] {
            if (!nommer(id, genre, nom)) {
                m_signature.clear();
                refaire();
            }
        }, Qt::QueuedConnection);
    });
    // liste gardée telle quelle pendant qu'on écrit un nom : refaite dès la fin (même par Échap)
    connect(itemDelegate(), &QAbstractItemDelegate::closeEditor, this, [this] { QMetaObject::invokeMethod(this, [this] { refaire(); }, Qt::QueuedConnection); });
    auto plier = [this](QTreeWidgetItem *it, bool ouvert) {
        if (m_refait)
            return;
        for (motion::Dossier &d : m_doc->projet.dossiers) // gardé dans le fichier, mais pas une étape d'Annuler
            if (d.id == it->data(0, RoleId).toString())
                d.ouvert = ouvert;
    };
    connect(this, &QTreeWidget::itemExpanded, this, [plier](QTreeWidgetItem *it) { plier(it, true); });
    connect(this, &QTreeWidget::itemCollapsed, this, [plier](QTreeWidgetItem *it) { plier(it, false); });
}

void ArbreProjet::ouvrirElement(QTreeWidgetItem *it)
{
    const QString id = it->data(0, RoleId).toString();
    switch (it->data(0, RoleGenre).toInt()) {
    case Dossier: it->setExpanded(!it->isExpanded()); break;
    case Composition: emit compositionDemandee(id); break;
    case Media:
        if (it->data(0, RoleManquant).toBool())
            emit remplacementDemande(id);
        else
            emit mediaDemande(id);
        break;
    }
}

void ArbreProjet::refaire()
{
    if (state() == QAbstractItemView::EditingState)
        return;
    const Projet &p = m_doc->projet;
    const QStringList manquants = fichiersManquants(p);
    // rien de changé dans la liste (un calque qui bouge…) : on ne touche à rien
    QByteArray sig = p.active.toUtf8() + manquants.join('|').toUtf8();
    for (const motion::Dossier &d : p.dossiers)
        sig += (d.id + '|' + d.nom + '|' + d.parent + '\n').toUtf8();
    for (const motion::Composition &c : p.compositions)
        sig += QStringLiteral("%1|%2|%3|%4|%5|%6|%7\n").arg(c.id, c.nom).arg(c.largeur).arg(c.hauteur).arg(c.ips).arg(c.duree).arg(c.dossier).toUtf8();
    for (const motion::Media &m : p.medias)
        sig += (m.fichier + '|' + m.nom + '|' + m.dossier + '\n').toUtf8();
    if (sig == m_signature)
        return;
    m_signature = sig;
    QSet<QString> choisis;
    for (const QTreeWidgetItem *it : selectedItems())
        choisis << it->data(0, RoleId).toString();
    m_refait = true;
    clear();
    QHash<QString, QTreeWidgetItem *> dossiers;
    auto creer = [&](const QString &id, int genre, const QString &nom, const QString &icone) {
        auto *it = new QTreeWidgetItem;
        it->setText(0, nom);
        it->setIcon(0, icones::icone(icone, 18));
        it->setData(0, RoleId, id);
        it->setData(0, RoleGenre, genre);
        it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable | Qt::ItemIsDragEnabled |
                     (genre == Dossier ? Qt::ItemIsDropEnabled : Qt::NoItemFlags));
        return it;
    };
    for (const motion::Dossier &d : p.dossiers)
        dossiers.insert(d.id, creer(d.id, Dossier, d.nom, QStringLiteral("dossier")));
    auto poser = [&](QTreeWidgetItem *it, const QString &dossier) {
        if (QTreeWidgetItem *d = dossiers.value(dossier); d && d != it)
            d->addChild(it);
        else
            addTopLevelItem(it);
    };
    for (const motion::Dossier &d : p.dossiers) {
        // un dossier rangé dans lui-même (fichier abîmé) resterait invisible : remis à la racine
        QString q = d.parent;
        int n = 0;
        while (!q.isEmpty() && q != d.id && ++n < 100) {
            QString suivant;
            for (const motion::Dossier &x : p.dossiers)
                if (x.id == q)
                    suivant = x.parent;
            q = suivant;
        }
        poser(dossiers.value(d.id), q == d.id || n >= 100 ? QString() : d.parent);
    }
    for (const motion::Composition &c : p.compositions) {
        auto *it = creer(c.id, Composition, c.nom, QStringLiteral("film"));
        const QString info = tr("%1 × %2, %3 i/s, %4 s").arg(c.largeur).arg(c.hauteur).arg(QLocale().toString(c.ips, 'g', 5), QLocale().toString(c.duree, 'g', 6));
        it->setData(0, RoleInfo, info);
        it->setToolTip(0, c.nom + QLatin1Char('\n') + info);
        if (c.id == p.active) {
            QFont f = it->font(0);
            f.setBold(true);
            it->setFont(0, f);
        }
        poser(it, c.dossier);
    }
    for (const motion::Media &m : p.medias) {
        const bool manque = manquants.contains(m.fichier);
        auto *it = creer(m.fichier, Media, m.nom, motion::estObjet3D(m.fichier) ? QStringLiteral("cube") : m.largeur <= 0 ? QStringLiteral("son") : m.duree > 0 ? QStringLiteral("film") : QStringLiteral("image"));
        QString info = manque ? tr("fichier introuvable") : m.largeur > 0 ? tr("%1 × %2").arg(m.largeur).arg(m.hauteur) : QString();
        it->setData(0, RoleInfo, info);
        it->setData(0, RoleManquant, manque);
        it->setToolTip(0, QDir::toNativeSeparators(m.fichier) + (info.isEmpty() ? QString() : QLatin1Char('\n') + info));
        if (manque)
            it->setForeground(0, QColor(0xE5, 0x39, 0x35));
        poser(it, m.dossier);
    }
    for (const motion::Dossier &d : p.dossiers)
        dossiers.value(d.id)->setExpanded(d.ouvert);
    for (QTreeWidgetItemIterator i(this); *i; ++i)
        (*i)->setSelected(choisis.contains((*i)->data(0, RoleId).toString()));
    m_refait = false;
}

QTreeWidgetItem *ArbreProjet::element(const QString &nom) const
{
    for (QTreeWidgetItemIterator i(const_cast<ArbreProjet *>(this)); *i; ++i)
        if ((*i)->text(0) == nom)
            return *i;
    return nullptr;
}

QString ArbreProjet::dossierChoisi() const
{
    const QTreeWidgetItem *it = currentItem() && currentItem()->isSelected() ? currentItem() : nullptr;
    while (it && it->data(0, RoleGenre).toInt() != Dossier)
        it = it->parent();
    return it ? it->data(0, RoleId).toString() : QString();
}

void ArbreProjet::nouveauDossier()
{
    motion::Dossier d;
    d.id = nouvelId("d");
    d.parent = dossierChoisi();
    int n = 1;
    auto pris = [&](const QString &x) {
        return std::any_of(m_doc->projet.dossiers.cbegin(), m_doc->projet.dossiers.cend(), [&](const auto &y) { return y.nom == x; });
    };
    d.nom = tr("Nouveau dossier");
    while (pris(d.nom))
        d.nom = tr("Nouveau dossier") + QStringLiteral(" %1").arg(++n);
    m_doc->modifier(tr("Nouveau dossier"), [&](Projet &p) { p.dossiers.append(d); });
    for (QTreeWidgetItemIterator i(this); *i; ++i)
        if ((*i)->data(0, RoleId).toString() == d.id) {
            clearSelection();
            setCurrentItem(*i);
            editItem(*i, 0); // on écrit son nom tout de suite
            return;
        }
}

void ArbreProjet::renommer()
{
    if (QTreeWidgetItem *it = currentItem())
        editItem(it, 0);
}

bool ArbreProjet::nommer(const QString &id, int genre, const QString &nom)
{
    if (nom.isEmpty())
        return false;
    bool change = false;
    for (const auto &c : std::as_const(m_doc->projet.compositions))
        change |= genre == Composition && c.id == id && c.nom != nom;
    for (const auto &m : std::as_const(m_doc->projet.medias))
        change |= genre == Media && m.fichier == id && m.nom != nom;
    for (const auto &d : std::as_const(m_doc->projet.dossiers))
        change |= genre == Dossier && d.id == id && d.nom != nom;
    if (!change)
        return false;
    m_doc->modifier(tr("Renommer"), [&](Projet &p) {
        for (motion::Composition &c : p.compositions) {
            if (genre == Composition && c.id == id) {
                const QString ancien = c.nom;
                c.nom = nom;
                for (motion::Composition &x : p.compositions) // les calques qui portaient son nom suivent
                    for (Calque &k : x.calques)
                        if (k.genre == motion::Genre::Composition && k.fichier == id && k.nom == ancien)
                            k.nom = nom;
            }
        }
        for (motion::Media &m : p.medias)
            if (genre == Media && m.fichier == id)
                m.nom = nom;
        for (motion::Dossier &d : p.dossiers)
            if (genre == Dossier && d.id == id)
                d.nom = nom;
    });
    return true;
}

void ArbreProjet::ranger(const QStringList &ids, const QString &dossier)
{
    // un dossier ne va pas dans lui-même, ni dans un de ses dossiers
    auto dedans = [this](QString q, const QString &id) {
        for (int n = 0; !q.isEmpty() && n < 100; ++n) {
            if (q == id)
                return true;
            QString parent;
            for (const motion::Dossier &d : std::as_const(m_doc->projet.dossiers))
                if (d.id == q)
                    parent = d.parent;
            q = parent;
        }
        return false;
    };
    m_doc->modifier(tr("Ranger dans un dossier"), [&](Projet &p) {
        for (motion::Composition &c : p.compositions)
            if (ids.contains(c.id))
                c.dossier = dossier;
        for (motion::Media &m : p.medias)
            if (ids.contains(m.fichier))
                m.dossier = dossier;
        for (motion::Dossier &d : p.dossiers)
            if (ids.contains(d.id) && !dedans(dossier, d.id))
                d.parent = dossier;
    });
}

void ArbreProjet::supprimer()
{
    QStringList comps, medias, dossiers;
    for (const QTreeWidgetItem *it : selectedItems()) {
        const QString id = it->data(0, RoleId).toString();
        const int g = it->data(0, RoleGenre).toInt();
        (g == Composition ? comps : g == Media ? medias : dossiers) << id;
    }
    if (comps.isEmpty() && medias.isEmpty() && dossiers.isEmpty())
        return;
    if (comps.size() >= m_doc->projet.compositions.size() && !comps.isEmpty()) {
        QMessageBox::information(this, tr("Supprimer du projet"), tr("Un projet garde au moins une composition."));
        return;
    }
    int calques = 0;
    auto touche = [&](const Calque &k) {
        return k.genre == motion::Genre::Composition ? comps.contains(k.fichier) : !k.fichier.isEmpty() && medias.contains(k.fichier);
    };
    for (const auto &c : std::as_const(m_doc->projet.compositions))
        if (!comps.contains(c.id))
            for (const Calque &k : c.calques)
                calques += touche(k);
    if (calques && QMessageBox::question(this, tr("Supprimer du projet"),
                                         tr("%n calque(s) s'en servent : ils seront supprimés aussi. Continuer ?\n(Ctrl+Z pour tout remettre ; "
                                            "le fichier reste sur le disque.)", nullptr, calques)) != QMessageBox::Yes)
        return;
    m_doc->modifier(tr("Supprimer du projet"), [&](Projet &p) {
        p.compositions.removeIf([&](const motion::Composition &c) { return comps.contains(c.id); });
        for (motion::Composition &c : p.compositions) {
            c.calques.removeIf(touche);
            for (Calque &k : c.calques)
                if (!k.parent.isEmpty() && c.indice(k.parent) < 0)
                    k.parent.clear();
        }
        p.medias.removeIf([&](const motion::Media &m) { return medias.contains(m.fichier); });
        // dossier supprimé : ce qu'il contient remonte d'un étage
        for (const QString &id : dossiers) {
            QString parent;
            for (const motion::Dossier &d : p.dossiers)
                if (d.id == id)
                    parent = d.parent;
            for (motion::Dossier &d : p.dossiers)
                if (d.parent == id)
                    d.parent = parent;
            for (motion::Composition &c : p.compositions)
                if (c.dossier == id)
                    c.dossier = parent;
            for (motion::Media &m : p.medias)
                if (m.dossier == id)
                    m.dossier = parent;
            p.dossiers.removeIf([&](const motion::Dossier &d) { return d.id == id; });
        }
    });
}

QStringList ArbreProjet::mimeTypes() const { return {MIME, QStringLiteral("text/uri-list")}; }

QMimeData *ArbreProjet::mimeData(const QList<QTreeWidgetItem *> &items) const
{
    auto *m = new QMimeData;
    QStringList l;
    for (const QTreeWidgetItem *it : items)
        l << it->data(0, RoleGenre).toString() + QLatin1Char('\t') + it->data(0, RoleId).toString();
    m->setData(MIME, l.join(QLatin1Char('\n')).toUtf8());
    return m;
}

QString ArbreProjet::dossierSous(const QPoint &p) const
{
    const QTreeWidgetItem *it = itemAt(p);
    while (it && it->data(0, RoleGenre).toInt() != Dossier)
        it = it->parent();
    return it ? it->data(0, RoleId).toString() : QString();
}

void ArbreProjet::dragEnterEvent(QDragEnterEvent *e)
{
    if (e->mimeData()->hasFormat(MIME) || !fichiersDe(e->mimeData()).isEmpty())
        e->acceptProposedAction();
}

void ArbreProjet::dragMoveEvent(QDragMoveEvent *e)
{
    QTreeWidget::dragMoveEvent(e); // défilement et trait de repère
    if (e->mimeData()->hasFormat(MIME) || !fichiersDe(e->mimeData()).isEmpty())
        e->acceptProposedAction();
}

void ArbreProjet::dropEvent(QDropEvent *e)
{
    const QString dossier = dossierSous(e->position().toPoint());
    if (e->mimeData()->hasFormat(MIME)) {
        QStringList ids;
        for (const QString &l : QString::fromUtf8(e->mimeData()->data(MIME)).split(QLatin1Char('\n')))
            ids << l.section(QLatin1Char('\t'), 1);
        e->setDropAction(Qt::CopyAction); // Qt ne retire rien lui-même : la liste est refaite d'après le projet
        e->accept();
        QMetaObject::invokeMethod(this, [this, ids, dossier] { ranger(ids, dossier); }, Qt::QueuedConnection);
    } else if (const QStringList f = fichiersDe(e->mimeData()); !f.isEmpty()) {
        e->acceptProposedAction();
        QMetaObject::invokeMethod(this, [this, f, dossier] { emit fichiersRecus(f, dossier); }, Qt::QueuedConnection);
    }
    setState(QAbstractItemView::NoState);
    viewport()->update();
}

void ArbreProjet::contextMenuEvent(QContextMenuEvent *e)
{
    QTreeWidgetItem *it = itemAt(viewport()->mapFrom(this, e->pos()));
    QMenu m(this);
    if (it) {
        if (!it->isSelected()) {
            clearSelection();
            setCurrentItem(it);
        }
        const QString id = it->data(0, RoleId).toString();
        const int g = it->data(0, RoleGenre).toInt();
        if (g == Composition)
            m.addAction(tr("Ouvrir cette composition"), this, [this, id] { emit compositionDemandee(id); });
        if (g == Composition && id != m_doc->projet.active)
            m.addAction(tr("Poser dans la composition ouverte"), this, [this, id] { emit compositionPosee(id); });
        if (g == Media) {
            if (!it->data(0, RoleManquant).toBool())
                m.addAction(tr("Poser dans la composition ouverte"), this, [this, id] { emit mediaDemande(id); });
            if (const motion::Media *md = m_doc->projet.media(id); md && md->largeur > 0 && md->duree > 0 && !it->data(0, RoleManquant).toBool())
                m.addAction(tr("Choisir un extrait…"), this, [this, id] { emit extraitDemande(id); });
            if (const motion::Media *md = m_doc->projet.media(id); md && md->largeur > 0)
                m.addAction(tr("Nouvelle composition à partir de ce fichier"), this, [this, id] { emit compositionDepuis(id); });
            m.addAction(it->data(0, RoleManquant).toBool() ? tr("Retrouver le fichier…") : tr("Remplacer par un autre fichier…"), this,
                        [this, id] { emit remplacementDemande(id); });
            m.addAction(tr("Montrer dans l'Explorateur"), this, [id] {
                QProcess::startDetached(QStringLiteral("explorer.exe"), {QStringLiteral("/select,"), QDir::toNativeSeparators(id)});
            });
        }
        m.addSeparator();
        if (g == Composition)
            m.addAction(tr("Dupliquer la composition"), this, [this, id] {
                m_doc->modifier(tr("Dupliquer la composition"), [&](motion::Projet &p) {
                    const motion::Composition *c = p.composition(id);
                    if (!c)
                        return;
                    motion::Composition n = *c;            // les calques gardent leurs liens entre eux
                    n.id = motion::nouvelId("comp");
                    for (int i = 2;; ++i) {
                        n.nom = QStringLiteral("%1 %2").arg(c->nom).arg(i);
                        if (std::none_of(p.compositions.cbegin(), p.compositions.cend(), [&](const motion::Composition &x) { return x.nom == n.nom; }))
                            break;
                    }
                    p.compositions << n;
                });
                m_doc->finGeste();
            });
        m.addAction(tr("Renommer") + QStringLiteral("\tF2"), this, [this, it] { editItem(it, 0); });
        m.addAction(tr("Supprimer du projet") + QLatin1Char('\t') + QKeySequence(Qt::Key_Delete).toString(QKeySequence::NativeText), this,
                    [this] { supprimer(); });
        if (!m_doc->projet.dossiers.isEmpty()) {
            QStringList ids;
            for (const QTreeWidgetItem *x : selectedItems())
                ids << x->data(0, RoleId).toString();
            QMenu *r = m.addMenu(tr("Ranger dans"));
            r->addAction(tr("(hors des dossiers)"), this, [this, ids] { ranger(ids, {}); });
            for (const motion::Dossier &d : std::as_const(m_doc->projet.dossiers))
                if (!ids.contains(d.id))
                    r->addAction(icones::icone("dossier", 18), d.nom, this, [this, ids, x = d.id] { ranger(ids, x); });
        }
        m.addSeparator();
    }
    m.addAction(tr("Nouveau dossier"), this, [this] { nouveauDossier(); });
    m.addAction(tr("Nouvelle composition…"), this, [this] { emit nouvelleComposition(); });
    m.addAction(tr("Importer…"), this, [this] { emit importation(); });
    m.exec(e->globalPos());
}

PanneauProjet::PanneauProjet(Document *doc, QWidget *parent) : QWidget(parent), m_arbre(new ArbreProjet(doc))
{
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    v->addWidget(m_arbre, 1);
    auto *fiche = new QWidget;                       // image et informations de ce qui est choisi
    fiche->setObjectName("fiche_projet");
    auto *hf = new QHBoxLayout(fiche);
    hf->setContentsMargins(6, 4, 6, 2);
    auto *vignette = new QLabel;
    auto *infos = new QLabel;
    infos->setWordWrap(true);
    hf->addWidget(vignette);
    hf->addWidget(infos, 1);
    fiche->hide();
    v->addWidget(fiche);
    auto montrer = [this, doc, fiche, vignette, infos] {
        const auto l = m_arbre->selectedItems();
        const motion::Media *m = l.size() == 1 ? doc->projet.media(l[0]->data(0, ArbreProjet::RoleId).toString()) : nullptr;
        const motion::Composition *c = l.size() == 1 && !m ? doc->projet.composition(l[0]->data(0, ArbreProjet::RoleId).toString()) : nullptr;
        fiche->setVisible(m || c);
        if (!m && !c)
            return;
        const QLocale loc;
        QStringList t;
        if (const int w = m ? m->largeur : c->largeur; w > 0)
            t << tr("%1 × %2").arg(w).arg(m ? m->hauteur : c->hauteur);
        if (const double i = m ? m->ips : c->ips; i > 0)
            t << tr("%1 i/s").arg(loc.toString(i, 'g', 4));
        if (const double d = m ? m->duree : c->duree; d > 0)
            t << tr("%1 s").arg(loc.toString(d, 'f', 1));
        if (m && m->audio)
            t << tr("avec du son");
        infos->setText(t.join(QStringLiteral(", ")));
        static QHash<QString, QPixmap> images;
        QPixmap pm;
        if (m && m->largeur > 0) {
            if (!images.contains(m->fichier)) {
                static motion::Videos videos;
                QImage im = m->duree > 0 ? videos.image(m->fichier, std::min(1.0, m->duree / 4)) : QImage(m->fichier);
                const double e = devicePixelRatioF();
                if (!im.isNull())
                    im = im.scaled(QSize(int(72 * e), int(48 * e)), Qt::KeepAspectRatio, Qt::SmoothTransformation);
                im.setDevicePixelRatio(e);
                images.insert(m->fichier, QPixmap::fromImage(im));
                videos.oublier();                    // le fichier n'est pas gardé ouvert
            }
            pm = images.value(m->fichier);
        }
        vignette->setPixmap(pm);
        vignette->setVisible(!pm.isNull());
    };
    connect(m_arbre, &QTreeWidget::itemSelectionChanged, this, montrer);
    connect(doc, &Document::change, this, montrer);
    auto *h = new QHBoxLayout;
    h->setContentsMargins(4, 2, 4, 2);
    auto bouton = [&](const QString &icone, const QString &aide, auto f) {
        auto *b = new QToolButton;
        b->setIcon(icones::icone(icone, 18));
        b->setToolTip(aide);
        b->setAutoRaise(true);
        connect(b, &QToolButton::clicked, this, f);
        h->addWidget(b);
    };
    bouton("importer", tr("Importer un fichier dans le projet"), [this] { emit m_arbre->importation(); });
    bouton("film", tr("Ajouter une composition au projet"), [this] { emit m_arbre->nouvelleComposition(); });
    bouton("dossier", tr("Ajouter un dossier au projet"), [this] { m_arbre->nouveauDossier(); });
    h->addStretch();
    bouton("supprimer", tr("Supprimer du projet"), [this] { m_arbre->supprimer(); });
    v->addLayout(h);
}
