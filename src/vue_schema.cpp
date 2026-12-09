#include "vue_schema.h"

#include "document.h"
#include "theme.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

using namespace motion;

VueSchema::VueSchema(Document *doc, QWidget *parent) : QWidget(parent), m_doc(doc)
{
    setMouseTracking(true);
    setToolTip(tr("Double-clic : ouvrir la composition ou choisir le calque. Roulette : zoom ; glisser : déplacer la vue."));
    connect(doc, &Document::change, this, qOverload<>(&QWidget::update));
    connect(doc, &Document::selectionChange, this, qOverload<>(&QWidget::update));
    connect(doc, &Document::compositionChange, this, qOverload<>(&QWidget::update));
}

QTransform VueSchema::vue() const
{
    return QTransform::fromScale(m_zoom, m_zoom) * QTransform::fromTranslate(m_decalage.x(), m_decalage.y());
}

QVector<VueSchema::Boite> VueSchema::disposer() const
{
    // ordre des colonnes : la composition ouverte, puis celles qu'elle contient (de proche en proche), puis le reste
    const Projet &p = m_doc->projet;
    QStringList ordre;
    if (p.composition(p.active))
        ordre << p.active;
    for (int i = 0; i < ordre.size(); ++i)
        if (const Composition *c = p.composition(ordre[i]))
            for (const Calque &k : c->calques)
                if (k.genre == Genre::Composition && p.composition(k.fichier) && !ordre.contains(k.fichier))
                    ordre << k.fichier;
    for (const Composition &c : p.compositions)
        if (!ordre.contains(c.id))
            ordre << c.id;
    const QFontMetricsF fm(font());
    const double h = fm.height() * 1.9, l = fm.averageCharWidth() * 40, ecart = fm.averageCharWidth() * 12;
    QVector<Boite> r;
    for (int col = 0; col < ordre.size(); ++col) {
        const Composition *c = p.composition(ordre[col]);
        const double x = col * (l + ecart);
        r << Boite{QRectF(x, 0, l, h * 1.2), c->id, {}};
        double y = h * 1.2 + h * 0.6;
        for (const Calque &k : c->calques) {
            r << Boite{QRectF(x + l * 0.06, y, l * 0.94, h), c->id, k.id};
            y += h + h * 0.35;
        }
    }
    return r;
}

const VueSchema::Boite *VueSchema::boiteSous(QPointF ecran) const
{
    const QPointF q = vue().inverted().map(ecran);
    for (const Boite &b : m_boites)
        if (b.r.contains(q))
            return &b;
    return nullptr;
}

