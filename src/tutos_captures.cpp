#include "tutos_captures.h"

#include "cles.h"
#include "document.h"
#include "effets.h"
#include "fenetre.h"
#include "panneau_projet.h"
#include "ligne_temps.h"
#include "panneau_proprietes.h"
#include "particules.h"
#include "rendu.h"
#include "visionneuse.h"

#include <QTreeWidget>
#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QContextMenuEvent>
#include <QColorDialog>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QDockWidget>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFontComboBox>
#include <QFormLayout>
#include "carte_proprietes.h"
#include <QEventLoop>
#include <QGroupBox>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMouseEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QProgressDialog>
#include <QPointer>
#include <QPushButton>
#include <QScrollBar>
#include <QSpinBox>
#include <QStatusBar>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QWheelEvent>

#include <cmath>
#include <cstdio>

// Qt : passe une touche par la table des raccourcis, comme le vrai clavier (sert aussi au module d'essais de Qt)
Q_GUI_EXPORT bool qt_sendShortcutOverrideEvent(QObject *o, ulong timestamp, int k, Qt::KeyboardModifiers mods,
                                               const QString &text = QString(), bool autorep = false, ushort count = 1);

using namespace motion;

namespace tutoscaptures {
namespace {

const QColor REPERE(0xE9, 0x1E, 0x8C); // rose vif : se voit sur le clair, le sombre et les images

QString sansEt(QString t) { return t.remove(QLatin1Char('&')); }

struct Menu {
    QMenu *menu;
    QPoint place;       // dans l'image de la fenêtre
    QAction *choisi;    // ligne encadrée
};

class Joueur : public QObject
{
public:
    Joueur(Fenetre *f, const QString &scenario, const QString &sortie)
        : QObject(f), m_f(f), m_doc(f->document()), m_ligne(f->findChild<LigneTemps *>()),
          m_panneau(f->findChild<PanneauProprietes *>()), m_sortie(sortie)
    {
        QDir().mkpath(sortie);
        QFile fichier(scenario);
        if (!fichier.open(QIODevice::ReadOnly)) {
            erreur(QStringLiteral("scénario illisible : ") + scenario);
            return;
        }
        QJsonParseError e;
        m_etapes = QJsonDocument::fromJson(fichier.readAll(), &e).array();
        if (e.error != QJsonParseError::NoError)
            erreur(QStringLiteral("json : %1 (position %2)").arg(e.errorString()).arg(e.offset));
        qApp->installEventFilter(this);
    }

    void suivante()
    {
        if (m_i >= m_etapes.size() || m_erreurs > 0) {
            if (!m_releves.isEmpty()) {
                QFile f(m_sortie + QStringLiteral("/releves.json"));
                if (f.open(QIODevice::WriteOnly))
                    f.write(QJsonDocument(m_releves).toJson());
            }
            std::printf("%s : %lld etape(s), %d erreur(s)\n", m_erreurs ? "ECHEC" : "OK", qlonglong(m_i), m_erreurs);
            std::fflush(stdout);
            for (QWidget *w : QApplication::topLevelWidgets())
                if (auto *d = qobject_cast<QDialog *>(w); d && d->isVisible())
                    d->reject();
            m_doc->historique.setClean();
            const int code = m_erreurs ? 1 : 0;
            QTimer::singleShot(300, qApp, [f = m_f, code] {
                f->close();
                QTimer::singleShot(200, qApp, [code] { QCoreApplication::exit(code); });
            });
            return;
        }
        if (qEnvironmentVariableIsSet("PIXANE_TUTO_DETAIL")) {
            std::printf("%lld %s\n", qlonglong(m_i), QJsonDocument(m_etapes[m_i].toObject()).toJson(QJsonDocument::Compact).constData());
            std::fflush(stdout);
        }
        const int attente = jouer(m_etapes[m_i++].toObject());
        QTimer::singleShot(attente, this, [this] { suivante(); });
    }

protected:
    // menu du clic droit : gardé hors de l'écran, pour le relever comme les autres
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->spontaneous()) // la vraie souris et le vrai clavier ne dérangent pas la leçon
            switch (e->type()) {
            case QEvent::MouseButtonPress: case QEvent::MouseButtonRelease: case QEvent::MouseButtonDblClick: case QEvent::MouseMove:
            case QEvent::Wheel: case QEvent::KeyPress: case QEvent::KeyRelease: case QEvent::ShortcutOverride: case QEvent::ContextMenu:
            case QEvent::Enter: case QEvent::HoverEnter: case QEvent::HoverMove:
                return true;
            default: break;
            }
        if (e->type() == QEvent::Polish && m_attendMenu)
            if (auto *m = qobject_cast<QMenu *>(o); m && (!m_source || m->parentWidget() == m_source || m->parentWidget() == m_source->parentWidget() || m->parentWidget() == m_f)) {
                m->setAttribute(Qt::WA_DontShowOnScreen);
                m_droit = m;                       // le dernier préparé (un panneau refait prépare aussi les siens)
            }
        return false;
    }

private:
    static constexpr auto DROIT = "(clic droit)";
    QPointer<QMenu> m_droit;
    QPointer<QWidget> m_source; // le menu attendu appartient à ce panneau (ligne de temps, PROJET)
    QPoint m_placeDroit;       // dans la fenêtre
    QRectF m_cibleDroit;
    bool m_attendMenu = false;
    bool m_sansLimite = false;

    void erreur(const QString &t)
    {
        ++m_erreurs;
        std::fprintf(stderr, "etape %lld : %s\n", qlonglong(m_i), t.toUtf8().constData());
        std::fflush(stderr);
    }

