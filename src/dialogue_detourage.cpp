#include "dialogue_detourage.h"

#include "detourage_ia.h"
#include "document.h"
#include "dossiers.h"
#include "journal_bord.h"
#include "moteur_ia.h"
#include "theme.h"

#include <QCheckBox>
#include <QCryptographicHash>
#include <QDialogButtonBox>
#include <QDir>
#include <QEventLoop>
#include <QFileInfo>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QProcess>
#include <QProgressBar>
#include <QProgressDialog>
#include <QPushButton>
#include <QVBoxLayout>

using namespace motion;

// image de la vidéo, sur laquelle on trace un cadre à la souris (fractions de l'image)
class CadreSurImage : public QWidget
{
public:
    explicit CadreSurImage(const QImage &img) : m_image(img) { setMinimumSize(560, 315); setCursor(Qt::CrossCursor); }
    QRectF cadre() const { return m_cadre.normalized(); }
    void setCadre(const QRectF &r) { m_cadre = r; update(); }

protected:
    QRectF zone() const
    {
        if (m_image.isNull())
            return rect();
        const QSizeF s = QSizeF(m_image.size()).scaled(size(), Qt::KeepAspectRatio);
        return QRectF((width() - s.width()) / 2, (height() - s.height()) / 2, s.width(), s.height());
    }
    QPointF fraction(const QPointF &p) const
    {
        const QRectF z = zone();
        return {std::clamp((p.x() - z.x()) / z.width(), 0.0, 1.0), std::clamp((p.y() - z.y()) / z.height(), 0.0, 1.0)};
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(rect(), QColor(theme::courantes().canevas));
        const QRectF z = zone();
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(z, m_image);
        const QRectF c = cadre();
        if (c.width() > 0 && c.height() > 0) {
            const QRectF e(z.x() + c.x() * z.width(), z.y() + c.y() * z.height(), c.width() * z.width(), c.height() * z.height());
            QPainterPath dehors;
            dehors.addRect(z);
            QPainterPath dedans;
            dedans.addRect(e);
            p.fillPath(dehors.subtracted(dedans), QColor(0, 0, 0, 110));
            p.setPen(QPen(QColor(theme::courantes().accent), 2));
            p.drawRect(e);
        }
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        m_depart = fraction(e->position());
        m_cadre = QRectF(m_depart, m_depart);
        update();
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (e->buttons() & Qt::LeftButton) {
            m_cadre = QRectF(m_depart, fraction(e->position()));
            update();
        }
    }

private:
    QImage m_image;
    QRectF m_cadre;
    QPointF m_depart;
};

DialogueDetourage::DialogueDetourage(Document *doc, const QString &idVideo, bool enlever, QWidget *parent)
    : QDialog(parent), m_doc(doc), m_calque(idVideo), m_enlever(enlever)
{
    setWindowTitle(enlever ? tr("Enlever un élément de la vidéo (IA)") : tr("Détourer un élément de la vidéo (IA)"));
    const Composition *c = doc->comp();
    const Calque *k = c ? c->calque(idVideo) : nullptr;
    if (!k)
        return;
    m_fichier = k->fichier;
    const double t = std::clamp(doc->temps(), k->entree, k->sortie);
    m_seconde = k->tempsSource(t);
    m_debut = std::min(k->tempsSource(k->entree), k->tempsSource(k->sortie));
    m_fin = std::max(k->tempsSource(k->entree), k->tempsSource(k->sortie));
    auto *v = new QVBoxLayout(this);
    auto *aide = new QLabel(enlever ? tr("Tracez un cadre autour de l'élément à enlever (une personne, un objet, un logo…), "
                                         "sur cette image. L'IA le retrouve dans toutes les images du calque et refait le décor "
                                         "derrière lui (pris dans les autres images, sinon inventé).")
                                    : tr("Tracez un cadre autour de l'élément à garder (une personne, un objet…), sur cette image. "
                                         "L'IA le retrouve ensuite dans toutes les images du calque : le reste devient transparent."));
    aide->setWordWrap(true);
    v->addWidget(aide);
    const QImage image = doc->rendu.imageVideo(m_fichier, m_seconde);
    m_vue = new CadreSurImage(image);
    m_vue->setObjectName("image");
    m_vue->setProperty("proportion", image.isNull() ? 1.0 : double(image.width()) / image.height());
    v->addWidget(m_vue, 1);
    m_inverse = new QCheckBox(enlever ? tr("L'élément bouge (l'IA le suit ; sinon le cadre reste en place)")
                                      : tr("Enlever l'élément (garder le reste)"));
    m_inverse->setChecked(enlever);
    v->addWidget(m_inverse);
    m_etat = new QLabel;
    m_etat->setWordWrap(true);
    m_etat->setObjectName("discret");
    v->addWidget(m_etat);
    m_barre = new QProgressBar;
    m_barre->setRange(0, 100);
    m_barre->hide();
    v->addWidget(m_barre);
    auto *bb = new QDialogButtonBox;
    m_bouton = bb->addButton(enlever ? tr("Enlever") : tr("Détourer"), QDialogButtonBox::AcceptRole);
    bb->addButton(QDialogButtonBox::Cancel);
    connect(m_bouton, &QPushButton::clicked, this, &DialogueDetourage::lancer);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    v->addWidget(bb);
    m_etat->setText(tr("Durée suivie : %1 s (tout le calque).").arg(m_fin - m_debut, 0, 'f', 1));
    resize(860, 620);
    if (const QString cadre = qEnvironmentVariable("PIXANE_ESSAI_CADRE"); !cadre.isEmpty()) {   // essais : x,y,l,h
        const QStringList n = cadre.split(QLatin1Char(','));
        if (n.size() == 4)
            m_vue->setCadre(QRectF(n[0].toDouble(), n[1].toDouble(), n[2].toDouble(), n[3].toDouble()));
    }
}

