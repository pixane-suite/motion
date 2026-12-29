// Modèles d'intelligence artificielle de « Détourer » et « Enlever un élément » : téléchargés à la demande, une seule fois,
// dans le dossier commun de la Suite Pixane (%LOCALAPPDATA%\Pixane\modeles) ; empreinte SHA-256 vérifiée. Repris de
// Pixane Video :
//   - PP-OCRv4 « det » (PaddleOCR, Apache-2.0) et LaMa (Apache-2.0) : enlever un élément ;
//   - SAM 2.1 « tiny » (Meta, Apache-2.0) : le suivre d'une image à l'autre, le détourer.
#pragma once

#include <QObject>
#include <QString>
#include <QVector>

class QCryptographicHash;
class QFile;
class QNetworkAccessManager;
class QNetworkReply;

namespace modelesia {

struct Modele {
    QString fichier;   // nom du fichier dans le dossier des modèles
    QString url;
    qint64 taille = 0; // octets
    QString empreinte; // SHA-256
};

QString dossier();
QString chemin(const Modele &m);
bool installe(const Modele &m);

Modele reperageTexte();
Modele lama();
QVector<Modele> suivi(); // SAM 2.1 : les quatre fichiers
bool installes(const QVector<Modele> &m);
qint64 taille(const QVector<Modele> &m);

} // namespace modelesia

// Téléchargement d'un modèle (fichier .part effacé si on annule ou si l'empreinte est fausse).
class TelechargementModele : public QObject
{
    Q_OBJECT
public:
    explicit TelechargementModele(const modelesia::Modele &modele, QObject *parent = nullptr);
    ~TelechargementModele() override;
    void demarrer();
    void annuler();
    bool enCours() const { return m_reponse != nullptr; }
    const modelesia::Modele &modele() const { return m_modele; }

signals:
    void progression(qint64 recu, qint64 total);
    void fini(bool reussi, const QString &erreur);

private:
    void finir(bool reussi, const QString &erreur);

    modelesia::Modele m_modele;
    QNetworkAccessManager *m_reseau = nullptr;
    QNetworkReply *m_reponse = nullptr;
    QFile *m_fichier = nullptr;
    QCryptographicHash *m_empreinte = nullptr;
};
