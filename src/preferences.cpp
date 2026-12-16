#include "preferences.h"

#include "dossiers.h"
#include "langue.h"
#include "dialogue_traduire.h"
#include "media.h"
#include "puissance.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QTabWidget>
#include <QVBoxLayout>

DialoguePreferences::DialoguePreferences(QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("Préférences"));
    QSettings r;
    auto *onglets = new QTabWidget;
    auto page = [&](const QString &nom) {
        auto *w = new QWidget;
        auto *f = new QFormLayout(w);
        f->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        onglets->addTab(w, nom);
        return f;
    };
    auto note = [](const QString &t) {
        auto *l = new QLabel(t);
        l->setWordWrap(true);
        l->setEnabled(false);
        return l;
    };

    // ---- affichage
    QFormLayout *f = page(tr("Affichage"));
    m_theme = new QComboBox;
    m_theme->addItem(tr("Comme Windows"), "auto");
    m_theme->addItem(tr("Clair"), "clair");
    m_theme->addItem(tr("Sombre"), "sombre");
    m_theme->setCurrentIndex(std::max(0, m_theme->findData(r.value("affichage/theme", "auto").toString())));
    f->addRow(tr("Thème"), m_theme);
    m_langue = new QComboBox;
    remplirLangues(r.value("langue", langue::AUTO).toString());
    auto *traduire = new QPushButton(tr("Traduire dans une autre langue…"));
    traduire->setToolTip(tr("Traduire %1 dans votre langue, sans savoir programmer : un classeur à remplir, "
                            "à essayer tout de suite, puis à envoyer pour une prochaine version.")
                             .arg(QStringLiteral("Pixane Motion")));
    connect(traduire, &QPushButton::clicked, this, [this] {
        QString code;
        if (!traduire::ouvrir(this, QStringLiteral("Pixane Motion"), &code))
            return;
        m_traductionChargee = true;
        remplirLangues(code.isEmpty() ? m_langue->currentData().toString() : code);
    });
    auto *ligneLangue = new QHBoxLayout;
    ligneLangue->addWidget(m_langue, 1);
    ligneLangue->addWidget(traduire);
    f->addRow(tr("Langue"), ligneLangue);
    m_echelle = new QComboBox;
    for (int pc : {75, 85, 100, 115, 125, 150, 175, 200})
        m_echelle->addItem(QStringLiteral("%1 %").arg(pc), pc);
    m_echelle->setCurrentIndex(std::max(0, m_echelle->findData(r.value("echelle_interface", 100).toInt())));
    f->addRow(tr("Taille de l'interface"), m_echelle);
    f->addRow(note(tr("La langue et la taille de l'interface changent au prochain démarrage de Pixane Motion.")));

    // ---- aperçu
    f = page(tr("Aperçu"));
    m_qualite = new QComboBox;
    m_qualite->addItem(tr("Pleine qualité"), 1.0);
    m_qualite->addItem(tr("Moitié"), 0.5);
    m_qualite->addItem(tr("Quart"), 0.25);
    m_qualite->setCurrentIndex(std::max(0, m_qualite->findData(r.value("apercu/qualite", 0.5).toDouble())));
    f->addRow(tr("Qualité de l'aperçu"), m_qualite);
    f->addRow(note(tr("Moitié ou quart : lecture plus fluide des compositions lourdes. L'exportation est toujours en "
                      "pleine qualité.")));
    m_materiel = new QCheckBox(tr("Décoder les vidéos par la carte graphique"));
    m_materiel->setChecked(motion::Videos::materiel());
    f->addRow(m_materiel);
    f->addRow(note(tr("Soulage le processeur (utile s'il est peu puissant). Sur un processeur récent, le décodage par "
                      "le processeur est souvent plus rapide.")));

    // ---- dossiers
    f = page(tr("Dossiers"));
    const dossiers::Genre genres[4] = {dossiers::Genre::Projets, dossiers::Genre::Exportations,
                                       dossiers::Genre::Sauvegardes, dossiers::Genre::Travail};
    const QString noms[4] = {tr("Projets"), tr("Exportations"), tr("Sauvegardes automatiques"), tr("Travail")};
    for (int i = 0; i < 4; ++i) {
        auto *ligne = new QWidget;
        auto *h = new QHBoxLayout(ligne);
        h->setContentsMargins(0, 0, 0, 0);
        m_dossiers[i] = new QLineEdit(QDir::toNativeSeparators(dossiers::dossier(genres[i])));
        auto *choisir = new QPushButton(tr("Choisir…"));
        auto *base = new QPushButton(tr("Par défaut"));
        base->setToolTip(QDir::toNativeSeparators(dossiers::defaut(genres[i])));
        QLineEdit *champ = m_dossiers[i];
        const dossiers::Genre g = genres[i];
        connect(choisir, &QPushButton::clicked, this, [this, champ] {
            const QString d = QFileDialog::getExistingDirectory(this, tr("Choisir un dossier"), champ->text());
            if (!d.isEmpty())
                champ->setText(QDir::toNativeSeparators(d));
        });
        connect(base, &QPushButton::clicked, this, [champ, g] { champ->setText(QDir::toNativeSeparators(dossiers::defaut(g))); });
        h->addWidget(m_dossiers[i], 1);
        h->addWidget(choisir);
        h->addWidget(base);
        f->addRow(noms[i], ligne);
    }
    {
        auto *ligne = new QWidget;
        auto *h = new QHBoxLayout(ligne);
        h->setContentsMargins(0, 0, 0, 0);
        m_tailleTravail = new QLabel;
        auto majTaille = [this] {
            const double mo = dossiers::taille(dossiers::dossier(dossiers::Genre::Travail)) / 1048576.0;
            m_tailleTravail->setText(tr("Le dossier de travail occupe %1 Mo.").arg(QLocale().toString(mo, 'f', 1)));
        };
        majTaille();
        auto *vider = new QPushButton(tr("Vider le dossier de travail"));
        connect(vider, &QPushButton::clicked, this, [this, majTaille] {
            if (QMessageBox::question(this, tr("Vider le dossier de travail"),
                                      tr("Effacer les fichiers de travail ? Les projets et les exportations finies ne "
                                         "sont pas touchés.")) == QMessageBox::Yes)
                dossiers::vider(dossiers::dossier(dossiers::Genre::Travail));
            majTaille();
        });
        h->addWidget(m_tailleTravail, 1);
        h->addWidget(vider);
        f->addRow(ligne);
    }

    // ---- intelligence artificielle : un seul choix pour toute la Suite
    f = page(tr("Intelligence artificielle"));
    m_puissance = new QComboBox;
    const QString minimum = tr("Minimum"), normal = tr("Normal"), maximum = tr("Maximum");
    m_puissance->addItem(tr("Automatique (ce PC → %1)").arg(puissance::conseille() == QLatin1String("minimum") ? minimum : normal),
                         QStringLiteral("auto"));
    m_puissance->addItem(minimum, QStringLiteral("minimum"));
    m_puissance->addItem(normal, QStringLiteral("normal"));
    m_puissance->addItem(maximum, QStringLiteral("maximum"));
    m_puissance->setCurrentIndex(std::max(0, m_puissance->findData(puissance::choix())));
    m_puissance->setToolTip(tr("Le même choix vaut pour toute la Suite Pixane. Il change tout de suite, même pendant un "
                               "calcul. La mémoire vive utilisée reste presque la même."));
    f->addRow(tr("Puissance de l'IA"), m_puissance);
    auto *notePuissance = note(QString());
    auto expliquer = [this, notePuissance] {
        QString n = m_puissance->currentData().toString();
        if (n == QLatin1String("auto"))
            n = puissance::conseille();
        notePuissance->setText(
            n == QLatin1String("minimum")
                ? tr("⚠ Les calculs prennent environ deux fois plus de temps, parfois plus. Le processeur et la carte "
                     "graphique sont limités : le PC reste utilisable, chauffe moins et fait moins de bruit.")
            : n == QLatin1String("maximum")
                ? tr("⚠ Le plus rapide, mais les autres logiciels peuvent ramer pendant un calcul. Le PC chauffe et ses "
                     "ventilateurs s'entendent.")
                : tr("Les calculs vont à pleine vitesse, mais laissent passer les autres logiciels d'abord."));
    };
    connect(m_puissance, &QComboBox::currentIndexChanged, this, expliquer);
    expliquer();
    f->addRow(QString(), notePuissance);

    // ---- sauvegarde
    f = page(tr("Sauvegarde"));
    m_sauvegarde = new QComboBox;
    m_sauvegarde->addItem(tr("Chaque minute"), 1);
    m_sauvegarde->addItem(tr("Toutes les 2 minutes"), 2);
    m_sauvegarde->addItem(tr("Toutes les 5 minutes"), 5);
    m_sauvegarde->addItem(tr("Toutes les 10 minutes"), 10);
    m_sauvegarde->addItem(tr("Jamais"), 0);
    m_sauvegarde->setCurrentIndex(std::max(0, m_sauvegarde->findData(r.value("projets/sauvegarde_minutes", 1).toInt())));
    f->addRow(tr("Sauvegarde automatique"), m_sauvegarde);
    f->addRow(note(tr("Une copie du projet modifié est gardée dans le dossier des sauvegardes automatiques. Si Pixane "
                      "Motion ne se ferme pas normalement (plantage, coupure de courant), il propose de la récupérer "
                      "au démarrage suivant.")));
    auto *viderRecents = new QPushButton(tr("Vider la liste des projets récents"));
    connect(viderRecents, &QPushButton::clicked, this, [viderRecents] {
        QSettings().remove("projets/recents");
        viderRecents->setEnabled(false);
    });
    viderRecents->setEnabled(!r.value("projets/recents").toStringList().isEmpty());
    f->addRow(viderRecents);

    // ---- mises à jour
    f = page(tr("Mises à jour"));
    m_majAuto = new QCheckBox(tr("Vérifier les mises à jour au démarrage"));
    m_majAuto->setChecked(r.value("maj_auto", false).toBool());
    f->addRow(m_majAuto);
    f->addRow(note(tr("Une nouvelle version est montrée avec ses nouveautés ; rien n'est installé sans votre accord. "
                      "L'installateur est vérifié par la signature de la Suite Pixane.")));

    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(boutons, &QDialogButtonBox::accepted, this, [this] {
        enregistrer();
        accept();
    });
    connect(boutons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto *lay = new QVBoxLayout(this);
    lay->addWidget(onglets, 1);
    lay->addWidget(boutons);
    const int m = fontMetrics().horizontalAdvance(QLatin1Char('M'));
    resize(m * 72, m * 30);
}

