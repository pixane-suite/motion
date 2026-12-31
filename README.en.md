<p align="center"><img src="ressources/pixane-motion-256.png" alt="Pixane Motion" width="128"></p>

# Pixane Motion

[Français](README.md) · **English**

Part of the **[Pixane Suite](https://github.com/pixane-suite)**: free programs that look alike and share the same AI engine. Pixane Motion is the third one, after [Pixane Photo](https://github.com/pixane-suite/photo) and [Pixane Video](https://github.com/pixane-suite/video).

> [!NOTE]
> **Still in progress, and improved with each version.** Pixane Motion animates, composites and exports from start to finish, but features are still coming, others may change, and defects may remain. Version **1.0.0** will be the first complete one. Keep a copy of your important files, and please report anything that goes wrong (see below).

Free **animation and effects** software for Windows: animated titles, lower thirds, music covers and music videos, social media videos, video branding, visual effects. Interface in French and English. Title templates made in Pixane Motion can be placed and adjusted in [Pixane Video](https://github.com/pixane-suite/video).

> **The AI in Pixane Motion works on your computer, not online in the cloud.** A paid service, computing on large servers, will often be faster: a little waiting is the trade-off Pixane offers you. In return, it is free and your videos stay with you. The more powerful your computer, above all the **graphics card**, the less you wait.

## What Pixane Motion can do

**Projects and layers**
- **.pixmot** projects: several compositions, Undo / Redo, automatic backup and recovery after a crash
- Text, shapes, **pen** paths, images, **videos** and **sounds**, null objects, effects layers, nested compositions, parent / child
- **SVG** and **Lottie** import as editable layers, **layered PSD**, **glTF, OBJ, STL** 3D objects, captured 3D scenes (**Gaussian Splatting**); trace the outlines of a logo
- **Frame-by-frame drawing**, painting and clone stamp on a video

**Animation**
- **Keyframes** on every value, graph editor, curved motion paths, motion blur
- **Animated text** letter by letter, word by word or line by line; variable fonts; text on a path; **animated number** (countdown, stopwatch, price…)
- **Ready-made animations**, behaviours without keyframes, **expressions**, scripts, animation **to the beat of the music**
- **Puppet** and skeleton, duplicator, recording a movement with the mouse
- Timeline **in seconds or in frames**, as you prefer
- **PROPERTIES in cards**: one subject per card, search for a setting, each effect on its own line

**Effects and picture**
- **90 effects** and **75 presets**, in a **gallery** (Ctrl+G) of animated thumbnails; **OpenFX** modules from other publishers
- **Particles**: fire, smoke, snow, rain, sparks, disintegration…
- **Colour grading** (wheels, curves, .cube LUTs), **green screen**, masks, mattes, blend modes, layer styles, 16 and 32-bit colours

**3D and tracking**
- 3D layers, camera, depth of field, **lights and shadows**, **solid relief**
- **3D menu**: ready-made shapes, camera moves and lighting; **animated objects**, materials, environment reflections
- **Working views** (top, front, sides, free); computed by the **graphics card**, preview prepared as soon as you pause
- **Track a movement**, stabilise, stick an image on a moving screen, **recover the 3D camera** of a video

**Artificial intelligence, on your PC**
- **Cut out** or **remove an object** from a video (the AI engine comes with Pixane Motion, models downloaded once: 378 MB)
- **Drive Pixane Motion with an AI assistant** (Claude, Codex, Gemini CLI, LM Studio…): off by default, every change can be kept or refused

**Export**
- **100 formats**: MP4 (H.264, H.265, AV1), **ProRes 4444 and WebM with transparency**, lossless formats, GIF, image sequences (PNG, TIFF, OpenEXR…), sound only
- Background **export queue**: pause, resume, redo, edit, shut the computer down at the end
- **Interactive web page**, **Lottie**, title templates for Pixane Video, command-line and batch rendering (CSV)

**Comfort**
- Interface in **French** and **English**, anyone can translate it into their language; light or dark theme, same look as the whole Suite
- **Ready-made templates**: lower thirds, titles, animated logo, transitions
- **Updates signed by the author** and checked before being installed; log with nothing personal and **Report a bug**

![Pixane Motion: a 3D composition, the timeline and the PROPERTIES panel](docs/images/capture-en.png)

## Download

**[Pixane Motion for Windows](../../releases)**: Windows 10 or 11, 64-bit; installer `Pixane-Motion-Setup-<version>-64bits.exe`, about 55 MB. A box offers to download the AI models of “Cut out” and “Remove an object” (378 MB); they can also be downloaded later, in the Preferences.

Pixane Motion was tested on an **RTX 3060 Ti (8 GB) with 32 GB of RAM**. It has not been tried on many other computers yet: your feedback matters.

> **"Windows protected your PC" message:** Pixane Motion is free and not signed with a paid certificate. Windows therefore shows this message until the program is well known enough. Click **More info**, then **Run anyway**. Check that the file really comes from this page; its SHA-256 fingerprint is given with each version.

To request a feature or report a problem: open an [Issue](../../issues); for a question, the [Discussions](../../discussions).

## Guide

The illustrated guide and the [frequently asked questions](../../wiki/Frequently-asked-questions) are in the **[Pixane Motion wiki](../../wiki/Home-English)**. The guide is also in the program, with a search: **Help**, or F1 for the shortcuts. What is planned next is in the [roadmap](docs/FEUILLE_DE_ROUTE.md) (in French).

## How this project started

After **Pixane Photo** and **Pixane Video**, the Suite was missing a program to **animate**: make texts, shapes and images move, mix them and add effects, with no subscription and without sending your files over the Internet. Pixane Motion keeps the same look as the other programs of the Suite, so you feel at home right away.

### Full transparency with you:

I want to be 100 % honest with everyone: **I am not a programmer and I speak no language other than French**.

> **"I am not a developer: an AI typed most of the code, I came up with the ideas. If that does not suit you, go ahead and vibe code your own!"**

To build **Pixane Motion**, I am getting help from the artificial intelligence **Claude Code**: it accompanies me throughout the project, to turn my ideas into a program and to prepare the English version, so that the software is accessible to as many people as possible.

## Building

Windows, Visual Studio Build Tools 2022, CMake, Qt 6.10 (msvc2022_64). Tool paths are at the top of [`CMakeLists.txt`](CMakeLists.txt) (`PIXANE_DEV`). Then `compiler.cmd`: the program is in `build\Pixane Motion.exe`. Automatic test: `build\essai_coeur.exe <folder>`.

| Folder | Content |
|---|---|
| `src` | The program (C++ / Qt) |
| `ressources` | Logo, languages (`langues/en.json`), licence image |
| `docs` | Guide, roadmap, release notes |
| `outils` | Logo, translation check, wiki and its pictures |
| `tests` | Automatic tests |

## Helpers

Thanks to the people who help Pixane Motion. Everyone whose translation is added is listed here automatically.

<!-- aidants -->
*Nobody yet: would you like to translate Pixane Motion into your language? In the software: Preferences > Display >
Translate Pixane Motion into another language (details in the guide, "Languages and translations").*
<!-- /aidants -->

## Licence

![Pixane Licence: free, non-commercial, modifiable](ressources/licence-pixane-en.png)

Pixane Motion is released under the **Pixane Licence 1.3**, shared by all the programs of the Pixane Suite — © 2026 Georges Christophe (chrypox). The full text, the only authoritative one, is in the [`LICENSE`](LICENSE) file (English translation: [`LICENSE.en.txt`](LICENSE.en.txt)). In short:

- **Free**: free use, also in companies and internally; forbidden to sell it, rent it or include it in a paid offer.
- **Sharing**: free copying and sharing, with the licence and the author's name.
- **Modifications allowed**: anyone may modify Pixane Motion, publish a modified version ("fork") or reuse its code, provided they keep the author's name, state that the version is modified, and publish it under the same licence: it therefore stays free and non-commercial.
- **Fixes**: proposed through an "Issue" (ticket) or a pull request; the author includes them, crediting their author.
- **Rights of others**: an element that would not respect a licence or your rights? Write to admin@chrypox.be.

Pixane Motion only uses compatible components (Qt under LGPL; FFmpeg in its LGPL build, without x264 or x265, for video).

**Code of conduct**: [CODE_OF_CONDUCT.md](https://github.com/pixane-suite/.github/blob/main/CODE_OF_CONDUCT.md) · **Security** (report a vulnerability): [SECURITY.md](https://github.com/pixane-suite/.github/blob/main/SECURITY.md) — shared by the whole Pixane Suite.
