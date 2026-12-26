#include "file_export.h"
#include "dialogue_export.h"
#include "dossiers.h"
#include "icones.h"
#include "theme.h"

#include <QCheckBox>
#include <QComboBox>
#include <QSlider>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QLabel>
#include <QLocale>
#include <QLockFile>
#include <QMessageBox>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QSaveFile>
#include <QScrollArea>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QToolButton>
#include <QUuid>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>

#include <windows.h>

using namespace motion;

namespace {

QString trm(const char *s)
{
    return QCoreApplication::translate("motion", s);
}

QString dossierExports()
{
    const QString d = dossiers::travail(QStringLiteral("exports"));
    QDir().mkpath(d);
    return d;
}

QString dureeTexte(qint64 ms)
{
    const qint64 s = (ms + 500) / 1000;
    if (s >= 3600)
        return QStringLiteral("%1 h %2 min").arg(s / 3600).arg((s % 3600) / 60, 2, 10, QLatin1Char('0'));
    if (s >= 60)
        return QStringLiteral("%1 min %2 s").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0'));
    return QStringLiteral("%1 s").arg(s);
}

// suspend ou reprend tout le programme d'exportation : il garde sa place et sa mémoire
bool suspendre(qint64 pid, bool oui)
{
    using Fonction = LONG(NTAPI *)(HANDLE);
    const auto f = reinterpret_cast<Fonction>(reinterpret_cast<void *>(
        GetProcAddress(GetModuleHandleW(L"ntdll.dll"), oui ? "NtSuspendProcess" : "NtResumeProcess")));
    HANDLE p = f ? OpenProcess(PROCESS_SUSPEND_RESUME, FALSE, DWORD(pid)) : nullptr;
    if (!p)
        return false;
    const bool ok = f(p) >= 0;
    CloseHandle(p);
    return ok;
}

// Si Pixane Motion plante ou est coupé, Windows arrête aussi l'exportation (elle sera proposée au démarrage suivant).
void attacher(qint64 pid)
{
    static HANDLE travail = [] {
        HANDLE h = CreateJobObjectW(nullptr, nullptr);
        if (h) {
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
            info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
            SetInformationJobObject(h, JobObjectExtendedLimitInformation, &info, sizeof info);
        }
        return h;
    }();
    if (!travail || pid <= 0)
        return;
    if (HANDLE p = OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE, FALSE, DWORD(pid))) {
        AssignProcessToJobObject(travail, p);
        CloseHandle(p);
    }
}

void montrerDansExplorateur(const QString &fichier)
{
    QProcess p;
    p.setProgram(QStringLiteral("explorer.exe"));
    p.setNativeArguments(QFileInfo::exists(fichier)
                             ? QStringLiteral("/select,\"%1\"").arg(QDir::toNativeSeparators(fichier))
                             : QStringLiteral("\"%1\"").arg(QDir::toNativeSeparators(QFileInfo(fichier).absolutePath())));
    p.startDetached();
}

QString nomFormat(const ReglagesExport &r)
{
    const FormatExport *f = formatExport(r.format);
    return f ? trm(f->nom) : r.format;
}

QJsonObject lireJson(const QString &fichier)
{
    QFile f(fichier);
    return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
}

// listes d'exportations d'une session coupée (pas tenues par un Pixane Motion encore ouvert)
QStringList listesCoupees()
{
    QStringList l;
    QDir d(dossierExports());
    for (const QString &n : d.entryList({QStringLiteral("liste-*.json")}, QDir::Files)) {
        QLockFile v(d.filePath(n + QStringLiteral(".lock")));
        v.setStaleLockTime(0);
        if (v.tryLock(0))
            l << d.filePath(n);
    }
    return l;
}

} // namespace

