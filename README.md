<p align="center"><img src="ressources/pixane-motion-256.png" alt="Pixane Motion" width="128"></p>

# Pixane Motion

**Français** · [English](README.en.md)

Fait partie de la **[Suite Pixane](https://github.com/pixane-suite)** : des logiciels gratuits qui se ressemblent et partagent le même moteur IA. Pixane Motion est le troisième, après [Pixane Photo](https://github.com/pixane-suite/photo) et [Pixane Video](https://github.com/pixane-suite/video).

> [!NOTE]
> **Encore en cours, et amélioré à chaque version.** Pixane Motion anime, compose et exporte du début à la fin, mais des fonctions arrivent, d'autres peuvent changer, et il peut rester des défauts. La version **1.0.0** sera la première version complète. Gardez une copie de vos fichiers importants, et n'hésitez pas à signaler ce qui ne va pas (voir plus bas).

Logiciel **d'animation et d'effets** gratuit pour Windows : titres animés, bandeaux, pochettes et clips musicaux, vidéos pour les réseaux sociaux, habillage de vidéos, effets visuels. Interface en français et en anglais. Les modèles de titres faits dans Pixane Motion se posent et se règlent dans [Pixane Video](https://github.com/pixane-suite/video).

> **L'IA de Pixane Motion travaille sur votre ordinateur, pas en ligne dans le cloud.** Un service payant, qui calcule sur de gros serveurs, sera souvent plus rapide : un peu d'attente, c'est le compromis que Pixane vous propose. En échange, c'est gratuit et vos vidéos restent chez vous. Plus votre ordinateur est puissant, surtout la **carte graphique**, moins il faut attendre.

## Ce que Pixane Motion sait faire

**Projets et calques**
- Projets **.pixmot** : plusieurs compositions, Annuler / Rétablir, sauvegarde automatique et récupération après un plantage
- Texte, formes, tracés à la **plume**, images, **vidéos** et **sons**, objets nuls, calques d'effets, compositions imbriquées, parent / enfant
- **Import SVG** et **Lottie** en calques modifiables, **PSD en calques**, objets 3D **glTF, OBJ, STL**, scènes 3D filmées (**Gaussian Splatting**) ; tracer les contours d'un logo
- **Dessin image par image**, peinture et tampon sur une vidéo

**Animation**
- **Images clés** sur toutes les valeurs, éditeur de courbes, trajectoires en arc, flou de mouvement
- **Texte animé** lettre par lettre, mot par mot ou ligne par ligne ; polices variables ; texte sur un tracé ; **nombre animé** (compte à rebours, chronomètre, prix…)
- **Animations prêtes à l'emploi**, comportements sans images clés, **expressions**, scripts, animation **au rythme de la musique**
- **Marionnette** et squelette, duplicateur, enregistrement d'un mouvement à la souris
- Ligne de temps **en secondes ou en images**, au choix
- **PROPRIÉTÉS en cartes** : un sujet par carte, recherche d'un réglage, effets sur une ligne chacun

**Effets et image**
- **90 effets** et **75 préréglages**, dans une **galerie** (Ctrl+G) de vignettes animées ; modules **OpenFX** d'autres éditeurs
- **Particules** : feu, fumée, neige, pluie, étincelles, désintégration…
- **Étalonnage** (roues, courbes, LUT .cube), **fond vert**, masques, caches, modes de fusion, styles de calque, couleurs 16 et 32 bits

**3D et suivi**
- Calques 3D, caméra, profondeur de champ, **lumières et ombres**, **relief en volume**
- **Menu 3D** : formes, mouvements de caméra et éclairages prêts ; **objets animés**, matières, reflets d'un environnement
- **Vues de travail** (dessus, face, côtés, libre) ; calcul par la **carte graphique**, aperçu préparé dès une pause
- **Suivre un mouvement**, stabiliser, coller une image sur un écran qui bouge, **retrouver la caméra 3D** d'une vidéo

**Intelligence artificielle, sur votre PC**
- **Détourer** ou **enlever un élément** d'une vidéo (moteur IA livré avec Pixane Motion, modèles à télécharger une fois : 378 Mo)
- **Piloter Pixane Motion par un assistant IA** (Claude, Codex, Gemini CLI, LM Studio…) : décoché au départ, chaque changement peut être gardé ou refusé

**Exportation**
- **100 formats** : MP4 (H.264, H.265, AV1), **ProRes 4444 et WebM avec transparence**, formats sans perte, GIF, suites d'images (PNG, TIFF, OpenEXR…), son seul
- **File d'exportation** en arrière-plan : pause, reprise, refaire, modifier, éteindre l'ordinateur à la fin
- **Page web interactive**, **Lottie**, modèles de titres pour Pixane Video, rendu en ligne de commande et en série (CSV)

**Confort**
- Interface en **français** et en **anglais**, traduisible par chacun dans sa langue ; thème clair ou sombre, même apparence que toute la Suite
- **Modèles prêts à l'emploi** : bandeaux, titres, logo animé, transitions
- **Mises à jour signées par l'auteur** et vérifiées avant d'être installées ; journal sans rien de personnel et **Signaler un bug**

![Pixane Motion : une composition 3D, la ligne de temps et le panneau PROPRIÉTÉS](docs/images/capture-fr.png)

## Télécharger

**[Pixane Motion pour Windows](../../releases)** : Windows 10 ou 11, 64 bits ; installateur `Pixane-Motion-Setup-<version>-64bits.exe`, environ 55 Mo. Une case propose de télécharger les modèles d'IA de « Détourer » et « Enlever un élément » (378 Mo) ; ils peuvent aussi l'être plus tard, dans les Préférences.

Pixane Motion a été testé sur une **RTX 3060 Ti (8 Go) avec 32 Go de mémoire vive**. Il n'a pas encore été essayé sur beaucoup d'autres ordinateurs : votre avis compte.

> **Message « Windows a protégé votre ordinateur » :** Pixane Motion est gratuit et n'est pas signé avec un certificat payant. Windows affiche donc ce message tant que le programme n'est pas assez connu. Cliquez sur **Informations complémentaires**, puis sur **Exécuter quand même**. Vérifiez que le fichier vient bien de cette page ; son empreinte SHA-256 est donnée avec chaque version.

Pour demander une fonction ou signaler un problème : ouvrez une [« Issue »](../../issues) ; pour une question, les [Discussions](../../discussions).

## Guide

Le guide illustré et les [questions fréquentes](../../wiki/Questions-frequentes) sont dans le **[wiki de Pixane Motion](../../wiki/Home)**. Le guide est aussi dans le logiciel, avec une recherche : **Aide**, ou F1 pour les raccourcis. La suite prévue est dans la [feuille de route](docs/FEUILLE_DE_ROUTE.md).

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
| `outils` | Logo, vérification des traductions, wiki et ses images |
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
