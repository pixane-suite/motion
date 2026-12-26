#include "dialogue_export.h"

#include "media.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMessageBox>
#include <QLabel>
#include <QLocale>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QVBoxLayout>

#include <cmath>

using namespace motion;

static QString trm(const char *s)
{
    return QCoreApplication::translate("motion", s);
}

namespace {

constexpr int PERSONNALISEE = -1;                   // taille en pourcentage

struct Prereglage {
    QString cle, nom, format;
    int cote = 0;                                   // petit côté de l'image ; 0 = comme la composition ; -1 = « echelle »
    int qualite = 80;
    bool alpha = false, son = true;
    double echelle = 1;
};

QVector<Prereglage> fournis()
{
    auto tr = [](const char *s) { return QCoreApplication::translate("DialogueExport", s); };
    return {
        {"youtube", tr("YouTube"), "mp4_h264", 0, 85},
        {"reseaux", tr("Instagram, TikTok, Facebook"), "mp4_h264", 1080, 80},
        {"famille", tr("Téléphone, télévision, famille"), "mp4_h264", 1080, 75},
        {"montage", tr("À poser sur une vidéo (transparent)"), "mov_prores_4444", 0, 80, true},
        {"site", tr("Pour un site web (transparent)"), "webm_vp9", 0, 80, true},
        {"gif", tr("GIF pour les messages"), "gif", 480, 80},
        {"maximum", tr("Qualité maximale (montage)"), "mov_prores_hq", 0, 80},
    };
}

QJsonObject lireObjet(const char *cle)
{
    return QJsonDocument::fromJson(QSettings().value(QLatin1String(cle)).toByteArray()).object();
}

void ecrireObjet(const char *cle, const QJsonObject &o)
{
    QSettings().setValue(QLatin1String(cle), QJsonDocument(o).toJson(QJsonDocument::Compact));
}

QVector<Prereglage> personnels()
{
    QVector<Prereglage> l;
    const QJsonObject o = lireObjet("export/mes_prereglages");
    for (auto it = o.begin(); it != o.end(); ++it) {
        const QJsonObject x = it.value().toObject();
        l.append({QStringLiteral("perso:") + it.key(), it.key(), x["format"].toString(), x["cote"].toInt(), x["qualite"].toInt(80),
                  x["alpha"].toBool(), x["son"].toBool(true), x["echelle"].toDouble(1)});
    }
    return l;
}

QString cleVitesse(const Composition &c, const ReglagesExport &r) { return c.id + '|' + r.format; }
QString cleTaille(const ReglagesExport &r) { return QStringLiteral("%1|%2|%3").arg(r.format).arg((r.qualite + 5) / 10).arg(r.alpha ? 1 : 0); }

QString cheminPropre(const QString &f) { return QDir::cleanPath(QDir::fromNativeSeparators(f)); }

} // namespace

void DialogueExport::noter(const ReglagesExport &r, const Composition &c, int images, qint64 ms)
{
    const FormatExport *f = formatExport(r.format);
    const double pixels = c.largeur * r.echelle * c.hauteur * r.echelle * images;
    if (!f || pixels <= 0 || f->genre == GenreExport::Son)
        return;
    auto noterDans = [](const char *cle, const QString &nom, double v) {
        QJsonObject o = lireObjet(cle);
        if (o.size() > 200)                         // les anciennes compositions n'ont plus d'intérêt
            o = {};
        o[nom] = v;
        ecrireObjet(cle, o);
    };
    noterDans("export/vitesses", cleVitesse(c, r), double(ms) / pixels);
    if (const qint64 octets = f->genre == GenreExport::Images ? 0 : QFileInfo(r.fichier).size(); octets > 0)
        noterDans("export/tailles", cleTaille(r), double(octets) / pixels);
}