FileExport::FileExport(QWidget *parent) : QWidget(parent)
{
    m_horloge.start();
    auto bouton = [this](const QString &texte, const QString &bulle, const char *icone) {
        auto *b = new QToolButton(this);
        b->setText(texte);
        b->setToolTip(bulle);
        b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        b->setIcon(icones::icone(icone));
        return b;
    };
    m_toutPause = bouton(tr("Tout en pause"), QString(), "pause");
    m_toutPause->setObjectName(QStringLiteral("export_demarrer"));
    m_arreter = bouton(tr("Arrêter"), tr("Arrête la file : les exportations pas finies restent dans la liste et attendent « Démarrer »"), "arret");
    m_enregistrer = bouton(QString(), tr("Enregistrer la file : garde les exportations pas finies dans un fichier, pour les finir plus tard"), "enregistrer");
    m_ouvrir = bouton(QString(), tr("Ouvrir une file enregistrée"), "ouvrir");
    for (QToolButton *b : {m_enregistrer, m_ouvrir})
        b->setToolButtonStyle(Qt::ToolButtonIconOnly);
    connect(m_toutPause, &QToolButton::clicked, this, [this] {
        if (enPause()) {
            QVector<int> ids;                       // celle qui avait commencé d'abord
            for (const auto &t : m_taches)
                t->id == m_courante ? ids.prepend(t->id) : ids.append(t->id);
            for (int id : ids)
                pauser(id, false);
        } else if (attendDemarrage() || (!m_demarree && enAttente())) {
            demarrer();
        } else {
            demanderPause(0);
        }
        toutMaj();
    });
    connect(m_arreter, &QToolButton::clicked, this, &FileExport::demanderArretFile);
    const QString filtre = tr("File d'exportation Pixane Motion (*.pixmotfile)");
    connect(m_enregistrer, &QToolButton::clicked, this, [this, filtre] {
        QSettings r;
        const QString d = r.value("export/dossier_files", QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)).toString();
        const QString f = QFileDialog::getSaveFileName(this, tr("Enregistrer la file d'exportation"),
                                                       d + '/' + tr("Exportations à finir") + QStringLiteral(".pixmotfile"), filtre);
        if (f.isEmpty())
            return;
        r.setValue("export/dossier_files", QFileInfo(f).absolutePath());
        QString err;
        if (!enregistrerFile(f, &err))
            QMessageBox::warning(this, tr("Enregistrer la file d'exportation"), err);
    });
    connect(m_ouvrir, &QToolButton::clicked, this, [this, filtre] {
        const QString d = QSettings().value("export/dossier_files", QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)).toString();
        const QString f = QFileDialog::getOpenFileName(this, tr("Ouvrir une file d'exportation"), d, filtre);
        QString err;
        if (!f.isEmpty() && !ouvrirFile(f, &err))
            QMessageBox::warning(this, tr("Ouvrir une file d'exportation"), err);
    });
    auto *haut = new QHBoxLayout;
    haut->setContentsMargins(6, 6, 6, 0);
    haut->addWidget(m_toutPause);
    haut->addWidget(m_arreter);
    haut->addStretch();
    haut->addWidget(m_enregistrer);
    haut->addWidget(m_ouvrir);

    auto *zone = new QScrollArea;
    zone->setWidgetResizable(true);
    zone->setFrameShape(QFrame::NoFrame);
    auto *contenu = new QWidget;
    m_boite = new QVBoxLayout(contenu);
    m_boite->setContentsMargins(6, 4, 6, 6);
    m_boite->setSpacing(6);
    m_vide = new QLabel(tr("Aucune exportation. Pour en ajouter une : Fichier > Exporter… (Ctrl+M)."));
    m_vide->setWordWrap(true);
    m_vide->setMargin(6);
    m_boite->addWidget(m_vide);
    m_boite->addStretch();
    zone->setWidget(contenu);

    m_eteindre = new QCheckBox(tr("Éteindre l'ordinateur à la fin"));
    m_eteindre->setToolTip(tr("Quand toutes les exportations sont finies. Une minute avant, une fenêtre permet encore d'annuler."));
    m_eteindre->setChecked(qEnvironmentVariableIsSet("PIXANE_ESSAI_EXTINCTION"));   // essais : rien n'est éteint
    auto *bas = new QHBoxLayout;
    bas->setContentsMargins(8, 2, 8, 6);
    bas->addWidget(m_eteindre);

    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    v->addLayout(haut);
    v->addWidget(zone, 1);
    v->addLayout(bas);

    auto *seconde = new QTimer(this);               // le temps écoulé avance même quand le pourcentage ne bouge pas
    connect(seconde, &QTimer::timeout, this, [this] {
        if (m_courante)
            maj(m_courante);
    });
    seconde->start(1000);

    // liste gardée sur le disque, tenue par ce Pixane Motion tant qu'il est ouvert
    m_liste = QDir(dossierExports()).filePath(QStringLiteral("liste-%1.json").arg(QCoreApplication::applicationPid()));
    toutMaj();
}

FileExport::~FileExport()
{
    if (!m_fermeture)
        toutArreter();
}

// ================================================================== état

FileExport::Tache *FileExport::trouver(int id)
{
    for (const auto &t : m_taches)
        if (t->id == id)
            return t.get();
    return nullptr;
}

const FileExport::Tache *FileExport::tache(int id) const
{
    return const_cast<FileExport *>(this)->trouver(id);
}

Projet FileExport::projetDe(int id) const
{
    const Tache *t = tache(id);
    return t ? Projet::depuisJson(lireJson(t->projet)) : Projet();
}

bool FileExport::occupe() const
{
    return std::any_of(m_taches.begin(), m_taches.end(), [](const auto &t) {
        return t->etat == Etat::Attente || t->etat == Etat::EnCours || t->etat == Etat::EnPause;
    });
}

bool FileExport::calcule() const
{
    const Tache *t = tache(m_courante);
    return t && t->etat == Etat::EnCours;
}

bool FileExport::enPause() const
{
    return std::any_of(m_taches.begin(), m_taches.end(), [](const auto &t) { return t->etat == Etat::EnPause; });
}

int FileExport::enAttente() const
{
    return int(std::count_if(m_taches.begin(), m_taches.end(), [](const auto &t) { return t->etat == Etat::Attente; }));
}

bool FileExport::attendDemarrage() const
{
    return !m_courante && enAttente() > 0;
}

QStringList FileExport::fichiersEnFile(int sauf) const
{
    QStringList l;
    for (const auto &t : m_taches)
        if (t->id != sauf && (t->etat == Etat::Attente || t->etat == Etat::EnCours || t->etat == Etat::EnPause))
            l << QDir::cleanPath(QDir::fromNativeSeparators(t->reglages.fichier)).toLower();
    return l;
}

qint64 FileExport::ecouleMs(const Tache &t) const
{
    if (t.etat == Etat::EnCours)
        return m_horloge.elapsed() - t.debutMs - t.pauseMs;
    if (t.etat == Etat::EnPause && t.commencee)
        return t.pauseDebut - t.debutMs - t.pauseMs;
    return t.dureeMs;
}

QString FileExport::reste(const Tache &t) const
{
    if (t.etat != Etat::EnCours || t.fait < 5 || t.total <= 0)
        return {};
    return dureeTexte(std::max<qint64>(1000, ecouleMs(t) * (t.total - t.fait) / t.fait));
}

QJsonArray FileExport::etat() const
{
    static const char *noms[] = {"waiting", "running", "finished", "failed", "stopped", "paused"};
    QJsonArray l;
    for (const auto &t : m_taches)
        l << QJsonObject{{"file", t->reglages.fichier}, {"state", QLatin1String(noms[int(t->etat)])}, {"images_done", t->fait},
                         {"images", t->total}, {"message", t->message}};
    return l;
}

// ================================================================== liste gardée

