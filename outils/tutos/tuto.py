"""Écrit un tutoriel et son scénario en même temps : chaque consigne du texte est aussi jouée dans le logiciel, donc les
valeurs écrites sont exactement celles qui ont servi à faire les captures."""
import html
import json
from pathlib import Path

CATALOGUE = {}

# réglage -> (cadre du panneau PROPRIÉTÉS, nom affiché, unité) ; cadre « * » : celui du contenu (Texte, Forme, Couleur)
REGLAGES = {
    "parent": ("@", "Parent", ""), "fusion": ("@", "Fusion", ""), "flou_mouvement": ("@", "Flou de mouvement", ""),
    "texte": ("Texte", "(texte)", ""), "police": ("Texte", "Police", ""), "gras": ("Texte", "Gras", ""),
    "taille_texte": ("Texte", "Taille du texte", "px"), "interlettre": ("Texte", "Espace entre les lettres", "px"),
    "couleur": ("*", "Couleur", ""), "contourner": ("*", "Contour", ""), "epaisseur": ("*", "Épaisseur du contour", "px"),
    "forme": ("Forme", "Genre", ""), "taille_forme": ("Forme", "Taille", "px"), "arrondi": ("Forme", "Coins arrondis", "px"),
    "couleur_contour": ("*", "Contour", ""),
    "remplir": ("Forme", "Remplir", ""), "degrade_remplir": ("Forme", "Dégradé du remplissage", ""), "debut_trace": ("Forme", "Début du tracé", "%"),
    "fin_trace": ("Forme", "Fin du tracé", "%"), "degrade_contour": ("Forme", "Dégradé du contour", ""),
    "angle_degrade": ("Forme", "Angle du dégradé", "°"),
    "position": ("Transformation", "Position", ""), "position_z": ("Transformation", "Profondeur (Z)", ""),
    "echelle": ("Transformation", "Échelle", "%"), "rotation": ("Transformation", "Rotation", "°"),
    "rotation_y": ("Transformation", "Rotation Y", "°"), "trois_d": ("Transformation", "Calque 3D", ""),
    "opacite": ("?", "Opacité", "%"), "zoom": ("Caméra", "Zoom de la caméra", "px"),
    "profondeur_champ": ("Caméra", "Profondeur de champ", ""), "mise_au_point": ("Caméra", "Distance nette", "px"),
    "ouverture": ("Caméra", "Flou hors de la distance nette", "px"),
    "son": ("Son", "Son actif", ""), "volume": ("Son", "Volume", "dB"),
}
ANIM = {"debut": ("Début de la sélection", "%"), "fin": ("Fin de la sélection", "%"), "decalage": ("Décalage", "%"),
        "position": ("Position", ""), "echelle": ("Échelle", "%"), "rotation": ("Rotation", "°"), "opacite": ("Opacité", "%"),
        "opacite_remplir": ("Opacité du remplissage", "%"), "flou": ("Flou", "px"), "couleur": ("Couleur", ""),
        "force_couleur": ("Force de la couleur", "%"), "unite": ("Par", ""), "forme": ("Forme", ""), "ordre": ("Ordre", ""),
        "doux": ("Mouvement doux", ""), "entier": ("Unités entières", "")}
VITESSES = {"Linéaire", "Douce (entrée et sortie)", "Démarrage doux", "Arrivée douce", "Rebond"}


def e(t):
    return html.escape(str(t), quote=False)


def nb(x):
    return f"{x:g}".replace(".", ",").replace("-", "−")


def duree(t):
    return f"{nb(round(t, 2))} s"


def code(t, ips=30):
    n = round(t * ips)
    return f"{n // ips // 3600}:{n // ips // 60 % 60:02d}:{n // ips % 60:02d}.{n % ips:02d}"


def quand(t):
    """« 2,4 s » et ce que montre le compteur du logiciel."""
    return f"<b>{duree(t)}</b> <span class=code>{code(t)}</span>"


def hexa(c):
    return c if isinstance(c, str) else "#%02X%02X%02X" % tuple(c)


