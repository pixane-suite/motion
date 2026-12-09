// Compte à rebours | Countdown
// Un texte qui compte de 10 à 0 au centre, une seconde par chiffre, chaque chiffre arrive en rebond.
// A text counting from 10 to 0 in the middle, one second per number, each number bounces in.
var depart = 10;
var c = motion.composition();
var t0 = motion.temps();
for (var n = depart; n >= 0; --n) {
    var id = motion.nouveauCalque("texte", String(n));
    var debut = t0 + (depart - n);
    motion.regler(id, "entree", debut);
    motion.regler(id, "sortie", Math.min(c.duree, debut + 1));
    motion.poser(id, "taille_texte", c.hauteur / 3);
    motion.cle(id, "echelle", debut, [0, 0]);
    motion.cle(id, "echelle", debut + 0.5, [100, 100], "rebond");
}
motion.ecrire("Compte à rebours de " + depart + " s ajouté / countdown added");