void FileExport::enregistrerListe()
{
    QJsonArray l;
    for (const auto &t : m_taches)
        if (t->etat == Etat::Attente || t->etat == Etat::EnCours || t->etat == Etat::EnPause)
            l << QJsonObject{{"projet", t->projet}, {"total", t->total}, {"reglages", t->reglages.versJson()}};
    if (l.isEmpty()) {
        QFile::remove(m_liste);
        m_verrou.reset();
        return;
    }
    if (!m_verrou) {
        m_verrou = std::make_unique<QLockFile>(m_liste + QStringLiteral(".lock"));
        m_verrou->setStaleLockTime(0);
        m_verrou->tryLock(0);
    }
    QSaveFile f(m_liste);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(QJsonObject{{"taches", l}}).toJson());
        f.commit();
    }
}

int FileExport::interrompues()
{
    int n = 0;
    for (const QString &f : listesCoupees())
        n += int(lireJson(f)["taches"].toArray().size());
    return n;
}

int FileExport::reprendreInterrompues(bool reprendre)
{
    int n = 0;
    for (const QString &f : listesCoupees()) {
        for (const QJsonValue &x : lireJson(f)["taches"].toArray()) {
            const QString ancien = x["projet"].toString();
            QFile p(ancien);
            if (reprendre && p.open(QIODevice::ReadOnly)) {
                if (remettreDansLaFile(ReglagesExport::depuisJson(x["reglages"].toObject()), p.readAll(), x["total"].toInt()))
                    ++n;
                p.close();
            }
            // seulement nos copies, dans notre dossier de travail
            if (QFileInfo(ancien).absolutePath() == QFileInfo(f).absolutePath())
                QFile::remove(ancien);
        }
        QFile::remove(f);
    }
    toutMaj();
    return n;
}

bool FileExport::enregistrerFile(const QString &fichier, QString *erreur) const
{
    QJsonArray l;
    for (const auto &t : m_taches)
        if (t->etat != Etat::Finie && t->etat != Etat::Arretee)
            l << QJsonObject{{"reglages", t->reglages.versJson()}, {"total", t->total}, {"projet", lireJson(t->projet)}};
    QSaveFile f(fichier);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(QJsonObject{{"logiciel", QStringLiteral("Pixane Motion")}, {"genre", QStringLiteral("file")}, {"taches", l}})
                    .toJson(QJsonDocument::Compact));
        if (f.commit())
            return true;
    }
    if (erreur)
        *erreur = tr("Impossible d'écrire le fichier : %1").arg(f.errorString());
    return false;
}

int FileExport::ouvrirFile(const QString &fichier, QString *erreur)
{
    const QJsonObject o = lireJson(fichier);
    int n = 0;
    if (o["genre"].toString() == QLatin1String("file"))
        for (const QJsonValue &x : o["taches"].toArray())
            if (remettreDansLaFile(ReglagesExport::depuisJson(x["reglages"].toObject()),
                                   QJsonDocument(x["projet"].toObject()).toJson(QJsonDocument::Compact), x["total"].toInt()))
                ++n;
    if (!n && erreur)
        *erreur = tr("Ce fichier ne contient pas d'exportation à finir.");
    toutMaj();
    return n;
}

// ================================================================== ajouter, modifier, refaire

int FileExport::ajouter(const Projet &p, const ReglagesExport &r)
{
    const Composition *c = p.composition(r.composition.isEmpty() ? p.active : r.composition);
    return remettreDansLaFile(r, QJsonDocument(p.versJson()).toJson(QJsonDocument::Compact), c ? nombreImages(*c, r) : 0);
}

int FileExport::remettreDansLaFile(const ReglagesExport &r, const QByteArray &projet, int total)
{
    auto t = std::make_shared<Tache>();
    t->id = m_prochain++;
    t->reglages = r;
    t->total = total;
    t->projet = QDir(dossierExports()).filePath(QUuid::createUuid().toString(QUuid::WithoutBraces) + QStringLiteral(".pixmot"));
    QFile f(t->projet);
    if (!f.open(QIODevice::WriteOnly) || f.write(projet) != projet.size()) {
        t->etat = Etat::Echec;
        t->message = tr("Impossible d'écrire dans le dossier de travail : %1").arg(f.errorString());
    }
    f.close();
    m_taches.append(t);
    creerLigne(*t);
    if (!occupe())
        m_demarree = false;
    enregistrerListe();
    if (m_demarree && !m_courante)
        suivante();
    toutMaj();
    return t->etat == Etat::Echec ? 0 : t->id;
}

bool FileExport::modifier(int id, const ReglagesExport &r)
{
    Tache *t = trouver(id);
    if (!t || !QFile::exists(t->projet))
        return false;
    const Projet p = projetDe(id);
    if (const Composition *c = p.composition(r.composition.isEmpty() ? p.active : r.composition))
        t->total = nombreImages(*c, r);
    if (id == m_courante) {                         // repart de zéro : l'ancien fichier commencé est effacé
        t->remettre = true;
        arreterCourante();
        connect(m_processus, &QObject::destroyed, this, [this, id, r] {
            if (Tache *x = trouver(id))
                x->reglages = r;
            enregistrerListe();
            toutMaj();
        });
        return true;
    }
    t->reglages = r;
    if (t->etat != Etat::EnPause)
        t->etat = Etat::Attente;
    t->fait = 0;
    t->message.clear();
    enregistrerListe();
    if (m_demarree && !m_courante)
        suivante();
    toutMaj();
    return true;
}

