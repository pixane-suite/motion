"""Images du guide en ligne (wiki), faites par Pixane Motion lui-même, en français et en anglais.
Usage : python outils/images_guide.py <dossier des photos>   (vol.jpg et lac.jpg, photos CC0 : docs/images/guide/SOURCES.md)
Écrit docs/images/guide/<langue>/*.jpg ; les réglages d'essai (PIXANE_REGLAGES) sont effacés à la fin."""
import json
import os
import subprocess
import sys
import tempfile
import winreg
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

RACINE = Path(__file__).resolve().parent.parent
SORTIE = RACINE / "docs/images/guide"
EN = json.loads((RACINE / "ressources/langues/en.json").read_text(encoding="utf-8"))
EN = EN.get("textes", EN)
ANGLAIS = {"En vol": "Up in the air", "Au-dessus du lac": "Above the lake", "Photo": "Photo", "Titre": "Title", "Sous-titre": "Subtitle",
           "Soleil": "Sun", "Cercle": "Circle", "Fond": "Background", "Un matin en ballon": "A balloon morning", "Voyage": "Journey",
           "Avant": "Before", "Après": "After", "Caméra": "Camera", "Lac": "Lake", "BALLON": "BALLOON", "Sol": "Floor", "Étalonnage": "Colour grading"}
W, H = 1920, 1080


class Langue:
    def __init__(self, code):
        self.code = code

    def __call__(self, t):
        if self.code == "fr":
            return t
        if t in ANGLAIS:
            return ANGLAIS[t]
        return (EN.get(t) or EN[next(k for k in EN if k.replace("&", "") == t)]).replace("&", "")


def cles(*c):
    return {"valeur": c[0][1], "cles": [{"t": t, "v": v, "interp": "courbe", "entree": [0.3, 1], "sortie": [0.42, 0]} for t, v in c]}


def calque(i, nom, genre, position=(W / 2, H / 2), ancrage=(0, 0), echelle=100, opacite=100, rotation=0, duree=6, etiquette="#4a6cf0", **o):
    un = lambda v: v if isinstance(v, dict) else [v]                             # noqa: E731
    return {"id": f"c{i}", "nom": nom, "genre": genre, "debut": 0, "entree": 0, "sortie": duree, "etiquette": etiquette,
            "transformation": {"ancrage": list(ancrage), "position": position if isinstance(position, dict) else list(position),
                               "echelle": echelle if isinstance(echelle, dict) else [echelle, echelle], "opacite": un(opacite), "rotation": un(rotation)}, **o}


def photo(i, nom, fichier, echelle=100, **o):
    return calque(i, nom, "image", ancrage=(960, 640), fichier=str(fichier).replace("\\", "/"), largeur=1920, hauteur=1280, echelle=echelle, etiquette="#3ee0e8", **o)


def texte(i, contenu, taille, y=H / 2, couleur="#ffffff", police="Segoe UI Black", interlettre=0, nom=None, **o):
    return calque(i, nom or contenu, "texte", position=o.pop("position", (W / 2, y)), etiquette="#ffc94a",
                  texte={"texte": contenu, "police": police, "taille": [taille], "gras": False, "italique": False, "alignement": 1,
                         "interlettre": [interlettre], "couleur": couleur, "contour": False, "couleur_contour": "#ffffff", "epaisseur": [6]}, **o)


def effet(sorte, **p):
    return {"type": sorte, "actif": True, "params": {k: v if isinstance(v, (list, dict)) else [v] for k, v in p.items()}}


OMBRE = effet("ombre", opacite=55, distance=8, douceur=26)


def lettres(**o):
    return {"actif": True, "nom": "1", "unite": 0, "forme": 1, "ordre": 0, "graine": 1, "doux": True, "entier": False, "debut": cles((0.3, [0]), (2.2, [100])),
            "fin": [100], "decalage": [0], "position": [0, 90], "echelle": [40, 40], "rotation": [-25], "opacite": [0], "opacite_remplir": [100],
            "opacite_contour": [100], "flou": [14], "couleur": [255, 255, 255], "force_couleur": [0], "graisse": [0], **o}


