"""Les tutoriels « refaire une animation » : consignes et actions (voir tuto.py)."""
from tuto import Tuto, quand

DOUCE, LIN = "Douce (entrée et sortie)", "Linéaire"
NUL = "Objet nul (pour guider d'autres calques)"
EFFETS = "Calque d'effets (agit sur tout ce qui est dessous)"
CAMERA = "Caméra (pour les calques 3D)"


def texte_flou(m):
    t = Tuto(1, "Texte flou bleu", "Un texte s'écrit tout seul, puis un titre sort du flou lettre par lettre, avec une "
             "lueur bleue comme un néon.", "9,5 secondes", "20 à 30 minutes", "Facile : commence par celui-ci",
             ["écrire un texte", "faire apparaître les lettres une par une", "ajouter un effet de lueur", "les images clés"])
    t.etape("Préparer la composition", "La composition est ta feuille de travail : sa taille et sa durée.")
    t.composition("Texte flou", 9.5)

    t.etape("Le fond bleu nuit", "Il sert de décor au titre. Il n'est visible qu'entre 2,4 s et 7 s.")
    t.calque("Couleur unie", montrer=True)
    t.effet("degrade", {"couleur1": (14, 42, 84), "couleur2": (0, 0, 0), "genre": 1, "echelle": 130})
    t.animer("opacite", [(2.4, 0), (3.4, 100), (6.6, 100), (7, 0)],
             intro="Le fond s'allume puis s'éteint : on anime son opacité (0 % = invisible, 100 % = bien visible).")
    t.bords(2.4, 7, image=True)
    t.resultat([3.4])

    t.etape("Le premier texte, tapé lettre par lettre")
    t.calque("Texte", montrer=True, texte="BLUR TEXT", police="Segoe UI Semibold", taille_texte=64)
    t.animation_texte("Entrée", "Machine à écrire", a=0.2)
    t.dire("Les lettres arrivent maintenant une par une. Appuie sur <kbd>Espace</kbd> pour regarder, puis encore pour arrêter.")
    t.animer("opacite", [(2.2, 100), (2.5, 0)], LIN, intro="Puis le texte disparaît vite :")
    t.bords(fin=2.5)
    t.resultat([0.8, 1.6])

    t.etape("Le titre qui sort du flou", "C'est le cœur de l'animation.")
    t.calque("Texte", texte="BLUR TEXT", police="Segoe UI Black", taille_texte=150, interlettre=2, couleur=(190, 232, 255))
    t.bords(2.6, 7)
    i = t.animation_texte("Entrée", "Flou de cinéma", a=2.7)
    t.dire("Le réglage tout prêt part du milieu du mot. On le fait partir du début, avec plus de flou :")
    t.regler_({f"anim{i}/ordre": "Du début à la fin", f"anim{i}/flou": 45, f"anim{i}/echelle": (135, 135)})
    t.animer("opacite", [(6.6, 100), (7, 0)], LIN)
    t.resultat([3.2, 3.6, 4.5])

    t.etape("La lueur bleue", "Une vraie lueur de néon, ce sont deux lueurs : une petite très forte, et une grande plus douce.")
    t.effet("lueur", {"couleur": (30, 140, 255), "rayon": 18, "force": 170})
    t.effet("lueur", {"couleur": (20, 90, 255), "rayon": 70, "force": 110})
    t.effet("aberration", {"force": 3})
    t.astuce("L'aberration chromatique décale un peu le rouge et le bleu, comme un vieil objectif. Mets 0 si tu n'aimes pas.")
    t.resultat([5])

    t.etape("Le petit texte en dessous")
    t.calque("Texte", texte="texte bleu en douceur", police="Segoe UI", taille_texte=26, interlettre=12,
             couleur=(170, 215, 255), position=(960, 640))
    t.bords(3.6, 7)
    i = t.animation_texte("Entrée", "Flou de cinéma", a=3.8)
    t.regler_({f"anim{i}/ordre": "Du début à la fin"})
    t.effet("lueur", {"couleur": (30, 140, 255), "rayon": 12, "force": 120})
    t.animer("opacite", [(6.6, 100), (7, 0)], LIN)
    t.resultat([4.6, 5.8])

    t.etape("Le texte de fin")
    t.calque("Texte", texte="Texte flou, astuce facile", police="Segoe UI Semibold", taille_texte=56)
    t.bords(debut=7.1)
    t.animation_texte("Entrée", "Machine à écrire", a=7.2)
    t.resultat([7.8, 9])
    t.fini([1.6, 3.6, 5.5, 9])
    return t


