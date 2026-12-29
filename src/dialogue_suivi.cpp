#include "dialogue_suivi.h"
#include "document.h"
#include "rendu.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QProgressDialog>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include <cstdio>

using namespace motion;

// image de la vidéo où l'on pose les points (clic : point choisi, glisser : le déplacer)
class ImageAPointer : public QWidget
{
public:
    explicit ImageAPointer(const QImage &img, QWidget *parent = nullptr) : QWidget(parent), m_img(img)
    {
        setMinimumSize(480, 270);
        setCursor(Qt::CrossCursor);
        m_points = {QPointF(img.width() * 0.4, img.height() * 0.5), QPointF(img.width() * 0.6, img.height() * 0.5),
                    QPointF(), QPointF()};
    }
    QVector<QPointF> m_points;
    int nombre = 1, motif = 16, zone = 48;

protected:
    QRectF cadre() const
    {
        if (m_img.isNull())
            return {};
        const double f = std::min(width() / double(m_img.width()), height() / double(m_img.height()));
        const QSizeF t(m_img.width() * f, m_img.height() * f);
        return QRectF(QPointF((width() - t.width()) / 2, (height() - t.height()) / 2), t);
    }
    QPointF versImage(const QPointF &e) const
    {
        const QRectF r = cadre();
        return QPointF((e.x() - r.x()) / r.width() * m_img.width(), (e.y() - r.y()) / r.height() * m_img.height());
    }
    QPointF versEcran(const QPointF &q) const
    {
        const QRectF r = cadre();
        return QPointF(r.x() + q.x() / m_img.width() * r.width(), r.y() + q.y() / m_img.height() * r.height());
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(rect(), Qt::black);
        if (m_img.isNull())
            return;
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(cadre(), m_img);
        p.setRenderHint(QPainter::Antialiasing);
        const double f = cadre().width() / m_img.width();
        const QColor couleurs[] = {QColor(255, 201, 74), QColor(62, 224, 232), QColor(232, 54, 111), QColor(31, 181, 122)};
        if (nombre == 4) {                   // le cadre qui recevra l'image
            QPolygonF cadre4;
            for (int i = 0; i < 4; ++i)
                cadre4 << versEcran(m_points[i]);
            p.setPen(QPen(QColor(255, 255, 255, 200), 1.5));
            p.setBrush(QColor(255, 255, 255, 30));
            p.drawPolygon(cadre4);
        }
        for (int i = 0; i < nombre; ++i) {
            const QPointF c = versEcran(m_points[i]);
            p.setPen(QPen(couleurs[i], 2));
            p.setBrush(Qt::NoBrush);
            p.drawRect(QRectF(c.x() - motif * f, c.y() - motif * f, 2 * motif * f, 2 * motif * f));
            p.setPen(QPen(couleurs[i], 1, Qt::DashLine));
            p.drawRect(QRectF(c.x() - (motif + zone) * f, c.y() - (motif + zone) * f, 2 * (motif + zone) * f, 2 * (motif + zone) * f));
            p.setPen(QPen(couleurs[i], 2));
            p.drawLine(c - QPointF(5, 0), c + QPointF(5, 0));
            p.drawLine(c - QPointF(0, 5), c + QPointF(0, 5));
            p.drawText(c + QPointF(motif * f + 4, -motif * f), QString::number(i + 1));
        }
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        const QPointF q = versImage(e->position());
        // le point le plus proche (ou le point 1 avec un seul point)
        m_tenu = 0;
        for (int i = 1; i < nombre; ++i)
            if (QLineF(q, m_points[i]).length() < QLineF(q, m_points[m_tenu]).length())
                m_tenu = i;
        m_points[m_tenu] = q;
        update();
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (m_tenu >= 0 && (e->buttons() & Qt::LeftButton)) {
            m_points[m_tenu] = versImage(e->position());
            update();
        }
    }
    void mouseReleaseEvent(QMouseEvent *) override { m_tenu = -1; }

private:
    QImage m_img;
    int m_tenu = -1;
};

