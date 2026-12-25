# Pixane Motion

**Français** · [English](README.en.md)

Fait partie de la **[Suite Pixane](https://github.com/pixane-suite)** : des logiciels gratuits qui se ressemblent et partagent le même moteur IA. Pixane Motion est le troisième, après [Pixane Photo](https://github.com/pixane-suite/photo) et [Pixane Video](https://github.com/pixane-suite/video).

> [!WARNING]
> **Tout début du développement (0.1).** Pixane Motion s'ouvre, anime, lit vidéos et sons, enregistre ses projets et exporte, mais beaucoup de fonctions manquent. La première version finie portera le numéro **1.0.0**.

Logiciel **d'animation et d'effets** gratuit pour Windows : titres animés, bandeaux, pochettes et clips musicaux, vidéos pour les réseaux sociaux, habillage de vidéos, effets visuels. Interface en français et en anglais. Les animations faites dans Pixane Motion pourront être posées dans [Pixane Video](https://github.com/pixane-suite/video).

> **L'IA de Pixane Motion travaille sur votre ordinateur, pas en ligne dans le cloud.** Un service payant, qui calcule sur de gros serveurs, sera souvent plus rapide : un peu d'attente, c'est le compromis que Pixane vous propose. En échange, c'est gratuit et vos vidéos restent chez vous. Plus votre ordinateur est puissant, surtout la **carte graphique**, moins il faut attendre.

## Ce que Pixane Motion sait déjà faire

**Projets et compositions**
- Projets **.pixmot**, plusieurs compositions par projet, Annuler / Rétablir sans limite
- Formats tout prêts (HD, 4K, 720p, vertical pour les réseaux sociaux, carré, 4:5) ou taille libre, images par seconde, durée, fond

**Calques**
- Texte (police, gras, italique, alignement, contour), formes (rectangle à coins arrondis, ellipse, polygone, étoile), couleur unie, images
- **Vidéos** (MP4, MOV, MKV, WebM, AVI, MXF…, transparence gardée) et **sons** (WAV, MP3, FLAC, M4A…), volume animable, son pendant la lecture
- **Objet nul** et **parent / enfant** : un calque suit les mouvements d'un autre
- **Calque d'effets** (agit sur tout ce qui est dessous), **compositions imbriquées** (précomposer)

**Animation**
- **Images clés** sur toutes les valeurs (position, échelle, rotation, opacité, taille, coins, contour, réglages des effets et des masques)
- **Vitesse** : linéaire, douce, démarrage ou arrivée doux, rebond, élastique, maintien
- **Trajectoire** visible dans l'image ; déplacer, agrandir et tourner à la souris
- **Tracé qui se dessine** (début et fin du tracé), **flou de mouvement**

**Compositing**
- **Masques** (inverser, adoucir, agrandir, ajouter / soustraire / intersection)
- **Caches** par le calque du dessus (transparence ou luminosité)
- **Modes de fusion** (produit, écran, incrustation, addition, différence…)
- **12 effets** : flou gaussien et directionnel, ombre portée, lueur, luminosité et contraste, teinte, remplir, inverser, noir et blanc, mosaïque, vignette, grain

**Exportation**
- **63 formats**, avec le son : MP4 (H.264, H.265, AV1) calculé par la carte graphique, **ProRes 4444 et WebM avec transparence**, ProRes, DNxHR, CineForm, formats sans perte, GIF, PNG et WebP animés, suites d'images (PNG, TIFF, OpenEXR, DPX…), anciens formats (DVD, WMV), son seul (WAV, MP3, AAC, FLAC, Opus…)
- **File d'exportation** en arrière-plan : on continue à travailler pendant le calcul
- Exporter l'image affichée

**Confort**
- Interface en **français** et en **anglais**, thème clair ou sombre, même apparence que toute la Suite Pixane
- Ligne de temps avec barres, rognage, losanges à glisser, zoom du temps ; aperçu en pleine qualité, moitié ou quart

Ce qui vient ensuite ( éditeur de courbes, plume, animation du texte lettre par lettre, expressions, 3D et caméra, suivi de mouvement, détourage par l'IA, particules…) est dans la [feuille de route](docs/FEUILLE_DE_ROUTE.md).

![Pixane Motion : un carré animé avec sa trajectoire, panneau PROPRIÉTÉS à droite](docs/images/capture-fr.png)

## Guide

Le guide complet est dans [`docs/guide.fr.md`](docs/guide.fr.md) (anglais : [`docs/guide.en.md`](docs/guide.en.md)). Les tutoriels arriveront avec les premières versions utilisables.

## À l'origine de ce projet

Après **Pixane Photo** et **Pixane Video**, il manquait à la Suite un logiciel pour **animer** : faire bouger des textes, des formes et des images, les mélanger et leur ajouter des effets, sans abonnement et sans envoyer ses fichiers sur Internet. Pixane Motion garde la même apparence que les autres logiciels de la Suite, pour que l'on s'y retrouve tout de suite.

### Une totale transparence avec vous :

Je tiens à être 100 % honnête avec tout le monde : **je ne suis pas programmeur et je ne parle pas d'autre langue que le français**.

> **« Je ne suis pas développeur : c'est une IA qui a tapé l'essentiel du code, moi j'ai donné les idées. Si ça ne vous convient pas, à vous de vibe coder la vôtre ! »**

Pour mener à bien **Pixane Motion**, je me fais aider par l'intelligence artificielle **Claude Code** : elle m'accompagne tout au long du projet, pour transformer mes idées en programme et pour préparer la version anglaise, afin que le logiciel soit accessible au plus grand nombre.

## Compiler

Windows, Visual Studio Build Tools 2022, CMake, Qt 6.10 (msvc2022_64). Les chemins des outils sont en tête de [`CMakeLists.txt`](CMakeLists.txt) (`PIXANE_DEV`). Puis `compiler.cmd` : le programme est dans `build\Pixane Motion.exe`. Essais automatiques : `build\essai_coeur.exe <dossier>` et `build\essai_export.exe <dossier>` (exporte dans chaque format et relit le résultat).

| Dossier | Contenu |
|---|---|
| `src` | Le programme (C++ / Qt) |
| `ressources` | Logo, langues (`langues/en.json`), image de la licence |
| `docs` | Guide, feuille de route, notes de version |
| `outils` | Logo, vérification des traductions |
| `tests` | Essais automatiques |

## Aidants

Merci aux personnes qui aident Pixane Motion. Chaque personne dont la traduction est ajoutée y figure d'office.

<!-- aidants -->
*Personne pour l'instant : envie de traduire Pixane Motion dans votre langue ? Dans le logiciel : Préférences >
Affichage > Traduire Pixane Motion dans une autre langue (détails dans le guide, partie « Langues et traductions »).*
<!-- /aidants -->

## Licence

![Licence Pixane : gratuit, non commercial, modifiable](ressources/licence-pixane.png)

Pixane Motion est publié sous la **Licence Pixane 1.3**, commune à tous les logiciels de la Suite Pixane — © 2026 Georges Christophe (chrypox). Le texte complet, seul à faire foi, est dans le fichier [`LICENSE`](LICENSE) (traduction anglaise : [`LICENSE.en.txt`](LICENSE.en.txt)). En résumé :

- **Gratuit** : utilisation libre et gratuite, aussi en entreprise et en interne ; interdit de le vendre, le louer ou l'intégrer dans une offre payante.
- **Partage** : copie et partage gratuits, avec la licence et le nom de l'auteur.
- **Modifications permises** : chacun peut modifier Pixane Motion, publier sa version modifiée (« fork ») ou réutiliser son code, à condition de garder le nom de l'auteur, d'indiquer que la version est modifiée, et de la publier sous la même licence : elle reste donc gratuite et non commerciale.
- **Corrections** : proposées par une « Issue » (ticket) ou une demande de fusion ; l'auteur les intègre, en créditant leur auteur.
- **Droits d'autrui** : un élément qui ne respecterait pas une licence ou vos droits ? Écrivez à admin@chrypox.be.

Pixane Motion utilise uniquement des composants compatibles (Qt en LGPL ; FFmpeg en version LGPL, sans x264 ni x265, pour la vidéo).

**Règle de conduite** : [CODE_OF_CONDUCT.md](https://github.com/pixane-suite/.github/blob/main/CODE_OF_CONDUCT.md) · **Sécurité** (signaler une faille) : [SECURITY.md](https://github.com/pixane-suite/.github/blob/main/SECURITY.md) — communes à toute la Suite Pixane.