void FileExport::demanderRefaire(int id)
{
    Tache *t = trouver(id);
    if (!t)
        return;
    const QString nom = QFileInfo(t->reglages.fichier).fileName();
    if (fichiersEnFile(id).contains(QDir::cleanPath(QDir::fromNativeSeparators(t->reglages.fichier)).toLower())) {
        QMessageBox::information(this, tr("Refaire l'exportation"),
                                 tr("Une autre exportation de la file écrit déjà « %1 ». Changez le nom avec « Modifier ».").arg(nom));
        return;
    }
    if (QFileInfo::exists(t->reglages.fichier)) {
        QMessageBox b(QMessageBox::Question, tr("Refaire l'exportation"), tr("Refaire « %1 » ? Le fichier actuel sera remplacé.").arg(nom),
                      QMessageBox::NoButton, this);
        b.setInformativeText(tr("C'est le projet tel qu'il était au moment de l'ajout à la file."));
        auto *oui = b.addButton(tr("Refaire"), QMessageBox::AcceptRole);
        b.addButton(QMessageBox::Cancel);
        b.exec();
        t = trouver(id);
        if (b.clickedButton() != oui || !t)
            return;
    }
    t->etat = Etat::Attente;
    t->fait = 0;
    t->message.clear();
    demarrer(id);
}

// ================================================================== calcul

void FileExport::demarrer(int premiere)
{
    m_demarree = true;
    if (!m_courante)
        suivante(premiere);
    enregistrerListe();
    toutMaj();
}

void FileExport::suivante(int premiere)
{
    if (m_courante || !m_demarree)
        return;
    Tache *t = trouver(premiere);
    if (!t || t->etat != Etat::Attente) {
        t = nullptr;
        for (const auto &x : m_taches)
            if (x->etat == Etat::Attente) {
                t = x.get();
                break;
            }
    }
    if (!t)
        return;
    m_courante = t->id;
    t->etat = Etat::EnCours;
    t->fait = 0;
    t->message.clear();
    t->debutMs = m_horloge.elapsed();
    t->pauseMs = t->dureeMs = 0;
    t->remettre = t->commencee = false;
    m_tampon.clear();
    const QString json = t->projet + QStringLiteral(".json");
    QFile::remove(json + QStringLiteral(".stop"));
    QFile fr(json);
    if (fr.open(QIODevice::WriteOnly))
        fr.write(QJsonDocument(t->reglages.versJson()).toJson());
    fr.close();
    m_processus = new QProcess(this);
    m_processus->setProcessChannelMode(QProcess::SeparateChannels);
    m_processus->setStandardErrorFile(QProcess::nullDevice());
    connect(m_processus, &QProcess::readyReadStandardOutput, this, &FileExport::lireSortie);
    connect(m_processus, &QProcess::finished, this, [this](int code, QProcess::ExitStatus s) { terminee(code, s == QProcess::NormalExit); });
    connect(m_processus, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            terminee(-1, false);
    });
    const QString exe = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("pixane-motion-export.exe"));
    m_processus->start(exe, {t->projet, json});
    if (m_processus && m_processus->waitForStarted(3000))
        attacher(m_processus->processId());
}

void FileExport::lireSortie()
{
    Tache *t = trouver(m_courante);
    if (!m_processus || !t)
        return;
    m_tampon += m_processus->readAllStandardOutput();
    int fin;
    while ((fin = int(m_tampon.indexOf('\n'))) >= 0) {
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
        } else if (ligne.startsWith(QLatin1String("ENCODEUR "))) {
            t->encodeur = ligne.mid(9);
        }
    }
    maj(t->id);
}

void FileExport::terminee(int code, bool normale)
{
    if (!m_processus)
        return;
    lireSortie();
    QProcess *p = m_processus;
    m_processus = nullptr;
    const int id = m_courante;
    m_courante = 0;
    Tache *t = trouver(id);
    if (!t) {
        p->deleteLater();
        return;
    }
    const QString json = t->projet + QStringLiteral(".json");
    QFile::remove(json);
    const bool arretee = QFile::remove(json + QStringLiteral(".stop"));
    t->dureeMs = m_horloge.elapsed() - t->debutMs - t->pauseMs;
    if (code == 0 && normale)
        t->etat = Etat::Finie;
    else if (t->remettre)
        t->etat = Etat::Attente, t->fait = 0, t->message.clear();
    else
        t->etat = arretee ? Etat::Arretee : Etat::Echec;
    t->remettre = t->commencee = false;
    if (t->etat == Etat::Arretee)
        t->message.clear();
    if (t->etat == Etat::Echec && t->message.isEmpty())
        t->message = tr("Le programme d'exportation s'est arrêté (code %1).").arg(code);
    const bool compte = t->etat == Etat::Finie || t->etat == Etat::Echec;
    if (t->etat == Etat::Finie) {                   // pour estimer les prochaines
        const Projet p = projetDe(id);
        if (const Composition *c = p.composition(t->reglages.composition.isEmpty() ? p.active : t->reglages.composition))
            DialogueExport::noter(t->reglages, *c, t->total, t->dureeMs);
    }
    if (compte) {
        ++(t->etat == Etat::Finie ? m_reussies : m_echecs);
        emit finie(t->reglages.fichier, t->etat == Etat::Finie);
    }
    delete p;                                       // « modifier » pose alors ses nouveaux réglages
    suivante();
    if (!occupe())
        m_demarree = false;
    enregistrerListe();
    toutMaj();
    if (compte && !occupe()) {
        emit fileFinie(m_reussies, m_echecs);
        m_reussies = m_echecs = 0;
        if (m_eteindre->isChecked()) {
            m_eteindre->setChecked(false);          // une seule fois
            emit eteindreDemande();
        }
    }
}

void FileExport::arreterCourante()
{
    Tache *t = trouver(m_courante);
    if (!t || !m_processus)
        return;
    QFile f(t->projet + QStringLiteral(".json.stop"));
    (void)f.open(QIODevice::WriteOnly);
    if (t->etat == Etat::EnPause) {
        suspendre(m_processus->processId(), false); // sinon il ne verrait pas la demande
        t->pauseMs += m_horloge.elapsed() - t->pauseDebut;
        t->etat = Etat::EnCours;
    }
    QTimer::singleShot(8000, m_processus, [this, p = m_processus, t = t->id] {
        const Tache *x = tache(t);
        const QString fichier = x ? x->reglages.fichier : QString();
        p->kill();                                  // pas de réponse : arrêt forcé
        if (!fichier.isEmpty())
            QTimer::singleShot(500, this, [fichier] { QFile::remove(fichier); });
    });
}