void DialoguePreferences::remplirLangues(const QString &choix)
{
    m_langue->clear();
    m_langue->addItem(tr("Comme Windows"), langue::AUTO);
    for (const langue::Info &l : langue::disponibles())
        m_langue->addItem(langue::libelle(l), l.code);
    m_langue->setCurrentIndex(std::max(0, m_langue->findData(choix)));
}

void DialoguePreferences::enregistrer()
{
    puissance::regler(m_puissance->currentData().toString());
    QSettings r;
    r.setValue("affichage/theme", m_theme->currentData());
    if (r.value("langue", langue::AUTO).toString() != m_langue->currentData().toString() || m_traductionChargee) {
        r.setValue("langue", m_langue->currentData());
        m_redemarrage = true;
    }
    if (r.value("echelle_interface", 100).toInt() != m_echelle->currentData().toInt()) {
        r.setValue("echelle_interface", m_echelle->currentData());
        m_redemarrage = true;
    }
    r.setValue("apercu/qualite", m_qualite->currentData());
    r.setValue("decodage_materiel", m_materiel->isChecked());
    motion::Videos::utiliserMateriel(m_materiel->isChecked());
    const dossiers::Genre genres[4] = {dossiers::Genre::Projets, dossiers::Genre::Exportations,
                                       dossiers::Genre::Sauvegardes, dossiers::Genre::Travail};
    for (int i = 0; i < 4; ++i)
        if (QDir::cleanPath(QDir::fromNativeSeparators(m_dossiers[i]->text())) != QDir::cleanPath(dossiers::dossier(genres[i])))
            dossiers::regler(genres[i], m_dossiers[i]->text());
    r.setValue("projets/sauvegarde_minutes", m_sauvegarde->currentData());
    r.setValue("maj_auto", m_majAuto->isChecked());
}
