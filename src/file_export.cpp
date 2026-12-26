#include "file_export.h"
#include "dossiers.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QListWidget>
#include <QProcess>
#include <QProcessEnvironment>
#include <QPushButton>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <QUuid>
#include <QVBoxLayout>

using namespace motion;

static QString trm(const char *s)
{
    return QCoreApplication::translate("motion", s);
}

static QString dossierTemporaire()
{
    const QString d = dossiers::travail(QStringLiteral("exports"));
    QDir().mkpath(d);
    return d;
}

FileExport::FileExport(QWidget *parent) : QWidget(parent)
{
    m_liste = new QListWidget;
    m_liste->setWordWrap(true);
    m_liste->setTextElideMode(Qt::ElideMiddle);
    m_liste->setResizeMode(QListView::Adjust);
    m_arreter = new QPushButton(tr("Arrêter"));
    m_dossier = new QPushButton(tr("Ouvrir le dossier"));
    m_retirer = new QPushButton(tr("Retirer les finies"));
    connect(m_arreter, &QPushButton::clicked, this, [this] {
        Travail *t = choisi();
        if (!t)
            return;
        if (t == m_courant) {
            QFile f(t->fichierReglages + QStringLiteral(".stop"));
            f.open(QIODevice::WriteOnly);
            QProcess *p = m_processus;
            QTimer::singleShot(8000, p, [p] { p->kill(); });   // pas de réponse : arrêt forcé
        } else if (t->etat == Travail::Attente) {
            t->etat = Travail::Arretee;
            majLigne(*t);
        }
        majBoutons();
    });
    connect(m_dossier, &QPushButton::clicked, this, [this] {
        if (Travail *t = choisi())
            QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(t->reglages.fichier).absolutePath()));
    });
    connect(m_retirer, &QPushButton::clicked, this, [this] {
        for (int i = m_travaux.size() - 1; i >= 0; --i) {
            Travail *t = m_travaux[i];
            if (t->etat == Travail::Attente || t->etat == Travail::EnCours)
                continue;
            delete t->ligne;
            delete t;
            m_travaux.remove(i);
        }
        majBoutons();
    });
    connect(m_liste, &QListWidget::currentRowChanged, this, &FileExport::majBoutons);
    auto *boutons = new QHBoxLayout;
    boutons->addWidget(m_arreter);
    boutons->addWidget(m_dossier);
    boutons->addStretch();
    boutons->addWidget(m_retirer);
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(4, 4, 4, 4);
    v->addWidget(m_liste, 1);
    v->addLayout(boutons);
    majBoutons();
}

FileExport::~FileExport()
{
    toutArreter();
    qDeleteAll(m_travaux);
}

bool FileExport::occupe() const
{
    return m_courant || std::any_of(m_travaux.begin(), m_travaux.end(), [](Travail *t) { return t->etat == Travail::Attente; });
}

QJsonArray FileExport::etat() const
{
    static const char *noms[] = {"waiting", "running", "finished", "failed", "stopped"};
    QJsonArray l;
    for (const Travail *t : m_travaux)
        l << QJsonObject{{"file", t->reglages.fichier}, {"state", QLatin1String(noms[t->etat])}, {"images_done", t->fait},
                         {"images", t->total}, {"message", t->message}};
    return l;
}

void FileExport::toutArreter()
{
    for (Travail *t : m_travaux)
        if (t->etat == Travail::Attente)
            t->etat = Travail::Arretee;
    if (m_processus) {
        m_processus->kill();
        m_processus->waitForFinished(3000);
    }
}

FileExport::Travail *FileExport::choisi()
{
    const int i = m_liste->currentRow();
    return (i >= 0 && i < m_travaux.size()) ? m_travaux[i] : nullptr;
}

void FileExport::ajouter(const Projet &p, const ReglagesExport &r)
{
    auto *t = new Travail;
    t->reglages = r;
    const QString base = QDir(dossierTemporaire()).filePath(QUuid::createUuid().toString(QUuid::WithoutBraces));
    t->projet = base + QStringLiteral(".pixmot");
    t->fichierReglages = base + QStringLiteral(".json");
    QFile fp(t->projet), fr(t->fichierReglages);
    if (fp.open(QIODevice::WriteOnly))
        fp.write(QJsonDocument(p.versJson()).toJson(QJsonDocument::Compact));
    if (fr.open(QIODevice::WriteOnly))
        fr.write(QJsonDocument(r.versJson()).toJson());
    if (const Composition *c = p.composition(r.composition.isEmpty() ? p.active : r.composition))
        t->total = nombreImages(*c, r);
    t->ligne = new QListWidgetItem(m_liste);
    m_travaux.append(t);
    m_liste->setCurrentItem(t->ligne);
    majLigne(*t);
    if (!m_courant)
        suivant();
    majBoutons();
}

