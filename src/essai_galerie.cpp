// Essai de la galerie (PIXANE_ESSAI_GALERIE=<dossier>) : vignettes, recherche, favoris, chaque entrée posée sur chaque
// genre de calque puis annulée et refaite, préréglage gardé, fichier illisible, script.
#include "document.h"
#include "fenetre.h"
#include "galerie.h"


#include <QApplication>
#include <QDeadlineTimer>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QInputDialog>
#include <QJsonDocument>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QTimer>

#include <cstdio>

using namespace motion;

int Fenetre::essaiGalerie(const QString &dossier)
{
    int erreurs = 0;
    QDir().mkpath(dossier);
    QFile sortie(QDir(dossier).filePath(QStringLiteral("galerie.txt")));
    (void)sortie.open(QIODevice::WriteOnly);
    auto verifier = [&](bool ok, const QString &q) {
        erreurs += !ok;
        sortie.write(((ok ? QStringLiteral("ok     ") : QStringLiteral("ÉCHEC  ")) + q + QLatin1Char('\n')).toUtf8());
        sortie.flush();
    };
    auto etat = [&] { return QJsonDocument(m_doc->projet.versJson()).toJson(QJsonDocument::Compact); };
    // ---- la fenêtre : tout est dessiné, la recherche trouve sans accents, favoris gardés
    if (!m_doc->comp())
        m_doc->nouveauProjet();
    nouveauCalque(int(Genre::Texte));
    {
        for (QDeadlineTimer t(3000); !t.hasExpired();)   // démarrage fini
            QApplication::processEvents(QEventLoop::AllEvents, 20);
        Galerie g(m_doc, this);
        g.show();
        auto *liste = g.findChildren<QListWidget *>().at(1), *familles = g.findChildren<QListWidget *>().at(0);
        if (liste->viewMode() != QListView::IconMode)
            std::swap(liste, familles);
        familles->setCurrentRow(0);
        const int tout = g.nombreMontre();
        verifier(tout >= 160, QStringLiteral("%1 effets et préréglages montrés").arg(tout));
        QElapsedTimer ch;
        ch.start();
        qint64 pire = 0;
        for (int i = 0; i < liste->count() && ch.elapsed() < 90000; i += 12) {      // toutes les vignettes, page par page
            liste->scrollToItem(liste->item(std::min(i + 11, liste->count() - 1)));
            const int but = std::min(liste->count(), i + 12);
            QElapsedTimer page;
            page.start();
            while (g.vignettesPretes() < but && page.elapsed() < 8000) {
                QElapsedTimer un;
                un.start();
                QApplication::processEvents(QEventLoop::AllEvents, 20);
                pire = std::max(pire, un.elapsed());
                if (un.elapsed() > 200)
                    verifier(true, QStringLiteral("tour de %1 ms, page %2, à %3 ms").arg(un.elapsed()).arg(i).arg(ch.elapsed()));
            }
            if (i == 0 || i == 24 || i == 60 || i == 72)
                g.grab().save(QDir(dossier).filePath(QStringLiteral("galerie-%1.png").arg(i)));
        }
        verifier(g.vignettesPretes() == tout, QStringLiteral("vignettes dessinées : %1 sur %2 en %3 s").arg(g.vignettesPretes()).arg(tout).arg(ch.elapsed() / 1000.0));
        verifier(pire < 700, QStringLiteral("la fenêtre répond toujours (au pire %1 ms ; image la plus lente : %2)").arg(pire).arg(g.plusLente()));
        g.chercher(QStringLiteral("neon"));
        verifier(g.nombreMontre() >= 2, QStringLiteral("« neon » trouve néon (%1)").arg(g.nombreMontre()));
        g.chercher(QStringLiteral("zzzz"));
        verifier(g.nombreMontre() == 0, QStringLiteral("recherche sans résultat"));
        for (QPushButton *b : g.findChildren<QPushButton *>())
            if (b->isDefault())
                verifier(!b->isEnabled(), QStringLiteral("rien de trouvé : « Poser » éteint"));
        g.chercher(QString());
    }
    // ---- chaque entrée, sur chaque genre de calque : posée, annulée, refaite
    Galerie g(m_doc, this);
    QStringList ids;
    for (QListWidget *l : g.findChildren<QListWidget *>())
        if (l->viewMode() == QListView::IconMode)
            for (int i = 0; i < l->count(); ++i)
                ids << l->item(i)->data(Qt::UserRole + 1).toString();
    const QVector<Genre> genres = {Genre::Texte, Genre::Forme, Genre::Couleur, Genre::Ajustement, Genre::Nul, Genre::Camera, Genre::Lumiere, Genre::Dessin};
    int poses = 0, refus = 0, faux = 0;
    for (Genre genre : genres) {
        nouveauCalque(int(genre));
        const QString k = m_doc->choisi();
        for (int n = 0; n < ids.size(); ++n) {
            if (genre != Genre::Texte && n % 6 != int(genre) % 6)      // tout sur un texte, une partie sur les autres
                continue;
            const QString &id = ids[n];
            m_doc->choisir(k);
            m_doc->allerA((poses % 5) * 2.4);
            const QByteArray avant = etat();
            QString raison;
            QElapsedTimer un;
            un.start();
            const bool pose = g.poser(id, &raison);
            const qint64 msPose = un.elapsed();
            if (msPose > 250)
                verifier(msPose < 1000, QStringLiteral("%1 posé en %2 ms").arg(id).arg(msPose));
            if (!pose) {
                ++refus;
                if (raison.isEmpty() || etat() != avant)
                    ++faux;
                continue;
            }
            ++poses;
            const QByteArray apres = etat();
            if (poses % 7 == 0)
                m_doc->rendu.image(m_doc->projet, *m_doc->comp(), m_doc->temps(), 0.1);
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);   // les panneaux remplacés (pas de boucle principale ici)
            un.restart();
            m_doc->historique.undo();
            if (un.elapsed() > 400)
                verifier(un.elapsed() < 1000, QStringLiteral("%1 annulé en %2 ms").arg(id).arg(un.elapsed()));
            const bool annule = etat() == avant;
            m_doc->historique.redo();
            const bool refait = etat() == apres;
            m_doc->historique.undo();
            if (apres == avant || !annule || !refait) {
                ++faux;
                verifier(false, QStringLiteral("%1 sur un calque de genre %2 : %3").arg(id).arg(int(genre)).arg(apres == avant ? "rien n'a changé" : !annule ? "Annuler ne rend pas l'état d'avant" : "Refaire donne autre chose"));
            }
        }
        QApplication::processEvents();
        verifier(true, QStringLiteral("genre %1 : %2 poses, %3 refus en tout").arg(int(genre)).arg(poses).arg(refus));
    }
    verifier(faux == 0, QStringLiteral("%1 poses, %2 refus expliqués, %3 défauts").arg(poses).arg(refus).arg(faux));
    // ---- garder un préréglage : fenêtre du nom, puis relu et posé ; un fichier illisible dit pourquoi
    nouveauCalque(int(Genre::Texte));
    verifier(g.poser(QStringLiteral("titre_or")), QStringLiteral("style « Or massif » posé"));
    for (const char *nom : {"Mon or : 1/2 ?", "CON.", "   "}) {
        QTimer::singleShot(300, this, [nom] {
            if (auto *d = qobject_cast<QInputDialog *>(QApplication::activeModalWidget())) {
                d->setTextValue(QString::fromUtf8(nom));
                d->accept();
            }
        });
        QTimer::singleShot(1500, this, [] {             // remplacer ? impossible d'écrire ?
            if (auto *d = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
                d->accept();
        });
        const bool ok = Galerie::garder(this, m_doc);
        verifier(ok == (QByteArray(nom).trimmed().size() > 0) || QByteArray(nom).startsWith("CON"), QStringLiteral("garder sous « %1 » : %2").arg(QString::fromUtf8(nom)).arg(ok));
    }
    verifier(QFile::exists(Galerie::dossierPersonnel() + QStringLiteral("/Mon or - 1-2 -.pixpre")), QStringLiteral("le fichier du préréglage existe"));
    QFile mauvais(Galerie::dossierPersonnel() + QStringLiteral("/abîmé.pixpre"));
    (void)mauvais.open(QIODevice::WriteOnly);
    mauvais.write("{\"compositions\": [ {}");
    mauvais.close();
    {
        Galerie h(m_doc, this);
        nouveauCalque(int(Genre::Forme));
        verifier(h.poser(QStringLiteral("mes/Mon or - 1-2 -")) && m_doc->calqueChoisi()->effets.size() == 3, QStringLiteral("préréglage gardé, posé sur un autre calque"));
        QString raison;
        verifier(!h.poser(QStringLiteral("mes/abîmé"), &raison) && !raison.isEmpty(), QStringLiteral("fichier abîmé : ") + raison);
    }
    // ---- aucune composition
    m_doc->fermerProjet();
    {
        Galerie h(m_doc, this);
        QString raison;
        verifier(!h.poser(QStringLiteral("fond_or"), &raison) && !raison.isEmpty(), QStringLiteral("sans composition : ") + raison);
    }
    verifier(erreurs == 0, QStringLiteral("ERREURS : %1").arg(erreurs));
    return erreurs;
}
