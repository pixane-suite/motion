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
#include <QLabel>
#include <QLocale>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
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
    m_dimensions = new QLabel;
    auto *ligneTaille = new QHBoxLayout;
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
    form->addRow(tr("Format"), m_format);
    form->addRow(QString(), m_description);
    form->addRow(tr("Fichier"), ligneFichier);
    form->addRow(tr("Durée"), lignePlage);
    form->addRow(tr("Taille"), ligneTaille);
    form->addRow(tr("Qualité"), ligneQualite);
    form->addRow(QString(), m_alpha);
    form->addRow(QString(), m_son);

    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    boutons->button(QDialogButtonBox::Ok)->setText(tr("Ajouter à la file d'exportation"));
    connect(boutons, &QDialogButtonBox::accepted, this, [this] {
        if (m_fichier->text().trimmed().isEmpty())
            return;
        QSettings r;
        r.setValue("export/format", m_format->currentData());
        r.setValue("export/dossier", QFileInfo(m_fichier->text()).absolutePath());
        r.setValue("export/qualite", m_qualite->value());
        r.setValue("export/alpha", m_alpha->isChecked());
        r.setValue("export/son", m_son->isChecked());
        accept();
    });
    connect(boutons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *v = new QVBoxLayout(this);
    v->addLayout(form);
    v->addWidget(boutons);
    connect(m_format, &QComboBox::currentIndexChanged, this, &DialogueExport::formatChange);
    formatChange();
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
    int w = std::max(2, int(std::lround(m_comp.largeur * m_taille->value() / 100.0)));
    int h = std::max(2, int(std::lround(m_comp.hauteur * m_taille->value() / 100.0)));
    if (f && f->pair) {
        w &= ~1;
        h &= ~1;
    }
    m_dimensions->setText(tr("%1 × %2 pixels").arg(w).arg(h));
    m_qualiteTexte->setText(m_qualite->isEnabled() ? QStringLiteral("%1 %").arg(m_qualite->value()) : tr("max."));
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
    m_taille->setValue(int(std::lround(r.echelle * 100)));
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
    r.echelle = m_taille->value() / 100.0;
    r.qualite = m_qualite->value();
    r.alpha = m_alpha->isChecked();
    r.son = m_son->isChecked();
    return r;
}
