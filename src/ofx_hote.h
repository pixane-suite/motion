// Modules OpenFX (norme ouverte d'effets d'image, licence BSD-3 ; en-têtes dans tiers/openfx).
// Pixane Motion est un « hôte » OFX : il cherche les modules (*.ofx.bundle) dans les dossiers de la variable
// OFX_PLUGIN_PATH, puis dans « Common Files\OFX\Plugins » ; chaque effet d'image trouvé (contexte « filtre ») devient un
// effet du catalogue, de type « ofx:<identifiant> », avec ses réglages (nombres, cases, listes, couleurs).
// Rendu sur le processeur, en 8 bits ou en flottant selon le module, image prémultipliée.
#pragma once

#include "effets.h"

#include <QImage>
#include <QStringList>
#include <QVector>

namespace motion::ofx {

// Effets des modules trouvés (cherchés une seule fois)
const QVector<DescriptionEffet> &descriptions();
// Dossiers où les modules sont cherchés
QStringList dossiers();
// Fichiers des modules chargés et ceux qui n'ont pas pu l'être (avec la raison), pour l'aide
QStringList rapport();
// Applique l'effet « ofx:… » ; faux si le module est absent ou a échoué (l'image reste alors telle quelle)
bool appliquer(QImage &img, const Effet &e, double t, double echelle);

} // namespace motion::ofx
