// Objets 3D : lecture (glTF ; les autres formats ailleurs) et dessin. Voir modele3d.h.
#include "modele3d.h"
#include "armature3d.h"
#include "environnement3d.h"
#include "lumieres.h"
#include "scene3d.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutex>
#include <QPainter>
#include <QQuaternion>
#include <QUrl>
#include <QtEndian>
#include <QCoreApplication>
#include <algorithm>
#include <cmath>
#include <execution>
#include <functional>
#include <numeric>
#include <vector>

#define N_(x) x

namespace motion {

namespace {

QString tr(const char *s) { return QCoreApplication::translate("motion", s); }

// ---------- lecture du fichier ----------

struct Lecteur {
    QJsonObject g;
    QVector<QByteArray> tampons;
    QString dossier;
    QString erreur;

    QByteArray donneesUri(const QString &uri)
    {
        if (uri.startsWith(QLatin1String("data:"))) {
            const int v = uri.indexOf(',');
            return v < 0 ? QByteArray() : QByteArray::fromBase64(uri.mid(v + 1).toLatin1());
        }
        QFile f(QDir(dossier).filePath(QUrl::fromPercentEncoding(uri.toUtf8())));
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }

    // une vue de tampon : octets et pas entre deux éléments (0 = serré)
    bool vue(int i, QByteArray *octets, int *pas)
    {
        const QJsonObject v = g["bufferViews"].toArray().at(i).toObject();
        const int b = v["buffer"].toInt(-1);
        if (b < 0 || b >= tampons.size())
            return false;
        const qint64 deb = v["byteOffset"].toInteger(0), lg = v["byteLength"].toInteger(0);
        if (deb < 0 || lg < 0 || deb + lg > tampons[b].size())
            return false;
        *octets = tampons[b].mid(int(deb), int(lg));
        *pas = v["byteStride"].toInt(0);
        return true;
    }

    // un accesseur lu en nombres (par élément : « comp » valeurs)
    bool accesseur(int i, QVector<float> *sortie, int *comp, int *nombre)
    {
        const QJsonObject a = g["accessors"].toArray().at(i).toObject();
        if (a.isEmpty())
            return false;
        static const QHash<QString, int> TYPES = {{"SCALAR", 1}, {"VEC2", 2}, {"VEC3", 3}, {"VEC4", 4}, {"MAT4", 16}};
        const int c = TYPES.value(a["type"].toString(), 0), n = a["count"].toInt(0), ct = a["componentType"].toInt();
        const bool norm = a["normalized"].toBool(false);
        int taille = 0;
        switch (ct) {
        case 5120: case 5121: taille = 1; break;
        case 5122: case 5123: taille = 2; break;
        case 5125: case 5126: taille = 4; break;
        default: return false;
        }
        if (c == 0 || n <= 0)
            return false;
        *comp = c;
        *nombre = n;
        if (n > 100'000'000 / c)
            return false;
        sortie->fill(0.f, n * c);
        if (!a.contains("bufferView"))            // tout à zéro (permis par le format), sauf quelques valeurs à part
            return eparses(a, sortie, c);
        QByteArray o;
        int pas = 0;
        if (!vue(a["bufferView"].toInt(), &o, &pas))
            return false;
        if (pas <= 0)
            pas = c * taille;
        const qint64 deb = a["byteOffset"].toInteger(0);
        if (deb < 0 || deb + qint64(n - 1) * pas + qint64(c) * taille > o.size())
            return false;
        const uchar *d = reinterpret_cast<const uchar *>(o.constData()) + deb;
        for (int e = 0; e < n; ++e)
            for (int k = 0; k < c; ++k) {
                const uchar *q = d + qint64(e) * pas + qint64(k) * taille;
                float x = 0;
                switch (ct) {
                case 5120: x = float(qint8(*q)); if (norm) x = std::max(x / 127.f, -1.f); break;
                case 5121: x = float(*q); if (norm) x /= 255.f; break;
                case 5122: x = float(qFromLittleEndian<qint16>(q)); if (norm) x = std::max(x / 32767.f, -1.f); break;
                case 5123: x = float(qFromLittleEndian<quint16>(q)); if (norm) x /= 65535.f; break;
                case 5125: x = float(qFromLittleEndian<quint32>(q)); break;
                case 5126: x = qFromLittleEndian<float>(q); break;
                }
                (*sortie)[e * c + k] = x;
            }
        return eparses(a, sortie, c);
    }

    // valeurs « éparses » : quelques éléments remplacés (déformations surtout)
    bool eparses(const QJsonObject &a, QVector<float> *sortie, int c)
    {
        if (!a.contains("sparse"))
            return true;
        const QJsonObject sp = a["sparse"].toObject(), oi = sp["indices"].toObject(), ov = sp["values"].toObject();
        const int n = sp["count"].toInt(0), ci = oi["componentType"].toInt(), ti = ci == 5121 ? 1 : ci == 5123 ? 2 : ci == 5125 ? 4 : 0;
        QByteArray i, v;
        int pas = 0;
        const qint64 di = oi["byteOffset"].toInteger(0), dv = ov["byteOffset"].toInteger(0);
        if (ti == 0 || a["componentType"].toInt() != 5126 || n < 0 || di < 0 || dv < 0 || !vue(oi["bufferView"].toInt(-1), &i, &pas) ||
            !vue(ov["bufferView"].toInt(-1), &v, &pas) || di + qint64(n) * ti > i.size() || dv + qint64(n) * c * 4 > v.size())
            return false;
        const uchar *pi = reinterpret_cast<const uchar *>(i.constData()) + di, *pv = reinterpret_cast<const uchar *>(v.constData()) + dv;
        for (int e = 0; e < n; ++e) {
            const quint32 r = ti == 1 ? pi[e] : ti == 2 ? qFromLittleEndian<quint16>(pi + e * 2) : qFromLittleEndian<quint32>(pi + e * 4);
            if (qint64(r) * c + c > sortie->size())
                return false;
            for (int k = 0; k < c; ++k)
                (*sortie)[qsizetype(r) * c + k] = qFromLittleEndian<float>(pv + (qint64(e) * c + k) * 4);
        }
        return true;
    }

