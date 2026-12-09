#include "document.h"
#include "effets.h"

#include <QCoreApplication>

#include <QFile>
#include <QJsonDocument>
#include <QSaveFile>
#include <QUndoCommand>

#include <algorithm>
#include <cmath>

using namespace motion;

class CommandeProjet : public QUndoCommand
{
public:
    CommandeProjet(Document *d, const Projet &avant, const Projet &apres, const QString &titre, const QString &fusion)
        : QUndoCommand(titre), m_d(d), m_avant(avant), m_apres(apres), m_fusion(fusion)
    {
    }
    void undo() override { m_d->remplacer(m_avant); }
    void redo() override
    {
        if (m_premiere) {               // la modification est déjà faite
            m_premiere = false;
            return;
        }
        m_d->remplacer(m_apres);
    }
    int id() const override { return m_fusion.isEmpty() ? -1 : 1; }
    bool mergeWith(const QUndoCommand *autre) override
    {
        const auto *c = static_cast<const CommandeProjet *>(autre);
        if (c->m_fusion != m_fusion)
            return false;
        m_apres = c->m_apres;
        return true;
    }

private:
    Document *m_d;
    Projet m_avant, m_apres;
    QString m_fusion;
    bool m_premiere = true;
};

Propriete *trouverPropriete(Calque &k, const QString &id)
{
    if (Propriete *p = k.propriete(id))
        return p;
    // effets : « effet<i>/<param> », masques : « masque<i>/<param> »
    const int b = id.indexOf('/');
    if (b > 0) {
        const QString tete = id.left(b), param = id.mid(b + 1);
        if (tete.startsWith(QLatin1String("effet"))) {
            const int i = tete.mid(5).toInt();
            if (i >= 0 && i < k.effets.size())
                return k.effets[i].param(param);
        } else if (tete.startsWith(QLatin1String("anim"))) {
            const int i = tete.mid(4).toInt();
            if (i >= 0 && i < k.animations_texte.size())
                return k.animations_texte[i].propriete(param);
        } else if (tete.startsWith(QLatin1String("masque"))) {
            const int i = tete.mid(6).toInt();
            if (i >= 0 && i < k.masques.size()) {
                Masque &m = k.masques[i];
                if (param == "contour") return &m.contour;
                if (param == "opacite") return &m.opacite;
                if (param == "expansion") return &m.expansion;
            }
        }
    }
    return nullptr;
}

QVector<ValeurNommee> valeursNommees(Calque &k)
{
    auto tr = [](const char *s) { return QCoreApplication::translate("motion", s); };
    QVector<ValeurNommee> l;
    for (Propriete *p : k.proprietes())
        l.append({p->id, nomPropriete(p->id), p});
    for (int i = 0; i < k.masques.size(); ++i) {
        Masque &m = k.masques[i];
        l.append({QStringLiteral("masque%1/contour").arg(i), m.nom + QStringLiteral(" · ") + tr("Adoucir"), &m.contour});
        l.append({QStringLiteral("masque%1/opacite").arg(i), m.nom + QStringLiteral(" · ") + tr("Opacité"), &m.opacite});
        l.append({QStringLiteral("masque%1/expansion").arg(i), m.nom + QStringLiteral(" · ") + tr("Agrandir"), &m.expansion});
    }
    for (int i = 0; i < k.animations_texte.size(); ++i)
        for (Propriete *p : k.animations_texte[i].proprietes())
            l.append({QStringLiteral("anim%1/%2").arg(i).arg(p->id),
                      k.animations_texte[i].nom + QStringLiteral(" · ") + nomParamTexte(p->id), p});
    for (int i = 0; i < k.effets.size(); ++i) {
        const DescriptionEffet *de = descriptionEffet(k.effets[i].type);
        for (Propriete &p : k.effets[i].params) {
            QString nom = p.id;
            if (de)
                for (const DescriptionParam &dp : de->params)
                    if (dp.id == p.id)
                        nom = tr(dp.nom);
            l.append({QStringLiteral("effet%1/%2").arg(i).arg(p.id),
                      (de ? tr(de->nom) : k.effets[i].type) + QStringLiteral(" · ") + nom, &p});
        }
    }
    return l;
}

Document::Document(QObject *parent) : QObject(parent)
{
    nouveauProjet();
}

Composition *Document::comp()
{
    return projet.composition(projet.active);
}

const Composition *Document::comp() const
{
    return projet.composition(projet.active);
}

Calque *Document::calqueChoisi()
{
    Composition *c = comp();
    if (!c)
        return nullptr;
    const int i = c->indice(m_choisi);
    return i < 0 ? nullptr : &c->calques[i];
}

void Document::choisir(const QString &idCalque, bool ajouter)
{
    if (ajouter && !idCalque.isEmpty()) {
        if (m_choisis.contains(idCalque))
            m_choisis.removeAll(idCalque);
        else
            m_choisis.append(idCalque);
        m_choisi = m_choisis.isEmpty() ? QString() : m_choisis.last();
    } else {
        m_choisi = idCalque;
        m_choisis = idCalque.isEmpty() ? QStringList() : QStringList{idCalque};
    }
    clesChoisies.clear();
    emit selectionChange();
}

