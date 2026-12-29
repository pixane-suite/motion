"""Prépare les fichiers de l'installateur de Pixane Motion dans publication\\Pixane Motion (lancé par
construire-installateur.cmd, après la compilation).
- seulement ce qu'il faut pour faire tourner Pixane Motion : les deux programmes, les extensions Qt et les DLL dont
  ils ont vraiment besoin (cherchées avec dumpbin, de proche en proche : les DLL restées dans build d'une ancienne
  compilation ne sont pas livrées), la bibliothèque d'exécution Microsoft (C++) ; pas d'essais, pas de .pdb / .ilk ;
- licences : Licence Pixane, licences des bibliothèques (dossier « licences ») ;
- guides français et anglais ;
- publication\\version.txt : la version (lue dans CMakeLists.txt).
Vérifie aussi qu'aucune bibliothèque GPL connue ne s'est glissée (x264, x265, postproc)."""
import re
import shutil
import subprocess
import sys
from pathlib import Path

RACINE = Path(__file__).resolve().parents[1]
BUILD = RACINE / "build"
SORTIE = RACINE / "publication" / "Pixane Motion"
VCPKG = Path(r"D:\dev-pixane\deps\vcpkg_installed\x64-windows\share")
FFMPEG_SRC = Path(r"D:\dev-pixane\vcpkg\buildtrees\ffmpeg\src")
VS = Path(r"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC")

# moteur IA de « Détourer » et « Enlever un élément » : version allégée de celui de Pixane Video (mêmes sources, cible
# pixane_ia_motion de son CMakeLists.txt), compilée par compiler.cmd de Pixane Video
MOTEUR_IA = Path(r"D:\clone adobe premier\build\moteur-motion")
ONNX = Path(r"D:\dev-pixane\onnx")
VCPKG_IA = Path(r"D:\dev-pixane\deps-ia\vcpkg_installed\x64-windows\share")

PROGRAMMES = ["Pixane Motion.exe", "pixane-motion-export.exe", "pixane-mcp.exe"]
DOSSIERS_QT = ["generic", "iconengines", "imageformats", "multimedia", "networkinformation", "platforms", "styles", "tls"]
# chargées par Qt pendant le fonctionnement (pas dans la liste des imports) : compilateur de shaders Direct3D
EN_PLUS = ["d3dcompiler_47.dll"]
INTERDITS = re.compile(r"x264|x265|postproc", re.I)


def version() -> str:
    m = re.search(r"project\(PixaneMotion VERSION (\d+\.\d+\.\d+)", (RACINE / "CMakeLists.txt").read_text("utf-8"))
    if not m:
        sys.exit("version introuvable dans CMakeLists.txt")
    return m.group(1)


def copier(source: Path, cible: Path):
    cible.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(source, cible)


def dll_utilisees(depart: list[Path]) -> list[Path]:
    """DLL du dossier build dont les programmes et les extensions Qt ont besoin, de proche en proche."""
    dumpbin = sorted(VS.glob(r"Tools\MSVC\*\bin\Hostx64\x64\dumpbin.exe"))
    if not dumpbin:
        sys.exit("dumpbin.exe introuvable (Visual Studio Build Tools)")
    dans_build = {f.name.lower(): f for f in BUILD.glob("*.dll")}
    vues: dict[str, Path] = {}
    a_lire = list(depart)
    while a_lire:
        f = a_lire.pop()
        sortie = subprocess.run([str(dumpbin[-1]), "/nologo", "/dependents", str(f)], capture_output=True,
                                text=True, errors="replace").stdout
        for nom in re.findall(r"^\s+(\S+\.dll)\s*$", sortie, re.I | re.M):
            n = nom.lower()
            if n in dans_build and n not in vues:
                vues[n] = dans_build[n]
                a_lire.append(dans_build[n])
    for n in EN_PLUS:
        if n in dans_build:
            vues[n] = dans_build[n]
    return sorted(vues.values())


