"""Fabrique les pages du wiki GitHub de Pixane Motion à partir des fichiers du dépôt (rien n'est écrit deux fois) :
guide (docs/guide.*.md), questions fréquentes (docs/questions.*.md) et images (docs/images/guide, faites par outils/images_guide.py).
Usage : python outils/wiki.py <dossier du wiki> [dossier de l'aperçu HTML]   (l'aperçu demande PySide6)
Rien n'est envoyé : publier = « git push » dans le dossier du wiki."""
import re
import sys
from pathlib import Path

RACINE = Path(__file__).resolve().parent.parent
DEPOT = "https://github.com/pixane-suite/motion"
IMAGES = "https://raw.githubusercontent.com/pixane-suite/motion/main/docs/images/guide"
LOGO = "https://raw.githubusercontent.com/pixane-suite/motion/main/ressources/pixane-motion-256.png"


def logo(taille: int, lien: str) -> str:
    return f'<p align="center"><a href="{lien}"><img src="{LOGO}" alt="Pixane Motion" width="{taille}"></a></p>\n\n'


# pages du guide : (nom fr, titre fr, nom en, titre en, rang des chapitres du guide)
PAGES = [
    ("Installer-et-fenetre", "Installer, la fenêtre", "Install-and-window", "Installing, the window", [0, 1]),
    ("Projets-et-calques", "Projets et calques", "Projects-and-layers", "Projects and layers", [2, 3, 34, 19, 20, 32]),
    ("Animer", "Animer", "Animating", "Animating", [21, 39, 23, 24, 41, 42]),
    ("Texte-et-modeles", "Texte et modèles", "Text-and-templates", "Text and templates", [22, 4, 11, 30, 27]),
    ("Effets-et-galerie", "Effets et galerie", "Effects-and-gallery", "Effects and gallery", [45, 40, 29, 7, 26]),
    ("Couleurs-et-fond-vert", "Couleurs et fond vert", "Colours-and-green-screen", "Colours and green screen", [5, 6]),
    ("Dessiner-et-masquer", "Dessiner et masquer", "Drawing-and-masking", "Drawing and masking", [43, 44, 25, 33, 28, 36]),
    ("Videos-et-suivi", "Vidéos, sons et suivi", "Videos-and-tracking", "Videos, sounds and tracking", [13, 37, 38, 35]),
    ("La-3D", "La 3D", "3D", "3D", [31]),
    ("Importer-SVG-Lottie-PSD", "Importer SVG, Lottie, PSD", "Import-SVG-Lottie-PSD", "Import SVG, Lottie, PSD", [10, 12]),
    ("Exporter", "Exporter", "Exporting", "Exporting", [46, 8]),
    ("Scripts-et-assistant-IA", "Scripts et assistant IA", "Scripts-and-AI-assistant", "Scripts and AI assistant", [9, 14]),
    ("Preferences-et-aide", "Préférences, langues, aide", "Preferences-and-help", "Preferences, languages, help", [15, 16, 17, 18]),
    ("Raccourcis", "Raccourcis clavier", "Shortcuts", "Keyboard shortcuts", [47]),
]
# images : rang du chapitre -> (fichier, légende fr, légende en)
FIGURES = {
    1: ("fenetre", "1 : PROJET ; 2 : visionneuse ; 3 : PROPRIÉTÉS ; 4 : LIGNE DE TEMPS.", "1: PROJECT; 2: viewer; 3: PROPERTIES; 4: TIMELINE."),
    21: ("cles", "Les losanges et les ronds sont les images clés : ici, celles du titre, du sous-titre, du cercle et de la photo.",
         "The diamonds and circles are the keyframes: here, those of the title, the subtitle, the circle and the photo."),
    22: ("texte", "Un titre qui arrive lettre par lettre, à trois moments.", "A title arriving letter by letter, at three moments."),
    45: ("effets", "La même photo avec six effets.", "The same photo with six effects."),
    40: ("galerie", "La galerie : effets et préréglages en vignettes animées.", "The gallery: effects and presets as animated thumbnails."),
    7: ("neige", "De la neige posée sur une photo, refroidie avec l'effet Température.", "Snow placed over a photo, cooled with the Temperature effect."),
    5: [("avant_apres", "Avant et après : température, étalonnage cinéma et vignette.", "Before and after: temperature, cinema grading and vignette."),
        ("couleurs", "Les réglages de la même image dans PROPRIÉTÉS.", "The settings of the same picture in PROPERTIES.")],
    44: ("cache", "Un cache : la photo n'apparaît que dans les lettres du calque du dessus.", "A matte: the photo only shows inside the letters of the layer above."),
    31: ("trois_d", "Deux photos et un titre en relief, placés dans l'espace.", "Two photos and a title in relief, placed in space."),
    46: ("exporter", "La fenêtre Exporter.", "The Export window."),
}
CREDIT = {"fr": f"Photos des exemples : libres de droits (CC0), [sources]({DEPOT}/blob/main/docs/images/guide/SOURCES.md).",
          "en": f"Example photos: free of rights (CC0), [sources]({DEPOT}/blob/main/docs/images/guide/SOURCES.md)."}