DialogueExport::DialogueExport(const Projet &p, const Composition &c, const QString &cheminProjet, QWidget *parent)
    : QDialog(parent), m_comp(c)
{
    m_aDuSon = aDuSon(p, c);
    setWindowTitle(tr("Exporter « %1 »").arg(c.nom));
    QSettings reg;

    // formats rangés par famille ; les familles sont des titres non choisissables
    m_format = new QComboBox;
    m_format->setMaxVisibleItems(30);
    auto *modele = qobject_cast<QStandardItemModel *>(m_format->model());
    QString famille;
    for (const FormatExport &f : formatsExport()) {
        if (famille != QLatin1String(f.famille)) {
            famille = QLatin1String(f.famille);
            m_format->addItem(trm(f.famille));
            QStandardItem *it = modele->item(m_format->count() - 1);
            it->setFlags(Qt::NoItemFlags);
            QFont gras = it->font();
            gras.setBold(true);
            it->setFont(gras);
        }
        m_format->addItem(QStringLiteral("    ") + trm(f.nom) + QStringLiteral("  (.%1)").arg(f.extension), f.id);
    }
    const int i = m_format->findData(reg.value("export/format", "mp4_h264").toString());
    m_format->setCurrentIndex(i >= 0 ? i : m_format->findData(QStringLiteral("mp4_h264")));

    m_description = new QLabel;
    m_description->setWordWrap(true);
    m_description->setMinimumHeight(fontMetrics().height() * 3);

    m_fichier = new QLineEdit;
    auto *parcourir = new QPushButton(tr("Parcourir…"));
    connect(parcourir, &QPushButton::clicked, this, &DialogueExport::parcourir);
    auto *ligneFichier = new QHBoxLayout;
    ligneFichier->addWidget(m_fichier, 1);
    ligneFichier->addWidget(parcourir);
    QString dossier = reg.value("dossiers/exportations").toString();
    if (dossier.isEmpty())
        dossier = reg.value("export/dossier").toString();
    if (dossier.isEmpty())
        dossier = cheminProjet.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::MoviesLocation)
                                         : QFileInfo(cheminProjet).absolutePath();
    if (const FormatExport *f = formatExport(m_format->currentData().toString()))
        m_fichier->setText(QDir::toNativeSeparators(nomPropose(dossier, c.nom, *f)));

    m_plage = new QComboBox;
    m_plage->addItem(tr("Toute la composition"));
    m_plage->addItem(tr("Une partie"));
    if (c.aZone())
        m_plage->addItem(tr("Zone de travail (%1 à %2 s)").arg(QLocale().toString(c.debutZone(), 'f', 2), QLocale().toString(c.finZone(), 'f', 2)));
    m_debut = new QDoubleSpinBox;
    m_fin = new QDoubleSpinBox;
    for (QDoubleSpinBox *s : {m_debut, m_fin}) {
        s->setRange(0, c.duree);
        s->setDecimals(2);
        s->setSuffix(tr(" s"));
        s->setSingleStep(1.0 / c.ips);
    }
    m_fin->setValue(c.duree);
    auto *lignePlage = new QHBoxLayout;
    lignePlage->addWidget(m_plage);
    lignePlage->addWidget(new QLabel(tr("de")));
    lignePlage->addWidget(m_debut);
    lignePlage->addWidget(new QLabel(tr("à")));
    lignePlage->addWidget(m_fin);
    lignePlage->addStretch();
    auto plage = [this] {
        const bool partie = m_plage->currentIndex() == 1;
        m_debut->setEnabled(partie);
        m_fin->setEnabled(partie);
    };
    connect(m_plage, &QComboBox::currentIndexChanged, this, plage);
    if (c.aZone()) {
        m_debut->setValue(c.debutZone());
        m_fin->setValue(c.finZone());
        m_plage->setCurrentIndex(2);
    }
    plage();

    m_taille = new QSpinBox;
    m_taille->setRange(5, 400);
    m_taille->setSuffix(QStringLiteral(" %"));
    m_taille->setValue(100);
    m_cote = new QComboBox;
    m_cote->addItem(tr("Comme la composition"), 0);
    for (const auto &[cote, nom] : {std::pair{2160, "4K (2160p)"}, std::pair{1440, "2K (1440p)"}, std::pair{1080, "Full HD (1080p)"},
                                    std::pair{720, "HD (720p)"}, std::pair{480, "480p"}})
        m_cote->addItem(QString::fromLatin1(nom), cote);
    m_cote->addItem(tr("En pourcentage…"), PERSONNALISEE);
    connect(m_cote, &QComboBox::currentIndexChanged, this, &DialogueExport::majInfos);
    m_dimensions = new QLabel;
    auto *ligneTaille = new QHBoxLayout;
    ligneTaille->addWidget(m_cote);
    ligneTaille->addWidget(m_taille);
    ligneTaille->addWidget(m_dimensions, 1);
    connect(m_taille, &QSpinBox::valueChanged, this, &DialogueExport::majInfos);

    m_qualite = new QSlider(Qt::Horizontal);
    m_qualite->setRange(0, 100);
    m_qualite->setValue(reg.value("export/qualite", 80).toInt());
    m_qualiteTexte = new QLabel;
    m_qualiteTexte->setMinimumWidth(fontMetrics().horizontalAdvance(QStringLiteral("100 %")) + 8);
    auto *ligneQualite = new QHBoxLayout;
    ligneQualite->addWidget(m_qualite, 1);
    ligneQualite->addWidget(m_qualiteTexte);
    connect(m_qualite, &QSlider::valueChanged, this, &DialogueExport::majInfos);

    m_alpha = new QCheckBox(tr("Garder la transparence (fond vide)"));
    m_alpha->setChecked(reg.value("export/alpha", true).toBool());
    m_son = new QCheckBox(tr("Exporter le son"));
    m_son->setChecked(reg.value("export/son", true).toBool());

    auto *form = new QFormLayout;
    form->setRowWrapPolicy(QFormLayout::WrapLongRows);
    m_prereglage = new QComboBox;
    m_prereglage->setMaxVisibleItems(30);
    auto *garder = new QPushButton(tr("Enregistrer…"));
    garder->setToolTip(tr("Garder ces réglages comme préréglage, sous un nom à vous"));
    m_supprimer = new QPushButton(tr("Supprimer"));
    m_supprimer->setToolTip(tr("Supprimer ce préréglage à vous"));
    for (QPushButton *b : {garder, m_supprimer})
        b->setAutoDefault(false);
    connect(garder, &QPushButton::clicked, this, &DialogueExport::enregistrerPrereglage);
    connect(m_supprimer, &QPushButton::clicked, this, &DialogueExport::supprimerPrereglage);
    auto *lignePre = new QHBoxLayout;
    lignePre->addWidget(m_prereglage, 1);
    lignePre->addWidget(garder);
    lignePre->addWidget(m_supprimer);
    form->addRow(tr("Préréglage"), lignePre);
    form->addRow(tr("Format"), m_format);
    form->addRow(QString(), m_description);
    form->addRow(tr("Fichier"), ligneFichier);
    form->addRow(tr("Durée"), lignePlage);
    form->addRow(tr("Taille"), ligneTaille);
    form->addRow(tr("Qualité"), ligneQualite);
    form->addRow(QString(), m_alpha);
    form->addRow(QString(), m_son);
    m_resume = new QLabel;
    m_resume->setWordWrap(true);
    m_resume->setMinimumHeight(fontMetrics().height() * 3);
    m_resume->setAlignment(Qt::AlignTop);
    form->addRow(tr("Résumé"), m_resume);

    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    boutons->button(QDialogButtonBox::Ok)->setText(tr("Ajouter à la file d'exportation"));
    connect(boutons, &QDialogButtonBox::accepted, this, &DialogueExport::accept);
    connect(boutons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *v = new QVBoxLayout(this);
    v->addLayout(form);
    v->addWidget(boutons);
    connect(m_format, &QComboBox::currentIndexChanged, this, &DialogueExport::formatChange);
    for (QCheckBox *x : {m_alpha, m_son})
        connect(x, &QCheckBox::toggled, this, &DialogueExport::majInfos);
    for (QDoubleSpinBox *x : {m_debut, m_fin})
        connect(x, &QDoubleSpinBox::valueChanged, this, &DialogueExport::majInfos);
    connect(m_plage, &QComboBox::currentIndexChanged, this, &DialogueExport::majInfos);
    connect(m_fichier, &QLineEdit::textChanged, this, &DialogueExport::majInfos);
    remplirPrereglages(QString());
    formatChange();
    // le préréglage de la dernière fois, sinon les derniers réglages
    const int pre = m_prereglage->findData(reg.value("export/prereglage").toString());
    if (pre > 0)
        m_prereglage->setCurrentIndex(pre);
    connect(m_prereglage, &QComboBox::currentIndexChanged, this, &DialogueExport::appliquerPrereglage);
    if (pre > 0)
        appliquerPrereglage();
    resize(fontMetrics().horizontalAdvance(QLatin1Char('M')) * 46, sizeHint().height());
}