DialogueDetourage::~DialogueDetourage()
{
    if (m_processus && m_processus->state() != QProcess::NotRunning) {
        m_processus->kill();
        m_processus->waitForFinished(3000);
    }
}

bool telechargerModeles(QWidget *parent, const QVector<modelesia::Modele> &modeles, const QString &nom, const QString &licence)
{
    if (modelesia::installes(modeles))
        return true;
    QVector<modelesia::Modele> reste;
    for (const modelesia::Modele &m : modeles)
        if (!modelesia::installe(m))
            reste << m;
    const qint64 total = modelesia::taille(reste);
    const QString titre = QObject::tr("Intelligence artificielle");
    if (QMessageBox::question(parent, titre,
                              QObject::tr("« %1 » demande des modèles d'intelligence artificielle (%2 ; %3). Ils sont téléchargés une seule "
                                          "fois, pour toute la Suite Pixane ; ensuite, le calcul se fait sur cet ordinateur. Télécharger "
                                          "maintenant ?")
                                  .arg(nom, licence, QLocale().formattedDataSize(total, 0)))
        != QMessageBox::Yes)
        return false;
    QProgressDialog avancement(QObject::tr("Téléchargement des modèles…"), QObject::tr("Annuler"), 0, 1000, parent);
    avancement.setWindowModality(Qt::WindowModal);
    avancement.setMinimumDuration(0);
    qint64 fait = 0;
    for (const modelesia::Modele &m : reste) {
        TelechargementModele telechargement(m);
        QEventLoop boucle;
        bool reussi = false;
        QString erreur;
        QObject::connect(&telechargement, &TelechargementModele::progression, &avancement,
                         [&](qint64 recu, qint64) { avancement.setValue(int(std::min<qint64>(999, (fait + recu) * 1000 / std::max<qint64>(1, total)))); });
        QObject::connect(&telechargement, &TelechargementModele::fini, &boucle, [&](bool ok, const QString &e) {
            reussi = ok;
            erreur = e;
            boucle.quit();
        });
        QObject::connect(&avancement, &QProgressDialog::canceled, &telechargement, &TelechargementModele::annuler);
        telechargement.demarrer();
        if (telechargement.enCours())
            boucle.exec();
        if (!reussi) {
            if (!erreur.isEmpty())
                QMessageBox::warning(parent, titre, QObject::tr("Le téléchargement a échoué :") + QLatin1Char('\n') + erreur);
            return false;
        }
        fait += m.taille;
    }
    return true;
}