void FileExport::pauser(int id, bool pause)
{
    Tache *t = trouver(id);
    if (!t)
        return;
    if (pause && t->etat == Etat::Attente) {
        t->etat = Etat::EnPause;
        t->commencee = false;
    } else if (pause && t->etat == Etat::EnCours && m_processus) {
        if (!suspendre(m_processus->processId(), true))
            return;
        t->etat = Etat::EnPause;
        t->commencee = true;
        t->pauseDebut = m_horloge.elapsed();
    } else if (!pause && t->etat == Etat::EnPause) {
        m_demarree = true;
        if (t->commencee && m_processus && id == m_courante) {
            suspendre(m_processus->processId(), false);
            t->pauseMs += m_horloge.elapsed() - t->pauseDebut;
            t->etat = Etat::EnCours;
        } else {
            t->etat = Etat::Attente;
        }
        t->commencee = false;
    }
    if (!m_courante)
        suivante();
    enregistrerListe();
    toutMaj();
}

void FileExport::retirer(int id)
{
    for (int i = 0; i < m_taches.size(); ++i)
        if (m_taches[i]->id == id && id != m_courante) {
            QFile::remove(m_taches[i]->projet);
            m_taches.remove(i);
            m_lignes.take(id).cadre->deleteLater();
            break;
        }
    enregistrerListe();
    toutMaj();
}

void FileExport::toutArreter()
{
    m_demarree = false;
    if (m_processus) {
        Tache *t = trouver(m_courante);
        m_processus->disconnect(this);
        m_processus->kill();
        m_processus->waitForFinished(3000);
        if (t) {
            QFile::remove(t->projet + QStringLiteral(".json"));
            const FormatExport *f = formatExport(t->reglages.format);
            if (f && f->genre != GenreExport::Images)   // fichier commencé, illisible
                QFile::remove(t->reglages.fichier);
            if (m_fermeture)
                t->etat = Etat::Attente;
        }
        delete m_processus;
        m_processus = nullptr;
        m_courante = 0;
    }
    for (const auto &t : m_taches)
        if (!m_fermeture || (t->etat != Etat::Attente && t->etat != Etat::EnPause))
            QFile::remove(t->projet);
    if (m_fermeture) {
        enregistrerListe();
        m_verrou.reset();                           // proposée au prochain démarrage
    } else {
        QFile::remove(m_liste);
        m_verrou.reset();
        for (const Ligne &l : std::as_const(m_lignes))
            delete l.cadre;
        m_lignes.clear();
        m_taches.clear();
    }
}

void FileExport::garderPourPlusTard()
{
    m_fermeture = true;
    toutArreter();
}

// ================================================================== questions

void FileExport::demanderPause(int id)
{
    auto pauserTout = [this, id] {
        if (id) {
            pauser(id, true);
            return;
        }
        const auto l = m_taches;
        for (const auto &t : l)
            pauser(t->id, true);
    };
    if (!calcule()) {
        pauserTout();
        return;
    }
    QMessageBox b(QMessageBox::Question, tr("Mettre en pause"), tr("Un fichier est en cours d'exportation. Le finir d'abord ?"),
                  QMessageBox::NoButton, this);
    b.setInformativeText(tr("Finir : ce fichier se termine, puis la file attend que vous cliquiez sur « Démarrer ».\n"
                            "Tout de suite : le calcul s'arrête là où il en est et reprendra au même endroit, si Pixane Motion reste ouvert."));
    auto *finir = b.addButton(tr("Finir ce fichier, puis pause"), QMessageBox::AcceptRole);
    auto *maintenant = b.addButton(tr("Pause tout de suite"), QMessageBox::DestructiveRole);
    b.addButton(QMessageBox::Cancel);
    b.setDefaultButton(finir);
    b.exec();
    if (b.clickedButton() == finir)
        m_demarree = false;
    else if (b.clickedButton() == maintenant)
        pauserTout();
    toutMaj();
}

void FileExport::demanderArret(int id)
{
    Tache *t = trouver(id);
    if (!t)
        return;
    QMessageBox b(QMessageBox::Question, tr("Arrêter l'exportation"),
                  tr("Arrêter « %1 », déjà calculée à %2 % ?").arg(QFileInfo(t->reglages.fichier).fileName())
                      .arg(t->total > 0 ? int(100LL * t->fait / t->total) : 0), QMessageBox::NoButton, this);
    b.setInformativeText(tr("Le fichier commencé est effacé. « Refaire » relance l'exportation depuis le début."));
    auto *arreter = b.addButton(tr("Arrêter"), QMessageBox::DestructiveRole);
    b.setDefaultButton(b.addButton(tr("Continuer"), QMessageBox::RejectRole));
    b.exec();
    if (b.clickedButton() == arreter && id == m_courante)    // elle a pu se finir pendant la question
        arreterCourante();
    toutMaj();
}

void FileExport::demanderArretFile()
{
    const Tache *t = tache(m_courante);
    if (!t)
        return;
    QMessageBox b(QMessageBox::Question, tr("Arrêter la file"),
                  tr("« %1 » est commencé. Le finir d'abord ?").arg(QFileInfo(t->reglages.fichier).fileName()), QMessageBox::NoButton, this);
    b.setInformativeText(tr("Finir : ce fichier se termine, puis la file s'arrête.\n"
                            "Tout de suite : le fichier commencé est effacé ; il repartira de zéro.\n"
                            "Les exportations pas finies restent dans la liste et attendent « Démarrer »."));
    auto *finir = b.addButton(tr("Finir ce fichier, puis arrêter"), QMessageBox::AcceptRole);
    auto *maintenant = b.addButton(tr("Arrêter tout de suite"), QMessageBox::DestructiveRole);
    b.addButton(QMessageBox::Cancel);
    b.setDefaultButton(finir);
    b.exec();
    Tache *x = trouver(m_courante);
    if (!x)
        return;
    if (b.clickedButton() == finir) {
        if (x->etat == Etat::EnPause)
            pauser(x->id, false);
        m_demarree = false;
    } else if (b.clickedButton() == maintenant) {
        m_demarree = false;
        x->remettre = true;
        arreterCourante();
    }
    toutMaj();
}