void DialogueExport::formatChange()
{
    const FormatExport *f = formatExport(m_format->currentData().toString());
    if (!f)
        return;
    m_description->setText(trm(f->description));
    m_qualite->setEnabled(f->qualite);
    m_alpha->setEnabled(!f->formatsAlpha.isEmpty());
    m_alpha->setToolTip(f->formatsAlpha.isEmpty() ? tr("Ce format ne garde pas la transparence.") : QString());
    m_alpha->setVisible(f->genre != GenreExport::Son);
    m_son->setVisible(f->genre != GenreExport::Son);
    m_son->setEnabled(m_aDuSon && !f->encodeurSon.isEmpty());
    m_son->setToolTip(!m_aDuSon ? tr("La composition n'a pas de son.")
                      : f->encodeurSon.isEmpty() ? tr("Ce format n'a pas de son.") : QString());
    // même nom, nouvelle extension (suite d'images : nom_00000.ext)
    QFileInfo fi(m_fichier->text());
    QString base = fi.completeBaseName();
    base.remove(QRegularExpression(QStringLiteral("_\\d+$")));
    if (!base.isEmpty())
        m_fichier->setText(QDir::toNativeSeparators(nomPropose(fi.absolutePath(), base, *f)));
    majInfos();
}

void DialogueExport::majInfos()
{
    const FormatExport *f = formatExport(m_format->currentData().toString());
    m_taille->setVisible(m_cote->currentData().toInt() == PERSONNALISEE);
    int w = std::max(2, int(std::lround(m_comp.largeur * echelle())));
    int h = std::max(2, int(std::lround(m_comp.hauteur * echelle())));
    if (f && f->pair) {
        w &= ~1;
        h &= ~1;
    }
    m_dimensions->setText(tr("%1 × %2 pixels").arg(w).arg(h));
    m_qualiteTexte->setText(m_qualite->isEnabled() ? QStringLiteral("%1 %").arg(m_qualite->value()) : tr("max."));
    if (!m_chargement && m_prereglage->currentIndex() > 0) {   // réglé à la main : plus le préréglage
        const QString cle = m_prereglage->currentData().toString();
        for (const Prereglage &p : fournis() + personnels())
            if (p.cle == cle && (p.format != m_format->currentData().toString()
                                 || (p.cote == PERSONNALISEE ? std::abs(p.echelle - echelle()) > 0.001 : p.cote != m_cote->currentData().toInt())
                                 || (m_qualite->isEnabled() && p.qualite != m_qualite->value()) || (m_alpha->isEnabled() && p.alpha != m_alpha->isChecked())
                                 || (m_son->isEnabled() && p.son != m_son->isChecked()))) {
                QSignalBlocker b(m_prereglage);
                m_prereglage->setCurrentIndex(0);
            }
    }
    m_supprimer->setEnabled(m_prereglage->currentData().toString().startsWith(QLatin1String("perso:")));
    m_resume->setText(estimation());
}