void DialogueDetourage::lancer()
{
    const QRectF r = m_vue->cadre();
    if (r.width() < 0.01 || r.height() < 0.01) {
        m_etat->setText(tr("Tracez d'abord un cadre autour de l'élément, à la souris."));
        return;
    }
    const QString programme = programmeIA();
    if (programme.isEmpty()) {
        QMessageBox::information(this, windowTitle(),
                                 tr("Le moteur IA de Pixane Motion (pixane-ia.exe) est introuvable : réinstallez Pixane Motion."));
        return;
    }
    if (m_enlever && !telechargerModeles(this, {modelesia::reperageTexte(), modelesia::lama()}, tr("Enlever un élément"),
                                   QStringLiteral("PP-OCRv4, LaMa, Apache 2.0")))
        return;
    if ((!m_enlever || m_inverse->isChecked())
        && !telechargerModeles(this, modelesia::suivi(), tr("Suivre un élément"), QStringLiteral("SAM 2.1, Meta, Apache 2.0")))
        return;
    // un fichier par demande (même vidéo, même cadre, même durée : déjà calculé, relu aussitôt)
    const QString cle = QStringLiteral("%1|%2|%3|%4|%5,%6,%7,%8").arg(QFileInfo(m_fichier).absoluteFilePath()).arg(m_debut).arg(m_fin)
                            .arg(m_seconde).arg(r.left()).arg(r.top()).arg(r.right()).arg(r.bottom());
    const QString nom = QString::fromLatin1(QCryptographicHash::hash(cle.toUtf8(), QCryptographicHash::Sha1).toHex().left(16));
    const QString dossier = dossiers::travail(QStringLiteral("detourage"));
    const QString masques = QDir(dossier).filePath(nom + QStringLiteral(".masques"));
    m_sortie = m_enlever ? QDir(dossier).filePath(nom + (m_inverse->isChecked() ? QStringLiteral("-suivi") : QStringLiteral("-fixe")) +
                                                  QStringLiteral(".texte"))
                         : masques;
    const QString zone = QStringLiteral("%1,%2,%3,%4").arg(r.left(), 0, 'f', 5).arg(r.top(), 0, 'f', 5).arg(r.right(), 0, 'f', 5).arg(r.bottom(), 0, 'f', 5);
    QStringList args;
    if (m_enlever) {
        // « texte » en mode rectangle : décor pris dans les autres images, sinon inventé (LaMa) ; « suivre= » : il bouge
        const QDir m(dossierModelesIA());
        args = {QStringLiteral("texte"), QDir::toNativeSeparators(m_fichier), m.filePath(QStringLiteral("pp-ocrv4-det.onnx")),
                m.filePath(QStringLiteral("lama-pixane.onnx")), QDir::toNativeSeparators(m_sortie), QString::number(m_debut, 'f', 4),
                QString::number(m_fin, 'f', 4), QStringLiteral("rectangle"), zone};
        if (m_inverse->isChecked())
            args << QStringLiteral("suivre=%1|%2|%3").arg(dossierModelesIA(), QString::number(m_seconde, 'f', 4), QDir::toNativeSeparators(masques));
    } else {
        args = {QStringLiteral("suivre"), QDir::toNativeSeparators(m_fichier), dossierModelesIA(), QDir::toNativeSeparators(m_sortie),
                QString::number(m_debut, 'f', 4), QString::number(m_fin, 'f', 4), QString::number(m_seconde, 'f', 4), zone};
    }
    m_bouton->setEnabled(false);
    m_vue->setEnabled(false);
    m_barre->setValue(0);
    m_barre->show();
    m_etat->setText(m_enlever ? tr("L'IA enlève l'élément image par image… (la carte graphique est utilisée si possible)")
                              : tr("L'IA suit l'élément image par image… (la carte graphique est utilisée si possible)"));
    if (!m_enlever) {
        demarrer(programme, args);
        return;
    }
    // ce que LaMa invente est redessiné par une plus grosse IA quand le moteur de la Suite l'a (comme Pixane Video) :
    // l'IA vidéo d'abord, sinon Flux Fill ; sans elles, l'effacement garde LaMa seul
    const QString texte = m_etat->text();
    m_etat->setText(tr("Préparation du moteur IA… (jusqu'à quelques minutes la première fois)"));
    auto &moteur = moteuria::Moteur::instance();
    auto suite = [this, programme, args, texte](const char *option, const QString &valeur) {
        m_etat->setText(valeur.isEmpty() ? texte + QLatin1Char(' ') + tr("Finition en haute définition indisponible : le décor inventé sera plus flou.")
                                         : texte + QLatin1Char(' ') + tr("Puis une plus grosse IA redessine le décor inventé : cela peut durer plusieurs minutes."));
        const QStringList a = valeur.isEmpty() ? args : args + QStringList{QLatin1String(option) + valeur};
        if (!m_plaque.isEmpty())
            m_secours = a; // Pixane Video plus ancien : « plaque= » inconnu, recommencer sans
        demarrer(programme, a + m_plaque);
    };
    // grand élément immobile : sur un plan fixe, le décor est inventé une seule fois et cette image sert à tout le plan ;
    // pixane-ia vérifie que le plan convient, sinon la finition habituelle suit
    // (« L'élément bouge » est coché d'origine : pixane-ia mesure s'il bouge vraiment)
    const bool grand = r.width() * r.height() >= 0.04;
    QString contour;
    if (grand && !m_inverse->isChecked() && modelesia::installes(modelesia::suivi()))
        contour = QStringLiteral("contour=%1|%2|%3").arg(dossierModelesIA(), QString::number(m_seconde, 'f', 4),
                                                        QDir::toNativeSeparators(QDir(dossier).filePath(nom + QStringLiteral("-contour.masques"))));
    m_secours.clear();
    moteur.preparer(this, [this, &moteur, suite, grand, contour](const QString &flux) {
        m_plaque.clear();
        if (grand) {
            m_plaque << QStringLiteral("plaque=") + (flux.isEmpty() ? QStringLiteral("-") : flux);
            if (!contour.isEmpty())
                m_plaque << contour;
        }
        if (!moteuria::finitionPossible()) {
            suite("affiner=", flux);
            return;
        }
        moteur.preparerVideo(this, [suite, flux](const QString &v) {
            if (v.isEmpty())
                suite("affiner=", flux);
            else
                suite("video=", v);
        });
    });
}

