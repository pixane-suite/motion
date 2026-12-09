// Placer au hasard (calques choisis) | Random placement (chosen layers)
// Chaque calque choisi va à une place, une rotation et une taille au hasard, en glissant pendant 1 s.
// Each chosen layer moves to a random place, rotation and size, sliding for 1 s.
var c = motion.composition();
var t = motion.temps();
var ids = motion.choisis();
if (ids.length === 0)
    throw new Error("Choisissez des calques / choose layers");
for (var i = 0; i < ids.length; ++i) {
    var id = ids[i];
    motion.cle(id, "position", t, motion.valeur(id, "position", t));
    motion.cle(id, "position", t + 1, [Math.random() * c.largeur, Math.random() * c.hauteur], "douce");
    motion.cle(id, "rotation", t, motion.valeur(id, "rotation", t));
    motion.cle(id, "rotation", t + 1, Math.random() * 60 - 30, "douce");
    var e = 60 + Math.random() * 80;
    motion.cle(id, "echelle", t, motion.valeur(id, "echelle", t));
    motion.cle(id, "echelle", t + 1, [e, e], "douce");
}
motion.ecrire(ids.length + " calques placés au hasard");
