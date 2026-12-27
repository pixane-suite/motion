#include "scripts.h"

#include "animations_pretes.h"
#include "prereglages.h"
#include "effets.h"

#include <QCoreApplication>

#include <QJSEngine>
#include <QJSValueIterator>
#include <QJsonArray>
#include <QJsonDocument>
#include <QObject>
#include <QThread>
#include <QVariant>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

// texte montré à l'utilisateur, dans sa langue
static QString trm(const char *s) { return QCoreApplication::translate("motion", s); }

namespace motion {

// L'objet « motion » des scripts. Les erreurs (calque inconnu…) lèvent une exception JavaScript.
class PontScript : public QObject
{
    Q_OBJECT
public:
    PontScript(Projet &p, QJSEngine &m, double t, const QStringList &choisis) : m_p(p), m_m(m), m_t(t), m_choisis(choisis) {}
    QStringList messages, aChoisir;

    // ---- lecture
    Q_INVOKABLE double temps() const { return m_t; }
    // (de vrais objets et tableaux JavaScript : les listes de Qt données telles quelles gênent map, filter…)
    Q_INVOKABLE QJSValue composition()
    {
        const Composition *c = comp();
        if (!c)
            return {};
        QJSValue o = m_m.newObject();
        o.setProperty("id", c->id);
        o.setProperty("nom", c->nom);
        o.setProperty("largeur", c->largeur);
        o.setProperty("hauteur", c->hauteur);
        o.setProperty("ips", c->ips);
        o.setProperty("duree", c->duree);
        return o;
    }
    Q_INVOKABLE QJSValue calques()
    {
        QJSValue l = m_m.newArray();
        quint32 i = 0;
        if (const Composition *c = comp())
            for (const Calque &k : c->calques) {
                QJSValue o = m_m.newObject();
                o.setProperty("id", k.id);
                o.setProperty("nom", k.nom);
                o.setProperty("genre", genre(k.genre));
                l.setProperty(i++, o);
            }
        return l;
    }
    Q_INVOKABLE QJSValue choisis() { return tableau(m_choisis); }
    Q_INVOKABLE QJSValue proprietes(const QString &id)
    {
        QStringList l;
        if (Calque *k = calque(id)) {
            for (const Propriete *p : k->proprietes())
                l << p->id;
            for (int i = 0; i < k->effets.size(); ++i)          // réglages des effets : « effet0/force »…
                for (const Propriete &p : k->effets[i].params)
                    l << QStringLiteral("effet%1/%2").arg(i).arg(p.id);
        }
        return tableau(l);
    }
    // ---- effets et animations prêtes (ajoutés le 21/12/2026, pour l'assistant IA aussi)
    // ajoute un effet (type « flou », « lueur »… ou son nom français / anglais) ; rend son numéro (réglages « effetN/… »)
    Q_INVOKABLE int effet(const QString &id, const QString &type)
    {
        Calque *k = calque(id);
        if (!k)
            return -1;
        for (const DescriptionEffet &d : catalogueEffets())
            if (d.type.compare(type, Qt::CaseInsensitive) == 0 || QString::fromUtf8(d.nom).compare(type, Qt::CaseInsensitive) == 0
                || QCoreApplication::translate("motion", d.nom).compare(type, Qt::CaseInsensitive) == 0) {
                k->effets << nouvelEffet(d.type);
                return int(k->effets.size()) - 1;
            }
        QStringList l;
        for (const DescriptionEffet &d : catalogueEffets())
            l << d.type;
        erreur(trm("effet inconnu : %1 (%2)").arg(type, l.join(", ")));
        return -1;
    }
    Q_INVOKABLE void supprimerEffet(const QString &id, int n)
    {
        Calque *k = calque(id);
        if (k && (n < 0 || n >= k->effets.size()))
            return erreur(trm("pas d'effet n° %1 sur ce calque (%2 effet(s))").arg(n).arg(k->effets.size()));
        if (k)
            k->effets.removeAt(n);
    }
    Q_INVOKABLE QJSValue effets(const QString &id)
    {
        QStringList l;
        if (Calque *k = calque(id))
            for (const Effet &e : k->effets)
                l << e.type;
        return tableau(l);
    }
    // animation toute prête (« Fondu », « Rebond »… nom français ou anglais) ; durée en secondes ; t : pour les accents
    Q_INVOKABLE void animation(const QString &id, const QString &nom, const QJSValue &duree = QJSValue(), const QJSValue &t = QJSValue())
    {
        Calque *k = calque(id);
        Composition *c = comp();
        if (!k || !c)
            return;
        const auto &l = animationsPretes();
        for (int n = 0; n < l.size(); ++n)
            if (QString::fromUtf8(l[n].nom).compare(nom, Qt::CaseInsensitive) == 0
                || QCoreApplication::translate("motion", l[n].nom).compare(nom, Qt::CaseInsensitive) == 0) {
                if (!appliquerAnimationPrete(*k, *c, n, duree.isNumber() ? duree.toNumber() : 1.0,
                                             t.isNumber() ? t.toNumber() : m_t))
                    erreur(trm("ce calque ne se prête pas à cette animation : %1").arg(nom));
                return;
            }
        QStringList noms;
        for (const auto &a : l)
            noms << QString::fromUtf8(a.nom);
        erreur(trm("animation inconnue : %1 (%2)").arg(nom, noms.join(", ")));
    }
    // préréglage de la galerie (nom français ou anglais, ou identifiant) sur un calque, ou une liste de calques ; « t » :
    // milieu d'une transition. Rend l'id du calque créé (transition, fond, ambiance sans calque), sinon ''.
    Q_INVOKABLE QString prereglage(const QString &nom, const QJSValue &calques = QJSValue(), const QJSValue &t = QJSValue())
    {
        Composition *c = comp();
        if (!c)
            return {};
        QStringList ids;
        if (calques.isArray())
            for (int i = 0; i < std::min(10000, calques.property(QStringLiteral("length")).toInt()); ++i)
                ids << calques.property(quint32(i)).toString();
        else if (calques.isString() && !calques.toString().isEmpty())
            ids << calques.toString();
        for (const QString &id : std::as_const(ids))
            if (!calque(id))
                return {};
        for (const Prereglage &p : prereglages())
            if (p.id.compare(nom, Qt::CaseInsensitive) == 0 || QString::fromUtf8(p.nom).compare(nom, Qt::CaseInsensitive) == 0
                || QCoreApplication::translate("motion", p.nom).compare(nom, Qt::CaseInsensitive) == 0) {
                const double ici = t.isNumber() && std::isfinite(t.toNumber()) ? t.toNumber() : m_t;
                QString nouveau;
                if (!poserPrereglage(*c, ids, p, ici, &nouveau))
                    erreur(trm("ce préréglage se pose sur un calque qui accepte des effets : %1").arg(nom));
                return nouveau;
            }
        erreur(trm("préréglage inconnu : %1").arg(nom));
        return {};
    }
    Q_INVOKABLE QJSValue valeur(const QString &id, const QString &prop, const QJSValue &t = QJSValue())
    {
        Propriete *p = propriete(id, prop);
        if (!p)
            return {};
        return enJs(p->a(t.isNumber() ? t.toNumber() : m_t));
    }
    Q_INVOKABLE QJSValue lire(const QString &id, const QString &champ)
    {
        Calque *k = calque(id);
        if (!k)
            return {};
        if (champ == "nom") return k->nom;
        if (champ == "texte") return k->texte;
        if (champ == "couleur") return k->couleur.name(QColor::HexArgb);
        if (champ == "visible") return k->visible;
        if (champ == "entree") return k->entree;
        if (champ == "sortie") return k->sortie;
        if (champ == "debut") return k->debut;
        if (champ == "police") return k->police;
        if (champ == "parent") return k->parent;
        if (champ == "genre") return genre(k->genre);
        if (champ == "largeur") return k->largeur;
        if (champ == "hauteur") return k->hauteur;
        if (champ == "fichier") return k->fichier;
        erreur(trm("champ inconnu : %1").arg(champ));
        return {};
    }