def bouton(m):
    t = Tuto(2, "Bouton à bord lumineux", "Un bouton noir dont le bord arc-en-ciel se dessine, brille et tourne sans arrêt.",
             "8 secondes", "20 minutes", "Facile",
             ["créer une forme", "dessiner un contour petit à petit", "un dégradé qui tourne", "empiler des lueurs"])
    t.etape("Préparer la composition")
    t.composition("Bord lumineux", 8)

    t.etape("Le reflet sur le sol", "On commence par ce qui est derrière : une tache de couleur floue, sous le bouton. "
            "Chaque nouveau calque se pose au-dessus des autres, donc on construit toujours du fond vers l'avant.")
    t.calque("Forme", montrer=True, forme="Ellipse", taille_forme=(600, 50), degrade_remplir="Arc-en-ciel", position=(960, 650))
    t.effet("flou", {"rayon": 40})
    t.animer("opacite", [(0.4, 0), (1.6, 45)])
    t.resultat([3])

    t.etape("Le bouton", "Un rectangle presque noir, aux coins très arrondis, avec un contour arc-en-ciel.")
    t.calque("Forme", taille_forme=(560, 130), arrondi=65, couleur=(6, 6, 10), contourner=True, epaisseur=6,
             degrade_contour="Arc-en-ciel")
    t.resultat([3], "Ton bouton, encore sans lumière")

    t.etape("Le contour qui se dessine", "« Fin du tracé » dit jusqu'où le contour est dessiné : 0 % = rien, 100 % = le tour complet.")
    t.animer("fin_trace", [(0.3, 0), (1.6, 100)])
    t.etape("Les couleurs qui tournent", "On fait tourner le dégradé de 900 degrés, soit deux tours et demi.")
    t.animer("angle_degrade", [(0, 0), (7.9, 900)], LIN)
    t.resultat([0.8, 1.2, 2], "Le contour se dessine et ses couleurs tournent")

    t.etape("L'arrivée du bouton", "Il grandit un peu en apparaissant.")
    t.animer("echelle", [(0, (70, 70)), (1, (100, 100))])
    t.animer("opacite", [(0, 0), (0.4, 100)])

    t.etape("La lumière", "Le secret est là : <b>trois lueurs l'une sur l'autre</b>, de plus en plus grandes. Choisis bien "
            "« Couleurs du calque », sinon la lueur serait jaune.")
    for rayon, force in ((10, 220), (35, 200), (110, 160)):
        t.effet("lueur", {"rayon": rayon, "force": force, "source": 1})
    t.resultat([3, 5], "Le bord brille dans ses propres couleurs")

    t.etape("Le texte du bouton")
    t.calque("Texte", texte="Edge Glow", police="Segoe UI Semibold", taille_texte=54)
    t.bords(debut=1)
    i = t.animation_texte("Entrée", "Flou de cinéma", a=1.2)
    t.dire("Les lettres arrivent en rose, puis deviennent blanches :")
    t.regler_({f"anim{i}/ordre": "Du début à la fin", f"anim{i}/flou": 25, f"anim{i}/couleur": (255, 40, 200),
               f"anim{i}/force_couleur": 100})
    t.effet("lueur", {"couleur": (255, 255, 255), "rayon": 10, "force": 50})
    t.resultat([1.8, 2.2, 4])
    t.fini([0.9, 1.5, 2.2, 5])
    return t


