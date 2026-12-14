"""Fabrique les tutoriels PDF « refaire une animation » : joue chaque tutoriel dans Pixane Motion (fenêtre hors de l'écran,
réglages à part, effacés à la fin), prend les captures, puis écrit le PDF avec un navigateur (Brave, Chrome ou Edge).
Usage : python outils/tutos/fabriquer.py <dossier de sortie> [1 2 …] [--texte]     (--texte : garder les captures)"""
import json
import os
import re
import shutil
import subprocess
import sys
import winreg
from pathlib import Path

ICI = Path(__file__).resolve().parent
RACINE = ICI.parents[1]
sys.path.insert(0, str(ICI))
import contenu  # noqa: E402
import tuto  # noqa: E402

TRAVAIL = Path(os.environ.get("PIXANE_TUTO_TRAVAIL", r"D:\dev-pixane\essais\tutos-motion"))
VIDEOS = Path(os.environ.get("PIXANE_TUTO_SOURCES", r"D:\clone adobe premier\video test\video pour tuto"))
IMAGES = {"tableau": Path(r"D:\retouche-ia\image de test\liberte-1024x909.png"), "logo": Path(r"D:\retouche-ia\logo\suite-pixane-500.png")}
REGLAGES = "Motion-tutos"
CLE = rf"Software\Pixane\{REGLAGES}"
NAVIGATEURS = [r"C:\Program Files\BraveSoftware\Brave-Browser\Application\brave.exe",
               r"C:\Program Files\Google\Chrome\Application\chrome.exe",
               r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe"]


def effacer_reglages():
    def vider(cle):
        try:
            with winreg.OpenKey(winreg.HKEY_CURRENT_USER, cle, 0, winreg.KEY_ALL_ACCESS) as k:
                while True:
                    try:
                        vider(cle + "\\" + winreg.EnumKey(k, 0))
                    except OSError:
                        break
            winreg.DeleteKey(winreg.HKEY_CURRENT_USER, cle)
        except FileNotFoundError:
            pass
    vider(CLE)


def jouer(cmd, sortie, nom, catalogue=None, delai=2400):
    effacer_reglages()
    for groupe, n, v in (("", "langue", "fr"), ("affichage", "theme", "sombre")):
        with winreg.CreateKey(winreg.HKEY_CURRENT_USER, CLE + ("\\" + groupe if groupe else "")) as k:
            winreg.SetValueEx(k, n, 0, winreg.REG_SZ, v)
    f = TRAVAIL / f"{nom}.json"
    f.write_text(json.dumps(cmd, ensure_ascii=False, indent=0), encoding="utf-8")
    env = dict(os.environ, PIXANE_REGLAGES=REGLAGES, PIXANE_TUTO=str(f), PIXANE_TUTO_SORTIE=str(sortie), QT_SCALE_FACTOR="1.5",
               PIXANE_ECHELLE="100")
    if catalogue:
        env["PIXANE_TUTO_CATALOGUE"] = str(catalogue)
    try:
        r = subprocess.run([str(RACINE / "build" / "Pixane Motion.exe")], env=env, cwd=RACINE / "build", capture_output=True,
                           encoding="utf-8", errors="replace", timeout=delai, creationflags=subprocess.BELOW_NORMAL_PRIORITY_CLASS)
    finally:
        effacer_reglages()
    print(f"{nom} : code {r.returncode} {r.stdout.strip()[-200:]}\n{r.stderr.strip()[-1500:]}")
    mauvais = r.returncode or "ECHEC" in r.stdout
    if mauvais:
        print("   étape :", "; ".join(json.dumps(c, ensure_ascii=False)[:230] for c in cmd[max(0, int(r.stderr.split('etape ')[1].split(' ')[0]) - 3):int(r.stderr.split('etape ')[1].split(' ')[0])]) if "etape " in r.stderr else "?")
    return not mauvais


STYLE = """
@page{size:A4;margin:13mm 14mm 14mm}
*{box-sizing:border-box} body{font:10.6pt/1.45 'Segoe UI',sans-serif;color:#1d2230;margin:0}
h1{font-size:27pt;line-height:1.1;margin:2mm 0 3mm} h2{font-size:15.5pt;margin:9mm 0 2mm;padding-top:2mm;border-top:1.2pt solid #F06A2A;break-after:avoid}
h2 i{font-style:normal;background:#F06A2A;color:#fff;border-radius:3mm;padding:.4mm 2.6mm;margin-right:2mm;font-size:12.5pt}
p{break-inside:avoid} section>p{break-after:avoid} h3{font-size:12.5pt;margin:6mm 0 1.5mm;break-after:avoid;color:#b94a12} p{margin:0 0 2.2mm}
.sur{color:#F06A2A;font-weight:600;letter-spacing:.04em} .accroche{font-size:13pt;color:#4a5163;margin-bottom:5mm}
.action{padding-left:6mm;position:relative;margin:2.6mm 0;break-after:avoid} .action:before{content:'▶';position:absolute;left:.6mm;top:.2mm;color:#F06A2A;font-size:8.5pt}
figure{margin:2mm 0 4mm;break-inside:avoid} figure img{max-width:100%;display:block;border-radius:1.2mm}
figcaption{font-size:9pt;color:#5a6274;margin-top:1mm}
.large img{width:100%;border:.3mm solid #c9cedb} .menu img{max-width:105mm;max-height:78mm;border:.3mm solid #c9cedb;margin-left:6mm}
.duo{display:flex;gap:5mm;align-items:flex-start;break-inside:avoid;margin:2mm 0 5mm 6mm} .duo figure{flex:0 0 76mm;margin:0} .duo>div{flex:1}
.duo img{max-height:125mm;width:auto;max-width:76mm}
table{border-collapse:collapse;width:100%;font-size:9.8pt} td,th{padding:1mm 1.4mm;border-bottom:.2mm solid #dde1ea;text-align:left;vertical-align:top}
th{font-size:8.6pt;color:#5a6274;font-weight:600} .val{font-weight:650;white-space:nowrap} .num{width:7mm}
.num i{font-style:normal;display:inline-block;width:5mm;height:5mm;line-height:5mm;text-align:center;border-radius:50%;background:#E91E8C;color:#fff;font-size:8pt;font-weight:700}
.cadre{font-weight:650;margin-bottom:1mm;color:#2b3245} .cadre small{font-weight:400;color:#5a6274}
.anim{border-left:1mm solid #4F7CFF;background:#f4f6fc;padding:2mm 3mm;margin:2mm 0 4mm 6mm;break-inside:avoid;border-radius:0 1.5mm 1.5mm 0}
.anim figure{margin:1mm 0 2mm} .anim img{max-width:84mm}
.code{font-family:Consolas,monospace;font-size:8.6pt;color:#5a6274;white-space:nowrap} code{font-family:Consolas,monospace}
.puce{display:inline-block;width:4mm;height:4mm;border-radius:1mm;border:.2mm solid #888;vertical-align:-.7mm;margin-right:1.2mm}
kbd{font:600 8.8pt 'Segoe UI';border:.25mm solid #aab1c2;border-bottom-width:.6mm;border-radius:1mm;padding:0 1.2mm;background:#fff}
.astuce{background:#fff6e0;border-left:1mm solid #FFC94A;padding:2mm 3mm;margin:2mm 0 4mm 6mm;break-inside:avoid}
.resultat{background:#e9f7f0;border-radius:1.5mm;padding:2mm 3mm} .resultat figcaption{margin:0 0 1.5mm;font-weight:650;color:#13774d;font-size:10pt}
.bande{display:grid;gap:2mm} .n1{grid-template-columns:96mm} .n2{grid-template-columns:1fr 1fr} .n3{grid-template-columns:1fr 1fr 1fr} .n4{grid-template-columns:1fr 1fr}
.bande img{width:100%} .bande span{font-size:8.4pt;color:#5a6274}
.fiche{display:grid;grid-template-columns:auto 1fr;gap:1mm 5mm;margin:4mm 0} .fiche b{color:#5a6274;font-weight:600}
.page{break-before:page;font-size:9.8pt} .page h3{margin:3.5mm 0 1mm} .page .fiche{margin:2mm 0} .page p{margin-bottom:1.4mm} ul{margin:1mm 0 3mm;padding-left:5mm} li{margin-bottom:1mm} .page h2{border:0;margin-top:0}
"""


def page(t):
    lis = lambda l: "<ul>" + "".join(f"<li>{x}</li>" for x in l) + "</ul>"
    fichiers = ("<h3>Les fichiers à utiliser</h3><p>Ils sont dans le dossier <b>fichiers</b>, à côté de ce PDF. Tu peux aussi prendre les tiens.</p>"
                + lis(f"<b>{tuto.e(a)}</b> : {b}" for a, b in t.fichiers)) if t.fichiers else ""
    corps = "".join(f"<section><h2><i>{i + 1}</i>{s['titre']}</h2>{''.join(s['html'])}</section>" for i, s in enumerate(t.etapes))
    bande = "".join(f'<div><img src="images/final-{i}.jpg"></div>' for i in range(len(t.final)))
    return f"""<!doctype html><html lang=fr><meta charset=utf-8><title>{t.numero}. {t.titre} – Pixane Motion</title><style>{STYLE}</style>
<div class=sur>PIXANE MOTION · TUTORIEL {t.numero}</div><h1>{t.titre}</h1><p class=accroche>{t.accroche}</p>
<div class="bande n4">{bande}</div>
<div class=fiche><b>Durée de l'animation</b><span>{t.duree_video}</span><b>Temps à prévoir</b><span>{t.temps}</span><b>Difficulté</b><span>{t.niveau}</span></div>
<h3>Ce que tu vas apprendre</h3>{lis(t.notions)}{fichiers}
<div class=page><h2>Avant de commencer : la fenêtre et les 4 gestes</h2>
<figure><img src="../gestes/images/gestes-1.png" style="width:132mm;margin:auto"></figure>
<div class=fiche><b>1 · Visionneuse</b><span>ton image, au moment où se trouve la tête de lecture</span>
<b>2 · PROPRIÉTÉS</b><span>tous les réglages du calque choisi ; fais défiler avec la molette</span>
<b>3 · LIGNE DE TEMPS</b><span>un calque par ligne ; ceux du haut cachent ceux du bas</span>
<b>4 · Compteur</b><span>l'endroit où tu es : heures:minutes:secondes.<b>image</b> (30 images par seconde)</span>
<b>5 · Tête de lecture</b><span>le trait vertical : clique dans la règle pour le déplacer</span></div>
<h3>Geste 1 : se placer au bon moment</h3><p>Clique dans la règle au-dessus des calques et glisse jusqu'à ce que le compteur montre le temps demandé.
<kbd>Page suivante</kbd> et <kbd>Page précédente</kbd> avancent et reculent d'<b>une seule image</b> : parfait pour être précis. Dans ce tutoriel, chaque temps est écrit
en secondes, puis comme sur le compteur : <b>2,4 s</b> <span class=code>0:00:02.12</span>.</p>
<h3>Geste 2 : écrire une valeur</h3><p>Clique dans la case, efface, tape le nombre, puis <kbd>Entrée</kbd>. Pour une couleur : clique sur le rectangle coloré et colle le code
(comme <code>#1E8CFF</code>) dans la case <b>HTML</b> de la palette.</p>
<h3>Geste 3 : animer avec des images clés</h3><figure><img src="../gestes/images/gestes-2.png" style="max-width:80mm"></figure>
<p>Une image clé dit : « à ce moment, cette valeur ». Le logiciel calcule tout ce qu'il y a entre deux. Écris la première valeur et clique sur le
<b>chronomètre</b> à gauche. Déplace ensuite la tête de lecture et change la valeur : l'image clé suivante se crée toute seule. Le <b>losange</b> à droite
en pose une sans changer la valeur.</p>
<h3>Geste 4 : régler la durée d'un calque</h3><figure class=large><img src="../gestes/images/gestes-3.png"></figure>
<p>Tire le bord gauche ou droit de sa barre jusqu'à la tête de lecture. Tirer le <b>milieu</b> de la barre déplace tout le calque.</p>
<p>Une erreur ? <kbd>Ctrl</kbd>+<kbd>Z</kbd> annule, autant de fois que tu veux. Pense à enregistrer souvent : <kbd>Ctrl</kbd>+<kbd>S</kbd>.</p></div>
{corps}
<section><h2><i>{len(t.etapes) + 1}</i>Regarder et exporter</h2>
<p class=action><kbd>Début</kbd> puis <kbd>Espace</kbd> : regarde ton animation. Si elle saccade, choisis « Moitié » ou « Quart » dans <b>Aperçu</b>, sous l'image : la vidéo exportée restera en pleine qualité.</p>
<p class=action>Menu <b>Fichier › Exporter…</b> (<kbd>Ctrl</kbd>+<kbd>M</kbd>) pour en faire une vidéo.</p>
<h3>Si ton résultat est différent</h3><ul><li>Ouvre <b>{tuto.e(t.projet)}</b>, dans le dossier <b>projets finis</b> à côté de ce PDF : c'est l'animation faite avec exactement ces étapes. Compare calque par calque.</li>
<li>Un calque n'apparaît pas : regarde si la tête de lecture est bien sur sa barre, et s'il n'est pas caché par un calque placé plus haut.</li>
<li>Une valeur bouge alors qu'elle ne devrait pas : son chronomètre est allumé. Clique dessus pour arrêter l'animation.</li>
<li>Les effets semblent dans le désordre : ils s'appliquent de haut en bas ; les flèches ▲ ▼ les déplacent.</li></ul></section></html>"""


def raccourcir(f):
    """Cadre très long (particules…) : seulement les lignes encadrées, sinon l'image serait illisible."""
    import numpy as np
    from PIL import Image
    im = Image.open(f).convert("RGB")
    if im.height < 2.2 * im.width:
        return
    a = np.asarray(im).astype(int)
    rose = (abs(a - (0xE9, 0x1E, 0x8C)).sum(axis=2) < 60).sum(axis=1) >= 4
    morceaux, haut = [im.crop((0, 0, im.width, 34))], None
    lignes = list(rose) + [False] * 12
    for y in range(im.height):
        if rose[y] and haut is None:
            haut = y
        if haut is not None and not any(lignes[y + 1:y + 8]):
            morceaux.append(im.crop((0, max(0, haut - 3), im.width, min(im.height, y + 4))))
            haut = None
    res = Image.new("RGB", (im.width, sum(m.height for m in morceaux)), "#000")
    y = 0
    for m in morceaux:
        res.paste(m, (0, y))
        y += m.height
    res.save(f)


def tailles(html, dossier):
    """Menus photographiés : tous à la même échelle (un petit menu n'est pas agrandi)."""
    from PIL import Image

    def un(m):
        w = Image.open(dossier / "images" / m[2]).width
        return f'{m[1]}<img style="width:{min(105, w * 0.115):.0f}mm" src="images/{m[2]}"'
    return re.sub(r'(<figure class="?menu"?>)<img src="images/([^"]+)"', un, html)


def pdf(source, sortie):
    nav = next(n for n in NAVIGATEURS if Path(n).exists())
    if sortie.exists():
        sortie.unlink()
    for essai in range(4):          # (le premier lancement reste parfois bloqué : arrêté, puis repris)
        p = subprocess.Popen([nav, "--headless=new", "--disable-gpu", "--no-first-run", "--disable-extensions",
                              "--disable-component-update", "--disable-background-networking",
                              f"--user-data-dir={TRAVAIL / 'navigateur'}", "--no-pdf-header-footer",
                              f"--print-to-pdf={sortie}", source.as_uri()], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            p.wait(45)
        except subprocess.TimeoutExpired:
            subprocess.run(["taskkill", "/PID", str(p.pid), "/T", "/F"], capture_output=True)      # le nôtre seulement
        if sortie.exists():
            break
    print(f"   {sortie.name} : {sortie.stat().st_size / 1e6:.1f} Mo" if sortie.exists() else "   PDF NON FAIT")


def gestes():
    c = [{"faire": "taille", "l": 1400, "h": 860}, {"faire": "menu", "chemin": ["Calque", "Nouveau", "Forme"]},
         {"faire": "menu", "chemin": ["Calque", "Nouveau", "Texte"]}, {"faire": "tout_voir"}]
    op = {"groupe": "Transformation", "champ": "Opacité"}
    c += [{"faire": "bord", "calque": "Votre texte", "cote": "debut", "a": 2}, {"faire": "temps", "t": 2},
          {"faire": "poser", **op, "valeurs": [0]}, {"faire": "chrono", **op}, {"faire": "temps", "t": 3},
          {"faire": "poser", **op, "valeurs": [100]}, {"faire": "pause", "ms": 1500},
          {"faire": "capture", "nom": "gestes-1", "marques": [{"quoi": "vue", "n": "1"}, {"quoi": "dock", "nom": "proprietes", "n": "2"},
           {"quoi": "dock", "nom": "ligne_temps", "n": "3"}, {"quoi": "code_temps", "n": "4"}, {"quoi": "tete", "n": "5"}]},
          {"faire": "capture", "nom": "gestes-2", "sujet": "groupe", **op, "marques": [{**op, "chrono": True}], "zone": [op], "marge": 34},
          {"faire": "temps", "t": 2}, {"faire": "pause", "ms": 400},
          {"faire": "capture", "nom": "gestes-3", "sujet": "ligne", "marques": [{"quoi": "barre", "nom": "Votre texte"}],
           "zone": [{"quoi": "calque", "nom": "Votre texte"}, {"quoi": "calque", "nom": "Forme"}], "marge": 30}]
    return jouer(c, TRAVAIL / "gestes" / "images", "gestes", TRAVAIL / "catalogue.json")


def main():
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    args = [a for a in sys.argv[1:] if a != "--texte"]
    sortie = Path(args[0])
    numeros = [int(a) for a in args[1:]] or list(range(1, 7))
    texte = "--texte" in sys.argv
    for d in (TRAVAIL, sortie / "fichiers", sortie / "projets finis"):
        d.mkdir(parents=True, exist_ok=True)
    medias = {"cote": VIDEOS / "drone coast-Serg Alesenko.mp4", "ville": VIDEOS / "ville de nuit-Corentin Jacquemaire.mp4",
              "bateau": VIDEOS / "bateau-Los Muertos Crew.mp4", "musique": VIDEOS / "lo-fi-music-BLESKSOUND-640993-Pixabay.mp3", **IMAGES}
    for a, f in medias.items():          # copiés à côté des PDF : les projets finis s'en servent
        c = sortie / "fichiers" / f.name
        if not c.exists():
            shutil.copyfile(f, c)
        medias[a] = c
    medias["echelle_bateau"] = (108, 108)
    ok = texte or gestes()
    tuto.CATALOGUE.update(json.loads((TRAVAIL / "catalogue.json").read_text(encoding="utf-8")))
    for n in numeros if ok else []:
        t = contenu.TOUS[n - 1](medias)
        d = TRAVAIL / str(n)
        (d / "images").mkdir(parents=True, exist_ok=True)
        t.cmd += [{"faire": "image", "nom": f"final-{i}", "t": x, "echelle": 0.5} for i, x in enumerate(t.final)]
        t.cmd.append({"faire": "enregistrer", "fichier": (sortie / "projets finis" / t.projet).as_posix()})
        if not texte and not jouer(t.cmd, d / "images", str(n)):
            ok = False
            continue
        for f in (d / "images").glob(f"{n}-*.png"):
            raccourcir(f)
        (d / "page.html").write_text(tailles(page(t), d), encoding="utf-8")
        pdf(d / "page.html", sortie / f"{n} - {t.titre}.pdf")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