double DialogueExport::echelle() const
{
    const int cote = m_cote->currentData().toInt();
    return cote == PERSONNALISEE ? m_taille->value() / 100.0 : cote == 0 ? 1.0 : double(cote) / std::min(m_comp.largeur, m_comp.hauteur);
}

void DialogueExport::reglerEchelle(double e)
{
    int choix = m_cote->count() - 1;
    for (int i = 0; i < m_cote->count() - 1; ++i) {
        const int cote = m_cote->itemData(i).toInt();
        if (std::abs((cote ? double(cote) / std::min(m_comp.largeur, m_comp.hauteur) : 1.0) - e) < 1e-6) {
            choix = i;
            break;
        }
    }
    m_taille->setValue(int(std::lround(e * 100)));
    m_cote->setCurrentIndex(choix);
}

QString DialogueExport::estimation() const
{
    const FormatExport *f = formatExport(m_format->currentData().toString());
    if (!f)
        return {};
    const ReglagesExport r = reglages();
    const int images = nombreImages(m_comp, r);
    const double secondes = images / m_comp.ips, pixels = m_comp.largeur * r.echelle * m_comp.hauteur * r.echelle * images;
    QStringList l;
    QString s = f->genre == GenreExport::Son ? tr("Durée : %1 s").arg(QLocale().toString(secondes, 'f', 1))
                                             : tr("Durée : %1 s, %2 images").arg(QLocale().toString(secondes, 'f', 1)).arg(images);
    if (const double t = lireObjet("export/tailles")[cleTaille(r)].toDouble(); t > 0 && f->genre != GenreExport::Son)
        s += QStringLiteral(" · ") + tr("fichier : environ %1").arg(QLocale().formattedDataSize(qint64(t * pixels), 1, QLocale::DataSizeTraditionalFormat));
    l << s;
    if (const double v = lireObjet("export/vitesses")[cleVitesse(m_comp, r)].toDouble(); v > 0) {
        const qint64 sec = std::max<qint64>(1, qint64(v * pixels / 1000));
        l << tr("Calcul : environ %1, d'après la dernière exportation de cette composition")
                 .arg(sec >= 60 ? QStringLiteral("%1 min %2 s").arg(sec / 60).arg(sec % 60, 2, 10, QLatin1Char('0')) : QStringLiteral("%1 s").arg(sec));
    } else if (f->genre != GenreExport::Son) {
        l << tr("Temps de calcul : connu après une première exportation");
    }
    if (m_enFile.contains(cheminPropre(r.fichier).toLower()))
        l << tr("⚠ Une exportation de la file porte déjà ce nom.");
    else if (QFileInfo::exists(r.fichier))
        l << tr("⚠ Ce fichier existe déjà.");
    return l.join('\n');
}