void DialogueDetourage::demarrer(const QString &programme, const QStringList &args)
{
    m_processus = new QProcess(this);
    m_processus->setWorkingDirectory(QFileInfo(programme).absolutePath());
    m_processus->setProcessChannelMode(QProcess::MergedChannels);
    connect(m_processus, &QProcess::readyRead, this, [this] {
        while (m_processus->canReadLine()) {
            const QString l = QString::fromUtf8(m_processus->readLine()).trimmed();
            if (l.startsWith(QLatin1String("progression ")))
                m_barre->setValue(l.mid(12).toInt());
        }
    });
    connect(m_processus, &QProcess::finished, this, [this](int code) { fini(code); });
    jb::ecrire(jb::Partie::IA, jb::Niveau::Info, "détourage IA : %d argument(s)", int(args.size()));
    m_processus->start(programme, args);
}

void DialogueDetourage::fini(int code)
{
    m_barre->hide();
    m_bouton->setEnabled(true);
    m_vue->setEnabled(true);
    FichierMasques f;
    FichierRetouches fr;
    if (code == 2 && m_enlever && !m_secours.isEmpty()) { // 2 : demande refusée par pixane-ia (pas un arrêt)
        const QStringList a = m_secours;
        const QString programme = m_processus->program();
        jb::ecrire(jb::Partie::IA, jb::Niveau::Info, "effacement : refait sans l'image unique (code %d)", code);
        m_secours.clear();
        m_processus->deleteLater();
        m_bouton->setEnabled(false);
        m_vue->setEnabled(false);
        m_barre->show();
        demarrer(programme, a);
        return;
    }
    if (code != 0 || !(m_enlever ? fr.ouvrir(m_sortie) : f.ouvrir(m_sortie))) {
        const QString sortie = QString::fromUtf8(m_processus->readAll()).trimmed();
        jb::ecrire(jb::Partie::IA, jb::Niveau::Erreur, "détourage IA en échec (code %d) : %s", code, qUtf8Printable(sortie));
        m_etat->setText(tr("Le détourage n'a pas abouti (code %1). %2").arg(code).arg(sortie.right(200)));
        return;
    }
    const QString id = m_calque, sortie = m_sortie;
    const bool inverse = m_inverse->isChecked(), enlever = m_enlever;
    m_doc->modifier(enlever ? tr("Enlever un élément (IA)") : tr("Détourer (IA)"), [&](Projet &p) {
        Composition *c = p.composition(p.active);
        if (const int i = c ? c->indice(id) : -1; i >= 0) {
            if (enlever) {
                c->calques[i].retouche_ia = sortie;
            } else {
                c->calques[i].masque_ia = sortie;
                c->calques[i].masque_ia_inverse = inverse;
            }
        }
    });
    accept();
}