DialogueSuivi::DialogueSuivi(Document *doc, const QString &idVideo, QWidget *parent)
    : QDialog(parent), m_doc(doc), m_video(idVideo)
{
    setWindowTitle(tr("Suivre un mouvement de la vidéo"));
    const Composition *c = doc->comp();
    const Calque *k = c ? c->calque(idVideo) : nullptr;
    const double t = doc->temps();
    if (k)
        m_image = doc->rendu.imageVideo(k->fichier, k->tempsSource(t));

    auto *v = new QVBoxLayout(this);
    m_aide = new QLabel(tr("Posez le carré sur un détail bien net et contrasté (un coin, une tache, une lettre) qui reste "
                           "visible tout le temps. Glissez pour le déplacer."));
    m_aide->setWordWrap(true);
    v->addWidget(m_aide);
    m_vue = new ImageAPointer(m_image);
    m_vue->setObjectName("image");
    m_vue->setProperty("proportion", m_image.isNull() ? 1.0 : double(m_image.width()) / m_image.height());
    v->addWidget(m_vue, 1);

    auto *f = new QFormLayout;
    m_genre = new QComboBox;
    m_genre->addItems({tr("Position (un point)"), tr("Position, rotation et échelle (deux points)"),
                       tr("Quatre coins (coller une image sur un écran, un panneau)")});
    f->addRow(tr("Suivre"), m_genre);
    m_motif = new QSpinBox;
    m_motif->setRange(8, 400);
    m_motif->setValue(32);
    m_motif->setSuffix(QStringLiteral(" px"));
    f->addRow(tr("Taille du carré suivi"), m_motif);
    m_zone = new QSpinBox;
    m_zone->setRange(4, 1000);
    m_zone->setValue(48);
    m_zone->setSuffix(QStringLiteral(" px"));
    m_zone->setToolTip(tr("Distance que le détail peut parcourir d'une image à l'autre ; plus grand pour un mouvement rapide"));
    f->addRow(tr("Zone de recherche"), m_zone);
    m_fin = new QDoubleSpinBox;
    m_fin->setDecimals(2);
    m_fin->setSingleStep(0.1);
    m_fin->setAccelerated(true);
    m_fin->setSuffix(QStringLiteral(" s"));
    if (c && k) {
        m_fin->setRange(t, std::min(k->sortie, c->duree));
        m_fin->setValue(std::min(k->sortie, c->duree));
    }
    f->addRow(tr("Suivre jusqu'à"), m_fin);
    m_cible = new QComboBox;
    m_cible->addItem(tr("Nouvel objet nul (puis rattachez-y un titre avec Parent)"), QString());
    m_cible->addItem(tr("La vidéo elle-même (stabiliser)"), idVideo);
    if (c)
        for (const Calque &x : c->calques)
            if (x.id != idVideo && x.genre != Genre::Son && x.genre != Genre::Camera)
                m_cible->addItem(x.nom, x.id);
    f->addRow(tr("Appliquer à"), m_cible);
    v->addLayout(f);

    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    QPushButton *go = boutons->addButton(tr("Suivre"), QDialogButtonBox::AcceptRole);
    go->setDefault(true);
    connect(boutons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(go, &QPushButton::clicked, this, &DialogueSuivi::lancer);
    v->addWidget(boutons);

    connect(m_genre, &QComboBox::currentIndexChanged, this, &DialogueSuivi::majPistes);
    connect(m_motif, &QSpinBox::valueChanged, this, &DialogueSuivi::majPistes);
    connect(m_zone, &QSpinBox::valueChanged, this, &DialogueSuivi::majPistes);
    majPistes();
    resize(900, 680);
    if (m_image.isNull()) {
        go->setEnabled(false);
        m_aide->setText(tr("Pas d'image de la vidéo à ce moment : placez la tête de lecture sur la vidéo."));
    }
}

void DialogueSuivi::majPistes()
{
    m_vue->nombre = m_genre->currentIndex() == 2 ? 4 : m_genre->currentIndex() + 1;
    if (m_vue->nombre == 4 && m_vue->m_points[2].isNull()) {   // coins de départ : un rectangle au milieu
        const QSize s = m_image.size();
        m_vue->m_points = {QPointF(s.width() * 0.3, s.height() * 0.3), QPointF(s.width() * 0.7, s.height() * 0.3),
                           QPointF(s.width() * 0.7, s.height() * 0.7), QPointF(s.width() * 0.3, s.height() * 0.7)};
    }
    m_vue->motif = m_motif->value() / 2;
    m_vue->zone = m_zone->value();
    m_vue->update();
}

void DialogueSuivi::lancer()
{
    const Composition *c = m_doc->comp();
    const Calque *k = c ? c->calque(m_video) : nullptr;
    if (!k)
        return;
    const double t0 = m_doc->temps(), t1 = m_fin->value();
    const Calque video = *k;
    QString cible = m_cible->currentData().toString();
    const ApplicationSuivi a = m_vue->nombre == 4   ? ApplicationSuivi::Coins
                               : m_vue->nombre == 2 ? ApplicationSuivi::PositionRotationEchelle
                                                    : ApplicationSuivi::Position;
    if (a == ApplicationSuivi::Coins && (cible.isEmpty() || cible == m_video)) {
        QMessageBox::information(this, windowTitle(), tr("Avec quatre coins, choisissez dans « Appliquer à » l'image (ou la vidéo) "
                                                         "à coller : importez-la d'abord dans la composition."));
        return;
    }
    QVector<PisteSuivi> pistes;
    for (int i = 0; i < m_vue->nombre; ++i)
        pistes << PisteSuivi{m_vue->m_points[i], m_vue->motif, m_vue->zone};
    QProgressDialog avance(tr("Suivi du mouvement…"), tr("Arrêter"), 0, 100, this);
    avance.setWindowModality(Qt::WindowModal);
    avance.setMinimumDuration(300);
    Rendu &rendu = m_doc->rendu;
    const ResultatSuivi r = suivre(
        [&](double t) { return rendu.imageVideo(video.fichier, video.tempsSource(t)); }, t0, t1, 1.0 / std::max(1.0, c->ips), pistes,
        [&](int fait, int total) {
            avance.setMaximum(total);
            avance.setValue(fait);
            return !avance.wasCanceled();
        });
    avance.close();
    if (r.temps.size() < 2)
        return;


    QString idNul;
    m_doc->modifier(tr("Suivre un mouvement"), [&](Projet &p) {
        Composition *cc = p.composition(p.active);
        if (!cc)
            return;
        if (cible.isEmpty()) {   // nouvel objet nul, posé sur le point suivi
            Calque nul = nouveauCalque(Genre::Nul, *cc);
            nul.nom = tr("Suivi");
            const double fx = double(video.largeur) / r.taille.width(), fy = double(video.hauteur) / r.taille.height();
            const QPointF ecran = Rendu::matrice(*cc, video, t0).map(QPointF(r.points[0][0].x() * fx, r.points[0][0].y() * fy));
            nul.position.valeur = {ecran.x(), ecran.y()};
            nul.entree = video.entree;
            nul.sortie = video.sortie;
            cc->calques.prepend(nul);
            idNul = nul.id;
            cible = nul.id;
        }
        appliquerSuivi(*cc, m_video, cible, r, a);
    });
    if (!idNul.isEmpty())
        m_doc->choisir(idNul);
    const double perdu = r.perdu();
    if (perdu >= 0 && !qEnvironmentVariableIsEmpty("PIXANE_CAPTURE"))   // essais : pas de fenêtre qui attend
        std::fprintf(stderr, "suivi perdu vers %.2f s\n", perdu);
    else if (perdu >= 0)
        QMessageBox::information(this, windowTitle(),
                                 tr("Le suivi s'est peut-être perdu vers %1 s. Vérifiez à cet endroit ; sinon recommencez "
                                    "avec un carré plus grand, sur un détail plus contrasté, ou une zone plus grande.")
                                     .arg(perdu, 0, 'f', 2));
    accept();
}