    // ---- écriture
    Q_INVOKABLE void poser(const QString &id, const QString &prop, const QJSValue &v, const QJSValue &t = QJSValue())
    {
        if (Propriete *p = propriete(id, prop))
            p->poser(t.isNumber() ? t.toNumber() : m_t, depuisJs(v, p->valeur.size()));
    }
    Q_INVOKABLE void cle(const QString &id, const QString &prop, double t, const QJSValue &v, const QString &vitesse = QString())
    {
        Propriete *p = propriete(id, prop);
        if (!p)
            return;
        p->ajouterCle(t, depuisJs(v, p->valeur.size()));
        if (!vitesse.isEmpty()) {
            static const QStringList noms = {"lineaire", "douce", "entree", "sortie", "rebond", "elastique", "maintien"};
            const int n = int(noms.indexOf(vitesse));
            if (n < 0)
                return erreur(trm("vitesse inconnue : %1 (%2)").arg(vitesse, noms.join(", ")));
            const int i = p->cleA(t);
            if (i > 0)                       // la vitesse de la clé d'avant jusqu'à celle-ci
                appliquerVitesse(*p, i - 1, Vitesse(n));
        }
    }
    Q_INVOKABLE void effacerCles(const QString &id, const QString &prop)
    {
        if (Propriete *p = propriete(id, prop)) {
            if (!p->cles.isEmpty())
                p->valeur = p->a(m_t);
            p->cles.clear();
        }
    }
    Q_INVOKABLE void regler(const QString &id, const QString &champ, const QJSValue &v)
    {
        Calque *k = calque(id);
        if (!k)
            return;
        if (champ == "nom") k->nom = v.toString();
        else if (champ == "texte") k->texte = v.toString();
        else if (champ == "couleur") {
            const QColor c(v.toString());
            if (!c.isValid())
                return erreur(trm("couleur inconnue : %1").arg(v.toString()));
            k->couleur = c;
        } else if (champ == "visible") k->visible = v.toBool();
        else if (champ == "entree") k->entree = v.toNumber();
        else if (champ == "sortie") k->sortie = v.toNumber();
        else if (champ == "debut") k->debut = v.toNumber();
        else if (champ == "police") k->police = v.toString();
        else if (champ == "parent") k->parent = v.toString();
        else erreur(trm("champ inconnu : %1").arg(champ));
    }
    Q_INVOKABLE QString nouveauCalque(const QString &g, const QString &nom = QString())
    {
        Composition *c = comp();
        static const QStringList genres = {"couleur", "texte", "forme", "nul", "dessin", "camera"};
        static const Genre vrais[] = {Genre::Couleur, Genre::Texte, Genre::Forme, Genre::Nul, Genre::Dessin, Genre::Camera};
        const int n = int(genres.indexOf(g));
        if (!c || n < 0) {
            erreur(trm("genre de calque inconnu : %1 (%2)").arg(g, genres.join(", ")));
            return {};
        }
        Calque k = motion::nouveauCalque(vrais[n], *c);
        if (!nom.isEmpty()) {
            k.nom = nom;
            if (k.genre == Genre::Texte)
                k.texte = nom;
        }
        c->calques.prepend(k);
        return k.id;
    }
    Q_INVOKABLE QString dupliquer(const QString &id)
    {
        Composition *c = comp();
        Calque *k = calque(id);
        if (!c || !k)
            return {};
        Calque x = *k;
        x.id = nouvelId(QStringLiteral("c"));
        x.nom += QStringLiteral(" 2");
        c->calques.insert(c->indice(id), x);
        return x.id;
    }
    Q_INVOKABLE void supprimer(const QString &id)
    {
        Composition *c = comp();
        if (c && calque(id)) {
            c->calques.removeAt(c->indice(id));
            for (Calque &k : c->calques)
                if (k.parent == id)
                    k.parent.clear();
        }
    }
    Q_INVOKABLE void comportement(const QString &id, const QString &nom, const QJSValue &t0 = QJSValue())
    {
        Calque *k = calque(id);
        if (!k)
            return;
        for (int n = 0; n < nombreComportements(); ++n)
            if (nomComportement(n).compare(nom, Qt::CaseInsensitive) == 0) {
                for (const auto &[pid, m] : motion::comportement(n, t0.isNumber() ? t0.toNumber() : m_t))
                    if (Propriete *p = k->propriete(pid))
                        p->modulateurs << m;
                return;
            }
        QStringList noms;
        for (int n = 0; n < nombreComportements(); ++n)
            noms << nomComportement(n);
        erreur(trm("comportement inconnu : %1 (%2)").arg(nom, noms.join(", ")));
    }
    // tout le calque plus tard (ou plus tôt) : début, entrée, sortie, images clés, comportements
    Q_INVOKABLE void decaler(const QString &id, double dt)
    {
        Calque *k = calque(id);
        if (!k)
            return;
        k->debut += dt;
        k->entree += dt;
        k->sortie += dt;
        for (Propriete *p : k->proprietes()) {
            for (ImageCle &c : p->cles)
                c.temps += dt;
            for (Modulateur &m : p->modulateurs) {
                m.debut += dt;
                if (m.fin >= 0)
                    m.fin += dt;
            }
        }
        for (AnimTexte &a : k->animations_texte)
            for (Propriete *p : a.proprietes())
                for (ImageCle &c : p->cles)
                    c.temps += dt;
    }
    Q_INVOKABLE void choisir(const QJSValue &ids)
    {
        aChoisir.clear();
        for (int i = 0, n = ids.property("length").toInt(); i < n; ++i)
            aChoisir << ids.property(quint32(i)).toString();
        if (ids.isString())
            aChoisir << ids.toString();
    }
    Q_INVOKABLE void ecrire(const QJSValue &v) { messages << v.toString(); }
    // tout le projet (format du fichier .pixmot), et le remplacer
    Q_INVOKABLE QJSValue projetJson() { return m_m.toScriptValue(m_p.versJson().toVariantMap()); }
    Q_INVOKABLE void remplacerProjet(const QJSValue &o)
    {
        const QJsonObject j = QJsonObject::fromVariantMap(o.toVariant().toMap());
        Projet n = Projet::depuisJson(j);
        if (n.compositions.isEmpty())
            return erreur(trm("projet sans composition"));
        if (!n.composition(n.active))
            n.active = n.compositions[0].id;
        m_p = n;
    }

private:
    Projet &m_p;
    QJSEngine &m_m;
    double m_t;
    QStringList m_choisis;