void VueSchema::paintEvent(QPaintEvent *)
{
    const auto &co = theme::courantes();
    QPainter p(this);
    p.fillRect(rect(), QColor(co.canevas));
    p.setRenderHint(QPainter::Antialiasing);
    m_boites = disposer();
    const Projet &pj = m_doc->projet;
    QHash<QString, QRectF> place;                       // "comp/calque" -> boîte ; "comp/" : titre
    for (const Boite &b : m_boites)
        place.insert(b.comp + QLatin1Char('/') + b.calque, b.r);
    p.setTransform(vue());

    // liens (dessous les boîtes)
    const QColor cParent(255, 201, 74), cCache(31, 181, 122), cComp(167, 139, 250), cPub(62, 224, 232);
    auto lien = [&](const QRectF &a, const QRectF &b, const QColor &c, bool cote, Qt::PenStyle st = Qt::SolidLine) {
        QPainterPath ch;
        QPointF d, f;
        if (cote) {                                     // d'une colonne à l'autre : du bord droit au bord gauche
            d = QPointF(a.right(), a.center().y());
            f = QPointF(b.left(), b.center().y());
            const double m = std::max(30.0, (f.x() - d.x()) / 2);
            ch.moveTo(d);
            ch.cubicTo(d + QPointF(m, 0), f - QPointF(m, 0), f);
        } else {                                        // dans la même colonne : une boucle à gauche
            d = QPointF(a.left(), a.center().y());
            f = QPointF(b.left(), b.center().y());
            const double m = 18 + std::abs(f.y() - d.y()) * 0.12;
            ch.moveTo(d);
            ch.cubicTo(d - QPointF(m, 0), f - QPointF(m, 0), f);
        }
        p.setPen(QPen(c, 2, st, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        p.drawPath(ch);
        // flèche à l'arrivée
        const QPointF dir = cote ? QPointF(1, 0) : QPointF(1, 0);
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        p.drawPolygon(QPolygonF{f, f - dir * 8 + QPointF(0, 4), f - dir * 8 - QPointF(0, 4)});
    };
    for (const Composition &c : pj.compositions)
        for (int i = 0; i < c.calques.size(); ++i) {
            const Calque &k = c.calques[i];
            const QRectF a = place.value(c.id + QLatin1Char('/') + k.id);
            if (!k.parent.isEmpty() && place.contains(c.id + QLatin1Char('/') + k.parent))
                lien(a, place.value(c.id + QLatin1Char('/') + k.parent), cParent, false);
            if (k.cache != Cache::Aucun && i > 0)
                lien(place.value(c.id + QLatin1Char('/') + c.calques[i - 1].id), a, cCache, false, Qt::DashLine);
            if (k.genre == Genre::Composition && place.contains(k.fichier + QLatin1Char('/'))) {
                const QRectF b = place.value(k.fichier + QLatin1Char('/'));
                lien(a, b, cComp, b.left() > a.left());
            }
        }
    // valeurs publiées : de la propriété du calque vers le titre de sa composition
    for (const Composition &c : pj.compositions)
        for (const Publiee &pu : c.publiees)
            if (place.contains(c.id + QLatin1Char('/') + pu.calque))
                lien(place.value(c.id + QLatin1Char('/') + pu.calque), place.value(c.id + QLatin1Char('/')), cPub, false,
                     Qt::DotLine);

    // boîtes
    const QFontMetricsF fm(font());
    for (const Boite &b : m_boites) {
        const Composition *c = pj.composition(b.comp);
        if (b.calque.isEmpty()) {
            const bool active = b.comp == pj.active;
            p.setPen(QPen(active ? QColor(co.accent) : QColor(co.bordure), active ? 2 : 1));
            p.setBrush(QColor(co.panneau));
            p.drawRoundedRect(b.r, 6, 6);
            p.setPen(QColor(co.texte));
            QFont g = font();
            g.setBold(true);
            p.setFont(g);
            p.drawText(b.r.adjusted(10, 0, -6, 0), Qt::AlignVCenter | Qt::AlignLeft,
                       QFontMetricsF(g).elidedText(QStringLiteral("▣ ") + c->nom, Qt::ElideRight, b.r.width() - 16));
            p.setFont(font());
            continue;
        }
        const Calque *k = c->calque(b.calque);
        const bool choisi = b.comp == pj.active && m_doc->choisis().contains(b.calque);
        p.setPen(QPen(choisi ? QColor(co.accent) : QColor(co.bordure), choisi ? 2 : 1));
        p.setBrush(QColor(co.fond));
        p.drawRoundedRect(b.r, 4, 4);
        p.setPen(Qt::NoPen);
        p.setBrush(k->etiquette);
        p.drawRoundedRect(QRectF(b.r.left() + 4, b.r.top() + 4, 5, b.r.height() - 8), 2, 2);
        p.setPen(k->visible ? QColor(co.texte) : QColor(co.discret));
        const QString texte = k->nom + QStringLiteral("  ·  ") + nomGenre(k->genre);
        p.drawText(b.r.adjusted(16, 0, -6, 0), Qt::AlignVCenter | Qt::AlignLeft,
                   fm.elidedText(texte, Qt::ElideRight, b.r.width() - 22));
    }

    // légende
    p.resetTransform();
    double x = 10;
    const double y = height() - fm.height() * 1.2;
    for (const auto &[c, t] : {std::pair{cParent, tr("parent")}, std::pair{cCache, tr("cache (calque du dessus)")},
                               std::pair{cComp, tr("composition imbriquée")}, std::pair{cPub, tr("valeur publiée")}}) {
        p.setPen(QPen(c, 3));
        p.drawLine(QPointF(x, y), QPointF(x + 18, y));
        p.setPen(QColor(co.discret));
        p.drawText(QPointF(x + 24, y + fm.ascent() / 2 - 1), t);
        x += 24 + fm.horizontalAdvance(t) + 22;
    }
}

void VueSchema::mousePressEvent(QMouseEvent *e)
{
    m_depart = e->position();
    m_decalageDepart = m_decalage;
    if (const Boite *b = boiteSous(e->position()); b && !b->calque.isEmpty() && b->comp == m_doc->projet.active)
        m_doc->choisir(b->calque, e->modifiers() & Qt::ControlModifier);
}

void VueSchema::mouseMoveEvent(QMouseEvent *e)
{
    if (e->buttons() & (Qt::LeftButton | Qt::MiddleButton)) {
        m_decalage = m_decalageDepart + (e->position() - m_depart);
        update();
    }
}

void VueSchema::mouseDoubleClickEvent(QMouseEvent *e)
{
    const Boite *b = boiteSous(e->position());
    if (!b)
        return;
    const QString comp = b->comp, calque = b->calque;
    if (comp != m_doc->projet.active) {
        m_doc->projet.active = comp;
        m_doc->choisir({});
        emit m_doc->compositionChange();
        emit m_doc->change();
    }
    if (!calque.isEmpty())
        m_doc->choisir(calque);
}

void VueSchema::wheelEvent(QWheelEvent *e)
{
    const double f = std::pow(1.0015, e->angleDelta().y());
    const QPointF q = e->position();
    const double nz = std::clamp(m_zoom * f, 0.2, 4.0);
    m_decalage = q - (q - m_decalage) * (nz / m_zoom);
    m_zoom = nz;
    update();
}
