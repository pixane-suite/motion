#include "dialogue_contours.h"

#include "contours.h"
#include "document.h"
#include "theme.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>

using namespace motion;

class VueContours : public QWidget
{
public:
    explicit VueContours(const QImage &i) : m_img(i) { setMinimumSize(420, 300); }
    Trace trace;

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(rect(), QColor(theme::courantes().canevas));
        if (m_img.isNull())
            return;
        const double f = std::min((width() - 24.0) / m_img.width(), (height() - 24.0) / m_img.height());
        p.translate((width() - m_img.width() * f) / 2, (height() - m_img.height() * f) / 2);
        const QRectF r(0, 0, m_img.width() * f, m_img.height() * f);
        p.save();                                   // damier : la transparence se voit
        p.setClipRect(r);
        for (int y = 0; y * 10 < r.height(); ++y)
            for (int x = 0; x * 10 < r.width(); ++x)
                p.fillRect(x * 10, y * 10, 10, 10, (x + y) % 2 ? QColor(96, 98, 106) : QColor(120, 122, 130));
        p.restore();
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        p.setOpacity(0.55);
        p.drawImage(r, m_img);
        p.setOpacity(1);
        p.scale(f, f);
        QPen s(QColor(theme::courantes().accent), 2.5);
        s.setCosmetic(true);
        p.strokePath(cheminTrace(trace), s);
    }

private:
    QImage m_img;
};

DialogueContours::DialogueContours(Document *doc, const QString &id, QWidget *parent) : QDialog(parent), m_doc(doc), m_calque(id)
{
    setWindowTitle(tr("Tracer les contours"));
    const Composition *c = doc->comp();
    const Calque *k = c ? c->calque(id) : nullptr;
    if (k)
        m_image = imageDuCalque(doc->projet, *k, doc->temps(), &m_place);
    auto *v = new QVBoxLayout(this);
    auto *aide = new QLabel(tr("Le dessin du calque devient un tracé, à modifier à la plume : une forme dont le trait se dessine "
                               "tout seul, ou un masque."));
    aide->setWordWrap(true);
    v->addWidget(aide);
    m_vue = new VueContours(m_image);
    v->addWidget(m_vue, 1);
    auto *f = new QFormLayout;
    m_resultat = new QComboBox;
    m_resultat->addItems({tr("Nouvelle forme (un trait à animer)"), tr("Masque sur ce calque")});
    f->addRow(tr("Résultat"), m_resultat);
    m_canal = new QComboBox;
    m_canal->addItems({tr("La transparence"), tr("La lumière (parties claires)")});
    f->addRow(tr("D'après"), m_canal);
    m_seuil = new QSpinBox;
    m_seuil->setRange(1, 99);
    m_seuil->setValue(50);
    m_seuil->setSuffix(QStringLiteral(" %"));
    f->addRow(tr("Seuil"), m_seuil);
    m_detail = new QDoubleSpinBox;
    m_detail->setRange(0.2, 50);
    m_detail->setSingleStep(0.5);
    m_detail->setDecimals(1);
    m_detail->setValue(1.5);
    m_detail->setSuffix(QStringLiteral(" px"));
    m_detail->setToolTip(tr("Écart toléré : plus grand, moins de points et un tracé plus simple"));
    f->addRow(tr("Simplifier"), m_detail);
    m_petits = new QSpinBox;
    m_petits->setRange(0, 1000000);
    m_petits->setValue(20);
    m_petits->setSuffix(QStringLiteral(" px²"));
    f->addRow(tr("Laisser les taches plus petites que"), m_petits);
    m_inverser = new QCheckBox(tr("Inverser"));
    f->addRow(QString(), m_inverser);
    v->addLayout(f);
    m_etat = new QLabel;
    m_etat->setObjectName("discret");
    v->addWidget(m_etat);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    m_ok = bb->button(QDialogButtonBox::Ok);
    connect(bb, &QDialogButtonBox::accepted, this, &DialogueContours::poser);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    v->addWidget(bb);
    // une image sans transparence : la lumière convient mieux
    if (!m_image.isNull()) {
        const QImage p = m_image.scaled(64, 64);
        bool plein = true;
        for (int y = 0; plein && y < 64; ++y)
            for (int x = 0; plein && x < 64; ++x)
                plein = qAlpha(p.pixel(x, y)) > 250;
        if (plein)
            m_canal->setCurrentIndex(1);
    }
    auto *attendre = new QTimer(this);              // une seule fois quand on tire une valeur
    attendre->setSingleShot(true);
    attendre->setInterval(60);
    connect(attendre, &QTimer::timeout, this, &DialogueContours::calculer);
    auto refaire = [attendre] { attendre->start(); };
    connect(m_canal, &QComboBox::currentIndexChanged, this, refaire);
    connect(m_seuil, &QSpinBox::valueChanged, this, refaire);
    connect(m_detail, &QDoubleSpinBox::valueChanged, this, refaire);
    connect(m_petits, &QSpinBox::valueChanged, this, refaire);
    connect(m_inverser, &QCheckBox::toggled, this, refaire);
    resize(680, 720);
    calculer();
}