T = {
    "fr": dict(accueil="Home", guide="Guide", faq="Questions-frequentes", titre_faq="Questions fréquentes", sommaire="Dans cette page", telecharger="Télécharger",
               intro="Bienvenue dans l'aide de **Pixane Motion**, logiciel d'animation et d'effets gratuit pour Windows.", autre="[English version](Home-English)",
               debut="Première fois ? Commencez par **[Installer, la fenêtre](Installer-et-fenetre)**, puis **[Animer](Animer)**.",
               note="Le même guide est dans le logiciel, avec une recherche : menu **Aide**, ou F1 pour les raccourcis."),
    "en": dict(accueil="Home-English", guide="Guide", faq="Frequently-asked-questions", titre_faq="Frequently asked questions", sommaire="On this page",
               telecharger="Download", intro="Welcome to the help of **Pixane Motion**, free animation and effects software for Windows.",
               autre="[Version française](Home)",
               debut="First time? Start with **[Installing, the window](Install-and-window)**, then **[Animating](Animating)**.",
               note="The same guide is in the program, with a search: **Help** menu, or F1 for the shortcuts."),
}


def lire(chemin: Path) -> str:
    return chemin.read_text(encoding="utf-8").replace("\r\n", "\n")


def ancre(titre: str) -> str:
    """Ancre donnée par GitHub à un titre."""
    t = re.sub(r"[*`]", "", titre).strip().lower()
    return re.sub(r"[^\w\- ]", "", t).replace(" ", "-")


def titres(texte: str):
    code = False
    for ligne in texte.split("\n"):
        if ligne.startswith("```"):
            code = not code
        m = None if code else re.match(r"(#{1,4}) (.+)", ligne)
        if m:
            yield len(m[1]), m[2]


def chapitres(langue: str) -> list[str]:
    morceaux = re.split(r"(?m)^(?=## )", lire(RACINE / f"docs/guide.{langue}.md"))[1:]
    attendus = sorted(i for p in PAGES for i in p[4])
    if attendus != list(range(len(morceaux))):
        sys.exit(f"guide.{langue}.md : {len(morceaux)} chapitres, PAGES en range {len(attendus)} : compléter PAGES")
    return [m.rstrip() + "\n" for m in morceaux]


def fabriquer() -> dict[str, str]:
    pages: dict[str, str] = {}
    menu = []
    for langue, k in (("fr", 0), ("en", 2)):
        t = T[langue]
        ch = chapitres(langue)
        for rang, figs in FIGURES.items():                         # les images juste sous le titre du chapitre
            titre, suite = ch[rang].split("\n", 1)
            vues = "\n\n".join(f"![{f[1 + k // 2]}]({IMAGES}/{langue}/{f[0]}.jpg)\n\n*{f[1 + k // 2]}*" for f in (figs if isinstance(figs, list) else [figs]))
            ch[rang] = f"{titre}\n\n{vues}\n{suite}"
        version = re.search(r"(?m)^\*Version .+$", lire(RACINE / f"docs/guide.{langue}.md"))[0]
        faq = lire(RACINE / f"docs/questions.{langue}.md")
        ou, corps = {}, {}                                         # ou : ancre du guide -> page
        for p in PAGES:
            corps[p[k]] = "\n".join(ch[i] for i in p[4])
            for _n, titre in titres(corps[p[k]]):
                ou.setdefault(ancre(titre), p[k])
        for _n, titre in titres(faq):
            ou.setdefault(ancre(titre), t["faq"])

        def relier(texte: str, page: str) -> str:
            def f(m):
                if m[1] not in ou:
                    sys.exit(f"{page} : lien vers une partie inconnue (#{m[1]})")
                return f"](#{m[1]})" if ou[m[1]] == page else f"]({ou[m[1]]}#{m[1]})"
            return re.sub(r"\]\(#([^)]+)\)", f, texte)

        for p in PAGES:
            som = "\n".join(f"- [{x}](#{ancre(x)})" for n, x in titres(corps[p[k]]) if n == 2)
            tete = f"**{t['sommaire']}**\n\n{som}\n\n---\n\n" if len(p[4]) > 1 else ""
            pages[p[k]] = tete + relier(corps[p[k]], p[k])
        pages[t["faq"]] = relier(faq, t["faq"])
        guide = "\n".join(f"- [{p[k + 1]}]({p[k]})" for p in PAGES)
        pages[t["accueil"]] = (
            logo(128, DEPOT) + f"{t['intro']} {t['autre']}\n\n{version}\n\n{t['debut']}\n\n![Pixane Motion]({IMAGES}/{langue}/fenetre.jpg)\n\n## {t['guide']}\n\n{guide}\n\n"
            f"## {t['titre_faq']}\n\n[{t['titre_faq']}]({t['faq']})\n\n"
            f"---\n\n{t['note']}\n\n{CREDIT[langue]}\n\n[{t['telecharger']}]({DEPOT}/releases) · [GitHub]({DEPOT})\n")
        menu.append(f"**[{'Français' if langue == 'fr' else 'English'}]({t['accueil']})**\n\n- [{t['titre_faq']}]({t['faq']})\n\n"
                    f"<details{' open' if langue == 'fr' else ''}><summary>{t['guide']}</summary>\n\n{guide}\n\n</details>\n")
    pages["_Sidebar"] = logo(72, DEPOT + "/wiki") + "\n---\n\n".join(menu)
    pages["_Footer"] = f"[Pixane Motion]({DEPOT}) · Suite Pixane · © 2026 Georges Christophe (chrypox)\n"
    return pages