// ================================================================== lignes

void FileExport::creerLigne(const Tache &t)
{
    const int id = t.id;
    Ligne l;
    auto *cadre = new QFrame;
    cadre->setObjectName(QStringLiteral("ligne_export"));
    l.cadre = cadre;
    auto bouton = [cadre](const char *icone, const QString &bulle) {
        auto *b = new QToolButton(cadre);
        b->setIcon(icones::icone(icone));
        b->setToolTip(bulle);
        b->setAutoRaise(true);
        return b;
    };
    l.nom = new QLabel(cadre);
    l.etat = new QLabel(cadre);
    l.etat->setWordWrap(true);
    l.etat->setTextInteractionFlags(Qt::TextSelectableByMouse);
    l.barre = new QProgressBar(cadre);
    l.barre->setRange(0, 1000);
    l.barre->setTextVisible(false);
    l.barre->setFixedHeight(std::max(6, fontMetrics().height() / 2));
    l.pause = bouton("pause", QString());
    l.refaire = bouton("retablir", tr("Refaire cette exportation (même projet, mêmes réglages)"));
    l.modifier = bouton("reglages", tr("Modifier : nom, dossier, format, qualité… (une exportation finie est refaite, celle en cours repart de zéro)"));
    l.ouvrir = bouton("dossier", tr("Montrer le fichier dans l'Explorateur"));
    l.fermer = bouton("fermer", QString());
    connect(l.pause, &QToolButton::clicked, this, [this, id] {
        const Tache *t = tache(id);
        if (!t)
            return;
        if (t->etat == Etat::EnPause)
            pauser(id, false);
        else if (t->etat == Etat::Attente && attendDemarrage())
            demarrer(id);
        else if (t->etat == Etat::EnCours)
            demanderPause(id);
        else
            pauser(id, true);
    });
    connect(l.refaire, &QToolButton::clicked, this, [this, id] { demanderRefaire(id); });
    connect(l.modifier, &QToolButton::clicked, this, [this, id] { emit modifierDemande(id); });
    connect(l.ouvrir, &QToolButton::clicked, this, [this, id] {
        if (const Tache *t = tache(id))
            montrerDansExplorateur(t->reglages.fichier);
    });
    connect(l.fermer, &QToolButton::clicked, this, [this, id] {
        const Tache *t = tache(id);
        if (!t)
            return;
        if (id == m_courante) {
            demanderArret(id);
        } else if ((t->etat != Etat::Attente && t->etat != Etat::EnPause)
                   || QMessageBox::question(this, tr("Retirer de la liste"), tr("« %1 » n'est pas encore exporté. Le retirer de la liste ?")
                                                .arg(QFileInfo(t->reglages.fichier).fileName())) == QMessageBox::Yes) {
            retirer(id);
        }
    });
    auto *g = new QGridLayout(cadre);
    g->setContentsMargins(10, 6, 4, 8);
    g->setHorizontalSpacing(2);
    g->setVerticalSpacing(4);
    g->addWidget(l.nom, 0, 0);
    int c = 1;
    for (QToolButton *b : {l.pause, l.refaire, l.modifier, l.ouvrir, l.fermer})
        g->addWidget(b, 0, c++);
    g->addWidget(l.etat, 1, 0, 1, 6);
    g->addWidget(l.barre, 2, 0, 1, 6);
    g->setColumnStretch(0, 1);
    l.nom->setMinimumWidth(fontMetrics().horizontalAdvance(QLatin1Char('M')) * 6);   // le nom se coupe, pas les boutons
    l.nom->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_boite->insertWidget(m_boite->count() - 1, cadre);
    m_lignes.insert(id, l);
}