void DialogueContours::calculer()
{
    OptionsContours o;
    o.canal = m_canal->currentIndex();
    o.seuil = m_seuil->value();
    o.tolerance = m_detail->value();
    o.aireMin = m_petits->value();
    o.inverser = m_inverser->isChecked();
    m_vue->trace = traceContours(m_image, o);
    int n = 0;
    for (const SousTrace &s : m_vue->trace)
        n += int(s.points.size());
    m_etat->setText(m_vue->trace.isEmpty() ? tr("Aucun contour : changez le seuil, ou « D'après ».")
                                           : tr("Contours : %1 ; points : %2").arg(m_vue->trace.size()).arg(n));
    m_ok->setEnabled(!m_vue->trace.isEmpty());
    m_vue->update();
}

void DialogueContours::poser()
{
    calculer();                                     // une valeur changée juste avant le clic
    Trace t = m_vue->trace;
    if (t.isEmpty())
        return;
    for (SousTrace &s : t)
        for (PointTrace &p : s.points)
            p.p += m_place.topLeft();
    const bool masque = m_resultat->currentIndex() == 1;
    QString nouveau;
    m_doc->modifier(tr("Tracer les contours"), [&](Projet &p) {
        Composition *c = p.composition(p.active);
        const int i = c ? c->indice(m_calque) : -1;
        if (i < 0)
            return;
        const Calque k = c->calques[i];
        if (masque) {
            Masque m;
            m.nom = tr("Contours");
            m.contour = {QStringLiteral("contour"), {0}};
            m.opacite = {QStringLiteral("opacite"), {100}};
            m.expansion = {QStringLiteral("expansion"), {0}};
            m.chemin.valeur = encoderTrace(t);
            c->calques[i].masques.append(m);
            return;
        }
        // même place, même taille, mêmes images clés que le calque : le trait tombe exactement dessus
        Calque f = nouveauCalque(Genre::Forme, *c);
        f.nom = tr("%1 (contours)").arg(k.nom);
        f.forme = GenreForme::Trace;
        f.chemin.valeur = encoderTrace(t);
        f.remplir = false;
        f.contourner = true;
        f.couleur_contour = Qt::white;
        f.epaisseur.valeur = {6};
        f.parent = k.parent;
        f.debut = k.debut;
        f.entree = k.entree;
        f.sortie = k.sortie;
        f.ancrage = k.ancrage;
        f.position = k.position;
        f.echelle = k.echelle;
        f.rotation = k.rotation;
        f.orienter_trajet = k.orienter_trajet;
        f.trois_d = k.trois_d;
        f.position_z = k.position_z;
        f.rotation_x = k.rotation_x;
        f.rotation_y = k.rotation_y;
        nouveau = f.id;
        c->calques.insert(i, f);
    });
    if (!nouveau.isEmpty())
        m_doc->choisir(nouveau);
    accept();
}