def creatif(m):
    t = Tuto(3, "Texte créatif MOTION", "Un trait traverse l'écran, les lettres montent en contour puis se remplissent, une "
             "balle saute de lettre en lettre, et tout recommence en noir sur blanc.", "12 secondes", "45 minutes", "Moyen",
             ["plusieurs animations sur un même texte", "une balle qui rebondit vraiment", "attacher un calque à un autre",
              "ranger plusieurs calques en un seul"])
    t.etape("Préparer la composition", "On fait d'abord la version blanche sur noir, qui dure 6 secondes.")
    t.composition("Texte créatif", 6)

    t.etape("Le trait qui passe")
    t.calque("Forme", montrer=True, taille_forme=(700, 5), couleur=(255, 255, 255))
    t.animer("position", [(0, (-400, 600)), (1, (640, 600))], "Arrivée douce",
             intro="Le premier nombre est la place en largeur, le deuxième en hauteur. −400 : le trait est encore hors de l'image.")
    t.animer("opacite", [(0.6, 100), (1, 0)], LIN)
    t.resultat([0.3, 0.6])

    t.etape("Le mot")
    t.calque("Texte", texte="MOTION", police="Segoe UI Black", taille_texte=190, contourner=True,
             couleur_contour=(255, 255, 255), epaisseur=4)
    i = t.animation_texte("Entrée", "Lettres qui montent", a=0.8)
    t.dire("On les fait venir de plus bas, un peu penchées :")
    t.regler_({f"anim{i}/position": (0, 260), f"anim{i}/rotation": -25})
    t.animation_texte("Contour puis remplissage", a=1.6)
    t.dire("Deux animations travaillent ensemble : la première fait monter les lettres, la deuxième les remplit.")
    t.effet("reflet", {"opacite": 35, "longueur": 45, "flou": 2})
    t.resultat([1.4, 2, 3, 4])

    t.etape("L'objet invisible qui avance", "L'astuce pour une balle qui saute : on sépare les deux mouvements. Un "
            "<b>objet nul</b> (invisible) avance tout droit ; la balle, attachée à lui, ne fait que monter et descendre.")
    t.calque(NUL)
    t.animer("position", [(1, (330, 0)), (1.6, (655, 0)), (3.4, (1262, 0)), (4, (1380, 0))], LIN)

    t.etape("La balle")
    t.calque("Forme", forme="Ellipse", taille_forme=(34, 34), couleur=(255, 255, 255))
    t.bords(debut=1)
    t.faire("Réglage <b>Parent</b>, tout en haut de PROPRIÉTÉS : choisis <b>Objet nul</b>. La balle le suit maintenant partout.")
    t.regler(parent="Objet nul")
    cles, s = [(1, (0, 600))], 1.6
    for n in range(6):
        cles.append((round(s * 30) / 30, (0, 440)))
        if n < 5:
            cles.append((round((s + 0.18) * 30) / 30, (0, 240 + n * 15)))
        s += 0.36
    cles.append((4, (0, 610)))
    t.animer("position", cles, LIN, intro="440 est la hauteur du dessus des lettres ; les petits nombres (240 à 300) sont les sommets des sauts.")
    bas = [0] + [1 + 2 * n for n in range(5)]
    haut = [2 + 2 * n for n in range(5)] + [11]
    t.dire("Pour un vrai rebond, la balle <b>ralentit en montant</b> et <b>accélère en tombant</b> :")
    t.faire("Choisis (<kbd>Ctrl</kbd> + clic) les losanges du <b>bas</b>, ceux d'où la balle monte, puis menu <b>Animation › Vitesse des images clés choisies › Arrivée douce</b>.")
    t.vitesse("position", "Arrivée douce", bas, dire=False)
    t.faire("Choisis les losanges du <b>haut</b> et le dernier contact, puis <b>Démarrage doux</b>.")
    t.vitesse("position", "Démarrage doux", haut, dire=False)
    t.ouvrir()
    t.ligne("Les losanges de la balle dans la ligne de temps (le petit triangle ▸ devant le nom du calque les montre).")
    t.ouvrir(False)
    t.animer("echelle", [(3.9, (100, 100)), (4, (160, 50)), (4.2, (0, 0))], intro="À la fin, la balle s'écrase puis disparaît :")
    t.resultat([1.8, 2.5, 3.2])

    t.etape("Le mot s'efface à la fin")
    t.choisir("MOTION")
    t.animer("opacite", [(5.3, 100), (5.9, 0)])

    t.etape("Tout ranger dans un seul calque", "Pour réutiliser l'animation, on la range dans une « précomposition » : un "
            "calque qui contient les autres.")
    t.faire("Clique sur le premier calque de la ligne de temps, puis <kbd>Maj</kbd> ou <kbd>Ctrl</kbd> + clic sur tous les autres.")
    t.c("choisir_tout")
    t.menu("Composition", "Précomposer les calques choisis", raccourci="Ctrl+Shift+C")
    t.declarer("Précomposition 1", "Composition")
    t.composition("Texte créatif", 12)

    t.etape("La version noire sur blanc")
    t.faire("D'abord le fond blanc, pour la deuxième moitié :")
    t.calque("Couleur unie", couleur=(255, 255, 255))
    t.bords(debut=6)
    t.choisir("Précomposition 1")
    t.menu("Édition", "Dupliquer", raccourci="Ctrl+D")
    t.declarer("Précomposition 1 (copie)", "Composition")
    t.faire(f"Tire la <b>barre entière</b> de la copie vers la droite, jusqu'à ce qu'elle commence à {quand(6)}.")
    t.c("temps", t=6)
    t.c("glisser_barre", calque=t.k, a=6)
    t.faire("Attrape son <b>nom</b> dans la ligne de temps et glisse-le tout en haut, au-dessus du fond blanc.")
    t.c("monter", calque=t.k)
    t.effet("inverser")
    t.ligne("La pile terminée : la copie au-dessus du fond blanc", [{"quoi": "barre", "nom": t.k}])
    t.resultat([3, 8, 9.5])
    t.fini([1.4, 2.5, 4.5, 8.5])
    return t