    QImage image(int i)
    {
        const QJsonObject im = g["images"].toArray().at(i).toObject();
        QByteArray o;
        if (im.contains("uri")) {
            o = donneesUri(im["uri"].toString());
        } else if (im.contains("bufferView")) {
            int pas = 0;
            vue(im["bufferView"].toInt(), &o, &pas);
        }
        QImage r = QImage::fromData(o);
        return r.isNull() ? r : r.convertToFormat(QImage::Format_ARGB32);
    }
};

double versSrgb(double x)
{
    x = std::clamp(x, 0.0, 1.0);
    return x <= 0.0031308 ? 12.92 * x : 1.055 * std::pow(x, 1 / 2.4) - 0.055;
}

QMatrix4x4 matriceNoeud(const QJsonObject &n)
{
    QMatrix4x4 m;
    const QJsonArray mat = n["matrix"].toArray();
    if (mat.size() == 16) {
        for (int c = 0; c < 4; ++c)
            for (int r = 0; r < 4; ++r)
                m(r, c) = float(mat[c * 4 + r].toDouble());
        return m;
    }
    const QJsonArray t = n["translation"].toArray(), q = n["rotation"].toArray(), s = n["scale"].toArray();
    if (t.size() == 3)
        m.translate(float(t[0].toDouble()), float(t[1].toDouble()), float(t[2].toDouble()));
    if (q.size() == 4)
        m.rotate(QQuaternion(float(q[3].toDouble()), float(q[0].toDouble()), float(q[1].toDouble()), float(q[2].toDouble()))
                     .normalized());
    if (s.size() == 3)
        m.scale(float(s[0].toDouble()), float(s[1].toDouble()), float(s[2].toDouble()));
    return m;
}

// maillage : triangles comptés et boîte englobante (sommets utilisés)
void mesurer(Modele3D *m)
{
    bool premier = true;
    for (const PrimitiveModele &pr : std::as_const(m->primitives)) {
        m->triangles += int(pr.indices.size() / 3);
        for (const quint32 i : pr.indices) {
            const QVector3D p = pr.sommets[i].p;
            if (premier)
                m->min = m->max = p;
            premier = false;
            m->min = QVector3D(std::min(m->min.x(), p.x()), std::min(m->min.y(), p.y()), std::min(m->min.z(), p.z()));
            m->max = QVector3D(std::max(m->max.x(), p.x()), std::max(m->max.y(), p.y()), std::max(m->max.z(), p.z()));
        }
    }
    if (m->triangles == 0)
        m->erreur = tr(N_("Aucune surface à dessiner dans ce fichier."));
}

std::shared_ptr<Modele3D> lire(const QString &fichier)
{
    auto m = std::make_shared<Modele3D>();
    if (estForme3D(fichier)) {
        construireForme(fichier, m.get());
        mesurer(m.get());
        return m;
    }
    QFile f(fichier);
    if (!f.open(QIODevice::ReadOnly)) {
        m->erreur = tr(N_("Fichier introuvable ou illisible."));
        return m;
    }
    // le fichier est lu à sa place, sans copie : une scène en taches pèse souvent plusieurs centaines de Mo
    const uchar *place = f.size() > 0 ? f.map(0, f.size()) : nullptr;
    const QByteArray tout = place ? QByteArray::fromRawData(reinterpret_cast<const char *>(place), f.size()) : f.readAll();
    const QString ext = QFileInfo(fichier).suffix().toLower();
    if (ext == QLatin1String("splat") || ext == QLatin1String("spz") || ext == QLatin1String("ply") || ext == QLatin1String("obj") ||
        ext == QLatin1String("stl")) {
        if (ext == QLatin1String("splat"))
            lireSplat(tout, m.get());
        else if (ext == QLatin1String("spz"))
            lireSpz(tout, m.get());
        else if (ext == QLatin1String("ply"))
            lirePly(tout, m.get());
        else if (ext == QLatin1String("obj"))
            lireObj(tout, QFileInfo(fichier).absolutePath(), m.get());
        else
            lireStl(tout, m.get());
        if (m->erreur.isEmpty() && m->taches.empty())
            mesurer(m.get());
        return m;
    }
    Lecteur L;
    L.dossier = QFileInfo(fichier).absolutePath();
    QByteArray json, bin;
    if (tout.startsWith("glTF")) {                // .glb : en-tête, morceau JSON, morceau binaire
        const uchar *d = reinterpret_cast<const uchar *>(tout.constData());
        qint64 pos = 12;
        while (pos + 8 <= tout.size()) {
            const quint32 lg = qFromLittleEndian<quint32>(d + pos), genre = qFromLittleEndian<quint32>(d + pos + 4);
            if (pos + 8 + lg > quint64(tout.size()))
                break;
            if (genre == 0x4E4F534A)
                json = tout.mid(int(pos + 8), int(lg));
            else if (genre == 0x004E4942)
                bin = tout.mid(int(pos + 8), int(lg));
            pos += 8 + lg;
        }
    } else {
        json = tout;
    }
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (!doc.isObject()) {
        m->erreur = tr(N_("Ce n'est pas un fichier glTF lisible."));
        return m;
    }
    L.g = doc.object();
    for (const QJsonValue &e : L.g["extensionsRequired"].toArray()) {
        const QString nom = e.toString();         // sans effet sur la forme : lisibles quand même
        if (nom == "KHR_mesh_quantization" || nom.startsWith("KHR_materials_"))
            continue;
        m->erreur = tr(N_("Fichier compressé ou extension non prise en charge : %1")).arg(e.toString());
        return m;
    }
    const QJsonArray tampons = L.g["buffers"].toArray();
    for (int i = 0; i < tampons.size(); ++i) {
        const QJsonObject b = tampons[i].toObject();
        L.tampons << (b.contains("uri") ? L.donneesUri(b["uri"].toString()) : bin);
    }

    // matières
    const QJsonArray textures = L.g["textures"].toArray();
    QHash<int, QImage> images;
    for (const QJsonValue &v : L.g["materials"].toArray()) {
        const QJsonObject mo = v.toObject();
        const QJsonObject pbr = mo["pbrMetallicRoughness"].toObject();
        MatiereModele mt;
        const QJsonArray bc = pbr["baseColorFactor"].toArray();
        if (bc.size() == 4)
            mt.couleur = QVector4D(float(versSrgb(bc[0].toDouble())), float(versSrgb(bc[1].toDouble())),
                                   float(versSrgb(bc[2].toDouble())), float(std::clamp(bc[3].toDouble(), 0.0, 1.0)));
        auto texture = [&](const QJsonValue &v) {
            const int src = textures.at(v.toObject()["index"].toInt(-1)).toObject()["source"].toInt(-1);
            if (src < 0)
                return QImage();
            if (!images.contains(src))
                images[src] = L.image(src);
            return images[src];
        };
        mt.texture = texture(pbr["baseColorTexture"]);
        mt.metal = float(std::clamp(pbr["metallicFactor"].toDouble(1), 0.0, 1.0));
        mt.rugosite = float(std::clamp(pbr["roughnessFactor"].toDouble(1), 0.0, 1.0));
        mt.textureMetal = texture(pbr["metallicRoughnessTexture"]);
        mt.textureNormale = texture(mo["normalTexture"]);
        mt.forceNormale = float(std::clamp(mo["normalTexture"].toObject()["scale"].toDouble(1), -10.0, 10.0));
        mt.textureEmission = texture(mo["emissiveTexture"]);
        const QJsonArray em = mo["emissiveFactor"].toArray();
        if (em.size() == 3)
            mt.emission = QVector3D(float(versSrgb(em[0].toDouble())), float(versSrgb(em[1].toDouble())),
                                    float(versSrgb(em[2].toDouble())));
        m->matieres << mt;
    }

    // nœuds de la scène (avec leurs enfants), maillages placés
    const QJsonArray noeuds = L.g["nodes"].toArray(), maillages = L.g["meshes"].toArray();
    QVector<int> racines;
    const QJsonArray scenes = L.g["scenes"].toArray();
    if (!scenes.isEmpty()) {
        for (const QJsonValue &v : scenes.at(L.g["scene"].toInt(0)).toObject()["nodes"].toArray())
            racines << v.toInt();
    } else {
        QVector<bool> enfant(noeuds.size());
        for (const QJsonValue &v : noeuds)
            for (const QJsonValue &c : v.toObject()["children"].toArray())
                if (c.toInt() >= 0 && c.toInt() < enfant.size())
                    enfant[c.toInt()] = true;
        for (int i = 0; i < noeuds.size(); ++i)
            if (!enfant[i])
                racines << i;
    }
    auto arm = std::make_shared<Armature3D>();
    arm->noeuds.resize(size_t(noeuds.size()));
    std::vector<std::vector<int>> enfants(size_t(noeuds.size()));
    for (int i = 0; i < noeuds.size(); ++i) {
        const QJsonObject n = noeuds[i].toObject();
        NoeudModele &d = arm->noeuds[size_t(i)];
        d.matrice = n["matrix"].toArray().size() == 16;
        d.m = matriceNoeud(n);
        const QJsonArray t = n["translation"].toArray(), q = n["rotation"].toArray(), e = n["scale"].toArray();
        if (t.size() == 3)
            d.t = {float(t[0].toDouble()), float(t[1].toDouble()), float(t[2].toDouble())};
        if (q.size() == 4)
            d.r = QQuaternion(float(q[3].toDouble()), float(q[0].toDouble()), float(q[1].toDouble()), float(q[2].toDouble())).normalized();
        if (e.size() == 3)
            d.s = {float(e[0].toDouble()), float(e[1].toDouble()), float(e[2].toDouble())};
        const QJsonObject maille = maillages.at(n["mesh"].toInt(-1)).toObject();
        for (const QJsonValue &w : (n.contains("weights") ? n["weights"] : maille["weights"]).toArray())
            d.poids.push_back(float(w.toDouble()));
        for (const QJsonValue &x : n["children"].toArray())
            if (const int e2 = x.toInt(-1); e2 >= 0 && e2 < noeuds.size() && e2 != i)
                enfants[size_t(i)].push_back(e2);
    }
    // les parents d'abord ; un morceau n'a qu'un parent (fichier abîmé : boucle ou deux parents, le premier compte)
    std::vector<char> vus(size_t(noeuds.size()), 0), dansScene(size_t(noeuds.size()), 0);
    auto descendre = [&](int depart, bool scene) {
        if (depart < 0 || depart >= noeuds.size() || vus[size_t(depart)])
            return;
        size_t pos = arm->ordre.size();
        arm->ordre.push_back(depart);
        vus[size_t(depart)] = 1;
        for (; pos < arm->ordre.size(); ++pos) {
            const int i = arm->ordre[pos];
            dansScene[size_t(i)] = scene;
            for (const int e : enfants[size_t(i)])
                if (!vus[size_t(e)]) {
                    vus[size_t(e)] = 1;
                    arm->noeuds[size_t(e)].parent = i;
                    arm->ordre.push_back(e);
                }
        }
    };
    for (const int r : racines)
        descendre(r, true);
    {   // os rangés hors de la scène affichée : placés aussi
        std::vector<char> enfant(size_t(noeuds.size()), 0);
        for (const auto &l : enfants)
            for (const int e : l)
                enfant[size_t(e)] = 1;
        for (int i = 0; i < noeuds.size(); ++i)
            if (!enfant[size_t(i)])
                descendre(i, false);
        for (int i = 0; i < noeuds.size(); ++i)
            descendre(i, false);
    }
    for (const QJsonValue &v : L.g["skins"].toArray()) {
        PeauModele p;
        for (const QJsonValue &o : v.toObject()["joints"].toArray())
            p.os.push_back(std::clamp(o.toInt(), 0, std::max(0, int(noeuds.size()) - 1)));
        p.inverses.resize(p.os.size());
        QVector<float> x;
        int cx = 0, nx = 0;
        if (v.toObject().contains("inverseBindMatrices") && L.accesseur(v.toObject()["inverseBindMatrices"].toInt(), &x, &cx, &nx) && cx == 16)
            for (size_t i = 0; i < p.os.size() && int(i) < nx; ++i)
                for (int a = 0; a < 16; ++a)
                    p.inverses[i](a % 4, a / 4) = x[qsizetype(i) * 16 + a];
        arm->peaux.push_back(p);
    }

    for (const int i : arm->ordre) {
        if (!dansScene[size_t(i)])
            continue;
        const QJsonObject n = noeuds[i].toObject();
        if (n.contains("mesh")) {
            for (const QJsonValue &pv : maillages.at(n["mesh"].toInt()).toObject()["primitives"].toArray()) {
                const QJsonObject po = pv.toObject();
                const int mode = po["mode"].toInt(4);
                if (mode < 4 || mode > 6)
                    continue;                     // points et lignes : pas de surface
                const QJsonObject at = po["attributes"].toObject();
                QVector<float> pos, nor, uv;
                int c = 0, nb = 0, cn = 0, nn = 0, cu = 0, nu = 0;
                if (!L.accesseur(at["POSITION"].toInt(-1), &pos, &c, &nb) || c != 3)
                    continue;
                const bool aN = at.contains("NORMAL") && L.accesseur(at["NORMAL"].toInt(), &nor, &cn, &nn) && cn == 3 && nn == nb;
                const bool aU = at.contains("TEXCOORD_0") && L.accesseur(at["TEXCOORD_0"].toInt(), &uv, &cu, &nu) && cu == 2 && nu == nb;
                PrimitiveModele pr;
                pr.matiere = po["material"].toInt(-1);
                if (pr.matiere >= m->matieres.size())
                    pr.matiere = -1;
                SourceModele src;
                src.noeud = i;
                src.sommets.resize(nb);
                for (int s = 0; s < nb; ++s) {
                    SommetModele &so = src.sommets[s];
                    so.p = QVector3D(pos[3 * s], pos[3 * s + 1], pos[3 * s + 2]);
                    if (aN)
                        so.n = QVector3D(nor[3 * s], nor[3 * s + 1], nor[3 * s + 2]);
                    if (aU)
                        so.uv = QVector2D(uv[2 * s], uv[2 * s + 1]);
                }
                // couleurs par sommet
                QVector<float> cs;
                int cc = 0, nc = 0;
                if (at.contains("COLOR_0") && L.accesseur(at["COLOR_0"].toInt(), &cs, &cc, &nc) && cc >= 3 && nc == nb) {
                    pr.couleurs.resize(nb);
                    for (int s = 0; s < nb; ++s)
                        pr.couleurs[s] = qRgb(int(versSrgb(cs[cc * s]) * 255 + 0.5), int(versSrgb(cs[cc * s + 1]) * 255 + 0.5),
                                              int(versSrgb(cs[cc * s + 2]) * 255 + 0.5));
                }
                // os et poids
                const int peau = n["skin"].toInt(-1);
                QVector<float> jo, po4;
                int cj = 0, nj = 0, cp = 0, np = 0;
                if (peau >= 0 && peau < int(arm->peaux.size()) && !arm->peaux[size_t(peau)].os.empty() && at.contains("JOINTS_0") &&
                    L.accesseur(at["JOINTS_0"].toInt(), &jo, &cj, &nj) && L.accesseur(at["WEIGHTS_0"].toInt(-1), &po4, &cp, &np) &&
                    cj == 4 && cp == 4 && nj == nb && np == nb) {
                    src.peau = peau;
                    src.os.resize(size_t(nb));
                    src.poids.resize(size_t(nb));
                    const float dernier = float(arm->peaux[size_t(peau)].os.size() - 1);
                    for (int s = 0; s < nb; ++s)
                        for (int a = 0; a < 4; ++a) {
                            src.os[size_t(s)][size_t(a)] = quint16(std::clamp(jo[4 * s + a], 0.f, dernier));
                            src.poids[size_t(s)][size_t(a)] = po4[4 * s + a];
                        }
                }
                // déformations
                for (const QJsonValue &dv : po["targets"].toArray()) {
                    SourceModele::Deformation d;
                    for (const auto &[cle, sortie] : {std::pair{"POSITION", &d.p}, std::pair{"NORMAL", &d.n}}) {
                        QVector<float> x;
                        int cx = 0, nx = 0;
                        const QJsonObject o = dv.toObject();
                        if (o.contains(QLatin1String(cle)) && L.accesseur(o[QLatin1String(cle)].toInt(), &x, &cx, &nx) && cx == 3 && nx == nb)
                            for (int s = 0; s < nb; ++s)
                                sortie->push_back({x[3 * s], x[3 * s + 1], x[3 * s + 2]});
                    }
                    src.deformations.push_back(d);
                }
                QVector<quint32> idx;
                if (po.contains("indices")) {
                    QVector<float> iv;
                    int ci = 0, ni = 0;
                    if (!L.accesseur(po["indices"].toInt(), &iv, &ci, &ni) || ci != 1)
                        continue;
                    idx.resize(ni);
                    for (int k = 0; k < ni; ++k)
                        idx[k] = quint32(iv[k]);
                } else {
                    idx.resize(nb);
                    std::iota(idx.begin(), idx.end(), 0u);
                }
                if (mode == 4) {
                    pr.indices = idx;
                } else {                          // bandes et éventails : en triangles
                    for (int k = 2; k < idx.size(); ++k) {
                        if (mode == 5)
                            pr.indices << idx[k % 2 ? k - 1 : k - 2] << idx[k % 2 ? k - 2 : k - 1] << idx[k];
                        else
                            pr.indices << idx[0] << idx[k - 1] << idx[k];
                    }
                }
                pr.indices.resize(pr.indices.size() / 3 * 3);
                for (const quint32 x : std::as_const(pr.indices))
                    if (x >= quint32(nb)) {
                        pr.indices.clear();
                        break;
                    }
                if (!pr.indices.isEmpty()) {
                    m->primitives << pr;
                    arm->sources.push_back(src);
                }
            }
        }
    }

    // animations
    for (const QJsonValue &v : L.g["animations"].toArray()) {
        const QJsonObject ao = v.toObject();
        const QJsonArray lecteurs = ao["samplers"].toArray();
        AnimationModele an;
        an.nom = ao["name"].toString();
        for (const QJsonValue &cv : ao["channels"].toArray()) {
            const QJsonObject ou = cv.toObject()["target"].toObject(), le = lecteurs.at(cv.toObject()["sampler"].toInt(-1)).toObject();
            CanalModele ca;
            ca.noeud = ou["node"].toInt(-1);
            const QString quoi = ou["path"].toString(), passage = le["interpolation"].toString();
            ca.cible = quoi == "translation" ? CanalModele::Place : quoi == "rotation" ? CanalModele::Rotation
                     : quoi == "scale" ? CanalModele::Echelle : CanalModele::Poids;
            ca.passage = passage == "STEP" ? CanalModele::Palier : passage == "CUBICSPLINE" ? CanalModele::Courbe : CanalModele::Lineaire;
            QVector<float> ts, vs;
            int ct = 0, nt = 0, cv2 = 0, nv = 0;
            if (ca.noeud < 0 || ca.noeud >= noeuds.size() || (ca.cible == CanalModele::Poids && quoi != "weights") ||
                !L.accesseur(le["input"].toInt(-1), &ts, &ct, &nt) || ct != 1 || !L.accesseur(le["output"].toInt(-1), &vs, &cv2, &nv))
                continue;
            const int parts = ca.passage == CanalModele::Courbe ? 3 : 1;
            ca.comp = ca.cible == CanalModele::Rotation ? 4 : ca.cible == CanalModele::Poids ? int(vs.size() / (qsizetype(nt) * parts)) : 3;
            if (ca.comp < 1 || vs.size() < qsizetype(nt) * parts * ca.comp || !std::is_sorted(ts.begin(), ts.end()))
                continue;
            ca.temps.assign(ts.begin(), ts.end());
            ca.valeurs.assign(vs.begin(), vs.end());
            an.duree = std::max(an.duree, double(ts.last()));
            an.canaux.push_back(ca);
        }
        if (!an.canaux.empty())
            arm->animations.push_back(an);
    }
    poserArmature(*m, *arm, -1, 0);
    mesurer(m.get());
    if (!arm->animations.empty())
        m->armature = arm;
    return m;
}

// ---------- dessin ----------

inline QVector4D texel(const QImage &t, float u, float v)
{
    const int w = t.width(), h = t.height();
    const float x = (u - std::floor(u)) * w - 0.5f, y = (v - std::floor(v)) * h - 0.5f;
    const int x0 = int(std::floor(x)), y0 = int(std::floor(y));
    const float fx = x - x0, fy = y - y0;
    auto px = [&](int a, int b) {
        a = ((a % w) + w) % w;
        b = ((b % h) + h) % h;
        const QRgb c = reinterpret_cast<const QRgb *>(t.constScanLine(b))[a];
        return QVector4D(qRed(c), qGreen(c), qBlue(c), qAlpha(c)) / 255.f;
    };
    return (px(x0, y0) * (1 - fx) + px(x0 + 1, y0) * fx) * (1 - fy) + (px(x0, y0 + 1) * (1 - fx) + px(x0 + 1, y0 + 1) * fx) * fy;
}

// Matière réaliste, en lumière linéaire : base (couleur), métal, rugosité ; lumières de la scène et environnement.
QVector3D matiereReelle(const VueModele &v, const Environnement *env, bool envEclaire, float force, float ca, float sa, const QVector3D &p,
                        const QVector3D &n, const QVector3D &vue, const QVector3D &base, float metal, float rug)
{
    rug = std::clamp(rug, 0.03f, 1.f);
    const QVector3D f0 = QVector3D(0.04f, 0.04f, 0.04f) * (1 - metal) + base * metal, mat = base * (1 - metal);
    const float nv = std::clamp(QVector3D::dotProduct(n, vue), 1e-3f, 1.f);
    QVector3D c;
    if (env) {
        // part renvoyée selon l'angle (approximation de Karis)
        const float rx = 1 - rug, ry = 0.0425f - 0.0275f * rug, rz = 1.04f - 0.572f * rug, rw = 0.022f * rug - 0.04f;
        const float a = std::min(rx * rx, std::exp2(-9.28f * nv)) * rx + ry, A = -1.04f * a + rz, B = 1.04f * a + rw;
        const QVector3D r = (n * (2 * nv) - vue).normalized();
        c += env->reflet(tournerY(r, ca, sa), rug) * (f0 * A + QVector3D(B, B, B)) * force;
        if (envEclaire)
            c += mat * env->diffus.en(tournerY(n, ca, sa)) * force;
    }
    if (v.scene && v.scene->active()) {
        for (const LumiereScene &l : v.scene->lumieres)
            if (l.genre == 3)
                c += (mat + f0 * 0.5f) * versLineaire(l.couleur);
        const float a2 = rug * rug * rug * rug;
        chaqueLumiere(*v.scene, p, n, v.id, v.recoitOmbres, [&](const QVector3D &vl, const QVector3D &lum, double ndl) {
            const QVector3D h = (vl + vue).normalized();
            const float nh = std::max(0.f, QVector3D::dotProduct(n, h)), vh = std::max(0.f, QVector3D::dotProduct(vue, h)), nl = float(ndl);
            const float d = nh * nh * (a2 - 1) + 1, D = a2 / std::max(1e-7f, d * d);         // × π : la lumière est comptée ainsi
            const float V = 0.5f / std::max(1e-4f, nl * std::sqrt(nv * nv * (1 - a2) + a2) + nv * std::sqrt(nl * nl * (1 - a2) + a2));
            const float f = std::pow(1 - vh, 5.f);
            const QVector3D F = f0 + (QVector3D(1, 1, 1) - f0) * f;
            c += (mat + F * std::min(12.f, D * V)) * versLineaire(lum) * nl;
        });
    }
    return c;
}

} // namespace

const QStringList &extensionsObjets3D()
{
    static const QStringList l = {QStringLiteral("*.gltf"), QStringLiteral("*.glb"), QStringLiteral("*.obj"), QStringLiteral("*.stl"),
                                  QStringLiteral("*.ply"), QStringLiteral("*.splat"), QStringLiteral("*.spz")};
    return l;
}

bool estObjet3D(const QString &fichier)
{
    return extensionsObjets3D().contains(QStringLiteral("*.") + QFileInfo(fichier).suffix(), Qt::CaseInsensitive);
}

std::shared_ptr<const Modele3D> chargerModele(const QString &fichier)
{
    static QMutex verrou;
    static QHash<QString, QPair<QDateTime, std::shared_ptr<const Modele3D>>> memoire;
    const QDateTime date = QFileInfo(fichier).lastModified();
    {
        QMutexLocker l(&verrou);
        const auto it = memoire.constFind(fichier);
        if (it != memoire.constEnd() && it->first == date)
            return it->second;
    }
    std::shared_ptr<const Modele3D> m = lire(fichier);
    QMutexLocker l(&verrou);
    size_t taches = m->taches.size();
    for (const auto &x : std::as_const(memoire))
        taches += x.second->taches.size();
    if (memoire.size() > 32 || taches > 30'000'000)      // une scène en taches : 40 octets par tache
        memoire.clear();
    memoire[fichier] = {date, m};
    return m;
}

void dessinerModele(QImage &img, const Modele3D &m, const VueModele &v)
{
    if (!m.ok() || img.isNull())
        return;
    if (!m.taches.empty())
        return dessinerNuage(img, m, v);
    const QMatrix4x4 pc = v.camera * v.placement;
    const QMatrix3x3 nm = v.placement.normalMatrix();
    const QMatrix3x3 nc = v.camera.normalMatrix();
    const QVector3D oeil = v.camera.inverted().map(QVector3D(0, 0, 0));
    // matière réaliste dès qu'il y a un environnement, ou une matière choisie pour le calque
    const std::shared_ptr<const Environnement> secours = v.matiere && !v.environnement ? chargerEnvironnement(QStringLiteral("studio")) : nullptr;
    const Environnement *env = v.environnement && v.environnement->ok() ? v.environnement : secours.get();
    const bool reel = env != nullptr;
    const bool envEclaire = !secours || !(v.scene && v.scene->active());   // sans environnement choisi : seulement les reflets
    const float envForce = float(secours ? 0.8 : v.envForce), envCa = float(std::cos(v.envRotation * M_PI / 180)),
                envSa = float(std::sin(v.envRotation * M_PI / 180));
    if (carte3d::dessiner(img, m, v, {env, envEclaire, envForce, envCa, envSa}))
        return;
    const float pres = 1.f;                       // plus près que ça : le triangle n'est pas dessiné

    // sommets transformés (tous les maillages bout à bout)
    std::vector<QVector3D> W, C, N;
    std::vector<QVector2D> UV;
    std::vector<QRgb> CS;                         // couleurs par sommet (vide si aucun maillage n'en a)
    struct Tri { int a, b, c, mat; QVector3D nf; bool lisse; };
    std::vector<Tri> tris;
    std::vector<QVector3D> TU, TV;                // sens des textures sur chaque triangle (petits reliefs), vide si inutile
    const bool reliefs = std::any_of(m.matieres.begin(), m.matieres.end(), [](const MatiereModele &x) { return !x.textureNormale.isNull(); });
    tris.reserve(size_t(m.triangles));
    for (const PrimitiveModele &pr : m.primitives) {
        const int base = int(W.size());
        for (const SommetModele &s : pr.sommets) {
            W.push_back(v.placement.map(s.p));
            C.push_back(pc.map(s.p));
            QVector3D n(nm(0, 0) * s.n.x() + nm(0, 1) * s.n.y() + nm(0, 2) * s.n.z(),
                        nm(1, 0) * s.n.x() + nm(1, 1) * s.n.y() + nm(1, 2) * s.n.z(),
                        nm(2, 0) * s.n.x() + nm(2, 1) * s.n.y() + nm(2, 2) * s.n.z());
            N.push_back(n.lengthSquared() > 1e-12f ? n.normalized() : QVector3D());
            UV.push_back(s.uv);
        }
        if (!pr.couleurs.isEmpty() || !CS.empty()) {
            CS.resize(size_t(base), 0xffffffffu);
            CS.insert(CS.end(), pr.couleurs.begin(), pr.couleurs.end());
            CS.resize(W.size(), 0xffffffffu);
        }
        for (int k = 0; k + 2 < pr.indices.size(); k += 3) {
            Tri t{base + int(pr.indices[k]), base + int(pr.indices[k + 1]), base + int(pr.indices[k + 2]), pr.matiere, {}, true};
            if (C[t.a].z() < pres || C[t.b].z() < pres || C[t.c].z() < pres)
                continue;
            t.nf = QVector3D::crossProduct(W[t.b] - W[t.a], W[t.c] - W[t.a]);
            if (t.nf.lengthSquared() < 1e-20f)
                continue;
            t.nf.normalize();
            t.lisse = !N[t.a].isNull() && !N[t.b].isNull() && !N[t.c].isNull();
            tris.push_back(t);
            if (reliefs) {
                const QVector3D e1 = W[t.b] - W[t.a], e2 = W[t.c] - W[t.a];
                const QVector2D d1 = UV[t.b] - UV[t.a], d2 = UV[t.c] - UV[t.a];
                const float det = d1.x() * d2.y() - d2.x() * d1.y();
                TU.push_back(std::abs(det) < 1e-12f ? QVector3D() : (e1 * d2.y() - e2 * d1.y()) / det);
                TV.push_back(std::abs(det) < 1e-12f ? QVector3D() : (e2 * d1.x() - e1 * d2.x()) / det);
            }
        }
    }
    if (tris.empty())
        return;

    // écran (sous-échantillonné ss × ss pour des bords lisses)
    const int Wi = img.width(), Hi = img.height();
    auto ecran = [&](const QVector3D &c) {
        return QPointF((v.largeur / 2 + v.zoom * c.x() / c.z()) * v.echelle, (v.hauteur / 2 + v.zoom * c.y() / c.z()) * v.echelle);
    };
    std::vector<QPointF> S(C.size());
    double x0 = 1e18, y0 = 1e18, x1 = -1e18, y1 = -1e18;
    std::vector<char> utile(C.size(), 0);
    for (const Tri &t : tris)
        utile[size_t(t.a)] = utile[size_t(t.b)] = utile[size_t(t.c)] = 1;
    for (size_t i = 0; i < C.size(); ++i)
        if (utile[i]) {
            S[i] = ecran(C[i]);
            x0 = std::min(x0, S[i].x()); x1 = std::max(x1, S[i].x());
            y0 = std::min(y0, S[i].y()); y1 = std::max(y1, S[i].y());
        }
    const int bx0 = std::max(0, int(std::floor(x0)) - 1), by0 = std::max(0, int(std::floor(y0)) - 1);
    const int bx1 = std::min(Wi, int(std::ceil(x1)) + 1), by1 = std::min(Hi, int(std::ceil(y1)) + 1);
    if (bx1 <= bx0 || by1 <= by0)
        return;
    const int bw = bx1 - bx0, bh = by1 - by0;
    const int ss = qint64(bw) * bh <= 4000000 ? 2 : 1;
    const int gw = bw * ss, gh = bh * ss;
    std::vector<float> prof(size_t(gw) * gh, 0.f), l1(size_t(gw) * gh), l2(size_t(gw) * gh);   // 1/z (plus grand = plus près)
    std::vector<int> num(size_t(gw) * gh, -1);

    // 1re passe : quel triangle est devant, à chaque échantillon
    // par bandes de lignes, chacune sur son fil : le résultat est le même que d'un seul tenant
    const int bande = 32;
    std::vector<int> bandes(size_t((gh + bande - 1) / bande));
    std::iota(bandes.begin(), bandes.end(), 0);
    std::for_each(std::execution::par, bandes.begin(), bandes.end(), [&](int nb) {
    const int haut = nb * bande, bas = std::min(gh, haut + bande) - 1;
    for (int ti = 0; ti < int(tris.size()); ++ti) {
        const Tri &t = tris[size_t(ti)];
        const QPointF p0 = (S[size_t(t.a)] - QPointF(bx0, by0)) * ss, p1 = (S[size_t(t.b)] - QPointF(bx0, by0)) * ss,
                      p2 = (S[size_t(t.c)] - QPointF(bx0, by0)) * ss;
        if (std::max({p0.y(), p1.y(), p2.y()}) < haut || std::min({p0.y(), p1.y(), p2.y()}) > bas + 1)
            continue;
        const double aire = (p1.x() - p0.x()) * (p2.y() - p0.y()) - (p1.y() - p0.y()) * (p2.x() - p0.x());
        if (std::abs(aire) < 1e-9)
            continue;
        const int ax = std::max(0, int(std::floor(std::min({p0.x(), p1.x(), p2.x()})))),
                  bx = std::min(gw - 1, int(std::ceil(std::max({p0.x(), p1.x(), p2.x()}))));
        const int ay = std::max(haut, int(std::floor(std::min({p0.y(), p1.y(), p2.y()})))),
                  by = std::min(bas, int(std::ceil(std::max({p0.y(), p1.y(), p2.y()}))));
        const float iz0 = 1.f / C[size_t(t.a)].z(), iz1 = 1.f / C[size_t(t.b)].z(), iz2 = 1.f / C[size_t(t.c)].z();
        for (int y = ay; y <= by; ++y) {
            const double py = y + 0.5;
            for (int x = ax; x <= bx; ++x) {
                const double px = x + 0.5;
                const double w0 = ((p1.x() - px) * (p2.y() - py) - (p1.y() - py) * (p2.x() - px)) / aire;
                const double w1 = ((p2.x() - px) * (p0.y() - py) - (p2.y() - py) * (p0.x() - px)) / aire;
                const double w2 = 1 - w0 - w1;
                if (w0 < 0 || w1 < 0 || w2 < 0)
                    continue;
                const float iz = float(w0 * iz0 + w1 * iz1 + w2 * iz2);
                const size_t o = size_t(y) * gw + x;
                if (iz > prof[o]) {
                    prof[o] = iz;
                    num[o] = ti;
                    l1[o] = float(w1);
                    l2[o] = float(w2);
                }
            }
        }
    }
    });

    // objets déjà dessinés et plus proches : ils cachent celui-ci ; puis il s'ajoute à eux
    if (ProfondeurObjets *z = v.profondeur; z && z->w == Wi * 2 && z->h == Hi * 2) {
        carte3d::rapatrier(*z);
        const int k = 2 / ss;
        for (int y = 0; y < gh; ++y)
            for (int x = 0; x < gw; ++x) {
                const size_t o = size_t(y) * gw + x;
                if (num[o] < 0)
                    continue;
                bool cache = false;
                for (int j = 0; j < k; ++j)
                    for (int i = 0; i < k; ++i) {
                        float &q = z->inverse[size_t((by0 * ss + y) * k + j) * z->w + size_t((bx0 * ss + x) * k + i)];
                        cache = cache || (i == 0 && j == 0 && q > prof[o] * 1.0001f);
                        if (v.ecrireProfondeur)
                            q = std::max(q, prof[o]);
                    }
                if (cache)
                    num[o] = -1;
            }
    }

    // 2e passe : couleur et lumière de chaque échantillon, moyenne par pixel
    QImage sortie(bw, bh, QImage::Format_ARGB32_Premultiplied);
    const QVector3D studio = QVector3D(-0.35f, -0.75f, -0.55f).normalized();   // vers la lumière (repère de la caméra)
    const bool scene = v.scene && v.scene->active();
    std::vector<int> lignes(static_cast<size_t>(bh));
    std::iota(lignes.begin(), lignes.end(), 0);
    std::for_each(std::execution::par, lignes.begin(), lignes.end(), [&](int y) {
        QRgb *out = reinterpret_cast<QRgb *>(sortie.scanLine(y));
        for (int x = 0; x < bw; ++x) {
            QVector4D acc;
            for (int sy = 0; sy < ss; ++sy)
                for (int sx = 0; sx < ss; ++sx) {
                    const size_t o = size_t(y * ss + sy) * gw + (x * ss + sx);
                    const int ti = num[o];
                    if (ti < 0)
                        continue;
                    const Tri &t = tris[size_t(ti)];
                    // barycentres corrigés de la perspective
                    const float s1 = l1[o], s2 = l2[o], s0 = 1 - s1 - s2;
                    float q0 = s0 / C[size_t(t.a)].z(), q1 = s1 / C[size_t(t.b)].z(), q2 = s2 / C[size_t(t.c)].z();
                    const float qs = q0 + q1 + q2;
                    q0 /= qs; q1 /= qs; q2 /= qs;
                    const QVector3D p = W[size_t(t.a)] * q0 + W[size_t(t.b)] * q1 + W[size_t(t.c)] * q2;
                    QVector3D n = t.lisse ? (N[size_t(t.a)] * q0 + N[size_t(t.b)] * q1 + N[size_t(t.c)] * q2).normalized() : t.nf;
                    const QVector3D vue = (oeil - p).normalized();
                    if (QVector3D::dotProduct(t.lisse && reliefs ? (QVector3D::dotProduct(t.nf, n) < 0 ? -t.nf : t.nf) : n, vue) < 0)
                        n = -n;                   // les deux faces sont dessinées
                    QVector2D uv;
                    if (t.mat >= 0)
                        uv = UV[size_t(t.a)] * q0 + UV[size_t(t.b)] * q1 + UV[size_t(t.c)] * q2;
                    if (t.mat >= 0 && !m.matieres[t.mat].textureNormale.isNull() && !TU[size_t(ti)].isNull()) {
                        const MatiereModele &mt = m.matieres[t.mat];
                        const QVector4D r = texel(mt.textureNormale, uv.x(), uv.y());
                        const QVector3D tu = (TU[size_t(ti)] - n * QVector3D::dotProduct(n, TU[size_t(ti)])).normalized();
                        QVector3D tv = QVector3D::crossProduct(n, tu);
                        if (QVector3D::dotProduct(tv, TV[size_t(ti)]) > 0)
                            tv = -tv;             // le vert de l'image monte, la texture descend
                        const QVector3D nn = (tu * ((r.x() * 2 - 1) * mt.forceNormale) + tv * ((r.y() * 2 - 1) * mt.forceNormale) +
                                              n * std::max(0.05f, r.z() * 2 - 1)).normalized();
                        if (!nn.isNull())
                            n = nn;
                    }
                    float metal = 0, rug = 0.5f;
                    QVector4D base(1, 1, 1, 1);
                    QVector3D emission;
                    if (t.mat >= 0) {
                        const MatiereModele &mt = m.matieres[t.mat];
                        base = mt.couleur;
                        emission = mt.emission;
                        if (!mt.texture.isNull())
                            base *= texel(mt.texture, uv.x(), uv.y());
                        if (!mt.textureEmission.isNull())
                            emission *= texel(mt.textureEmission, uv.x(), uv.y()).toVector3D();
                        metal = mt.metal;
                        rug = mt.rugosite;
                        if (reel && !mt.textureMetal.isNull()) {
                            const QVector4D r = texel(mt.textureMetal, uv.x(), uv.y());
                            rug *= r.y();
                            metal *= r.z();
                        }
                    }
                    base *= QVector4D(v.teinte, 1);
                    if (!CS.empty()) {
                        auto rvb = [&](int i) { const QRgb c = CS[size_t(i)]; return QVector4D(qRed(c), qGreen(c), qBlue(c), 255) / 255.f; };
                        base *= rvb(t.a) * q0 + rvb(t.b) * q1 + rvb(t.c) * q2;
                    }
                    QVector3D col;
                    const QVector3D b3 = base.toVector3D();
                    if (reel) {
                        if (v.matiere) {
                            metal = float(v.metal);
                            rug = float(v.rugosite);
                        }
                        col = versEcran(matiereReelle(v, env, envEclaire, envForce, envCa, envSa, p, n, vue, versLineaire(b3), metal, rug) +
                                        versLineaire(emission));
                    } else if (scene) {
                        QVector3D d, r;
                        lumiereEn(*v.scene, p, n, vue, v.id, v.recoitOmbres, v.brillance, &d, &r);
                        col = b3 * d + r + emission;
                    } else {
                        const QVector3D ncam = QVector3D(nc(0, 0) * n.x() + nc(0, 1) * n.y() + nc(0, 2) * n.z(),
                                                         nc(1, 0) * n.x() + nc(1, 1) * n.y() + nc(1, 2) * n.z(),
                                                         nc(2, 0) * n.x() + nc(2, 1) * n.y() + nc(2, 2) * n.z()).normalized();
                        const float dif = 0.30f + 0.70f * std::max(0.f, QVector3D::dotProduct(ncam, studio));
                        const QVector3D h = (studio + QVector3D(0, 0, -1)).normalized();
                        const float sp = float((0.12 + 0.5 * v.brillance) *
                                               std::pow(std::max(0.f, QVector3D::dotProduct(ncam, h)), 40.f));
                        col = b3 * dif + QVector3D(sp, sp, sp) + emission;
                    }
                    const float a = std::clamp(base.w(), 0.f, 1.f);
                    acc += QVector4D(std::clamp(col.x(), 0.f, 1.f) * a, std::clamp(col.y(), 0.f, 1.f) * a,
                                     std::clamp(col.z(), 0.f, 1.f) * a, a);
                }
            acc /= float(ss * ss);
            out[x] = qRgba(int(acc.x() * 255 + 0.5f), int(acc.y() * 255 + 0.5f), int(acc.z() * 255 + 0.5f), int(acc.w() * 255 + 0.5f));
        }
    });
    QPainter pt(&img);
    pt.drawImage(bx0, by0, sortie);
}

} // namespace motion