void FileExport::suivant()
{
    m_courant = nullptr;
    for (Travail *t : m_travaux)
        if (t->etat == Travail::Attente) {
            m_courant = t;
            break;
        }
    if (!m_courant)
        return;
    Travail *t = m_courant;
    t->etat = Travail::EnCours;
    majLigne(*t);
    m_tampon.clear();
    m_processus = new QProcess(this);
    m_processus->setProcessChannelMode(QProcess::SeparateChannels);
    m_processus->setStandardErrorFile(QProcess::nullDevice());
    connect(m_processus, &QProcess::readyReadStandardOutput, this, &FileExport::lireSortie);
    connect(m_processus, &QProcess::finished, this, [this, t](int code, QProcess::ExitStatus statut) {
        lireSortie();
        QFile::remove(t->projet);
        QFile::remove(t->fichierReglages);
        const bool arrete = QFile::remove(t->fichierReglages + QStringLiteral(".stop"));
        if (t->etat == Travail::EnCours) {
            if (code == 0 && statut == QProcess::NormalExit)
                t->etat = Travail::Finie;
            else
                t->etat = arrete ? Travail::Arretee : Travail::Echec;
            if (t->etat == Travail::Echec && t->message.isEmpty())
                t->message = tr("Le programme d'exportation s'est arrêté (code %1).").arg(code);
        }
        majLigne(*t);
        emit finie(t->reglages.fichier, t->etat == Travail::Finie);
        m_processus->deleteLater();
        m_processus = nullptr;
        suivant();
        majBoutons();
    });
    const QString exe = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("pixane-motion-export.exe"));
    m_processus->start(exe, {t->projet, t->fichierReglages});
    majBoutons();
}

void FileExport::lireSortie()
{
    if (!m_processus || !m_courant)
        return;
    m_tampon += m_processus->readAllStandardOutput();
    Travail *t = m_courant;
    int fin;
    while ((fin = m_tampon.indexOf('\n')) >= 0) {
        const QString ligne = QString::fromUtf8(m_tampon.left(fin)).trimmed();
        m_tampon.remove(0, fin + 1);
        if (ligne.startsWith(QLatin1String("PROGRES "))) {
            const QStringList m = ligne.split(' ');
            if (m.size() >= 3) {
                t->fait = m[1].toInt();
                t->total = m[2].toInt();
            }
        } else if (ligne.startsWith(QLatin1String("ERREUR "))) {
            t->message = ligne.mid(7);
            t->etat = QFile::exists(t->fichierReglages + QStringLiteral(".stop")) ? Travail::Arretee : Travail::Echec;
        } else if (ligne.startsWith(QLatin1String("ENCODEUR "))) {
            t->encodeur = ligne.mid(9);
        }
    }
    majLigne(*t);
}

void FileExport::majLigne(Travail &t)
{
    const FormatExport *f = formatExport(t.reglages.format);
    QString etat;
    QColor couleur;
    switch (t.etat) {
    case Travail::Attente:
        etat = tr("en attente");
        break;
    case Travail::EnCours:
        etat = tr("en cours : %1 %").arg(t.total ? t.fait * 100 / t.total : 0);
        couleur = QColor(0x4F, 0x7C, 0xFF);
        break;
    case Travail::Finie:
        etat = tr("finie");
        couleur = QColor(0x2E, 0xA0, 0x5A);
        break;
    case Travail::Echec:
        etat = tr("en échec");
        couleur = QColor(0xD9, 0x4A, 0x4A);
        break;
    case Travail::Arretee:
        etat = tr("arrêtée");
        break;
    }
    QString texte = QStringLiteral("%1 — %2 — %3").arg(QFileInfo(t.reglages.fichier).fileName(), f ? trm(f->nom) : t.reglages.format, etat);
    if (!t.message.isEmpty() && (t.etat == Travail::Echec || t.etat == Travail::Arretee))
        texte += QStringLiteral("\n") + t.message;
    t.ligne->setText(texte);
    QString bulle = QDir::toNativeSeparators(t.reglages.fichier);
    if (!t.encodeur.isEmpty())
        bulle += QStringLiteral("\n") + tr("Encodeur : %1").arg(t.encodeur);
    t.ligne->setToolTip(bulle);
    if (couleur.isValid())
        t.ligne->setForeground(couleur);
    else
        t.ligne->setData(Qt::ForegroundRole, QVariant());
}

void FileExport::majBoutons()
{
    Travail *t = choisi();
    m_arreter->setEnabled(t && (t->etat == Travail::Attente || t->etat == Travail::EnCours));
    m_dossier->setEnabled(t != nullptr);
    m_retirer->setEnabled(std::any_of(m_travaux.begin(), m_travaux.end(), [](Travail *x) {
        return x->etat != Travail::Attente && x->etat != Travail::EnCours;
    }));
}