void Document::allerA(double t)
{
    const Composition *c = comp();
    if (!c)
        return;
    t = std::clamp(t, 0.0, std::max(0.0, c->duree - 1.0 / c->ips));
    t = c->image(t) / c->ips;
    if (std::abs(t - m_temps) < 1e-9)
        return;
    m_temps = t;
    emit tempsChange(t);
}

void Document::imageSuivante(int n)
{
    if (const Composition *c = comp())
        allerA(m_temps + n / c->ips);
}

void Document::remplacer(const Projet &p)
{
    const QString avant = projet.active;
    projet = p;
    if (!comp() && !projet.compositions.isEmpty())
        projet.active = projet.compositions.first().id;
    if (comp() && comp()->indice(m_choisi) < 0) {
        m_choisi.clear();
        m_choisis.clear();
        emit selectionChange();
    }
    if (avant != projet.active)
        emit compositionChange();
    emit change();
}

void Document::modifier(const QString &titre, const std::function<void(Projet &)> &f, const QString &fusion)
{
    const Projet avant = projet;
    Projet apres = projet;
    f(apres);
    remplacer(apres);
    historique.push(new CommandeProjet(this, avant, apres, titre,
                                       fusion.isEmpty() ? fusion : fusion + QString::number(m_geste)));
}

void Document::poserPropriete(const QString &idCalque, const QString &idProp, const QVector<double> &v,
                              const QString &fusion)
{
    const double t = m_temps;
    const QString comp = projet.active;
    modifier(tr("Changer : %1").arg(nomPropriete(idProp.section('/', -1))), [&](Projet &p) {
        Composition *c = p.composition(comp);
        if (!c)
            return;
        const int i = c->indice(idCalque);
        if (i < 0)
            return;
        if (Propriete *pr = trouverPropriete(c->calques[i], idProp))
            pr->poser(t, v);
    }, fusion);
}

void Document::basculerAnimation(const QString &idCalque, const QString &idProp)
{
    const double t = m_temps;
    const QString comp = projet.active;
    Calque *k = calqueChoisi();
    const bool anime = k && trouverPropriete(*k, idProp) && trouverPropriete(*k, idProp)->animee();
    modifier(anime ? tr("Arrêter l'animation") : tr("Animer"), [&](Projet &p) {
        Composition *c = p.composition(comp);
        const int i = c ? c->indice(idCalque) : -1;
        if (i < 0)
            return;
        Propriete *pr = trouverPropriete(c->calques[i], idProp);
        if (!pr)
            return;
        if (pr->animee()) {                 // garder la valeur vue à ce moment
            pr->valeur = pr->brut(t);
            pr->cles.clear();
        } else {
            pr->ajouterCle(t, pr->valeur);
        }
    });
}

void Document::nouveauProjet()
{
    Projet p;
    Composition c;
    c.id = nouvelId(QStringLiteral("comp"));
    c.nom = tr("Composition 1");
    p.compositions.append(c);
    p.active = c.id;
    projet = p;
    chemin.clear();
    historique.clear();
    m_temps = 0;
    m_choisi.clear();
    m_choisis.clear();
    clesChoisies.clear();
    rendu.oublierImages();
    emit compositionChange();
    emit selectionChange();
    emit tempsChange(0);
    emit change();
}

bool Document::ouvrir(const QString &fichier, QString *erreur)
{
    QFile f(fichier);
    if (!f.open(QIODevice::ReadOnly)) {
        if (erreur)
            *erreur = tr("Impossible de lire le fichier.");
        return false;
    }
    QJsonParseError pe;
    const QJsonDocument j = QJsonDocument::fromJson(f.readAll(), &pe);
    if (!j.isObject()) {
        if (erreur)
            *erreur = tr("Ce fichier n'est pas un projet Pixane Motion lisible.");
        return false;
    }
    QString avert;
    Projet p = Projet::depuisJson(j.object(), &avert);
    if (p.compositions.isEmpty()) {
        if (erreur)
            *erreur = tr("Ce projet ne contient aucune composition.");
        return false;
    }
    projet = p;
    chemin = fichier;
    historique.clear();
    m_temps = 0;
    m_choisi.clear();
    m_choisis.clear();
    clesChoisies.clear();
    rendu.oublierImages();
    if (erreur)
        *erreur = avert;
    emit compositionChange();
    emit selectionChange();
    emit tempsChange(0);
    emit change();
    return true;
}

bool Document::enregistrer(const QString &fichier, QString *erreur)
{
    QSaveFile f(fichier);
    if (!f.open(QIODevice::WriteOnly)) {
        if (erreur)
            *erreur = tr("Impossible d'écrire le fichier.");
        return false;
    }
    f.write(QJsonDocument(projet.versJson()).toJson(QJsonDocument::Indented));
    if (!f.commit()) {
        if (erreur)
            *erreur = tr("Impossible d'écrire le fichier.");
        return false;
    }
    chemin = fichier;
    historique.setClean();
    return true;
}