def comp(nom, calques, duree=6):
    return {"format": 1, "logiciel": "Pixane Motion", "active": "comp1", "medias": [],
            "compositions": [{"id": "comp1", "nom": nom, "largeur": W, "hauteur": H, "ips": 30, "duree": duree, "fond": "#0a0d16", "calques": calques}]}


def projets(L, P):
    vol, lac = P / "vol.jpg", P / "lac.jpg"
    bouge = cles((0, [104, 104]), (6, [118, 118]))
    titre = lambda **o: texte(2, L("En vol").upper(), 230, 330, effets=[OMBRE], nom=L("Titre"), **o)       # noqa: E731
    soleil = calque(4, L("Cercle"), "forme", position=(W / 2, 350), etiquette="#a78bfa",
                    forme={"genre": "ellipse", "taille": [620, 620], "remplir": False, "couleur": "#ffffff", "contour": True, "couleur_contour": "#ffc94a",
                           "epaisseur": [10], "debut_trace": [0], "fin_trace": cles((0.2, [0]), (2.4, [100]))})
    sous = texte(3, L("Un matin en ballon"), 64, 520, police="Segoe UI Semibold", nom=L("Sous-titre"), opacite=cles((2, [0]), (2.8, [100])), effets=[OMBRE],
                 )
    affiche = [titre(animations_texte=[lettres()]), sous, soleil, photo(1, L("Photo"), vol, bouge)]
    un = {"voyage": comp(L("Voyage"), affiche)}
    effets = {"aquarelle": [effet("aquarelle")], "crayon": [effet("crayon")], "bande_dessinee": [effet("bande_dessinee")],
              "cathodique": [effet("cathodique", lignes=60, taille=8)], "mosaique": [effet("mosaique", taille=48)], "hologramme": [effet("hologramme")]}
    for n, l in effets.items():
        un["effet_" + n] = comp("e", [photo(1, "p", vol, effets=l)])
    un["avant"] = comp("e", [photo(1, "p", lac)])
    un["apres"] = comp("e", [photo(1, "p", lac, effets=[effet("temperature", temperature=45), effet("cinema", chaud=100, froid=90, contraste=55), effet("vignette", force=80)])])
    un["couleurs"] = comp(L("Au-dessus du lac"), [photo(1, L("Lac"), lac, effets=[effet("temperature", temperature=45), effet("cinema", chaud=100, froid=90, contraste=55), effet("vignette", force=80)])])
    un["neige"] = comp("e", [photo(1, "p", lac, effets=[effet("temperature", temperature=-45)])])
    un["cache"] = comp("e", [texte(2, L("BALLON"), 470 if L.code == "fr" else 380, 540, visible=False), photo(1, "p", vol, cache="alpha")])
    trois = {"actif": True, "position_z": [0], "rotation_x": [0], "rotation_y": [0]}
    lum = {"recoit_lumiere": True, "projette_ombres": True, "recoit_ombres": True, "brillance": [60]}
    un["trois_d"] = comp("e", [
        calque(9, L("Caméra"), "camera", position=(960, 540), **{"3d": {"actif": True, "position_z": [-2100], "rotation_x": [0], "rotation_y": [0], "zoom": [1700],
               "profondeur_champ": False, "mise_au_point": [2100], "ouverture": [0]}}),
        texte(5, L("En vol").upper(), 260 if L.code == "fr" else 165, position=(960, 850), couleur="#ffc94a", materiau=lum, relief={"profondeur": [90]}, **{"3d": {**trois, "position_z": [-420], "rotation_y": [-14]}}),
        photo(1, "p1", vol, 48, materiau=lum, **{"3d": {**trois, "rotation_y": [32]}}) | {},
        photo(2, "p2", lac, 48, materiau=lum, **{"3d": {**trois, "rotation_y": [-32]}}),
        calque(7, L("Fond"), "couleur", ancrage=(960, 540), couleur="#101626", largeur=W, hauteur=H, effets=[effet("degrade", couleur1=[62, 72, 128], couleur2=[8, 10, 22], genre=1, echelle=130, opacite=100)])])
    un["trois_d"]["compositions"][0]["calques"][2]["transformation"]["position"] = [440, 460]
    un["trois_d"]["compositions"][0]["calques"][3]["transformation"]["position"] = [1480, 460]
    return un


