// Champ de nombre que l'on tire à la souris (panneau PROPRIÉTÉS et barre d'options).
#pragma once

#include "document.h"

#include <QDoubleSpinBox>
#include <QEvent>
#include <QLineEdit>
#include <QMouseEvent>

#include <algorithm>
#include <cmath>

// Tirer une valeur à la souris, à gauche ou à droite (Maj : dix fois plus vite, Ctrl : dix fois plus précis) ; un
// simple clic l'écrit au clavier.
class Glisseur : public QObject
{
public:
    Glisseur(QDoubleSpinBox *s, Document *doc) : QObject(s), m_s(s), m_l(s->findChild<QLineEdit *>()), m_doc(doc)
    {
        if (!m_l)
            return;
        m_s->setFocusPolicy(Qt::TabFocus);          // le clic ne donne pas le clavier : on attend de voir s'il tire
        m_l->setFocusPolicy(Qt::TabFocus);
        m_l->setCursor(Qt::SizeHorCursor);
        m_l->setToolTip(tr("Tirez pour changer la valeur (Maj : plus vite, Ctrl : plus précis) ; cliquez pour l'écrire"));
        m_l->installEventFilter(this);
        m_s->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (o == m_s) {                              // petites flèches relâchées : un pas dans l'historique (Ctrl+Z)
            if (e->type() == QEvent::MouseButtonRelease)
                QMetaObject::invokeMethod(m_doc, [d = m_doc] { d->finGeste(); }, Qt::QueuedConnection);
            return false;
        }
        if (e->type() == QEvent::MouseButtonPress && !m_s->hasFocus() && !m_l->hasFocus()) {
            auto *m = static_cast<QMouseEvent *>(e);
            if (m->button() != Qt::LeftButton)
                return false;
            m_x = m->globalPosition().x();
            m_valeur = m_s->value();
            m_tenu = true;
            m_tire = false;
            return true;
        }
        if (e->type() == QEvent::MouseMove && m_tenu) {
            auto *m = static_cast<QMouseEvent *>(e);
            const double d = m->globalPosition().x() - m_x;
            m_tire = m_tire || std::abs(d) > 3;
            if (m_tire) {                            // pas à pas : changer de vitesse en route ne fait pas sauter la valeur
                m_valeur += d * m_s->singleStep() * (m->modifiers() & Qt::ShiftModifier ? 10 : m->modifiers() & Qt::ControlModifier ? 0.1 : 1);
                m_valeur = std::clamp(m_valeur, m_s->minimum(), m_s->maximum());
                m_x = m->globalPosition().x();
                m_s->setValue(m_valeur);
            }
            return true;
        }
        if (e->type() == QEvent::MouseButtonRelease && m_tenu) {
            m_tenu = false;
            if (m_tire) {
                m_doc->finGeste();
            } else {
                m_s->setFocus(Qt::MouseFocusReason);
                m_l->selectAll();
            }
            return true;
        }
        return false;
    }

private:
    QDoubleSpinBox *m_s;
    QLineEdit *m_l;
    Document *m_doc;
    double m_x = 0, m_valeur = 0;
    bool m_tenu = false, m_tire = false;
};
