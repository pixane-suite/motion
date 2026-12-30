// Suivi de caméra 3D sans fenêtre : « Animation > Suivre la caméra 3D de la vidéo » appliqué au premier calque vidéo d'un
// projet.
//
//   essai_camera <projet.pixmot> <sortie.pixmot>
#include "media.h"
#include "projet.h"
#include "rendu.h"
#include "suivi_camera.h"

#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>

#include <algorithm>
#include <cstdio>

using namespace motion;

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    const QStringList a = app.arguments();
    if (a.size() < 3) {
        std::printf("essai_camera <projet.pixmot> <sortie.pixmot>\n");
        return 2;
    }
    QFile f(a[1]);
    if (!f.open(QIODevice::ReadOnly))
        return 2;
    QString erreur;
    Projet p = Projet::depuisJson(QJsonDocument::fromJson(f.readAll()).object(), &erreur);
    Composition *c = p.composition(p.active);
    if (!c && !p.compositions.isEmpty())
        c = &p.compositions[0];
    if (!c) {
        std::printf("projet illisible : %s\n", qPrintable(erreur));
        return 1;
    }
    const auto it = std::find_if(c->calques.begin(), c->calques.end(), [](const Calque &k) { return k.genre == Genre::Video; });
    if (it == c->calques.end()) {
        std::printf("aucune vidéo\n");
        return 1;
    }
    const Calque v = *it;
    const double pas = 1.0 / std::max(1.0, c->ips);
    Videos vids;
    const CameraSuivie cs = suivreCamera([&](double t) { return vids.image(v.fichier, v.tempsSource(t)); }, std::max(0.0, v.entree),
                                         std::min(v.sortie, c->duree) - pas, pas);
    std::printf("%d images, %d points de la scène, écart moyen %.2f px%s %s\n", int(cs.poses.size()), int(cs.points.size()), cs.erreur,
                cs.rotationSeule ? ", rotation seule" : "", qPrintable(cs.probleme));
    if (cs.poses.isEmpty())
        return 1;
    appliquerCamera(*c, v.id, cs, 8);
    for (const Calque &k : c->calques)
        if (k.genre == Genre::Nul)
            std::printf("%s : %.0f %.0f %.0f ; rotation %.1f %.1f %.1f\n", qPrintable(k.nom), k.position.valeur.value(0), k.position.valeur.value(1),
                        k.position_z.valeur.value(0), k.rotation_x.valeur.value(0), k.rotation_y.valeur.value(0), k.rotation.valeur.value(0));
    QFile s(a[2]);
    if (!s.open(QIODevice::WriteOnly))
        return 1;
    s.write(QJsonDocument(p.versJson()).toJson());
    return 0;
}
