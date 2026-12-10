// Import d'un dessin SVG en formes modifiables : chaque élément dessiné (chemin, rectangle, cercle, ellipse, ligne,
// polyligne, polygone) devient un calque de forme « Tracé » (plume), avec son remplissage, son contour, son dégradé
// (deux couleurs) et son opacité ; les groupes et leurs transformations sont appliqués. Le texte SVG est repris en
// calques de texte. Le tout est rangé dans une composition de la taille du dessin.
#pragma once

#include "projet.h"

#include <QStringList>

namespace motion {

struct ImportSvg {
    Composition composition;
    QStringList avertissements;
    QString erreur;
    bool ok() const { return erreur.isEmpty(); }
};

ImportSvg importerSvg(const QString &fichier, double ips, double duree);
ImportSvg importerSvgTexte(const QByteArray &svg, const QString &nom, double ips, double duree);

} // namespace motion