void FileExport::maj(int id)
{
    const Tache *t = tache(id);
    if (!t || !m_lignes.contains(id))
        return;
    Ligne &l = m_lignes[id];
    const int mille = t->total > 0 ? int(1000LL * t->fait / t->total) : 0;
    const QString pc = QLocale().toString(mille / 10.0, 'f', 1), format = nomFormat(t->reglages);
    const QString sep = QStringLiteral(" · ");
    const theme::Couleurs &c = theme::courantes();
    QString etat, couleur = c.discret;
    switch (t->etat) {
    case Etat::Attente:
        etat = format + sep + (attendDemarrage() ? tr("prête, à démarrer") : tr("en attente"));
        break;
    case Etat::EnCours:
        etat = format + sep + tr("%1 % (image %2 sur %3)").arg(pc).arg(t->fait).arg(t->total) + sep
               + tr("écoulé %1").arg(dureeTexte(ecouleMs(*t)));
        if (const QString r = reste(*t); !r.isEmpty())
            etat += sep + tr("reste environ %1").arg(r);
        if (!m_demarree && enAttente())
            etat += sep + tr("la file s'arrêtera après ce fichier");
        couleur = c.accent;
        break;
    case Etat::Finie:
        etat = format + sep + tr("terminée en %1").arg(dureeTexte(t->dureeMs));
        if (const qint64 o = QFileInfo(t->reglages.fichier).size(); o > 0 && formatExport(t->reglages.format)
                                                                  && formatExport(t->reglages.format)->genre != GenreExport::Images)
            etat += sep + QLocale().formattedDataSize(o, 1, QLocale::DataSizeTraditionalFormat);
        couleur = c.vert;
        break;
    case Etat::Arretee:
        etat = format + sep + tr("arrêtée");
        break;
    case Etat::EnPause:
        etat = format + sep + (t->commencee ? tr("en pause à %1 %").arg(pc) : tr("en pause"));
        break;
    case Etat::Echec:
        etat = format + sep + tr("en échec") + (t->message.isEmpty() ? QString() : '\n' + t->message);
        couleur = c.rouge;
        break;
    }
    l.etat->setText(etat);
    if (l.couleur != couleur) {
        l.couleur = couleur;
        l.cadre->setStyleSheet(QStringLiteral("QFrame#ligne_export { border: 1px solid %1; border-left: 4px solid %2; border-radius: 4px; }")
                                   .arg(QStringLiteral("palette(mid)"), couleur));
        l.etat->setStyleSheet(QStringLiteral("color: %1;").arg(couleur));
        l.barre->setStyleSheet(QStringLiteral("QProgressBar { border: none; border-radius: 3px; background: palette(mid); }"
                                              "QProgressBar::chunk { border-radius: 3px; background: %1; }").arg(c.accent));
    }
    const QString nom = QFileInfo(t->reglages.fichier).fileName();
    l.nom->setText(QStringLiteral("<b>%1</b>").arg(nom.toHtmlEscaped()));
    l.nom->setToolTip(QDir::toNativeSeparators(t->reglages.fichier)
                      + (t->encodeur.isEmpty() ? QString() : '\n' + tr("Encodeur : %1").arg(t->encodeur)));
    const bool aFaire = t->etat == Etat::Attente || t->etat == Etat::EnCours || t->etat == Etat::EnPause;
    l.barre->setValue(mille);
    l.barre->setVisible(aFaire);
    const bool enPause = t->etat == Etat::EnPause, aDemarrer = t->etat == Etat::Attente && attendDemarrage();
    l.pause->setVisible(aFaire);
    l.pause->setIcon(icones::icone(enPause || aDemarrer ? "lecture" : "pause"));
    l.pause->setToolTip(enPause ? tr("Reprendre cette exportation") : aDemarrer ? tr("Démarrer la file par cette exportation")
                                                                                : tr("Mettre cette exportation en pause"));
    const bool projet = QFile::exists(t->projet);
    l.refaire->setVisible(!aFaire && projet);
    l.modifier->setVisible(projet);
    l.ouvrir->setVisible(t->etat == Etat::Finie);
    l.fermer->setIcon(icones::icone(id == m_courante ? "arret" : "fermer"));
    l.fermer->setToolTip(id == m_courante ? tr("Arrêter cette exportation") : tr("Retirer de la liste"));
}

void FileExport::toutMaj()
{
    for (const auto &t : m_taches)
        maj(t->id);
    m_vide->setVisible(m_taches.isEmpty());
    const bool pause = enPause(), demarre = !pause && attendDemarrage(), continuer = !pause && !demarre && !m_demarree && enAttente() > 0;
    m_toutPause->setText(pause ? tr("Tout reprendre") : demarre ? tr("Démarrer") : continuer ? tr("Continuer la file") : tr("Tout en pause"));
    m_toutPause->setToolTip(demarre ? tr("Lance les exportations de la file, l'une après l'autre")
                                    : tr("Met toute la file en pause (le calcul s'arrête là où il en est) ; cliquer à nouveau pour reprendre"));
    m_toutPause->setIcon(icones::icone(pause || demarre || continuer ? "lecture" : "pause"));
    m_toutPause->setEnabled(occupe());
    m_arreter->setEnabled(m_courante != 0);
    m_enregistrer->setEnabled(occupe());
}

// ================================================================== essais

