// Aperçu calculé d'avance : les images d'un passage (la zone de travail) sont calculées en arrière-plan et gardées en
// mémoire ; la lecture n'a plus qu'à les montrer. Elles restent valables tant que rien de visible ne change.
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
    void demarrer(const motion::Projet &p, const QString &idComp, qint64 premiere, qint64 fin, double echelle);
    void arreter();                     // les images prêtes restent
    void vider();
    // Le projet a peut-être changé : tout est oublié si une image pourrait être différente.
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
                  double echelle, qint64 permis);
    void ramasser(bool tout);

    mutable std::mutex m_verrou;        // m_images
    QHash<qint64, QImage> m_images;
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