def verifier(pages: dict[str, str]) -> list[str]:
    """Chaque lien interne mène à une page et à une partie qui existent ; chaque image existe dans le dépôt."""
    fautes = [] if (RACINE / "ressources" / LOGO.rsplit("/", 1)[1]).is_file() else ["logo absent"]
    ancres = {n: {ancre(x) for _k, x in titres(t)} for n, t in pages.items()}
    for nom, texte in pages.items():
        for lien in re.findall(r"\]\(([^)\s]+)\)", texte):
            if lien.startswith(IMAGES):
                if not (RACINE / "docs/images/guide" / lien[len(IMAGES) + 1:]).is_file():
                    fautes.append(f"{nom} : image absente {lien}")
            elif not lien.startswith(("http", "mailto")):
                page, _d, a = lien.partition("#")
                if (page or nom) not in pages or (a and a not in ancres[page or nom]):
                    fautes.append(f"{nom} : lien cassé {lien}")
    return fautes


def apercu(pages: dict[str, str], dossier: Path) -> None:
    """Pages HTML à ouvrir sur le PC, proches de l'allure de GitHub."""
    from PySide6.QtGui import QGuiApplication, QTextDocument
    app = QGuiApplication.instance() or QGuiApplication([])        # noqa: F841 (gardée en vie)
    dossier.mkdir(parents=True, exist_ok=True)

    def html(texte: str) -> str:
        # le logo (HTML) est mis à part : Qt perd le texte qui suit un bloc HTML
        m = re.match(r'<p align="center">.*?</p>\n', texte)
        haut, texte = (m[0], texte[m.end():]) if m else ("", texte)
        d = QTextDocument()
        d.setMarkdown(re.sub(r"</?(details|summary)[^>]*>", "", texte), QTextDocument.MarkdownDialectGitHub)
        h = re.search(r"<body[^>]*>(.*)</body>", d.toHtml(), re.S)[1]
        h = re.sub(r' style="[^"]*"', "", h).replace(IMAGES, (RACINE / "docs/images/guide").as_uri())
        haut = haut.replace(LOGO, (RACINE / "ressources/pixane-motion-256.png").as_uri())
        h = re.sub(r"<(h[1-4])>(.*?)</\1>", lambda m: f'<{m[1]} id="{ancre(re.sub("<[^>]+>", "", m[2]))}">{m[2]}</{m[1]}>', h, flags=re.S)
        return haut + re.sub(r'href="(?!http|file|mailto|#)([^"#]+)', r'href="\1.html', h)

    style = ("body{font:16px/1.55 'Segoe UI',sans-serif;margin:0;color:#1f2328}main{max-width:900px;padding:24px 32px}"
             "nav{width:270px;padding:24px;border-left:1px solid #d1d9e0;font-size:14px}.p{display:flex;max-width:1280px;margin:auto}"
             "img{max-width:100%}table{border-collapse:collapse}td,th{border:1px solid #d1d9e0;padding:6px 12px}a{color:#0969da}"
             "h1,h2{border-bottom:1px solid #d1d9e0;padding-bottom:6px}code{background:#eff1f3;padding:2px 5px}")
    cote = html(pages["_Sidebar"])
    for nom, texte in pages.items():
        if not nom.startswith("_"):
            titre = "" if re.search(r"(?m)^# ", texte) else f"<h1>{nom.replace('-', ' ')}</h1>"
            (dossier / f"{nom}.html").write_text(
                f"<!doctype html><meta charset=utf-8><title>{nom.replace('-', ' ')}</title><style>{style}</style><div class=p><main>{titre}"
                f"{html(texte)}</main><nav>{cote}</nav></div>", encoding="utf-8")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    sortie = Path(sys.argv[1])
    sortie.mkdir(parents=True, exist_ok=True)
    pages = fabriquer()
    fautes = verifier(pages)
    print("\n".join(fautes) or "liens et images : tous bons")
    for ancien in sortie.glob("*.md"):
        if ancien.stem not in pages:
            print("page qui n'est pas fabriquée ici (laissée) :", ancien.name)
    for nom, texte in pages.items():
        (sortie / f"{nom}.md").write_text(texte, encoding="utf-8", newline="\n")
    print(len(pages), "pages dans", sortie)
    if len(sys.argv) > 2:
        apercu(pages, Path(sys.argv[2]))
    sys.exit(1 if fautes else 0)