    QDialog *dialogue() const
    {
        if (auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
            return d;
        for (QWidget *w : QApplication::topLevelWidgets())   // calcul pendant lequel la composition reste consultable : fenêtre non bloquante
            if (auto *d = qobject_cast<QProgressDialog *>(w); d && d->isVisible())
                return d;
        return nullptr;
    }

    Calque *calque(const QString &nom)
    {
        if (Composition *c = m_doc->projet.composition(m_doc->projet.active))
            for (Calque &k : c->calques)
                if (k.nom == nom)
                    return &k;
        erreur(QStringLiteral("calque inconnu : ") + nom);
        return nullptr;
    }

    // --- un réglage : "groupe" (titre du cadre, vide : fenêtre ouverte), "champ" (nom de la ligne, ou texte de la case),
    // "rang" : parmi les cadres de ce titre qui ont ce réglage (0 : le premier ; -1 : le dernier)
    struct Reglage {
        QWidget *cadre = nullptr, *etiquette = nullptr, *champ = nullptr;
    };
    static Reglage chercher(QWidget *cadre, const QString &nom)
    {
        for (auto *f : cadre->findChildren<QFormLayout *>()) {
            for (int i = 0; i < f->rowCount(); ++i) {
                QLayoutItem *le = f->itemAt(i, QFormLayout::LabelRole), *ch = f->itemAt(i, QFormLayout::FieldRole);
                if (!ch)
                    ch = f->itemAt(i, QFormLayout::SpanningRole);
                QWidget *w = ch ? ch->widget() : nullptr;
                if (!w && ch && ch->layout() && ch->layout()->count()) // plusieurs éléments (« Police » et son bouton +) : le premier
                    w = ch->layout()->itemAt(0)->widget();
                if (!w)
                    continue;
                if (w->property("rang_couleur").toBool())      // la case de couleur, pas toute la rangée
                    w = w->findChild<QPushButton *>();
                if (auto *b = le ? qobject_cast<QAbstractButton *>(le->widget()) : nullptr; b && b->text() == nom) // « Contour » et sa couleur
                    return {cadre, nullptr, b};
                if (auto *l = le ? qobject_cast<QLabel *>(le->widget()) : nullptr; l && l->text() == nom)
                    return {cadre, l, w};
                if (auto *b = qobject_cast<QAbstractButton *>(w); b && b->text() == nom)
                    return {cadre, nullptr, w};
                if (qobject_cast<QPlainTextEdit *>(w) && nom == QLatin1String("(texte)"))
                    return {cadre, nullptr, w};
                if (auto *c = nom == QLatin1String("(liste)") ? w->findChild<QComboBox *>() : nullptr) // liste sans nom (mode d'un masque)
                    return {cadre, nullptr, c};
                for (auto *b : w->findChildren<QAbstractButton *>())
                    if (b->text() == nom || b->accessibleName() == nom)
                        return {cadre, nullptr, b};
                if (nom == QLatin1String("(alignement)"))  // liste sans nom, à côté de Gras et Italique
                    for (auto *c : w->findChildren<QComboBox *>())
                        if (c->count() == 3 && c->itemText(0) == QObject::tr("À gauche"))
                            return {cadre, nullptr, c};
            }
        }
        return {};
    }
    Reglage reglage(const QJsonObject &o)
    {
        const QString g = o["groupe"].toString(), n = o["champ"].toString();
        if (g.isEmpty()) {
            if (QWidget *d = dialogue())
                if (const Reglage r = chercher(d, n); r.champ)
                    return r;
        } else {
            QVector<Reglage> l;
            for (auto *cadre : m_panneau->widget()->findChildren<QGroupBox *>())
                if (cadre->property("titre").toString() == g)
                    if (const Reglage r = chercher(cadre, n); r.champ) {
                        l << r;
                        if (m_devoile)
                            m_panneau->devoiler(r.champ);
                    }
            const int rang = o["rang"].toInt(0);
            if (const int i = rang < 0 ? int(l.size()) + rang : rang; i >= 0 && i < l.size())
                return l[i];
        }
        erreur(QStringLiteral("réglage introuvable : %1 / %2").arg(g, n));
        return {};
    }

    void poser(const QJsonObject &o)
    {
        const QJsonArray v = o["valeurs"].toArray();
        const Reglage r0 = reglage(o);
        if (!r0.champ)
            return;
        if (auto *b = qobject_cast<QCheckBox *>(r0.champ)) {
            b->setChecked(v.at(0).toBool());
            return;
        }
        if (auto *c = qobject_cast<QFontComboBox *>(r0.champ)) {
            c->setCurrentFont(QFont(v.at(0).toString()));
            return;
        }
        QComboBox *c = qobject_cast<QComboBox *>(r0.champ);
        if (!c && v.at(0).isString())
            c = r0.champ->findChild<QComboBox *>();
        if (c && v.at(0).isString()) {
            if (const int i = c->findText(v.at(0).toString()); i >= 0)
                c->setCurrentIndex(i);
            else
                erreur(QStringLiteral("choix absent : ") + v.at(0).toString());
            return;
        }
        if (auto *t = qobject_cast<QPlainTextEdit *>(r0.champ)) {
            t->setPlainText(v.at(0).toString());
            return;
        }
        if (auto *t = qobject_cast<QLineEdit *>(r0.champ)) {
            t->setText(v.at(0).toString());
            return;
        }
        if (auto *s = qobject_cast<QSpinBox *>(r0.champ)) {
            s->setValue(v.at(0).toInt());
            return;
        }
        if (auto *s = qobject_cast<QDoubleSpinBox *>(r0.champ)) {
            s->setValue(v.at(0).toDouble());
            return;
        }
        // une valeur animable : un ou plusieurs nombres (le panneau peut être refait entre deux : cherché à nouveau)
        for (int i = 0; i < v.size(); ++i) {
            const Reglage r = reglage(o);
            const auto l = r.champ ? r.champ->findChildren<QDoubleSpinBox *>() : QList<QDoubleSpinBox *>();
            if (i >= l.size()) {
                erreur(QStringLiteral("pas un nombre, ou trop de valeurs : ") + o["champ"].toString());
                return;
            }
            l[i]->setValue(v.at(i).toDouble());
            const Reglage apres = reglage(o);
            const auto l2 = apres.champ ? apres.champ->findChildren<QDoubleSpinBox *>() : QList<QDoubleSpinBox *>();
            if (i >= l2.size() || std::abs(l2[i]->value() - v.at(i).toDouble()) > 0.051)
                erreur(QStringLiteral("valeur refusée : %1 = %2").arg(o["champ"].toString()).arg(v.at(i).toDouble()));
        }
        const Reglage fin = reglage(o); // la dernière valeur a pu changer la première (largeur et hauteur liées)
        const auto lf = fin.champ ? fin.champ->findChildren<QDoubleSpinBox *>() : QList<QDoubleSpinBox *>();
        for (int i = 0; i < std::min(v.size(), lf.size()); ++i)
            if (std::abs(lf[i]->value() - v.at(i).toDouble()) > 0.051)
                erreur(QStringLiteral("valeur changée par la suivante (maillon ?) : %1 = %2").arg(o["champ"].toString()).arg(lf[i]->value()));
        m_doc->finGeste();
    }

    QAction *elementMenu(QMenu *m, const QString &nom)
    {
        QMetaObject::invokeMethod(m, "aboutToShow");
        for (QAction *a : m->actions())
            if (sansEt(a->text()).section(QLatin1Char('\t'), 0, 0) == nom)
                return a;
        erreur(QStringLiteral("menu : « %1 » introuvable").arg(nom));
        return nullptr;
    }

    // chemin dans un menu : ["Calque", "Nouveau", "Texte"], ou un bouton du panneau : ["[Ajouter un effet]", …]
    QVector<Menu> ouvrirMenu(const QJsonArray &chemin, QAction **dernier)
    {
        QVector<Menu> l;
        const QString premier = chemin.at(0).toString();
        QMenu *m = nullptr;
        QPoint p;
        if (premier.startsWith('[')) {
            for (auto *b : m_panneau->widget()->findChildren<QPushButton *>())
                if (b->text() == premier.mid(1, premier.size() - 2) && b->menu()) {
                    m_panneau->devoiler(b);
                    m_panneau->ensureWidgetVisible(b, 0, 60);
                    m_panneau->horizontalScrollBar()->setValue(0);
                    m = b->menu();
                    p = b->mapTo(m_f, QPoint(0, b->height()));
                }
        } else if (premier == QLatin1String(DROIT)) {
            m = m_droit;
            p = m_placeDroit;
        } else {
            for (QAction *a : m_f->menuBar()->actions())
                if (sansEt(a->text()) == premier) {
                    m = a->menu();
                    p = m_f->menuBar()->mapTo(m_f, m_f->menuBar()->actionGeometry(a).bottomLeft());
                }
        }
        if (!m) {
            erreur(QStringLiteral("menu inconnu : ") + premier);
            return l;
        }
        for (int i = 1; i < chemin.size(); ++i) {
            QAction *a = elementMenu(m, chemin.at(i).toString());
            if (!a)
                return l;
            m->ensurePolished();
            m->resize(m->sizeHint());
            p.setX(std::max(4, std::min(p.x(), m_f->width() - m->width() - 4)));
            // vidéos : un menu plus haut que la fenêtre descend plus bas qu'elle, comme sur un vrai écran
            const int bas = std::max(m_f->height(), m_sansLimite && !l.isEmpty() ? l.last().place.y() + l.last().menu->height() : 0);
            // bouton du panneau : si la ligne voulue sort de la fenêtre, le menu remonte (comme au bas d'un vrai écran)
            const bool dehors = premier.startsWith('[') && p.y() + m->actionGeometry(a).bottom() > m_f->height() - 8 && m->height() < m_f->height() - 8;
            if (dehors || !(m_sansLimite && l.isEmpty() && m->height() > m_f->height() - p.y() - 4))
                p.setY(std::max(4, std::min(p.y(), bas - m->height() - 4)));
            l.append({m, p, a});
            if (QMenu *s = a->menu()) {
                const QRect g = m->actionGeometry(a);
                s->ensurePolished();
                const int w = s->sizeHint().width();
                const QPoint droite = p + g.topRight();
                p = droite.x() + w < m_f->width() ? droite : p + QPoint(-w, g.top());
                m = s;
            }
            *dernier = a;
        }
        return l;
    }

    QPointF surLigne(const Calque &k, double t) const
    {
        return {m_ligne->xTemps(t), m_ligne->rectCalque(k.id).center().y()};
    }

    int jouer(const QJsonObject &o)
    {
        const QString q = o["faire"].toString();
        if (q == QLatin1String("pause"))
            return o["ms"].toInt(500);
        if (q == QLatin1String("taille")) {
            if (o.contains("ligne_min")) // vidéos : ligne de temps plus basse, image plus grande
                m_ligne->setMinimumHeight(o["ligne_min"].toInt());
            o.contains("ligne_min") ? m_f->setFixedSize(o["l"].toInt(), o["h"].toInt()) : m_f->resize(o["l"].toInt(), o["h"].toInt()); // vidéos : la fenêtre garde sa taille, même tirée à la souris
            m_f->resizeDocks({m_f->findChild<QDockWidget *>("projet"), m_f->findChild<QDockWidget *>("proprietes")},
                             {o["projet"].toInt(190), o["proprietes"].toInt(440)}, Qt::Horizontal);
            m_f->resizeDocks({m_f->findChild<QDockWidget *>("ligne_temps")}, {o["ligne"].toInt(250)}, Qt::Vertical);
            return 800;
        }
        if (q == QLatin1String("temps")) {
            m_doc->allerA(o["t"].toDouble());
            return 60;
        }
        if (q == QLatin1String("choisir")) {
            if (const Calque *k = calque(o["calque"].toString()))
                m_doc->choisir(k->id);
            return 80;
        }
        if (q == QLatin1String("choisir_tout")) { // Maj / Ctrl + clic sur chaque calque
            m_doc->choisir({});
            for (const Calque &k : QVector<Calque>(m_doc->comp()->calques))
                m_doc->choisir(k.id, true);
            return 100;
        }
        if (q == QLatin1String("ouvrir")) { // triangle d'un calque : ses valeurs dans la ligne de temps
            if (Calque *k = calque(o["calque"].toString())) {
                k->ouvert = o["oui"].toBool(true);
                emit m_doc->change();
            }
            return 100;
        }
        if (q == QLatin1String("animees")) { // feuille d'exposition : seulement ce qui est animé
            m_ligne->setSeulementAnimees(o["oui"].toBool(true));
            return 100;
        }
        if (q == QLatin1String("menu")) { // joue la commande
            QAction *a = nullptr;
            ouvrirMenu(o["chemin"].toArray(), &a);
            if (a && m_droit && o["chemin"].toArray().at(0).toString() == QLatin1String(DROIT))
                QTimer::singleShot(0, a, [a, m = m_droit.data()] {
                    m->hide();                     // le menu disparaît, puis la commande part (il vit jusqu'au retour)
                    a->trigger();
                });
            else if (a)
                QTimer::singleShot(0, a, [a] { a->trigger(); });
            return 350;
        }
        if (q == QLatin1String("clic_droit")) { // "nom" : ligne de PROJET ; "calque" (et "t") : ligne de temps ; "champ" : réglage
            QWidget *w = nullptr;
            QPoint p;
            if (o.contains("nom")) {
                ArbreProjet *arbre = m_f->panneauProjet()->arbre();
                auto *it = arbre->element(o["nom"].toString());
                if (!it) {
                    erreur(QStringLiteral("absent de PROJET : ") + o["nom"].toString());
                    return 0;
                }
                w = arbre->viewport();
                arbre->setCurrentItem(it);          // la fiche du fichier s'ouvre et raccourcit la liste : viser après
                QCoreApplication::processEvents();
                arbre->scrollToItem(it);
                const QRect r = arbre->visualItemRect(it) & w->rect();
                p = QPoint(std::min(r.left() + 60, r.center().x()), r.center().y());
                m_cibleDroit = QRectF(r).translated(w->mapTo(m_f, QPoint(0, 0)));
            } else if (o.contains("champ")) {
                const Reglage r = reglage(o);
                if (!r.champ)
                    return 0;
                m_panneau->ensureWidgetVisible(r.champ, 0, 40);
                m_panneau->horizontalScrollBar()->setValue(0);
                const auto s = r.champ->findChildren<QDoubleSpinBox *>();
                w = s.isEmpty() ? r.champ : s[0];
                p = w->rect().center();
                m_cibleDroit = place(o, m_f);
            } else {
                w = m_ligne->viewport();
                QJsonObject l = o;
                if (!l.contains("t") && !l.contains("x"))
                    l["x"] = 140;
                p = placeLigne(l).toPoint();
                if (const Calque *k = l.contains("calque") ? calque(o["calque"].toString()) : nullptr)
                    m_cibleDroit = m_ligne->rectCalque(k->id).translated(w->mapTo(m_f, QPointF(0, 0)));
                else if (!l.contains("calque")) // la règle du temps
                    m_cibleDroit = QRectF(p.x() - 60, 2, 120, 24).translated(w->mapTo(m_f, QPointF(0, 0)));
            }
            m_placeDroit = w->mapTo(m_f, p);
            m_source = o.contains("champ") ? nullptr : w;
            m_droit = nullptr;
            m_attendMenu = true;
            QTimer::singleShot(0, w, [w, p] {
                QContextMenuEvent e(QContextMenuEvent::Mouse, p, w->mapToGlobal(p));
                QApplication::sendEvent(w, &e);
            });
            QTimer::singleShot(250, this, [this] {
                m_attendMenu = false;
                if (!m_droit)
                    erreur(QStringLiteral("aucun menu au clic droit"));
            });
            return 320;
        }
        if (q == QLatin1String("objet")) { // souris sur un élément d'une fenêtre ouverte : "x" de 0 à 1
            QDialog *d = dialogue();
            QWidget *w = d ? d->findChild<QWidget *>(o["nom"].toString()) : nullptr;
            if (!w) {
                erreur(QStringLiteral("élément absent : ") + o["nom"].toString());
                return 0;
            }
            if (o.contains("en")) { // image d'une fenêtre (suivi, détourage) : "en" [x, y] en fractions de l'image, "geste"
                const double pr = std::max(0.01, w->property("proportion").toDouble());
                const QSizeF s = QSizeF(pr, 1).scaled(w->size(), Qt::KeepAspectRatio);
                const QPointF p((w->width() - s.width()) / 2 + o["en"].toArray().at(0).toDouble() * s.width(),
                                (w->height() - s.height()) / 2 + o["en"].toArray().at(1).toDouble() * s.height());
                const QString g = o["geste"].toString();
                const auto ty = g == QLatin1String("appui") ? QEvent::MouseButtonPress : g == QLatin1String("lache") ? QEvent::MouseButtonRelease : QEvent::MouseMove;
                QMouseEvent e(ty, p, w->mapToGlobal(p), ty == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                              ty == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
                QApplication::sendEvent(w, &e);
                return o["ms"].toInt(60);
            }
            const QPointF a(o["x"].toDouble() * w->width(), w->height() / 2.0), b(o["vers"].toDouble(o["x"].toDouble()) * w->width(), a.y());
            for (const auto &[ty, p] : {std::pair(QEvent::MouseButtonPress, a), std::pair(QEvent::MouseMove, b), std::pair(QEvent::MouseButtonRelease, b)}) {
                QMouseEvent e(ty, p, w->mapToGlobal(p), ty == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                              ty == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
                QApplication::sendEvent(w, &e);
            }
            return o["ms"].toInt(120);
        }
        if (q == QLatin1String("dans")) { // fenêtre ouverte : bouton ou ligne de liste trouvés par leur texte, ou un nom à écrire
            QDialog *d = dialogue();
            if (o.contains("ecrire")) {
                if (auto *l = d ? d->findChild<QLineEdit *>() : nullptr)
                    l->setText(o["ecrire"].toString());
                else
                    erreur(QStringLiteral("pas de case où écrire"));
                return 150;
            }
            QTreeWidgetItem *it = nullptr;
            QAbstractButton *b = nullptr;
            placeDans(d, o["texte"].toString(), &it, &b);
            if (it)
                it->treeWidget()->setCurrentItem(it);
            else if (b)                     // après cette étape : le calcul d'une fenêtre peut garder la main
                QTimer::singleShot(0, b, [b] { b->click(); });
            else
                erreur(QStringLiteral("absent de la fenêtre : ") + o["texte"].toString());
            return 200;
        }
        if (q == QLatin1String("attendre")) { // calcul de l'IA ou suivi : jusqu'à ce que la fenêtre se ferme
            // "bouton" : ou jusqu'à ce que ce bouton apparaisse (la fenêtre du résultat, après celle du calcul)
            QTreeWidgetItem *it = nullptr;
            QAbstractButton *b = nullptr;
            if (dialogue() && o.contains("bouton"))
                placeDans(dialogue(), o["bouton"].toString(), &it, &b);
            if (o.contains("bouton") ? b != nullptr : !dialogue()) {
                m_attente = 0;
                return 400;
            }
            if (++m_attente > o["max"].toInt(400) * 2) {
                erreur(QStringLiteral("la fenêtre ne se ferme pas"));
                return 0;
            }
            --m_i;
            return 500;
        }
        if (q == QLatin1String("poser")) {
            poser(o);
            return 40;
        }
        if (q == QLatin1String("ouvrir_pour")) { // carte (puis ligne) fermée au-dessus d'un réglage : relevée fermée, ouverte d'un clic, relevée
            for (int n = 0; n < 2; ++n) {
                QWidget *w = nullptr;
                if (o.contains("bouton") || o.contains("bulle")) {
                    for (auto *b : m_panneau->widget()->findChildren<QAbstractButton *>())
                        if (o.contains("bouton") ? b->text() == o["bouton"].toString() : b->toolTip().startsWith(o["bulle"].toString()))
                            w = b;
                } else {
                    m_devoile = false;
                    w = reglage(o).champ;
                    m_devoile = true;
                }
                CarteProp *c = nullptr;
                LigneProp *l = nullptr;
                for (QWidget *p = w; p; p = p->parentWidget()) {
                    if (auto *x = dynamic_cast<CarteProp *>(p); x && !x->ouverte())
                        c = x;
                    if (auto *x = dynamic_cast<LigneProp *>(p); x && !x->ouverte())
                        l = x;
                }
                if (!c && !l)
                    break;
                QWidget *tete = (c ? static_cast<QWidget *>(c) : l)->layout()->itemAt(0)->widget();
                auto attendre = [](int ms) { QEventLoop b; QTimer::singleShot(ms, &b, &QEventLoop::quit); b.exec(); };
                m_panneau->ensureWidgetVisible(tete, 0, 30);
                attendre(80);
                QJsonObject r{{"cibles", o["cibles"]}, {"finesse", o["finesse"]}};
                const QString nom = o["nom"].toString() + QString::number(n);
                r["nom"] = QString(nom + 'a');
                const double e = m_f->devicePixelRatioF();
                const QRectF z(QPointF(tete->mapTo(m_f, QPoint(0, 0))) * e, QSizeF(tete->size()) * e);
                relever(r);
                QJsonObject res = m_releves[r["nom"].toString()].toObject(), cibles = res["cibles"].toObject();
                cibles["cible"] = QJsonArray{z.x(), z.y(), z.width(), z.height()};
                res["cibles"] = cibles;
                res[c ? "carte" : "ligne"] = c ? c->titre() : l->property("titre").toString();
                m_releves[r["nom"].toString()] = res;
                c ? c->clic() : l->clic();
                attendre(150);
                r["nom"] = QString(nom + 'b');
                relever(r);
            }
            return 100;
        }
        if (q == QLatin1String("voir")) { // panneau PROPRIÉTÉS défilé jusqu'à ce réglage
            if (o.contains("bulle")) {
                if (auto *b = parBulle(o["bulle"].toString()); b && m_panneau->isAncestorOf(b))
                    m_panneau->ensureWidgetVisible(b, 0, 60);
            } else if (const Reglage r = reglage(o); r.champ) {
                m_panneau->ensureWidgetVisible(r.champ, 0, o["marge"].toInt(40));
            }
            m_panneau->horizontalScrollBar()->setValue(0); // le début des lignes (cases, chronomètres) reste visible
            return 150;
        }
        if (q == QLatin1String("chrono")) {
            const Reglage r = reglage(o);
            const auto b = r.champ ? r.champ->findChildren<QToolButton *>() : QList<QToolButton *>();
            if (b.isEmpty() || b[0]->isChecked() != o["eteindre"].toBool())
                erreur(QStringLiteral("chronomètre absent ou déjà allumé : ") + o["champ"].toString());
            else
                b[0]->click();
            return 40;
        }
        if (q == QLatin1String("losange")) { // image clé ici
            const Reglage r = reglage(o);
            const auto b = r.champ ? r.champ->findChildren<QToolButton *>() : QList<QToolButton *>();
            if (b.size() < 5 || b[3]->isChecked())
                erreur(QStringLiteral("losange absent ou déjà posé : ") + o["champ"].toString());
            else
                b[3]->click();
            return 40;
        }
        if (q == QLatin1String("couleur")) { // ouvre la palette, y met la couleur, valide
            const Reglage r = reglage(o);
            QPointer<QAbstractButton> b = qobject_cast<QAbstractButton *>(r.champ);
            if (!b && r.champ) // couleur d'un effet : entre le chronomètre et le losange
                b = r.champ->findChild<QPushButton *>();
            if (o["voisin"].toBool() && r.champ) { // bouton à côté de la case (« Contour »)
                b = nullptr;
                for (auto *x : r.champ->parentWidget()->findChildren<QPushButton *>())
                    b = x;
            }
            if (!b) {
                erreur(QStringLiteral("bouton de couleur absent : ") + o["champ"].toString());
                return 0;
            }
            QTimer::singleShot(0, b, [b] { b->click(); });
            const QJsonObject photo = o["photo"].toObject();
            QTimer::singleShot(350, this, [this, c = QColor(o["valeur"].toString()), photo] {
                auto *d = qobject_cast<QColorDialog *>(QApplication::activeModalWidget());
                if (!d) {
                    erreur(QStringLiteral("palette non ouverte"));
                    return;
                }
                d->setCurrentColor(c);
                QCoreApplication::processEvents();
                if (!photo.isEmpty())
                    capturer(photo);
                d->accept();
            });
            return 700;
        }
        if (q == QLatin1String("valider")) {
            if (QDialog *d = dialogue())
                d->accept();
            else
                erreur(QStringLiteral("pas de fenêtre ouverte"));
            return 500;
        }
        if (q == QLatin1String("bord")) { // bord d'un calque tiré à la souris jusqu'au temps « a »
            const Calque *k = calque(o["calque"].toString());
            if (!k)
                return 0;
            const bool debut = o["cote"].toString() == QLatin1String("debut");
            const QPointF a = surLigne(*k, debut ? k->entree : k->sortie), b = surLigne(*k, o["a"].toDouble());
            const QString id = k->id;
            tirer(a, b);
            const Calque *n = m_doc->comp()->calque(id);
            if (!n || std::abs((debut ? n->entree : n->sortie) - o["a"].toDouble()) > 0.6 / m_doc->comp()->ips)
                erreur(QStringLiteral("bord mal placé : %1").arg(n ? (debut ? n->entree : n->sortie) : -1));
            return 80;
        }
        if (q == QLatin1String("glisser_barre")) { // la barre entière, décalée jusqu'à commencer en « a »
            const Calque *k = calque(o["calque"].toString());
            if (!k)
                return 0;
            const double m = std::max(k->entree, 0.0) + 0.5;
            const QString id = k->id;
            tirer(surLigne(*k, m), surLigne(*k, m + o["a"].toDouble() - k->entree));
            const Calque *n = m_doc->comp()->calque(id);
            if (!n || std::abs(n->entree - o["a"].toDouble()) > 0.6 / m_doc->comp()->ips)
                erreur(QStringLiteral("barre mal placée : %1").arg(n ? n->entree : -1));
            return 80;
        }
        if (q == QLatin1String("descendre")) { // calque glissé (par son nom) jusqu'en bas de la pile
            const Calque *k = calque(o["calque"].toString());
            if (!k)
                return 0;
            const QString id = k->id;
            const QPointF a(140, m_ligne->rectCalque(id).center().y());
            const QPointF b(140, m_ligne->rectCalque(m_doc->comp()->calques.last().id).bottom() + 4);
            tirer(a, b);
            if (m_doc->comp()->calques.last().id != id)
                erreur(QStringLiteral("calque pas descendu"));
            return 80;
        }
        if (q == QLatin1String("monter")) { // calque glissé (par son nom) en haut de la pile
            const Calque *k = calque(o["calque"].toString());
            if (!k)
                return 0;
            const QString id = k->id;
            if (o.contains("sous")) {       // juste sous un autre calque
                const Calque *s = calque(o["sous"].toString());
                if (!s)
                    return 0;
                const QString ids = s->id;
                tirer({140, m_ligne->rectCalque(id).center().y()}, {140, m_ligne->rectCalque(ids).bottom() - 1});
                const Composition *c = m_doc->comp();
                if (c->indice(id) != c->indice(ids) + 1)
                    erreur(QStringLiteral("calque mal placé"));
                return 80;
            }
            tirer({140, m_ligne->rectCalque(id).center().y()}, {140, m_ligne->rectCalque(m_doc->comp()->calques.first().id).top() + 2});
            if (m_doc->comp()->calques.first().id != id)
                erreur(QStringLiteral("calque pas monté"));
            return 80;
        }
        if (q == QLatin1String("vitesse")) { // clés d'une valeur choisies, puis menu Vitesse
            Calque *k = calque(o["calque"].toString());
            if (!k)
                return 0;
            const Propriete *p = trouverPropriete(*k, o["prop"].toString());
            if (!p || p->cles.isEmpty()) {
                erreur(QStringLiteral("pas d'images clés : ") + o["prop"].toString());
                return 0;
            }
            m_doc->clesChoisies.clear();
            const QJsonArray l = o["indices"].toArray();
            for (int i = 0; i < p->cles.size(); ++i)
                if (l.isEmpty() || l.contains(i))
                    m_doc->clesChoisies.append({k->id, o["prop"].toString(), i});
            emit m_doc->selectionChange();
            if (!o["montrer"].toBool()) {
                QAction *a = nullptr;
                ouvrirMenu({QStringLiteral("Animation"), QStringLiteral("Vitesse des images clés choisies"), o["nom"].toString()}, &a);
                if (a)
                    a->trigger();
            }
            return 80;
        }
        if (q == QLatin1String("importer")) {
            // un dessin SVG pose une question (image ou formes) : la suite y répond
            QTimer::singleShot(0, m_f, [f = m_f, n = o["fichier"].toString()] { f->importerFichiers({n}); });
            return 900;
        }
        if (q == QLatin1String("projet")) { // double-clic sur une ligne du panneau PROJET
            ArbreProjet *arbre = m_f->panneauProjet()->arbre();
            if (auto *it = arbre->element(o["nom"].toString())) {
                arbre->setCurrentItem(it);
                if (!o["choisir"].toBool()) {
                    emit arbre->itemDoubleClicked(it, 0);
                    m_ligne->toutVoir();
                }
                return 500;
            }
            erreur(QStringLiteral("absent de PROJET : ") + o["nom"].toString());
            return 0;
        }
        if (q == QLatin1String("ecrire")) { // nom en cours d'écriture (calque, ligne de PROJET), puis Entrée
            QLineEdit *l = m_ligne->findChild<QLineEdit *>("nom_calque");
            for (auto *x : m_f->panneauProjet()->arbre()->findChildren<QLineEdit *>())
                if (!l && x->isVisible())
                    l = x;
            if (!l) {
                erreur(QStringLiteral("aucun nom en cours d'écriture"));
                return 0;
            }
            l->setText(o["texte"].toString());
            if (!o["fin"].toBool(true))
                return 150;
            QKeyEvent e(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
            QApplication::sendEvent(l, &e);
            return 400;
        }
        if (q == QLatin1String("ranger")) { // ligne de PROJET glissée dans un dossier
            ArbreProjet *arbre = m_f->panneauProjet()->arbre();
            auto *it = arbre->element(o["nom"].toString()), *d = arbre->element(o["dossier"].toString());
            if (!it || !d)
                erreur(QStringLiteral("absent de PROJET : %1 ou %2").arg(o["nom"].toString(), o["dossier"].toString()));
            else
                arbre->ranger({it->data(0, ArbreProjet::RoleId).toString()}, d->data(0, ArbreProjet::RoleId).toString());
            return 300;
        }
        if (q == QLatin1String("remplacer")) { // fichier d'un élément de PROJET
            const auto *m = m_doc->projet.media(m_f->panneauProjet()->arbre()->element(o["nom"].toString())
                                                    ? m_f->panneauProjet()->arbre()->element(o["nom"].toString())->data(0, ArbreProjet::RoleId).toString() : QString());
            if (!m || !m_f->remplacerPar(QString(m->fichier), o["fichier"].toString()))
                erreur(QStringLiteral("fichier non remplacé : ") + o["nom"].toString());
            return 1500;
        }
        if (q == QLatin1String("tout_voir")) {
            m_ligne->toutVoir();
            return 150;
        }
        if (q == QLatin1String("enregistrer")) {
            if (!m_f->enregistrerSous(o["fichier"].toString()))
                erreur(QStringLiteral("projet non enregistré"));
            return 300;
        }
        if (q == QLatin1String("image")) { // image finale, en pleine qualité
            Rendu r;
            const QImage i = r.image(m_doc->projet, *m_doc->comp(), o["t"].toDouble(), o["echelle"].toDouble(0.5));
            QImage fond(i.size(), QImage::Format_RGB32);
            fond.fill(m_doc->comp()->fond.alpha() ? m_doc->comp()->fond : QColor(Qt::black));
            QPainter p(&fond);
            p.drawImage(0, 0, i);
            p.end();
            fond.save(m_sortie + '/' + o["nom"].toString() + ".jpg", "JPG", 90);
            return 10;
        }
        if (q == QLatin1String("capture")) {
            capturer(o);
            return 60;
        }
        if (q == QLatin1String("releve")) {
            relever(o);
            return 20;
        }
        if (q == QLatin1String("touche")) { // vraie touche : {"touches": "Ctrl+Y"} ; par les raccourcis, sinon à la fenêtre
            const QKeyCombination c = QKeySequence(o["touches"].toString())[0];
            QT_WARNING_PUSH
            QT_WARNING_DISABLE_DEPRECATED
            QApplication::setActiveWindow(m_f); // pour Qt seulement : ne prend pas le clavier de l'utilisateur
            QT_WARNING_POP
            const int avant = m_doc->historique.index();
            const double t = m_doc->temps();
            QWidget *cible = o["dans"].toString() == QLatin1String("vue") ? static_cast<QWidget *>(m_f->visionneuse()) : m_f;
            bool prise = cible == m_f && qt_sendShortcutOverrideEvent(m_f, 0, c.key(), c.keyboardModifiers());
            if (!prise) {
                QKeyEvent e(QEvent::KeyPress, c.key(), c.keyboardModifiers());
                QApplication::sendEvent(cible, &e);
                prise = e.isAccepted();
            }
            if (!prise)
                erreur(QStringLiteral("touche sans effet : %1 (fenêtre active : %2, menu ouvert : %3, dialogue : %4, annuler possible : %5)")
                           .arg(o["touches"].toString(), QApplication::activeWindow() ? QString::fromLatin1(QApplication::activeWindow()->metaObject()->className()) : QStringLiteral("aucune"),
                                QApplication::activePopupWidget() ? QStringLiteral("oui") : QStringLiteral("non"),
                                QApplication::activeModalWidget() ? QString::fromLatin1(QApplication::activeModalWidget()->metaObject()->className()) + QStringLiteral(" « ") + QApplication::activeModalWidget()->windowTitle() + QStringLiteral(" »") : QStringLiteral("non"))
                           .arg(m_doc->historique.canUndo()));
            if (o["change"].toBool() && m_doc->historique.index() == avant && m_doc->temps() == t)
                erreur(QStringLiteral("touche acceptée, mais rien ne change : ") + o["touches"].toString());
            return o["ms"].toInt(200);
        }
        if (q == QLatin1String("vue")) { // souris dans l'image : "geste" clic, molette ou glisser (Alt) ; places de 0 à 1
            QWidget *w = m_f->visionneuse();
            w->setProperty("sans_souris", true); // la vraie souris est ailleurs : pas de pointillé vers elle
            const QRectF cc = m_f->visionneuse()->cadreComposition();
            const double z = m_doc->comp() ? cc.width() / m_doc->comp()->largeur : 1;
            const bool compo = o["compo"].toBool(); // places en pixels de la composition
            auto pt = [&](const QJsonArray &a) {
                const QPointF p(a.at(0).toDouble(), a.at(1).toDouble());
                return compo ? cc.topLeft() + p * z : QPointF(p.x() * w->width(), p.y() * w->height());
            };
            const QString g = o["geste"].toString();
            const QPointF a = pt(o["en"].toArray()), b = o.contains("vers") ? pt(o["vers"].toArray()) : a;
            const Qt::KeyboardModifiers m = modificateurs(o);
            if (g == QLatin1String("molette")) {
                QWheelEvent e(a, w->mapToGlobal(a), {}, QPoint(0, o["crans"].toInt(1) > 0 ? 120 : -120), Qt::NoButton, m, Qt::NoScrollPhase, false);
                QApplication::sendEvent(w, &e);
            } else {
                auto envoyer = [&](QEvent::Type ty, const QPointF &p) {
                    QMouseEvent e(ty, p, w->mapToGlobal(p), ty == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                                  ty == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, m);
                    QApplication::sendEvent(w, &e);
                };
                // « appui », « bouge », « lache » : un geste en plusieurs étapes, pour en relever chaque moment
                if (g == QLatin1String("double"))
                    envoyer(QEvent::MouseButtonDblClick, a);
                else if (g != QLatin1String("bouge") && g != QLatin1String("lache"))
                    envoyer(QEvent::MouseButtonPress, a);
                if (a != b || g == QLatin1String("bouge"))
                    envoyer(QEvent::MouseMove, b);
                if (g != QLatin1String("appui") && g != QLatin1String("bouge"))
                    envoyer(QEvent::MouseButtonRelease, b);
            }
            return o["ms"].toInt(60);
        }
        if (q == QLatin1String("ligne")) { // souris dans la ligne de temps, mêmes gestes ; places : voir placeLigne
            QWidget *w = m_ligne->viewport();
            const QString g = o["geste"].toString(QStringLiteral("clic"));
            const QPointF p = placeLigne(o);
            const Qt::KeyboardModifiers m = modificateurs(o);
            auto envoyer = [&](QEvent::Type ty) {
                QMouseEvent e(ty, p, w->mapToGlobal(p), ty == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                              ty == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, m);
                QApplication::sendEvent(w, &e);
            };
            if (g == QLatin1String("clic") || g == QLatin1String("appui"))
                envoyer(QEvent::MouseButtonPress);
            if (g == QLatin1String("double"))
                envoyer(QEvent::MouseButtonDblClick);
            if (g == QLatin1String("bouge"))
                envoyer(QEvent::MouseMove);
            if (g != QLatin1String("appui") && g != QLatin1String("bouge"))
                envoyer(QEvent::MouseButtonRelease);
            return o["ms"].toInt(80);
        }
        if (q == QLatin1String("panneau")) { // panneau détaché, rangé, fermé, remontré ou agrandi
            auto *d = m_f->findChild<QDockWidget *>(o["nom"].toString());
            const QString a = o["action"].toString();
            if (!d) {
                erreur(QStringLiteral("panneau inconnu : ") + o["nom"].toString());
            } else if (a == QLatin1String("detacher")) {
                const QJsonArray r = o["place"].toArray();
                d->setFloating(true);
                d->resize(r.at(2).toInt(), r.at(3).toInt());
                d->move(m_f->mapToGlobal(QPoint(r.at(0).toInt(), r.at(1).toInt())));
            } else if (a == QLatin1String("ranger")) {
                const QString z = o["zone"].toString();
                d->setFloating(false);
                m_f->addDockWidget(z == QLatin1String("gauche") ? Qt::LeftDockWidgetArea : z == QLatin1String("droite") ? Qt::RightDockWidgetArea
                                                                                                                      : Qt::BottomDockWidgetArea, d);
                d->show();
            } else if (a == QLatin1String("taille")) {
                m_f->resizeDocks({d}, {o["valeur"].toInt()}, o["haut"].toBool() ? Qt::Vertical : Qt::Horizontal);
            } else {
                d->setVisible(a == QLatin1String("montrer"));
            }
            return o["ms"].toInt(250);
        }
        if (q == QLatin1String("liste")) { // liste déroulante de la fenêtre, trouvée par sa bulle d'aide
            if (auto *c = listeParBulle(o["bulle"].toString()))
                c->setCurrentIndex(std::max(0, c->findText(o["valeur"].toString())));
            return 300;
        }
        if (q == QLatin1String("palette")) { // couleur d'une fenêtre de réglages (« Fond »), choisie dans la palette
            const Reglage r = reglage(o);
            QPointer<QAbstractButton> b = qobject_cast<QAbstractButton *>(r.champ);
            if (o["voisin"].toBool() && r.champ) // couleur à côté d'une case (« Contour »)
                b = r.champ->parentWidget()->findChild<QPushButton *>();
            if (!b && r.champ)              // couleur à côté d'une liste (dégradé)
                b = r.champ->findChild<QPushButton *>();
            if (b)
                QTimer::singleShot(0, b, [b] { b->click(); });
            else
                erreur(QStringLiteral("pas un bouton : ") + o["champ"].toString());
            return 500;
        }
        if (q == QLatin1String("teinte")) { // dans la palette ouverte
            if (auto *d = qobject_cast<QColorDialog *>(QApplication::activeModalWidget()))
                d->setCurrentColor(QColor(o["valeur"].toString()));
            else
                erreur(QStringLiteral("palette non ouverte"));
            return 200;
        }
        if (q == QLatin1String("bouton")) { // bouton du panneau PROPRIÉTÉS, par son texte
            for (auto *b : m_panneau->widget()->findChildren<QPushButton *>())
                if (b->text() == o["nom"].toString()) {
                    m_panneau->ensureWidgetVisible(b, 0, 40);
                    m_panneau->horizontalScrollBar()->setValue(0);
                    if (!o["voir"].toBool())
                        b->click();
                    return o["ms"].toInt(250);
                }
            erreur(QStringLiteral("bouton absent : ") + o["nom"].toString());
            return 0;
        }
        if (q == QLatin1String("cliquer")) { // bouton de la fenêtre, trouvé par le début de sa bulle d'aide
            if (auto *b = parBulle(o["bulle"].toString()))
                b->click();
            return o["ms"].toInt(150);
        }
        erreur(QStringLiteral("commande inconnue : ") + q);
        return 0;
    }

    static Qt::KeyboardModifiers modificateurs(const QJsonObject &o)
    {
        Qt::KeyboardModifiers m;
        m.setFlag(Qt::AltModifier, o["alt"].toBool());
        m.setFlag(Qt::ShiftModifier, o["maj"].toBool());
        m.setFlag(Qt::ControlModifier, o["ctrl"].toBool());
        return m;
    }

    // ligne de temps : « t » (secondes) ou « x » (pixels) ; « calque » (et « prop » : la ligne d'une valeur), sinon la règle ;
    // « dy » : décalage en lignes ; « bas » : le bas de la règle (bords de la zone de travail)
    QPointF placeLigne(const QJsonObject &o)
    {
        const double x = o.contains("t") ? m_ligne->xTemps(o["t"].toDouble()) : o["x"].toDouble();
        double y = o["bas"].toBool() ? m_ligne->basRegle() - 4 : m_ligne->basRegle() * 0.35;
        if (o.contains("calque"))
            if (const Calque *k = calque(o["calque"].toString())) {
                const QRectF r = m_ligne->rectCalque(k->id, o["prop"].toString());
                if (r.isEmpty())
                    erreur(QStringLiteral("ligne fermée : %1 %2").arg(o["calque"].toString(), o["prop"].toString()));
                y = r.center().y() + o["dy"].toDouble() * r.height();
            }
        return {x, y};
    }

    QComboBox *listeParBulle(const QString &debut)
    {
        for (auto *b : m_f->findChildren<QComboBox *>())
            if (b->isVisible() && ((!b->toolTip().isEmpty() && b->toolTip().startsWith(debut)) || b->findText(debut) >= 0))
                return b; // par sa bulle, ou par un de ses choix
        erreur(QStringLiteral("liste introuvable : ") + debut);
        return nullptr;
    }

    void tirer(const QPointF &a, const QPointF &b)
    {
        QWidget *w = m_ligne->viewport();
        for (int i = 0; i <= 11; ++i) {
            const QPointF p = i > 10 ? b : a + (b - a) * (i / 10.0);
            const QEvent::Type ty = i == 0 ? QEvent::MouseButtonPress : i > 10 ? QEvent::MouseButtonRelease : QEvent::MouseMove;
            QMouseEvent e(ty, p, w->mapToGlobal(p), ty == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                          ty == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(w, &e);
        }
    }

    // bouton ou ligne d'une liste d'une fenêtre ouverte : sa place dans la fenêtre
    QRectF placeDans(QDialog *d, const QString &texte, QTreeWidgetItem **ligne = nullptr, QAbstractButton **bouton = nullptr)
    {
        if (!d)
            return {};
        for (auto *b : d->findChildren<QAbstractButton *>())
            if (b->isVisible() && b->text() == texte) {
                if (bouton)
                    *bouton = b;
                return QRectF(QPointF(b->mapTo(d, QPoint(0, 0))), QSizeF(b->size()));
            }
        for (auto *a : d->findChildren<QTreeWidget *>())
            for (QTreeWidgetItem *it : a->findItems(texte, Qt::MatchExactly | Qt::MatchRecursive)) {
                a->scrollToItem(it, QAbstractItemView::PositionAtCenter);
                if (ligne)
                    *ligne = it;
                return QRectF(a->visualItemRect(it) & a->viewport()->rect()).translated(a->viewport()->mapTo(d, QPoint(0, 0)));
            }
        return {};
    }

    QAbstractButton *parBulle(const QString &debut)
    {
        QDialog *d = dialogue();                   // une fenêtre ouverte : ses boutons d'abord
        for (QWidget *w : {static_cast<QWidget *>(d), static_cast<QWidget *>(m_f)})
            if (w)
                for (auto *b : w->findChildren<QAbstractButton *>())
                    if (b->isVisible() && b->toolTip().startsWith(debut)) {
                        if (m_panneau->isAncestorOf(b)) {
                            m_panneau->ensureWidgetVisible(b, 0, 40);
                            m_panneau->horizontalScrollBar()->setValue(0);
                        }
                        return b;
                    }
        erreur(QStringLiteral("bouton introuvable : ") + debut);
        return nullptr;
    }

    // --- tutoriels en vidéo : image nue de la fenêtre (avec la fenêtre de réglages ouverte), menus à part, et place de
    // chaque élément à montrer, en pixels de l'image ; le montage (outils/formation/film.py) dessine curseur et surbrillance
    void relever(const QJsonObject &o)
    {
        const QString nom = o["nom"].toString();
        QVector<Menu> menus;
        QAction *fin = nullptr;
        if (o.contains("menu"))
            m_sansLimite = true, menus = ouvrirMenu(o["menu"].toArray(), &fin), m_sansLimite = false;
        QCoreApplication::processEvents();
        const double e = m_f->devicePixelRatioF(), fin2 = e * o["finesse"].toDouble(1);
        auto photo = [fin2](QWidget *w) {
            QPixmap x((QSizeF(w->size()) * fin2).toSize());
            x.setDevicePixelRatio(fin2);
            x.fill(Qt::black);
            w->render(&x);
            return x;
        };
        QPixmap pm = photo(m_f);
        auto json = [e](const QRectF &r) { return QJsonArray{r.x() * e, r.y() * e, r.width() * e, r.height() * e}; };
        QJsonObject res{{"image", nom + ".png"}};
        QPointF decal;
        // panneaux détachés : fenêtres à part, posées à leur place avec une barre de titre
        QJsonObject flottants;
        for (auto *p : m_f->findChildren<QDockWidget *>())
            if (p->isFloating() && p->isVisible()) {
                constexpr int bt = 28;
                const QRectF r(QPointF(m_f->mapFromGlobal(p->pos())), QSizeF(p->width(), p->height() + bt));
                QPainter pt(&pm);
                pt.fillRect(r, p->palette().color(QPalette::Window).darker(125));
                pt.setPen(p->palette().color(QPalette::WindowText));
                pt.drawText(QRectF(r.x() + 10, r.y(), r.width() - 20, bt), Qt::AlignVCenter | Qt::AlignLeft, p->windowTitle());
                pt.drawPixmap(r.topLeft() + QPointF(0, bt), photo(p));
                pt.setPen(QPen(QColor(150, 150, 150), 1.5));
                pt.drawRect(r);
                flottants[p->objectName()] = json(r);
            }
        if (!flottants.isEmpty())
            res["flottants"] = flottants;
        if (const Composition *c = m_doc->comp()) {
            res["compo"] = json(m_f->visionneuse()->cadreComposition().translated(m_f->visionneuse()->mapTo(m_f, QPointF(0, 0))));
            res["taille"] = QJsonArray{c->largeur, c->hauteur};
            QWidget *vp = m_ligne->viewport();
            const QPointF o0 = vp->mapTo(m_f, QPointF(0, 0));
            res["regle"] = QJsonObject{{"x0", (o0.x() + m_ligne->xTemps(0)) * e}, {"seconde", (m_ligne->xTemps(1) - m_ligne->xTemps(0)) * e},
                                       {"haut", o0.y() * e}, {"bas", (o0.y() + m_ligne->basRegle()) * e}, {"gauche", o0.x() * e}, {"unite", e},
                                       {"droite", (o0.x() + vp->width()) * e}, {"temps", m_doc->temps()}};
            QJsonObject lignes;
            for (const Calque &k : c->calques) {
                Calque copie = k;
                QStringList props{QString()};
                for (Propriete *pr : copie.toutesProprietes())
                    props << pr->id;
                props << cheminsAnimables(k);   // effets, masques, animations du texte
                for (const QString &pr : std::as_const(props))
                    if (const QRectF r = m_ligne->rectCalque(k.id, pr); !r.isEmpty() && !lignes.contains(k.nom + '/' + pr))
                        lignes[k.nom + '/' + pr] = json(r.translated(o0));
            }
            res["lignes"] = lignes;
        }
        QDialog *d = dialogue();
        if (d) { // au milieu, avec une barre de titre
            const int bt = 30;
            const QRectF cadre(std::round((m_f->width() - d->width()) / 2.0), std::max(4.0, std::round((m_f->height() - d->height() - bt) / 2.0)),
                               d->width(), d->height() + bt);
            decal = cadre.topLeft() + QPointF(0, bt);
            QPainter p(&pm);
            p.fillRect(cadre, d->palette().color(QPalette::Window).darker(125));
            p.setPen(d->palette().color(QPalette::WindowText));
            p.drawText(QRectF(cadre.x() + 10, cadre.y(), cadre.width() - 20, bt), Qt::AlignVCenter | Qt::AlignLeft, d->windowTitle());
            p.drawPixmap(decal, photo(d));
            p.setPen(QPen(QColor(130, 130, 130), 1));
            p.drawRect(cadre);
            res["dialogue"] = json(cadre);
        }
        if (!pm.save(m_sortie + '/' + nom + ".png", "PNG", 85))
            erreur(QStringLiteral("image non écrite : ") + nom);
        if (!menus.isEmpty()) {
            const QString premier = o["menu"].toArray().at(0).toString();
            if (premier == QLatin1String(DROIT)) {
                res["titre_menu"] = json(m_cibleDroit);
                res["clic_droit"] = json(QRectF(m_placeDroit, QSizeF(1, 1)));
            }
            for (QAction *a : m_f->menuBar()->actions())
                if (sansEt(a->text()) == premier)
                    res["titre_menu"] = json(QRectF(m_f->menuBar()->actionGeometry(a)).translated(m_f->menuBar()->mapTo(m_f, QPoint(0, 0))));
            for (auto *b : m_panneau->widget()->findChildren<QPushButton *>()) // menu d'un bouton de PROPRIÉTÉS
                if (premier == QLatin1Char('[') + b->text() + QLatin1Char(']'))
                    res["titre_menu"] = json(QRectF(QPointF(b->mapTo(m_f, QPoint(0, 0))), QSizeF(b->size())));
            QJsonArray l;
            for (int i = 0; i < menus.size(); ++i) {
                const QString f = QStringLiteral("%1-menu%2.png").arg(nom).arg(i);
                photo(menus[i].menu).save(m_sortie + '/' + f);
                l.append(QJsonObject{{"image", f}, {"cadre", json(QRectF(QRect(menus[i].place, menus[i].menu->size())))},
                                     {"choisi", json(QRectF(menus[i].menu->actionGeometry(menus[i].choisi)).translated(menus[i].place))}});
            }
            res["menus"] = l;
        }
        QJsonObject cibles;
        const QJsonObject voulues = o["cibles"].toObject();
        for (auto it = voulues.begin(); it != voulues.end(); ++it) {
            const QJsonObject m = it.value().toObject();
            const QString q = m["quoi"].toString(QStringLiteral("reglage"));
            auto de = [](QWidget *w, QWidget *base) { return QRectF(QPointF(w->mapTo(base, QPoint(0, 0))), QSizeF(w->size())); };
            QRectF r;
            if (q == QLatin1String("ok") && d) {
                if (auto *b = d->findChild<QDialogButtonBox *>())
                    r = de(b->button(QDialogButtonBox::Ok), d).translated(decal);
            } else if (q == QLatin1String("bulle")) {
                if (auto *b = parBulle(m["bulle"].toString()))
                    r = d && b->window() == d ? de(b, d).translated(decal) : de(b, m_f);
            } else if (q == QLatin1String("dans") && d) {
                r = placeDans(d, m["texte"].toString()).translated(decal);
            } else if (q == QLatin1String("objet") && d) {
                if (auto *w = d->findChild<QWidget *>(m["nom"].toString()))
                    r = de(w, d).translated(decal);
            } else if (q == QLatin1String("liste")) {
                if (auto *b = listeParBulle(m["bulle"].toString()))
                    r = de(b, m_f);
            } else if (q == QLatin1String("barre_outils")) {
                r = de(m_f->findChild<QToolBar *>(QStringLiteral("barre_principale")), m_f);
            } else if (q == QLatin1String("jauges")) {
                r = de(m_f->statusBar(), m_f);
            } else if (q == QLatin1String("etat")) { // message en bas de la fenêtre
                r = de(m_f->statusBar(), m_f);
                r.setWidth(std::min(r.width(), 330.0));
            } else if (q == QLatin1String("projet")) { // une ligne du panneau PROJET
                const ArbreProjet *l = m_f->panneauProjet()->arbre();
                if (auto *it = l->element(m["nom"].toString()))
                    r = QRectF(l->visualItemRect(it) & l->viewport()->rect()).translated(l->viewport()->mapTo(m_f, QPoint(0, 0)));
            } else if (q == QLatin1String("reglage") && m["groupe"].toString().isEmpty() && d) {
                r = place(m, d).translated(decal);
            } else {
                r = place(m, m_f);
            }
            if (r.isEmpty())
                erreur(QStringLiteral("place introuvable : ") + it.key());
            cibles[it.key()] = json(r);
        }
        res["cibles"] = cibles;
        m_releves[nom] = res;
    }

    // --- images
    static void pastille(QPainter &p, QPointF c, const QString &n)
    {
        p.setPen(QPen(Qt::white, 1.5));
        p.setBrush(REPERE);
        p.drawEllipse(c, 10, 10);
        QFont f = p.font();
        f.setPixelSize(n.size() > 1 ? 11 : 13);
        f.setBold(true);
        p.setFont(f);
        p.drawText(QRectF(c.x() - 10, c.y() - 10, 20, 20), Qt::AlignCenter, n);
    }

    // où se trouve une marque dans l'image de « base »
    QRectF place(const QJsonObject &m, QWidget *base)
    {
        auto de = [base](QWidget *w) { return QRectF(QPointF(w->mapTo(base, QPoint(0, 0))), QSizeF(w->size())); };
        const QString q = m["quoi"].toString(QStringLiteral("reglage"));
        if (q == QLatin1String("reglage")) {
            const Reglage r = reglage(m);
            if (!r.champ)
                return {};
            if (m["chrono"].toBool())
                if (const auto b = r.champ->findChildren<QToolButton *>(); !b.isEmpty())
                    return de(b[0]);
            if (m["losange"].toBool())
                if (const auto b = r.champ->findChildren<QToolButton *>(); b.size() >= 5)
                    return de(b[3]);
            if (m["voisin"].toBool())
                if (auto *b = r.champ->parentWidget()->findChild<QPushButton *>())
                    return de(b);
            QRectF z = de(r.champ);
            if (r.etiquette)
                z |= de(r.etiquette);
            return z;
        }
        if (q == QLatin1String("dock")) {
            if (auto *d = m_f->findChild<QDockWidget *>(m["nom"].toString()))
                return de(d);
        } else if (q == QLatin1String("vue")) {
            return de(m_f->visionneuse());
        } else if (q == QLatin1String("code_temps")) {
            return de(m_f->findChild<QLabel *>(QStringLiteral("code_temps")));
        } else if (q == QLatin1String("tete")) {
            const QPoint o = m_ligne->viewport()->mapTo(base, QPoint(0, 0));
            return QRectF(o.x() + m_ligne->xTemps(m_doc->temps()) - 9, o.y() + 2, 18, 24);
        } else if (q == QLatin1String("calque") || q == QLatin1String("barre")) {
            if (const Calque *k = calque(m["nom"].toString())) {
                QRectF r = m_ligne->rectCalque(k->id);
                if (q == QLatin1String("barre")) {
                    r.setLeft(m_ligne->xTemps(k->entree));
                    r.setRight(std::min(m_ligne->xTemps(k->sortie), double(m_ligne->viewport()->width() - 4)));
                }
                return r.translated(m_ligne->viewport()->mapTo(base, QPoint(0, 0)));
            }
        } else if (q == QLatin1String("bouton")) {
            for (auto *b : m_panneau->widget()->findChildren<QPushButton *>())
                if (b->text() == m["nom"].toString())
                    return de(b);
        }
        erreur(QStringLiteral("marque introuvable : ") + q + ' ' + m["nom"].toString());
        return {};
    }

    // "sujet" : "fenetre", "groupe" (un cadre du panneau, entier), "dialogue", "vue", "ligne" ; "menu" : chemin montré ;
    // "marques" : [{quoi…, "n"}] ; "zone" : marques à garder (rognage) ; "marge"
    void capturer(const QJsonObject &o)
    {
        const QString s = o["sujet"].toString(QStringLiteral("fenetre"));
        QVector<Menu> menus;
        QAction *fin = nullptr;
        if (o.contains("menu")) {
            menus = ouvrirMenu(o["menu"].toArray(), &fin); // fait défiler le panneau
            QCoreApplication::processEvents();
            menus = ouvrirMenu(o["menu"].toArray(), &fin); // à la bonne place
        }
        QWidget *base = m_f;
        if (s == QLatin1String("groupe"))
            base = reglage(o).cadre;
        else if (s == QLatin1String("dialogue"))
            base = dialogue();
        else if (s == QLatin1String("vue"))
            base = m_f->visionneuse();
        else if (s == QLatin1String("ligne"))
            base = m_ligne;
        if (!base) {
            erreur(QStringLiteral("rien à photographier : ") + s);
            return;
        }
        if (o["voir"].isObject()) // faire défiler le panneau jusqu'à ce réglage
            if (const Reglage r = reglage(o["voir"].toObject()); r.champ)
                m_panneau->ensureWidgetVisible(r.champ, 0, 120);
        QCoreApplication::processEvents();
        QPixmap pm = base->grab();
        // cadre de réglages numérotés : une marge à gauche reçoit les numéros (ils ne cachent pas les noms)
        bool numeros = false;
        for (const QJsonValue &v : o["marques"].toArray())
            numeros |= !v.toObject()["n"].toString().isEmpty();
        const int marge = numeros && !o.contains("zone") && (s == QLatin1String("groupe") || s == QLatin1String("dialogue")) ? 28 : 0;
        if (marge) {
            const double e = pm.devicePixelRatio();
            QPixmap large(pm.width() + qRound(marge * e), pm.height());
            large.setDevicePixelRatio(e);
            large.fill(base->palette().color(QPalette::Window));
            QPainter q(&large);
            q.drawPixmap(marge, 0, pm);
            q.end();
            pm = large;
        }
        QPainter p(&pm);
        p.translate(marge, 0);
        p.setRenderHint(QPainter::Antialiasing);
        auto cadre = [&p](const QRectF &r) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QColor(255, 255, 255, 170), 3.6));
            p.drawRoundedRect(r, 5, 5);
            p.setPen(QPen(REPERE, 2.2));
            p.drawRoundedRect(r, 5, 5);
        };
        QRectF zoneMenus;
        for (const Menu &m : menus) {
            p.drawPixmap(m.place, m.menu->grab());
            p.setPen(QPen(QColor(120, 120, 120), 1));
            p.setBrush(Qt::NoBrush);
            p.drawRect(QRect(m.place, m.menu->size()));
            zoneMenus |= QRectF(QRect(m.place, m.menu->size()));
        }
        for (const Menu &m : menus)
            cadre(QRectF(m.menu->actionGeometry(m.choisi)).translated(m.place).adjusted(2, 0, -2, 0));
        const QRectF tout = QRectF(base->rect()).adjusted(2, 2, -2, -2);
        QVector<QPair<QRectF, QString>> l;
        for (const QJsonValue &v : o["marques"].toArray()) {
            const QRectF r = place(v.toObject(), base).adjusted(-3, -2, 3, 2) & tout;
            cadre(r);
            l.append({r, v.toObject()["n"].toString()});
        }
        for (const auto &[r, n] : l)
            if (!n.isEmpty())
                pastille(p, {marge ? -marge / 2.0 : std::max(11.0, r.left()),
                             std::clamp(r.top() + std::min(10.0, r.height() / 2), 11.0, base->height() - 11.0)}, n);
        p.end();
        QRectF z;
        for (const QJsonValue &v : o["zone"].toArray())
            z |= place(v.toObject(), base);
        if (o["zone_menu"].toBool())
            z |= zoneMenus | (o["menu"].toArray().at(0).toString().startsWith('[')
                                  ? zoneMenus : QRectF(0, 0, zoneMenus.right(), m_f->menuBar()->height()));
        if (!z.isEmpty()) {
            const double mg = o["marge"].toDouble(12), e = pm.devicePixelRatio();
            const QRectF k = z.adjusted(-mg, -mg, mg, mg) & QRectF(base->rect());
            pm = pm.copy(QRectF(k.topLeft() * e, k.size() * e).toAlignedRect());
        }
        const QString f = m_sortie + '/' + o["nom"].toString() + ".png";
        if (!pm.save(f))
            erreur(QStringLiteral("image non écrite : ") + f);
    }

    Fenetre *m_f;
    Document *m_doc;
    LigneTemps *m_ligne;
    bool m_devoile = true; // reglage() ouvre la carte du réglage
    PanneauProprietes *m_panneau;
    QString m_sortie;
    QJsonArray m_etapes;
    QJsonObject m_releves;
    qsizetype m_i = 0;
    int m_attente = 0;         // demi-secondes passées à attendre une fenêtre
    int m_erreurs = 0;
};

// noms affichés des effets et de leurs réglages, pour le texte des tutoriels
void catalogue(const QString &fichier)
{
    auto tr = [](const char *s) { return QCoreApplication::translate("motion", s); };
    QJsonObject tout;
    for (const QVector<DescriptionEffet> &liste : {QVector<DescriptionEffet>(catalogueEffets()), QVector<DescriptionEffet>(effetsParticules())})
        for (const DescriptionEffet &e : liste) {
            QJsonArray params;
            for (const DescriptionParam &p : e.params) {
                QJsonArray d, ch;
                for (double x : p.defaut)
                    d.append(x);
                for (const char *c : p.choix)
                    ch.append(tr(c));
                params.append(QJsonObject{{"id", p.id}, {"nom", tr(p.nom)}, {"defaut", d}, {"couleur", p.couleur},
                                          {"choix", ch}, {"min", p.min}, {"max", p.max}});
            }
            tout[e.type] = QJsonObject{{"nom", tr(e.nom)}, {"famille", tr(e.famille)}, {"params", params}};
        }
    QFile f(fichier);
    if (f.open(QIODevice::WriteOnly))
        f.write(QJsonDocument(tout).toJson());
}

} // namespace

bool demande()
{
    return qEnvironmentVariableIsSet("PIXANE_TUTO") && qEnvironmentVariableIsSet("PIXANE_TUTO_SORTIE")
           && !qEnvironmentVariableIsEmpty("PIXANE_REGLAGES");
}

void preparer(Fenetre *f)
{
    f->setAttribute(Qt::WA_ShowWithoutActivating);
}

void jouer(Fenetre *f)
{
    if (const QString c = qEnvironmentVariable("PIXANE_TUTO_CATALOGUE"); !c.isEmpty())
        catalogue(c);
    auto *j = new Joueur(f, qEnvironmentVariable("PIXANE_TUTO"), qEnvironmentVariable("PIXANE_TUTO_SORTIE"));
    QTimer::singleShot(1500, j, [j] { j->suivante(); });
}

} // namespace tutoscaptures