def pierre(m):
    t = Tuto(4, "Texte de pierre usée DECAY", "Un mot en pierre fissurée, épais, dans la brume, avec des rayons de lumière et "
             "une caméra qui avance.", "10 secondes", "45 minutes", "Moyen : beaucoup de réglages, mais rien de difficile",
             ["fabriquer une matière avec des effets", "donner du relief", "la caméra", "régler toute l'image d'un coup"])
    t.etape("Préparer la composition")
    t.composition("Texte usé", 10)

    t.etape("Le fond et la brume")
    t.calque("Couleur unie", montrer=True)
    t.effet("degrade", {"couleur1": (38, 72, 82), "couleur2": (3, 8, 10), "genre": 1, "echelle": 85})
    i = t.effet("bruit_fractal", {"taille": 500, "contraste": 120, "luminosite": -25, "mode": 2, "opacite": 55})
    t.animer(f"effet{i}/evolution", [(0, 0), (9.9, 60)], LIN, intro="La brume bouge : on fait évoluer le bruit dans le temps.")
    t.animer(f"effet{i}/deplacement_x", [(0, 0), (9.9, -80)], LIN)
    t.resultat([5])

    t.etape("La poussière", "Le réglage tout prêt « Neige », en très petit et très lent, devient de la poussière.")
    t.calque("", particules="particules_neige")
    t.regler_({"effet0/" + a: b for a, b in dict(debit=45, vitesse=12, gravite=12, vent=15, turbulence=60, taille=3.2,
               var_taille=70, couleur=(200, 210, 205), couleur_milieu=(180, 195, 190), couleur_fin=(160, 175, 170),
               opacite=55, flou_mouvement=0).items()})
    t.resultat([5])

    t.etape("Le mot")
    t.calque("Texte", texte="DECAY", police="Impact", gras=False, taille_texte=330, interlettre=6, couleur=(112, 132, 134),
             trois_d=True)
    t.astuce("« Calque 3D » ajoute la profondeur et les rotations X et Y : le mot peut tourner dans l'espace.")
    t.animer("rotation_y", [(0, 14), (9.9, -6)], LIN)
    t.animer("position_z", [(0, 250), (9.9, -120)], LIN)
    t.animer("opacite", [(0, 0), (1.5, 100), (9.2, 100), (9.9, 0)])
    t.resultat([5], "Le mot, encore tout lisse")

    t.etape("La matière : la pierre et ses fissures", "Trois effets l'un sur l'autre font le grain, les taches et les "
            "fissures. Le mode « Incrustation » les mélange à la couleur du texte au lieu de la remplacer.")
    t.effet("cellules", {"genre": 1, "taille": 70, "contraste": 90, "mode": 2, "opacite": 35})
    t.effet("bruit_fractal", {"genre": 1, "taille": 38, "complexite": 6, "contraste": 160, "mode": 2, "opacite": 65, "variante": 7})
    t.effet("cellules", {"genre": 0, "taille": 110, "epaisseur": 2.5, "contraste": 180, "luminosite": -30, "mode": 2,
                         "opacite": 60, "variante": 3})
    t.effet("couleurs", {"saturation": -55, "contraste": 15, "luminosite": -18})
    t.resultat([5], "La pierre apparaît")

    t.etape("Le relief")
    t.effet("biseau", {"taille": 9, "profondeur": 250, "angle": 120, "hauteur": 35})
    t.effet("extrusion", {"profondeur": 26, "angle": 75, "couleur": (40, 52, 56), "melange": 45, "assombrir": 75})
    t.effet("ombre", {"opacite": 80, "distance": 14, "douceur": 22})
    t.astuce("L'ordre des effets compte : le biseau vient après la matière, l'ombre en dernier. Les flèches ▲ ▼ d'un effet le déplacent.")
    t.resultat([5], "Le mot a maintenant de l'épaisseur")

    t.etape("La caméra qui avance")
    t.calque(CAMERA)
    t.animer("position_z", [(0, -2666.7), (9.9, -2350)], LIN,
             intro="−2666,7 est sa place de départ. En allant vers −2350, elle s'approche du mot.")

    t.etape("La lumière sur toute l'image", "Un <b>calque d'effets</b> agit sur tout ce qui est en dessous : pratique pour la touche finale.")
    t.calque(EFFETS)
    t.effet("rayons", {"centre_x": 32, "centre_y": -12, "longueur": 55, "intensite": 55, "seuil": 45, "couleur": (210, 235, 240)})
    t.effet("cinema", {"chaud": 10, "froid": 45, "contraste": 35, "force": 80})
    t.effet("vignette", {"force": 65})
    t.effet("bruit", {"force": 10})
    t.resultat([2, 5, 8])
    t.fini([1.5, 4, 6, 8.5])
    return t


