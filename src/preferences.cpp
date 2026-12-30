#include "preferences.h"
#include "carte3d.h"
#include "dialogue_detourage.h"
#include "moteur_ia.h"

#include "dossiers.h"
#include "langue.h"
#include "dialogue_traduire.h"
#include "pages_options.h"
#include "temps_affiche.h"
#include "theme.h"
#include "media.h"
#include "puissance.h"
#include "assistant.h"

#include <QCheckBox>
#include <QClipboard>
#include <QCompleter>
#include <QFontComboBox>
#include <QGridLayout>
#include <QGuiApplication>
#include <QScreen>
#include <QSpinBox>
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
    auto *lay = new QVBoxLayout(this);
    // comme TwinPanel : les rubriques en liste à gauche, la page à droite
    QTabWidget *onglets = options::rubriques(this, lay);
    auto page = [onglets](const QString &nom) { return options::page(onglets, nom); };
    auto note = [this](const QString &t) { return options::note(t, this); };

    // ---- affichage
    QFormLayout *f = page(tr("Affichage"));
    m_langue = new QComboBox;
    remplirLangues(r.value("langue", langue::AUTO).toString());
    f->addRow(tr("Langue"), m_langue);
    f->addRow(options::depliable(tr("Traduire %1 dans une autre langue").arg(QStringLiteral("Pixane Motion")),
                                 traduire::panneau(this, QStringLiteral("Pixane Motion"),
                                                   [this](const QString &code) {
                                                       m_traductionChargee = true;
                                                       remplirLangues(code.isEmpty() ? m_langue->currentData().toString() : code);
                                                   }),
                                 this));
    m_theme = new QComboBox;
    m_theme->addItem(tr("Comme Windows"), "auto");
    m_theme->addItem(tr("Clair"), "clair");
    m_theme->addItem(tr("Sombre"), "sombre");
    m_theme->setCurrentIndex(std::max(0, m_theme->findData(r.value("affichage/theme", "auto").toString())));
    f->addRow(tr("Thème"), m_theme);
    // police et taille du texte, côte à côte (comme TwinPanel), appliquées tout de suite
    m_police = new QFontComboBox;
    m_police->setEditable(true);
    m_police->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_police->setMinimumContentsLength(12);
    m_police->setCurrentIndex(-1);
    m_police->lineEdit()->setPlaceholderText(tr("Segoe UI, celle de Pixane"));
    m_police->setEditText(theme::police());
    m_police->completer()->setFilterMode(Qt::MatchContains);
    m_police->completer()->setCompletionMode(QCompleter::PopupCompletion);
    m_tailleTexte = new QSpinBox;
    m_tailleTexte->setRange(9, 28);
    m_tailleTexte->setValue(theme::tailleTexte());
    auto *ligneTexte = new QGridLayout;
    auto *lp = new QLabel(tr("Police (vide : Segoe UI, celle de Pixane)"));
    lp->setWordWrap(true); // grand texte : passe à la ligne plutôt que de toucher « Taille »
    ligneTexte->addWidget(lp, 0, 0, Qt::AlignBottom);
    ligneTexte->addWidget(new QLabel(tr("Taille")), 0, 1, Qt::AlignBottom);
    ligneTexte->addWidget(m_police, 1, 0);
    ligneTexte->addWidget(m_tailleTexte, 1, 1);
    ligneTexte->setColumnStretch(0, 1);
    ligneTexte->setColumnMinimumWidth(1, fontMetrics().horizontalAdvance(QLatin1Char('M')) * 8);
    f->addRow(ligneTexte);
    m_echelle = new QComboBox;
    for (int pc : {75, 85, 100, 115, 125, 150, 175, 200})
        m_echelle->addItem(QStringLiteral("%1 %").arg(pc), pc);
    m_echelle->setCurrentIndex(std::max(0, m_echelle->findData(r.value("echelle_interface", 100).toInt())));
    f->addRow(tr("Taille de l'interface (en plus de celle de Windows)"), m_echelle);
    f->addRow(note(tr("La langue et la taille de l'interface changent au prochain démarrage de Pixane Motion ; le "
                      "reste, police et taille du texte comprises, tout de suite.")));
    m_temps = new QComboBox;
    for (const auto t : {temps_affiche::Facon::Secondes, temps_affiche::Facon::Images, temps_affiche::Facon::Numero})
        m_temps->addItem(temps_affiche::nom(t), int(t));
    m_temps->setCurrentIndex(m_temps->findData(int(temps_affiche::facon())));
    f->addRow(tr("Affichage du temps"), m_temps);
    f->addRow(note(tr("Sur la règle de la ligne de temps et sous l'image. Aussi : clic droit sur la règle. Le projet et les images clés ne changent pas.")));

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
    m_carte3d = new QCheckBox(tr("Calculer la 3D par la carte graphique"));
    m_carte3d->setChecked(motion::carte3d::active());
    m_carte3d->setToolTip(tr("Beaucoup plus rapide pour les objets 3D, à l'aperçu et à l'exportation. Si la carte ne convient pas, le processeur calcule."));
    f->addRow(m_carte3d);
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
    {
        auto *finition = new QCheckBox(tr("Redessiner en haute définition le décor inventé"), this);
        finition->setChecked(moteuria::finitionVoulue());
        connect(this, &QDialog::accepted, finition, [finition] {
            moteuria::setFinitionVoulue(finition->isChecked());
            moteuria::setAffinageVoulu(finition->isChecked());
        });
        f->addRow(tr("Enlever un élément"), finition);
        f->addRow(QString(), note(tr("Pour « Enlever un élément » : une plus grosse IA (l'IA vidéo Wan VACE, sinon Flux Fill) refait ce qui n'est visible dans aucune image. Bien plus net, mais plusieurs minutes de calcul. Demande le moteur IA de la Suite avec ces modèles (installés depuis Pixane Photo ou Pixane Video) ; sans eux, ce réglage ne change rien.")));
    }
    {
        // modèles de « Détourer » et « Enlever un élément » (communs à la Suite)
        const QVector<modelesia::Modele> tous = QVector<modelesia::Modele>{modelesia::reperageTexte(), modelesia::lama()} + modelesia::suivi();
        auto *ligne = new QWidget;
        auto *h = new QHBoxLayout(ligne);
        h->setContentsMargins(0, 0, 0, 0);
        auto *etat = new QLabel;
        auto *bouton = new QPushButton(tr("Télécharger…"));
        auto montrer = [etat, bouton, tous] {
            const bool la = modelesia::installes(tous);
            etat->setText(la ? tr("Installés (%1)").arg(QLocale().formattedDataSize(modelesia::taille(tous), 0)) : tr("Pas installés"));
            bouton->setVisible(!la);
        };
        connect(bouton, &QPushButton::clicked, this, [this, tous, montrer] {
            telechargerModeles(this, tous, tr("Détourer") + QStringLiteral(", ") + tr("Enlever un élément"),
                               QStringLiteral("PP-OCRv4, LaMa, SAM 2.1, Apache 2.0"));
            montrer();
        });
        montrer();
        h->addWidget(etat, 1);
        h->addWidget(bouton);
        f->addRow(tr("Modèles d'IA"), ligne);
    }
    {
        // pilotage par un assistant IA (protocole MCP, voir assistant.h)
        m_assistant = new QCheckBox(tr("Laisser un assistant IA piloter Pixane Motion"), this);
        m_assistant->setChecked(assistant::actif());
        f->addRow(tr("Assistant IA"), m_assistant);
        f->addRow(QString(), note(tr("Claude, Codex, Gemini CLI, LM Studio ou un autre assistant compatible MCP peut alors lire le "
                                     "projet, ajouter des calques, des images clés, des effets, des animations, voir le résultat "
                                     "et exporter. Seulement sur cet ordinateur, protégé par une clé. Chaque changement va "
                                     "dans l'historique (Ctrl+Z) et dans le panneau « Changements de l'assistant », où "
                                     "vous pouvez tout refuser.")));
        auto *copier = new QPushButton(tr("Copier le texte d'installation"), this);
        copier->setToolTip(tr("Texte à suivre pour brancher vous-même un assistant (Claude, Codex, Gemini CLI, LM Studio, autre)"));
        connect(copier, &QPushButton::clicked, this, [this] {
            QGuiApplication::clipboard()->setText(assistant::texteInstallation());
            QMessageBox::information(this, tr("Assistant IA"),
                                     tr("Texte copié. Collez-le dans votre assistant, ou suivez-le :") + QStringLiteral("\n\n")
                                         + assistant::texteInstallation());
        });
        // branchement en un clic : Pixane Motion fait lui-même ce que dit le texte d'installation
        m_dossierClaude = new QLineEdit(QDir::toNativeSeparators(assistant::dossierClaudeCode()));
        m_dossierClaude->setToolTip(tr("Claude Code s'ouvre toujours dans ce dossier, quel que soit le projet ouvert : il y retrouve "
                                       "sa mémoire, ses consignes et ses conversations"));
        auto *parcourir = new QPushButton(tr("Parcourir…"));
        connect(parcourir, &QPushButton::clicked, this, [this] {
            const QString d = QFileDialog::getExistingDirectory(this, tr("Choisir un dossier"), m_dossierClaude->text());
            if (!d.isEmpty())
                m_dossierClaude->setText(QDir::toNativeSeparators(d));
        });
        auto *ligneDossier = new QHBoxLayout;
        ligneDossier->addWidget(m_dossierClaude, 1);
        ligneDossier->addWidget(parcourir);
        f->addRow(tr("Dossier de Claude Code"), ligneDossier);
        auto brancher = [this](const QString &titre, assistant::Branchement (*faire)()) {
            QGuiApplication::setOverrideCursor(Qt::WaitCursor);
            const assistant::Branchement b = faire();
            QGuiApplication::restoreOverrideCursor();
            QString message = b.message;
            if (b.ok && !m_assistant->isChecked()) {
                m_assistant->setChecked(true); // sans la case, l'assistant ne pourrait rien faire
                message += QStringLiteral("\n\n")
                           + tr("La case « Laisser un assistant IA piloter Pixane Motion » est cochée : cliquez OK dans "
                                "les Préférences pour la garder.");
            }
            if (b.ok)
                QMessageBox::information(this, titre, message);
            else
                QMessageBox::warning(this, titre, message);
        };
        auto *brancherCode = new QPushButton(tr("Brancher à Claude Code"), this);
        brancherCode->setToolTip(tr("Inscrit Pixane Motion dans Claude Code, pour tous les dossiers (remplace un ancien "
                                    "branchement)"));
        connect(brancherCode, &QPushButton::clicked, this,
                [=] { brancher(tr("Brancher à Claude Code"), &assistant::brancherClaudeCode); });
        auto *brancherDesktop = new QPushButton(tr("Brancher à Claude Desktop"), this);
        brancherDesktop->setToolTip(tr("Ajoute Pixane Motion dans la configuration de Claude Desktop (le reste est gardé)"));
        connect(brancherDesktop, &QPushButton::clicked, this,
                [=] { brancher(tr("Brancher à Claude Desktop"), &assistant::brancherClaudeDesktop); });
        auto *ligneBrancher = new QHBoxLayout;
        ligneBrancher->setSpacing(fontMetrics().height() / 2);
        ligneBrancher->addWidget(brancherCode);
        ligneBrancher->addWidget(brancherDesktop);
        ligneBrancher->addStretch(1);
        f->addRow(QString(), ligneBrancher);
        auto *ligneAutres = new QHBoxLayout;
        ligneAutres->setSpacing(fontMetrics().height() / 2);
        const struct {
            QString titre, nom;
            assistant::Branchement (*faire)();
        } autres[] = {{tr("Brancher à Codex"), QStringLiteral("Codex"), &assistant::brancherCodex},
                      {tr("Brancher à Gemini CLI"), QStringLiteral("Gemini CLI"), &assistant::brancherGemini},
                      {tr("Brancher à LM Studio"), QStringLiteral("LM Studio"), &assistant::brancherLmStudio}};
        for (const auto &a : autres) {
            auto *b = new QPushButton(a.titre, this);
            b->setToolTip(tr("Ajoute Pixane Motion dans la configuration de %1 (le reste est gardé)").arg(a.nom));
            connect(b, &QPushButton::clicked, this, [=] { brancher(a.titre, a.faire); });
            ligneAutres->addWidget(b);
        }
        ligneAutres->addStretch(1);
        f->addRow(QString(), ligneAutres);
        auto *ligneAssistant = new QHBoxLayout;
        ligneAssistant->addWidget(copier);
        ligneAssistant->addStretch(1);
        f->addRow(QString(), ligneAssistant);
    }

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
    lay->addWidget(boutons);
    // taille de TwinPanel (1060 × 720 en points de texte), sans dépasser l'écran ; les pages défilent
    const QFontMetrics fm = fontMetrics();
    const QRect ecran = (parent ? parent->screen() : QGuiApplication::primaryScreen())->availableGeometry();
    setMinimumSize(std::min(fm.horizontalAdvance(QLatin1Char('M')) * 64, ecran.width()), std::min(fm.height() * 30, ecran.height()));
    resize(std::min(fm.horizontalAdvance(QLatin1Char('M')) * 84, ecran.width() - fm.height() * 2),
           std::min(fm.height() * 44, ecran.height() - fm.height() * 3));
    options::ajusterLargeur(this, onglets);
    onglets->setCurrentIndex(std::clamp(r.value("preferences/onglet", 0).toInt(), 0, onglets->count() - 1));
    connect(onglets, &QTabWidget::currentChanged, this, [](int i) { QSettings().setValue("preferences/onglet", i); });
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
    r.setValue("affichage/police", m_police->currentText().trimmed());
    r.setValue("affichage/taille_texte", m_tailleTexte->value());
    if (r.value("langue", langue::AUTO).toString() != m_langue->currentData().toString() || m_traductionChargee) {
        r.setValue("langue", m_langue->currentData());
        m_redemarrage = true;
    }
    if (r.value("echelle_interface", 100).toInt() != m_echelle->currentData().toInt()) {
        r.setValue("echelle_interface", m_echelle->currentData());
        m_redemarrage = true;
    }
    temps_affiche::regler(temps_affiche::Facon(m_temps->currentData().toInt()));
    r.setValue("apercu/qualite", m_qualite->currentData());
    r.setValue("decodage_materiel", m_materiel->isChecked());
    motion::Videos::utiliserMateriel(m_materiel->isChecked());
    r.setValue("carte_3d", m_carte3d->isChecked());
    motion::carte3d::activer(m_carte3d->isChecked());
    const dossiers::Genre genres[4] = {dossiers::Genre::Projets, dossiers::Genre::Exportations,
                                       dossiers::Genre::Sauvegardes, dossiers::Genre::Travail};
    for (int i = 0; i < 4; ++i)
        if (QDir::cleanPath(QDir::fromNativeSeparators(m_dossiers[i]->text())) != QDir::cleanPath(dossiers::dossier(genres[i])))
            dossiers::regler(genres[i], m_dossiers[i]->text());
    r.setValue("projets/sauvegarde_minutes", m_sauvegarde->currentData());
    r.setValue("maj_auto", m_majAuto->isChecked());
    assistant::setActif(m_assistant->isChecked());
    assistant::setDossierClaudeCode(m_dossierClaude->text());
}