void DialogueExport::remplirPrereglages(const QString &choisi)
{
    QSignalBlocker b(m_prereglage);
    m_prereglage->clear();
    m_prereglage->addItem(tr("Personnalisé"), QString());
    for (const Prereglage &p : fournis())
        m_prereglage->addItem(p.nom, p.cle);
    const auto miens = personnels();
    if (!miens.isEmpty())
        m_prereglage->insertSeparator(m_prereglage->count());
    for (const Prereglage &p : miens)
        m_prereglage->addItem(p.nom, p.cle);
    m_prereglage->setCurrentIndex(std::max(0, choisi.isEmpty() ? 0 : m_prereglage->findData(choisi)));
}

void DialogueExport::appliquerPrereglage()
{
    const QString cle = m_prereglage->currentData().toString();
    for (const Prereglage &p : fournis() + personnels())
        if (p.cle == cle && !cle.isEmpty()) {
            m_chargement = true;
            if (const int i = m_format->findData(p.format); i >= 0)
                m_format->setCurrentIndex(i);
            if (p.cote == PERSONNALISEE)
                reglerEchelle(p.echelle);
            else
                m_cote->setCurrentIndex(std::max(0, m_cote->findData(p.cote)));
            m_qualite->setValue(p.qualite);
            m_alpha->setChecked(p.alpha);
            m_son->setChecked(p.son);
            m_chargement = false;
        }
    majInfos();
}

void DialogueExport::enregistrerPrereglage()
{
    bool ok = false;
    const QString nom = QInputDialog::getText(this, tr("Enregistrer le préréglage"), tr("Nom du préréglage :"), QLineEdit::Normal, QString(), &ok).trimmed();
    if (!ok || nom.isEmpty())
        return;
    QJsonObject o = lireObjet("export/mes_prereglages");
    if (o.contains(nom) && QMessageBox::question(this, windowTitle(), tr("Le préréglage « %1 » existe déjà. Le remplacer ?").arg(nom)) != QMessageBox::Yes)
        return;
    o[nom] = QJsonObject{{"format", m_format->currentData().toString()}, {"cote", m_cote->currentData().toInt()}, {"echelle", echelle()},
                         {"qualite", m_qualite->value()}, {"alpha", m_alpha->isChecked()}, {"son", m_son->isChecked()}};
    ecrireObjet("export/mes_prereglages", o);
    remplirPrereglages(QStringLiteral("perso:") + nom);
    majInfos();
}