class Tuto:
    def __init__(self, numero, titre, accroche, duree_video, temps, niveau, notions, fichiers=()):
        self.numero, self.titre, self.accroche = numero, titre, accroche
        self.duree_video, self.temps, self.niveau, self.notions = duree_video, temps, niveau, notions
        self.fichiers = list(fichiers)
        self.cmd = [{"faire": "taille", "l": 1400, "h": 860}]
        self.etapes = []
        self.calques = {}
        self.k = None
        self.n = 0
        self.menus_vus = set()
        self.final = []

    # ------------------------------------------------------------------ texte
    def etape(self, titre, intro=""):
        self.etapes.append({"titre": titre, "html": [f"<p>{intro}</p>"] if intro else []})

    def h(self, x):
        self.etapes[-1]["html"].append(x)

    def dire(self, t):
        self.h(f"<p>{t}</p>")

    def faire(self, t):
        self.h(f'<p class=action>{t}</p>')

    def astuce(self, t):
        self.h(f'<div class=astuce><b>Bon à savoir.</b> {t}</div>')

    def nom_image(self):
        self.n += 1
        return f"{self.numero}-{self.n:02d}"

    def c(self, faire, **o):
        self.cmd.append({"faire": faire, **o})

    def figure(self, nom, legende="", classe="", ext="png"):
        self.h(f'<figure class="{classe}"><img src="images/{nom}.{ext}">' + (f"<figcaption>{legende}</figcaption>" if legende else "") + "</figure>")

    # ------------------------------------------------------------------ captures
    def fenetre(self, legende, marques=(), pause=1200, **o):
        nom = self.nom_image()
        self.c("pause", ms=pause)
        self.c("capture", nom=nom, sujet="fenetre", marques=list(marques), **o)
        self.figure(nom, legende, "large")

    def ligne(self, legende, marques=(), **o):
        nom = self.nom_image()
        self.c("pause", ms=300)
        self.c("capture", nom=nom, sujet="ligne", marques=list(marques), **o)
        self.figure(nom, legende, "large")

    def resultat(self, instants, legende="Tu dois voir ça"):
        noms = []
        for t in instants:
            nom = self.nom_image()
            self.c("image", nom=nom, t=t, echelle=0.4)
            noms.append((nom, t))
        self.c("pause", ms=20)
        cases = "".join(f'<div><img src="images/{n}.jpg"><span>à {duree(t)}</span></div>' for n, t in noms)
        self.h(f'<figure class=resultat><figcaption>{legende}</figcaption><div class="bande n{len(noms)}">{cases}</div></figure>')

    # ------------------------------------------------------------------ actions
    def menu(self, *chemin, raccourci="", montrer=False, avant="", apres=""):
        nom = "Ajouter un effet" if chemin[0].startswith("[") else chemin[0]
        chemin_txt = " › ".join(e(x.strip("[]")) for x in chemin)
        debut = "Dans PROPRIÉTÉS, tout en bas : bouton" if chemin[0].startswith("[") else "Menu"
        self.faire(f"{avant}{debut} <b>{chemin_txt}</b>{f' (<kbd>{raccourci}</kbd>)' if raccourci else ''}.{apres}")
        cle = chemin[:2]
        if montrer or cle not in self.menus_vus and len(chemin) > 1 and chemin[0] != "Animation":
            self.menus_vus.add(cle)
            img = self.nom_image()
            self.c("capture", nom=img, sujet="fenetre", menu=list(chemin), zone_menu=True, marge=14)
            self.figure(img, "", "menu")
        self.c("menu", chemin=list(chemin))
        return nom

    def composition(self, nom, longueur):
        self.faire("Menu <b>Composition › Réglages de la composition…</b> (<kbd>Ctrl</kbd>+<kbd>K</kbd>), puis remplis la fenêtre comme ici et clique sur <b>OK</b> :")
        self.c("menu", chemin=["Composition", "Réglages de la composition…"])
        lignes = [("Nom", nom, nom), ("Format", "HD 1080p (1920 × 1080)", "HD 1080p (1920 × 1080)"),
                  ("Images par seconde", "30", "30"), ("Durée", longueur, duree(longueur))]
        for champ, v, _ in lignes:
            self.c("poser", groupe="", champ=champ, valeurs=[v])
        img = self.nom_image()
        self.c("capture", nom=img, sujet="dialogue",
               marques=[{"groupe": "", "champ": c, "n": str(i + 1)} for i, (c, _, _) in enumerate(lignes)])
        self.cadre_et_table(img, [(c, e(v)) for c, _, v in lignes])
        self.c("valider")
        self.c("tout_voir")

    def cadre_et_table(self, img, lignes, titre=""):
        t = "".join(f'<tr><td class=num><i>{i + 1}</i></td><td>{e(a)}</td><td class=val>{b}</td></tr>' for i, (a, b) in enumerate(lignes))
        self.h(f'<div class=duo><figure><img src="images/{img}.png"></figure><div>'
               + (f"<div class=cadre>Cadre « {e(titre)} »</div>" if titre else "") + f"<table>{t}</table></div></div>")

    GENRES = {"Texte": ("Texte", "Ctrl+T"), "Forme": ("Forme", "Ctrl+Shift+F"), "Couleur unie": ("Couleur unie", ""),
              "Objet nul (pour guider d'autres calques)": ("Objet nul", ""),
              "Calque d'effets (agit sur tout ce qui est dessous)": ("Calque d'effets", ""),
              "Caméra (pour les calques 3D)": ("Caméra", "")}

    def calque(self, genre, particules=False, montrer=False, quand_=0, **r):
        """Nouveau calque, choisi ; « texte » : contenu d'un calque de texte (son nom le suit)."""
        if quand_ is not None:
            self.c("temps", t=quand_)
        if particules:
            p = CATALOGUE[particules]
            self.menu("Calque", "Nouveau", "Particules", p["nom"], montrer=montrer)
            g, base = "Couleur unie", p["nom"]
        else:
            g, rac = self.GENRES[genre]
            self.menu("Calque", "Nouveau", genre, raccourci=rac, montrer=montrer)
            base = {"Texte": "Votre texte"}.get(g, g)
        noms, n, nom = set(self.calques), 1, base
        while nom in noms:
            n += 1
            nom = f"{base} {n}"
        self.k = nom
        self.calques[nom] = {"genre": g, "effets": [particules] if particules else [], "anims": []}
        if r:
            self.regler_(r)
        return self.k

    def declarer(self, nom, genre):
        """Calque créé par une commande (précomposition, copie) : choisi."""
        self.k = nom
        self.calques[nom] = {"genre": genre, "effets": [], "anims": []}

    def dupliquer(self, dire=""):
        k = self.calques[self.k]
        self.faire(f"{dire} menu <b>Édition › Dupliquer</b> (<kbd>Ctrl</kbd>+<kbd>D</kbd>), puis change la copie :")
        self.c("menu", chemin=["Édition", "Dupliquer"])
        self.k += " (copie)"
        self.calques[self.k] = {"genre": k["genre"], "effets": list(k["effets"]), "anims": list(k["anims"])}

    def ouvrir(self, oui=True):
        self.c("ouvrir", calque=self.k, oui=oui)

    def importer(self, fichier, affiche, genre):
        self.c("temps", t=0)
        self.c("importer", fichier=str(fichier).replace("\\", "/"))
        self.faire(f"Menu <b>Fichier › Importer…</b> (<kbd>Ctrl</kbd>+<kbd>I</kbd>), puis choisis <b>{e(affiche)}</b>. Il arrive tout en haut de la ligne de temps, déjà choisi.")
        self.k = Path(str(fichier)).name
        self.calques[self.k] = {"genre": genre, "effets": [], "anims": []}

    def choisir(self, nom, dire=True):
        if dire:
            self.faire(f"Dans la ligne de temps, clique sur le calque <b>{e(nom)}</b>.")
        self.c("choisir", calque=nom)
        self.k = nom

    def cible(self, cle):
        """(cadre, rang, nom du réglage, unité, description) d'un réglage du calque choisi."""
        k = self.calques[self.k]
        if "/" in cle:
            tete, p = cle.split("/")
            if tete.startswith("anim"):
                i = int(tete[4:])
                nom, unite = ANIM[p]
                g = k["anims"][i]
                return g, k["anims"][:i].count(g), nom, unite, {"couleur": p == "couleur"}
            i = int(tete[5:])
            t = k["effets"][i]
            d = next((x for x in CATALOGUE[t]["params"] if x["id"] == p), None)
            assert d, (t, p)
            noms = [CATALOGUE[x]["nom"] for x in k["effets"]]
            return noms[i], noms[:i].count(noms[i]), d["nom"], "", d
        g, nom, unite = REGLAGES[cle]
        contenu = {"Texte": "Texte", "Forme": "Forme", "Couleur unie": "Couleur"}.get(k["genre"], k["genre"])
        if g == "*":
            g = contenu
        elif g == "@":
            g = k["genre"]
        elif g == "?":
            g = "Calque" if k["genre"] == "Calque d'effets" else "Transformation"
        return g, 0, nom, unite, {"couleur": cle in ("couleur", "couleur_contour")}

    @staticmethod
    def ecrit(v, unite, d):
        if isinstance(v, bool):
            return "☑ coché" if v else "☐ décoché"
        if d.get("couleur"):
            return f'<span class=puce style="background:{hexa(v)}"></span><code>{hexa(v)}</code>'
        if isinstance(v, str):
            return e(v)
        u = f" {unite}" if unite else ""
        if isinstance(v, (list, tuple)):
            return " <small>et</small> ".join(f"{nb(x)}{u}" for x in v)
        return nb(v) + u

    def poser(self, cle, v):
        g, rang, nom, unite, d = self.cible(cle)
        if d.get("choix") and not isinstance(v, str):
            v = d["choix"][int(v)]
        o = {"groupe": g, "champ": nom, "rang": rang}
        if d.get("couleur"):
            self.c("couleur", valeur=hexa(v), voisin=cle == "couleur_contour", **o)
        else:
            self.c("poser", valeurs=list(v) if isinstance(v, (list, tuple)) else [v], **o)
        return o, nom, self.ecrit(v, unite, d)

    def regler(self, image=True, **r):
        """Réglages du calque choisi : texte=…, taille_texte=…, « effet0/rayon » par regler_(dict)."""
        self.regler_({a: b for a, b in r.items() if b is not None}, image)

    def regler_(self, r, image=True):
        groupes = {}

        def rang(cle):             # dans l'ordre de l'écran, de haut en bas
            if cle.startswith("effet"):
                i, p = cle[5:].split("/")
                return [x["id"] for x in CATALOGUE[self.calques[self.k]["effets"][int(i)]]["params"]].index(p)
            return list(ANIM).index(cle.split("/")[1]) if "/" in cle else 0
        for cle, v in sorted(r.items(), key=lambda x: rang(x[0])):
            if v is None:
                continue
            o, nom, ecrit = self.poser(cle, v)
            if cle == "texte":
                k = self.calques.pop(self.k)
                ancien, self.k = self.k, v.split("\n")[0][:40]
                self.calques[self.k] = k
                del ancien
            groupes.setdefault((o["groupe"], o["rang"]), []).append((o, {"texte": "Texte à écrire", "couleur_contour": "Couleur du contour (à côté)"}.get(cle, nom), ecrit))
        for (g, _), l in groupes.items():
            img = self.nom_image()
            o0 = l[0][0]
            self.c("pause", ms=150)
            self.c("capture", nom=img, sujet="groupe", groupe=g, champ=o0["champ"], rang=o0["rang"],
                   marques=[{**o, "n": str(i + 1)} for i, (o, _, _) in enumerate(l)])
            self.cadre_et_table(img, [(a, b) for _, a, b in l], g)

    def animer(self, cle, cles, vitesse="Douce (entrée et sortie)", image=True, intro=""):
        """Images clés [(temps, valeur), …] : chronomètre à la première, puis une valeur par instant."""
        g, rang, nom, unite, d = self.cible(cle)
        o = {"groupe": g, "champ": nom, "rang": rang}
        lignes = []
        for i, (t, v) in enumerate(cles):
            self.c("temps", t=t)
            if i == 0:
                self.poser(cle, v)
                self.c("chrono", **o)
            else:
                avant = cles[i - 1][1]
                if avant == v:          # même valeur : le losange, sinon rien ne change et aucune clé n'est posée
                    self.c("losange", **o)
                else:
                    self.poser(cle, v)
            fait = ("écris la valeur, puis clique sur le <b>chronomètre</b>" if i == 0 else
                    "clique sur le <b>losange</b> ◆ (même valeur)" if cles[i - 1][1] == v else "écris la nouvelle valeur")
            lignes.append(f"<tr><td class=num><i>{i + 1}</i></td><td>{quand(t)}</td><td class=val>{self.ecrit(v, unite, d)}</td><td>{fait}</td></tr>")
        img = self.nom_image()
        self.c("pause", ms=150)
        self.c("capture", nom=img, sujet="groupe", **o, marques=[{**o}, {**o, "chrono": True}], zone=[o], marge=26)
        self.h((f"<p>{intro}</p>" if intro else "")
               + f'<div class=anim><div class=cadre>Animer « {e(nom)} » <small>(cadre « {e(g)} »)</small></div>'
               f'<figure><img src="images/{img}.png"></figure>'
               f"<table><tr><th></th><th>Tête de lecture à</th><th>Valeur</th><th>Ce que tu fais</th></tr>{''.join(lignes)}</table></div>")
        if vitesse != "Linéaire":
            self.vitesse(cle, vitesse)

    def vitesse(self, cle, nom, indices=None, dire=True):
        self.c("vitesse", calque=self.k, prop=cle, nom=nom, indices=indices or [])
        if dire:
            p = self.cible(cle)[2]
            self.faire(f"Dans la ligne de temps, encadre à la souris les losanges de <b>{e(p)}</b>, puis menu <b>Animation › Vitesse des images clés choisies › {e(nom)}</b>.")

    def effet(self, type_, reglages=None, montrer=None):
        d = CATALOGUE[type_]
        self.menu("[Ajouter un effet]", d["famille"], d["nom"], montrer=bool(montrer))
        k = self.calques[self.k]
        k["effets"].append(type_)
        i = len(k["effets"]) - 1
        defaut = {p["id"]: p["defaut"] for p in d["params"]}
        r = {}
        for a, v in (reglages or {}).items():
            vals = list(v) if isinstance(v, (list, tuple)) else [v]
            assert a in defaut, (type_, a, list(defaut))
            if defaut[a] != [float(x) for x in vals]:
                r[f"effet{i}/{a}"] = v
        if r:
            self.regler_(r)
        else:
            self.dire("Ses réglages de départ conviennent : rien à changer.")
        return i

    def animation_texte(self, *chemin, a):
        self.c("temps", t=a)
        self.faire(f"Place la tête de lecture à {quand(a)} : l'animation commencera là.")
        self.menu("[Animer le texte]", *chemin)
        nom = f"{chemin[0]} : {chemin[1]}" if len(chemin) > 1 else chemin[0]
        self.calques[self.k]["anims"].append(nom)
        return len(self.calques[self.k]["anims"]) - 1

    def bords(self, debut=None, fin=None, image=False):
        for cote, a in (("debut", debut), ("fin", fin)):
            if a is None:
                continue
            self.c("temps", t=a)
            self.c("bord", calque=self.k, cote=cote, a=a)
            self.faire(f"Place la tête de lecture à {quand(a)}, puis tire le <b>bord {'gauche' if cote == 'debut' else 'droit'}</b> de la barre du calque jusqu'au trait de la tête de lecture.")
        if image:
            self.ligne("", [{"quoi": "barre", "nom": self.k}, {"quoi": "tete"}])

    def fini(self, instants):
        self.final = instants
        self.projet = f"{self.numero} {self.titre}.pixmot"
