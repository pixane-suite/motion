// Objets 3D .obj (avec leurs matières .mtl et leurs textures) et .stl (texte ou binaire). Voir modele3d.h.
#include "modele3d.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QtEndian>

#include <charconv>
#include <cmath>
#include <cstring>
#include <string_view>
#include <unordered_map>

#define N_(x) x

namespace motion {

namespace {

QString tr(const char *s) { return QCoreApplication::translate("motion", s); }

using Texte = std::string_view;

Texte rogner(Texte s)
{
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t'))
        s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r'))
        s.remove_suffix(1);
    return s;
}

Texte mot(Texte &s)
{
    s = rogner(s);
    size_t i = 0;
    while (i < s.size() && s[i] != ' ' && s[i] != '\t')
        ++i;
    const Texte m = s.substr(0, i);
    s.remove_prefix(i);
    return m;
}

bool nombre(Texte &s, float *v)
{
    Texte m = mot(s);
    if (!m.empty() && m.front() == '+')
        m.remove_prefix(1);
    const auto r = std::from_chars(m.data(), m.data() + m.size(), *v);
    if (m.empty() || r.ec != std::errc())
        return false;
    if (!std::isfinite(*v))
        *v = 0;
    return true;
}

int nombres(Texte &s, float *v, int maxi)
{
    int n = 0;
    while (n < maxi && nombre(s, v + n))
        ++n;
    return n;
}

QString chaine(Texte s) { return QString::fromUtf8(s.data(), qsizetype(s.size())); }

// f(ligne) pour chaque ligne ; « \ » en fin de ligne : la suivante continue
template <class F> void lignes(const QByteArray &t, F f)
{
    const char *p = t.constData(), *fin = p + t.size();
    std::string suite;
    while (p < fin) {
        const char *q = static_cast<const char *>(std::memchr(p, '\n', size_t(fin - p)));
        if (!q)
            q = fin;
        Texte l = rogner(Texte(p, size_t(q - p)));
        p = q + 1;
        if (!l.empty() && l.back() == '\\') {
            suite += l.substr(0, l.size() - 1);
            suite += ' ';
            continue;
        }
        if (!suite.empty()) {
            suite += l;
            f(rogner(suite));
            suite.clear();
        } else if (!l.empty()) {
            f(l);
        }
    }
}

// Texture : cherchée à côté de l'objet seulement (un chemin complet d'un autre ordinateur ne sert à rien, et un fichier
// reçu ne doit pas faire ouvrir autre chose) : le chemin relatif, sinon le nom seul.
QImage texture(const QString &dossier, Texte reste)
{
    QStringList essais;
    Texte r = rogner(reste);
    essais << chaine(r);                         // nom avec des espaces
    while (!r.empty() && r.front() == '-') {     // options : -s 1 1 1, -clamp on…
        mot(r);
        r = rogner(r);
        float v;
        for (Texte s = r; nombre(s, &v); s = r)
            r = rogner(s);
        Texte s = r;
        if (const Texte m = mot(s); m == "on" || m == "off")
            r = rogner(s);
        essais << chaine(r);
    }
    for (QString e : std::as_const(essais)) {
        e.replace('\\', '/');
        const bool relatif = QDir::isRelativePath(e) && !e.contains(QLatin1String(".."));
        for (const QString &x : {relatif ? e : QString(), QFileInfo(e).fileName()}) {
            if (x.isEmpty() || !QFileInfo(QDir(dossier).filePath(x)).isFile())
                continue;
            const QImage i(QDir(dossier).filePath(x));
            if (!i.isNull())
                return i.convertToFormat(QImage::Format_ARGB32);
        }
    }
    return {};
}

void lireMatieres(const QString &fichier, Modele3D *m, QHash<QString, int> *noms)
{
    QFile f(fichier);
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QString dossier = QFileInfo(fichier).absolutePath();
    MatiereModele *c = nullptr;
    lignes(f.readAll(), [&](Texte l) {
        const Texte k = mot(l);
        float v[3] = {};
        if (k == "newmtl") {
            m->matieres << MatiereModele();
            c = &m->matieres.last();
            noms->insert(chaine(rogner(l)), int(m->matieres.size()) - 1);
        } else if (!c) {
            return;
        } else if (k == "Kd") {
            if (nombres(l, v, 3) == 3)
                c->couleur = QVector4D(v[0], v[1], v[2], c->couleur.w());
        } else if (k == "Ke") {
            if (nombres(l, v, 3) == 3)
                c->emission = {v[0], v[1], v[2]};
        } else if (k == "d") {
            if (nombre(l, v))
                c->couleur.setW(std::clamp(v[0], 0.f, 1.f));
        } else if (k == "Tr") {
            if (nombre(l, v))
                c->couleur.setW(std::clamp(1 - v[0], 0.f, 1.f));
        } else if (k == "map_Kd") {
            c->texture = texture(dossier, l);
            if (!c->texture.isNull() && c->couleur.toVector3D().length() < 0.01f)
                c->couleur = QVector4D(1, 1, 1, c->couleur.w());   // Kd noir avec une texture : oubli courant
        }
    });
}

struct Coin {
    int v, t, n;
    bool operator==(const Coin &) const = default;
};
struct HacheCoin {
    size_t operator()(const Coin &c) const
    {
        return size_t(c.v) * 1000003u ^ size_t(c.t + 1) * 19349663u ^ size_t(c.n + 1) * 83492791u;
    }
};

} // namespace

void lireObj(const QByteArray &tout, const QString &dossier, Modele3D *m)
{
    std::vector<QVector3D> P, N;
    std::vector<QVector2D> T;
    std::vector<QRgb> couleurs;                  // extension courante : « v x y z r v b »
    QHash<QString, int> noms;                    // matières
    QHash<int, int> primitiveDe;                 // matière → primitive
    std::vector<std::unordered_map<Coin, quint32, HacheCoin>> connus;
    int matiere = -1;
    std::vector<quint32> face;
    lignes(tout, [&](Texte l) {
        const Texte k = mot(l);
        float v[6] = {};
        if (k == "v") {
            const int n = nombres(l, v, 6);
            P.push_back({v[0], v[1], v[2]});
            if (n == 6) {
                couleurs.resize(P.size() - 1, 0xffffffffu);
                couleurs.push_back(qRgb(int(std::clamp(v[3], 0.f, 1.f) * 255 + 0.5f), int(std::clamp(v[4], 0.f, 1.f) * 255 + 0.5f),
                                        int(std::clamp(v[5], 0.f, 1.f) * 255 + 0.5f)));
            }
        } else if (k == "vt") {
            nombres(l, v, 2);
            T.push_back({v[0], 1 - v[1]});
        } else if (k == "vn") {
            nombres(l, v, 3);
            N.push_back({v[0], v[1], v[2]});
        } else if (k == "usemtl") {
            matiere = noms.value(chaine(rogner(l)), -1);
        } else if (k == "mtllib") {
            QString f = chaine(rogner(l));
            f.replace('\\', '/');
            const QString proche = QDir(dossier).filePath(QFileInfo(f).fileName());
            lireMatieres(QDir::isRelativePath(f) && !f.contains(QLatin1String("..")) && QFileInfo::exists(QDir(dossier).filePath(f))
                             ? QDir(dossier).filePath(f) : proche, m, &noms);
        } else if (k == "f") {
            auto it = primitiveDe.constFind(matiere);
            if (it == primitiveDe.constEnd()) {
                it = primitiveDe.insert(matiere, int(m->primitives.size()));
                m->primitives << PrimitiveModele();
                m->primitives.last().matiere = matiere;
                connus.emplace_back();
            }
            PrimitiveModele &pr = m->primitives[*it];
            auto &vus = connus[size_t(*it)];
            face.clear();
            for (Texte c = mot(l); !c.empty(); c = mot(l)) {
                int x[3] = {0, 0, 0};            // point / texture / normale (1 = premier, négatif = depuis la fin)
                const char *p = c.data(), *fin = p + c.size();
                for (int i = 0; i < 3 && p < fin; ++i) {
                    const auto r = std::from_chars(p, fin, x[i]);
                    p = r.ptr;
                    if (p < fin && *p == '/')
                        ++p;
                    else
                        break;
                }
                auto rang = [](int i, size_t n) { const qint64 r = i > 0 ? qint64(i) - 1 : i < 0 ? qint64(n) + i : -1;
                                                  return r >= 0 && r < qint64(n) ? int(r) : -1; };
                const Coin q{rang(x[0], P.size()), rang(x[1], T.size()), rang(x[2], N.size())};
                if (q.v < 0)
                    continue;
                const auto [ou, neuf] = vus.try_emplace(q, quint32(pr.sommets.size()));
                if (neuf) {
                    SommetModele s;
                    s.p = P[size_t(q.v)];
                    if (q.t >= 0) s.uv = T[size_t(q.t)];
                    if (q.n >= 0) s.n = N[size_t(q.n)];
                    pr.sommets << s;
                    if (!couleurs.empty())
                        pr.couleurs << (size_t(q.v) < couleurs.size() ? couleurs[size_t(q.v)] : 0xffffffffu);
                }
                face.push_back(ou->second);
            }
            for (size_t i = 2; i < face.size(); ++i)
                pr.indices << face[0] << face[i - 1] << face[i];
        }
    });
}

void lireStl(const QByteArray &tout, Modele3D *m)
{
    // Z vers le haut dans ces fichiers (impression 3D) : redressé
    auto droit = [](float x, float y, float z) { return QVector3D(x, z, -y); };
    PrimitiveModele pr;
    const uchar *d = reinterpret_cast<const uchar *>(tout.constData());
    const qint64 n = tout.size() >= 84 ? qint64(qFromLittleEndian<quint32>(d + 80)) : -1;
    if (n > 0 && 84 + n * 50 <= tout.size() && (84 + n * 50 == tout.size() || !tout.startsWith("solid"))) {
        if (n > 100'000'000)
            return;
        pr.sommets.resize(n * 3);
        for (qint64 i = 0; i < n * 3; ++i) {
            float v[3];
            std::memcpy(v, d + 84 + (i / 3) * 50 + 12 + (i % 3) * 12, 12);
            pr.sommets[i].p = droit(v[0], v[1], v[2]);
        }
    } else {
        lignes(tout, [&](Texte l) {
            float v[3];
            if (mot(l) == "vertex" && nombres(l, v, 3) == 3) {
                SommetModele s;
                s.p = droit(v[0], v[1], v[2]);
                pr.sommets << s;
            }
        });
        pr.sommets.resize(pr.sommets.size() / 3 * 3);
    }
    pr.indices.resize(pr.sommets.size());
    for (qsizetype i = 0; i < pr.indices.size(); ++i)
        pr.indices[i] = quint32(i);
    if (!pr.indices.isEmpty())
        m->primitives << pr;
}

} // namespace motion