// PIXANE_ESSAI_FILE=<dossier> : la file passe par tous ses états, images à chaque étape, résultat dans essai_file.txt
void FileExport::essayer(const QString &dossier, const Projet &p)
{
    auto *lignes = new QStringList;
    auto verifier = [lignes](const char *quoi, bool bon) { *lignes << (bon ? QStringLiteral("ok      ") : QStringLiteral("ERREUR  ")) + QString::fromUtf8(quoi); };
    auto image = [this, dossier](const char *nom) { window()->grab().save(dossier + '/' + QLatin1String(nom) + QStringLiteral(".png")); };
    auto r = [dossier](const char *nom, const char *format, double echelle) {
        ReglagesExport x;
        x.fichier = dossier + '/' + QLatin1String(nom);
        x.format = QLatin1String(format);
        x.echelle = echelle;
        return x;
    };
    const int a = ajouter(p, r("a.mov", "mov_prores_4444", 2)), b = ajouter(p, r("b.mp4", "mp4_h264", 1)),
              c = ajouter(p, r("c.mp4", "format_inconnu", 1)), d = ajouter(p, r("d.webm", "webm_vp9", 2));
    verifier("quatre lignes, rien ne part avant Démarrer", m_lignes.size() == 4 && attendDemarrage() && !m_processus);
    image("1-attente");
    demarrer();
    verifier("la première est partie", m_courante == a && calcule());
    // chaque étape attend sa condition (60 s au plus), puis fait son travail
    struct Etape { std::function<bool()> quand; std::function<void()> faire; };
    auto *etapes = new QList<Etape>;
    auto *gele = new int(0);
    *etapes << Etape{[=, this] { return tache(a)->fait > 3 && ecouleMs(*tache(a)) > 1500; }, [=, this] {
        image("2-en-cours");
        verifier("temps restant connu", !reste(*tache(a)).isEmpty() || tache(a)->fait < 5);
        pauser(a, true);
        verifier("en pause", tache(a)->etat == Etat::EnPause);
        enregistrerFile(dossier + QStringLiteral("/essai.pixmotfile"), nullptr);
        verifier("proposée après une coupure : pas tant que ce Pixane Motion est ouvert", interrompues() == 0);
        QTimer::singleShot(700, this, [=, this] { lireSortie(); *gele = tache(a)->fait; });   // messages partis juste avant la pause
        QTimer::singleShot(3000, this, [=, this] { setProperty("pause_finie", true); });
    }};
    *etapes << Etape{[=, this] { return property("pause_finie").toBool(); }, [=, this] {
        lireSortie();
        verifier("rien n'avance pendant la pause", *gele > 0 && tache(a)->fait == *gele);
        image("3-pause");
        pauser(a, false);
        verifier("reprise", tache(a)->etat == Etat::EnCours);
    }};
    *etapes << Etape{[=, this] { return m_courante == d; }, [=, this] {
        verifier("a finie, fichier écrit", tache(a)->etat == Etat::Finie && QFileInfo(dossier + "/a.mov").size() > 1000);
        verifier("b finie, fichier écrit", tache(b)->etat == Etat::Finie && QFileInfo(dossier + "/b.mp4").size() > 1000);
        verifier("c en échec, avec la raison", tache(c)->etat == Etat::Echec && !tache(c)->message.isEmpty());
        modifier(d, r("d2.webm", "webm_vp9", 1));   // en cours : repart de zéro sous un autre nom
    }};
    *etapes << Etape{[=, this] { return tache(d)->etat == Etat::Finie; }, [=, this] {
        verifier("d modifiée : nouveau nom, ancien fichier effacé", QFileInfo(dossier + "/d2.webm").size() > 1000 && !QFile::exists(dossier + "/d.webm"));
        verifier("file finie", !occupe());
        image("4-finie");
        if (const Composition *cp = p.composition(p.active)) {
            DialogueExport x(p, *cp, dossier + "/essai.pixmot", window());
            x.charger(r("b.mp4", "mp4_h264", 1));
            x.show();
            QCoreApplication::processEvents();
            x.grab().save(dossier + "/6-estimation.png");
            x.close();
        }
        verifier("file enregistrée rouverte", ouvrirFile(dossier + QStringLiteral("/essai.pixmotfile"), nullptr) == 4);
        verifier("elle attend Démarrer", attendDemarrage());
        demarrer();
    }};
    *etapes << Etape{[=, this] { return calcule() && tache(m_courante)->fait > 1; }, [=, this] {
        m_demarree = false;                         // comme « Arrêter la file », tout de suite
        trouver(m_courante)->remettre = true;
        arreterCourante();
    }};
    *etapes << Etape{[=, this] { return !m_courante; }, [=, this] {
        verifier("file arrêtée : tout attend de nouveau", enAttente() == 4 && attendDemarrage());
        demarrer();
        garderPourPlusTard();
        verifier("gardée pour le prochain démarrage", QFile::exists(m_liste) && interrompues() == 4);
        const int avant = int(m_taches.size());
        m_fermeture = false;
        m_taches.erase(std::remove_if(m_taches.begin(), m_taches.end(), [](const auto &t) { return t->etat != Etat::Finie; }), m_taches.end());
        verifier("reprise au démarrage", avant > 0 && reprendreInterrompues(true) == 4 && attendDemarrage());
        toutArreter();
    }};
    // fenêtre « Exporter » : préréglages, taille, estimation
    if (const Composition *cp = p.composition(p.active)) {
        DialogueExport x(p, *cp, dossier + "/essai.pixmot", window());
        auto *pre = x.findChildren<QComboBox *>().value(0);
        for (QComboBox *q : x.findChildren<QComboBox *>())
            if (q->findData(QStringLiteral("youtube")) > 0)
                pre = q;
        auto choisir = [pre](const char *cle) { pre->setCurrentIndex(pre->findData(QLatin1String(cle))); };
        x.show();
        choisir("reseaux");
        ReglagesExport y = x.reglages();
        verifier("préréglage réseaux : H.264, petit côté 1080", y.format == "mp4_h264" && std::abs(y.echelle * std::min(cp->largeur, cp->hauteur) - 1080) < 0.01);
        choisir("montage");
        y = x.reglages();
        verifier("préréglage transparent : ProRes 4444, transparence, taille d'origine", y.format == "mov_prores_4444" && y.alpha && y.echelle == 1);
        choisir("gif");
        verifier("préréglage GIF", x.reglages().format == "gif" && pre->currentIndex() > 0);
        choisir("youtube");
        QCoreApplication::processEvents();
        x.grab().save(dossier + "/5-exporter.png");
        for (QSlider *q : x.findChildren<QSlider *>())
            q->setValue(50);
        verifier("réglé à la main : Personnalisé", pre->currentIndex() == 0 && x.reglages().qualite == 50);
        ReglagesExport z = r("a.mov", "webm_vp9", 0.37);
        z.debut = 1;
        z.fin = 2;
        x.charger(z);
        y = x.reglages();
        verifier("Modifier : réglages retrouvés", y.format == z.format && std::abs(y.echelle - 0.37) < 0.001 && y.debut == 1 && y.fin == 2);
        x.close();
    }
    auto *t = new QTimer(this);
    auto *depuis = new QElapsedTimer;
    depuis->start();
    connect(t, &QTimer::timeout, this, [=, this] {
        if (!etapes->isEmpty() && depuis->elapsed() < 60000) {
            if (!etapes->first().quand())
                return;
            const Etape e = etapes->takeFirst();
            e.faire();
            depuis->restart();
            return;
        }
        if (!etapes->isEmpty())
            verifier("étape jamais atteinte", false);
        t->stop();
        QFile f(dossier + QStringLiteral("/essai_file.txt"));
        if (f.open(QIODevice::WriteOnly))
            f.write(lignes->join('\n').toUtf8() + '\n');
        f.close();
        toutArreter();
        std::_Exit(0);
    });
    t->start(50);
}