def scene(m):
    t = Tuto(5, "Scène 3D avec un tableau", "Des phrases dans les étoiles, une année lumineuse, puis la caméra traverse une "
             "fenêtre et avance vers un tableau, avec un titre doré posé dans l'espace.", "15 secondes", "1 heure à 1 h 30",
             "Plus long : fais d'abord le n° 1 et le n° 4",
             ["placer des calques en profondeur", "faire voyager une caméra", "le flou de l'arrière-plan", "les particules"],
             [(m["tableau"].name, "le tableau du fond (« La Liberté guidant le peuple »)")])
    t.etape("Préparer la composition")
    t.composition("Scène 3D", 15)

    t.etape("Le ciel étoilé", "Des particules qui ne bougent presque pas : ce sont nos étoiles.")
    t.calque("", particules="particules_magie", montrer=True)
    t.regler_({"effet0/" + a: b for a, b in dict(debit=40, debut=-30, emetteur=3, largeur=110, hauteur=110, vitesse=4, gravite=0,
               turbulence=0, vie=60, var_vie=0, taille=3, var_taille=80, couleur=(255, 255, 255),
               couleur_milieu=(230, 235, 255), couleur_fin=(255, 255, 255), halo=60, halo_rayon=6).items()})
    t.animer("opacite", [(7.4, 100), (8.2, 0)], LIN)
    t.bords(fin=8.2)
    t.resultat([3])

    t.etape("Les trois phrases")
    t.dire("<b>Première phrase</b>, mot par mot :")
    t.calque("Texte", texte="nous allons recréer", police="Segoe UI Semibold", taille_texte=60, couleur=(255, 236, 200))
    t.bords(0.5, 2.3)
    t.animation_texte("Entrée", "Mot par mot", a=0.6)
    t.animer("opacite", [(2, 100), (2.2, 0)], LIN)
    t.dire("<b>Deuxième phrase</b>, bleue, qui sort du flou :")
    t.calque("Texte", texte="TOUTE CETTE SCÈNE EN 3D", police="Georgia", taille_texte=64, couleur=(200, 232, 255))
    t.bords(2.4, 4.3)
    t.animation_texte("Entrée", "Flou de cinéma", a=2.5)
    t.effet("lueur", {"couleur": (90, 170, 255), "rayon": 20, "force": 90})
    t.animer("opacite", [(4, 100), (4.2, 0)], LIN)
    t.dire("<b>Troisième phrase</b>, dont les lettres se resserrent :")
    t.calque("Texte", texte="À PARTIR DE ZÉRO", police="Segoe UI Semibold", taille_texte=60)
    t.bords(4.4, 6)
    t.animer("interlettre", [(4.4, 40), (5.9, 8)])
    t.animer("opacite", [(4.4, 0), (4.7, 100), (5.6, 100), (5.9, 0)])
    t.resultat([1.6, 3.6, 5.2])

    t.etape("L'année lumineuse")
    t.calque("Texte", texte="1830", police="Georgia", taille_texte=230, couleur=(235, 235, 240))
    t.bords(6, 8.2)
    t.animation_texte("Entrée", "Flou de cinéma", a=6.1)
    t.effet("lueur", {"couleur": (255, 255, 255), "rayon": 22, "force": 120})
    t.animer("echelle", [(6, (85, 85)), (8.1, (115, 115))], LIN)
    t.animer("opacite", [(7.8, 100), (8.1, 0)], LIN)
    t.resultat([7.4])

    t.etape("Le tableau, au fond de la scène", "La « Profondeur (Z) » place un calque dans l'espace : <b>plus le nombre est grand, plus "
            "il est loin</b> ; un nombre négatif est plus près de toi.")
    t.importer(m["tableau"], m["tableau"].name, "Image")
    t.regler(trois_d=True)
    t.regler(position=(960, 560), position_z=900, echelle=(300, 300))
    t.animer("opacite", [(8, 0), (8.8, 100)])
    t.effet("cinema", {"chaud": 50, "froid": 30, "contraste": 30, "force": 80})
    t.bords(debut=8)
    t.resultat([10])

    t.etape("La poussière dorée")
    t.calque("", particules="particules_neige")
    t.regler_({"effet0/" + a: b for a, b in dict(debit=30, vitesse=10, gravite=8, turbulence=50, taille=3, var_taille=70,
               couleur=(255, 230, 190), couleur_milieu=(255, 220, 170), couleur_fin=(255, 210, 160), opacite=50).items()})
    t.bords(debut=8)

    t.etape("Le titre doré, dans l'espace")
    t.calque("Texte", texte="PARIS", police="Georgia", taille_texte=150, couleur=(232, 186, 92), trois_d=True)
    t.regler(position=(1250, 330), position_z=300, rotation_y=-25)
    t.bords(debut=10.5)
    t.animation_texte("Entrée", "Fondu lettre par lettre", a=10.6)
    t.effet("biseau", {"taille": 5, "profondeur": 200})
    t.effet("ombre", {"opacite": 70, "distance": 10, "douceur": 14})
    t.resultat([12.5])

    t.etape("La fenêtre, tout devant", "Elle est faite de six planches : des rectangles bruns. On en fabrique une, puis on la "
            "copie cinq fois en changeant seulement sa taille et sa place.")
    t.calque("Forme", taille_forme=(2600, 260), couleur=(28, 20, 14), trois_d=True)
    t.regler(position=(960, -40), position_z=-900)
    t.effet("biseau", {"taille": 6, "profondeur": 120})
    t.effet("bruit_fractal", {"genre": 1, "taille": 30, "mode": 2, "opacite": 40})
    t.bords(debut=8)
    for nom, pos, taille in (("bas", (960, 1120), (2600, 260)), ("gauche", (-280, 540), (420, 1500)),
                             ("droite", (2200, 540), (420, 1500)), ("montant du milieu", (960, 540), (50, 1500)),
                             ("traverse du milieu", (960, 540), (2600, 50))):
        t.dupliquer(f"<b>Planche « {nom} »</b> :")
        t.regler(taille_forme=taille, position=pos)
    t.resultat([10], "La fenêtre est en place")

    t.etape("La caméra voyage", "Elle part derrière la fenêtre et avance vers le tableau.")
    t.calque(CAMERA)
    t.regler(profondeur_champ=True)
    t.regler(ouverture=18)
    t.astuce("« Profondeur de champ » rend flou ce qui n'est pas à la bonne distance, comme un vrai appareil photo. « Distance nette » est la distance qui reste nette.")
    t.animer("position", [(8, (760, 560)), (14.9, (1120, 520))])
    t.animer("position_z", [(8, -2700), (14.9, -700)])
    t.animer("mise_au_point", [(8, 1900), (14.9, 1500)])
    t.bords(debut=8)
    t.resultat([9, 11.5, 14])

    t.etape("La lumière finale")
    t.calque(EFFETS)
    t.effet("rayons", {"centre_x": 75, "centre_y": 10, "intensite": 45, "couleur": (255, 225, 170)})
    t.effet("vignette", {"force": 55})
    t.bords(debut=8)
    t.resultat([9, 12, 14.5])
    t.fini([1.6, 7.4, 10, 13.5])
    return t