void DialogueExport::supprimerPrereglage()
{
    const QString cle = m_prereglage->currentData().toString();
    if (!cle.startsWith(QLatin1String("perso:"))
        || QMessageBox::question(this, windowTitle(), tr("Supprimer le préréglage « %1 » ?").arg(m_prereglage->currentText())) != QMessageBox::Yes)
        return;
    QJsonObject o = lireObjet("export/mes_prereglages");
    o.remove(cle.mid(6));
    ecrireObjet("export/mes_prereglages", o);
    remplirPrereglages(QString());
    majInfos();
}

void DialogueExport::accept()
{
    const QString fichier = m_fichier->text().trimmed();
    if (fichier.isEmpty())
        return;
    if (m_enFile.contains(cheminPropre(fichier).toLower())) {
        QMessageBox::warning(this, windowTitle(), tr("Une exportation de la file écrit déjà ce fichier. Choisissez un autre nom."));
        return;
    }
    if (QFileInfo::exists(fichier)
        && QMessageBox::question(this, windowTitle(), tr("Le fichier existe déjà :\n%1\n\nLe remplacer ?").arg(QDir::toNativeSeparators(fichier)))
               != QMessageBox::Yes)
        return;
    QSettings r;
    r.setValue("export/prereglage", m_prereglage->currentData());
    r.setValue("export/format", m_format->currentData());
    r.setValue("export/dossier", QFileInfo(fichier).absolutePath());
    r.setValue("export/qualite", m_qualite->value());
    r.setValue("export/alpha", m_alpha->isChecked());
    r.setValue("export/son", m_son->isChecked());
    QDialog::accept();
}

void DialogueExport::parcourir()
{
    const FormatExport *f = formatExport(m_format->currentData().toString());
    if (!f)
        return;
    const QString filtre = QStringLiteral("%1 (*.%2)").arg(trm(f->nom), f->extension);
    QString c = QFileDialog::getSaveFileName(this, tr("Exporter"), m_fichier->text(), filtre);
    if (c.isEmpty())
        return;
    if (QFileInfo(c).suffix().compare(f->extension, Qt::CaseInsensitive) != 0)
        c += QLatin1Char('.') + f->extension;
    m_fichier->setText(QDir::toNativeSeparators(c));
}

void DialogueExport::charger(const ReglagesExport &r)
{
    m_base = r;
    m_prereglage->setCurrentIndex(0);
    setWindowTitle(tr("Modifier l'exportation"));
    if (const int i = m_format->findData(r.format); i >= 0)
        m_format->setCurrentIndex(i);
    m_fichier->setText(QDir::toNativeSeparators(r.fichier));
    if (r.debut > 0 || r.fin >= 0) {
        m_plage->setCurrentIndex(1);
        m_debut->setValue(r.debut);
        m_fin->setValue(r.fin < 0 ? m_comp.duree : r.fin);
    } else {
        m_plage->setCurrentIndex(0);
    }
    reglerEchelle(r.echelle);
    m_qualite->setValue(r.qualite);
    m_alpha->setChecked(r.alpha);
    m_son->setChecked(r.son);
    majInfos();
}

ReglagesExport DialogueExport::reglages() const
{
    ReglagesExport r = m_base;
    r.debut = 0;
    r.fin = -1;
    r.format = m_format->currentData().toString();
    r.fichier = QDir::fromNativeSeparators(m_fichier->text().trimmed());
    r.composition = m_comp.id;
    if (m_plage->currentIndex() == 2) {
        r.debut = m_comp.debutZone();
        r.fin = m_comp.finZone();
    } else if (m_plage->currentIndex() == 1) {
        r.debut = std::min(m_debut->value(), m_fin->value());
        r.fin = std::max(m_debut->value(), m_fin->value());
    }
    r.echelle = echelle();
    r.qualite = m_qualite->value();
    r.alpha = m_alpha->isChecked();
    r.son = m_son->isChecked();
    return r;
}