def nettoyer(cle):
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, cle, 0, winreg.KEY_ALL_ACCESS) as k:
            while True:
                try:
                    nettoyer(cle + "\\" + winreg.EnumKey(k, 0))
                except OSError:
                    break
        winreg.DeleteKey(winreg.HKEY_CURRENT_USER, cle)
    except FileNotFoundError:
        pass


def jouer(tmp, langue, nom, projet, cmd):
    """Un Pixane Motion par projet, avec ses réglages à lui."""
    ident = f"Images-guide-{langue}-{nom}"
    cle = rf"Software\Pixane\{ident}"
    nettoyer(cle)
    for g, n, v in (("", "langue", langue), ("affichage", "theme", "sombre")):
        with winreg.CreateKey(winreg.HKEY_CURRENT_USER, cle + ("\\" + g if g else "")) as k:
            winreg.SetValueEx(k, n, 0, winreg.REG_SZ, v)
    d = tmp / langue
    d.mkdir(exist_ok=True)
    (d / f"{nom}.pixmot").write_text(json.dumps(projet, ensure_ascii=False), encoding="utf-8")
    (d / f"{nom}.json").write_text(json.dumps(cmd, ensure_ascii=False), encoding="utf-8")
    env = dict(os.environ, PIXANE_REGLAGES=ident, PIXANE_TUTO=str(d / f"{nom}.json"), PIXANE_TUTO_SORTIE=str(d), QT_SCALE_FACTOR="1.25", PIXANE_ECHELLE="100")
    try:
        r = subprocess.run([str(RACINE / "build/Pixane Motion.exe"), str(d / f"{nom}.pixmot")], env=env, cwd=RACINE / "build", capture_output=True,
                           encoding="utf-8", errors="replace", timeout=100, creationflags=subprocess.BELOW_NORMAL_PRIORITY_CLASS)
        faute = r.returncode or "ECHEC" in r.stdout
        dit = (r.stdout + r.stderr).strip()[-500:]
    except subprocess.TimeoutExpired:
        faute, dit = True, "trop long"
    finally:
        nettoyer(cle)
    return f"{langue} {nom} : {'FAUTE ' + dit if faute else 'ok'}"


