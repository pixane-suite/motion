// Son pendant la lecture : le son de la composition est mélangé au fur et à mesure (copie du projet prise au début
// de la lecture) et envoyé à la sortie son de Windows.
#pragma once

#include "projet.h"

#include <QObject>

#include <memory>

class QAudioSink;
class FluxSon;

class LectureSon : public QObject
{
    Q_OBJECT
public:
    explicit LectureSon(QObject *parent = nullptr);
    ~LectureSon() override;

    void demarrer(const motion::Projet &p, const QString &idComp, double t);
    void arreter();

private:
    void preparer();                    // sortie son ouverte une fois (l'ouvrir prend un moment)

    std::unique_ptr<QAudioSink> m_sortie;
    bool m_entiers = false;
    std::unique_ptr<FluxSon> m_flux;
};
