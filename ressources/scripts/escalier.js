// Décaler les calques choisis en escalier | Stagger the chosen layers
// Chaque calque choisi commence un peu après le précédent (0,15 s), du haut vers le bas de la ligne de temps ;
// ses images clés suivent.
// Each chosen layer starts a little after the previous one (0.15 s), from top to bottom of the timeline; its
// keyframes follow.
var ecart = 0.15;
var ids = motion.choisis();
if (ids.length < 2)
    throw new Error("Choisissez au moins deux calques / choose at least two layers");
var tous = motion.calques();
var rang = 0;
for (var i = 0; i < tous.length; ++i) {
    if (ids.indexOf(tous[i].id) < 0)
        continue;
    motion.decaler(tous[i].id, rang * ecart);
    rang++;
}
motion.ecrire(rang + " calques en escalier, " + ecart + " s entre deux");