def festival(m):
    t = Tuto(6, "Ouverture de film de festival", "Un logo s'allume dans le noir, puis tes vidéos s'enchaînent avec des éclairs "
             "blancs, des couleurs de cinéma, des titres et de la musique.", "16 secondes", "1 heure", "Moyen",
             ["monter des vidéos dans Motion", "les couleurs de cinéma", "les éclairs entre les plans", "la musique"],
             [(m["cote"].name, "le plan 1 et le plan 4"), (m["ville"].name, "le plan 2"), (m["bateau"].name, "le plan 3"),
              (m["logo"].name, "le logo du début (mets le tien)"), (m["musique"].name, "la musique")])
    t.etape("Préparer la composition")
    t.composition("Film de festival", 16)

    t.etape("La musique d'abord", "On la met en premier : elle donne le rythme.")
    t.importer(m["musique"], m["musique"].name, "Son")
    t.animer("volume", [(14.5, 0), (15.9, -60)], LIN, intro="Elle s'éteint doucement à la fin (−60 dB = silence) :")

    t.etape("Les quatre plans vidéo", "Chaque vidéo suit la même recette : l'importer, placer sa barre, couper son son, lui "
            "donner des couleurs de cinéma.")
    plans = [("Plan 1", m["cote"], 3.4, 6.4, 2, (60, 40, 40, 90)), ("Plan 2", m["ville"], 6.4, 9.2, 4, (20, 70, 45, 90)),
             ("Plan 3", m["bateau"], 9.2, 11.6, 3, (70, 25, 35, 90)), ("Plan 4", m["cote"], 11.6, None, 12, (55, 35, 30, 85))]
    for n, (nom, f, a, b, depuis, (chaud, froid, con, force)) in enumerate(plans):
        t.h(f"<h3>{nom} : de {str(a).replace('.', ',')} s à {str(b or 16).replace('.', ',')} s</h3>")
        t.importer(f, f.name, "Vidéo")
        t.regler(son=False)
        # les premières secondes de la vidéo sont sautées : on les coupe, puis on place la barre
        t.faire(f"Saute les {depuis} premières secondes de la vidéo : place la tête de lecture à {quand(depuis)}, puis tire le "
                "<b>bord gauche</b> de la barre jusqu'au trait.")
        t.c("temps", t=depuis)
        t.c("bord", calque=t.k, cote="debut", a=depuis)
        t.faire(f"Place la tête de lecture à {quand(a)}, puis tire la barre par son <b>milieu</b> pour qu'elle commence au trait.")
        t.c("temps", t=a)
        t.c("glisser_barre", calque=t.k, a=a)
        if b:
            t.bords(fin=b, image=n == 0)
        t.effet("cinema", {"chaud": chaud, "froid": froid, "contraste": con, "force": force})
        if n == 1:
            t.effet("teinte", {"couleur": (30, 200, 210), "force": 18})
        if n == 2:
            t.dire("Le bateau penche doucement. On agrandit un peu l'image pour ne pas voir ses coins :")
            t.regler(echelle=m["echelle_bateau"])
            t.animer("rotation", [(9.2, -2), (11.5, 2)], LIN)
        if n == 3:
            t.animer("opacite", [(15.2, 100), (15.9, 0)], LIN, intro="Et la fin s'éteint en fondu :")
        t.resultat([a + 1])

    t.etape("Le logo qui s'allume")
    t.calque("", particules="particules_magie")
    t.regler_({"effet0/" + a: b for a, b in dict(debit=70, largeur=30, couleur=(200, 230, 255), couleur_milieu=(90, 160, 255),
               couleur_fin=(60, 100, 255)).items()})
    t.bords(0.4, 3.6)
    t.importer(m["logo"], m["logo"].name, "Image")
    t.regler(position=(960, 520))
    t.animer("echelle", [(0.3, (20, 20)), (1.4, (62, 62)), (3.5, (72, 72))])
    t.animer("opacite", [(0.3, 0), (0.9, 100), (3.2, 100), (3.5, 0)])
    t.effet("lueur", {"couleur": (80, 150, 255), "rayon": 40, "force": 120})
    t.effet("rayons", {"longueur": 35, "intensite": 60, "seuil": 40, "couleur": (170, 200, 255)})
    t.bords(0.3, 3.6)
    t.resultat([0.8, 2])

    t.etape("Les titres")
    t.calque("Texte", texte="UN FILM PIXANE", police="Bahnschrift", gras=False, taille_texte=56)
    t.animer("interlettre", [(4, 12), (6.1, 26)], LIN, intro="Les lettres s'écartent lentement, très « cinéma » :")
    t.animer("opacite", [(4, 0), (4.6, 100), (5.8, 100), (6.1, 0)])
    t.bords(4, 6.2)
    t.calque("Texte", texte="À L'ANNÉE PROCHAINE", police="Bahnschrift", taille_texte=96)
    t.bords(debut=12.2)
    t.animer("interlettre", [(12.2, 40), (15.9, 8)])
    i = t.animation_texte("Entrée", "Flou de cinéma", a=12.3)
    t.effet("ombre", {"opacite": 60, "distance": 4, "douceur": 18})
    t.animer("opacite", [(15.2, 100), (15.9, 0)], LIN)
    t.resultat([5.2, 14.5])

    t.etape("Les éclairs blancs", "Un calque blanc qui s'allume une fraction de seconde à chaque changement de plan. En "
            "fusion « Addition », il ajoute de la lumière.")
    t.calque("Couleur unie", couleur=(255, 255, 255))
    t.regler(fusion="Addition")
    t.animer("opacite", [(3.2, 0), (3.4, 75), (3.8, 0), (6.3, 0), (6.4, 80), (6.7, 0), (9.1, 0), (9.2, 70), (9.5, 0), (11.5, 0),
                         (11.6, 70), (11.9, 0)], LIN)
    t.bords(debut=3.2)

    t.etape("L'image cinéma", "La touche finale, sur tous les plans à la fois :")
    t.calque(EFFETS)
    t.effet("vignette", {"force": 50})
    t.effet("bruit", {"force": 8})
    t.effet("aberration", {"force": 2})
    t.bords(debut=3.4)
    t.resultat([4.8, 7.5, 10, 14])
    t.fini([2, 5.2, 7.5, 14.3])
    return t


TOUS = [texte_flou, bouton, creatif, pierre, scene, festival]