    void erreur(const QString &s) { m_m.throwError(QJSValue::GenericError, s); }
    Composition *comp() { return m_p.composition(m_p.active); }
    Calque *calque(const QString &id)
    {
        Composition *c = comp();
        const int i = c ? c->indice(id) : -1;
        if (i < 0) {
            // aussi par le nom
            if (c)
                for (Calque &k : c->calques)
                    if (k.nom == id)
                        return &k;
            erreur(trm("calque inconnu : %1").arg(id));
            return nullptr;
        }
        return &c->calques[i];
    }
    Propriete *propriete(const QString &id, const QString &prop)
    {
        Calque *k = calque(id);
        if (!k)
            return nullptr;
        if (Propriete *p = k->propriete(prop))
            return p;
        if (Propriete *p = proprieteParChemin(*k, prop))           // « effet0/force », « masque0/opacite »…
            return p;
        QStringList l;
        for (const Propriete *p : k->proprietes())
            l << p->id;
        erreur(trm("propriété inconnue : %1 (%2)").arg(prop, l.join(", ")));
        return nullptr;
    }
    static QString genre(Genre g)
    {
        static const QStringList n = {"couleur", "image", "video", "son", "texte", "forme", "nul", "ajustement",
                                      "composition", "camera", "dessin"};
        return n.value(int(g));
    }
    QJSValue tableau(const QStringList &l)
    {
        QJSValue a = m_m.newArray(uint(l.size()));
        for (int i = 0; i < l.size(); ++i)
            a.setProperty(quint32(i), l[i]);
        return a;
    }
    QJSValue enJs(const QVector<double> &v)
    {
        if (v.size() == 1)
            return v[0];
        QJSValue a = m_m.newArray(uint(v.size()));
        for (int i = 0; i < v.size(); ++i)
            a.setProperty(quint32(i), v[i]);
        return a;
    }
    QVector<double> depuisJs(const QJSValue &v, qsizetype n)
    {
        QVector<double> r;
        if (v.isArray()) {
            const int l = v.property("length").toInt();
            for (int i = 0; i < l; ++i)
                r << v.property(quint32(i)).toNumber();
        } else {
            r << v.toNumber();
        }
        while (r.size() < n)                 // un seul nombre pour une valeur à 2 : les deux pareilles (échelle)
            r << r.value(0);
        return r;
    }
};

namespace {
ResultatScript executer(Projet &p, const QString &code, double temps, const QStringList &choisis, double limite)
{
    ResultatScript r;
    Projet copie = p;
    QJSEngine m;
    m.installExtensions(QJSEngine::ConsoleExtension);
    PontScript pont(copie, m, temps, choisis);
    m.globalObject().setProperty("motion", m.newQObject(&pont));
    QJSEngine::setObjectOwnership(&pont, QJSEngine::CppOwnership);
    // garde-fou : arrêter une boucle sans fin
    std::mutex verrou;
    std::condition_variable cv;
    bool fini = false;
    std::atomic<bool> arrete{false};
    std::thread garde([&] {
        std::unique_lock<std::mutex> l(verrou);
        if (!cv.wait_for(l, std::chrono::milliseconds(int(limite * 1000)), [&] { return fini; })) {
            arrete = true;
            m.setInterrupted(true);
        }
    });
    const QJSValue res = m.evaluate(code, QStringLiteral("script"));
    {
        std::lock_guard<std::mutex> l(verrou);
        fini = true;
    }
    cv.notify_all();
    garde.join();
    r.messages = pont.messages;
    if (arrete) {
        r.erreur = trm("arrêté au bout de %1 s (boucle sans fin ?)").arg(limite);
        return r;
    }
    if (res.isError()) {
        r.erreur = QStringLiteral("%1 (ligne %2)").arg(res.toString()).arg(res.property("lineNumber").toInt());
        return r;
    }
    r.ok = true;
    r.choisis = pont.aChoisir;
    p = copie;
    return r;
}
} // namespace

ResultatScript lancerScript(Projet &p, const QString &code, double temps, const QStringList &choisis, double limite)
{
    // dans un fil à part, avec une grande pile : le moteur JavaScript mesure la place qui reste sur la pile
    ResultatScript r;
    QThread *fil = QThread::create([&] { r = executer(p, code, temps, choisis, limite); });
    fil->setStackSize(16u * 1024 * 1024);
    fil->start();
    fil->wait();
    delete fil;
    return r;
}

} // namespace motion

#include "scripts.moc"

