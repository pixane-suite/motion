# Pixane Motion

[Français](README.md) · **English**

Part of the **[Pixane Suite](https://github.com/pixane-suite)**: free programs that look alike and share the same AI engine. Pixane Motion is the third one, after [Pixane Photo](https://github.com/pixane-suite/photo) and [Pixane Video](https://github.com/pixane-suite/video).

> [!WARNING]
> **Very early development (0.1).** Pixane Motion opens, animates, plays video and sound, saves its projects and exports, but many features are missing. The first finished version will be numbered **1.0.0**.

Free **animation and effects** software for Windows: animated titles, lower thirds, music covers and music videos, social media videos, video branding, visual effects. Interface in French and English. Animations made in Pixane Motion will be usable in [Pixane Video](https://github.com/pixane-suite/video).

> **The AI in Pixane Motion works on your computer, not online in the cloud.** A paid service, computing on large servers, will often be faster: a little waiting is the trade-off Pixane offers you. In return, it is free and your videos stay with you. The more powerful your computer, above all the **graphics card**, the less you wait.

## What Pixane Motion can already do

**Projects and compositions**
- **.pixmot** projects, several compositions per project, unlimited Undo / Redo
- Ready-made formats (HD, 4K, 720p, vertical for social media, square, 4:5) or any size, frames per second, duration, background

**Layers**
- Text (font, bold, italic, alignment, stroke), shapes (rectangle with rounded corners, ellipse, polygon, star), solid colour, images
- **Videos** (MP4, MOV, MKV, WebM, AVI, MXF…, transparency kept) and **sounds** (WAV, MP3, FLAC, M4A…), animatable volume, sound during playback
- **Null object** and **parent / child**: a layer follows the movement of another
- **Effects layer** (acts on everything below), **nested compositions** (precompose)

**Animation**
- **Keyframes** on every value (position, scale, rotation, opacity, size, corners, stroke, effect and mask settings)
- **Speed**: linear, easy ease, ease in or out, overshoot, elastic, hold
- **Motion path** visible in the image; move, scale and rotate with the mouse
- **Self-drawing stroke** (trim start and end), **motion blur**

**Compositing**
- **Masks** (invert, feather, expand, add / subtract / intersect)
- **Track mattes** from the layer above (alpha or luma)
- **Blend modes** (multiply, screen, overlay, add, difference…)
- **12 effects**: Gaussian and directional blur, drop shadow, glow, brightness and contrast, tint, fill, invert, black and white, mosaic, vignette, grain

**Export**
- **63 formats**, with sound: MP4 (H.264, H.265, AV1) computed by the graphics card, **ProRes 4444 and WebM with transparency**, ProRes, DNxHR, CineForm, lossless formats, animated GIF, PNG and WebP, image sequences (PNG, TIFF, OpenEXR, DPX…), older formats (DVD, WMV), sound only (WAV, MP3, AAC, FLAC, Opus…)
- Background **export queue**: keep working while it computes
- Export the displayed frame

**Comfort**
- Interface in **French** and **English**, light or dark theme, same look as the whole Pixane Suite
- Timeline with bars, trimming, draggable diamonds, time zoom; preview at full, half or quarter quality

What comes next ( graph editor, pen tool, per-letter text animation, expressions, 3D and camera, motion tracking, AI rotoscoping, particles…) is in the [roadmap](docs/FEUILLE_DE_ROUTE.md) (in French).

![Pixane Motion: an animated square with its motion path, PROPERTIES panel on the right](docs/images/capture-en.png)

## Guide

The full guide is in [`docs/guide.en.md`](docs/guide.en.md) (French: [`docs/guide.fr.md`](docs/guide.fr.md)). Tutorials will come with the first usable versions.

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
| `outils` | Logo, translation check |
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
