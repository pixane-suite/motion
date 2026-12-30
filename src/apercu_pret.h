// Aperçu calculé d'avance : les images d'un passage (la zone de travail) sont calculées en arrière-plan et gardées en
// mémoire ; la lecture n'a plus qu'à les montrer. Une modification n'enlève que les images qu'elle change ; annulée, elles
// reviennent.
#pragma once

#include "projet.h"

#include <QByteArray>
#include <QImage>
#include <QObject>
#include <QTimer>
#include <QVector>

#include <atomic>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

class ApercuPret : public QObject
{
    Q_OBJECT
public:
    explicit ApercuPret(QObject *parent = nullptr);
    ~ApercuPret() override;

    // Calcule les images [premiere, fin[ de cette composition ; celles déjà prêtes sont gardées.
    // depart : la première calculée (tête de lecture), -1 : le début. automatique : lancé sans qu'on le demande, il
    // prend moins de mémoire et de processeur.
    void demarrer(const motion::Projet &p, const QString &idComp, qint64 premiere, qint64 fin, double echelle,
                  qint64 depart = -1, bool automatique = false);
    bool automatique() const { return m_automatique; }
    void arreter();                     // les images prêtes restent
    void vider();
    // Le projet a peut-être changé : les images qui pourraient être différentes sont enlevées.
    void verifier(const motion::Projet &p);
    bool enCours() const { return m_enCours; }
    bool memoirePleine() const { return m_calcul && m_calcul->plein; }
    int faites() const { return m_calcul ? int(m_calcul->faites) : 0; }
    int total() const { return m_total; }
    // Image prête, sinon nulle (tous les fils)
    QImage image(const QString &idComp, double echelle, qint64 n) const;
    // Suites d'images prêtes [début, fin[ pour cette composition et cette qualité
    QVector<QPair<qint64, qint64>> plages(const QString &idComp, double echelle) const;

    // essais : mémoire permise en octets (0 : selon l'ordinateur)
    qint64 limite = 0;

signals:
    void change();                      // images prêtes, début, arrêt
    void fini(bool complet);            // calcul terminé ; complet = false : mémoire presque pleine

private:
    // un calcul lancé ; arrêté, il finit son image tout seul sans rien écrire (la fenêtre n'attend pas)
    struct Calcul {
        std::thread fil;
        std::atomic<bool> stop{false}, termine{false}, plein{false};
        std::atomic<int> faites{0};
    };
    static QByteArray signature(const motion::Projet &p);
    void calculer(Calcul *c, const motion::Projet &p, const motion::Composition &comp, const QVector<qint64> &aFaire,
                  double echelle, qint64 permis, bool doucement);
    void passerA(const motion::Projet &p, const QByteArray &signature, const QString &idComp, double echelle);
    void compter();                     // m_octets (m_verrou pris)
    void ramasser(bool tout);

    mutable std::mutex m_verrou;        // m_images, m_avant, m_octets
    QHash<qint64, QImage> m_images;
    struct Etat {                       // images d'un état précédent du projet (annuler, autre qualité)
        QByteArray signature;
        QString comp;
        double echelle = 0;
        QHash<qint64, QImage> images;
    };
    std::vector<Etat> m_avant;
    motion::Projet m_projet;            // celui des images
    bool m_automatique = false;
    qint64 m_octets = 0;
    QString m_comp;
    double m_echelle = 0;
    QByteArray m_signature;
    std::shared_ptr<Calcul> m_calcul;
    std::vector<std::shared_ptr<Calcul>> m_anciens;
    bool m_enCours = false;
    int m_total = 0;
    QTimer m_suivi;
};