def bande(images, noms, colonnes, sortie, largeur=1500):
    """Plusieurs résultats côte à côte, avec leur nom."""
    l = (largeur - 12 * (colonnes - 1)) // colonnes
    h = l * 9 // 16
    lignes = -(-len(images) // colonnes)
    o = Image.new("RGB", (largeur, lignes * (h + 44) - 4), "#14161c")
    d = ImageDraw.Draw(o)
    police = ImageFont.truetype("segoeui.ttf", 24)
    for i, (f, n) in enumerate(zip(images, noms)):
        x, y = i % colonnes * (l + 12), i // colonnes * (h + 44)
        o.paste(Image.open(f).convert("RGB").resize((l, h), Image.LANCZOS), (x, y))
        d.text((x + l / 2, y + h + 18), n, fill="#d8dbe6", font=police, anchor="mm")
    o.save(sortie, quality=88)


def main():
    photos = Path(sys.argv[1])
    with tempfile.TemporaryDirectory(prefix="t", dir=photos) as t:
        tmp = Path(t) / "Exemples"                                # nom visible dans la fenêtre Exporter
        tmp.mkdir()
        travaux = []
        for code in ("fr", "en"):
            L = Langue(code)
            pr = projets(L, photos)
            taille = [{"faire": "taille", "l": 1400, "h": 860, "proprietes": 420}, {"faire": "tout_voir"}]
            fen = lambda nom, **o: [{"faire": "pause", "ms": 1500}, {"faire": "capture", "nom": nom, **o}]       # noqa: E731
            img = lambda nom, s=1: {"faire": "image", "nom": nom, "t": s, "echelle": 0.5}                       # noqa: E731
            travaux += [
                (code, "voyage", pr["voyage"], taille + [{"faire": "choisir", "calque": L("Titre")}, {"faire": "temps", "t": 3}] + fen(
                    "fenetre", marques=[{"quoi": "dock", "nom": "projet", "n": "1"}, {"quoi": "vue", "n": "2"}, {"quoi": "dock", "nom": "proprietes", "n": "3"},
                                        {"quoi": "dock", "nom": "ligne_temps", "n": "4"}])
                 + [{"faire": "taille", "l": 1400, "h": 860, "ligne": 430}, {"faire": "animees"}, {"faire": "ouvrir", "calque": L("Titre")}, {"faire": "ouvrir", "calque": L("Photo")}] + fen("cles", sujet="ligne")
                 + [{"faire": "animees", "oui": False}]
                 + [img("t1", 0.9), img("t2", 1.6), img("t3", 3)]),
                (code, "galerie", pr["voyage"], taille + [{"faire": "choisir", "calque": L("Photo")}, {"faire": "menu", "chemin": [L("Animation"), L("Effets et préréglages (galerie)…")]},
                                                          {"faire": "pause", "ms": 9000}, {"faire": "capture", "nom": "galerie", "sujet": "dialogue"}]),
                (code, "exporter", pr["voyage"], taille + [{"faire": "menu", "chemin": [L("Fichier"), L("Exporter…")]},
                                                           {"faire": "pause", "ms": 2000}, {"faire": "capture", "nom": "exporter", "sujet": "dialogue"}]),
                (code, "couleurs", pr["couleurs"], taille + [{"faire": "choisir", "calque": L("Lac")}, {"faire": "temps", "t": 1}, {"faire": "voir", "groupe": L("Étalonnage cinéma (chaud)"), "champ": L("Contraste (courbe en S)")}] + fen("couleurs"))]
            travaux += [(code, n, p, ([{"faire": "menu", "chemin": [L("Calque"), L("Nouveau"), L("Particules"), L("Neige")]}, {"faire": "pause", "ms": 500}] if n == "neige" else [])
                         + [img("r_" + n, 3)]) for n, p in pr.items() if n not in ("voyage", "couleurs")]
        seuls = sys.argv[2:]
        travaux = [x for x in travaux if not seuls or x[1] in seuls]
        with ThreadPoolExecutor(5) as ex:
            print("\n".join(ex.map(lambda x: jouer(tmp, *x), travaux)))
        for code in ("fr", "en"):
            L, d, s = Langue(code), tmp / code, SORTIE / code
            s.mkdir(parents=True, exist_ok=True)
            for n in ("fenetre", "cles", "galerie", "exporter", "couleurs"):
                if (d / f"{n}.png").exists():
                    Image.open(d / f"{n}.png").convert("RGB").save(s / f"{n}.jpg", quality=88)
            sec = lambda x: f"{x:g} s".replace(".", "," if code == "fr" else ".")                                 # noqa: E731
            for nom, l, noms, col in (
                    ("texte", ["t1", "t2", "t3"], [sec(0.9), sec(1.6), sec(3)], 3),
                    ("effets", ["r_effet_" + x for x in ("aquarelle", "crayon", "bande_dessinee", "cathodique", "mosaique", "hologramme")],
                     [L(x) for x in ("Aquarelle", "Dessin au crayon", "Bande dessinée", "Écran cathodique", "Mosaïque", "Hologramme")], 3),
                    ("avant_apres", ["r_avant", "r_apres"], [L("Avant"), L("Après")], 2)):
                if all((d / f"{x}.jpg").exists() for x in l):
                    bande([d / f"{x}.jpg" for x in l], noms, col, s / f"{nom}.jpg")
            for n in ("neige", "cache", "trois_d"):
                if (d / f"r_{n}.jpg").exists():
                    Image.open(d / f"r_{n}.jpg").save(s / f"{n}.jpg", quality=88)


if __name__ == "__main__":
    main()