def main():
    v = version()
    if not (BUILD / "Pixane Motion.exe").exists():
        sys.exit("build\\Pixane Motion.exe introuvable : compiler d'abord (compiler.cmd)")
    SORTIE.mkdir(parents=True, exist_ok=True)
    for f in SORTIE.iterdir():   # vider (le dossier lui-même peut être ouvert dans l'explorateur)
        shutil.rmtree(f) if f.is_dir() else f.unlink()

    depart = [BUILD / nom for nom in PROGRAMMES]
    for nom in PROGRAMMES:
        copier(BUILD / nom, SORTIE / nom)
    for d in DOSSIERS_QT:
        for f in (BUILD / d).rglob("*.dll") if (BUILD / d).is_dir() else []:
            copier(f, SORTIE / f.relative_to(BUILD))
            depart.append(f)
    for f in (BUILD / "translations").glob("*.qm"):      # textes de Qt (Annuler, Oui, Non…) dans toutes les langues
        copier(f, SORTIE / f.relative_to(BUILD))
    if not (MOTEUR_IA / "pixane-ia.exe").exists():
        sys.exit("moteur IA introuvable : compiler d'abord Pixane Video (compiler.cmd)")
    for f in MOTEUR_IA.iterdir():
        if f.suffix in (".exe", ".dll"):
            copier(f, SORTIE / f.name)
    depart.append(MOTEUR_IA / "pixane-ia.exe")
    for dll in dll_utilisees(depart):
        copier(dll, SORTIE / dll.name)

    # bibliothèque d'exécution C++ de Microsoft, à côté du programme (redistribution permise par Microsoft) :
    # évite d'avoir à installer le « Visual C++ Redistributable »
    crt = sorted(VS.glob(r"Redist\MSVC\*\x64\Microsoft.VC143.CRT"))
    if not crt:
        sys.exit("bibliothèque d'exécution Microsoft (Microsoft.VC143.CRT) introuvable")
    for f in crt[-1].glob("*.dll"):
        copier(f, SORTIE / f.name)

    # licences
    copier(RACINE / "LICENSE", SORTIE / "LICENSE")
    copier(RACINE / "LICENSE.en.txt", SORTIE / "LICENSE.en.txt")
    copier(RACINE / "ressources" / "pixane-motion.ico", SORTIE / "pixane-motion.ico")
    lic = SORTIE / "licences"
    copier(RACINE / "installateur" / "licences-tierces.txt", lic / "LISEZMOI - READ ME.txt")
    copier(RACINE / "tiers" / "openfx" / "LICENSE.txt", lic / "openfx-LICENSE.txt")   # en-têtes OpenFX (BSD-3)
    copier(ONNX / "ort" / "LICENSE", lic / "onnxruntime.txt")          # moteur IA
    copier(ONNX / "ort" / "ThirdPartyNotices.txt", lic / "onnxruntime-tiers.txt")
    copier(ONNX / "dml" / "LICENSE.txt", lic / "directml.txt")
    copier(VCPKG_IA / "opencv4" / "copyright", lic / "opencv.txt")
    copier(VCPKG_IA / "libjpeg-turbo" / "copyright", lic / "libjpeg-turbo.txt")
    ff = sorted(FFMPEG_SRC.glob("*.clean"))
    for nom in ("COPYING.LGPLv2.1", "COPYING.LGPLv3", "COPYING.GPLv3"):
        copier(ff[-1] / nom, lic / (nom + ".txt"))
    for d in VCPKG.iterdir():
        c = d / "copyright"
        if c.exists() and not d.name.startswith(("vcpkg", "pkgconf")):
            copier(c, lic / f"{d.name}.txt")

    # guides
    for g in ("guide.fr.md", "guide.en.md"):
        copier(RACINE / "docs" / g, SORTIE / "docs" / g)

    # contrôle : rien de GPL connu
    mauvais = [str(f.relative_to(SORTIE)) for f in SORTIE.rglob("*.dll") if INTERDITS.search(f.name)]
    if mauvais:
        sys.exit("bibliothèque GPL trouvée : " + ", ".join(mauvais))

    (RACINE / "publication" / "version.txt").write_text(v, encoding="ascii")
    taille = sum(f.stat().st_size for f in SORTIE.rglob("*") if f.is_file())
    n = sum(1 for f in SORTIE.rglob("*") if f.is_file())
    print(f"Pixane Motion {v} : {n} fichiers, {taille / 1024 / 1024:.0f} Mo dans {SORTIE}")


if __name__ == "__main__":
    main()
